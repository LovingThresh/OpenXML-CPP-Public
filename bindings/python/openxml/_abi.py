"""Low-level ctypes loader and signature declarations for the OpenXML C ABI."""

from __future__ import annotations

import ctypes
from ctypes import (
    CFUNCTYPE,
    POINTER,
    c_char,
    c_char_p,
    c_int32,
    c_uint8,
    c_uint32,
    c_uint64,
    c_void_p,
)
import os
from pathlib import Path
import sys
from typing import Any

from . import _idl_generated as _G

EXPECTED_ABI_MAJOR: int = _G.ABI_MAJOR
EXPECTED_ABI_MINOR: int = _G.ABI_MINOR
EXPECTED_OP_COUNT: int = _G.OP_COUNT

TRIBOOL_UNSET = 0
TRIBOOL_NO = 1
TRIBOOL_YES = 2

OK = 0
ERR_INVALID_ARGUMENT = _G.ERROR_NAMES["OPENXML_ERR_INVALID_ARGUMENT"]
ERR_INVALID_UTF8_OR_XML = _G.ERROR_NAMES["OPENXML_ERR_INVALID_UTF8_OR_XML"]
ERR_ABI_STRUCT_MISMATCH = _G.ERROR_NAMES["OPENXML_ERR_ABI_STRUCT_MISMATCH"]
ERR_UNSUPPORTED_REQUIRED = _G.ERROR_NAMES["OPENXML_ERR_UNSUPPORTED_REQUIRED"]
ERR_FEATURE_DISABLED = _G.ERROR_NAMES["OPENXML_ERR_FEATURE_DISABLED"]
ERR_VALIDATION = _G.ERROR_NAMES["OPENXML_ERR_VALIDATION"]
ERR_READ_ONLY = _G.ERROR_NAMES["OPENXML_ERR_READ_ONLY"]
ERR_STALE_LOCATOR = _G.ERROR_NAMES["OPENXML_ERR_STALE_LOCATOR"]
ERR_DOC_DETACHED = _G.ERROR_NAMES["OPENXML_ERR_DOC_DETACHED"]
ERR_HOST_FENCE_CONFLICT = _G.ERROR_NAMES["OPENXML_ERR_HOST_FENCE_CONFLICT"]
ERR_MERGE_CELL_CONFLICT = _G.ERROR_NAMES["OPENXML_ERR_MERGE_CELL_CONFLICT"]
ERR_TX_CONFLICT = _G.ERROR_NAMES["OPENXML_ERR_TX_CONFLICT"]
ERR_BUDGET_EXCEEDED = _G.ERROR_NAMES["OPENXML_ERR_BUDGET_EXCEEDED"]
ERR_VIEW_PIN_BUDGET = _G.ERROR_NAMES["OPENXML_ERR_VIEW_PIN_BUDGET"]
ERR_ENV_BUSY = _G.ERROR_NAMES["OPENXML_ERR_ENV_BUSY"]
ERR_MALFORMED_ARCHIVE = _G.ERROR_NAMES["OPENXML_ERR_MALFORMED_ARCHIVE"]
ERR_SECURITY_LIMIT = _G.ERROR_NAMES["OPENXML_ERR_SECURITY_LIMIT"]
ERR_ENCRYPTED_PACKAGE = _G.ERROR_NAMES["OPENXML_ERR_ENCRYPTED_PACKAGE"]
ERR_CANCELLED = _G.ERROR_NAMES["OPENXML_ERR_CANCELLED"]
ERR_DOC_QUARANTINED = _G.ERROR_NAMES["OPENXML_ERR_DOC_QUARANTINED"]
ERR_PUBLISH_UNCERTAIN = _G.ERROR_NAMES["OPENXML_ERR_PUBLISH_UNCERTAIN"]
ERR_PUBLISH_IO = _G.ERROR_NAMES["OPENXML_ERR_PUBLISH_IO"]

STREAM_WRITE_CALLBACK = CFUNCTYPE(c_uint64, c_void_p, c_void_p, c_uint64)
STREAM_COMMIT_CALLBACK = CFUNCTYPE(c_uint32, c_void_p)
STREAM_ABORT_CALLBACK = CFUNCTYPE(None, c_void_p)
LIVE_EVENT_CALLBACK = CFUNCTYPE(None, c_void_p, c_uint32, c_uint64, c_int32)
LIVE_APPLY_CALLBACK = CFUNCTYPE(c_int32, c_void_p, c_void_p, c_void_p, c_void_p)

_C_STR = _G.C_openxml_str
_C_SLICE = _G.C_openxml_slice
_C_OP_INFO = _G.C_openxml_operation_info
_C_ENV_OPTIONS = _G.C_openxml_env_options
_C_OPEN_OPTIONS = _G.C_openxml_open_options
_C_DOC_INFO = _G.C_openxml_doc_info
_C_BORROW = _G.C_openxml_borrow
_C_ERROR_DETAIL = _G.C_openxml_error_detail
_C_VAL_REPORT = _G.C_openxml_validation_report
_C_VAL_ISSUE = _G.C_openxml_validation_issue
_C_PUBLISH_KEY = _G.C_openxml_publish_key
_C_PUBLISH_RECEIPT = _G.C_openxml_publish_receipt
_C_VIEW_PINS = _G.C_openxml_view_pins
_C_CHANGE_SET = _G.C_openxml_change_set
_C_PART_CHANGE = _G.C_openxml_part_change
_C_RESULT_VIEW = _G.C_openxml_result_view
_C_RESOLVED_STYLE = _G.C_openxml_resolved_run_style
_C_WORD_STYLE_CMD = _G.C_openxml_cmd_word_inspect_style
_C_WORD_WRITER_OPTS = _G.C_openxml_word_writer_options
_C_DURABLE_UID = _G.C_openxml_durable_uid
_C_CELL_VALUE = _G.C_openxml_cell_value
_C_SSW_OPTS = _G.C_openxml_sheet_stream_writer_options
_C_SSW_STATS = _G.C_openxml_sheet_stream_stats
_C_SSR_OPTS = _G.C_openxml_sheet_stream_reader_options
_C_SSR_ROW = _G.C_openxml_sheet_stream_row
_C_SLIDE_OPTS = _G.C_openxml_slide_reader_options
_C_SLIDE_PAGE = _G.C_openxml_slide_stream_page
_C_SLIDE_STATS = _G.C_openxml_slide_reader_stats
_C_STORY_OPTS = _G.C_openxml_word_story_reader_options
_C_STORY_PARA = _G.C_openxml_word_story_paragraph
_C_STORY_STATS = _G.C_openxml_word_story_reader_stats
_C_SHEET_RQUERY = _G.C_openxml_sheet_render_query
_C_SHEET_RLAYOUT = _G.C_openxml_sheet_render_layout_view
_C_SHEET_RSTYLES = _G.C_openxml_sheet_render_styles_view
_C_SHEET_RVALUES = _G.C_openxml_sheet_render_values_view
_C_DECK_RQUERY = _G.C_openxml_deck_render_query
_C_DECK_RPRES = _G.C_openxml_deck_render_presentation_view
_C_DECK_RSLIDE = _G.C_openxml_deck_render_slide_view
_C_WORD_RQUERY = _G.C_openxml_word_render_query
_C_WORD_RSTYLES = _G.C_openxml_word_render_styles_view
_C_WORD_RNUM = _G.C_openxml_word_render_numbering_view
_C_WORD_RLAYOUT = _G.C_openxml_word_render_layout_view
_C_WORD_RTABLES = _G.C_openxml_word_render_tables_view
_C_WORD_RTEXT = _G.C_openxml_word_render_text_view
_C_WORD_RFIELDS = _G.C_openxml_word_render_fields_view
_C_WORD_RBM = _G.C_openxml_word_render_bookmarks_view
_C_WORD_RMEDIA = _G.C_openxml_word_render_media_view
_C_SESSION_OPTS = _G.C_openxml_session_options
_C_SESSION_INFO = _G.C_openxml_session_info
_C_HOST_FENCE = _G.C_openxml_host_fence
_C_LIVE_PATCH = _G.C_openxml_live_patch_info


def error_name(code: int) -> str:
    """Return the canonical C ABI constant name for an error code."""
    info = _G.ERRORS.get(code)
    return info[0] if info else f"OPENXML_ERR_{code}"


def error_category(code: int) -> str:
    info = _G.ERRORS.get(code)
    return info[1] if info else "UNKNOWN"


def error_retryable(code: int) -> bool:
    info = _G.ERRORS.get(code)
    return bool(info[2]) if info else False


class LibraryNotFound(ImportError):
    """Raised when the native OpenXML shared library cannot be located."""


class AbiMismatch(ImportError):
    """Raised when the loaded shared library does not expose C ABI."""


class HandleClosed(ValueError):
    """Raised when operating on a closed or released native handle."""


class OpenXmlError(RuntimeError):
    """Structured error raised when a C ABI call returns a non-zero code."""

    def __init__(
        self,
        code: int,
        message: str = "",
        *,
        path: str = "",
        phase: int = 0,
        category: str | None = None,
        retryable: bool | None = None,
    ) -> None:
        self.code = int(code)
        self.status = self.code
        self.code_name = error_name(self.code)
        self.status_name = self.code_name
        self.category = category if category is not None else error_category(self.code)
        self.retryable = bool(retryable) if retryable is not None else error_retryable(self.code)
        self.path = path
        self.phase = int(phase)
        self.detail = message
        parts = [f"{self.code_name} ({self.code})"]
        if path:
            parts.append(f"at {path}")
        if message:
            parts.append(message)
        super().__init__(": ".join(parts))


class CabiError(OpenXmlError):
    """Compatibility alias carrying both ``status``/``status_name`` and native diagnostics."""


def _shared_lib_filename(stem: str) -> str:
    if sys.platform == "win32":
        return f"{stem}.dll"
    if sys.platform == "darwin":
        return f"lib{stem}.dylib"
    return f"lib{stem}.so"


_DLL_DIR_HANDLES: list[Any] = []


def _register_dll_dir(directory: Path) -> None:
    if sys.platform == "win32" and hasattr(os, "add_dll_directory") and directory.is_dir():
        _DLL_DIR_HANDLES.append(os.add_dll_directory(str(directory)))


def locate_core_library() -> Path:
    """Resolve the native core shared library path without loading it."""
    env_lib = os.environ.get("OPENXML_LIBRARY", "").strip()
    if env_lib:
        p = Path(env_lib).expanduser()
        if p.is_file():
            return p.resolve()
        raise LibraryNotFound(f"OPENXML_LIBRARY does not exist: {p}")

    fname = _shared_lib_filename("openxml")
    candidates: list[Path] = []
    env_dir = os.environ.get("OPENXML_DLL_DIR", "").strip()
    if env_dir:
        candidates.append(Path(env_dir).expanduser() / fname)
    pkg_dir = Path(__file__).resolve().parent
    candidates.append(pkg_dir / "_native" / fname)
    for cand in candidates:
        if cand.is_file():
            return cand.resolve()
    searched = ", ".join(str(c) for c in candidates) or "<none>"
    raise LibraryNotFound(
        f"Cannot locate {fname}. Set OPENXML_LIBRARY or OPENXML_DLL_DIR. Searched: {searched}"
    )


def _configure_signatures(lib: ctypes.CDLL) -> None:
    """Attach exact argtypes/restype for all 126 C ABI exports."""
    vp = c_void_p
    pvp = POINTER(c_void_p)
    pu8 = POINTER(c_uint8)
    pu32 = POINTER(c_uint32)
    pu64 = POINTER(c_uint64)
    pstr = POINTER(_C_STR)

    sigs: list[tuple[str, list[Any], Any]] = [
        # Catalog & dispatch
        ("openxml_operation_count", [], c_uint32),
        ("openxml_operation_at", [c_uint32], POINTER(_C_OP_INFO)),
        ("openxml_cmd_validate", [c_uint32, vp, c_uint32], c_int32),
        ("openxml_view_exec", [vp, c_uint32, vp, pvp, pvp], c_int32),
        # Environment & budgets
        ("openxml_env_create", [POINTER(_C_ENV_OPTIONS), pvp], c_int32),
        ("openxml_env_destroy", [vp], c_int32),
        ("openxml_can_unload", [], c_int32),
        ("openxml_env_budget", [vp, c_uint32, pu64, pu64], c_int32),
        ("openxml_env_record", [vp, c_uint32], c_int32),
        # Replay & borrow
        ("openxml_doc_replay", [vp, pvp], c_int32),
        ("openxml_doc_borrow", [vp, POINTER(_C_BORROW)], c_int32),
        ("openxml_doc_check", [vp, POINTER(_C_BORROW)], c_int32),
        # Cancel & errors
        ("openxml_cancel_create", [vp, pvp], c_int32),
        ("openxml_cancel_request", [vp], c_int32),
        ("openxml_cancel_poll", [vp], c_int32),
        ("openxml_cancel_release", [vp], None),
        ("openxml_error_detail", [vp, POINTER(_C_ERROR_DETAIL)], c_int32),
        ("openxml_error_release", [vp], None),
        # Command execution
        ("openxml_cmd_exec", [vp, vp, c_uint32, vp, vp, pvp], c_int32),
        ("openxml_cmd_exec_cancelable", [vp, vp, c_uint32, vp, vp, pvp, vp], c_int32),
        # Document state & validation
        ("openxml_doc_state", [vp, pu32, pu64], c_int32),
        ("openxml_doc_restrict_writes", [vp], c_int32),
        ("openxml_doc_validate", [vp, vp, POINTER(_C_VAL_REPORT), POINTER(_C_VAL_ISSUE), c_uint32, vp], c_int32),
        ("openxml_package_validate", [vp, vp, c_uint64], c_int32),
        ("openxml_doc_snapshot", [vp, c_char_p, c_uint64, pu64], c_int32),
        ("openxml_doc_info", [vp, POINTER(_C_DOC_INFO)], c_int32),
        ("openxml_doc_session", [vp, pu32], c_int32),
        # Transactions & staging
        ("openxml_tx_begin", [vp, POINTER(_C_BORROW), pvp], c_int32),
        ("openxml_tx_write_xml", [vp, pstr, pstr, vp], c_int32),
        ("openxml_tx_savepoint", [vp, pu64], c_int32),
        ("openxml_tx_rollback_to", [vp, c_uint64], c_int32),
        ("openxml_tx_prepare", [vp, pu64, vp], c_int32),
        ("openxml_tx_publish", [vp, c_uint64], c_int32),
        ("openxml_tx_rollback", [vp], c_int32),
        ("openxml_tx_release", [vp], None),
        ("openxml_tx_stage", [vp, c_uint32, POINTER(_C_PUBLISH_KEY), c_uint32, vp, pvp], c_int32),
        ("openxml_stage_preview", [vp, pvp], c_int32),
        ("openxml_stage_sha256", [vp, c_char_p, c_uint32], c_int32),
        ("openxml_stage_finalize_memory", [vp, pvp, POINTER(_C_PUBLISH_RECEIPT)], c_int32),
        ("openxml_stage_finalize_file", [vp, pstr, pstr, POINTER(_C_PUBLISH_RECEIPT)], c_int32),
        ("openxml_stage_finalize_stream", [vp, vp, STREAM_WRITE_CALLBACK, STREAM_COMMIT_CALLBACK, STREAM_ABORT_CALLBACK, POINTER(_C_PUBLISH_RECEIPT)], c_int32),
        ("openxml_stage_release", [vp], None),
        # Open / save / parts / blobs
        ("openxml_doc_open_flat", [vp, vp, c_uint64, c_uint32, vp, pvp], c_int32),
        ("openxml_doc_open_flat_ex", [vp, vp, c_uint64, POINTER(_C_OPEN_OPTIONS), vp, pvp], c_int32),
        ("openxml_doc_save_flat", [vp, pvp, vp], c_int32),
        ("openxml_doc_open_zip", [vp, vp, c_uint64, vp, pvp], c_int32),
        ("openxml_doc_open_zip_ex", [vp, vp, c_uint64, POINTER(_C_OPEN_OPTIONS), vp, pvp], c_int32),
        ("openxml_doc_save_zip", [vp, pvp, vp], c_int32),
        ("openxml_doc_part", [vp, pstr, pvp, vp], c_int32),
        ("openxml_blob_data", [vp, pvp, pu64], c_int32),
        ("openxml_blob_release", [vp], None),
        ("openxml_doc_create", [vp, pvp], c_int32),
        ("openxml_doc_release", [vp], None),
        # ReadView & results
        ("openxml_view_acquire", [vp, pvp], c_int32),
        ("openxml_doc_view_pins", [vp, POINTER(_C_VIEW_PINS)], c_int32),
        ("openxml_view_borrow", [vp, POINTER(_C_BORROW)], c_int32),
        ("openxml_view_changes", [vp, POINTER(_C_BORROW), POINTER(_C_CHANGE_SET), POINTER(_C_PART_CHANGE), c_uint32], c_int32),
        ("openxml_view_snapshot", [vp, c_char_p, c_uint64, pu64], c_int32),
        ("openxml_view_part", [vp, pstr, pvp, vp], c_int32),
        ("openxml_view_release", [vp], None),
        ("openxml_view_inspect_word_style", [vp, POINTER(_C_WORD_STYLE_CMD), pvp, pvp], c_int32),
        ("openxml_result_as_word_style", [vp], POINTER(_C_RESOLVED_STYLE)),
        ("openxml_result_as_value", [vp], POINTER(_C_RESULT_VIEW)),
        ("openxml_result_release", [vp], None),
        # Reserved word writer & UID
        ("openxml_word_writer_create", [vp, POINTER(_C_WORD_WRITER_OPTS), pvp], c_int32),
        ("openxml_word_writer_release", [vp], None),
        ("openxml_durable_uid_validate", [POINTER(_C_DURABLE_UID)], c_int32),
        # Sheet streaming writer & reader
        ("openxml_sheet_stream_writer_create", [vp, pstr, POINTER(_C_SSW_OPTS), vp, pvp], c_int32),
        ("openxml_sheet_stream_writer_begin_sheet", [vp, pstr, vp], c_int32),
        ("openxml_sheet_stream_writer_write_row", [vp, POINTER(_C_CELL_VALUE), c_uint32, vp], c_int32),
        ("openxml_sheet_stream_writer_end_sheet", [vp, vp], c_int32),
        ("openxml_sheet_stream_writer_finish", [vp, POINTER(_C_SSW_STATS), vp], c_int32),
        ("openxml_sheet_stream_writer_abort", [vp], c_int32),
        ("openxml_sheet_stream_writer_release", [vp], None),
        ("openxml_sheet_stream_reader_open", [vp, pstr, POINTER(_C_SSR_OPTS), vp, pvp], c_int32),
        ("openxml_sheet_stream_reader_next_row", [vp, pu32, POINTER(_C_SSR_ROW), vp], c_int32),
        ("openxml_sheet_stream_reader_stats", [vp, POINTER(_C_SSW_STATS)], c_int32),
        ("openxml_sheet_stream_reader_release", [vp], None),
        # Slide streaming reader
        ("openxml_slide_reader_open", [vp, pstr, POINTER(_C_SLIDE_OPTS), vp, pvp], c_int32),
        ("openxml_slide_reader_next", [vp, pu32, POINTER(_C_SLIDE_PAGE), vp], c_int32),
        ("openxml_slide_reader_skip", [vp, c_uint32, pu32, vp], c_int32),
        ("openxml_slide_reader_stats", [vp, POINTER(_C_SLIDE_STATS)], c_int32),
        ("openxml_slide_reader_release", [vp], None),
        # Word story streaming reader
        ("openxml_word_story_reader_open", [vp, pstr, POINTER(_C_STORY_OPTS), vp, pvp], c_int32),
        ("openxml_word_story_reader_next", [vp, pu32, POINTER(_C_STORY_PARA), vp], c_int32),
        ("openxml_word_story_reader_skip", [vp, c_uint64, pu64, vp], c_int32),
        ("openxml_word_story_reader_stats", [vp, POINTER(_C_STORY_STATS)], c_int32),
        ("openxml_word_story_reader_release", [vp], None),
        # RenderView projections (Sheet / Deck / Word)
        ("openxml_view_project_sheet_layout", [vp, POINTER(_C_SHEET_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_sheet_styles", [vp, POINTER(_C_SHEET_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_sheet_values", [vp, POINTER(_C_SHEET_RQUERY), pvp, pvp], c_int32),
        ("openxml_result_as_sheet_layout", [vp], POINTER(_C_SHEET_RLAYOUT)),
        ("openxml_result_as_sheet_styles", [vp], POINTER(_C_SHEET_RSTYLES)),
        ("openxml_result_as_sheet_values", [vp], POINTER(_C_SHEET_RVALUES)),
        ("openxml_view_project_deck_presentation", [vp, pvp, pvp], c_int32),
        ("openxml_view_project_deck_slide", [vp, POINTER(_C_DECK_RQUERY), pvp, pvp], c_int32),
        ("openxml_result_as_deck_presentation", [vp], POINTER(_C_DECK_RPRES)),
        ("openxml_result_as_deck_slide", [vp], POINTER(_C_DECK_RSLIDE)),
        ("openxml_view_project_word_styles", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_numbering", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_layout", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_tables", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_text", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_fields", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_bookmarks", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_view_project_word_media", [vp, POINTER(_C_WORD_RQUERY), pvp, pvp], c_int32),
        ("openxml_result_as_word_styles", [vp], POINTER(_C_WORD_RSTYLES)),
        ("openxml_result_as_word_numbering", [vp], POINTER(_C_WORD_RNUM)),
        ("openxml_result_as_word_layout", [vp], POINTER(_C_WORD_RLAYOUT)),
        ("openxml_result_as_word_tables", [vp], POINTER(_C_WORD_RTABLES)),
        ("openxml_result_as_word_text", [vp], POINTER(_C_WORD_RTEXT)),
        ("openxml_result_as_word_fields", [vp], POINTER(_C_WORD_RFIELDS)),
        ("openxml_result_as_word_bookmarks", [vp], POINTER(_C_WORD_RBM)),
        ("openxml_result_as_word_media", [vp], POINTER(_C_WORD_RMEDIA)),
        # Live host session bridge
        ("openxml_session_take", [vp, POINTER(_C_SESSION_OPTS), pvp], c_int32),
        ("openxml_session_attach", [vp, POINTER(_C_SESSION_OPTS), pvp], c_int32),
        ("openxml_session_detach", [vp], c_int32),
        ("openxml_session_release", [vp], None),
        ("openxml_session_info", [vp, POINTER(_C_SESSION_INFO)], c_int32),
        ("openxml_session_restrict_perms", [vp, c_uint32], c_int32),
        ("openxml_session_canonical_sha256", [vp, c_char_p, c_uint32], c_int32),
        ("openxml_session_check_fence", [vp, POINTER(_C_HOST_FENCE)], c_int32),
        ("openxml_session_sync_fence", [vp, POINTER(_C_HOST_FENCE)], c_int32),
        ("openxml_session_view_acquire", [vp, pvp], c_int32),
        ("openxml_session_cmd_exec", [vp, POINTER(_C_HOST_FENCE), c_uint32, vp, vp, pvp, vp], c_int32),
        ("openxml_session_publish_patch", [vp, POINTER(_C_HOST_FENCE), LIVE_APPLY_CALLBACK, vp, POINTER(_C_LIVE_PATCH), pvp, pvp, pvp, vp], c_int32),
    ]
    _ = pu8  # reserved for callers importing helper aliases
    _ = c_char
    for name, argtypes, restype in sigs:
        try:
            fn = getattr(lib, name)
        except AttributeError as exc:
            raise AbiMismatch(f"Loaded library is missing C ABI export: {name}") from exc
        fn.argtypes = argtypes
        fn.restype = restype


class CoreAbi:
    """Loaded singleton wrapper around the native ``openxml`` shared library."""

    def __init__(self, path: Path) -> None:
        self.path = path
        _register_dll_dir(path.parent)
        self.lib = ctypes.CDLL(str(path))
        if not hasattr(self.lib, "openxml_operation_count"):
            raise AbiMismatch(f"{path} is not an OpenXML C ABI library (missing openxml_operation_count)")
        _configure_signatures(self.lib)
        count = int(self.lib.openxml_operation_count())
        if count < EXPECTED_OP_COUNT:
            raise AbiMismatch(
                f"Expected at least {EXPECTED_OP_COUNT} C ABI operations in {path}, found {count}"
            )

    def raise_for_status(self, code: int, err_ptr: c_void_p | None = None, context: str = "") -> None:
        """Raise :class:`OpenXmlError` for any non-zero C ABI return code."""
        if code == OK:
            return
        path = ""
        phase = 0
        cat: str | None = None
        retryable: bool | None = None
        if err_ptr and err_ptr.value:
            detail = _C_ERROR_DETAIL()
            try:
                if self.lib.openxml_error_detail(err_ptr, ctypes.byref(detail)) == OK:
                    phase = int(detail.phase)
                    cat = _G.ERROR_CATEGORIES.get(int(detail.category), error_category(code))
                    retryable = bool(detail.retryable)
                    if detail.path.ptr and detail.path.byte_len:
                        path = ctypes.string_at(detail.path.ptr, detail.path.byte_len).decode("utf-8", errors="replace")
            finally:
                self.lib.openxml_error_release(err_ptr)
        raise OpenXmlError(code, context, path=path, phase=phase, category=cat, retryable=retryable)


_CORE_CACHE: dict[Path, CoreAbi] = {}


def load_core(path: Path | str | None = None) -> CoreAbi:
    """Return a cached :class:`CoreAbi` instance for the resolved library path."""
    resolved = Path(path).resolve() if path is not None else locate_core_library()
    cached = _CORE_CACHE.get(resolved)
    if cached is None:
        cached = CoreAbi(resolved)
        _CORE_CACHE[resolved] = cached
    return cached


def c_str(value: str | bytes, keepalive: list[Any] | None = None) -> _C_STR:
    """Encode a UTF-8 string into an ``openxml_str_t`` and pin its backing buffer."""
    raw = value if isinstance(value, (bytes, bytearray)) else value.encode("utf-8")
    if isinstance(raw, bytearray):
        raw = bytes(raw)
    if not raw:
        return _C_STR(0, 0, 0)
    buf = ctypes.create_string_buffer(raw, len(raw))
    if keepalive is not None:
        keepalive.append(buf)
    return _C_STR(ctypes.addressof(buf), len(raw), 0)


def read_c_str(s: _C_STR) -> str:
    """Decode an ``openxml_str_t`` into a Python ``str``."""
    if not s.ptr or not s.byte_len:
        return ""
    return ctypes.string_at(s.ptr, s.byte_len).decode("utf-8")
