"""PowerPoint deck authoring, slide snapshots, shapes, images, and inspection (L3)."""

from __future__ import annotations

import json
import os
from dataclasses import dataclass, field
from typing import Any, Mapping, Sequence

from ._cabi import (
    OPENXML_ERROR_CONFLICT,
    OPENXML_ERROR_INVALID_ARGUMENT,
    OPENXML_ERROR_NOT_FOUND,
    CabiError,
    cabi,
)
from ._deck_refs import (
    SlideRef,
    ShapeRef,
    SlideTableRef,
    _require_index,
    _require_slide_id,
    _require_text,
)
from ._document import Report, SessionBase, _encode, _path, _raise_if_envelope_failed
from .units import Bounds, Length


def _check_ref_owner(ref: SlideRef | ShapeRef | SlideTableRef, deck: "Deck | None") -> None:
    ref._check_session()
    if deck is not None and ref._deck.session_id != deck.session_id:
        raise CabiError(OPENXML_ERROR_CONFLICT, "Reference belongs to a different Deck session")


def _shape_locator_payload(
    shape: int | "Shape" | ShapeRef | SlideTableRef | Mapping[str, Any],
    *,
    deck: "Deck | None" = None,
) -> Any:
    if isinstance(shape, (ShapeRef, SlideTableRef)):
        _check_ref_owner(shape, deck)
        return {"slide_id": int(shape.slide_id), "shape_id": int(shape.shape_id)}
    if isinstance(shape, Shape):
        if deck is not None and shape._deck is not None and shape._deck.session_id != deck.session_id:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Shape belongs to a different Deck session")
        return {"shape_id": int(shape.shape_id)}
    if isinstance(shape, Mapping):
        return dict(shape)
    return int(shape)


def _slide_locator_payload(
    slide: int | "SlideSnapshot" | SlideRef | Mapping[str, Any],
    *,
    deck: "Deck | None" = None,
) -> Any:
    if isinstance(slide, SlideRef):
        _check_ref_owner(slide, deck)
        slide._check_alive()
        return {"slide_id": int(slide.slide_id)}
    if isinstance(slide, SlideSnapshot):
        return {"slide_id": int(slide.slide_id)}
    if isinstance(slide, Mapping):
        return dict(slide)
    return int(slide)


def _emu_coord(value: int | Length, param_name: str) -> int:
    if isinstance(value, bool) or not isinstance(value, (int, Length)):
        raise TypeError(f"{param_name} must be an int (EMU) or openxml.Length, got {type(value).__name__}")
    return int(value)


@dataclass(frozen=True, slots=True)
class Shape:
    """One shape on a slide, with optional nested children and on-demand inspection."""

    index: int
    shape_id: int
    name: str
    type: str
    paragraphs: tuple[str, ...]
    text: str
    children: tuple["Shape", ...] = ()
    bounds: dict[str, Any] = field(default_factory=dict)
    rotation_deg: float = 0.0
    alt_text: str = ""
    local_bounds: dict[str, Any] = field(default_factory=dict)
    flip_h: bool = False
    flip_v: bool = False
    placeholder: dict[str, Any] | None = None
    table: dict[str, Any] | None = None
    parent_group_id: int | None = None
    _deck: "Deck | None" = field(default=None, repr=False, compare=False)
    _slide_id: int | None = field(default=None, repr=False, compare=False)

    @classmethod
    def from_json(
        cls,
        index: int,
        data: Mapping[str, Any],
        *,
        deck: "Deck | None" = None,
        slide_id: int | None = None,
    ) -> "Shape":
        raw_paras = data.get("text")
        if isinstance(raw_paras, list):
            paragraphs = tuple(str(p.get("text", "") if isinstance(p, Mapping) else p) for p in raw_paras)
        else:
            paragraphs = ()
        plain = str(data.get("plain_text", "\n".join(paragraphs)))
        raw_children = data.get("children")
        children = (
            tuple(
                cls.from_json(ci, ch, deck=deck, slide_id=slide_id)
                for ci, ch in enumerate(raw_children)
                if isinstance(ch, Mapping)
            )
            if isinstance(raw_children, list)
            else ()
        )
        raw_bounds = data.get("bounds")
        bounds = dict(raw_bounds) if isinstance(raw_bounds, Mapping) else {}
        raw_local = data.get("local_bounds")
        local_bounds = dict(raw_local) if isinstance(raw_local, Mapping) else dict(bounds)
        raw_ph = data.get("placeholder")
        placeholder = dict(raw_ph) if isinstance(raw_ph, Mapping) else None
        raw_tbl = data.get("table")
        table = dict(raw_tbl) if isinstance(raw_tbl, Mapping) else None
        pgid = data.get("parent_group_id")
        return cls(
            index=index,
            shape_id=int(data.get("shape_id", 0)),
            name=str(data.get("name", "")),
            type=str(data.get("type", "")),
            paragraphs=paragraphs,
            text=plain,
            children=children,
            bounds=bounds,
            rotation_deg=float(data.get("rotation_deg", 0.0) or 0.0),
            alt_text=str(data.get("alt_text", "") or ""),
            local_bounds=local_bounds,
            flip_h=bool(data.get("flip_h", False)),
            flip_v=bool(data.get("flip_v", False)),
            placeholder=placeholder,
            table=table,
            parent_group_id=int(pgid) if pgid is not None else None,
            _deck=deck,
            _slide_id=slide_id,
        )

    def style(self) -> dict[str, Any]:
        """Inspect complete fill, line, shadow, geometry, text_body, and runs for this shape."""
        if self._deck is None or self._slide_id is None:
            raise RuntimeError("Shape is not bound to an active Deck session")
        res = self._deck.inspect_slide({"slide_id": int(self._slide_id)}, shape_ids=[int(self.shape_id)])
        shapes = res.get("shapes") or []
        if not shapes:
            raise RuntimeError(f"Shape {self.shape_id} not found on slide_id={self._slide_id}")
        return dict(shapes[0])

    def table_info(self) -> dict[str, Any]:
        """Inspect complete native table grid, merges, cell styles, borders, and runs."""
        if self._deck is None or self._slide_id is None:
            raise RuntimeError("Shape is not bound to an active Deck session")
        return self._deck.inspect_table({"slide_id": int(self._slide_id)}, self)

    def chart_info(self) -> dict[str, Any]:
        """Inspect complete chart metadata, axes, legend, data labels, and cached series."""
        if self._deck is None or self._slide_id is None:
            raise RuntimeError("Shape is not bound to an active Deck session")
        return self._deck.inspect_chart({"slide_id": int(self._slide_id)}, self)


def _iter_shape_texts(shapes: tuple[Shape, ...]) -> list[str]:
    out: list[str] = []
    for sh in shapes:
        if sh.text:
            out.append(sh.text)
        if sh.children:
            out.extend(_iter_shape_texts(sh.children))
    return out


def _find_slide_title(shapes: tuple[Shape, ...]) -> str:
    for sh in shapes:
        role = (sh.placeholder or {}).get("role", "")
        if role in ("title", "centered_title") and sh.text:
            return sh.text
        if sh.children:
            nested = _find_slide_title(sh.children)
            if nested:
                return nested
    return ""


@dataclass(frozen=True, slots=True)
class SlideSnapshot:
    """One slide snapshot in a deck with its 0-based playback index and shapes."""

    index: int
    slide_id: int
    name: str
    shapes: tuple[Shape, ...]
    hidden: bool = False
    notes: str = ""
    layout: str = ""
    has_notes: bool = False
    layout_info: dict[str, Any] = field(default_factory=dict)

    @classmethod
    def from_json(cls, data: Mapping[str, Any], *, deck: "Deck | None" = None) -> "SlideSnapshot":
        idx0 = int(data.get("index", 0))
        slide_id = int(data.get("slide_id", 0))
        shapes = tuple(
            Shape.from_json(i, sh, deck=deck, slide_id=slide_id) for i, sh in enumerate(data.get("shapes", ()))
        )
        raw_layout = data.get("layout")
        if isinstance(raw_layout, Mapping):
            layout_info = dict(raw_layout)
            layout_name = str(raw_layout.get("name", "") or "")
        else:
            layout_info = {"name": str(raw_layout or "")} if raw_layout else {}
            layout_name = str(raw_layout or "")
        raw_notes = data.get("notes")
        notes_str = str(raw_notes) if raw_notes is not None else ""
        return cls(
            index=max(0, idx0),
            slide_id=slide_id,
            name=str(data.get("name", "")),
            shapes=shapes,
            hidden=bool(data.get("hidden", False)),
            notes=notes_str,
            layout=layout_name,
            has_notes=bool(data.get("has_notes", bool(notes_str))),
            layout_info=layout_info,
        )

    @property
    def title(self) -> str:
        return _find_slide_title(self.shapes)

    @property
    def text(self) -> str:
        return "\n".join(_iter_shape_texts(self.shapes))


class Deck(SessionBase):
    """A PowerPoint deck: create, inspect slides/styles/charts, edit shapes/images, validate, save."""

    _kind_label = "deck"

    @classmethod
    def create(cls, path: os.PathLike[str] | str) -> "Deck":
        target = _path(os.fspath(path))
        resp = cabi().call_json(cabi().package_create_json, _encode(json.dumps({"doc_type": "deck"})))
        _raise_if_envelope_failed(resp, f"Deck.create({target})")
        return cls(
            str(resp["session_id"]),
            target,
            str(resp.get("document_version", "v1")),
            disk_sha256=str(resp["sha256"]) if resp.get("sha256") else None,
        )

    @classmethod
    def open(
        cls, path: os.PathLike[str] | str, *, read_only: bool = False, repair: bool = False,
    ) -> "Deck":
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
        _raise_if_envelope_failed(resp, f"Deck.open({target})")
        if resp.get("doc_type") != "deck":
            cabi().call_json(
                cabi().package_close_json,
                _encode(json.dumps({"session_id": resp["session_id"], "discard_changes": True})),
            )
            raise CabiError(OPENXML_ERROR_INVALID_ARGUMENT, f"Expected a PowerPoint package (.pptx): {target}")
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
        slides: Sequence[int | SlideSnapshot | SlideRef | Mapping[str, Any]] | None = None,
        detail: str | None = None,
        max_tokens: int | None = None,
        limit: int | None = None,
        cursor: str | None = None,
    ) -> dict[str, Any]:
        opts: dict[str, Any] = {}
        if slides is not None:
            opts["slides"] = [_slide_locator_payload(s, deck=self) for s in slides]
        if detail is not None:
            opts["detail"] = str(detail)
        if max_tokens is not None:
            opts["max_tokens"] = int(max_tokens)
        if limit is not None:
            opts["limit"] = int(limit)
        if cursor is not None:
            opts["cursor"] = str(cursor)
        payload = json.dumps(opts).encode("utf-8") if opts else b"{}"
        raw = cabi().call_json(
            cabi().deck_snapshot_json,
            _encode(self.session_id),
            payload,
        )
        if raw.get("status") == "failed" or ("errors" in raw and "slides" not in raw):
            _raise_if_envelope_failed(raw, "Deck.snapshot")
        return raw

    def snapshot_json(
        self,
        *,
        slides: Sequence[int | SlideSnapshot | SlideRef | Mapping[str, Any]] | None = None,
        detail: str | None = None,
        max_tokens: int | None = None,
        limit: int | None = None,
        cursor: str | None = None,
    ) -> str:
        return json.dumps(
            self._raw_snapshot(
                slides=slides,
                detail=detail,
                max_tokens=max_tokens,
                limit=limit,
                cursor=cursor,
            )
        )

    def snapshot(
        self,
        *,
        slides: Sequence[int | SlideSnapshot | SlideRef | Mapping[str, Any]] | None = None,
        detail: str | None = None,
        max_tokens: int | None = None,
        limit: int | None = None,
        cursor: str | None = None,
    ) -> list[SlideSnapshot]:
        """Return immutable :class:`SlideSnapshot` entries for selected or all slides."""
        raw = self._raw_snapshot(
            slides=slides,
            detail=detail,
            max_tokens=max_tokens,
            limit=limit,
            cursor=cursor,
        )
        if raw.get("revision"):
            self._revision = str(raw["revision"])
        return [SlideSnapshot.from_json(s, deck=self) for s in raw.get("slides", ())]

    def _inspect_deck_op(self, op_name: str, args: Mapping[str, Any], caller: str) -> dict[str, Any]:
        report = self.apply({"ops": [{"op": op_name, "args": dict(args)}]})
        _raise_if_envelope_failed(report._payload, caller)
        rows = report.results()
        return dict(rows[0]["result"]) if rows else {}

    @property
    def slide_size(self) -> dict[str, Any]:
        """Return slide dimensions (width_emu, height_emu, width_pt, height_pt, preset)."""
        return dict(self.inspect_theme(include_placeholders=False, include_text_styles=False).get("slide_size", {}))

    def inspect_theme(
        self,
        *,
        include_placeholders: bool = True,
        include_text_styles: bool = True,
    ) -> dict[str, Any]:
        """Inspect slide dimensions, theme palette/fonts, slide masters, and layouts."""
        return self._inspect_deck_op(
            "deck.op:inspect_theme",
            {
                "include_placeholders": bool(include_placeholders),
                "include_text_styles": bool(include_text_styles),
            },
            "Deck.inspect_theme",
        )

    def masters(self) -> list[dict[str, Any]]:
        """Return all slide masters with their clrMap, background, text styles, and layout IDs."""
        return list(self.inspect_theme().get("masters", ()))

    def layouts(self) -> list[dict[str, Any]]:
        """Return all slide layouts with real layout_id, master_index, uri, used, and placeholder bounds."""
        return list(self.inspect_theme().get("layouts", ()))

    def inspect_slide(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any],
        *,
        shape_ids: Sequence[int] | None = None,
        include_background: bool = True,
        include_shapes: bool = True,
        include_text_runs: bool = True,
        include_notes: bool = True,
        include_comments: bool = True,
        include_transition: bool = True,
        include_animations: bool = True,
    ) -> dict[str, Any]:
        """Inspect one slide on demand with effective clrMapOvr, shape styles, runs, transition, and animations."""
        args: dict[str, Any] = {
            "slide": _slide_locator_payload(slide, deck=self),
            "include_background": bool(include_background),
            "include_shapes": bool(include_shapes),
            "include_text_runs": bool(include_text_runs),
            "include_notes": bool(include_notes),
            "include_comments": bool(include_comments),
            "include_transition": bool(include_transition),
            "include_animations": bool(include_animations),
        }
        if shape_ids is not None:
            args["shape_ids"] = [int(sid) for sid in shape_ids]
        return self._inspect_deck_op("deck.op:inspect_slide", args, "Deck.inspect_slide")

    def inspect_table(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any],
        shape: int | Shape | ShapeRef | SlideTableRef | Mapping[str, Any],
    ) -> dict[str, Any]:
        """Inspect a PowerPoint table shape's widths/heights, merges, cell styles, borders, and runs."""
        return self._inspect_deck_op(
            "deck.op:inspect_table",
            {
                "slide": _slide_locator_payload(slide, deck=self),
                "shape": _shape_locator_payload(shape, deck=self),
            },
            "Deck.inspect_table",
        )

    def inspect_chart(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any],
        shape: int | Shape | ShapeRef | SlideTableRef | Mapping[str, Any],
    ) -> dict[str, Any]:
        """Inspect a PowerPoint chart shape's type, title, legend, data labels, axes, and cached series."""
        return self._inspect_deck_op(
            "deck.op:inspect_chart",
            {
                "slide": _slide_locator_payload(slide, deck=self),
                "shape": _shape_locator_payload(shape, deck=self),
            },
            "Deck.inspect_chart",
        )

    def comments(self, slide: int | SlideSnapshot | SlideRef | Mapping[str, Any] | None = None) -> list[dict[str, Any]]:
        """List comments for a single slide or across all slides in presentation order."""
        if slide is not None:
            res = self._inspect_deck_op(
                "deck.op:manage_comments",
                {"slide": _slide_locator_payload(slide, deck=self), "action": "list"},
                "Deck.comments",
            )
            return list(res.get("comments", ()))
        out: list[dict[str, Any]] = []
        for sl in self.snapshot():
            res = self._inspect_deck_op(
                "deck.op:manage_comments",
                {"slide": {"slide_id": sl.slide_id}, "action": "list"},
                "Deck.comments",
            )
            for item in res.get("comments", ()):
                row = dict(item)
                row.setdefault("slide_index", sl.index)
                row.setdefault("slide_id", sl.slide_id)
                out.append(row)
        return out

    def images(self) -> list[dict[str, Any]]:
        """List embedded presentation images with pixel dimensions, content type, and location."""
        res = self._inspect_deck_op("deck.op:extract_images", {"action": "list"}, "Deck.images")
        return list(res.get("images", ()))

    def read_text(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any] | None = None,
        *,
        query: str = "",
        match_case: bool = True,
        include_tables: bool = True,
    ) -> dict[str, Any]:
        """Extract text items or search exact character offsets across one slide or the whole deck."""
        if type(include_tables) is not bool:
            raise TypeError(f"include_tables must be a bool, got {type(include_tables).__name__}")
        args: dict[str, Any] = {"match_case": bool(match_case), "include_tables": include_tables}
        if slide is not None:
            args["slide"] = _slide_locator_payload(slide, deck=self)
        if query:
            args["query"] = str(query)
        return self._inspect_deck_op("deck.op:read_text", args, "Deck.read_text")

    def slides(self) -> list[SlideSnapshot]:
        return self.snapshot()

    def set_slide_size(self, *, width: Length, height: Length) -> None:
        """Set presentation slide dimensions from positive :class:`Length` values."""
        w = _emu_coord(width, "width")
        h = _emu_coord(height, "height")
        if w <= 0 or h <= 0:
            raise ValueError(f"Slide dimensions must be positive EMU, got ({w}, {h})")
        self._inspect_deck_op(
            "deck.op:set_slide_size",
            {"width_emu": w, "height_emu": h},
            "Deck.set_slide_size",
        )

    def slide(self, index: int) -> SlideRef:
        """Return a session-bound :class:`SlideRef` for the zero-based slide index."""
        _require_index(index, "index")
        raw = self._raw_snapshot(slides=[{"index": index}], detail="minimal")
        slides = raw.get("slides") or []
        if not slides:
            raise CabiError(OPENXML_ERROR_NOT_FOUND, f"Slide index {index} not found")
        return SlideRef(self, int(slides[0]["slide_id"]))

    def slide_by_id(self, slide_id: int) -> SlideRef:
        """Return a session-bound :class:`SlideRef` verified against the live deck."""
        sid = _require_slide_id(slide_id)
        raw = self._raw_snapshot(slides=[{"slide_id": sid}], detail="minimal")
        slides = raw.get("slides") or []
        if not slides:
            raise CabiError(OPENXML_ERROR_NOT_FOUND, f"Slide id={sid} not found")
        return SlideRef(self, sid)

    def add_slide(self, *, index: int | None = None) -> SlideRef:
        """Insert a blank slide at ``index`` (or append when omitted) and return its :class:`SlideRef`."""
        args: dict[str, Any] = {}
        if index is not None:
            args["position"] = _require_index(index, "index")
        res = self._inspect_deck_op("deck.op:add_slide", args, "Deck.add_slide")
        return SlideRef(self, int(res["created"]["slide_id"]))

    def import_slide(self, source: os.PathLike[str] | str, *, index: int) -> SlideRef:
        """Import the zero-based slide ``index`` from ``source`` and return its new :class:`SlideRef`."""
        if not isinstance(source, (str, os.PathLike)):
            raise TypeError(f"source must be a path-like or str, got {type(source).__name__}")
        src_path = _require_text(os.fspath(source), "source", required=True)
        src_index = _require_index(index, "index")
        res = self._inspect_deck_op(
            "deck.op:import_slide",
            {"source_path": src_path, "source_slide_index": src_index},
            "Deck.import_slide",
        )
        ids = res.get("imported_slide_ids") or []
        if not ids:
            raise CabiError(OPENXML_ERROR_CONFLICT, "Slide import did not return a created slide_id")
        return SlideRef(self, int(ids[0]))

    def __len__(self) -> int:
        return len(self.snapshot())

    # -- editing -----------------------------------------------------------

    def apply(self, payload: Mapping[str, Any] | str, *, raise_on_error: bool = False) -> Report:
        """Apply one L3 batch. Retry the same request with its original idempotency_key."""
        report = self._apply_batch(payload, 2)
        if raise_on_error:
            report.raise_for_status()
        return report

    def replace_text(
        self,
        old: str,
        new: str,
        *,
        match_case: bool = True,
        whole_word: bool = False,
        expected_count: int | None = None,
    ) -> int:
        """Replace literal text across the deck and return the number of replacements."""
        _require_text(old, "old", required=True)
        _require_text(new, "new")
        if type(match_case) is not bool:
            raise TypeError("match_case must be a bool")
        if type(whole_word) is not bool:
            raise TypeError("whole_word must be a bool")
        args: dict[str, Any] = {
            "old": old,
            "new": new,
            "match_case": match_case,
            "whole_word": whole_word,
        }
        if expected_count is not None:
            args["expected_count"] = _require_index(expected_count, "expected_count")
        report = self.apply({"ops": [{"op": "deck.op:replace_text", "args": args}]})
        _raise_if_envelope_failed(report._payload, "Deck.replace_text")
        report.raise_for_status()
        rows = report.results()
        if rows:
            res = rows[0].get("result", {})
            return int(res.get("replaced_count", res.get("count", 0)))
        return 0

    def __repr__(self) -> str:
        if self.closed:
            return "<openxml.Deck (closed)>"
        return f"<openxml.Deck path={self.path!r}>"
