"""Project slides, shapes and slide text from the native render view."""

from __future__ import annotations

import ctypes
from typing import Any, Mapping

from . import _idl_generated as _G
from ._abi import OpenXmlError, read_c_str
from ._backend_support import (
    _deck_shape_type,
    _err_envelope,
    _decode_payload,
    _map_abi_error,
    _slice_items,
)


class _DeckProjection:
    # ------------------------------------------------------------------
    # Deck projections (pure native RenderView C ABI)
    # ------------------------------------------------------------------
    def deck_snapshot(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            slides: list[dict[str, Any]] = []
            try:
                with st.doc.acquire_view() as view:
                    res_p = ctypes.c_void_p()
                    err_p = ctypes.c_void_p()
                    rc = self.core.lib.openxml_view_project_deck_presentation(
                        view._require(), ctypes.byref(res_p), ctypes.byref(err_p)
                    )
                    self.core.raise_for_status(rc, err_p, "project_deck_presentation")
                    try:
                        pv = self.core.lib.openxml_result_as_deck_presentation(res_p).contents
                        slide_w = int(pv.slide_width_emu)
                        slide_h = int(pv.slide_height_emu)
                        slide_meta = [
                            (int(s.slide_index0), int(s.slide_id))
                            for s in _slice_items(pv.slides, _G.C_openxml_deck_render_slide_summary)
                        ]
                        layout_names = {
                            read_c_str(ly.layout_uri): read_c_str(ly.name)
                            for ly in _slice_items(pv.layouts, _G.C_openxml_deck_render_layout)
                        }
                    finally:
                        self.core.lib.openxml_result_release(res_p)

                    slide_filter = req.get("slides")
                    if slide_filter is not None:
                        if not isinstance(slide_filter, list):
                            return _err_envelope("E_SCHEMA", "'slides' filter must be a list")
                        by_id = {sid: sidx for sidx, sid in slide_meta}
                        by_idx = {sidx: sid for sidx, sid in slide_meta}
                        slide_indices: list[int] = []
                        for sel in slide_filter:
                            if isinstance(sel, bool):
                                return _err_envelope("E_SCHEMA", f"Invalid slide selector: {sel!r}")
                            if isinstance(sel, int):
                                if sel < 0:
                                    return _err_envelope("E_SCHEMA", f"Negative slide index: {sel}")
                                if sel not in by_idx:
                                    return _err_envelope("E_SLIDE_NOT_FOUND", f"Slide index {sel} not found")
                                slide_indices.append(sel)
                            elif isinstance(sel, Mapping):
                                has_id = "slide_id" in sel and sel["slide_id"] is not None
                                has_idx = "index" in sel and sel["index"] is not None
                                if not has_id and not has_idx:
                                    return _err_envelope("E_SCHEMA", f"Invalid slide selector: {sel!r}")
                                wid = widx = None
                                if has_id:
                                    ri = sel["slide_id"]
                                    if isinstance(ri, bool) or not isinstance(ri, int) or ri <= 0 or ri >= (1 << 32):
                                        return _err_envelope("E_SCHEMA", f"Invalid slide_id: {ri!r}")
                                    wid = ri
                                if has_idx:
                                    rx = sel["index"]
                                    if isinstance(rx, bool) or not isinstance(rx, int) or rx < 0:
                                        return _err_envelope("E_SCHEMA", f"Invalid slide index: {rx!r}")
                                    widx = rx
                                if wid is not None and widx is not None:
                                    if wid not in by_id:
                                        return _err_envelope("E_SLIDE_NOT_FOUND", f"Slide id={wid} not found")
                                    if by_id[wid] != widx:
                                        return _err_envelope("E_CONFLICT", f"Conflicting slide_id={wid} and index={widx}")
                                    slide_indices.append(widx)
                                elif wid is not None:
                                    if wid not in by_id:
                                        return _err_envelope("E_SLIDE_NOT_FOUND", f"Slide id={wid} not found")
                                    slide_indices.append(by_id[wid])
                                else:
                                    assert widx is not None
                                    if widx not in by_idx:
                                        return _err_envelope("E_SLIDE_NOT_FOUND", f"Slide index {widx} not found")
                                    slide_indices.append(widx)
                            else:
                                return _err_envelope("E_SCHEMA", f"Invalid slide selector: {sel!r}")
                    else:
                        slide_indices = [sidx for sidx, _ in slide_meta]

                    for s_idx in slide_indices:
                        q = _G.C_openxml_deck_render_query()
                        q.hdr.struct_size = ctypes.sizeof(q)
                        q.slide_index0 = s_idx
                        q.include_tables = 1
                        q.include_charts = 1
                        q.include_resources = 1
                        q.include_notes = 1
                        q.present_bits[0] = (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5)
                        res_s = ctypes.c_void_p()
                        rc_s = self.core.lib.openxml_view_project_deck_slide(
                            view._require(), ctypes.byref(q), ctypes.byref(res_s), ctypes.byref(err_p)
                        )
                        self.core.raise_for_status(rc_s, err_p, "project_deck_slide")
                        try:
                            sv = self.core.lib.openxml_result_as_deck_slide(res_s).contents
                            paras = _slice_items(sv.paragraphs, _G.C_openxml_deck_render_paragraph)
                            runs = _slice_items(sv.runs, _G.C_openxml_deck_render_run)
                            dtables = _slice_items(sv.tables, _G.C_openxml_deck_render_table)
                            dtcells = _slice_items(sv.table_cells, _G.C_openxml_deck_render_table_cell)
                            by_id: dict[int, dict[str, Any]] = {}
                            roots: list[dict[str, Any]] = []
                            for sh in _slice_items(sv.shapes, _G.C_openxml_deck_render_shape):
                                sh_id = int(sh.id)
                                sh_name = read_c_str(sh.name)
                                p_start = int(sh.first_paragraph)
                                p_cnt = int(sh.paragraph_count)
                                sh_paras: list[str] = []
                                for pi in range(p_cnt):
                                    if p_start + pi >= len(paras):
                                        break
                                    dp = paras[p_start + pi]
                                    r_start = int(dp.first_run)
                                    r_cnt = int(dp.run_count)
                                    sh_paras.append(
                                        "".join(
                                            read_c_str(runs[r_start + ri].text)
                                            for ri in range(r_cnt)
                                            if r_start + ri < len(runs)
                                        )
                                    )
                                ph_type = read_c_str(sh.placeholder_type)
                                tbl_obj = None
                                t_idx = int(sh.table_index)
                                if int(sh.kind) == 4 and 0 <= t_idx < len(dtables):
                                    dt = dtables[t_idx]
                                    rcnt = int(dt.row_count)
                                    ccnt = int(dt.col_count)
                                    c_off = int(dt.first_cell)
                                    c_len = int(dt.cell_count)
                                    grid: list[list[str]] = [["" for _ in range(ccnt)] for _ in range(rcnt)]
                                    for ci in range(c_len):
                                        if c_off + ci >= len(dtcells):
                                            break
                                        tc = dtcells[c_off + ci]
                                        rr, cc = int(tc.row0), int(tc.col0)
                                        if 0 <= rr < rcnt and 0 <= cc < ccnt:
                                            grid[rr][cc] = read_c_str(tc.text)
                                    tbl_obj = {"rows": rcnt, "columns": ccnt, "cells": grid}
                                pgid = int(sh.parent_shape_id) if sh.parent_shape_id else None
                                sh_dict: dict[str, Any] = {
                                    "shape_id": sh_id,
                                    "name": sh_name,
                                    "type": _deck_shape_type(int(sh.kind), sh_name),
                                    "text": sh_paras,
                                    "plain_text": "\n".join(sh_paras),
                                    "children": [],
                                    "bounds": {
                                        "x": int(sh.x_emu),
                                        "y": int(sh.y_emu),
                                        "w": int(sh.cx_emu),
                                        "h": int(sh.cy_emu),
                                        "left_emu": int(sh.x_emu),
                                        "top_emu": int(sh.y_emu),
                                        "width_emu": int(sh.cx_emu),
                                        "height_emu": int(sh.cy_emu),
                                    },
                                    "rotation_deg": int(sh.rotation_60k) / 60000.0,
                                    "flip_h": bool(sh.flip_h),
                                    "flip_v": bool(sh.flip_v),
                                    "placeholder": {"role": ph_type, "idx": int(sh.placeholder_idx)} if ph_type else None,
                                    "table": tbl_obj,
                                    "parent_group_id": pgid,
                                }
                                by_id[sh_id] = sh_dict
                                if pgid is not None and pgid in by_id:
                                    by_id[pgid]["children"].append(sh_dict)
                                else:
                                    roots.append(sh_dict)
                            ly_uri = read_c_str(sv.layout_uri)
                            ly_name = layout_names.get(ly_uri, "")
                            notes_txt = read_c_str(sv.notes)
                            slides.append(
                                {
                                    "index": int(sv.slide_index0),
                                    "slide_id": int(sv.slide_id),
                                    "name": read_c_str(sv.name),
                                    "hidden": bool(sv.hidden),
                                    "notes": notes_txt,
                                    "has_notes": bool(notes_txt),
                                    "layout": {"name": ly_name, "uri": ly_uri} if ly_name or ly_uri else "",
                                    "shapes": roots,
                                }
                            )
                        finally:
                            self.core.lib.openxml_result_release(res_s)
            except OpenXmlError as exc:
                ag, msg = _map_abi_error(exc.code, exc.detail)
                return _err_envelope(ag, msg)
            preset = ""
            if (slide_w, slide_h) == (12192000, 6858000):
                preset = "widescreen_16x9"
            elif (slide_w, slide_h) == (9144000, 6858000):
                preset = "standard_4x3"
            elif (slide_w, slide_h) == (9144000, 5143500):
                preset = "on_screen_16x9"
            return {
                "status": "ok",
                "document_version": st.version(),
                "slide_size": {"width_emu": slide_w, "height_emu": slide_h, "preset": preset},
                "slides": slides,
            }
