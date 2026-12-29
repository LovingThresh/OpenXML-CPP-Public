"""Read spreadsheet comments and project sheets, cells and ranges."""

from __future__ import annotations

import ctypes
from typing import Any, Mapping

from . import _idl_generated as _G
from ._abi import ERR_STALE_LOCATOR, OK, OpenXmlError, c_str, read_c_str
from ._native import NativeDocument, ReadView
from ._backend_support import (
    _parse_cached_scalar,
    _xml_local,
    _read_xml_part,
    _fmt_number,
    _cell_ref,
    _parse_range_ref,
    _unpack_tr_err,
    _split_qualified_range,
    _err_envelope,
    _decode_payload,
    _map_abi_error,
    _slice_items,
)


def _read_sheet_notes(doc: NativeDocument, sheet_loc: str | None = None) -> dict[str, Any]:
    notes: list[dict[str, Any]] = []
    try:
        res = doc.query("package.inspect.list_parts", {}, wire=True)
        raw_parts = res.get("parts") or () if isinstance(res, dict) else ()
    except Exception:
        raw_parts = ()
    for p in raw_parts:
        uri = str(p.get("uri", p) if isinstance(p, Mapping) else p).lstrip("/")
        if not (uri.lower().startswith("xl/comments") and uri.lower().endswith(".xml")):
            continue
        root = _read_xml_part(doc, uri)
        if root is None:
            continue
        authors: list[str] = []
        for el in root.iter():
            if _xml_local(el.tag) == "author" and el.text is not None:
                authors.append(el.text)
        for el in root.iter():
            if _xml_local(el.tag) != "comment":
                continue
            ref = el.get("ref", "")
            aidx = el.get("authorId", "")
            author = authors[int(aidx)] if aidx.isdigit() and int(aidx) < len(authors) else ""
            txt = "".join(sub.text for sub in el.iter() if _xml_local(sub.tag) == "t" and sub.text)
            notes.append({"cell": ref, "author": author, "text": txt, "visible": False})
    return {"count": len(notes), "notes": notes}


def _read_sheet_threaded_comments(doc: NativeDocument, sheet_loc: str | None = None) -> dict[str, Any]:
    comments: list[dict[str, Any]] = []
    try:
        res = doc.query("package.inspect.list_parts", {}, wire=True)
        raw_parts = res.get("parts") or () if isinstance(res, dict) else ()
    except Exception:
        raw_parts = ()
    for p in raw_parts:
        uri = str(p.get("uri", p) if isinstance(p, Mapping) else p).lstrip("/")
        if not ("threadedcomments" in uri.lower() and uri.lower().endswith(".xml")):
            continue
        root = _read_xml_part(doc, uri)
        if root is None:
            continue
        for el in root.iter():
            if _xml_local(el.tag) != "threadedComment":
                continue
            cid = el.get("id", "")
            ref = el.get("ref", "")
            done = el.get("done", "0") in ("1", "true", "True")
            parent_id = el.get("parentId", "")
            txt = "".join(sub.text for sub in el.iter() if _xml_local(sub.tag) == "text" and sub.text)
            comments.append(
                {
                    "id": cid,
                    "comment_id": cid,
                    "cell": ref,
                    "parent_comment_id": parent_id,
                    "text": txt,
                    "done": done,
                }
            )
    return {"count": len(comments), "comments": comments}


class _SheetProjection:
    # ------------------------------------------------------------------
    # Sheet projections (pure native RenderView C ABI)
    # ------------------------------------------------------------------
    def _project_sheet(
        self,
        view: ReadView,
        sheet_locator: str,
        *,
        window: tuple[int, int, int, int] | None = None,
    ) -> dict[str, Any]:
        keep: list[Any] = []
        q = _G.C_openxml_sheet_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        q.sheet_locator = c_str(sheet_locator, keep)
        bits = 1 << 0
        if window is not None:
            r0, c0, r1, c1 = window
            q.start_row0 = r0
            q.max_rows = max(1, r1 - r0 + 1)
            q.start_col0 = c0
            q.max_cols = max(1, c1 - c0 + 1)
            bits |= (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4)
        q.present_bits[0] = bits
        res_v = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self.core.lib.openxml_view_project_sheet_values(
            view._require(), ctypes.byref(q), ctypes.byref(res_v), ctypes.byref(err_p)
        )
        self.core.raise_for_status(rc, err_p, "project_sheet_values")
        res_l = ctypes.c_void_p()
        rc_l = self.core.lib.openxml_view_project_sheet_layout(
            view._require(), ctypes.byref(q), ctypes.byref(res_l), ctypes.byref(err_p)
        )
        if rc_l != OK and err_p.value:
            self.core.lib.openxml_error_release(err_p)
            res_l = ctypes.c_void_p()
        try:
            vv = self.core.lib.openxml_result_as_sheet_values(res_v).contents
            sname = read_c_str(vv.sheet_name)
            ck = _G.ENUMS["CellValueKind"]
            flat_cells: list[dict[str, Any]] = []
            for cell in _slice_items(vv.cells, _G.C_openxml_sheet_render_cell):
                r0 = int(cell.cell_row0)
                c0 = int(cell.cell_col0)
                k = int(cell.kind)
                raw_txt = read_c_str(cell.text)
                formula_str = read_c_str(cell.formula)
                if k == ck["NUMBER"]:
                    val, disp = _fmt_number(float(cell.number_value))
                    ctype = "number"
                elif k == ck["BOOL"]:
                    val = bool(cell.bool_value)
                    disp = "TRUE" if val else "FALSE"
                    ctype = "bool"
                elif k == ck["TEXT"]:
                    val = raw_txt
                    disp = raw_txt
                    ctype = "string"
                elif k == ck["FORMULA"]:
                    val = _parse_cached_scalar(raw_txt)
                    disp = raw_txt
                    ctype = "formula"
                elif k == ck["ERROR"]:
                    val = raw_txt
                    disp = raw_txt
                    ctype = "error"
                else:
                    val = None
                    disp = ""
                    ctype = "empty"
                flat_cells.append(
                    {
                        "sheet": sname,
                        "address": _cell_ref(r0, c0),
                        "row": r0,
                        "column": c0,
                        "type": ctype,
                        "value": val,
                        "display_text": disp,
                        "formula": ("=" + formula_str if formula_str and not formula_str.startswith("=") else formula_str),
                        "cached_value": (
                            {"cached": raw_txt != "", "stale": raw_txt == "", "value": raw_txt}
                            if formula_str
                            else None
                        ),
                        "style_id": int(cell.style_xf_id),
                    }
                )
            merges: list[str] = []
            sheet_idx = 0
            if res_l.value:
                lv = self.core.lib.openxml_result_as_sheet_layout(res_l).contents
                sheet_idx = int(lv.sheet_index)
                for mr in _slice_items(lv.merges, _G.C_openxml_sheet_render_merge_range):
                    r0, c0 = int(mr.start_row0), int(mr.start_col0)
                    r1, c1 = r0 + int(mr.row_count) - 1, c0 + int(mr.col_count) - 1
                    merges.append(f"{_cell_ref(r0, c0)}:{_cell_ref(r1, c1)}")
            return {
                "index": sheet_idx,
                "name": sname,
                "cells": flat_cells,
                "merges": merges,
                "visibility": "visible",
            }
        finally:
            self.core.lib.openxml_result_release(res_v)
            if res_l.value:
                self.core.lib.openxml_result_release(res_l)

    def sheet_snapshot(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            sheet_id_map = {row["name"]: row["sheet_id"] for row in self._parse_workbook_sheet_refs(st.doc)}
            sheets: list[dict[str, Any]] = []
            all_cells: list[dict[str, Any]] = []
            with st.doc.acquire_view() as view:
                idx = 0
                while idx < 256:
                    try:
                        s_dict = self._project_sheet(view, f"sheet:{idx}")
                        sname = s_dict["name"]
                        scells = s_dict.pop("cells")
                        all_cells.extend(scells)
                        non_empty = [c for c in scells if c.get("type") != "empty"]
                        s_dict["values"] = {c["address"]: c["display_text"] for c in non_empty}
                        if non_empty:
                            mr0 = min(int(c["row"]) for c in non_empty)
                            mc0 = min(int(c["column"]) for c in non_empty)
                            mr1 = max(int(c["row"]) for c in non_empty)
                            mc1 = max(int(c["column"]) for c in non_empty)
                            s_dict["used_range"] = {
                                "range": f"{_cell_ref(mr0, mc0)}:{_cell_ref(mr1, mc1)}",
                                "row_count": mr1 - mr0 + 1,
                                "col_count": mc1 - mc0 + 1,
                            }
                        else:
                            s_dict["used_range"] = None
                        if sname in sheet_id_map:
                            s_dict["sheet_id"] = sheet_id_map[sname]
                        sheets.append(s_dict)
                        idx += 1
                    except OpenXmlError as exc:
                        if exc.code == ERR_STALE_LOCATOR:
                            break
                        raise
            return {
                "status": "ok",
                "document_version": st.version(),
                "revision": st.version(),
                "sheets": sheets,
                "cells": all_cells,
                "tables": [],
                "defined_names": [],
                "regions": [],
            }

    def sheet_read_range(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            has_explicit_sheet = "sheet" in req and req["sheet"] is not None
            sheet_loc, serr = self._resolve_sheet_loc_arg(req.get("sheet", "sheet:0"), st.doc)
            if sheet_loc is None:
                ecode, emsg = _unpack_tr_err(serr)
                return _err_envelope(ecode, emsg)
            rng_str = str(req.get("range", "A1"))
            q_sheet, local_rng = _split_qualified_range(rng_str)
            if q_sheet is not None:
                q_loc, q_err = self._resolve_sheet_loc_arg({"name": q_sheet}, st.doc)
                if q_loc is None:
                    ecode, emsg = _unpack_tr_err(q_err)
                    return _err_envelope(ecode, emsg)
                if has_explicit_sheet and q_loc != sheet_loc:
                    return _err_envelope("E_CONFLICT", f"Conflicting sheet ({sheet_loc}) vs range qualifier ({q_sheet!r})")
                sheet_loc = q_loc
                rng_str = local_rng
            parsed = _parse_range_ref(rng_str)
            if parsed is None:
                return _err_envelope("E_INVALID_RANGE_REF", f"Invalid range: {rng_str!r}")
            r0, c0, r1, c1 = parsed
            try:
                with st.doc.acquire_view() as view:
                    proj = self._project_sheet(view, sheet_loc, window=(r0, c0, r1, c1))
                by_coord = {(c["row"], c["column"]): c for c in proj["cells"]}
                out_cells: list[dict[str, Any]] = []
                for r in range(r0, r1 + 1):
                    for c in range(c0, c1 + 1):
                        if (r, c) in by_coord:
                            out_cells.append(by_coord[(r, c)])
                        else:
                            out_cells.append(
                                {
                                    "sheet": proj["name"],
                                    "address": _cell_ref(r, c),
                                    "row": r,
                                    "column": c,
                                    "type": "empty",
                                    "value": None,
                                    "display_text": "",
                                    "formula": "",
                                    "cached_value": None,
                                    "style_id": None,
                                }
                            )
                return {
                    "status": "ok",
                    "document_version": st.version(),
                    "revision": st.version(),
                    "sheet": proj["name"],
                    "range": rng_str,
                    "cells": out_cells,
                }
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return _err_envelope(ag, msg)
