"""Drive all Word media commands through C ABI and inspect independent ZIP/XML round trips."""
import base64
import ctypes as C
import hashlib
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET
import zlib

from flat_opc import H, read_zip
from leases import String
from sheet_matrix import Book, Node, Slice, Tree, pinned, string
from vectors import make
from word_structure import OFFICE, RELS, para, query, reopen, run
from word_text import HEADER, B, I, MAIN, W, Edit, execute, source

IMAGE, EXTRACT, DRAW, CHART, EQUATION, OLE, INSERT, FORMAT = range(0x01050001, 0x01050009)
BAD, STALE, CONFLICT = 1001, 2001, 2005
MATH = "http://schemas.openxmlformats.org/officeDocument/2006/math"
EMBED = "{" + OFFICE + "}embed"
OMML = f'<m:oMath xmlns:m="{MATH}"><m:r><m:t>π + 1</m:t></m:r></m:oMath>'
D = C.c_int32


class Bounds(C.Structure):
    _fields_ = HEADER + [(key, C.c_int64) for key in ("x", "y", "width", "height")]


class Image(C.Structure):
    _fields_ = HEADER + [("source", String), ("fallback", String), ("svg", String), ("alt", String),
                         ("bounds", H), ("wrap", String), ("anchor", String), ("position", String),
                         ("width", D), ("height", D), ("floating", B)]


class Extract(C.Structure):
    _fields_ = HEADER + [("id", String), ("action", B)]


class Drawing(C.Structure):
    _fields_ = HEADER + [("kind", String), ("body", String), ("paragraphs", H), ("runs", H),
                         ("preset", String), ("bounds", H), ("fill", String), ("borders", String),
                         ("name", String), ("alt", String), ("insets", H), ("vertical", String),
                         ("alignment", String), ("font", String), ("anchor", String), ("size_pt100", D),
                         ("color", I), ("bold", B), ("italic", B)]


class Chart(C.Structure):
    _fields_ = HEADER + [("type", String), ("title", String), ("categories", Slice), ("series", H)]


class Equation(C.Structure):
    _fields_ = HEADER + [("xml", String)]


class Object(C.Structure):
    _fields_ = HEADER + [("data", Slice), ("path", String), ("filename", String), ("extension", String),
                         ("mime", String), ("kind", String), ("label", String)]


class Insert(C.Structure):
    _fields_ = HEADER + [("anchor", String), ("drawing", H), ("bounds", H)]


class Format(C.Structure):
    _fields_ = HEADER + [("shape", String), ("dash", String), ("cap", String), ("start", String),
                         ("end", String), ("align", String), ("opacity", D)]


def tree(value):
    nodes, pool = [], bytearray()

    def append(data, parent=2**32-1, key=""):
        n = Node(parent=parent, key=len(pool), key_len=len(key.encode()))
        pool.extend(key.encode())
        index = len(nodes)
        nodes.append(n)
        if isinstance(data, dict):
            for k, v in data.items():
                append(v, index, k)
        elif isinstance(data, list):
            n.kind = 1
            for v in data:
                append(v, index)
        elif isinstance(data, str):
            n.kind, n.text, n.text_len = 2, len(pool), len(data.encode())
            pool.extend(data.encode())
        elif isinstance(data, float):
            n.kind, n.number = 4, data
        else:
            n.kind, n.integer = 5 if isinstance(data, bool) else 3, data

    append(value)
    data = (Node * len(nodes))(*nodes)
    return Tree(C.sizeof(Tree), 0, 0, 0, Slice(C.cast(data, H), len(data), C.sizeof(Node)),
                String(bytes(pool), len(pool), 0))


def png(rgb, width=3, height=2):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    pixels = bytes(rgb) * width
    rows = (b"\0" + pixels) * height
    if width >= 100:
        # A contrasting rule near each edge makes the crop visible on paper.
        rule = bytes((246, 252, 253)) * (width // 100)
        row = pixels[:width // 10 * 3] + rule + pixels[width // 10 * 3 + len(rule):]
        row = row[:-len(rule) * 5] + rule + row[-len(rule) * 4:]
        rows = b"".join(b"\0" + (bytes((246, 252, 253)) * width if y * 100 // height in (11, 96) else row)
                        for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


BLUE = png((36, 92, 176))
ORANGE = png((232, 120, 22))
SVG = b'<svg xmlns="http://www.w3.org/2000/svg" width="36" height="24"><rect width="36" height="24" fill="#245cb0"/></svg>'


def fixture(blue=BLUE, orange=ORANGE):
    parts = read_zip(source(para("10000001", "Word media") + para("10000002", "Second anchor")))
    for name, data, mime in (("blue.png", blue, "png"), ("orange.png", orange, "png"), ("blue.svg", SVG, "svg+xml")):
        path = "word/media/" + name
        parts[path] = data
        types = "[Content_Types].xml"
        parts[types] = parts[types].replace(b"</Types>",
            f'<Override PartName="/{path}" ContentType="image/{mime}"/></Types>'.encode())
    return make(parts.items())


def insert(doc, drawing, expected=0, anchor="p:0", box=None, tx=None):
    args = tree(drawing)
    req = Insert(bits=int(box is not None), anchor=string(anchor), drawing=C.addressof(args),
                 bounds=C.addressof(box) if box is not None else None)
    execute(doc, INSERT, req, expected, tx=tx)


def chart(doc, expected=0, values=(1.25, -3)):
    labels = (String * 2)(string("Jan"), string("Feb"))
    series = tree([dict(name="Revenue & costs", values=list(values), color="#254170")])
    req = Chart(bits=3, type=string("column"), title=string("Quarter <1>"),
                categories=Slice(C.cast(labels, H), len(labels), C.sizeof(String)), series=C.addressof(series))
    execute(doc, CHART, req, expected)


def frames(xml):
    return {f.find("{*}docPr").get("name"): f for d in ET.fromstring(xml).iter(W + "drawing") for f in d}


def shared_images(lib, env, sample=None):
    for scale in (1, 240):
        path = Path(sample).with_name("small_images.docx") if sample and scale == 1 else sample
        shared_image_case(lib, env, path, (3 * scale, 2 * scale))


def shared_image_case(lib, env, sample, dimensions):
    blue = png((36, 92, 176), *dimensions)
    orange = png((232, 120, 22), *dimensions)
    with Book(lib, env, fixture(blue, orange)) as doc:
        insert(doc, dict(kind="image", source="media/blue.png", name="Movable", wrap_mode="tight",
                         crop=dict(left=8000, top=9000, right=2000, bottom=1000),
                         horizontal_relative_from="page", vertical_relative_from="margin",
                         bounds=dict(left_emu=12000, top_emu=33000, width_emu=762000, height_emu=508000)))
        execute(doc, IMAGE, Image(bits=4+32+128+256, source=string("/word/media/blue.png"),
                                   alt=string("Fixed & blue"), anchor=string("p:1"), width=6000, height=4000))
        chart(doc)
        before = read_zip(doc.save())
        drawings = frames(before[MAIN])
        first, fixed = drawings["Movable"], drawings["Drawing 2"]
        first_id = first.find(".//{*}blip").get(EMBED)
        assert first_id == fixed.find(".//{*}blip").get(EMBED)
        assert fixed.tag.endswith("inline") and fixed.find("{*}extent").get("cx") == "762000"
        assert fixed.find("{*}docPr").get("descr") == "Fixed & blue"
        chart_part = "word/charts/chart1.xml"
        chart_xml = ET.fromstring(before[chart_part])
        assert chart_xml.findtext(".//{*}title//{*}t") == "Quarter <1>"
        assert [n.text for n in chart_xml.findall(".//{*}numLit//{*}v")] == ["1.25", "-3"]
        rev = doc.revision()
        move = dict(shape_locator="shape:Movable", source="word/media/orange.png")
        box = Bounds(C.sizeof(Bounds), 0, 3, 0, 3500000, 1050000)
        with pinned(doc) as original:
            insert(doc, move, CONFLICT, anchor="p:1", box=box)
            insert(doc, dict(move, source="word/media/missing.png"), STALE, box=box)
            insert(doc, dict(move, shape_locator="Chart"), CONFLICT, anchor="p:2", box=box)
            assert read_zip(doc.save()) == before
            insert(doc, move, box=box)
            assert query(lib, original, EXTRACT, Extract(), rev)["count"] == 1
        saved = doc.save()
        after = reopen(lib, env, saved)
        assert before.keys() == after.keys()
        assert {k for k in before if before[k] != after[k]} == {MAIN, RELS}
        assert before[chart_part] == after[chart_part] and after["word/media/blue.png"] == blue
        current = frames(after[MAIN])
        for name in ("Drawing 2", "Chart"):
            assert ET.tostring(drawings[name]) == ET.tostring(current[name])
        moved = current["Movable"]
        for tag in ("wrapTight", "srcRect", "extent"):
            assert ET.tostring(first.find(".//{*}" + tag)) == ET.tostring(moved.find(".//{*}" + tag))
        assert moved.find(".//{*}srcRect").attrib == dict(l="8000", t="9000", r="2000", b="1000")
        for axis, base, offset in (("H", "page", box.x), ("V", "margin", box.y)):
            pos = moved.find("{*}position" + axis)
            assert pos.get("relativeFrom") == base and pos.findtext("{*}posOffset") == str(offset)
        second_id = moved.find(".//{*}blip").get(EMBED)
        links = {n.get("Id"): n.get("Target") for n in ET.fromstring(after[RELS])}
        assert first_id != second_id and links[first_id] == "media/blue.png" and links[second_id] == "media/orange.png"
        with pinned(doc) as view:
            data = query(lib, view, EXTRACT, Extract(), rev+1)
            assert data["count"] == 2 and all("base64" not in x for x in data["images"])
            for key, raw in [(first_id, blue), (second_id, orange)]:
                req = Extract(bits=3, id=string(key), action=1)
                image, = query(lib, view, EXTRACT, req, rev+1)["images"]
                assert image["size_bytes"] == len(raw) and image["mime_type"] == "image/png"
                assert (image["pixel_width"], image["pixel_height"]) == dimensions
                assert image["sha256"] == hashlib.sha256(raw).hexdigest()
                assert base64.b64decode(image["base64"]) == raw
            query(lib, view, EXTRACT, Extract(bits=1, id=string("unknown")), expected=STALE)
        if sample:
            Path(sample).write_bytes(saved)


def shapes(lib, env, sample=None):
    with Book(lib, env, fixture()) as doc:
        def shape(name, preset, x, y, w, h, fill, line, **fields):
            insert(doc, dict(name=name, preset=preset, fill=fill, line_color=line,
                             bounds=dict(left_emu=x, top_emu=y, width_emu=w, height_emu=h), **fields))

        shape("Fluent Ellipse", "ellipse", 180000, 500000, 914400, 914400, "E2F0D9", "70AD47",
              alt_text="Ellipse shape from fluent API", wrap_mode="tight")
        insert(doc, dict(preset="triangle", name="Aligned Triangle", fill="FCE4D6", line_color="C55A11",
                         horizontal_relative_from="margin", vertical_relative_from="page", alignment="center",
                         vertical_position="bottom", bounds=dict(width_emu=914400, height_emu=685800)))
        shape("Styled Rectangle", "rect", 1500000, 500000, 914400, 457200, "D9E2F3", "4472C4",
              opacity_pct100k=65000, line_opacity_pct100k=80000, dash="dashDot")
        shape("Guide Line", "line", 3000000, 1250000, 1200000, 220000, "none", "C00000",
              line_width_pt=3, line_compound="dbl", line_cap="rnd", dash="lgDash",
              start_arrow=dict(type="triangle", width="lg", length="sm"),
              end_arrow=dict(type="arrow", width="med", length="lg"))
        shape("No Outline Shape", "rect", 4500000, 500000, 800000, 400000, "D9E2F3", "none")
        shape("Outline Card", "rect", 1500000, 1600000, 2200000, 900000, "none", "5B9BD5",
              line_width_pt=2, kind="textbox", text="Outline-only textbox")
        items = frames(reopen(lib, env, doc.save())[MAIN])
        ellipse = items["Fluent Ellipse"]
        assert ellipse.find(".//{*}prstGeom").get("prst") == "ellipse"
        assert [c.get("val") for c in ellipse.findall(".//{*}srgbClr")] == ["E2F0D9", "70AD47"]
        assert ellipse.find("{*}wrapTight/{*}wrapPolygon/{*}start") is not None
        assert len(ellipse.findall("{*}wrapTight/{*}wrapPolygon/{*}lineTo")) == 4
        triangle = items["Aligned Triangle"]
        assert triangle.find(".//{*}prstGeom").get("prst") == "triangle"
        for axis, base, align in (("H", "margin", "center"), ("V", "page", "bottom")):
            position = triangle.find("{*}position" + axis)
            assert position.get("relativeFrom") == base and position.findtext("{*}align") == align
        rect = items["Styled Rectangle"]
        assert [n.get("val") for n in rect.findall(".//{*}alpha")] == ["65000", "80000"]
        assert rect.find(".//{*}prstDash").get("val") == "dashDot"
        assert rect.find(".//{*}wsp/{*}cNvPr") is not None and rect.find(".//{*}wsp/{*}bodyPr") is not None
        assert rect.find(".//{*}spPr/{*}prstGeom").get("prst") == "rect"
        assert rect.find(".//{*}spPr/{*}solidFill") is not None
        assert [n.tag.split("}")[-1] for n in rect][4:6] == ["wrapSquare", "docPr"]
        line = items["Guide Line"].find(".//{*}spPr")
        assert line.find("{*}noFill") is not None and line.find("{*}prstGeom").get("prst") == "line"
        outline = line.find("{*}ln")
        assert outline.attrib == dict(w="38100", cap="rnd", cmpd="dbl")
        assert outline.find("{*}prstDash").get("val") == "lgDash"
        assert outline.find("{*}headEnd").attrib == dict(type="triangle", w="lg", len="sm")
        assert outline.find("{*}tailEnd").attrib == dict(type="arrow", w="med", len="lg")
        assert items["No Outline Shape"].find(".//{*}ln") is None
        card = items["Outline Card"]
        assert card.find(".//{*}noFill") is not None and card.find(".//{*}ln").get("w") == "25400"
        assert card.findtext(".//" + W + "t") == "Outline-only textbox"
        execute(doc, FORMAT, Format(bits=63, shape=string("Guide Line"), dash=string("dot"),
                                    cap=string("square"), start=string("diamond"), end=string("oval"),
                                    align=string("right"), opacity=70000))
        saved = doc.save()
        current = frames(reopen(lib, env, saved)[MAIN])
        edited = current["Guide Line"]
        assert edited.findtext("{*}positionH/{*}align") == "right"
        assert edited.find("{*}positionH/{*}posOffset") is None
        ln = edited.find(".//{*}ln")
        assert ln.attrib == dict(w="38100", cap="sq", cmpd="dbl")
        assert ln.find("{*}headEnd").attrib == dict(type="diamond", w="lg", len="sm")
        assert ln.find("{*}tailEnd").attrib == dict(type="oval", w="med", len="lg")
        assert ln.find("{*}prstDash").get("val") == "dot" and ln.find(".//{*}alpha").get("val") == "70000"
        for name in items.keys() - {"Guide Line"}:
            assert ET.tostring(items[name]) == ET.tostring(current[name])
        if sample:
            Path(sample).write_bytes(saved)
        presets = ("roundRect diamond rightArrow leftArrow upArrow hexagon downArrow leftRightArrow "
                   "rightArrowCallout leftArrowCallout upArrowCallout downArrowCallout leftRightArrowCallout "
                   "upDownArrow upDownArrowCallout").split()
        for name in presets:
            insert(doc, dict(name=name, preset=name))
        actual = frames(reopen(lib, env, doc.save())[MAIN])
        for name in presets:
            assert actual[name].find(".//{*}prstGeom").get("prst") == name


def textboxes_and_groups(lib, env, sample=None):
    with Book(lib, env, fixture()) as doc:
        paragraphs = tree([
            dict(text="First textbox paragraph"), dict(text="Second textbox paragraph"),
            dict(runs=[dict(text="Centered title", bold=True, color="1F1F1F")],
                 paragraph_format=dict(alignment="center", space_after_pt=6)),
            dict(runs=[dict(text="Indented body paragraph", italic=True, color="385723")],
                 paragraph_format=dict(indent_left_pt=12, line_spacing=1.5)),
            dict(runs=[dict(text="Prefix ", color="385723"), dict(text="Bold", bold=True, color="C00000"),
                       dict(text=" Suffix", italic=True, underline=True)],
                 paragraph_format=dict(alignment="center", space_after_pt=6))])
        padding = tree(dict(left=120000/12700, right=120000/12700, top=90000/12700, bottom=90000/12700))
        box = Bounds(C.sizeof(Bounds), 0, 15, 0, 180000, 1160000, 4200000, 2400000)
        execute(doc, DRAW, Drawing(bits=4+32+64+128+256+1024+2048+16384, paragraphs=C.addressof(paragraphs),
                                   bounds=C.addressof(box), fill=string("FFF4CC"), borders=string("BF9000"),
                                   name=string("Padded Box"), insets=C.addressof(padding),
                                   vertical=string("center"), anchor=string("p:0")))
        insert(doc, dict(name="Group", kind="group", wrap_mode="through", behind_doc=True,
                         bounds=dict(left_emu=360000, top_emu=3950000, width_emu=3000000, height_emu=750000),
                         children=[dict(preset="roundRect", name="Back", fill="CCE0FB",
                                        bounds=dict(width_emu=3000000, height_emu=750000)),
                                   dict(kind="group", name="Inner", children=[
                                       dict(kind="textbox", text="Nested", name="Text", fill="none", borders="none"),
                                       dict(kind="image", source="media/blue.svg", fallback_source="media/blue.png",
                                            bounds=dict(left_emu=1800000, width_emu=600000, height_emu=400000))])]))
        execute(doc, IMAGE, Image(bits=2+16+32+128+512, source=string("media/blue.png"), svg=string("media/blue.svg"),
                                  wrap=string("top_bottom"), anchor=string("p:1"), width=6000, floating=2))
        saved = doc.save()
        parts = reopen(lib, env, saved)
        items = frames(parts[MAIN])
        wsp = items["Padded Box"].find(".//{*}wsp")
        assert wsp[-2].tag.endswith("}txbx") and wsp[-1].tag.endswith("}bodyPr")
        assert all(wsp[-1].get(k) == v for k, v in dict(anchor="ctr", lIns="120000", rIns="120000",
                                                        tIns="90000", bIns="90000").items())
        ps = wsp.findall(".//" + W + "p")
        assert ["".join(p.itertext()) for p in ps] == ["First textbox paragraph", "Second textbox paragraph",
                                                        "Centered title", "Indented body paragraph", "Prefix Bold Suffix"]
        for p in [ps[2], ps[4]]:
            assert p.find(".//{*}jc").get(W + "val") == "center"
            assert p.find(".//{*}spacing").get(W + "after") == "120"
        assert ps[3].find(".//{*}ind").get(W + "left") == "240"
        assert ps[3].find(".//{*}spacing").get(W + "line") == "360"
        for tag in ("b", "i", "u", "color"):
            assert ps[4].find(".//" + W + tag) is not None
        group = items["Group"]
        assert group.get("behindDoc") == "1" and group.find("{*}wrapThrough") is not None
        assert group.find(".//{*}wgp/{*}grpSp/{*}wsp") is not None
        assert group.findtext(".//" + W + "t") == "Nested"
        links = {n.get("Id"): n.get("Target") for n in ET.fromstring(parts[RELS])}
        svg_pic = items["Drawing 3"]
        assert svg_pic.find("{*}wrapTopAndBottom") is not None
        assert svg_pic.find("{*}extent").attrib == dict(cx="762000", cy="508000")
        for frame in (group, svg_pic):
            for tag, ext in [("blip", "png"), ("svgBlip", "svg")]:
                assert links[frame.find(".//{*}" + tag).get(EMBED)] == "media/blue." + ext
        insert(doc, dict(shape_locator="Drawing 3", source="media/orange.png"), CONFLICT, anchor="p:1")
        assert read_zip(doc.save()) == parts
        if sample:
            Path(sample).write_bytes(saved)
        for value in ["Hello TextBox!", "Textbox content from Fluent"]:
            execute(doc, DRAW, Drawing(bits=1+2+256, kind=string("textbox"), body=string(value), name=string(value)))
            box = frames(reopen(lib, env, doc.save())[MAIN])[value].find(".//{*}wsp")
            assert box[-2].tag.endswith("}txbx") and box[-1].tag.endswith("}bodyPr")
            assert box.findtext("{*}txbx/{*}txbxContent/{*}p/{*}r/{*}t") == value


def objects_and_replay(lib, env):
    assert not lib.openxml_env_record(env, 1)
    try:
        with Book(lib, env, fixture()) as doc:
            execute(doc, EQUATION, Equation(xml=string(OMML)))
            with TemporaryDirectory() as tmp:
                path = Path(tmp) / "content.bin"
                path.write_bytes(b"captured\x00bytes")
                execute(doc, OLE, Object(bits=2+4+64, path=string(str(path)), filename=string(path.name),
                                         label=string("A & B")))
            raw = C.create_string_buffer(b"second")
            execute(doc, OLE, Object(bits=1+8, data=Slice(C.cast(raw, H), 6, 1), extension=string("bin")))
            raw.value = b"edit"
            chart(doc)
            insert(doc, dict(kind="group", children=[dict(preset="rect"), dict(text="Replay")]))
            parts = reopen(lib, env, doc.save())
            assert parts["word/embeddings/oleObject1.bin"] == b"captured\x00bytes"
            assert parts["word/embeddings/oleObject2.bin"] == b"second"
            root = ET.fromstring(parts[MAIN])
            assert root.findtext(".//{" + MATH + "}t") == "π + 1"
            assert "A & B" in "".join(root.itertext())
            ids = [o.get("ShapeID") for o in root.findall(".//{*}OLEObject")]
            assert len(ids) == len(set(ids)) == 2
            replay = H()
            assert not lib.openxml_doc_replay(doc.doc, C.byref(replay))
            duplicate = Book.__new__(Book)
            duplicate.lib, duplicate.doc = lib, replay
            with duplicate:
                assert read_zip(duplicate.save()) == parts
    finally:
        assert not lib.openxml_env_record(env, 0)


def rejection_and_rollback(lib, env):
    original = fixture()
    with Book(lib, env, original) as doc:
        for bad in [dict(kind="group", children=[]), dict(preset="unknown"), dict(kind="shape", line_cap="bad"),
                    dict(text="one", runs=[dict(text="two")]), dict(name="bad", start_arrow=dict(type="arrow", width="xx")),
                    dict(kind="image", source="media/blue.png", crop=dict(left=50000, right=50000)),
                    dict(kind="shape", bounds=dict(width_emu=-1)), dict(kind="shape", opacity_pct100k=100001)]:
            insert(doc, bad, BAD)
        execute(doc, IMAGE, Image(source=string("media/blue.svg")), BAD)
        execute(doc, OLE, Object(bits=1+8, extension=string("../../unsafe")), BAD)
        execute(doc, EQUATION, Equation(xml=string('<m:oMath xmlns:m="urn:wrong"/>')), BAD)
        chart(doc, BAD, [9])
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(original)
        tx = H()
        assert not lib.openxml_tx_begin(doc.doc, None, C.byref(tx))
        try:
            insert(doc, dict(source="media/blue.png", name="First"), tx=tx)
            insert(doc, dict(kind="group", children=[dict(source="media/orange.png"),
                                                     dict(source="media/absent.png")]), STALE, tx=tx)
        finally:
            lib.openxml_tx_release(tx)
        assert not doc.revision() and read_zip(doc.save()) == read_zip(original)
        for _ in range(2):
            insert(doc, dict(source="media/blue.png", name="First", wrap_mode="square",
                             bounds=dict(left_emu=360000, top_emu=360000)))
        previous = read_zip(doc.save())
        execute(doc, FORMAT, Format(bits=1, shape=string("First"), dash=string("dot")), CONFLICT)
        assert read_zip(doc.save()) == previous
        root = ET.fromstring(previous[MAIN])
        assert len(root.findall(".//{*}wrapSquare")) == 2
        assert root.findtext(".//{*}positionV/{*}posOffset") == "360000"


def image_placement(lib, env):
    original = fixture()
    with Book(lib, env, original) as doc:
        request = Image(size=C.sizeof(Image), bits=32, source=string("media/blue.png"), anchor=string("p:0"))
        cancel, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(cancel))
        assert not lib.openxml_cancel_request(cancel)
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, IMAGE, C.byref(request),
                                                   C.byref(receipt), None, cancel) == 4001
        finally:
            lib.openxml_cancel_release(cancel)
        assert not doc.revision() and read_zip(doc.save()) == read_zip(original)
        execute(doc, IMAGE, request)
        for mode in ("square", "tight", "top_bottom", "through", "none"):
            insert(doc, dict(source="media/blue.png", name=mode, wrap_mode=mode, behind_doc=True,
                             horizontal_relative_from="page", vertical_relative_from="margin",
                             allow_overlap=False, layout_in_cell=False))
        insert(doc, dict(source="media/blue.png", name="Aligned", alignment="center", vertical_position="bottom",
                         horizontal_relative_from="margin", vertical_relative_from="page"))
        parts = reopen(lib, env, doc.save())
        items = frames(parts[MAIN])
        root = ET.fromstring(parts[MAIN])
        inline = root.find("{*}body/{*}p/{*}r/{*}drawing/{*}inline")
        assert inline.find("{*}extent").attrib == dict(cx="28575", cy="19050")
        assert inline.find("{*}docPr") is not None
        assert inline.find("{*}extent").attrib == inline.find(".//{*}xfrm/{*}ext").attrib
        assert inline.find("{*}graphic/{*}graphicData/{*}pic/{*}blipFill/{*}blip") is not None
        assert "Word media" in "".join(root.itertext()) and "Second anchor" in "".join(root.itertext())
        for mode, tag in [("square", "Square"), ("tight", "Tight"), ("top_bottom", "TopAndBottom"),
                          ("through", "Through"), ("none", "None")]:
            frame = items[mode]
            assert frame.find("{*}wrap" + tag) is not None
            assert frame.get("behindDoc") == "1" and frame.get("allowOverlap") == frame.get("layoutInCell") == "0"
            assert frame.find("{*}positionH").get("relativeFrom") == "page"
            assert frame.find("{*}positionV").get("relativeFrom") == "margin"
        aligned = items["Aligned"]
        for axis, base, value in (("H", "margin", "center"), ("V", "page", "bottom")):
            pos = aligned.find("{*}position" + axis)
            assert pos.get("relativeFrom") == base and pos.findtext("{*}align") == value
        insert(doc, dict(shape_locator="Aligned", bounds=dict(left_emu=-15000, width_emu=200000, height_emu=96000)))
        execute(doc, FORMAT, Format(bits=32, shape=string("Aligned"), opacity=48000))
        frame = frames(reopen(lib, env, doc.save())[MAIN])["Aligned"]
        assert frame.findtext("{*}positionH/{*}posOffset") == "-15000"
        assert frame.findtext("{*}positionV/{*}align") == "bottom"
        assert frame.find("{*}extent").attrib == frame.find(".//{*}xfrm/{*}ext").attrib == dict(cx="200000", cy="96000")
        assert frame.find(".//{*}blip/{*}alphaModFix").get("amt") == "48000"


def xml_preservation(lib, env):
    with Book(lib, env, fixture()) as doc:
        insert(doc, dict(name="Alias", source="media/blue.png", wrap_mode="square"))
        parts = read_zip(doc.save())
    xml = parts[MAIN].replace(b'xmlns:r=', b'xmlns:link=').replace(b'r:embed=', b'link:embed=')
    extension = b'<z:custom xmlns:z="urn:unrelated" key="opaque"/>'
    xml = xml.replace(b"</a:blip>", extension + b"</a:blip>")
    parts[MAIN] = xml
    with Book(lib, env, make(parts.items())) as doc:
        insert(doc, dict(shape_locator="Alias", source="media/orange.png"))
        saved = reopen(lib, env, doc.save())
        assert extension in saved[MAIN] and b"link:embed=" in saved[MAIN]
        assert saved[MAIN] != xml
        old_id = frames(xml)["Alias"].find(".//{*}blip").get(EMBED)
        new_id = frames(saved[MAIN])["Alias"].find(".//{*}blip").get(EMBED)
        assert old_id != new_id and xml.replace(f'link:embed="{old_id}"'.encode(),
                                               f'link:embed="{new_id}"'.encode()) == saved[MAIN]
    parts[MAIN] = xml.replace(b"<w:drawing ", b'<mc:AlternateContent xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006">'
                              b'<mc:Choice Requires="wps"><w:drawing ').replace(
                                  b"</w:drawing>", b"</w:drawing></mc:Choice><mc:Fallback><x:pict/></mc:Fallback></mc:AlternateContent>")
    with Book(lib, env, make(parts.items())) as doc:
        insert(doc, dict(shape_locator="Alias", source="media/orange.png"), CONFLICT)
        assert read_zip(doc.save()) == parts


def charts_and_math(lib, env):
    with Book(lib, env, fixture()) as doc:
        labels = (String * 2)(string("Q1"), string("Q2"))
        for i, (kind, title) in enumerate([("bar", "Quarterly Sales"), ("pie", "Revenue Mix"),
                                           ("line", "Trend"), ("scatter", "Correlation")], 1):
            series = tree([dict(name="Product A", values=[2.125, 7])])
            req = Chart(bits=3, type=string(kind), title=string(title),
                        categories=Slice(C.cast(labels, H), len(labels), C.sizeof(String)), series=C.addressof(series))
            execute(doc, CHART, req)
            part = ET.fromstring(read_zip(doc.save())[f"word/charts/chart{i}.xml"])
            assert part.findtext(".//{*}title//{*}t") == title
            ser = part.find(".//{*}" + kind + "Chart/{*}ser")
            assert ser.findtext("{*}tx/{*}v") == "Product A"
            if kind == "scatter":
                assert ser.find("{*}xVal") is not None and ser.find("{*}yVal") is not None
            else:
                assert ser.findtext("{*}cat//{*}v") == "Q1"
        before = read_zip(doc.save())
        req.type, req.categories = string("bar"), Slice()
        execute(doc, CHART, req, BAD)
        req.type, req.categories = string("pie"), Slice(C.cast(labels, H), 2, C.sizeof(String))
        empty = tree([])
        req.series = C.addressof(empty)
        execute(doc, CHART, req, BAD)
        execute(doc, EQUATION, Equation(), BAD)
        execute(doc, EQUATION, Equation(xml=string('<w:p xmlns:w="' + W[1:-1] + '"/>')), BAD)
        execute(doc, EQUATION, Equation(xml=string(f'<m:oMath xmlns:m="{MATH}"/>')), BAD)
        execute(doc, EQUATION, Equation(xml=string(f'<m:r xmlns:m="{MATH}"><m:t>x</m:t></m:r>')), BAD)
        assert read_zip(doc.save()) == before
        execute(doc, EQUATION, Equation(xml=string(OMML)))
        display = (f'<m:oMathPara xmlns:m="{MATH}"><m:oMath><m:f><m:num><m:r><m:t>1</m:t></m:r></m:num>'
                   '<m:den><m:r><m:t>2</m:t></m:r></m:den></m:f></m:oMath></m:oMathPara>')
        execute(doc, EQUATION, Equation(xml=string(display)))
        parts = reopen(lib, env, doc.save())
        assert display.encode() in parts[MAIN] and OMML.encode() in parts[MAIN]
        root = ET.fromstring(parts[MAIN])
        assert root.find("{*}body/{*}p/{*}oMathPara/{*}oMath/{*}f") is not None
        assert len(root.findall(".//{*}chart")) == 4


if __name__ == "__main__":
    cases = [shared_images, shapes, textboxes_and_groups, objects_and_replay, rejection_and_rollback,
             image_placement, xml_preservation, charts_and_math]
    if len(sys.argv) == 3:
        folder = Path(sys.argv[2])
        folder.mkdir(parents=True, exist_ok=True)
        for i, case in enumerate(cases[:3]):
            cases[i] = lambda lib, env, case=case: case(lib, env, folder / (case.__name__ + ".docx"))
    run(Path(sys.argv[1]), cases)
