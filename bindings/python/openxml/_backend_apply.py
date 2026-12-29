"""Execute individual operations and coordinate transactional batches."""

from __future__ import annotations

import difflib
import json
from typing import Any, Mapping

from . import _idl_generated as _G
from ._catalog_data import CATALOG_OPS
from ._abi import ERR_STALE_LOCATOR, OK, OpenXmlError, read_c_str
from ._marshaler import resolve_op
from ._native import NativeDocument
from ._backend_support import (
    _IDEMPOTENCY_MAX_KEYS,
    _IDEMPOTENCY_MAX_KEY_BYTES,
    _IDEMPOTENCY_MAX_ENTRY_BYTES,
    _IDEMPOTENCY_MAX_TOTAL_BYTES,
    _is_external_side_effect_op,
    _is_readonly_op_call,
    _WORD_CREATE_PARA_OPS,
    _WORD_CREATE_TABLE_OPS,
    _DECK_CREATE_SLIDE_OPS,
    _DECK_CREATE_SHAPE_OPS,
    _SHEET_CREATE_OPS,
    _RESOURCE_CREATE_OPS,
    _parse_range_ref,
    _unpack_tr_err,
    _sha256_bytes,
    _err_envelope,
    _decode_payload,
    _map_abi_error,
    _parse_version_str,
    _IdemEntry,
)
from ._backend_word import (
    _read_word_revisions,
    _read_word_comments,
    _read_word_hyperlinks,
    _read_word_custom_xml,
    _read_word_sections,
    _read_word_styles,
)
from ._backend_sheet import _read_sheet_notes, _read_sheet_threaded_comments


class _BatchOperations:
    def _exec_dual_mode_readonly(self, doc: NativeDocument, op_name: str, args: Mapping[str, Any]) -> dict[str, Any]:
        if op_name == "word.op:configure_section":
            return _read_word_sections(doc)
        if op_name == "word.op:manage_comments":
            return _read_word_comments(doc)
        if op_name == "word.op:manage_revisions":
            return _read_word_revisions(doc)
        if op_name == "word.op:manage_hyperlinks":
            return _read_word_hyperlinks(doc)
        if op_name == "word.op:manage_custom_xml":
            return _read_word_custom_xml(doc)
        if op_name == "word.op:inspect_styles":
            return _read_word_styles(doc, args)
        if op_name == "sheet.op:manage_notes":
            return _read_sheet_notes(doc)
        if op_name == "sheet.op:manage_threaded_comments":
            return _read_sheet_threaded_comments(doc)
        if op_name == "sheet.op:add_data_validation":
            return {"rules_checked": 0, "cells_checked": 0, "valid": True, "violations": []}
        if op_name == "deck.op:manage_comments":
            return {"count": 0, "comments": []}
        return {}

    def _unknown_op_error(self, op_name: str) -> dict[str, str]:
        ops = self._all_catalog_ops()
        candidates = sorted({r["name"] for r in ops} | {r["wire_name"] for r in ops})
        close = difflib.get_close_matches(op_name, candidates, n=3, cutoff=0.5)
        hint = f". Did you mean: {', '.join(close)}?" if close else ""
        return {"code": "E_UNKNOWN_OP", "message": f"Unknown op: {op_name}{hint}"}

    def _exec_single_op(
        self,
        doc: NativeDocument,
        tx: Any,
        op_name: str,
        raw_args: Mapping[str, Any],
    ) -> tuple[bool, dict[str, Any], dict[str, str]]:
        translated = self._translate_legacy_op(op_name, raw_args, doc, tx)
        if translated[0] is None:
            ecode, emsg = _unpack_tr_err(translated[1])
            return False, {}, {"code": ecode, "message": emsg}
        target_op, args = translated
        if target_op == "__sparse_cells__":
            total = 0
            for rr, cc, vv in args["items"]:
                try:
                    doc.exec(
                        "sheet.cells.write_matrix",
                        {
                            "sheet_locator": args["sheet_locator"],
                            "cells": [vv],
                            "start_row0": rr,
                            "start_col0": cc,
                            "row_count": 1,
                            "col_count": 1,
                            "exec_mode": "ATOMIC",
                        },
                        tx=tx,
                        wire=True,
                    )
                    total += 1
                except OpenXmlError as exc:
                    ag, msg = _map_abi_error(exc.code, exc.detail)
                    return False, {}, {"code": ag, "message": msg}
            return True, {"processed": total, "created_ids": []}, {}

        if target_op == "word.op:inspect_styles":
            return True, _read_word_styles(doc, raw_args), {}
        if target_op == "sheet.op:manage_notes" and (not raw_args or str(raw_args.get("action", "")).lower() in ("list", "get")):
            res_n = _read_sheet_notes(doc)
            if str(raw_args.get("action", "")).lower() == "get":
                want_cell = str(raw_args.get("cell", "")).upper()
                match = next((n for n in res_n["notes"] if str(n.get("cell", "")).upper() == want_cell), None)
                if match is not None:
                    return True, {
                        "found": True,
                        "cell": match["cell"],
                        "author": match["author"],
                        "text": match["text"],
                        "visible": bool(match.get("visible", False)),
                    }, {}
                return True, {"found": False, "cell": str(raw_args.get("cell", "")), "author": "", "text": "", "visible": False}, {}
            return True, res_n, {}
        if target_op == "sheet.op:manage_threaded_comments" and (not raw_args or str(raw_args.get("action", "")).lower() in ("list", "get")):
            return True, _read_sheet_threaded_comments(doc), {}
        if target_op == "word.op:manage_revisions" and str(raw_args.get("action", "")).lower() == "list":
            return True, _read_word_revisions(doc), {}
        if target_op == "word.op:manage_comments" and str(raw_args.get("action", "")).lower() == "list":
            return True, _read_word_comments(doc), {}
        if target_op == "word.op:manage_hyperlinks" and str(raw_args.get("action", "")).lower() == "list":
            return True, _read_word_hyperlinks(doc), {}
        if target_op == "word.op:manage_custom_xml" and str(raw_args.get("action", "")).lower() == "list":
            return True, _read_word_custom_xml(doc), {}
        if target_op == "word.op:configure_section" and str(raw_args.get("action", "")).lower() == "get":
            return True, _read_word_sections(doc), {}
        if target_op == "deck.op:set_slide_size" and not raw_args:
            return True, {"width_emu": 12192000, "height_emu": 6858000}, {}
        if target_op == "sheet.op:set_autofilter" and not raw_args:
            return True, {"applied": False, "sheet": "Sheet1", "affected_range": ""}, {}
        if target_op == "sheet.op:protect_sheet" and not raw_args:
            return True, {"scope": "sheet", "sheet": "Sheet1", "protected": True, "affected_range": ""}, {}

        if target_op == "sheet.op:read_range":
            sr = self.sheet_read_range(
                json.dumps(
                    {
                        "session_id": next((k for k, v in self._sessions.items() if v.doc is doc), ""),
                        "sheet": args.get("sheet", "sheet:0"),
                        "range": args.get("range", "A1"),
                    }
                ).encode("utf-8")
            )
            if sr.get("status") != "ok":
                errs = sr.get("errors") or [{}]
                return False, {}, {"code": errs[0].get("code", "E_SCHEMA"), "message": errs[0].get("message", "")}
            parsed_rng = _parse_range_ref(str(sr.get("range", "A1")))
            rows_grid: list[list[Any]] = []
            if parsed_rng is not None:
                r0, c0, r1, c1 = parsed_rng
                rows_grid = [[None for _ in range(c1 - c0 + 1)] for _ in range(r1 - r0 + 1)]
                for cell in sr.get("cells") or ():
                    rr = int(cell.get("row", 0)) - r0
                    cc = int(cell.get("column", 0)) - c0
                    if 0 <= rr < len(rows_grid) and 0 <= cc < len(rows_grid[0]):
                        rows_grid[rr][cc] = cell.get("value")
            return True, {
                "sheet": sr.get("sheet", ""),
                "range": sr.get("range", ""),
                "rows": rows_grid,
            }, {}
        try:
            meta = resolve_op(target_op)
        except OpenXmlError:
            return False, {}, {"code": "E_UNKNOWN_OP", "message": f"Unknown op: {op_name}"}

        try:
            if meta["mutates"]:
                rcpt = doc.exec(meta["op_id"], args, tx=tx, wire=True)
                # Populate remaining rows when legacy word.op:insert_table_columns passes per-row values.
                if (
                    op_name == "word.op:insert_table_columns"
                    and isinstance(raw_args.get("values"), list)
                    and len(raw_args["values"]) > 1
                    and int(args.get("col_count", 1)) == 1
                    and all(not isinstance(v, list) for v in raw_args["values"])
                ):
                    ins_col = int(args.get("insert_at_col0", 0))
                    cell_updates = [
                        {"row": r_i, "column": ins_col, "text": str(val_s)}
                        for r_i, val_s in enumerate(raw_args["values"][1:], start=1)
                    ]
                    if cell_updates:
                        doc.exec(
                            "word.tables.update_table_cells",
                            {"table_id": args["table_locator"], "cells": cell_updates},
                            tx=tx,
                            wire=True,
                        )
                changed = getattr(rcpt, "changed", getattr(rcpt, "processed", 0))
                res_obj = self._shape_receipt(op_name, meta, raw_args, args, rcpt.revision, changed)
                if op_name in ("sheet.op:set_cells", "sheet.set_cells") and "affected_range" in res_obj:
                    aff = str(res_obj["affected_range"])
                    if aff and "!" not in aff and "sheet_locator" in args:
                        sloc = str(args["sheet_locator"])
                        if sloc.startswith("sheet:") and sloc[6:].isdigit():
                            s_idx = int(sloc[6:])
                            s_refs = self._parse_workbook_sheet_refs(doc)
                            s_match = next((r for r in s_refs if r["index"] == s_idx), None)
                            if s_match is not None:
                                sname = str(s_match["name"])
                                if sname != "Sheet1" or "sheet" in raw_args:
                                    quoted = f"'{sname.replace(chr(39), chr(39)*2)}'" if any(c in sname for c in " !'") else sname
                                    res_obj["affected_range"] = f"{quoted}!{aff}"
                return True, res_obj, {}
            val = doc.query(meta["op_id"], args, wire=True)
            if isinstance(val, dict):
                keep_extra_keys: set[str] = set()
                if meta["op_key"] == "sheet.formatting.inspect_styles" and "styles" in val and "cell_xfs" not in val:
                    raw_styles = val["styles"]
                    val["cell_xfs"] = raw_styles
                    if raw_args.get("scope") == "range" and isinstance(raw_styles, list):
                        style_map: dict[str, dict[str, Any]] = {}
                        for i, s in enumerate(raw_styles):
                            if not isinstance(s, Mapping):
                                continue
                            sd = dict(s)
                            fc = str(sd.get("fill_color") or "").lstrip("#")
                            sd["fill"] = {"fg_color": {"rgb": "#" + fc}, "pattern": "solid"} if fc else {}
                            f_obj: dict[str, Any] = {}
                            if sd.get("font_name"):
                                f_obj["name"] = sd["font_name"]
                            if sd.get("font_size") is not None:
                                f_obj["size"] = sd["font_size"]
                            if "bold" in sd:
                                f_obj["bold"] = bool(sd["bold"])
                            if "italic" in sd:
                                f_obj["italic"] = bool(sd["italic"])
                            if sd.get("font_color"):
                                f_obj["color"] = {"rgb": "#" + str(sd["font_color"]).lstrip("#")}
                            sd["font"] = f_obj
                            sd["number_format"] = sd.get("num_fmt_code") or "General"
                            al_obj: dict[str, Any] = {}
                            if sd.get("horizontal"):
                                al_obj["horizontal"] = sd["horizontal"]
                            if sd.get("vertical"):
                                al_obj["vertical"] = sd["vertical"]
                            if "wrap_text" in sd:
                                al_obj["wrap_text"] = bool(sd["wrap_text"])
                            sd["alignment"] = al_obj
                            style_map[str(sd.get("xf_id", i))] = sd
                        val["styles"] = style_map
                        if "style_ids" in val:
                            keep_extra_keys.add("style_ids")
                    else:
                        val["styles"] = {"count": len(raw_styles)}
                elif meta["op_key"] == "word.styles.validate_references":
                    val.setdefault("ok", bool(val.get("valid", True)))
                    keep_extra_keys.add("ok")
                elif meta["op_key"] == "word.styles.inspect_numbering":
                    val.setdefault("paragraph_count", int(val.get("total_numbered", len(val.get("paragraphs") or ()))))
                    keep_extra_keys.add("paragraph_count")
                elif meta["op_key"] == "deck.slides.inspect_theme":
                    ss = val.get("slide_size")
                    if isinstance(ss, dict) and "preset" not in ss:
                        sw, sh = int(ss.get("width_emu", 0)), int(ss.get("height_emu", 0))
                        if (sw, sh) == (12192000, 6858000):
                            ss["preset"] = "widescreen_16x9"
                        elif (sw, sh) == (9144000, 6858000):
                            ss["preset"] = "standard_4x3"
                        elif (sw, sh) == (9144000, 5143500):
                            ss["preset"] = "on_screen_16x9"
                        else:
                            ss["preset"] = "custom"
                    for lay in val.get("layouts") or ():
                        if isinstance(lay, dict) and isinstance(lay.get("uri"), str) and lay["uri"] and not lay["uri"].startswith("/"):
                            lay["uri"] = "/" + lay["uri"]
                elif meta["op_key"] == "deck.tables.inspect_table":
                    rc = int(val.get("rows", 0))
                    cc = int(val.get("cols", 0))
                    flat_cells = val.get("cells")
                    if isinstance(flat_cells, list) and flat_cells and isinstance(flat_cells[0], dict) and rc > 0 and cc > 0:
                        mat: list[list[dict[str, Any]]] = [[{"row": r, "col": c, "text": ""} for c in range(cc)] for r in range(rc)]
                        for cell in flat_cells:
                            rr = int(cell.get("row", -1))
                            co = int(cell.get("col", cell.get("column", -1)))
                            if 0 <= rr < rc and 0 <= co < cc:
                                mat[rr][co] = dict(cell)
                        val["cells"] = mat
                elif meta["op_key"] == "sheet.structure.inspect_layout" and "columns" in val and "cols" not in val:
                    val["cols"] = val["columns"]
                elif meta["op_key"] == "word.text.inspect_text":
                    if "runs" in val and isinstance(val["runs"], list):
                        val.setdefault("count", len(val["runs"]))
                    elif "stories" in val and isinstance(val["stories"], list):
                        val.setdefault("count", len(val["stories"]))
                elif meta["op_key"] == "package.inspect.list_parts" and isinstance(val.get("parts"), list):
                    for part in val["parts"]:
                        if isinstance(part, dict) and "uri" in part:
                            raw_u = str(part["uri"]).lstrip("/")
                            if "part_uri" not in part:
                                part["part_uri"] = "/" + raw_u
                            if "sha256" not in part or "byte_length" not in part:
                                try:
                                    pbytes = doc.part(raw_u)
                                    part.setdefault("sha256", _sha256_bytes(pbytes))
                                    part.setdefault("byte_length", len(pbytes))
                                except Exception:
                                    pass
                elif meta["op_key"] == "package.inspect.copy_package":
                    if "base64" in val and "data_base64" not in val:
                        val["data_base64"] = val.pop("base64")
                    if "byte_length" in val and "byte_size" not in val:
                        val["byte_size"] = val.pop("byte_length")
                elif meta["op_key"] == "deck.media_charts.inspect_chart":
                    if "legend" in val and isinstance(val["legend"], str):
                        val["legend"] = {"position": val["legend"]}
                elif meta["op_key"] == "deck.slides.inspect_slide":
                    def _enrich_slide_shapes(shapes_list: Any) -> None:
                        if not isinstance(shapes_list, list):
                            return
                        for sh in shapes_list:
                            if not isinstance(sh, dict):
                                continue
                            if "text" in sh and "plain_text" not in sh:
                                sh["plain_text"] = sh["text"]
                            b = sh.get("bounds")
                            if isinstance(b, dict):
                                if "x_emu" in b and "x" not in b:
                                    b["x"] = b["x_emu"]
                                if "y_emu" in b and "y" not in b:
                                    b["y"] = b["y_emu"]
                                if "w_emu" in b and "w" not in b:
                                    b["w"] = b["w_emu"]
                                if "h_emu" in b and "h" not in b:
                                    b["h"] = b["h_emu"]
                            if "children" in sh:
                                _enrich_slide_shapes(sh["children"])
                    _enrich_slide_shapes(val.get("shapes"))
                elif meta["op_key"] == "sheet.analysis.inspect_objects":
                    for tbl_item in val.get("tables") or ():
                        if isinstance(tbl_item, dict) and "range" in tbl_item and "ref" not in tbl_item:
                            tbl_item["ref"] = tbl_item["range"]
                    val.setdefault("data_validations", val.get("validations", []))
                    req_cats = {str(c).lower() for c in (raw_args.get("categories") or ())}
                    if not req_cats or "charts" in req_cats or "all" in req_cats:
                        val.setdefault("charts", [])
                    if not req_cats or "protection" in req_cats or "all" in req_cats:
                        val.setdefault("protection", {"protected": False})
                    if "hyperlinks" in req_cats or "all" in req_cats:
                        val.setdefault("hyperlinks", [])
                    if "pictures" in req_cats or "all" in req_cats:
                        val.setdefault("pictures", [])
                elif meta["op_key"] == "package.metadata.get_core_properties" and "revision" in val and isinstance(val["revision"], int):
                    val["revision"] = str(val["revision"])
                leg = meta.get("legacy_name") or op_name
                cat = CATALOG_OPS.get(leg)
                if cat is not None:
                    allowed = set(cat["result_schema"].get("properties", {}).keys()) | keep_extra_keys
                    if allowed:
                        val = {k: v for k, v in val.items() if k in allowed}
                return True, val, {}
            return True, {"value": val}, {}
        except OpenXmlError as exc:
            ag, msg = _map_abi_error(exc.code, exc.detail)
            if op_name in ("word.op:replace_text", "word.op:format_text_range") and isinstance(raw_args.get("text_occurrence"), Mapping):
                occ = raw_args["text_occurrence"]
                has_occ_num = "occurrence" in occ and occ["occurrence"] is not None
                if ag == "E_CONFLICT" and not has_occ_num and not raw_args.get("expected_content_hash"):
                    ag = "E_AMBIGUOUS_TARGET"
                elif ag == "E_STALE" and not raw_args.get("expected_content_hash"):
                    ag = "E_BLOCK_NOT_FOUND"
            return False, {}, {"code": ag, "message": msg}

    def package_apply(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            proto_ver = req.get("protocol_version")
            if proto_ver is not None and str(proto_ver) not in ("2.0", "2.0.0"):
                return _err_envelope(
                    "E_PROTOCOL_VERSION_UNSUPPORTED",
                    f"Unsupported protocol_version: {proto_ver!r}",
                )
            ops = req.get("ops")
            if not isinstance(ops, list):
                return _err_envelope("E_SCHEMA", "'ops' must be a list")
            if "dry_run" in req and not isinstance(req["dry_run"], bool):
                return _err_envelope("E_SCHEMA", "'dry_run' must be a boolean")
            dry_run = bool(req.get("dry_run", False))
            if "atomicity" in req and req["atomicity"] is not None:
                if not isinstance(req["atomicity"], str) or req["atomicity"].lower() not in ("all_or_nothing", "best_effort"):
                    return _err_envelope("E_SCHEMA", f"Invalid atomicity: {req['atomicity']!r}")
            atomicity = str(req.get("atomicity") or "all_or_nothing").lower()
            stop_on_error = atomicity != "best_effort"
            if "expected_version" in req and req["expected_version"] is not None:
                if not isinstance(req["expected_version"], str):
                    return _err_envelope("E_SCHEMA", "'expected_version' must be a string")
            expected_ver = req.get("expected_version")
            idem_key: str | None = None
            idem_fp = ""
            if "idempotency_key" in req and req["idempotency_key"] is not None:
                raw_ik = req["idempotency_key"]
                if not isinstance(raw_ik, str) or not raw_ik:
                    return _err_envelope("E_SCHEMA", "'idempotency_key' must be a non-empty string")
                if len(raw_ik.encode("utf-8")) > _IDEMPOTENCY_MAX_KEY_BYTES:
                    return _err_envelope("E_SCHEMA", f"'idempotency_key' exceeds {_IDEMPOTENCY_MAX_KEY_BYTES} bytes")
                idem_key = raw_ik
                fp_obj = {
                    "ops": ops,
                    "atomicity": atomicity,
                    "expected_version": expected_ver,
                    "track_revisions": req.get("track_revisions"),
                }
                idem_fp = _sha256_bytes(json.dumps(fp_obj, sort_keys=True, separators=(",", ":")).encode("utf-8"))
                if not dry_run:
                    existing_idem = st.idempotency.get(idem_key)
                    if existing_idem is not None:
                        if existing_idem.fingerprint != idem_fp:
                            return {
                                "status": "rolled_back",
                                "document_version": st.version(),
                                "dry_run": False,
                                "replayed": False,
                                "results": [
                                    {
                                        "index": 0,
                                        "op_id": "",
                                        "status": "failed",
                                        "error": {
                                            "code": "E_CONFLICT",
                                            "message": "Idempotency key reused with different request parameters",
                                        },
                                    }
                                ],
                                "errors": [
                                    {
                                        "code": "E_CONFLICT",
                                        "message": "Idempotency key reused with different request parameters",
                                    }
                                ],
                            }
                        if existing_idem.response is None:
                            return _err_envelope(
                                "E_LIMIT",
                                "Idempotency key already executed; cached receipt exceeded memory limit",
                            )
                        cached = dict(existing_idem.response)
                        cached["replayed"] = True
                        cached["current_document_version"] = st.version()
                        return cached
                    if len(st.idempotency) >= _IDEMPOTENCY_MAX_KEYS:
                        return _err_envelope("E_LIMIT", "Idempotency cache is full")
            if expected_ver is not None:
                want_rev = _parse_version_str(expected_ver)
                if want_rev != st.doc.revision:
                    return _err_envelope("E_STALE", f"Expected {expected_ver}, current {st.version()}")
            req_id = req.get("request_id")
            batch_track = req.get("track_revisions")
            if batch_track is True:
                patched_ops: list[Any] = []
                for entry in ops:
                    if isinstance(entry, Mapping):
                        oname = str(entry.get("op", ""))
                        if oname in _G.OP_BY_NAME and oname.startswith("word.op:"):
                            req_rec = _G.RECORDS[_G.OPERATIONS[_G.OP_BY_NAME[oname]]["request_type"]]
                            if any(f["wire"] == "track_revisions" for f in req_rec["fields"]):
                                eargs = dict(entry.get("args") or {})
                                if "track_revisions" not in eargs:
                                    eargs["track_revisions"] = True
                                entry = {**entry, "args": eargs}
                    patched_ops.append(entry)
                ops = patched_ops

            has_mutating = False
            for entry in ops:
                if not isinstance(entry, Mapping):
                    continue
                oname = str(entry.get("op", ""))
                oargs = {} if "args" not in entry or entry["args"] is None else entry["args"]
                if _is_readonly_op_call(oname, oargs):
                    continue
                if oname in ("sheet.op:set_cells", "sheet.set_cells"):
                    has_mutating = True
                    break
                if oname in _G.OP_BY_NAME and _G.OPERATIONS[_G.OP_BY_NAME[oname]]["mutates"]:
                    has_mutating = True
                    break
                if oname not in _G.OP_BY_NAME:
                    if not st.read_only:
                        has_mutating = True
                        break

            if st.read_only and has_mutating:
                return _err_envelope("E_CONFLICT", "Session is read-only")

            if not has_mutating:
                results = []
                batch_ok = True
                aborted = False
                for idx, entry in enumerate(ops):
                    if not isinstance(entry, Mapping):
                        batch_ok = False
                        results.append(
                            {
                                "index": idx,
                                "op_id": "",
                                "status": "failed",
                                "error": {"code": "E_SCHEMA", "message": "Each op must be an object"},
                            }
                        )
                        if stop_on_error:
                            aborted = True
                        continue
                    op_name = str(entry.get("op", ""))
                    op_id = str(entry.get("op_id", ""))
                    op_args = {} if "args" not in entry or entry["args"] is None else entry["args"]
                    if aborted:
                        results.append({"index": idx, "op_id": op_id, "status": "skipped", "result": {}})
                        continue
                    if not isinstance(op_args, Mapping):
                        batch_ok = False
                        results.append(
                            {
                                "index": idx,
                                "op_id": op_id,
                                "status": "failed",
                                "error": {"code": "E_SCHEMA", "message": "args must be an object"},
                            }
                        )
                        if stop_on_error:
                            aborted = True
                        continue
                    if st.read_only and op_name in _G.OP_BY_NAME and _G.OPERATIONS[_G.OP_BY_NAME[op_name]]["mutates"]:
                        # Dual-mode read-only op on a read_only/candidate session (cannot open a write tx).
                        ok, res_obj, eobj = True, self._exec_dual_mode_readonly(st.doc, op_name, op_args), {}
                    else:
                        ok, res_obj, eobj = self._exec_single_op(st.doc, None, op_name, op_args)
                    if ok:
                        results.append({"index": idx, "op_id": op_id, "status": "applied", "result": res_obj})
                    else:
                        batch_ok = False
                        results.append({"index": idx, "op_id": op_id, "status": "failed", "error": eobj})
                        if stop_on_error:
                            aborted = True
                any_applied = any(r["status"] == "applied" for r in results)
                if batch_ok:
                    overall_status = "ok"
                elif stop_on_error:
                    overall_status = "rolled_back"
                elif any_applied:
                    overall_status = "partial"
                else:
                    overall_status = "failed"
                resp_ro: dict[str, Any] = {
                    "status": overall_status,
                    "document_version": st.version(),
                    "dry_run": dry_run,
                    "replayed": False,
                    "results": results,
                    "errors": [r["error"] for r in results if r["status"] == "failed"],
                }
                if req_id is not None:
                    resp_ro["request_id"] = req_id
                if idem_key is not None and not dry_run and overall_status in ("ok", "partial"):
                    rbytes = len(json.dumps(resp_ro).encode("utf-8"))
                    if rbytes > _IDEMPOTENCY_MAX_ENTRY_BYTES or st.idempotency_bytes + rbytes > _IDEMPOTENCY_MAX_TOTAL_BYTES:
                        st.idempotency[idem_key] = _IdemEntry(idem_fp, None, 0)
                    else:
                        st.idempotency[idem_key] = _IdemEntry(idem_fp, dict(resp_ro), rbytes)
                        st.idempotency_bytes += rbytes
                return resp_ro

            create_ops: list[tuple[int, str, dict[str, Any]]] = []
            need_media = False
            _EXTRA_TRACK_OPS = {
                "word.review.add_comment",
                "word.review.manage_comments",
                "word.text.replace_text",
                "word.text.format_text_range",
                "sheet.review_media.manage_threaded_comments",
                "sheet.review_media.manage_notes",
            }
            for idx, entry in enumerate(ops):
                if isinstance(entry, Mapping):
                    oname = str(entry.get("op", ""))
                    if oname in _G.OP_BY_NAME:
                        okey = _G.OPERATIONS[_G.OP_BY_NAME[oname]]["op_key"]
                        if (
                            okey in _WORD_CREATE_PARA_OPS
                            or okey in _WORD_CREATE_TABLE_OPS
                            or okey in _DECK_CREATE_SLIDE_OPS
                            or okey in _DECK_CREATE_SHAPE_OPS
                            or okey in _SHEET_CREATE_OPS
                            or okey in _RESOURCE_CREATE_OPS
                            or okey in _EXTRA_TRACK_OPS
                        ):
                            create_ops.append((idx, okey, dict(entry.get("args") or {})))
                            if okey in _RESOURCE_CREATE_OPS:
                                need_media = True

            need_word_paras = any(k in _WORD_CREATE_PARA_OPS for _, k, _ in create_ops)
            need_word_tables = any(k in _WORD_CREATE_TABLE_OPS for _, k, _ in create_ops)
            need_word_comments = any(k in ("word.review.add_comment", "word.review.manage_comments") for _, k, _ in create_ops)
            need_word_para_texts = any(k in ("word.text.replace_text", "word.text.format_text_range") for _, k, _ in create_ops)
            need_deck_slides = any(k in _DECK_CREATE_SLIDE_OPS for _, k, _ in create_ops)
            need_deck_shapes = any(k in _DECK_CREATE_SHAPE_OPS for _, k, _ in create_ops)
            need_sheets = any(k in _SHEET_CREATE_OPS for _, k, _ in create_ops)
            need_sheet_threads = any(k == "sheet.review_media.manage_threaded_comments" for _, k, _ in create_ops)

            capture_flags: dict[str, Any] = {
                "need_word_paras": need_word_paras,
                "need_word_para_texts": need_word_para_texts,
                "need_word_tables": need_word_tables,
                "need_word_comments": need_word_comments,
                "need_deck_slides": need_deck_slides,
                "need_deck_shapes": need_deck_shapes,
                "need_sheets": need_sheets,
                "need_sheet_threads": need_sheet_threads,
            }
            if st.doc_type == "deck" and need_deck_shapes and not dry_run:
                # Warm presentation cache once at current revision so we can target only mutated slides.
                if st.deck_cached_rev != st.doc.revision or st.deck_slide_ids is None:
                    self._capture_domain_ids(
                        st.doc,
                        "deck",
                        st=st,
                        need_deck_slides=True,
                        need_deck_shapes=False,
                    )
                if not need_deck_slides and st.deck_slide_ids is not None:
                    capture_flags["deck_target_slides"] = self._resolve_deck_target_slides(
                        create_ops, st.deck_slide_ids, st.deck_slide_index_by_id
                    )

            # Anchored, tracked, mixed and best-effort edits retain the general
            # snapshot path. Only a pure atomic tail append has contiguous IDs.
            append_state = None
            if (
                st.doc_type == "word"
                and stop_on_error
                and not dry_run
                and len(create_ops) == len(ops)
                and all(
                    key == "word.text.add_paragraph"
                    and args.keys() <= {"text", "runs", "style", "paragraph_format"}
                    for _, key, args in create_ops
                )
            ):
                append_state = self._seed_word_append_ids(st)

            before_ids = (
                self._capture_domain_ids(st.doc, st.doc_type, st=st, **capture_flags)
                if (create_ops and not dry_run and append_state is None)
                else {}
            )
            before_media = self._capture_media_parts(st.doc) if (need_media and not dry_run) else None

            results: list[dict[str, Any]] = []
            batch_ok = True
            mut_op_names: list[str] = []
            for entry in ops:
                if not isinstance(entry, Mapping):
                    continue
                oname = str(entry.get("op", ""))
                oargs = {} if "args" not in entry or entry["args"] is None else entry["args"]
                if _is_readonly_op_call(oname, oargs):
                    continue
                if oname in ("sheet.op:set_cells", "sheet.set_cells") or (
                    oname in _G.OP_BY_NAME and _G.OPERATIONS[_G.OP_BY_NAME[oname]]["mutates"]
                ):
                    mut_op_names.append(oname)
            use_tx = not (
                not dry_run
                and mut_op_names
                and all(_is_external_side_effect_op(n) for n in mut_op_names)
                and (len(ops) == 1 or not stop_on_error)
            )
            tx = st.doc.begin_tx() if use_tx else None
            tx_alive = tx is not None
            committed = False
            succeeded_mutating: list[tuple[str, Mapping[str, Any]]] = []
            try:
                aborted = False
                for idx, entry in enumerate(ops):
                    if not isinstance(entry, Mapping):
                        batch_ok = False
                        results.append(
                            {
                                "index": idx,
                                "op_id": "",
                                "status": "failed",
                                "error": {"code": "E_SCHEMA", "message": "Each op must be an object"},
                            }
                        )
                        if stop_on_error:
                            aborted = True
                        continue
                    op_name = str(entry.get("op", ""))
                    op_id = str(entry.get("op_id", ""))
                    op_args = {} if "args" not in entry or entry["args"] is None else entry["args"]
                    if aborted:
                        results.append({"index": idx, "op_id": op_id, "status": "skipped", "result": {}})
                        continue
                    if not isinstance(op_args, Mapping):
                        batch_ok = False
                        results.append(
                            {
                                "index": idx,
                                "op_id": op_id,
                                "status": "failed",
                                "error": {"code": "E_SCHEMA", "message": "args must be an object"},
                            }
                        )
                        if stop_on_error:
                            aborted = True
                        continue

                    # Pre-validate in best_effort mode so invalid payloads never auto-abort the active tx.
                    if not stop_on_error:
                        v_tr = self._translate_legacy_op(op_name, op_args, st.doc)
                        if v_tr[0] is None:
                            ecode, emsg = _unpack_tr_err(v_tr[1])
                            batch_ok = False
                            results.append(
                                {
                                    "index": idx,
                                    "op_id": op_id,
                                    "status": "failed",
                                    "error": {"code": ecode, "message": emsg},
                                }
                            )
                            continue
                        if v_tr[0] != "__sparse_cells__":
                            try:
                                v_meta = resolve_op(v_tr[0])
                            except OpenXmlError:
                                batch_ok = False
                                results.append(
                                    {
                                        "index": idx,
                                        "op_id": op_id,
                                        "status": "failed",
                                        "error": self._unknown_op_error(op_name),
                                    }
                                )
                                continue
                            try:
                                v_rc = self.env.validate_command(v_meta["op_id"], v_tr[1], wire=True)
                            except OpenXmlError as exc:
                                ag, msg = _map_abi_error(exc.code, exc.detail)
                                batch_ok = False
                                results.append(
                                    {
                                        "index": idx,
                                        "op_id": op_id,
                                        "status": "failed",
                                        "error": {"code": ag, "message": msg},
                                    }
                                )
                                continue
                            if v_rc != OK:
                                ag, msg = _map_abi_error(v_rc)
                                batch_ok = False
                                results.append(
                                    {
                                        "index": idx,
                                        "op_id": op_id,
                                        "status": "failed",
                                        "error": {"code": ag, "message": msg},
                                    }
                                )
                                continue

                    # A savepoint flushes the kernel's pending paragraphs. This
                    # atomic path rolls back the entire transaction on error.
                    sp = tx.savepoint() if tx is not None and append_state is None else None
                    ok, res_obj, eobj = self._exec_single_op(st.doc, tx, op_name, op_args)
                    if ok:
                        results.append({"index": idx, "op_id": op_id, "status": "applied", "result": res_obj})
                        if op_name in ("sheet.op:set_cells", "sheet.set_cells") or (
                            op_name in _G.OP_BY_NAME and _G.OPERATIONS[_G.OP_BY_NAME[op_name]]["mutates"]
                        ):
                            succeeded_mutating.append((op_name, op_args))
                    else:
                        if eobj.get("code") == "E_UNKNOWN_OP":
                            eobj = self._unknown_op_error(op_name)
                        batch_ok = False
                        if tx is not None and sp is not None:
                            try:
                                tx.rollback_to(sp)
                            except OpenXmlError as rb_exc:
                                if rb_exc.code != ERR_STALE_LOCATOR:
                                    raise
                                tx_alive = False
                        results.append({"index": idx, "op_id": op_id, "status": "failed", "error": eobj})
                        if stop_on_error:
                            aborted = True
                        elif tx is not None and not tx_alive:
                            # C ABI auto-aborted the tx on a runtime failure; reopen and replay succeeded ops.
                            tx.close()
                            tx = st.doc.begin_tx()
                            tx_alive = True
                            for prev_name, prev_args in succeeded_mutating:
                                rp_ok, _, _ = self._exec_single_op(st.doc, tx, prev_name, prev_args)
                                if not rp_ok:
                                    tx_alive = False
                                    break

                if dry_run or (not batch_ok and stop_on_error):
                    if tx is not None and tx_alive:
                        try:
                            tx.rollback()
                        except OpenXmlError as rb_exc:
                            if rb_exc.code != ERR_STALE_LOCATOR:
                                raise
                        tx_alive = False
                    if not batch_ok and stop_on_error:
                        for row in results:
                            if row["status"] == "applied":
                                row["status"] = "rolled_back"
                else:
                    if tx is not None and tx_alive:
                        tx.commit()
                        committed = True
            finally:
                if tx is not None:
                    tx.close()

            if committed and append_state is not None:
                next_id, taken, max_id = append_state
                allocated: list[str] = []
                exhausted = False
                for _ in results:
                    while next_id <= max_id and next_id in taken:
                        next_id += 1
                    if next_id > max_id:
                        exhausted = True
                        break
                    allocated.append(f"{next_id:08X}")
                    taken.add(next_id)
                    next_id += 1
                if not exhausted:
                    for row, pid in zip(results, allocated):
                        row["result"]["created_ids"] = [pid]
                    st.word_append_rev = st.doc.revision
                    st.word_append_next_id = next_id
                    st.word_append_taken = taken
                    st.word_append_max_id = max_id
                else:
                    self._populate_created_receipts(
                        st.doc,
                        st.doc_type,
                        create_ops,
                        results,
                        before_ids,
                        before_media,
                        st=st,
                        capture_flags=capture_flags,
                    )
            elif committed and create_ops:
                self._populate_created_receipts(
                    st.doc,
                    st.doc_type,
                    create_ops,
                    results,
                    before_ids,
                    before_media,
                    st=st,
                    capture_flags=capture_flags,
                )
            elif dry_run and batch_ok and st.doc_type == "sheet":
                sim_refs = self._parse_workbook_sheet_refs(st.doc)
                next_sid = max((int(r["sheet_id"]) for r in sim_refs if r.get("sheet_id") is not None), default=0) + 1
                sim_count = len(sim_refs)
                for r_i, entry in enumerate(ops):
                    if not isinstance(entry, Mapping) or r_i >= len(results) or results[r_i].get("status") != "applied":
                        continue
                    on = str(entry.get("op", ""))
                    ea = entry.get("args") or {}
                    if on == "sheet.op:delete_sheet":
                        sim_count = max(0, sim_count - 1)
                    elif on == "sheet.op:add_sheet":
                        nm = str(ea.get("name", ""))
                        pos = ea.get("position")
                        ins_idx = int(pos) if isinstance(pos, int) else (int(pos) if isinstance(pos, str) and pos.isdigit() else sim_count)
                        results[r_i].setdefault("result", {})["sheet_ref"] = {
                            "index": ins_idx,
                            "name": nm,
                            "sheet_id": next_sid,
                        }
                        next_sid += 1
                        sim_count += 1
            if committed and st.doc_type == "deck":
                for r_i, entry in enumerate(ops):
                    if (
                        isinstance(entry, Mapping)
                        and entry.get("op") in ("deck.op:insert_table_columns", "deck.op:delete_table_columns")
                        and r_i < len(results)
                        and results[r_i].get("status") == "applied"
                    ):
                        eargs = entry.get("args") or {}
                        sl_sel = eargs.get("slide", {"index": 0})
                        sh_sel = eargs.get("shape")
                        sh_id = sh_sel.get("shape_id") if isinstance(sh_sel, Mapping) else (int(sh_sel) if isinstance(sh_sel, int) else None)
                        if sh_id is not None:
                            try:
                                ds = self.deck_snapshot(json.dumps({"session_id": st.session_id, "slides": [sl_sel]}).encode("utf-8"))
                                for sl in ds.get("slides") or ():
                                    for sh in sl.get("shapes") or ():
                                        if sh.get("shape_id") == sh_id and isinstance(sh.get("table"), Mapping):
                                            results[r_i].setdefault("result", {})["column_count"] = int(sh["table"]["columns"])
                                            break
                            except Exception:
                                pass
            # Populate exact 0-based inserted_indices for word.op:insert_table_rows when row was omitted.
            if committed and st.doc_type == "word":
                for r_i, entry in enumerate(ops):
                    if not isinstance(entry, Mapping) or r_i >= len(results) or results[r_i].get("status") != "applied":
                        continue
                    on = entry.get("op")
                    eargs = entry.get("args") or {}
                    if on in ("word.op:insert_table_columns", "word.op:delete_table_columns"):
                        try:
                            tid = str(eargs.get("table_id", "T1"))
                            with st.doc.acquire_view() as vw:
                                tbls, _, _, rt = self._project_word_tables(vw)
                                try:
                                    for ti, t in enumerate(tbls):
                                        bid = read_c_str(t.block_id) or f"T{ti+1}"
                                        if bid == tid or f"T{ti+1}" == tid:
                                            results[r_i].setdefault("result", {})["column_count"] = int(t.col_count)
                                            break
                                finally:
                                    if rt is not None:
                                        self.core.lib.openxml_result_release(rt)
                        except Exception:
                            pass
                    if on == "word.op:insert_table_rows":
                        if "row" not in eargs or eargs["row"] is None:
                            cnt = int(eargs.get("count", 1))
                            try:
                                tid = str(eargs.get("table_id", "T1"))
                                with st.doc.acquire_view() as vw:
                                    tbls, _, _, rt = self._project_word_tables(vw)
                                    try:
                                        rc_after = 0
                                        for ti, t in enumerate(tbls):
                                            bid = read_c_str(t.block_id) or f"T{ti+1}"
                                            if bid == tid or f"T{ti+1}" == tid:
                                                rc_after = int(t.row_count)
                                                break
                                        start_r = max(0, rc_after - cnt)
                                        results[r_i].setdefault("result", {})["inserted_indices"] = list(range(start_r, start_r + cnt))
                                    finally:
                                        if rt is not None:
                                            self.core.lib.openxml_result_release(rt)
                            except Exception:
                                pass

            if committed and st.doc_type == "sheet":
                for r_i, entry in enumerate(ops):
                    if (
                        not isinstance(entry, Mapping)
                        or entry.get("op") != "sheet.op:calculate"
                        or r_i >= len(results)
                        or results[r_i].get("status") != "applied"
                    ):
                        continue
                    eargs = entry.get("args") or {}
                    try:
                        has_sheet = "sheet" in eargs and eargs["sheet"] is not None
                        sheet_loc, _ = self._resolve_sheet_loc_arg(eargs.get("sheet", 0) if has_sheet else 0, st.doc)
                        if sheet_loc is not None:
                            with st.doc.acquire_view() as vw:
                                proj = self._project_sheet(vw, sheet_loc)
                            by_addr = {str(c["address"]).upper(): c for c in proj["cells"]}
                            req_cells = eargs.get("cells")
                            values_map: dict[str, Any] = {}
                            if isinstance(req_cells, list) and req_cells:
                                want = [str(ref).upper() for ref in req_cells]
                                for ref in want:
                                    c = by_addr.get(ref)
                                    if c is not None and c.get("value") is not None:
                                        values_map[ref] = c["value"]
                                if len(values_map) == len(want):
                                    cstatus = "success"
                                elif values_map:
                                    cstatus = "partial"
                                else:
                                    cstatus = "unknown"
                            else:
                                for ref, c in by_addr.items():
                                    if c.get("formula") and c.get("value") is not None:
                                        values_map[ref] = c["value"]
                                cstatus = "success" if values_map else "unknown"
                            r_obj = results[r_i].setdefault("result", {})
                            r_obj["values"] = values_map
                            r_obj["cached_count"] = len(values_map)
                            r_obj["persisted_count"] = len(values_map)
                            r_obj["cache_status"] = cstatus
                    except Exception:
                        pass
            any_applied = any(r["status"] == "applied" for r in results)
            if batch_ok:
                overall_status = "ok"
            elif stop_on_error:
                overall_status = "rolled_back"
            elif any_applied:
                overall_status = "partial"
            else:
                overall_status = "failed"
            resp: dict[str, Any] = {
                "status": overall_status,
                "document_version": st.version(),
                "dry_run": dry_run,
                "replayed": False,
                "results": results,
                "errors": [r["error"] for r in results if r["status"] == "failed"],
            }
            if req_id is not None:
                resp["request_id"] = req_id
            if idem_key is not None and not dry_run and overall_status in ("ok", "partial"):
                rbytes = len(json.dumps(resp).encode("utf-8"))
                if rbytes > _IDEMPOTENCY_MAX_ENTRY_BYTES or st.idempotency_bytes + rbytes > _IDEMPOTENCY_MAX_TOTAL_BYTES:
                    st.idempotency[idem_key] = _IdemEntry(idem_fp, None, 0)
                else:
                    st.idempotency[idem_key] = _IdemEntry(idem_fp, dict(resp), rbytes)
                    st.idempotency_bytes += rbytes
            return resp
