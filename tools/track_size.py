"""Measure binary size, deterministic gzip size, SHA-256, and C export count."""
import argparse
import gzip
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys


def wasm_functions(lib: Path) -> set[str]:
    script = """
        const module = new WebAssembly.Module(require('node:fs').readFileSync(process.argv[1]));
        console.log(JSON.stringify(WebAssembly.Module.exports(module)
            .filter(e => e.kind === 'function').map(e => e.name)));
    """
    return set(json.loads(subprocess.check_output(["node", "-e", script, str(lib)])))


def count_exports(lib: Path) -> int | None:
    suffix = lib.suffix.lower()
    if suffix == ".wasm":
        return sum(name.startswith("openxml_") for name in wasm_functions(lib))
    if suffix == ".dll":
        dumpbin = shutil.which("dumpbin")
        if not dumpbin:
            return None
        out = subprocess.check_output([dumpbin, "/nologo", "/exports", str(lib)]).decode(errors="replace")
        return len(set(re.findall(r"^\s+\d+\s+[A-F0-9]+\s+[A-F0-9]+\s+(\S+)", out, re.M | re.I)))
    if suffix in (".so", ".dylib"):
        nm = shutil.which("nm")
        if not nm:
            return None
        flags = ["-gU"] if sys.platform == "darwin" else ["-D", "--defined-only"]
        out = subprocess.check_output([nm, *flags, str(lib)], text=True)
        return len({line.split()[-1].removeprefix("_") for line in out.splitlines() if line.strip()})
    return None


HEADER = ("| Target | Artifact | Bytes | Gzip Bytes | C exports | SHA-256 |\n"
          "| :--- | :--- | ---: | ---: | ---: | :--- |\n")


def size_row(record):
    count = record["exports"] if record["exports"] is not None else "n/a"
    return (f"| `{record['target']}` | `{record['artifact']}` | {record['bytes']:,} "
            f"| {record['gzip_bytes']:,} | {count} | `{record['sha256'][:12]}` |\n")


def dashboard(paths, output):
    records = {}
    for path in paths:
        if path.name.startswith("symbol-graph-"):
            continue
        record = json.loads(path.read_text(encoding="utf8"))
        target = record["target"]
        if target in records:
            sys.exit(f"duplicate size record: {target}")
        records[target] = record
    required = {"linux-x64-native", "linux-arm64-cross", "linux-loongarch64-cross",
                "wasm32-emscripten", "wasm32-emscripten-word-only"}
    missing = required - records.keys()
    rows = "".join(size_row(records[t]) for t in sorted(records))
    content = "### Single-boundary binary sizes\n\n" + HEADER + rows
    if missing:
        content += "\nMissing measurements for " + ", ".join(sorted(missing)) + "\n"
    output.write_text(content, encoding="utf8")
    print(content)
    return int(bool(missing))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--library", type=Path)
    source.add_argument("--dashboard", type=Path, nargs="+", metavar="RECORD")
    parser.add_argument("--target")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--max-bytes", type=int)
    parser.add_argument("--max-gzip-bytes", type=int)
    args = parser.parse_args()

    if args.dashboard:
        return dashboard(args.dashboard, args.output)
    if not args.target:
        parser.error("--library requires --target")
    data = args.library.read_bytes()
    gz_bytes = len(gzip.compress(data, compresslevel=9, mtime=0))
    exports = count_exports(args.library)
    record = {
        "target": args.target,
        "artifact": args.library.name,
        "bytes": len(data),
        "gzip_bytes": gz_bytes,
        "sha256": sha256(data).hexdigest(),
        "exports": exports,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(record, indent=2) + "\n", encoding="utf8")

    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        if not args.summary.exists():
            args.summary.write_text(HEADER, encoding="utf8")
        with args.summary.open("a", encoding="utf8") as f:
            f.write(size_row(record))

    print(json.dumps(record, sort_keys=True))
    if args.max_bytes is not None and len(data) > args.max_bytes:
        sys.exit(f"{args.target}: raw size {len(data)} exceeds budget {args.max_bytes}")
    if args.max_gzip_bytes is not None and gz_bytes > args.max_gzip_bytes:
        sys.exit(f"{args.target}: gzip size {gz_bytes} exceeds budget {args.max_gzip_bytes}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
