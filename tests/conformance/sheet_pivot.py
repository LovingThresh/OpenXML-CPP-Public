"""End-to-end ctypes conformance test for spreadsheet PivotTable operations."""
from __future__ import annotations

import ctypes
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile


class Str(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("byte_len", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


class Hdr(ctypes.Structure):
    _fields_ = [("struct_size", ctypes.c_uint32), ("abi_minor", ctypes.c_uint16), ("flags", ctypes.c_uint16)]


class Slice(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("len", ctypes.c_uint32), ("elem_stride", ctypes.c_uint32)]


class ValReport(ctypes.Structure):
    _fields_ = [
        ("historical", ctypes.c_uint64),
        ("current", ctypes.c_uint64),
        ("introduced", ctypes.c_uint64),
        ("reported", ctypes.c_uint32),
        ("truncated", ctypes.c_uint32),
    ]


class AddSheet(ctypes.Structure):
    _fields_ = [("hdr", Hdr), ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64), ("name", Str), ("position", Str)]


class CellVal(ctypes.Structure):
    _fields_ = [
        ("number_val", ctypes.c_double),
        ("text_or_formula", Str),
        ("style_xf_id", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("bool_val", ctypes.c_uint8),
        ("error_code", ctypes.c_uint8),
        ("apply_style_xf", ctypes.c_uint8),
    ]


class MatrixWriteReq(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("cells", Slice),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("row_count", ctypes.c_uint32),
        ("col_count", ctypes.c_uint32),
        ("exec_mode", ctypes.c_uint8),
        ("calc_trigger", ctypes.c_uint8),
        ("preserve_existing_style", ctypes.c_uint8),
        ("clear_spill_blockers", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 4),
    ]


class EditReceipt(ctypes.Structure):
    _fields_ = [("revision", ctypes.c_uint64), ("changed", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


class MatrixReceipt(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
        ("processed", ctypes.c_uint64),
        ("failed_index0", ctypes.c_uint64),
        ("status", ctypes.c_int32),
        ("reserved", ctypes.c_uint32),
    ]


class ValueNode(ctypes.Structure):
    _fields_ = [
        ("integer_value", ctypes.c_int64),
        ("number_value", ctypes.c_double),
        ("parent_idx", ctypes.c_uint32),
        ("key_offset", ctypes.c_uint32),
        ("key_len", ctypes.c_uint32),
        ("text_offset", ctypes.c_uint32),
        ("text_len", ctypes.c_uint32),
        ("kind", ctypes.c_uint8),
        ("reserved", ctypes.c_uint8),
        ("flags", ctypes.c_uint16),
    ]


class ValueTree(ctypes.Structure):
    _fields_ = [("hdr", Hdr), ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64), ("nodes", Slice), ("utf8_pool", Str)]


class AddPivot(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("name", Str),
        ("source_sheet", Str),
        ("source_range", Str),
        ("target_cell", Str),
        ("rows", Slice),
        ("columns", Slice),
        ("values", ctypes.POINTER(ValueTree)),
        ("filters", Slice),
        ("style", Str),
        ("show_row_grand_totals", ctypes.c_uint8),
        ("show_col_grand_totals", ctypes.c_uint8),
        ("reserved_pad", ctypes.c_uint8 * 6),
    ]


class RefreshPivot(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("name", Str),
        ("source_sheet", Str),
        ("source_range", Str),
    ]


def c_str(text: str):
    raw = text.encode("utf-8")
    buf = ctypes.create_string_buffer(raw, len(raw) + 1)
    return Str(ctypes.addressof(buf), len(raw), 0), buf


def minimal_xlsx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                    '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                    '<Default Extension="xml" ContentType="application/xml"/>'
                    '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
                    '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
                    '<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>'
                    '</Types>')
        zf.writestr("_rels/.rels",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                    '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
                    '</Relationships>')
        zf.writestr("xl/workbook.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
                    'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
                    '<sheets><sheet name="Data" sheetId="1" r:id="rId1"/></sheets></workbook>')
        zf.writestr("xl/_rels/workbook.xml.rels",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                    '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
                    '<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>'
                    '</Relationships>')
        zf.writestr("xl/styles.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
                    '<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>'
                    '<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>'
                    '<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>'
                    '<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>'
                    '<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>'
                    '</styleSheet>')
        zf.writestr("xl/worksheets/sheet1.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>')
    return buf.getvalue()


def save_zip(lib, doc) -> bytes:
    lease = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(lease), None) == 0
    zptr = ctypes.c_void_p()
    zlen = ctypes.c_uint64()
    assert lib.openxml_blob_data(lease, ctypes.byref(zptr), ctypes.byref(zlen)) == 0
    result = ctypes.string_at(zptr.value, zlen.value)
    lib.openxml_blob_release(lease)
    return result


def check_shared_cache(lib, env, sample: bytes, use_sst: bool):
    """Two side-by-side tables, one cache, styled cells, and unrelated data in the same rows."""
    ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
    rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
    mime = "application/vnd.openxmlformats-officedocument.spreadsheetml."
    with zipfile.ZipFile(io.BytesIO(sample)) as src:
        parts = {name: src.read(name).decode() for name in src.namelist()}
    dest = "xl/worksheets/sheet2.xml"
    sst = "xl/sharedStrings.xml"
    pt = "xl/pivotTables/pivotTable2.xml"
    pt_rels = "xl/pivotTables/_rels/pivotTable2.xml.rels"
    parts[pt] = parts["xl/pivotTables/pivotTable1.xml"].replace(
        'name="RevenuePivot"', 'name="ByRegion"').replace('ref="A1:E5"', 'ref="H1:L5"')
    parts[pt_rels] = parts["xl/pivotTables/_rels/pivotTable1.xml.rels"]
    rels = "xl/worksheets/_rels/sheet2.xml.rels"
    parts[rels] = parts[rels].replace(
        '</Relationships>', f'<Relationship Id="rId22" Type="{rel}/pivotTable" '
        'Target="../pivotTables/pivotTable2.xml"/></Relationships>')
    overrides = f'<Override PartName="/{pt}" ContentType="{mime}pivotTable+xml"/>'
    if use_sst:
        overrides += f'<Override PartName="/{sst}" ContentType="{mime}sharedStrings+xml"/>'
        book_rels = "xl/_rels/workbook.xml.rels"
        parts[book_rels] = parts[book_rels].replace(
            '</Relationships>', f'<Relationship Id="rId23" Type="{rel}/sharedStrings" '
            'Target="sharedStrings.xml"/></Relationships>')
        parts[sst] = (f'<x:sst xmlns:x="{ns}" count="2" uniqueCount="2">'
                      '<x:si><x:r><x:t>Reg</x:t></x:r><x:r><x:t>ion</x:t></x:r>'
                      '<x:rPh sb="0" eb="3"><x:t>phonetic</x:t></x:rPh></x:si>'
                      '<x:si><x:t>Stale</x:t></x:si></x:sst>')
    parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace('</Types>', overrides + '</Types>')
    parts["xl/styles.xml"] = parts["xl/styles.xml"].replace(
        '<cellXfs count="1">', '<cellXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/>')
    data = "xl/worksheets/sheet1.xml"
    parts[data] = parts[data].replace('</row>', (
        '<c r="E1" t="inlineStr"><is><t>region2</t></is></c>'
        '<c r="F1" t="inlineStr"><is><t>REGION</t></is></c>'
        '<c r="G1" t="inlineStr"><is><t>region</t></is></c>'
        '<c r="M1"><f>Pivot!I2</f></c></row>'), 1)
    sentinel = '<c r="G1" t="inlineStr"><is><t>Keep &amp; check</t></is></c>'
    old = ' t="s"><v>1</v></c>' if use_sst else '><v>999</v></c>'
    parts[dest] = (
        f'<worksheet xmlns="{ns}"><dimension ref="A1:N5"/><sheetData>'
        f'<row r="1" ht="18" customHeight="1"><c r="A1" s="1"{old}{sentinel}<c r="N1"><f>Data!M1+1</f><v>999</v></c></row>'
        '<row r="2"><c r="B2" s="1"/><c r="I2" s="1"/><c r="N2"><f>B2+I2</f><v>999</v></c></row>'
        '<row r="3"><c r="N3"><f>1+1</f><v>2</v></c></row><row r="4"/>'
        f'<row r="5"><c r="E5" s="1"{old}<c r="H5"><v>999</v></c></row></sheetData></worksheet>')
    sh, sh_buf = c_str("Pivot")
    source, source_buf = c_str("A1:H6")
    req = RefreshPivot(Hdr(ctypes.sizeof(RefreshPivot), 0, 0), 9, 0, sh, Str(), Str(), source)
    receipt = EditReceipt()

    def open_doc(payload):
        d = ctypes.c_void_p()
        assert lib.openxml_doc_open_zip(env, payload, len(payload), None, ctypes.byref(d)) == 0
        return d

    def revision(d):
        state, rev = ctypes.c_uint32(), ctypes.c_uint64()
        assert lib.openxml_doc_state(d, ctypes.byref(state), ctypes.byref(rev)) == 0
        return rev.value

    def package():
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as zf:
            for path, xml in parts.items():
                zf.writestr(path, xml)
        return buf.getvalue()

    doc = open_doc(package())
    result = None
    for _ in range(2):
        assert lib.openxml_cmd_exec(doc, None, 0x020A0003, ctypes.byref(req), ctypes.byref(receipt), None) == 0
        assert receipt.changed == 2
        payload = save_zip(lib, doc)
        lib.openxml_doc_release(doc)
        doc = open_doc(payload)
        report = ValReport()
        assert lib.openxml_doc_validate(doc, None, ctypes.byref(report), None, 0, None) == 0
        assert report.historical == report.current == report.introduced == 0, (
            report.historical, report.current, report.introduced)
        with zipfile.ZipFile(io.BytesIO(payload)) as zf:
            assert zf.testzip() is None
            sheet_xml = zf.read(dest).decode()
            assert sentinel in sheet_xml
            sheet = ET.fromstring(sheet_xml)
            cells = {c.get("r"): c for c in sheet.iter(f"{{{ns}}}c")}
            assert cells["B2"].get("s") == cells["I2"].get("s") == cells["A1"].get("s") == "1"
            assert cells["B2"].findtext(f"{{{ns}}}v") == cells["I2"].findtext(f"{{{ns}}}v") == "200"
            assert cells["E5"].get("s") == "1" and not len(cells["E5"]) and "H5" not in cells
            assert cells["N1"].findtext(f"{{{ns}}}f") == "Data!M1+1" and cells["N1"].find(f"{{{ns}}}v") is None
            assert cells["N2"].find(f"{{{ns}}}v") is None and cells["N2"].findtext(f"{{{ns}}}f") == "B2+I2"
            assert cells["N3"].findtext(f"{{{ns}}}v") == "2"
            cache = ET.fromstring(zf.read("xl/pivotCache/pivotCacheDefinition1.xml"))
            assert [c.get("name") for c in cache.iter(f"{{{ns}}}cacheField")] == [
                "Region", "Product", "Quarter", "Revenue", "region2", "REGION3", "region4", "Column8"]
            assert cache.get("recordCount") == "5"
            assert ET.fromstring(zf.read(pt)).find(f"{{{ns}}}location").get("ref") == "H1:K4"
            if use_sst:
                table = ET.fromstring(zf.read(sst))
                values = table.findall(f"{{{ns}}}si")
                assert int(table.get("count")) == sum(c.get("t") == "s" for c in cells.values())
                assert int(table.get("uniqueCount")) == len(values)
                assert cells["A1"].findtext(f"{{{ns}}}v") == cells["H1"].findtext(f"{{{ns}}}v") == "0"
                ix = cells["A2"].findtext(f"{{{ns}}}v")
                assert ix == cells["H2"].findtext(f"{{{ns}}}v") and values[int(ix)].findtext(f"{{{ns}}}t") == "North"
                assert sum(si.findtext(f"{{{ns}}}t") == "North" for si in values) == 1
            else:
                assert sst not in zf.namelist()
                assert cells["A2"].findtext(f"{{{ns}}}is/{{{ns}}}t") == "North"
            current = (sheet_xml, zf.read(sst) if use_sst else None)
            assert result is None or result == current
            result = current
    lib.openxml_doc_release(doc)

    # Rewind the entire batch, including newly interned strings, at a savepoint.
    doc = open_doc(package())
    before = save_zip(lib, doc)
    tx, mark, token = ctypes.c_void_p(), ctypes.c_uint64(), ctypes.c_uint64()
    assert lib.openxml_tx_begin(doc, None, ctypes.byref(tx)) == 0
    assert lib.openxml_tx_savepoint(tx, ctypes.byref(mark)) == 0
    assert lib.openxml_cmd_exec(doc, tx, 0x020A0003, ctypes.byref(req), ctypes.byref(receipt), None) == 0
    assert lib.openxml_tx_rollback_to(tx, mark) == 0
    assert lib.openxml_tx_prepare(tx, ctypes.byref(token), None) == 0
    assert lib.openxml_tx_publish(tx, token) == 0
    lib.openxml_tx_release(tx)
    assert save_zip(lib, doc) == before
    lib.openxml_doc_release(doc)

    # A conflict on the second grid must leave both reports and their cache untouched.
    parts[dest] = parts[dest].replace('</worksheet>', '<mergeCells count="1"><mergeCell ref="H2:I2"/></mergeCells></worksheet>')
    doc = open_doc(package())
    before = save_zip(lib, doc)
    rev = revision(doc)
    assert lib.openxml_cmd_exec(doc, None, 0x020A0003, ctypes.byref(req), ctypes.byref(receipt), None) == 2005
    assert revision(doc) == rev and save_zip(lib, doc) == before
    lib.openxml_doc_release(doc)

    # Only the second table groups by Product. The shared cache needs items
    # for both axes, including when the destination has no rows yet.
    parts[dest] = f'<x:worksheet xmlns:x="{ns}"><x:sheetData/></x:worksheet>'
    if use_sst:
        parts[sst] = f'<x:sst xmlns:x="{ns}" count="0" uniqueCount="0"/>'
    cache_path = "xl/pivotCache/pivotCacheDefinition1.xml"
    parts[cache_path] = parts[cache_path].replace(
        '<sharedItems count="2"><s v="Widget"/><s v="Gadget"/></sharedItems>', '<sharedItems/>')
    for path in ("xl/pivotTables/pivotTable1.xml", pt):
        xml = parts[path]
        xml = xml[:xml.index('<pageFields')] + xml[xml.index('</pageFields>') + len('</pageFields>'):]
        if path == pt:
            xml = xml.replace(' axis="axisRow"', '').replace('axisPage', 'axisRow')
            xml = xml.replace('<field x="0"/>', '<field x="1"/>')
        parts[path] = xml.replace(' axis="axisPage"', '')
    parts[data] = parts[data].replace('</row>', '<c r="N1"><f>Pivot!I2</f><v>999</v></c></row>', 1)
    doc = open_doc(package())
    assert lib.openxml_cmd_exec(doc, None, 0x020A0003, ctypes.byref(req), ctypes.byref(receipt), None) == 0
    assert receipt.changed == 2
    with zipfile.ZipFile(io.BytesIO(save_zip(lib, doc))) as zf:
        cells = {c.get("r"): c for c in ET.fromstring(zf.read(dest)).iter(f"{{{ns}}}c")}
        assert cells["B2"].findtext(f"{{{ns}}}v") == "200"
        assert cells["I2"].findtext(f"{{{ns}}}v") == "80"
        dep = ET.fromstring(zf.read(data)).find(f'.//{{{ns}}}c[@r="N1"]')
        assert dep.findtext(f"{{{ns}}}f") == "Pivot!I2" and dep.find(f"{{{ns}}}v") is None
        records = ET.fromstring(zf.read("xl/pivotCache/pivotCacheRecords1.xml"))
        assert all(row[0].tag == row[1].tag == f"{{{ns}}}x" for row in records)
        untouched = zf.read(pt)

    # A later refresh by name must keep the other report's indexed column.
    name, name_buf = c_str("revenuepivot")
    one = RefreshPivot(Hdr(ctypes.sizeof(RefreshPivot), 0, 0), 3, 0, sh, name, Str(), Str())
    assert lib.openxml_cmd_exec(doc, None, 0x020A0003, ctypes.byref(one), ctypes.byref(receipt), None) == 0
    assert receipt.changed == 1
    with zipfile.ZipFile(io.BytesIO(save_zip(lib, doc))) as zf:
        assert zf.read(pt) == untouched
        records = ET.fromstring(zf.read("xl/pivotCache/pivotCacheRecords1.xml"))
        assert len(records) == 5 and all(row[1].tag == f"{{{ns}}}x" for row in records)
    lib.openxml_doc_release(doc)


def main() -> int:
    sample_out: Path | None = None
    args = sys.argv[1:]
    if len(args) == 3 and args[0] == "--sample":
        sample_out = Path(args[1])
        lib_path = Path(args[2])
    elif len(args) == 1:
        lib_path = Path(args[0])
    else:
        raise SystemExit(2)

    lib = ctypes.CDLL(str(lib_path))
    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == 0
    base = minimal_xlsx()
    doc = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, base, len(base), None, ctypes.byref(doc)) == 0

    def add_sheet(name: str):
        ns, nbuf = c_str(name)
        req = AddSheet(Hdr(ctypes.sizeof(AddSheet), 0, 0), 0, 0, ns, Str())
        rcp = EditReceipt()
        err = ctypes.c_void_p()
        rc = lib.openxml_cmd_exec(doc, None, 0x02020001, ctypes.byref(req), ctypes.byref(rcp), ctypes.byref(err))
        if err:
            lib.openxml_error_release(err)
        assert rc == 0, rc

    def write_matrix(sheet: str, rows: list[list]):
        ss, sbuf = c_str(sheet)
        nrows = len(rows)
        ncols = len(rows[0])
        bufs = []
        arr = (CellVal * (nrows * ncols))()
        for r, row in enumerate(rows):
            for c, val in enumerate(row):
                cv = arr[r * ncols + c]
                if isinstance(val, str):
                    ts, tbuf = c_str(val)
                    bufs.append(tbuf)
                    cv.kind = 2
                    cv.text_or_formula = ts
                elif isinstance(val, (int, float)):
                    cv.kind = 1
                    cv.number_val = float(val)
                else:
                    cv.kind = 0
        req = MatrixWriteReq(
            Hdr(ctypes.sizeof(MatrixWriteReq), 0, 0),
            0, 0,
            ss,
            Slice(ctypes.addressof(arr), nrows * ncols, ctypes.sizeof(CellVal)),
            0, 0, nrows, ncols,
            0, 0, 0, 0, (ctypes.c_uint8 * 4)(),
        )
        rcp = MatrixReceipt(Hdr(ctypes.sizeof(MatrixReceipt), 0, 0))
        err = ctypes.c_void_p()
        rc = lib.openxml_cmd_exec(doc, None, 0x02010002, ctypes.byref(req), ctypes.byref(rcp), ctypes.byref(err))
        if err:
            lib.openxml_error_release(err)
        assert rc == 0, rc

    add_sheet("Pivot")
    write_matrix("Data", [
        ["Region", "Product", "Quarter", "Revenue"],
        ["North", "Widget", "Q1", 120],
        ["North", "Gadget", "Q1", 80],
        ["North", "Widget", "Q2", 200],
        ["South", "Widget", "Q1", 150],
        ["South", "Gadget", "Q2", 250],
    ])

    pool = bytearray()
    nodes = []

    def add_node(parent: int, kind: int, key: str = "", val: str = "") -> int:
        kb = key.encode("utf-8")
        vb = val.encode("utf-8")
        koff = len(pool)
        pool.extend(kb)
        voff = len(pool)
        pool.extend(vb)
        idx = len(nodes)
        nodes.append((parent, kind, koff, len(kb), voff, len(vb)))
        return idx

    arr_idx = add_node(0xFFFFFFFF, 1)  # ARRAY
    obj_idx = add_node(arr_idx, 0)     # OBJECT
    add_node(obj_idx, 2, "field", "Revenue")     # TEXT
    add_node(obj_idx, 2, "function", "sum")
    add_node(obj_idx, 2, "name", "Total Revenue")

    node_arr = (ValueNode * len(nodes))()
    for i, (p, k, ko, kl, vo, vl) in enumerate(nodes):
        node_arr[i].parent_idx = p
        node_arr[i].kind = k
        node_arr[i].key_offset = ko
        node_arr[i].key_len = kl
        node_arr[i].text_offset = vo
        node_arr[i].text_len = vl
    pool_buf = ctypes.create_string_buffer(bytes(pool), len(pool))
    vtree = ValueTree(
        Hdr(ctypes.sizeof(ValueTree), 0, 0),
        0,
        0,
        Slice(ctypes.addressof(node_arr), len(nodes), ctypes.sizeof(ValueNode)),
        Str(ctypes.addressof(pool_buf), len(pool), 0),
    )

    r_s, r_b = c_str("Region")
    c_s, c_b = c_str("Quarter")
    f_s, f_b = c_str("Product")
    rows_arr = (Str * 1)(r_s)
    cols_arr = (Str * 1)(c_s)
    flts_arr = (Str * 1)(f_s)
    sh_s, sh_b = c_str("Pivot")
    nm_s, nm_b = c_str("RevenuePivot")
    ss_s, ss_b = c_str("Data")
    sr_s, sr_b = c_str("A1:D6")
    tc_s, tc_b = c_str("A1")
    st_s, st_b = c_str("PivotStyleMedium9")

    req = AddPivot(
        Hdr(ctypes.sizeof(AddPivot), 0, 0),
        0x3F, 0,
        sh_s, nm_s, ss_s, sr_s, tc_s,
        Slice(ctypes.addressof(rows_arr), 1, ctypes.sizeof(Str)),
        Slice(ctypes.addressof(cols_arr), 1, ctypes.sizeof(Str)),
        ctypes.pointer(vtree),
        Slice(ctypes.addressof(flts_arr), 1, ctypes.sizeof(Str)),
        st_s, 0, 0, (ctypes.c_uint8 * 6)(),
    )
    rcp = EditReceipt()
    err = ctypes.c_void_p()
    rc = lib.openxml_cmd_exec(doc, None, 0x020A0001, ctypes.byref(req), ctypes.byref(rcp), ctypes.byref(err))
    if err:
        lib.openxml_error_release(err)
    assert rc == 0, rc

    # Append one row and refresh.
    write_matrix("Data", [
        ["Region", "Product", "Quarter", "Revenue"],
        ["North", "Widget", "Q1", 120],
        ["North", "Gadget", "Q1", 80],
        ["North", "Widget", "Q2", 200],
        ["South", "Widget", "Q1", 150],
        ["South", "Gadget", "Q2", 250],
        ["West", "Widget", "Q3", 300],
    ])
    sr2, sr2_b = c_str("A1:D7")
    rreq = RefreshPivot(Hdr(ctypes.sizeof(RefreshPivot), 0, 0), 0xB, 0, sh_s, nm_s, Str(), sr2)
    rc = lib.openxml_cmd_exec(doc, None, 0x020A0003, ctypes.byref(rreq), ctypes.byref(rcp), ctypes.byref(err))
    if err:
        lib.openxml_error_release(err)
    assert rc == 0, rc

    zip_bytes = save_zip(lib, doc)

    if sample_out is not None:
        sample_out.write_bytes(zip_bytes)

    with zipfile.ZipFile(io.BytesIO(zip_bytes), "r") as zf:
        assert zf.testzip() is None
        names = set(zf.namelist())
        for needed in (
            "xl/pivotTables/pivotTable1.xml",
            "xl/pivotTables/_rels/pivotTable1.xml.rels",
            "xl/pivotCache/pivotCacheDefinition1.xml",
            "xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels",
            "xl/pivotCache/pivotCacheRecords1.xml",
            "xl/worksheets/_rels/sheet2.xml.rels",
            "xl/_rels/workbook.xml.rels",
        ):
            assert needed in names, f"missing {needed}"
        ct = zf.read("[Content_Types].xml").decode("utf-8")
        assert "pivotTable+xml" in ct
        assert "pivotCacheDefinition+xml" in ct
        assert "pivotCacheRecords+xml" in ct
        ns = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}
        wb = ET.fromstring(zf.read("xl/workbook.xml"))
        assert len(wb.findall(".//s:pivotCaches/s:pivotCache", ns)) == 1
        pc_def = ET.fromstring(zf.read("xl/pivotCache/pivotCacheDefinition1.xml"))
        assert pc_def.attrib["recordCount"] == "6"
        ws_src = pc_def.find(".//s:worksheetSource", ns)
        assert ws_src is not None and ws_src.attrib["ref"] == "A1:D7" and ws_src.attrib["sheet"] == "Data"
        pc_rec = ET.fromstring(zf.read("xl/pivotCache/pivotCacheRecords1.xml"))
        assert pc_rec.attrib["count"] == "6"
        assert len(pc_rec.findall("s:r", ns)) == 6
        pt = ET.fromstring(zf.read("xl/pivotTables/pivotTable1.xml"))
        assert pt.attrib["name"] == "RevenuePivot"
        loc = pt.find("s:location", ns)
        assert loc is not None and loc.attrib["ref"] == "A1:E5"
        # The previous totals moved right/down. Empty intersections in the
        # expanded grid must not retain the former totals.
        sheet = ET.fromstring(zf.read("xl/worksheets/sheet2.xml"))
        cells = {c.get("r"): c.findtext("s:v", namespaces=ns) for c in sheet.findall(".//s:c", ns)}
        assert all(cells.get(ref) is None for ref in ("D2", "D3", "B4", "C4"))
        assert cells["D4"] == "300" and cells["E5"] == "1100"

    # Reopen and validate (0 historical, 0 current, 0 introduced).
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, zip_bytes, len(zip_bytes), None, ctypes.byref(reopened)) == 0
    rep = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(rep), None, 0, None) == 0
    assert rep.historical == 0 and rep.current == 0 and rep.introduced == 0, (
        rep.historical, rep.current, rep.introduced
    )
    lib.openxml_doc_release(reopened)
    lib.openxml_doc_release(doc)

    check_shared_cache(lib, env, zip_bytes, True)
    check_shared_cache(lib, env, zip_bytes, False)

    # Zero leaked budget across all 7 accounts.
    used = ctypes.c_uint64()
    limit = ctypes.c_uint64()
    for acct in range(7):
        assert lib.openxml_env_budget(env, acct, ctypes.byref(used), ctypes.byref(limit)) == 0
        assert used.value == 0, (acct, used.value)
    assert lib.openxml_env_destroy(env) == 0
    print("sheet_pivot OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
