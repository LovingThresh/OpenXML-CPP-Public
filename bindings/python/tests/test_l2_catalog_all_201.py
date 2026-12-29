"""Exercise all 201 IDL operations purely over L2 C ABI with zero protocol/agent dependency."""

from __future__ import annotations

import json
from pathlib import Path
import re

import pytest

import openxml
from openxml import _idl as G
from openxml._abi import ERR_INVALID_ARGUMENT, ERR_UNSUPPORTED_REQUIRED, OK

ROOT = Path(__file__).resolve().parents[3]
FIXTURES = ROOT / "tests" / "fixtures" / "compatibility"


def _load_wire_examples() -> dict[str, dict]:
    text = (ROOT / "tests" / "abi" / "generated" / "arguments.inc").read_text(encoding="utf-8")
    out: dict[str, dict] = {}
    for macro, payload in re.findall(r'case (OPENXML_OP_\w+): return R"\((.+)\)";', text):
        out[macro] = json.loads(payload)
    assert len(out) == 201
    return out


def test_all_201_operations_dispatch_without_protocol(monkeypatch: pytest.MonkeyPatch) -> None:
    # Ensure optional L3 protocol library cannot be loaded in pure-L2 mode.
    monkeypatch.setenv("OPENXML_PROTOCOL_LIBRARY", str(ROOT / "__missing_protocol__.dll"))
    assert openxml.protocol._locate_protocol_library() is None or False

    examples = _load_wire_examples()
    by_domain_fixture = {
        "word": (FIXTURES / "baseline.docx").read_bytes(),
        "sheet": (FIXTURES / "baseline.xlsx").read_bytes(),
        "deck": (FIXTURES / "baseline.pptx").read_bytes(),
        "package": (FIXTURES / "baseline.docx").read_bytes(),
    }
    succeeded = 0
    rejected = 0

    with openxml.Env.create() as env:
        docs = {dom: env.open_zip(raw) for dom, raw in by_domain_fixture.items()}
        try:
            for op_id, meta in sorted(G.OPERATIONS.items()):
                args = examples[meta["macro"]]
                val_rc = env.validate_command(op_id, args, wire=True)
                assert val_rc == OK, f"validate failed for {meta['op_key']}: rc={val_rc}"

                doc = docs[meta["domain"]]
                try:
                    if meta["mutates"]:
                        doc.exec(op_id, args, wire=True)
                    else:
                        doc.query(op_id, args, wire=True)
                    succeeded += 1
                except openxml.OpenXmlError as exc:
                    assert exc.code != ERR_UNSUPPORTED_REQUIRED or not meta["has_handler"], (
                        meta["op_key"],
                        exc,
                    )
                    rejected += 1
        finally:
            for doc in docs.values():
                doc.close()

        for account, (used, _limit) in env.all_budgets().items():
            assert used == 0, f"budget leak in {account}: {used}"

    assert succeeded + rejected == 201
    assert succeeded > 80


def test_build_request_rejects_unknown_and_missing_fields() -> None:
    with pytest.raises(openxml.OpenXmlError) as exc_unknown:
        openxml.build_request("word.text.add_paragraph", {"bogus": 1})
    assert exc_unknown.value.code == ERR_INVALID_ARGUMENT

    with pytest.raises(openxml.OpenXmlError) as exc_missing:
        openxml.build_request("sheet.cells.write_matrix", {})
    assert exc_missing.value.code == ERR_INVALID_ARGUMENT
