"""Resolve document locators and translate legacy operations to native requests."""

from __future__ import annotations

import base64
import ctypes
import os
from pathlib import Path
from typing import Any, Mapping

from . import _idl_generated as _G
from ._catalog_data import CATALOG_OPS
from ._abi import OK, OpenXmlError, read_c_str
from ._native import NativeDocument
from ._backend_support import (
    _formula_parens_balanced,
    _CF_KIND_MAP,
    _CF_OP_MAP,
    _SUPPORTED_OBJECT_CATS,
    _normalize_sheet_style,
    _normalize_chart_series,
    _col_index,
    _parse_cell_ref,
    _parse_range_ref,
    _validate_text_occurrence,
    _sha256_bytes,
    _split_qualified_range,
    _map_abi_error,
    _slice_items,
)


class _OperationTranslation:
    # ------------------------------------------------------------------
    # Batch apply over typed L2 C ABI
    # ------------------------------------------------------------------
    def _deck_slides_meta(self, doc: NativeDocument) -> list[tuple[int, int]]:
        """Return list of ``(slide_index0, slide_id)`` from the committed view."""
        with doc.acquire_view() as view:
            res_p = ctypes.c_void_p()
            err_p = ctypes.c_void_p()
            rc = self.core.lib.openxml_view_project_deck_presentation(
                view._require(), ctypes.byref(res_p), ctypes.byref(err_p)
            )
            if rc == OK and res_p.value:
                try:
                    pv = self.core.lib.openxml_result_as_deck_presentation(res_p).contents
                    sums = _slice_items(pv.slides, _G.C_openxml_deck_render_slide_summary)
                    return [(int(s.slide_index0), int(s.slide_id)) for s in sums]
                finally:
                    self.core.lib.openxml_result_release(res_p)
            elif err_p.value:
                self.core.lib.openxml_error_release(err_p)
        return []

    def _resolve_slide_loc_arg(
        self, doc: NativeDocument | None, value: Any
    ) -> tuple[str | None, str | tuple[str, str]]:
        if isinstance(value, bool):
            return None, ("E_SCHEMA", f"Invalid slide locator bool: {value!r}")
        if isinstance(value, int):
            if value < 0:
                return None, ("E_SCHEMA", f"Negative slide index: {value}")
            return f"slide:{value}", ""
        if isinstance(value, str):
            return value, ""
        if isinstance(value, Mapping):
            has_id = "slide_id" in value and value["slide_id"] is not None
            has_idx = "index" in value and value["index"] is not None
            if not has_id and not has_idx:
                return None, ("E_SCHEMA", f"Invalid slide locator mapping: {value!r}")
            want_id: int | None = None
            want_idx: int | None = None
            if has_id:
                raw_id = value["slide_id"]
                if isinstance(raw_id, bool) or not isinstance(raw_id, int) or raw_id <= 0 or raw_id >= (1 << 32):
                    return None, ("E_SCHEMA", f"Invalid slide_id: {raw_id!r}")
                want_id = raw_id
            if has_idx:
                raw_idx = value["index"]
                if isinstance(raw_idx, bool) or not isinstance(raw_idx, int) or raw_idx < 0:
                    return None, ("E_SCHEMA", f"Invalid slide index: {raw_idx!r}")
                want_idx = raw_idx
            if doc is not None:
                slides = self._deck_slides_meta(doc)
                if want_id is not None and want_idx is not None:
                    by_id = {sid: sidx for sidx, sid in slides}
                    if want_id not in by_id:
                        return None, ("E_SLIDE_NOT_FOUND", f"Unknown slide_id: {want_id}")
                    if by_id[want_id] != want_idx:
                        return None, ("E_CONFLICT", f"Conflicting slide locator: index={want_idx} vs slide_id={want_id}")
                    return f"slide:{want_idx}", ""
                if want_id is not None:
                    by_id = {sid: sidx for sidx, sid in slides}
                    if want_id not in by_id:
                        return None, ("E_SLIDE_NOT_FOUND", f"Unknown slide_id: {want_id}")
                    return f"slide:{by_id[want_id]}", ""
                if want_idx is not None:
                    if want_idx >= len(slides):
                        return None, ("E_SLIDE_NOT_FOUND", f"Slide index out of range: {want_idx}")
                    return f"slide:{want_idx}", ""
            if want_id is not None:
                return f"slide_id:{want_id}", ""
            return f"slide:{want_idx}", ""
        return None, ("E_SCHEMA", f"Invalid slide locator: {value!r}")

    def _resolve_shape_loc_arg(
        self,
        doc: NativeDocument | None,
        value: Any,
        explicit_slide_loc: str | None = None,
    ) -> tuple[str | None, str | None, str | tuple[str, str]]:
        """Return ``(shape_loc_str, inferred_slide_loc_or_None, err)``."""
        if isinstance(value, bool):
            return None, None, ("E_SCHEMA", f"Invalid shape locator bool: {value!r}")
        if isinstance(value, int):
            if value <= 0 or value >= (1 << 32):
                return None, None, ("E_SCHEMA", f"Invalid shape_id: {value}")
            return str(value), None, ""
        if isinstance(value, str):
            s = value.strip()
            if s.startswith("shape_id:"):
                return s[9:], None, ""
            return s, None, ""
        if isinstance(value, Mapping):
            raw_sh = value.get("shape_id")
            if raw_sh is None:
                if "name" in value and value["name"] is not None:
                    return str(value["name"]), None, ""
                return None, None, ("E_SCHEMA", f"Invalid shape locator mapping: {value!r}")
            if isinstance(raw_sh, bool) or not isinstance(raw_sh, int) or raw_sh <= 0 or raw_sh >= (1 << 32):
                return None, None, ("E_SCHEMA", f"Invalid shape_id: {raw_sh!r}")
            has_sid = "slide_id" in value and value["slide_id"] is not None
            has_sidx = "slide_index" in value and value["slide_index"] is not None
            want_sid: int | None = None
            want_sidx: int | None = None
            if has_sid:
                rs = value["slide_id"]
                if isinstance(rs, bool) or not isinstance(rs, int) or rs <= 0 or rs >= (1 << 32):
                    return None, None, ("E_SCHEMA", f"Invalid slide_id in shape locator: {rs!r}")
                want_sid = rs
            if has_sidx:
                ri = value["slide_index"]
                if isinstance(ri, bool) or not isinstance(ri, int) or ri < 0:
                    return None, None, ("E_SCHEMA", f"Invalid slide_index in shape locator: {ri!r}")
                want_sidx = ri
            inferred_slide: str | None = None
            resolved_sid: int | None = None
            if doc is not None and (want_sid is not None or want_sidx is not None):
                slides = self._deck_slides_meta(doc)
                by_id = {sid: sidx for sidx, sid in slides}
                by_idx = {sidx: sid for sidx, sid in slides}
                if want_sid is not None and want_sidx is not None:
                    if want_sid not in by_id:
                        return None, None, ("E_SLIDE_NOT_FOUND", f"Unknown slide_id: {want_sid}")
                    if by_id[want_sid] != want_sidx:
                        return None, None, ("E_CONFLICT", f"Conflicting slide_id={want_sid} and slide_index={want_sidx}")
                    resolved_idx = want_sidx
                    resolved_sid = want_sid
                elif want_sid is not None:
                    if want_sid not in by_id:
                        return None, None, ("E_SLIDE_NOT_FOUND", f"Unknown slide_id: {want_sid}")
                    resolved_idx = by_id[want_sid]
                    resolved_sid = want_sid
                else:
                    assert want_sidx is not None
                    if want_sidx >= len(slides):
                        return None, None, ("E_SLIDE_NOT_FOUND", f"Slide index out of range: {want_sidx}")
                    resolved_idx = want_sidx
                    resolved_sid = by_idx.get(want_sidx)
                inferred_slide = f"slide:{resolved_idx}"
                if explicit_slide_loc is not None and explicit_slide_loc.startswith("slide:"):
                    if int(explicit_slide_loc[6:]) != resolved_idx:
                        return None, None, ("E_CONFLICT", f"Conflicting slide ({explicit_slide_loc}) vs shape slide ({inferred_slide})")
            if resolved_sid is not None:
                return f"{{shape_id:{raw_sh},slide_id:{resolved_sid}}}", inferred_slide, ""
            return str(raw_sh), inferred_slide, ""
        return None, None, ("E_SCHEMA", f"Invalid shape locator: {value!r}")

    def _resolve_sheet_loc_arg(
        self, value: Any, doc: NativeDocument | None = None
    ) -> tuple[str | None, str | tuple[str, str]]:
        if isinstance(value, bool):
            return None, ("E_SCHEMA", f"Invalid sheet locator bool: {value!r}")
        if isinstance(value, int):
            if value < 0:
                return None, ("E_SCHEMA", f"Negative sheet index: {value}")
            if doc is not None:
                refs = self._parse_workbook_sheet_refs(doc)
                if value >= len(refs):
                    return None, ("E_SHEET_NOT_FOUND", f"Sheet index out of range: {value}")
            return f"sheet:{value}", ""
        if isinstance(value, str):
            return value, ""
        if isinstance(value, Mapping):
            extra_keys = set(value.keys()) - {"sheet_id", "index", "name"}
            if extra_keys:
                return None, ("E_SCHEMA", f"Unknown sheet locator field(s): {sorted(extra_keys)}")
            has_id = "sheet_id" in value and value["sheet_id"] is not None
            has_name = "name" in value and value["name"] is not None
            has_idx = "index" in value and value["index"] is not None
            if not (has_id or has_name or has_idx):
                return None, ("E_SCHEMA", f"Invalid sheet locator mapping: {value!r}")
            want_id: int | None = None
            want_idx: int | None = None
            want_name: str | None = None
            if has_id:
                ri = value["sheet_id"]
                if isinstance(ri, bool) or not isinstance(ri, int) or ri <= 0 or ri >= (1 << 32):
                    return None, ("E_SCHEMA", f"Invalid sheet_id: {ri!r}")
                want_id = ri
            if has_idx:
                rx = value["index"]
                if isinstance(rx, bool) or not isinstance(rx, int) or rx < 0:
                    return None, ("E_SCHEMA", f"Invalid sheet index: {rx!r}")
                want_idx = rx
            if has_name:
                if not isinstance(value["name"], str):
                    return None, ("E_SCHEMA", f"Invalid sheet name: {value['name']!r}")
                want_name = value["name"]
            if doc is not None:
                refs = self._parse_workbook_sheet_refs(doc)
                if want_id is not None:
                    matches = [r for r in refs if r.get("sheet_id") == want_id]
                    if not matches:
                        return None, ("E_SHEET_NOT_FOUND", f"Unknown sheet_id: {want_id}")
                    if len(matches) > 1:
                        return None, ("E_AMBIGUOUS_TARGET", f"Duplicate sheet_id: {want_id}")
                    match = matches[0]
                    if want_idx is not None and match["index"] != want_idx:
                        return None, ("E_CONFLICT", f"Conflicting sheet_id={want_id} and index={want_idx}")
                    if want_name is not None and match["name"] != want_name:
                        return None, ("E_CONFLICT", f"Conflicting sheet_id={want_id} and name={want_name!r}")
                    return f"sheet:{match['index']}", ""
                if want_name is not None:
                    match = next((r for r in refs if r["name"] == want_name), None)
                    if match is None:
                        return None, ("E_SHEET_NOT_FOUND", f"Unknown sheet name: {want_name!r}")
                    if want_idx is not None and match["index"] != want_idx:
                        return None, ("E_CONFLICT", f"Conflicting name={want_name!r} and index={want_idx}")
                    return f"sheet:{match['index']}", ""
                if want_idx is not None:
                    if want_idx >= len(refs):
                        return None, ("E_SHEET_NOT_FOUND", f"Sheet index out of range: {want_idx}")
                    return f"sheet:{want_idx}", ""
            if want_name is not None:
                return want_name, ""
            if want_idx is not None:
                return f"sheet:{want_idx}", ""
            return f"sheet_id:{want_id}", ""
        return None, ("E_SCHEMA", f"Invalid sheet locator: {value!r}")

    def _register_media_bytes(
        self, data: bytes, doc: NativeDocument, tx: Any, custom_name: str | None = None
    ) -> tuple[str | None, str | tuple[str, str]]:
        if data[:8] == b"\x89PNG\r\n\x1a\n":
            ext = "png"
        elif data[:2] == b"\xff\xd8":
            ext = "jpg"
        elif data[:4] == b"GIF8":
            ext = "gif"
        elif b"<svg" in data[:512].lower():
            ext = "svg"
        else:
            ext = "png"
        reg_name = str(custom_name or f"img_{_sha256_bytes(data)[:16]}.{ext}")
        doc_type = next((v.doc_type for v in self._sessions.values() if v.doc is doc), "word")
        media_dir = {"word": "word/media/", "sheet": "xl/media/", "deck": "ppt/media/"}.get(doc_type, "word/media/")
        try:
            doc.exec(
                "package.resources.add_image_resource",
                {"data_base64": data, "name": reg_name},
                tx=tx,
                wire=True,
            )
        except OpenXmlError as exc:
            return None, _map_abi_error(exc.code, exc.detail)
        return f"{media_dir}{reg_name}", ""

    def _unwrap_image_source(
        self, raw: Any, doc: NativeDocument | None, tx: Any
    ) -> tuple[str | None, str | tuple[str, str]]:
        if isinstance(raw, str):
            if doc is not None and tx is not None and os.path.isfile(raw):
                try:
                    data = Path(raw).read_bytes()
                except OSError as exc:
                    return None, ("E_IO", f"Cannot read image file {raw!r}: {exc}")
                return self._register_media_bytes(data, doc, tx)
            return raw, ""
        if isinstance(raw, Mapping):
            if raw.get("resource_id"):
                return str(raw["resource_id"]), ""
            if raw.get("path"):
                p = str(raw["path"])
                if doc is not None and tx is not None and os.path.isfile(p):
                    try:
                        data = Path(p).read_bytes()
                    except OSError as exc:
                        return None, ("E_IO", f"Cannot read image file {p!r}: {exc}")
                    return self._register_media_bytes(data, doc, tx, raw.get("name"))
                return p, ""
            if raw.get("base64"):
                if doc is None or tx is None:
                    return "inline_base64", ""
                b64 = str(raw["base64"])
                try:
                    data = base64.b64decode(b64)
                except Exception as exc:
                    return None, ("E_SCHEMA", f"Invalid base64 image source: {exc}")
                return self._register_media_bytes(data, doc, tx, raw.get("name"))
            return None, ("E_SCHEMA", f"Unsupported image source mapping: {raw!r}")
        return None, ("E_SCHEMA", f"Invalid image source: {raw!r}")

    def _translate_legacy_op(
        self,
        op_name: str,
        args: Mapping[str, Any],
        doc: NativeDocument | None = None,
        tx: Any = None,
    ) -> tuple[str | None, dict[str, Any] | str | tuple[str, str]]:
        if op_name == "sheet.op:set_cells" or op_name == "sheet.set_cells":
            # Map dict {"A1": val} or range+values 2D array into sheet.cells.write_matrix.
            has_explicit_sheet = "sheet" in args or "sheet_locator" in args
            raw_sheet = args.get("sheet", args.get("sheet_locator", "sheet:0"))
            sheet_loc, serr = self._resolve_sheet_loc_arg(raw_sheet, doc)
            if sheet_loc is None:
                return None, serr
            raw_fd = args.get("formula_detection", "none")
            if not isinstance(raw_fd, str) or raw_fd.lower() not in ("none", "never", "prefix", "always"):
                return None, ("E_SCHEMA", f"Invalid formula_detection: {raw_fd!r}")
            fdetect = raw_fd.lower()
            detect_eq = fdetect in ("prefix", "always")
            if "range" in args and "values" in args:
                q_sheet, local_rng = _split_qualified_range(str(args["range"]))
                if q_sheet is not None:
                    q_loc, q_err = self._resolve_sheet_loc_arg({"name": q_sheet}, doc)
                    if q_loc is None:
                        return None, q_err
                    if has_explicit_sheet and q_loc != sheet_loc:
                        return None, ("E_CONFLICT", f"Conflicting sheet ({sheet_loc}) vs range qualifier ({q_sheet!r})")
                    sheet_loc = q_loc
                rng = _parse_range_ref(local_rng)
                vals = args["values"]
                if not rng:
                    return None, ("E_INVALID_RANGE_REF", f"Invalid range for set_cells: {args.get('range')!r}")
                if not isinstance(vals, (list, tuple)) or not vals:
                    return None, ("E_RANGE_SHAPE_MISMATCH", f"Empty values matrix for set_cells: {args.get('range')!r}")
                if any(not isinstance(r, (list, tuple)) or len(r) == 0 for r in vals):
                    return None, ("E_RANGE_SHAPE_MISMATCH", "Values matrix contains an empty row")
                r0, c0, r1, c1 = rng
                row_count = len(vals)
                col_count = max(len(r) for r in vals)
                if r0 + row_count > 1048576 or c0 + col_count > 16384:
                    return None, ("E_INVALID_RANGE_REF", f"Matrix extends past sheet boundary from {args.get('range')!r}")
                flat: list[Any] = []
                for row in vals:
                    for ci in range(col_count):
                        cell_v = row[ci] if ci < len(row) else None
                        if isinstance(cell_v, Mapping) and ("f" in cell_v or "formula" in cell_v):
                            raw_f = cell_v.get("f", cell_v.get("formula"))
                            if not isinstance(raw_f, str):
                                return None, ("E_FORMULA_PARSE_ERROR", f"Invalid formula object: {cell_v!r}")
                            expr = raw_f[1:].strip() if raw_f.startswith("=") else raw_f.strip()
                            if not expr or not _formula_parens_balanced(expr):
                                return None, ("E_FORMULA_PARSE_ERROR", f"Invalid formula: {raw_f!r}")
                            cell_v = {"kind": "FORMULA", "formula": expr}
                        elif detect_eq and isinstance(cell_v, str) and cell_v.startswith("="):
                            expr = cell_v[1:].strip()
                            if not expr or not _formula_parens_balanced(expr):
                                return None, ("E_FORMULA_PARSE_ERROR", f"Invalid formula: {cell_v!r}")
                            cell_v = {"kind": "FORMULA", "formula": expr}
                        flat.append(cell_v)
                return "sheet.cells.write_matrix", {
                    "sheet_locator": sheet_loc,
                    "cells": flat,
                    "start_row0": r0,
                    "start_col0": c0,
                    "row_count": row_count,
                    "col_count": col_count,
                    "exec_mode": "ATOMIC",
                }
            if "cells" in args and isinstance(args["cells"], Mapping):
                items: list[tuple[int, int, Any]] = []
                for ref, val in args["cells"].items():
                    rc = _parse_cell_ref(str(ref))
                    if not rc:
                        return None, ("E_INVALID_RANGE_REF", f"Invalid cell ref: {ref!r}")
                    if detect_eq and isinstance(val, str) and val.startswith("="):
                        expr = val[1:].strip()
                        if not expr or not _formula_parens_balanced(expr):
                            return None, ("E_FORMULA_PARSE_ERROR", f"Invalid formula: {val!r}")
                        val = {"kind": "FORMULA", "formula": expr}
                    items.append((rc[0], rc[1], val))
                if not items:
                    return "sheet.cells.write_matrix", {
                        "sheet_locator": sheet_loc,
                        "cells": [{"kind": "BLANK"}],
                        "start_row0": 0,
                        "start_col0": 0,
                        "row_count": 1,
                        "col_count": 1,
                        "exec_mode": "DRY_RUN",
                    }
                r0 = min(x[0] for x in items)
                c0 = min(x[1] for x in items)
                r1 = max(x[0] for x in items)
                c1 = max(x[1] for x in items)
                rows = r1 - r0 + 1
                cols = c1 - c0 + 1
                if rows * cols <= 10000 and len(items) == rows * cols:
                    grid: list[Any] = [None] * (rows * cols)
                    for rr, cc, vv in items:
                        grid[(rr - r0) * cols + (cc - c0)] = vv
                    return "sheet.cells.write_matrix", {
                        "sheet_locator": sheet_loc,
                        "cells": grid,
                        "start_row0": r0,
                        "start_col0": c0,
                        "row_count": rows,
                        "col_count": cols,
                        "exec_mode": "ATOMIC",
                    }
                return "__sparse_cells__", {"sheet_locator": sheet_loc, "items": items}
            return None, "set_cells requires 'cells' mapping or 'range'+'values'"

        mapped = dict(args)
        cat_meta = CATALOG_OPS.get(op_name)
        if cat_meta is not None and "action" in mapped:
            act_prop = cat_meta["params_schema"].get("properties", {}).get("action", {})
            act_enum = act_prop.get("enum")
            if act_enum:
                raw_act = mapped["action"]
                if not isinstance(raw_act, str) or raw_act not in act_enum:
                    return None, ("E_SCHEMA", f"Invalid action {raw_act!r} for {op_name}; expected one of {act_enum}")
        if op_name == "deck.op:add_chart" and isinstance(mapped.get("legend"), str):
            mapped["legend"] = {"position": mapped["legend"]}
        if op_name == "sheet.op:add_chart":
            if isinstance(mapped.get("legend"), Mapping):
                mapped["legend"] = str(mapped["legend"].get("position", "right"))
            if "series" in mapped:
                mapped["series"] = _normalize_chart_series(mapped["series"])
            if "secondary_series" in mapped:
                mapped["secondary_series"] = _normalize_chart_series(mapped["secondary_series"])
        if op_name == "sheet.op:set_style" and isinstance(mapped.get("style"), Mapping):
            mapped["style"] = _normalize_sheet_style(mapped["style"])
        if op_name == "sheet.op:add_conditional_format":
            if isinstance(mapped.get("kind"), str):
                mapped["kind"] = _CF_KIND_MAP.get(mapped["kind"], mapped["kind"])
            if isinstance(mapped.get("operator"), str):
                mapped["operator"] = _CF_OP_MAP.get(mapped["operator"], mapped["operator"])
            if isinstance(mapped.get("fill"), str) and mapped["fill"].startswith("#"):
                mapped["fill"] = mapped["fill"][1:]
        if op_name == "sheet.op:sort_range" and isinstance(mapped.get("keys"), list):
            new_keys: list[Any] = []
            for kitem in mapped["keys"]:
                if isinstance(kitem, Mapping):
                    nk = dict(kitem)
                    if "col_offset" in nk and not any(x in nk for x in ("column", "col", "key")):
                        off = nk.pop("col_offset")
                        if isinstance(off, bool) or not isinstance(off, int) or off < 0:
                            return None, ("E_SCHEMA", f"Invalid col_offset: {off!r}")
                        nk["column"] = str(off)
                    new_keys.append(nk)
                else:
                    new_keys.append(kitem)
            mapped["keys"] = new_keys
        if op_name == "sheet.op:inspect_objects" and isinstance(mapped.get("categories"), list):
            kept_cats = [str(c) for c in mapped["categories"] if str(c).lower() in _SUPPORTED_OBJECT_CATS]
            if kept_cats:
                mapped["categories"] = kept_cats
            else:
                mapped.pop("categories", None)
        if op_name == "sheet.op:protect_sheet":
            if "scope" in mapped:
                sc_val = mapped["scope"]
                if not isinstance(sc_val, str) or sc_val.lower() not in ("sheet", "workbook"):
                    return None, ("E_SCHEMA", f"Invalid scope for protect_sheet: {sc_val!r}")
                mapped["scope"] = sc_val.lower()
            if mapped.get("scope") == "workbook" and "sheet" in mapped:
                return None, ("E_SCHEMA", "Cannot combine scope='workbook' with sheet locator")
            if mapped.get("scope") == "sheet" and "lock_structure" in mapped:
                return None, ("E_SCHEMA", "lock_structure requires scope='workbook'")
        if op_name == "sheet.op:read_range":
            if "range" not in mapped or not isinstance(mapped.get("range"), str) or not mapped["range"].strip():
                return None, ("E_SCHEMA", "range is required for sheet.op:read_range")
        if op_name in ("sheet.op:add_sheet", "sheet.op:copy_sheet") and "position" in mapped:
            pv = mapped["position"]
            if isinstance(pv, bool):
                return None, ("E_SCHEMA", f"Invalid position: {pv!r}")
            if isinstance(pv, int):
                if pv < 0:
                    return None, ("E_SCHEMA", f"Negative sheet position: {pv}")
                mapped["position"] = str(pv)
        if op_name == "sheet.op:append_rows":
            col_key = "start_column" if "start_column" in mapped else ("start_col" if "start_col" in mapped else None)
            if col_key is not None:
                sc_raw = mapped.pop(col_key)
                if isinstance(sc_raw, bool):
                    return None, ("E_SCHEMA", f"Invalid {col_key}: {sc_raw!r}")
                if isinstance(sc_raw, str):
                    sc_s = sc_raw.strip()
                    if sc_s.isalpha():
                        mapped["start_col"] = _col_index(sc_s) + 1
                    elif sc_s.isdigit():
                        mapped["start_col"] = int(sc_s) if col_key == "start_column" else int(sc_s) + 1
                    else:
                        return None, ("E_SCHEMA", f"Invalid {col_key}: {sc_raw!r}")
                elif isinstance(sc_raw, int):
                    mapped["start_col"] = sc_raw
                else:
                    return None, ("E_SCHEMA", f"Invalid {col_key}: {sc_raw!r}")
        if op_name == "word.op:add_drawing":
            if isinstance(mapped.get("fill"), str) and mapped["fill"].startswith("#"):
                mapped["fill"] = mapped["fill"][1:]
        if op_name.startswith("word.op:") and isinstance(mapped.get("paragraph_format"), Mapping):
            pf = dict(mapped["paragraph_format"])
            if "tab_stops" in pf:
                ts_raw = pf["tab_stops"]
                if not isinstance(ts_raw, list):
                    return None, ("E_SCHEMA", "tab_stops must be a list")
                new_ts: list[dict[str, Any]] = []
                for stop in ts_raw:
                    if not isinstance(stop, Mapping):
                        return None, ("E_SCHEMA", f"Invalid tab stop: {stop!r}")
                    extra_ts = set(stop.keys()) - {"position_pt", "alignment", "leader"}
                    if extra_ts:
                        return None, ("E_SCHEMA", f"Unknown tab stop field(s): {sorted(extra_ts)}")
                    ns = dict(stop)
                    if "alignment" in ns:
                        al = ns["alignment"]
                        if not isinstance(al, str) or al.lower() not in ("left", "center", "right", "decimal", "bar"):
                            return None, ("E_SCHEMA", f"Invalid tab alignment: {al!r}")
                        ns["alignment"] = al.lower()
                    new_ts.append(ns)
                pf["tab_stops"] = new_ts
            mapped["paragraph_format"] = pf
        # Validate revision author contract on non-comment Word edits.
        if op_name.startswith("word.op:") and op_name not in ("word.op:add_comment", "word.op:manage_comments"):
            if "author" in mapped:
                auth = mapped["author"]
                if not isinstance(auth, str) or not auth or any(ord(c) < 0x20 or ord(c) == 0x7F for c in auth):
                    return None, ("E_SCHEMA", f"Invalid author: {auth!r}")
                if mapped.get("track_revisions") is not True:
                    return None, ("E_SCHEMA", "author requires track_revisions=True")
        has_explicit_sheet = "sheet_locator" in mapped or "sheet" in mapped
        resolved_sheet_loc: str | None = None
        for key in ("sheet_locator", "sheet"):
            if key in mapped:
                val, serr = self._resolve_sheet_loc_arg(mapped[key], doc)
                if val is None:
                    return None, serr
                mapped[key] = val
                resolved_sheet_loc = val
        if op_name.startswith("sheet.op:") or op_name.startswith("sheet."):
            for rkey in ("range", "cell", "source", "source_range", "target_range"):
                if rkey in mapped and isinstance(mapped[rkey], str) and "!" in mapped[rkey]:
                    q_sheet, local_rng = _split_qualified_range(mapped[rkey])
                    if q_sheet is not None:
                        q_loc, q_err = self._resolve_sheet_loc_arg({"name": q_sheet}, doc)
                        if q_loc is None:
                            return None, q_err
                        if has_explicit_sheet and resolved_sheet_loc is not None and q_loc != resolved_sheet_loc:
                            return None, ("E_CONFLICT", f"Conflicting sheet ({resolved_sheet_loc}) vs {rkey} qualifier ({q_sheet!r})")
                        resolved_sheet_loc = q_loc
                        mapped["sheet"] = q_loc
                        mapped[rkey] = local_rng
                        has_explicit_sheet = True
        if op_name == "word.op:inspect_styles":
            mapped.pop("resolve", None)
            mapped.pop("scope", None)
            if "target_locator" not in mapped or not mapped["target_locator"]:
                mapped["target_locator"] = "body"
        if op_name == "sheet.op:set_workbook_view":
            for akey in ("active_sheet", "active_sheet_locator"):
                if akey in mapped and mapped[akey] is not None and not isinstance(mapped[akey], str):
                    val, serr = self._resolve_sheet_loc_arg(mapped[akey], doc)
                    if val is None:
                        return None, serr
                    mapped[akey] = val
        if op_name == "deck.op:set_placeholder_text":
            for pkey in ("placeholder", "placeholder_locator"):
                if pkey in mapped and isinstance(mapped[pkey], Mapping):
                    pm = mapped[pkey]
                    mapped[pkey] = str(pm.get("role") or pm.get("type") or pm.get("name") or "")
        if op_name == "word.op:insert_table_columns":
            if "table_id" in mapped:
                mapped["table_locator"] = str(mapped.pop("table_id"))
            if "column" in mapped:
                cv = mapped.pop("column")
                mapped["insert_at_col0"] = int(cv) if isinstance(cv, int) else _col_index(str(cv))
            if "count" in mapped:
                mapped["col_count"] = int(mapped.pop("count"))
            else:
                mapped.setdefault("col_count", 1)
            if "values" in mapped and "initial_cell_texts" not in mapped:
                raw_vals = mapped.pop("values")
                if isinstance(raw_vals, list):
                    col_cnt = int(mapped.get("col_count", 1))
                    if col_cnt == 1 and len(raw_vals) > 1 and all(not isinstance(v, list) for v in raw_vals):
                        mapped["initial_cell_texts"] = [str(raw_vals[0])]
                    else:
                        mapped["initial_cell_texts"] = [str(v[0] if isinstance(v, list) and v else v) for v in raw_vals[:col_cnt]]
                else:
                    return None, ("E_SCHEMA", "values must be a list of strings")
        if op_name == "word.op:insert_table_rows":
            for bad_k in ("after_row", "before_row", "index"):
                if bad_k in mapped:
                    return None, ("E_SCHEMA", f"Unsupported row position key: {bad_k}")
            if "row" in mapped:
                rv = mapped["row"]
                if isinstance(rv, bool) or not isinstance(rv, int) or rv < 0:
                    return None, ("E_SCHEMA", f"Invalid row index: {rv!r}")
            if "count" in mapped:
                cv = mapped["count"]
                if isinstance(cv, bool) or not isinstance(cv, int) or cv < 1:
                    return None, ("E_SCHEMA", f"Invalid count: {cv!r}")
        explicit_slide_loc: str | None = None
        for key in ("slide_locator", "slide"):
            if key in mapped:
                val, serr = self._resolve_slide_loc_arg(doc, mapped[key])
                if val is None:
                    return None, serr
                mapped[key] = val
                explicit_slide_loc = val
        for key in ("shape_locator", "shape"):
            if key in mapped:
                raw_sh = mapped[key]
                if "shape_id" in mapped and isinstance(raw_sh, Mapping) and raw_sh.get("shape_id") != mapped.get("shape_id"):
                    return None, ("E_SCHEMA", "Conflicting direct shape_id and shape locator")
                sh_val, inf_slide, sh_err = self._resolve_shape_loc_arg(doc, raw_sh, explicit_slide_loc)
                if sh_val is None:
                    return None, sh_err
                mapped[key] = sh_val
                if inf_slide is not None and "slide" not in mapped and "slide_locator" not in mapped:
                    if op_name in _G.OP_BY_NAME:
                        req_rec = _G.RECORDS[_G.OPERATIONS[_G.OP_BY_NAME[op_name]]["request_type"]]
                        req_wires = {f["wire"] for f in req_rec["fields"]}
                        if "slide" in req_wires:
                            mapped["slide"] = inf_slide
                        elif "slide_locator" in req_wires:
                            mapped["slide_locator"] = inf_slide
        if op_name in ("word.op:add_image", "sheet.op:add_image", "deck.op:add_image", "deck.op:replace_image"):
            for skey in ("source", "fallback_source", "svg_source"):
                if skey in mapped and mapped[skey] is not None:
                    sval, serr = self._unwrap_image_source(mapped[skey], doc, tx)
                    if sval is None:
                        return None, serr
                    mapped[skey] = sval
        if op_name in ("word.op:replace_text", "word.op:format_text_range"):
            if op_name == "word.op:replace_text" and "max_replacements" in mapped:
                mr = mapped["max_replacements"]
                if isinstance(mr, bool) or not isinstance(mr, int) or mr < 1:
                    return None, ("E_SCHEMA", f"max_replacements must be >= 1, got {mr!r}")
            occ_err = _validate_text_occurrence(op_name, mapped)
            if occ_err is not None:
                return None, occ_err
            if isinstance(mapped.get("text_occurrence"), Mapping) and "match_case" in mapped:
                occ = dict(mapped["text_occurrence"])
                occ.setdefault("match_case", mapped.pop("match_case"))
                mapped["text_occurrence"] = occ
            # Translate scoped paragraph + text_occurrence (expected_count==1) into a
            # document-level occurrence so the single-boundary command contract holds.
            if (
                op_name == "word.op:replace_text"
                and "block_id" in mapped
                and isinstance(mapped.get("text_occurrence"), Mapping)
                and mapped.get("expected_count") == 1
                and doc is not None
            ):
                bid = str(mapped.pop("block_id"))
                mapped.pop("expected_count", None)
                occ = dict(mapped["text_occurrence"])
                needle = str(occ.get("text", ""))
                local_ord = int(occ.get("occurrence", 1))
                mcase = bool(occ.get("match_case", True))
                hkey = needle if mcase else needle.casefold()
                prior = 0
                found_bid = False
                local_hits = 0
                with doc.acquire_view() as vw:
                    paras, _, rp = self._project_word_text(vw)
                    try:
                        for pi, p in enumerate(paras):
                            if int(p.table_depth) > 0:
                                continue
                            pid = read_c_str(p.block_id) or f"p:{pi}"
                            ptxt = read_c_str(p.plain_text)
                            hay = ptxt if mcase else ptxt.casefold()
                            cnt = 0
                            pos = 0
                            while True:
                                idx = hay.find(hkey, pos)
                                if idx < 0:
                                    break
                                cnt += 1
                                pos = idx + len(hkey)
                            if pid == bid:
                                found_bid = True
                                local_hits = cnt
                                break
                            prior += cnt
                    finally:
                        if rp is not None:
                            self.core.lib.openxml_result_release(rp)
                if not found_bid or local_ord > local_hits:
                    return None, ("E_CONFLICT", f"Occurrence {local_ord} of {needle!r} not found in paragraph {bid}")
                occ["occurrence"] = prior + local_ord
                mapped["text_occurrence"] = occ
        if op_name in ("sheet.op:insert_columns", "sheet.op:delete_columns"):
            if "column" in mapped and isinstance(mapped["column"], str):
                col_s = mapped["column"].strip()
                if col_s.isalpha():
                    mapped["column"] = _col_index(col_s) + 1
        if op_name == "sheet.op:set_dimensions":
            if "row_heights" in mapped and isinstance(mapped["row_heights"], list):
                if mapped["row_heights"] and isinstance(mapped["row_heights"][0], Mapping):
                    max_r = max(int(it.get("row", 1)) for it in mapped["row_heights"])
                    arr = [0] * max(0, max_r)
                    for it in mapped["row_heights"]:
                        r_idx = int(it.get("row", 1)) - 1
                        if r_idx >= 0:
                            arr[r_idx] = int(round(float(it.get("height", 0)) * 12700.0))
                    mapped["row_heights"] = arr
            if "column_widths" in mapped and isinstance(mapped["column_widths"], list):
                if mapped["column_widths"] and isinstance(mapped["column_widths"][0], Mapping):
                    def _col_num(val: Any) -> int:
                        if isinstance(val, int):
                            return val
                        return _col_index(str(val)) + 1
                    max_c = max(_col_num(it.get("column", "A")) for it in mapped["column_widths"])
                    arr_c = [0] * max(0, max_c)
                    for it in mapped["column_widths"]:
                        c_idx = _col_num(it.get("column", "A")) - 1
                        if c_idx >= 0:
                            arr_c[c_idx] = int(round(float(it.get("width", 0)) * 66675.0))
                    mapped["column_widths"] = arr_c
        return op_name, mapped
