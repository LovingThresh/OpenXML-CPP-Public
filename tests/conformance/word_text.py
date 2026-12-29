"""Exercise C ABI edits on real ZIP parts and independently inspect the saved WordprocessingML."""
import ctypes as C
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

from flat_opc import H, P, U, read_zip
from leases import String
from sheet_matrix import Book, Node, Slice, Tree, string
from transactions import WORD
from vectors import make

MAIN = "word/document.xml"
W = "{" + WORD + "}"
W14 = "http://schemas.microsoft.com/office/word/2010/wordml"
PID = "{" + W14 + "}paraId"
SPACE = "{http://www.w3.org/XML/1998/namespace}space"
REPLACE, BOX, SPLIT = 0x01020004, 0x0102000B, 0x01070003
I, B = C.c_uint32, C.c_uint8
HEADER = [("size", I), ("flags", I), ("bits", U), ("bits_hi", U)]
HEADER3 = HEADER + [("bits_hi2", U)]


class Replace(C.Structure):
    _fields_ = HEADER + [("occurrence", H), ("block", String), ("hash", String), ("old", String),
                         ("new", String), ("author", String), ("count", I), ("cap", I),
                         ("case", B), ("escapes", B), ("track", B)]


class Textbox(C.Structure):
    _fields_ = HEADER + [("shape", String), ("old", String), ("new", String), ("case", B)]


class Split(C.Structure):
    _fields_ = HEADER + [("block", String), ("policy", String), ("style", String), ("format", H),
                         ("prepend", H), ("hash", String), ("index", I)]


class Edit(C.Structure):
    _fields_ = [("revision", U), ("changed", I), ("reserved", I)]


def source(body, header=False):
    parts = read_zip((Path(__file__).resolve().parents[1] / "fixtures/compatibility/baseline.docx").read_bytes())
    section = "<x:sectPr/>"
    if header:
        rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
        section = f'<x:sectPr><x:headerReference xmlns:r="{rel}" x:type="default" r:id="rh"/></x:sectPr>'
        parts["word/header1.xml"] = f'<x:hdr xmlns:x="{WORD}"><x:p><x:r><x:t>DRAFT</x:t></x:r></x:p></x:hdr>'.encode()
        path = "word/_rels/document.xml.rels"
        parts[path] = parts[path].replace(b"</Relationships>",
            f'<Relationship Id="rh" Type="{rel}/header" Target="header1.xml"/></Relationships>'.encode())
        parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(b"</Types>",
            b'<Override PartName="/word/header1.xml" '
            b'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/></Types>')
    parts[MAIN] = (f'<x:document xmlns:x="{WORD}" xmlns:q="{W14}" xmlns:v="urn:schemas-microsoft-com:vml" '
                   'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" '
                   'xmlns:wps="http://schemas.microsoft.com/office/word/2010/wordprocessingShape" '
                   f'xmlns:w="urn:unrelated"><x:body>{body}{section}</x:body></x:document>').encode()
    return make(parts.items())


def execute(doc, op, req, expected=0, changed=1, tx=None):
    req.size = C.sizeof(req)
    before = doc.revision()
    receipt = Edit()
    code = doc.lib.openxml_cmd_exec(doc.doc, tx, op, C.byref(req), C.byref(receipt), None)
    assert code == expected, (hex(op), code, expected)
    if not tx:
        assert doc.revision() == before + int(not code and changed > 0)
        if not code:
            assert (receipt.changed, receipt.revision) == (changed, doc.revision())


def check_roundtrip(lib, env, original, saved):
    parts = read_zip(saved)
    with Book(lib, env, saved) as reopened:
        assert read_zip(reopened.save()) == parts
    before = read_zip(original)
    assert parts.keys() == before.keys()
    assert all(parts[name] == before[name] for name in before if name != MAIN)
    return ET.fromstring(parts[MAIN]).find(W + "body")


def remove_across_runs(lib, env):
    for props in ("", "<x:rPr><x:b/></x:rPr>"):
        pair = f"<x:r><x:t>a甲</x:t></x:r><x:r>{props}<x:t>乙b</x:t></x:r>"
        data = source("<x:p>" + pair * 3 + "</x:p>")
        with Book(lib, env, data) as doc:
            execute(doc, REPLACE, Replace(bits=40, old=string("甲乙"), new=string(""), count=3), changed=3)
            body = check_roundtrip(lib, env, data, doc.save())
            assert "".join(t.text or "" for t in body.iter(W + "t")) == "ababab"
            assert len(list(body.iter(W + "b"))) == (3 if props else 0)


def cross_run_and_split(lib, env):
    data = source('<x:p q:paraId="40000001"><x:pPr><x:jc x:val="right"/><x:sectPr/></x:pPr>'
                  '<x:bookmarkStart x:id="7" x:name="mark"/><x:commentRangeStart x:id="9"/>'
                  '<x:r><x:rPr><x:b/></x:rPr><x:t>前😀 金</x:t></x:r>'
                  '<x:r><x:rPr><x:i/></x:rPr><x:t>额 后</x:t><x:br/><x:t>尾</x:t></x:r>'
                  '<x:commentRangeEnd x:id="9"/><x:bookmarkEnd x:id="7"/></x:p>'
                  '<x:p q:paraId="40000002"><x:r><x:t>金额</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        edit = Replace(bits=42, block=string("40000001"), old=string("金额"), new=string("款项 & "), count=2)
        execute(doc, REPLACE, edit, 2005)
        assert read_zip(doc.save()) == read_zip(data)
        edit.count = 1
        execute(doc, REPLACE, edit)
        split = Split(bits=34, block=edit.block, style=string("Heading2"), index=1)
        execute(doc, SPLIT, split, 2001)
        split.index = 0
        execute(doc, SPLIT, split)
        saved = doc.save()
    body = check_roundtrip(lib, env, data, saved)
    first, second, last = body.findall(W + "p")
    assert [first.get(PID), last.get(PID)] == ["40000001", "40000002"]
    assert second.get(PID) and second.get(PID) not in ("40000001", "40000002")
    assert first.find("{*}pPr/{*}sectPr") is not None and second.find("{*}pPr/{*}sectPr") is None
    assert second.find("{*}pPr/{*}pStyle").get(W + "val") == "Heading2"
    assert second.find("{*}pPr/{*}jc").get(W + "val") == "right"
    assert [t.text for t in body.iter(W + "t")] == ["前😀 款项 & ", " 后", "尾", "金额"]
    assert [t.get(SPACE) for t in first.iter(W + "t")] == ["preserve", "preserve"]
    assert [r[0][0].tag for r in body.iter(W + "r") if r[0].tag == W + "rPr"] == [W+"b", W+"i", W+"i"]
    assert not list(body.iter(W+"br"))
    for kind, key in [("bookmark", "7"), ("commentRange", "9")]:
        assert first.find(W + kind + "Start").get(W + "id") == second.find(W + kind + "End").get(W + "id") == key
        assert len(list(body.iter(W + kind + "End"))) == 1


def textbox_isolation(lib, env):
    def box(identifier, text):
        return (f'<x:r><x:pict><v:shape id="{identifier}"><v:textbox><x:txbxContent><x:p>{text}</x:p>'
                '</x:txbxContent></v:textbox></v:shape></x:pict></x:r>')

    txt = '<x:r><x:t>目标</x:t></x:r>'
    nested = box("inner", txt)
    sibling = box("other", txt)
    drawing = ('<x:r><x:drawing><wp:inline><wp:docPr id="24" name="Label"/><wps:txbx><x:txbxContent>'
               '<x:p><x:r><x:t>目</x:t></x:r><x:r><x:t>标!</x:t></x:r></x:p>'
               '</x:txbxContent></wps:txbx></wp:inline></x:drawing></x:r>')
    data = source('<x:p>' + txt + box("outer", txt + nested) + sibling + drawing + '</x:p>')
    with Book(lib, env, data) as doc:
        edit = Textbox(shape=string("missing"), old=string("目标"), new=string("🧾"))
        execute(doc, BOX, edit, 2001)
        assert read_zip(doc.save()) == read_zip(data)
        edit.shape = string("outer")
        execute(doc, BOX, edit)
        edit.shape, edit.new = string("24"), string("确认")
        execute(doc, BOX, edit)
        saved = doc.save()
    body = check_roundtrip(lib, env, data, saved)
    xml = read_zip(saved)[MAIN]
    assert nested.encode() in xml and sibling.encode() in xml
    assert "".join(t.text or "" for t in body.iter(W + "t")) == "目标🧾目标目标确认!"
    duplicate = source("<x:p>" + sibling + sibling + "</x:p>")
    with Book(lib, env, duplicate) as doc:
        edit.shape = string("other")
        execute(doc, BOX, edit, 2005)
        assert read_zip(doc.save()) == read_zip(duplicate)


class Format(C.Structure):
    _fields_ = HEADER3 + [("occurrence", H), ("block", String), ("hash", String), ("format", H),
                          ("paragraph", H), ("attributes", String * 7), ("color", I), ("size_pt", C.c_int32),
                          ("spacing", C.c_int32), ("num", I), ("level", I), ("case", B), ("bold", B),
                          ("italic", B), ("strike", B), ("hidden", B), ("page", B), ("suppress", B)]


def tree(**fields):
    nodes, pool = [Node(parent=2**32-1)], b""
    for key, value in fields.items():
        item = Node(key=len(pool), key_len=len(key))
        pool += key.encode()
        if isinstance(value, str):
            text = value.encode()
            item.kind, item.text, item.text_len = 2, len(pool), len(text)
            pool += text
        elif isinstance(value, float):
            item.kind, item.number = 4, value
        else:
            item.kind, item.integer = 5 if isinstance(value, bool) else 3, value
        nodes.append(item)
    data = (Node * len(nodes))(*nodes)
    return Tree(C.sizeof(Tree), 0, 0, 0, Slice(C.cast(data, H), len(data), C.sizeof(Node)), String(pool, len(pool), 0))


def selected(doc, fields, error=0, *, fmt=None, new="FINAL", page=False, track=False):
    selector = tree(**fields)
    if fmt is not None:
        patch = tree(**fmt)
        req = Format(bits=1 | int(page) << 21, occurrence=C.addressof(selector),
                     format=C.addressof(patch), page=2 if page else 0)
        execute(doc, 0x01020005, req, error)
    else:
        req = Replace(bits=1 | int(track) << 9, occurrence=C.addressof(selector),
                      new=string(new), track=2 if track else 0)
        execute(doc, REPLACE, req, error)


def text(node):
    return "".join(n.text or "" for n in node.iter(W + "t"))


def second_occurrence(lib, env):
    data = source('<x:p><x:r><x:rPr><x:b/></x:rPr><x:t>A DRAFT B DR</x:t></x:r>'
                  '<x:r><x:rPr><x:i/></x:rPr><x:t xml:space="preserve">AFT C </x:t></x:r></x:p>'
                  '<x:p><x:r><x:t>DRAFT</x:t></x:r></x:p>', header=True)
    for fmt in (None, {"color": "AA0011"}):
        with Book(lib, env, data) as doc:
            selected(doc, dict(text="DRAFT", occurrence=2), fmt=fmt, page=bool(fmt))
            first, second = check_roundtrip(lib, env, data, doc.save()).findall(W+"p")
        assert text(second) == "DRAFT" and second.find(".//{*}color") is None and second.find("{*}pPr") is None
        runs = first.findall(W+"r")
        if fmt:
            assert [text(r) for r in runs] == ["A DRAFT B ", "DR", "AFT", " C "]
            assert first[0].tag == W+"pPr" and first[0].find(W+"pageBreakBefore") is not None
            assert [r[0][0].tag for r in runs] == [W+"b", W+"b", W+"i", W+"i"]
            assert [r.find("{*}rPr/{*}color") is not None for r in runs] == [False, True, True, False]
            assert [c.get(W+"val") for c in first.iter(W+"color")] == ["AA0011", "AA0011"]
        else:
            assert [text(r) for r in runs] == ["A DRAFT B FINAL", " C "]
            assert [r[0][0].tag for r in runs] == [W+"b", W+"i"]
        assert runs[-1].find(W+"t").get(SPACE) == "preserve"
    with Book(lib, env, data) as doc:
        req = Replace(bits=8, old=string("draft"), new=string("DONE"))
        execute(doc, REPLACE, req, changed=0)
        req.bits, req.case, req.cap = 200, 1, 2
        execute(doc, REPLACE, req, changed=2)
        first, second = check_roundtrip(lib, env, data, doc.save()).findall(W+"p")
        assert [text(r) for r in first.findall(W+"r")] == ["A DONE B DONE", " C "]
        assert first[1][0][0].tag == W+"i" and text(second) == "DRAFT"


def protected_ranges(lib, env):
    literal = '<x:r><x:t>DRAFT</x:t></x:r>'
    protected = [
        f'<x:ins x:id="5" x:author="A">{literal}</x:ins>',
        f'<x:sdt><x:sdtContent>{literal}</x:sdtContent></x:sdt>',
        f'<x:hyperlink x:anchor="a">{literal}</x:hyperlink>',
        '<x:r><x:fldChar x:fldCharType="begin"/></x:r><x:r><x:instrText>DATE</x:instrText></x:r>'
        f'<x:r><x:fldChar x:fldCharType="separate"/></x:r>{literal}<x:r><x:fldChar x:fldCharType="end"/></x:r>',
        '<x:r><x:t>DR</x:t></x:r><x:commentRangeStart x:id="2"/><x:r><x:t>AFT</x:t></x:r>'
        '<x:commentRangeEnd x:id="2"/>',
    ]
    for markup in protected:
        data = source(f"<x:p>{markup}</x:p><x:p>{literal}</x:p>")
        with Book(lib, env, data) as doc:
            for fmt in (None, {"bold": True}):
                selected(doc, dict(text="DRAFT", occurrence=1), 2005, fmt=fmt)
                assert read_zip(doc.save()) == read_zip(data)
            selected(doc, dict(text="DRAFT", occurrence=2))
            saved = doc.save()
        assert markup.encode() in read_zip(saved)[MAIN]
        assert [text(p) for p in check_roundtrip(lib, env, data, saved).findall(W+"p")] == ["DRAFT", "FINAL"]


def same_run(lib, env):
    data = source('<x:p><x:r x:rsidR="12345678"><x:t>前</x:t><x:t>beforeX</x:t><x:t>Yafter</x:t>'
                  '<x:tab/><x:t>尾</x:t><x:footnoteReference x:id="8"/></x:r></x:p>')
    with Book(lib, env, data) as doc:
        selected(doc, dict(text="XY", occurrence=1), fmt={"bold": True})
        body = check_roundtrip(lib, env, data, doc.save())
        runs = body.findall("{*}p/{*}r")
        assert [text(r) for r in runs] == ["前before", "XY", "after尾"]
        assert [r.find("{*}rPr/{*}b") is not None for r in runs] == [False, True, False]
        assert all(r.get(W+"rsidR") == "12345678" for r in runs)
        assert len(list(body.iter(W+"tab"))) == 1 and runs[1][0].tag == W+"rPr"
        selected(doc, dict(text="尾"), fmt={"italic": True})
        body = check_roundtrip(lib, env, data, doc.save())
        assert len(list(body.iter(W+"footnoteReference"))) == 1


def tracked_replacement(lib, env):
    data = source('<x:p><x:r><x:rPr><x:b/></x:rPr><x:t>A DRAFT B DRAFT C</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        req = Replace(bits=520, old=string("absent"), new=string("none"), track=2)
        execute(doc, REPLACE, req, changed=0)
        assert read_zip(doc.save()) == read_zip(data)
        selected(doc, dict(text="DRAFT", occurrence=2), track=True)
        saved = doc.save()
    with Book(lib, env, saved) as reopened:
        parts = read_zip(reopened.save())
    assert ET.fromstring(parts["word/settings.xml"]).find(W+"trackRevisions") is not None
    first = ET.fromstring(parts[MAIN]).find("{*}body/{*}p")
    assert "".join(text(r) for r in first.findall(W+"r")) == "A DRAFT B  C"
    assert first.find("{*}del/{*}r/{*}delText").text == "DRAFT"
    assert text(first.find(W+"ins")) == "FINAL" and first.find("{*}ins/{*}r/{*}rPr/{*}b") is not None
    changes = [first.find(W+kind) for kind in ("ins", "del")]
    assert len({n.get(W+"id") for n in changes}) == 2
    assert all(n.get(W+"date").endswith("Z") and n.get(W+"author") for n in changes)
    for replacement in ("", "FINAL"):
        with Book(lib, env, data) as doc:
            req.old, req.new = string("DRAFT"), string(replacement)
            execute(doc, REPLACE, req, changed=2)
            root = ET.fromstring(read_zip(doc.save())[MAIN])
            assert [n.text for n in root.iter(W+"delText")] == ["DRAFT", "DRAFT"]
            assert len(list(root.iter(W+"ins"))) == (2 if replacement else 0)


def table_order(lib, env):
    single = '<x:p><x:r><x:t>金额</x:t></x:r></x:p>'
    data = source(single + '<x:tbl><x:tr><x:tc>' + single + '</x:tc><x:tc>'
                  '<x:p><x:r><x:t>应付金额合计</x:t></x:r></x:p></x:tc></x:tr></x:tbl>' + single)
    with Book(lib, env, data) as doc:
        selected(doc, dict(text="金额", occurrence=3), new="款项")
        selected(doc, dict(text="款项"), fmt={"bold": True})
        body = check_roundtrip(lib, env, data, doc.save())
    assert [text(p) for p in body.findall(W+"p")] == ["金额", "金额"]
    cells = list(body.iter(W+"tc"))
    assert [text(c) for c in cells] == ["金额", "应付款项合计"]
    assert [text(r) for r in cells[1].iter(W+"r") if r.find("{*}rPr/{*}b") is not None] == ["款项"]


def rejection_matrix(lib, env):
    data = source('<x:p><x:r><x:t>A DRAFT B DR</x:t></x:r><x:r><x:t>AFT C </x:t></x:r></x:p>'
                  '<x:p><x:r><x:t>DRAFT</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        for fmt in (None, {"bold": True}):
            for fields in [
                *[dict(text="DRAFT", occurrence=n) for n in (0, -1, True, 1.0)],
                dict(text="", occurrence=2), dict(text="DRAFT", occurrence=2, match_case=0),
                dict(text="DRAFT", occurence=1),
            ]:
                selected(doc, fields, 1001, fmt=fmt)
            selected(doc, dict(text="DRAFT"), 2005, fmt=fmt)
            selected(doc, dict(text="DRAFT", occurrence=4), 2001, fmt=fmt)
            selected(doc, dict(text="absent", occurrence=2), 2001, fmt=fmt)
            selector, patch = tree(text="DRAFT", occurrence=2), tree(bold=True)
            for bits, pointer in [(0, None), (1, None), (3, C.addressof(selector))]:
                args = dict(bits=bits, occurrence=pointer, block=string("p:0"))
                if fmt:
                    execute(doc, 0x01020005, Format(**args, format=C.addressof(patch)), 1001)
                else:
                    execute(doc, REPLACE, Replace(**args, new=string("wrong")), 1001)
        execute(doc, REPLACE, Replace(bits=72, old=string("DRAFT"), new=string("wrong")), 1001)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(data)


def split_policy_and_controls(lib, env):
    data = source('<x:p><x:bookmarkStart x:id="3" x:name="contract"/><x:r><x:t>前</x:t><x:cr/>'
                  '<x:t>DRAFT</x:t></x:r><x:bookmarkEnd x:id="3"/></x:p>')
    with Book(lib, env, data) as doc:
        req = Split(bits=1, block=string("p:0"), policy=string("unknown"))
        execute(doc, SPLIT, req, 1001)
        req.policy = string("clamp_to_first")
        execute(doc, SPLIT, req)
        edit = Replace(bits=264, old=string("DRAFT"), new=string(r"A\tB\nC"), escapes=2)
        execute(doc, REPLACE, edit)
        first, second = check_roundtrip(lib, env, data, doc.save()).findall(W+"p")
    assert text(first) == "前" and first[-1].tag == W+"bookmarkEnd"
    assert second.find(W+"bookmarkEnd") is None
    assert [c.tag for c in second.find(W+"r")] == [W+"t", W+"tab", W+"t", W+"br", W+"t"]
    assert text(second) == "ABC"


def textbox_formatting(lib, env):
    drawing = ('<x:r><x:drawing><wp:inline><wp:extent cx="32000" cy="16000"/>'
               '<wp:docPr id="28" name="TextOccurrenceBox"/><wps:txbx><x:txbxContent>'
               '<x:p><x:r><x:t xml:space="preserve">Alpha </x:t></x:r>'
               '<x:r><x:rPr><x:b/><x:color x:val="2F5597"/></x:rPr><x:t>Needle</x:t></x:r>'
               '<x:r><x:t xml:space="preserve"> Beta</x:t></x:r></x:p>'
               '</x:txbxContent></wps:txbx></wp:inline></x:drawing></x:r>')
    data = source(f'<x:p>{drawing}</x:p>')
    with Book(lib, env, data) as doc:
        edit = Textbox(shape=string("TextOccurrenceBox"), old=string("Needle"), new=string("Updated"))
        execute(doc, BOX, edit)
        saved = doc.save()
    assert read_zip(saved)[MAIN] == read_zip(data)[MAIN].replace(b"Needle", b"Updated")
    body = check_roundtrip(lib, env, data, saved)
    assert text(body) == "Alpha Updated Beta"


def field_boundaries(lib, env):
    begin = '<x:r><x:fldChar x:fldCharType="begin"/></x:r><x:r><x:instrText> REF _RefOne </x:instrText></x:r>'
    result = '<x:r><x:fldChar x:fldCharType="separate"/></x:r><x:r><x:t>42.3.1</x:t></x:r>'
    end = '<x:r><x:fldChar x:fldCharType="end"/></x:r>'
    data = source('<x:p q:paraId="B0000001"><x:pPr><x:sectPr/></x:pPr><x:bookmarkStart x:id="7" x:name="mark"/>'
                  '<x:commentRangeStart x:id="0"/><x:r><x:rPr><x:b/></x:rPr>'
                  '<x:t>English line</x:t><x:br/><x:t>Chinese line</x:t></x:r>' + begin + result + end +
                  '<x:bookmarkEnd x:id="7"/><x:commentRangeEnd x:id="0"/></x:p>')
    with Book(lib, env, data) as doc:
        execute(doc, SPLIT, Split(bits=1, block=string("B0000001"), policy=string("clamp_to_first")))
        saved = doc.save()
    assert (begin + result + end).encode() in read_zip(saved)[MAIN]
    first, second = check_roundtrip(lib, env, data, saved).findall(W+"p")
    assert text(first) == "English line" and text(second) == "Chinese line42.3.1"
    assert first.find(W+"bookmarkStart") is not None and first.find(W+"bookmarkEnd") is not None
    assert second.find(W+"bookmarkEnd") is None and second.find(W+"commentRangeEnd") is not None
    assert first.find("{*}pPr/{*}sectPr") is not None and second.find("{*}pPr/{*}sectPr") is None
    for boundary in ("", "</x:p><x:p>"):
        data = source('<x:p>' + begin + boundary + result + '<x:r><x:br/></x:r>' + end + '</x:p>')
        with Book(lib, env, data) as doc:
            execute(doc, SPLIT, Split(block=string("p:1" if boundary else "p:0")), 2005)
            selected(doc, dict(text="42.3.1"), 2005)
            assert read_zip(doc.save()) == read_zip(data)


def utf8_boundaries(lib, env):
    data = source('<x:p><x:r><x:t>📄前😀</x:t></x:r><x:r><x:t>后🧾</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        edit = Replace(bits=8, old=string("😀后"), new=string("🙂"))
        for malformed in (b"\xed\xa0\x80", b"\xf0\x9f\x98", b"\x80"):
            edit.new = String(malformed, len(malformed), 0)
            execute(doc, REPLACE, edit, 1002)
            assert read_zip(doc.save()) == read_zip(data)
        edit.new = string("🙂")
        execute(doc, REPLACE, edit)
        assert text(check_roundtrip(lib, env, data, doc.save())) == "📄前🙂🧾"


def bookmark_boundaries(lib, env):
    data = source('<x:p><x:r><x:t>Lead </x:t></x:r><x:bookmarkStart x:id="1" x:name="ContractNo"/>'
                  '<x:r><x:rPr><x:i/></x:rPr><x:t>编号[</x:t></x:r><x:r><x:t>QL-</x:t></x:r>'
                  '<x:r><x:rPr><x:b/></x:rPr><x:t>042</x:t></x:r>'
                  '<x:r><x:rPr><x:color x:val="C00000"/></x:rPr><x:t>]结束</x:t></x:r>'
                  '<x:bookmarkEnd x:id="1"/><x:r><x:t> Tail</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        for token in ("Lead 编号", "结束 Tail"):
            selected(doc, dict(text=token, occurrence=1), 2005)
        assert read_zip(doc.save()) == read_zip(data)
        selected(doc, dict(text="QL-042", occurrence=1), new="HT-913")
        selected(doc, dict(text="HT-913", occurrence=1), fmt={"underline": True})
        body = check_roundtrip(lib, env, data, doc.save())
    assert text(body) == "Lead 编号[HT-913]结束 Tail"
    assert body.find(".//{*}bookmarkStart").get(W+"name") == "ContractNo"
    assert body.find(".//{*}bookmarkEnd").get(W+"id") == "1"
    assert body.find(".//{*}rPr/{*}color").get(W+"val") == "C00000"
    assert body.find(".//{*}rPr/{*}i") is not None and body.find(".//{*}rPr/{*}u") is not None


def cancellation_and_hash(lib, env):
    data = source('<x:p q:paraId="40000001"><x:r><x:t>A DRAFT B DRAFT C</x:t></x:r></x:p>')
    with Book(lib, env, data) as doc:
        req = Replace(size=C.sizeof(Replace), bits=10, block=string("40000001"), old=string("A "), new=string("New "))
        handle, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(handle))
        assert not lib.openxml_cancel_request(handle)
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, REPLACE, C.byref(req),
                                                   C.byref(receipt), None, handle) == 4001
        finally:
            lib.openxml_cancel_release(handle)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(data)
        execute(doc, REPLACE, req)
        selector = tree(text="DRAFT", occurrence=2)
        req = Replace(bits=5, occurrence=C.addressof(selector), new=string("FINAL"))
        for prefix, status in [("A", 2001), ("New", 0)]:
            value = 14695981039346656037
            for byte in (prefix + " DRAFT B DRAFT C").encode():
                value = ((value ^ byte) * 1099511628211) % (1 << 64)
            req.hash = string(f"{value:016x}")
            execute(doc, REPLACE, req, status)
        body = check_roundtrip(lib, env, data, doc.save())
    assert text(body) == "New DRAFT B FINAL C" and body[0].get(PID) == "40000001"


def run(path):
    lib = C.CDLL(str(path.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    lib.openxml_cmd_exec.argtypes = [H, H, I, H, H, H]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, I, H, H, P, H]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    remove_across_runs(lib, env)
    cross_run_and_split(lib, env)
    textbox_isolation(lib, env)
    second_occurrence(lib, env)
    protected_ranges(lib, env)
    table_order(lib, env)
    tracked_replacement(lib, env)
    same_run(lib, env)
    rejection_matrix(lib, env)
    split_policy_and_controls(lib, env)
    textbox_formatting(lib, env)
    utf8_boundaries(lib, env)
    field_boundaries(lib, env)
    bookmark_boundaries(lib, env)
    cancellation_and_hash(lib, env)
    assert not lib.openxml_env_destroy(env)


if __name__ == "__main__":
    run(Path(sys.argv[1]))
