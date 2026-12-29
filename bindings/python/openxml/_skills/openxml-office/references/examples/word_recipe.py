"""Golden Word (.docx) workflow: copy, hash guard, tracked edit, L3 format + comment, validate."""

from __future__ import annotations

import tempfile
from pathlib import Path

import openxml


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        template = root / "template.docx"
        output = root / "reviewed.docx"

        # 1. Seed a template document (use existing template.docx in real tasks)
        with openxml.Document.create(template) as doc:
            doc.add_heading("Service Agreement", 1)
            doc.add_paragraph("Payment terms: 45 days net from invoice.")
            assert doc.save_and_validate().ok

        # 2. Preserve template parts byte-for-byte via SessionBase.copy()
        with openxml.Document.copy(template, output) as doc:
            target = doc.find("Payment terms")[0]  # Unit(id, kind, text, stable_id, ...)

            # 3. Untracked whole-paragraph rewrite with hash guard (returns None; raises on failure)
            doc.add_paragraph("Prepared by Legal Review Team.")
            review_unit = doc.find("Legal Review Team")[0]
            doc.set_paragraph_text(
                review_unit.id,
                "Approved by Legal Review Team.",
                expected_content_hash=review_unit.content_hash,
            )

            # 4. Enable w:trackRevisions flag in settings.xml and replace template clause text
            doc.set_revisions(True)
            changed = doc.replace_text("45 days net", "30 days net", track_revisions=True, author="LegalBot")
            assert changed == 1, f"expected 1 replacement, got {changed}"

            # 5. Atomic L3 batch: dry_run preflight first, then commit format + comment
            batch = {
                "atomicity": "all_or_nothing",
                "ops": [
                    {
                        "op": "word.op:format_text_range",
                        "args": {
                            "text_occurrence": {"text": "Approved by Legal Review Team.", "occurrence": 1},
                            "format": {"bold": True, "color": "#1F4E79"},
                        },
                    },
                    {
                        "op": "word.op:add_comment",
                        "args": {
                            "block_id": target.id,
                            "author": "LegalBot",
                            "text": "Aligned with updated vendor policy.",
                        },
                    },
                ],
            }
            preflight = doc.apply({"dry_run": True, **batch})
            assert preflight.ok, preflight.results()

            committed = doc.apply(batch)
            if not committed.ok:
                raise RuntimeError(committed.results())

            # 6. Native PAGE/NUMPAGES fields in header/footer
            doc.set_header(text="Service Agreement", page_number=True, total_pages=True)

            # 7. Context exit only closes handle -> must call save_and_validate() explicitly
            val = doc.save_and_validate()
            assert val.ok, [str(e) for e in val.errors]
            print(f"WORD_OK units={len(doc.snapshot())} valid={val.ok}")


if __name__ == "__main__":
    main()
