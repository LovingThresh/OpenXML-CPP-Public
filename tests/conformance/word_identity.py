"""Follow Word block identities through the public ABI, transaction rollback and ZIP reopen."""
import ctypes as C
from pathlib import Path
import re
import sys
from xml.etree import ElementTree as ET

from flat_opc import H, U, read_zip
from leases import String
from sheet_matrix import Book, Slice, pinned, string
from vectors import make
from word_review import assert_valid_zero, clean_source
from word_structure import DELETE, MERGE, MOVE, Delete, Merge, Move, para, query, reopen, run
from word_stories import CmdReadStory, OP_READ_STORY
from word_templates import FILL, Fill, pool
from word_text import B, HEADER, I, MAIN, PID, REPLACE, SPLIT, W, Replace, Split, execute, text

INSPECT = 0x01020009
ADD, SET, TABLES = 0x01020001, 0x01020003, 0x01030002
STALE, CONFLICT, INVALID = 2001, 2005, 1001


class Inspect(C.Structure):
    _fields_ = HEADER + [("block", String), ("story", String), ("offset", I), ("limit", I),
                         ("action", B), ("tokens", B)]


class Add(C.Structure):
    _fields_ = HEADER + [("anchor", String), ("position", String), ("value", String), ("runs", H),
                         ("style", String), ("format", H), ("author", String), ("track", B)]


class SetText(C.Structure):
    _fields_ = HEADER + [("block", String), ("hash", String), ("value", String), ("runs", H),
                         ("prepend", H), ("append", H), ("author", String), ("track", B)]


class ApplyStyle(C.Structure):
    _fields_ = HEADER + [("block", String), ("blocks", Slice), ("style", String), ("clear", B)]


class InspectTable(C.Structure):
    _fields_ = HEADER + [("table", String)]


def lines(doc, block=None, expected=0):
    with pinned(doc) as view:
        req = Inspect(bits=2, story=string("body"))
        if block is not None:
            req.bits, req.block = 3, string(block)
        result = query(doc.lib, view, INSPECT, req, doc.revision(), expected)
        if not expected:
            return result["items"]


def uid(line):
    key = line["stable_uid"]
    assert re.fullmatch("[0-7][0-9A-F]{7}", key) and int(key, 16) > 0, line
    return key


def story(doc):
    with pinned(doc) as view:
        return query(doc.lib, view, OP_READ_STORY, CmdReadStory(story=string("body")), doc.revision())["paragraphs"]


def move_split_rollback(lib, env):
    untouched = "<x:p  x:rsidR='00000042' ><x:r><x:t>Same</x:t></x:r></x:p>"
    keep = "<x:p q:paraId='1234abcD'  ><!--KEEP--><x:r><x:t>Right</x:t></x:r></x:p>"
    target = ('<x:p xmlns:w14="urn:foreign" w14:paraId="other" xmlns:paraId0="urn:shadow">'
              '<x:r><x:t>Left</x:t><x:br/><x:t>Tail</x:t></x:r></x:p>')
    original = clean_source(target + untouched + keep + untouched)
    with Book(lib, env, original) as doc, pinned(doc) as old:
        before = lines(doc)
        assert read_zip(doc.save()) == read_zip(original)
        a, b, native, c = map(uid, before)
        assert native == "1234ABCD" and len({a, b, native, c}) == 4
        assert before[2]["block_id"] == "1234abcD"
        assert lines(doc, native.lower())[0]["text"] == "Right"
        move = Move(block=string(a), anchor=string(native))
        split = Split(block=string(a))
        tx, mark = H(), U()
        lib.openxml_tx_rollback_to.argtypes = [H, U]
        assert not lib.openxml_tx_begin(doc.doc, None, C.byref(tx))
        try:
            assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
            execute(doc, MOVE, move, tx=tx)
            execute(doc, SPLIT, split, tx=tx)
            assert not lib.openxml_tx_rollback_to(tx, mark)
            execute(doc, MOVE, move, tx=tx)
            execute(doc, SPLIT, split, tx=tx)
            execute(doc, SPLIT, split, STALE, tx=tx)
        finally:
            lib.openxml_tx_release(tx)
        assert doc.revision() == 0 and lines(doc) == before
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, MOVE, move)
        moved = doc.save()
        assert [uid(p) for p in lines(doc)] == [b, native, a, c]
        assert query(lib, old, INSPECT, Inspect(bits=2, story=string("body")))["items"] == before
    with Book(lib, env, moved) as doc:
        assert lines(doc, a)[0]["text"] == "Left\nTail"
        execute(doc, SPLIT, split)
        saved = doc.save()
    parts = reopen(lib, env, saved)
    assert all(parts[k] == v for k, v in read_zip(original).items() if k != MAIN)
    assert parts[MAIN].count(untouched.encode()) == 2 and keep.encode() in parts[MAIN]
    ps = ET.fromstring(parts[MAIN])[0].findall(W + "p")
    assert [text(p) for p in ps] == ["Same", "Right", "Left", "Tail", "Same"]
    assert ps[2].get("{urn:foreign}paraId") == "other" and ps[2].get(PID) == a
    assert ps[1].get(PID) == "1234abcD"
    assert not ps[0].get(PID) and not ps[-1].get(PID)
    with Book(lib, env, saved) as doc:
        assert_valid_zero(lib, doc)
        ids = [uid(p) for p in lines(doc)]
        assert len(set(ids)) == 5 and ids == [b, native, a, ps[3].get(PID), c]
        assert lines(doc, a)[0]["text"] == "Left"
        assert lines(doc, ids[3])[0]["text"] == "Tail"
        assert [p.get("paragraph_id", "") for p in story(doc)] == ["", "1234abcD", a, ids[3], ""]


def native_moves(lib, env):
    raw = [para(f"{i:08X}", s) for i, s in enumerate(("First", "Second", "Third"), 1)]
    original = clean_source("".join(raw))
    for pos, order in (("before", [1, 0, 2]), ("after", [0, 2, 1])):
        with Book(lib, env, original) as doc:
            for target, anchor, position, error in (
                    ("missing", "also-missing", pos, STALE), ("00000001", "00000002", "sideways", INVALID),
                    ("00000001", "", pos, INVALID), ("00000001", "00000001", pos, INVALID),
                    ("00000001", "p:0", pos, INVALID)):
                execute(doc, MOVE, Move(bits=1, block=string(target), anchor=string(anchor),
                                        position=string(position)), error)
                assert read_zip(doc.save()) == read_zip(original)
            execute(doc, MOVE, Move(bits=1, block=string("00000002"), position=string(pos),
                                    anchor=string("00000001" if pos == "before" else "00000003")))
            saved = doc.save()
        assert "".join(raw[i] for i in order).encode() in read_zip(saved)[MAIN]
        with Book(lib, env, saved) as doc:
            assert_valid_zero(lib, doc)
            actual = lines(doc)
            assert [uid(line) for line in actual] == [f"{i+1:08X}" for i in order]
            assert [line["text"] for line in actual] == [("First", "Second", "Third")[i] for i in order]


def strict_and_malformed(lib, env):
    broken = para("00000000", "Zero") + para("not-an-id", "Bad")
    with Book(lib, env, clean_source(broken + para("0000000a", "Good"))) as doc:
        first, second, last = lines(doc)
        assert all(not p.get("stable_uid") for p in (first, second))
        assert [first["block_id"], second["block_id"]] == ["p:0", "p:1"]
        lines(doc, "00000000", STALE)
        lines(doc, "not-an-id", STALE)
        execute(doc, SET, SetText(bits=2, block=string(uid(last)), value=string("Updated")))
        assert broken.encode() in read_zip(doc.save())[MAIN]

    strict = "http://purl.oclc.org/ooxml/wordprocessingml/main"
    body = '<x:p><x:r><x:t>A</x:t><x:br/><x:t>B</x:t></x:r></x:p>' + para("00000001", "Keep")
    parts = read_zip(clean_source(body))
    parts[MAIN] = parts[MAIN].replace(W[1:-1].encode(), strict.encode())
    with Book(lib, env, make(parts.items())) as doc:
        a, keep = map(uid, lines(doc))
        execute(doc, SPLIT, Split(block=string(a)))
        saved = doc.save()
    main = reopen(lib, env, saved)[MAIN]
    assert para("00000001", "Keep").encode() in main
    ps = ET.fromstring(main)[0].findall("{" + strict + "}p")
    assert len(ps) == 3 and ps[0].get(PID) == a and ps[2].get(PID) == keep
    with Book(lib, env, saved) as doc:
        assert [uid(p) for p in lines(doc)] == [n.get(PID) for n in ps]


def conflicts_and_retry(lib, env):
    twins = para("dead0001", "One") + para("DEAD0001", "Two")
    original = clean_source(twins + para("7FFFFFFF", "High") + para("00000001", "Keep") +
                            "<x:p><x:r><x:t>Third</x:t><x:br/><x:t>Fourth</x:t></x:r></x:p>")
    with Book(lib, env, original) as doc:
        dup = string("DEAD0001")
        lines(doc, "Dead0001", CONFLICT)
        execute(doc, SPLIT, Split(block=dup), CONFLICT)
        execute(doc, MOVE, Move(block=dup, anchor=string("p:2")), CONFLICT)
        execute(doc, SET, SetText(bits=2, block=dup, value=string("wrong")), CONFLICT)
        execute(doc, 0x01020006, ApplyStyle(bits=1, block=dup, style=string("Normal")), CONFLICT)
        execute(doc, SET, SetText(bits=18, block=string("p:1"), value=string("X"),
                                  append=pool([dict(text="Y")])), INVALID)
        execute(doc, SPLIT, Split(bits=1, block=string("p:1"), policy=string("invalid_policy")), INVALID)
        assert read_zip(doc.save()) == read_zip(original)
        key = uid(lines(doc)[-1])
        execute(doc, SPLIT, Split(block=string(key)))
        execute(doc, ADD, Add(bits=4, value=string("Last")))
        saved = doc.save()
    assert twins.encode() in read_zip(saved)[MAIN]
    with Book(lib, env, saved) as doc:
        assert lines(doc, key)[0]["text"] == "Third"
        after = lines(doc)
        assert all(not p.get("stable_uid") for p in after[:2])
        ids = [uid(p) for p in after[2:]]
        assert len(set(ids)) == 5 and ids[:3] == ["7FFFFFFF", "00000001", key]


class AddTable(C.Structure):
    _fields_ = HEADER + [("data", H), ("style", String), ("widths", Slice), ("heights", Slice),
                         ("rule", String), ("alignment", String), ("borders", String), ("vertical", String),
                         ("anchor", String), ("position", String), ("rows", I), ("columns", I),
                         ("width", I), ("height", I), ("header", B), ("repeat", B)]


class UpdateCells(C.Structure):
    _fields_ = HEADER + [("table", String), ("cells", H), ("heights", Slice), ("rule", String)]


class DeleteRow(C.Structure):
    _fields_ = HEADER + [("table", String), ("rows", H), ("row", I)]


def table(value):
    return ('<x:tbl><x:tblGrid><x:gridCol x:w="2000"/></x:tblGrid>'
            f'<x:tr><x:tc>{value}</x:tc></x:tr></x:tbl>')


def cells_and_tables(lib, env):
    cell = '<x:p w:paraId="0000BEEF"><x:r><x:t>Cell</x:t></x:r></x:p>'
    tail = "<x:p ><x:r><x:t>End</x:t></x:r></x:p>"
    original = clean_source(para("00000001", "Start") + table(cell) + tail)
    with Book(lib, env, original) as doc:
        p, c, last = map(uid, lines(doc))
        key = "uid:" + c
        assert c != "0000BEEF"
        with pinned(doc) as view:
            entry, = query(lib, view, TABLES, InspectTable())["tables"]
            assert entry["block_id"] == "T2" and entry["stable_uid"] == key
            query(lib, view, TABLES, InspectTable(bits=1, table=string("uid:0000BEEF")), expected=STALE)
        execute(doc, MOVE, Move(block=string(c), anchor=string(p)), CONFLICT)
        execute(doc, DELETE, Delete(bits=1, block=string(c)), CONFLICT)
        assert read_zip(doc.save()) == read_zip(original)
        execute(doc, MOVE, Move(block=string(key), anchor=string(last)))
        moved = doc.save()
    assert tail.encode() in read_zip(moved)[MAIN]
    with Book(lib, env, moved) as doc:
        with pinned(doc) as view:
            details = query(lib, view, TABLES, InspectTable(bits=1, table=string(key.lower())))
            assert details["table_index"] == 0 and details["stable_uid"] == key and details["block_id"] == "T3"
        assert lines(doc, c)[0]["text"] == "Cell"
        execute(doc, 0x01030003, UpdateCells(table=string(key), cells=pool([dict(row=0, col=0, text="New\nLine")])))
        execute(doc, 0x01030001, AddTable(bits=769, data=pool([["A", "B"], ["", "D"]]),
                                        anchor=string(key), position=string("before")), changed=4)
        assert [p["text"] for p in story(doc) if p["table_depth"]] == ["A", "B", "", "D", "New", "Line"]
        saved = doc.save()
    root = ET.fromstring(reopen(lib, env, saved)[MAIN])
    cells = list(root.iter(W + "tc"))
    assert len(cells) == 5
    ids = [n.get(PID) for cell in cells for n in cell.iter(W + "p")]
    assert len(set(ids)) == len(ids) == 6 and all(ids) and ids[4] == c
    assert all(re.fullmatch("[0-7][0-9A-F]{7}", i) for i in ids) and not {last, p}.intersection(ids)
    with Book(lib, env, saved) as doc:
        assert_valid_zero(lib, doc)
        assert lines(doc, c)[0]["text"] == "New" and lines(doc, last)[0]["text"] == "End"
        with pinned(doc) as view:
            assert query(lib, view, TABLES, InspectTable(bits=1, table=string(key)))["table_index"] == 1
    twin = clean_source(table(para("000000aA", "Twin 1")) + table(para("000000AA", "Twin 2")))
    with Book(lib, env, twin) as doc, pinned(doc) as view:
        dup = string("uid:000000aa")
        query(lib, view, TABLES, InspectTable(bits=1, table=dup), expected=CONFLICT)
        execute(doc, MOVE, Move(block=dup, anchor=string("T2")), CONFLICT)
        execute(doc, 0x01030003, UpdateCells(table=dup, cells=pool([dict(row=0, col=0, text="wrong")])), CONFLICT)
        assert read_zip(doc.save()) == read_zip(twin)
    with Book(lib, env, clean_source(table(para("0000bEeF", "Native")))) as doc:
        execute(doc, 0x01030003, UpdateCells(table=string("uid:0000BEEF"), cells=pool([dict(row=0, col=0, text="Updated")])))
        xml = reopen(lib, env, doc.save())[MAIN]
        assert ET.fromstring(xml).find(".//" + W + "p").get(PID) == "0000bEeF"
        assert lines(doc, "0000beef")[0]["text"] == "Updated"


def shorter_table(lib, env):
    row = '<x:tr><x:tc><x:p><x:r><x:t>Drop</x:t></x:r></x:p></x:tc></x:tr>'
    tail = '<x:p  ><x:r><x:t>Tail</x:t></x:r></x:p>'
    grid = table('<x:p><x:r><x:t>Cell</x:t></x:r></x:p><x:p><x:r><x:t>Line</x:t></x:r></x:p>')
    data = clean_source(grid.replace('<x:tr>', row + '<x:tr>') + tail)
    with Book(lib, env, data) as doc:
        dropped, kept, second, last = map(uid, lines(doc))
        execute(doc, 0x01030006, DeleteRow(bits=2, table=string("table:0"), row=0))
        saved = doc.save()
    with Book(lib, env, saved) as doc:
        assert list(map(uid, lines(doc))) == [kept, second, last]
        lines(doc, dropped, STALE)
        execute(doc, 0x01030003, UpdateCells(table=string("uid:" + kept), cells=pool([dict(row=0, col=0, text="One")])))
        saved = doc.save()
    assert tail.encode() in reopen(lib, env, saved)[MAIN]
    with Book(lib, env, saved) as doc:
        assert list(map(uid, lines(doc))) == [kept, last]
        lines(doc, second, STALE)
        assert_valid_zero(lib, doc)


def template_rows(lib, env):
    tail = '<x:p ><x:r><x:t>Tail</x:t></x:r></x:p>'
    pattern = '<x:tr><x:tc><x:p><x:r><x:t>{{tasks.name}}</x:t></x:r></x:p></x:tc></x:tr>'
    original = clean_source(table(para("00000001", "Header")).replace('</x:tbl>', pattern + '</x:tbl>') + tail)
    for values in ([], [dict(name="One"), dict(name="Two")]):
        with Book(lib, env, original) as doc:
            header, template, last = map(uid, lines(doc))
            execute(doc, FILL, Fill(bits=2, tables=pool({"tasks": values})), changed=len(values) or 1)
            saved = doc.save()
        assert tail.encode() in reopen(lib, env, saved)[MAIN]
        with Book(lib, env, saved) as doc:
            keys = list(map(uid, lines(doc)))
            assert keys[0] == header and keys[-1] == last and len(set(keys)) == len(values) + 2
            if values:
                assert keys[1] == template and story(doc)[2]["paragraph_id"] == keys[2]
            else:
                lines(doc, template, STALE)


def identical_survivors(lib, env):
    raw = "<x:p  ><x:r><x:t>Same</x:t></x:r></x:p>"
    parts = read_zip(clean_source(raw * 3 + para("00000abC", "Native")))
    mc = "http://schemas.openxmlformats.org/markup-compatibility/2006"
    body = f'<x:body xmlns:m="{mc}" xmlns:oxpid0="urn:other" m:Ignorable=\'oxpid0\'>'
    parts[MAIN] = parts[MAIN].replace(b"<x:body>", body.encode())
    with Book(lib, env, make(parts.items())) as doc:
        a, b, c, last = map(uid, lines(doc))
        execute(doc, DELETE, Delete(bits=1, block=string(a)))
        saved = doc.save()
    assert read_zip(saved)[MAIN].count(raw.encode()) == 2
    with Book(lib, env, saved) as doc:
        lines(doc, a, STALE)
        assert list(map(uid, lines(doc))) == [b, c, last]
        execute(doc, DELETE, Delete(bits=1, block=string(b)))
        saved = doc.save()
    xml = read_zip(saved)[MAIN]
    assert xml.count(raw.encode()) == 1
    root = ET.fromstring(xml)
    assert root[0].get(f"{{{mc}}}Ignorable").split() == ["oxpid0", "oxpid1"]
    with Book(lib, env, saved) as doc:
        assert list(map(uid, lines(doc))) == [c, last]
        for key in (a, b):
            lines(doc, key, STALE)
        for key, old in ((c, "Same"), (last, "Native")):
            execute(doc, REPLACE, Replace(bits=10, block=string(key), old=string(old), new=string("Edited")))
        saved = doc.save()
        with Book(lib, env, saved) as reader:
            assert lines(reader) == lines(doc)
    ps = ET.fromstring(reopen(lib, env, saved)[MAIN])[0].findall(W + "p")
    assert [p.get(PID) for p in ps] == [c, "00000abC"]
    with Book(lib, env, saved) as doc:
        assert_valid_zero(lib, doc)
        assert list(map(uid, lines(doc))) == [c, last]
        assert [p["text"] for p in lines(doc)] == ["Edited", "Edited"]


def imported_copies(lib, env):
    raw = para("00000001", "Host")
    untouched = "<x:p ><x:r><x:t>Keep</x:t></x:r></x:p>"
    original = clean_source(raw + untouched)
    other = clean_source(para("00000001", "Copy") +
                         table('<x:p w:paraId="other"><x:r><x:t>Cell</x:t></x:r></x:p>') +
                         para("00000001", "Twin"))
    buf = C.create_string_buffer(other)
    with Book(lib, env, original) as doc:
        keep = uid(lines(doc)[-1])
        req = Merge(bits=13, data=Slice(C.addressof(buf), len(other), 1), anchor=string(keep), position=string("before"))
        execute(doc, MERGE, req, changed=3)
        execute(doc, MERGE, req, changed=3)
        ids = [uid(row) for row in lines(doc)]
        assert len(set(ids)) == len(ids) == 8 and ids[0] == "00000001" and ids[-1] == keep
        saved = doc.save()
    xml = reopen(lib, env, saved)[MAIN]
    assert raw.encode() in xml and untouched.encode() in xml
    ps = list(ET.fromstring(xml).iter(W + "p"))
    assert [p.get(PID) for p in ps] == ids[:-1] + [None]
    assert all(ps[i].get("{urn:unrelated}paraId") == "other" for i in (2, 5))
    with Book(lib, env, saved) as doc:
        assert_valid_zero(lib, doc)
        assert [uid(row) for row in lines(doc)] == ids
        execute(doc, SET, SetText(bits=2, block=string(ids[4]), value=string("Edited")))
        assert [p["text"] for p in lines(doc)] == ["Host", "Copy", "Cell", "Twin", "Edited", "Cell", "Twin", "Keep"]


def anchors_and_retry(lib, env):
    original = clean_source("")
    with Book(lib, env, original) as doc:
        for value in ("left", "remove", "right"):
            execute(doc, ADD, Add(bits=4, value=string(value)))
        left, old, right = map(uid, lines(doc))
        execute(doc, DELETE, Delete(bits=1, block=string(old)))
        before = read_zip(doc.save())
        for stale in (old, "FFFFFFFF"):
            execute(doc, DELETE, Delete(bits=1, block=string(stale)), STALE)
            execute(doc, ADD, Add(bits=7, value=string("invalid"), anchor=string(stale), position=string("before")), STALE)
            assert read_zip(doc.save()) == before
        execute(doc, ADD, Add(bits=23, anchor=string(left), position=string("after"),
                              value=string("second"), style=string("Heading1")))
        execute(doc, ADD, Add(bits=7, anchor=string(right), position=string("before"), value=string("third")))
        execute(doc, ADD, Add(bits=4, value=string("end")))
        keys = [uid(p) for p in lines(doc)]
        assert len(set(keys)) == 5 and keys[0] == left and keys[3] == right and old not in keys
        saved = doc.save()
    ps = ET.fromstring(reopen(lib, env, saved)[MAIN])[0].findall(W + "p")
    assert [p.get(PID) for p in ps] == keys
    assert ps[1].find("{*}pPr/{*}pStyle").get(W + "val") == "Heading1"
    with Book(lib, env, saved) as doc:
        assert [p["text"] for p in lines(doc)] == ["left", "second", "third", "right", "end"]
        assert [uid(p) for p in lines(doc)] == keys
        lines(doc, old, STALE)
        assert_valid_zero(lib, doc)


def pending_paragraphs(lib, env):
    with Book(lib, env, clean_source("")) as doc:
        execute(doc, ADD, Add(bits=4, value=string("First")))
        execute(doc, ADD, Add(bits=20, value=string("Heading"), style=string("Heading1")))
        execute(doc, ADD, Add(bits=4, value=string("")))
        pending = story(doc)
        assert [p["text"] for p in pending] == ["First", "Heading", ""]
        ids = [uid(lines(doc, f"p:{i}")[0]) for i in range(3)]
        assert len(set(ids)) == 3 and ids == [p["paragraph_id"] for p in pending]
        saved = doc.save()
    with Book(lib, env, saved) as doc:
        assert story(doc) == pending
        assert [uid(lines(doc, key)[0]) for key in ids] == ids
        assert_valid_zero(lib, doc)


def nested_and_native(lib, env):
    def box(label):
        return (f'<x:p><x:r><x:pict><v:shape xmlns:v="urn:schemas-microsoft-com:vml" id="{label}">'
                f'<v:textbox><x:txbxContent><x:p><x:r><x:t>{label}</x:t></x:r></x:p></x:txbxContent>'
                '</v:textbox></v:shape></x:pict></x:r></x:p>')
    keep = para("ABCD1234", "Intro")
    with Book(lib, env, clean_source(keep + box("First") + box("Second"))) as doc:
        execute(doc, MOVE, Move(bits=1, block=string("p:1"), anchor=string("ABCD1234"), position=string("before")))
        execute(doc, MOVE, Move(bits=1, block=string("p:2"), anchor=string("ABCD1234"), position=string("before")))
        before = story(doc)
        assert [p["textbox_depth"] for p in before] == [0, 1, 0, 1, 0]
        assert [p["text"] for p in before if p["textbox_depth"]] == ["First", "Second"]
        ids = [p["paragraph_id"] for p in before]
        assert len(set(ids)) == 5 and ids[-1] == "ABCD1234" and all(ids)
        lines(doc, ids[1], STALE)
        saved = doc.save()
    assert keep.encode() in reopen(lib, env, saved)[MAIN]
    with Book(lib, env, saved) as doc:
        assert story(doc) == before
        execute(doc, ADD, Add(bits=4, value=string("Appended")))
        saved = doc.save()
    with Book(lib, env, saved) as doc:
        after = story(doc)
        assert after[:5] == before and after[-1]["paragraph_id"] not in ids
        assert lines(doc, after[-1]["paragraph_id"])[0]["text"] == "Appended"


if __name__ == "__main__":
    run(Path(sys.argv[1]), [move_split_rollback, native_moves, conflicts_and_retry, cells_and_tables,
                            imported_copies, anchors_and_retry, identical_survivors, nested_and_native, shorter_table,
                            template_rows, strict_and_malformed, pending_paragraphs])
