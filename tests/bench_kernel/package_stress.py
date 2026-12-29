"""Public C ABI file-save and savepoint benchmarks with independent ZIP verification."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from bench_kernel import EXE, MIB, PKGREL_NS, REL_NS, SHEET_NS, TYPES_NS, verify_complex_package

PART = "xl/worksheets/sheet991.xml"


def workbook(path: Path, media_bytes: int) -> bytes:
    sheets = []
    rels = []
    types = ['<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>',
             '<Default Extension="bin" ContentType="application/octet-stream"/>',
             '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>']
    rng = random.Random(87)
    with zipfile.ZipFile(path, "w") as z:
        def xml(name: str, text: str) -> None:
            z.writestr(zipfile.ZipInfo(name), text, compress_type=zipfile.ZIP_DEFLATED)

        for i in range(1, 992):
            name = f"worksheets/sheet{i}.xml"
            sheets.append(f'<sheet name="S{i}" sheetId="{i}" r:id="rId{i}"/>')
            rels.append(f'<Relationship Id="rId{i}" Type="{REL_NS}/worksheet" Target="{name}"/>')
            types.append(f'<Override PartName="/xl/{name}" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>')
            sheet = (f'<worksheet xmlns="{SHEET_NS}"><sheetData><row r="1"><c r="A1"><v>{i}</v></c>'
                     '</row></sheetData></worksheet>')
            xml("xl/" + name, sheet)
        xml("[Content_Types].xml", f'<Types xmlns="{TYPES_NS}">{"".join(types)}</Types>')
        xml("_rels/.rels", f'<Relationships xmlns="{PKGREL_NS}"><Relationship Id="rId1" '
                           f'Type="{REL_NS}/officeDocument" Target="xl/workbook.xml"/></Relationships>')
        xml("xl/workbook.xml", f'<workbook xmlns="{SHEET_NS}" xmlns:r="{REL_NS}"><sheets>{"".join(sheets)}</sheets></workbook>')
        xml("xl/_rels/workbook.xml.rels", f'<Relationships xmlns="{PKGREL_NS}">{"".join(rels)}</Relationships>')
        for i in range(5):
            z.writestr(zipfile.ZipInfo(f"xl/media/data{i}.bin"), rng.randbytes(media_bytes))
        if len(z.infolist()) != 1000:
            raise ValueError("Unexpected part count")
    return sheet.replace("<v>991</v>", "<v>992</v>").encode()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--reps", type=int, default=7)
    parser.add_argument("--warmup", type=int, default=2)
    args = parser.parse_args()
    if args.reps < 1 or args.warmup < 0:
        parser.error("Expected reps >= 1 and warmup >= 0")
    build = args.build.resolve()
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([str(build / "engine"), str(build / "vcpkg_installed/x64-windows/bin"), env["PATH"]])
    flags = ["--reps", str(args.reps), "--warmup", str(args.warmup), "--json", "results.json"]
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        report = work / "results.json"
        subprocess.run([build / "engine" / ("bench_opc" + EXE), "--filter", "parts_", *flags],
                       check=True, cwd=work, env=env)
        results = json.loads(report.read_text())
        for label in ("nested_rewind", "nested_commit", "sheets_1000"):
            src = work / "input.xlsx"
            edit = workbook(src, 10 * MIB if label == "sheets_1000" else 128)
            (work / "edit.xml").write_bytes(edit)
            subprocess.run([build / "engine" / ("bench_save" + EXE), src.name, "out", "edit.xml", label, *flags],
                           check=True, cwd=work, env=env)
            rows = json.loads(report.read_text())
            if label == "sheets_1000":
                meta = verify_complex_package(src, work / f"out.{args.reps-1}", PART, edit)
                for row in rows:
                    row.update(**meta, output_verified=True)
            with src.open("rb") as f:
                digest = hashlib.file_digest(f, "sha256").hexdigest()
            for row in rows:
                row["input_sha256"] = digest
            results.extend(rows)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
