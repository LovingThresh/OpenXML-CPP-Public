"""Capture pre-edit identities and populate operation receipts."""

from __future__ import annotations

import ctypes
import re
from typing import Any, Mapping
from xml.etree import ElementTree as ET

from . import _idl_generated as _G
from ._catalog_data import CATALOG_OPS
from ._abi import OK, read_c_str
from ._native import NativeDocument
from ._backend_support import (
    _W_NS,
    _xml_local,
    _xml_ns,
    _WORD_CREATE_PARA_OPS,
    _WORD_CREATE_TABLE_OPS,
    _DECK_CREATE_SLIDE_OPS,
    _DECK_CREATE_SHAPE_OPS,
    _SHEET_CREATE_OPS,
    _RESOURCE_CREATE_OPS,
    _sha256_bytes,
    _slice_items,
    _SessionState,
)
from ._backend_word import _read_word_comments
from ._backend_sheet import _read_sheet_notes, _read_sheet_threaded_comments


class _OperationReceipts:
    def _shape_receipt(
        self,
        op_name: str,
        meta: Mapping[str, Any],
        raw_args: Mapping[str, Any],
        args: Mapping[str, Any],
        revision: int,
        changed: int,
    ) -> dict[str, Any]:
        leg = meta.get("legacy_name") or op_name
        cat = CATALOG_OPS.get(leg)
        if not cat:
            return {"revision": revision, "changed": changed, "created_ids": []}
        props = cat["result_schema"].get("properties", {})
        out: dict[str, Any] = {}
        if "revision" in props:
            out["revision"] = str(revision) if leg == "package.op:set_core_properties" else revision
        if "changed" in props:
            out["changed"] = changed
        if "created_ids" in props:
            out["created_ids"] = []
        if "created" in props:
            out["created"] = {}
        if "replaced_count" in props:
            out["replaced_count"] = changed
        if "formatted_count" in props:
            out["formatted_count"] = changed
        if "deleted_count" in props:
            out["deleted_count"] = changed
        if "moved_count" in props:
            out["moved_count"] = changed
        if "affected_range" in props:
            out["affected_range"] = str(raw_args.get("range", raw_args.get("cell", args.get("range", ""))))
        if "affected_block_ids" in props:
            out["affected_block_ids"] = []
        if leg == "word.op:add_watermark":
            out["kind"] = str(raw_args.get("kind", "text"))
            if "text" in raw_args:
                out["text"] = str(raw_args["text"])
        elif leg == "word.op:define_style":
            out["style_id"] = str(raw_args.get("style_id", ""))
            out["kind"] = str(raw_args.get("kind", "paragraph"))
        elif leg == "word.op:set_header_footer":
            out["updated_header"] = bool(raw_args.get("header") is not None)
            out["updated_footer"] = bool(raw_args.get("footer") is not None)
        elif leg == "word.op:fill_content_control":
            out["updated"] = bool(changed > 0)
            out["updated_count"] = changed
        elif leg == "sheet.op:protect_sheet":
            out["scope"] = str(raw_args.get("scope", "sheet"))
            if "sheet" in raw_args:
                out["sheet"] = str(raw_args["sheet"])
            out["protected"] = str(raw_args.get("action", "protect")) != "unprotect"
        elif leg == "sheet.op:add_conditional_format":
            out["cf_id"] = f"cf_{max(1, int(changed))}"
            out["range"] = str(raw_args.get("range", ""))
        elif leg == "sheet.op:add_data_validation" and raw_args.get("audit") is not True:
            out["validation_id"] = f"dv_{max(1, int(changed))}"
        elif leg == "sheet.op:sort_range":
            out["sheet"] = str(raw_args.get("sheet", "Sheet1"))
            out["sorted_range"] = str(raw_args.get("range", ""))
        elif leg == "sheet.op:manage_notes":
            act = str(raw_args.get("action", "set")).lower()
            out["cell"] = str(raw_args.get("cell", ""))
            out["author"] = str(raw_args.get("author", ""))
            out["text"] = str(raw_args.get("text", ""))
            out["visible"] = bool(raw_args.get("visible", False))
            if act in ("set", "upsert", "update"):
                out["updated"] = True
                out["added"] = True
            elif act == "delete":
                out["deleted"] = bool(changed > 0)
        elif leg == "sheet.op:manage_threaded_comments":
            act = str(raw_args.get("action", "add")).lower()
            out["done"] = bool(raw_args.get("done", False))
            if act in ("add", "reply"):
                out["comment_id"] = ""
        elif leg == "sheet.op:set_sheet_properties":
            out["tab_color"] = raw_args.get("tab_color")
            out["visibility"] = str(raw_args.get("visibility", "visible"))
        elif leg == "deck.op:set_list_style":
            out["scheme"] = str(raw_args.get("scheme", ""))
        elif leg == "deck.op:set_shape_text":
            out["appended"] = bool(raw_args.get("append", False))
        elif leg == "deck.op:delete_shape":
            out["deleted"] = True
        elif leg == "sheet.op:bind_table_data":
            out["row_count"] = len(raw_args.get("rows") or ())
        elif leg == "word.op:add_drawing":
            out["kind"] = str(raw_args.get("kind", "shape"))
        elif leg == "word.op:add_page_break":
            out["kind"] = str(raw_args.get("kind", "page"))
        elif leg == "word.op:add_content_control":
            out["kind"] = str(raw_args.get("kind", "plain_text"))
        elif leg == "word.op:add_list":
            out["num_id"] = int(changed)
            out["abstract_num_id"] = int(changed)
        elif leg == "word.op:fill_template":
            expanded = sum(len(v) for v in (raw_args.get("tables") or {}).values() if isinstance(v, list)) if changed > 0 else 0
            out.update({"filled_keys": [], "unused_keys": [], "total_replacements": changed, "tables_processed": len(raw_args.get("tables") or ()) if expanded else 0, "table_rows_expanded": expanded})
        elif leg == "sheet.op:fill_template":
            out.update({"sheets_processed": 1, "scalar_cells_replaced": changed, "table_rows_expanded": 0, "unresolved_tags": []})
        elif leg == "deck.op:fill_template":
            out.update({"slides_created": 0, "slides_updated": changed, "slides": [], "replaced_count": changed, "filled_keys": [], "unused_keys": [], "unmatched_tokens": []})
        elif leg == "sheet.op:calculate":
            out.update({"cache_status": "unknown", "diagnostics": [], "values": {}, "evaluated_count": changed, "cached_count": 0, "persisted_count": 0, "diagnostic_count": 0})
        elif leg == "word.op:manage_revisions":
            if raw_args.get("action") == "list":
                out.update({"count": 0, "revisions": []})
            else:
                out["processed_count"] = int(changed)
        elif leg == "word.op:manage_comments":
            act = str(raw_args.get("action", "")).lower()
            if act == "list":
                out.update({"count": 0, "comments": []})
            elif act in ("resolve", "set_done"):
                out["done"] = bool(raw_args.get("done", True))
            elif act == "delete":
                out["deleted"] = bool(changed > 0)
            elif act == "edit":
                out["updated"] = bool(changed > 0)
        elif leg == "package.op:write_part_xml":
            out["sha256"] = _sha256_bytes(str(raw_args.get("xml", "")).encode("utf-8"))
        elif leg == "word.op:insert_table_rows":
            cnt = int(raw_args.get("count", 1))
            if "row" in raw_args and raw_args["row"] is not None:
                start_r = int(raw_args["row"])
            else:
                # Default to end of table (total rows before insert = current? We'll infer via doc in caller).
                start_r = int(raw_args.get("_default_row", 0))
            out["inserted_indices"] = list(range(start_r, start_r + cnt))
        elif leg == "word.op:manage_hyperlinks" and raw_args.get("action") == "list":
            out.update({"count": 0, "hyperlinks": []})
        elif leg == "word.op:manage_custom_xml" and raw_args.get("action") == "list":
            out.update({"count": 0, "parts": []})
        elif leg == "sheet.op:manage_notes" and raw_args.get("action") == "list":
            out.update({"count": 0, "notes": []})
        elif leg == "sheet.op:manage_threaded_comments" and raw_args.get("action") == "list":
            out.update({"count": 0, "comments": []})
        elif leg == "sheet.op:add_data_validation" and raw_args.get("audit") is True:
            out.update({"rules_checked": 0, "cells_checked": 0, "valid": True, "violations": []})
        elif leg == "deck.op:manage_comments" and raw_args.get("action") == "list":
            out.update({"count": 0, "comments": []})
        return out

    def _resolve_deck_target_slides(
        self,
        op_records: list[tuple[int, str, dict[str, Any]]],
        slide_ids: list[int],
        slide_index_by_id: dict[int, int],
    ) -> list[int] | None:
        """Return deduplicated target slide indices when every shape op names a slide, else None."""
        targets: list[int] = []
        seen: set[int] = set()
        for _, op_key, op_args in op_records:
            if op_key not in _DECK_CREATE_SHAPE_OPS:
                continue
            sel = op_args.get("slide")
            idx: int | None = None
            if isinstance(sel, Mapping):
                if "slide_id" in sel and sel["slide_id"] is not None:
                    idx = slide_index_by_id.get(int(sel["slide_id"]))
                elif "index" in sel and sel["index"] is not None:
                    raw_i = int(sel["index"])
                    if 0 <= raw_i < len(slide_ids):
                        idx = raw_i
            elif isinstance(sel, int) and not isinstance(sel, bool):
                if 0 <= sel < len(slide_ids):
                    idx = sel
            if idx is None:
                return None
            if idx not in seen:
                seen.add(idx)
                targets.append(idx)
        return targets

    def _capture_domain_ids(
        self,
        doc: NativeDocument,
        doc_type: str,
        *,
        st: _SessionState | None = None,
        need_word_paras: bool = True,
        need_word_para_texts: bool = True,
        need_word_tables: bool = True,
        need_word_comments: bool = True,
        need_deck_slides: bool = True,
        need_deck_shapes: bool = True,
        deck_target_slides: list[int] | None = None,
        need_sheets: bool = True,
        need_sheet_threads: bool = True,
    ) -> dict[str, Any]:
        snap: dict[str, Any] = {}
        try:
            if doc_type == "word":
                if need_word_paras or need_word_para_texts or need_word_tables:
                    with doc.acquire_view() as view:
                        if need_word_paras or need_word_para_texts:
                            paras, _, res_p = self._project_word_text(view)
                            try:
                                if need_word_paras:
                                    snap["word_paras"] = [
                                        read_c_str(p.block_id) or f"p:{i}"
                                        for i, p in enumerate(paras)
                                        if int(p.table_depth) == 0 and int(p.textbox_depth) == 0
                                    ]
                                if need_word_para_texts:
                                    snap["word_para_texts"] = {
                                        read_c_str(p.block_id) or f"p:{i}": read_c_str(p.plain_text)
                                        for i, p in enumerate(paras)
                                        if int(p.table_depth) == 0 and int(p.textbox_depth) == 0
                                    }
                            finally:
                                if res_p is not None:
                                    self.core.lib.openxml_result_release(res_p)
                        if need_word_tables:
                            tables, _, _, res_t = self._project_word_tables(view)
                            try:
                                top_t = 0
                                w_tables: list[str] = []
                                for t in tables:
                                    if int(t.nesting_depth) == 0:
                                        top_t += 1
                                        w_tables.append(f"T{top_t}")
                                snap["word_tables"] = w_tables
                            finally:
                                if res_t is not None:
                                    self.core.lib.openxml_result_release(res_t)
                if need_word_comments:
                    snap["word_comments"] = [c["id"] for c in _read_word_comments(doc)["comments"]]
            elif doc_type == "deck":
                if not need_deck_slides and not need_deck_shapes:
                    return snap
                cur_rev = doc.revision
                slide_ids: list[int] | None = None
                slide_indices: list[int] | None = None
                slide_index_by_id: dict[int, int] = {}
                if (
                    st is not None
                    and st.deck_cached_rev == cur_rev
                    and st.deck_slide_ids is not None
                ):
                    slide_ids = list(st.deck_slide_ids)
                    slide_index_by_id = dict(st.deck_slide_index_by_id)
                    slide_indices = list(range(len(slide_ids)))
                else:
                    with doc.acquire_view() as view:
                        res_p = ctypes.c_void_p()
                        err_p = ctypes.c_void_p()
                        rc = self.core.lib.openxml_view_project_deck_presentation(
                            view._require(), ctypes.byref(res_p), ctypes.byref(err_p)
                        )
                        if rc == OK and res_p.value:
                            try:
                                pv = self.core.lib.openxml_result_as_deck_presentation(res_p).contents
                                summaries = _slice_items(pv.slides, _G.C_openxml_deck_render_slide_summary)
                                slide_ids = [int(s.slide_id) for s in summaries]
                                slide_indices = [int(s.slide_index0) for s in summaries]
                                slide_index_by_id = {sid: sidx for sid, sidx in zip(slide_ids, slide_indices)}
                            finally:
                                self.core.lib.openxml_result_release(res_p)
                        elif err_p.value:
                            self.core.lib.openxml_error_release(err_p)
                    if st is not None and slide_ids is not None:
                        st.deck_cached_rev = cur_rev
                        st.deck_slide_ids = list(slide_ids)
                        st.deck_slide_index_by_id = dict(slide_index_by_id)
                        st.deck_shape_ids_by_slide.clear()
                if slide_ids is not None and slide_indices is not None:
                    snap["deck_slides"] = slide_ids
                    if need_deck_shapes:
                        target_indices = deck_target_slides if deck_target_slides is not None else slide_indices
                        shape_map: dict[int, list[int]] = {}
                        missing_pairs: list[tuple[int, int]] = []
                        for s_idx in target_indices:
                            if 0 <= s_idx < len(slide_ids):
                                s_id = slide_ids[s_idx]
                                if (
                                    st is not None
                                    and st.deck_cached_rev == cur_rev
                                    and s_id in st.deck_shape_ids_by_slide
                                ):
                                    shape_map[s_id] = list(st.deck_shape_ids_by_slide[s_id])
                                else:
                                    missing_pairs.append((s_id, s_idx))
                        if missing_pairs:
                            with doc.acquire_view() as view:
                                err_p = ctypes.c_void_p()
                                for s_id, s_idx in missing_pairs:
                                    q = _G.C_openxml_deck_render_query()
                                    q.hdr.struct_size = ctypes.sizeof(q)
                                    q.slide_index0 = s_idx
                                    q.present_bits[0] = 1 << 1
                                    res_s = ctypes.c_void_p()
                                    rc_s = self.core.lib.openxml_view_project_deck_slide(
                                        view._require(), ctypes.byref(q), ctypes.byref(res_s), ctypes.byref(err_p)
                                    )
                                    if rc_s == OK and res_s.value:
                                        try:
                                            sv = self.core.lib.openxml_result_as_deck_slide(res_s).contents
                                            ids = [int(sh.id) for sh in _slice_items(sv.shapes, _G.C_openxml_deck_render_shape)]
                                            shape_map[s_id] = ids
                                            if st is not None and st.deck_cached_rev == cur_rev:
                                                st.deck_shape_ids_by_slide[s_id] = list(ids)
                                        finally:
                                            self.core.lib.openxml_result_release(res_s)
                                    elif err_p.value:
                                        self.core.lib.openxml_error_release(err_p)
                        snap["deck_shapes"] = shape_map
            elif doc_type == "sheet":
                if need_sheets:
                    snap["sheets"] = self._parse_workbook_sheet_refs(doc)
                if need_sheet_threads:
                    snap["sheet_thread_ids"] = [c["id"] for c in _read_sheet_threaded_comments(doc)["comments"]]
        except Exception:
            pass
        return snap

    def _parse_workbook_sheet_refs(self, doc: NativeDocument) -> list[dict[str, Any]]:
        out: list[dict[str, Any]] = []
        try:
            wb_xml = doc.part("xl/workbook.xml").decode("utf-8", errors="replace")
            for idx, m in enumerate(re.finditer(r"<(?:\w+:)?sheet\b[^>]*>", wb_xml)):
                tag = m.group(0)
                nm = re.search(r'\bname="([^"]*)"', tag)
                si = re.search(r'\bsheetId="(\d+)"', tag)
                if nm and si:
                    out.append({"index": idx, "name": nm.group(1), "sheet_id": int(si.group(1))})
        except Exception:
            pass
        return out

    def _capture_media_parts(self, doc: NativeDocument) -> list[str]:
        try:
            res = doc.query("package.inspect.list_parts", {}, wire=True)
            if isinstance(res, dict):
                parts = res.get("parts") or ()
                uris = [str(p.get("uri", p) if isinstance(p, Mapping) else p) for p in parts]
                return [u for u in uris if "/media/" in u or u.startswith("media/")]
        except Exception:
            pass
        return []

    def _populate_created_receipts(
        self,
        doc: NativeDocument,
        doc_type: str,
        op_records: list[tuple[int, str, dict[str, Any]]],
        results: list[dict[str, Any]],
        before: dict[str, Any],
        before_media: list[str] | None,
        *,
        st: _SessionState | None = None,
        capture_flags: dict[str, Any] | None = None,
    ) -> None:
        if not before and before_media is None:
            return
        flags = capture_flags or {}
        after = self._capture_domain_ids(doc, doc_type, st=st, **flags) if before else {}
        after_media = self._capture_media_parts(doc) if before_media is not None else None

        def new_items(old_list: list[Any], new_list: list[Any]) -> list[Any]:
            seen = set(old_list)
            return [x for x in new_list if x not in seen]

        new_word_paras = new_items(before.get("word_paras", []), after.get("word_paras", []))
        new_word_tables = new_items(before.get("word_tables", []), after.get("word_tables", []))
        new_word_comments = new_items(before.get("word_comments", []), after.get("word_comments", []))
        new_deck_slides = new_items(before.get("deck_slides", []), after.get("deck_slides", []))
        new_sheets = [
            s
            for s in after.get("sheets", [])
            if s["sheet_id"] not in {b["sheet_id"] for b in before.get("sheets", [])}
        ]
        new_sheet_threads = new_items(before.get("sheet_thread_ids", []), after.get("sheet_thread_ids", []))
        new_media = new_items(before_media or [], after_media or []) if before_media is not None else []
        changed_para_ids = [
            pid
            for pid, ptxt in (after.get("word_para_texts") or {}).items()
            if (before.get("word_para_texts") or {}).get(pid) != ptxt
        ]

        old_shapes_by_slide: dict[int, set[int]] = {
            sid: set(slist) for sid, slist in (before.get("deck_shapes") or {}).items()
        }
        new_shapes_by_slide: dict[int, list[int]] = {}
        for sid, slist in (after.get("deck_shapes") or {}).items():
            seen_s = old_shapes_by_slide.get(sid, set())
            diff = [sh_id for sh_id in slist if sh_id not in seen_s]
            if diff:
                new_shapes_by_slide[sid] = diff
        all_new_shapes = [
            sh_id for sid in after.get("deck_slides", []) for sh_id in new_shapes_by_slide.get(sid, [])
        ]

        wp_i = wt_i = wc_i = ds_i = dsh_i = sh_i = st_i = m_i = 0
        for res_idx, op_key, op_args in op_records:
            row = results[res_idx]
            if row.get("status") != "applied":
                continue
            r_obj = row.setdefault("result", {})
            if op_key in _WORD_CREATE_PARA_OPS and wp_i < len(new_word_paras):
                if op_key in ("word.text.add_list", "word.text.add_markdown"):
                    # Take remaining newly added paragraphs if last create op.
                    r_obj["created_ids"] = new_word_paras[wp_i:]
                    wp_i = len(new_word_paras)
                else:
                    r_obj["created_ids"] = [new_word_paras[wp_i]]
                    wp_i += 1
            elif op_key in _WORD_CREATE_TABLE_OPS and wt_i < len(new_word_tables):
                r_obj["created_ids"] = [new_word_tables[wt_i]]
                wt_i += 1
            elif op_key == "word.review.add_comment" and wc_i < len(new_word_comments):
                cid = str(new_word_comments[wc_i])
                r_obj["comment_id"] = cid
                r_obj["created_ids"] = [f"comment:{cid}"]
                if "block_id" in op_args:
                    r_obj["anchored_block_id"] = str(op_args["block_id"])
                r_obj["anchored_whole_paragraph"] = True
                wc_i += 1
            elif op_key == "word.review.manage_comments" and str(op_args.get("action", "")).lower() == "reply" and wc_i < len(new_word_comments):
                cid = str(new_word_comments[wc_i])
                r_obj["reply_comment_id"] = cid
                r_obj["created_ids"] = [f"comment:{cid}"]
                wc_i += 1
            elif op_key in ("word.text.replace_text", "word.text.format_text_range"):
                if op_args.get("block_id"):
                    r_obj["affected_block_ids"] = [str(op_args["block_id"])]
                elif changed_para_ids:
                    r_obj["affected_block_ids"] = changed_para_ids
            elif op_key == "deck.slides.import_slide" and ds_i < len(new_deck_slides):
                ids = new_deck_slides[ds_i:]
                r_obj["created"] = {"slide_id": ids[0]}
                r_obj["imported_count"] = len(ids)
                r_obj["imported_slide_ids"] = ids
                r_obj["slide_count"] = len(after.get("deck_slides", []))
                ds_i = len(new_deck_slides)
            elif op_key in _DECK_CREATE_SLIDE_OPS and ds_i < len(new_deck_slides):
                sid = new_deck_slides[ds_i]
                r_obj["created"] = {"slide_id": sid}
                ds_i += 1
            elif op_key in _DECK_CREATE_SHAPE_OPS and dsh_i < len(all_new_shapes):
                sh_id = all_new_shapes[dsh_i]
                r_obj["created"] = {"shape_id": sh_id}
                dsh_i += 1
            elif op_key in _SHEET_CREATE_OPS and sh_i < len(new_sheets):
                if op_key != "sheet.workbook.copy_sheet":
                    r_obj["sheet_ref"] = new_sheets[sh_i]
                sh_i += 1
            elif op_key == "sheet.review_media.manage_threaded_comments" and st_i < len(new_sheet_threads):
                r_obj["comment_id"] = str(new_sheet_threads[st_i])
                st_i += 1
            elif op_key == "sheet.review_media.manage_notes":
                act_n = str(op_args.get("action", "add")).lower()
                if act_n in ("add", "update", "upsert"):
                    want_cell = str(op_args.get("cell", "")).upper()
                    all_n = _read_sheet_notes(doc)["notes"]
                    match_n = next((n for n in all_n if str(n.get("cell", "")).upper() == want_cell), None)
                    if match_n is not None:
                        r_obj["author"] = match_n["author"]
                        r_obj["text"] = match_n["text"]
                        r_obj["visible"] = bool(op_args["visible"]) if "visible" in op_args else bool(match_n.get("visible", False))
            elif op_key in _RESOURCE_CREATE_OPS:
                if m_i < len(new_media):
                    rid = new_media[m_i]
                    r_obj["resource_id"] = rid
                    m_i += 1
                elif after_media:
                    rid = after_media[-1]
                    r_obj["resource_id"] = rid

    def _seed_word_append_ids(self, st: _SessionState) -> tuple[int, set[int], int] | None:
        """Seed the native w14:paraId sequence matching ParagraphIds::allocate/finish."""
        if st.word_append_rev == st.doc.revision:
            return st.word_append_next_id, set(st.word_append_taken), st.word_append_max_id
        try:
            raw = st.doc.part("word/document.xml")
            root = ET.fromstring(raw)
        except Exception:
            return None
        w_namespaces = (_W_NS, "http://purl.oclc.org/ooxml/wordprocessingml/main")
        if _xml_ns(root.tag) not in w_namespaces or _xml_local(root.tag) != "document":
            return None
        body = next(
            (el for el in root if _xml_ns(el.tag) in w_namespaces and _xml_local(el.tag) == "body"),
            None,
        )
        if body is None:
            return None

        def _parse_pid(text: str) -> int:
            if len(text) != 8:
                return 0
            try:
                val = int(text, 16)
            except ValueError:
                return 0
            return val if 0 < val <= 0xFFFFFFFF else 0

        taken: set[int] = set()
        retired_attr = body.get("{urn:openxml-cpp:word:paragraph-identity}retired")
        if retired_attr:
            for tok in retired_attr.split():
                val = _parse_pid(tok)
                if not val:
                    return None
                taken.add(val)

        w14_para_id_attr = "{http://schemas.microsoft.com/office/word/2010/wordml}paraId"
        unstamped = 0
        for el in root.iter():
            if _xml_ns(el.tag) in w_namespaces and _xml_local(el.tag) == "p":
                pid_raw = el.get(w14_para_id_attr)
                if pid_raw is None:
                    unstamped += 1
                else:
                    val = _parse_pid(pid_raw)
                    if val:
                        taken.add(val)
        max_id = 0x7FFFFFFF - unstamped
        return 1, taken, max_id
