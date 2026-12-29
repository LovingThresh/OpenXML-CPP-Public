"""Declarative content/code separation compiler and bundle exporter.

Provides:
- :func:`export_bundle`: extracts an existing ``.xlsx``, ``.docx``, or ``.pptx``
  document into a deterministic bundle of plain CSV/JSON/Markdown data files and
  a semantic ``style_profile.json`` plus ``bundle.json`` manifest.
- :func:`compose`: compiles a separated bundle directory or ``bundle.json`` spec
  (with optional native Office template) into a schema-validated ``.xlsx``,
  ``.docx``, or ``.pptx`` output without mutating any source template.
- ``python -m openxml.compose`` CLI entry point (``build`` and ``export``).
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import re
import sys
from pathlib import Path, PureWindowsPath
from typing import Any, Mapping, Sequence

import openxml
from ._deck import Deck
from ._document import Document, _raise_if_envelope_failed
from ._sheet import Workbook

FORBIDDEN_DSL_KEYS = frozenset(
    {"script", "eval", "exec", "code", "expression", "if", "for", "while", "loop"}
)

_EXCEL_PAPER_CODE_TO_NAME = {
    1: "letter",
    5: "legal",
    8: "a3",
    9: "a4",
    11: "a5",
}


def _col_index_to_letter(col_1based: int) -> str:
    n = col_1based
    chars: list[str] = []
    while n > 0:
        n, rem = divmod(n - 1, 26)
        chars.append(chr(ord("A") + rem))
    return "".join(reversed(chars))


def _col_letter_to_index(col_ref: str) -> int:
    total = 0
    for ch in col_ref.strip().upper():
        if "A" <= ch <= "Z":
            total = total * 26 + (ord(ch) - ord("A") + 1)
    return total


def _slugify(name: str, fallback: str) -> str:
    cleaned = re.sub(r"[^0-9A-Za-z_]+", "_", name.strip()).strip("_").lower()
    return cleaned or fallback


def _write_json_deterministic(path: Path, payload: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps(payload, indent=2, ensure_ascii=False, sort_keys=True) + "\n"
    path.write_bytes(text.encode("utf-8"))


def _write_csv_deterministic(path: Path, rows: Sequence[Sequence[Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        for row in rows:
            writer.writerow(["" if cell is None else cell for cell in row])


def _parse_typed_csv_scalar(raw: str) -> Any:
    if raw == "":
        return None
    low = raw.lower()
    if low == "true":
        return True
    if low == "false":
        return False
    if re.fullmatch(r"[+-]?(?:0|[1-9][0-9]*)", raw):
        return int(raw)
    if re.fullmatch(r"[+-]?(?:(?:0|[1-9][0-9]*)\.[0-9]+|[0-9]+\.(?:[0-9]+)?(?:[eE][+-]?[0-9]+)|(?:0|[1-9][0-9]*)[eE][+-]?[0-9]+)", raw):
        val = float(raw)
        if not (val != val or val in (float("inf"), float("-inf"))):
            return val
    return raw


def _read_csv_matrix(path: Path, *, typed: bool) -> list[list[Any]]:
    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        reader = csv.reader(handle)
        out: list[list[Any]] = []
        for row in reader:
            if typed:
                out.append([_parse_typed_csv_scalar(cell) for cell in row])
            else:
                out.append([str(cell) for cell in row])
        return out


def _read_csv_dict_rows(path: Path, *, typed: bool) -> list[dict[str, Any]]:
    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        reader = csv.DictReader(handle)
        out: list[dict[str, Any]] = []
        for row in reader:
            item: dict[str, Any] = {}
            for k, v in row.items():
                if k is None:
                    continue
                raw = "" if v is None else str(v)
                if typed:
                    parsed = _parse_typed_csv_scalar(raw)
                    item[k] = "" if parsed is None else parsed
                else:
                    item[k] = raw
            out.append(item)
        return out


def _validate_no_dsl_keys(obj: Any, source_name: str, path: str = "$") -> None:
    if isinstance(obj, Mapping):
        for k, v in obj.items():
            key_str = str(k)
            key_low = key_str.strip().lower()
            child_path = f"{path}.{key_str}"
            if key_low in FORBIDDEN_DSL_KEYS:
                # Word style_map legitimately maps the "code" Markdown role to a style ID string.
                is_markdown_code_role = (
                    path == "$.style_map" and key_low == "code" and isinstance(v, str)
                )
                if not is_markdown_code_role:
                    raise ValueError(
                        f"Forbidden scripting/DSL key {key_str!r} in {source_name} at {child_path}; "
                        "keep dynamic logic in Python instead of declarative JSON"
                    )
            _validate_no_dsl_keys(v, source_name, child_path)
    elif isinstance(obj, (list, tuple)):
        for idx, item in enumerate(obj):
            _validate_no_dsl_keys(item, source_name, f"{path}[{idx}]")


def _resolve_sandboxed_path(
    raw_path: Any,
    data_dir: Path,
    *,
    field_name: str,
    must_exist: bool = True,
    expect_file: bool = True,
) -> Path:
    if not isinstance(raw_path, str) or not raw_path.strip() or "\x00" in raw_path:
        raise ValueError(f"Invalid relative path for {field_name}: {raw_path!r}")
    if (
        raw_path.startswith(("/", "\\"))
        or Path(raw_path).is_absolute()
        or PureWindowsPath(raw_path).drive != ""
        or ":" in raw_path.split("/")[0].split("\\")[0]
    ):
        raise ValueError(f"Path traversal outside data_dir rejected for {field_name}: {raw_path!r}")

    root = data_dir.resolve(strict=True)
    candidate = (root / raw_path).resolve(strict=False)
    if not candidate.is_relative_to(root):
        raise ValueError(f"Path traversal outside data_dir rejected for {field_name}: {raw_path!r}")
    if expect_file and candidate == root:
        raise ValueError(f"Expected file path inside data_dir for {field_name}: {raw_path!r}")
    if must_exist and not candidate.exists():
        raise FileNotFoundError(f"Referenced file for {field_name} not found: {candidate}")
    if must_exist and expect_file and not candidate.is_file():
        raise ValueError(f"Referenced path for {field_name} is not a file: {candidate}")
    return candidate


def _load_json_checked(path: Path, source_name: str) -> Any:
    raw_text = path.read_text(encoding="utf-8-sig")
    data = json.loads(raw_text)
    _validate_no_dsl_keys(data, source_name)
    return data


def _apply_checked(session: Any, ops: Sequence[Mapping[str, Any]], context: str) -> list[dict[str, Any]]:
    if not ops:
        return []
    report = session.apply({"ops": list(ops)})
    _raise_if_envelope_failed(report._payload, context)
    return report.results()


def _commit_output(session: Any, out_path: Path, *, validate: bool, label: str) -> dict[str, Any]:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    cr = session.commit(path=out_path, validate=validate, force=True, overwrite=True)
    if not cr.ok:
        detail = "; ".join(
            str(err.message) for err in (cr.validation.errors if cr.validation else ())
        )
        msg = cr.error_message or detail or f"{label} compose validation/commit failed at stage {cr.stage}"
        raise RuntimeError(msg)
    val_errors = len(cr.validation.errors) if cr.validation else 0
    return {
        "ok": True,
        "output": str(out_path),
        "validated": bool(validate),
        "validation_errors": val_errors,
    }


def _color_hex(value: Any) -> str | None:
    if isinstance(value, str) and value.strip():
        return value.strip()
    if isinstance(value, Mapping):
        rgb = value.get("rgb")
        if isinstance(rgb, str) and rgb.strip():
            return rgb.strip()
    return None


def _normalize_sheet_style_for_write(raw: Mapping[str, Any]) -> dict[str, Any]:
    out: dict[str, Any] = {}
    font = raw.get("font")
    if isinstance(font, Mapping):
        fout: dict[str, Any] = {}
        if font.get("name"):
            fout["name"] = str(font["name"])
        sz = font.get("size_pt", font.get("size"))
        if isinstance(sz, (int, float)) and sz > 0:
            fout["size_pt"] = float(sz)
        for bk in ("bold", "italic", "strike"):
            if bk in font and isinstance(font[bk], bool):
                fout[bk] = font[bk]
        ul = font.get("underline")
        if isinstance(ul, (bool, str)) and str(ul).lower() not in ("", "none"):
            fout["underline"] = ul
        fcol = _color_hex(font.get("color"))
        if fcol:
            fout["color"] = fcol
        if fout:
            out["font"] = fout

    fill = raw.get("fill")
    if isinstance(fill, str) and fill.strip():
        out["fill"] = fill.strip()
    elif isinstance(fill, Mapping):
        ftype = str(fill.get("type", "")).lower()
        pat = str(fill.get("pattern", "")).lower()
        if ftype in ("gradient", "linear", "path") and fill.get("stops"):
            out["fill"] = dict(fill)
        elif ftype == "solid" or pat == "solid":
            col = _color_hex(fill.get("color") or fill.get("fg_color"))
            if col:
                out["fill"] = col
        elif pat and pat != "none":
            pobj: dict[str, Any] = {"type": "pattern", "pattern": pat}
            fg = _color_hex(fill.get("color") or fill.get("fg_color"))
            bg = _color_hex(fill.get("bg_color"))
            if fg:
                pobj["color"] = fg
            if bg:
                pobj["bg_color"] = bg
            out["fill"] = pobj

    border = raw.get("border") or raw.get("borders")
    if isinstance(border, (str, bool)):
        out["border"] = border
    elif isinstance(border, Mapping):
        bout: dict[str, Any] = {}
        for side in ("all", "outline", "top", "bottom", "left", "right", "diagonal"):
            sv = border.get(side)
            if isinstance(sv, str) and sv.lower() != "none":
                bout[side] = sv
            elif isinstance(sv, Mapping):
                st_name = str(sv.get("style") or sv.get("line") or "thin").lower()
                if st_name != "none":
                    sobj: dict[str, Any] = {"style": st_name}
                    scol = _color_hex(sv.get("color"))
                    if scol:
                        sobj["color"] = scol
                    bout[side] = sobj
        if bout:
            out["border"] = bout

    nf = raw.get("number_format") or raw.get("num_fmt_code")
    if isinstance(nf, str) and nf and nf != "General":
        out["number_format"] = nf

    align = raw.get("alignment")
    if isinstance(align, Mapping):
        aout: dict[str, Any] = {}
        if align.get("horizontal"):
            aout["horizontal"] = str(align["horizontal"])
        if align.get("vertical"):
            aout["vertical"] = str(align["vertical"])
        if isinstance(align.get("wrap_text"), bool) and align["wrap_text"]:
            aout["wrap_text"] = True
        if isinstance(align.get("indent"), int) and align["indent"] > 0:
            aout["indent"] = int(align["indent"])
        if isinstance(align.get("text_rotation"), int) and align["text_rotation"] != 0:
            aout["text_rotation"] = int(align["text_rotation"])
        if isinstance(align.get("shrink_to_fit"), bool) and align["shrink_to_fit"]:
            aout["shrink_to_fit"] = True
        if aout:
            out["alignment"] = aout
    return out


def _export_excel_bundle(src_path: Path, out_dir: Path) -> dict[str, Any]:
    data_files: list[str] = []
    sheets_manifest: list[dict[str, Any]] = []
    sheet_profiles: dict[str, Any] = {}
    named_styles: dict[str, Any] = {}
    seen_style_keys: dict[str, str] = {}

    with Workbook.open(src_path) as wb:
        snaps = wb.snapshot()
        theme = wb.inspect_theme()
        style_counter = 1

        for s_idx, snap in enumerate(snaps):
            slug = _slugify(snap.name, f"sheet_{s_idx + 1}")
            csv_rel = f"data/sheet_{s_idx + 1:02d}_{slug}.csv"
            max_r = max((c.row + 1 for row in snap.rows for c in row), default=0)
            max_c = max((c.column + 1 for row in snap.rows for c in row), default=0)

            grid: list[list[Any]] = [["" for _ in range(max_c)] for _ in range(max_r)]
            formulas: dict[str, str] = {}
            for row in snap.rows:
                for cell in row:
                    r0 = cell.row
                    c0 = cell.column
                    if cell.formula:
                        formulas[cell.ref] = (
                            cell.formula if cell.formula.startswith("=") else f"={cell.formula}"
                        )
                    else:
                        grid[r0][c0] = cell.value if cell.value is not None else cell.display_text

            if max_r == 0 or max_c == 0:
                grid = []
            _write_csv_deterministic(out_dir / csv_rel, grid)
            data_files.append(csv_rel)

            entry: dict[str, Any] = {"name": snap.name, "csv": csv_rel}
            if formulas:
                fml_rel = f"data/sheet_{s_idx + 1:02d}_{slug}_formulas.json"
                _write_json_deterministic(out_dir / fml_rel, formulas)
                data_files.append(fml_rel)
                entry["formulas_json"] = fml_rel
            sheets_manifest.append(entry)

            layout = wb.inspect_layout(sheet=s_idx, include_print=True)
            objs = wb.inspect_objects(sheet=s_idx)
            sprof: dict[str, Any] = {}

            col_widths: list[dict[str, Any]] = []
            for col in layout.get("cols") or ():
                if col.get("width") and col.get("custom_width"):
                    item: dict[str, Any] = {
                        "column": int(col["min"]),
                        "width": float(col["width"]),
                    }
                    if int(col.get("max", col["min"])) > int(col["min"]):
                        item["end_column"] = int(col["max"])
                    col_widths.append(item)
            if col_widths:
                sprof["column_widths"] = col_widths

            row_heights: list[dict[str, Any]] = []
            for rinfo in layout.get("rows") or ():
                if rinfo.get("height") and rinfo.get("custom_height"):
                    row_heights.append({"row": int(rinfo["row"]), "height": float(rinfo["height"])})
            if row_heights:
                sprof["row_heights"] = row_heights

            for view in layout.get("sheet_views") or ():
                pane = view.get("pane")
                if isinstance(pane, Mapping) and str(pane.get("state", "")).lower().startswith("frozen"):
                    fr = int(pane.get("y_split", 0) or 0)
                    fc = int(pane.get("x_split", 0) or 0)
                    if fr > 0 or fc > 0:
                        sprof["freeze_panes"] = {"rows": fr, "columns": fc}
                    break

            af = objs.get("autofilter")
            if isinstance(af, Mapping) and af.get("ref"):
                sprof["autofilter"] = str(af["ref"])
            if snap.merges:
                sprof["merges"] = list(snap.merges)

            ps_raw = layout.get("print_setup")
            if isinstance(ps_raw, Mapping):
                p_out: dict[str, Any] = {}
                pg = ps_raw.get("page_setup") or {}
                if pg.get("orientation") in ("portrait", "landscape"):
                    p_out["orientation"] = pg["orientation"]
                psize = pg.get("paper_size")
                if isinstance(psize, int) and psize in _EXCEL_PAPER_CODE_TO_NAME:
                    p_out["paper_size"] = _EXCEL_PAPER_CODE_TO_NAME[psize]
                for pk in ("scale", "fit_to_width", "fit_to_height"):
                    if pg.get(pk) is not None:
                        p_out[pk] = int(pg[pk])
                pa = ps_raw.get("print_area")
                if isinstance(pa, str) and pa.strip():
                    prefix = f"{snap.name}!"
                    parts = [
                        (p[len(prefix):] if p.startswith(prefix) else p).strip()
                        for p in pa.split(",")
                        if p.strip()
                    ]
                    if parts:
                        p_out["print_area"] = parts
                if p_out:
                    sprof["print"] = p_out

            if max_r > 0 and max_c > 0:
                used_a1 = f"A1:{_col_index_to_letter(max_c)}{max_r}"
                st_res = wb.inspect_styles(used_a1, sheet=s_idx, resolve="effective", sparse=False)
                raw_styles = st_res.get("styles") or {}
                grid_ids = st_res.get("style_ids") or []
                norm_by_sid: dict[str, dict[str, Any]] = {}
                for sid_str, s_raw in raw_styles.items():
                    norm = _normalize_sheet_style_for_write(s_raw)
                    if norm:
                        norm_by_sid[str(sid_str)] = norm

                cell_styles: dict[str, str] = {}
                for r_i, row_ids in enumerate(grid_ids):
                    c_i = 0
                    while c_i < len(row_ids):
                        sid_str = str(row_ids[c_i])
                        norm = norm_by_sid.get(sid_str)
                        if not norm:
                            c_i += 1
                            continue
                        end_c = c_i
                        while end_c + 1 < len(row_ids) and str(row_ids[end_c + 1]) == sid_str:
                            end_c += 1
                        sig = json.dumps(norm, sort_keys=True)
                        tok = seen_style_keys.get(sig)
                        if tok is None:
                            tok = f"token_{style_counter}"
                            style_counter += 1
                            seen_style_keys[sig] = tok
                            named_styles[tok] = norm
                        c1 = _col_index_to_letter(c_i + 1)
                        c2 = _col_index_to_letter(end_c + 1)
                        rng = f"{c1}{r_i + 1}" if c_i == end_c else f"{c1}{r_i + 1}:{c2}{r_i + 1}"
                        cell_styles[rng] = tok
                        c_i = end_c + 1
                if cell_styles:
                    sprof["cell_styles"] = cell_styles

            if sprof:
                sheet_profiles[snap.name] = sprof

    style_profile: dict[str, Any] = {"schema_version": "1.0"}
    if theme:
        style_profile["theme"] = theme
    if named_styles:
        style_profile["styles"] = named_styles
    if sheet_profiles:
        style_profile["sheets"] = sheet_profiles

    bundle = {
        "schema_version": "1.0",
        "format": "xlsx",
        "style_profile": "style_profile.json",
        "sheets": sheets_manifest,
    }
    _write_json_deterministic(out_dir / "style_profile.json", style_profile)
    _write_json_deterministic(out_dir / "bundle.json", bundle)
    return {
        "format": "xlsx",
        "bundle_path": str(out_dir / "bundle.json"),
        "style_profile_path": str(out_dir / "style_profile.json"),
        "data_files": data_files,
    }


def _export_word_bundle(src_path: Path, out_dir: Path) -> dict[str, Any]:
    data_files: list[str] = []
    md_blocks: list[str] = []
    append_tables: list[dict[str, Any]] = []
    exported_styles: list[dict[str, Any]] = []
    style_map: dict[str, str] = {}
    section_prof: dict[str, Any] = {}

    with Document.open(src_path) as doc:
        layout = doc.inspect_layout(include_headers_footers=True, include_theme=True)
        catalog = doc.inspect_styles(resolve="direct")
        units = doc.snapshot()
        tables = doc.tables()

        for st in catalog.get("styles") or ():
            if st.get("is_custom") and st.get("type") in ("paragraph", "character"):
                sd: dict[str, Any] = {
                    "kind": st["type"],
                    "style_id": st["style_id"],
                }
                if st.get("name"):
                    sd["name"] = st["name"]
                if st.get("based_on"):
                    sd["based_on"] = st["based_on"]
                rf = st.get("run_format") or {}
                fonts = rf.get("fonts") or {}
                if fonts.get("ascii") or fonts.get("effective"):
                    sd["font"] = fonts.get("ascii") or fonts.get("effective")
                if fonts.get("east_asia"):
                    sd["east_asia_font"] = fonts["east_asia"]
                if rf.get("size_pt") is not None:
                    sd["size_pt"] = rf["size_pt"]
                if rf.get("bold") is not None:
                    sd["bold"] = rf["bold"]
                if rf.get("italic") is not None:
                    sd["italic"] = rf["italic"]
                fcol = _color_hex(rf.get("color"))
                if fcol:
                    sd["color"] = fcol
                exported_styles.append(sd)

        secs = layout.get("sections") or []
        if secs:
            sec0 = secs[-1]
            pg = sec0.get("page_size") or {}
            if pg.get("orientation") in ("portrait", "landscape"):
                section_prof["orientation"] = pg["orientation"]
            if pg.get("width_pt") and pg.get("height_pt"):
                section_prof["width_pt"] = pg["width_pt"]
                section_prof["height_pt"] = pg["height_pt"]
            mar = sec0.get("margins") or {}
            m_out = {
                mk: mar[mk]
                for mk in ("top_pt", "bottom_pt", "left_pt", "right_pt", "header_pt", "footer_pt")
                if mar.get(mk) is not None
            }
            if m_out:
                section_prof["margins"] = m_out
            if sec0.get("different_first_page"):
                section_prof["different_first_page"] = True
            for h in sec0.get("headers") or ():
                if h.get("type") == "default" and h.get("text"):
                    section_prof["header_text"] = h["text"]
                    break
            for f in sec0.get("footers") or ():
                if f.get("type") == "default":
                    if f.get("text"):
                        section_prof["footer_text"] = f["text"]
                    if f.get("has_page_number_field"):
                        section_prof["add_page_number"] = True
                    break

        tbl_idx = 0
        custom_ids = {s["style_id"]: s for s in exported_styles}
        for u in units:
            if u.kind == "table":
                tbl_idx += 1
                csv_rel = f"data/table_{tbl_idx:02d}.csv"
                rows = tables[tbl_idx - 1] if (tbl_idx - 1) < len(tables) else []
                _write_csv_deterministic(out_dir / csv_rel, rows)
                data_files.append(csv_rel)
                append_tables.append({"csv": csv_rel})
                continue

            text = u.text
            style_id = u.style or ""
            lvl = u.metadata.get("outline_level")
            m_h = re.fullmatch(r"Heading([1-6])", style_id, flags=re.IGNORECASE)
            if isinstance(lvl, int) and 0 <= lvl <= 5:
                md_blocks.append(f"{'#' * (lvl + 1)} {text}")
                if style_id in custom_ids:
                    style_map.setdefault(f"h{lvl + 1}", style_id)
            elif m_h:
                hlvl = int(m_h.group(1))
                md_blocks.append(f"{'#' * hlvl} {text}")
            elif "quote" in style_id.lower():
                md_blocks.append(f"> {text}")
                if style_id in custom_ids:
                    style_map.setdefault("blockquote", style_id)
            elif "code" in style_id.lower():
                md_blocks.append(f"```\n{text}\n```")
                if style_id in custom_ids:
                    style_map.setdefault("code", style_id)
            elif "list" in u.metadata and isinstance(u.metadata["list"], Mapping):
                linfo = u.metadata["list"]
                fmt = str(linfo.get("format", "")).lower()
                prefix = "1. " if ("decimal" in fmt or "roman" in fmt or "letter" in fmt) else "- "
                md_blocks.append(f"{prefix}{text}")
            elif text:
                md_blocks.append(text)
                if style_id in custom_ids:
                    style_map.setdefault("body", style_id)

        theme = layout.get("theme") or {}

    md_rel = "data/content.md"
    (out_dir / md_rel).parent.mkdir(parents=True, exist_ok=True)
    md_text = ("\n\n".join(md_blocks) + "\n") if md_blocks else ""
    (out_dir / md_rel).write_bytes(md_text.encode("utf-8"))
    data_files.append(md_rel)

    style_profile: dict[str, Any] = {"schema_version": "1.0"}
    if theme:
        style_profile["theme"] = theme
    if section_prof:
        style_profile["section"] = section_prof
    if exported_styles:
        style_profile["styles"] = exported_styles
    if style_map:
        style_profile["style_map"] = style_map

    bundle: dict[str, Any] = {
        "schema_version": "1.0",
        "format": "docx",
        "style_profile": "style_profile.json",
    }
    if md_blocks:
        bundle["markdown"] = [{"path": md_rel}]
    if append_tables:
        bundle["append_tables"] = append_tables

    _write_json_deterministic(out_dir / "style_profile.json", style_profile)
    _write_json_deterministic(out_dir / "bundle.json", bundle)
    return {
        "format": "docx",
        "bundle_path": str(out_dir / "bundle.json"),
        "style_profile_path": str(out_dir / "style_profile.json"),
        "data_files": data_files,
    }


def _export_ppt_bundle(src_path: Path, out_dir: Path) -> dict[str, Any]:
    data_files: list[str] = []
    slides_export: list[dict[str, Any]] = []

    with Deck.open(src_path) as deck:
        theme_info = deck.inspect_theme(include_placeholders=False, include_text_styles=False)
        slide_size = theme_info.get("slide_size") or {}
        theme = theme_info.get("theme")
        total_slides = len(deck.slides())

        for s_idx in range(total_slides):
            s_det = deck.inspect_slide(
                s_idx,
                include_background=False,
                include_shapes=True,
                include_text_runs=False,
                include_notes=True,
                include_comments=False,
                include_transition=False,
                include_animations=False,
            )
            lay = s_det.get("layout") or {}
            s_entry: dict[str, Any] = {
                "layout": str(lay.get("name") or "Blank"),
            }
            if s_det.get("hidden"):
                s_entry["hidden"] = True
            if s_det.get("notes"):
                s_entry["notes"] = str(s_det["notes"])

            text_boxes: list[dict[str, Any]] = []
            tables_ref: list[dict[str, Any]] = []
            charts_ref: list[dict[str, Any]] = []
            tbl_seq = 0
            ch_seq = 0

            for sh in s_det.get("shapes") or ():
                sid = int(sh.get("shape_id", 0))
                sh_name = str(sh.get("name") or f"Shape{sid}")
                sh_type = str(sh.get("type") or "").lower()
                ph = sh.get("placeholder")
                bbox = sh.get("bounds") or {}
                bbox_emu = (
                    {k: int(bbox[k]) for k in ("x", "y", "w", "h") if k in bbox}
                    if isinstance(bbox, Mapping)
                    else {}
                )

                if sh_type == "table":
                    tbl_seq += 1
                    t_det = deck.inspect_table(s_idx, sid)
                    t_rel = f"data/slide_{s_idx + 1:02d}_table_{tbl_seq:02d}.csv"
                    rows = [
                        [str(cell.get("text", "")) for cell in row]
                        for row in (t_det.get("cells") or ())
                    ]
                    _write_csv_deterministic(out_dir / t_rel, rows)
                    data_files.append(t_rel)
                    t_spec: dict[str, Any] = {
                        "name": sh_name,
                        "csv": t_rel,
                        "header_row": bool(t_det.get("first_row", True)),
                    }
                    if bbox_emu:
                        t_spec["bounds"] = bbox_emu
                    tables_ref.append(t_spec)
                elif sh.get("has_chart"):
                    ch_seq += 1
                    c_det = deck.inspect_chart(s_idx, sid)
                    c_rel = f"data/slide_{s_idx + 1:02d}_chart_{ch_seq:02d}.json"
                    raw_ct = str(c_det.get("chart_type") or "column").lower()
                    if raw_ct == "bar" and str(c_det.get("bar_direction") or "").lower() == "col":
                        raw_ct = "column"
                    c_payload = {
                        "chart_type": raw_ct,
                        "title": str(c_det.get("title") or ""),
                        "categories": [str(x) for x in (c_det.get("categories") or ())],
                        "series": [
                            {"name": str(sr.get("name", "Series")), "values": list(sr.get("values") or ())}
                            for sr in (c_det.get("series") or ())
                        ],
                    }
                    _write_json_deterministic(out_dir / c_rel, c_payload)
                    data_files.append(c_rel)
                    c_spec: dict[str, Any] = {"name": sh_name, "chart_json": c_rel}
                    if bbox_emu:
                        c_spec["bounds"] = bbox_emu
                    charts_ref.append(c_spec)
                elif isinstance(ph, Mapping):
                    role = str(ph.get("role") or "").lower()
                    txt = str(sh.get("plain_text") or "")
                    if not txt:
                        continue
                    if role in ("title", "ctrtitle"):
                        s_entry.setdefault("title", txt)
                    elif role == "subtitle":
                        s_entry.setdefault("subtitle", txt)
                    elif role == "body":
                        if "body" not in s_entry:
                            s_entry["body"] = txt
                        else:
                            text_boxes.append({"name": sh_name, "text": txt, "bounds": bbox_emu})
                elif sh_type in ("text_box", "textbox", "shape") and str(sh.get("plain_text") or ""):
                    tb_item: dict[str, Any] = {"name": sh_name, "text": str(sh["plain_text"])}
                    if bbox_emu:
                        tb_item["bounds"] = bbox_emu
                    text_boxes.append(tb_item)

            if text_boxes:
                s_entry["text_boxes"] = text_boxes
            if tables_ref:
                s_entry["tables"] = tables_ref
            if charts_ref:
                s_entry["charts"] = charts_ref
            slides_export.append(s_entry)

    slides_rel = "data/slides.json"
    _write_json_deterministic(out_dir / slides_rel, slides_export)
    data_files.append(slides_rel)

    style_profile: dict[str, Any] = {"schema_version": "1.0"}
    if slide_size:
        style_profile["slide_size"] = {
            k: slide_size[k] for k in ("width_emu", "height_emu", "preset") if k in slide_size
        }
    if theme:
        style_profile["theme"] = theme

    bundle = {
        "schema_version": "1.0",
        "format": "pptx",
        "style_profile": "style_profile.json",
        "slides": slides_rel,
    }
    _write_json_deterministic(out_dir / "style_profile.json", style_profile)
    _write_json_deterministic(out_dir / "bundle.json", bundle)
    return {
        "format": "pptx",
        "bundle_path": str(out_dir / "bundle.json"),
        "style_profile_path": str(out_dir / "style_profile.json"),
        "data_files": data_files,
    }


def export_bundle(
    src_path: str | os.PathLike[str],
    out_dir: str | os.PathLike[str],
    *,
    overwrite: bool = True,
) -> dict[str, Any]:
    """Export an ``.xlsx``, ``.docx``, or ``.pptx`` package to a content-separated bundle."""
    src = Path(src_path)
    if not src.is_file():
        raise FileNotFoundError(f"Source Office file not found: {src}")
    ext = src.suffix.lower()
    if ext not in (".xlsx", ".docx", ".pptx"):
        raise ValueError(f"Unsupported Office extension {ext!r}; expected .xlsx, .docx, or .pptx")

    target_dir = Path(out_dir)
    if not overwrite and (target_dir / "bundle.json").exists():
        raise FileExistsError(f"Bundle already exists at {target_dir / 'bundle.json'}")
    target_dir.mkdir(parents=True, exist_ok=True)
    (target_dir / "data").mkdir(parents=True, exist_ok=True)

    if ext == ".xlsx":
        return _export_excel_bundle(src, target_dir)
    if ext == ".docx":
        return _export_word_bundle(src, target_dir)
    return _export_ppt_bundle(src, target_dir)


def _resolve_spec_and_root(
    spec: str | os.PathLike[str] | Mapping[str, Any],
    data_dir: str | os.PathLike[str] | None,
) -> tuple[dict[str, Any], Path]:
    if isinstance(spec, Mapping):
        bundle = json.loads(json.dumps(dict(spec), ensure_ascii=False))
        _validate_no_dsl_keys(bundle, "bundle spec")
        if data_dir is not None:
            root = Path(data_dir).resolve(strict=True)
        else:
            root = Path.cwd().resolve(strict=True)
        return bundle, root

    raw_spec = os.fspath(spec)
    if not isinstance(raw_spec, str) or not raw_spec.strip() or "\x00" in raw_spec:
        raise ValueError(f"Invalid bundle spec path: {spec!r}")

    if data_dir is not None:
        root = Path(data_dir).resolve(strict=True)
        sp_obj = Path(raw_spec)
        if (
            not sp_obj.is_absolute()
            and PureWindowsPath(raw_spec).drive == ""
            and not raw_spec.startswith(("/", "\\"))
        ):
            resolved = _resolve_sandboxed_path(
                raw_spec, root, field_name="spec", must_exist=True, expect_file=False
            )
        else:
            resolved = sp_obj.resolve(strict=False)
            if not resolved.is_relative_to(root):
                raise ValueError(
                    f"Path traversal outside data_dir rejected for spec: {raw_spec!r}"
                )
            if not resolved.exists():
                raise FileNotFoundError(f"Bundle spec not found: {resolved}")
        bundle_file = resolved / "bundle.json" if resolved.is_dir() else resolved
    else:
        sp = Path(raw_spec).resolve(strict=True)
        if sp.is_dir():
            root = sp
            bundle_file = root / "bundle.json"
        else:
            root = sp.parent
            bundle_file = sp

    if not bundle_file.is_file():
        raise FileNotFoundError(f"bundle.json not found: {bundle_file}")
    bundle = _load_json_checked(bundle_file, str(bundle_file.name))
    if not isinstance(bundle, dict):
        raise ValueError("bundle.json root must be a JSON object")
    return bundle, root


def _preflight_bundle(
    bundle: Mapping[str, Any],
    data_dir: Path,
    caller_template: str | os.PathLike[str] | None,
) -> dict[str, Any]:
    fmt = str(bundle.get("format") or "").strip().lower()
    if fmt not in ("xlsx", "docx", "pptx"):
        raise ValueError(f"Unsupported or missing bundle format {fmt!r}; expected xlsx, docx, or pptx")

    style_profile: dict[str, Any] = {}
    if bundle.get("style_profile") is not None:
        sp_path = _resolve_sandboxed_path(
            bundle["style_profile"], data_dir, field_name="style_profile"
        )
        loaded_sp = _load_json_checked(sp_path, str(bundle["style_profile"]))
        if not isinstance(loaded_sp, dict):
            raise ValueError("style_profile.json root must be a JSON object")
        style_profile = loaded_sp

    effective_template: Path | None = None
    if caller_template is not None:
        effective_template = Path(caller_template)
        if not effective_template.is_file():
            raise FileNotFoundError(f"Template file not found: {effective_template}")
    elif bundle.get("template") is not None:
        effective_template = _resolve_sandboxed_path(
            bundle["template"], data_dir, field_name="template"
        )

    scalars: dict[str, Any] | None = None
    if bundle.get("scalars") is not None:
        sc = bundle["scalars"]
        if isinstance(sc, str):
            sc_path = _resolve_sandboxed_path(sc, data_dir, field_name="scalars")
            loaded_sc = _load_json_checked(sc_path, sc)
            if not isinstance(loaded_sc, dict):
                raise ValueError("scalars JSON file must contain an object")
            scalars = loaded_sc
        elif isinstance(sc, Mapping):
            scalars = dict(sc)
        else:
            raise ValueError("bundle.scalars must be a relative path string or JSON object")

    top_tables: dict[str, list[dict[str, Any]]] | None = None
    if bundle.get("tables") is not None:
        tb = bundle["tables"]
        if not isinstance(tb, Mapping):
            raise ValueError("bundle.tables must map table keys to relative CSV paths")
        top_tables = {}
        for tkey, tref in tb.items():
            tpath = _resolve_sandboxed_path(
                tref, data_dir, field_name=f"tables.{tkey}"
            )
            top_tables[str(tkey)] = _read_csv_dict_rows(tpath, typed=(fmt == "xlsx"))

    prepared: dict[str, Any] = {
        "format": fmt,
        "style_profile": style_profile,
        "template": effective_template,
        "scalars": scalars,
        "tables": top_tables,
    }

    if fmt == "xlsx":
        sheets_prepped: list[dict[str, Any]] = []
        for idx, sh in enumerate(bundle.get("sheets") or ()):
            if not isinstance(sh, Mapping) or not str(sh.get("name") or "").strip():
                raise ValueError(f"sheets[{idx}] must be an object with non-empty 'name'")
            item: dict[str, Any] = {
                "name": str(sh["name"]).strip(),
                "start_cell": str(sh.get("start_cell") or "A1"),
            }
            if sh.get("csv") is not None:
                cpath = _resolve_sandboxed_path(
                    sh["csv"], data_dir, field_name=f"sheets[{idx}].csv"
                )
                item["csv_rows"] = _read_csv_matrix(cpath, typed=True)
            if sh.get("formulas_json") is not None:
                fpath = _resolve_sandboxed_path(
                    sh["formulas_json"], data_dir, field_name=f"sheets[{idx}].formulas_json"
                )
                fmls = _load_json_checked(fpath, str(sh["formulas_json"]))
                if not isinstance(fmls, Mapping):
                    raise ValueError(f"sheets[{idx}].formulas_json must contain an object")
                item["formulas"] = {str(k): str(v) for k, v in fmls.items()}
            if sh.get("template_tables") is not None:
                tt = sh["template_tables"]
                if not isinstance(tt, Mapping):
                    raise ValueError(f"sheets[{idx}].template_tables must be an object")
                item["template_tables"] = {}
                for tk, tv in tt.items():
                    tpath = _resolve_sandboxed_path(
                        tv, data_dir, field_name=f"sheets[{idx}].template_tables.{tk}"
                    )
                    item["template_tables"][str(tk)] = _read_csv_dict_rows(tpath, typed=True)
            if sh.get("bind_tables") is not None:
                bts: list[dict[str, Any]] = []
                for b_idx, bt in enumerate(sh["bind_tables"]):
                    if not isinstance(bt, Mapping):
                        raise ValueError(f"sheets[{idx}].bind_tables[{b_idx}] must be an object")
                    bname = str(bt.get("table") or bt.get("name") or "").strip()
                    if not bname:
                        raise ValueError(f"sheets[{idx}].bind_tables[{b_idx}] requires table/name")
                    bpath = _resolve_sandboxed_path(
                        bt.get("csv"),
                        data_dir,
                        field_name=f"sheets[{idx}].bind_tables[{b_idx}].csv",
                    )
                    mat = _read_csv_matrix(bpath, typed=True)
                    if not mat:
                        raise ValueError(f"Bound table CSV cannot be empty: {bpath}")
                    headers = [str("" if h is None else h) for h in mat[0]]
                    rows = [
                        [cell for cell in r]
                        for r in mat[1:]
                    ]
                    bts.append(
                        {
                            "name": bname,
                            "headers": headers,
                            "rows": rows,
                            "auto_resize": bool(bt.get("auto_resize", True)),
                        }
                    )
                item["bind_tables"] = bts
            sheets_prepped.append(item)
        prepared["sheets"] = sheets_prepped

    elif fmt == "docx":
        md_specs: list[dict[str, Any]] = []
        raw_md = bundle.get("markdown")
        if isinstance(raw_md, str):
            raw_list: Sequence[Any] = [{"path": raw_md}]
        elif isinstance(raw_md, Mapping):
            raw_list = [raw_md]
        elif isinstance(raw_md, Sequence):
            raw_list = raw_md
        elif raw_md is None:
            raw_list = []
        else:
            raise ValueError("Word bundle.markdown must be a path, object, or list")
        for m_idx, entry in enumerate(raw_list):
            if isinstance(entry, str):
                e_obj: dict[str, Any] = {"path": entry}
            elif isinstance(entry, Mapping):
                e_obj = dict(entry)
            else:
                raise ValueError(f"markdown[{m_idx}] must be a path string or object")
            mpath = _resolve_sandboxed_path(
                e_obj.get("path"), data_dir, field_name=f"markdown[{m_idx}].path"
            )
            spec_out: dict[str, Any] = {"text": mpath.read_text(encoding="utf-8-sig")}
            if e_obj.get("target") is not None:
                spec_out["target"] = e_obj["target"]
            if e_obj.get("position") is not None:
                spec_out["position"] = str(e_obj["position"])
            md_specs.append(spec_out)
        prepared["markdown"] = md_specs

        app_tables: list[dict[str, Any]] = []
        for t_idx, tb in enumerate(bundle.get("append_tables") or ()):
            if not isinstance(tb, Mapping):
                raise ValueError(f"append_tables[{t_idx}] must be an object")
            tpath = _resolve_sandboxed_path(
                tb.get("csv"), data_dir, field_name=f"append_tables[{t_idx}].csv"
            )
            rows = _read_csv_matrix(tpath, typed=False)
            if not rows:
                raise ValueError(f"append_tables[{t_idx}] CSV is empty: {tpath}")
            t_out: dict[str, Any] = {"data": rows, "header_row": bool(tb.get("header_row", True))}
            if tb.get("style"):
                t_out["style"] = str(tb["style"])
            app_tables.append(t_out)
        prepared["append_tables"] = app_tables

    else:  # pptx
        tokens: dict[str, str] | None = None
        if bundle.get("tokens") is not None:
            tk = bundle["tokens"]
            if isinstance(tk, str):
                tk_path = _resolve_sandboxed_path(tk, data_dir, field_name="tokens")
                loaded_tk = _load_json_checked(tk_path, tk)
                if not isinstance(loaded_tk, Mapping):
                    raise ValueError("tokens JSON must be an object")
                tokens = {str(k): str(v) for k, v in loaded_tk.items()}
            elif isinstance(tk, Mapping):
                tokens = {str(k): str(v) for k, v in tk.items()}
            else:
                raise ValueError("bundle.tokens must be a relative path string or object")
        prepared["tokens"] = tokens

        raw_slides = bundle.get("slides")
        if isinstance(raw_slides, str):
            sl_path = _resolve_sandboxed_path(raw_slides, data_dir, field_name="slides")
            loaded_slides = _load_json_checked(sl_path, raw_slides)
            if not isinstance(loaded_slides, list):
                raise ValueError("slides JSON file must contain an array")
            slide_items = loaded_slides
        elif isinstance(raw_slides, list):
            slide_items = raw_slides
        elif raw_slides is None:
            slide_items = []
        else:
            raise ValueError("bundle.slides must be a relative path string or array")

        hydrated_slides: list[dict[str, Any]] = []
        for s_idx, item in enumerate(slide_items):
            if not isinstance(item, Mapping):
                raise ValueError(f"slides[{s_idx}] must be an object")
            s_out = dict(item)
            if "tables" in s_out and s_out["tables"] is not None:
                if not isinstance(s_out["tables"], list):
                    raise ValueError(f"slides[{s_idx}].tables must be an array")
                new_tbls: list[dict[str, Any]] = []
                for t_idx, t_entry in enumerate(s_out["tables"]):
                    if not isinstance(t_entry, Mapping):
                        raise ValueError(f"slides[{s_idx}].tables[{t_idx}] must be an object")
                    t_copy = dict(t_entry)
                    if "csv" in t_copy:
                        csv_path = _resolve_sandboxed_path(
                            t_copy.pop("csv"),
                            data_dir,
                            field_name=f"slides[{s_idx}].tables[{t_idx}].csv",
                        )
                        t_copy["data"] = _read_csv_matrix(csv_path, typed=False)
                    new_tbls.append(t_copy)
                s_out["tables"] = new_tbls

            if "charts" in s_out and s_out["charts"] is not None:
                if not isinstance(s_out["charts"], list):
                    raise ValueError(f"slides[{s_idx}].charts must be an array")
                new_charts: list[dict[str, Any]] = []
                for c_idx, c_entry in enumerate(s_out["charts"]):
                    if not isinstance(c_entry, Mapping):
                        raise ValueError(f"slides[{s_idx}].charts[{c_idx}] must be an object")
                    c_copy = dict(c_entry)
                    if "chart_json" in c_copy:
                        cj_ref = c_copy.pop("chart_json")
                        cj_path = _resolve_sandboxed_path(
                            cj_ref,
                            data_dir,
                            field_name=f"slides[{s_idx}].charts[{c_idx}].chart_json",
                        )
                        loaded_chart = _load_json_checked(cj_path, str(cj_ref))
                        if not isinstance(loaded_chart, Mapping):
                            raise ValueError(f"Chart JSON must be an object: {cj_path}")
                        merged_chart = dict(loaded_chart)
                        merged_chart.update(c_copy)
                        c_copy = merged_chart
                    new_charts.append(c_copy)
                s_out["charts"] = new_charts

            if "images" in s_out and s_out["images"] is not None:
                if not isinstance(s_out["images"], list):
                    raise ValueError(f"slides[{s_idx}].images must be an array")
                new_imgs: list[dict[str, Any]] = []
                for im_idx, im_entry in enumerate(s_out["images"]):
                    if not isinstance(im_entry, Mapping):
                        raise ValueError(f"slides[{s_idx}].images[{im_idx}] must be an object")
                    im_copy = dict(im_entry)
                    raw_img_path = im_copy.pop("path", None)
                    if raw_img_path is None and isinstance(im_copy.get("source"), Mapping):
                        src_map = dict(im_copy["source"])
                        if "path" in src_map:
                            raw_img_path = src_map["path"]
                    elif raw_img_path is None and isinstance(im_copy.get("image_source"), Mapping):
                        src_map = dict(im_copy["image_source"])
                        if "path" in src_map:
                            raw_img_path = src_map["path"]
                    if raw_img_path is not None:
                        resolved_img = _resolve_sandboxed_path(
                            raw_img_path,
                            data_dir,
                            field_name=f"slides[{s_idx}].images[{im_idx}].path",
                        )
                        im_copy.pop("image_source", None)
                        im_copy["source"] = {"path": str(resolved_img)}
                    new_imgs.append(im_copy)
                s_out["images"] = new_imgs

            hydrated_slides.append(s_out)
        prepared["slides"] = hydrated_slides

    return prepared


def _compose_excel(
    prepared: Mapping[str, Any],
    bundle: Mapping[str, Any],
    out_path: Path,
    *,
    calculate: bool,
    validate: bool,
) -> dict[str, Any]:
    template_path = prepared["template"]
    wb = Workbook.open(template_path) if template_path is not None else Workbook.create(out_path)
    try:
        style_profile = prepared["style_profile"]
        raw_named_styles = style_profile.get("styles") or {}
        named_styles = {
            str(k): _normalize_sheet_style_for_write(v)
            for k, v in raw_named_styles.items()
            if isinstance(v, Mapping)
        }

        existing_names = [str(s.get("name", "")) for s in wb.sheets()]
        sheet_dims: dict[str, tuple[int, int]] = {}
        sheet_csv_rows: dict[str, list[list[Any]]] = {}

        for idx, sh in enumerate(prepared["sheets"]):
            sname = sh["name"]
            if sname not in existing_names:
                if template_path is None and idx == 0 and len(existing_names) == 1:
                    _apply_checked(
                        wb,
                        [{"op": "sheet.op:rename_sheet", "args": {"sheet": 0, "new_name": sname}}],
                        f"rename starter sheet -> {sname}",
                    )
                    existing_names[0] = sname
                else:
                    _apply_checked(
                        wb,
                        [{"op": "sheet.op:add_sheet", "args": {"name": sname}}],
                        f"add_sheet {sname}",
                    )
                    existing_names.append(sname)

            if "csv_rows" in sh:
                rows_raw: list[list[Any]] = sh["csv_rows"]
                sheet_csv_rows[sname] = rows_raw
                n_rows = len(rows_raw)
                n_cols = max((len(r) for r in rows_raw), default=0)
                sheet_dims[sname] = (n_rows, n_cols)
                if n_rows > 0 and n_cols > 0:
                    padded = [r + [None] * (n_cols - len(r)) for r in rows_raw]
                    _apply_checked(
                        wb,
                        [
                            {
                                "op": "sheet.op:set_cells",
                                "args": {
                                    "sheet": sname,
                                    "range": sh["start_cell"],
                                    "values": padded,
                                    "formula_detection": "never",
                                },
                            }
                        ],
                        f"set_cells {sname}",
                    )

            if "formulas" in sh:
                fml_ops = [
                    {
                        "op": "sheet.op:set_formula",
                        "args": {"sheet": sname, "cell": ref, "formula": expr},
                    }
                    for ref, expr in sh["formulas"].items()
                ]
                _apply_checked(wb, fml_ops, f"set_formula {sname}")

            if "template_tables" in sh and sh["template_tables"]:
                _apply_checked(
                    wb,
                    [
                        {
                            "op": "sheet.op:fill_template",
                            "args": {"sheet": sname, "tables": sh["template_tables"]},
                        }
                    ],
                    f"fill_template {sname}",
                )

            if "bind_tables" in sh:
                bt_ops = [
                    {
                        "op": "sheet.op:bind_table_data",
                        "args": {
                            "sheet": sname,
                            "name": bt["name"],
                            "headers": bt["headers"],
                            "rows": bt["rows"],
                            "auto_resize": bt["auto_resize"],
                        },
                    }
                    for bt in sh["bind_tables"]
                ]
                _apply_checked(wb, bt_ops, f"bind_table_data {sname}")

        if prepared["scalars"] is not None or prepared["tables"] is not None:
            ft_args: dict[str, Any] = {}
            if prepared["scalars"] is not None:
                ft_args["data"] = prepared["scalars"]
            if prepared["tables"] is not None:
                ft_args["tables"] = prepared["tables"]
            _apply_checked(wb, [{"op": "sheet.op:fill_template", "args": ft_args}], "fill_template")

        # Apply declarative style_profile sheet formatting
        sheet_styles_cfg = style_profile.get("sheets") or {}
        for sname, cfg in sheet_styles_cfg.items():
            if not isinstance(cfg, Mapping):
                continue
            ops: list[dict[str, Any]] = []
            n_rows, n_cols = sheet_dims.get(sname, (0, 0))
            if n_rows == 0 or n_cols == 0:
                snaps_cur = [s for s in wb.snapshot() if s.name == sname]
                if snaps_cur and snaps_cur[0].rows:
                    n_rows = max(c.row + 1 for row in snaps_cur[0].rows for c in row)
                    n_cols = max(c.column + 1 for row in snaps_cur[0].rows for c in row)

            def resolve_style_obj(spec_val: Any) -> dict[str, Any] | None:
                if isinstance(spec_val, str):
                    return named_styles.get(spec_val)
                if isinstance(spec_val, Mapping):
                    return _normalize_sheet_style_for_write(spec_val)
                return None

            header_range = cfg.get("header_range")
            header_rows = int(cfg.get("default_header_rows", 0) or 0)
            if isinstance(header_range, str) and header_range.strip() and "header" in named_styles:
                ops.append(
                    {
                        "op": "sheet.op:set_style",
                        "args": {"sheet": sname, "range": header_range, "style": named_styles["header"]},
                    }
                )
            elif header_rows > 0 and n_cols > 0:
                last_col = _col_index_to_letter(n_cols)
                if "header" in named_styles:
                    ops.append(
                        {
                            "op": "sheet.op:set_style",
                            "args": {
                                "sheet": sname,
                                "range": f"A1:{last_col}{header_rows}",
                                "style": named_styles["header"],
                            },
                        }
                    )
                if "data" in named_styles and n_rows > header_rows:
                    ops.append(
                        {
                            "op": "sheet.op:set_style",
                            "args": {
                                "sheet": sname,
                                "range": f"A{header_rows + 1}:{last_col}{n_rows}",
                                "style": named_styles["data"],
                            },
                        }
                    )

            col_styles = cfg.get("column_styles") or {}
            if isinstance(col_styles, Mapping) and n_rows > 0:
                start_r = max(1, header_rows + 1)
                headers_row = (
                    [str(x) if x is not None else "" for x in sheet_csv_rows[sname][0]]
                    if sname in sheet_csv_rows and sheet_csv_rows[sname]
                    else []
                )
                for col_key, st_ref in col_styles.items():
                    st_obj = resolve_style_obj(st_ref)
                    if not st_obj:
                        continue
                    c_str = str(col_key).strip()
                    if c_str in headers_row:
                        col_let = _col_index_to_letter(headers_row.index(c_str) + 1)
                    elif c_str.isdigit():
                        col_let = _col_index_to_letter(int(c_str))
                    else:
                        col_let = c_str.upper()
                    ops.append(
                        {
                            "op": "sheet.op:set_style",
                            "args": {
                                "sheet": sname,
                                "range": f"{col_let}{start_r}:{col_let}{n_rows}",
                                "style": st_obj,
                            },
                        }
                    )

            val_rules = cfg.get("value_style_rules") or ()
            if isinstance(val_rules, Sequence) and sname in sheet_csv_rows:
                rows_raw = sheet_csv_rows[sname]
                headers_row = (
                    [str(x) if x is not None else "" for x in rows_raw[0]] if rows_raw else []
                )
                for rule in val_rules:
                    if not isinstance(rule, Mapping):
                        continue
                    st_obj = resolve_style_obj(rule.get("style"))
                    if not st_obj:
                        continue
                    allowed_vals = set()
                    if "equals" in rule:
                        allowed_vals.add(str(rule["equals"]))
                    for v in rule.get("values") or ():
                        allowed_vals.add(str(v))
                    col_filter = rule.get("column")
                    target_c0: int | None = None
                    if col_filter is not None:
                        cs = str(col_filter).strip()
                        if cs in headers_row:
                            target_c0 = headers_row.index(cs)
                        elif cs.isdigit():
                            target_c0 = int(cs) - 1
                        else:
                            idx_l = _col_letter_to_index(cs)
                            if idx_l > 0:
                                target_c0 = idx_l - 1
                    for r_i, row_vals in enumerate(rows_raw):
                        if header_rows > 0 and r_i < header_rows:
                            continue
                        for c_i, cell_v in enumerate(row_vals):
                            if target_c0 is not None and c_i != target_c0:
                                continue
                            if str("" if cell_v is None else cell_v) in allowed_vals:
                                ref = f"{_col_index_to_letter(c_i + 1)}{r_i + 1}"
                                ops.append(
                                    {
                                        "op": "sheet.op:set_style",
                                        "args": {"sheet": sname, "range": ref, "style": st_obj},
                                    }
                                )

            cell_styles = cfg.get("cell_styles") or {}
            if isinstance(cell_styles, Mapping):
                for rng_key, st_ref in cell_styles.items():
                    st_obj = resolve_style_obj(st_ref)
                    if st_obj:
                        ops.append(
                            {
                                "op": "sheet.op:set_style",
                                "args": {"sheet": sname, "range": str(rng_key), "style": st_obj},
                            }
                        )

            dim_args: dict[str, Any] = {"sheet": sname}
            if cfg.get("column_widths"):
                dim_args["column_widths"] = list(cfg["column_widths"])
            if cfg.get("row_heights"):
                dim_args["row_heights"] = list(cfg["row_heights"])
            if len(dim_args) > 1:
                ops.append({"op": "sheet.op:set_dimensions", "args": dim_args})

            fp = cfg.get("freeze_panes")
            if isinstance(fp, Mapping):
                ops.append(
                    {
                        "op": "sheet.op:freeze_panes",
                        "args": {
                            "sheet": sname,
                            "rows": int(fp.get("rows", 0)),
                            "columns": int(fp.get("columns", fp.get("cols", 0))),
                        },
                    }
                )

            af = cfg.get("autofilter")
            if isinstance(af, str) and af.strip():
                ops.append(
                    {"op": "sheet.op:set_autofilter", "args": {"sheet": sname, "range": af}}
                )
            elif isinstance(af, Mapping) and af.get("range"):
                af_args = dict(af)
                af_args["sheet"] = sname
                ops.append({"op": "sheet.op:set_autofilter", "args": af_args})

            for m_rng in cfg.get("merges") or ():
                if isinstance(m_rng, str) and m_rng.strip():
                    ops.append(
                        {"op": "sheet.op:merge_cells", "args": {"sheet": sname, "range": m_rng}}
                    )

            pr = cfg.get("print")
            if isinstance(pr, Mapping) and pr:
                pr_args = dict(pr)
                pr_args["sheet"] = sname
                if isinstance(pr_args.get("print_area"), Sequence) and not isinstance(
                    pr_args["print_area"], (str, bytes)
                ):
                    prefix = f"{sname}!"
                    pr_args["print_area"] = [
                        (p[len(prefix):] if str(p).startswith(prefix) else str(p))
                        for p in pr_args["print_area"]
                    ]
                ops.append({"op": "sheet.op:configure_print", "args": pr_args})

            if ops:
                _apply_checked(wb, ops, f"apply style_profile {sname}")

        do_calc = bool(calculate and bundle.get("calculate", True))
        if do_calc:
            _apply_checked(wb, [{"op": "sheet.op:calculate", "args": {}}], "calculate workbook")

        res = _commit_output(wb, out_path, validate=validate, label="Workbook")
        res["format"] = "xlsx"
        res["calculated"] = do_calc
        return res
    finally:
        wb.close()


def _compose_word(
    prepared: Mapping[str, Any],
    out_path: Path,
    *,
    validate: bool,
) -> dict[str, Any]:
    template_path = prepared["template"]
    doc = Document.open(template_path) if template_path is not None else Document.create(out_path)
    try:
        sp = prepared["style_profile"]
        raw_styles = sp.get("styles")
        style_list: list[dict[str, Any]] = []
        if isinstance(raw_styles, Sequence) and not isinstance(raw_styles, (str, bytes)):
            style_list = [dict(s) for s in raw_styles if isinstance(s, Mapping)]
        elif isinstance(raw_styles, Mapping):
            for sid, sbody in raw_styles.items():
                if isinstance(sbody, Mapping):
                    item = dict(sbody)
                    item.setdefault("style_id", str(sid))
                    style_list.append(item)

        if style_list:
            _apply_checked(
                doc,
                [{"op": "word.op:define_style", "args": st} for st in style_list],
                "define Word styles",
            )

        sec = sp.get("section")
        if isinstance(sec, Mapping) and sec:
            sec_args: dict[str, Any] = {"action": "set_final"}
            for k in (
                "page_size",
                "width_pt",
                "height_pt",
                "orientation",
                "margins",
                "columns",
                "page_number_start",
                "page_borders",
            ):
                if k in sec and sec[k] is not None:
                    sec_args[k] = sec[k]
            if len(sec_args) > 1:
                _apply_checked(
                    doc,
                    [{"op": "word.op:configure_section", "args": sec_args}],
                    "configure Word section",
                )
            hf_args: dict[str, Any] = {}
            if sec.get("kind") is not None:
                hf_args["kind"] = sec["kind"]
            if sec.get("different_first_page") is not None:
                hf_args["different_first_page"] = bool(sec["different_first_page"])
            if sec.get("header") is not None:
                hf_args["header"] = dict(sec["header"])
            elif sec.get("header_text") is not None:
                hf_args["header"] = {"text": str(sec["header_text"]), "page_number": False}
            if sec.get("footer") is not None:
                hf_args["footer"] = dict(sec["footer"])
            elif sec.get("footer_text") is not None or sec.get("add_page_number") is not None:
                hf_args["footer"] = {
                    "text": str(sec.get("footer_text") or ""),
                    "page_number": bool(sec.get("add_page_number", False)),
                }
            if hf_args:
                _apply_checked(
                    doc,
                    [{"op": "word.op:set_header_footer", "args": hf_args}],
                    "set Word headers/footers",
                )

        if prepared["scalars"] is not None or prepared["tables"] is not None:
            ft_args: dict[str, Any] = {}
            if prepared["scalars"] is not None:
                ft_args["data"] = {str(k): str(v) for k, v in prepared["scalars"].items()}
            if prepared["tables"] is not None:
                ft_args["tables"] = {
                    str(tk): [{str(ck): str(cv) for ck, cv in row.items()} for row in rows]
                    for tk, rows in prepared["tables"].items()
                }
            _apply_checked(
                doc, [{"op": "word.op:fill_template", "args": ft_args}], "word fill_template"
            )

        raw_smap = sp.get("style_map")
        style_map = (
            {str(k): str(v) for k, v in raw_smap.items() if str(v)}
            if isinstance(raw_smap, Mapping)
            else {}
        )
        for md_entry in prepared["markdown"]:
            md_args: dict[str, Any] = {"markdown": md_entry["text"]}
            if style_map:
                md_args["style_map"] = style_map
            if "anchor" in md_entry:
                md_args["anchor"] = md_entry["anchor"]
            elif "target" in md_entry:
                tgt = md_entry["target"]
                md_args["anchor"] = tgt["block_id"] if isinstance(tgt, Mapping) and "block_id" in tgt else tgt
            if "position" in md_entry:
                md_args["position"] = md_entry["position"]
            _apply_checked(
                doc, [{"op": "word.op:add_markdown", "args": md_args}], "word add_markdown"
            )

        if prepared["append_tables"]:
            _apply_checked(
                doc,
                [{"op": "word.op:add_table", "args": tb} for tb in prepared["append_tables"]],
                "word add_table",
            )

        res = _commit_output(doc, out_path, validate=validate, label="Document")
        res["format"] = "docx"
        return res
    finally:
        doc.close()


def _compose_ppt(
    prepared: Mapping[str, Any],
    out_path: Path,
    *,
    validate: bool,
) -> dict[str, Any]:
    template_path = prepared["template"]
    deck = Deck.open(template_path) if template_path is not None else Deck.create(out_path)
    try:
        sp = prepared["style_profile"]
        ss = sp.get("slide_size")
        if isinstance(ss, Mapping):
            sz_args: dict[str, Any] = {}
            if ss.get("width_emu") and ss.get("height_emu"):
                sz_args["width_emu"] = int(ss["width_emu"])
                sz_args["height_emu"] = int(ss["height_emu"])
            elif ss.get("preset"):
                preset_raw = str(ss["preset"]).lower()
                if "16x9" in preset_raw:
                    sz_args["preset"] = "16x9"
                elif "4x3" in preset_raw:
                    sz_args["preset"] = "4x3"
                elif "a4" in preset_raw:
                    sz_args["preset"] = "A4"
                else:
                    sz_args["preset"] = str(ss["preset"])
            if sz_args:
                _apply_checked(
                    deck, [{"op": "deck.op:set_slide_size", "args": sz_args}], "set_slide_size"
                )

        slides = prepared["slides"]
        remove_starter_slide = (
            template_path is None
            and bool(slides)
            and all("slide" not in item for item in slides)
        )

        if slides:
            _apply_checked(
                deck,
                [{"op": "deck.op:bind_slide_data", "args": {"slides": slides}}],
                "bind_slide_data",
            )
            if remove_starter_slide:
                _apply_checked(
                    deck,
                    [{"op": "deck.op:delete_slide", "args": {"slide": {"index": 0}}}],
                    "remove initial blank slide",
                )

        if prepared["tokens"] is not None:
            _apply_checked(
                deck,
                [{"op": "deck.op:fill_template", "args": {"data": prepared["tokens"]}}],
                "deck fill_template",
            )

        res = _commit_output(deck, out_path, validate=validate, label="Deck")
        res["format"] = "pptx"
        return res
    finally:
        deck.close()


def compose(
    spec: str | os.PathLike[str] | Mapping[str, Any],
    *,
    data_dir: str | os.PathLike[str] | None = None,
    template: str | os.PathLike[str] | None = None,
    output: str | os.PathLike[str],
    calculate: bool = True,
    validate: bool = True,
) -> dict[str, Any]:
    """Compose an ``.xlsx``, ``.docx``, or ``.pptx`` package from a separated data bundle."""
    bundle, root_dir = _resolve_spec_and_root(spec, data_dir)
    prepared = _preflight_bundle(bundle, root_dir, template)
    out_path = Path(output)

    fmt = prepared["format"]
    if fmt == "xlsx":
        return _compose_excel(prepared, bundle, out_path, calculate=calculate, validate=validate)
    if fmt == "docx":
        return _compose_word(prepared, out_path, validate=validate)
    return _compose_ppt(prepared, out_path, validate=validate)


def main(argv: Sequence[str] | None = None, *, prog: str = "openxml compose") -> int:
    """CLI entry point for ``openxml compose`` / ``python -m openxml.compose``."""
    parser = argparse.ArgumentParser(
        prog=prog,
        description="Build or export content-separated OpenXML bundles (.xlsx / .docx / .pptx).",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    build_p = sub.add_parser("build", help="Compose an Office file from bundle.json or a bundle directory.")
    build_p.add_argument("spec", help="Path to bundle directory or bundle.json")
    build_p.add_argument("-o", "--output", required=True, help="Output Office document path")
    build_p.add_argument("--data-dir", default=None, help="Explicit sandbox root directory")
    build_p.add_argument("--template", default=None, help="Optional caller-supplied native template")
    build_p.add_argument(
        "--no-calculate", action="store_true", help="Skip Excel formula calculation prior to save"
    )
    build_p.add_argument(
        "--no-validate", action="store_true", help="Skip schema validation gate after compose"
    )

    exp_p = sub.add_parser("export", help="Export an existing Office file to a bundle directory.")
    exp_p.add_argument("source", help="Input .xlsx, .docx, or .pptx path")
    exp_p.add_argument("-o", "--out-dir", required=True, help="Target bundle output directory")
    exp_p.add_argument(
        "--no-overwrite", action="store_true", help="Fail if bundle.json already exists in out-dir"
    )

    args = parser.parse_args(list(argv) if argv is not None else None)
    try:
        if args.command == "build":
            result = compose(
                args.spec,
                data_dir=args.data_dir,
                template=args.template,
                output=args.output,
                calculate=not args.no_calculate,
                validate=not args.no_validate,
            )
        else:
            result = export_bundle(
                args.source,
                args.out_dir,
                overwrite=not args.no_overwrite,
            )
    except Exception as exc:  # noqa: BLE001
        print(f"error: {type(exc).__name__}: {exc}", file=sys.stderr)
        return 1

    print(json.dumps(result, ensure_ascii=False, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
