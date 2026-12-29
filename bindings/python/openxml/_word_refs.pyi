from collections.abc import Sequence

from ._document import Document

class Run:
    text: str
    bold: bool
    italic: bool
    strike: bool
    font: str | None
    size_pt: float | None
    color: str | None
    underline: str | None
    def __init__(
        self,
        text: str,
        bold: bool = False,
        italic: bool = False,
        strike: bool = False,
        font: str | None = None,
        size_pt: float | None = None,
        color: str | None = None,
        underline: str | None = None,
    ) -> None: ...

class FillResult:
    placeholders: tuple[str, ...]
    content_controls: tuple[str, ...]
    filled_keys: tuple[str, ...]
    missing_keys: tuple[str, ...]
    unused_keys: tuple[str, ...]
    replacements: int
    controls_updated: int
    def __init__(
        self,
        placeholders: tuple[str, ...],
        content_controls: tuple[str, ...],
        filled_keys: tuple[str, ...],
        missing_keys: tuple[str, ...],
        unused_keys: tuple[str, ...],
        replacements: int,
        controls_updated: int,
    ) -> None: ...
    @property
    def total_replacements(self) -> int: ...

class _BodyRef:
    def __init__(self, owner: Document, block_id: str) -> None: ...
    @property
    def id(self) -> str: ...

class ParagraphRef(_BodyRef):
    def runs(self) -> tuple[Run, ...]: ...
    def replace_text(
        self,
        old: str,
        new: str,
        *,
        expected_count: int = 1,
        occurrence: int | None = None,
        match_case: bool = True,
    ) -> int: ...
    def add_comment(self, text: str, *, author: str = "OpenXML") -> str: ...

class WordTableRef(_BodyRef):
    def get_cell(self, row: int, column: int) -> str: ...
    def set_cell(self, row: int, column: int, text: str) -> None: ...
    def insert_rows(self, index: int, rows: Sequence[Sequence[str]]) -> None: ...
    def delete_rows(self, index: int, count: int = 1) -> None: ...
    def insert_columns(self, index: int, columns: Sequence[Sequence[str]]) -> None: ...
    def delete_columns(self, index: int, count: int = 1) -> None: ...
    def merge(self, start: tuple[int, int], end: tuple[int, int]) -> None: ...
