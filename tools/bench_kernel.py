"""Run and compare single-boundary kernel benchmarks, including process-isolated ZIP saves."""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import gzip
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import platform
import random
import re
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""
LIBRARY = {"win32": "openxml.dll", "darwin": "libopenxml.dylib"}.get(sys.platform, "libopenxml.so")
MIB = 1 << 20


def git_sha() -> str:
    try:
        return subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip()
    except Exception:
        return "unknown"


def cpu_name() -> str:
    if sys.platform == "win32":
        try:
            out = subprocess.check_output(
                ["powershell", "-NoProfile", "-Command",
                 "(Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name).Trim()"],
                text=True,
            ).strip()
            if out:
                return out
        except Exception:
            pass
    return platform.processor() or "unknown"


def dll_info(build: Path) -> dict:
    dll = build / "engine" / LIBRARY
    if not dll.exists():
        return {"exists": False}
    data = dll.read_bytes()
    return {
        "name": dll.name,
        "bytes": len(data),
        "gzip_bytes": len(gzip.compress(data, mtime=0)),
        "sha256": sha256(data).hexdigest(),
    }


def render_table(results: list[dict]) -> str:
    lines = [
        "| Benchmark | Group | Median (us) | P95 (us) | Min (us) | CV (%) | Throughput (MiB/s) | Rate (items/s) | Peak RSS (MiB) | Private (MiB) |",
        "| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for r in results:
        lines.append(
            f"| `{r['name']}` | `{r['group']}` | {r['median_us']:,.2f} | {r['p95_us']:,.2f} | "
            f"{r['min_us']:,.2f} | {r['cv_pct']:.1f} | {r['mb_per_sec']:,.2f} | "
            f"{r['items_per_sec']:,.0f} | {r['peak_working_set_bytes'] / (1024*1024):.1f} | "
            f"{r['private_bytes'] / (1024*1024):.1f} |"
        )
    return "\n".join(lines) + "\n"


SHEET = "xl/worksheets/sheet1.xml"
SHEET_NS = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
WORD_NS = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
REL_NS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
TYPES_NS = "http://schemas.openxmlformats.org/package/2006/content-types"
PKGREL_NS = "http://schemas.openxmlformats.org/package/2006/relationships"


def col_letter(index: int) -> str:
    n = index + 1
    chars = []
    while n:
        n -= 1
        chars.append(chr(ord("A") + (n % 26)))
        n //= 26
    return "".join(reversed(chars))


def _check_deflate_ratios(path: Path) -> tuple[int, int]:
    xml_plain = 0
    xml_zip = 0
    with zipfile.ZipFile(path) as z:
        for info in z.infolist():
            if info.filename.endswith((".xml", ".rels")):
                xml_plain += info.file_size
                xml_zip += info.compress_size
            if info.compress_type == zipfile.ZIP_DEFLATED and info.file_size > max(info.compress_size, 1) * 50:
                raise ValueError(f"Compression ratio too high for {info.filename}: {info.file_size} / {info.compress_size}")
    return xml_plain, xml_zip


def _build_styles_xml(xf_count: int = 32) -> bytes:
    xfs = "".join(
        f'<xf numFmtId="{i % 10}" fontId="{i % 4}" fillId="{i % 3}" borderId="{i % 2}" xfId="0"/>'
        for i in range(xf_count)
    )
    return (
        f'<styleSheet xmlns="{SHEET_NS}">'
        '<fonts count="4">'
        '<font><sz val="11"/><name val="Calibri"/></font>'
        '<font><b/><sz val="11"/><name val="Microsoft YaHei"/></font>'
        '<font><i/><sz val="10"/><name val="Calibri"/></font>'
        '<font><sz val="12"/><name val="Microsoft YaHei"/></font>'
        '</fonts>'
        '<fills count="3">'
        '<fill><patternFill patternType="none"/></fill>'
        '<fill><patternFill patternType="gray125"/></fill>'
        '<fill><patternFill patternType="solid"><fgColor rgb="FFEAF2FB"/></patternFill></fill>'
        '</fills>'
        '<borders count="2">'
        '<border><left/><right/><top/><bottom/><diagonal/></border>'
        '<border><left style="thin"/><right style="thin"/><top style="thin"/><bottom style="thin"/><diagonal/></border>'
        '</borders>'
        '<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>'
        f'<cellXfs count="{xf_count}">{xfs}</cellXfs>'
        '</styleSheet>'
    ).encode("utf-8")


def _build_worksheet_xml(rows: int, cols: int, ss_count: int, seed: int, edited: bool = False) -> tuple[bytes, list[str]]:
    rng = random.Random(seed)
    letters = [col_letter(c) for c in range(cols)]
    chunks = [
        f'<worksheet xmlns="{SHEET_NS}">',
        f'<dimension ref="A1:{letters[-1]}{rows}"/>',
        '<sheetData>',
    ]
    formula_refs: list[str] = []
    for r in range(1, rows + 1):
        bump = edited and (r % 60 == 1)
        row_cells = [f'<row r="{r}">']
        for c in range(cols):
            ref = f"{letters[c]}{r}"
            style = (r * 7 + c * 3) % 32
            kind = (r + c) % 5
            if kind in (0, 1):
                sid = (rng.randrange(ss_count) + (17 if bump else 0)) % ss_count
                row_cells.append(f'<c r="{ref}" s="{style}" t="s"><v>{sid}</v></c>')
            elif kind == 4 and c == cols - 1:
                row_cells.append(f'<c r="{ref}" s="{style}"><f>SUM({letters[0]}{r}:{letters[cols - 2]}{r})</f><v>{r * 13 + (99 if bump else 0)}</v></c>')
                if len(formula_refs) < 4000:
                    formula_refs.append(ref)
            else:
                val = rng.uniform(-1e6, 1e6) + (1234.56 if bump else 0.0)
                row_cells.append(f'<c r="{ref}" s="{style}"><v>{val:.4f}</v></c>')
        row_cells.append('</row>')
        chunks.append("".join(row_cells))
    chunks.append('</sheetData></worksheet>')
    return "".join(chunks).encode("utf-8"), formula_refs


def make_complex_xlsx(path: Path, edit_path: Path, label: str) -> dict:
    if label == "complex_xlsx_25mb":
        ss_count, s1_rows, extra_sheets, extra_rows, media_count, seed = 40000, 6000, 3, 1200, 2, 41001
    elif label == "complex_xlsx_50mb":
        ss_count, s1_rows, extra_sheets, extra_rows, media_count, seed = 60000, 9000, 4, 1500, 4, 41002
    else:
        raise ValueError(f"Unknown complex xlsx label: {label}")

    rng = random.Random(seed)
    ss_items = [
        f'<si><t>项目-{i:05d} 部门{i % 113} 条款&amp;{rng.randint(100000, 999999)} note_{rng.getrandbits(32):08x}</t></si>'
        for i in range(ss_count)
    ]
    shared_strings = (
        f'<sst xmlns="{SHEET_NS}" count="{ss_count * 2}" uniqueCount="{ss_count}">'
        + "".join(ss_items)
        + '</sst>'
    ).encode("utf-8")

    sheet1_xml, formula_refs = _build_worksheet_xml(s1_rows, 20, ss_count, seed + 10, edited=False)
    sheet1_edit, _ = _build_worksheet_xml(s1_rows, 20, ss_count, seed + 10, edited=True)
    edit_path.write_bytes(sheet1_edit)

    total_sheets = 1 + extra_sheets
    overrides = [
        '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>',
        '<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>',
        '<Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>',
        '<Override PartName="/xl/calcChain.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.calcChain+xml"/>',
    ]
    sheet_nodes = []
    wb_rels = [
        f'<Relationship Id="rIdStyles" Type="{REL_NS}/styles" Target="styles.xml"/>',
        f'<Relationship Id="rIdSS" Type="{REL_NS}/sharedStrings" Target="sharedStrings.xml"/>',
        f'<Relationship Id="rIdCalc" Type="{REL_NS}/calcChain" Target="calcChain.xml"/>',
    ]
    for s in range(1, total_sheets + 1):
        overrides.append(
            f'<Override PartName="/xl/worksheets/sheet{s}.xml" '
            'ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
        )
        sheet_nodes.append(f'<sheet name="表{s}" sheetId="{s}" r:id="rIdS{s}"/>')
        wb_rels.append(f'<Relationship Id="rIdS{s}" Type="{REL_NS}/worksheet" Target="worksheets/sheet{s}.xml"/>')

    parts = {
        "[Content_Types].xml": (
            f'<Types xmlns="{TYPES_NS}">'
            '<Default Extension="bin" ContentType="application/octet-stream"/>'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            + "".join(overrides)
            + '</Types>'
        ).encode("utf-8"),
        "_rels/.rels": (
            f'<Relationships xmlns="{PKGREL_NS}">'
            f'<Relationship Id="rId1" Type="{REL_NS}/officeDocument" Target="xl/workbook.xml"/>'
            '</Relationships>'
        ).encode("utf-8"),
        "xl/workbook.xml": (
            f'<workbook xmlns="{SHEET_NS}" xmlns:r="{REL_NS}"><sheets>'
            + "".join(sheet_nodes)
            + '</sheets></workbook>'
        ).encode("utf-8"),
        "xl/_rels/workbook.xml.rels": (
            f'<Relationships xmlns="{PKGREL_NS}">' + "".join(wb_rels) + '</Relationships>'
        ).encode("utf-8"),
        "xl/styles.xml": _build_styles_xml(32),
        "xl/sharedStrings.xml": shared_strings,
        "xl/worksheets/sheet1.xml": sheet1_xml,
        "xl/calcChain.xml": (
            f'<calcChain xmlns="{SHEET_NS}">'
            + "".join(f'<c r="{ref}" i="1"/>' for ref in formula_refs)
            + '</calcChain>'
        ).encode("utf-8"),
    }
    for s in range(2, total_sheets + 1):
        extra_xml, _ = _build_worksheet_xml(extra_rows, 20, ss_count, seed + 100 + s, edited=False)
        parts[f"xl/worksheets/sheet{s}.xml"] = extra_xml

    with zipfile.ZipFile(path, "w") as z:
        for name, data in parts.items():
            z.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)
        for i in range(media_count):
            z.writestr(zipfile.ZipInfo(f"xl/media/chart{i}.bin"), rng.randbytes(10 * MIB), compress_type=zipfile.ZIP_STORED)

    xml_plain, xml_zip = _check_deflate_ratios(path)
    return {
        "part_uri": SHEET,
        "expected_edit_bytes": len(sheet1_edit),
        "input_xml_plain_bytes": xml_plain,
        "input_xml_zip_bytes": xml_zip,
    }


def _build_docx_body(paragraphs: int, seed: int, edited: bool = False) -> bytes:
    rng = random.Random(seed)
    chunks = [f'<w:document xmlns:w="{WORD_NS}"><w:body>']
    for i in range(paragraphs):
        tag = "rev2" if (edited and i % 40 == 0) else "rev1"
        tok = f"{rng.getrandbits(48):012x}"
        chunks.append(
            f'<w:p><w:pPr><w:pStyle w:val="Normal"/></w:pPr>'
            f'<w:r><w:rPr><w:sz w:val="{20 + (i % 6) * 2}"/></w:rPr>'
            f'<w:t xml:space="preserve">第{i + 1}段 {tag} 合同条款与技术指标摘要：编号 {tok}，金额 {rng.uniform(100, 999999):.2f} 元，说明 &amp; 校验记录。</w:t>'
            f'</w:r></w:p>'
        )
        if i % 50 == 49:
            rows = []
            for r in range(3):
                cells = []
                for c in range(4):
                    ctok = f"{rng.getrandbits(32):08x}"
                    cells.append(
                        f'<w:tc><w:p><w:r><w:t>行{r + 1}列{c + 1} {ctok} {rng.randint(1000, 9999)}</w:t></w:r></w:p></w:tc>'
                    )
                rows.append('<w:tr>' + "".join(cells) + '</w:tr>')
            chunks.append(
                '<w:tbl><w:tblPr/><w:tblGrid>'
                '<w:gridCol w:w="2160"/><w:gridCol w:w="2160"/><w:gridCol w:w="2160"/><w:gridCol w:w="2160"/>'
                '</w:tblGrid>'
                + "".join(rows)
                + '</w:tbl>'
            )
    chunks.append('<w:sectPr/></w:body></w:document>')
    return "".join(chunks).encode("utf-8")


def make_complex_docx(path: Path, edit_path: Path) -> dict:
    rng = random.Random(42001)
    doc_xml = _build_docx_body(10000, 42010, edited=False)
    doc_edit = _build_docx_body(10000, 42010, edited=True)
    edit_path.write_bytes(doc_edit)

    comments_xml = (
        f'<w:comments xmlns:w="{WORD_NS}">'
        + "".join(
            f'<w:comment w:id="{i}" w:author="Reviewer{i % 7}" w:initials="R{i % 7}">'
            f'<w:p><w:r><w:t>审阅意见 {i}: {rng.getrandbits(32):08x} 请核对数据口径。</w:t></w:r></w:p></w:comment>'
            for i in range(1500)
        )
        + '</w:comments>'
    ).encode("utf-8")

    parts = {
        "[Content_Types].xml": (
            f'<Types xmlns="{TYPES_NS}">'
            '<Default Extension="bin" ContentType="application/octet-stream"/>'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            '<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>'
            '<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>'
            '<Override PartName="/word/comments.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"/>'
            '<Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>'
            '<Override PartName="/word/footer1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"/>'
            '</Types>'
        ).encode("utf-8"),
        "_rels/.rels": (
            f'<Relationships xmlns="{PKGREL_NS}">'
            f'<Relationship Id="rId1" Type="{REL_NS}/officeDocument" Target="word/document.xml"/>'
            '</Relationships>'
        ).encode("utf-8"),
        "word/_rels/document.xml.rels": (
            f'<Relationships xmlns="{PKGREL_NS}">'
            f'<Relationship Id="rId1" Type="{REL_NS}/styles" Target="styles.xml"/>'
            f'<Relationship Id="rId2" Type="{REL_NS}/numbering" Target="numbering.xml"/>'
            f'<Relationship Id="rId3" Type="{REL_NS}/comments" Target="comments.xml"/>'
            f'<Relationship Id="rId4" Type="{REL_NS}/header" Target="header1.xml"/>'
            f'<Relationship Id="rId5" Type="{REL_NS}/footer" Target="footer1.xml"/>'
            '</Relationships>'
        ).encode("utf-8"),
        "word/document.xml": doc_xml,
        "word/styles.xml": f'<w:styles xmlns:w="{WORD_NS}"><w:style w:type="paragraph" w:styleId="Normal"><w:name w:val="Normal"/></w:style></w:styles>'.encode("utf-8"),
        "word/numbering.xml": f'<w:numbering xmlns:w="{WORD_NS}"/>'.encode("utf-8"),
        "word/comments.xml": comments_xml,
        "word/header1.xml": f'<w:hdr xmlns:w="{WORD_NS}"><w:p><w:r><w:t>基准文档页眉</w:t></w:r></w:p></w:hdr>'.encode("utf-8"),
        "word/footer1.xml": f'<w:ftr xmlns:w="{WORD_NS}"><w:p><w:r><w:t>第 1 页</w:t></w:r></w:p></w:ftr>'.encode("utf-8"),
    }

    with zipfile.ZipFile(path, "w") as z:
        for name, data in parts.items():
            z.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)
        for i in range(2):
            z.writestr(zipfile.ZipInfo(f"word/media/image{i}.bin"), rng.randbytes(11 * MIB), compress_type=zipfile.ZIP_STORED)

    xml_plain, xml_zip = _check_deflate_ratios(path)
    return {
        "part_uri": "word/document.xml",
        "expected_edit_bytes": len(doc_edit),
        "input_xml_plain_bytes": xml_plain,
        "input_xml_zip_bytes": xml_zip,
    }


def verify_complex_package(src: Path, dst: Path, dirty_part: str, expected_edit: bytes) -> dict:
    with zipfile.ZipFile(src) as before, zipfile.ZipFile(dst) as after:
        if after.testzip() is not None:
            raise ValueError("Corrupt CRC in complex saved package")
        if sorted(before.namelist()) != sorted(after.namelist()):
            raise ValueError("Saved complex package has a different part inventory")
        for name in before.namelist():
            if name == dirty_part:
                if after.read(name) != expected_edit:
                    raise ValueError(f"Edited part mismatch: {name}")
                continue
            if after.read(name) != before.read(name):
                raise ValueError(f"Untouched part content changed: {name}")
            if before.getinfo(name).compress_type != after.getinfo(name).compress_type:
                raise ValueError(f"Untouched part compression changed: {name}")
            if before.getinfo(name).compress_type == zipfile.ZIP_DEFLATED:
                if compressed_frame(src, before.getinfo(name)) != compressed_frame(dst, after.getinfo(name)):
                    raise ValueError(f"Untouched part deflated frame changed: {name}")
        dirty_info = after.getinfo(dirty_part)
        return {
            "dirty_plain_bytes": dirty_info.file_size,
            "dirty_output_compressed_bytes": dirty_info.compress_size,
            "dirty_output_compress_type": dirty_info.compress_type,
            "input_bytes": src.stat().st_size,
            "output_bytes": dst.stat().st_size,
        }


def run_complex_cases(args: argparse.Namespace, exe: Path, env: dict) -> list[dict]:
    rows = []
    for label in ("complex_xlsx_25mb", "complex_docx_25mb", "complex_xlsx_50mb"):
        names = [f"complex_{stage}_{label}" for stage in ("e2e", "open", "edit", "prepare", "save_zip", "io")]
        if not any(args.filter in name for name in names):
            continue
        with tempfile.TemporaryDirectory(prefix=f"openxml-{label}-") as tmp:
            work = Path(tmp)
            ext = ".docx" if "docx" in label else ".xlsx"
            source = work / f"input{ext}"
            edit_file = work / "edit.xml"
            target = work / f"output{ext}"
            meta = make_complex_docx(source, edit_file) if "docx" in label else make_complex_xlsx(source, edit_file, label)
            digest = sha256(source.read_bytes()).hexdigest()
            cmd = [
                str(exe), source.name, target.name, edit_file.name, label,
                "--part", meta["part_uri"],
                "--reps", str(args.reps), "--warmup", str(args.warmup),
                "--json", f"{label}.json",
            ]
            print(f"==> {' '.join(cmd)}", flush=True)
            subprocess.check_call(cmd, cwd=work, env=env)
            verify = verify_complex_package(source, target, meta["part_uri"], edit_file.read_bytes())
            results = json.loads((work / f"{label}.json").read_text(encoding="utf8"))
            if [r["name"] for r in results] != names:
                raise ValueError(f"Unexpected complex results for {label}")
            for r in results:
                if args.filter in r["name"]:
                    if not r["ok"] or not r["peak_working_set_bytes"]:
                        raise ValueError(f"Inconsistent complex counters for {label}")
                    r.update(
                        **verify,
                        input_sha256=digest,
                        dirty_part=meta["part_uri"],
                        input_xml_plain_bytes=meta["input_xml_plain_bytes"],
                        input_xml_zip_bytes=meta["input_xml_zip_bytes"],
                        peak_rss_bytes=r["peak_working_set_bytes"],
                        output_verified=True,
                    )
                    rows.append(r)
    return rows


def summarize_complex(rows: list[dict]) -> str:
    by_label: dict[str, dict[str, dict]] = {}
    for row in rows:
        for stage in ("e2e", "open", "edit", "prepare", "save_zip", "io"):
            prefix = f"complex_{stage}_"
            if row["name"].startswith(prefix):
                label = row["name"][len(prefix):]
                by_label.setdefault(label, {})[stage] = row
                break
    if not by_label:
        return ""
    lines = [
        "## Complex Package Open -> Edit -> Save Breakdown",
        "",
        "| Scenario | Input MiB | Output MiB | Dirty Part (Plain -> Zip, Method) | E2E ms | Open ms (%) | Edit ms (%) | Prepare ms (%) | SaveZIP ms (%) | I/O ms (%) | Peak RSS MiB |",
        "| :--- | ---: | ---: | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for label, stages in by_label.items():
        if "e2e" not in stages:
            continue
        e2e = stages["e2e"]
        total = max(e2e["median_us"], 1e-9)

        def fmt(key: str) -> str:
            if key not in stages:
                return "-"
            ms = stages[key]["median_us"] / 1000.0
            pct = stages[key]["median_us"] / total * 100.0
            return f"{ms:.2f} ({pct:.1f}%)"

        method = "STORE" if e2e["dirty_output_compress_type"] == 0 else "DEFLATE"
        dirty = (
            f"`{e2e['dirty_part']}` ({e2e['dirty_plain_bytes'] / MIB:.2f} -> "
            f"{e2e['dirty_output_compressed_bytes'] / MIB:.2f} MiB, {method})"
        )
        lines.append(
            f"| `{label}` | {e2e['input_bytes'] / MIB:.2f} | {e2e['output_bytes'] / MIB:.2f} | {dirty} | "
            f"{e2e['median_us'] / 1000.0:.2f} | {fmt('open')} | {fmt('edit')} | {fmt('prepare')} | "
            f"{fmt('save_zip')} | {fmt('io')} | {e2e['peak_rss_bytes'] / MIB:.1f} |"
        )
    return "\n".join(lines) + "\n"


def worksheet(value: int) -> bytes:
    return (f'<worksheet xmlns="{SHEET_NS}"><sheetData><row r="1">'
            f'<c r="A1"><v>{value}</v></c></row></sheetData></worksheet>').encode()


def make_package(path: Path, mib: int) -> None:
    """Deterministic OPC input, with deflated XML and distinct stored binary frames."""
    parts = {
        "[Content_Types].xml": (
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="bin" ContentType="application/octet-stream"/>'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
            f'<Override PartName="/{SHEET}" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
            '</Types>'),
        "xl/workbook.xml": (
            f'<workbook xmlns="{SHEET_NS}" xmlns:r="{REL_NS}"><sheets>'
            '<sheet name="Bench" sheetId="1" r:id="rId1"/></sheets></workbook>'),
        SHEET: worksheet(1),
    }
    for key, kind, target in [("_rels/.rels", "officeDocument", "xl/workbook.xml"),
                              ("xl/_rels/workbook.xml.rels", "worksheet", "worksheets/sheet1.xml")]:
        parts[key] = ('<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                      f'<Relationship Id="rId1" Type="{REL_NS}/{kind}" Target="{target}"/></Relationships>')
    rng = random.Random(29895)
    with zipfile.ZipFile(path, "w") as z:
        for name, data in parts.items():
            z.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)
        for i in range(mib // 10):
            z.writestr(zipfile.ZipInfo(f"xl/media/data{i}.bin"), rng.randbytes(10 * MIB))


def compressed_frame(file: Path, info: zipfile.ZipInfo) -> bytes:
    with file.open("rb") as f:
        f.seek(info.header_offset + 26)
        f.seek(sum(struct.unpack("<HH", f.read(4))), 1)
        return f.read(info.compress_size)


def verify_package(src: Path, dst: Path, dirty: bool) -> None:
    with zipfile.ZipFile(src) as before, zipfile.ZipFile(dst) as after:
        if sorted(before.namelist()) != sorted(after.namelist()):
            raise ValueError("Saved package has a different part inventory")
        for name in before.namelist():
            changed = dirty and name == SHEET
            expected = worksheet(2) if changed else before.read(name)
            if after.read(name) != expected:
                raise ValueError(f"Unexpected part contents: {name}")
            if not changed and before.getinfo(name).compress_type != after.getinfo(name).compress_type:
                raise ValueError(f"Compression changed: {name}")
            if not changed and before.getinfo(name).compress_type == zipfile.ZIP_DEFLATED:
                if compressed_frame(src, before.getinfo(name)) != compressed_frame(dst, after.getinfo(name)):
                    raise ValueError(f"Compressed frame changed: {name}")


def run_save_cases(args: argparse.Namespace, exe: Path, env: dict) -> list[dict]:
    rows = []
    for mib in (50, 100):
        with tempfile.TemporaryDirectory(prefix="openxml-save-") as tmp:
            work = Path(tmp)
            source = work / "input.zip"
            for mode in ("clean", "edit"):
                suffix = f"{mode}_{mib}mb"
                names = [f"save_{stage}_{suffix}" for stage in ("e2e", "zip")]
                if not any(args.filter in name for name in names):
                    continue
                if not source.exists():
                    make_package(source, mib)
                    digest = sha256(source.read_bytes()).hexdigest()
                    (work / "edit.xml").write_bytes(worksheet(2))
                target = work / f"{mode}.zip"
                cmd = [str(exe), source.name, target.name, "edit.xml" if mode == "edit" else "-",
                       f"{mib}mb", "--reps", str(args.reps), "--warmup", str(args.warmup),
                       "--json", f"{mode}.json"]
                subprocess.check_call(cmd, cwd=work, env=env)
                verify_package(source, target, mode == "edit")
                results = json.loads((work / f"{mode}.json").read_text(encoding="utf8"))
                if [r["name"] for r in results] != names:
                    raise ValueError(f"Unexpected save results for {suffix}")
                for r in results:
                    if args.filter in r["name"]:
                        if not r["ok"] or r["bytes_per_op"] != target.stat().st_size or not r["peak_working_set_bytes"]:
                            raise ValueError(f"Inconsistent save counters for {suffix}")
                        r.update(input_bytes=source.stat().st_size, input_sha256=digest,
                                 peak_rss_bytes=r["peak_working_set_bytes"],
                                 output_verified=True)
                        rows.append(r)
    return rows


def summarize_scaling(rows: list[dict], isolated: bool) -> str:
    prefix = "isolated_" if isolated else ""
    title = "Independent environments and views" if isolated else "Shared immutable view"
    group = []
    for row in rows:
        match = re.fullmatch(rf"cabi_view_inspect_{prefix}(\d+)t_800k", row["name"])
        if match:
            group.append((int(match[1]), row))
    group.sort()
    if not group or group[0][0] != 1:
        return ""
    lines = [f"## {title} · 800,000 inspections", "",
             "| Threads | Median (ms) | M ops/s | Speedup vs 1T | Efficiency |",
             "| ---: | ---: | ---: | ---: | ---: |"]
    for threads, row in group:
        speedup = row["items_per_sec"] / group[0][1]["items_per_sec"]
        row.update(threads=threads, speedup=speedup, efficiency=speedup / threads)
        lines.append(f"| {threads} | {row['median_us']/1000:.2f} | {row['items_per_sec']/1e6:.2f} | "
                     f"{speedup:.2f}x | {speedup/threads:.1%} |")
    return "\n".join(lines) + "\n"


def cmd_run(args: argparse.Namespace) -> int:
    if args.reps < 1 or args.warmup < 0:
        raise ValueError("Expected reps >= 1 and warmup >= 0")
    limit = args.word_append_limit_ms
    if limit is not None and (not math.isfinite(limit) or limit <= 0):
        raise ValueError("Expected a positive finite --word-append-limit-ms")
    build = args.build.resolve()
    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([
        str(build / "engine"),
        str(build / "vcpkg_installed" / "x64-windows" / "bin"),
        env.get("PATH", ""),
    ])

    all_results: list[dict] = []
    binaries = {}
    for stem in ("bench_opc", "bench_kernel"):
        if args.filter.startswith(("save_", "complex_")):
            break
        exe = build / "engine" / (stem + EXE)
        if not exe.exists():
            raise FileNotFoundError(f"Missing benchmark binary: {exe}")
        binaries[exe.name] = sha256(exe.read_bytes()).hexdigest()
        part_json = out_dir / f"{exe.stem}.json"
        cmd = [str(exe), "--reps", str(args.reps), "--warmup", str(args.warmup), "--json", str(part_json)]
        if args.filter:
            cmd += ["--filter", args.filter]
        print(f"==> {' '.join(cmd)}", flush=True)
        subprocess.check_call(cmd, env=env)
        all_results.extend(json.loads(part_json.read_text(encoding="utf8")))

    save_exe = build / "engine" / ("bench_save" + EXE)
    save_results = run_save_cases(args, save_exe, env)
    if save_results:
        binaries[save_exe.name] = sha256(save_exe.read_bytes()).hexdigest()
        (out_dir / "bench_save.json").write_text(json.dumps(save_results, indent=2) + "\n", encoding="utf8")
        all_results.extend(save_results)
    complex_results = run_complex_cases(args, save_exe, env)
    if complex_results:
        binaries[save_exe.name] = sha256(save_exe.read_bytes()).hexdigest()
        (out_dir / "bench_complex.json").write_text(json.dumps(complex_results, indent=2) + "\n", encoding="utf8")
        all_results.extend(complex_results)
    if not all_results:
        raise ValueError(f"No matching benchmark for {args.filter!r}")
    gate = ""
    passed = True
    if limit is not None:
        row = next((r for r in all_results if r["name"] == "cabi_word_append_10k"), None)
        if row is None:
            raise ValueError("--word-append-limit-ms requires cabi_word_append_10k in the selected benchmarks")
        elapsed = row["median_us"] / 1000
        passed = 0 < elapsed < limit
        gate = f"Word 10k median {elapsed:.3f} ms (limit < {limit:g} ms) — {'PASS' if passed else 'FAIL'}"
        print(gate)
    scaling = "\n".join(filter(None, [
        summarize_scaling(all_results, False),
        summarize_scaling(all_results, True),
        summarize_complex(all_results),
    ]))
    payload = {
        "label": args.label,
        "filter": args.filter,
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "git_sha": git_sha(),
        "platform": platform.platform(),
        "cpu": cpu_name(),
        "cpu_count": os.cpu_count(),
        "build_dir": str(args.build),
        "reps": args.reps,
        "warmup": args.warmup,
        "openxml_dll": dll_info(build),
        "benchmark_sha256": binaries,
        "results": all_results,
    }
    baseline_path = out_dir / "baseline.json"
    baseline_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf8")

    dll = payload["openxml_dll"]
    report = [
        f"# Single-Boundary Kernel Benchmark Baseline (`{args.label}`)",
        "",
        f"- **Timestamp (UTC)**: `{payload['timestamp_utc']}`",
        f"- **Checkout HEAD**: `{payload['git_sha']}`",
        f"- **Platform**: `{payload['platform']}`",
        f"- **CPU**: `{payload['cpu']}` (`{payload['cpu_count']}` logical cores)",
        f"- **Build Dir**: `{payload['build_dir']}`",
        f"- **Reps / Warmup**: `{args.reps}` / `{args.warmup}`",
    ]
    if gate:
        report.append(f"- {gate}")
    if dll.get("exists", True) and "bytes" in dll:
        report.append(
            f"- **{dll['name']}**: `{dll['bytes']:,}` B raw / `{dll['gzip_bytes']:,}` B gzip / SHA-256 `{dll['sha256']}`"
        )
    for row in all_results:
        if row["name"] == "xmlpull_parse_16mb_sheet":
            report.append(f"- **XmlPull allocations after open** = {row['alloc_ops']}")
    report += [
        "",
        "## Results",
        "",
        render_table(all_results).rstrip(),
        "",
        scaling.rstrip(),
        "",
        "The 50 and 100 MiB packages contain stored binary data plus deflated XML. "
        "Each save case runs in its own process per size and edit mode. "
        "End-to-end timing includes file read, ZIP open, optional A1 transaction, ZIP save, lease access and file close. "
        "The parent verifies the final archive contents and unchanged compressed frames outside timing. "
        "The ZIP and end-to-end rows share the same process peak RSS (Windows peak working set). "
        "Other peak values include earlier cases in the same executable.",
        "",
        "## Reproduce",
        "",
        "```powershell",
        f"python tools/bench_kernel.py run --build {args.build} --out-dir {args.out_dir} --reps {args.reps} --warmup {args.warmup}"
        + (f" --filter {args.filter}" if args.filter else "")
        + (f" --word-append-limit-ms {limit:g}" if limit is not None else ""),
        "```",
        "",
    ]
    (out_dir / "README.md").write_text("\n".join(report), encoding="utf8")
    print(f"Wrote {len(all_results)} benchmarks to {baseline_path}")
    return 0 if passed else 1


def cmd_compare(args: argparse.Namespace) -> int:
    base = json.loads(args.base.read_text(encoding="utf8"))
    curr = json.loads(args.curr.read_text(encoding="utf8"))
    bmap = {r["name"]: r for r in base["results"]}
    cmap = {r["name"]: r for r in curr["results"]}

    for name in bmap.keys() & cmap.keys():
        if bmap[name].get("input_sha256") != cmap[name].get("input_sha256"):
            raise ValueError(f"Different input packages for {name}")
    lines = [
        "| Benchmark | Base (us) | Curr (us) | Speedup | Delta (%) | Base MiB/s | Curr MiB/s | Status |",
        "| :--- | ---: | ---: | ---: | ---: | ---: | ---: | :--- |",
    ]
    regressions = 0
    for name in sorted(bmap.keys() & cmap.keys()):
        b, c = bmap[name], cmap[name]
        speedup = b["median_us"] / c["median_us"] if c["median_us"] > 0 else 0.0
        delta_pct = ((c["median_us"] - b["median_us"]) / b["median_us"]) * 100.0 if b["median_us"] > 0 else 0.0
        status = "OK"
        if delta_pct > args.threshold and max(b["cv_pct"], c["cv_pct"]) < 15.0:
            status = "REGRESSION"
            regressions += 1
        elif delta_pct < -args.threshold:
            status = "FASTER"
        lines.append(
            f"| `{name}` | {b['median_us']:,.2f} | {c['median_us']:,.2f} | {speedup:.2f}x | "
            f"{delta_pct:+.1f}% | {b['mb_per_sec']:,.2f} | {c['mb_per_sec']:,.2f} | {status} |"
        )
    rss = sorted(n for n in bmap.keys() & cmap.keys()
                 if n.startswith("save_e2e_") and "peak_rss_bytes" in bmap[n] and "peak_rss_bytes" in cmap[n])
    if rss:
        lines.extend(["", "| Scenario | Base peak RSS (MiB) | Curr peak RSS (MiB) | Delta (MiB) |",
                      "| :--- | ---: | ---: | ---: |"])
        for name in rss:
            old, new = (rows[name]["peak_rss_bytes"] / MIB for rows in (bmap, cmap))
            lines.append(f"| {name} | {old:.1f} | {new:.1f} | {new - old:+.1f} |")
    text = "\n".join(lines) + "\n"
    print(text)
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(text, encoding="utf8")
    return 1 if regressions else 0


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("run")
    r.add_argument("--build", type=Path, default=Path("cmake-build-release-dll"))
    r.add_argument("--out-dir", type=Path, required=True)
    r.add_argument("--reps", type=int, default=7)
    r.add_argument("--warmup", type=int, default=2)
    r.add_argument("--filter", default="")
    r.add_argument("--word-append-limit-ms", type=float,
                   help="Fail if the 10k-paragraph transaction median reaches this many milliseconds")
    r.add_argument("--label", default="Kernel")
    r.set_defaults(func=cmd_run)

    c = sub.add_parser("compare")
    c.add_argument("base", type=Path)
    c.add_argument("curr", type=Path)
    c.add_argument("--out", type=Path)
    c.add_argument("--threshold", type=float, default=10.0)
    c.set_defaults(func=cmd_compare)

    args = p.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
