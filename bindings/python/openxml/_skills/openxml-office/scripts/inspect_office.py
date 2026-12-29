"""Read-only inspector for .docx, .xlsx, and .pptx files using the openxml engine."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any

import openxml

EMU_PER_INCH = 914400.0


def _preview(text: str, width: int = 72) -> str:
    flat = " ".join(text.split())
    return flat if len(flat) <= width else flat[: width - 3] + "..."


def _inspect_docx(path: Path, max_items: int) -> int:
    try:
        ctx = openxml.Document.open(path, read_only=True)
    except TypeError:
        ctx = openxml.Document.open(path)
    with ctx as doc:
        outline = doc.outline()
        units = doc.snapshot()
        raw = json.loads(doc.snapshot_json())
        extra = ""
        if hasattr(doc, "sections") and hasattr(doc, "inspect_numbering"):
            sec_cnt = len(doc.sections(include_headers_footers=False))
            num_cnt = doc.inspect_numbering(include_definitions=False, include_paragraphs=False).get("total_numbered", 0)
            extra = f"  sections={sec_cnt}  numbered={num_cnt}"
        print(f"[DOCX] {path.name} revision={doc.revision}  units={len(units)}  outline={len(outline)}  comments={len(raw.get('comments', ()))}"
              f"  revisions={len(doc.revisions())}{extra}")
        if outline:
            print("Outline:")
            for item in outline[:max_items]:
                print(f"  H{item.level} [{item.unit_id}] {_preview(item.text)}")
        print(f"Units (showing up to {max_items} of {len(units)}):")
        for u in units[:max_items]:
            style = f" style={u.style}" if u.style else ""
            hash_info = f" hash_preview={u.content_hash[:10]}" if u.content_hash else ""
            print(f"  - id={u.id} kind={u.kind}{style}{hash_info} text={_preview(u.text)!r}")
    return 0


def _inspect_xlsx(path: Path, max_items: int) -> int:
    try:
        ctx = openxml.Workbook.open(path, read_only=True)
    except TypeError:
        ctx = openxml.Workbook.open(path)
    with ctx as wb:
        raw = json.loads(wb.snapshot_json())
        sheets = raw.get("sheets", ())
        tables = raw.get("tables", ())
        names = raw.get("defined_names", ())
        print(f"[XLSX] {path.name} revision={wb.revision}  sheets={len(sheets)}  tables={len(tables)}  defined_names={len(names)}")
        for sm in sheets:
            idx = int(sm.get("index", 0))
            name = sm.get("name", f"Sheet{idx + 1}")
            used = (sm.get("used_range") or {}).get("range", "(empty)")
            merges = len(sm.get("merges") or ())
            print(f"  Sheet[{idx}] {name!r} sheet_id={sm.get('sheet_id')}: used={used} merges={merges} visibility={sm.get('visibility', 'visible')}")
            cells = wb.cells(sheet=idx)
            formulas = [c for c in cells.values() if c.formula]
            if formulas:
                print(f"    Formulas ({len(formulas)}, showing up to {max_items}):")
                for c in formulas[:max_items]:
                    print(f"      {c.ref}: {c.formula} -> value={c.value!r}")
        if tables:
            print("Tables:")
            for t in tables[:max_items]:
                print(f"  - {t.get('name')} @ {t.get('sheet')}!{t.get('range')}")
    return 0


def _inspect_pptx(path: Path, max_items: int) -> int:
    try:
        ctx = openxml.Deck.open(path, read_only=True)
    except TypeError:
        ctx = openxml.Deck.open(path)
    with ctx as deck:
        raw = json.loads(deck.snapshot_json())
        slides = raw.get("slides", ())
        print(f"[PPTX] {path.name} revision={deck.revision}  slides={len(slides)}  layouts={len(raw.get('layouts', ()))}")
        for s in slides[:max_items]:
            idx = int(s.get("index", 0))
            layout = (s.get("layout") or {}).get("name", "")
            shapes = s.get("shapes", ())
            print(f"  Slide index={idx}  slide_id={s.get('slide_id')}  "
                  f"layout={layout!r}  hidden={s.get('hidden')}  notes={s.get('has_notes')}  shapes={len(shapes)}")
            # Print the compound key even for children that share a name or a local ID across slides.
            stack = list(reversed(shapes))
            shown = 0
            while stack and shown < max_items:
                sh = stack.pop()
                stack.extend(reversed(sh.get("children") or ()))
                shown += 1
                print(f"    target: slide_id={s.get('slide_id')} shape_id={sh.get('shape_id')}"
                      f" parent_group_id={sh.get('parent_group_id')}")
                b: dict[str, Any] = sh.get("bounds") or {}
                x_in = b.get("x", 0) / EMU_PER_INCH
                y_in = b.get("y", 0) / EMU_PER_INCH
                w_in = b.get("w", 0) / EMU_PER_INCH
                h_in = b.get("h", 0) / EMU_PER_INCH
                txt = _preview(str(sh.get("plain_text", "")), 56)
                print(f"    - shape_id={sh.get('shape_id')} ({sh.get('type')}) {sh.get('name')!r} "
                      f"in=({x_in:.2f},{y_in:.2f},{w_in:.2f}x{h_in:.2f}) "
                      f"norm=({b.get('nx', 0):.2f},{b.get('ny', 0):.2f},{b.get('nw', 0):.2f}x{b.get('nh', 0):.2f}) "
                      f"text={txt!r}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Inspect structure, IDs, hashes, formulas, and bounds of Office files.")
    parser.add_argument("file_path", help="Path to .docx, .xlsx, or .pptx file.")
    parser.add_argument("--max-items", type=int, default=40, help="Max items printed per section (default: 40).")
    args = parser.parse_args()

    target = Path(args.file_path).expanduser().resolve()
    if not target.is_file():
        print(f"File not found: {target}", file=sys.stderr)
        return 1

    ext = target.suffix.lower()
    if ext == ".docx":
        return _inspect_docx(target, args.max_items)
    if ext == ".xlsx":
        return _inspect_xlsx(target, args.max_items)
    if ext == ".pptx":
        return _inspect_pptx(target, args.max_items)
    print(f"Unsupported extension {ext!r}; expected .docx, .xlsx, or .pptx", file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
