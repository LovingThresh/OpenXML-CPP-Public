"""Report source files that exceed the project's 2,000-line target."""

import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIMIT = 2000
SUFFIXES = {
    ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inc", ".ipp",
    ".cs", ".py", ".cmake", ".sh", ".bat", ".ps1", ".js", ".ts", ".rs",
}


def source_files():
    names = subprocess.check_output(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=ROOT,
    )
    for raw in names.split(b"\0"):
        if not raw:
            continue
        path = Path(os.fsdecode(raw))
        if path.suffix.lower() not in SUFFIXES and path.name != "CMakeLists.txt":
            continue
        source = ROOT / path
        if source.is_file() and not source.is_symlink():
            yield source


def main() -> int:
    sizes = []
    for path in source_files():
        with path.open("rb") as stream:
            sizes.append((sum(1 for _ in stream), path.relative_to(ROOT)))
    oversized = [(count, path) for count, path in sizes if count > LIMIT]
    for count, path in sorted(oversized, reverse=True):
        print(f"{path}: {count} lines (limit {LIMIT})")
    print(f"Checked {len(sizes)} source files, {len(oversized)} over {LIMIT} lines.")
    return int(bool(oversized))


if __name__ == "__main__":
    raise SystemExit(main())
