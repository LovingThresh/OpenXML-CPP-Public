"""Session-bound references to direct Word body blocks."""

from __future__ import annotations

import math
import re
from collections.abc import Sequence
from dataclasses import dataclass, fields
from typing import TYPE_CHECKING, Any

from ._cabi import CabiError, OPENXML_ERROR_CONFLICT, OPENXML_ERROR_STALE_ID

if TYPE_CHECKING:
    from ._document import Document


def _index(value: int) -> int:
    if type(value) is not int:
        raise TypeError("Expected a zero-based integer index")
    if value < 0:
        raise IndexError(value)
    return value


def _text(value: str, *, required: bool = False) -> str:
    if not isinstance(value, str):
        raise TypeError("Expected a string")
    if required and not value:
        raise ValueError("Expected a nonempty string")
    if re.search(r"[\x00-\x08\x0b\x0c\x0e-\x1f\ud800-\udfff\ufffe\uffff]", value):
        raise ValueError("Invalid XML character")
    return value


def _sequence(values: Sequence[Any]) -> None:
    if not isinstance(values, Sequence) or isinstance(values, (str, bytes, bytearray)):
        raise TypeError("Expected a sequence of items")


@dataclass(frozen=True)
class Run:
    """Text and its direct character formatting. Font sizes are in points."""

    text: str
    bold: bool = False
    italic: bool = False
    strike: bool = False
    font: str | None = None
    size_pt: float | None = None
    color: str | None = None
    underline: str | None = None

    def _payload(self) -> dict[str, Any]:
        _text(self.text)
        if any(type(v) is not bool for v in (self.bold, self.italic, self.strike)):
            raise TypeError("Character flags must be booleans")
        if self.font is not None:
            _text(self.font, required=True)
        if self.size_pt is not None and (type(self.size_pt) not in (int, float)
                                         or not 0 < self.size_pt <= 819 or not math.isfinite(self.size_pt)):
            raise ValueError("Invalid point size")
        if self.color is not None and not re.fullmatch("[0-9A-Fa-f]{6}", self.color):
            raise ValueError("Expected a six-digit RGB color")
        if self.underline not in (None, "single", "double", "none", "thick", "dotted", "dash", "wave"):
            raise ValueError("Unsupported underline")
        return {f.name: getattr(self, f.name) for f in fields(self) if getattr(self, f.name) is not None}


@dataclass(frozen=True)
class FillResult:
    """Counts refer to actual replacements, including repeated tags."""

    placeholders: tuple[str, ...]
    content_controls: tuple[str, ...]
    filled_keys: tuple[str, ...]
    missing_keys: tuple[str, ...]
    unused_keys: tuple[str, ...]
    replacements: int
    controls_updated: int

    @property
    def total_replacements(self) -> int:
        return self.replacements + self.controls_updated


class _BodyRef:
    def __init__(self, owner: Document, block_id: str):
        self._owner = owner
        self._session = owner.session_id
        self._version = owner.revision
        self._id = _text(block_id, required=True)

    @property
    def id(self) -> str:
        return self._id

    def _check(self) -> None:
        if self._owner.session_id != self._session or self._owner.revision != self._version:
            raise CabiError(OPENXML_ERROR_STALE_ID, "Document changed. Resolve the block again.")

    def _apply(self, name: str, **args: Any) -> dict[str, Any]:
        self._check()
        result = self._owner._word_result(name, args, version=self._version)
        self._version = self._owner.revision
        return result


class ParagraphRef(_BodyRef):
    """A direct body paragraph, guarded by the owning session and revision."""

    def runs(self) -> tuple[Run, ...]:
        result = self._apply("inspect_text", action="runs", block_id=self.id)
        rows = result["runs"]
        if len(rows) != result["count"]:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Incomplete run inspection")
        return tuple(Run(**{f.name: row[f.name] for f in fields(Run) if f.name in row}) for row in rows)

    def replace_text(
        self,
        old: str,
        new: str,
        *,
        expected_count: int = 1,
        occurrence: int | None = None,
        match_case: bool = True,
    ) -> int:
        """Replace exactly the expected count, or a single one-based local occurrence."""
        if type(match_case) is not bool:
            raise TypeError("Expected a boolean match_case")
        args: dict[str, Any] = {
            "block_id": self.id,
            "expected_count": _index(expected_count),
            "new": _text(new),
            "match_case": match_case,
            "interpret_escapes": True,
        }
        if occurrence is None:
            args["old"] = _text(old, required=True)
        else:
            if not _index(occurrence) or expected_count != 1:
                raise ValueError("An occurrence selects exactly one match, starting at 1")
            args["text_occurrence"] = {"text": _text(old, required=True), "occurrence": occurrence}
        return self._apply("replace_text", **args)["replaced_count"]

    def add_comment(self, text: str, *, author: str = "OpenXML") -> str:
        result = self._apply("add_comment", block_id=self.id, text=_text(text, required=True),
                             author=_text(author, required=True))
        return str(result["comment_id"])


class WordTableRef(_BodyRef):
    """Top-level table. Coordinates are zero-based logical grid positions."""

    def _detail(self) -> dict[str, Any]:
        return self._apply("inspect_table", table_id=self.id)

    def get_cell(self, row: int, column: int) -> str:
        _index(row)
        _index(column)
        detail = self._detail()
        if row >= detail["row_count"] or column >= detail["col_count"]:
            raise IndexError((row, column))
        cells = detail["rows"][row]["cells"]
        anchor = next((cell for cell in cells if cell["col"] == column), None)
        if anchor is None:
            raise IndexError((row, column))
        if "text" in anchor:
            return str(anchor["text"])
        return " ".join(str(p.get("text", "")) for p in anchor.get("paragraphs", ()))

    def set_cell(self, row: int, column: int, text: str) -> None:
        _index(row)
        _index(column)
        _text(text)
        detail = self._detail()
        if row >= detail["row_count"] or column >= detail["col_count"]:
            raise IndexError((row, column))
        cells = detail["rows"][row]["cells"]
        anchor = next((cell for cell in cells if cell["col"] == column), None)
        if (not anchor or anchor["v_merge"] == "continue" or anchor.get("has_nested_table")
                or anchor.get("has_horizontal_merge")):
            raise ValueError("Expected an editable grid anchor without nested tables")
        self._apply("update_table_cells", table_id=self.id, cells=[{"row": row, "column": column, "text": text}])

    def insert_rows(self, index: int, rows: Sequence[Sequence[str]]) -> None:
        _index(index)
        _sequence(rows)
        if not rows:
            raise ValueError("Expected one or more rows")
        normalized: list[list[str]] = []
        detail = self._detail()
        if index > detail["row_count"]:
            raise IndexError(index)
        width = detail["col_count"]
        for row_vals in rows:
            _sequence(row_vals)
            vals = [_text(v) for v in row_vals]
            if not vals or len(vals) != width:
                raise ValueError("Row length must equal the logical grid width")
            normalized.append(vals)
        if index < detail["row_count"] and any(c["v_merge"] == "continue" for c in detail["rows"][index]["cells"]):
            raise ValueError("Cannot insert inside a vertical merge")
        for offset, vals in enumerate(normalized):
            self._apply("insert_table_rows", table_id=self.id, row=index + offset, values=vals)

    def delete_rows(self, index: int, count: int = 1) -> None:
        _index(index)
        _index(count)
        if count < 1:
            raise ValueError("count must be >= 1")
        detail = self._detail()
        if index + count > detail["row_count"]:
            raise IndexError((index, count))
        if count >= detail["row_count"]:
            raise ValueError("Cannot delete all rows from a table")
        self._apply("delete_table_rows", table_id=self.id, rows=list(range(index, index + count)))

    def insert_columns(self, index: int, columns: Sequence[Sequence[str]]) -> None:
        _index(index)
        _sequence(columns)
        if not columns:
            raise ValueError("Expected one or more columns")
        detail = self._detail()
        if index > detail["col_count"]:
            raise IndexError(index)
        height = detail["row_count"]
        normalized: list[list[str]] = []
        for col_vals in columns:
            _sequence(col_vals)
            vals = [_text(v) for v in col_vals]
            if len(vals) != height:
                raise ValueError("Column length must equal the table row count")
            normalized.append(vals)
        for offset, vals in enumerate(normalized):
            self._apply("insert_table_columns", table_id=self.id, column=index + offset, values=vals)

    def delete_columns(self, index: int, count: int = 1) -> None:
        _index(index)
        _index(count)
        if count < 1:
            raise ValueError("count must be >= 1")
        detail = self._detail()
        if index + count > detail["col_count"]:
            raise IndexError((index, count))
        if count >= detail["col_count"]:
            raise ValueError("Cannot delete all columns from a table")
        for _ in range(count):
            self._apply("delete_table_columns", table_id=self.id, column=index)

    def merge(self, start: tuple[int, int], end: tuple[int, int]) -> None:
        for pair in (start, end):
            if not isinstance(pair, tuple) or len(pair) != 2:
                raise TypeError("Expected a (row, column) pair")
            _index(pair[0])
            _index(pair[1])
        if start == end or start[0] > end[0] or start[1] > end[1]:
            raise ValueError("Expected a nontrivial top-left to bottom-right rectangle")
        detail = self._detail()
        if end[0] >= detail["row_count"] or end[1] >= detail["col_count"]:
            raise IndexError(end)
        for row in detail["rows"][start[0]:end[0]+1]:
            next_col = start[1]
            for cell in row["cells"]:
                if cell["col"] <= end[1] and cell["col"] + cell["grid_span"] > start[1]:
                    if (cell.get("has_nested_table") or cell.get("has_horizontal_merge")
                            or cell["grid_span"] != 1 or cell["v_merge"] != "none"):
                        raise ValueError("Merge overlaps a nested table or an existing merge")
                    if cell["col"] != next_col:
                        raise ValueError("Merge crosses omitted grid columns")
                    next_col += 1
            if next_col != end[1] + 1:
                raise ValueError("Merge crosses omitted grid columns")
        self._apply("merge_table_cells", table_id=self.id, start_row=start[0], start_col=start[1],
                    end_row=end[0], end_col=end[1], discard_content=False)
