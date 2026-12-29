"""Session-bound references to PowerPoint slides, shapes, and native tables."""

from __future__ import annotations

import os
import re
from collections.abc import Mapping, Sequence
from typing import TYPE_CHECKING, Any, Literal

from ._cabi import (
    OPENXML_ERROR_CONFLICT,
    OPENXML_ERROR_NOT_FOUND,
    OPENXML_ERROR_STALE_ID,
    CabiError,
    HandleClosed,
)
from ._document import _raise_if_envelope_failed
from .units import Bounds, Length

if TYPE_CHECKING:
    from ._deck import Deck

_XML_INVALID_RE = re.compile(r"[\x00-\x08\x0b\x0c\x0e-\x1f\ud800-\udfff\ufffe\uffff]")
_HEX6_RE = re.compile(r"^#?([0-9A-Fa-f]{6})$")
_MAX_UINT32 = 0xFFFFFFFF
_MIN_SLIDE_ID = 256
_MAX_SLIDE_ID = 0x7FFFFFFF
_ALIGNMENTS = ("left", "center", "right")


def _require_index(value: int, name: str = "index") -> int:
    if type(value) is not int:
        raise TypeError(f"{name} must be an integer, got {type(value).__name__}")
    if value < 0:
        raise IndexError(f"{name} must be non-negative, got {value}")
    return value


def _require_slide_id(value: int) -> int:
    if type(value) is not int:
        raise TypeError(f"slide_id must be an integer, got {type(value).__name__}")
    if not _MIN_SLIDE_ID <= value <= _MAX_SLIDE_ID:
        raise ValueError(f"slide_id must be in [{_MIN_SLIDE_ID}, {_MAX_SLIDE_ID}], got {value}")
    return value


def _require_shape_id(value: int) -> int:
    if type(value) is not int:
        raise TypeError(f"shape_id must be an integer, got {type(value).__name__}")
    if not 1 <= value <= _MAX_UINT32:
        raise ValueError(f"shape_id must be in [1, {_MAX_UINT32}], got {value}")
    return value


def _require_text(value: str, name: str = "text", *, required: bool = False) -> str:
    if not isinstance(value, str):
        raise TypeError(f"{name} must be a string, got {type(value).__name__}")
    if required and not value:
        raise ValueError(f"{name} must be non-empty")
    if _XML_INVALID_RE.search(value):
        raise ValueError(f"{name} contains an invalid XML character")
    return value


def _require_bool(value: bool, name: str) -> bool:
    if type(value) is not bool:
        raise TypeError(f"{name} must be a bool, got {type(value).__name__}")
    return value


def _require_bounds(bounds: Bounds, *, require_positive_area: bool = True) -> dict[str, int]:
    if not isinstance(bounds, Bounds):
        raise TypeError(f"bounds must be an openxml.Bounds, got {type(bounds).__name__}")
    return bounds._to_bounds(require_positive_area=require_positive_area)


def _require_hex6(color: str, name: str = "color") -> str:
    if not isinstance(color, str):
        raise TypeError(f"{name} must be a 6-digit hex color string, got {type(color).__name__}")
    match = _HEX6_RE.match(color)
    if not match:
        raise ValueError(f"{name} must be a 6-digit RGB hex color, got {color!r}")
    return "#" + match.group(1).upper()


def _require_alignment(alignment: str) -> str:
    if not isinstance(alignment, str) or alignment not in _ALIGNMENTS:
        raise ValueError(f"alignment must be one of {_ALIGNMENTS}, got {alignment!r}")
    return alignment


def _require_rows(rows: Sequence[Sequence[str]]) -> list[list[str]]:
    if not isinstance(rows, Sequence) or isinstance(rows, (str, bytes, bytearray)):
        raise TypeError("rows must be a non-empty 2D sequence of strings")
    if not rows:
        raise ValueError("rows must be non-empty")
    out: list[list[str]] = []
    width: int | None = None
    for ri, row in enumerate(rows):
        if not isinstance(row, Sequence) or isinstance(row, (str, bytes, bytearray)):
            raise TypeError(f"rows[{ri}] must be a sequence of strings")
        if not row:
            raise ValueError(f"rows[{ri}] must be non-empty")
        if width is None:
            width = len(row)
        elif len(row) != width:
            raise ValueError(f"rows[{ri}] has length {len(row)}, expected {width}")
        out.append([_require_text(cell, f"rows[{ri}][{ci}]") for ci, cell in enumerate(row)])
    return out


def _bounds_from_dict(raw: Mapping[str, Any]) -> Bounds:
    if "left" in raw:
        return Bounds.from_emu(int(raw["left"]), int(raw["top"]), int(raw["width"]), int(raw["height"]))
    return Bounds.from_emu(int(raw["x"]), int(raw["y"]), int(raw["w"]), int(raw["h"]))


def _walk_shapes(items: Sequence[Mapping[str, Any]]) -> list[Mapping[str, Any]]:
    out: list[Mapping[str, Any]] = []
    for item in items:
        out.append(item)
        children = item.get("children")
        if isinstance(children, list):
            out.extend(_walk_shapes(children))
    return out


class _DeckObjectRef:
    __slots__ = ("_deck", "_session", "_slide_id")

    def __init__(self, deck: Deck, slide_id: int) -> None:
        self._deck = deck
        self._session = deck.session_id
        self._slide_id = _require_slide_id(slide_id)

    @property
    def slide_id(self) -> int:
        return self._slide_id

    def _check_session(self) -> None:
        if self._deck.closed:
            raise HandleClosed("Deck session is closed")
        if self._deck.session_id != self._session:
            raise CabiError(OPENXML_ERROR_STALE_ID, "Reference belongs to a different Deck session")

    def _exec(self, op_name: str, args: Mapping[str, Any], caller: str) -> dict[str, Any]:
        self._check_session()
        report = self._deck.apply({"ops": [{"op": op_name, "args": dict(args)}]})
        _raise_if_envelope_failed(report._payload, caller)
        rows = report.results()
        return dict(rows[0]["result"]) if rows else {}

    def _slide_json(self) -> Mapping[str, Any]:
        self._check_session()
        raw = self._deck._raw_snapshot(slides=[{"slide_id": self._slide_id}])
        slides = raw.get("slides") or []
        if not slides:
            raise CabiError(OPENXML_ERROR_NOT_FOUND, f"Slide id={self._slide_id} not found")
        return slides[0]


class _ShapeObjectRef(_DeckObjectRef):
    __slots__ = ("_shape_id",)

    def __init__(self, deck: Deck, slide_id: int, shape_id: int) -> None:
        super().__init__(deck, slide_id)
        self._shape_id = _require_shape_id(shape_id)

    @property
    def shape_id(self) -> int:
        return self._shape_id

    def _locator(self) -> dict[str, int]:
        return {"slide_id": self._slide_id, "shape_id": self._shape_id}

    def _snapshot_entry(self) -> Mapping[str, Any]:
        slide = self._slide_json()
        matches = [
            item
            for item in _walk_shapes(slide.get("shapes") or ())
            if int(item.get("shape_id", 0)) == self._shape_id
        ]
        if not matches:
            raise CabiError(
                OPENXML_ERROR_NOT_FOUND,
                f"Shape id={self._shape_id} not found on slide id={self._slide_id}",
            )
        if len(matches) > 1:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"Duplicate shape id={self._shape_id} on slide id={self._slide_id}",
            )
        return matches[0]


class ShapeRef(_ShapeObjectRef):
    """Session-bound reference to one shape identified by ``(slide_id, shape_id)``."""

    __slots__ = ()

    def set_text(self, text: str) -> None:
        _require_text(text)
        self._exec(
            "deck.op:set_shape_text",
            {"shape": self._locator(), "text": text},
            "ShapeRef.set_text",
        )

    def replace_text(
        self,
        old: str,
        new: str,
        *,
        expected_count: int = 1,
        match_case: bool = True,
    ) -> int:
        _require_text(old, "old", required=True)
        _require_text(new, "new")
        _require_index(expected_count, "expected_count")
        _require_bool(match_case, "match_case")
        res = self._exec(
            "deck.op:replace_text",
            {
                "shape": self._locator(),
                "old": old,
                "new": new,
                "match_case": match_case,
                "expected_count": expected_count,
            },
            "ShapeRef.replace_text",
        )
        return int(res.get("replaced_count", 0))

    def bounds(self) -> Bounds:
        entry = self._snapshot_entry()
        return _bounds_from_dict(entry["bounds"])

    def local_bounds(self) -> Bounds:
        entry = self._snapshot_entry()
        raw = entry.get("local_bounds") or entry["bounds"]
        return _bounds_from_dict(raw)

    def set_bounds(self, bounds: Bounds) -> None:
        rect = _require_bounds(bounds, require_positive_area=True)
        self._exec(
            "deck.op:set_shape_geometry",
            {"shape": self._locator(), "bounds": rect},
            "ShapeRef.set_bounds",
        )

    def set_fill(self, color: str) -> None:
        fill = _require_hex6(color, "color")
        self._exec(
            "deck.op:set_shape_fill",
            {"shape": self._locator(), "fill": fill},
            "ShapeRef.set_fill",
        )

    def __repr__(self) -> str:
        return f"<openxml.ShapeRef slide_id={self._slide_id} shape_id={self._shape_id}>"


class SlideTableRef(_ShapeObjectRef):
    """Session-bound reference to a native PowerPoint table identified by ``(slide_id, shape_id)``."""

    __slots__ = ()

    def _table_meta(self) -> dict[str, Any]:
        return self._exec(
            "deck.op:inspect_table",
            {"slide": {"slide_id": self._slide_id}, "shape": self._locator()},
            "SlideTableRef.inspect_table",
        )

    def get_cell(self, row: int, column: int) -> str:
        _require_index(row, "row")
        _require_index(column, "column")
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if row >= row_count or column >= col_count:
            raise IndexError(f"Cell ({row}, {column}) out of range for {row_count}x{col_count} table")
        matrix = info.get("cells") or ()
        return str(matrix[row][column].get("text", ""))

    def set_cell(self, row: int, column: int, text: str) -> None:
        _require_index(row, "row")
        _require_index(column, "column")
        _require_text(text)
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if row >= row_count or column >= col_count:
            raise IndexError(f"Cell ({row}, {column}) out of range for {row_count}x{col_count} table")
        self._exec(
            "deck.op:update_table_cells",
            {
                "shape": self._locator(),
                "start_row": row,
                "start_col": column,
                "data": [[text]],
            },
            "SlideTableRef.set_cell",
        )

    def insert_rows(self, index: int, rows: Sequence[Sequence[str]]) -> None:
        _require_index(index, "index")
        matrix = _require_rows(rows)
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if index > row_count:
            raise IndexError(f"Row index {index} out of range for {row_count}-row table")
        if len(matrix[0]) != col_count:
            raise ValueError(f"Row width {len(matrix[0])} must equal table column count {col_count}")
        self._exec(
            "deck.op:insert_table_rows",
            {"shape": self._locator(), "row": index, "rows": matrix},
            "SlideTableRef.insert_rows",
        )

    def delete_rows(self, index: int, count: int = 1) -> None:
        _require_index(index, "index")
        _require_index(count, "count")
        if count < 1:
            raise ValueError("count must be >= 1")
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        if index + count > row_count:
            raise IndexError(f"Delete range [{index}, {index + count}) exceeds {row_count} rows")
        if count >= row_count:
            raise ValueError("Cannot delete all rows from a slide table")
        self._exec(
            "deck.op:delete_table_rows",
            {"shape": self._locator(), "row": index, "count": count},
            "SlideTableRef.delete_rows",
        )

    def insert_columns(self, index: int, columns: Sequence[Sequence[str]]) -> None:
        _require_index(index, "index")
        if not isinstance(columns, Sequence) or isinstance(columns, (str, bytes, bytearray)) or not columns:
            raise ValueError("columns must be a non-empty sequence of string sequences")
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if index > col_count:
            raise IndexError(f"Column index {index} out of range for {col_count}-column table")
        normalized: list[list[str]] = []
        for ci, col_vals in enumerate(columns):
            if not isinstance(col_vals, Sequence) or isinstance(col_vals, (str, bytes, bytearray)):
                raise TypeError(f"columns[{ci}] must be a sequence of strings")
            if len(col_vals) != row_count:
                raise ValueError(f"columns[{ci}] length {len(col_vals)} must equal table row count {row_count}")
            normalized.append([_require_text(v, f"columns[{ci}][{ri}]") for ri, v in enumerate(col_vals)])
        for offset, vals in enumerate(normalized):
            self._exec(
                "deck.op:insert_table_columns",
                {"shape": self._locator(), "column": index + offset, "count": 1, "values": vals},
                "SlideTableRef.insert_columns",
            )

    def delete_columns(self, index: int, count: int = 1) -> None:
        _require_index(index, "index")
        _require_index(count, "count")
        if count < 1:
            raise ValueError("count must be >= 1")
        info = self._table_meta()
        col_count = int(info.get("cols", 0))
        if index + count > col_count:
            raise IndexError(f"Delete range [{index}, {index + count}) exceeds {col_count} columns")
        if count >= col_count:
            raise ValueError("Cannot delete all columns from a slide table")
        self._exec(
            "deck.op:delete_table_columns",
            {"shape": self._locator(), "column": index, "count": count},
            "SlideTableRef.delete_columns",
        )

    def format_header(self, *, fill: str, color: str) -> None:
        fill_hex = _require_hex6(fill, "fill")
        color_hex = _require_hex6(color, "color")
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if row_count <= 0 or col_count <= 0:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Table has no header row to format")
        cell_styles = [
            {"row": 0, "column": c, "fill": fill_hex, "color": color_hex}
            for c in range(col_count)
        ]
        self._exec(
            "deck.op:update_table_cells",
            {"shape": self._locator(), "cell_styles": cell_styles},
            "SlideTableRef.format_header",
        )

    def align_column(self, column: int, alignment: Literal["left", "center", "right"]) -> None:
        _require_index(column, "column")
        align = _require_alignment(alignment)
        info = self._table_meta()
        row_count = int(info.get("rows", 0))
        col_count = int(info.get("cols", 0))
        if column >= col_count:
            raise IndexError(f"Column {column} out of range for {col_count}-column table")
        cell_styles = [{"row": r, "column": column, "alignment": align} for r in range(row_count)]
        self._exec(
            "deck.op:update_table_cells",
            {"shape": self._locator(), "cell_styles": cell_styles},
            "SlideTableRef.align_column",
        )

    def __repr__(self) -> str:
        return f"<openxml.SlideTableRef slide_id={self._slide_id} shape_id={self._shape_id}>"


class SlideRef(_DeckObjectRef):
    """Session-bound reference to one slide identified by persistent ``slide_id``."""

    __slots__ = ("_deleted",)

    def __init__(self, deck: Deck, slide_id: int) -> None:
        super().__init__(deck, slide_id)
        self._deleted = False

    def _check_alive(self) -> None:
        self._check_session()
        if self._deleted:
            raise CabiError(OPENXML_ERROR_STALE_ID, f"Slide id={self._slide_id} has been deleted")

    @property
    def index(self) -> int:
        self._check_alive()
        return int(self._slide_json()["index"])

    def move(self, index: int) -> None:
        self._check_alive()
        _require_index(index, "index")
        self._exec(
            "deck.op:move_slide",
            {"slide": {"slide_id": self._slide_id}, "to_index": index},
            "SlideRef.move",
        )

    def duplicate(self) -> "SlideRef":
        self._check_alive()
        res = self._exec(
            "deck.op:duplicate_slide",
            {"slide": {"slide_id": self._slide_id}},
            "SlideRef.duplicate",
        )
        new_id = int(res["created"]["slide_id"])
        return SlideRef(self._deck, new_id)

    def delete(self) -> None:
        self._check_alive()
        self._exec(
            "deck.op:delete_slide",
            {"slide": {"slide_id": self._slide_id}},
            "SlideRef.delete",
        )
        self._deleted = True

    def shape(self, name: str) -> ShapeRef:
        self._check_alive()
        _require_text(name, "name", required=True)
        slide = self._slide_json()
        matches = [
            item for item in _walk_shapes(slide.get("shapes") or ()) if str(item.get("name", "")) == name
        ]
        if not matches:
            raise CabiError(
                OPENXML_ERROR_NOT_FOUND,
                f"Shape named {name!r} not found on slide id={self._slide_id}",
            )
        if len(matches) > 1:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"Multiple shapes named {name!r} on slide id={self._slide_id}",
            )
        return ShapeRef(self._deck, self._slide_id, int(matches[0]["shape_id"]))

    def shape_by_id(self, shape_id: int) -> ShapeRef:
        self._check_alive()
        sid = _require_shape_id(shape_id)
        slide = self._slide_json()
        matches = [
            item for item in _walk_shapes(slide.get("shapes") or ()) if int(item.get("shape_id", 0)) == sid
        ]
        if not matches:
            raise CabiError(
                OPENXML_ERROR_NOT_FOUND,
                f"Shape id={sid} not found on slide id={self._slide_id}",
            )
        if len(matches) > 1:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"Duplicate shape id={sid} on slide id={self._slide_id}",
            )
        return ShapeRef(self._deck, self._slide_id, sid)

    def table(self, name_or_id: str | int) -> SlideTableRef:
        self._check_alive()
        slide = self._slide_json()
        all_shapes = _walk_shapes(slide.get("shapes") or ())
        if isinstance(name_or_id, bool):
            raise TypeError("name_or_id must be a shape name (str) or shape_id (int)")
        if isinstance(name_or_id, int):
            sid = _require_shape_id(name_or_id)
            matches = [item for item in all_shapes if int(item.get("shape_id", 0)) == sid]
        elif isinstance(name_or_id, str):
            _require_text(name_or_id, "name_or_id", required=True)
            matches = [item for item in all_shapes if str(item.get("name", "")) == name_or_id]
        else:
            raise TypeError(f"name_or_id must be str or int, got {type(name_or_id).__name__}")
        if not matches:
            raise CabiError(
                OPENXML_ERROR_NOT_FOUND,
                f"Table {name_or_id!r} not found on slide id={self._slide_id}",
            )
        if len(matches) > 1:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"Multiple shapes matching {name_or_id!r} on slide id={self._slide_id}",
            )
        entry = matches[0]
        if entry.get("type") != "table" and entry.get("table") is None:
            raise CabiError(
                OPENXML_ERROR_CONFLICT,
                f"Shape {name_or_id!r} on slide id={self._slide_id} is not a table",
            )
        return SlideTableRef(self._deck, self._slide_id, int(entry["shape_id"]))

    def add_text_box(self, text: str, *, bounds: Bounds, name: str = "") -> ShapeRef:
        self._check_alive()
        _require_text(text)
        _require_text(name, "name")
        rect = _require_bounds(bounds, require_positive_area=True)
        args: dict[str, Any] = {
            "slide": {"slide_id": self._slide_id},
            "text": text,
            "bounds": rect,
        }
        if name:
            args["name"] = name
        res = self._exec("deck.op:add_text_box", args, "SlideRef.add_text_box")
        return ShapeRef(self._deck, self._slide_id, int(res["created"]["shape_id"]))

    def add_shape(
        self,
        preset: str,
        *,
        bounds: Bounds,
        fill: str | None = None,
        name: str = "",
    ) -> ShapeRef:
        self._check_alive()
        _require_text(preset, "preset", required=True)
        _require_text(name, "name")
        rect = _require_bounds(bounds, require_positive_area=True)
        args: dict[str, Any] = {
            "slide": {"slide_id": self._slide_id},
            "preset": preset,
            "bounds": rect,
        }
        if fill is not None:
            args["fill"] = _require_hex6(fill, "fill")
        if name:
            args["name"] = name
        res = self._exec("deck.op:add_shape", args, "SlideRef.add_shape")
        return ShapeRef(self._deck, self._slide_id, int(res["created"]["shape_id"]))

    def add_table(
        self,
        rows: Sequence[Sequence[str]],
        *,
        bounds: Bounds,
        header: bool = True,
    ) -> SlideTableRef:
        self._check_alive()
        matrix = _require_rows(rows)
        rect = _require_bounds(bounds, require_positive_area=True)
        _require_bool(header, "header")
        res = self._exec(
            "deck.op:add_table",
            {
                "slide": {"slide_id": self._slide_id},
                "data": matrix,
                "bounds": rect,
                "header_row": header,
            },
            "SlideRef.add_table",
        )
        return SlideTableRef(self._deck, self._slide_id, int(res["created"]["shape_id"]))

    def add_image(
        self,
        path: os.PathLike[str] | str,
        *,
        bounds: Bounds,
        name: str = "",
        fallback_path: os.PathLike[str] | str | None = None,
        svg_path: os.PathLike[str] | str | None = None,
    ) -> ShapeRef:
        self._check_alive()
        if not isinstance(path, (str, os.PathLike)):
            raise TypeError(f"path must be a path-like or str, got {type(path).__name__}")
        if fallback_path is not None and svg_path is not None:
            raise ValueError("Specify either fallback_path or svg_path, not both")
        img_path = _require_text(os.fspath(path), "path", required=True)
        _require_text(name, "name")
        rect = _require_bounds(bounds, require_positive_area=True)
        args: dict[str, Any] = {
            "slide": {"slide_id": self._slide_id},
            "source": {"path": img_path},
            "bounds": rect,
        }
        if fallback_path is not None:
            args["fallback_source"] = {"path": _require_text(os.fspath(fallback_path), "fallback_path", required=True)}
        if svg_path is not None:
            args["svg_source"] = {"path": _require_text(os.fspath(svg_path), "svg_path", required=True)}
        if name:
            args["name"] = name
        res = self._exec("deck.op:add_image", args, "SlideRef.add_image")
        return ShapeRef(self._deck, self._slide_id, int(res["created"]["shape_id"]))

    def set_notes(self, text: str) -> None:
        self._check_alive()
        _require_text(text)
        self._exec(
            "deck.op:manage_slide_notes",
            {"slide": {"slide_id": self._slide_id}, "action": "set", "text": text},
            "SlideRef.set_notes",
        )

    def set_hidden(self, hidden: bool) -> None:
        self._check_alive()
        _require_bool(hidden, "hidden")
        self._exec(
            "deck.op:set_slide_hidden",
            {"slide": {"slide_id": self._slide_id}, "hidden": hidden},
            "SlideRef.set_hidden",
        )

    def text(self, *, include_tables: bool = True) -> str:
        self._check_alive()
        _require_bool(include_tables, "include_tables")
        res = self._exec(
            "deck.op:read_text",
            {"slide": {"slide_id": self._slide_id}, "include_tables": include_tables},
            "SlideRef.text",
        )
        return str(res.get("text", ""))

    def __repr__(self) -> str:
        state = " (deleted)" if self._deleted else ""
        return f"<openxml.SlideRef slide_id={self._slide_id}{state}>"
