#!/usr/bin/env python3
"""Verify a built Linux single-boundary native OpenXML-CPP Python wheel.

Checks:
1. Wheel filename matches expected PEP 427 tag (default: py3-none-manylinux).
2. Wheel bundles openxml/_native/libopenxml.so,
   openxml/_native/libopenxml_protocol_c.so, and
   openxml/_skills/openxml-office/SKILL.md with zero duplicate SONAMEs and
   zero legacy libopenxml_agent.so or .libs/ copies.
3. ELF metadata & symbol hygiene:
   - libopenxml.so: exact 126 C exports matching engine/c_api/generated/exports.def,
     no libstdc++.so.6 / libgcc_s.so.1, Max GLIBC <= baseline, zero leaked
     protocol symbols.
   - libopenxml_protocol_c.so: exact 5 C exports matching
     protocol/l3_codec/protocol_c.def, RUNPATH/RPATH contains $ORIGIN, no
     libstdc++.so.6 / libgcc_s.so.1, Max GLIBC <= baseline.
4. Installs the wheel into a clean temporary venv (cleared OPENXML_* /
   PYTHONPATH), verifies loaded library paths and ABI version, runs
   ``python -m openxml.check``, ``bindings/python/tests`` (all passing, zero
   skipped), and a pure-L2 smoke check
   with ``OPENXML_PROTOCOL_LIBRARY`` pointed to a nonexistent path.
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


def read_ssot_version() -> str:
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r"project\(OpenXML-CPP\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)", text)
    if not m:
        raise RuntimeError("Could not read project VERSION from CMakeLists.txt")
    return m.group(1)


def parse_version_tuple(text: str) -> tuple[int, ...]:
    return tuple(int(part) for part in re.findall(r"\d+", text))


def matches_expected_tag(wheel_name: str, expected_tag: str) -> bool:
    if not expected_tag or expected_tag in wheel_name:
        return True
    stem = wheel_name[:-4] if wheel_name.endswith(".whl") else wheel_name
    parts = stem.split("-")
    if len(parts) < 5:
        return False
    py_tags = parts[-3].split(".")
    abi_tags = parts[-2].split(".")
    plat_tags = parts[-1].split(".")
    for py in py_tags:
        for abi in abi_tags:
            for plat in plat_tags:
                if expected_tag in f"{py}-{abi}-{plat}":
                    return True
    return False


def load_def_exports(def_path: Path) -> set[str]:
    tokens = def_path.read_text(encoding="utf-8").split()
    return {t for t in tokens if t != "EXPORTS"}


def inspect_elf(
    so_path: Path,
    max_glibc: tuple[int, ...] | None,
    expected_exports: set[str],
    *,
    require_origin_rpath: bool = False,
    check_no_protocol_leak: bool = False,
    allow_dynamic_libstdcxx: bool = False,
) -> list[str]:
    errors: list[str] = []
    if shutil.which("readelf") is None:
        errors.append(f"readelf is required to inspect {so_path.name}")
        return errors

    dyn = subprocess.run(["readelf", "-d", str(so_path)], capture_output=True, text=True, check=False)
    needed = re.findall(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]", dyn.stdout)
    rpaths = re.findall(r"\((?:RPATH|RUNPATH)\)\s+Library (?:rpath|runpath):\s+\[([^\]]+)\]", dyn.stdout)
    print(f"  ELF {so_path.name} ({so_path.stat().st_size:,} bytes):")
    print(f"    DT_NEEDED     : {', '.join(needed) if needed else '(none)'}")
    print(f"    RPATH/RUNPATH : {', '.join(rpaths) if rpaths else '(none)'}")

    if require_origin_rpath and not any("$ORIGIN" in rp for rp in rpaths):
        errors.append(f"{so_path.name}: RPATH/RUNPATH does not contain $ORIGIN")

    if not allow_dynamic_libstdcxx:
        for forbidden in ("libstdc++.so.6", "libgcc_s.so.1"):
            if forbidden in needed:
                errors.append(f"{so_path.name}: dynamically depends on {forbidden}")

    vers = subprocess.run(["readelf", "--version-info", str(so_path)], capture_output=True, text=True, check=False)
    glibc_vers = sorted(set(re.findall(r"GLIBC_(\d+\.\d+(?:\.\d+)?)", vers.stdout)), key=parse_version_tuple)
    glibcxx_vers = sorted(set(re.findall(r"GLIBCXX_(\d+\.\d+(?:\.\d+)?)", vers.stdout)), key=parse_version_tuple)
    if glibc_vers:
        print(f"    Max GLIBC     : {glibc_vers[-1]}")
        if max_glibc is not None and parse_version_tuple(glibc_vers[-1]) > max_glibc:
            errors.append(
                f"{so_path.name}: requires GLIBC_{glibc_vers[-1]} > baseline "
                f"GLIBC_{'.'.join(str(x) for x in max_glibc)}"
            )
    if glibcxx_vers:
        print(f"    Max GLIBCXX   : {glibcxx_vers[-1]}")

    dynsyms = subprocess.run(
        ["readelf", "--dyn-syms", "-W", str(so_path)],
        capture_output=True,
        text=True,
        check=False,
    )
    exported: set[str] = set()
    for line in dynsyms.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 8 and parts[6] != "UND":
            exported.add(parts[7].split("@")[0])
    print(f"    Defined dynsym: {len(exported)}")

    nm_path = shutil.which("nm")
    if nm_path:
        nm_out = subprocess.check_output([nm_path, "-D", "--defined-only", str(so_path)], text=True)
        nm_syms = {line.split()[-1].removeprefix("_") for line in nm_out.splitlines() if line.strip()}
        if nm_syms != expected_exports:
            diff = sorted(nm_syms ^ expected_exports)[:30]
            errors.append(f"{so_path.name}: export mismatch ({len(nm_syms)} vs {len(expected_exports)}): {diff}")
        else:
            print(f"    Exact exports : {len(nm_syms)} / {len(expected_exports)} OK")
    else:
        missing = sorted(expected_exports - exported)
        if missing:
            errors.append(f"{so_path.name}: missing expected exports: {missing[:30]}")

    if check_no_protocol_leak:
        raw = so_path.read_bytes()
        if re.search(rb"parsejson|dumpjson|jsonvalue|msgpack", raw.lower()) or re.search(rb"(?<![a-z])cbor|Cbor|CBOR", raw):
            errors.append(f"{so_path.name}: protocol implementation leaked into core library")

    return errors


def check_wheel_archive(
    wheel_path: Path,
    expected_tag: str,
    max_glibc: tuple[int, ...] | None,
    allow_dynamic_libstdcxx: bool = False,
) -> list[str]:
    errors: list[str] = []
    name = wheel_path.name
    sha = hashlib.sha256(wheel_path.read_bytes()).hexdigest()
    print(f"==> Checking archive: {name} ({wheel_path.stat().st_size:,} bytes, SHA-256 {sha})")
    if expected_tag and not matches_expected_tag(name, expected_tag):
        errors.append(f"Wheel filename '{name}' does not match expected tag '{expected_tag}'")

    core_exports = load_def_exports(ROOT / "engine" / "c_api" / "generated" / "exports.def")
    proto_exports = load_def_exports(ROOT / "protocol" / "l3_codec" / "protocol_c.def")

    with tempfile.TemporaryDirectory(prefix="openxml-native-whl-elf-") as tmpdir:
        tmp = Path(tmpdir)
        with zipfile.ZipFile(wheel_path) as zf:
            entries = zf.namelist()
            bad_libs = [e for e in entries if ".libs/" in e]
            if bad_libs:
                errors.append(f"Unexpected .libs/ directory entries in wheel: {bad_libs}")
            native_sos = [e for e in entries if e.startswith("openxml/_native/") and ".so" in Path(e).name]
            names = [Path(e).name for e in native_sos]
            print(f"  Native libs under openxml/_native/: {sorted(native_sos)}")
            for req in ("libopenxml.so", "libopenxml_protocol_c.so"):
                if req not in names:
                    errors.append(f"Missing openxml/_native/{req}")
            dups = [
                n for n in names if n.startswith(("libopenxml.so.", "libopenxml_protocol_c.so.", "libopenxml_agent.so"))
            ]
            if dups:
                errors.append(f"Unexpected duplicate or legacy libraries under openxml/_native/: {dups}")

            bundled_skill = "openxml/_skills/openxml-office/SKILL.md"
            if bundled_skill not in entries:
                errors.append(f"Missing bundled skill file: {bundled_skill}")

            for rel in sorted(native_sos):
                extracted = Path(zf.extract(rel, tmp))
                if extracted.name == "libopenxml.so":
                    errors.extend(
                        inspect_elf(
                            extracted,
                            max_glibc,
                            core_exports,
                            check_no_protocol_leak=True,
                            allow_dynamic_libstdcxx=allow_dynamic_libstdcxx,
                        )
                    )
                elif extracted.name == "libopenxml_protocol_c.so":
                    errors.extend(
                        inspect_elf(
                            extracted,
                            max_glibc,
                            proto_exports,
                            require_origin_rpath=True,
                            allow_dynamic_libstdcxx=allow_dynamic_libstdcxx,
                        )
                    )
    return errors


def run_venv_checks(wheel_path: Path, skip_pytest: bool) -> int:
    print("==> Installing native wheel into clean temporary venv...")
    with tempfile.TemporaryDirectory(prefix="openxml-native-whl-venv-") as tmpdir:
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

        expected_version = read_ssot_version()
        info_code = (
            "from pathlib import Path; import sys, openxml; "
            "pkg = Path(openxml.__file__).resolve(); "
            "lib = Path(openxml.library_path()).resolve(); "
            "assert 'site-packages' in str(pkg) or 'dist-packages' in str(pkg), pkg; "
            f"assert openxml.__version__ == '{expected_version}', openxml.__version__; "
            "assert lib.parent == pkg.parent / '_native' and lib.name == 'libopenxml.so', lib; "
            "assert openxml.abi_version() == 0x00040000, hex(openxml.abi_version()); "
            "assert openxml.protocol.is_available(), 'protocol lib not found'; "
            "gil = getattr(sys, '_is_gil_enabled', lambda: True)(); "
            "print(f'Python: {sys.version.splitlines()[0]} | GIL enabled: {gil}'); "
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
            res_skill = subprocess.run(cmd, env=env, cwd=tmpdir, check=False)
            if res_skill.returncode != 0:
                print(f"Error: skill command failed: {cmd}", file=sys.stderr)
                return res_skill.returncode

        if not skip_pytest:
            bindings_tests = ROOT / "bindings" / "python" / "tests"
            legacy_tests = ROOT / "python" / "tests"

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
            l2_env["OPENXML_PROTOCOL_LIBRARY"] = str(Path(tmpdir) / "nonexistent_protocol_c.so")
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
    parser = argparse.ArgumentParser(description="Verify a single-boundary native Linux OpenXML-CPP Python wheel.")
    parser.add_argument("wheel", type=Path, help="Path to the .whl file to verify")
    parser.add_argument(
        "--expected-tag",
        default="py3-none-manylinux",
        help="Substring or PEP 427 tag expected in wheel filename (default: py3-none-manylinux; pass '' to skip)",
    )
    parser.add_argument(
        "--max-glibc",
        default="2.28",
        help="Maximum allowed GLIBC symbol version (default: 2.28; pass '' to disable)",
    )
    parser.add_argument("--allow-dynamic-libstdcxx", action="store_true")
    parser.add_argument("--skip-pytest", action="store_true")
    parser.add_argument("--skip-venv", action="store_true")
    args = parser.parse_args()

    wheel_path = args.wheel.resolve()
    if not wheel_path.is_file():
        print(f"Error: wheel not found: {wheel_path}", file=sys.stderr)
        return 2

    max_glibc = parse_version_tuple(args.max_glibc) if args.max_glibc else None
    errors = check_wheel_archive(
        wheel_path,
        args.expected_tag,
        max_glibc,
        allow_dynamic_libstdcxx=args.allow_dynamic_libstdcxx,
    )
    if errors:
        print("==> Archive / ELF verification FAILED:", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    if not args.skip_venv:
        rc = run_venv_checks(wheel_path, args.skip_pytest)
        if rc != 0:
            return rc

    print("==> Native wheel verification PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
