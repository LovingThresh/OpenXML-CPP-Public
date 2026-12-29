"""RAII context-managed Python wrappers over the OpenXML C ABI handles."""

from __future__ import annotations

import ctypes
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Mapping, Sequence

from . import _idl_generated as _G
from ._abi import (
    CoreAbi,
    ERR_ENV_BUSY,
    ERR_INVALID_ARGUMENT,
    HandleClosed,
    OK,
    OpenXmlError,
    c_str,
    load_core,
    read_c_str,
)
from ._marshaler import build_request, decode_value_view, decode_word_style, encode_cell_value, resolve_op

STREAM_STEP_ROW = _G.ENUMS["SheetStreamStep"]["ROW"]
STREAM_STEP_EOF = _G.ENUMS["SheetStreamStep"]["EOF"]


@dataclass(frozen=True, slots=True)
class EditReceipt:
    revision: int
    changed: int


@dataclass(frozen=True, slots=True)
class MatrixWriteReceipt:
    revision: int
    processed: int
    failed_index0: int
    status: int


@dataclass(frozen=True, slots=True)
class ValidationReport:
    baseline_issues: int
    total_issues: int
    introduced_issues: int
    truncated: bool
    issues: tuple[dict[str, Any], ...]

    @property
    def clean(self) -> bool:
        return self.total_issues == 0 and self.introduced_issues == 0


class _OwnedHandle:
    """Base RAII wrapper with idempotent ``close()`` and closed-handle guards."""

    def __init__(self, core: CoreAbi, ptr: ctypes.c_void_p) -> None:
        self._core = core
        self._ptr: ctypes.c_void_p | None = ptr

    @property
    def closed(self) -> bool:
        return self._ptr is None or not self._ptr.value

    def _require(self) -> ctypes.c_void_p:
        if self._ptr is None or not self._ptr.value:
            raise HandleClosed(f"{type(self).__name__} handle is closed")
        return self._ptr

    def _release(self, ptr: ctypes.c_void_p) -> None:  # pragma: no cover
        raise NotImplementedError

    def close(self) -> None:
        ptr = self._ptr
        self._ptr = None
        if ptr is not None and ptr.value:
            self._release(ptr)

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *_: Any) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass


class CancelToken(_OwnedHandle):
    """Cooperative cancellation handle accepted by long-running C ABI calls."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_cancel_release(ptr)

    def request(self) -> None:
        rc = self._core.lib.openxml_cancel_request(self._require())
        self._core.raise_for_status(rc)

    @property
    def requested(self) -> bool:
        return self._core.lib.openxml_cancel_poll(self._require()) != 0


class BlobLease(_OwnedHandle):
    """Immutable byte lease returned by save/part/stage calls."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_blob_release(ptr)

    def bytes(self) -> bytes:
        ptr = self._require()
        data = ctypes.c_void_p()
        size = ctypes.c_uint64()
        rc = self._core.lib.openxml_blob_data(ptr, ctypes.byref(data), ctypes.byref(size))
        self._core.raise_for_status(rc)
        if not data.value or size.value == 0:
            return b""
        return ctypes.string_at(data.value, int(size.value))

    def text(self) -> str:
        return self.bytes().decode("utf-8")


class Stage(_OwnedHandle):
    """Staged publication artifact supporting preview, SHA-256, and atomic finalization."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_stage_release(ptr)

    def preview(self) -> bytes:
        lease_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_stage_preview(self._require(), ctypes.byref(lease_ptr))
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            return lease.bytes()

    def sha256(self) -> str:
        buf = ctypes.create_string_buffer(65)
        rc = self._core.lib.openxml_stage_sha256(self._require(), buf, len(buf))
        self._core.raise_for_status(rc)
        return buf.value.decode("ascii")

    def finalize_memory(self) -> tuple[bytes, dict[str, Any]]:
        lease_ptr = ctypes.c_void_p()
        receipt = _G.C_openxml_publish_receipt()
        rc = self._core.lib.openxml_stage_finalize_memory(
            self._require(), ctypes.byref(lease_ptr), ctypes.byref(receipt)
        )
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            data = lease.bytes()
        return data, {
            "outcome": int(receipt.outcome),
            "revision": int(receipt.revision),
            "bytes_written": int(receipt.written),
            "replayed": bool(receipt.replayed),
        }

    def finalize_file(self, path: str | Path, expected_sha256: str | None = None) -> dict[str, Any]:
        keep: list[Any] = []
        p_str = c_str(str(path), keep)
        exp = c_str(expected_sha256, keep) if expected_sha256 is not None else None
        receipt = _G.C_openxml_publish_receipt()
        rc = self._core.lib.openxml_stage_finalize_file(
            self._require(),
            ctypes.byref(p_str),
            ctypes.byref(exp) if exp is not None else None,
            ctypes.byref(receipt),
        )
        self._core.raise_for_status(rc)
        return {
            "outcome": int(receipt.outcome),
            "revision": int(receipt.revision),
            "bytes_written": int(receipt.written),
            "replayed": bool(receipt.replayed),
        }


class ReadView(_OwnedHandle):
    """Pinned immutable MVCC read view."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_view_release(ptr)

    def part(self, uri: str, cancel: CancelToken | None = None) -> bytes:
        keep: list[Any] = []
        u = c_str(uri, keep)
        lease_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_part(
            self._require(), ctypes.byref(u), ctypes.byref(lease_ptr), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            return lease.bytes()

    def borrow(self) -> _G.C_openxml_borrow:
        b = _G.C_openxml_borrow()
        rc = self._core.lib.openxml_view_borrow(self._require(), ctypes.byref(b))
        self._core.raise_for_status(rc)
        return b

    def changes(self, base: _G.C_openxml_borrow, capacity: int = 64) -> dict[str, Any]:
        cset = _G.C_openxml_change_set()
        parts = (_G.C_openxml_part_change * capacity)() if capacity > 0 else None
        rc = self._core.lib.openxml_view_changes(
            self._require(), ctypes.byref(base), ctypes.byref(cset), parts, capacity
        )
        self._core.raise_for_status(rc)
        entries: list[dict[str, Any]] = []
        if parts is not None:
            for i in range(min(int(cset.reported), capacity)):
                p = parts[i]
                entries.append(
                    {
                        "uri": read_c_str(p.uri),
                        "generation": int(p.generation),
                        "kind": int(p.kind),
                    }
                )
        return {
            "scope": int(cset.scope),
            "base_revision": int(cset.base_revision),
            "revision": int(cset.revision),
            "part_count": int(cset.count),
            "reported": int(cset.reported),
            "truncated": bool(cset.truncated),
            "parts": entries,
        }

    def query(self, op: int | str, args: Mapping[str, Any] | None = None, *, wire: bool = False) -> Any:
        meta, req, keep = build_request(op, args, wire=wire)
        if meta["mutates"]:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"{meta['op_key']} mutates the document; use exec()")
        res_ptr = ctypes.c_void_p()
        err_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_exec(
            self._require(), meta["op_id"], ctypes.byref(req), ctypes.byref(res_ptr), ctypes.byref(err_ptr)
        )
        _ = keep
        self._core.raise_for_status(rc, err_ptr, meta["op_key"])
        try:
            if meta["op_key"] == "word.styles.inspect":
                st = self._core.lib.openxml_result_as_word_style(res_ptr)
                return decode_word_style(st.contents) if st else None
            val_p = self._core.lib.openxml_result_as_value(res_ptr)
            if not val_p:
                return None
            _, decoded = decode_value_view(val_p.contents)
            return decoded
        finally:
            self._core.lib.openxml_result_release(res_ptr)

    def inspect_word_style(self, locator: str) -> dict[str, Any] | None:
        return self.query("word.styles.inspect", {"target_locator": locator})

    @staticmethod
    def _slice_items(sl: Any, item_type: Any) -> list[Any]:
        n = int(sl.len)
        if not sl.ptr or n <= 0:
            return []
        stride = int(sl.elem_stride) or ctypes.sizeof(item_type)
        base = int(sl.ptr)
        return [item_type.from_address(base + i * stride) for i in range(n)]

    def project_word_text(
        self,
        *,
        story: int = 0,
        include_tables: bool = True,
        include_textboxes: bool = True,
    ) -> list[dict[str, Any]]:
        """Project Word paragraphs and styled runs in one C ABI call."""
        _ = include_textboxes
        q = _G.C_openxml_word_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        q.story_scope = int(story)
        q.include_table_paragraphs = 1 if include_tables else 0
        q.present_bits[0] = (1 << 4) | (1 << 8)
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_project_word_text(
            self._require(), ctypes.byref(q), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        self._core.raise_for_status(rc, err_p, "project_word_text")
        try:
            tv_p = self._core.lib.openxml_result_as_word_text(res_p)
            if not tv_p:
                return []
            tv = tv_p.contents
            paras = self._slice_items(tv.paragraphs, _G.C_openxml_word_render_paragraph)
            runs = self._slice_items(tv.runs, _G.C_openxml_word_render_run)
            out: list[dict[str, Any]] = []
            n_runs = len(runs)
            for p in paras:
                r0 = int(p.first_run)
                rcnt = int(p.run_count)
                p_runs = [
                    (read_c_str(runs[r0 + i].text), int(runs[r0 + i].bold) == 2)
                    for i in range(rcnt)
                    if r0 + i < n_runs
                ]
                out.append(
                    {
                        "block_id": read_c_str(p.block_id),
                        "plain_text": read_c_str(p.plain_text),
                        "table_depth": int(p.table_depth),
                        "textbox_depth": int(p.textbox_depth),
                        "story_scope": int(p.story_scope),
                        "runs": p_runs,
                    }
                )
            return out
        finally:
            self._core.lib.openxml_result_release(res_p)

    def project_sheet_values(
        self,
        sheet_locator: str = "sheet:0",
        *,
        start_row0: int = 0,
        max_rows: int = 200000,
        start_col0: int = 0,
        max_cols: int = 256,
    ) -> list[tuple[int, int, int, Any]]:
        """Project sheet cell values in one C ABI call as ``(row0, col0, kind, value)`` tuples."""
        keep: list[Any] = []
        q = _G.C_openxml_sheet_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        q.sheet_locator = c_str(sheet_locator, keep)
        q.start_row0 = int(start_row0)
        q.max_rows = int(max_rows)
        q.start_col0 = int(start_col0)
        q.max_cols = int(max_cols)
        q.present_bits[0] = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4)
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_project_sheet_values(
            self._require(), ctypes.byref(q), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        _ = keep
        self._core.raise_for_status(rc, err_p, "project_sheet_values")
        try:
            sv_p = self._core.lib.openxml_result_as_sheet_values(res_p)
            if not sv_p:
                return []
            sv = sv_p.contents
            ck = _G.ENUMS["CellValueKind"]
            out: list[tuple[int, int, int, Any]] = []
            for c in self._slice_items(sv.cells, _G.C_openxml_sheet_render_cell):
                k = int(c.kind)
                if k == ck["NUMBER"]:
                    v: Any = float(c.number_value)
                elif k == ck["BOOL"]:
                    v = bool(c.bool_value)
                elif k == ck["TEXT"]:
                    v = read_c_str(c.text)
                elif k == ck["FORMULA"]:
                    v = read_c_str(c.formula)
                else:
                    v = None
                out.append((int(c.cell_row0), int(c.cell_col0), k, v))
            return out
        finally:
            self._core.lib.openxml_result_release(res_p)

    def project_deck_presentation(self) -> list[dict[str, Any]]:
        """Project presentation slide summaries in one C ABI call."""
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_project_deck_presentation(
            self._require(), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        self._core.raise_for_status(rc, err_p, "project_deck_presentation")
        try:
            pv_p = self._core.lib.openxml_result_as_deck_presentation(res_p)
            if not pv_p:
                return []
            pv = pv_p.contents
            return [
                {
                    "slide_index0": int(s.slide_index0),
                    "slide_id": int(s.slide_id),
                    "part_uri": read_c_str(s.slide_uri),
                    "name": read_c_str(s.name),
                }
                for s in self._slice_items(pv.slides, _G.C_openxml_deck_render_slide_summary)
            ]
        finally:
            self._core.lib.openxml_result_release(res_p)

    def project_deck_slide(
        self,
        *,
        slide_index0: int | None = None,
        slide_id: int | None = None,
    ) -> dict[str, Any]:
        """Project one slide's shapes, bounds, and text runs in one C ABI call."""
        q = _G.C_openxml_deck_render_query()
        q.hdr.struct_size = ctypes.sizeof(q)
        bits = 0
        if slide_id is not None:
            q.slide_id = int(slide_id)
            bits |= 1 << 0
        elif slide_index0 is not None:
            q.slide_index0 = int(slide_index0)
            bits |= 1 << 1
        else:
            q.slide_index0 = 0
            bits |= 1 << 1
        q.present_bits[0] = bits
        res_p = ctypes.c_void_p()
        err_p = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_project_deck_slide(
            self._require(), ctypes.byref(q), ctypes.byref(res_p), ctypes.byref(err_p)
        )
        self._core.raise_for_status(rc, err_p, "project_deck_slide")
        try:
            sv_p = self._core.lib.openxml_result_as_deck_slide(res_p)
            if not sv_p:
                return {"shapes": []}
            sv = sv_p.contents
            paras = self._slice_items(sv.paragraphs, _G.C_openxml_deck_render_paragraph)
            runs = self._slice_items(sv.runs, _G.C_openxml_deck_render_run)
            n_paras = len(paras)
            n_runs = len(runs)
            shapes: list[dict[str, Any]] = []
            for sh in self._slice_items(sv.shapes, _G.C_openxml_deck_render_shape):
                p0 = int(sh.first_paragraph)
                pcnt = int(sh.paragraph_count)
                sh_paras: list[str] = []
                for pi in range(pcnt):
                    if p0 + pi >= n_paras:
                        break
                    dp = paras[p0 + pi]
                    r0 = int(dp.first_run)
                    rcnt = int(dp.run_count)
                    sh_paras.append(
                        "".join(
                            read_c_str(runs[r0 + ri].text)
                            for ri in range(rcnt)
                            if r0 + ri < n_runs
                        )
                    )
                shapes.append(
                    {
                        "id": int(sh.id),
                        "name": read_c_str(sh.name),
                        "kind": int(sh.kind),
                        "x_emu": int(sh.x_emu),
                        "y_emu": int(sh.y_emu),
                        "cx_emu": int(sh.cx_emu),
                        "cy_emu": int(sh.cy_emu),
                        "paragraphs": sh_paras,
                    }
                )
            return {"shapes": shapes}
        finally:
            self._core.lib.openxml_result_release(res_p)


class Transaction(_OwnedHandle):
    """Explicit read-write transaction with savepoints and staged publication."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_tx_release(ptr)

    def write_xml(self, name: str, xml: str, cancel: CancelToken | None = None) -> None:
        keep: list[Any] = []
        n_s = c_str(name, keep)
        x_s = c_str(xml, keep)
        rc = self._core.lib.openxml_tx_write_xml(
            self._require(), ctypes.byref(n_s), ctypes.byref(x_s), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)

    def savepoint(self) -> int:
        sp = ctypes.c_uint64()
        rc = self._core.lib.openxml_tx_savepoint(self._require(), ctypes.byref(sp))
        self._core.raise_for_status(rc)
        return int(sp.value)

    def rollback_to(self, savepoint_id: int) -> None:
        rc = self._core.lib.openxml_tx_rollback_to(self._require(), int(savepoint_id))
        self._core.raise_for_status(rc)

    def prepare(self, cancel: CancelToken | None = None) -> int:
        cand = ctypes.c_uint64()
        rc = self._core.lib.openxml_tx_prepare(
            self._require(), ctypes.byref(cand), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        return int(cand.value)

    def publish(self, candidate: int) -> None:
        rc = self._core.lib.openxml_tx_publish(self._require(), int(candidate))
        self._core.raise_for_status(rc)

    def commit(self, cancel: CancelToken | None = None) -> None:
        cand = self.prepare(cancel)
        self.publish(cand)

    def rollback(self) -> None:
        rc = self._core.lib.openxml_tx_rollback(self._require())
        self._core.raise_for_status(rc)

    def stage(
        self,
        *,
        format: int | str = "ZIP",
        principal_id: str = "python",
        session_epoch: int = 1,
        idempotency_key: str = "stage-1",
        dry_run: bool = False,
        cancel: CancelToken | None = None,
    ) -> Stage:
        keep: list[Any] = []
        fmt = _G.ENUMS["StageFormat"][format.upper()] if isinstance(format, str) else int(format)
        key = _G.C_openxml_publish_key()
        key.principal_id = c_str(principal_id, keep)
        key.session_epoch = int(session_epoch)
        key.client_idempotency_key = c_str(idempotency_key, keep)
        st_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_tx_stage(
            self._require(), fmt, ctypes.byref(key), 1 if dry_run else 0, cancel._require() if cancel else None, ctypes.byref(st_ptr)
        )
        self._core.raise_for_status(rc)
        return Stage(self._core, st_ptr)


class LiveSession(_OwnedHandle):
    """Live host session handle enforcing ownership and dual-factor fencing."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_session_release(ptr)

    def detach(self) -> None:
        rc = self._core.lib.openxml_session_detach(self._require())
        self._core.raise_for_status(rc)

    def info(self) -> dict[str, Any]:
        inf = _G.C_openxml_session_info()
        inf.hdr.struct_size = ctypes.sizeof(inf)
        rc = self._core.lib.openxml_session_info(self._require(), ctypes.byref(inf))
        self._core.raise_for_status(rc)
        return {
            "effective_perms": int(inf.effective_perms),
            "host_kind": int(inf.host_kind),
            "revision": int(inf.doc_revision),
            "session": int(inf.doc_session),
        }

    def canonical_sha256(self) -> str:
        buf = ctypes.create_string_buffer(65)
        rc = self._core.lib.openxml_session_canonical_sha256(self._require(), buf, len(buf))
        self._core.raise_for_status(rc)
        return buf.value.decode("ascii")

    def restrict_perms(self, allowed_perms: int) -> None:
        rc = self._core.lib.openxml_session_restrict_perms(self._require(), int(allowed_perms))
        self._core.raise_for_status(rc)

    def acquire_view(self) -> ReadView:
        vp = ctypes.c_void_p()
        rc = self._core.lib.openxml_session_view_acquire(self._require(), ctypes.byref(vp))
        self._core.raise_for_status(rc)
        return ReadView(self._core, vp)


class SheetStreamWriter(_OwnedHandle):
    """O(1) bounded-memory streaming XLSX writer."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_sheet_stream_writer_release(ptr)

    def begin_sheet(self, name: str, cancel: CancelToken | None = None) -> None:
        keep: list[Any] = []
        n = c_str(name, keep)
        rc = self._core.lib.openxml_sheet_stream_writer_begin_sheet(
            self._require(), ctypes.byref(n), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)

    def write_row(self, values: Sequence[Any], cancel: CancelToken | None = None) -> None:
        keep: list[Any] = []
        arr = (_G.C_openxml_cell_value * len(values))(*(encode_cell_value(v, keep) for v in values))
        rc = self._core.lib.openxml_sheet_stream_writer_write_row(
            self._require(), arr, len(values), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)

    def end_sheet(self, cancel: CancelToken | None = None) -> None:
        rc = self._core.lib.openxml_sheet_stream_writer_end_sheet(
            self._require(), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)

    def finish(self, cancel: CancelToken | None = None) -> dict[str, int]:
        stats = _G.C_openxml_sheet_stream_stats()
        stats.hdr.struct_size = ctypes.sizeof(stats)
        rc = self._core.lib.openxml_sheet_stream_writer_finish(
            self._require(), ctypes.byref(stats), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        return {
            "rows": int(stats.rows_processed),
            "cells": int(stats.cells_processed),
            "shared_strings": int(stats.shared_string_count),
        }

    def abort(self) -> None:
        rc = self._core.lib.openxml_sheet_stream_writer_abort(self._require())
        self._core.raise_for_status(rc)


class SheetStreamReader(_OwnedHandle):
    """O(1) bounded-memory streaming XLSX row reader."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_sheet_stream_reader_release(ptr)

    def next_row(self, cancel: CancelToken | None = None) -> tuple[int, list[Any]] | None:
        step = ctypes.c_uint32()
        row = _G.C_openxml_sheet_stream_row()
        row.hdr.struct_size = ctypes.sizeof(row)
        rc = self._core.lib.openxml_sheet_stream_reader_next_row(
            self._require(), ctypes.byref(step), ctypes.byref(row), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        if step.value == STREAM_STEP_EOF:
            return None
        if step.value != STREAM_STEP_ROW:
            return None
        out: list[Any] = []
        if row.cells.ptr and row.cells.len:
            stride = int(row.cells.elem_stride) or ctypes.sizeof(_G.C_openxml_sheet_stream_cell)
            ck = _G.ENUMS["CellValueKind"]
            for i in range(int(row.cells.len)):
                cell = _G.C_openxml_sheet_stream_cell.from_address(row.cells.ptr + i * stride)
                k = int(cell.kind)
                if k == ck["BLANK"]:
                    out.append(None)
                elif k == ck["NUMBER"]:
                    out.append(float(cell.number_value))
                elif k == ck["TEXT"] or k == ck["FORMULA"]:
                    out.append(read_c_str(cell.text))
                elif k == ck["BOOL"]:
                    out.append(bool(cell.bool_value))
                else:
                    out.append(None)
        return int(row.index_row0), out


class SlideReader(_OwnedHandle):
    """Streaming PresentationML slide reader."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_slide_reader_release(ptr)

    def next_page(self, cancel: CancelToken | None = None) -> dict[str, Any] | None:
        step = ctypes.c_uint32()
        page = _G.C_openxml_slide_stream_page()
        page.hdr.struct_size = ctypes.sizeof(page)
        rc = self._core.lib.openxml_slide_reader_next(
            self._require(), ctypes.byref(step), ctypes.byref(page), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        if step.value != _G.ENUMS["SlideStreamStep"]["SLIDE"]:
            return None
        return {
            "slide_index0": int(page.slide_index0),
            "slide_id": int(page.slide_id),
            "part_uri": read_c_str(page.part_uri),
            "name": read_c_str(page.name),
            "notes": read_c_str(page.notes),
        }


class WordStoryReader(_OwnedHandle):
    """Streaming WordprocessingML story paragraph reader."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_word_story_reader_release(ptr)

    def next_paragraph(self, cancel: CancelToken | None = None) -> dict[str, Any] | None:
        step = ctypes.c_uint32()
        para = _G.C_openxml_word_story_paragraph()
        para.hdr.struct_size = ctypes.sizeof(para)
        rc = self._core.lib.openxml_word_story_reader_next(
            self._require(), ctypes.byref(step), ctypes.byref(para), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        if step.value != _G.ENUMS["WordStoryStep"]["PARAGRAPH"]:
            return None
        return {
            "ordinal": int(para.ordinal),
            "part_uri": read_c_str(para.part_uri),
            "paragraph_id": read_c_str(para.paragraph_id),
            "record_id": read_c_str(para.record_id),
            "text": read_c_str(para.text),
            "table_depth": int(para.table_depth),
            "textbox_depth": int(para.textbox_depth),
            "scope": int(para.scope),
        }


class NativeDocument(_OwnedHandle):
    """Live document handle supporting direct L2 commands, MVCC views, and transactions."""

    def _release(self, ptr: ctypes.c_void_p) -> None:
        self._core.lib.openxml_doc_release(ptr)

    @property
    def state_and_revision(self) -> tuple[int, int]:
        st = ctypes.c_uint32()
        rev = ctypes.c_uint64()
        rc = self._core.lib.openxml_doc_state(self._require(), ctypes.byref(st), ctypes.byref(rev))
        self._core.raise_for_status(rc)
        return int(st.value), int(rev.value)

    @property
    def revision(self) -> int:
        return self.state_and_revision[1]

    @property
    def state(self) -> int:
        return self.state_and_revision[0]

    def info(self) -> dict[str, Any]:
        inf = _G.C_openxml_doc_info()
        inf.hdr.struct_size = ctypes.sizeof(inf)
        rc = self._core.lib.openxml_doc_info(self._require(), ctypes.byref(inf))
        self._core.raise_for_status(rc)
        return {
            "revision": int(inf.revision),
            "part_count": int(inf.part_count),
            "session": int(inf.session),
            "has_digital_signatures": bool(inf.has_digital_signatures),
            "encrypted": bool(inf.encrypted),
        }

    def borrow(self) -> _G.C_openxml_borrow:
        b = _G.C_openxml_borrow()
        rc = self._core.lib.openxml_doc_borrow(self._require(), ctypes.byref(b))
        self._core.raise_for_status(rc)
        return b

    def restrict_writes(self) -> None:
        rc = self._core.lib.openxml_doc_restrict_writes(self._require())
        self._core.raise_for_status(rc)

    def acquire_view(self) -> ReadView:
        vp = ctypes.c_void_p()
        rc = self._core.lib.openxml_view_acquire(self._require(), ctypes.byref(vp))
        self._core.raise_for_status(rc)
        return ReadView(self._core, vp)

    def begin_tx(self, expected: _G.C_openxml_borrow | None = None) -> Transaction:
        tp = ctypes.c_void_p()
        rc = self._core.lib.openxml_tx_begin(
            self._require(), ctypes.byref(expected) if expected is not None else None, ctypes.byref(tp)
        )
        self._core.raise_for_status(rc)
        return Transaction(self._core, tp)

    def part(self, uri: str, cancel: CancelToken | None = None) -> bytes:
        keep: list[Any] = []
        u = c_str(uri, keep)
        lease_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_part(
            self._require(), ctypes.byref(u), ctypes.byref(lease_ptr), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            return lease.bytes()

    def save_zip(self, cancel: CancelToken | None = None) -> bytes:
        lease_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_save_zip(
            self._require(), ctypes.byref(lease_ptr), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            return lease.bytes()

    def save_flat(self, cancel: CancelToken | None = None) -> bytes:
        lease_ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_save_flat(
            self._require(), ctypes.byref(lease_ptr), cancel._require() if cancel else None
        )
        self._core.raise_for_status(rc)
        with BlobLease(self._core, lease_ptr) as lease:
            return lease.bytes()

    def validate(
        self,
        *,
        tx: Transaction | None = None,
        capacity: int = 64,
        cancel: CancelToken | None = None,
    ) -> ValidationReport:
        rep = _G.C_openxml_validation_report()
        issues = (_G.C_openxml_validation_issue * capacity)() if capacity > 0 else None
        rc = self._core.lib.openxml_doc_validate(
            self._require(),
            tx._require() if tx else None,
            ctypes.byref(rep),
            issues,
            capacity,
            cancel._require() if cancel else None,
        )
        self._core.raise_for_status(rc)
        rows: list[dict[str, Any]] = []
        if issues is not None:
            for i in range(min(int(rep.reported), capacity)):
                iss = issues[i]
                rows.append({"code": int(iss.code), "introduced": bool(iss.introduced)})
        return ValidationReport(
            baseline_issues=int(rep.historical),
            total_issues=int(rep.current),
            introduced_issues=int(rep.introduced),
            truncated=bool(rep.truncated),
            issues=tuple(rows),
        )

    def exec(
        self,
        op: int | str,
        args: Mapping[str, Any] | None = None,
        *,
        tx: Transaction | None = None,
        cancel: CancelToken | None = None,
        wire: bool = False,
    ) -> EditReceipt | MatrixWriteReceipt:
        meta, req, keep = build_request(op, args, wire=wire)
        if not meta["mutates"]:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, f"{meta['op_key']} is a read-only query; use query()")
        err_ptr = ctypes.c_void_p()
        if meta["payload_class"] == "FAST_PATH_MATRIX":
            receipt = _G.C_openxml_matrix_write_receipt()
            rc = self._core.lib.openxml_cmd_exec_cancelable(
                self._require(),
                tx._require() if tx else None,
                meta["op_id"],
                ctypes.byref(req),
                ctypes.byref(receipt),
                ctypes.byref(err_ptr),
                cancel._require() if cancel else None,
            )
            _ = keep
            self._core.raise_for_status(rc, err_ptr, meta["op_key"])
            return MatrixWriteReceipt(
                revision=int(receipt.revision),
                processed=int(receipt.processed),
                failed_index0=int(receipt.failed_index0),
                status=int(receipt.status),
            )
        receipt = _G.C_openxml_edit_receipt()
        rc = self._core.lib.openxml_cmd_exec_cancelable(
            self._require(),
            tx._require() if tx else None,
            meta["op_id"],
            ctypes.byref(req),
            ctypes.byref(receipt),
            ctypes.byref(err_ptr),
            cancel._require() if cancel else None,
        )
        _ = keep
        self._core.raise_for_status(rc, err_ptr, meta["op_key"])
        return EditReceipt(revision=int(receipt.revision), changed=int(receipt.changed))

    def query(self, op: int | str, args: Mapping[str, Any] | None = None, *, wire: bool = False) -> Any:
        with self.acquire_view() as view:
            return view.query(op, args, wire=wire)

    def replay(self) -> "NativeDocument":
        out = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_replay(self._require(), ctypes.byref(out))
        self._core.raise_for_status(rc)
        return NativeDocument(self._core, out)

    def take_session(self, *, host_kind: int = 0, session_perms: int = 0x1F, host_perms: int = 0x1F) -> LiveSession:
        opts = _G.C_openxml_session_options()
        opts.hdr.struct_size = ctypes.sizeof(opts)
        opts.host_kind = int(host_kind)
        opts.session_perms = int(session_perms)
        opts.host_perms = int(host_perms)
        opts.present_bits[0] = (1 << 4) | (1 << 5) | (1 << 6)
        sp = ctypes.c_void_p()
        rc = self._core.lib.openxml_session_take(self._require(), ctypes.byref(opts), ctypes.byref(sp))
        self._core.raise_for_status(rc)
        return LiveSession(self._core, sp)


class Env(_OwnedHandle):
    """Isolated runtime environment owning budgets, blobs, and documents."""

    def __init__(self, core: CoreAbi, ptr: ctypes.c_void_p) -> None:
        super().__init__(core, ptr)

    @classmethod
    def create(
        cls,
        *,
        library_path: str | Path | None = None,
        limits: Mapping[str, int] | None = None,
    ) -> "Env":
        core = load_core(library_path)
        opts = None
        if limits:
            opts = _G.C_openxml_env_options()
            opts.hdr.struct_size = ctypes.sizeof(opts)
            rec = _G.RECORDS["EnvOptions"]
            for f in rec["fields"]:
                name = f["name"]
                if name in limits and limits[name] is not None:
                    setattr(opts, name, int(limits[name]))
                    word, bit = divmod(f["bit"], 64)
                    opts.present_bits[word] |= 1 << bit
        ptr = ctypes.c_void_p()
        rc = core.lib.openxml_env_create(ctypes.byref(opts) if opts is not None else None, ctypes.byref(ptr))
        core.raise_for_status(rc)
        return cls(core, ptr)

    def _release(self, ptr: ctypes.c_void_p) -> None:
        rc = self._core.lib.openxml_env_destroy(ptr)
        if rc != OK and rc != ERR_ENV_BUSY:
            self._core.raise_for_status(rc)

    def close(self) -> None:
        ptr = self._ptr
        if ptr is None or not ptr.value:
            self._ptr = None
            return
        rc = self._core.lib.openxml_env_destroy(ptr)
        if rc == OK:
            self._ptr = None
        else:
            self._core.raise_for_status(rc)

    @property
    def library_path(self) -> str:
        return str(self._core.path)

    def can_unload(self) -> bool:
        return self._core.lib.openxml_can_unload() == OK

    def budget(self, account: int | str) -> tuple[int, int]:
        acct = _G.ENUMS["Budget"][account] if isinstance(account, str) else int(account)
        used = ctypes.c_uint64()
        limit = ctypes.c_uint64()
        rc = self._core.lib.openxml_env_budget(self._require(), acct, ctypes.byref(used), ctypes.byref(limit))
        self._core.raise_for_status(rc)
        return int(used.value), int(limit.value)

    def all_budgets(self) -> dict[str, tuple[int, int]]:
        return {name: self.budget(val) for name, val in _G.ENUMS["Budget"].items()}

    def validate_package(self, data: bytes | bytearray | memoryview) -> int:
        raw = bytes(data)
        buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
        return int(self._core.lib.openxml_package_validate(self._require(), buf, len(raw)))

    def create_document(self) -> NativeDocument:
        ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_create(self._require(), ctypes.byref(ptr))
        self._core.raise_for_status(rc)
        return NativeDocument(self._core, ptr)

    def open_zip(self, data: bytes | bytearray | memoryview, cancel: CancelToken | None = None) -> NativeDocument:
        raw = bytes(data)
        buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
        ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_open_zip(
            self._require(), buf, len(raw), cancel._require() if cancel else None, ctypes.byref(ptr)
        )
        self._core.raise_for_status(rc)
        return NativeDocument(self._core, ptr)

    def open_flat(
        self,
        data: bytes | bytearray | memoryview | str,
        *,
        session: int = 0,
        cancel: CancelToken | None = None,
    ) -> NativeDocument:
        raw = data.encode("utf-8") if isinstance(data, str) else bytes(data)
        buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
        ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_doc_open_flat(
            self._require(), buf, len(raw), int(session), cancel._require() if cancel else None, ctypes.byref(ptr)
        )
        self._core.raise_for_status(rc)
        return NativeDocument(self._core, ptr)

    def open_file(self, path: str | Path, cancel: CancelToken | None = None) -> NativeDocument:
        return self.open_zip(Path(path).read_bytes(), cancel=cancel)

    def cancel_token(self) -> CancelToken:
        ptr = ctypes.c_void_p()
        rc = self._core.lib.openxml_cancel_create(self._require(), ctypes.byref(ptr))
        self._core.raise_for_status(rc)
        return CancelToken(self._core, ptr)

    def open_sheet_stream_writer(self, path: str | Path, cancel: CancelToken | None = None) -> SheetStreamWriter:
        keep: list[Any] = []
        p_str = c_str(str(path), keep)
        opts = _G.C_openxml_sheet_stream_writer_options()
        opts.hdr.struct_size = ctypes.sizeof(opts)
        wp = ctypes.c_void_p()
        rc = self._core.lib.openxml_sheet_stream_writer_create(
            self._require(), ctypes.byref(p_str), ctypes.byref(opts), cancel._require() if cancel else None, ctypes.byref(wp)
        )
        self._core.raise_for_status(rc)
        return SheetStreamWriter(self._core, wp)

    def open_sheet_stream_reader(
        self,
        path: str | Path,
        *,
        sheet_locator: str = "sheet:0",
        cancel: CancelToken | None = None,
    ) -> SheetStreamReader:
        keep: list[Any] = []
        p_str = c_str(str(path), keep)
        opts = _G.C_openxml_sheet_stream_reader_options()
        opts.hdr.struct_size = ctypes.sizeof(opts)
        opts.sheet_locator = c_str(sheet_locator, keep)
        opts.present_bits[0] = 1 << 0
        rp = ctypes.c_void_p()
        rc = self._core.lib.openxml_sheet_stream_reader_open(
            self._require(), ctypes.byref(p_str), ctypes.byref(opts), cancel._require() if cancel else None, ctypes.byref(rp)
        )
        self._core.raise_for_status(rc)
        return SheetStreamReader(self._core, rp)

    def open_slide_reader(self, path: str | Path, cancel: CancelToken | None = None) -> SlideReader:
        keep: list[Any] = []
        p_str = c_str(str(path), keep)
        opts = _G.C_openxml_slide_reader_options()
        opts.hdr.struct_size = ctypes.sizeof(opts)
        rp = ctypes.c_void_p()
        rc = self._core.lib.openxml_slide_reader_open(
            self._require(), ctypes.byref(p_str), ctypes.byref(opts), cancel._require() if cancel else None, ctypes.byref(rp)
        )
        self._core.raise_for_status(rc)
        return SlideReader(self._core, rp)

    def open_word_story_reader(self, path: str | Path, cancel: CancelToken | None = None) -> WordStoryReader:
        keep: list[Any] = []
        p_str = c_str(str(path), keep)
        opts = _G.C_openxml_word_story_reader_options()
        opts.hdr.struct_size = ctypes.sizeof(opts)
        rp = ctypes.c_void_p()
        rc = self._core.lib.openxml_word_story_reader_open(
            self._require(), ctypes.byref(p_str), ctypes.byref(opts), cancel._require() if cancel else None, ctypes.byref(rp)
        )
        self._core.raise_for_status(rc)
        return WordStoryReader(self._core, rp)

    def validate_command(self, op: int | str, args: Mapping[str, Any] | None = None, *, wire: bool = False) -> int:
        meta, req, keep = build_request(op, args, wire=wire)
        rc = int(self._core.lib.openxml_cmd_validate(meta["op_id"], ctypes.byref(req), ctypes.sizeof(req)))
        _ = keep
        return rc

    def operation_info(self, index: int) -> dict[str, Any]:
        info_p = self._core.lib.openxml_operation_at(int(index))
        if not info_p:
            raise IndexError(index)
        info = info_p.contents
        return {
            "op_id": int(info.op_id),
            "op_key": read_c_str(info.op_key),
            "partition": read_c_str(info.partition),
            "legacy_name": read_c_str(info.legacy_name),
            "wire_name": read_c_str(info.wire_name),
            "request_type": read_c_str(info.request_type),
            "request_size": int(info.request_size),
            "request_min_size": int(info.request_min_size),
            "min_abi_minor": int(info.min_abi_minor),
            "payload_class": int(info.payload_class),
            "mutates": bool(info.mutates),
            "available": bool(info.available),
        }

    def list_operations(self) -> list[dict[str, Any]]:
        count = int(self._core.lib.openxml_operation_count())
        return [self.operation_info(i) for i in range(count)]


class OmmlBuilder:
    """Ergonomic Python builder producing a nested OMML dict compatible with ``build_omml_tree``."""

    def __init__(self, *, display_mode: str = "INLINE", max_depth_limit: int = 64) -> None:
        self._display_mode = display_mode
        self._max_depth_limit = int(max_depth_limit)
        self._root: dict[str, Any] = {"kind": "ROOT", "role": "NONE", "children": []}
        self._stack: list[dict[str, Any]] = [self._root]

    def begin(self, kind: str, role: str = "BODY", props: Mapping[str, Any] | None = None) -> "OmmlBuilder":
        node: dict[str, Any] = {"kind": kind, "role": role, "children": []}
        if props is not None:
            node["props"] = dict(props)
        self._stack[-1]["children"].append(node)
        self._stack.append(node)
        return self

    def end(self) -> "OmmlBuilder":
        if len(self._stack) <= 1:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, "Unbalanced OmmlBuilder.end()")
        self._stack.pop()
        return self

    def run(self, text: str, role: str = "BODY") -> "OmmlBuilder":
        self._stack[-1]["children"].append({"kind": "RUN", "role": role, "text": text})
        return self

    def frac(self, num: str, den: str, role: str = "BODY") -> "OmmlBuilder":
        return self.begin("FRAC", role).run(num, "NUM").run(den, "DEN").end()

    def build(self) -> dict[str, Any]:
        if len(self._stack) != 1:
            raise OpenXmlError(ERR_INVALID_ARGUMENT, "Unclosed container node in OmmlBuilder")
        return {
            "root": self._root,
            "display_mode": self._display_mode,
            "max_depth_limit": self._max_depth_limit,
        }


__all__ = [
    "BlobLease",
    "CancelToken",
    "EditReceipt",
    "Env",
    "LiveSession",
    "MatrixWriteReceipt",
    "NativeDocument",
    "OmmlBuilder",
    "ReadView",
    "SheetStreamReader",
    "SheetStreamWriter",
    "SlideReader",
    "Stage",
    "Transaction",
    "ValidationReport",
    "WordStoryReader",
    "resolve_op",
]
