"""Time the public refresh command on styled reports sharing a high-cardinality cache."""
from __future__ import annotations

import argparse
import ctypes as ct
import io
from pathlib import Path
from statistics import median
import sys
from time import perf_counter_ns
import xml.etree.ElementTree as ET
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "conformance"))
from sheet_pivot import EditReceipt, Hdr, RefreshPivot, Str, c_str, minimal_xlsx, save_zip

NS = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
REL = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PKG = "http://schemas.openxmlformats.org/package/2006/relationships"
MIME = "application/vnd.openxmlformats-officedocument.spreadsheetml."
COLS = "ABCDEFGHIJKLMNOPQRST"


def workbook(rows: int, tables: int) -> bytes:
    with zipfile.ZipFile(io.BytesIO(minimal_xlsx())) as z:
        parts = {path: z.read(path).decode() for path in z.namelist()}
    overrides = []

    def add(path, kind, xml):
        parts["xl/" + path] = xml
        overrides.append(f'<Override PartName="/xl/{path}" ContentType="{MIME}{kind}+xml"/>')

    def relationship(idx, kind, path):
        return f'<Relationship Id="rId{idx}" Type="{REL}/{kind}" Target="{path}"/>'

    def rels(entries):
        return f'<Relationships xmlns="{PKG}">{entries}</Relationships>'

    parts["xl/workbook.xml"] = parts["xl/workbook.xml"].replace(
        '</sheets>', '<sheet name="Report" sheetId="2" r:id="rId3"/></sheets>'
        '<pivotCaches><pivotCache cacheId="1" r:id="rId5"/></pivotCaches>')
    cache = "pivotCache/pivotCacheDefinition1.xml"
    parts["xl/_rels/workbook.xml.rels"] = parts["xl/_rels/workbook.xml.rels"].replace(
        '</Relationships>', relationship(3, "worksheet", "worksheets/sheet2.xml") +
        relationship(4, "sharedStrings", "sharedStrings.xml") +
        relationship(5, "pivotCacheDefinition", cache) + '</Relationships>')
    strings = ''.join(f'<si><t>Label{i:07}</t></si>' for i in range(rows * 5))
    add("sharedStrings.xml", "sharedStrings",
        f'<sst xmlns="{NS}" count="{rows * 5}" uniqueCount="{rows * 5}">{strings}</sst>')
    headers = ''.join(f'<c r="{c}1" t="inlineStr"><is><t>Field{c}</t></is></c>' for c in COLS)
    data = [f'<row r="1">{headers}</row>']
    for i in range(rows):
        cells = ''.join(f'<c r="{c}{i+2}" t="s"><v>{i*5+j}</v></c>' for j, c in enumerate(COLS[:5]))
        cells += ''.join(f'<c r="{c}{i+2}"><v>{i+1}</v></c>' for c in COLS[5:])
        data.append(f'<row r="{i+2}">{cells}</row>')
    parts["xl/worksheets/sheet1.xml"] = f'<worksheet xmlns="{NS}"><sheetData>{"".join(data)}</sheetData></worksheet>'
    fields = ''.join(f'<cacheField name="Field{c}"><sharedItems/></cacheField>' for c in COLS)
    add(cache, "pivotCacheDefinition",
        f'<pivotCacheDefinition xmlns="{NS}" xmlns:r="{REL}" r:id="rId1" recordCount="0">'
        f'<cacheSource type="worksheet"><worksheetSource sheet="Data" ref="A1:T{rows+1}"/></cacheSource>'
        f'<cacheFields count="20">{fields}</cacheFields></pivotCacheDefinition>')
    parts["xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels"] = rels(
        relationship(1, "pivotCacheRecords", "pivotCacheRecords1.xml"))
    add("pivotCache/pivotCacheRecords1.xml", "pivotCacheRecords", f'<pivotCacheRecords xmlns="{NS}" count="0"/>')
    axes = ''.join(f'<field x="{j}"/>' for j in range(5))
    values = ''.join(f'<dataField name="Sum{c}" fld="{j}" subtotal="sum"/>' for j, c in enumerate(COLS) if j >= 5)
    pivot_fields = '<pivotField axis="axisRow"><items count="0"/></pivotField>' * 5 + '<pivotField dataField="1"/>' * 15
    links, report = [], []
    for n in range(1, tables + 1):
        start = (n - 1) * (rows + 2) + 1
        path = f'pivotTables/pivotTable{n}.xml'
        add(path, "pivotTable",
            f'<pivotTableDefinition xmlns="{NS}" name="Report{n}" cacheId="1" dataCaption="Values" '
            f'rowGrandTotals="0" colGrandTotals="0"><location ref="A{start}:T{start+rows}" '
            f'firstHeaderRow="1" firstDataRow="1" firstDataCol="5"/><pivotFields count="20">{pivot_fields}</pivotFields>'
            f'<rowFields count="5">{axes}</rowFields><rowItems count="0"/><colFields count="1"><field x="-2"/></colFields>'
            f'<colItems count="0"/><dataFields count="15">{values}</dataFields></pivotTableDefinition>')
        links.append(relationship(n, "pivotTable", "../" + path))
        parts[f"xl/pivotTables/_rels/pivotTable{n}.xml.rels"] = rels(relationship(1, "pivotCacheDefinition", "../" + cache))
        for i in range(start, start + rows + 1):
            cells = ''.join(f'<c r="{c}{i}" s="0"/>' for c in COLS)
            report.append(f'<row r="{i}">{cells}</row>')
    parts["xl/worksheets/_rels/sheet2.xml.rels"] = rels("".join(links))
    add("worksheets/sheet2.xml", "worksheet", f'<worksheet xmlns="{NS}"><sheetData>{"".join(report)}</sheetData></worksheet>')
    parts["[Content_Types].xml"] = parts["[Content_Types].xml"].replace('</Types>', "".join(overrides) + '</Types>')
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for path, xml in parts.items():
            z.writestr(zipfile.ZipInfo(path), xml, compress_type=zipfile.ZIP_DEFLATED)
    return buf.getvalue()


def verify(payload, rows, tables):
    with zipfile.ZipFile(io.BytesIO(payload)) as z:
        assert z.testzip() is None
        sst = ET.fromstring(z.read("xl/sharedStrings.xml"))
        assert len(sst) == rows * 5 + 20
        labels = [item.findtext(f"{{{NS}}}t") for item in sst]
        assert labels[:rows * 5] == [f"Label{i:07}" for i in range(rows * 5)]
        headers = [f"Field{c}" for c in COLS[:5]] + [f"Sum{c}" for c in COLS[5:]]
        report = ET.fromstring(z.read("xl/worksheets/sheet2.xml")).find(f"{{{NS}}}sheetData")
        assert len(report) == (rows + 1) * tables
        for i, row in enumerate(report):
            assert len(row) == 20 and all(cell.get("s") == "0" for cell in row)
            j = i % (rows + 1)
            if j:
                assert all(c.get("t") == "s" for c in row[:5])
                assert [int(c[0].text) for c in row[:5]] == list(range(5 * (j - 1), 5 * j))
                assert all(float(c[0].text) == j for c in row[5:])
            else:
                assert all(c.get("t") == "s" for c in row)
                assert [labels[int(c[0].text)] for c in row] == headers
        assert len(ET.fromstring(z.read("xl/pivotCache/pivotCacheRecords1.xml"))) == rows


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("library", type=Path)
    ap.add_argument("--baseline", type=Path, help="alternate with a baseline library on the same input")
    ap.add_argument("--rows", type=int, default=1000)
    ap.add_argument("--tables", type=int, default=2)
    ap.add_argument("--reps", type=int, default=7)
    ap.add_argument("--warmup", type=int, default=2)
    args = ap.parse_args()
    if not __debug__:
        ap.error("run without -O so the output checks are enabled")
    if (min(args.rows, args.tables, args.reps) < 1 or args.warmup < 0 or
            (args.rows + 1) * len(COLS) > 1048576 or (args.rows + 2) * args.tables > 1048576):
        ap.error("invalid dimensions or iteration count")
    payload = workbook(args.rows, args.tables)
    sheet, buf = c_str("Report")
    req = RefreshPivot(Hdr(ct.sizeof(RefreshPivot), 0, 0), 1, sheet, Str(), Str(), Str())
    runs = []
    for path in (args.baseline, args.library):
        if path is not None:
            lib = ct.CDLL(str(path.resolve()))
            env = ct.c_void_p()
            assert lib.openxml_env_create(None, ct.byref(env)) == 0
            runs.append((lib, env, []))
    print(f"{args.rows}x20, {args.rows*5} labels, {args.tables} pivot table(s)")
    try:
        for n in range(-args.warmup, args.reps):
            for lib, env, samples in (runs if n % 2 == 0 else reversed(runs)):
                doc, receipt = ct.c_void_p(), EditReceipt()
                assert lib.openxml_doc_open_zip(env, payload, len(payload), None, ct.byref(doc)) == 0
                try:
                    begin = perf_counter_ns()
                    rc = lib.openxml_cmd_exec(doc, None, 0x020A0003, ct.byref(req), ct.byref(receipt), None)
                    elapsed = perf_counter_ns() - begin
                    assert rc == 0 and receipt.changed == args.tables, (rc, receipt.changed)
                    if n >= 0:
                        samples.append(elapsed / 1e6)
                    if n == args.reps - 1:
                        verify(save_zip(lib, doc), args.rows, args.tables)
                finally:
                    lib.openxml_doc_release(doc)
    finally:
        for lib, env, _ in runs:
            assert lib.openxml_env_destroy(env) == 0
    for lib, _, samples in runs:
        print(f"{lib._name}, median {median(samples):.3f} ms")
        print("samples (ms)", [round(ms, 3) for ms in samples])
    if args.baseline:
        print(f"speedup {median(runs[0][2]) / median(runs[1][2]):.2f}x")


if __name__ == "__main__":
    main()
