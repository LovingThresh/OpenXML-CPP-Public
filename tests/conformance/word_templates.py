"""Exercise the flat C node pool against real Word packages, including rollback and replay."""
import ctypes as C
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

from flat_opc import H, read_zip
from leases import String
from sheet_matrix import Book, Node, Slice, Tree, pinned, string
from transactions import WORD, Report
from vectors import make
from word_structure import LIST, OFFICE, RELS, Bookmarks, para, query, reopen, run
from word_text import HEADER, B, I, MAIN, PID, SPACE, W, W14, Edit, check_roundtrip, execute, source, text

CONTROL, ADD, FILL, MERGE, CUSTOM = range(0x01080001, 0x01080006)
MARKDOWN = 0x01020008


class Fill(C.Structure):
    _fields_ = HEADER + [("data", H), ("tables", H), ("opening", String), ("closing", String), ("count", I)]


class Control(C.Structure):
    _fields_ = HEADER + [("tag", String), ("alias", String), ("value", H), ("count", I)]


class Add(C.Structure):
    _fields_ = HEADER + [("tag", String), ("alias", String), ("kind", String), ("text", String), ("items", H)]


class Merge(C.Structure):
    _fields_ = HEADER + [("kind", String), ("data", H), ("regions", H), ("empty", String),
                         ("unmatched", String), ("records", I), ("blocks", I)]


class Custom(C.Structure):
    _fields_ = HEADER + [("xml", String), ("data", Slice), ("action", B)]


class Markdown(C.Structure):
    _fields_ = HEADER + [("markdown", String), ("styles", H), ("anchor", String), ("position", String)]


def pool(value):
    nodes, strings = [], bytearray()

    def append(v, parent=2**32-1, name=""):
        key = name.encode()
        node = Node(parent=parent, key=len(strings), key_len=len(key))
        strings.extend(key)
        index = len(nodes)
        nodes.append(node)
        if isinstance(v, dict):
            for k, child in v.items():
                append(child, index, k)
        elif isinstance(v, list):
            node.kind = 1
            for child in v:
                append(child, index)
        elif isinstance(v, str):
            raw = v.encode()
            node.kind, node.text, node.text_len = 2, len(strings), len(raw)
            strings.extend(raw)
        elif v is None:
            node.kind = 6
        elif isinstance(v, float):
            node.kind, node.number = 4, v
        else:
            node.kind, node.integer = 5 if isinstance(v, bool) else 3, v

    append(value)
    data = (Node * len(nodes))(*nodes)
    tree = Tree(C.sizeof(Tree), 0, 0, 0, Slice(C.cast(data, H), len(data), C.sizeof(Node)), String(bytes(strings), len(strings), 0))
    return C.cast(C.pointer(tree), H)


def literal_and_missing(lib, env):
    body = ('<x:p><x:bookmarkStart x:id="8" x:name="Client"/>'
            '<x:r><x:rPr><x:b/></x:rPr><x:t>{{cl</x:t></x:r>'
            '<x:r><x:t>ient}} {{client}} {{city}}</x:t></x:r><x:bookmarkEnd x:id="8"/></x:p>'
            '<x:p><x:r><x:t>{{first}}/{{second}}/{{first}}</x:t></x:r></x:p>')
    original = source(body, header=True)
    with Book(lib, env, original) as doc, Book(lib, env, original) as other:
        args = dict(client="{{city}}", first="{{second}}", second="done", extra=123)
        req = Fill(bits=17, data=pool(args), count=5)
        execute(doc, FILL, req, 2005)
        req.count = 6
        execute(doc, FILL, req, 2005)
        execute(doc, FILL, Fill(bits=1, data=pool({"a.b": "a", "a": {"b": "b"}})), 1001)
        execute(doc, FILL, Fill(bits=5, data=pool(args), opening=string("")), 1001)
        execute(doc, FILL, Fill(bits=2, tables=pool({"t": ["invalid"]})), 1001)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, FILL, Fill(bits=1, data=pool(args)), changed=5)
        saved = doc.save()
        assert other.revision() == 0 and read_zip(other.save()) == read_zip(original)
        args.update(city="广州", client="A & <B>")
        execute(other, FILL, Fill(bits=17, data=pool(args), count=6), changed=6)
        assert text(check_roundtrip(lib, env, original, other.save())[0]) == "A & <B> A & <B> 广州"
        assert read_zip(doc.save()) == read_zip(saved)
    body = check_roundtrip(lib, env, original, saved)
    assert [text(p) for p in body[:2]] == ["{{city}} {{city}} {{city}}", "{{second}}/done/{{second}}"]
    assert body[0].find("{*}r/{*}rPr/{*}b") is not None
    assert body[0][0].get(W+"id") == body[0][-1].get(W+"id") == "8"


def protected_and_retry(lib, env):
    original = source('<x:p><x:r><x:t>{{client}}</x:t></x:r></x:p><x:p>'
                      '<x:ins x:id="7" x:author="A"><x:r><x:t>{{client}}</x:t></x:r></x:ins></x:p>')
    with Book(lib, env, original) as doc:
        req = Fill(bits=17, data=pool({"client": "ACME"}), count=2)
        execute(doc, FILL, req, 2005)
        handle, receipt = H(), Edit()
        assert not lib.openxml_cancel_create(env, C.byref(handle))
        assert not lib.openxml_cancel_request(handle)
        req.bits = 1
        try:
            assert lib.openxml_cmd_exec_cancelable(doc.doc, None, FILL, C.byref(req),
                                                   C.byref(receipt), None, handle) == 4001
        finally:
            lib.openxml_cancel_release(handle)
        assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(original)
        execute(doc, FILL, req)
        assert [text(p) for p in check_roundtrip(lib, env, original, doc.save())[:2]] == ["ACME", "{{client}}"]


def table_clones(lib, env):
    mark = "0" * 24 + "42"
    original = source(para("10000001", "Project: [[project.name]]") +
                      '<x:tbl><x:tblPr/><x:tblGrid><x:gridCol x:w="3000"/></x:tblGrid>'
                      '<x:tr><x:tc><x:p><x:r><x:t>Task</x:t></x:r></x:p></x:tc></x:tr>'
                      '<x:tr><x:trPr><x:trHeight x:val="450"/></x:trPr><x:tc><x:tcPr>'
                      '<x:shd x:val="clear" x:fill="E2E8F0"/></x:tcPr>'
                      '<x:p q:paraId="10000002" w:paraId="foreign">'
                      f'<x:bookmarkStart x:name="Task" x:id="{mark}"/>'
                      '<x:r><x:rPr><x:i/></x:rPr><x:t>[[tasks.</x:t></x:r>'
                      '<x:r><x:t>title]] / [[tasks.owner.name]] / [[project.cost]]</x:t></x:r>'
                      f'<x:bookmarkEnd x:id="{mark}"/></x:p></x:tc></x:tr></x:tbl>', header=True)
    # Construct a clean input for the zero-issue validation check. The compatibility
    # fixture's font table has two pre-existing characterSet diagnostics.
    parts = read_zip(original)
    parts["word/fontTable.xml"] = f'<w:fonts xmlns:w="{WORD}"><w:font w:name="Arial"/></w:fonts>'.encode()
    original = make(parts.items())
    with Book(lib, env, original) as doc, pinned(doc) as old:
        report = Report()
        assert not lib.openxml_doc_validate(doc.doc, None, C.byref(report), None, 0, None)
        assert report.historical == report.current == report.introduced == 0
        args = Fill(bits=31, opening=string("[["), closing=string("]]"), count=7,
                    data=pool({"project": {"name": "Apollo", "cost": 2.5}}))
        rows = [{"title": "Design", "owner": {"name": "Alice"}}, {"title": "Build"}]
        args.tables = pool({"tasks": rows})
        execute(doc, FILL, args, 2005)
        assert read_zip(doc.save()) == read_zip(original)
        rows[1]["owner"] = {"name": "Bob"}
        args.tables = pool({"tasks": rows})
        execute(doc, FILL, args, changed=7)
        assert not lib.openxml_doc_validate(doc.doc, None, C.byref(report), None, 0, None)
        assert report.historical == report.current == report.introduced == 0
        previous = query(lib, old, LIST, Bookmarks())["bookmarks"]
        assert len(previous) == 1 and previous[0]["text"].startswith("[[tasks.title]]")
        with pinned(doc) as current:
            updated = query(lib, current, LIST, Bookmarks(), revision=1)["bookmarks"]
            assert [item["text"] for item in updated] == ["Design / Alice / 2.5", "Build / Bob / 2.5"]
        saved = doc.save()
    body = check_roundtrip(lib, env, original, saved)
    assert text(body[0]) == "Project: Apollo" and body[-1].tag == W+"sectPr"
    rows = body[1].findall(W+"tr")
    assert [text(r) for r in rows] == ["Task", "Design / Alice / 2.5", "Build / Bob / 2.5"]
    for row, expected in zip(rows[1:], [mark, "43"]):
        for key in ("bookmarkStart", "bookmarkEnd"):
            assert [b.get(W+"id") for b in row.iter(W+key)] == [expected]
        assert next(row.iter(W+"trHeight")).get(W+"val") == "450"
        assert next(row.iter(W+"shd")).get(W+"fill") == "E2E8F0"
        assert next(row.iter(W+"p")).get("{urn:unrelated}paraId") == "foreign"
        assert row.find(".//{*}rPr/{*}i") is not None
    assert len({p.get(PID) for p in body.iter(W+"p") if p.get(PID)}) == 3
    assert len({n.get(W+"name") for n in body.iter(W+"bookmarkStart")}) == 2


def controls(lib, env):
    original = source("", header=True)
    with Book(lib, env, original) as doc:
        date = Add(bits=1, tag=string("date"), alias=string("Due"))
        execute(doc, ADD, date)
        execute(doc, ADD, date)
        execute(doc, ADD, Add(bits=2, tag=string("done"), kind=string("checkbox")))
        choice = Add(bits=10, tag=string("city"), kind=string("dropdown"), items=pool(["A", "A"]))
        execute(doc, ADD, choice, 1001)
        choice.items = pool(["A", {"display_text": "北京", "value": "BJ"}])
        execute(doc, ADD, choice)
        control = Control(bits=6, alias=string("Due"), value=pool(" 12 May "), count=1)
        before = read_zip(doc.save())
        sdt = list(ET.fromstring(before[MAIN]).iter(W+"sdt"))
        assert [text(n) for n in sdt] == ["Click to enter text", "Click to enter text", "☐", "A"]
        assert all(next(n.iter(W+"alias")).get(W+"val") == "Due" and
                   next(n.iter(W+"tag")).get(W+"val") == "date" and
                   n.find("{*}sdtPr/{*}text") is not None for n in sdt[:2])
        execute(doc, CONTROL, control, 2005)
        execute(doc, CONTROL, Control(bits=1, tag=string("missing"), value=pool(False)), 2001)
        execute(doc, CONTROL, Control(bits=1, tag=string("city"), value=pool("missing")), 1001)
        assert read_zip(doc.save()) == before
        control.count = 2
        execute(doc, CONTROL, control, changed=2)
        execute(doc, CONTROL, Control(bits=1, tag=string("done"), value=pool(True)))
        execute(doc, CONTROL, Control(bits=1, tag=string("city"), value=pool("BJ")))
        body = check_roundtrip(lib, env, original, doc.save())
    assert body[-1].tag == W+"sectPr"
    assert [text(p) for p in body[:-1]] == [" 12 May ", " 12 May ", "☒", "北京"]
    assert all(next(p.iter(W+"t")).get(SPACE) == "preserve" for p in body[:2])
    assert len({n.get(W+"val") for n in body.iter(W+"id")}) == 4
    assert next(body.iter("{"+W14+"}checked")).get("{"+W14+"}val") == "1"
    assert next(body.iter(W+"dropDownList")).get(W+"lastValue") == "BJ"
    assert [(e.get(W+"value"), e.get(W+"displayText")) for e in body.iter(W+"listItem")] == [("A", "A"), ("BJ", "北京")]


def combined_bindings(lib, env):
    original = source('<x:p><x:r><x:rPr><x:b/></x:rPr><x:t>{{cl</x:t></x:r>'
                      '<x:r><x:t>ient}} {{client}} {{city}}</x:t></x:r></x:p>')
    with Book(lib, env, original) as doc:
        for _ in range(2):
            execute(doc, ADD, Add(bits=4, tag=string("date"), text=string("pending")))
        template = doc.save()
    with Book(lib, env, template) as doc:
        fill = Fill(bits=1, data=pool(dict(client="{{city}}", extra="unused")))
        dates = Control(bits=5, tag=string("date"), value=pool(" 12 May "), count=1)
        execute(doc, FILL, Fill(bits=17, data=pool(dict(client="lost")), count=3), 2005)
        tx, generation = H(), C.c_uint64()
        lib.openxml_tx_publish.argtypes = [H, C.c_uint64]
        for retry in (False, True):
            assert not lib.openxml_tx_begin(doc.doc, None, C.byref(tx))
            try:
                execute(doc, FILL, fill, tx=tx)
                execute(doc, CONTROL, dates, 0 if retry else 2005, tx=tx)
                if retry:
                    assert not lib.openxml_tx_prepare(tx, C.byref(generation), None)
                    assert not lib.openxml_tx_publish(tx, generation)
            finally:
                lib.openxml_tx_release(tx)
            if not retry:
                assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(template)
                dates.count = 2
        assert doc.revision() == 1
        saved = doc.save()
    body = check_roundtrip(lib, env, template, saved)
    assert [text(p) for p in body[:-1]] == ["{{city}} {{city}} {{city}}", " 12 May ", " 12 May "]
    assert body[0].find("{*}r/{*}rPr/{*}b") is not None
    assert all(next(p.iter(W+"t")).get(SPACE) == "preserve" for p in body[1:3])
    with Book(lib, env, saved) as doc:
        execute(doc, FILL, Fill(bits=17, data=pool(dict(city="Paris")), count=3), changed=3)
        execute(doc, CONTROL, Control(bits=5, tag=string("date"), value=pool("May"), count=2), changed=2)
        assert text(check_roundtrip(lib, env, saved, doc.save())) == "Paris Paris ParisMayMay"


def nested_control_scope(lib, env):
    def sdt(tag, children, lock=""):
        return (f'<x:sdt><x:sdtPr><x:tag x:val="{tag}"/>{lock}</x:sdtPr>'
                f'<x:sdtContent>{children}</x:sdtContent></x:sdt>')
    run = '<x:r><x:rPr><x:i/></x:rPr><x:t>old</x:t></x:r>'
    outer = sdt("outer", '<x:p>'+run+sdt("inner", run, "<x:showingPlcHdr/>")+'</x:p>')
    locked = sdt("protected", '<x:p>'+sdt("blocked", run)+'</x:p>', '<x:lock x:val="contentLocked"/>')
    original = source(outer + locked + sdt("empty", ""))
    with Book(lib, env, original) as doc:
        for tag in ("outer", "blocked"):
            execute(doc, CONTROL, Control(bits=1, tag=string(tag), value=pool("bad")), 2005)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, CONTROL, Control(bits=1, tag=string("inner"), value=pool("new")))
        execute(doc, CONTROL, Control(bits=1, tag=string("empty"), value=pool(42)))
        body = check_roundtrip(lib, env, original, doc.save())
    assert [text(c) for c in body[:-1]] == ["oldnew", "old", "42"]
    assert len(list(body[0].iter(W+"i"))) == 2 and not list(body.iter(W+"showingPlcHdr"))
    assert body[2].find("{*}sdtContent/{*}p/{*}r/{*}t") is not None


def strict_namespace(lib, env):
    ns = "http://purl.oclc.org/ooxml/wordprocessingml/main"
    office = "http://purl.oclc.org/ooxml/officeDocument/relationships"
    main = '<x:p><x:r><x:t>{{project}}</x:t></x:r>'+simple("Name")+'</x:p>'
    parts = read_zip(source(main))
    parts[MAIN] = parts[MAIN].replace(WORD.encode(), ns.encode())
    parts["_rels/.rels"] = parts["_rels/.rels"].replace(OFFICE.encode(), office.encode())
    with Book(lib, env, make(parts.items())) as doc:
        execute(doc, ADD, Add(bits=10, tag=string("region"), kind=string("combobox"), items=pool(["East", "West"])))
        execute(doc, CONTROL, Control(bits=1, tag=string("region"), value=pool("Central")))
        execute(doc, FILL, Fill(bits=1, data=pool({"project": "甲😀"})))
        execute(doc, MERGE, Merge(data=pool([dict(name="乙")])))
        execute(doc, CUSTOM, Custom(bits=1, xml=string("<project/>")))
        actual = reopen(lib, env, doc.save())
    root = ET.fromstring(actual[MAIN])
    assert all(n.tag.startswith("{"+ns+"}") for n in root.iter())
    assert [t.text for t in root.iter("{"+ns+"}t")] == ["甲😀", "乙", "Central"]
    assert next(root.iter("{"+ns+"}comboBox")).get("{"+ns+"}lastValue") == "Central"
    assert any(r.get("Type") == office+"/customXml" for r in ET.fromstring(actual[RELS]))


def simple(name):
    return f'<x:fldSimple x:instr=" MERGEFIELD {name} "><x:r><x:t>?</x:t></x:r></x:fldSimple>'


def empty_and_unsafe_rows(lib, env):
    row = '<x:tr><x:tc><x:p><x:r><x:t>{{tasks.name}}</x:t></x:r></x:p></x:tc></x:tr>'
    original = source("<x:tbl>"+row*2+"</x:tbl>")
    with Book(lib, env, original) as doc:
        execute(doc, FILL, Fill(bits=2, tables=pool({"tasks": []})))
        body = check_roundtrip(lib, env, original, doc.save())
        assert len(list(body.iter(W+"tr"))) == 1 and not text(body)
    cross = row.replace("<x:p>", '<x:p><x:bookmarkStart x:id="3" x:name="part"/>')
    image = row.replace("</x:r>", "<x:drawing/></x:r>")
    for body in ["<x:tbl>"+cross+'</x:tbl><x:p><x:bookmarkEnd x:id="3"/></x:p>', "<x:tbl>"+image+"</x:tbl>"]:
        original = source(body)
        with Book(lib, env, original) as doc:
            execute(doc, FILL, Fill(bits=2, tables=pool({"tasks": [dict(name="X"), dict(name="Y")]})), 2005)
            assert doc.revision() == 0 and read_zip(doc.save()) == read_zip(original)


def merge_regions(lib, env):
    def mark(identifier, name):
        return f'<x:bookmarkStart x:id="{identifier}" x:name="{name}"/><x:bookmarkEnd x:id="{identifier}"/>'
    original = source(
        '<x:p>'+simple("Company")+simple("Fax")+'</x:p><x:tbl><x:tr><x:tc>'+para("10000001", "Orders")+
        '</x:tc></x:tr><x:tr><x:tc><x:p q:paraId="10000002">'+mark(1, "items_begin")+simple("Item")+
        simple("Amount")+mark(2, "items_end")+'</x:p></x:tc></x:tr></x:tbl>'
        '<x:p q:paraId="10000003">'+mark(3, "note_begin")+'<x:commentRangeStart x:id="7"/>'+simple("Note")+
        '<x:commentRangeEnd x:id="7"/><x:r><x:commentReference x:id="7"/></x:r>'+mark(4, "note_end")+'</x:p>',
        header=True)
    regions = [dict(name="items", start_bookmark="items_begin", end_bookmark="items_end", repeat="auto"),
               dict(name="notes", start_bookmark="note_begin", end_bookmark="note_end", repeat="paragraph_range")]
    data = [dict(company="Alpha", item="A", amount=3, note="n1"), dict(ITEM="B", amount=7, note="n2")]
    with Book(lib, env, original) as doc:
        execute(doc, MERGE, Merge(bits=3, data=pool(data), regions=pool(regions), kind=string("preview")), changed=4)
        body = check_roundtrip(lib, env, original, doc.save())
        assert [text(x) for x in body[:-1]] == ["Alpha?", "OrdersA3", "n1"]
    with Book(lib, env, original) as doc:
        execute(doc, MERGE, Merge(data=pool(data)), 1001)
        execute(doc, MERGE, Merge(data=pool([1])), 1001)
        execute(doc, MERGE, Merge(data=pool([{"a": 1, "A": 2}])), 1001)
        execute(doc, MERGE, Merge(bits=2, data=pool(data), regions=pool(regions*2)), 2005)
        execute(doc, MERGE, Merge(bits=2, data=pool(data), regions=pool([dict(regions[0], end_bookmark="gone")])), 2001)
        execute(doc, MERGE, Merge(bits=18, data=pool(data), regions=pool(regions), records=1), 3005)
        execute(doc, MERGE, Merge(bits=34, data=pool(data), regions=pool(regions), blocks=3), 3005)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, MERGE, Merge(bits=10, data=pool(data), regions=pool(regions), unmatched=string("remove")), changed=8)
        body = check_roundtrip(lib, env, original, doc.save())
    assert [text(x) for x in body[:-1]] == ["Alpha", "OrdersA3B7", "n1", "n2"]
    assert len(list(body.iter(W+"fldSimple"))) == 7
    assert len(list(body.iter(W+"commentReference"))) == len(list(body.iter(W+"commentRangeStart"))) == 1
    ids = [x.get(W+"id") for x in body.iter(W+"bookmarkStart")]
    assert len(set(ids)) == 8 and ids == [x.get(W+"id") for x in body.iter(W+"bookmarkEnd")]
    assert len({x.get(W+"name") for x in body.iter(W+"bookmarkStart")}) == 8
    assert len({p.get(PID) for p in body.iter(W+"p") if p.get(PID)}) == 5
    with Book(lib, env, original) as doc:
        execute(doc, MERGE, Merge(bits=6, data=pool([]), regions=pool(regions), empty=string("keep")), changed=0)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, MERGE, Merge(bits=2, data=pool([]), regions=pool(regions)), changed=2)
        body = check_roundtrip(lib, env, original, doc.save())
    assert [text(x) for x in body[:-1]] == ["??", "Orders"]


def complex_cache(lib, env):
    original = source('<x:p><x:r><x:t>Head</x:t><x:fldChar x:fldCharType="begin"/></x:r>'
                      '<x:r><x:instrText> MERGE</x:instrText><x:instrText>FIELD "Full Name" \\* MERGEFORMAT</x:instrText></x:r>'
                      '<x:r><x:fldChar x:fldCharType="separate"/></x:r>'
                      '<x:r><x:rPr><x:i/></x:rPr><x:t>old</x:t></x:r><x:r><x:t>more</x:t></x:r>'
                      '<x:r><x:fldChar x:fldCharType="end"/><x:t>Tail</x:t></x:r></x:p>')
    for data, policy, value in [([{"full name": "A&B"}], "keep", "A&B"), ([{}], "blank", ""), ([{}], "remove", "")]:
        with Book(lib, env, original) as doc:
            execute(doc, MERGE, Merge(bits=8, data=pool(data), unmatched=string(policy)))
            body = check_roundtrip(lib, env, original, doc.save())
        assert text(body) == "Head"+value+"Tail"
        assert len(list(body.iter(W+"fldChar"))) == (0 if policy == "remove" else 3)
        if value:
            assert body[0][3].find("{*}rPr/{*}i") is not None and text(body[0][3]) == value
            assert list(body.iter(W+"instrText"))[1].text == 'FIELD "Full Name" \\* MERGEFORMAT'
    original = source('<x:p><x:fldSimple x:instr=" MERGEFIELD Name "/><x:r><x:fldChar x:fldCharType="begin"/>'
                      '<x:instrText> MERGEFIELD Name </x:instrText><x:fldChar x:fldCharType="end"/></x:r></x:p>')
    with Book(lib, env, original) as doc:
        execute(doc, MERGE, Merge(data=pool([dict(name="A")])), changed=2)
        body = check_roundtrip(lib, env, original, doc.save())
        assert text(body) == "AA" and len(list(body.iter(W+"fldChar"))) == 3


def markdown_table(lib, env):
    md = ("# Heading One\n\nBody **bold** and `inline`.\n\n- Bullet\n\n```\ncode();\n```\n\n| K | V |\n| --- | --- |\n| {{tasks.title}} | {{tasks.owner}} |\n")
    original = source("", header=True)
    with Book(lib, env, original) as doc:
        execute(doc, MARKDOWN, Markdown(bits=1, markdown=string(md), styles=pool({"wrong": "Bad"})), 1001)
        execute(doc, MARKDOWN, Markdown(markdown=string("- First\n```\nunfinished")), 1001)
        assert read_zip(doc.save()) == read_zip(original)
        styles = {"h1": "Chapter", "body": "Body", "code": "Code", "table": "Grid"}
        execute(doc, MARKDOWN, Markdown(bits=1, markdown=string(md), styles=pool(styles)), changed=5)
        template = doc.save()
        rows = [dict(title="Spec", owner="Amy"), dict(title="Test", owner="Ben")]
        execute(doc, FILL, Fill(bits=2, tables=pool({"tasks": rows})), changed=4)
        body = check_roundtrip(lib, env, template, doc.save())
    assert [text(p) for p in body[:4]] == ["Heading One", "Body bold and inline.", "Bullet", "code();"]
    assert body[1].find(".//{*}b") is not None and body[2].find(".//{*}numPr") is not None
    assert [s.get(W+"val") for s in body.iter(W+"pStyle")] == ["Chapter", "Body", "Code"]
    assert next(body.iter(W+"tblStyle")).get(W+"val") == "Grid"
    assert [text(r) for r in body.iter(W+"tr")] == ["KV", "SpecAmy", "TestBen"]
    with Book(lib, env, template) as doc:
        execute(doc, FILL, Fill(bits=2, tables=pool({"tasks": []})))
        body = check_roundtrip(lib, env, template, doc.save())
    assert [text(r) for r in body.iter(W+"tr")] == ["KV"]


def custom_xml_and_replay(lib, env):
    def listing(expected):
        req = Custom(size=C.sizeof(Custom), bits=4, action=1)
        rev, receipt = doc.revision(), Edit()
        assert not lib.openxml_cmd_exec(doc.doc, None, CUSTOM, C.byref(req), C.byref(receipt), None)
        assert (doc.revision(), receipt.revision, receipt.changed) == (rev, rev, expected)

    original = source('<x:p><x:r><x:t>{{x.y}}</x:t></x:r>'+simple("Name")+'</x:p>', header=True)
    xml = '<order xmlns="urn:orders">你好</order>'.encode()
    buf = C.create_string_buffer(len(xml)*2)
    for index, ch in enumerate(xml):
        buf[2*index] = ch
    assert not lib.openxml_env_record(env, 1)
    with Book(lib, env, original) as doc:
        listing(0)
        execute(doc, CUSTOM, Custom(bits=1, xml=string("<order>")), 1002)
        execute(doc, CUSTOM, Custom(bits=5, action=1, xml=string("<extra/>")), 1001)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, CUSTOM, Custom(bits=2, data=Slice(C.addressof(buf), len(xml), 2)))
        buf[0] = b"!"
        execute(doc, CUSTOM, Custom(bits=1, xml=string("<second/>")))
        listing(2)
        execute(doc, ADD, Add(bits=10, tag=string("grade"), kind=string("dropdown"), items=pool(["A", "B"])))
        execute(doc, CONTROL, Control(bits=1, tag=string("grade"), value=pool("B")))
        data = pool({"x": {"y": "ok"}})
        execute(doc, FILL, Fill(bits=1, data=data))
        C.memset(C.cast(data, C.POINTER(Tree)).contents.nodes.ptr, 0, C.sizeof(Node)*3)
        execute(doc, MERGE, Merge(data=pool([{"Name": "Alice"}])))
        parts = reopen(lib, env, doc.save())
        replay = H()
        assert not lib.openxml_doc_replay(doc.doc, C.byref(replay))
        duplicate = Book.__new__(Book)
        duplicate.lib, duplicate.doc = lib, replay
        with duplicate:
            assert read_zip(duplicate.save()) == parts
    assert not lib.openxml_env_record(env, 0)
    assert text(ET.fromstring(parts[MAIN])) == "okAliceB"
    assert parts["customXml/item1.xml"] == xml and parts["customXml/item2.xml"] == b"<second/>"
    names = {"customXml/item1.xml", "customXml/item2.xml"}
    links = [r for r in ET.fromstring(parts[RELS]) if r.get("Type") == OFFICE+"/customXml"]
    assert {r.get("Target") for r in links} == {"../"+name for name in names}
    assert len({r.get("Id") for r in links}) == 2
    types = {t.get("PartName"): t.get("ContentType") for t in ET.fromstring(parts["[Content_Types].xml"])}
    assert all(types["/"+name] == "application/xml" for name in names)
    assert all(parts[k] == v for k, v in read_zip(original).items() if k not in (RELS, MAIN, "[Content_Types].xml"))


if __name__ == "__main__":
    run(Path(sys.argv[1]), [literal_and_missing, protected_and_retry, table_clones, controls, combined_bindings,
                            nested_control_scope, strict_namespace, empty_and_unsafe_rows, merge_regions, complex_cache,
                            markdown_table, custom_xml_and_replay])
