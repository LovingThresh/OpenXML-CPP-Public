"""Verify generated ctypes structures match abi_layout_x64_win64.json byte-for-byte."""

from __future__ import annotations

import ctypes
import json
from pathlib import Path

import openxml
from openxml import _idl as G

ROOT = Path(__file__).resolve().parents[3]


def test_ctypes_layout_matches_win64_and_sysv_json() -> None:
    for target in ("x64_win64", "x64_sysv", "arm64", "loongarch64"):
        layout_path = ROOT / "tests" / "abi" / "generated" / f"abi_layout_{target}.json"
        records = json.loads(layout_path.read_text(encoding="utf-8"))["records"]
        assert set(G.STRUCT_CLASSES) == set(records)
        for name, expected in records.items():
            cls = G.STRUCT_CLASSES[name]
            assert ctypes.sizeof(cls) == expected["size"], (target, name, ctypes.sizeof(cls), expected["size"])
            for field_name, field_meta in expected["fields"].items():
                actual_offset = getattr(cls, field_name).offset
                assert actual_offset == field_meta["offset"], (
                    target,
                    name,
                    field_name,
                    actual_offset,
                    field_meta["offset"],
                )


def test_loaded_runtime_identity_and_catalog_match() -> None:
    lib_path = Path(openxml.library_path())
    assert lib_path.is_file()
    assert openxml.abi_version() == 0x00040000
    assert (openxml.abi_version() >> 16) == 4
    with openxml.Env.create() as env:
        ops = env.list_operations()
        assert len(ops) == 201
        for info in ops:
            meta = G.OPERATIONS[info["op_id"]]
            assert info["op_key"] == meta["op_key"]
            assert info["wire_name"] == meta["wire_name"]
            assert info["request_size"] == G.RECORDS[meta["request_type"]]["size"]
            assert info["request_min_size"] == G.RECORDS[meta["request_type"]]["abi_min_size"]
            assert info["min_abi_minor"] == meta["min_abi_minor"]
            assert info["mutates"] == meta["mutates"]
