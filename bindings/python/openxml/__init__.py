"""Python bindings over OpenXML-CPP single-boundary C ABI (with optional L3 protocol)."""

from __future__ import annotations

import importlib
import json
from typing import Any

from . import _idl_generated as _idl
from . import protocol
from ._abi import (
    EXPECTED_ABI_MAJOR,
    EXPECTED_ABI_MINOR,
    EXPECTED_OP_COUNT,
    OpenXmlError,
    error_category,
    error_name,
    error_retryable,
    load_core,
    locate_core_library,
)
from ._cabi import (
    AbiMismatch,
    CabiError,
    HandleClosed,
    LibraryNotFound,
    agent_error_status,
    cabi,
    outcome_name,
    status_name,
)
from ._deck import Deck, Shape, SlideSnapshot
from ._deck_refs import ShapeRef, SlideRef, SlideTableRef
from ._document import (
    CommitResult,
    Document,
    OutlineEntry,
    Report,
    RunSegment,
    Segment,
    Unit,
    ValidationDiff,
    ValidationError,
    ValidationResult,
    _encode,
)
from ._marshaler import build_request
from ._native import (
    BlobLease,
    CancelToken,
    EditReceipt,
    Env,
    LiveSession,
    MatrixWriteReceipt,
    NativeDocument,
    OmmlBuilder,
    ReadView,
    SheetStreamReader,
    SheetStreamWriter,
    SlideReader,
    Stage,
    Transaction,
    ValidationReport,
    WordStoryReader,
    resolve_op,
)
from ._sheet import CalculationResult, Cell, CellValue, SheetSnapshot, Workbook, Worksheet
from ._word_refs import FillResult, ParagraphRef, Run, WordTableRef
from .units import Bounds, Cm, Emu, Inches, Length, Mm, Pt, RGBColor

__version__ = "0.4.2"


def __getattr__(name: str) -> Any:
    if name in ("compose", "export_bundle"):
        mod = importlib.import_module(f"{__name__}.compose")
        globals()["compose"] = mod.compose
        globals()["export_bundle"] = mod.export_bundle
        return globals()[name]
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")


def engine_version() -> str:
    raw = cabi().version_string()
    return raw.decode("utf-8", errors="replace") if raw else ""


def abi_version() -> int:
    return int(cabi().get_abi_version())


def cpp_abi_tag() -> str:
    abi = abi_version()
    return f"openxml-cxx/23/cabi-0x{abi:08X}"


def library_path() -> str:
    return cabi().core_path


def manifest() -> dict[str, Any]:
    return cabi().call_json(cabi().agent_manifest_json, None)


def list_kinds(verb: str = "") -> list[str]:
    filt = None if not verb else _encode(json.dumps({"docs": [verb]}))
    data = cabi().call_json(cabi().agent_list_ops_json, filt)
    ops = data.get("ops", ())
    out: list[str] = []
    for item in ops:
        if isinstance(item, dict):
            name = item.get("name", item.get("op", ""))
            if name:
                out.append(str(name))
        elif isinstance(item, str):
            out.append(item)
    return out


def describe(verb: str, kind: str = "") -> dict[str, Any]:
    op_name = (kind if ".op:" in kind else f"{verb}.op:{kind}") if kind else verb
    data = cabi().call_json(cabi().agent_describe_op_json, _encode(op_name))
    if data.get("status") != "ok":
        errs = data.get("errors") or []
        first = errs[0] if errs else {}
        code = str(first.get("code", "E_UNKNOWN_OP"))
        msg = str(first.get("message", f"Unknown op: {op_name}"))
        raise CabiError(agent_error_status(code), msg)
    return data


__all__ = [
    # High-level document types
    "Document",
    "FillResult",
    "ParagraphRef",
    "Run",
    "WordTableRef",
    "Workbook",
    "Worksheet",
    "Deck",
    "SlideRef",
    "ShapeRef",
    "SlideTableRef",
    "compose",
    "export_bundle",
    "Unit",
    "Segment",
    "RunSegment",
    "OutlineEntry",
    "Report",
    "CommitResult",
    "ValidationResult",
    "ValidationDiff",
    "ValidationError",
    "CalculationResult",
    "Cell",
    "CellValue",
    "SheetSnapshot",
    "Shape",
    "SlideSnapshot",
    # Units
    "Bounds",
    "Length",
    "Emu",
    "Pt",
    "Cm",
    "Mm",
    "Inches",
    "RGBColor",
    # Discovery & diagnostics
    "manifest",
    "list_kinds",
    "describe",
    "engine_version",
    "abi_version",
    "cpp_abi_tag",
    "library_path",
    "status_name",
    "outcome_name",
    "error_name",
    "error_category",
    "error_retryable",
    # Native native L2 / optional L3 protocol
    "Env",
    "NativeDocument",
    "Transaction",
    "Stage",
    "ReadView",
    "CancelToken",
    "BlobLease",
    "LiveSession",
    "SheetStreamWriter",
    "SheetStreamReader",
    "SlideReader",
    "WordStoryReader",
    "OmmlBuilder",
    "EditReceipt",
    "MatrixWriteReceipt",
    "ValidationReport",
    "build_request",
    "resolve_op",
    "locate_core_library",
    "load_core",
    "protocol",
    "EXPECTED_ABI_MAJOR",
    "EXPECTED_ABI_MINOR",
    "EXPECTED_OP_COUNT",
    "_idl",
    # Errors
    "OpenXmlError",
    "CabiError",
    "LibraryNotFound",
    "AbiMismatch",
    "HandleClosed",
]
