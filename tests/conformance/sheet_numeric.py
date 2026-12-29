"""Verify bit-exact IEEE-754 numeric determinism and 1900/1904 date serials via C ABI."""
import ctypes as C
import json
from pathlib import Path
import struct
import sys

from flat_opc import H, U
from leases import String
from vectors import make

I, B = C.c_uint32, C.c_uint8
OP_WRITE_MATRIX = 0x02010002
OP_SET_FORMULA = 0x02030001
OP_CALCULATE = 0x02030003


class Slice(C.Structure):
    _fields_ = [("ptr", H), ("length", I), ("stride", I)]


class Cell(C.Structure):
    _fields_ = [
        ("number", C.c_double),
        ("text", String),
        ("xf", I),
        ("kind", B),
        ("boolean", B),
        ("error", B),
        ("style", B),
    ]


class MatrixWrite(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("sheet", String), ("cells", Slice),
        ("row", I), ("col", I), ("rows", I), ("cols", I),
        ("mode", B), ("calc", B), ("preserve", B), ("spill", B),
    ]


class MatrixReceipt(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("revision", U), ("processed", U), ("failed", U),
        ("status", C.c_int32), ("tail", I),
    ]


class SetFormula(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("sheet", String), ("range", String), ("cell", String), ("formula", String),
        ("cached_value", H), ("formula_type", String), ("spill_range", String),
        ("cached_values", H), ("array", B), ("dynamic_array", B), ("pad", B * 6),
    ]


class Calculate(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("sheet", String), ("cells", H),
        ("max_formula_count", I), ("max_evaluation_steps", I),
    ]


class RenderQuery(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("sheet", String),
        ("start_row0", I), ("max_rows", I), ("start_col0", I), ("max_cols", I),
        ("include_print", B), ("include_resources", B), ("pad0", C.c_uint16), ("pad1", I),
    ]


class RenderCell(C.Structure):
    _fields_ = [
        ("text", String), ("formula", String), ("number", C.c_double),
        ("row0", I), ("col0", I), ("xf", I),
        ("kind", B), ("boolean", B), ("error_code", B), ("reserved", B),
    ]


class RenderValuesView(C.Structure):
    _fields_ = [
        ("size", I), ("flags", I), ("bits", U), ("bits_hi", U),
        ("sheet_name", String), ("sheet_uri", String),
        ("cells", Slice), ("resources", Slice),
        ("revision", U),
        ("window_start_row0", I), ("window_start_col0", I), ("total_cells", I),
        ("truncated", B), ("pad0", B), ("pad1", C.c_uint16),
    ]


def s(text: str) -> String:
    raw = text.encode("utf-8")
    obj = String(raw, len(raw), 0)
    obj._buf = raw
    return obj


def hex_to_double(h: str) -> float:
    return struct.unpack("<d", struct.pack("<Q", int(h, 16)))[0]


def double_to_hex(v: float) -> str:
    return f"0x{struct.unpack('<Q', struct.pack('<d', v))[0]:016x}"


def make_workbook_zip(date1904: bool) -> bytes:
    wb_pr = '<workbookPr date1904="1"/>' if date1904 else '<workbookPr date1904="0"/>'
    return make([
        ("[Content_Types].xml",
         b'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
         b'<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
         b'<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
         b'<Default Extension="xml" ContentType="application/xml"/>'
         b'<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
         b'<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
         b'</Types>'),
        ("_rels/.rels",
         b'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
         b'<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
         b'<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
         b'</Relationships>'),
        ("xl/workbook.xml",
         ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
          '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"'
          ' xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
          f'{wb_pr}'
          '<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets>'
          '</workbook>').encode("utf-8")),
        ("xl/_rels/workbook.xml.rels",
         b'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
         b'<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
         b'<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
         b'</Relationships>'),
        ("xl/worksheets/sheet1.xml",
         b'<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
         b'<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>'),
    ])


def project_cell(lib, doc, row0: int, col0: int):
    view = H()
    assert lib.openxml_view_acquire(doc, C.byref(view)) == 0
    try:
        sh = s("Sheet1")
        q = RenderQuery(C.sizeof(RenderQuery), 0, (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4), 0,
                        sh, row0, 1, col0, 1, 0, 0, 0, 0)
        res = H()
        assert lib.openxml_view_project_sheet_values(view, C.byref(q), C.byref(res), None) == 0
        try:
            vv = lib.openxml_result_as_sheet_values(res).contents
            assert vv.cells.length == 1
            c = RenderCell.from_address(vv.cells.ptr)
            txt = C.string_at(c.text.ptr, c.text.length).decode("utf-8") if c.text.ptr and c.text.length else ""
            return c.kind, c.error_code, c.number, txt
        finally:
            lib.openxml_result_release(res)
    finally:
        lib.openxml_view_release(view)


def run_formula_suite(lib, env, date1904: bool, cases: list[dict]):
    zbytes = make_workbook_zip(date1904)
    doc = H()
    assert lib.openxml_doc_open_zip(env, zbytes, len(zbytes), None, C.byref(doc)) == 0
    try:
        sh = s("Sheet1")
        receipt = (U * 2)()
        for idx, case in enumerate(cases):
            cell_ref = s(f"A{idx + 1}")
            form = s(case["formula"])
            req = SetFormula(C.sizeof(SetFormula), 0, (1 << 0) | (1 << 2), 0,
                             sh, String(), cell_ref, form)
            rc = lib.openxml_cmd_exec(doc, None, OP_SET_FORMULA, C.byref(req), C.byref(receipt), None)
            assert rc == 0, (case["name"], rc)
        calc = Calculate(C.sizeof(Calculate), 0, 0, 0)
        assert lib.openxml_cmd_exec(doc, None, OP_CALCULATE, C.byref(calc), C.byref(receipt), None) == 0

        err_codes = {"#DIV/0!": 2, "#NUM!": 6}
        for idx, case in enumerate(cases):
            kind, err_code, num, txt = project_cell(lib, doc, idx, 0)
            assert kind == 4, (case["name"], kind, err_code, txt)
            if case["kind"] == "number":
                assert err_code == 0, (case["name"], err_code, txt)
                actual_hex = double_to_hex(num)
                assert actual_hex == case["hex_u64"], (case["name"], actual_hex, case["hex_u64"])
            else:
                assert err_code == err_codes[case["error"]], (case["name"], err_code, case["error"])
    finally:
        lib.openxml_doc_release(doc)


def main():
    lib = C.CDLL(sys.argv[1])
    lib.openxml_result_as_sheet_values.restype = C.POINTER(RenderValuesView)
    lib.openxml_result_as_sheet_values.argtypes = [H]

    golden = json.loads((Path(__file__).resolve().parent / "sheet_numeric_golden.json").read_text(encoding="utf-8"))
    env = H()
    assert lib.openxml_env_create(None, C.byref(env)) == 0
    try:
        # 1. Matrix bit-exact roundtrip through save + reopen
        zbytes = make_workbook_zip(False)
        doc = H()
        assert lib.openxml_doc_open_zip(env, zbytes, len(zbytes), None, C.byref(doc)) == 0
        try:
            items = golden["matrix_roundtrip"]
            arr = (Cell * len(items))(*(Cell(number=hex_to_double(x["hex_u64"]), kind=1) for x in items))
            sh = s("Sheet1")
            mw = MatrixWrite(C.sizeof(MatrixWrite), 0, 0, 0, sh,
                             Slice(C.addressof(arr), len(items), C.sizeof(Cell)),
                             0, 0, len(items), 1, 0, 0, 0, 0)
            mr = MatrixReceipt()
            assert lib.openxml_cmd_exec(doc, None, OP_WRITE_MATRIX, C.byref(mw), C.byref(mr), None) == 0
            assert mr.processed == len(items)

            # Save + reopen
            lease, ptr, sz = H(), H(), U()
            assert lib.openxml_doc_save_zip(doc, C.byref(lease), None) == 0
            assert lib.openxml_blob_data(lease, C.byref(ptr), C.byref(sz)) == 0
            saved = C.string_at(ptr, sz.value)
            lib.openxml_blob_release(lease)

            doc2 = H()
            assert lib.openxml_doc_open_zip(env, saved, len(saved), None, C.byref(doc2)) == 0
            try:
                for idx, item in enumerate(items):
                    kind, err_code, num, _ = project_cell(lib, doc2, idx, 0)
                    assert kind == 1 and err_code == 0, (item["name"], kind, err_code)
                    got_hex = double_to_hex(num)
                    assert got_hex == item["hex_u64"], (item["name"], got_hex, item["hex_u64"])

                # 2. Non-finite rejections
                for bad in golden["non_finite_rejections"]:
                    one = (Cell * 1)(Cell(number=hex_to_double(bad["hex_u64"]), kind=1))
                    bad_mw = MatrixWrite(C.sizeof(MatrixWrite), 0, 0, 0, sh,
                                         Slice(C.addressof(one), 1, C.sizeof(Cell)),
                                         0, 0, 1, 1, 0, 0, 0, 0)
                    bad_mr = MatrixReceipt()
                    rc = lib.openxml_cmd_exec(doc2, None, OP_WRITE_MATRIX, C.byref(bad_mw), C.byref(bad_mr), None)
                    assert rc == bad["expected_status"], (bad["name"], rc, bad["expected_status"])
            finally:
                lib.openxml_doc_release(doc2)
        finally:
            lib.openxml_doc_release(doc)

        # 3. Formula 1900 & 1904 suites
        run_formula_suite(lib, env, False, golden["formula_1900"])
        run_formula_suite(lib, env, True, golden["formula_1904"])
    finally:
        assert lib.openxml_env_destroy(env) == 0


if __name__ == "__main__":
    main()
