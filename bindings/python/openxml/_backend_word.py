"""Read Word XML details and project text, tables, content controls and outlines."""

from __future__ import annotations

import ctypes
import re
from typing import Any, Mapping

from . import _idl_generated as _G
from ._abi import OK, OpenXmlError, read_c_str
from ._native import NativeDocument, ReadView
from ._backend_support import (
    _tribool_to_opt_bool,
    _W_NS,
    _R_NS,
    _WORD_STORY_NAMES,
    _xml_local,
    _xml_ns,
    _w_attr,
    _read_xml_part,
    _fnv1a_64_hex,
    _err_envelope,
    _decode_payload,
    _map_abi_error,
    _slice_items,
    _rgba_hex,
)


def _read_word_revisions(doc: NativeDocument) -> dict[str, Any]:
    root = _read_xml_part(doc, "word/document.xml")
    if root is None:
        return {"count": 0, "revisions": []}
    revs: list[dict[str, Any]] = []
    for elem in root.iter():
        if _xml_ns(elem.tag) != _W_NS:
            continue
        loc = _xml_local(elem.tag)
        if loc not in ("ins", "del"):
            continue
        rid = _w_attr(elem, "id")
        author = _w_attr(elem, "author")
        date = _w_attr(elem, "date")
        txt_parts: list[str] = []
        target_tag = "delText" if loc == "del" else "t"
        for sub in elem.iter():
            if _xml_ns(sub.tag) == _W_NS and _xml_local(sub.tag) == target_tag and sub.text:
                txt_parts.append(sub.text)
        revs.append(
            {
                "id": rid,
                "type": "delete" if loc == "del" else "insert",
                "author": author,
                "date": date,
                "text": "".join(txt_parts),
            }
        )
    return {"count": len(revs), "revisions": revs}


def _read_word_comments(doc: NativeDocument) -> dict[str, Any]:
    root = _read_xml_part(doc, "word/comments.xml")
    if root is None:
        return {"count": 0, "comments": []}
    done_by_para: dict[str, bool] = {}
    ext_root = _read_xml_part(doc, "word/commentsExtended.xml")
    if ext_root is not None:
        for ce in ext_root.iter():
            if _xml_local(ce.tag) == "commentEx":
                pid = ""
                done_val = "0"
                for ak, av in ce.attrib.items():
                    ln = _xml_local(ak)
                    if ln == "paraId":
                        pid = av
                    elif ln == "done":
                        done_val = av
                if pid:
                    done_by_para[pid] = done_val in ("1", "true", "True")
    comments: list[dict[str, Any]] = []
    for elem in root.iter():
        if _xml_ns(elem.tag) != _W_NS or _xml_local(elem.tag) != "comment":
            continue
        cid = _w_attr(elem, "id")
        author = _w_attr(elem, "author")
        initials = _w_attr(elem, "initials")
        date = _w_attr(elem, "date")
        txt_parts: list[str] = []
        last_para_id = ""
        for sub in elem.iter():
            if _xml_local(sub.tag) == "p":
                for ak, av in sub.attrib.items():
                    if _xml_local(ak) == "paraId":
                        last_para_id = av
            elif _xml_ns(sub.tag) == _W_NS and _xml_local(sub.tag) == "t" and sub.text:
                txt_parts.append(sub.text)
        comments.append(
            {
                "id": cid,
                "comment_id": cid,
                "author": author,
                "initials": initials,
                "date": date,
                "text": "".join(txt_parts),
                "done": bool(done_by_para.get(last_para_id, False)),
            }
        )
    return {"count": len(comments), "comments": comments}


def _read_word_hyperlinks(doc: NativeDocument) -> dict[str, Any]:
    root = _read_xml_part(doc, "word/document.xml")
    if root is None:
        return {"count": 0, "hyperlinks": []}
    rels: dict[str, str] = {}
    rels_root = _read_xml_part(doc, "word/_rels/document.xml.rels")
    if rels_root is not None:
        for rel in rels_root.iter():
            if _xml_local(rel.tag) == "Relationship":
                rid = rel.get("Id", "")
                if rid:
                    rels[rid] = rel.get("Target", "")
    links: list[dict[str, Any]] = []
    for elem in root.iter():
        if _xml_ns(elem.tag) != _W_NS or _xml_local(elem.tag) != "hyperlink":
            continue
        rid = elem.get(f"{{{_R_NS}}}id", "")
        anchor = _w_attr(elem, "anchor")
        txt = "".join(
            sub.text for sub in elem.iter() if _xml_ns(sub.tag) == _W_NS and _xml_local(sub.tag) == "t" and sub.text
        )
        entry: dict[str, Any] = {"text": txt}
        if rid and rid in rels:
            entry["url"] = rels[rid]
            entry["r_id"] = rid
        if anchor:
            entry["anchor"] = anchor
        links.append(entry)
    return {"count": len(links), "hyperlinks": links}


def _read_word_custom_xml(doc: NativeDocument) -> dict[str, Any]:
    parts: list[dict[str, Any]] = []
    try:
        res = doc.query("package.inspect.list_parts", {}, wire=True)
        raw_parts = res.get("parts") or () if isinstance(res, dict) else ()
    except Exception:
        raw_parts = ()
    for p in raw_parts:
        uri = str(p.get("uri", p) if isinstance(p, Mapping) else p).lstrip("/")
        if uri.lower().startswith("customxml/item") and uri.lower().endswith(".xml") and "props" not in uri.lower():
            try:
                data = doc.part(uri)
                parts.append(
                    {
                        "part_uri": "/" + uri,
                        "uri": uri,
                        "byte_length": len(data),
                        "xml": data.decode("utf-8", errors="replace"),
                    }
                )
            except Exception:
                pass
    return {"count": len(parts), "parts": parts}


def _read_word_sections(doc: NativeDocument) -> dict[str, Any]:
    root = _read_xml_part(doc, "word/document.xml")
    if root is None:
        return {"count": 1, "sections": []}
    sections: list[dict[str, Any]] = []
    for idx, elem in enumerate(root.iter()):
        if _xml_ns(elem.tag) == _W_NS and _xml_local(elem.tag) == "sectPr":
            info: dict[str, Any] = {"index": idx}
            pg_sz = next((c for c in elem if _xml_local(c.tag) == "pgSz"), None)
            if pg_sz is not None:
                w = _w_attr(pg_sz, "w")
                h = _w_attr(pg_sz, "h")
                orient = _w_attr(pg_sz, "orient", "portrait")
                if w.isdigit():
                    info["width_twips"] = int(w)
                if h.isdigit():
                    info["height_twips"] = int(h)
                info["orientation"] = orient
            sections.append(info)
    return {"count": max(1, len(sections)), "sections": sections}


def _read_word_styles(doc: NativeDocument, args: Mapping[str, Any]) -> dict[str, Any]:
    scope = str(args.get("scope", "catalog") or "catalog")
    resolve = str(args.get("resolve", "effective") or "effective")
    styles_root = _read_xml_part(doc, "word/styles.xml")
    styles: list[dict[str, Any]] = []
    default_para = "Normal"
    if styles_root is not None:
        for st in styles_root:
            if _xml_ns(st.tag) != _W_NS or _xml_local(st.tag) != "style":
                continue
            sid = _w_attr(st, "styleId")
            stype = _w_attr(st, "type", "paragraph")
            is_def = _w_attr(st, "default") in ("1", "true", "True")
            name_el = next((c for c in st if _xml_local(c.tag) == "name"), None)
            sname = _w_attr(name_el, "val", sid) if name_el is not None else sid
            based_el = next((c for c in st if _xml_local(c.tag) == "basedOn"), None)
            based_on = _w_attr(based_el, "val", "") if based_el is not None else ""
            if is_def and stype == "paragraph" and sid:
                default_para = sid
            item: dict[str, Any] = {
                "style_id": sid,
                "name": sname,
                "type": stype,
                "default": is_def,
            }
            if based_on:
                item["based_on"] = based_on
            styles.append(item)
    by_id = {s["style_id"]: s for s in styles if s.get("style_id")}
    for s in styles:
        chain: list[str] = []
        seen: set[str] = set()
        cur = s.get("style_id", "")
        while cur and cur not in seen and cur in by_id:
            seen.add(cur)
            chain.append(cur)
            cur = by_id[cur].get("based_on", "")
        chain.reverse()
        s["inheritance_chain"] = chain
    return {
        "scope": scope,
        "resolve": resolve,
        "style_count": len(styles),
        "default_paragraph_style_id": default_para,
        "doc_defaults": {},
        "styles": styles,
        "block_styles": [],
        "theme": {},
    }


class _WordProjection:
    # ------------------------------------------------------------------
    # Word projections (pure native RenderView C ABI)
    # ------------------------------------------------------------------
    def _project_word_text(self, view: ReadView) -> tuple[list[_G.C_openxml_word_render_paragraph], list[_G.C_openxml_word_render_run], Any]:
        q = _G.C_openxml_word_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self.core.lib.openxml_view_project_word_text(
            view._require(), ctypes.byref(q), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        self.core.raise_for_status(rc, err_p, "project_word_text")
        tv_p = self.core.lib.openxml_result_as_word_text(res_p)
        if not tv_p:
            self.core.lib.openxml_result_release(res_p)
            return [], [], None
        tv = tv_p.contents
        paras = _slice_items(tv.paragraphs, _G.C_openxml_word_render_paragraph)
        runs = _slice_items(tv.runs, _G.C_openxml_word_render_run)
        return paras, runs, res_p

    def _project_word_tables(self, view: ReadView) -> tuple[list[Any], list[Any], list[Any], Any]:
        q = _G.C_openxml_word_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self.core.lib.openxml_view_project_word_tables(
            view._require(), ctypes.byref(q), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        if rc != OK:
            if err_p.value:
                self.core.lib.openxml_error_release(err_p)
            return [], [], [], None
        tv_p = self.core.lib.openxml_result_as_word_tables(res_p)
        if not tv_p:
            self.core.lib.openxml_result_release(res_p)
            return [], [], [], None
        tv = tv_p.contents
        tables = _slice_items(tv.tables, _G.C_openxml_word_render_table)
        rows = _slice_items(tv.rows, _G.C_openxml_word_render_table_row)
        cells = _slice_items(tv.cells, _G.C_openxml_word_render_table_cell)
        return tables, rows, cells, res_p

    def word_snapshot(self, payload: bytes | None) -> dict[str, Any]:
        req, err = _decode_payload(payload)
        if req is None:
            return _err_envelope("E_PARSE", err)
        with self._lock:
            st = self._get(str(req.get("session_id", "")))
            if st is None:
                return _err_envelope("E_SESSION_NOT_FOUND", "Unknown session")
            offset = int(req.get("offset", 0) or 0)
            limit = int(req.get("limit", 0) or req.get("page_size", 0) or 0)
            raw_cursor = str(req.get("cursor", "") or "")
            if not offset and "|" in raw_cursor:
                tail = raw_cursor.rsplit("|", 1)[-1]
                if tail.isdigit():
                    offset = int(tail)
            raw_scope = req.get("scope", "")
            if isinstance(raw_scope, list):
                scope = str(raw_scope[0]) if raw_scope else ""
            else:
                scope = str(raw_scope or "")
            with st.doc.acquire_view() as view:
                paras, runs, res_p = self._project_word_text(view)
                tables, t_rows, t_cells, res_t = self._project_word_tables(view)
                try:
                    blocks: list[dict[str, Any]] = []
                    for i, p in enumerate(paras):
                        if int(p.table_depth) > 0:
                            continue
                        if scope == "body" and int(p.story_scope) != 0:
                            continue
                        txt = read_c_str(p.plain_text)
                        bid = read_c_str(p.block_id) or f"p:{i}"
                        style_id = read_c_str(p.style_id)
                        r_start = int(p.first_run)
                        r_cnt = int(p.run_count)
                        segs: list[dict[str, Any]] = []
                        for ri in range(r_cnt):
                            if r_start + ri >= len(runs):
                                break
                            r = runs[r_start + ri]
                            rtxt = read_c_str(r.text)
                            segs.append(
                                {
                                    "id": f"{bid}:r{ri}",
                                    "text": rtxt,
                                    "content_hash": _fnv1a_64_hex(rtxt),
                                    "metadata": {
                                        "run_bold": _tribool_to_opt_bool(int(r.bold)),
                                        "run_italic": _tribool_to_opt_bool(int(r.italic)),
                                        "run_strike": _tribool_to_opt_bool(int(r.strike)),
                                        "run_color": _rgba_hex(int(r.foreground_rgba8)) if r.has_foreground else None,
                                        "run_font": read_c_str(r.font_family) or None,
                                        "run_east_asia_font": read_c_str(r.east_asia_font) or None,
                                        "run_size_pt": int(r.font_size_pt100) / 100.0 if r.font_size_pt100 else None,
                                        "run_underline": read_c_str(r.underline) or None,
                                        "run_highlight": read_c_str(r.highlight) or None,
                                    },
                                }
                            )
                        outline_lvl = int(p.outline_level)
                        is_heading = outline_lvl < 9 and style_id.lower().startswith("heading")
                        blocks.append(
                            {
                                "id": bid,
                                "type": "paragraph",
                                "kind": "heading" if is_heading else "paragraph",
                                "story": _WORD_STORY_NAMES.get(int(p.story_scope), "body"),
                                "text": txt,
                                "stable_id": bid,
                                "content_hash": _fnv1a_64_hex(txt),
                                "style": style_id,
                                "outline_level": outline_lvl,
                                "segments": segs,
                                "metadata": {
                                    "outline_level": outline_lvl,
                                    "table_depth": int(p.table_depth),
                                    "textbox_depth": int(p.textbox_depth),
                                    "numbered": bool(p.numbered),
                                    "list_label": read_c_str(p.rendered_list_label),
                                    **(
                                        {"list": {"rendered_label": read_c_str(p.rendered_list_label)}}
                                        if p.numbered and read_c_str(p.rendered_list_label)
                                        else {}
                                    ),
                                },
                            }
                        )
                    for ti, tbl in enumerate(tables):
                        if int(tbl.nesting_depth) > 0:
                            continue
                        tbid = f"T{ti + 1}"
                        rcnt = int(tbl.row_count)
                        r_off = int(tbl.first_row)
                        rows_json: list[dict[str, Any]] = []
                        for ri in range(rcnt):
                            if r_off + ri >= len(t_rows):
                                break
                            rw = t_rows[r_off + ri]
                            c_off = int(rw.first_cell)
                            c_cnt = int(rw.cell_count)
                            cells_json: list[dict[str, Any]] = []
                            for ci in range(c_cnt):
                                if c_off + ci >= len(t_cells):
                                    break
                                tc = t_cells[c_off + ci]
                                ctxt = read_c_str(tc.text)
                                cells_json.append(
                                    {
                                        "row": int(tc.cell_row0),
                                        "column": int(tc.cell_col0),
                                        "blocks": [
                                            {
                                                "id": f"{tbid}:r{ri}c{ci}:p0",
                                                "type": "paragraph",
                                                "text": ctxt,
                                                "content_hash": _fnv1a_64_hex(ctxt),
                                            }
                                        ],
                                    }
                                )
                            rows_json.append({"cells": cells_json})
                        blocks.append(
                            {
                                "id": tbid,
                                "type": "table",
                                "kind": "table",
                                "story": "body",
                                "stable_id": tbid,
                                "content_hash": "",
                                "style": read_c_str(tbl.tbl_style),
                                "table": {
                                    "row_count": rcnt,
                                    "col_count": int(tbl.col_count),
                                    "rows": rows_json,
                                },
                                "segments": [],
                                "metadata": {},
                            }
                        )
                finally:
                    if res_p is not None:
                        self.core.lib.openxml_result_release(res_p)
                    if res_t is not None:
                        self.core.lib.openxml_result_release(res_t)
            total = len(blocks)
            if limit > 0:
                paged = blocks[offset : offset + limit]
            elif offset > 0:
                paged = blocks[offset:]
            else:
                paged = blocks
            next_cursor = f"{st.version()}|{offset + len(paged)}" if (limit > 0 and offset + len(paged) < total) else ""
            out_snap = {
                "status": "ok",
                "document_version": st.version(),
                "document_revision": st.version(),
                "total_units": total,
                "blocks": paged,
                "units": paged,
                "revisions": _read_word_revisions(st.doc)["revisions"],
                "content_controls": self._parse_content_controls(st.doc),
            }
            if next_cursor:
                out_snap["next_cursor"] = next_cursor
            return out_snap

    def _parse_content_controls(self, doc: NativeDocument) -> list[dict[str, Any]]:
        out: list[dict[str, Any]] = []
        try:
            xml = doc.part("word/document.xml").decode("utf-8", errors="replace")
            for idx, m in enumerate(re.finditer(r"<(?:\w+:)?sdtPr\b[^>]*>(.*?)</(?:\w+:)?sdtPr>", xml, re.DOTALL)):
                inner = m.group(1)
                tag_m = re.search(r'<(?:\w+:)?tag\b[^>]*\bw:val="([^"]*)"', inner)
                alias_m = re.search(r'<(?:\w+:)?alias\b[^>]*\bw:val="([^"]*)"', inner)
                id_m = re.search(r'<(?:\w+:)?id\b[^>]*\bw:val="([^"]*)"', inner)
                out.append(
                    {
                        "id": id_m.group(1) if id_m else f"sdt:{idx}",
                        "tag": tag_m.group(1) if tag_m else "",
                        "alias": alias_m.group(1) if alias_m else "",
                    }
                )
        except Exception:
            pass
        return out

    def word_outline(self, payload: bytes | None) -> dict[str, Any]:
        try:
            snap = self.word_snapshot(payload)
        except OpenXmlError as exc:
            ag, msg = _map_abi_error(exc.code, exc.detail)
            return _err_envelope(ag, msg)
        if snap.get("status") != "ok":
            return snap
        headings: list[dict[str, Any]] = []
        for u in snap.get("blocks", ()):
            lvl = int((u.get("metadata") or {}).get("outline_level", 9))
            if u.get("kind") == "heading" or lvl < 9:
                headings.append(
                    {
                        "level": lvl + 1 if lvl < 9 else 1,
                        "text": u.get("text", ""),
                        "id": u.get("id", ""),
                        "unit_id": u.get("id", ""),
                        "stable_id": u.get("stable_id", ""),
                    }
                )
        return {
            "status": "ok",
            "document_version": snap["document_version"],
            "headings": headings,
            "outline": headings,
        }
