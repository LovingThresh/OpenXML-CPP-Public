# Edit a known target without changing a neighbor

## Select the runtime

Prefer the user's installed `openxml` for supported tasks. If the user wants the local development build and its matching Release DLLs already exist, use a **fresh, process-local PowerShell** at the OpenXML-CPP checkout. Do not persist these settings or combine a wheel with unrelated binaries.

```powershell
$repo = (Get-Location).Path
$bin = Join-Path $repo 'cmake-build-wheel-win64\engine'
$env:PYTHONPATH = Join-Path $repo 'bindings\python'
$env:OPENXML_LIBRARY = (Resolve-Path "$bin\openxml.dll" -ErrorAction Stop).Path
# Optional L3 codec (JSON/CBOR/MsgPack):
# $env:OPENXML_PROTOCOL_LIBRARY = (Resolve-Path "$bin\openxml_protocol_c.dll" -ErrorAction Stop).Path
python -m openxml.check
if ($LASTEXITCODE) { throw 'Runtime check failed' }
python 'scripts/check_capabilities.py'
```

Check the reported package version (`openxml.__version__`, `"0.4.2"`), C ABI version string (`openxml.engine_version()`, `"4.0.0"` on ABI `0x00040000`), package path, and library path together. Run the edit in the same shell. A matching version string or manifest count alone does not establish behavior.

## Before any write

Use an authorized working copy. Capture the target, its neighbors and revision in one session. Confirm identity against the user's description, not just the first substring or first object named “TextBox”. Inspect `openxml.describe(op)["op"]` for parameters and effects. Never rely on unverified optional keys: an older build can silently ignore them.

### Word

- `doc.paragraph(i)` counts direct body paragraphs from zero. Use `ref.replace_text(old, new, occurrence=n)` for a one-based match inside that paragraph. Without `occurrence`, the total must equal `expected_count` (default 1). Resolve the paragraph again after another edit. Keep `doc.table(i)` scoped to top-level tables and use zero-based logical grid coordinates.
- For a multi-section document, specify `section` explicitly in `doc.set_header` / `doc.set_footer`. Reopen and check the other sections too. For tracked changes, inspect the requested IDs before `accept_revisions(ids=...)` or `reject_revisions(ids=...)` and verify the unselected revisions afterward.

- Explicit `text_occurrence` requires a unique match when no ordinal is supplied. `doc.replace_text("old", "new")` is the bulk form, **not** a uniqueness check. For the second literal match use `doc.replace_text("old", "new", occurrence=2)` and require a count of 1. Counting includes repeated matches within one paragraph. `match_case=False` folds ASCII only.
- For targeted text edits, keep body/table scope distinct from headers, footers, text boxes and deleted content. Stop on protected spans. For tracked edits (`insert_paragraph(..., track_revisions=True)`, `delete_paragraph(..., track_revisions=True)`, `set_paragraph_text(..., track_revisions=True)`, `replace_text(..., track_revisions=True)`) verify revision markup and UTC `date` timestamps after reopening; do not remove protection or silently drop tracking.
- `doc.add_image(path, *, width=None, height=None)` accepts non-negative `Length` or integer EMUs (rejecting booleans/negatives with `ValueError`) and leaves `revision` and `word/media/` untouched if the source file cannot be read.
- Missing `w14:paraId` values are allocated deterministically so identical or consecutive commits produce byte-identical `.docx` output, and cloned template rows remap bookmark IDs cleanly.
- Use the full snapshot hash for `expected_content_hash`, not the inspector's abbreviated display. `doc.set_paragraph_text(..., expected_content_hash=...)` raises `CabiError` (`OPENXML_ERROR_STALE_ID`) when stale. Refresh IDs after restructuring or reopening.

### Excel

- Keep a `Worksheet` in its original session. After a deletion, resolve the new sheet explicitly even when its name matches the old one. `sheet.set_cell("A1", None)` clears one cell. In a `sheet.write_range(...)` matrix, `None` leaves that cell alone. Use `sheet.clear("A1:B2")` to clear a rectangle.
- `wb.set_cell()` / `wb.get_cell()` require a single-cell reference and reject multi-cell ranges (e.g., `"A1:B2"`); use `read_range()`, `write_range()`, or `set_cells()` for multi-cell windows.
- `sheet.op:clear_range` clears both values and formulas under `scope="contents"` and prunes orphaned hyperlink relationships under `scope="hyperlinks"`.
- After `sheet.calculate(cells=["B1"])`, check `status` (`"success"` / `"partial"` / `"unknown"`) before consuming `values`. Recalculate after another edit, and report `unsupported` when a function cannot be computed. `sheet.op:calculate` / `ws.calculate()` persists results into `<v>`, populates `values` and `cache_status`, supports `SUMPRODUCT` (array expressions with `--` double negation) and multi-section `TEXT`, and preserves pre-existing cached `<v>` values on `UnsupportedFunction` instead of overwriting them. `inspect_cell(ref).cached_value` returns `{"cached": bool, "stale": bool, "value": str}`.
- Known `0.4.2` boundaries: newly written sheets default to inline strings (`inlineStr`) rather than `xl/sharedStrings.xml`; `manage_notes` `action="update"` updates author/text but does not currently preserve the `visible` flag; `add_data_validation` writes validation rules without running inline `audit=True` in the same call.
- Prefer `wb.snapshot()` / `snap.by_ref()` / `ws.inspect_cell()` / `ws.inspect_layout()` over `read_part_xml()` + `ElementTree` for routine workbook inspection.

- `sheet=1` means the second worksheet, not ID 1. Use `sid = wb.snapshot()[i].sheet_id`, require a positive unique ID, then `wb.set_cells({"B2": 42}, sheet={"sheet_id": sid})`. `wb.cells(sheet=...)`, `wb.get_cells(sheet=...)`, `wb.inspect_cell(ref, sheet=...)`, `wb.inspect_styles(...)`, `wb.inspect_layout(...)`, and `wb.inspect_objects(...)` all accept 0-based index, exact sheet name, or `{"sheet_id": sid}`; `wb.inspect_styles()` with no arguments returns the workbook stylesheet. Any supplied name, position and qualified address must agree. Refresh the snapshot after a move or rename before positional reads.
- Check the actual cell type, formula and saved `<v>` as needed. A recalculation request is not proof that every formula is supported. Do not treat independent write chunks as one transaction.

### PowerPoint

- Shape IDs are slide-local. Equal IDs on two pages are normal. Resolve a unique slide and shape, including grouped children in `snapshot_json()` when necessary. Pass the pair to `deck.op:set_shape_text` (whole-shape replacement, not a formatting-preserving run edit). For a position guard include `slide: {"index": ...}` as well. Omit a stale position rather than treating it as an ID **only after** independently confirming the intended target from a fresh snapshot.
- The guarded session retires deleted identities; that record does not survive closing the session. Never reuse a cached target after reopening or external edits. For imported decks compare the first snapshot with the reopened master/layout assignments; matching names alone do not prove the same layout.
- On `0.2.4+`, Strict OOXML presentations (`conformance="strict"`, `http://purl.oclc.org/ooxml/...`) read, edit, and validate while preserving original Strict relationship URIs and percentage literals (such as `<a:alpha val="50%"/>`).

```python
# deck is an open working copy. 'slide' and 'shape' are confirmed from its current snapshot.
args = {"shape": {"slide_id": slide.slide_id, "shape_id": shape.shape_id},
        "slide": {"index": slide.index}, "text": new_text}
payload = {"expected_version": deck.revision, "atomicity": "all_or_nothing",
           "ops": [{"op": "deck.op:set_shape_text", "args": args}]}
```

## Preview and commit to memory

On a verified runtime, [check_capabilities.py](../scripts/check_capabilities.py) demonstrates the flow on fixtures. Do not use an operation with external side effects in a preview unless its isolation is documented.

```python
from uuid import uuid4

preview = deck.apply(dict(payload, dry_run=True))
if not preview.ok or not preview.dry_run or deck.revision != payload["expected_version"]:
    raise RuntimeError(preview.results())
request = dict(payload, idempotency_key=uuid4().hex)
report = deck.apply(request)
if not report.ok or report.dry_run:
    raise RuntimeError(report.results())
```

A successful preview does not reserve the target or change the file. For an uncertain **apply** receipt, retry only the identical `request` with its original key in the same live session. A replay is a cached receipt, not a new write; its version is historical. Never retry a changed payload under the same key. This guarantee is not a durable file-save retry mechanism.

| Result | Action |
| --- | --- |
| `E_STALE`, `E_CONFLICT` | Stop. Reread the target, compare the original intent, and rebuild the request only if still authorized. |
| `E_AMBIGUOUS_TARGET`, missing slide, shape or sheet | Inspect IDs and scope again. Never fall back to the first name or position. |
| `E_SCHEMA` or unsupported operation | Recheck the loaded schema and parameter types. Do not remove safety guards to obtain success. |
| Partial, rolled back, or restore failure | Check all rows and persisted state. Do not publish. Discard an unusable session and reopen a known-good source. |

## Verify before delivery

Validate in memory when supported. Save only the working copy, reopen it independently and verify the target, untouched neighbors and identities. On `0.4.2`, `open()` uses lazy decompression (checking ZIP directory, security limits, canonical names, expansion ratios, core entry parts, CRC/UTF-8, and rejecting 0-byte non-entry XML parts immediately; non-entry XML baseline inspection stays deferred until first read/write or `validate()`). High-level `Document`/`Workbook`/`Deck` APIs consistently raise `CabiError` (subclass of `OpenXmlError`); direct L2 APIs raise `OpenXmlError`. `validate(validate_mode="new_only")` and `save_and_validate(validate_mode="new_only")` separate `new_error_count` from `preexisting_error_count`. Opened handles track `disk_sha256` and refuse to overwrite externally modified files on `save()`/`commit()`/`save_and_validate()` (`OPENXML_ERROR_CONFLICT`) — do not blindly pass `force=True` without inspecting the external change first. Plain `save_and_validate()` writes **before** validation; to enforce structural schema validation and a read-only business hook (`validator(cand)`) **before** touching the destination file, use `commit(validator=...)`, `save_and_validate(validator=..., pre_commit=True)`, or `save(validator=...)`. Pass `commit(..., raise_on_error=True)` or call `cr.raise_for_status()` so failed commits raise `CabiError` like `open()`/`save()`/`replace_text()`. For cloned slides or parts carrying pre-existing defects, `validate="new_only"` deduplicates inherited errors via `clone_errors="allow_inherited"` (default) or rejects them under `clone_errors="strict"`. Report the actual output path, checks performed, and unverified visual or interoperability risks. Do not overwrite the source as a cleanup step.
