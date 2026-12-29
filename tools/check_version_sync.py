#!/usr/bin/env python3
"""Check (and optionally sync) static project version references against CMakeLists.txt.

Single source of truth:
    project(OpenXML-CPP VERSION X.Y.Z) in CMakeLists.txt
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
CMAKE_PATH = REPO_ROOT / "CMakeLists.txt"

PROJECT_VERSION_RE = re.compile(r"project\(OpenXML-CPP\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)")

TARGETS: list[tuple[Path, str, str]] = [
    (
        REPO_ROOT / "CMakeLists.txt",
        r"(^#\s*版本:\s*)([0-9]+\.[0-9]+\.[0-9]+)",
        "CMakeLists.txt header comment",
    ),
    (
        REPO_ROOT / "vcpkg.json",
        r'("version"\s*:\s*")([0-9]+\.[0-9]+\.[0-9]+)(")',
        "vcpkg.json version",
    ),
    (
        REPO_ROOT / "include/openxml/metadata/SchemaVersionInfo.hpp",
        r'(std::string_view\s+SdkVersion\{")([0-9]+\.[0-9]+\.[0-9]+)("\};)',
        "SchemaVersionInfo.hpp SdkVersion",
    ),
    (
        REPO_ROOT / "bindings/python/pyproject.toml",
        r'(^version\s*=\s*")([0-9]+\.[0-9]+\.[0-9]+)(")',
        "bindings/python/pyproject.toml version",
    ),
    (
        REPO_ROOT / "bindings/python/openxml/__init__.py",
        r'(^__version__\s*=\s*")([0-9]+\.[0-9]+\.[0-9]+)(")',
        "bindings/python/openxml/__init__.py __version__",
    ),
    (
        REPO_ROOT / "bindings/python/openxml/_skills/openxml-office/SKILL.md",
        r'(^metadata:\r?\n\s+version:\s*")([0-9]+\.[0-9]+\.[0-9]+)(")',
        "bindings/python bundled skill SKILL.md metadata.version",
    ),
    (
        REPO_ROOT / "bindings/rust/Cargo.toml",
        r'(^version\s*=\s*")([0-9]+\.[0-9]+\.[0-9]+[^"]*)(")',
        "bindings/rust/Cargo.toml workspace version",
    ),
    (
        REPO_ROOT / "bindings/rust/openxml/Cargo.toml",
        r'(openxml-sys\s*=\s*\{\s*version\s*=\s*")([0-9]+\.[0-9]+\.[0-9]+[^"]*)(")',
        "bindings/rust/openxml/Cargo.toml openxml-sys version",
    ),
    (
        REPO_ROOT / "bindings/ts_wasm/package.json",
        r'(^  "version"\s*:\s*")([0-9]+\.[0-9]+\.[0-9]+[^"]*)(")',
        "bindings/ts_wasm/package.json version",
    ),
]


def read_ssot_version(cmake_path: Path = CMAKE_PATH) -> str:
    text = cmake_path.read_text(encoding="utf-8")
    match = PROJECT_VERSION_RE.search(text)
    if not match:
        raise ValueError(f"Could not find project(OpenXML-CPP VERSION X.Y.Z) in {cmake_path}")
    return match.group(1)


def check_or_sync(write: bool) -> int:
    expected = read_ssot_version()
    mismatches: list[str] = []

    for path, pattern, label in TARGETS:
        if not path.is_file():
            mismatches.append(f"{label}: missing file {path.relative_to(REPO_ROOT)}")
            continue
        text = path.read_text(encoding="utf-8")
        regex = re.compile(pattern, re.MULTILINE)
        match = regex.search(text)
        if not match:
            mismatches.append(f"{label}: pattern not found in {path.relative_to(REPO_ROOT)}")
            continue
        current = match.group(2)
        if current == expected:
            continue
        if write:
            if len(match.groups()) == 3:
                replacement = lambda m: f"{m.group(1)}{expected}{m.group(3)}"
            else:
                replacement = lambda m: f"{m.group(1)}{expected}"
            updated = regex.sub(replacement, text, count=1)
            path.write_text(updated, encoding="utf-8")
            print(f"Updated {label}: {current} -> {expected}")
            if path.name == "SKILL.md":
                print(
                    "Note: also review and update the bundled skill's API guidance, "
                    "references/, and scripts/check_capabilities.py gates for this release."
                )
        else:
            mismatches.append(f"{label}: found {current}, expected {expected}")

    if mismatches:
        print(f"Version drift detected (SSOT CMakeLists.txt = {expected}):", file=sys.stderr)
        for item in mismatches:
            print(f"  - {item}", file=sys.stderr)
            if "SKILL.md" in item:
                print(
                    "    Note: review and update the bundled skill's API guidance, "
                    "references/, and scripts/check_capabilities.py gates for this release.",
                    file=sys.stderr,
                )
        return 1

    print(f"All static version references match SSOT ({expected}).")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify or sync OpenXML-CPP version references.")
    parser.add_argument("--write", action="store_true", help="Update drifted static files to match CMakeLists.txt")
    args = parser.parse_args()
    return check_or_sync(write=args.write)


if __name__ == "__main__":
    raise SystemExit(main())
