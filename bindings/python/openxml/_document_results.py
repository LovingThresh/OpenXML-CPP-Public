"""Word snapshot values, operation reports and validation results."""

from __future__ import annotations

import copy
from collections import Counter
from dataclasses import dataclass
from typing import Any, Mapping

from ._cabi import REPORT_KIND_NAMES, CabiError, HandleClosed, agent_error_outcome_name, agent_error_status


@dataclass(frozen=True, slots=True)
class Segment:
    """One run inside a paragraph or heading."""

    id: str
    text: str
    content_hash: str
    metadata: dict[str, Any]

    @property
    def bold(self) -> bool | None:
        return self.metadata.get("run_bold")

    @property
    def italic(self) -> bool | None:
        return self.metadata.get("run_italic")

    @property
    def color(self) -> str | None:
        return self.metadata.get("run_color")

    @property
    def font(self) -> str | None:
        return self.metadata.get("run_font")

    @property
    def east_asia_font(self) -> str | None:
        return self.metadata.get("run_east_asia_font")

    @property
    def font_size(self) -> float | None:
        raw = self.metadata.get("run_size_pt")
        return float(raw) if raw is not None else None

    @property
    def strike(self) -> bool | None:
        return self.metadata.get("run_strike")

    @property
    def underline(self) -> str | None:
        return self.metadata.get("run_underline")

    @property
    def highlight(self) -> str | None:
        return self.metadata.get("run_highlight")

    @property
    def vertical_align(self) -> str | None:
        return self.metadata.get("run_vertical_align")


RunSegment = Segment


@dataclass(frozen=True, slots=True)
class Unit:
    """One addressable unit in a Word document (paragraph, heading, or table)."""

    id: str
    kind: str
    text: str
    stable_id: str
    content_hash: str
    style: str
    segments: tuple[Segment, ...]
    metadata: dict[str, Any]

    @classmethod
    def from_json(cls, data: Mapping[str, Any]) -> "Unit":
        style_val = data.get("style", "")
        if isinstance(style_val, Mapping):
            style_id = str(style_val.get("id", ""))
        else:
            style_id = str(style_val or "")

        meta = dict(data.get("metadata", {}))
        if "outline_level" in data:
            meta["outline_level"] = data["outline_level"]
        if isinstance(style_val, Mapping) and style_val.get("name"):
            meta["style_name"] = str(style_val.get("name", ""))
        if "table" in data:
            meta["table"] = data["table"]
        if "list" in data:
            meta["list"] = data["list"]

        raw_segments = data.get("segments") or data.get("runs") or ()
        segments = tuple(
            Segment(
                id=str(seg.get("id", f"s:{i}")),
                text=str(seg.get("text", "")),
                content_hash=str(seg.get("content_hash", "")),
                metadata=dict(seg.get("metadata", {})),
            )
            for i, seg in enumerate(raw_segments)
        )

        text_val = str(data.get("text", ""))
        if not text_val and "table" in data and isinstance(data["table"], Mapping):
            rows_txt = []
            for row in data["table"].get("rows", ()):
                cells_txt = []
                for cell in row.get("cells", ()):
                    cells_txt.append(" ".join(str(b.get("text", "")) for b in cell.get("blocks", ())))
                rows_txt.append(" | ".join(cells_txt))
            text_val = "\n".join(rows_txt)

        uid = str(data.get("id", ""))
        kind = str(data.get("type", data.get("kind", "paragraph")))
        return cls(
            id=uid,
            kind=kind,
            text=text_val,
            stable_id=str(data.get("stable_id", uid)),
            content_hash=str(data.get("content_hash", "")),
            style=style_id,
            segments=segments,
            metadata=meta,
        )

    def cell_blocks(self, row: int, column: int) -> list["Unit"]:
        """Return cell paragraph Unit objects for a table unit at ``(row, column)``."""
        if self.kind != "table":
            raise ValueError(f"cell_blocks() requires kind=='table', got {self.kind!r}")
        tbl = self.metadata.get("table")
        if not isinstance(tbl, Mapping):
            raise ValueError("Table unit is missing 'table' metadata")
        rows = tbl.get("rows") or ()
        if row < 0 or row >= len(rows):
            raise IndexError(f"Table row index {row} out of range (0..{max(0, len(rows) - 1)})")
        cells = rows[row].get("cells") or ()
        if column < 0 or column >= len(cells):
            raise IndexError(f"Table column index {column} out of range (0..{max(0, len(cells) - 1)})")
        return [Unit.from_json(blk) for blk in (cells[column].get("blocks") or ())]


@dataclass(frozen=True, slots=True)
class OutlineEntry:
    level: int
    text: str
    unit_id: str
    stable_id: str


_VALIDATION_CATEGORIES: dict[str, int] = {
    "schema": 0,
    "semantic": 1,
    "package": 2,
    "markup_compatibility": 3,
    "malformed": 4,
}


@dataclass(frozen=True, slots=True)
class ValidationError:
    category: int
    severity: int
    code: int
    part_uri: str
    xpath: str
    message: str
    category_name: str = ""
    error_code: str = ""

    @property
    def fingerprint(self) -> tuple[str, str, str]:
        return (self.part_uri, self.xpath, self.message)

    def __str__(self) -> str:
        where = self.xpath or self.part_uri
        return f"{where}: {self.message}" if where else self.message


@dataclass(frozen=True, slots=True)
class ValidationDiff:
    """Multiset difference between a current :class:`ValidationResult` and a baseline."""

    added: tuple[ValidationError, ...]
    removed: tuple[ValidationError, ...]
    unchanged_count: int

    @property
    def ok(self) -> bool:
        return len(self.added) == 0


class Report:
    """Per-operation outcomes from ``apply`` / ``set_cells`` / ``set_slide_text``."""

    def __init__(
        self,
        payload: dict[str, Any],
        kind: int,
        op_weights: tuple[int, ...] = (),
    ) -> None:
        self._payload = payload
        self._report_kind = kind
        self._op_weights = op_weights
        self._closed = False

    def close(self) -> None:
        self._closed = True

    def __enter__(self) -> "Report":
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    @property
    def kind(self) -> str:
        return REPORT_KIND_NAMES.get(self._report_kind, str(self._report_kind))

    @property
    def status(self) -> str:
        return str(self._payload.get("status", ""))

    @property
    def document_version(self) -> str:
        return str(self._payload.get("document_version", ""))

    @property
    def replayed(self) -> bool:
        """True for a cached receipt; document_version then describes the original execution."""
        return bool(self._payload.get("replayed", False))

    @property
    def dry_run(self) -> bool:
        """Applied rows in a preview describe simulated effects only."""
        return bool(self._payload.get("dry_run", False))

    @property
    def applied_count(self) -> int:
        if self._closed:
            raise HandleClosed("report is closed")
        rows = self._payload.get("results", ())
        if self._op_weights and len(self._op_weights) == len(rows):
            return sum(
                w for row, w in zip(rows, self._op_weights) if row.get("status") == "applied"
            )
        return sum(1 for row in rows if row.get("status") == "applied")

    @property
    def result_count(self) -> int:
        if self._closed:
            raise HandleClosed("report is closed")
        return len(self._payload.get("results", ()))

    def results(self) -> list[dict[str, Any]]:
        """Return one receipt ``dict`` per operation (a ``list[dict]``, not a ``str``).

        Each row carries ``index``, ``op_id``, ``outcome_name``, ``resulting_stable_id``,
        ``error_code``, ``error_message`` and the operation-specific ``result`` mapping.
        Compare :meth:`SessionBase.read_part_xml`, which returns raw XML as a ``str``.
        """
        if self._closed:
            raise HandleClosed("report is closed")
        rows: list[dict[str, Any]] = []
        raw_results = self._payload.get("results") or ()
        if not raw_results and self._payload.get("errors"):
            for idx, err in enumerate(self._payload.get("errors") or ()):
                err_code = str(err.get("code", ""))
                outcome_str = agent_error_outcome_name(err_code, self._report_kind)
                outcome_code = 7 if outcome_str == "stale" else (3 if outcome_str == "unit_not_found" else 1)
                rows.append(
                    {
                        "index": int(err.get("op_index", idx)),
                        "op_id": str(err.get("op_id", "")),
                        "outcome": outcome_code,
                        "outcome_name": outcome_str,
                        "resulting_stable_id": "",
                        "error_code": err_code,
                        "error_message": str(err.get("message", "")),
                        "result": {},
                    }
                )
            return rows
        for idx, row in enumerate(raw_results):
            st = str(row.get("status", ""))
            err = row.get("error") if isinstance(row.get("error"), Mapping) else {}
            err_code = str(err.get("code", ""))
            res_obj = row.get("result") if isinstance(row.get("result"), Mapping) else {}
            created_ids = res_obj.get("created_ids") or []
            stable = str(created_ids[0]) if created_ids else ""
            if st == "applied":
                outcome_code = 0
                outcome_str = "applied"
            elif st in ("rolled_back", "skipped"):
                outcome_code = 1
                outcome_str = st
            else:
                outcome_str = agent_error_outcome_name(err_code, self._report_kind)
                outcome_code = 7 if outcome_str == "stale" else (3 if outcome_str == "unit_not_found" else 1)
            entry = {
                "index": int(row.get("index", idx)),
                "op_id": str(row.get("op_id", "")),
                "outcome": outcome_code,
                "outcome_name": outcome_str,
                "resulting_stable_id": stable,
                "error_code": err_code,
                "error_message": str(err.get("message", "")),
                "result": dict(res_obj),
            }
            if isinstance(row.get("ignored_args"), list):
                entry["ignored_args"] = [str(k) for k in row.get("ignored_args", [])]
            if isinstance(row.get("warnings"), list):
                entry["warnings"] = [str(w) for w in row.get("warnings", [])]
            rows.append(entry)
        return rows

    @property
    def ok(self) -> bool:
        return self._payload.get("status") == "ok" and all(r["outcome"] == 0 for r in self.results())

    @property
    def errors(self) -> list[dict[str, Any]]:
        """Return structured error entries for failed operations or batch errors."""
        if self._closed:
            raise HandleClosed("report is closed")
        if self.ok:
            return []
        raw_errors = self._payload.get("errors")
        if isinstance(raw_errors, list) and raw_errors:
            return [copy.deepcopy(dict(e)) for e in raw_errors if isinstance(e, Mapping)]
        return [
            {
                "code": row["error_code"],
                "message": row["error_message"],
                "op_index": row["index"],
                "op_id": row["op_id"],
            }
            for row in self.results()
            if row["outcome"] != 0 and row["outcome_name"] not in ("rolled_back", "skipped")
        ]

    def to_dict(self) -> dict[str, Any]:
        """Return a deep copy of the underlying raw JSON response payload."""
        if self._closed:
            raise HandleClosed("report is closed")
        return copy.deepcopy(self._payload)

    @property
    def raw(self) -> dict[str, Any]:
        """Return a deep copy of the raw response payload dict."""
        if self._closed:
            raise HandleClosed("report is closed")
        return copy.deepcopy(self._payload)

    def raise_for_status(self) -> "Report":
        """Raise :class:`CabiError` with the first error detail if this report failed."""
        if self._closed:
            raise HandleClosed("report is closed")
        if not self.ok:
            errs = self.errors
            first = errs[0] if errs else {}
            code = str(first.get("code", ""))
            msg = str(first.get("message", "")) or f"Operation failed with status {self.status!r}"
            raise CabiError(agent_error_status(code), msg)
        return self

    def __repr__(self) -> str:
        base = f"<openxml.Report kind={self.kind} applied={self.applied_count}/{self.result_count}"
        if self._closed:
            return base + " closed>"
        st = self.status
        if st and st != "ok":
            base += f" status={st}"
            errs = self.errors
            if errs:
                first = errs[0]
                code = str(first.get("code", ""))
                msg = str(first.get("message", ""))
                if code or msg:
                    detail = f"{code}: {msg}" if (code and msg) else (code or msg)
                    base += f" error={detail!r}"
        return base + ">"


class ValidationResult:
    """Result of :meth:`Document.validate`."""

    def __init__(self, payload: dict[str, Any]) -> None:
        self._payload = payload
        self._closed = False

    def close(self) -> None:
        self._closed = True

    def __enter__(self) -> "ValidationResult":
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    @property
    def is_valid(self) -> bool:
        return bool(self._payload.get("valid", False))

    @property
    def validate_mode(self) -> str:
        return str(self._payload.get("validate_mode", "strict"))

    @property
    def new_error_count(self) -> int:
        if "new_error_count" in self._payload:
            return int(self._payload["new_error_count"])
        return int(self._payload.get("error_count", sum(1 for e in self.errors if e.severity == 2)))

    @property
    def preexisting_error_count(self) -> int:
        return int(self._payload.get("preexisting_error_count", 0))

    @property
    def inherited_error_count(self) -> int:
        return int(self._payload.get("inherited_error_count", 0))

    @property
    def resolved_error_count(self) -> int:
        return int(self._payload.get("resolved_error_count", 0))

    @property
    def preexisting_errors(self) -> list[ValidationError]:
        out: list[ValidationError] = []
        for idx, item in enumerate(self._payload.get("preexisting_errors", ())):
            sev_str = str(item.get("severity", "error")).lower()
            sev = 2 if sev_str == "error" else (1 if sev_str == "warning" else 0)
            cat_name = str(item.get("category", "")).lower() or "schema"
            cat_int = _VALIDATION_CATEGORIES.get(cat_name, 0)
            raw_num = item.get("numeric_code")
            num_code = int(raw_num) if isinstance(raw_num, int) else idx
            out.append(
                ValidationError(
                    category=cat_int,
                    severity=sev,
                    code=num_code,
                    part_uri=str(item.get("part_uri", "")),
                    xpath=str(item.get("path", item.get("xpath", ""))),
                    message=str(item.get("message", "")),
                    category_name=cat_name,
                    error_code=str(item.get("code", "")),
                )
            )
        return out

    def __len__(self) -> int:
        return len(self._payload.get("errors", ()))

    @property
    def errors(self) -> list[ValidationError]:
        out: list[ValidationError] = []
        for idx, item in enumerate(self._payload.get("errors", ())):
            sev_str = str(item.get("severity", "error")).lower()
            sev = 2 if sev_str == "error" else (1 if sev_str == "warning" else 0)
            cat_name = str(item.get("category", "")).lower() or "schema"
            cat_int = _VALIDATION_CATEGORIES.get(cat_name, 0)
            raw_num = item.get("numeric_code")
            num_code = int(raw_num) if isinstance(raw_num, int) else idx
            out.append(
                ValidationError(
                    category=cat_int,
                    severity=sev,
                    code=num_code,
                    part_uri=str(item.get("part_uri", "")),
                    xpath=str(item.get("path", item.get("xpath", ""))),
                    message=str(item.get("message", "")),
                    category_name=cat_name,
                    error_code=str(item.get("code", "")),
                )
            )
        return out

    def summary(self) -> dict[str, Any]:
        """Aggregate totals by category, part URI, and recurring message."""
        errs = self.errors
        server = self._payload.get("summary")
        if isinstance(server, Mapping):
            total_errors = int(server.get("total_errors", self._payload.get("error_count", len(errs))))
            total_warnings = int(server.get("total_warnings", self._payload.get("warning_count", 0)))
            truncated = bool(server.get("truncated", self._payload.get("truncated", False)))
            by_category = {str(k): int(v) for k, v in dict(server.get("by_category", {})).items()}
            by_part = {str(k): int(v) for k, v in dict(server.get("by_part", {})).items()}
        else:
            total_errors = sum(1 for e in errs if e.severity == 2)
            total_warnings = sum(1 for e in errs if e.severity == 1)
            truncated = bool(self._payload.get("truncated", False))
            by_category = dict(Counter(e.category_name or "schema" for e in errs))
            by_part = dict(Counter(e.part_uri for e in errs))

        msg_counts = Counter((e.part_uri, e.category_name or "schema", e.message) for e in errs)
        top_messages = [
            {
                "part_uri": part_uri,
                "category": cat,
                "message": msg,
                "count": cnt,
            }
            for (part_uri, cat, msg), cnt in msg_counts.most_common()
        ]
        return {
            "valid": self.is_valid,
            "total_errors": total_errors,
            "total_warnings": total_warnings,
            "truncated": truncated,
            "by_category": by_category,
            "by_part": by_part,
            "top_messages": top_messages,
        }

    def filter(
        self,
        *,
        part_uri: str | None = None,
        category: str | int | None = None,
        severity: str | int | None = None,
    ) -> list[ValidationError]:
        """Return validation issues matching optional part, category, and severity filters."""
        target_cat_name: str | None = None
        target_cat_int: int | None = None
        if isinstance(category, str):
            target_cat_name = category.lower()
        elif isinstance(category, int):
            target_cat_int = category

        target_sev: int | None = None
        if isinstance(severity, str):
            s = severity.lower()
            target_sev = 2 if s == "error" else (1 if s == "warning" else 0)
        elif isinstance(severity, int):
            target_sev = severity

        out: list[ValidationError] = []
        for e in self.errors:
            if part_uri is not None and e.part_uri != part_uri:
                continue
            if target_cat_name is not None and (e.category_name or "schema") != target_cat_name:
                continue
            if target_cat_int is not None and e.category != target_cat_int:
                continue
            if target_sev is not None and e.severity != target_sev:
                continue
            out.append(e)
        return out

    def diff(self, baseline: "ValidationResult") -> ValidationDiff:
        """Compare this validation result against ``baseline`` using ``ValidationError.fingerprint``."""
        cur_errs = self.errors
        base_errs = baseline.errors
        cur_counts = Counter(e.fingerprint for e in cur_errs)
        base_counts = Counter(e.fingerprint for e in base_errs)

        rem_add = cur_counts - base_counts
        rem_del = base_counts - cur_counts
        unchanged = sum((cur_counts & base_counts).values())

        added: list[ValidationError] = []
        for e in cur_errs:
            if rem_add[e.fingerprint] > 0:
                added.append(e)
                rem_add[e.fingerprint] -= 1

        removed: list[ValidationError] = []
        for e in base_errs:
            if rem_del[e.fingerprint] > 0:
                removed.append(e)
                rem_del[e.fingerprint] -= 1

        return ValidationDiff(
            added=tuple(added),
            removed=tuple(removed),
            unchanged_count=unchanged,
        )

    @property
    def ok(self) -> bool:
        return self.is_valid

    def __repr__(self) -> str:
        return f"<openxml.ValidationResult valid={self.is_valid} errors={len(self)}>"


@dataclass(frozen=True, slots=True)
class CommitResult:
    """Outcome of staging, validating, and atomically committing a package."""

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

    def raise_for_status(self) -> "CommitResult":
        """Raise :class:`CabiError` if the commit did not succeed; otherwise return ``self``."""
        if self.ok:
            return self
        parts: list[str] = []
        if self.stage:
            parts.append(f"stage={self.stage}")
        if self.error_message:
            parts.append(self.error_message)
        if self.validation is not None and self.validation.errors:
            first_v = self.validation.errors[0]
            loc = first_v.part_uri or first_v.xpath
            detail_v = f"{loc}: {first_v.message}" if loc else first_v.message
            parts.append(detail_v)
        elif self.business_errors:
            parts.append(self.business_errors[0])
        msg = "commit failed" + (f" ({'; '.join(parts)})" if parts else "")
        raise CabiError(agent_error_status(self.error_code or "E_INTERNAL"), msg)
