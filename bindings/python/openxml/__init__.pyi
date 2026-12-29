import os
from collections.abc import Mapping
from typing import Any

from ._deck import Deck, Shape, SlideSnapshot
from ._deck_refs import ShapeRef, SlideRef, SlideTableRef
from ._document import (
    CloneErrorsMode,
    CommitResult,
    Document,
    OutlineEntry,
    PartInfo,
    Report,
    RunSegment,
    Segment,
    SessionBase,
    Unit,
    ValidateMode,
    ValidationDiff,
    ValidationError,
    ValidationResult,
    ValidationSummary,
)
from ._word_refs import FillResult, ParagraphRef, Run, WordTableRef
from ._sheet import CalculationResult, Cell, CellValue, SheetSnapshot, Workbook, Worksheet
from .units import Bounds, Cm, Emu, Inches, Length, Mm, Pt, RGBColor

__version__: str

class CabiError(RuntimeError):
    status: int
    def __init__(self, status: int, message: str = "") -> None: ...

class LibraryNotFound(ImportError): ...
class AbiMismatch(ImportError): ...
class HandleClosed(ValueError): ...

def engine_version() -> str: ...
def abi_version() -> int: ...
def cpp_abi_tag() -> str: ...
def library_path() -> str: ...
def manifest() -> dict[str, Any]: ...
def list_kinds(verb: str = "") -> list[str]: ...
def describe(verb: str, kind: str = "") -> dict[str, Any]: ...
def status_name(status: int) -> str: ...
def outcome_name(report_kind: int, code: int) -> str: ...
def compose(
    spec: str | os.PathLike[str] | Mapping[str, Any],
    *,
    data_dir: str | os.PathLike[str] | None = None,
    template: str | os.PathLike[str] | None = None,
    output: str | os.PathLike[str],
    calculate: bool = True,
    validate: bool = True,
) -> dict[str, Any]: ...
def export_bundle(
    src_path: str | os.PathLike[str],
    out_dir: str | os.PathLike[str],
    *,
    overwrite: bool = True,
) -> dict[str, Any]: ...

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
from ._marshaler import build_request, resolve_op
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
)

__all__ = [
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
    "Bounds",
    "Length",
    "Emu",
    "Pt",
    "Cm",
    "Mm",
    "Inches",
    "RGBColor",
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
    "CabiError",
    "LibraryNotFound",
    "AbiMismatch",
    "HandleClosed",
    "OpenXmlError",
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
]
