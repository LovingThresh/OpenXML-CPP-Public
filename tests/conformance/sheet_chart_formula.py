"""End-to-end ctypes conformance test for sheet chart inspection/update and extended formulas."""
from __future__ import annotations

import ctypes
import io
import math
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


class EditReceipt(ctypes.Structure):
    _fields_ = [("revision", ctypes.c_uint64), ("changed", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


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


class AddChart(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("chart_type", Str),
        ("secondary_chart_type", Str),
        ("anchor", ctypes.POINTER(ValueTree)),
        ("title", Str),
        ("legend", Str),
        ("series", ctypes.POINTER(ValueTree)),
        ("secondary_series", ctypes.POINTER(ValueTree)),
        ("data_labels", ctypes.POINTER(ValueTree)),
        ("value_axis", ctypes.POINTER(ValueTree)),
        ("category_axis", ctypes.POINTER(ValueTree)),
        ("secondary_value_axis", ctypes.POINTER(ValueTree)),
    ]


class UpdateChart(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("chart_locator", Str),
        ("chart_type", Str),
        ("secondary_chart_type", Str),
        ("title", Str),
        ("legend", Str),
        ("categories", Slice),
        ("series", ctypes.POINTER(ValueTree)),
        ("secondary_series", ctypes.POINTER(ValueTree)),
        ("data_labels", ctypes.POINTER(ValueTree)),
        ("value_axis", ctypes.POINTER(ValueTree)),
        ("category_axis", ctypes.POINTER(ValueTree)),
        ("secondary_value_axis", ctypes.POINTER(ValueTree)),
    ]


class InspectChart(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("chart_locator", Str),
    ]


class SetFormula(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("range", Str),
        ("cell", Str),
        ("formula", Str),
        ("cached_value", ctypes.POINTER(ValueTree)),
        ("formula_type", Str),
        ("spill_range", Str),
        ("cached_values", ctypes.POINTER(ValueTree)),
        ("array", ctypes.c_uint8),
        ("dynamic_array", ctypes.c_uint8),
        ("pad", ctypes.c_uint8 * 6),
    ]


class Calculate(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("sheet_locator", Str),
        ("cells", ctypes.POINTER(ValueTree)),
        ("max_formula_count", ctypes.c_uint32),
        ("max_evaluation_steps", ctypes.c_uint32),
    ]


class ResultView(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64), ("present_bits_hi", ctypes.c_uint64),
        ("revision", ctypes.c_uint64),
        ("nodes", Slice),
        ("utf8_pool", Str),
    ]


def c_str(text: str):
    raw = text.encode("utf-8")
    buf = ctypes.create_string_buffer(raw, len(raw) + 1)
    return Str(ctypes.addressof(buf), len(raw), 0), buf


class VtBuilder:
    def __init__(self) -> None:
        self.nodes: list[ValueNode] = []
        self.pool = bytearray()

    def add(self, parent: int, kind: int, key: str = "", text: str = "", iv: int = 0, dv: float = 0.0) -> int:
        ko = len(self.pool)
        kb = key.encode("utf-8")
        self.pool.extend(kb)
        to = len(self.pool)
        tb = text.encode("utf-8")
        self.pool.extend(tb)
        self.nodes.append(ValueNode(iv, dv, parent, ko, len(kb), to, len(tb), kind, 0, 0))
        return len(self.nodes) - 1

    def build(self):
        arr = (ValueNode * len(self.nodes))(*self.nodes)
        pbuf = ctypes.create_string_buffer(bytes(self.pool), len(self.pool) + 1)
        vt = ValueTree(
            Hdr(ctypes.sizeof(ValueTree), 0, 0),
            0,
            0,
            Slice(ctypes.addressof(arr), len(self.nodes), ctypes.sizeof(ValueNode)),
            Str(ctypes.addressof(pbuf), len(self.pool), 0),
        )
        return vt, (arr, pbuf)


def sample_xlsx(extra_sheets: int = 0, first_target: str = "") -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as zf:
        # Exercise WorkbookIndex with the requested sheet at the tail of
        # a reverse-ordered relationship directory.
        extra = range(2, 2 + extra_sheets)
        sheets = "".join(f'<sheet name="Data{i}" sheetId="{i}" r:id="rId{i}"/>' for i in extra)
        rels = "".join(
            f'<Relationship Id="rId{i}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet{i}.xml"/>'
            for i in reversed(extra)
        )
        if first_target:
            # A later duplicate must never shadow the unresolved first target.
            rels += (f'<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/'
                     f'2006/relationships/worksheet" {first_target}/>')
        overrides = "".join(
            f'<Override PartName="/xl/worksheets/sheet{i}.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
            for i in extra
        )
        for i in extra:
            zf.writestr(f"xl/worksheets/sheet{i}.xml",
                        '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>')
        zf.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
            '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
            f'{overrides}</Types>',
        )
        zf.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
            '</Relationships>',
        )
        zf.writestr(
            "xl/workbook.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
            f'<sheets><sheet name="Summary" sheetId="1" r:id="rId1"/>{sheets}</sheets>'
            '</workbook>',
        )
        zf.writestr(
            "xl/_rels/workbook.xml.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            f'{rels}'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
            '</Relationships>',
        )
        zf.writestr(
            "xl/worksheets/sheet1.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
            'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
            '<sheetPr><pageSetUpPr fitToPage="1"/></sheetPr>'
            '<sheetViews><sheetView workbookViewId="0"/></sheetViews>'
            '<cols>'
            '<col min="1" max="1" width="18" customWidth="1"/>'
            '<col min="2" max="4" width="12" customWidth="1"/>'
            '</cols>'
            '<sheetData>'
            '<row r="1">'
            '<c r="A1" t="inlineStr"><is><t>Quarter</t></is></c>'
            '<c r="B1" t="inlineStr"><is><t>Region</t></is></c>'
            '<c r="C1" t="inlineStr"><is><t>Revenue</t></is></c>'
            '<c r="D1" t="inlineStr"><is><t>Profit</t></is></c>'
            '</row>'
            '<row r="2"><c r="A2" t="inlineStr"><is><t>Q1</t></is></c><c r="B2" t="inlineStr"><is><t>East</t></is></c><c r="C2"><v>120</v></c><c r="D2"><v>42</v></c></row>'
            '<row r="3"><c r="A3" t="inlineStr"><is><t>Q2</t></is></c><c r="B3" t="inlineStr"><is><t>West</t></is></c><c r="C3"><v>180</v></c><c r="D3"><v>65</v></c></row>'
            '<row r="4"><c r="A4" t="inlineStr"><is><t>Q3</t></is></c><c r="B4" t="inlineStr"><is><t>East</t></is></c><c r="C4"><v>240</v></c><c r="D4"><v>96</v></c></row>'
            '<row r="5"><c r="A5" t="inlineStr"><is><t>Q4</t></is></c><c r="B5" t="inlineStr"><is><t>North</t></is></c><c r="C5"><v>310</v></c><c r="D5"><v>130</v></c></row>'
            # Cashflows & dates for XIRR (0.3733625335)
            '<row r="7"><c r="A7" t="inlineStr"><is><t>CF</t></is></c><c r="B7" t="inlineStr"><is><t>DateSerial</t></is></c></row>'
            '<row r="8"><c r="A8"><v>-10000</v></c><c r="B8"><v>39448</v></c></row>'
            '<row r="9"><c r="A9"><v>2750</v></c><c r="B9"><v>39508</v></c></row>'
            '<row r="10"><c r="A10"><v>4250</v></c><c r="B10"><v>39751</v></c></row>'
            '<row r="11"><c r="A11"><v>3250</v></c><c r="B11"><v>39859</v></c></row>'
            '<row r="12"><c r="A12"><v>2750</v></c><c r="B12"><v>39904</v></c></row>'
            # Labels for summary formulas
            '<row r="14"><c r="A14" t="inlineStr"><is><t>SUMIFS(East)</t></is></c></row>'
            '<row r="15"><c r="A15" t="inlineStr"><is><t>XLOOKUP(Q3)</t></is></c></row>'
            '<row r="16"><c r="A16" t="inlineStr"><is><t>NPV(10%)</t></is></c></row>'
            '<row r="17"><c r="A17" t="inlineStr"><is><t>XIRR</t></is></c></row>'
            '<row r="18"><c r="A18" t="inlineStr"><is><t>UnknownCache</t></is></c><c r="B18"><f>FUTURE_EXT_FN(C2)</f><v>99.25</v></c></row>'
            '<row r="19"><c r="A19" t="inlineStr"><is><t>FILTER(East)</t></is></c></row>'
            '<row r="20"><c r="A20" t="inlineStr"><is><t>UNIQUE(Region)</t></is></c></row>'
            '</sheetData>'
            '<pageSetup orientation="landscape" fitToWidth="1" fitToHeight="1"/>'
            '</worksheet>',
        )
    return buf.getvalue()


def main() -> int:
    lib_path = Path(sys.argv[1])
    sample_out = None
    if len(sys.argv) >= 4 and sys.argv[2] == "--sample-out":
        sample_out = Path(sys.argv[3])

    lib = ctypes.CDLL(str(lib_path))
    lib.openxml_env_create.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_env_destroy.argtypes = [ctypes.c_void_p]
    lib.openxml_env_budget.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_doc_open_zip.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_release.argtypes = [ctypes.c_void_p]
    lib.openxml_doc_save_zip.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.openxml_doc_validate.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ValReport), ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p]
    lib.openxml_blob_data.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_blob_release.argtypes = [ctypes.c_void_p]
    lib.openxml_cmd_exec.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_view_acquire.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_view_release.argtypes = [ctypes.c_void_p]
    lib.openxml_view_exec.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_result_as_value.argtypes = [ctypes.c_void_p]
    lib.openxml_result_as_value.restype = ctypes.POINTER(ResultView)
    lib.openxml_result_release.argtypes = [ctypes.c_void_p]
    lib.openxml_error_release.argtypes = [ctypes.c_void_p]

    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == 0
    doc = ctypes.c_void_p()
    raw = sample_xlsx(extra_sheets=64)
    assert lib.openxml_doc_open_zip(env, raw, len(raw), None, ctypes.byref(doc)) == 0

    sh_s, sh_b = c_str("Summary")
    rcp = EditReceipt()
    err = ctypes.c_void_p()

    # 1. Add combo chart (primary column + secondary line).
    vb_s = VtBuilder()
    r = vb_s.add(0xFFFFFFFF, 1)
    s0 = vb_s.add(r, 0)
    vb_s.add(s0, 2, "name", "Revenue")
    vb_s.add(s0, 2, "categories", "Summary!$A$2:$A$5")
    vb_s.add(s0, 2, "values", "Summary!$C$2:$C$5")
    vt_s, keep_s = vb_s.build()

    vb_sec = VtBuilder()
    r2 = vb_sec.add(0xFFFFFFFF, 1)
    s1 = vb_sec.add(r2, 0)
    vb_sec.add(s1, 2, "name", "Profit")
    vb_sec.add(s1, 2, "categories", "Summary!$A$2:$A$5")
    vb_sec.add(s1, 2, "values", "Summary!$D$2:$D$5")
    vt_sec, keep_sec = vb_sec.build()

    vb_anc = VtBuilder()
    ra = vb_anc.add(0xFFFFFFFF, 0)
    vb_anc.add(ra, 3, "from_col", iv=5)
    vb_anc.add(ra, 3, "from_row", iv=1)
    vb_anc.add(ra, 3, "to_col", iv=13)
    vb_anc.add(ra, 3, "to_row", iv=16)
    vt_anc, keep_anc = vb_anc.build()

    ct_s, ct_b = c_str("column")
    sct_s, sct_b = c_str("line")
    ti_s, ti_b = c_str("Draft Revenue")
    lg_s, lg_b = c_str("bottom")
    add_req = AddChart(
        Hdr(ctypes.sizeof(AddChart), 0, 0),
        (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6), 0,
        sh_s, ct_s, sct_s, ctypes.pointer(vt_anc), ti_s, lg_s,
        ctypes.pointer(vt_s), ctypes.pointer(vt_sec), None, None, None, None,
    )
    assert lib.openxml_cmd_exec(doc, None, 0x02090003, ctypes.byref(add_req), ctypes.byref(rcp), ctypes.byref(err)) == 0

    # 2. Update chart title, legend, data labels, and value axis.
    ch_s, ch_b = c_str("Chart 1")
    ti2_s, ti2_b = c_str("Quarterly Revenue & Profit")
    lg2_s, lg2_b = c_str("top")
    vb_dl = VtBuilder()
    rdl = vb_dl.add(0xFFFFFFFF, 0)
    vb_dl.add(rdl, 5, "show_val", iv=1)
    vt_dl, keep_dl = vb_dl.build()
    vb_vax = VtBuilder()
    rvax = vb_vax.add(0xFFFFFFFF, 0)
    vb_vax.add(rvax, 2, "title", "USD (k)")
    vb_vax.add(rvax, 4, "max", dv=350.0)
    vt_vax, keep_vax = vb_vax.build()
    upd_req = UpdateChart(
        Hdr(ctypes.sizeof(UpdateChart), 0, 0),
        (1 << 0) | (1 << 3) | (1 << 4) | (1 << 8) | (1 << 9), 0,
        sh_s, ch_s, Str(), Str(), ti2_s, lg2_s, Slice(),
        None, None, ctypes.pointer(vt_dl), ctypes.pointer(vt_vax), None, None,
    )
    assert lib.openxml_cmd_exec(doc, None, 0x02090007, ctypes.byref(upd_req), ctypes.byref(rcp), ctypes.byref(err)) == 0

    # 3. Inspect chart via read view.
    view = ctypes.c_void_p()
    assert lib.openxml_view_acquire(doc, ctypes.byref(view)) == 0
    ireq = InspectChart(Hdr(ctypes.sizeof(InspectChart), 0, 0), 0x3, 0, sh_s, ch_s)
    res = ctypes.c_void_p()
    assert lib.openxml_view_exec(view, 0x02090006, ctypes.byref(ireq), ctypes.byref(res), ctypes.byref(err)) == 0
    rv = lib.openxml_result_as_value(res)
    assert rv and rv.contents.nodes.len > 0
    nodes = (ValueNode * rv.contents.nodes.len).from_address(rv.contents.nodes.ptr)
    pool = ctypes.string_at(rv.contents.utf8_pool.ptr, rv.contents.utf8_pool.byte_len).decode("utf-8")
    top = {}
    for n in nodes:
        if n.parent_idx == 0 and n.key_len and n.kind == 2:
            k = pool[n.key_offset : n.key_offset + n.key_len]
            top[k] = pool[n.text_offset : n.text_offset + n.text_len]
    assert top["title"] == "Quarterly Revenue & Profit", top
    assert top["legend"] == "t", top
    assert top["chart_type"] == "column", top
    assert top["secondary_chart_type"] == "line", top
    lib.openxml_result_release(res)
    lib.openxml_view_release(view)

    # 4. Write formulas & calculate.
    def set_f(cell: str, formula: str, dyn: bool = False, *, target=doc, expected: int = 0):
        cs, cb = c_str(cell)
        fs, fb = c_str(formula)
        bits = (1 << 0) | (1 << 2) | ((1 << 8) if dyn else 0)
        freq = SetFormula(
            Hdr(ctypes.sizeof(SetFormula), 0, 0), bits, 0, sh_s, Str(), cs, fs,
            None, Str(), Str(), None, 0, 1 if dyn else 0, (ctypes.c_uint8 * 6)(),
        )
        rc = lib.openxml_cmd_exec(target, None, 0x02030001, ctypes.byref(freq), ctypes.byref(rcp), None)
        assert rc == expected, (cell, rc, expected)

    for first, expected in (
        ('Target="worksheets/missing.xml"', 2001),  # OPENXML_ERR_STALE_LOCATOR
        ('Target="https://example.org/sheet" TargetMode="External"', 3004),  # OPENXML_ERR_MALFORMED_ARCHIVE
    ):
        broken = ctypes.c_void_p()
        package = sample_xlsx(extra_sheets=64, first_target=first)
        assert lib.openxml_doc_open_zip(env, package, len(package), None, ctypes.byref(broken)) == 0
        try:
            set_f("B14", "=1+2", target=broken, expected=expected)
        finally:
            lib.openxml_doc_release(broken)

    set_f("B14", '=SUMIFS(C2:C5,B2:B5,"East")')
    set_f("B15", '=XLOOKUP("Q3",A2:A5,C2:C5)')
    set_f("B16", '=NPV(0.1,-10000,3000,4200,6800)')
    set_f("B17", '=XIRR(A8:A12,B8:B12)')
    set_f("B19", '=_xlfn._xlws.FILTER(A2:A5,B2:B5="East")', True)
    set_f("C19", '=_xlfn._xlws.FILTER(C2:C5,B2:B5="East")', True)
    set_f("D20", '=_xlfn.UNIQUE(B2:B5)', True)

    calc = Calculate(Hdr(ctypes.sizeof(Calculate), 0, 0), 1, 0, sh_s, None, 0, 0)
    assert lib.openxml_cmd_exec(doc, None, 0x02030003, ctypes.byref(calc), ctypes.byref(rcp), ctypes.byref(err)) == 0

    # 5. Save ZIP and independently inspect XML.
    lease = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(lease), None) == 0
    zptr = ctypes.c_void_p()
    zlen = ctypes.c_uint64()
    assert lib.openxml_blob_data(lease, ctypes.byref(zptr), ctypes.byref(zlen)) == 0
    zip_bytes = ctypes.string_at(zptr.value, zlen.value)
    lib.openxml_blob_release(lease)

    if sample_out is not None:
        sample_out.write_bytes(zip_bytes)

    with zipfile.ZipFile(io.BytesIO(zip_bytes), "r") as zf:
        assert zf.testzip() is None
        c1_xml = zf.read("xl/charts/chart1.xml").decode("utf-8")
        assert "Quarterly Revenue &amp; Profit" in c1_xml
        assert 'legendPos val="t"' in c1_xml
        assert "USD (k)" in c1_xml
        assert 'c:max val="350"' in c1_xml
        assert "xl/metadata.xml" in zf.namelist()
        ns = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}
        root = ET.fromstring(zf.read("xl/worksheets/sheet1.xml"))
        vals = {}
        for c in root.findall(".//s:c", ns):
            v = c.find("s:v", ns)
            if v is not None and v.text is not None:
                vals[c.attrib["r"]] = v.text
            else:
                t = c.find("s:is/s:t", ns)
                if t is not None and t.text is not None:
                    vals[c.attrib["r"]] = t.text
        assert vals["B14"] == "360", vals
        assert vals["B15"] == "240", vals
        assert math.isclose(float(vals["B16"]), 1188.4434123352208, rel_tol=1e-6), vals["B16"]
        assert math.isclose(float(vals["B17"]), 0.3733625335, abs_tol=1e-7), vals["B17"]
        assert vals["B18"] == "99.25", vals["B18"]
        assert vals["B19"] == "Q1" and vals["B20"] == "Q3", vals
        assert vals["D20"] == "East" and vals["D21"] == "West" and vals["D22"] == "North", vals

    # 6. Reopen and validate 0/0/0.
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, zip_bytes, len(zip_bytes), None, ctypes.byref(reopened)) == 0
    rep = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(rep), None, 0, None) == 0
    assert rep.historical == 0 and rep.current == 0 and rep.introduced == 0, (
        rep.historical, rep.current, rep.introduced,
    )
    lib.openxml_doc_release(reopened)
    lib.openxml_doc_release(doc)

    # 7. Zero leaked budget across all 7 accounts.
    used = ctypes.c_uint64()
    limit = ctypes.c_uint64()
    for acct in range(7):
        assert lib.openxml_env_budget(env, acct, ctypes.byref(used), ctypes.byref(limit)) == 0
        assert used.value == 0, (acct, used.value)
    assert lib.openxml_env_destroy(env) == 0
    print("sheet_chart_formula OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
