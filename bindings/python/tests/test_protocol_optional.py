"""Verify optional L3 protocol adapter works cleanly when absent or loaded."""

from __future__ import annotations

import json
from pathlib import Path

import pytest

import openxml
from openxml._abi import LibraryNotFound, OK
from openxml import protocol

FIXTURES = Path(__file__).resolve().parents[3] / "tests" / "fixtures" / "compatibility"


def test_protocol_absent_does_not_affect_l2(monkeypatch: pytest.MonkeyPatch) -> None:
    lib_dir = Path(openxml.library_path()).parent
    monkeypatch.setenv("OPENXML_DLL_DIR", str(lib_dir))
    monkeypatch.setenv("OPENXML_PROTOCOL_LIBRARY", str(lib_dir / "nonexistent_protocol_c.dll"))
    assert not protocol.is_available()
    with pytest.raises(LibraryNotFound):
        protocol.catalog_json()
    # L2 continues working identically without the protocol library.
    with openxml.Env.create() as env:
        with env.open_zip((FIXTURES / "baseline.docx").read_bytes()) as doc:
            assert doc.validate().introduced_issues == 0


def test_protocol_json_cbor_msgpack_roundtrip() -> None:
    if not protocol.is_available():
        pytest.skip("openxml_protocol_c shared library is not built in this directory")

    agent_cat = protocol.catalog_json(protocol.CATALOG_AGENT, "*")
    assert agent_cat["count"] == 201
    mcp_cat = protocol.catalog_json(protocol.CATALOG_MCP, "*")
    assert mcp_cat["tools"]

    sample = {"hello": "中文", "n": 42, "ok": True}
    raw_json = json.dumps(sample, ensure_ascii=False).encode("utf-8")
    cbor = protocol.transcode(raw_json, protocol.ENCODING_JSON, protocol.ENCODING_CBOR)
    msgp = protocol.transcode(cbor, protocol.ENCODING_CBOR, protocol.ENCODING_MSGPACK)
    back = protocol.transcode(msgp, protocol.ENCODING_MSGPACK, protocol.ENCODING_JSON)
    assert json.loads(back.decode("utf-8")) == sample

    assert protocol.validate("word.add_paragraph", json.dumps({"text": "hi"})) == OK

    with openxml.Env.create() as env:
        with env.open_zip((FIXTURES / "baseline.docx").read_bytes()) as doc:
            rc, env_reply = protocol.execute_json(
                doc, "word.add_paragraph", {"text": "via-protocol"}
            )
            assert rc == OK
            assert env_reply["status"] == "ok"
            assert b"via-protocol" in doc.part("word/document.xml")
