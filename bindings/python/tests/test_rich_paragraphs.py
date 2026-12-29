"""Atomic rich paragraph appends and revision-scoped receipts."""

from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import pytest

import openxml
from openxml._backend import SessionBackend
from openxml._native import Transaction


def test_rich_batch_order_and_visibility(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    path = tmp_path / "ordered.docx"
    original = SessionBackend._project_word_text
    projections = 0
    savepoints = 0

    def project(self, view):
        nonlocal projections
        projections += 1
        return original(self, view)

    savepoint = Transaction.savepoint

    def split(self):
        nonlocal savepoints
        savepoints += 1
        return savepoint(self)

    monkeypatch.setattr(SessionBackend, "_project_word_text", project)
    monkeypatch.setattr(Transaction, "savepoint", split)

    def runs(i):
        return [openxml.Run("row "), openxml.Run(str(i), bold=True), openxml.Run(" end")]

    with openxml.Document.create(path) as doc:
        first = doc.add_rich_paragraph(runs(0))
        assert first.id == "00000001"
        assert "".join(r.text for r in first.runs()) == "row 0 end"
        projections = 0
        refs = doc.add_rich_paragraphs(runs(i) for i in range(1, 101))
        assert [r.id for r in refs] == [f"{i:08X}" for i in range(2, 102)]
        assert projections == savepoints == 0
        assert refs[0].runs()[1].bold and refs[-1].runs()[1].text == "100"
        assert doc.add_rich_paragraphs([]) == []
        doc.save()

    with openxml.Document.open(path, read_only=True) as doc:
        assert doc.paragraph(100).id == refs[-1].id
        assert [r.text for r in doc.paragraph(1).runs()] == ["row ", "1", " end"]
    with ZipFile(path) as archive:
        xml = ET.fromstring(archive.read("word/document.xml"))
    ns = {"w": "http://schemas.openxmlformats.org/wordprocessingml/2006/main"}
    paragraphs = xml.findall("w:body/w:p", ns)
    assert len(paragraphs) == 101
    for i, paragraph in enumerate(paragraphs):
        run_nodes = paragraph.findall("w:r", ns)
        assert [r.findtext("w:t", namespaces=ns) for r in run_nodes] == ["row ", str(i), " end"]
        assert run_nodes[1].find("w:rPr/w:b", ns) is not None


def test_failed_append_does_not_advance_ids(tmp_path: Path) -> None:
    with openxml.Document.create(tmp_path / "atomic.docx") as doc:
        doc.add_paragraph("before")
        rev = doc.revision
        with pytest.raises(ValueError):
            doc.add_rich_paragraphs([[openxml.Run("would append")], []])
        report = doc.apply({"atomicity": "all_or_nothing", "ops": [
            {"op": "word.op:add_paragraph", "args": {"text": "rollback"}},
            {"op": "word.op:add_paragraph", "args": {"text": "bad", "runs": [{"text": "invalid"}]}},
        ]})
        assert not report.ok
        assert doc.revision == rev
        assert [p.text for p in doc.paragraphs()] == ["before"]
        after_ref = doc.add_rich_paragraph([openxml.Run("after")])
        assert after_ref.id == "00000002"
        assert after_ref.id == doc.paragraph(1).id
        doc.add_heading("heading")
        new = doc.add_rich_paragraphs([[openxml.Run("after heading")]])
        assert new[0].id == doc.paragraph(3).id
