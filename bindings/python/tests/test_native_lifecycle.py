"""Lifecycle, RAII, transactions, savepoints, staging, MVCC views, streaming, and OMML."""

from __future__ import annotations

from pathlib import Path
import zipfile

import pytest

import openxml
from openxml._abi import ERR_ENV_BUSY

FIXTURES = Path(__file__).resolve().parents[3] / "tests" / "fixtures" / "compatibility"


def test_env_busy_and_handle_closed_guards() -> None:
    env = openxml.Env.create()
    doc = env.create_document()
    with pytest.raises(openxml.OpenXmlError) as exc:
        env.close()
    assert exc.value.code == ERR_ENV_BUSY
    doc.close()
    doc.close()  # idempotent
    with pytest.raises(openxml.HandleClosed):
        _ = doc.revision
    env.close()
    env.close()  # idempotent
    with pytest.raises(openxml.HandleClosed):
        env.create_document()


def test_transaction_savepoint_rollback_and_stage_file(tmp_path: Path) -> None:
    base_bytes = (FIXTURES / "baseline.docx").read_bytes()
    out_file = tmp_path / "staged.docx"
    with openxml.Env.create() as env:
        with env.open_zip(base_bytes) as doc:
            orig_rev = doc.revision
            with doc.begin_tx() as tx:
                sp = tx.savepoint()
                tx.write_xml(
                    "word/document.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
                    "<w:body><w:p><w:r><w:t>rolled-back</w:t></w:r></w:p></w:body></w:document>",
                )
                tx.rollback_to(sp)
                with tx.stage(idempotency_key="py-stage-1") as stage:
                    digest = stage.sha256()
                    assert len(digest) == 64
                    receipt = stage.finalize_file(out_file)
                    assert receipt["outcome"] == 1
            assert doc.revision >= orig_rev
            assert out_file.is_file()
            with zipfile.ZipFile(out_file) as zf:
                assert b"rolled-back" not in zf.read("word/document.xml")
        for acct, (used, _) in env.all_budgets().items():
            assert used == 0, f"leak in {acct}: {used}"


def test_mvcc_read_view_and_word_omml_insert() -> None:
    base_bytes = (FIXTURES / "baseline.docx").read_bytes()
    with openxml.Env.create() as env:
        with env.open_zip(base_bytes) as doc:
            with doc.acquire_view() as v0:
                b0 = v0.borrow()
                old_xml = v0.part("word/document.xml")
                tree = openxml.OmmlBuilder(display_mode="DISPLAY").frac("α + β", "2").build()
                doc.exec(
                    "word.math.insert_omml",
                    {"anchor_locator": "p:0", "tree": tree, "insert_position": "AFTER"},
                )
                with doc.acquire_view() as v1:
                    new_xml = v1.part("word/document.xml")
                    assert b"m:f" in new_xml and b"m:f" not in old_xml
                    changes = v1.changes(b0)
                    assert changes["revision"] > changes["base_revision"]
                    assert changes["part_count"] >= 1
                assert v0.part("word/document.xml") == old_xml
        for acct, (used, _) in env.all_budgets().items():
            assert used == 0, f"leak in {acct}: {used}"


def test_streaming_sheet_slide_and_word_readers(tmp_path: Path) -> None:
    xlsx_path = tmp_path / "stream.xlsx"
    with openxml.Env.create() as env:
        with env.open_sheet_stream_writer(xlsx_path) as writer:
            writer.begin_sheet("Data")
            for i in range(25):
                writer.write_row([f"row-{i}", i, i * 1.5, i % 2 == 0])
            writer.end_sheet()
            stats = writer.finish()
            assert stats["rows"] == 25

        with env.open_sheet_stream_reader(xlsx_path, sheet_locator="Data") as reader:
            rows = []
            while (item := reader.next_row()) is not None:
                rows.append(item)
            assert len(rows) == 25
            assert rows[0][1][0] == "row-0"
            assert rows[24][1][1] == 24.0

        with env.open_slide_reader(FIXTURES / "baseline.pptx") as sreader:
            pages = []
            while (page := sreader.next_page()) is not None:
                pages.append(page)
            assert len(pages) >= 1

        with env.open_word_story_reader(FIXTURES / "baseline.docx") as wreader:
            paras = []
            while (p := wreader.next_paragraph()) is not None:
                paras.append(p)
            assert len(paras) >= 1
            assert any("baseline" in p["text"].lower() for p in paras)

        for acct, (used, _) in env.all_budgets().items():
            assert used == 0, f"leak in {acct}: {used}"


def test_kernel_bug_fixes_via_python() -> None:
    import io

    # 1. Self-closing <w:body/> expands cleanly around inserted table.
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as zf:
        zf.writestr(
            "[Content_Types].xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/word/document.xml" '
            'ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            "</Types>",
        )
        zf.writestr(
            "_rels/.rels",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId1" '
            'Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" '
            'Target="word/document.xml"/></Relationships>',
        )
        zf.writestr(
            "word/document.xml",
            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
            '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body/></w:document>',
        )

    with openxml.Env.create() as env:
        with env.open_zip(buf.getvalue()) as doc:
            doc.exec("word.tables.add_table", {"rows": 1, "columns": 1})
            xml = doc.part("word/document.xml").decode("utf-8")
            assert xml.index("<w:body>") < xml.index("<w:tbl") < xml.index("</w:body>")
            assert doc.validate().clean

        # 2. Mixed strict conformance attribute on transitional Word root fails validation.
        bad = io.BytesIO()
        with zipfile.ZipFile(bad, "w") as zf:
            with zipfile.ZipFile(io.BytesIO(buf.getvalue())) as src:
                for name in src.namelist():
                    if name == "word/document.xml":
                        zf.writestr(
                            name,
                            '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                            '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" '
                            'conformance="strict"><w:body><w:p><w:r><w:t>x</w:t></w:r></w:p></w:body></w:document>',
                        )
                    else:
                        zf.writestr(name, src.read(name))
        with env.open_zip(bad.getvalue()) as doc:
            assert doc.validate().total_issues > 0
