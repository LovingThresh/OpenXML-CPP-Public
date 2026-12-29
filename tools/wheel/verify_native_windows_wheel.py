#!/usr/bin/env python3
"""Verify a built Windows single-boundary native OpenXML-CPP Python wheel.

Checks:
1. Wheel filename matches expected PEP 427 tag (default: py3-none-win_amd64).
2. Wheel bundles openxml/_native/openxml.dll,
   openxml/_native/openxml_protocol_c.dll, and
   openxml/_skills/openxml-office/SKILL.md with zero legacy/third-party DLLs.
3. PE metadata & symbol hygiene (when dumpbin is available on PATH):
   - openxml.dll: only Windows system DLL imports (no VCRUNTIME/MSVCP/third-party
     DLLs), exact 126 C exports matching engine/c_api/generated/exports.def,
     zero leaked protocol symbols.
   - openxml_protocol_c.dll: only openxml.dll + Windows system DLL imports,
     exact 5 C exports matching protocol/l3_codec/protocol_c.def.
4. Installs the wheel into a clean temporary venv (cleared OPENXML_* /
   PYTHONPATH), verifies loaded library paths, version matching CMakeLists.txt,
   and ABI 0x00040000, runs ``python -m openxml.check``, bundled skill scripts
   (``check_capabilities.py``, ``describe_op.py --tree``, 3 recipes),
   ``bindings/python/tests`` (all passing, zero skipped), and a pure-L2 smoke check with
   ``OPENXML_PROTOCOL_LIBRARY`` pointed to a nonexistent path.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import venv
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

ALLOWED_SYSTEM_DLLS = frozenset(
    {
        "kernel32.dll",
        "advapi32.dll",
        "bcrypt.dll",
        "user32.dll",
        "gdi32.dll",
        "shell32.dll",
        "ole32.dll",
        "ws2_32.dll",
        "crypt32.dll",
        "ntdll.dll",
    }
)


def read_ssot_version() -> str:
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"project\(OpenXML-CPP\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)", text)
    if not m:
        raise RuntimeError("Could not read project VERSION from CMakeLists.txt")
    return m.group(1)


def load_def_exports(def_path: Path) -> set[str]:
    tokens = def_path.read_text(encoding="utf-8").split()
    return {t for t in tokens if t != "EXPORTS"}


def find_dumpbin() -> str | None:
    found = shutil.which("dumpbin")
    if found:
        return found
    for root in (
        Path(r"C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Tools\MSVC"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Tools\MSVC"),
    ):
        if root.is_dir():
            candidates = sorted(root.glob("*/bin/Hostx64/x64/dumpbin.exe"), reverse=True)
            if candidates:
                return str(candidates[0])
    return None


def inspect_pe(
    dll_path: Path,
    dumpbin: str | None,
    expected_exports: set[str],
    *,
    allow_core_dll: bool = False,
    check_no_protocol_leak: bool = False,
) -> list[str]:
    errors: list[str] = []
    print(f"  PE {dll_path.name} ({dll_path.stat().st_size:,} bytes):")
    if dumpbin is None:
        print("    (dumpbin not found; skipping PE import/export table checks)")
    else:
        dep_out = subprocess.check_output([dumpbin, "/nologo", "/dependents", str(dll_path)], text=True, errors="ignore")
        deps: list[str] = []
        in_deps = False
        for line in dep_out.splitlines():
            s = line.strip()
            if s.lower().startswith("image has the following dependencies"):
                in_deps = True
                continue
            if in_deps:
                if s.lower().startswith("summary"):
                    break
                if s.lower().endswith(".dll"):
                    deps.append(s)
        print(f"    Imports       : {', '.join(deps) if deps else '(none)'}")
        allowed = set(ALLOWED_SYSTEM_DLLS)
        if allow_core_dll:
            allowed.add("openxml.dll")
        for dep in deps:
            dl = dep.lower()
            if dl not in allowed and not dl.startswith("api-ms-win-"):
                errors.append(f"{dll_path.name}: unexpected DLL dependency '{dep}'")

        exp_out = subprocess.check_output([dumpbin, "/nologo", "/exports", str(dll_path)], text=True, errors="ignore")
        exports: set[str] = set()
        for line in exp_out.splitlines():
            m = re.match(r"^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)", line)
            if m:
                exports.add(m.group(1))
        if exports != expected_exports:
            diff = sorted(exports ^ expected_exports)[:30]
            errors.append(f"{dll_path.name}: export mismatch ({len(exports)} vs {len(expected_exports)}): {diff}")
        else:
            print(f"    Exact exports : {len(exports)} / {len(expected_exports)} OK")

    if check_no_protocol_leak:
        raw = dll_path.read_bytes()
        if re.search(rb"parsejson|dumpjson|jsonvalue|msgpack", raw.lower()) or re.search(rb"(?<![a-z])cbor|Cbor|CBOR", raw):
            errors.append(f"{dll_path.name}: protocol implementation leaked into core library")
    return errors


def check_wheel_archive(wheel_path: Path, expected_tag: str) -> list[str]:
    errors: list[str] = []
    name = wheel_path.name
    sha = hashlib.sha256(wheel_path.read_bytes()).hexdigest()
    print(f"==> Checking archive: {name} ({wheel_path.stat().st_size:,} bytes, SHA-256 {sha})")
    if expected_tag and expected_tag not in name:
        errors.append(f"Wheel filename '{name}' does not match expected tag '{expected_tag}'")

    core_exports = load_def_exports(ROOT / "engine" / "c_api" / "generated" / "exports.def")
    proto_exports = load_def_exports(ROOT / "protocol" / "l3_codec" / "protocol_c.def")
    dumpbin = find_dumpbin()

    with tempfile.TemporaryDirectory(prefix="openxml-native-win-pe-") as tmpdir:
        tmp = Path(tmpdir)
        with zipfile.ZipFile(wheel_path) as zf:
            entries = zf.namelist()
            native_dlls = [e for e in entries if e.startswith("openxml/_native/") and e.lower().endswith(".dll")]
            names = [Path(e).name.lower() for e in native_dlls]
            print(f"  Native libs under openxml/_native/: {sorted(native_dlls)}")
            for req in ("openxml.dll", "openxml_protocol_c.dll"):
                if req not in names:
                    errors.append(f"Missing openxml/_native/{req}")
            extras = sorted(set(names) - {"openxml.dll", "openxml_protocol_c.dll"})
            if extras:
                errors.append(f"Unexpected extra DLLs under openxml/_native/: {extras}")

            bundled_skill = "openxml/_skills/openxml-office/SKILL.md"
            if bundled_skill not in entries:
                errors.append(f"Missing bundled skill file: {bundled_skill}")

            for rel in sorted(native_dlls):
                extracted = Path(zf.extract(rel, tmp))
                low = extracted.name.lower()
                if low == "openxml.dll":
                    errors.extend(
                        inspect_pe(extracted, dumpbin, core_exports, check_no_protocol_leak=True)
                    )
                elif low == "openxml_protocol_c.dll":
                    errors.extend(
                        inspect_pe(extracted, dumpbin, proto_exports, allow_core_dll=True)
                    )
    return errors


def run_venv_checks(wheel_path: Path, expected_version: str, skip_pytest: bool) -> int:
    print("==> Installing native Windows wheel into clean temporary venv...")
    with tempfile.TemporaryDirectory(prefix="openxml-native-win-venv-") as tmpdir:
        vdir = Path(tmpdir) / "venv"
        venv.EnvBuilder(with_pip=True).create(vdir)
        py = vdir / ("Scripts/python.exe" if os.name == "nt" else "bin/python")

        pkgs = [str(wheel_path)]
        if not skip_pytest:
            pkgs.append("pytest>=8")
        subprocess.run([str(py), "-m", "pip", "install", "--quiet", "--upgrade", "pip"], check=True)
        subprocess.run([str(py), "-m", "pip", "install", "--quiet", *pkgs], check=True)

        env = dict(os.environ)
        for key in ("OPENXML_LIBRARY", "OPENXML_PROTOCOL_LIBRARY", "OPENXML_AGENT_LIBRARY", "OPENXML_DLL_DIR", "PYTHONPATH"):
            env.pop(key, None)

        info_code = (
            "from pathlib import Path; import sys, openxml; "
            "pkg = Path(openxml.__file__).resolve(); "
            "lib = Path(openxml.library_path()).resolve(); "
            "assert 'site-packages' in str(pkg) or 'dist-packages' in str(pkg), pkg; "
            f"assert openxml.__version__ == '{expected_version}', openxml.__version__; "
            "assert lib.parent == pkg.parent / '_native' and lib.name.lower() == 'openxml.dll', lib; "
            "assert openxml.abi_version() == 0x00040000, hex(openxml.abi_version()); "
            "assert openxml.protocol.is_available(), 'protocol lib not found'; "
            "print(f'Python: {sys.version.splitlines()[0]}'); "
            "print(f'openxml {openxml.__version__}: {pkg}'); "
            "print(f'library: {lib}'); "
            "print(f'abi: {hex(openxml.abi_version())} | protocol_available: {openxml.protocol.is_available()}')"
        )
        subprocess.run([str(py), "-c", info_code], env=env, cwd=tmpdir, check=True)

        print("==> Running python -m openxml.check...")
        subprocess.run([str(py), "-m", "openxml.check"], env=env, cwd=tmpdir, check=True)

        print("==> Running bundled skill scripts and recipes from installed wheel...")
        skill_dir_out = subprocess.check_output(
            [str(py), "-c", "from openxml import skill; print(skill.bundled_skill_path())"],
            env=env,
            cwd=tmpdir,
            text=True,
        ).strip()
        skill_dir = Path(skill_dir_out)
        for cmd in (
            [str(py), str(skill_dir / "scripts" / "check_capabilities.py")],
            [str(py), str(skill_dir / "scripts" / "describe_op.py"), "--tree"],
            [str(py), str(skill_dir / "references" / "examples" / "word_recipe.py")],
            [str(py), str(skill_dir / "references" / "examples" / "excel_recipe.py")],
            [str(py), str(skill_dir / "references" / "examples" / "deck_recipe.py")],
        ):
            res = subprocess.run(cmd, env=env, cwd=tmpdir, check=False)
            if res.returncode != 0:
                print(f"Error: skill command failed: {cmd}", file=sys.stderr)
                return res.returncode

        if not skip_pytest:
            bindings_tests = ROOT / "bindings" / "python" / "tests"

            print(f"==> Running pytest on {bindings_tests} (all passing, zero skipped)...")
            res = subprocess.run(
                [str(py), "-m", "pytest", str(bindings_tests), "-v", "--noconftest", "-p", "no:cacheprovider", "-rs"],
                env=env,
                cwd=tmpdir,
                check=False,
                capture_output=True,
                text=True,
            )
            print(res.stdout)
            if res.stderr:
                print(res.stderr, file=sys.stderr)
            if res.returncode != 0:
                return res.returncode
            if re.search(r"\b\d+\s+skipped\b", res.stdout):
                print("Error: bindings/python/tests had skipped tests!", file=sys.stderr)
                return 1

            print("==> Running pure-L2 smoke check (OPENXML_PROTOCOL_LIBRARY=/nonexistent)...")
            l2_env = dict(env)
            l2_env["OPENXML_PROTOCOL_LIBRARY"] = str(Path(tmpdir) / "nonexistent_protocol_c.dll")
            res3 = subprocess.run(
                [
                    str(py),
                    "-m",
                    "pytest",
                    str(bindings_tests / "test_l2_catalog_all_201.py"),
                    "-v",
                    "--noconftest",
                    "-p",
                    "no:cacheprovider",
                ],
                env=l2_env,
                cwd=tmpdir,
                check=False,
            )
            if res3.returncode != 0:
                return res3.returncode
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify a single-boundary native Windows OpenXML-CPP Python wheel.")
    parser.add_argument("wheel", type=Path, help="Path to the .whl file to verify")
    parser.add_argument("--expected-tag", default="py3-none-win_amd64")
    parser.add_argument("--skip-pytest", action="store_true")
    parser.add_argument("--skip-venv", action="store_true")
    args = parser.parse_args()

    wheel_path = args.wheel.resolve()
    if not wheel_path.is_file():
        print(f"Error: wheel not found: {wheel_path}", file=sys.stderr)
        return 2

    errors = check_wheel_archive(wheel_path, args.expected_tag)
    if errors:
        print("==> Archive / PE verification FAILED:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    if not args.skip_venv:
        rc = run_venv_checks(wheel_path, read_ssot_version(), args.skip_pytest)
        if rc != 0:
            return rc

    print("==> Native Windows wheel verification PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
