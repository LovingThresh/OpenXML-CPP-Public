"""Check domain edits through the in-tree v4 binding. Use --benchmark for full-sized inputs."""
import argparse
import json
import os
from pathlib import Path
import statistics
import sys
import time
import xml.etree.ElementTree as ET
import zipfile

from flat_opc import read_zip
from sheet_chart_formula import sample_xlsx
from vectors import make
from word_text import MAIN, PID, SPACE, W, source

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "tests/fixtures/compatibility"
sys.path.insert(0, str(ROOT / "bindings/python"))
PRES = "ppt/presentation.xml"
RELS = "ppt/_rels/presentation.xml.rels"
CT = "[Content_Types].xml"
RID = "{http://schemas.openxmlformats.org/officeDocument/2006/relationships}id"


def package(parts):
    return make(parts.items(), compression=zipfile.ZIP_STORED)


def word(body):
    return package(read_zip(source(body)))


def run(text, props=""):
    return f"<x:r>{props}<x:t>{text}</x:t></x:r>"


def text_nodes(xml):
    return [t.text or "" for t in xml.iter(W + "t")]


def reject(doc, action, code):
    from openxml import OpenXmlError
    before = doc.revision
    try:
        action()
    except OpenXmlError as exc:
        assert exc.code == code, (exc, code)
    else:
        raise AssertionError("expected command to fail")
    assert doc.revision == before


def word_cases(env, measure, large):
    n = 5000 if large else 8

    def field(instr):
        return (f'<x:r><x:fldChar x:fldCharType="begin"/></x:r><x:r><x:instrText> {instr} </x:instrText></x:r>'
                '<x:r><x:fldChar x:fldCharType="separate"/></x:r>' + run("?") +
                '<x:r><x:fldChar x:fldCharType="end"/></x:r>')

    bookmarks = ''.join(f'<x:p><x:bookmarkStart x:id="{i}" x:name="B{i}"/>{run(str(i))}'
                        f'<x:bookmarkEnd x:id="{i}"/></x:p>' for i in range(n))
    ids = [f"Item{i}" if i < n // 2 else f"item{i - n // 2}" for i in range(n)]
    fields = ''.join(f'<x:p>{field(f"REF b{i}")}{field("SEQ " + ids[i])}</x:p>' for i in range(n))

    def evaluate(doc):
        assert doc.exec("word.update_field", dict(field_id="all", evaluate=True)).changed == 2 * n

    saved = measure("fields", word(bookmarks + fields), evaluate)
    actual = text_nodes(ET.fromstring(saved[MAIN]))[n:]
    assert actual == [v for i in range(n) for v in (str(i), str(1 + i // (n // 2)))]
    with env.open_zip(word("<x:p>" + field("SEQ x") + field("SEQ X") + "</x:p>")) as doc:
        with doc.acquire_view() as old:
            initial = old.query("word.list_fields")
            assert doc.query("word.list_fields") == initial
            assert doc.exec("word.update_field", dict(field_id="all", evaluate=True)).changed == 2
            assert initial != doc.query("word.list_fields")
            assert old.query("word.list_fields") == initial
            assert doc.exec("word.update_field", dict(field_id="all", evaluate=True)).changed == 0

    n = 10000 if large else 400
    for indexed in (False, True):
        args = dict(old="甲", replacement=" &<乙😀> ", expected_count=n)
        if indexed:
            args["block_id"] = "p:0"
        # The paragraph sidecar is built for documents >= 8 KiB with at
        # least 16 paragraphs. Empty siblings exercise the offset repair.
        siblings = "".join(f'<x:p q:paraId="{i:08X}"/>' for i in range(2, 18)) if indexed else ""
        data = word('<x:p q:paraId="10000001">' + run("甲") * n + "</x:p>" + siblings)
        saved = measure("indexed" if indexed else "tokens", data, lambda d: d.exec("word.replace_text", args))
        xml = ET.fromstring(saved[MAIN])
        assert xml.find(".//" + W + "p").get(PID) == "10000001"
        assert "".join(text_nodes(xml)) == args["replacement"] * n
        if indexed:
            assert [p.get(PID) for p in xml.iter(W + "p")][1:] == [f"{i:08X}" for i in range(2, 18)]
        assert all(t.get(SPACE) == "preserve" for t in xml.iter(W + "t") if t.text and t.text.startswith(" "))

    for props in ("", "<x:rPr><x:b/></x:rPr>"):
        for repl in ("短", "😀汉字abc"):
            data = word("<x:p>" + (run("a甲") + run("乙b", props)) * 3 + "</x:p>")
            with env.open_zip(data) as doc:
                doc.exec("word.replace_text", dict(old="甲乙", replacement=repl, expected_count=3))
                xml = ET.fromstring(read_zip(doc.save_zip())[MAIN])
                assert "".join(text_nodes(xml)) == ("a" + repl + "b") * 3
                assert len(list(xml.iter(W + "b"))) == (3 if props else 0)

    styled = run("A") + run("甲", "<x:rPr><x:b/></x:rPr>") + run("B")
    with env.open_zip(word("<x:p>" + styled * 2 + "</x:p>")) as doc:
        doc.exec("word.replace_text", dict(old="A甲B", replacement="甲😀乙", expected_count=2))
        xml = ET.fromstring(read_zip(doc.save_zip())[MAIN])
        assert text_nodes(xml) == ["甲", "😀", "乙"] * 2
        assert [r.find(W + "t").text for r in xml.iter(W + "r") if r.find(".//" + W + "b") is not None] == ["😀"] * 2

    def row(a, b):
        return "<x:tr>" + "".join('<x:tc><x:tcPr><x:tcW x:w="3600" x:type="dxa"/></x:tcPr>'
                                  f'<x:p>{run(v)}</x:p></x:tc>' for v in (a, b)) + "</x:tr>"

    def table(rows):
        return word('<x:tbl><x:tblGrid><x:gridCol x:w="3600"/><x:gridCol x:w="3600"/></x:tblGrid>'
                    + rows + '</x:tbl>')

    n = 500 if large else 4
    cells = [dict(row=i, col=j, text=f"{i}&<{j}>") for i in range(n) for j in (0, 1)]
    saved = measure("cells", table(row("A", "B") * n),
                    lambda d: d.exec("word.update_table_cells", dict(table_id="table:0", cells=cells)))
    xml = ET.fromstring(saved[MAIN])
    assert text_nodes(xml) == [c["text"] for c in cells]
    assert [t.get(W + "w") for t in xml.iter(W + "tcW")] == ["3600"] * len(cells)

    rows = [dict(line=f"A&{i}", amount=str(i)) for i in range(n * 2)]
    saved = measure("template", table(row("{{#rows}}{{line}}", "{{amount}}{{/rows}}")),
                    lambda d: d.exec("word.fill_template", dict(data={}, tables=dict(rows=rows))))
    assert text_nodes(ET.fromstring(saved[MAIN])) == [v for r in rows for v in r.values()]


def sheet_cases(env, measure, large):
    data = (FIXTURES / "baseline.xlsx").read_bytes()
    parts = read_zip(data)
    n = 5000 if large else 16
    styles = "xl/styles.xml"
    formats = ''.join(f'<numFmt numFmtId="{164+i}" formatCode="0.00&quot;v{i}&quot;"/>' for i in range(n))
    xfs = ''.join(f'<xf numFmtId="{164+i}" fontId="0" fillId="0" borderId="0" xfId="0" applyNumberFormat="1"/>'
                  for i in range(n))
    parts[styles] = (f'<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
                     f'<numFmts count="{n}">{formats}</numFmts><fonts count="1"><font><sz val="10"/></font></fonts>'
                     '<fills count="1"><fill><patternFill patternType="none"/></fill></fills>'
                     '<borders count="1"><border/></borders><cellStyleXfs count="1"><xf/></cellStyleXfs>'
                     f'<cellXfs count="{n}">{xfs}</cellXfs></styleSheet>').encode()
    args = dict(source_sheet_locator="Baseline", source_data=package(parts), new_name="Copied")
    saved = measure("merge", data, lambda d: d.exec("sheet.copy_sheet", args))
    xml = ET.fromstring(saved[styles])
    codes = {x.get("numFmtId"): x.get("formatCode") for x in xml.find("{*}numFmts")}
    actual = [codes.get(x.get("numFmtId")) for x in xml.find("{*}cellXfs")]
    assert actual[-n:] == [f'0.00"v{i}"' for i in range(n)]

    sheet1 = "xl/worksheets/sheet1.xml"
    records = ''.join(f'<row r="{i+1}"><c r="A{i+1}" s="{i}"><v>{i}</v></c></row>' for i in range(n))
    parts[sheet1] = ('<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
                     f'<sheetData>{records}</sheetData></worksheet>').encode()
    style = dict(sheet_locator="Baseline", range=f"A1:A{n}", style=dict(font=dict(bold=True)))
    saved = measure("styles", package(parts), lambda d: d.exec("sheet.set_style", style))
    xml = ET.fromstring(saved[styles])
    styles_used = [int(c.get("s")) for c in ET.fromstring(saved[sheet1]).iterfind(".//{*}c")]
    xfs = xml.find("{*}cellXfs")
    assert [int(xfs[i].get("numFmtId")) for i in styles_used] == list(range(164, 164 + n))
    fonts = {int(xfs[i].get("fontId")) for i in styles_used}
    assert len(fonts) == 1 and xml.find("{*}fonts")[fonts.pop()].find("{*}b") is not None

    def read(doc, sheet):
        return doc.query("sheet.read_range", dict(sheet_locator=sheet, range="A1"))["rows"]

    with env.open_zip(data) as doc:
        with doc.acquire_view() as old:
            first = read(old, "Baseline")
            doc.exec("sheet.rename_sheet", dict(sheet_locator="Baseline", new_name="New"))
            assert read(doc, "New") == first and read(old, "Baseline") == first
            reject(doc, lambda: read(doc, "Baseline"), 2001)
            doc.exec("sheet.add_sheet", dict(name="Temp"))
            read(doc, "Temp")
            doc.exec("sheet.delete_sheet", dict(sheet_locator="Temp"))
            reject(doc, lambda: read(doc, "Temp"), 2001)
            with doc.begin_tx() as tx:
                doc.exec("sheet.rename_sheet", dict(sheet_locator="New", new_name="Transient"), tx=tx)
                doc.exec("sheet.set_style", dict(sheet_locator="Transient", range="A1", style=dict(font=dict(bold=True))), tx=tx)
                tx.rollback()
            assert read(doc, "New") == first
            with env.open_zip(doc.save_zip()) as reopened:
                assert read(reopened, "New") == first

    charts, series = (10, 20) if large else (2, 3)

    def refs(col):
        categories = "Summary!$A$2:$A$5" if col == "C" else "Summary!$B$2:$B$5"
        return [dict(name=f"S{i}", categories=categories, values=f"Summary!${col}$2:${col}$5")
                for i in range(series)]

    with env.open_zip(sample_xlsx()) as doc:
        for i in range(49 if large else 2):
            doc.exec("sheet.add_sheet", dict(name=f"Other{i}" if i else "O'Brien"))
        for i in range(charts):
            doc.exec("sheet.add_chart", dict(sheet_locator="Summary", chart_type="column", series=refs("C")))
        data = doc.save_zip()

    def update(doc):
        for i in range(charts):
            doc.exec("sheet.update_chart_data", dict(sheet_locator="Summary", chart_locator=f"Chart {i+1}",
                                                     series=refs("D")))

    saved = measure("charts", data, update)
    for i in range(charts):
        xml = ET.fromstring(saved[f"xl/charts/chart{i+1}.xml"])
        labels = xml.findall(".//{*}cat/{*}strRef/{*}strCache")
        assert len(labels) == series
        for cache in labels:
            assert [p.text for p in cache.findall("{*}pt/{*}v")] == ["East", "West", "East", "North"]
        caches = xml.findall(".//{*}val/{*}numRef/{*}numCache")
        assert len(caches) == series
        for cache in caches:
            assert [p.text for p in cache.findall("{*}pt/{*}v")] == ["42", "65", "96", "130"]

    # Overlapping ranges, a quoted sheet name and a sparse gap.
    mixed = read_zip(data)
    mixed["xl/worksheets/sheet2.xml"] = read_zip(sample_xlsx())[sheet1]
    series_args = refs("D")
    series_args[0].update(categories="'O''Brien'!$A$2:$A$4", values="'O''Brien'!$C$2:$C$4")
    series_args[1].update(categories="'O''Brien'!$A$3:$A$5", values="'O''Brien'!$C$3:$C$5")
    series_args[2].update(categories="Summary!$A$5:$A$7", values="Summary!$C$5:$C$7")
    with env.open_zip(package(mixed)) as doc:
        doc.exec("sheet.update_chart_data", dict(sheet_locator="Summary", chart_locator="Chart 1", series=series_args))
        xml = ET.fromstring(read_zip(doc.save_zip())["xl/charts/chart1.xml"])
        items = xml.findall(".//{*}ser")

        def points(item, tag):
            return [p.text for p in item.findall(f"{{*}}{tag}/{{*}}*/{{*}}*/{{*}}pt/{{*}}v")]

        assert points(items[0], "val") == ["120", "180", "240"]
        assert points(items[1], "val") == ["180", "240", "310"]
        assert points(items[1], "cat") == ["Q2", "Q3", "Q4"]
        assert not points(items[2], "val")


def deck_cases(env, measure, large, individual):
    original = (FIXTURES / "baseline.pptx").read_bytes()
    count = 500 if large else 5

    def append(doc):
        before = doc.revision
        if individual:
            for _ in range(count):
                doc.exec("deck.add_slide")
            assert doc.revision == before + count
        else:
            receipt = doc.exec("deck.add_slide", dict(position=dict(count=count)))
            assert receipt.changed == count and doc.revision == before + 1

    saved = measure("slides", original, append)
    slides = ET.fromstring(saved[PRES]).find("{*}sldIdLst")
    assert len(slides) == len({s.get("id") for s in slides}) == count + 2
    targets = {r.get("Id"): r.get("Target") for r in ET.fromstring(saved[RELS])}
    overrides = [o.get("PartName") for o in ET.fromstring(saved[CT]).findall("{*}Override")]
    assert len(overrides) == len(set(overrides))
    assert len({targets[s.get(RID)] for s in slides}) == count + 2
    for s in slides:
        path = "ppt/" + targets[s.get(RID)]
        assert "/" + path in overrides and path in saved
        rels = ET.fromstring(saved["ppt/slides/_rels/" + Path(path).name + ".rels"])
        assert any(r.get("Type").endswith("/slideLayout") for r in rels)

    if not individual:
        import openxml
        with openxml.Env.create(library_path=env.library_path, limits=dict(staging=256 * 1024)) as tight:
            with tight.open_zip(original) as doc:
                reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=1000))), 3001)
                assert read_zip(doc.save_zip()) == read_zip(original)
            assert all(used == 0 for used, _ in tight.all_budgets().values())
        with env.open_zip(original) as doc:
            with env.cancel_token() as cancel:
                cancel.request()
                reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=2)), cancel=cancel), 4001)
            reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=2, index=4))), 2001)
            reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=2), after=0)), 1001)
            for bad in (0, -1, 1.5, "1"):
                reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=bad))), 1001)
            reject(doc, lambda: doc.exec("deck.add_slide", dict(position=dict(count=2**32 - 1))), 3005)
            with doc.begin_tx() as tx:
                doc.exec("deck.add_slide", dict(position=dict(count=3)), tx=tx)
                tx.rollback()
            assert read_zip(doc.save_zip())[PRES] == read_zip(original)[PRES]
            doc.exec("deck.add_slide", dict(position=dict(index=1, count=2)))
            ids = ET.fromstring(read_zip(doc.save_zip())[PRES]).find("{*}sldIdLst")
            assert [s.get("id") for s in ids] == ["256", "258", "259", "257"]

    pages, shapes = (100, 50) if large else (3, 6)
    # Build the shape fixture independently of the size of the append case.
    with env.open_zip(original) as doc:
        if individual:
            for _ in range(pages - 2):
                doc.exec("deck.add_slide")
        else:
            doc.exec("deck.add_slide", dict(position=dict(count=pages - 2)))
        parts = read_zip(doc.save_zip())
    base = parts["ppt/slides/slide3.xml"].decode()
    for i in range(pages):
        body = ""
        for j in range(shapes):
            k = 2 + i * shapes + j
            body += (f'<p:sp><p:nvSpPr><p:cNvPr id="{k}" name="S{k}"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr>'
                     '<p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Before</a:t></a:r></a:p>'
                     '</p:txBody></p:sp>')
        parts[f"ppt/slides/slide{i+1}.xml"] = base.replace("</p:spTree>", body + "</p:spTree>").encode()

    def edit(doc):
        doc.exec("deck.set_shape_text", dict(shape_locator=str(pages * shapes + 1), text="Updated"))
        for i in range(0, pages, max(1, pages // 10)):
            doc.exec("deck.add_shape", dict(slide_locator=f"slide:{i}", preset="rect", name=f"Rect{i}",
                     bounds=dict(left_emu=0, top_emu=0, width_emu=360000, height_emu=360000)))
            doc.exec("deck.delete_shape", dict(shape_locator=f"slide_id:{256+i},shape:{2 + i * shapes}"))

    output = measure("shapes", package(parts), edit)
    assert b"Updated" in output[f"ppt/slides/slide{pages}.xml"]
    for i in range(0, pages, max(1, pages // 10)):
        slide = ET.fromstring(output[f"ppt/slides/slide{i+1}.xml"])
        assert len(slide.findall(".//{*}sp")) == shapes
        names = [s.get("name") for s in slide.findall(".//{*}cNvPr")]
        assert f"Rect{i}" in names and f"S{2 + i * shapes}" not in names
    path = "ppt/slides/slide1.xml"
    numeric = dict(parts)
    numeric[path] = parts[path].replace(b'id="2" name="S2"', b'id="&#57;&#57;&#57;&#57;&#57;" name="Encoded"')
    with env.open_zip(package(numeric)) as doc:
        doc.exec("deck.set_shape_text", dict(shape_locator="99999", text="Found"))
        assert b"Found" in read_zip(doc.save_zip())[path]
    parts[path] = parts[path].replace(b'id="3"', b'id="2"')
    with env.open_zip(package(parts)) as doc:
        reject(doc, lambda: doc.exec("deck.delete_shape", dict(shape_locator="slide:0,shape:2")), 2005)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--benchmark", action="store_true")
    parser.add_argument("--individual", action="store_true", help="use pre-batch slide commands for comparison")
    parser.add_argument("--rounds", type=int, default=1)
    parser.add_argument("--only", choices=["word", "sheet", "deck"])
    args = parser.parse_args()
    os.environ["OPENXML_LIBRARY"] = str(args.library.resolve())
    import openxml
    print(openxml.__file__, openxml.library_path(), flush=True)
    if args.rounds < 1:
        parser.error("--rounds must be positive")
    with openxml.Env.create(library_path=args.library.resolve()) as env:
        def measure(name, data, command):
            times = []
            for _ in range(args.rounds):
                with env.open_zip(data) as doc:
                    start = time.process_time_ns()
                    command(doc)
                    times.append(round((time.process_time_ns() - start) / 1e6, 3))
                    assert not doc.validate().introduced_issues
                    saved = doc.save_zip()
                with env.open_zip(saved) as reopened:
                    assert not reopened.validate().introduced_issues
            print(json.dumps(dict(case=name, cpu_ms=times, median_ms=statistics.median(times))), flush=True)
            return read_zip(saved)

        if args.only in (None, "word"):
            word_cases(env, measure, args.benchmark)
        if args.only in (None, "sheet"):
            sheet_cases(env, measure, args.benchmark)
        if args.only in (None, "deck"):
            deck_cases(env, measure, args.benchmark, args.individual)
        assert all(used == 0 for used, _ in env.all_budgets().values()), env.all_budgets()


if __name__ == "__main__":
    main()
