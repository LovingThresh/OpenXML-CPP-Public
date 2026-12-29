use std::fs;
use std::path::PathBuf;

use openxml::{
    CellValue, Environment, ErrorCode, HostFence, HostKind, InsertPosition, MatrixExecMode,
    OmmlBuilder, OmmlDisplayMode, OmmlFracType, OmmlRole, SessionKind, SessionOptions,
    SessionPerms, WordReplaceOptions, WordStoryScope,
};

fn fixture_path(rel: &str) -> Option<PathBuf> {
    let p = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("..")
        .join("..")
        .join("..")
        .join(rel);
    if p.is_file() {
        Some(p)
    } else {
        None
    }
}

#[test]
fn word_edit_omml_story_reader_and_render_views() {
    let Some(path) = fixture_path("tests/fixtures/word_fields_split_cells.docx") else {
        eprintln!("skipping word fixture test outside OpenXML-CPP checkout");
        return;
    };
    let bytes = fs::read(&path).expect("read docx fixture");
    let env = Environment::new().expect("env");
    let doc = env.open_zip(&bytes, None).expect("open docx");

    let receipt = doc
        .word_replace_text(
            None,
            "Confidentiality Scope",
            "保密范围 🌏",
            &WordReplaceOptions {
                expected_count: Some(1),
                ..Default::default()
            },
            None,
        )
        .expect("replace word text");
    assert_eq!(receipt.changed, 1);
    assert_eq!(receipt.revision, 1);

    let mut omml = OmmlBuilder::new(OmmlDisplayMode::Inline);
    omml.begin_frac(OmmlRole::Body, OmmlFracType::Bar)
        .run(OmmlRole::Num, "分子𝑥")
        .run(OmmlRole::Den, "2")
        .end();
    assert!(omml.is_balanced());
    let math_receipt = doc
        .word_insert_omml(None, "p:0", &omml, InsertPosition::After, None)
        .expect("insert omml");
    assert_eq!(math_receipt.changed, 1);

    let report = doc.validate(None, 32, None).expect("validate");
    assert!(
        report.no_regressions(),
        "introduced issues: {}",
        report.introduced
    );

    let view = doc.acquire_view().expect("view");
    let styles = view.project_word_styles(None).expect("word styles");
    assert!(styles.as_word_styles().is_some());
    assert!(view
        .project_word_layout(None)
        .expect("word layout")
        .as_word_layout()
        .is_some());
    assert!(view
        .project_word_text(None)
        .expect("word text")
        .as_word_text()
        .is_some());
    assert!(view
        .project_word_tables(None)
        .expect("word tables")
        .as_word_tables()
        .is_some());
    assert!(view
        .project_word_fields(None)
        .expect("word fields")
        .as_word_fields()
        .is_some());
    assert!(view
        .project_word_bookmarks(None)
        .expect("word bookmarks")
        .as_word_bookmarks()
        .is_some());
    assert!(view
        .project_word_media(None)
        .expect("word media")
        .as_word_media()
        .is_some());
    let inspected = view.word_inspect_text(None).expect("inspect text");
    assert!(inspected.as_value().is_some());
    drop(inspected);
    drop(styles);

    let saved = doc.save_zip(None).expect("save docx");
    let tmp = std::env::temp_dir().join(format!("openxml_rust_word_{}.docx", std::process::id()));
    fs::write(&tmp, saved.as_bytes()).expect("write tmp docx");
    drop(saved);
    drop(view);
    drop(doc);

    let reopened = env
        .open_zip(&fs::read(&tmp).expect("read saved"), None)
        .expect("reopen");
    assert!(reopened
        .validate(None, 32, None)
        .expect("reopen validate")
        .no_regressions());
    let doc_xml = reopened.part("word/document.xml", None).expect("doc xml");
    let xml_str = doc_xml.as_str().expect("utf8");
    assert!(xml_str.contains("保密范围 🌏"));
    assert!(xml_str.contains("m:f"));
    drop(doc_xml);
    drop(reopened);

    let mut story = env
        .open_word_story_reader(
            tmp.to_str().expect("utf8 path"),
            Some(&openxml::WordStoryReaderOptions {
                scope: Some(WordStoryScope::Body),
                ..Default::default()
            }),
            None,
        )
        .expect("open story reader");
    let mut seen = Vec::new();
    while let Some(p) = story.next_paragraph(None).expect("next para") {
        seen.push(p.text.to_string());
    }
    assert!(!seen.is_empty(), "expected streamed paragraphs");
    assert!(story.stats().expect("story stats").paragraphs_read >= seen.len() as u64);
    drop(story);
    let _ = fs::remove_file(&tmp);

    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn sheet_stream_matrix_formula_and_render_views() {
    let env = Environment::new().expect("env");
    let tmp = std::env::temp_dir().join(format!("openxml_rust_sheet_{}.xlsx", std::process::id()));
    let _ = fs::remove_file(&tmp);

    let mut writer = env
        .create_sheet_stream_writer(tmp.to_str().expect("utf8 path"), None, None)
        .expect("create sheet writer");
    writer.begin_sheet("Data", None).expect("begin sheet");
    writer
        .write_row(&[CellValue::Text("Item"), CellValue::Text("Amount")], None)
        .expect("header row");
    writer
        .write_row(&[CellValue::Text("Alpha"), CellValue::Number(12.5)], None)
        .expect("row 1");
    writer
        .write_row(&[CellValue::Text("Beta"), CellValue::Number(27.5)], None)
        .expect("row 2");
    writer.end_sheet(None).expect("end sheet");
    let w_stats = writer.finish(None).expect("finish writer");
    assert_eq!(w_stats.rows_processed, 3);
    assert_eq!(w_stats.sheet_count, 1);

    let mut reader = env
        .open_sheet_stream_reader(tmp.to_str().expect("utf8 path"), None, None)
        .expect("open sheet reader");
    let mut row_count = 0usize;
    while let Some(row) = reader.next_row(None).expect("next row") {
        assert!(!row.is_empty());
        row_count += 1;
    }
    assert_eq!(row_count, 3);
    assert_eq!(reader.stats().expect("reader stats").rows_processed, 3);
    drop(reader);

    let bytes = fs::read(&tmp).expect("read xlsx");
    let _ = fs::remove_file(&tmp);
    let doc = env.open_zip(&bytes, None).expect("open xlsx");

    let matrix_receipt = doc
        .sheet_write_matrix(
            None,
            "Data",
            3,
            0,
            1,
            2,
            &[CellValue::Text("Gamma"), CellValue::Number(60.0)],
            MatrixExecMode::Atomic,
            None,
        )
        .expect("write matrix");
    assert_eq!(matrix_receipt.processed, 2);

    doc.sheet_set_formula(None, "Data", "B5", "=SUM(B2:B4)", None)
        .expect("set formula");
    doc.sheet_calculate(None, Some("Data"), None)
        .expect("calculate");

    let view = doc.acquire_view().expect("view");
    assert!(view
        .sheet_read_range(Some("Data"), "A1:B5", None)
        .expect("read range")
        .as_value()
        .is_some());
    assert_eq!(
        view.sheet_read_range(Some("Data"), "A1:B5", Some(true))
            .err()
            .expect("on-demand calc must be rejected")
            .code,
        ErrorCode::UnsupportedRequired
    );
    assert!(view
        .project_sheet_layout(None)
        .expect("layout")
        .as_sheet_layout()
        .is_some());
    assert!(view
        .project_sheet_styles(None)
        .expect("styles")
        .as_sheet_styles()
        .is_some());
    assert!(view
        .project_sheet_values(None)
        .expect("values")
        .as_sheet_values()
        .is_some());
    drop(view);
    drop(doc);

    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn deck_stream_reader_and_render_views() {
    let Some(path) = fixture_path("tests/fixtures/ppt_inspect_baseline.pptx") else {
        eprintln!("skipping pptx fixture test outside OpenXML-CPP checkout");
        return;
    };
    let env = Environment::new().expect("env");
    let mut reader = env
        .open_slide_reader(path.to_str().expect("utf8 path"), None, None)
        .expect("open slide reader");
    let mut slide_count = 0usize;
    while let Some(page) = reader.next_slide(None).expect("next slide") {
        assert!(!page.part_uri.is_empty());
        slide_count += 1;
    }
    assert!(slide_count >= 1);
    assert_eq!(
        reader.stats().expect("stats").slides_read,
        slide_count as u64
    );
    drop(reader);

    let bytes = fs::read(&path).expect("read pptx");
    let doc = env.open_zip(&bytes, None).expect("open pptx");
    let receipt = doc.deck_add_slide(None, None, None).expect("add slide");
    assert_eq!(receipt.changed, 1);

    let view = doc.acquire_view().expect("view");
    assert!(view
        .project_deck_presentation()
        .expect("pres")
        .as_deck_presentation()
        .is_some());
    assert!(view
        .project_deck_slide(None)
        .expect("slide")
        .as_deck_slide()
        .is_some());
    assert!(view
        .deck_read_text(None)
        .expect("deck text")
        .as_value()
        .is_some());
    drop(view);
    drop(doc);

    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn live_session_take_attach_fence_and_patch() {
    let env = Environment::new().expect("env");
    let flat = br#"<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>live</w:t></w:r></w:p></w:body></w:document></p:xmlData></p:part>
</p:package>"#;

    // Take mode transfers exclusive ownership.
    let doc = env
        .open_flat(flat, SessionKind::Package, None)
        .expect("open flat");
    let opts = SessionOptions {
        host_kind: Some(HostKind::OfficeJs),
        host_revision_token: Some("tok-1".to_string()),
        target_part_uri: Some("word/document.xml".to_string()),
        session_perms: Some(SessionPerms::ALL),
        host_perms: Some(SessionPerms::ALL),
    };
    let session = doc.take_session(Some(&opts)).expect("take session");
    let info = session.info().expect("session info");
    assert_eq!(info.attach_mode, openxml::AttachMode::Take);
    assert!(info.effective_perms.contains(SessionPerms::WRITE));

    let sha = session.canonical_sha256().expect("sha256");
    let fence = HostFence::new(&sha)
        .host_token("tok-1")
        .expected_revision(info.doc_revision);
    session.check_fence(&fence).expect("fence ok");
    let outcome = session.publish_patch(&fence, None).expect("publish patch");
    assert!(outcome.info.fence_verified);
    drop(outcome);

    // Restrict perms monotonically.
    session
        .restrict_perms(SessionPerms::READ)
        .expect("restrict perms");
    assert!(!session
        .info()
        .expect("info")
        .effective_perms
        .contains(SessionPerms::WRITE));
    session.detach().expect("detach");
    drop(session);

    // Attach mode becomes DocDetached when the Document drops.
    let doc2 = env
        .open_flat(flat, SessionKind::Package, None)
        .expect("open flat 2");
    let weak = doc2.attach_session(None).expect("attach session");
    assert!(weak.acquire_view().is_ok());
    drop(doc2);
    let err = weak
        .acquire_view()
        .err()
        .expect("must detach after doc drop");
    assert_eq!(err.code, ErrorCode::DocDetached);
    drop(weak);

    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}
