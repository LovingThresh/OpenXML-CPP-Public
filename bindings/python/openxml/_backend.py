"""Pure C ABI session backend driving the high-level Python SDK.

Every document read, write, transaction, validation, and snapshot projection
executes through the single-boundary ``openxml`` shared library (L2).
"""

from __future__ import annotations

import atexit
import base64
from collections import OrderedDict
import ctypes
from dataclasses import dataclass, field
import difflib
import hashlib
import io
import json
import os
from pathlib import Path
import re
import tempfile
import threading
import time
from typing import Any, Mapping
import uuid
from xml.etree import ElementTree as ET
import zipfile

from . import _idl_generated as _G
from ._catalog_data import CATALOG_OPS
from ._abi import (
    ERR_INVALID_ARGUMENT,
    ERR_STALE_LOCATOR,
    OK,
    OpenXmlError,
    c_str,
    load_core,
    read_c_str,
)
from ._marshaler import build_request, decode_value_view, resolve_op
from ._native import Env, NativeDocument, ReadView

# Keep historical helper imports available from this module.
from ._backend_support import (
    _CELL_REF_RE,
    _IDEMPOTENCY_MAX_KEYS,
    _IDEMPOTENCY_MAX_KEY_BYTES,
    _IDEMPOTENCY_MAX_ENTRY_BYTES,
    _IDEMPOTENCY_MAX_TOTAL_BYTES,
    _formula_parens_balanced,
    _tribool_to_opt_bool,
    _parse_cached_scalar,
    _W_NS,
    _W15_NS,
    _W16CID_NS,
    _R_NS,
    _REL_NS,
    _S_NS,
    _WORD_STORY_NAMES,
    _CF_KIND_MAP,
    _CF_OP_MAP,
    _SUPPORTED_OBJECT_CATS,
    _xml_local,
    _xml_ns,
    _w_attr,
    _read_xml_part,
    _normalize_sheet_style,
    _normalize_chart_series,
    _is_external_side_effect_op,
    _is_readonly_op_call,
    _fmt_number,
    _deck_shape_type,
    _WORD_CREATE_PARA_OPS,
    _WORD_CREATE_TABLE_OPS,
    _DECK_CREATE_SLIDE_OPS,
    _DECK_CREATE_SHAPE_OPS,
    _SHEET_CREATE_OPS,
    _RESOURCE_CREATE_OPS,
    _col_index,
    _col_letters,
    _cell_ref,
    _parse_cell_ref,
    _parse_range_ref,
    _validate_text_occurrence,
    _unpack_tr_err,
    _sha256_bytes,
    _fnv1a_64_hex,
    _split_qualified_range,
    _err_envelope,
    _no_duplicate_keys_hook,
    _decode_payload,
    _map_abi_error,
    _slice_items,
    _rgba_hex,
    _version_str,
    _parse_version_str,
    _IdemEntry,
    _SessionState,
)
from ._backend_sessions import (
    _SessionOperations,
    _blank_docx,
    _blank_xlsx,
    _blank_pptx,
    _detect_doc_type,
)
from ._backend_word import (
    _WordProjection,
    _read_word_revisions,
    _read_word_comments,
    _read_word_hyperlinks,
    _read_word_custom_xml,
    _read_word_sections,
    _read_word_styles,
)
from ._backend_sheet import _SheetProjection, _read_sheet_notes, _read_sheet_threaded_comments
from ._backend_deck import _DeckProjection
from ._backend_translate import _OperationTranslation
from ._backend_receipts import _OperationReceipts
from ._backend_apply import _BatchOperations

_IdemEntry.__module__ = _SessionState.__module__ = __name__


def _field_schema(f: Mapping[str, Any]) -> dict[str, Any]:
    t = f["type"]
    if "enum" in f:
        vals = list(_G.ENUMS[f["enum"]].keys())
        if f.get("wire_lower"):
            vals = [v.lower() for v in vals]
        return {"type": "string", "enum": vals}
    if t == "str":
        return {"type": "string"}
    if t == "tribool":
        return {"type": "boolean"}
    if t == "f64":
        return {"type": "number"}
    if t in ("int8", "uint8", "int16", "uint16", "int32", "uint32", "int64", "i64", "uint64"):
        sc: dict[str, Any] = {"type": "integer"}
        if "range" in f:
            sc["minimum"], sc["maximum"] = f["range"]
        return sc
    if t.startswith("slice<"):
        return {"type": "array"}
    if t == "ptr<ValueTree>":
        return {"type": "array" if f.get("root") == "ARRAY" else "object"}
    return {"type": "object"}


def _op_schema(meta: Mapping[str, Any]) -> dict[str, Any]:
    rec = _G.RECORDS[meta["request_type"]]
    props: dict[str, Any] = {}
    required: list[str] = []
    for f in rec["fields"]:
        if f.get("must_be_zero"):
            continue
        w = f["wire"]
        props[w] = _field_schema(f)
        if f.get("required"):
            required.append(w)
    schema: dict[str, Any] = {"type": "object", "properties": props, "additionalProperties": False}
    if required:
        schema["required"] = required
    return schema


class SessionBackend(
    _SessionOperations,
    _WordProjection,
    _SheetProjection,
    _DeckProjection,
    _OperationTranslation,
    _OperationReceipts,
    _BatchOperations,
):
    """In-process session manager built exclusively on native ``Env``/``NativeDocument``."""

    def __init__(self) -> None:
        self._lock = threading.RLock()
        self.core = load_core()
        self.env = Env.create(library_path=self.core.path)
        self._sessions: dict[str, _SessionState] = {}
        atexit.register(self._shutdown)

    def _shutdown(self) -> None:
        with self._lock:
            for st in list(self._sessions.values()):
                try:
                    st.doc.close()
                except Exception:
                    pass
            self._sessions.clear()
            try:
                if not self.env.closed:
                    self.env.close()
            except Exception:
                pass

    def _get(self, session_id: str) -> _SessionState | None:
        return self._sessions.get(session_id)

    # ------------------------------------------------------------------
    # Discovery catalog (purely generated from IDL + catalog metadata)
    # ------------------------------------------------------------------
    def _all_catalog_ops(self, *, include_native_only: bool = False) -> list[dict[str, Any]]:
        out: list[dict[str, Any]] = []
        for op_id, meta in sorted(_G.OPERATIONS.items()):
            leg = meta["legacy_name"]
            if not include_native_only and not leg:
                continue
            name = leg or meta["wire_name"]
            cat = CATALOG_OPS.get(leg) if leg else None
            if cat is not None:
                row = dict(cat)
                row["op_id"] = f"0x{op_id:08X}"
                row["op_key"] = meta["op_key"]
                row["wire_name"] = meta["wire_name"]
                row["legacy_name"] = leg
                row["mutates"] = meta["mutates"]
                row["available"] = meta["has_handler"]
                row["mcp_exposure"] = meta["mcp_exposure"]
                out.append(row)
            else:
                out.append(
                    {
                        "name": name,
                        "op_id": f"0x{op_id:08X}",
                        "op_key": meta["op_key"],
                        "wire_name": meta["wire_name"],
                        "legacy_name": leg,
                        "doc": meta["domain"],
                        "partition": meta["partition"],
                        "mutates": meta["mutates"],
                        "available": meta["has_handler"],
                        "mcp_exposure": meta["mcp_exposure"],
                        "params_schema": _op_schema(meta),
                        "result_schema": {"type": "object", "properties": {}},
                        "examples": [],
                    }
                )
        return out

    def manifest(self) -> dict[str, Any]:
        ops = self._all_catalog_ops()
        tree: dict[str, dict[str, list[str]]] = {}
        for row in ops:
            dom = row["doc"]
            part = row["partition"]
            tree.setdefault(dom, {}).setdefault(part, []).append(row["name"])
        return {
            "status": "ok",
            "manifest_version": "2.0.0",
            "abi_version": f"{_G.ABI_MAJOR}.{_G.ABI_MINOR}.{_G.ABI_PATCH}",
            "ops": ops,
            "partition_tree": tree,
            "protocol": {
                "idempotency": {
                    "max_key_bytes": 256,
                    "max_keys": 1024,
                    "max_response_bytes": 4 * 1024 * 1024,
                    "max_total_response_bytes": 16 * 1024 * 1024,
                }
            },
            "error_catalog": {
                name: {"code": code, "category": cat, "retryable": retry}
                for code, (name, cat, retry) in _G.ERRORS.items()
            },
        }

    def list_ops(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        ops = self._all_catalog_ops()
        if req.get("view") == "tree":
            tree: dict[str, dict[str, list[str]]] = {}
            for row in ops:
                tree.setdefault(row["doc"], {}).setdefault(row["partition"], []).append(row["name"])
            return {
                "status": "ok",
                "view": "tree",
                "total_ops": len(ops),
                "total_partitions": sum(len(parts) for parts in tree.values()),
                "tree": tree,
            }
        docs = req.get("docs")
        partition = req.get("partition")
        if docs:
            allowed = {str(d) for d in docs}
            ops = [r for r in ops if r["doc"] in allowed]
        if partition:
            p = str(partition)
            ops = [r for r in ops if r["partition"] == p]
        return {"status": "ok", "ops": ops}

    def describe_op(self, payload: bytes | None) -> dict[str, Any]:
        query = (payload or b"").decode("utf-8", errors="replace").strip()
        if not query:
            return _err_envelope("E_UNKNOWN_OP", "Empty operation name")
        ops_all = self._all_catalog_ops(include_native_only=True)
        if query.endswith("*"):
            prefix = query[:-1]
            ops_list = self._all_catalog_ops(include_native_only=False) if ".op:" in prefix else ops_all
            matches = [
                r
                for r in ops_list
                if r["name"].startswith(prefix)
                or (".op:" not in prefix and (r["wire_name"].startswith(prefix) or r["op_key"].startswith(prefix)))
            ]
            return {"status": "ok", "pattern": query, "count": len(matches), "ops": matches}
        for r in ops_all:
            if query in (r["name"], r["wire_name"], r["op_key"], r["legacy_name"]):
                return {"status": "ok", "op": r}
        candidates = sorted({r["name"] for r in ops_all} | {r["wire_name"] for r in ops_all})
        close = difflib.get_close_matches(query, candidates, n=3, cutoff=0.5)
        hint = f". Did you mean: {', '.join(close)}?" if close else ""
        return _err_envelope("E_UNKNOWN_OP", f"Unknown op: {query}{hint}")

    def negotiate(self, payload: bytes | None) -> dict[str, Any]:
        return {
            "status": "ok",
            "protocol_version": "2.0.0",
            "manifest_version": "2.0.0",
            "abi_version": f"{_G.ABI_MAJOR}.{_G.ABI_MINOR}.{_G.ABI_PATCH}",
        }

    def export_mcp_tools(self, payload: bytes | None) -> dict[str, Any]:
        tools = [
            {
                "name": row["wire_name"],
                "description": row["op_key"],
                "inputSchema": row["params_schema"],
                "annotations": {"readOnlyHint": not row["mutates"]},
            }
            for row in self._all_catalog_ops()
            if row["available"] and row["mcp_exposure"]
        ]
        return {"status": "ok", "tools": tools}

    def validate_op(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return {"status": "failed", "valid": False, "errors": [{"code": "E_PARSE", "message": err}]}
        op_name = str(req.get("op", ""))
        args = {} if "args" not in req or req["args"] is None else req["args"]
        if not isinstance(args, Mapping):
            return {"status": "failed", "valid": False, "errors": [{"code": "E_SCHEMA", "message": "args must be an object"}]}
        translated = self._translate_legacy_op(op_name, args)
        if translated[0] is None:
            ecode, emsg = _unpack_tr_err(translated[1])
            return {"status": "failed", "valid": False, "errors": [{"code": ecode, "message": emsg}]}
        target_op, mapped = translated
        if target_op == "__sparse_cells__":
            return {"status": "ok", "valid": True, "errors": []}
        if target_op == "sheet.op:read_range":
            if "range" not in args or not isinstance(args.get("range"), str) or not args["range"].strip():
                return {"status": "failed", "valid": False, "errors": [{"code": "E_SCHEMA", "message": "range is required"}]}
            _, local_r = _split_qualified_range(str(args["range"]))
            if _parse_range_ref(local_r) is None:
                return {"status": "failed", "valid": False, "errors": [{"code": "E_INVALID_RANGE_REF", "message": f"Invalid range: {args['range']!r}"}]}
            return {"status": "ok", "valid": True, "errors": []}
        if target_op == "word.op:inspect_styles":
            return {"status": "ok", "valid": True, "errors": []}
        if target_op == "deck.op:set_slide_size" and not mapped:
            return {"status": "ok", "valid": True, "errors": []}
        if target_op == "sheet.op:set_autofilter" and not mapped:
            return {"status": "ok", "valid": True, "errors": []}
        if target_op == "sheet.op:protect_sheet" and not mapped:
            return {"status": "ok", "valid": True, "errors": []}
        if target_op in ("sheet.op:manage_notes", "sheet.op:manage_threaded_comments") and not mapped:
            return {"status": "ok", "valid": True, "errors": []}
        try:
            meta = resolve_op(target_op)
        except OpenXmlError:
            return {"status": "failed", "valid": False, "errors": [{"code": "E_UNKNOWN_OP", "message": f"Unknown op: {op_name}"}]}
        try:
            rc = self.env.validate_command(meta["op_id"], mapped, wire=True)
        except OpenXmlError as exc:
            ag, msg = _map_abi_error(exc.code, exc.detail)
            return {"status": "failed", "valid": False, "errors": [{"code": ag, "message": msg}]}
        if rc != OK:
            ag, msg = _map_abi_error(rc)
            return {"status": "failed", "valid": False, "errors": [{"code": ag, "message": msg}]}
        return {"status": "ok", "valid": True, "errors": []}

    def validate_request(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return {"status": "failed", "valid": False, "errors": [{"code": "E_PARSE", "message": err}]}
        ops = req.get("ops")
        if not isinstance(ops, list):
            return {"status": "failed", "valid": False, "errors": [{"code": "E_SCHEMA", "message": "'ops' must be a list"}]}
        errors: list[dict[str, Any]] = []
        for idx, item in enumerate(ops):
            res = self.validate_op(json.dumps(item).encode("utf-8"))
            if not res.get("valid"):
                for e in res.get("errors") or ():
                    errors.append({**e, "op_index": idx})
        return {"status": "ok" if not errors else "failed", "valid": not errors, "errors": errors}

    # ------------------------------------------------------------------
    # Text / Markdown extraction over projections
    # ------------------------------------------------------------------
    def package_extract_text(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            if st.doc_type == "word":
                snap = self.word_snapshot(payload)
                if snap.get("status") != "ok":
                    return snap
                parts: list[str] = []
                for u in snap.get("blocks", ()):
                    if u.get("type") == "table":
                        for row in (u.get("table") or {}).get("rows", ()):
                            for cell in row.get("cells", ()):
                                for blk in cell.get("blocks", ()):
                                    parts.append(str(blk.get("text", "")))
                    else:
                        parts.append(str(u.get("text", "")))
                text = "\n".join(parts)
            elif st.doc_type == "sheet":
                snap = self.sheet_snapshot(payload)
                if snap.get("status") != "ok":
                    return snap
                lines = []
                cells_by_sheet: dict[str, list[dict[str, Any]]] = {}
                for c in snap.get("cells", ()):
                    cells_by_sheet.setdefault(str(c.get("sheet", "")), []).append(c)
                for s in snap.get("sheets", ()):
                    sname = str(s.get("name", ""))
                    lines.append(sname)
                    by_row: dict[int, list[dict[str, Any]]] = {}
                    for c in cells_by_sheet.get(sname, ()):
                        by_row.setdefault(int(c.get("row", 0)), []).append(c)
                    for r in sorted(by_row):
                        lines.append(
                            "\t".join(str(c.get("display_text", "")) for c in sorted(by_row[r], key=lambda x: x["column"]))
                        )
                text = "\n".join(lines)
            else:
                snap = self.deck_snapshot(payload)
                if snap.get("status") != "ok":
                    return snap
                def _walk(shapes: list[dict[str, Any]]) -> list[str]:
                    acc: list[str] = []
                    for sh in shapes:
                        tbl = sh.get("table")
                        if isinstance(tbl, Mapping):
                            for row in tbl.get("cells") or ():
                                rtxt = "\t".join(str(c) for c in row if str(c))
                                if rtxt:
                                    acc.append(rtxt)
                        else:
                            pt = str(sh.get("plain_text", ""))
                            if pt:
                                acc.append(pt)
                        if sh.get("children"):
                            acc.extend(_walk(sh["children"]))
                    return acc
                text = "\n".join(txt for sl in snap.get("slides", ()) for txt in _walk(sl.get("shapes", [])))
            return {"status": "ok", "text": text}

    def package_extract_markdown(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            if st.doc_type == "word":
                snap = self.word_snapshot(payload)
                if snap.get("status") != "ok":
                    return snap
                lines = []
                for u in snap.get("blocks", ()):
                    txt = str(u.get("text", ""))
                    lvl = int((u.get("metadata") or {}).get("outline_level", 9))
                    if u.get("kind") == "heading" and lvl < 6:
                        lines.append(f"{'#' * (lvl + 1)} {txt}")
                    else:
                        lines.append(txt)
                return {"status": "ok", "markdown": "\n\n".join(lines)}
            res = self.package_extract_text(payload)
            if res.get("status") != "ok":
                return res
            return {"status": "ok", "markdown": res.get("text", "")}


_BACKEND_SINGLETON: SessionBackend | None = None


def get_backend() -> SessionBackend:
    global _BACKEND_SINGLETON
    if _BACKEND_SINGLETON is None:
        _BACKEND_SINGLETON = SessionBackend()
    return _BACKEND_SINGLETON
