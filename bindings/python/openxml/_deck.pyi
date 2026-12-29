import os
from collections.abc import Mapping, Sequence
from typing import Any

from ._deck_refs import ShapeRef, SlideRef, SlideTableRef
from ._document import Report, SessionBase
from .units import Bounds, Length

class Shape:
    index: int
    shape_id: int
    name: str
    type: str
    paragraphs: tuple[str, ...]
    text: str
    children: tuple[Shape, ...]
    bounds: dict[str, Any]
    rotation_deg: float
    alt_text: str
    local_bounds: dict[str, Any]
    flip_h: bool
    flip_v: bool
    placeholder: dict[str, Any] | None
    table: dict[str, Any] | None
    parent_group_id: int | None
    @classmethod
    def from_json(
        cls,
        index: int,
        data: Mapping[str, Any],
        *,
        deck: Deck | None = None,
        slide_id: int | None = None,
    ) -> Shape: ...
    def style(self) -> dict[str, Any]: ...
    def table_info(self) -> dict[str, Any]: ...
    def chart_info(self) -> dict[str, Any]: ...

class SlideSnapshot:
    index: int
    slide_id: int
    name: str
    shapes: tuple[Shape, ...]
    hidden: bool
    notes: str
    layout: str
    has_notes: bool
    layout_info: dict[str, Any]
    @classmethod
    def from_json(cls, data: Mapping[str, Any], *, deck: Deck | None = None) -> SlideSnapshot: ...
    @property
    def title(self) -> str: ...
    @property
    def text(self) -> str: ...

class Deck(SessionBase):
    def __enter__(self) -> Deck: ...
    @classmethod
    def create(cls, path: os.PathLike[str] | str) -> Deck: ...
    @classmethod
    def open(cls, path: os.PathLike[str] | str, *, read_only: bool = False, repair: bool = False) -> Deck: ...
    def snapshot_json(
        self,
        *,
        slides: Sequence[int | SlideSnapshot | SlideRef | Mapping[str, Any]] | None = None,
        detail: str | None = None,
        max_tokens: int | None = None,
        limit: int | None = None,
        cursor: str | None = None,
    ) -> str: ...
    def snapshot(
        self,
        *,
        slides: Sequence[int | SlideSnapshot | SlideRef | Mapping[str, Any]] | None = None,
        detail: str | None = None,
        max_tokens: int | None = None,
        limit: int | None = None,
        cursor: str | None = None,
    ) -> list[SlideSnapshot]: ...
    @property
    def slide_size(self) -> dict[str, Any]: ...
    def inspect_theme(
        self,
        *,
        include_placeholders: bool = True,
        include_text_styles: bool = True,
    ) -> dict[str, Any]: ...
    def masters(self) -> list[dict[str, Any]]: ...
    def layouts(self) -> list[dict[str, Any]]: ...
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
    ) -> dict[str, Any]: ...
    def inspect_table(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any],
        shape: int | Shape | ShapeRef | SlideTableRef | Mapping[str, Any],
    ) -> dict[str, Any]: ...
    def inspect_chart(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any],
        shape: int | Shape | ShapeRef | SlideTableRef | Mapping[str, Any],
    ) -> dict[str, Any]: ...
    def comments(self, slide: int | SlideSnapshot | SlideRef | Mapping[str, Any] | None = None) -> list[dict[str, Any]]: ...
    def images(self) -> list[dict[str, Any]]: ...
    def read_text(
        self,
        slide: int | SlideSnapshot | SlideRef | Mapping[str, Any] | None = None,
        *,
        query: str = "",
        match_case: bool = True,
        include_tables: bool = True,
    ) -> dict[str, Any]: ...
    def slides(self) -> list[SlideSnapshot]: ...
    def set_slide_size(self, *, width: Length, height: Length) -> None: ...
    def slide(self, index: int) -> SlideRef: ...
    def slide_by_id(self, slide_id: int) -> SlideRef: ...
    def add_slide(self, *, index: int | None = None) -> SlideRef: ...
    def import_slide(self, source: os.PathLike[str] | str, *, index: int) -> SlideRef: ...
    def apply(self, payload: Mapping[str, Any] | str, *, raise_on_error: bool = False) -> Report: ...
    def replace_text(
        self,
        old: str,
        new: str,
        *,
        match_case: bool = True,
        whole_word: bool = False,
        expected_count: int | None = None,
    ) -> int: ...
