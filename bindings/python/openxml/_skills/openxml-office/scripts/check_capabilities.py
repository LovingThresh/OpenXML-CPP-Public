"""Check the active openxml binding + native runtime with disposable fixtures only."""
from __future__ import annotations

import base64
import inspect
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import openxml


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def check_paragraph_replace(path):
    if not hasattr(openxml.Document, "paragraph") or not hasattr(openxml, "Run"):
        return False
    with openxml.Document.create(path) as doc:
        doc.add_paragraph("red red")
        target = doc.add_rich_paragraph([openxml.Run("red red", bold=True)])
        if "occurrence" not in inspect.signature(target.replace_text).parameters:
            return False
        if target.replace_text("red", "green", occurrence=2) != 1:
            return False
        doc.save()
    with openxml.Document.open(path, read_only=True) as doc:
        runs = doc.paragraph(1).runs()
        return ([p.text for p in doc.paragraphs()] == ["red red", "red green"]
                and "".join(r.text for r in runs if r.bold) == "red green")


def check_worksheet_identity(path):
    if not hasattr(openxml.Workbook, "sheet_by_id"):
        return False
    with openxml.Workbook.create(path) as book:
        book.sheet(0).set_cell("A1", 17)
        target = book.add_sheet("Quote", index=0)
        sid = target.sheet_id
        target.move(1)
        target.rename("Revised")
        target.set_cell("A1", 23)
        book.save()
    with openxml.Workbook.open(path, read_only=True) as book:
        sheet = book.sheet_by_id(sid)
        return (sheet.index == 1 and sheet.name == "Revised"
                and sheet.read_range("A1") == [[23]] and book.sheet(0).read_range("A1") == [[17]])


def check_deck_slide_and_table_refs(path):
    if not all(hasattr(openxml, name) for name in ("Bounds", "SlideRef", "SlideSnapshot", "ShapeRef", "SlideTableRef")):
        return False
    bounds = openxml.Bounds(openxml.Inches(1), openxml.Inches(1), openxml.Inches(4), openxml.Inches(1))
    with openxml.Deck.create(path) as deck:
        s0 = deck.slide(0)
        box = s0.add_text_box("Acme hello", bounds=bounds, name="Lead")
        tbl = s0.add_table([["Col1", "Col2"], ["A", "1"]], bounds=bounds, header=True)
        tbl.format_header(fill="#1F4E79", color="#FFFFFF")
        tbl.align_column(1, "right")
        if box.replace_text("Acme", "Contoso", expected_count=1) != 1:
            return False
        with_tbl = s0.text(include_tables=True).splitlines()
        without_tbl = s0.text(include_tables=False)
        deck.save()
    return with_tbl == ["Contoso hello", "Col1", "Col2", "A", "1"] and without_tbl == "Contoso hello"


def probe(directory):
    features = {}
    with openxml.Document.create(directory / "probe.docx") as doc:
        doc.add_paragraph("red red")
        features["word_second_match"] = False
        if "occurrence" in inspect.signature(doc.replace_text).parameters:
            count = doc.replace_text("red", "green", occurrence=2)
            features["word_second_match"] = count == 1 and "red green" in doc.text()
        features["word_inspect_and_numbering"] = False
        features["package_part_xml"] = False
        inspect_ready = False
        if hasattr(doc, "inspect_numbering") and hasattr(doc, "set_numbering") and hasattr(doc, "inspect_styles"):
            doc.add_list(["First", "Second"], numbered=True)
            items = [u for u in doc.snapshot() if "list" in u.metadata]
            if len(items) == 2:
                doc.set_numbering(items[1], suppress_numbering=True)
                num_info = doc.inspect_numbering()
                doc.save()
                inspect_ready = num_info.get("total_numbered") == 1
        if hasattr(doc, "list_parts") and hasattr(doc, "read_part_xml"):
            parts = doc.list_parts(prefix="/word/")
            xml = doc.read_part_xml("/word/document.xml")
            features["package_part_xml"] = (
                any((p.get("part_uri") or p.get("uri")) == "/word/document.xml" for p in parts)
                and "<w:document" in xml
            )
    if inspect_ready:
        with openxml.Document.open(directory / "probe.docx", read_only=True) as ro:
            ro_num = ro.inspect_numbering()
            ro_secs = ro.sections()
            features["word_inspect_and_numbering"] = (
                ro_num.get("total_numbered") == 1
                and len(ro_secs) >= 1
                and bool(ro.inspect_styles(resolve="effective").get("styles"))
            )
    with openxml.Workbook.create(directory / "probe.xlsx") as wb:
        sid = getattr(wb.snapshot()[0], "sheet_id", None)
        features["sheet_id_write"] = False
        if isinstance(sid, int) and sid > 0:
            wb.set_cells({"B2": 42}, sheet={"sheet_id": sid})
            wb.set_formulas({"B3": "B2*2"}, sheet={"sheet_id": sid})
            c_one = wb.inspect_cell("B3", sheet={"sheet_id": sid})
            c_map = wb.cells(sheet={"sheet_id": sid}).get("B3")
            formula_contract_ok = (
                c_one is not None
                and c_map is not None
                and c_one.formula == "=B2*2"
                and c_map.formula == "=B2*2"
                and c_one.cached_value == c_map.cached_value
            )
            features["sheet_id_write"] = wb.inspect_cell("B2").number == 42 and formula_contract_ok
        features["sheet_inspect_styles_layout"] = (
            hasattr(wb, "inspect_stylesheet")
            and hasattr(wb, "inspect_layout")
            and hasattr(wb, "inspect_objects")
            and hasattr(wb, "sheets")
            and bool(wb.sheets())
            and bool(wb.inspect_stylesheet().get("cell_xfs"))
            and "cols" in wb.inspect_layout(0)
        )
    with openxml.Deck.create(directory / "probe.pptx") as deck:
        bounds = openxml.Bounds(openxml.Inches(1), openxml.Inches(1), openxml.Inches(4), openxml.Inches(1))
        deck.slide(0).add_text_box("original", bounds=bounds)
        deck.slide(0).duplicate()
        a, b = deck.snapshot()
        require(a.slide_id != b.slide_id and a.shapes[0].shape_id == b.shapes[0].shape_id,
                "The fixture must have two slides sharing a local shape ID")
        target = {"slide_id": b.slide_id, "shape_id": b.shapes[0].shape_id}
        op = {"op": "deck.op:set_shape_text", "args": {"shape": target, "text": "edited"}}
        before = deck.snapshot()
        rev = deck.revision
        conflict = {"op": op["op"], "args": dict(op["args"], slide={"index": a.index})}
        result = deck.apply({"ops": [conflict]})
        features["deck_conflict_guard"] = (not result.ok and bool(result.results()) and
            result.results()[0]["error_code"] == "E_CONFLICT" and deck.snapshot() == before and deck.revision == rev)
        features["preview_and_replay"] = False
        if features["deck_conflict_guard"] and hasattr(openxml.Report, "replayed") and hasattr(openxml.Report, "dry_run"):
            payload = {"expected_version": rev, "atomicity": "all_or_nothing", "ops": [op]}
            preview = deck.apply(dict(payload, dry_run=True))
            require(preview.ok and preview.dry_run and deck.snapshot() == before and deck.revision == rev,
                    "Preview did not preserve state")
            request = dict(payload, idempotency_key="probe-change")
            write = deck.apply(request)
            require(write.ok and not write.replayed and not write.dry_run, "Write failed")
            after = deck.revision
            retry = deck.apply(request)
            features["preview_and_replay"] = (retry.ok and retry.replayed and deck.revision == after and
                                                 [s.text for s in deck.snapshot()] == ["original", "edited"])
    features["pre_commit_validator"] = False
    hook_path = directory / "pre_commit_probe.xlsx"
    with openxml.Workbook.create(hook_path) as wb_hook:
        wb_hook.set_cells({"A1": "Amount", "A2": -5}, sheet=0)
        if hasattr(wb_hook, "commit"):
            rejected = wb_hook.commit(
                validator=lambda cand: ["negative"] if (cand.cells(sheet=0)["A2"].number or 0) < 0 else None
            )
            if (not rejected.ok and not rejected.committed and rejected.stage == "business_validate"
                    and not hook_path.exists()):
                wb_hook.set_cell("A2", 15, sheet=0)
                accepted = wb_hook.commit(
                    validator=lambda cand: ["negative"] if (cand.cells(sheet=0)["A2"].number or 0) < 0 else None
                )
                features["pre_commit_validator"] = bool(accepted.ok and accepted.committed and hook_path.exists())
    features["word_fields_and_split"] = False
    with openxml.Document.create(directory / "fields_probe.docx") as fdoc:
        ins = fdoc.apply({"ops": [{"op": "word.op:add_paragraph", "args": {"text": "Alpha\nBeta"}}]})
        fdoc.add_table([["H1", "H2"], ["v1", "v2"]])
        if (ins.ok and hasattr(fdoc, "fields") and hasattr(fdoc, "split_paragraph")
                and hasattr(fdoc, "table_paragraphs")):
            u0 = next((u for u in fdoc.snapshot() if "Alpha" in u.text), None)
            if u0 is not None:
                fdoc.split_paragraph(u0.id, break_index=0)
                tp = fdoc.table_paragraphs(0)
                fl = fdoc.fields()
                features["word_fields_and_split"] = (
                    isinstance(fl, list) and isinstance(tp, list)
                    and len(tp) >= 4
                )
    features["deck_inspect"] = False
    with openxml.Deck.create(directory / "deck_inspect_probe.pptx") as d0:
        d0.slide(0).add_text_box(
            "ProbeBox",
            bounds=openxml.Bounds(openxml.Cm(1), openxml.Cm(1), openxml.Cm(4), openxml.Cm(1)),
        )
        d0.save()
    with openxml.Deck.open(directory / "deck_inspect_probe.pptx", read_only=True) as dro:
        if hasattr(dro, "inspect_theme") and hasattr(dro, "layouts") and hasattr(dro, "inspect_slide"):
            sl0 = dro.inspect_slide(0)
            sh0 = dro.snapshot()[0].shapes[0]
            features["deck_inspect"] = (
                bool(dro.inspect_theme().get("theme"))
                and isinstance(dro.layouts(), list)
                and bool(sl0.get("shapes"))
                and hasattr(sh0, "style")
                and bool(sh0.style())
            )
    features["compose_and_report_ergonomics"] = False
    with openxml.Workbook.create(directory / "ergo_probe.xlsx") as wbe:
        rep_ok = wbe.apply({"ops": [{"op": "sheet.op:set_cells", "args": {"sheet": 0, "range": "A1", "values": [[10]]}}]})
        rep_bad = wbe.apply(
            {"ops": [{"op": "sheet.op:set_number_format", "args": {"range": "Sheet1!A1", "format": "0.00"}}]}
        )
        features["compose_and_report_ergonomics"] = (
            hasattr(openxml, "compose")
            and hasattr(openxml, "export_bundle")
            and hasattr(rep_ok, "errors")
            and hasattr(rep_ok, "to_dict")
            and rep_ok.errors == []
            and rep_ok.to_dict().get("status") == "ok"
            and (not rep_bad.ok)
            and bool(rep_bad.errors)
            and rep_bad.errors[0].get("code") == "E_SCHEMA"
        )
    features["word_tracked_paragraphs_and_image"] = False
    tracked_path = directory / "tracked_img_probe.docx"
    png_path = directory / "pixel.png"
    png_bytes = base64.b64decode(
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII="
    )
    with openxml.Document.create(tracked_path) as tdoc:
        tdoc.add_paragraphs(["left", "old", "right"])
        left, old, _right = tdoc.snapshot()
        tdoc.insert_paragraph("new", after=left.id, track_revisions=True)
        tdoc.delete_paragraph(old.id, track_revisions=True)
        rev_before_miss = tdoc.revision
        miss_raised = False
        try:
            tdoc.add_image(directory / "missing.png")
        except openxml.CabiError:
            miss_raised = True
        miss_unchanged = miss_raised and tdoc.revision == rev_before_miss
        bad_dim_rejected = False
        try:
            tdoc.add_image(png_path, width=-1)
        except ValueError:
            bad_dim_rejected = True
        png_path.write_bytes(png_bytes)
        tdoc.add_image(png_path, width=openxml.Length(120000), height=90000)
        tdoc.save()
    if miss_unchanged and bad_dim_rejected:
        with ZipFile(tracked_path) as zf:
            media_names = [n for n in zf.namelist() if n.startswith("word/media/")]
            media_ok = len(media_names) == 1 and zf.read(media_names[0]) == png_bytes
        with openxml.Document.open(tracked_path, read_only=True) as tro:
            revs = [(r.get("type"), r.get("text")) for r in tro.revisions()]
            features["word_tracked_paragraphs_and_image"] = (
                media_ok
                and ("insert", "new") in revs
                and ("delete", "old") in revs
            )
    features["package_integrity_and_deterministic_commit"] = False
    base_docx = directory / "integrity_base.docx"
    bad_docx = directory / "integrity_empty.docx"
    out_a = directory / "det_a.docx"
    out_b = directory / "det_b.docx"
    with openxml.Document.create(base_docx) as bdoc:
        bdoc.add_paragraph("integrity-marker")
        bdoc.save()
    with ZipFile(base_docx) as src_z:
        base_parts = {n: src_z.read(n) for n in src_z.namelist()}
    base_parts["word/comments.xml"] = b""
    with ZipFile(bad_docx, "w") as dst_z:
        for n, data in base_parts.items():
            dst_z.writestr(n, data)
    bad_rejected = False
    try:
        with openxml.Document.open(bad_docx, read_only=True):
            pass
    except openxml.CabiError:
        bad_rejected = True
    if bad_rejected:
        with openxml.Document.open(base_docx) as s1, openxml.Document.open(base_docx) as s2:
            c1 = s1.commit(path=out_a, validate=False)
            c2 = s1.commit(path=out_b, validate=False)
            det_ok = c1.ok and c2.ok and out_a.read_bytes() == out_b.read_bytes()
            sha_ok = bool(s1.disk_sha256) and s1.disk_sha256 == s2.disk_sha256
            s1.add_paragraph("first-writer")
            s1.save()
            s2.add_paragraph("stale-writer")
            conflict_ok = False
            try:
                s2.save()
            except openxml.CabiError as exc:
                conflict_ok = getattr(exc, "status", None) == openxml._cabi.OPENXML_ERROR_CONFLICT
            features["package_integrity_and_deterministic_commit"] = det_ok and sha_ok and conflict_ok
    features["strict_presentation_round_trip"] = False
    strict_pptx = directory / "strict_probe.pptx"
    with openxml.Deck.create(strict_pptx) as sd:
        sd.slide(0).add_text_box(
            "Original",
            bounds=openxml.Bounds(openxml.Cm(1), openxml.Cm(1), openxml.Cm(5), openxml.Cm(2)),
        )
        sd.save()
    with ZipFile(strict_pptx) as sz:
        sparts = {n: sz.read(n) for n in sz.namelist()}
    for name, data in list(sparts.items()):
        if not name.endswith((".xml", ".rels")):
            continue
        for domain in (b"presentationml", b"drawingml", b"officeDocument"):
            data = data.replace(
                b"http://schemas.openxmlformats.org/" + domain + b"/2006/",
                b"http://purl.oclc.org/ooxml/" + domain + b"/",
            )
        sparts[name] = data
    sparts["ppt/presentation.xml"] = sparts["ppt/presentation.xml"].replace(
        b"<p:presentation ", b'<p:presentation conformance="strict" ', 1
    )
    sparts["ppt/slides/slide1.xml"] = sparts["ppt/slides/slide1.xml"].replace(
        b"<a:r>",
        b'<a:r><a:rPr><a:solidFill><a:srgbClr val="AABBCC"><a:alpha val="50%"/></a:srgbClr></a:solidFill></a:rPr>',
        1,
    )
    with ZipFile(strict_pptx, "w") as wz:
        for n, data in sparts.items():
            wz.writestr(n, data)
    with openxml.Deck.open(strict_pptx) as sd:
        if "Original" in sd.snapshot()[0].text:
            sd.slide(0).add_text_box(
                "New",
                bounds=openxml.Bounds(openxml.Cm(1), openxml.Cm(4), openxml.Cm(5), openxml.Cm(2)),
            )
            sval = sd.save_and_validate(validate_mode="new_only")
            if sval.ok and sval.new_error_count == 0:
                with ZipFile(strict_pptx) as rz:
                    sroot = ET.fromstring(rz.read("ppt/slides/slide1.xml"))
                    alpha = sroot.find(".//{http://purl.oclc.org/ooxml/drawingml/main}alpha")
                    features["strict_presentation_round_trip"] = (
                        sroot.tag == "{http://purl.oclc.org/ooxml/presentationml/main}sld"
                        and alpha is not None
                        and alpha.get("val") == "50%"
                    )
    features["word_tracked_replace_and_timestamps"] = False
    tr_path = directory / "tracked_replace_probe.docx"
    with openxml.Document.create(tr_path) as wdoc:
        wdoc.add_paragraph("alpha beta")
        wdoc.insert_paragraph("inserted", track_revisions=True)
        try:
            rep_n = wdoc.replace_text("beta", "gamma", track_revisions=True)
        except openxml.CabiError:
            rep_n = 0
        wdoc.save()
    if rep_n == 1:
        with openxml.Document.open(tr_path, read_only=True) as wro:
            revs = wro.revisions()
            entries = {(r.get("type"), r.get("text")) for r in revs}
            dates_ok = bool(revs) and all(
                isinstance(r.get("date"), str) and r["date"].endswith("Z") for r in revs
            )
            features["word_tracked_replace_and_timestamps"] = (
                dates_ok
                and ("insert", "inserted") in entries
                and ("delete", "beta") in entries
                and ("insert", "gamma") in entries
            )
    features["sheet_notes_update"] = False
    features["sheet_data_validation_add"] = False
    with openxml.Workbook.create(directory / "notes_dv_probe.xlsx") as ndwb:
        ndwb.set_cells({"A1": "Bad"}, sheet=0)
        add_n = ndwb.apply({"ops": [{"op": "sheet.op:manage_notes", "args": {"sheet": 0, "action": "add", "cell": "A1", "author": "QA", "text": "Initial", "visible": True}}]})
        upd_n = ndwb.apply({"ops": [{"op": "sheet.op:manage_notes", "args": {"sheet": 0, "action": "update", "cell": "A1", "text": "Updated"}}]})
        get_n = ndwb.apply({"ops": [{"op": "sheet.op:manage_notes", "args": {"sheet": 0, "action": "get", "cell": "A1"}}]})
        dv_n = ndwb.apply({"ops": [{"op": "sheet.op:add_data_validation", "args": {"sheet": 0, "range": "A1:A1", "kind": "list", "items": ["Good", "Ok"]}}]})
        if add_n.ok and upd_n.ok and get_n.ok:
            note_res = get_n.results()[0]["result"]
            features["sheet_notes_update"] = (
                note_res.get("found") is True
                and note_res.get("text") == "Updated"
                and note_res.get("author") == "QA"
            )
        features["sheet_data_validation_add"] = bool(dv_n.ok and dv_n.results()[0]["result"].get("affected_range") == "A1:A1")
    features["commit_raise_and_wildcard_describe"] = False
    wc_ok = False
    try:
        wc = openxml.describe("word.op:*")
        wc_ops = wc.get("ops") or []
        wc_ok = wc.get("status") == "ok" and bool(wc_ops) and all("params_schema" in o for o in wc_ops)
    except openxml.CabiError:
        wc_ok = False
    raise_target = directory / "commit_raise_probe.xlsx"
    commit_raise_ok = False
    with openxml.Workbook.create(raise_target) as crwb:
        crwb.set_cells({"A1": 1}, sheet=0)
        if "raise_on_error" in inspect.signature(crwb.commit).parameters:
            try:
                crwb.commit(validator=lambda _c: ["bad"], raise_on_error=True)
            except openxml.CabiError:
                commit_raise_ok = not raise_target.exists()
    inherited_field_ok = (
        isinstance(getattr(openxml.ValidationResult, "inherited_error_count", None), property)
        and "clone_errors" in inspect.signature(openxml.Workbook.commit).parameters
    )
    features["commit_raise_and_wildcard_describe"] = wc_ok and commit_raise_ok and inherited_field_ok
    features["sheet_formula_sumproduct_text_and_preserve"] = False
    fp_path = directory / "formula_preserve_probe.xlsx"
    with openxml.Workbook.create(fp_path) as fwb:
        fwb.set_cells({"A1": "x", "A2": "y", "A3": "x", "B1": 10, "B2": 20, "B3": 20}, sheet=0)
        fwb.set_formulas(
            {
                "C1": '=SUMPRODUCT(--(A1:A3="x"),B1:B3)',
                "C2": '=TEXT(1.005,"0.00")',
                "C3": "=FUTUREFN(1)",
            },
            sheet=0,
        )
        fwb.save()
    with ZipFile(fp_path, "r") as fz:
        fparts = {n: fz.read(n) for n in fz.namelist()}
    sheet_xml = fparts["xl/worksheets/sheet1.xml"].decode("utf-8")
    c3_injected = sheet_xml.replace(
        "<f>FUTUREFN(1)</f>",
        "<f>FUTUREFN(1)</f><v>42</v>",
        1,
    )
    if c3_injected != sheet_xml:
        fparts["xl/worksheets/sheet1.xml"] = c3_injected.encode("utf-8")
        with ZipFile(fp_path, "w") as wz:
            for n, data in fparts.items():
                wz.writestr(n, data)
        with openxml.Workbook.open(fp_path) as fwb2:
            calc_rep = fwb2.apply({"ops": [{"op": "sheet.op:calculate", "args": {"sheet": 0}}]})
            calc_res = calc_rep.results()[0]["result"] if calc_rep.ok else {}
            calc_vals = calc_res.get("values") or {}
            calc_ws = fwb2.sheet(0).calculate(cells=["C1"])
            val_res = fwb2.save_and_validate()
        if (
            calc_rep.ok
            and val_res.ok
            and calc_res.get("cache_status") == "success"
            and str(calc_vals.get("C1")) in ("30", "30.0")
            and calc_ws.values.get("C1") in (30, 30.0)
        ):
            with openxml.Workbook.open(fp_path, read_only=True) as fro:
                c1 = fro.get_cell("C1", sheet=0, calculated=True)
                c2 = fro.get_cell("C2", sheet=0, calculated=True)
                c3 = fro.get_cell("C3", sheet=0, calculated=True)
                c1_ok = str(c1) in ("30", "30.0") or c1 == 30
                c2_ok = str(c2) == "1.01"
                c3_ok = str(c3) in ("42", "42.0") or c3 == 42
                features["sheet_formula_sumproduct_text_and_preserve"] = c1_ok and c2_ok and c3_ok
    features["word_paragraph_replace"] = check_paragraph_replace(directory / "paragraph.docx")
    features["worksheet_identity"] = check_worksheet_identity(directory / "worksheet.xlsx")
    features["deck_slide_and_table_refs"] = check_deck_slide_and_table_refs(directory / "deck_refs.pptx")
    # 0.4.2 native L2 probes
    features["native_l2_env_tx_mvcc"] = False
    mvcc_bytes = (directory / "paragraph.docx").read_bytes()
    with openxml.Env.create() as env:
        with env.open_zip(mvcc_bytes) as ndoc:
            with ndoc.acquire_view() as v0:
                orig_xml = v0.part("word/document.xml")
            with ndoc.begin_tx() as tx:
                sp = tx.savepoint()
                tx.write_xml(
                    "word/document.xml",
                    '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
                    '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
                    '<w:body><w:p><w:r><w:t>rolled-back</w:t></w:r></w:p></w:body></w:document>',
                )
                tx.rollback_to(sp)
                tx.commit()
            with ndoc.acquire_view() as v1:
                part_ok = v1.part("word/document.xml") == orig_xml
        budgets_zero = all(used == 0 for used, _lim in env.all_budgets().values())
        features["native_l2_env_tx_mvcc"] = part_ok and budgets_zero
    features["native_sheet_stream_roundtrip"] = False
    stream_xlsx = directory / "stream_probe.xlsx"
    with openxml.Env.create() as env:
        with env.open_sheet_stream_writer(stream_xlsx) as sw:
            sw.begin_sheet("Stream1")
            sw.write_row(["Item", "Qty"])
            sw.write_row(["Alpha", 12])
            sw.write_row(["Beta", 34])
            sw.end_sheet()
            stats = sw.finish()
        rows = []
        with env.open_sheet_stream_reader(stream_xlsx, sheet_locator="Stream1") as sr:
            while True:
                item = sr.next_row()
                if item is None:
                    break
                rows.append(item[1])
        budgets_zero = all(used == 0 for used, _lim in env.all_budgets().values())
        features["native_sheet_stream_roundtrip"] = (
            stats.get("rows") == 3
            and rows == [["Item", "Qty"], ["Alpha", 12.0], ["Beta", 34.0]]
            and budgets_zero
        )
    features["native_protocol_cbor_msgpack"] = False
    if openxml.protocol.is_available():
        cat = openxml.protocol.catalog_json(pattern="word.text.add_paragraph")
        sample = '{"hello":"世界","n":42}'
        cbor = openxml.protocol.transcode(sample, openxml.protocol.ENCODING_JSON, openxml.protocol.ENCODING_CBOR)
        msgp = openxml.protocol.transcode(cbor, openxml.protocol.ENCODING_CBOR, openxml.protocol.ENCODING_MSGPACK)
        back = openxml.protocol.transcode(msgp, openxml.protocol.ENCODING_MSGPACK, openxml.protocol.ENCODING_JSON)
        features["native_protocol_cbor_msgpack"] = bool(cat) and json.loads(back.decode("utf-8")) == {"hello": "世界", "n": 42}
    return features


def main():
    with TemporaryDirectory(prefix="openxml-capability-") as temp:
        features = probe(Path(temp))
    print(json.dumps({
        "python": sys.executable,
        "package": openxml.__file__,
        "version": getattr(openxml, "__version__", None),
        "engine_version": openxml.engine_version(),
        "library": openxml.library_path(),
        "verified": features,
    }, indent=2))
    return 0 if all(features.values()) else 1


if __name__ == "__main__":
    raise SystemExit(main())
