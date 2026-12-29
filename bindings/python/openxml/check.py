"""Installation self-check: ``python -m openxml.check`` (or ``openxml-check``).

Reports which native library was loaded and runs one round trip per format in
a temporary directory, so a broken install fails loudly instead of at first use.
"""

from __future__ import annotations

import json
import sys
import tempfile
import traceback
from pathlib import Path
from typing import Sequence


def _round_trip(directory: Path) -> list[tuple[str, bool, str]]:
    import openxml

    results: list[tuple[str, bool, str]] = []

    def run(name: str, fn) -> None:  # type: ignore[no-untyped-def]
        try:
            detail = fn()
            results.append((name, True, detail))
        except Exception as exc:  # noqa: BLE001 - every failure is reported, not raised
            results.append((name, False, f"{type(exc).__name__}: {exc}"))

    def docx() -> str:
        path = directory / "check.docx"
        with openxml.Document.create(path) as doc:
            doc.add_heading("openxml self-check", 1)
            doc.add_paragraph("Résumé — 中文 — ✓")
            result = doc.save_and_validate()
            if not result.ok:
                raise RuntimeError(f"validation failed: {result.errors[:3]}")
        with openxml.Document.open(path) as doc:
            texts = [unit.text for unit in doc.snapshot()]
        if "Résumé — 中文 — ✓" not in texts:
            raise RuntimeError(f"round trip lost text: {texts}")
        return f"{len(texts)} units, valid"

    def xlsx() -> str:
        path = directory / "check.xlsx"
        with openxml.Workbook.create(path) as wb:
            wb.set_cells({"A1": "pi", "B1": 3.14159265})
            wb.save()
        with openxml.Workbook.open(path) as wb:
            value = wb.get_cells().get("B1")
        if value != "3.14159265":
            raise RuntimeError(f"numeric round trip changed the value: {value!r}")
        return "numeric round trip exact"

    def pptx() -> str:
        path = directory / "check.pptx"
        with openxml.Deck.create(path) as deck:
            bounds = openxml.Bounds(
                openxml.Inches(1), openxml.Inches(1), openxml.Inches(6), openxml.Inches(1.5)
            )
            deck.slide(0).add_text_box("openxml self-check", bounds=bounds)
            deck.save()
        with openxml.Deck.open(path) as deck:
            text = deck.snapshot()[0].text
        if "openxml self-check" not in text:
            raise RuntimeError(f"round trip lost text: {text!r}")
        return "1 slide"

    run("docx", docx)
    run("xlsx", xlsx)
    run("pptx", pptx)
    return results


def _skill_tip() -> str | None:
    try:
        from openxml import skill

        name = skill.DEFAULT_SKILL_NAME
        infos = [
            skill.inspect_installation(skill.resolve_skills_root(scope=scope) / name, name=name)
            for scope in ("user", "project")
        ]
        if any(info["state"] == "up_to_date" for info in infos):
            return None
        for info in infos:
            if info["state"] == "outdated":
                return (
                    f"tip: AI agent skill '{name}' (v{info['installed_version']}) is behind "
                    f"openxml {info['bundled_version']}; run `openxml skill install` to update "
                    "so agents have the latest API guidance. In scripts or agent environments without "
                    "a terminal, pass a destination and confirmation: "
                    "`openxml skill install --scope user --yes` (or `--target <dir> --yes`)."
                )
        if any(info["state"] in ("modified", "unmanaged") for info in infos):
            return None
        return (
            "tip: install the bundled AI agent skill (`openxml skill install`) "
            "so coding agents know openxml's safe-editing APIs and recipes. In scripts or agent "
            "environments without a terminal, use `openxml skill install --scope user --yes` "
            "(or `--target <dir> --yes`)."
        )
    except Exception:  # noqa: BLE001 - a tip must never fail the self-check
        return None


def _sanitize_error_text(text: str) -> str:
    """Redact local filesystem paths from machine-readable JSON diagnostics."""
    import re

    redacted = re.sub(r"(?:[A-Za-z]:\\|\\\\[^\\\s]+\\)[^\s\"',;)]*", "<local-path>", text)
    redacted = re.sub(r"(?<![A-Za-z0-9:/])/(?:Users|home|tmp|var|opt|root|mnt|srv)/[^\s\"',;)]*", "<local-path>", redacted)
    redacted = re.sub(r"(?<![A-Za-z0-9:/])/(?:[A-Za-z0-9._-]+/){2,}[A-Za-z0-9._-]+", "<local-path>", redacted)
    return redacted


def main(argv: Sequence[str] | None = None, *, prog: str = "openxml check") -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    as_json = False
    for arg in args:
        if arg in ("-h", "--help"):
            print(f"usage: {prog} [--json]")
            print("Run an installation and round-trip self-check for openxml.")
            return 0
        if arg == "--json":
            as_json = True
        else:
            print(f"{prog}: unknown option {arg!r}", file=sys.stderr)
            return 2
    try:
        import openxml
    except Exception as exc:  # noqa: BLE001
        if as_json:
            print(json.dumps({"ok": False, "error": f"{type(exc).__name__}: {_sanitize_error_text(str(exc))}"}))
        else:
            print("openxml: import failed")
            traceback.print_exc()
        return 1

    try:
        pkg_version = openxml.__version__
        eng_version = openxml.engine_version()
        abi = openxml.abi_version()
        tag = openxml.cpp_abi_tag()
        lib_path = openxml.library_path()
        ops_count = len(openxml.list_kinds())
    except Exception as exc:  # noqa: BLE001
        if as_json:
            print(json.dumps({"ok": False, "error": f"{type(exc).__name__}: {_sanitize_error_text(str(exc))}"}))
        else:
            print("openxml: the native engine could not be loaded")
            traceback.print_exc()
        return 1

    with tempfile.TemporaryDirectory(prefix="openxml-check-") as tmp:
        results = _round_trip(Path(tmp))

    failed = sum(0 if ok else 1 for _, ok, _ in results)
    if as_json:
        payload = {
            "ok": failed == 0,
            "package_version": pkg_version,
            "engine_version": eng_version,
            "abi_version": abi,
            "cpp_abi_tag": tag,
            "ops_count": ops_count,
            "checks": [
                {"format": name, "ok": ok, "detail": detail}
                for name, ok, detail in results
            ],
        }
        print(json.dumps(payload, indent=2, sort_keys=True))
        return 0 if failed == 0 else 1

    print(f"openxml {pkg_version}")
    print(f"  engine      {eng_version}  (C ABI {abi})")
    print(f"  toolchain   {tag}")
    print(f"  library     {lib_path}")
    for name, ok, detail in results:
        print(f"  {name:<6} {'ok' if ok else 'FAILED'}  {detail}")
    print("all checks passed" if failed == 0 else f"{failed} check(s) failed")
    if failed == 0:
        tip = _skill_tip()
        if tip:
            print(tip)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
