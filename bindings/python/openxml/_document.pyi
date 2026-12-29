import os
from collections.abc import Callable, Iterable, Mapping, Sequence
from typing import Any, Literal, TypedDict, TypeVar

_SessionT = TypeVar("_SessionT", bound="SessionBase")

from .units import Length
from ._word_refs import FillResult, ParagraphRef, Run, WordTableRef

ValidateMode = Literal["strict", "new_only"]
CloneErrorsMode = Literal["allow_inherited", "strict"]

class PartInfo(TypedDict, total=False):
    part_uri: str
    content_type: str
    is_xml: bool
    dirty: bool
    byte_length: int
    sha256: str

class ValidationSummary(TypedDict, total=False):
    valid: bool
    total_errors: int
    total_warnings: int
    truncated: bool
    by_category: dict[str, int]
    by_part: dict[str, int]
    top_messages: list[dict[str, Any]]

class Segment:
    id: str
    text: str
    content_hash: str
    metadata: dict[str, Any]
    @property
    def bold(self) -> bool | None: ...
    @property
    def italic(self) -> bool | None: ...
    @property
    def color(self) -> str | None: ...
    @property
    def font(self) -> str | None: ...
    @property
    def east_asia_font(self) -> str | None: ...
    @property
    def font_size(self) -> float | None: ...
    @property
    def strike(self) -> bool | None: ...
    @property
    def underline(self) -> str | None: ...
    @property
    def highlight(self) -> str | None: ...
    @property
    def vertical_align(self) -> str | None: ...

RunSegment = Segment

class Unit:
    id: str
    kind: str
    text: str
    stable_id: str
    content_hash: str
    style: str
    segments: tuple[Segment, ...]
    metadata: dict[str, Any]
    @classmethod
    def from_json(cls, data: Mapping[str, Any]) -> Unit: ...
    def cell_blocks(self, row: int, column: int) -> list[Unit]: ...

class OutlineEntry:
    level: int
    text: str
    unit_id: str
    stable_id: str

class ValidationError:
    category: int
    severity: int
    code: int
    part_uri: str
    xpath: str
    message: str
    category_name: str
    error_code: str
    @property
    def fingerprint(self) -> tuple[str, str, str]: ...

class ValidationDiff:
    added: tuple[ValidationError, ...]
    removed: tuple[ValidationError, ...]
    unchanged_count: int
    @property
    def ok(self) -> bool: ...

class Report:
    def __init__(self, payload: dict[str, Any], kind: int, op_weights: tuple[int, ...] = ()) -> None: ...
    def close(self) -> None: ...
    def __enter__(self) -> Report: ...
    def __exit__(self, *_: object) -> None: ...
    @property
    def kind(self) -> str: ...
    @property
    def status(self) -> str: ...
    @property
    def document_version(self) -> str: ...
    @property
    def replayed(self) -> bool: ...
    @property
    def dry_run(self) -> bool: ...
    @property
    def applied_count(self) -> int: ...
    @property
    def result_count(self) -> int: ...
    def results(self) -> list[dict[str, Any]]: ...
    @property
    def ok(self) -> bool: ...
    @property
    def errors(self) -> list[dict[str, Any]]: ...
    def to_dict(self) -> dict[str, Any]: ...
    @property
    def raw(self) -> dict[str, Any]: ...
    def raise_for_status(self) -> Report: ...

class ValidationResult:
    def __init__(self, payload: dict[str, Any]) -> None: ...
    def close(self) -> None: ...
    def __enter__(self) -> ValidationResult: ...
    def __exit__(self, *_: object) -> None: ...
    @property
    def is_valid(self) -> bool: ...
    @property
    def validate_mode(self) -> str: ...
    @property
    def new_error_count(self) -> int: ...
    @property
    def preexisting_error_count(self) -> int: ...
    @property
    def inherited_error_count(self) -> int: ...
    @property
    def resolved_error_count(self) -> int: ...
    @property
    def preexisting_errors(self) -> list[ValidationError]: ...
    @property
    def errors(self) -> list[ValidationError]: ...
    def summary(self) -> ValidationSummary: ...
    def filter(
        self,
        *,
        part_uri: str | None = None,
        category: str | int | None = None,
        severity: str | int | None = None,
    ) -> list[ValidationError]: ...
    def diff(self, baseline: ValidationResult) -> ValidationDiff: ...
    @property
    def ok(self) -> bool: ...

class CommitResult:
    ok: bool
    committed: bool
    verified: bool
    stage: str
    path: str
    sha256: str
    byte_length: int
    conflict: bool
    retryable: bool
    error_code: str
    error_message: str
    validation: ValidationResult | None
    business_errors: tuple[str, ...]
    def raise_for_status(self) -> CommitResult: ...

class SessionBase:
    path: str
    def __init__(
        self,
        session_id: str,
        path: str,
        revision: str,
        *,
        disk_sha256: str | None = None,
        read_only: bool = False,
        owns_session: bool = True,
    ) -> None: ...
    def __enter__(self) -> SessionBase: ...
    def __exit__(self, *_: object) -> None: ...
    @property
    def read_only(self) -> bool: ...
    @property
    def disk_sha256(self) -> str | None: ...
    @property
    def session_id(self) -> str: ...
    @property
    def closed(self) -> bool: ...
    @property
    def revision(self) -> str: ...
    def close(self) -> None: ...
    def save(
        self,
        *,
        validator: Callable[[Any], Any] | None = None,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
    ) -> None: ...
    def commit(
        self,
        *,
        path: os.PathLike[str] | str | None = None,
        validate: bool | ValidateMode = True,
        clone_errors: CloneErrorsMode = "allow_inherited",
        validator: Callable[[Any], Any] | None = None,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
        max_errors: int = 50,
        raise_on_error: bool = False,
        repair: bool = False,
    ) -> CommitResult: ...
    def set_core_properties(self, **properties: str) -> int: ...
    def get_core_properties(self) -> dict[str, Any]: ...
    def list_parts(
        self,
        *,
        prefix: str | None = None,
        content_type_contains: str | None = None,
    ) -> list[PartInfo]: ...
    def read_part_xml(self, part_uri: str, *, max_bytes: int | None = None) -> str: ...
    @classmethod
    def copy(cls: type[_SessionT], source: os.PathLike[str] | str, destination: os.PathLike[str] | str) -> _SessionT: ...
    def write_part_xml(
        self,
        part_uri: str,
        xml: str,
        *,
        expected_sha256: str | None = None,
        allow_opc_metadata: bool = False,
        validate: bool = False,
    ) -> None: ...
    def validate(self, max_errors: int = 50, *, validate_mode: ValidateMode = "strict") -> ValidationResult: ...
    def save_and_validate(
        self,
        *,
        validator: Callable[[Any], Any] | None = None,
        pre_commit: bool = False,
        force: bool = False,
        expected_disk_sha256: str | None = None,
        overwrite: bool = True,
        max_errors: int = 50,
        validate_mode: ValidateMode = "strict",
        clone_errors: CloneErrorsMode = "allow_inherited",
    ) -> ValidationResult: ...
    def extract_text(self) -> str: ...
    def extract_markdown(self) -> str: ...

class Document(SessionBase):
    @property
    def default_author(self) -> str | None: ...
    @default_author.setter
    def default_author(self, value: str | None) -> None: ...
    def add_rich_paragraph(self, runs: Sequence[Run], *, style: str = "") -> ParagraphRef: ...
    def add_rich_paragraphs(self, paragraphs: Iterable[Sequence[Run]], *, style: str = "") -> list[ParagraphRef]: ...
    def paragraph(self, index: int) -> ParagraphRef: ...
    def table(self, index: int) -> WordTableRef: ...
    def fill_template(self, data: Mapping[str, str], *, strict: bool = True) -> FillResult: ...
    def accept_revisions(self, *, ids: Sequence[str]) -> int: ...
    def reject_revisions(self, *, ids: Sequence[str]) -> int: ...
    def set_header(
        self,
        text: str = "",
        *,
        page_number: bool = False,
        total_pages: bool = False,
        kind: str = "default",
        section: int | None = None,
        different_first_page: bool | None = None,
    ) -> None: ...
    def set_footer(
        self,
        text: str = "",
        *,
        page_number: bool = False,
        total_pages: bool = False,
        kind: str = "default",
        section: int | None = None,
        different_first_page: bool | None = None,
    ) -> None: ...
    def replace_bookmark(self, name: str, text: str) -> None: ...
    def add_page_break(self) -> None: ...
    def __enter__(self) -> Document: ...
    @classmethod
    def create(cls, path: os.PathLike[str] | str) -> Document: ...
    @classmethod
    def open(cls, path: os.PathLike[str] | str, *, read_only: bool = False, repair: bool = False) -> Document: ...
    def snapshot_json(
        self,
        *,
        scope: str | None = None,
        offset: int = 0,
        limit: int = 0,
        cursor: str = "",
        block_range: tuple[str, str] | Mapping[str, str] | None = None,
        max_tokens: int = 0,
        revision_view: str | None = None,
    ) -> str: ...
    def snapshot(
        self,
        *,
        scope: str | None = None,
        offset: int = 0,
        limit: int = 0,
        cursor: str = "",
        block_range: tuple[str, str] | Mapping[str, str] | None = None,
        max_tokens: int = 0,
        revision_view: str | None = None,
    ) -> list[Unit]: ...
    def text(self, *, scope: str | None = None, include_tables: bool = True) -> str: ...
    def paragraphs(self, *, scope: str | None = None) -> list[Unit]: ...
    def tables(self) -> list[list[list[str]]]: ...
    def find(self, text: str, *, exact: bool = False, scope: str | None = None) -> list[Unit]: ...
    def outline(self, *, max_level: int = 0) -> list[OutlineEntry]: ...
    def apply(self, payload: Mapping[str, Any] | str, *, raise_on_error: bool = False) -> Report: ...
    def set_paragraph_text(
        self,
        unit_id: str | Unit,
        text: str,
        *,
        expected_version: str = "",
        expected_content_hash: str = "",
        track_revisions: bool = False,
        author: str | None = None,
    ) -> None: ...
    def replace_text(
        self,
        old: str,
        new: str,
        *,
        occurrence: int | None = None,
        match_case: bool = True,
        track_revisions: bool = False,
        author: str | None = None,
    ) -> int: ...
    def delete_paragraph(
        self, unit_id: str | Unit, *, track_revisions: bool = False, author: str | None = None
    ) -> None: ...
    def insert_paragraph(
        self,
        text: str,
        *,
        after: str | Unit | None = None,
        before: str | Unit | None = None,
        style: str = "",
        track_revisions: bool = False,
        author: str | None = None,
    ) -> ParagraphRef: ...
    def add_paragraph(self, text: str, *, style: str = "") -> ParagraphRef: ...
    def add_paragraphs(self, texts: Iterable[str], *, style: str = "") -> None: ...
    def add_heading(self, text: str, level: int = 1) -> None: ...
    def add_table(self, rows: Sequence[Sequence[Any]], *, header: bool = True) -> WordTableRef: ...
    def add_list(self, items: Iterable[str], *, numbered: bool = False) -> None: ...
    def add_image(
        self,
        path: os.PathLike[str] | str,
        *,
        width: Length | int | None = None,
        height: Length | int | None = None,
        fallback_path: os.PathLike[str] | str | None = None,
        svg_path: os.PathLike[str] | str | None = None,
    ) -> None: ...
    def set_revisions(self, enabled: bool = True) -> None: ...
    def revisions(self) -> list[dict[str, Any]]: ...
    def inspect_styles(
        self,
        *,
        style_id: str | None = None,
        kind: str | None = None,
        resolve: str = "effective",
        include_defaults: bool = True,
    ) -> dict[str, Any]: ...
    def inspect_block_format(self, target: str | Unit, *, resolve: str = "effective", include_runs: bool = True) -> dict[str, Any]: ...
    def inspect_runs(self, target: str | Unit, *, resolve: str = "effective") -> list[dict[str, Any]]: ...
    def inspect_layout(
        self,
        *,
        section: int | None = None,
        include_headers_footers: bool = True,
        include_theme: bool = True,
    ) -> dict[str, Any]: ...
    def sections(self, *, include_headers_footers: bool = True) -> list[dict[str, Any]]: ...
    def inspect_theme(self) -> dict[str, Any]: ...
    def inspect_numbering(
        self,
        *,
        block_id: str | Unit | None = None,
        include_definitions: bool = True,
        include_paragraphs: bool = True,
    ) -> dict[str, Any]: ...
    def set_numbering(
        self,
        target: str | Unit | Sequence[str | Unit],
        *,
        num_id: int | None = None,
        ilvl: int | None = None,
        suppress_numbering: bool = False,
        restart_at: int | None = None,
        expected_content_hash: str | None = None,
    ) -> None: ...
    def restart_list(
        self,
        target: str | Unit | Sequence[str | Unit],
        *,
        start_at: int = 1,
        ilvl: int | None = None,
        num_id: int | None = None,
    ) -> None: ...
    def inspect_table(self, table: int | str | None = None) -> dict[str, Any]: ...
    def comments(self) -> list[dict[str, Any]]: ...
    def bookmarks(self, *, scope: str | None = None) -> list[dict[str, Any]]: ...
    def hyperlinks(self) -> list[dict[str, Any]]: ...
    def images(self) -> list[dict[str, Any]]: ...
    def fields(self, block_id: str | Unit | None = None, *, field_type: str | None = None) -> list[dict[str, Any]]: ...
    def move_field(
        self,
        field_id: str,
        target: str | Unit,
        *,
        position: str = "end",
        anchor_text: str | None = None,
        occurrence: int | None = None,
    ) -> None: ...
    def update_field(
        self,
        field_id: str,
        *,
        target_bookmark: str | None = None,
        switches: Sequence[str] | None = None,
        instruction: str | None = None,
        cached_text: str | None = None,
        extract_trailing_text: str | None = None,
    ) -> None: ...
    def validate_references(self, *, check_stale_labels: bool = False) -> dict[str, Any]: ...
    def split_paragraph(
        self,
        target: str | Unit,
        *,
        break_index: int = 0,
        bookmark_split_policy: str = "keep_span",
        second_style: str | None = None,
        second_paragraph_format: Mapping[str, Any] | None = None,
        second_prepend_runs: Sequence[Mapping[str, Any]] | None = None,
        expected_content_hash: str | None = None,
    ) -> None: ...
    def table_paragraphs(self, table: int | str) -> list[Unit]: ...
