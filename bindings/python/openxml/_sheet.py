"""Excel workbook authoring, cell/range snapshots, and batch updates (L3)."""

from __future__ import annotations

import datetime as _dt
import json
import math
import os
import re
from dataclasses import dataclass
from typing import Any, Literal, Mapping, Sequence

from ._cabi import (
    OPENXML_ERROR_CONFLICT,
    OPENXML_ERROR_INVALID_ARGUMENT,
    OPENXML_ERROR_NOT_FOUND,
    CabiError,
    cabi,
)
from ._document import Report, SessionBase, _encode, _path, _raise_if_envelope_failed

CellValue = str | int | float | bool | _dt.date
_SheetLocator = int | str | Mapping[str, int | str]

_CELL_REF_RE = re.compile(r"^([A-Za-z]+)([0-9]+)$")


def _parse_row_col(ref: str) -> tuple[int, int]:
    m = _CELL_REF_RE.match(ref.strip())
    if not m:
        return (0, 0)
    col_letters, row_str = m.groups()
    col = 0
    for ch in col_letters.upper():
        col = col * 26 + (ord(ch) - ord("A") + 1)
    return (int(row_str) - 1, col - 1)


@dataclass(frozen=True, slots=True)
class Cell:
    """One cell in a worksheet snapshot."""

    ref: str
    type: str
    value: Any
    formula: str
    row: int
    column: int
    display_text: str = ""
    cached_value: Any = None
    iso_date: str | None = None
    merged_into: str | None = None
    style_id: int | None = None

    @property
    def is_number(self) -> bool:
        return self.type == "number"

    @property
    def is_bool(self) -> bool:
        return self.type == "bool"

    @property
    def number(self) -> float | None:
        if self.is_number and isinstance(self.value, (int, float)) and not isinstance(self.value, bool):
            return float(self.value)
        return None

    @property
    def as_int(self) -> int | None:
        if isinstance(self.value, bool):
            return None
        if isinstance(self.value, int):
            return self.value
        if isinstance(self.value, float) and math.isfinite(self.value) and self.value.is_integer():
            return int(self.value)
        return None

    @classmethod
    def from_json(cls, data: Mapping[str, Any]) -> "Cell":
        ref = str(data.get("address", data.get("ref", "")))
        row, col = _parse_row_col(ref)
        val = data.get("value", data.get("display_text", ""))
        raw_display = data.get("display_text")
        display_text = ("" if val is None else str(val)) if raw_display is None else str(raw_display)
        return cls(
            ref=ref,
            type=str(data.get("type", "")),
            value=val,
            formula=str(data.get("formula", "")),
            row=int(data.get("row", row)),
            column=int(data.get("column", col)),
            display_text=display_text,
            cached_value=data.get("cached_value"),
            iso_date=data.get("iso_date"),
            merged_into=data.get("merged_into"),
            style_id=data.get("style_id"),
        )


@dataclass(frozen=True, slots=True)
class SheetSnapshot:
    """One worksheet's content as a table of :class:`Cell` rows."""

    index: int
    name: str
    rows: tuple[tuple[Cell, ...], ...]
    sheet_id: int | None = None
    used_range: dict[str, Any] | None = None
    merges: tuple[str, ...] = ()
    visibility: str = "visible"
    tables: tuple[dict[str, Any], ...] = ()
    defined_names: tuple[dict[str, Any], ...] = ()
    regions: tuple[dict[str, Any], ...] = ()

    @classmethod
    def from_snapshot_json(
        cls,
        index: int,
        name: str,
        sheet_cells: list[dict[str, Any]],
        *,
        sheet_id: int | None = None,
        used_range: dict[str, Any] | None = None,
        merges: Sequence[str] = (),
        visibility: str = "visible",
        tables: Sequence[dict[str, Any]] = (),
        defined_names: Sequence[dict[str, Any]] = (),
        regions: Sequence[dict[str, Any]] = (),
    ) -> "SheetSnapshot":
        by_row: dict[int, list[Cell]] = {}
        for item in sheet_cells:
            cell = Cell.from_json(item)
            by_row.setdefault(cell.row, []).append(cell)
        rows = tuple(
            tuple(sorted(by_row[r], key=lambda c: c.column))
            for r in sorted(by_row)
        )
        return cls(
            index=index,
            name=name,
            rows=rows,
            sheet_id=sheet_id,
            used_range=used_range,
            merges=tuple(merges),
            visibility=visibility,
            tables=tuple(tables),
            defined_names=tuple(defined_names),
            regions=tuple(regions),
        )

    def by_ref(self) -> dict[str, Cell]:
        return {cell.ref: cell for row in self.rows for cell in row}

    def by_coord(self) -> dict[tuple[int, int], Cell]:
        """Map 0-based ``(row, column)`` coordinates to :class:`Cell` objects."""
        return {(cell.row, cell.column): cell for row in self.rows for cell in row}

    def cell_at(self, row: int, column: int) -> Cell | None:
        """Return the cell at 0-based ``(row, column)``, or ``None`` if absent."""
        if isinstance(row, bool) or not isinstance(row, int) or isinstance(column, bool) or not isinstance(column, int):
            raise TypeError("row and column must be non-negative integers, not bool")
        if row < 0 or column < 0:
            raise ValueError(f"row and column must be non-negative integers, got ({row}, {column})")
        for r in self.rows:
            if not r:
                continue
            if r[0].row == row:
                for cell in r:
                    if cell.column == column:
                        return cell
                return None
            if r[0].row > row:
                break
        return None

    def rows_by_col(self) -> tuple[dict[int, Cell], ...]:
        """Return each non-empty row as a ``{col_index: Cell}`` dict keyed by 0-based column."""
        return tuple({cell.column: cell for cell in row} for row in self.rows)

    def dense_rows(self, *, fill: Any = None, width: int | None = None) -> tuple[tuple[Any, ...], ...]:
        """Return each row in :attr:`rows` padded to a dense tuple indexed by 0-based column.

        Missing cells inside a row are filled with *fill* (default ``None``).
        """
        max_col = max((cell.column for row in self.rows for cell in row), default=-1)
        if width is not None:
            if isinstance(width, bool) or not isinstance(width, int):
                raise TypeError("width must be a non-negative integer, not bool")
            if width < 0:
                raise ValueError(f"width must be non-negative, got {width}")
            if max_col >= 0 and width <= max_col:
                raise ValueError(f"width ({width}) must exceed max column index ({max_col})")
            target_width = width
        else:
            target_width = max_col + 1 if max_col >= 0 else 0
        out: list[tuple[Any, ...]] = []
        for row in self.rows:
            dense: list[Any] = [fill] * target_width
            for cell in row:
                dense[cell.column] = cell
            out.append(tuple(dense))
        return tuple(out)

    def values(self) -> dict[str, str]:
        return {
            cell.ref: (
                cell.display_text
                if cell.is_number and cell.display_text
                else ("" if cell.value is None else str(cell.value))
            )
            for row in self.rows
            for cell in row
        }


def _col_to_letters(col0: int) -> str:
    n = col0 + 1
    out: list[str] = []
    while n > 0:
        n, rem = divmod(n - 1, 26)
        out.append(chr(ord("A") + rem))
    return "".join(reversed(out))


def _format_a1(row0: int, col0: int) -> str:
    return f"{_col_to_letters(col0)}{row0 + 1}"


def _sheet_cell_value(value: Any) -> Any:
    if isinstance(value, float) and not math.isfinite(value):
        raise ValueError(f"Numeric cell value must be finite, got {value!r}")
    if isinstance(value, _dt.datetime):
        if value.tzinfo is not None and value.utcoffset() is not None:
            raise ValueError(
                "timezone-aware datetime is not supported by Excel serial dates; "
                "convert to a naive datetime first"
            )
        spec = "milliseconds" if value.microsecond else "seconds"
        return {"t": "d", "v": value.replace(tzinfo=None).isoformat(timespec=spec)}
    if isinstance(value, _dt.date):
        return {"t": "d", "v": value.isoformat()}
    if isinstance(value, Mapping):
        return dict(value)
    if value is None or isinstance(value, (bool, int, float, str)):
        return value
    return str(value)


def _resolve_sheet_index(
    sheet: _SheetLocator,
    sheets_meta: Sequence[tuple[int, str, int | None]],
) -> int:
    if isinstance(sheet, bool):
        raise TypeError("sheet locator must be an int index, sheet name str, or locator mapping, not bool")
    if isinstance(sheet, int):
        if sheet < 0 or sheet >= len(sheets_meta):
            raise IndexError(f"sheet index {sheet} is out of range ({len(sheets_meta)} sheets)")
        return sheet
    if isinstance(sheet, str):
        if not sheet:
            raise ValueError("sheet name must be a non-empty string")
        matches = [idx for idx, name, _ in sheets_meta if name == sheet]
        if not matches:
            raise CabiError(OPENXML_ERROR_NOT_FOUND, f"sheet {sheet!r} not found")
        if len(matches) != 1:
            raise CabiError(OPENXML_ERROR_CONFLICT, f"ambiguous sheet name {sheet!r}")
        return matches[0]
    if isinstance(sheet, Mapping):
        if not sheet:
            raise ValueError("sheet locator mapping must not be empty")
        allowed_keys = {"index", "name", "sheet_id"}
        unknown = [repr(k) for k in sheet.keys() if k not in allowed_keys]
        if unknown:
            raise ValueError(f"unknown sheet locator key(s): {sorted(unknown)!r}")
        resolved: list[int] = []
        if "index" in sheet:
            raw_idx = sheet["index"]
            if isinstance(raw_idx, bool) or not isinstance(raw_idx, int):
                raise TypeError(f"sheet locator 'index' must be an int, got {type(raw_idx).__name__}")
            if raw_idx < 0 or raw_idx >= len(sheets_meta):
                raise IndexError(f"sheet index {raw_idx} is out of range ({len(sheets_meta)} sheets)")
            resolved.append(raw_idx)
        if "name" in sheet:
            raw_name = sheet["name"]
            if not isinstance(raw_name, str):
                raise TypeError(f"sheet locator 'name' must be a str, got {type(raw_name).__name__}")
            resolved.append(_resolve_sheet_index(raw_name, sheets_meta))
        if "sheet_id" in sheet:
            raw_sid = sheet["sheet_id"]
            if isinstance(raw_sid, bool) or not isinstance(raw_sid, int):
                raise TypeError(f"sheet locator 'sheet_id' must be an int, got {type(raw_sid).__name__}")
            if raw_sid <= 0:
                raise ValueError(f"sheet locator 'sheet_id' must be a positive int, got {raw_sid!r}")
            matches = [idx for idx, _, sid in sheets_meta if sid == raw_sid]
            if len(matches) > 1:
                raise CabiError(OPENXML_ERROR_CONFLICT, f"ambiguous sheet_id={raw_sid}")
            if not matches:
                raise CabiError(OPENXML_ERROR_NOT_FOUND, f"sheet_id={raw_sid} not found")
            resolved.append(matches[0])
        if len(set(resolved)) > 1:
            raise CabiError(OPENXML_ERROR_CONFLICT, f"conflicting sheet locator: {dict(sheet)!r}")
        return resolved[0]
    raise TypeError(f"sheet locator must be an int index, sheet name str, or locator mapping, got {type(sheet).__name__}")


def _check_tab_index(index: int, count: int) -> None:
    if isinstance(index, bool) or not isinstance(index, int):
        raise TypeError("worksheet index must be an integer")
    if not 0 <= index < count:
        raise IndexError(f"worksheet index {index} is out of range")


def _local_cell(ref: str) -> tuple[int, int]:
    if not isinstance(ref, str) or not re.fullmatch(r"[A-Za-z]{1,3}[1-9][0-9]{0,6}", ref):
        raise ValueError(f"invalid worksheet cell: {ref!r}")
    row, col = _parse_row_col(ref)
    if row >= 1048576 or col >= 16384:
        raise ValueError(f"worksheet cell out of bounds: {ref!r}")
    return row, col


def _validate_single_cell_ref(ref: str) -> str:
    if not isinstance(ref, str):
        raise ValueError(f"invalid single-cell reference: {ref!r}")
    cleaned = ref.strip()
    if not cleaned:
        raise ValueError(f"invalid single-cell reference: {ref!r}")
    if "!" in cleaned:
        sheet_part, cell_part = cleaned.rsplit("!", 1)
        if not sheet_part.strip() or ":" in cell_part:
            raise ValueError(f"invalid single-cell reference: {ref!r}")
        if not re.fullmatch(r"\$?[A-Za-z]{1,3}\$?[1-9][0-9]{0,6}", cell_part):
            raise ValueError(f"invalid single-cell reference: {ref!r}")
        _local_cell(cell_part.replace("$", ""))
        return cleaned
    if ":" in cleaned or not re.fullmatch(r"\$?[A-Za-z]{1,3}\$?[1-9][0-9]{0,6}", cleaned):
        raise ValueError(f"invalid single-cell reference: {ref!r}")
    _local_cell(cleaned.replace("$", ""))
    return cleaned


def _rectangle(address: str) -> tuple[int, int, int, int]:
    if not isinstance(address, str):
        raise ValueError("expected a local A1 range")
    start, sep, end = address.partition(":")
    row, col = _local_cell(start)
    last_row, last_col = _local_cell(end) if sep else (row, col)
    if last_row < row or last_col < col:
        raise ValueError(f"reversed worksheet range: {address!r}")
    return row, col, last_row, last_col


def _encode_matrix(values: Sequence[Sequence[Any]], row0: int, col0: int) -> list[list[Any]]:
    if not isinstance(values, Sequence) or isinstance(values, (str, bytes)) or not values:
        raise ValueError("set_range needs a non-empty rectangular matrix")
    if row0 + len(values) > 1048576:
        raise ValueError("matrix exceeds worksheet row limit")
    width = None
    encoded_values: list[list[Any]] = []
    for row in values:
        if not isinstance(row, Sequence) or isinstance(row, (str, bytes)) or not row:
            raise ValueError("set_range needs a non-empty rectangular matrix")
        if width is None:
            width = len(row)
            if col0 + width > 16384:
                raise ValueError("matrix exceeds worksheet column limit")
        elif len(row) != width:
            raise ValueError("set_range needs a rectangular matrix")
        out_row: list[Any] = []
        for value in row:
            if type(value) is int or type(value) is str or type(value) is bool or value is None:
                out_row.append(value)
                continue
            if isinstance(value, _dt.date):
                out_row.append(_sheet_cell_value(value))
                continue
            if not isinstance(value, float) or not math.isfinite(value):
                raise ValueError("set_range requires finite numbers, strings, booleans, dates or None")
            out_row.append(value)
        encoded_values.append(out_row)
    return encoded_values


def _column_index(column: str) -> int:
    if not isinstance(column, str) or not re.fullmatch("[A-Za-z]{1,3}", column):
        raise ValueError("expected a column letter sequence A through XFD")
    return _local_cell(column + "1")[1]


def _check_size(value: float, limit: float) -> None:
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not 0 < value <= limit:
        raise ValueError(f"size must be positive and at most {limit}")


def _strings(values: Sequence[str]) -> list[str]:
    if not isinstance(values, Sequence) or isinstance(values, (str, bytes)) or not values:
        raise ValueError("expected a non-empty sequence of strings")
    if any(not isinstance(v, str) or not v.strip() for v in values):
        raise ValueError("expected non-empty strings")
    return list(values)


def _absolute_range(name: str, address: str) -> str:
    def absolute(ref: str) -> str:
        row, col = _local_cell(ref)
        return f"${_col_to_letters(col)}${row + 1}"

    return "'" + name.replace("'", "''") + "'!" + ":".join(absolute(ref) for ref in address.split(":"))


@dataclass(frozen=True, slots=True)
class CalculationResult:
    """Selected values from a workbook calculation, valid for one session revision."""

    values: dict[str, CellValue | None]
    diagnostics: tuple[dict[str, str], ...]
    revision: str
    _book: Workbook
    _status: Literal["success", "stale", "unsupported"]

    @property
    def status(self) -> Literal["success", "stale", "unsupported"]:
        if self._book.closed or self.revision != self._book.revision:
            return "stale"
        return self._status

    @property
    def ok(self) -> bool:
        return self.status == "success"


@dataclass(frozen=True, slots=True)
class Worksheet:
    """A tab in one live workbook. Its name and position may change."""

    _book: Workbook
    sheet_id: int

    def __post_init__(self) -> None:
        if isinstance(self.sheet_id, bool) or not isinstance(self.sheet_id, int):
            raise TypeError("sheet_id must be an integer")
        if not 0 < self.sheet_id <= 0xFFFFFFFF:
            raise ValueError("sheet_id must be a positive uint32")

    @property
    def _locator(self) -> dict[str, int]:
        return {"sheet_id": self.sheet_id}

    @property
    def index(self) -> int:
        return self._book._locate_sheet(self._locator)[0]

    @property
    def name(self) -> str:
        return self._book._locate_sheet(self._locator)[1]

    def _edit(self, op: str, *, expected_version: str | None = None, **args: Any) -> None:
        args["sheet"] = self._locator
        request: dict[str, Any] = {"ops": [{"op": op, "args": args}]}
        if expected_version is not None:
            request["expected_version"] = expected_version
        self._book.apply(request, raise_on_error=True)

    def rename(self, name: str) -> None:
        self._book._require_writable("rename sheet")
        if not isinstance(name, str):
            raise TypeError("worksheet name must be a string")
        self._edit("sheet.op:rename_sheet", new_name=name)

    def move(self, index: int) -> None:
        # The native move operation takes positions only. Pin the revision
        # from the same outline that resolved this ID to its current position.
        outline = self._book._raw_snapshot(detail="outline")
        sheets = outline["sheets"]
        _check_tab_index(index, len(sheets))
        source = _resolve_sheet_index(self._locator, _sheet_metadata(sheets))
        op = {"op": "sheet.op:move_sheet", "args": {"from_index": source, "to_index": index}}
        self._book.apply({"expected_version": outline["revision"], "ops": [op]}, raise_on_error=True)

    def delete(self) -> None:
        self._book._require_writable("delete sheet")
        self._edit("sheet.op:delete_sheet")

    def inspect_cell(self, ref: str) -> Cell | None:
        _local_cell(ref)
        return self._book.inspect_cell(ref, sheet=self._locator)

    def get_cells(self) -> dict[str, str]:
        return self._book.get_cells(sheet=self._locator)

    def set_cells(self, cells: Mapping[str, Any] | None = None, **named: Any) -> None:
        self._book.set_cells(cells, sheet=self._locator, **named)

    def set_cell(self, ref: str, value: CellValue | None) -> None:
        """Write a literal, or clear the contents with None."""
        self._book._require_writable("set_cell")
        _local_cell(ref)
        if value is None:
            self.clear(ref)
        else:
            self.write_range([[value]], start=ref)

    def get_cell(self, ref: str, *, calculated: bool = False) -> CellValue | None:
        """Return the value of one cell (the counterpart of :meth:`set_cell`).

        An empty cell, or a formula without a stored result, returns None. Pass
        ``calculated=True`` to read recalculated formula results. Use :meth:`inspect_cell` when the
        formula text or style is needed.
        """
        _local_cell(ref)
        return self._book.get_cell(ref, sheet=self._locator, calculated=calculated)

    def read_range(self, address: str) -> list[list[CellValue | None]]:
        _rectangle(address)
        rows = self._book.read_range(address, sheet=self._locator)
        assert isinstance(rows, list)
        return rows

    def write_range(self, values: Sequence[Sequence[CellValue | None]], *, start: str = "A1") -> None:
        """Write one rectangle. None skips the corresponding cell."""
        self._book.write_range(values, start=start, sheet=self._locator)

    def clear(self, address: str) -> None:
        """Clear contents without removing formatting or shifting cells."""
        self._book._require_writable("clear range")
        _rectangle(address)
        self._edit("sheet.op:clear_range", range=address, scope="contents")

    def set_formula(self, ref: str, formula: str) -> None:
        """Write one ordinary formula (the single-cell form of :meth:`set_formulas`)."""
        self._book._require_writable("set_formula")
        _local_cell(ref)
        self.set_formulas({ref: formula})

    def set_formulas(self, formulas: Mapping[str, str]) -> None:
        """Write ordinary formulas by cell, or a CSE array ({=...}) over a rectangle."""
        self._book._require_writable("set_formulas")
        if not isinstance(formulas, Mapping) or not formulas:
            raise ValueError("expected a non-empty formula mapping")
        entries: dict[str, str | Mapping[str, Any]] = {}
        targets: set[tuple[int, int]] = set()
        arrays: list[tuple[int, int, int, int]] = []
        for address, body in formulas.items():
            rect = _rectangle(address)
            if not isinstance(body, str) or not body.strip().lstrip("=").strip():
                raise ValueError("empty formula")
            formula = body.strip()
            array = formula.startswith("{=") and formula.endswith("}")
            if ":" in address and not array:
                raise ValueError("multi-cell targets require an array formula")
            r, c, bottom, right = rect
            if (r, c) in targets or any(r <= b and t <= bottom and c <= end and start <= right
                                        for t, start, b, end in arrays):
                raise ValueError("overlapping formula targets")
            if array:
                if any(r <= row <= bottom and c <= col <= right for row, col in targets):
                    raise ValueError("array overlaps another formula")
                arrays.append(rect)
            targets.add((r, c))
            entries[address] = {"formula": formula, "formula_type": "array" if array else "normal"}
        self._book.set_formulas(entries, sheet=self._locator)

    def calculate(self, *, cells: Sequence[str]) -> CalculationResult:
        """Recalculate the workbook and return selected cell values on this sheet."""
        refs = [ref.upper() for ref in _strings(cells)]
        for ref in refs:
            _local_cell(ref)
        if len(set(refs)) != len(refs):
            raise ValueError("duplicate calculation target")
        op = {"op": "sheet.op:calculate", "args": {"sheet": self._locator, "cells": refs}}
        report = self._book.apply({"ops": [op]}, raise_on_error=True)
        result = report.results()[0]["result"]
        return CalculationResult(result["values"], tuple(result["diagnostics"]), report.document_version,
                                 self._book, result.get("cache_status", "stale"))

    def format(self, address: str, *, bold: bool | None = None, fill: str | None = None,
               color: str | None = None) -> None:
        _rectangle(address)
        if bold is not None and not isinstance(bold, bool):
            raise TypeError("bold must be a boolean")
        for value in (fill, color):
            if value is not None and (not isinstance(value, str) or not re.fullmatch(r"#?[0-9A-Fa-f]{6}", value)):
                raise ValueError("expected an RGB color such as #336699")
        font = {k: v for k, v in (("bold", bold), ("color", color)) if v is not None}
        style: dict[str, Any] = {"font": font} if font else {}
        if fill is not None:
            style["fill"] = fill
        if not style:
            raise ValueError("specify at least one style attribute")
        self._edit("sheet.op:set_style", range=address, style=style)

    def set_number_format(self, address: str, code: str) -> None:
        _rectangle(address)
        if not isinstance(code, str) or not code.strip():
            raise ValueError("expected a number format code")
        self._edit("sheet.op:set_number_format", range=address, format_code=code)

    def freeze(self, *, rows: int = 0, columns: int = 0) -> None:
        for count, limit in ((rows, 1048576), (columns, 16384)):
            if type(count) is not int or not 0 <= count < limit:
                raise ValueError("invalid frozen pane size")
        self._edit("sheet.op:freeze_panes", rows=rows, columns=columns)

    def set_column_width(self, column: str, width: float) -> None:
        _column_index(column)
        _check_size(width, 255)
        self._edit("sheet.op:set_dimensions", column_widths=[{"column": column.upper(), "width": width}])

    def set_row_height(self, row: int, height: float) -> None:
        if type(row) is not int or not 1 <= row <= 1048576:
            raise ValueError("row must be between 1 and 1048576")
        _check_size(height, 409)
        self._edit("sheet.op:set_dimensions", row_heights=[{"row": row, "height": height}])

    def filter(self, address: str, *, column: str, values: Sequence[str]) -> None:
        _, left, _, right = _rectangle(address)
        col = _column_index(column)
        if not left <= col <= right:
            raise ValueError("filter column outside the requested range")
        self._edit("sheet.op:set_autofilter", range=address,
                   filter_values={"col_offset": col - left, "values": _strings(values)})

    def merge(self, address: str) -> None:
        top, left, bottom, right = _rectangle(address)
        if (top, left) == (bottom, right):
            raise ValueError("merge requires at least two cells")
        self._edit("sheet.op:merge_cells", range=address)

    def unmerge(self, address: str) -> None:
        _rectangle(address)
        self._edit("sheet.op:unmerge_cells", range=address, kind="exact")

    def set_print_area(self, address: str, *, landscape: bool = False) -> None:
        _rectangle(address)
        if not isinstance(landscape, bool):
            raise TypeError("landscape must be a boolean")
        self._edit("sheet.op:configure_print", print_area=[address],
                   orientation="landscape" if landscape else "portrait")

    def add_table(self, address: str, *, name: str) -> None:
        top, left, bottom, right = _rectangle(address)
        if top == bottom:
            raise ValueError("table requires a header and at least one data row")
        if (not isinstance(name, str) or not re.fullmatch(r"[^\W\d][\w.]{0,254}", name)
                or re.fullmatch(r"(?i)[rc]|r[0-9]+c[0-9]+", name)):
            raise ValueError("invalid table name")
        if re.fullmatch(r"[A-Za-z]{1,3}[1-9][0-9]{0,6}", name):
            row, col = _parse_row_col(name)
            if row < 1048576 and col < 16384:
                raise ValueError("a cell reference cannot be a table name")
        revision = self._book.revision
        headers = self.read_range(f"{_format_a1(top, left)}:{_format_a1(top, right)}")[0]
        if any(not isinstance(h, str) or not h.strip() or len(h) > 255 for h in headers):
            raise ValueError("table headers must be non-empty strings of at most 255 characters")
        if len({str(h).strip().casefold() for h in headers}) != len(headers):
            raise ValueError("table headers must be unique")
        self._edit("sheet.op:add_table", expected_version=revision, range=address, name=name, has_header=True)

    def add_validation(self, address: str, *, choices: Sequence[str]) -> None:
        _rectangle(address)
        items = _strings(choices)
        if any(any(ch in item for ch in ',"\n\r') for item in items) or len(",".join(items).encode("utf-16-le")) > 510:
            raise ValueError("invalid inline validation list or list exceeds 255 characters")
        self._edit("sheet.op:add_data_validation", range=address, kind="list", items=items)

    def copy_range(self, source: str, *, destination: str) -> None:
        """Copy a disjoint rectangle, translating relative formula references."""
        top, left, bottom, right = _rectangle(source)
        row, col = _local_cell(destination)
        end_row, end_col = row + bottom - top, col + right - left
        if end_row >= 1048576 or end_col >= 16384:
            raise ValueError("copy exceeds worksheet bounds")
        if row <= bottom and end_row >= top and col <= right and end_col >= left:
            raise ValueError("overlapping copies are not supported")
        self._edit("sheet.op:copy_range", source=source, destination=destination,
                   copy_values=True, copy_formats=True, copy_formulas=True, adjust_formulas=True)

    def add_chart(self, kind: str, *, categories: str, values: str, anchor: str, title: str = "") -> None:
        """Use matching local vectors and a top-left cell or two-cell anchor."""
        if kind not in ("column", "column_stacked", "bar", "bar_stacked", "line", "line_markers",
                        "area", "radar", "pie", "doughnut", "scatter"):
            raise ValueError("unsupported chart type")
        if not isinstance(title, str):
            raise TypeError("title must be a string")

        def vector_size(address: str) -> int:
            top, left, bottom, right = _rectangle(address)
            if top != bottom and left != right:
                raise ValueError("chart data requires one row or column")
            return bottom - top + right - left + 1

        if vector_size(categories) != vector_size(values):
            raise ValueError("chart vectors must have equal length")
        top, left, bottom, right = _rectangle(anchor)
        if ":" not in anchor:
            bottom, right = top + 14, left + 6
        if bottom <= top or right <= left or bottom >= 1048576 or right >= 16384:
            raise ValueError("invalid chart anchor")
        revision = self._book.revision
        name = self.name
        key = "x_values_range" if kind == "scatter" else "categories_range"
        series = {key: _absolute_range(name, categories), "values_range": _absolute_range(name, values)}
        self._edit("sheet.op:add_chart", expected_version=revision, chart_type=kind, title=title,
                   anchor={"from_col": left, "from_row": top, "to_col": right, "to_row": bottom}, series=[series])

    def append_rows(self, rows: Sequence[Sequence[CellValue]]) -> None:
        """Append from A below the used range and grow a matching trailing table atomically."""
        outline = self._book._raw_snapshot(detail="outline")
        sheets = outline["sheets"]
        current = sheets[_resolve_sheet_index(self._locator, _sheet_metadata(sheets))]
        used = current["used_range"]
        start = _rectangle(used["range"])[2] + 1 if used else 0
        encoded = _encode_matrix(rows, start, 0)
        if any(value is None for row in encoded for value in row):
            raise ValueError("appended rows must contain explicit values")
        ops = [{"op": "sheet.op:append_rows", "args": {"sheet": self._locator, "values": encoded}}]
        for table in self._book.inspect_objects(self._locator, categories=["tables"])["tables"]:
            top, left, bottom, right = _rectangle(table["ref"])
            if left != 0 or bottom + 1 != start:
                continue
            if table.get("totals_row_count") or right + 1 != len(encoded[0]):
                raise ValueError("cannot extend a totals row or a table with different width")
            target = f"A{top + 1}:{_format_a1(start + len(encoded) - 1, right)}"
            ops.append({"op": "sheet.op:resize_table", "args": {
                "sheet": self._locator, "name": table["name"], "range": target,
            }})
        self._book.apply({"expected_version": outline["revision"], "atomicity": "all_or_nothing", "ops": ops},
                         raise_on_error=True)

    def insert_rows(self, index: int, count: int = 1) -> None:
        """Insert ``count`` blank rows at 0-based ``index``."""
        if type(index) is not int or not 0 <= index < 1048576:
            raise ValueError("index must be an integer in [0, 1048575]")
        if type(count) is not int or count < 1:
            raise ValueError("count must be a positive integer")
        self._edit("sheet.op:insert_rows", row=index + 1, count=count)

    def delete_rows(self, index: int, count: int = 1) -> None:
        """Delete ``count`` rows starting at 0-based ``index``."""
        if type(index) is not int or not 0 <= index < 1048576:
            raise ValueError("index must be an integer in [0, 1048575]")
        if type(count) is not int or count < 1:
            raise ValueError("count must be a positive integer")
        self._edit("sheet.op:delete_rows", row=index + 1, count=count)

    def insert_columns(self, index: int, count: int = 1) -> None:
        """Insert ``count`` blank columns at 0-based ``index``."""
        if type(index) is not int or not 0 <= index < 16384:
            raise ValueError("index must be an integer in [0, 16383]")
        if type(count) is not int or count < 1:
            raise ValueError("count must be a positive integer")
        self._edit("sheet.op:insert_columns", column=index + 1, count=count)

    def delete_columns(self, index: int, count: int = 1) -> None:
        """Delete ``count`` columns starting at 0-based ``index``."""
        if type(index) is not int or not 0 <= index < 16384:
            raise ValueError("index must be an integer in [0, 16383]")
        if type(count) is not int or count < 1:
            raise ValueError("count must be a positive integer")
        self._edit("sheet.op:delete_columns", column=index + 1, count=count)

    def set_note(self, ref: str, text: str, *, author: str = "OpenXML") -> None:
        """Create or update one legacy note without replacing a threaded conversation."""
        _local_cell(ref)
        _strings([text, author])
        checks = [
            {"op": "sheet.op:manage_notes", "args": {"sheet": self._locator, "action": "get", "cell": ref}},
            {"op": "sheet.op:manage_threaded_comments", "args": {"sheet": self._locator, "action": "list"}},
        ]
        report = self._book.apply({"ops": checks}, raise_on_error=True)
        note, threads = report.results()
        if any(c["cell"] == ref.upper() for c in threads["result"]["comments"]):
            raise CabiError(OPENXML_ERROR_CONFLICT, "cell belongs to a threaded conversation")
        action = "update" if note["result"]["found"] else "add"
        self._edit("sheet.op:manage_notes", expected_version=report.document_version,
                   action=action, cell=ref, text=text, author=author)


def _sheet_metadata(sheets: Sequence[Mapping[str, Any]]) -> list[tuple[int, str, int | None]]:
    return [(i, s["name"], s.get("sheet_id")) for i, s in enumerate(sheets)]


class Workbook(SessionBase):
    """An Excel workbook: create, inspect, update cells/formulas, validate, save."""

    _kind_label = "workbook"

    @classmethod
    def create(cls, path: os.PathLike[str] | str) -> "Workbook":
        target = _path(os.fspath(path))
        resp = cabi().call_json(cabi().package_create_json, _encode(json.dumps({"doc_type": "sheet"})))
        _raise_if_envelope_failed(resp, f"Workbook.create({target})")
        return cls(
            str(resp["session_id"]),
            target,
            str(resp.get("document_version", "v1")),
            disk_sha256=str(resp["sha256"]) if resp.get("sha256") else None,
        )

    @classmethod
    def open(
        cls, path: os.PathLike[str] | str, *, read_only: bool = False, repair: bool = False,
    ) -> "Workbook":
        """Open an existing .xlsx for reading (optionally strict read-only) or editing."""
        if not isinstance(repair, bool):
            raise TypeError("repair must be a bool")
        if read_only and repair:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Cannot combine read_only=True with repair=True")
        target = _path(os.fspath(path))
        open_req: dict[str, Any] = {"path": target}
        if read_only:
            open_req["mode"] = "read"
        if repair:
            open_req["repair"] = True
        resp = cabi().call_json(cabi().package_open_json, _encode(json.dumps(open_req)))
        _raise_if_envelope_failed(resp, f"Workbook.open({target})")
        if resp.get("doc_type") != "sheet":
            cabi().call_json(
                cabi().package_close_json,
                _encode(json.dumps({"session_id": resp["session_id"], "discard_changes": True})),
            )
            raise CabiError(OPENXML_ERROR_INVALID_ARGUMENT, f"Expected a Spreadsheet package (.xlsx): {target}")
        return cls(
            str(resp["session_id"]),
            target,
            str(resp.get("document_version", "v1")),
            disk_sha256=str(resp["sha256"]) if resp.get("sha256") else None,
            read_only=read_only,
        )

    # -- reading -----------------------------------------------------------

    def _raw_snapshot(
        self,
        *,
        layout: str = "cells",
        detail: str = "full",
        page_size: int = 5000,
        cursor: str = "",
    ) -> dict[str, Any]:
        opts: dict[str, Any] = {"layout": layout, "detail": detail, "page_size": int(page_size)}
        if cursor:
            opts["cursor"] = cursor
        return cabi().call_json(
            cabi().sheet_snapshot_json,
            _encode(self.session_id),
            _encode(json.dumps(opts)),
        )

    def snapshot_json(
        self,
        *,
        layout: str = "cells",
        detail: str = "full",
        page_size: int = 5000,
        cursor: str = "",
    ) -> str:
        return json.dumps(self._raw_snapshot(layout=layout, detail=detail, page_size=page_size, cursor=cursor))

    def snapshot(self) -> list[SheetSnapshot]:
        raw = self._raw_snapshot(layout="cells", page_size=5000)
        if raw.get("revision"):
            self._revision = str(raw["revision"])
        sheets_meta = list(raw.get("sheets", ()))
        tables_all = list(raw.get("tables", ()))
        names_all = list(raw.get("defined_names", ()))
        regions_all = list(raw.get("regions", ()))
        cells_by_sheet: dict[str, list[dict[str, Any]]] = {str(s.get("name", "")): [] for s in sheets_meta}
        for cell_item in raw.get("cells", ()):
            sname = str(cell_item.get("sheet", ""))
            cells_by_sheet.setdefault(sname, []).append(cell_item)

        while raw.get("truncation", {}).get("truncated") and raw.get("next_cursor"):
            raw = self._raw_snapshot(layout="cells", page_size=5000, cursor=str(raw["next_cursor"]))
            for cell_item in raw.get("cells", ()):
                sname = str(cell_item.get("sheet", ""))
                cells_by_sheet.setdefault(sname, []).append(cell_item)

        out: list[SheetSnapshot] = []
        for idx, sm in enumerate(sheets_meta):
            sname = str(sm.get("name", f"Sheet{idx + 1}"))
            sheet_tables = [t for t in tables_all if t.get("sheet") == sname]
            sheet_regions = [r for r in regions_all if r.get("sheet") == sname]
            sheet_names = [n for n in names_all if n.get("sheet") in (None, "", sname)]
            out.append(SheetSnapshot.from_snapshot_json(
                idx,
                sname,
                cells_by_sheet.get(sname, []),
                sheet_id=sm.get("sheet_id"),
                used_range=sm.get("used_range"),
                merges=tuple(sm.get("merges") or ()),
                visibility=str(sm.get("visibility", "visible")),
                tables=sheet_tables,
                defined_names=sheet_names,
                regions=sheet_regions,
            ))
        return out

    def sheets(self) -> list[dict[str, Any]]:
        """Return outline metadata for every worksheet without reading cell matrices."""
        raw = self._raw_snapshot(layout="cells", detail="outline")
        if raw.get("revision"):
            self._revision = str(raw["revision"])
        return list(raw.get("sheets", ()))

    def _locate_sheet(self, key: _SheetLocator) -> tuple[int, str, int]:
        metadata = _sheet_metadata(self.sheets())
        index = _resolve_sheet_index(key, metadata)
        _, name, sid = metadata[index]
        if sid is None:
            raise CabiError(OPENXML_ERROR_NOT_FOUND, f"missing sheet_id for {name!r}")
        if sum(other == sid for _, _, other in metadata) != 1:
            raise CabiError(OPENXML_ERROR_CONFLICT, f"ambiguous sheet_id={sid}")
        return index, name, sid

    def sheet(self, key: _SheetLocator) -> Worksheet:
        """Bind a zero-based position, exact name or consistent locator to its persistent ID."""
        return Worksheet(self, self._locate_sheet(key)[2])

    def sheet_by_id(self, sheet_id: int) -> Worksheet:
        return self.sheet({"sheet_id": sheet_id})

    def add_sheet(self, name: str, *, index: int | None = None) -> Worksheet:
        """Insert at a zero-based position, or append when omitted."""
        self._require_writable("add_sheet")
        if not isinstance(name, str):
            raise TypeError("worksheet name must be a string")
        args: dict[str, Any] = {"name": name}
        request: dict[str, Any] = {"ops": [{"op": "sheet.op:add_sheet", "args": args}]}
        if index is not None:
            outline = self._raw_snapshot(detail="outline")
            _check_tab_index(index, len(outline["sheets"]) + 1)
            args["position"] = index
            request["expected_version"] = outline["revision"]
        report = self.apply(request, raise_on_error=True)
        return Worksheet(self, report.results()[0]["result"]["sheet_ref"]["sheet_id"])

    def cells(self, sheet: _SheetLocator = 0) -> dict[str, Cell]:
        sheets = self.snapshot()
        idx = _resolve_sheet_index(sheet, [(s.index, s.name, s.sheet_id) for s in sheets])
        return sheets[idx].by_ref()

    def inspect_cell(
        self,
        ref: str,
        *,
        sheet: _SheetLocator | None = None,
        include_style_id: bool = True,
    ) -> Cell | None:
        if not isinstance(ref, str) or not ref.strip() or ":" in ref:
            raise ValueError(f"invalid single-cell reference: {ref!r}")
        req: dict[str, Any] = {"range": ref, "include_style_id": bool(include_style_id)}
        if sheet is not None:
            req["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        raw = cabi().call_json(
            cabi().sheet_read_range_json,
            _encode(self.session_id),
            _encode(json.dumps(req)),
        )
        _raise_if_envelope_failed(raw, "Workbook.inspect_cell")
        if raw.get("revision"):
            self._revision = str(raw["revision"])
        cells_list = raw.get("cells") or []
        if len(cells_list) != 1:
            raise ValueError(f"inspect_cell() requires a single-cell reference, got {ref!r}")
        c = cells_list[0]
        if c.get("type") == "empty" and not c.get("formula"):
            return None
        return Cell.from_json(c)

    def _inspect_sheet_op(self, op_name: str, args: Mapping[str, Any], caller: str) -> dict[str, Any]:
        report = self.apply({"ops": [{"op": op_name, "args": dict(args)}]})
        _raise_if_envelope_failed(report._payload, caller)
        return dict(report.results()[0]["result"])

    def inspect_stylesheet(self, *, used_only: bool = False) -> dict[str, Any]:
        """Return parsed theme colors/fonts, number formats, fonts, fills, borders, named styles, and cell XFs."""
        return self._inspect_sheet_op(
            "sheet.op:inspect_styles",
            {"scope": "workbook", "used_only": bool(used_only)},
            "Workbook.inspect_stylesheet",
        )

    def inspect_theme(self) -> dict[str, Any]:
        """Return the workbook theme color palette and major/minor fonts."""
        return dict(self.inspect_stylesheet(used_only=False).get("theme") or {})

    def inspect_styles(
        self,
        range: str | None = None,
        *,
        sheet: _SheetLocator | None = None,
        resolve: str = "effective",
        sparse: bool = False,
        used_only: bool = False,
    ) -> dict[str, Any]:
        """Return workbook-wide stylesheet tables when ``range`` is omitted,
        or deduplicated resolved styles for a cell range (or a sheet's used range)."""
        if resolve not in ("direct", "effective"):
            raise ValueError(f"resolve must be 'direct' or 'effective', got {resolve!r}")
        if range is None:
            if sheet is None:
                return self.inspect_stylesheet(used_only=used_only)
            sheets_meta = self.sheets()
            idx = _resolve_sheet_index(
                sheet,
                [(i, str(sm.get("name", "")), sm.get("sheet_id")) for i, sm in enumerate(sheets_meta)],
            )
            meta = sheets_meta[idx]
            used = meta.get("used_range")
            used_addr = str(used.get("range", "")).strip() if isinstance(used, Mapping) else ""
            if not used_addr:
                empty: dict[str, Any] = {
                    "scope": "range",
                    "sheet": str(meta.get("name", "")),
                    "range": "",
                    "resolve": resolve,
                    "styles": {},
                }
                empty["cells" if sparse else "style_ids"] = []
                return empty
            range = used_addr
        else:
            if not isinstance(range, str) or not range.strip():
                raise ValueError(f"range must be a non-empty string, got {range!r}")
        args: dict[str, Any] = {
            "scope": "range",
            "range": range,
            "resolve": resolve,
            "sparse": bool(sparse),
        }
        if sheet is not None:
            args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        return self._inspect_sheet_op("sheet.op:inspect_styles", args, "Workbook.inspect_styles")

    def inspect_style(
        self,
        ref: str,
        *,
        sheet: _SheetLocator | None = None,
        resolve: str = "effective",
    ) -> dict[str, Any]:
        """Return the resolved style dictionary for one cell."""
        if not isinstance(ref, str) or not ref.strip() or ":" in ref:
            raise ValueError(f"inspect_style() requires a single-cell reference, got {ref!r}")
        if resolve not in ("direct", "effective"):
            raise ValueError(f"resolve must be 'direct' or 'effective', got {resolve!r}")
        args: dict[str, Any] = {
            "scope": "range",
            "range": ref,
            "resolve": resolve,
            "sparse": False,
        }
        if sheet is not None:
            args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        res = self._inspect_sheet_op("sheet.op:inspect_styles", args, "Workbook.inspect_style")
        grid = res.get("style_ids") or []
        if len(grid) != 1 or len(grid[0]) != 1:
            raise ValueError(f"inspect_style() requires a single-cell reference, got {ref!r}")
        sid = str(grid[0][0])
        return dict((res.get("styles") or {}).get(sid, {}))

    def inspect_layout(
        self,
        sheet: _SheetLocator = 0,
        *,
        row_range: tuple[int, int] | None = None,
        col_range: tuple[int, int] | None = None,
        include_print: bool = True,
    ) -> dict[str, Any]:
        """Return sparse column/row dimensions, sheet views, tab color, merges, and print setup."""
        args: dict[str, Any] = {
            "sheet": dict(sheet) if isinstance(sheet, Mapping) else sheet,
            "include_print": bool(include_print),
        }
        if row_range is not None:
            args["row_range"] = [int(row_range[0]), int(row_range[1])]
        if col_range is not None:
            args["col_range"] = [int(col_range[0]), int(col_range[1])]
        return self._inspect_sheet_op("sheet.op:inspect_layout", args, "Workbook.inspect_layout")

    def inspect_objects(
        self,
        sheet: _SheetLocator = 0,
        *,
        categories: Sequence[str] | None = None,
    ) -> dict[str, Any]:
        """Return structured worksheet objects (tables, autofilter, CFs, validations, hyperlinks, charts, images, protection)."""
        args: dict[str, Any] = {
            "sheet": dict(sheet) if isinstance(sheet, Mapping) else sheet,
        }
        if categories is not None:
            if isinstance(categories, (str, bytes)):
                raise ValueError("categories must be a sequence of category names, not a string")
            args["categories"] = [str(c) for c in categories]
        return self._inspect_sheet_op("sheet.op:inspect_objects", args, "Workbook.inspect_objects")

    def get_cells(self, sheet: _SheetLocator = 0) -> dict[str, str]:
        raw = self._raw_snapshot(layout="values", page_size=50000)
        if raw.get("revision"):
            self._revision = str(raw["revision"])
        sheets_meta = list(raw.get("sheets", ()))
        idx = _resolve_sheet_index(
            sheet,
            [(i, str(sm.get("name", "")), sm.get("sheet_id")) for i, sm in enumerate(sheets_meta)],
        )
        merged: dict[str, str] = {}
        first_vals = sheets_meta[idx].get("values") or {}
        if isinstance(first_vals, dict):
            merged.update({str(k): str(v) for k, v in first_vals.items()})
        while raw.get("truncation", {}).get("truncated") and raw.get("next_cursor"):
            raw = self._raw_snapshot(layout="values", page_size=50000, cursor=str(raw["next_cursor"]))
            cur_sheets = list(raw.get("sheets", ()))
            if idx < len(cur_sheets):
                page_vals = cur_sheets[idx].get("values") or {}
                if isinstance(page_vals, dict):
                    merged.update({str(k): str(v) for k, v in page_vals.items()})
        return merged

    # -- writing -----------------------------------------------------------

    def apply(self, payload: Mapping[str, Any] | str, *, raise_on_error: bool = False) -> Report:
        """Apply one L3 batch. Retry the same request with its original idempotency_key."""
        report = self._apply_batch(payload, 1)
        if raise_on_error:
            report.raise_for_status()
        return report

    def set_cells(
        self, cells: Mapping[str, Any] | None = None, *, sheet: _SheetLocator | None = None, **named: Any,
    ) -> None:
        """Write cells on a zero-based index, exact name or explicit sheet_id locator.

        With no sheet argument, qualified addresses select their own sheet and
        unqualified addresses use the first worksheet. Explicit locators must agree.
        """
        self._require_writable("set_cells")
        merged: dict[str, Any] = {}
        if cells:
            merged.update(cells)
        merged.update(named)
        if not merged:
            raise ValueError("set_cells needs at least one cell")
        ops: list[dict[str, Any]] = []
        grid: dict[int, dict[int, Any]] = {}

        for ref, value in merged.items():
            if value is None:
                ops.append({"op": "sheet.op:clear_range", "args": {"range": ref, "scope": "contents"}})
                continue
            cleaned = ref.strip()
            if "!" not in cleaned and _CELL_REF_RE.match(cleaned):
                r0, c0 = _parse_row_col(cleaned)
                grid.setdefault(r0, {})[c0] = _sheet_cell_value(value)
            else:
                ops.append({"op": "sheet.op:set_cells", "args": {"range": cleaned, "values": [[_sheet_cell_value(value)]]}})

        if grid:
            pending_rect: tuple[int, int, int, list[list[Any]]] | None = None
            for r0 in sorted(grid):
                row_map = grid[r0]
                cols = sorted(row_map)
                runs: list[tuple[int, int, list[Any]]] = []
                run_start = cols[0]
                run_vals = [row_map[cols[0]]]
                prev_c = cols[0]
                for c in cols[1:]:
                    if c == prev_c + 1:
                        run_vals.append(row_map[c])
                    else:
                        runs.append((run_start, prev_c, run_vals))
                        run_start = c
                        run_vals = [row_map[c]]
                    prev_c = c
                runs.append((run_start, prev_c, run_vals))

                if len(runs) == 1 and pending_rect is not None:
                    pr0, pc0, pc1, pmat = pending_rect
                    rc0, rc1, rvals = runs[0]
                    if r0 == pr0 + len(pmat) and rc0 == pc0 and rc1 == pc1:
                        pmat.append(rvals)
                        continue
                if pending_rect is not None:
                    pr0, pc0, pc1, pmat = pending_rect
                    ops.append({"op": "sheet.op:set_cells", "args": {"range": _format_a1(pr0, pc0), "values": pmat}})
                    pending_rect = None
                if len(runs) == 1:
                    rc0, rc1, rvals = runs[0]
                    pending_rect = (r0, rc0, rc1, [rvals])
                else:
                    for rc0, rc1, rvals in runs:
                        ops.append({"op": "sheet.op:set_cells", "args": {"range": _format_a1(r0, rc0), "values": [rvals]}})

            if pending_rect is not None:
                pr0, pc0, pc1, pmat = pending_rect
                ops.append({"op": "sheet.op:set_cells", "args": {"range": _format_a1(pr0, pc0), "values": pmat}})

        if sheet is not None:
            locator = dict(sheet) if isinstance(sheet, Mapping) else sheet
            for op in ops:
                op["args"]["sheet"] = locator

        chunk_size = 1500
        for i in range(0, len(ops), chunk_size):
            self.apply({"ops": ops[i : i + chunk_size]}, raise_on_error=True)

    def read_range(
        self,
        address: str,
        *,
        sheet: _SheetLocator | None = None,
        calculated: bool = False,
        include_style_id: bool = False,
        include_styles: bool = False,
        resolve: str = "effective",
    ) -> list[list[Any]] | dict[str, Any]:
        """Return stored or calculated values for one A1 window, without taking a workbook snapshot.

        Empty cells and formulas without a stored result return None. Set
        ``include_style_id=True`` or ``include_styles=True`` to return the full
        result dictionary containing ``rows``, ``style_ids``, and ``styles``.
        """
        args: dict[str, Any] = {"range": address}
        if sheet is not None:
            args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        if calculated:
            args["calculated"] = True
        if include_style_id:
            args["include_style_id"] = True
        if include_styles:
            args["include_styles"] = True
        if include_style_id or include_styles:
            args["resolve"] = resolve
        report = self.apply({"ops": [{"op": "sheet.op:read_range", "args": args}]})
        _raise_if_envelope_failed(report._payload, "Workbook.read_range")
        result = dict(report.results()[0]["result"])
        if include_style_id or include_styles:
            return result
        return result["rows"]

    def write_range(
        self, values: Sequence[Sequence[Any]], *, start: str = "A1", sheet: _SheetLocator | None = None,
    ) -> None:
        """Write one dense matrix with one atomic native operation. None skips a cell.

        Use set_cells for sparse edits and explicit clears. Split oversized requests
        explicitly; independent calls are not one transaction.
        """
        self._require_writable("write_range")
        row0, col0 = _local_cell(start)
        encoded_values = _encode_matrix(values, row0, col0)
        args: dict[str, Any] = {"range": start, "values": encoded_values}
        if sheet is not None:
            args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        self.apply({"ops": [{"op": "sheet.op:set_cells", "args": args}]}, raise_on_error=True)

    def set_cell(self, ref: str, value: Any, *, sheet: _SheetLocator | None = None) -> None:
        self._require_writable("set_cell")
        cleaned = _validate_single_cell_ref(ref)
        self.set_cells({cleaned: value}, sheet=sheet)

    def get_cell(
        self, ref: str, *, sheet: _SheetLocator | None = None, calculated: bool = False
    ) -> CellValue | None:
        """Return the value of one cell (the counterpart of :meth:`set_cell`).

        An empty cell, or a formula without a stored result, returns None. Pass
        ``calculated=True`` for recalculated formula results; use :meth:`inspect_cell` when the formula
        text or style is needed.
        """
        cleaned = _validate_single_cell_ref(ref)
        rows = self.read_range(cleaned, sheet=sheet, calculated=calculated)
        assert isinstance(rows, list)
        return rows[0][0] if rows and rows[0] else None

    def set_formula(
        self,
        ref: str,
        formula: str,
        *,
        sheet: _SheetLocator | None = None,
        array: bool = False,
        dynamic_array: bool = False,
    ) -> None:
        """Write one formula (the single-cell form of :meth:`set_formulas`)."""
        self._require_writable("set_formula")
        if not isinstance(ref, str) or not ref.strip() or ":" in ref:
            raise ValueError(f"invalid single-cell reference: {ref!r}")
        self.set_formulas({ref: formula}, sheet=sheet, array=array, dynamic_array=dynamic_array)

    def set_formulas(
        self,
        formulas: Mapping[str, str | Mapping[str, Any]],
        *,
        sheet: _SheetLocator | None = None,
        array: bool = False,
        dynamic_array: bool = False,
    ) -> None:
        self._require_writable("set_formulas")
        if not formulas:
            raise ValueError("set_formulas needs at least one cell")
        ops: list[dict[str, Any]] = []
        for ref, body in formulas.items():
            args: dict[str, Any] = {"range" if ":" in ref else "cell": ref}
            if isinstance(body, Mapping):
                raw_formula = body.get("formula") if "formula" in body else body.get("f")
                if not isinstance(raw_formula, str) or not raw_formula:
                    raise ValueError(f"formula entry for {ref!r} must define a non-empty 'formula' string")
                stripped = raw_formula.strip()
                if not (stripped.startswith("=") or (stripped.startswith("{") and stripped.endswith("}"))):
                    stripped = "=" + stripped
                args["formula"] = stripped
                for key in ("array", "dynamic_array", "formula_type", "spill_range", "cached_values", "cached_value"):
                    if key in body and body[key] is not None:
                        args[key] = body[key]
                if "formula_type" not in args:
                    if dynamic_array and "dynamic_array" not in args:
                        args["dynamic_array"] = True
                    elif array and "array" not in args:
                        args["array"] = True
            else:
                if not isinstance(body, str) or not body.strip():
                    raise ValueError(f"formula for {ref!r} must be a non-empty string")
                stripped = body.strip()
                if not (stripped.startswith("=") or (stripped.startswith("{") and stripped.endswith("}"))):
                    stripped = "=" + stripped
                args["formula"] = stripped
                if dynamic_array:
                    args["dynamic_array"] = True
                elif array:
                    args["array"] = True
            if sheet is not None:
                args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
            ops.append({"op": "sheet.op:set_formula", "args": args})
        self.apply({"ops": ops}, raise_on_error=True)

    def replace_text(
        self,
        old: str,
        new: str,
        *,
        sheet: _SheetLocator | None = None,
        range: str | None = None,
        match_case: bool = True,
        match_entire_cell: bool = False,
        max_replacements: int | None = None,
    ) -> int:
        """Safely find and replace literal text in string-constant cells.

        Skips formula/calculated cells, table headers, pivot ranges, locked cells
        on protected sheets, and non-string values. Use ``apply()`` with
        ``sheet.op:replace_text`` when detailed ``skipped`` diagnostics are needed.
        """
        if max_replacements is not None and isinstance(max_replacements, bool):
            raise ValueError("max_replacements must be a positive integer, not bool")
        args: dict[str, Any] = {
            "old": old,
            "new": new,
            "match_case": match_case,
            "match_entire_cell": match_entire_cell,
        }
        if sheet is not None:
            args["sheet"] = dict(sheet) if isinstance(sheet, Mapping) else sheet
        if range is not None:
            args["range"] = range
        if max_replacements is not None:
            args["max_replacements"] = max_replacements
        report = self.apply({"ops": [{"op": "sheet.op:replace_text", "args": args}]})
        _raise_if_envelope_failed(report._payload, "Workbook.replace_text")
        report.raise_for_status()
        rows = report.results()
        if rows:
            return int(rows[0].get("result", {}).get("replaced_count", 0))
        return 0

    def __repr__(self) -> str:
        if self.closed:
            return "<openxml.Workbook (closed)>"
        return f"<openxml.Workbook path={self.path!r}>"
