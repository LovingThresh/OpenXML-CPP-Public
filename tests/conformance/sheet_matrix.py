"""Exercise matrix commands through the installed C ABI and inspect the persisted XLSX independently."""
import ctypes as C
from contextlib import contextmanager
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

from flat_opc import H, P, U, read_zip
from leases import String
from publication import Borrow, Changes, Key, PartChange, Receipt as PublishReceipt
from transactions import PART, Report
from vectors import make

I, B = C.c_uint32, C.c_uint8
APPEND, WRITE, CLEAR, COPY, READ = (0x02010000 + i for i in (1, 2, 3, 6, 9))
INVALID, MISMATCH, STALE, CANCELLED = 1001, 1003, 2001, 4001
ATOMIC, INCREMENTAL, DRY_RUN = range(3)
SOURCE = (Path(__file__).resolve().parents[1] / "fixtures/compatibility/baseline.xlsx").read_bytes()


class Slice(C.Structure):
    _fields_ = [("ptr", H), ("length", I), ("stride", I)]


class Cell(C.Structure):
    _fields_ = [("number", C.c_double), ("text", String), ("xf", I),
                ("kind", B), ("boolean", B), ("error", B), ("style", B)]


class Request(C.Structure):
    _fields_ = [("size", I), ("reserved", I), ("bits", U), ("bits_hi", U), ("sheet", String), ("cells", Slice),
                ("row", I), ("col", I), ("rows", I), ("cols", I), ("mode", B),
                ("calc", B), ("preserve", B), ("spill", B)]


class Receipt(C.Structure):
    _fields_ = [("size", I), ("reserved", I), ("bits", U), ("bits_hi", U), ("revision", U),
                ("processed", U), ("failed", U), ("status", C.c_int32), ("tail", I)]


def string(value):
    raw = value.encode()
    return String(raw, len(raw), 0)


def cell(value):
    if isinstance(value, bool):
        return Cell(kind=3, boolean=value)
    if isinstance(value, str):
        return Cell(kind=2, text=string(value))
    if value is None:
        return Cell()
    if isinstance(value, Cell):
        return value
    return Cell(kind=1, number=value)


def request(values, rows=1, row=1, col=1, mode=ATOMIC, sheet="sheet:0"):
    data = (Cell * len(values))(*(cell(v) for v in values))
    q = Request(C.sizeof(Request), 0, 0, 0, string(sheet), Slice(C.addressof(data), len(data), C.sizeof(Cell)),
                row, col, rows, len(data) // rows, mode)
    q.storage = data
    return q


class Book:
    def __init__(self, lib, env, source=SOURCE):
        self.lib, self.env, self.doc = lib, env, H()
        assert not lib.openxml_doc_open_zip(env, source, len(source), None, C.byref(self.doc))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.lib.openxml_doc_release(self.doc)

    def revision(self):
        state, rev = I(), U()
        assert not self.lib.openxml_doc_state(self.doc, C.byref(state), C.byref(rev))
        return rev.value

    def write(self, q, expected=0, tx=None, cancel=None):
        receipt = Receipt()
        code = self.lib.openxml_cmd_exec_cancelable(self.doc, tx, WRITE, C.byref(q),
                                                     C.byref(receipt), None, cancel)
        assert code == expected, (code, expected, q.mode)
        return receipt

    def save(self):
        lease, buf, size = H(), H(), U()
        assert not self.lib.openxml_doc_save_zip(self.doc, C.byref(lease), None)
        assert not self.lib.openxml_blob_data(lease, C.byref(buf), C.byref(size))
        data = C.string_at(buf, size.value)
        self.lib.openxml_blob_release(lease)
        return data


def cells(data):
    root = ET.fromstring(read_zip(data)[PART])
    all_cells = root.findall(".//{*}sheetData/{*}row/{*}c")
    by_ref = {c.get("r"): c for c in all_cells}
    assert len(by_ref) == len(all_cells)
    return by_ref


def execution_modes(lib, env):
    for mode in (ATOMIC, INCREMENTAL, DRY_RUN):
        with Book(lib, env) as book:
            before = book.revision()
            result = book.write(request([42, float("nan"), 44, 45], 2, mode=mode), INVALID)
            count = int(mode == INCREMENTAL)
            assert (result.processed, result.failed, result.status) == (count, 1, INVALID)
            assert result.revision == book.revision() == before + count
            saved = book.save()
            if not count:
                assert read_zip(saved) == read_zip(SOURCE)
            with Book(lib, env, saved) as fresh:
                check = cells(fresh.save())
                assert [check[k].findtext("{*}v") for k in ("B2", "C2", "B3", "C3")] == [
                    "42" if count else "2", "3.5", "4", "5"]
            preview = book.write(request([7, 8], mode=DRY_RUN))
            assert preview.processed == 2 and preview.failed == 2**64 - 1
            assert read_zip(book.save()) == read_zip(saved)
            result = book.write(request([7, 8]))
            assert result.revision == before + count + 1
            assert cells(book.save())["C2"].findtext("{*}v") == "8"


def dense_roundtrip(lib, env):
    for rows in (100, 500, 1000):
        values = [r * 10 + c if rows == 100 or c % 2 == 0 else f"cat-{r % 25}"
                  for r in range(1, rows + 1) for c in range(10)]
        with Book(lib, env) as book:
            result = book.write(request(values, rows, 0, 0, sheet="Baseline"))
            assert result.processed == len(values)
            saved = book.save()
        other, original = read_zip(saved), read_zip(SOURCE)
        assert set(other) == set(original)
        assert all(other[key] == original[key] for key in other if key != PART)
        with Book(lib, env, saved) as reopened:
            table = cells(reopened.save())
            assert len(table) == len(values)
            result = read(reopened, f"A1:J{rows}")
            assert [v for row in result for v in row] == values
            if rows == 100:
                assert read(reopened, "I99:J100") == [[998, 999], [1008, 1009]]
            for i, value in enumerate(values):
                x = table[f"{chr(65 + i % 10)}{i // 10 + 1}"]
                actual = x.findtext("{*}is/{*}t") if isinstance(value, str) else x.findtext("{*}v")
                assert actual == str(value), (i, value, actual)
            assert table["A1"].get("s") == "1"


class Node(C.Structure):
    _fields_ = [("integer", C.c_int64), ("number", C.c_double), ("parent", I), ("key", I),
                ("key_len", I), ("text", I), ("text_len", I), ("kind", B), ("reserved", B), ("flags", C.c_uint16)]


HEADER = [("size", I), ("reserved", I), ("bits", U), ("bits_hi", U)]


class Tree(C.Structure):
    _fields_ = HEADER + [("nodes", Slice), ("pool", String)]


class Result(C.Structure):
    # The result pool has a byte count and no trailing NUL. c_char_p would
    # implicitly call strlen while fetching the field.
    _fields_ = HEADER + [("revision", U), ("nodes", Slice), ("pool", H), ("length", I), ("pad", I)]


class Read(C.Structure):
    _fields_ = HEADER + [("sheet", String), ("address", String), ("resolve", String),
                         ("calc", B), ("ids", B), ("styles", B)]


class Clear(C.Structure):
    _fields_ = HEADER + [("sheet", String), ("address", String), ("scope", String)]


class Copy(C.Structure):
    _fields_ = HEADER + [("sheet", String), ("source", String), ("dest", String),
                         ("values", B), ("formulas", B), ("formats", B), ("adjust", B)]


class Append(C.Structure):
    _fields_ = HEADER + [("sheet", String), ("values", C.POINTER(Tree)), ("col", I)]


@contextmanager
def pinned(book):
    handle = H()
    assert not book.lib.openxml_view_acquire(book.doc, C.byref(handle))
    try:
        yield handle
    finally:
        book.lib.openxml_view_release(handle)


def query(lib, view, address, expected=0, sheet="sheet:0", styles=False):
    req = Read(C.sizeof(Read), 0, 11 if styles else 3, 0, string(sheet), string(address), string("stored"), 1, 2)
    result = H()
    status = lib.openxml_view_exec(view, READ, C.byref(req), C.byref(result), None)
    assert status == expected, (status, expected, address)
    if status:
        assert not result
        return
    revision, data = decode_result(lib, result)
    assert data["sheet"] == sheet and data["range"] == address
    return revision, data


def decode_result(lib, result):
    try:
        value = lib.openxml_result_as_value(result).contents
        assert value.nodes.stride == C.sizeof(Node)
        pool, items = C.string_at(value.pool, value.length), []
        for index in range(value.nodes.length):
            n = Node.from_address(value.nodes.ptr + index * value.nodes.stride)
            item = [{}, [], pool[n.text:n.text+n.text_len].decode(), n.integer, n.number, bool(n.integer), None][n.kind]
            items.append(item)
            if index:
                parent = items[n.parent]
                if isinstance(parent, dict):
                    parent[pool[n.key:n.key+n.key_len].decode()] = item
                else:
                    parent.append(item)
        return value.revision, items[0]
    finally:
        lib.openxml_result_release(result)


def read(book, address, sheet="sheet:0"):
    with pinned(book) as view:
        revision, result = query(book.lib, view, address, sheet=sheet)
        assert revision == book.revision()
        return result["rows"]


def edit(book, op, req, expected=0):
    receipt = (U * 2)()
    code = book.lib.openxml_cmd_exec(book.doc, None, op, C.byref(req), C.byref(receipt), None)
    assert code == expected, (op, code, expected)
    if not code:
        assert receipt[0] == book.revision()
    return receipt[1]


def clear(book, address, scope="contents", expected=0, sheet="sheet:0"):
    return edit(book, CLEAR, Clear(C.sizeof(Clear), 0, 3, 0, string(sheet), string(address), string(scope)), expected)


def copy(book, source, dest, expected=0):
    return edit(book, COPY, Copy(C.sizeof(Copy), 0, 0, 0, String(), string(source), string(dest)), expected)


def append(book, rows, col=0, expected=0):
    nodes, pool = [Node(parent=2**32-1, kind=1)], b""
    for row in rows:
        parent = len(nodes)
        nodes.append(Node(kind=1))
        for v in row:
            if isinstance(v, str):
                raw = v.encode()
                nodes.append(Node(parent=parent, kind=2, text=len(pool), text_len=len(raw)))
                pool += raw
            else:
                nodes.append(Node(integer=v or 0, parent=parent, kind=6 if v is None else 5 if isinstance(v, bool) else 3))
    data = (Node * len(nodes))(*nodes)
    tree = Tree(C.sizeof(Tree), 0, 0, 0, Slice(C.addressof(data), len(nodes), C.sizeof(Node)), String(pool, len(pool), 0))
    return edit(book, APPEND, Append(C.sizeof(Append), 0, 2, 0, String(), C.pointer(tree), col), expected)


def formula(text):
    return Cell(kind=4, text=string(text))


def sparse_sheet(data):
    parts = read_zip(SOURCE)
    parts[PART] = (f'<x:worksheet xmlns:x="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
                   f'<x:dimension ref="A1"/>{data}</x:worksheet>').encode()
    return make(parts.items())


EMPTY = sparse_sheet("<x:sheetData/>")


def edge_and_stride(lib, env):
    class Padded(C.Structure):
        _fields_ = [("cell", Cell), ("pad", U)]
    with Book(lib, env, EMPTY) as book:
        q = request([1, 2], row=1048575, col=16382)
        padded = (Padded * 2)(Padded(cell(11), 4), Padded(cell("  你好<&>  "), 7))
        q.cells = Slice(C.addressof(padded), 2, C.sizeof(Padded))
        assert book.write(q).processed == 2
        assert read(book, "XFC1048576:XFD1048576") == [[11, "  你好<&>  "]]
        saved, before = read_zip(book.save()), book.revision()
        assert ET.fromstring(saved[PART]).find("{*}dimension").get("ref") == "A1:XFD1048576"
        for stride in (0, 31, 33):
            q.cells.stride = stride
            book.write(q, MISMATCH)
        for mode in (ATOMIC, INCREMENTAL, DRY_RUN):
            for row, col in [(1048575, 0), (0, 16383), (2**32-1, 0), (0, 2**32-1)]:
                book.write(request([1, 2, 3, 4], 2, row, col, mode), INVALID)
            for bad in [float("inf"), Cell(kind=3, boolean=2), Cell(kind=5, error=8),
                        Cell(kind=1, style=2, xf=65489), formula("=SUM(")]:
                result = book.write(request([bad], mode=mode), INVALID)
                assert result.processed == 0 and result.failed == 0
        for attr, value in [("rows", 0), ("cols", 3), ("rows", 2**32-1), ("mode", 3)]:
            q = request([1, 2])
            setattr(q, attr, value)
            book.write(q, INVALID)
        for locator in ("sheet:1", "missing", "sheet:-1"):
            book.write(request([42], sheet=locator), STALE)
        with pinned(book) as view:
            for address in ("", "A0", "Z00", "XFE1", "A1048577", "C2:A1", "A1:Z", "A1::B1", "A1!"):
                query(lib, view, address, INVALID)
                clear(book, address, expected=INVALID)
            query(lib, view, "A1:XFD1048576", 3005)
        copy(book, "A1:B2", "XFD1048576", INVALID)
        assert book.revision() == before and read_zip(book.save()) == saved
        assert clear(book, "A1:XFD1048576", "all") == 2
        assert read(book, "XFD1048576") == [[None]]


def append_limit(lib, env):
    with Book(lib, env) as book:
        assert append(book, [[8, "text", True], [9, None, False]], col=1) == 2
        assert read(book, "B5:D6") == [[8, "text", True], [9, None, False]]
        book.write(request([7], row=1048574, col=0))
        before = book.revision()
        for values in ([[8], [9]], [[1, 2], [3]], [], [[]]):
            append(book, values, expected=INVALID)
        append(book, [[8, 9]], col=16383, expected=INVALID)
        assert book.revision() == before
        assert read(book, "A1048575:A1048576") == [[7], [None]]
        assert append(book, [[8]]) == 1
        append(book, [[9]], expected=INVALID)
        with Book(lib, env, book.save()) as reopened:
            assert read(reopened, "A1048575:A1048576") == [[7], [8]]


def typed_values(lib, env):
    parts = read_zip(SOURCE)
    parts["xl/workbook.xml"] = parts["xl/workbook.xml"].replace(
        b"</sheets>", b'<sheet name="Values" sheetId="2" r:id="rId55"/></sheets>')
    parts["xl/_rels/workbook.xml.rels"] = parts["xl/_rels/workbook.xml.rels"].replace(
        b"</Relationships>", b'<Relationship Id="rId55" Type="http://schemas.openxmlformats.org/officeDocument/'
        b'2006/relationships/worksheet" Target="/xl/worksheets/other.xml"/></Relationships>')
    parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(
        b"</Types>", b'<Override PartName="/xl/worksheets/other.xml" ContentType="application/'
        b'vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/></Types>')
    parts["xl/worksheets/other.xml"] = read_zip(EMPTY)[PART]
    bad = parts.copy()
    rels = "xl/_rels/workbook.xml.rels"
    bad[rels] = bad[rels].replace(b"2006/relationships/worksheet", b"relationships/worksheet")
    with Book(lib, env, make(bad.items())) as book:
        book.write(request([9], sheet="sheet:1"), STALE)
        assert read_zip(book.save()) == bad
    with Book(lib, env, make(parts.items())) as book:
        book.write(request([9], row=2, col=2, sheet="sheet:1"))
        book.write(request(["", 0, False, None], rows=2, sheet="Values"))
        book.write(request([1, 2], rows=2, col=3, sheet="Values"))
        clear(book, "D2", sheet="Values")
        clear(book, "D3:D4", sheet="Values")
        saved = book.save()
        assert read_zip(saved)[PART] == parts[PART]
    with Book(lib, env, saved) as reopened:
        result = read(reopened, "B2:D3", "Values")
        assert result == [["", 0, None], [False, 9, None]]
        assert type(result[0][1]) is float and result[1][0] is False
        assert read(reopened, "B2", "Baseline") == [[2]]


def copy_and_styles(lib, env):
    with Book(lib, env) as book:
        with pinned(book) as view:
            _, data = query(lib, view, "A1:B4", styles=True)
            assert data["rows"][0][0] == "Item" and data["style_ids"][0][0] == 1
            assert data["rows"][-1] == ["Total", "=SUM(B2:B3)"]
        assert copy(book, "A1:B4", "D1") == 8
        # Values-only copies use the cached number. Format-only copies
        # preserve the destination's value, including rich text and formulas.
        edit(book, COPY, Copy(C.sizeof(Copy), 0, 4, 0, String(), string("B4"), string("F4"), 0, 1))
        assert read(book, "F4") == [[6]]
        edit(book, COPY, Copy(C.sizeof(Copy), 0, 6, 0, String(), string("A1"), string("F4"), 1, 1))
        assert read(book, "F4") == [[6]] and cells(book.save())["F4"].get("s") == "1"
        assert read(book, "D4:E4") == [["Total", "=SUM(E2:E3)"]]
        f = '=SUM($B2:C$3,$D$4,"A1",LOG10(A1))'
        book.write(request([1, 2, formula(f), Cell(kind=5, error=7)], row=1, col=6))
        copy(book, "G2:J2", "H2")
        assert read(book, "G2:K2") == [[1, 1, 2, '=SUM($B2:D$3,$D$4,"A1",LOG10(B1))', "#N/A"]]
        clear(book, "A1", "formats")
        assert "s" not in cells(book.save())["A1"].attrib
        assert read(book, "A1") == [["Item"]]
        clear(book, "D1", "contents")
        assert cells(book.save())["D1"].get("s") == "1" and read(book, "D1") == [[None]]
        q = request(["no style"], row=0, col=1)
        q.bits, q.preserve = 2, 1
        book.write(q)
        assert "s" not in cells(book.save())["B1"].attrib
        q.storage[0] = Cell(kind=1, number=4, style=2, xf=1)
        book.write(q)
        assert cells(book.save())["B1"].get("s") == "1"


def pinned_edits(lib, env):
    values = [[1, True, None, "你好"], [2, False, 3.5, "001"]]
    with Book(lib, env, EMPTY) as book:
        book.write(request(sum(values, []), 2))
        saved = book.save()
    with Book(lib, env, saved) as book, pinned(book) as view:
        with Book(lib, env, saved) as other:
            other.write(request([999]))
            assert read(other, "B2") == [[999]]
        assert read(book, "B2:E3") == values
        book.write(request([22, None]))
        before = book.revision()
        assert read(book, "B2:C2") == [[22, True]]
        tx = H()
        assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
        book.write(request([777, 888]), tx=tx)
        book.write(request([999, formula("=SUM(")], row=2), INVALID, tx=tx)
        lib.openxml_tx_release(tx)
        assert book.revision() == before
        assert read(book, "B2:E3") == [[22, True, None, "你好"], values[1]]
        assert query(lib, view, "B2:E3")[1]["rows"] == values


def snapshot_revisions(lib, env):
    with Book(lib, env, EMPTY) as book:
        book.write(request([10], row=0, col=0))
        first = H()
        assert not lib.openxml_view_acquire(book.doc, C.byref(first))
        book.write(request([20], row=0, col=0))
        with pinned(book) as second:
            after, data = query(lib, second, "A1")
            assert data["rows"] == [[20]]
    before, data = query(lib, first, "A1")
    assert data["rows"] == [[10]] and before + 1 == after
    lib.openxml_view_release(first)


def late_formula(lib, env):
    matrix = [item for i in range(5000) for item in (i, i + 1)]
    matrix[-1] = formula("=SUM(")
    for preview in (True, False):
        for best_effort in (True, False):
            with Book(lib, env, EMPTY) as book:
                book.write(request([7, 8, 9, 10], 2, 0, 0))
                before = book.revision()
                mode = DRY_RUN if preview else ATOMIC
                tx = H()
                if not best_effort:
                    assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
                book.write(request([42], row=0, col=2, mode=mode), tx=tx)
                result = book.write(request(matrix, 5000, 0, 0, mode), INVALID, tx=tx)
                assert result.processed == 0 and result.failed == 9999
                if best_effort:
                    book.write(request([43], row=1, col=2, mode=mode))
                else:
                    lib.openxml_tx_release(tx)
                committed = best_effort and not preview
                assert book.revision() == before + 2 * committed
                assert read(book, "A1:C2") == [[7, 8, 42 if committed else None], [9, 10, 43 if committed else None]]
                assert read(book, "A4999:B5000") == [[None, None], [None, None]]
    with Book(lib, env, EMPTY) as book:
        result = book.write(request(matrix, 5000, 0, 0, INCREMENTAL), INVALID)
        assert result.processed == result.failed == 9999
        assert read(book, "A4999:B5000") == [[4998, 4999], [4999, None]]


def pending_literal(lib, env):
    for target in (0, 1):
        with Book(lib, env, EMPTY) as book:
            book.write(request([10, 20, 30, 40], 2, 0, 0))
            stored = book.save()
        with Book(lib, env, stored) as book:
            book.write(request([123456789], row=0, col=0))
            before = book.revision()
            book.write(request([-1], row=0, col=target, mode=DRY_RUN))
            assert book.revision() == before
            tx = H()
            assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
            book.write(request([999], row=0, col=target), tx=tx)
            book.write(request([formula("=SUM(")]), INVALID, tx=tx)
            lib.openxml_tx_release(tx)
            assert book.revision() == before and read(book, "A1:B2") == [[123456789, 20], [30, 40]]
            book.write(request([-3]))
            saved = book.save()
        with Book(lib, env, saved) as reopened:
            assert read(reopened, "A1:B2") == [[123456789, 20], [30, -3]]


def cancel_rollback_replay(lib, env):
    assert not lib.openxml_env_record(env, 1)
    with Book(lib, env) as book:
        before = book.revision()
        cancel = H()
        assert not lib.openxml_cancel_create(env, C.byref(cancel))
        assert not lib.openxml_cancel_request(cancel)
        q = request([17, 18, 19, 20], 2)
        book.write(q, CANCELLED, cancel=cancel)
        lib.openxml_cancel_release(cancel)
        assert book.revision() == before and read_zip(book.save()) == read_zip(SOURCE)
        tx, mark, candidate = H(), U(), U()
        assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
        book.write(q, tx=tx)
        assert not lib.openxml_tx_savepoint(tx, C.byref(mark))
        book.write(request([88, 89]), tx=tx)
        assert not lib.openxml_tx_rollback_to(tx, mark)
        assert not lib.openxml_tx_prepare(tx, C.byref(candidate), None)
        assert not lib.openxml_tx_publish(tx, candidate)
        lib.openxml_tx_release(tx)
        assert book.revision() == before + 1 and read(book, "B2:C3") == [[17, 18], [19, 20]]
        q.storage[0].number = -777
        book.write(request([1234], mode=DRY_RUN))
        book.write(request([71, float("nan")], mode=INCREMENTAL), INVALID)
        append(book, [["owned", 2]])
        copy(book, "A5:B5", "B6")
        clear(book, "A5")
        assert read(book, "B6:C6") == [["owned", 2]]
        replay = H()
        assert not lib.openxml_doc_replay(book.doc, C.byref(replay))
        with pinned(book) as live:
            second = H()
            assert not lib.openxml_view_acquire(replay, C.byref(second))
            assert query(lib, live, "A1:D6") == query(lib, second, "A1:D6")
            lib.openxml_view_release(second)
        lib.openxml_doc_release(replay)
    assert not lib.openxml_env_record(env, 0)


def formula_package(sheets, reverse_links=False):
    """Construct small, independently ordered worksheets from row/merge XML."""
    from sheet_pivot import minimal_xlsx
    parts = read_zip(minimal_xlsx())
    ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
    rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
    names, links = [], []
    for n, (name, xml) in enumerate(sheets, 1):
        path = f"xl/worksheets/sheet{n}.xml"
        names.append(f'<sheet name="{name}" sheetId="{n}" r:id="s{n}"/>')
        links.append(f'<Relationship Id="s{n}" Type="{rel}/worksheet" Target="/{path}"/>')
        parts[path] = f'<worksheet xmlns="{ns}">{xml}</worksheet>'.encode()
        if n > 1:
            override = (f'<Override PartName="/{path}" ContentType="application/'
                        'vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>')
            parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace(
                b"</Types>", override.encode() + b"</Types>")
    parts["xl/workbook.xml"] = (
        f'<workbook xmlns="{ns}" xmlns:r="{rel}"><sheets>{"".join(names)}</sheets>'
        '<definedNames><definedName name="Rate">Input!$A$1</definedName></definedNames></workbook>').encode()
    if reverse_links:
        links.reverse()
    parts["xl/_rels/workbook.xml.rels"] = (
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        f'{"".join(links)}<Relationship Id="styles" Type="{rel}/styles" Target="styles.xml"/>'
        '</Relationships>').encode()
    return make(parts.items())


def formula_returns(lib, env):
    inputs = ('<sheetData><row r="1"><c r="A1"><v>1</v></c>'
              '<c r="B1"><f>Mid!A1+1</f><v>3</v></c>'
              '<c r="C1"><f>Input!$B$1+1</f><v>4</v></c>'
              '<c r="D1"><f>SUM(B1:C1)</f><v>7</v></c>'
              '<c r="E1"><f>F1+D1</f><v>8</v></c><c r="F1"><f>E1</f><v>8</v></c>'
              '<c r="G1"><f>H1</f><v>41</v></c><c r="H1"><f>G1</f><v>42</v></c>'
              '<c r="I1"><f>Rate</f><v>1</v></c>'
              '<c r="J1"><f>INDIRECT("A1")</f><v>1</v></c>'
              '<c r="K1"><f>SUM(Sales[Qty])</f><v>1</v></c>'
              '<c r="L1"><f>K1+2</f><v>3</v></c>'
              '<c r="M1"><f>LOG10(100)</f><v>2</v></c>'
              '<c r="N1" t="str"><f>"Mid!A1"</f><v>Mid!A1</v></c>'
              '<c r="O1" t="b"><f>B1&gt;0</f><v>1</v></c>'
              '<c r="P1"><f>SUM(\'mId\'!$A$1:$A$9)</f><v>2</v></c>'
              '<c r="Q1"><f>SUM(Mid!Z1:Z3)</f><v>0</v></c>'
              '</row><row r="2"><c r="Z2"><v>8</v></c></row></sheetData>')
    mid = ('<sheetData><row r="1"><c r="A1"><f>Input!A1+1</f><v>2</v></c>'
           '<c r="B1"><f>Input!C1</f></c><c r="C1"><f>B1</f><v>4</v></c>'
           '<c r="D1"><f>SUM(Input!$A:$A)</f><v>1</v></c>'
           '<c r="E1"><f>SUM(Input!$1:$1)</f><v>1</v></c>'
           '<c r="F1"><f>SUM(Input!2:3)</f><v>8</v></c>'
           '<c r="G1"><f>SUM(Input!Z:Z)</f><v>8</v></c></row></sheetData>')
    for order in (False, True):
        sheets = [("Input", inputs), ("Mid", mid)]
        if order:
            sheets.reverse()
        for reverse_links in (False, True):
            source = formula_package(sheets, reverse_links)
            before = read_zip(source)
            for op in (WRITE, CLEAR, COPY):
                with Book(lib, env, source) as book:
                    if op == WRITE:
                        book.write(request([10], row=0, col=0, sheet="Input"))
                    elif op == CLEAR:
                        clear(book, "A1", sheet="Input")
                    else:
                        edit(book, COPY, Copy(C.sizeof(Copy), 0, 1, 0, string("Input"), string("Z2"), string("A1")))
                    saved = book.save()
                after = read_zip(saved)
                for n, (name, _) in enumerate(sheets, 1):
                    path = f"xl/worksheets/sheet{n}.xml"
                    keep = {"G1", "H1", "M1", "N1", "Q1"} if name == "Input" else {"F1", "G1"}
                    actual = {c.get("r"): c for c in ET.fromstring(after[path]).iterfind(".//{*}c")}
                    for c in ET.fromstring(before[path]).iterfind(".//{*}c"):
                        if c.find("{*}f") is None:
                            continue
                        addr = c.get("r")
                        assert actual[addr].findtext("{*}f") == c.findtext("{*}f")
                        if addr in keep:
                            assert ET.tostring(actual[addr]) == ET.tostring(c)
                        else:
                            assert actual[addr].find("{*}v") is None and "t" not in actual[addr].attrib, (op, name, addr)
                for path in before.keys() - {"xl/worksheets/sheet1.xml", "xl/worksheets/sheet2.xml"}:
                    assert before[path] == after[path]
                with Book(lib, env, saved) as reopened:
                    assert read(reopened, "A1", "Input") == [[{WRITE: 10, CLEAR: None, COPY: 8}[op]]]
                    assert read_zip(reopened.save()) == after


def merge_prefix(lib, env):
    source = formula_package([("Input", (
        '<sheetData><row r="1"><c r="A1"><v>9</v></c><c r="D1"><f>A2</f><v>1</v></c>'
        '<c r="E1"><f>B2</f><v>2</v></c><c r="F1"><f>B1</f><v>3</v></c></row>'
        '<row r="2"><c r="A2"><v>1</v></c></row></sheetData>'
        '<mergeCells count="3"><mergeCell ref="Z2:Z8"/><mergeCell ref="A2:B3"/>'
        '<mergeCell ref="A1:B1"/></mergeCells>'))])
    for mode in (ATOMIC, DRY_RUN, INCREMENTAL):
        with Book(lib, env, source) as book:
            before = book.revision()
            receipt = book.write(request([10, None, 11, 12], 2, 0, 0, mode), 2005)
            partial = mode == INCREMENTAL
            assert receipt.failed == 3 and receipt.processed == (3 if partial else 0)
            assert receipt.revision == book.revision() == before + int(partial)
            saved = book.save()
            if not partial:
                assert read_zip(saved) == read_zip(source)
            else:
                table = cells(saved)
                assert table["D1"].find("{*}v") is None
                assert table["E1"].findtext("{*}v") == "2" and table["F1"].findtext("{*}v") == "3"
                assert table["A1"].findtext("{*}v") == "10" and table["A2"].findtext("{*}v") == "11"
            with Book(lib, env, saved) as reopened:
                for row, col in ((2, 0), (1, 1), (2, 1)):
                    assert reopened.write(request([7], row=row, col=col), 2005).failed == 0
                assert read_zip(reopened.save()) == read_zip(saved)


class Calculate(C.Structure):
    _fields_ = HEADER + [("sheet", String), ("cells", H), ("max_count", I), ("max_steps", I)]


def sparse_formula_fill(lib, env):
    class Fill(C.Structure):
        _fields_ = HEADER + [("sheet", String), ("source", String), ("count", I), ("until", I)]

    rows = ('<sheetData><row r="1"><c r="A1"><f>1</f><v>1</v></c>'
            '<c r="C1"><f>2</f><v>2</v></c>'
            '<c r="D1"><f>A2+C2</f><v>0</v></c><c r="E1"><f>B2</f><v>0</v></c></row></sheetData>')
    req = Fill(C.sizeof(Fill), 0, 3, 0, string("Input"), string("A1:C1"), 1)
    for merge in ("A2:B2", "B2:C2"):
        xml = rows + f'<mergeCells count="1"><mergeCell ref="{merge}"/></mergeCells>'
        source = formula_package([("Input", xml)])
        with Book(lib, env, source) as book:
            if merge == "B2:C2":
                before = book.revision()
                edit(book, 0x02030002, req, 2005)
                assert book.revision() == before and read_zip(book.save()) == read_zip(source)
            else:
                assert edit(book, 0x02030002, req) == 2
                table = cells(book.save())
                assert table["D1"].find("{*}v") is None
                assert table["E1"].findtext("{*}v") == "0" and "B2" not in table


def formula_cache_identity(lib, env):
    # Warm a negative lookup, then put a cached formula at the same URI.
    # A URI-only cache would hide the new dependency.
    source = formula_package([("Input", '<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>'),
                              ("Mid", '<sheetData/>')])
    with Book(lib, env, source) as book:
        book.write(request([2], row=0, col=0))
        book.write(request([formula("=Input!A1+1")], row=0, col=0, sheet="Mid"))
        edit(book, 0x02030003, Calculate(C.sizeof(Calculate)))
        saved = read_zip(book.save())
        path = "xl/worksheets/sheet2.xml"
        assert b"<f>Input!A1+1</f><v>3</v>" in saved[path]
        book.write(request([4], row=0, col=0))
        assert b"<f>Input!A1+1</f></c>" in read_zip(book.save())[path]


def formula_budget_rollback(lib):
    # Shared baseline and output each fit separately. The temporary graph
    # for this many dependencies cannot fit the staging budget.
    class Options(C.Structure):
        _fields_ = HEADER + [("limits", U * 7), ("hook", H), ("context", H)]

    options = Options(C.sizeof(Options), 0, 1 << 3)
    options.limits[3] = 256 << 10
    env = H()
    assert not lib.openxml_env_create(C.byref(options), C.byref(env))
    rows = "".join(f'<row r="{i}"><c r="A{i}"><f>A{i+1}</f><v>1</v></c></row>' for i in range(1, 10001))
    source = formula_package([("Input", f'<sheetData>{rows}<row r="10001"><c r="A10001"><v>1</v></c></row></sheetData>')])
    try:
        with Book(lib, env, source) as book:
            before = book.revision()
            for mode in (ATOMIC, INCREMENTAL):
                receipt = book.write(request([9], row=10000, col=0, mode=mode), 3001)
                assert receipt.revision == book.revision() == before and receipt.processed == 0
                assert read_zip(book.save()) == read_zip(source)
    finally:
        assert not lib.openxml_env_destroy(env)


def protected_formulas(lib, env):
    for kind in ("array", "shared", "dataTable"):
        xml = (f'<x:sheetData><x:row r="1"><x:c r="A1"><x:f t="{kind}" si="0" ref="A1:B2">C1:D2</x:f>'
               '<x:v>1</x:v></x:c></x:row></x:sheetData>')
        source = sparse_sheet(xml)
        with Book(lib, env, source) as book:
            for mode in (ATOMIC, INCREMENTAL, DRY_RUN):
                book.write(request([99], mode=mode), 2005)
            clear(book, "A1", expected=2005)
            copy(book, "C3", "B2", 2005)
            assert book.revision() == 0 and read_zip(book.save()) == read_zip(source)
            text = "a\\rb & 1234567890123456789\\r\\n"
            book.write(request([text], row=2, col=2))
            with Book(lib, env, book.save()) as reopened:
                assert read(reopened, "C3") == [[text]]


def staged_preview(lib, env):
    key = Key(string("sheet"), 1, string("same-key"))
    with Book(lib, env) as book, pinned(book) as old:
        base = Borrow()
        assert not lib.openxml_view_borrow(old, C.byref(base))
        for preview, number, replay in [(True, 6, False), (False, 7, False), (False, 7, True)]:
            tx, stage, lease = H(), H(), H()
            assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
            book.write(request([number, 99], mode=DRY_RUN if preview else ATOMIC), tx=tx)
            assert not lib.openxml_tx_stage(tx, 0, C.byref(key), preview, None, C.byref(stage))
            lib.openxml_tx_release(tx)
            result = PublishReceipt()
            code = lib.openxml_stage_finalize_memory(stage, C.byref(lease), C.byref(result))
            lib.openxml_stage_release(stage)
            if preview:
                assert code == 2005 and not lease and book.revision() == 0
                assert read_zip(book.save()) == read_zip(SOURCE)
            else:
                assert not code and result.replayed == replay and result.revision == book.revision() == 1
                lib.openxml_blob_release(lease)
                assert read(book, "B2:C2") == [[7, 99]]
        with pinned(book) as current:
            changes, part = Changes(), PartChange()
            assert not lib.openxml_view_changes(current, C.byref(base), C.byref(changes), C.byref(part), 1)
            assert (changes.base, changes.revision, changes.count, changes.reported) == (0, 1, 1, 1)
            assert C.string_at(part.uri, part.length).decode().lstrip("/") == PART
        report = Report()
        assert not lib.openxml_doc_validate(book.doc, None, C.byref(report), None, 0, None)
        assert not report.introduced


def transaction_prefix_rollback(lib, env):
    with Book(lib, env) as book:
        tx = H()
        assert not lib.openxml_tx_begin(book.doc, None, C.byref(tx))
        book.write(request([8]), tx=tx)
        result = book.write(request([10, float("nan")], mode=INCREMENTAL), INVALID, tx=tx)
        assert (result.processed, result.failed, result.revision) == (0, 1, 0)
        lib.openxml_tx_release(tx)
        assert book.revision() == 0 and read_zip(book.save()) == read_zip(SOURCE)
        book.write(request([10, 11]))
        assert read(book, "B2:C2") == [[10, 11]]


def run(path):
    assert (C.sizeof(Cell), C.sizeof(Request), C.sizeof(Receipt)) == (32, 80, 56)
    lib = C.CDLL(str(path.resolve()))
    lib.openxml_doc_open_zip.argtypes = [H, H, U, H, P]
    lib.openxml_doc_save_zip.argtypes = [H, P, H]
    lib.openxml_blob_data.argtypes = [H, P, C.POINTER(U)]
    lib.openxml_cmd_exec_cancelable.argtypes = [H, H, I, H, H, P, H]
    lib.openxml_result_as_value.restype = C.POINTER(Result)
    lib.openxml_tx_rollback_to.argtypes = [H, U]
    lib.openxml_tx_publish.argtypes = [H, U]
    env = H()
    assert not lib.openxml_env_create(None, C.byref(env))
    execution_modes(lib, env)
    dense_roundtrip(lib, env)
    edge_and_stride(lib, env)
    append_limit(lib, env)
    typed_values(lib, env)
    copy_and_styles(lib, env)
    pinned_edits(lib, env)
    snapshot_revisions(lib, env)
    late_formula(lib, env)
    pending_literal(lib, env)
    cancel_rollback_replay(lib, env)
    protected_formulas(lib, env)
    formula_returns(lib, env)
    merge_prefix(lib, env)
    formula_cache_identity(lib, env)
    sparse_formula_fill(lib, env)
    formula_budget_rollback(lib)
    staged_preview(lib, env)
    transaction_prefix_rollback(lib, env)
    assert not lib.openxml_env_destroy(env)


if __name__ == "__main__":
    run(Path(sys.argv[1]))
