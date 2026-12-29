"""Verify the staged SDK output without calling the kernel."""
from io import BytesIO
from pathlib import Path
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

fixture = Path(__file__).resolve().parents[3] / "tests/fixtures/word_fields_split_cells.docx"
main = "word/document.xml"
with ZipFile(fixture) as before, ZipFile(BytesIO(sys.stdin.buffer.read())) as after:
    assert after.testzip() is None
    assert sorted(before.namelist()) == sorted(after.namelist())
    for path in before.namelist():
        if path != main:
            assert before.read(path) == after.read(path), path
    root = ET.fromstring(after.read(main))
    word = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"
    math = "{http://schemas.openxmlformats.org/officeDocument/2006/math}"
    text = [item.text for item in root.iter(word + "t")]
    assert text.count("保密范围 🌏") == 1 and "Confidentiality Scope" not in text
    assert root.findtext(f".//{math}f/{math}num//{math}t") == "分子𝑥"
    assert root.findtext(f".//{math}f/{math}den//{math}t") == "2"
    assert root.find(f".//{word}bookmarkStart").get(word + "name") == "_RefClauseA"
