"""Drive structural Word commands through the C ABI and inspect actual OPC graphs on reopen."""
import base64
import ctypes as C
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET

from flat_opc import H, P, U, read_zip
from leases import String
from sheet_matrix import Book, Node, Result, Slice, Tree, decode_result, pinned, string
from vectors import make
from word_text import HEADER, B, I, MAIN, PID, W, WORD, Edit, execute, source, text, tree

DELETE, MOVE, _, LIST, REPLACE, PROPERTY, MERGE = range(0x01070001, 0x01070008)
HEADER_FOOTER, CONFIG, BREAK, WATERMARK, LAYOUT = range(0x01040001, 0x01040006)
FIELDS, UPDATE_FIELD, VALIDATE, TOC, NOTE, CAPTION = 0x01010005, 0x01010007, 0x01010008, 0x01010009, 0x0101000A, 0x0101000B
RELS = "word/_rels/document.xml.rels"
OFFICE = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
RID = "{" + OFFICE + "}id"


class Delete(C.Structure):
    _fields_ = HEADER + [("block", String), ("blocks", Slice), ("span", H), ("author", String), ("track", B)]


class Move(C.Structure):
    _fields_ = HEADER + [("block", String), ("anchor", String), ("position", String)]


class Bookmarks(C.Structure):
    _fields_ = HEADER + [("scope", String)]


class Replace(C.Structure):
    _fields_ = HEADER + [("name", String), ("text", String), ("case", B), ("keep", B), ("internal", B),
                         ("field", B), ("column", B), ("duplicate", B),
                         ("keep_text", B), ("update_references", B), ("new_name", String)]


class Property(C.Structure):
    _fields_ = HEADER + [("name", String), ("value", H), ("action", B)]


class Merge(C.Structure):
    _fields_ = HEADER + [("data", Slice), ("path", String), ("anchor", String), ("position", String), ("page", B)]


class Header(C.Structure):
    _fields_ = HEADER + [("kind", String), ("header", H), ("footer", H), ("section", I), ("first", B), ("clear", B)]


class Section(C.Structure):
    _fields_ = HEADER + [("kind", String), ("paper", String), ("orientation", String), ("margins", H),
                         ("borders", H), ("width", C.c_int32), ("height", C.c_int32), ("columns", I),
                         ("start", I), ("action", B)]


class Break(C.Structure):
    _fields_ = HEADER + [("kind", String), ("anchor", String), ("position", String)]


class Watermark(C.Structure):
    _fields_ = HEADER + [("text", String), ("font", String), ("resource", String), ("title", String), ("color", I),
                         ("opacity", C.c_int32), ("width", C.c_int32), ("height", C.c_int32), ("diagonal", B), ("wash", B)]


class Layout(C.Structure):
    _fields_ = HEADER + [("section", I), ("headers", B), ("theme", B)]


class Fields(C.Structure):
    _fields_ = HEADER + [("block", String), ("kind", String)]


class UpdateField(C.Structure):
    _fields_ = HEADER + [("field_id", String), ("target", String), ("switches", Slice), ("instruction", String),
                         ("cached", String), ("trailing", String), ("evaluate", B)]


class Validate(C.Structure):
    _fields_ = HEADER + [("stale", B)]


class Toc(C.Structure):
    _fields_ = HEADER + [("title", String), ("style", String), ("position", String), ("anchor", String),
                         ("before", String), ("after", String), ("lo", I), ("hi", I), ("links", B),
                         ("pages", B), ("update", B)]


class Note(C.Structure):
    _fields_ = HEADER + [("kind", String), ("body", String), ("text", String)]


class Caption(C.Structure):
    _fields_ = HEADER + [("kind", String), ("desc", String), ("target", String), ("prefix", String),
                         ("chapter", I), ("numbered", B)]


def query(lib, view, op, req, revision=0, expected=0):
    req.size = C.sizeof(req)
    result = H()
    status = lib.openxml_view_exec(view, op, C.byref(req), C.byref(result), None)
    assert status == expected, (hex(op), status, expected)
    if status:
        assert not result
        return
    rev, data = decode_result(lib, result)
    assert rev == revision, (rev, revision)
    return data


def reopen(lib, env, saved):
    parts = read_zip(saved)
    with Book(lib, env, saved) as doc:
        assert read_zip(doc.save()) == parts
    for name, payload in parts.items():
        if name.endswith((".xml", ".rels")):
            ET.fromstring(payload)
    return parts


def para(pid, value):
    return f'<x:p q:paraId="{pid}"><x:r><x:t>{value}</x:t></x:r></x:p>'


def sections_and_fields(lib, env):
    original = source(para("11111111", "正文一") + para("22222222", "正文二"))
    head, foot = tree(text="首页 & 标题"), tree(text="页", page_number=True, total_pages=True)
    margins, border = tree(left_pt=43.5, top_pt=54), tree(width_pt=1.25, color="#12A3BC")
    with Book(lib, env, original) as doc, pinned(doc) as old:
        execute(doc, NOTE, Note(body=string("missing"), text=string("注")), 2001)
        execute(doc, TOC, Toc(bits=192, lo=5, hi=2), 1001)
        execute(doc, TOC, Toc(bits=64, lo=0), 1001)
        execute(doc, TOC, Toc(bits=4, position=string("middle")), 1001)
        execute(doc, TOC, Toc(bits=48, before=string("正文一"), after=string("正文二")), 1001)
        execute(doc, CONFIG, Section(bits=128, columns=0), 1001)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, CONFIG, Section(bits=513, kind=string("continuous"), action=2))
        execute(doc, CONFIG, Section(bits=926, action=1, paper=string("a4"), orientation=string("landscape"),
                                     margins=C.addressof(margins), borders=C.addressof(border), columns=2, start=9))
        execute(doc, HEADER_FOOTER, Header(bits=2, header=C.addressof(head)), 2005)
        execute(doc, HEADER_FOOTER, Header(bits=10, header=C.addressof(head), section=2), 2001)
        execute(doc, HEADER_FOOTER, Header(bits=31, kind=string("first"), header=C.addressof(head),
                                           footer=C.addressof(foot), section=1, first=2))
        execute(doc, HEADER_FOOTER, Header(bits=11, kind=string("even"), header=C.addressof(head), section=1))
        execute(doc, NOTE, Note(body=string("正文一"), text=string("脚注 <1>")))
        execute(doc, NOTE, Note(bits=1, kind=string("endnote"), body=string("正文二"), text=string("尾注")))
        for desc in ("一", "二"):
            execute(doc, CAPTION, Caption(bits=3, kind=string("Figure"), desc=string(desc)))
        execute(doc, CAPTION, Caption(bits=12, target=string("_RefCap1"), prefix=string("见")))
        execute(doc, MOVE, Move(bits=1, block=string("p:2"), anchor=string("22222222"), position=string("before")))
        execute(doc, TOC, Toc(bits=1217, title=string("目录"), lo=2, hi=5, update=2))
        execute(doc, BREAK, Break(bits=7, kind=string("column"), anchor=string("22222222"), position=string("after")))
        execute(doc, BREAK, Break())
        assert query(lib, old, LAYOUT, Layout())["total_sections"] == 1
        assert query(lib, old, FIELDS, Fields())["count"] == 0
        saved = doc.save()
    parts = reopen(lib, env, saved)
    assert all(parts[n] == data for n, data in read_zip(original).items()
               if n not in (MAIN, RELS, "[Content_Types].xml", "word/settings.xml"))
    body = ET.fromstring(parts[MAIN]).find(W + "body")
    first, final = list(body.iter(W + "sectPr"))
    assert body[-1] == final and first.find(W + "type").get(W + "val") == "continuous"
    i = next(i for i, p in enumerate(body) if p.get(PID) == "11111111")
    assert body[i+1].find("./" + W + "pPr/" + W + "sectPr") == first and body[i+2].get(PID) == "22222222"
    assert [b.get(W + "type") for b in body.iter(W + "br")] == ["column", "page"]
    assert [c.tag[len(W):] for c in final] == ["headerReference", "headerReference", "footerReference",
                                              "pgSz", "pgMar", "pgBorders", "pgNumType", "cols", "titlePg"]
    assert final.find(W + "pgBorders")[0].get(W + "sz") == "10"
    rels = {el.get("Id"): el for el in ET.fromstring(parts[RELS])}
    overrides = {el.get("PartName"): el.get("ContentType") for el in ET.fromstring(parts["[Content_Types].xml"])}
    for ref in list(final)[:3]:
        rel = rels[ref.get(RID)]
        kind = ref.tag[len(W):-9]
        path = "word/" + rel.get("Target")
        assert rel.get("Type") == OFFICE + "/" + kind and overrides["/" + path].endswith(kind + "+xml")
        story = ET.fromstring(parts[path])
        if kind == "header":
            assert text(story) == "首页 & 标题"
        else:
            assert [n.get(W + "instr") for n in story.iter(W + "fldSimple")] == ["PAGE", "NUMPAGES"]
    for note, value in (("footnote", "脚注 <1>"), ("endnote", "尾注")):
        key = next(r.get("Target") for r in rels.values() if r.get("Type") == OFFICE + "/" + note + "s")
        path = "word/" + key
        assert overrides["/" + path].endswith(note + "s+xml")
        ident = next(body.iter(W + note + "Reference")).get(W + "id")
        assert [text(n) for n in ET.fromstring(parts[path]) if n.get(W + "id") == ident] == [" " + value]
    settings = ET.fromstring(parts["word/settings.xml"])
    assert all(settings.find(W + k) is not None for k in ("evenAndOddHeaders", "updateFields"))
    with Book(lib, env, saved) as doc, pinned(doc) as view:
        fields = query(lib, view, FIELDS, Fields())["fields"]
        assert [f["field_type"] for f in fields] == ["TOC", "SEQ", "SEQ", "REF"], fields
        assert r'\o "2-5"' in fields[0]["instruction"]
        assert [f["cached_text"] for f in fields[1:3]] == ["1", "2"]
        v = query(lib, view, VALIDATE, Validate())
        assert v["valid"] and v["total_fields"] == 4, v
        data = query(lib, view, LAYOUT, Layout(bits=1, section=1))
        assert data["total_sections"] == 2 and data["section_count"] == 1 and data["even_and_odd_headers"]
        sec = data["sections"][0]
        assert sec["different_first_page"] and sec["page_number_start"] == 9 and sec["columns"]["count"] == 2
        assert sec["margins"]["left_twips"] == 870 and sec["page_borders"]["width_pt"] == 1.25
        size = sec["page_size"]
        assert (size["width_twips"], size["height_twips"], size["orientation"]) == (16838, 11906, "landscape")
        assert sec["footers"][0]["has_page_number_field"] and sec["footers"][0]["has_total_pages_field"]
        query(lib, view, LAYOUT, Layout(bits=1, section=2), expected=2001)
        assert "headers" not in query(lib, view, LAYOUT, Layout(bits=6, headers=1, theme=1))["sections"][0]


def run(path, cases):
    lib = C.CDLL(str(path.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    lib.openxml_cmd_exec.argtypes = [H, H, I, H, H, H]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, I, H, H, P, H]
    lib.openxml_result_as_value.restype = C.POINTER(Result)
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    for case in cases:
        case(lib, env)
    assert not lib.openxml_env_destroy(env)


def shared_stories(lib, env):
    # Different relationship IDs may point to the same part, or the second section can inherit it.
    for shared in (True, False):
        parts = read_zip(source(para("11111111", "a")))
        def ref(ident):
            return f'<x:footerReference xmlns:r="{OFFICE}" x:type="default" r:id="{ident}"/>'
        split = f'<x:p><x:pPr><x:sectPr>{ref("a")}</x:sectPr></x:pPr></x:p>'
        final = f'<x:sectPr>{ref("b") if shared else ""}</x:sectPr>'
        parts[MAIN] = parts[MAIN].replace(b"<x:sectPr/>", (split + final).encode())
        path = "word/footer1.xml"
        parts[path] = f'<x:ftr xmlns:x="{WORD}"><x:p><x:r><x:t>original</x:t></x:r></x:p></x:ftr>'.encode()
        parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(b"</Types>",
            b'<Override PartName="/word/footer1.xml" '
            b'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"/></Types>')
        for ident in ("ab" if shared else "a"):
            parts[RELS] = parts[RELS].replace(b"</Relationships>",
                f'<Relationship Id="{ident}" Type="{OFFICE}/footer" Target="footer1.xml"/></Relationships>'.encode())
        foot = tree(text="new", page_number=True)
        edit = Header(bits=12, footer=C.addressof(foot), section=0)
        with Book(lib, env, make(parts.items())) as doc, pinned(doc) as old:
            tx = H()
            assert not lib.openxml_tx_begin(doc.doc, None, C.byref(tx))
            execute(doc, HEADER_FOOTER, edit, tx=tx)
            lib.openxml_tx_release(tx)
            assert read_zip(doc.save()) == parts and doc.revision() == 0
            execute(doc, HEADER_FOOTER, edit)
            execute(doc, HEADER_FOOTER, Header(bits=44, footer=C.addressof(foot), section=0, clear=1))
            original = query(lib, old, LAYOUT, Layout())["sections"]
            assert original[1]["footers"][0]["inherited"] != shared
            assert all(s["footers"][0]["text"] == "original" for s in original)
            saved = doc.save()
        actual = reopen(lib, env, saved)
        assert actual[path] == parts[path]
        with Book(lib, env, saved) as doc, pinned(doc) as view:
            a, b = [s["footers"][0] for s in query(lib, view, LAYOUT, Layout())["sections"]]
            assert a["part_uri"] != b["part_uri"] and b["text"] == "original"
            assert a["text"].count("new") == 2 and a["has_page_number_field"] and "original" not in a["text"]


def watermarks(lib, env):
    settings = "word/settings.xml"
    parts = read_zip(source('<x:p><x:pPr><x:sectPr><x:titlePg/></x:sectPr></x:pPr></x:p>'))
    parts[settings] = f'<x:settings xmlns:x="{WORD}"><x:zoom x:percent="86"/><x:defaultTabStop x:val="550"/></x:settings>'.encode()
    if b"/settings\"" not in parts[RELS]:
        parts[RELS] = parts[RELS].replace(b"</Relationships>",
            f'<Relationship Id="set" Type="{OFFICE}/settings" Target="settings.xml"/></Relationships>'.encode())
        parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(b"</Types>",
            b'<Override PartName="/word/settings.xml" '
            b'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/></Types>')
    foot = tree(total_pages=True)
    parts["word/media/stamp.png"] = base64.b64decode(
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRZkAAAAASUVORK5CYII=")
    parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(b"</Types>",
        b'<Override PartName="/word/media/stamp.png" ContentType="image/png"/></Types>')
    with Book(lib, env, make(parts.items())) as doc:
        execute(doc, HEADER_FOOTER, Header(bits=13, kind=string("even"), footer=C.addressof(foot), section=1))
        execute(doc, WATERMARK, Watermark(bits=4, resource=string("word/media/unknown.png")), 2001)
        execute(doc, WATERMARK, Watermark(bits=49, text=string("内 & 部"), color=0x443322FF, opacity=40000))
        execute(doc, WATERMARK, Watermark(bits=4, resource=string("word/media/stamp.png")))
        saved = doc.save()
    actual = reopen(lib, env, saved)
    headers = [name for name in actual if name.startswith("word/header") and name.endswith(".xml")]
    assert len(headers) == 3, headers
    vml = "{urn:schemas-microsoft-com:vml}"
    for name in headers:
        hdr = ET.fromstring(actual[name])
        assert [n.get("string") for n in hdr.iter(vml + "textpath")] == ["内 & 部"]
        assert next(hdr.iter(vml + "shape")).get("fillcolor") == "#443322"
        rel = next(hdr.iter(vml + "imagedata")).get(RID)
        links = ET.fromstring(actual["word/_rels/" + name.split("/")[-1] + ".rels"])
        assert [e.get("Target") for e in links if e.get("Id") == rel] == ["/word/media/stamp.png"]
    with Book(lib, env, saved) as doc, pinned(doc) as view:
        data = query(lib, view, LAYOUT, Layout())
        assert data["zoom_percent"] == 86 and data["default_tab_stop_twips"] == 550
        assert data["even_and_odd_headers"] and data["sections"][0]["different_first_page"]
        assert all(len(s["headers"]) == 3 for s in data["sections"])


def bookmarks(lib, env):
    begin = '<x:bookmarkStart x:id="5" x:name="Alias"/>'
    end = '<x:bookmarkEnd x:id="5"/>'
    content = '<x:r><x:rPr><x:i/></x:rPr><x:t>甲</x:t></x:r><x:r><x:t>乙</x:t></x:r>'
    value = " e\u0301 & <甲> 😀 "
    for strict in (False, True):
        parts = read_zip(source(f'<x:p q:paraId="13334444">{begin}{content}{end}</x:p>'))
        ns = WORD
        if strict:
            ns = "http://purl.oclc.org/ooxml/wordprocessingml/main"
            parts[MAIN] = parts[MAIN].replace(WORD.encode(), ns.encode())
            parts["_rels/.rels"] = parts["_rels/.rels"].replace(OFFICE.encode(), b"http://purl.oclc.org/ooxml/officeDocument/relationships")
        with Book(lib, env, make(parts.items())) as doc, pinned(doc) as view:
            execute(doc, REPLACE, Replace(bits=1, name=string("alias"), text=string("bad"), case=2), 2001)
            execute(doc, REPLACE, Replace(name=string("alias"), text=string(value)))
            before = query(lib, view, LIST, Bookmarks())["bookmarks"][0]
            assert before["text"] == "甲乙" and before["id"] == "5" and before["writeable"]
            saved = doc.save()
        actual = reopen(lib, env, saved)
        p = ET.fromstring(actual[MAIN])[0][0]
        assert p[0].get("{" + ns + "}name") == "Alias" and p[-1].get("{" + ns + "}id") == "5"
        assert p[1][0][0].tag == "{" + ns + "}i" and p[1][1].text == value
        with Book(lib, env, saved) as doc, pinned(doc) as view:
            marks = query(lib, view, LIST, Bookmarks(bits=1, scope=string("body")))
            assert marks["count"] == 1 and marks["bookmarks"][0]["text"] == value
    for inner, name, bit, key in ((begin.replace('"/>', '" x:colFirst="0" x:colLast="2"/>'), "Alias", 16, "column"),
                                   (begin.replace("Alias", "_Private"), "_Private", 4, "internal")):
        data = source(f"<x:p>{inner}{content}{end}</x:p>")
        with Book(lib, env, data) as doc:
            execute(doc, REPLACE, Replace(name=string(name), text=string("no")), 2005)
            execute(doc, REPLACE, Replace(bits=bit, name=string(name), text=string("yes"), **{key: 2}))
            assert ET.fromstring(reopen(lib, env, doc.save())[MAIN])[0][0][0].attrib == ET.fromstring(read_zip(data)[MAIN])[0][0][0].attrib
    for body in (begin + content, begin + content + "</x:p><x:p>" + end,
                 begin + content + end + begin.replace('"5"', '"6"') + end.replace('"5"', '"6"')):
        data = source(f"<x:p>{body}</x:p>")
        with Book(lib, env, data) as doc:
            execute(doc, REPLACE, Replace(name=string("alias"), text=string("no")), 2005)
            assert read_zip(doc.save()) == read_zip(data)


def rename(old, new, text=None):
    return Replace(bits=64 | 128 | 256, name=string(old), new_name=string(new),
                   text=string(text or ""), keep_text=2 if text is None else 1, update_references=2)


def reference_instructions(lib, env):
    # Each case goes through evaluation, a single retarget, batch rename and validation.
    cases = [
        (r'REF Old \r \h', '1.2'),
        ('ref&#13;&#10;&quot;Old&quot;&#9;\\N&#10;\\h', '3'),
        (r'REF Old\w\h', '4.5'),
        (r'REF Old \h', 'Body'),
        (r'REF Old \* &quot;\r &quot;', 'Body'),
        (r'REF Old \next', 'Body'),
        (r'PAGEREF &quot;Old&quot; \h', '9'),
        (r'NOTEREF&#9;Old \h', 'ii'),
        (r'HYPERLINK \o &quot;tooltip \l text&quot; \L&#10;&quot;Old&quot;', 'Link'),
    ]
    marks = ('<x:p><x:bookmarkStart x:id="1" x:name="Old"/><x:r><x:t>Body</x:t></x:r>'
             '<x:bookmarkEnd x:id="1"/><x:bookmarkStart x:id="2" x:name="Other"/>'
             '<x:r><x:t>Body</x:t></x:r><x:bookmarkEnd x:id="2"/></x:p>')
    fields = ''.join(f'<x:fldSimple w:instr="foreign" x:instr=" {code} " w:dirty="keep" x:dirty="true">'
                     f'<x:r><x:t>{"stale" if cache == "Body" else cache}</x:t></x:r></x:fldSimple>'
                     for code, cache in cases)
    external = (r'<x:fldSimple x:instr="HYPERLINK &quot;https://example.test/a\l&quot; \L Other">'
                r'<x:r><x:t>External</x:t></x:r></x:fldSimple>')
    original = source(marks + f'<x:p>{fields}{external}</x:p>')
    expected = [el.get(W+"instr") for el in ET.fromstring(read_zip(original)[MAIN]).iter(W+"fldSimple")]
    with Book(lib, env, original) as doc:
        execute(doc, UPDATE_FIELD, UpdateField(bits=32, field_id=string("f:0"), evaluate=2), changed=0)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, UPDATE_FIELD, UpdateField(bits=32, field_id=string("all"), evaluate=2), changed=3)
        with pinned(doc) as view:
            data = query(lib, view, FIELDS, Fields(), doc.revision())["fields"]
            assert [f["cached_text"] for f in data] == [cache for _, cache in cases] + ["External"]
            assert data[1]["field_type"] == "REF"
            assert query(lib, view, VALIDATE, Validate(), doc.revision())["valid"]
        for i in range(len(cases)):
            execute(doc, UPDATE_FIELD, UpdateField(bits=1, field_id=string(f"f:{i}"), target=string("Other")))
        execute(doc, REPLACE, rename("Other", "New"), changed=1 + len(cases))
        saved = doc.save()
    root = ET.fromstring(reopen(lib, env, saved)[MAIN])
    updated = list(root.iter(W+"fldSimple"))
    assert updated[-1].get(W+"instr") == expected[-1]
    for field, code in zip(updated[:-1], expected[:-1], strict=True):
        assert field.get(W+"instr") == code.replace("Old", "New")
        assert field.get("{urn:unrelated}instr") == "foreign"
        assert field.get("{urn:unrelated}dirty") == "keep" and W+"dirty" not in field.attrib
    with Book(lib, env, saved) as doc, pinned(doc) as view:
        assert query(lib, view, VALIDATE, Validate())["valid"]
        assert [f["cached_text"] for f in query(lib, view, FIELDS, Fields())["fields"]] == [c for _, c in cases] + ["External"]


def bookmark_reference_batch(lib, env):
    marks = ('<x:p><x:bookmarkStart x:id="1" x:name="A"/><x:r><x:t>one</x:t></x:r></x:p>'
             '<x:p><x:r><x:t>two</x:t></x:r><x:bookmarkEnd x:id="1"/>'
             '<x:bookmarkStart x:id="2" x:name="Bravo"/><x:r><x:rPr><x:b/></x:rPr><x:t>old</x:t></x:r>'
             '<x:bookmarkEnd x:id="2"/></x:p>')
    link = '<x:p><x:hyperlink w:anchor="A" x:anchor="a"><x:r><x:t>link</x:t></x:r></x:hyperlink></x:p>'
    split = (r'<x:p><x:r><x:fldChar x:fldCharType="begin"/></x:r><x:r><x:instrText> rE</x:instrText></x:r>'
             r'<x:r><x:instrText>F&#13;&#10;"Br</x:instrText></x:r><x:r><x:instrText/></x:r>'
             r'<x:r><x:instrText>avo" \</x:instrText></x:r><x:r><x:instrText>w \h </x:instrText></x:r>'
             r'<x:r><x:fldChar x:fldCharType="separate"/></x:r><x:r><x:rPr><x:i/></x:rPr><x:t>2.3</x:t></x:r>'
             r'<x:r><x:fldChar x:fldCharType="end"/></x:r></x:p>')
    refs = ''.join(f'<x:p><x:fldSimple x:instr="REF A"><x:r><x:t>{i}</x:t></x:r></x:fldSimple></x:p>'
                   for i in range(200))
    original = source(link + split + marks + refs)
    with Book(lib, env, original) as doc, pinned(doc) as old:
        execute(doc, UPDATE_FIELD, UpdateField(bits=32, field_id=string("f:0"), evaluate=2), changed=0)
        execute(doc, REPLACE, rename("A", "Bravo"), 2005)
        tx, generation = H(), U()
        lib.openxml_tx_publish.argtypes = [H, U]
        assert not lib.openxml_tx_begin(doc.doc, None, C.byref(tx))
        try:
            execute(doc, REPLACE, rename("a", "First"), tx=tx)
            execute(doc, REPLACE, rename("Bravo", "新名称", "new & text"), tx=tx)
            assert not lib.openxml_tx_prepare(tx, C.byref(generation), None)
            assert not lib.openxml_tx_publish(tx, generation)
        finally:
            lib.openxml_tx_release(tx)
        assert doc.revision() == 1
        assert [b["name"] for b in query(lib, old, LIST, Bookmarks())["bookmarks"]] == ["A", "Bravo"]
        saved = doc.save()
    root = ET.fromstring(reopen(lib, env, saved)[MAIN])
    assert [n.get(W+"name") for n in root.iter(W+"bookmarkStart")] == ["First", "新名称"]
    assert [n.get(W+"instr") for n in root.iter(W+"fldSimple")] == ["REF First"] * 200
    anchor = next(root.iter(W+"hyperlink"))
    assert anchor.get(W+"anchor") == "First" and anchor.get("{urn:unrelated}anchor") == "A"
    pieces = list(root.iter(W+"instrText"))
    assert len(pieces) == 5 and ''.join(p.text or "" for p in pieces) == ' rEF\r\n"新名称" \\w \\h '
    assert next(root.iter(W+"i")) is not None and next(root.iter(W+"b")) is not None
    assert [n.text for n in root.iter(W+"t")][:5] == ["link", "2.3", "one", "two", "new & text"]
    with Book(lib, env, saved) as doc, pinned(doc) as view:
        assert query(lib, view, VALIDATE, Validate(bits=1, stale=1))["valid"]
        execute(doc, UPDATE_FIELD, UpdateField(bits=1, field_id=string("f:0"), target=string("First")))
        with pinned(doc) as after:
            f = query(lib, after, FIELDS, Fields(), doc.revision())["fields"][0]
            assert f["instruction"] == 'rEF\r\n"First" \\w \\h' and f["cached_text"] == "2.3"


def bookmark_reference_conflicts(lib, env):
    prefix = ('<x:p><x:bookmarkStart x:id="1" x:name="Mark"/><x:r><x:t>old</x:t></x:r>'
              '<x:bookmarkEnd x:id="1"/><x:hyperlink x:anchor="Mark"><x:r><x:t>link</x:t></x:r></x:hyperlink>'
              '<x:fldSimple x:instr="REF Mark"><x:r><x:t>old</x:t></x:r></x:fldSimple></x:p>')
    begin = '<x:r><x:fldChar x:fldCharType="begin"/></x:r><x:r><x:instrText>REF Mark</x:instrText></x:r>'
    end = '<x:r><x:fldChar x:fldCharType="end"/></x:r>'
    for blocked in ('<x:fldSimple x:instr="PAGEREF Mark" x:fldLock="on"/>',
                    '<x:fldSimple x:instr="IF"><x:fldSimple x:instr="NOTEREF Mark"/></x:fldSimple>',
                    begin + '</x:p><x:p>' + end, begin):
        original = source(prefix + '<x:p>' + blocked + '</x:p>')
        with Book(lib, env, original) as doc:
            execute(doc, REPLACE, rename("Mark", "New", "changed"), 2005)
            assert read_zip(doc.save()) == read_zip(original) and doc.revision() == 0


def blocks_and_properties(lib, env):
    ids = ["11111111", "22222222", "33333333"]
    a, b, c = map(string, ids)
    original = source("".join(para(pid, v) for pid, v in zip(ids, "ABC")) +
                      "<x:tbl><x:tr><x:tc>" + para("44444444", "cell") + "</x:tc></x:tr></x:tbl>")
    with Book(lib, env, original) as doc:
        execute(doc, MOVE, Move(block=a, anchor=string("missing")), 2001)
        execute(doc, MOVE, Move(block=a, anchor=a), 1001)
        execute(doc, MOVE, Move(block=a, anchor=string("p:0")), 1001)
        cell = string("44444444")
        execute(doc, MOVE, Move(block=cell, anchor=b), 2005)
        execute(doc, DELETE, Delete(bits=1, block=cell), 2005)
        duplicates = (String * 2)(a, a)
        execute(doc, DELETE, Delete(bits=2, blocks=Slice(C.cast(duplicates, H), 2, C.sizeof(String))), 2005)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, MOVE, Move(block=a, anchor=b))
        assert [p.get(PID) for p in ET.fromstring(read_zip(doc.save())[MAIN])[0][:3]] == [ids[1], ids[0], ids[2]]
        execute(doc, DELETE, Delete(bits=1, block=c))
        extent = tree(start=ids[1], end=ids[0])
        execute(doc, DELETE, Delete(bits=4, span=C.addressof(extent)), changed=2)
        key = string("项目 & ID")
        for kind, data in ((3, 105), (5, 1)):
            node = Node(parent=2**32-1, kind=kind, integer=data)
            val = Tree(C.sizeof(Tree), 0, 0, 0, Slice(C.addressof(node), 1, C.sizeof(Node)), String())
            execute(doc, PROPERTY, Property(bits=1, name=key, value=C.addressof(val)))
        parts = reopen(lib, env, doc.save())
        assert text(ET.fromstring(parts[MAIN])) == "cell"
        prop, = ET.fromstring(parts["docProps/custom.xml"])
        assert prop.get("name") == "项目 & ID" and prop.get("pid") == "2"
        assert prop[0].tag.endswith("}bool") and prop[0].text == "true"
        assert [r.get("Target") for r in ET.fromstring(parts["_rels/.rels"])
                if r.get("Type") == OFFICE + "/custom-properties"] == ["docProps/custom.xml"]
    with Book(lib, env, original) as doc:
        execute(doc, DELETE, Delete(bits=25, block=a, author=string("审阅"), track=2))
        parts = reopen(lib, env, doc.save())
        p = ET.fromstring(parts[MAIN])[0][0]
        assert p.find(W + "del").get(W + "author") == "审阅" and next(p.iter(W + "delText")).text == "A"
        mark = p.find(f"./{W}pPr/{W}rPr/{W}del")
        assert mark.get(W + "author") == "审阅" and mark.get(W + "id") != p.find(W + "del").get(W + "id")
        assert ET.fromstring(parts["word/settings.xml"]).find(W + "trackRevisions") is not None


def import_and_replay(lib, env):
    original = source(para("11111111", "A"))
    extra = source(para("11111111", "e\u0301文").replace("<x:p ", '<x:p w:paraId="unrelated" ') + "<x:tbl><x:tr><x:tc>" + para("22222222", "cell") + "</x:tc></x:tr></x:tbl>")
    buf = C.create_string_buffer(extra)
    req = Merge(bits=13, data=Slice(C.addressof(buf), len(extra), 1), anchor=string("11111111"), position=string("before"))
    assert not lib.openxml_env_record(env, 1)
    with Book(lib, env, original) as doc:
        execute(doc, MERGE, req, changed=2)
        with TemporaryDirectory() as folder:
            docx = Path(folder, "资料-e\u0301.docx")
            docx.write_bytes(extra)
            execute(doc, MERGE, Merge(bits=18, path=string(str(docx)), page=2), changed=2)
        margin = tree(left_pt=55)
        execute(doc, CONFIG, Section(bits=10, paper=string("letter"), margins=C.addressof(margin)))
        buf[0] = b"!"
        parts = reopen(lib, env, doc.save())
        body = ET.fromstring(parts[MAIN])[0]
        assert text(body) == "e\u0301文cellAe\u0301文cell"
        assert body[0].get("{urn:unrelated}paraId") == "unrelated"
        # Both imports, the existing paragraph and the page break have independent identities.
        ids = [p.get(PID) for p in body.iter(W + "p")]
        assert all(ids) and len(set(ids)) == len(ids) == 6
        assert body[-1].tag == W + "sectPr" and next(body.iter(W + "br")).get(W + "type") == "page"
        replay = H()
        assert not lib.openxml_doc_replay(doc.doc, C.byref(replay))
        duplicate = Book.__new__(Book)
        duplicate.lib, duplicate.doc = lib, replay
        with duplicate:
            assert read_zip(duplicate.save()) == parts
    assert not lib.openxml_env_record(env, 0)


def rollback(lib, env):
    data = source(para("11111111", "A"))
    with Book(lib, env, data) as doc:
        invalid = tree(text="ok", page_numbers=True)
        execute(doc, HEADER_FOOTER, Header(bits=2, header=C.addressof(invalid)), 1001)
        execute(doc, CONFIG, Section(bits=34, paper=string("A4"), width=500), 1001)
        execute(doc, BREAK, Break(bits=1, kind=string("unknown")), 1001)
        req = Section(size=C.sizeof(Section), bits=128, columns=3)
        handle, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(handle))
        assert not lib.openxml_cancel_request(handle)
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, CONFIG, C.byref(req),
                                                   C.byref(receipt), None, handle) == 4001
        finally:
            lib.openxml_cancel_release(handle)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(data)
        execute(doc, CONFIG, req)
        with pinned(doc) as view:
            assert query(lib, view, LAYOUT, Layout(), revision=1)["sections"][0]["columns"]["count"] == 3


if __name__ == "__main__":
    run(Path(sys.argv[1]), [sections_and_fields, shared_stories, watermarks, bookmarks,
                            reference_instructions, bookmark_reference_batch, bookmark_reference_conflicts,
                            blocks_and_properties, import_and_replay, rollback])
