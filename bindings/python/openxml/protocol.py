"""Optional L3 protocol adapter loading ``openxml_protocol_c`` on demand."""

from __future__ import annotations

import ctypes
from ctypes import POINTER, c_char_p, c_int, c_size_t, c_void_p
import json
import os
from pathlib import Path
from typing import Any

from ._abi import (
    ERR_INVALID_ARGUMENT,
    LibraryNotFound,
    OK,
    OpenXmlError,
    _register_dll_dir,
    _shared_lib_filename,
    locate_core_library,
)
from ._native import NativeDocument, ReadView

ENCODING_JSON = 0
ENCODING_CBOR = 1
ENCODING_MSGPACK = 2

CATALOG_AGENT = 0
CATALOG_MCP = 1


def _locate_protocol_library() -> Path | None:
    env_lib = os.environ.get("OPENXML_PROTOCOL_LIBRARY", "").strip()
    if env_lib:
        p = Path(env_lib).expanduser()
        return p.resolve() if p.is_file() else None
    fname = _shared_lib_filename("openxml_protocol_c")
    candidates: list[Path] = []
    env_dir = os.environ.get("OPENXML_DLL_DIR", "").strip()
    if env_dir:
        candidates.append(Path(env_dir).expanduser() / fname)
    try:
        candidates.append(locate_core_library().parent / fname)
    except LibraryNotFound:
        pass
    candidates.append(Path(__file__).resolve().parent / "_native" / fname)
    for cand in candidates:
        if cand.is_file():
            return cand.resolve()
    return None


class _ProtocolLib:
    def __init__(self, path: Path) -> None:
        self.path = path
        _register_dll_dir(path.parent)
        lib = ctypes.CDLL(str(path))
        lib.openxml_protocol_catalog.argtypes = [c_int, c_int, c_char_p, c_size_t, POINTER(c_void_p), POINTER(c_size_t)]
        lib.openxml_protocol_catalog.restype = c_int
        lib.openxml_protocol_validate.argtypes = [c_char_p, c_size_t, c_int, c_void_p, c_size_t]
        lib.openxml_protocol_validate.restype = c_int
        lib.openxml_protocol_execute_encoded.argtypes = [
            c_void_p,
            c_void_p,
            c_char_p,
            c_size_t,
            c_int,
            c_void_p,
            c_size_t,
            POINTER(c_void_p),
            POINTER(c_size_t),
        ]
        lib.openxml_protocol_execute_encoded.restype = c_int
        lib.openxml_protocol_transcode.argtypes = [c_int, c_int, c_void_p, c_size_t, POINTER(c_void_p), POINTER(c_size_t)]
        lib.openxml_protocol_transcode.restype = c_int
        lib.openxml_protocol_free.argtypes = [c_void_p]
        lib.openxml_protocol_free.restype = None
        self.lib = lib


_PROTOCOL_CACHE: _ProtocolLib | None = None


def _get_lib() -> _ProtocolLib:
    global _PROTOCOL_CACHE
    path = _locate_protocol_library()
    if path is None:
        raise LibraryNotFound("Optional L3 library openxml_protocol_c is not available")
    if _PROTOCOL_CACHE is None or _PROTOCOL_CACHE.path != path:
        _PROTOCOL_CACHE = _ProtocolLib(path)
    return _PROTOCOL_CACHE


def is_available() -> bool:
    """Return True when the optional ``openxml_protocol_c`` shared library is present."""
    return _locate_protocol_library() is not None


def _take_bytes(lib: ctypes.CDLL, ptr: c_void_p, length: c_size_t) -> bytes:
    if not ptr.value:
        return b""
    try:
        return ctypes.string_at(ptr.value, int(length.value))
    finally:
        lib.openxml_protocol_free(ptr)


def catalog(kind: int = CATALOG_AGENT, encoding: int = ENCODING_JSON, pattern: str = "*") -> bytes:
    """Query the Agent or MCP catalog in JSON, CBOR, or MsgPack format."""
    proto = _get_lib()
    pat = pattern.encode("utf-8")
    out_p = c_void_p()
    out_n = c_size_t()
    rc = proto.lib.openxml_protocol_catalog(int(kind), int(encoding), pat, len(pat), ctypes.byref(out_p), ctypes.byref(out_n))
    data = _take_bytes(proto.lib, out_p, out_n)
    if rc != OK:
        raise OpenXmlError(rc, f"protocol catalog failed for pattern={pattern!r}")
    return data


def catalog_json(kind: int = CATALOG_AGENT, pattern: str = "*") -> dict[str, Any]:
    """Query the Agent or MCP catalog and decode as JSON."""
    return json.loads(catalog(kind=kind, encoding=ENCODING_JSON, pattern=pattern).decode("utf-8"))


def validate(op: str, payload: bytes | str, encoding: int = ENCODING_JSON) -> int:
    """Validate an encoded protocol payload without executing it."""
    proto = _get_lib()
    op_b = op.encode("utf-8")
    raw = payload.encode("utf-8") if isinstance(payload, str) else bytes(payload)
    buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
    return int(proto.lib.openxml_protocol_validate(op_b, len(op_b), int(encoding), buf, len(raw)))


def execute_encoded(
    doc: NativeDocument,
    op: str,
    payload: bytes | str,
    *,
    view: ReadView | None = None,
    encoding: int = ENCODING_JSON,
) -> tuple[int, bytes]:
    """Execute an encoded L3 protocol request and return ``(status_code, response_bytes)``."""
    proto = _get_lib()
    op_b = op.encode("utf-8")
    raw = payload.encode("utf-8") if isinstance(payload, str) else bytes(payload)
    buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
    out_p = c_void_p()
    out_n = c_size_t()
    rc = proto.lib.openxml_protocol_execute_encoded(
        doc._require(),
        view._require() if view is not None else None,
        op_b,
        len(op_b),
        int(encoding),
        buf,
        len(raw),
        ctypes.byref(out_p),
        ctypes.byref(out_n),
    )
    reply = _take_bytes(proto.lib, out_p, out_n)
    return int(rc), reply


def execute_json(
    doc: NativeDocument,
    op: str,
    args: Any,
    *,
    view: ReadView | None = None,
) -> tuple[int, dict[str, Any]]:
    """Execute a JSON-encoded L3 operation and return ``(status_code, envelope_dict)``."""
    payload = json.dumps(args, ensure_ascii=False).encode("utf-8")
    rc, reply = execute_encoded(doc, op, payload, view=view, encoding=ENCODING_JSON)
    return rc, (json.loads(reply.decode("utf-8")) if reply else {})


def transcode(payload: bytes | str, from_encoding: int, to_encoding: int) -> bytes:
    """Transcode a wire payload between JSON, CBOR, and MsgPack."""
    proto = _get_lib()
    raw = payload.encode("utf-8") if isinstance(payload, str) else bytes(payload)
    buf = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw) if raw else None
    out_p = c_void_p()
    out_n = c_size_t()
    rc = proto.lib.openxml_protocol_transcode(
        int(from_encoding), int(to_encoding), buf, len(raw), ctypes.byref(out_p), ctypes.byref(out_n)
    )
    data = _take_bytes(proto.lib, out_p, out_n)
    if rc != OK:
        raise OpenXmlError(rc if rc else ERR_INVALID_ARGUMENT, "protocol transcode failed")
    return data


__all__ = [
    "CATALOG_AGENT",
    "CATALOG_MCP",
    "ENCODING_CBOR",
    "ENCODING_JSON",
    "ENCODING_MSGPACK",
    "catalog",
    "catalog_json",
    "execute_encoded",
    "execute_json",
    "is_available",
    "transcode",
    "validate",
]
