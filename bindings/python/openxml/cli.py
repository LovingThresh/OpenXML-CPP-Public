"""Unified command-line interface for ``openxml`` (``check``, ``compose``, ``ops``, ``skill``)."""

from __future__ import annotations

import sys
from typing import Sequence

_USAGE = """\
usage: openxml <command> [args...]
       openxml --version | --help

commands:
  check    Run an installation and round-trip self-check
  compose  Build a .docx/.xlsx/.pptx document from a JSON spec
  ops      Inspect supported L3 operations (read-only)
  skill    Inspect, install, or verify the bundled AI agent skill
"""


def main(argv: Sequence[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if not args or args[0] in ("-h", "--help"):
        print(_USAGE, end="")
        return 0

    cmd, rest = args[0], args[1:]
    if cmd in ("-V", "--version"):
        import openxml

        print(f"openxml {openxml.__version__}")
        return 0
    if cmd in ("check", "compose", "ops", "skill"):
        import importlib
        import openxml

        had_attr = hasattr(openxml, cmd)
        prev_attr = getattr(openxml, cmd, None)
        try:
            mod = importlib.import_module(f"openxml.{cmd}")
            return int(mod.main(rest, prog=f"openxml {cmd}"))
        finally:
            if had_attr:
                setattr(openxml, cmd, prev_attr)

    print(f"openxml: unknown command {cmd!r}\n", file=sys.stderr)
    print(_USAGE, end="", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
