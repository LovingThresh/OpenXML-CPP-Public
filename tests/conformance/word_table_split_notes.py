"""End-to-end ctypes conformance test for Word table cell splitting and footnote/endnote management."""
from __future__ import annotations

import argparse
import ctypes
import io
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile


OPENXML_OK = 0
OPENXML_ERR_TX_CONFLICT = 2005
OPENXML_TRIBOOL_YES = 2
OPENXML_WORD_ACTION_MANAGE_NOTES_ADD = 0
OPENXML_WORD_ACTION_MANAGE_NOTES_UPDATE = 1
OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE = 2

OP_WORD_MERGE_CELLS = 0x01030008
OP_WORD_SPLIT_CELL = 0x01030009
OP_WORD_ADD_FOOTNOTE = 0x0101000A
OP_WORD_INSPECT_NOTES = 0x0101000C
OP_WORD_MANAGE_NOTES = 0x0101000D

W_NS = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
W = f"{{{W_NS}}}"


class Str(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("byte_len", ctypes.c_uint32), ("reserved", ctypes.c_uint32)]


class Hdr(ctypes.Structure):
    _fields_ = [("struct_size", ctypes.c_uint32), ("abi_minor", ctypes.c_uint16), ("flags", ctypes.c_uint16)]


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


class BudgetAccount(ctypes.Structure):
    _fields_ = [
        ("current", ctypes.c_uint64),
        ("peak", ctypes.c_uint64),
        ("limit", ctypes.c_uint64),
    ]


class EnvStats(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("accounts", BudgetAccount * 7),
    ]


class CmdMerge(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", Str),
        ("start_row0", ctypes.c_uint32),
        ("start_col0", ctypes.c_uint32),
        ("end_row0", ctypes.c_uint32),
        ("end_col0", ctypes.c_uint32),
        ("discard_content", ctypes.c_uint8),
        ("allow_overwrite_existing_merge", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 6),
    ]


class CmdSplit(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("table_id", Str),
        ("index_row0", ctypes.c_uint32),
        ("index_col0", ctypes.c_uint32),
        ("target_rows", ctypes.c_uint32),
        ("target_cols", ctypes.c_uint32),
        ("distribute_content", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 7),
    ]


class CmdAddFootnote(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", Str),
        ("body_text", Str),
        ("text", Str),
    ]


class CmdManageNotes(ctypes.Structure):
    _fields_ = [
        ("hdr", Hdr),
        ("present_bits", ctypes.c_uint64 * 2),
        ("kind", Str),
        ("text", Str),
        ("body_text", Str),
        ("block_id", Str),
        ("note_id", ctypes.c_int32),
        ("action", ctypes.c_uint8),
        ("_reserved_tail", ctypes.c_uint8 * 3),
    ]


def make_str(text: str, keep: list[bytes]) -> Str:
    raw = text.encode("utf-8")
    keep.append(raw)
    buf = ctypes.create_string_buffer(raw, len(raw))
    keep.append(buf)
    return Str(ctypes.cast(buf, ctypes.c_void_p).value, len(raw), 0)


def build_sample_docx() -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            '</Types>',
        )
        z.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>'
            '</Relationships>',
        )
        z.writestr("word/_rels/document.xml.rels",
                   '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                   '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"/>')

        borders = (
            '<w:tblBorders>'
            '<w:top w:val="single" w:sz="6" w:color="334155"/>'
            '<w:left w:val="single" w:sz="6" w:color="334155"/>'
            '<w:bottom w:val="single" w:sz="6" w:color="334155"/>'
            '<w:right w:val="single" w:sz="6" w:color="334155"/>'
            '<w:insideH w:val="single" w:sz="4" w:color="64748B"/>'
            '<w:insideV w:val="single" w:sz="4" w:color="64748B"/>'
            '</w:tblBorders>'
        )

        def cell(text: str, pid: str, fill: str | None = None, w: int = 3000) -> str:
            shd = f'<w:shd w:val="clear" w:color="auto" w:fill="{fill}"/>' if fill else ""
            return (
                f'<w:tc><w:tcPr><w:tcW w:w="{w}" w:type="dxa"/>{shd}</w:tcPr>'
                f'<w:p w14:paraId="{pid}"><w:r><w:t>{text}</w:t></w:r></w:p></w:tc>'
            )

        body = (
            '<w:p w14:paraId="00000001"><w:pPr><w:spacing w:after="160"/></w:pPr>'
            '<w:r><w:rPr><w:b/><w:sz w:val="32"/></w:rPr><w:t>Word Table Split &amp; Notes Report</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000002"><w:r><w:t>Section A: Merged table cells re-split with balanced tblGrid widths.</w:t></w:r></w:p>'
            f'<w:tbl><w:tblPr><w:tblW w:w="9000" w:type="dxa"/>{borders}</w:tblPr>'
            '<w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>'
            f'<w:tr>{cell("Header A", "00000011", "DBEAFE")}{cell("Header B", "00000012", "DBEAFE")}{cell("Header C", "00000013", "DBEAFE")}</w:tr>'
            f'<w:tr>{cell("Q1", "00000021")}{cell("Q2", "00000022")}{cell("Q3", "00000023")}</w:tr>'
            f'<w:tr>{cell("South", "00000031")}{cell("East", "00000032")}{cell("West", "00000033")}</w:tr>'
            '</w:tbl>'
            '<w:p w14:paraId="00000003"><w:pPr><w:spacing w:before="200" w:after="100"/></w:pPr>'
            '<w:r><w:t>Section B: 1x1 cell split into 2x2 sub-grid with distributed content.</w:t></w:r></w:p>'
            f'<w:tbl><w:tblPr><w:tblW w:w="9000" w:type="dxa"/>{borders}</w:tblPr>'
            '<w:tblGrid><w:gridCol w:w="4500"/><w:gridCol w:w="4500"/></w:tblGrid>'
            f'<w:tr>{cell("Left Label", "00000041", "E2E8F0", 4500)}'
            '<w:tc><w:tcPr><w:tcW w:w="4500" w:type="dxa"/></w:tcPr>'
            '<w:p w14:paraId="00000042"><w:r><w:t>Alpha</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000043"><w:r><w:t>Beta</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000044"><w:r><w:t>Gamma</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000045"><w:r><w:t>Delta</w:t></w:r></w:p></w:tc></w:tr>'
            f'<w:tr>{cell("Bottom Left", "00000051", None, 4500)}{cell("Bottom Right", "00000052", None, 4500)}</w:tr>'
            '</w:tbl>'
            '<w:p w14:paraId="00000004"><w:pPr><w:spacing w:before="240"/></w:pPr>'
            '<w:r><w:t>Section C: Footnote primary claim verified by regression tests.</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000005"><w:r><w:t>Temporary note paragraph (deleted before save).</w:t></w:r></w:p>'
            '<w:p w14:paraId="00000006"><w:r><w:t>Section D: Endnote citation attached cleanly.</w:t></w:r></w:p>'
        )
        z.writestr(
            "word/document.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            f'<w:document xmlns:w="{W_NS}" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml">'
            f'<w:body>{body}<w:sectPr><w:pgSz w:w="12240" w:h="15840"/>'
            '<w:pgMar w:top="1080" w:right="1080" w:bottom="1080" w:left="1080"/></w:sectPr>'
            '</w:body></w:document>',
        )
    return buf.getvalue()


def run_test(lib_path: Path, sample_out: Path | None) -> None:
    lib = ctypes.CDLL(str(lib_path))
    lib.openxml_env_create.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_env_create.restype = ctypes.c_int32
    lib.openxml_env_destroy.argtypes = [ctypes.c_void_p]
    lib.openxml_env_destroy.restype = ctypes.c_int32
    lib.openxml_doc_open_zip.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint64, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.openxml_doc_open_zip.restype = ctypes.c_int32
    lib.openxml_doc_release.argtypes = [ctypes.c_void_p]
    lib.openxml_doc_save_zip.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    lib.openxml_doc_save_zip.restype = ctypes.c_int32
    lib.openxml_doc_validate.argtypes = [
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.POINTER(ValReport),
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_void_p,
    ]
    lib.openxml_doc_validate.restype = ctypes.c_int32
    lib.openxml_blob_data.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_blob_data.restype = ctypes.c_int32
    lib.openxml_blob_release.argtypes = [ctypes.c_void_p]
    lib.openxml_cmd_exec.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.POINTER(EditReceipt), ctypes.c_void_p]
    lib.openxml_cmd_exec.restype = ctypes.c_int32
    lib.openxml_env_budget.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(ctypes.c_uint64)]
    lib.openxml_env_budget.restype = ctypes.c_int32

    env = ctypes.c_void_p()
    assert lib.openxml_env_create(None, ctypes.byref(env)) == OPENXML_OK
    doc = ctypes.c_void_p()
    keep: list[object] = []

    raw = build_sample_docx()
    assert lib.openxml_doc_open_zip(env, raw, len(raw), None, ctypes.byref(doc)) == OPENXML_OK

    rcpt = EditReceipt()

    # Table 0: merge (0,0)-(0,1) -> LCM split into 1x3 (total grid cols = 7, width sum = 9000).
    m = CmdMerge()
    m.hdr.struct_size = ctypes.sizeof(m)
    m.present_bits[0] = 0b1111
    m.table_id = make_str("table:0", keep)
    m.start_row0, m.start_col0, m.end_row0, m.end_col0 = 0, 0, 0, 1
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_MERGE_CELLS, ctypes.byref(m), ctypes.byref(rcpt), None) == OPENXML_OK

    sp0 = CmdSplit()
    sp0.hdr.struct_size = ctypes.sizeof(sp0)
    sp0.present_bits[0] = 0b1111
    sp0.table_id = make_str("table:0", keep)
    sp0.index_row0, sp0.index_col0, sp0.target_rows, sp0.target_cols = 0, 0, 1, 3
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_SPLIT_CELL, ctypes.byref(sp0), ctypes.byref(rcpt), None) == OPENXML_OK
    assert rcpt.changed == 3

    # Table 1: split (0,1) 1x1 -> 2x2 with distribute_content=YES.
    sp1 = CmdSplit()
    sp1.hdr.struct_size = ctypes.sizeof(sp1)
    sp1.present_bits[0] = 0b11111
    sp1.table_id = make_str("table:1", keep)
    sp1.index_row0, sp1.index_col0, sp1.target_rows, sp1.target_cols = 0, 1, 2, 2
    sp1.distribute_content = OPENXML_TRIBOOL_YES
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_SPLIT_CELL, ctypes.byref(sp1), ctypes.byref(rcpt), None) == OPENXML_OK
    assert rcpt.changed == 4

    # Add two footnotes (2, 3) and one endnote (2).
    fn1 = CmdAddFootnote()
    fn1.hdr.struct_size = ctypes.sizeof(fn1)
    fn1.body_text = make_str("primary claim", keep)
    fn1.text = make_str("Initial footnote text.", keep)
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_ADD_FOOTNOTE, ctypes.byref(fn1), ctypes.byref(rcpt), None) == OPENXML_OK
    assert rcpt.changed == 1

    fn2 = CmdManageNotes()
    fn2.hdr.struct_size = ctypes.sizeof(fn2)
    fn2.present_bits[0] = (1 << 1) | (1 << 2) | (1 << 5)
    fn2.text = make_str("Will be deleted.", keep)
    fn2.body_text = make_str("Temporary note paragraph", keep)
    fn2.action = OPENXML_WORD_ACTION_MANAGE_NOTES_ADD
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_MANAGE_NOTES, ctypes.byref(fn2), ctypes.byref(rcpt), None) == OPENXML_OK
    assert rcpt.changed == 1

    en1 = CmdManageNotes()
    en1.hdr.struct_size = ctypes.sizeof(en1)
    en1.present_bits[0] = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 5)
    en1.kind = make_str("endnote", keep)
    en1.text = make_str("Final endnote verified with preserved separators 0/1.", keep)
    en1.body_text = make_str("Endnote citation", keep)
    en1.action = OPENXML_WORD_ACTION_MANAGE_NOTES_ADD
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_MANAGE_NOTES, ctypes.byref(en1), ctypes.byref(rcpt), None) == OPENXML_OK
    assert rcpt.changed == 1

    # Update footnote 2 and verify separator protection on 0 and 1.
    upd = CmdManageNotes()
    upd.hdr.struct_size = ctypes.sizeof(upd)
    upd.present_bits[0] = (1 << 0) | (1 << 1) | (1 << 4) | (1 << 5)
    upd.kind = make_str("footnote", keep)
    upd.text = make_str("Updated footnote with XML chars <A&B>.", keep)
    upd.note_id = 2
    upd.action = OPENXML_WORD_ACTION_MANAGE_NOTES_UPDATE
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_MANAGE_NOTES, ctypes.byref(upd), ctypes.byref(rcpt), None) == OPENXML_OK

    for sep_id in (0, 1):
        bad_del = CmdManageNotes()
        bad_del.hdr.struct_size = ctypes.sizeof(bad_del)
        bad_del.present_bits[0] = (1 << 0) | (1 << 4) | (1 << 5)
        bad_del.kind = make_str("footnote", keep)
        bad_del.note_id = sep_id
        bad_del.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE
        assert lib.openxml_cmd_exec(doc, None, OP_WORD_MANAGE_NOTES, ctypes.byref(bad_del), ctypes.byref(rcpt), None) == OPENXML_ERR_TX_CONFLICT

    # Delete footnote 3 and ensure zero orphan references.
    del_fn = CmdManageNotes()
    del_fn.hdr.struct_size = ctypes.sizeof(del_fn)
    del_fn.present_bits[0] = (1 << 0) | (1 << 4) | (1 << 5)
    del_fn.kind = make_str("footnote", keep)
    del_fn.note_id = 3
    del_fn.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE
    assert lib.openxml_cmd_exec(doc, None, OP_WORD_MANAGE_NOTES, ctypes.byref(del_fn), ctypes.byref(rcpt), None) == OPENXML_OK

    saved = ctypes.c_void_p()
    assert lib.openxml_doc_save_zip(doc, ctypes.byref(saved), None) == OPENXML_OK
    ptr = ctypes.c_void_p()
    size = ctypes.c_uint64()
    assert lib.openxml_blob_data(saved, ctypes.byref(ptr), ctypes.byref(size)) == OPENXML_OK
    out_bytes = ctypes.string_at(ptr, size.value)

    if sample_out is not None:
        sample_out.parent.mkdir(parents=True, exist_ok=True)
        sample_out.write_bytes(out_bytes)

    # Reopen and validate (0, 0, 0).
    reopened = ctypes.c_void_p()
    assert lib.openxml_doc_open_zip(env, out_bytes, len(out_bytes), None, ctypes.byref(reopened)) == OPENXML_OK
    report = ValReport()
    assert lib.openxml_doc_validate(reopened, None, ctypes.byref(report), None, 0, None) == OPENXML_OK
    assert (report.historical, report.current, report.introduced) == (0, 0, 0), (
        report.historical, report.current, report.introduced
    )

    # Independent zipfile/ElementTree checks.
    with zipfile.ZipFile(io.BytesIO(out_bytes)) as z:
        assert z.testzip() is None
        doc_root = ET.fromstring(z.read("word/document.xml"))
        fn_root = ET.fromstring(z.read("word/footnotes.xml"))
        en_root = ET.fromstring(z.read("word/endnotes.xml"))

        tables = doc_root.findall(f".//{W}body/{W}tbl")
        assert len(tables) == 2

        g0 = [int(c.attrib[f"{W}w"]) for c in tables[0].findall(f"{W}tblGrid/{W}gridCol")]
        assert len(g0) == 7 and sum(g0) == 9000, g0

        g1 = [int(c.attrib[f"{W}w"]) for c in tables[1].findall(f"{W}tblGrid/{W}gridCol")]
        assert len(g1) == 3 and sum(g1) == 9000, g1
        t1_rows = tables[1].findall(f"{W}tr")
        assert len(t1_rows) == 3

        fn_ids = {el.attrib[f"{W}id"]: el.attrib.get(f"{W}type", "") for el in fn_root.findall(f"{W}footnote")}
        assert fn_ids == {"0": "separator", "1": "continuationSeparator", "2": ""}, fn_ids
        en_ids = {el.attrib[f"{W}id"]: el.attrib.get(f"{W}type", "") for el in en_root.findall(f"{W}endnote")}
        assert en_ids == {"0": "separator", "1": "continuationSeparator", "2": ""}, en_ids

        fn_refs = [el.attrib[f"{W}id"] for el in doc_root.findall(f".//{W}footnoteReference")]
        assert fn_refs == ["2"], fn_refs
        en_refs = [el.attrib[f"{W}id"] for el in doc_root.findall(f".//{W}endnoteReference")]
        assert en_refs == ["2"], en_refs

    lib.openxml_doc_release(reopened)
    lib.openxml_blob_release(saved)
    lib.openxml_doc_release(doc)

    # Check all 7 environment budget accounts return to zero.
    for idx in range(7):
        used = ctypes.c_uint64(1)
        limit = ctypes.c_uint64(0)
        assert lib.openxml_env_budget(env, idx, ctypes.byref(used), ctypes.byref(limit)) == OPENXML_OK
        assert used.value == 0, (idx, used.value)

    assert lib.openxml_env_destroy(env) == OPENXML_OK
    print("word_table_split_notes: OK")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("library", type=Path)
    parser.add_argument("--sample-out", type=Path, default=None)
    args = parser.parse_args()
    run_test(args.library, args.sample_out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
