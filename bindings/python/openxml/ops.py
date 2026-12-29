"""Read-only operation catalog inspection CLI: ``openxml ops``."""

from __future__ import annotations

import json
import sys
from typing import Sequence

_VALID_DOCS = ("word", "sheet", "deck", "package")


def _usage(prog: str) -> str:
    return (
        f"usage: {prog} <list|describe> [options]\n"
        "\n"
        "subcommands:\n"
        "  list [--doc word|sheet|deck|package] [--json]\n"
        "  describe <name> [--json]\n"
    )


def _emit_error(message: str, *, as_json: bool) -> None:
    if as_json:
        print(json.dumps({"ok": False, "error": message}, sort_keys=True), file=sys.stderr)
    else:
        print(f"openxml ops: {message}", file=sys.stderr)


def main(argv: Sequence[str] | None = None, *, prog: str = "openxml ops") -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if not args or args[0] in ("-h", "--help"):
        print(_usage(prog), end="")
        return 0

    sub, rest = args[0], args[1:]
    if sub == "list":
        doc_filter = ""
        as_json = False
        idx = 0
        while idx < len(rest):
            tok = rest[idx]
            if tok in ("-h", "--help"):
                print(f"usage: {prog} list [--doc word|sheet|deck|package] [--json]")
                return 0
            if tok == "--json":
                as_json = True
                idx += 1
            elif tok == "--doc":
                if idx + 1 >= len(rest):
                    _emit_error("--doc requires a value (word, sheet, deck, or package)", as_json=as_json)
                    return 2
                doc_filter = rest[idx + 1]
                idx += 2
            elif tok.startswith("--doc="):
                doc_filter = tok.split("=", 1)[1]
                idx += 1
            else:
                _emit_error(f"unknown argument {tok!r}", as_json=as_json)
                return 2
        if doc_filter and doc_filter not in _VALID_DOCS:
            _emit_error(
                f"invalid --doc value {doc_filter!r}; expected one of: {', '.join(_VALID_DOCS)}",
                as_json=as_json,
            )
            return 2

        import openxml

        ops = sorted(openxml.list_kinds(doc_filter))
        if as_json:
            print(json.dumps({"count": len(ops), "ops": ops}, indent=2, sort_keys=True))
        else:
            for name in ops:
                print(name)
        return 0

    if sub == "describe":
        as_json = False
        target = ""
        for tok in rest:
            if tok in ("-h", "--help"):
                print(f"usage: {prog} describe <name> [--json]")
                return 0
            if tok == "--json":
                as_json = True
            elif not target:
                target = tok
            else:
                _emit_error(f"unexpected argument {tok!r}", as_json=as_json)
                return 2
        if not target:
            _emit_error("describe requires an operation name or wildcard pattern", as_json=as_json)
            return 2

        import openxml

        try:
            desc = openxml.describe(target)
        except Exception as exc:  # noqa: BLE001
            _emit_error(str(exc), as_json=as_json)
            return 1
        if as_json:
            print(json.dumps(desc, indent=2, sort_keys=True))
        else:
            if "op" in desc and isinstance(desc["op"], dict):
                op = desc["op"]
                print(f"{op.get('name', target)}: {op.get('summary', '')}")
            else:
                print(f"{desc.get('pattern', target)}: {desc.get('count', 0)} op(s)")
        return 0

    print(f"{prog}: unknown subcommand {sub!r}\n", file=sys.stderr)
    print(_usage(prog), end="", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
