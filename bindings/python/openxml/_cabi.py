"""Native compatibility facade over OpenXML-CPP single-boundary C ABI.

Every call dispatches directly into the native ``openxml`` shared library
through :mod:`openxml._backend`.
"""

from __future__ import annotations

import ctypes
from ctypes import c_char_p, c_int, c_size_t, c_void_p
import json
from typing import Any, Callable

from . import _abi as _abi_mod
from . import _idl_generated as _G
from ._abi import AbiMismatch, HandleClosed, LibraryNotFound, OpenXmlError

CANDIDATE_VALIDATOR_CALLBACK = ctypes.CFUNCTYPE(c_int, c_char_p, c_char_p, c_void_p, c_void_p, c_size_t)

EXPECTED_ABI_MAJOR = _G.ABI_MAJOR
EXPECTED_ABI_VERSION = (_G.ABI_MAJOR << 16) | _G.ABI_MINOR

OPENXML_OK = 0
OPENXML_ERROR_INVALID_ARGUMENT = 100
OPENXML_ERROR_OUT_OF_RANGE = 102
OPENXML_ERROR_NOT_FOUND = 202
OPENXML_ERROR_CONFLICT = 203
OPENXML_ERROR_STALE_ID = 204
OPENXML_ERROR_IO = 300
OPENXML_ERROR_ACCESS_DENIED = 301
OPENXML_ERROR_NOT_A_PACKAGE = 302
OPENXML_ERROR_PARSE = 401
OPENXML_ERROR_NOT_SUPPORTED = 500
OPENXML_ERROR_LIMIT_EXCEEDED = 502
OPENXML_ERROR_CANCELLED = 503
OPENXML_ERROR_INTERNAL = 900

STATUS_NAMES: dict[int, str] = {
    0: "OPENXML_OK",
    100: "OPENXML_ERROR_INVALID_ARGUMENT",
    101: "OPENXML_ERROR_INVALID_HANDLE",
    102: "OPENXML_ERROR_OUT_OF_RANGE",
    103: "OPENXML_ERROR_STRUCT_SIZE_MISMATCH",
    104: "OPENXML_ERROR_BUFFER_TOO_SMALL",
    200: "OPENXML_ERROR_NOT_INITIALIZED",
    201: "OPENXML_ERROR_INVALID_STATE",
    202: "OPENXML_ERROR_NOT_FOUND",
    203: "OPENXML_ERROR_CONFLICT",
    204: "OPENXML_ERROR_STALE_ID",
    300: "OPENXML_ERROR_IO",
    301: "OPENXML_ERROR_ACCESS_DENIED",
    302: "OPENXML_ERROR_NOT_A_PACKAGE",
    303: "OPENXML_ERROR_PART_NOT_FOUND",
    304: "OPENXML_ERROR_RELATIONSHIP_BROKEN",
    400: "OPENXML_ERROR_XML_MALFORMED",
    401: "OPENXML_ERROR_PARSE",
    402: "OPENXML_ERROR_SCHEMA_VIOLATION",
    500: "OPENXML_ERROR_NOT_SUPPORTED",
    501: "OPENXML_ERROR_OUT_OF_MEMORY",
    502: "OPENXML_ERROR_LIMIT_EXCEEDED",
    503: "OPENXML_ERROR_CANCELLED",
    504: "OPENXML_ERROR_TIMEOUT",
    900: "OPENXML_ERROR_INTERNAL",
}

AGENT_ERROR_TO_STATUS: dict[str, int] = {
    "E_PARSE": OPENXML_ERROR_PARSE,
    "E_SCHEMA": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_INVALID_RANGE_REF": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_SHEET_NAME_INVALID": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_SHEET_NAME_CONFLICT": OPENXML_ERROR_CONFLICT,
    "E_RANGE_SHAPE_MISMATCH": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_FORMULA_PARSE_ERROR": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_INVALID_SNAPSHOT_OPTIONS": OPENXML_ERROR_INVALID_ARGUMENT,
    "E_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_SESSION_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_BLOCK_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_SHEET_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_SHEET_RANGE_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_SLIDE_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_SHAPE_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_LAYOUT_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_PLACEHOLDER_NOT_FOUND": OPENXML_ERROR_NOT_FOUND,
    "E_STALE": OPENXML_ERROR_STALE_ID,
    "E_SAVE_CONFLICT": OPENXML_ERROR_CONFLICT,
    "E_CONFLICT": OPENXML_ERROR_CONFLICT,
    "E_AMBIGUOUS_TARGET": OPENXML_ERROR_CONFLICT,
    "E_IO": OPENXML_ERROR_IO,
    "E_CANCELLED": OPENXML_ERROR_CANCELLED,
    "E_SNAPSHOT_CURSOR_STALE": OPENXML_ERROR_STALE_ID,
    "E_PATH_NOT_ALLOWED": OPENXML_ERROR_ACCESS_DENIED,
    "E_CORRUPT_PACKAGE": OPENXML_ERROR_NOT_A_PACKAGE,
    "E_UNSUPPORTED_FORMAT": OPENXML_ERROR_NOT_A_PACKAGE,
    "E_UNKNOWN_OP": OPENXML_ERROR_NOT_SUPPORTED,
    "E_VERSION": OPENXML_ERROR_NOT_SUPPORTED,
    "E_PROTOCOL_VERSION_UNSUPPORTED": OPENXML_ERROR_NOT_SUPPORTED,
    "E_LIMIT": OPENXML_ERROR_LIMIT_EXCEEDED,
    "E_READ_ONLY": OPENXML_ERROR_CONFLICT,
    "E_VALIDATION": OPENXML_ERROR_INVALID_ARGUMENT,
}

ABI_CODE_TO_AGENT_ERROR: dict[int, str] = {
    1001: "E_SCHEMA",
    1002: "E_PARSE",
    1003: "E_SCHEMA",
    1004: "E_UNKNOWN_OP",
    1005: "E_UNKNOWN_OP",
    1006: "E_VALIDATION",
    1007: "E_CONFLICT",
    2001: "E_STALE",
    2002: "E_STALE",
    2003: "E_CONFLICT",
    2004: "E_CONFLICT",
    2005: "E_CONFLICT",
    3001: "E_LIMIT",
    3002: "E_LIMIT",
    3003: "E_CONFLICT",
    3004: "E_CORRUPT_PACKAGE",
    3005: "E_LIMIT",
    3006: "E_UNSUPPORTED_FORMAT",
    4001: "E_CANCELLED",
    5001: "E_CORRUPT_PACKAGE",
    6001: "E_IO",
    6002: "E_IO",
}

WORD_OUTCOME_NAMES: dict[int, str] = {
    0: "applied",
    1: "malformed_unit_id",
    2: "malformed_segment_id",
    3: "unit_not_found",
    4: "segment_out_of_range",
    5: "no_op",
    6: "version_mismatch",
    7: "stale",
}
SHEET_OUTCOME_NAMES: dict[int, str] = {
    0: "applied",
    1: "sheet_not_found",
    2: "invalid_ref",
    3: "stale",
    4: "unsupported",
    5: "no_op",
}
DECK_OUTCOME_NAMES: dict[int, str] = {
    0: "applied",
    1: "slide_not_found",
    2: "shape_not_found",
    3: "paragraph_not_found",
    4: "stale",
    5: "unsupported",
    6: "no_op",
}
REPORT_KIND_NAMES: dict[int, str] = {0: "word", 1: "sheet", 2: "deck"}


def agent_error_status(code: str) -> int:
    return AGENT_ERROR_TO_STATUS.get(code, OPENXML_ERROR_INTERNAL)


def agent_error_outcome_name(code: str, kind: int = 0) -> str:
    if code in ("E_STALE", "E_SNAPSHOT_CURSOR_STALE", "E_SAVE_CONFLICT"):
        return "stale"
    if code == "E_BLOCK_NOT_FOUND":
        return "unit_not_found"
    if code in ("E_SHEET_NOT_FOUND", "E_SHEET_RANGE_NOT_FOUND"):
        return "sheet_not_found"
    if code == "E_INVALID_RANGE_REF":
        return "invalid_ref"
    if code == "E_SLIDE_NOT_FOUND":
        return "slide_not_found"
    if code == "E_SHAPE_NOT_FOUND":
        return "shape_not_found"
    return code.lower() if code else "failed"


def status_name(status: int) -> str:
    if status in STATUS_NAMES:
        return STATUS_NAMES[status]
    if status in _G.ERRORS:
        return _G.ERRORS[status][0]
    return f"OPENXML_ERROR_{status}"


def outcome_name(report_kind: int, code: int) -> str:
    if report_kind == 1:
        table = SHEET_OUTCOME_NAMES
    elif report_kind == 2:
        table = DECK_OUTCOME_NAMES
    else:
        table = WORD_OUTCOME_NAMES
    return table.get(code, f"UNKNOWN({code})")


class CabiError(OpenXmlError):
    """Raised when the native engine rejects an operation."""

    def __init__(self, status: int, message: str = "") -> None:
        self.code = int(status)
        self.status = self.code
        self.code_name = status_name(self.code)
        self.status_name = self.code_name
        self.category = _abi_mod.error_category(self.code)
        self.retryable = _abi_mod.error_retryable(self.code)
        self.path = ""
        self.phase = 0
        self.detail = message or self.status_name
        # Skip OpenXmlError.__init__ so status_name stays canonical for both v3/native codes.
        RuntimeError.__init__(self, f"{self.status_name} ({self.status}): {self.detail}")


class _Cabi:
    """Thin native-backed facade matching the session call surface used by high-level modules."""

    def __init__(self, core: Any = None, agent: Any = None, core_path: str = "", agent_path: str = "") -> None:
        from ._backend import get_backend

        self._backend = get_backend()
        self.core = core if core is not None else self._backend.core.lib
        self.agent = agent if agent is not None else self.core
        self.core_path = core_path or str(self._backend.core.path)
        self.agent_path = agent_path or self.core_path
        if EXPECTED_ABI_MAJOR != _G.ABI_MAJOR:
            raise AbiMismatch(f"Expected ABI major {_G.ABI_MAJOR}, configured {EXPECTED_ABI_MAJOR}")

    def version_string(self) -> bytes:
        return f"{_G.ABI_MAJOR}.{_G.ABI_MINOR}.{_G.ABI_PATCH}".encode("utf-8")

    def get_abi_version(self) -> int:
        return (_G.ABI_MAJOR << 16) | _G.ABI_MINOR

    def call_json(self, fn: Callable[..., dict[str, Any]], payload: bytes | None = None, *extra: Any) -> dict[str, Any]:
        return fn(payload, *extra)

    def _merge_session_payload(self, session_id: bytes | None, payload: bytes | None) -> bytes | None:
        if payload is None:
            return session_id
        if not session_id:
            return payload
        sid = session_id.decode("utf-8", errors="replace")
        # Inject session_id textually so duplicate keys in the raw JSON survive for strict parsing.
        raw = payload.decode("utf-8", errors="replace")
        stripped = raw.lstrip()
        if stripped.startswith("{") and '"session_id"' not in raw:
            rest = stripped[1:]
            sep = "," if rest.lstrip() and not rest.lstrip().startswith("}") else ""
            return (f'{{"session_id":{json.dumps(sid)}{sep}{rest}').encode("utf-8")
        return payload

    def agent_manifest_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.manifest()

    def agent_list_ops_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.list_ops(payload)

    def agent_describe_op_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.describe_op(payload)

    def agent_negotiate_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.negotiate(payload)

    def agent_export_mcp_tools_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.export_mcp_tools(payload)

    def agent_validate_op_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.validate_op(payload)

    def agent_validate_request_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.validate_request(payload)

    def package_create_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_create(payload)

    def package_open_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_open(payload)

    def package_close_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_close(payload)

    def package_save_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_save(payload)

    def package_commit_json(self, payload: bytes | None = None, cb_ptr: Any = None, user_data: Any = None) -> dict[str, Any]:
        return self._backend.package_commit(payload, cb_ptr, user_data)

    def package_validate_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_validate(payload)

    def package_apply_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_apply(self._merge_session_payload(session_id, payload))

    def package_extract_text_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_extract_text(payload)

    def package_extract_markdown_json(self, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_extract_markdown(payload)

    def word_snapshot_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.word_snapshot(self._merge_session_payload(session_id, payload))

    def word_outline_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.word_outline(self._merge_session_payload(session_id, payload))

    def word_apply_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_apply(self._merge_session_payload(session_id, payload))

    def sheet_snapshot_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.sheet_snapshot(self._merge_session_payload(session_id, payload))

    def sheet_read_range_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.sheet_read_range(self._merge_session_payload(session_id, payload))

    def sheet_apply_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_apply(self._merge_session_payload(session_id, payload))

    def deck_snapshot_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.deck_snapshot(self._merge_session_payload(session_id, payload))

    def deck_apply_json(self, session_id: bytes | None = None, payload: bytes | None = None) -> dict[str, Any]:
        return self._backend.package_apply(self._merge_session_payload(session_id, payload))


_CABI_SINGLETON: _Cabi | None = None


def cabi() -> _Cabi:
    global _CABI_SINGLETON
    if _CABI_SINGLETON is None:
        _CABI_SINGLETON = _Cabi()
    return _CABI_SINGLETON


__all__ = [
    "CANDIDATE_VALIDATOR_CALLBACK",
    "EXPECTED_ABI_MAJOR",
    "EXPECTED_ABI_VERSION",
    "OPENXML_OK",
    "OPENXML_ERROR_INVALID_ARGUMENT",
    "OPENXML_ERROR_OUT_OF_RANGE",
    "OPENXML_ERROR_NOT_FOUND",
    "OPENXML_ERROR_CONFLICT",
    "OPENXML_ERROR_STALE_ID",
    "OPENXML_ERROR_IO",
    "OPENXML_ERROR_ACCESS_DENIED",
    "OPENXML_ERROR_NOT_A_PACKAGE",
    "OPENXML_ERROR_PARSE",
    "OPENXML_ERROR_NOT_SUPPORTED",
    "OPENXML_ERROR_LIMIT_EXCEEDED",
    "OPENXML_ERROR_CANCELLED",
    "OPENXML_ERROR_INTERNAL",
    "STATUS_NAMES",
    "AGENT_ERROR_TO_STATUS",
    "ABI_CODE_TO_AGENT_ERROR",
    "REPORT_KIND_NAMES",
    "agent_error_status",
    "agent_error_outcome_name",
    "status_name",
    "outcome_name",
    "CabiError",
    "LibraryNotFound",
    "AbiMismatch",
    "HandleClosed",
    "cabi",
]
