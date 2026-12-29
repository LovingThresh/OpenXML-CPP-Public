//! Independent per-handle concurrency proof exercised under ThreadSanitizer.

use std::fs;
use std::sync::atomic::{AtomicU64, AtomicUsize, Ordering};
use std::sync::{Arc, Barrier};
use std::thread;

use openxml::{
    BudgetAccount, CellValue, Environment, ErrorCode, HostFence, HostKind, SessionKind,
    SessionOptions, SessionPerms, StageFormat, WordStoryScope,
};

const FLAT_WORD: &[u8] = br#"<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>init</w:t></w:r></w:p></w:body></w:document></p:xmlData></p:part>
<p:part p:name="/word/styles.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml">
<p:xmlData><w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"/></p:xmlData></p:part>
</p:package>"#;

fn make_word_xml(text: &str) -> String {
    format!(
        r#"<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:rPr><w:color w:val="123456"/></w:rPr><w:t>{text}</w:t></w:r></w:p></w:body></w:document>"#
    )
}

#[test]
fn tsan_environment_concurrent() {
    let env = Arc::new(Environment::new().expect("env"));
    let barrier = Arc::new(Barrier::new(8));
    let mut handles = Vec::new();
    for tid in 0..8usize {
        let env = Arc::clone(&env);
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            for iter in 0..16usize {
                let _ = env.set_recording((tid + iter) % 2 == 0);
                let doc = env
                    .open_flat(FLAT_WORD, SessionKind::Package, None)
                    .expect("open flat");
                let _ = doc.state().expect("state");
                let budgets = env.all_budgets().expect("budgets");
                assert_eq!(budgets.len(), 7);
                let saved = doc.save_flat(None).expect("save flat");
                assert!(!saved.is_empty());
                drop(saved);
                drop(doc);
            }
        }));
    }
    for h in handles {
        h.join().expect("worker panicked");
    }
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_document_concurrent_readers_and_writer() {
    let env = Environment::new().expect("env");
    let doc = Arc::new(
        env.open_flat(FLAT_WORD, SessionKind::Package, None)
            .expect("open flat"),
    );
    let done = Arc::new(AtomicU64::new(0));
    let conflicts = Arc::new(AtomicUsize::new(0));
    let barrier = Arc::new(Barrier::new(9));
    let mut handles = Vec::new();

    for _ in 0..8 {
        let doc = Arc::clone(&doc);
        let done = Arc::clone(&done);
        let conflicts = Arc::clone(&conflicts);
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            while done.load(Ordering::Acquire) < 32 {
                let _ = doc.state().expect("state");
                let _ = doc.info().expect("info");
                let _ = doc.borrow().expect("borrow");
                let _ = doc.view_pins().expect("view_pins");
                let view = doc.acquire_view().expect("acquire_view");
                let lease = view.part("word/document.xml", None).expect("view part");
                assert!(!lease.is_empty());
                let _zip = doc.save_zip(None).expect("save zip");
                // Concurrent write attempt either wins briefly or cleanly returns TxConflict.
                match doc.begin_tx(None) {
                    Ok(tx) => drop(tx),
                    Err(e) => {
                        assert_eq!(e.code, ErrorCode::TxConflict);
                        conflicts.fetch_add(1, Ordering::Relaxed);
                    }
                }
                drop(lease);
                drop(view);
            }
        }));
    }

    barrier.wait();
    for rev in 1..=32u64 {
        loop {
            match doc.begin_tx(None) {
                Ok(mut tx) => {
                    tx.write_xml(
                        "word/document.xml",
                        &make_word_xml(&format!("v{rev}")),
                        None,
                    )
                    .expect("write");
                    tx.commit(None).expect("commit");
                    done.store(rev, Ordering::Release);
                    break;
                }
                Err(e) if e.code == ErrorCode::TxConflict => thread::yield_now(),
                Err(e) => panic!("unexpected tx error: {e}"),
            }
        }
    }

    for h in handles {
        h.join().expect("reader panicked");
    }
    let _ = conflicts.load(Ordering::Relaxed);
    drop(doc);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_read_view_shared_after_doc_drop() {
    let env = Environment::new().expect("env");
    let doc = env
        .open_flat(FLAT_WORD, SessionKind::Package, None)
        .expect("open flat");
    for rev in 1..=7 {
        let mut tx = doc.begin_tx(None).expect("tx");
        tx.write_xml(
            "word/document.xml",
            &make_word_xml(&format!("rev-{rev}")),
            None,
        )
        .expect("write");
        tx.commit(None).expect("commit");
    }
    let pinned = Arc::new(doc.acquire_view().expect("pin v7"));
    let base = pinned.borrow().expect("borrow v7");
    assert_eq!(base.revision, 7);
    for rev in 8..=32 {
        let mut tx = doc.begin_tx(None).expect("tx");
        tx.write_xml(
            "word/document.xml",
            &make_word_xml(&format!("rev-{rev}")),
            None,
        )
        .expect("write");
        tx.commit(None).expect("commit");
    }
    drop(doc);

    let barrier = Arc::new(Barrier::new(8));
    let mut handles = Vec::new();
    for _ in 0..8 {
        let view = Arc::clone(&pinned);
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            for _ in 0..32 {
                let b = view.borrow().expect("borrow");
                assert_eq!(b.revision, 7);
                let part = view.part("word/document.xml", None).expect("part");
                assert!(part.as_str().expect("utf8").contains("rev-7"));
                let cs = view.changes_since(&base, 16).expect("changes");
                assert_eq!(cs.revision, 7);
                let style = view.inspect_word_style("run:0").expect("style");
                assert!(style.as_word_style().is_some());
                let w_styles = view.project_word_styles(None).expect("word styles");
                assert!(w_styles.as_word_styles().is_some());
                drop(w_styles);
                drop(style);
                drop(part);
            }
        }));
    }
    for h in handles {
        h.join().expect("worker panicked");
    }
    drop(pinned);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_blob_lease_and_query_result_cross_thread_shared_and_drop() {
    let env = Environment::new().expect("env");
    let (lease, result) = {
        let doc = env
            .open_flat(FLAT_WORD, SessionKind::Package, None)
            .expect("doc");
        let view = doc.acquire_view().expect("view");
        let lease = view.part("word/document.xml", None).expect("lease");
        let result = view.inspect_word_style("run:0").expect("style result");
        (Arc::new(lease), Arc::new(result))
    };

    let expected_bytes = lease.to_vec();
    let barrier = Arc::new(Barrier::new(8));
    let mut handles = Vec::new();
    for _ in 0..8 {
        let lease = Arc::clone(&lease);
        let result = Arc::clone(&result);
        let expected_bytes = expected_bytes.clone();
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            for _ in 0..64 {
                assert_eq!(lease.as_bytes(), expected_bytes.as_slice());
                let st = result.as_word_style().expect("word style");
                assert_eq!(st.font_size_pt100(), 1100);
            }
        }));
    }
    // Drop main thread's Arc refs so a worker drops the final BlobLease and QueryResult.
    drop(lease);
    drop(result);
    for h in handles {
        h.join().expect("worker panicked");
    }
    assert_eq!(
        env.budget(BudgetAccount::BlobLeases).expect("budget").used,
        0
    );
}

#[test]
fn tsan_cancel_token_cross_thread() {
    let env = Environment::new().expect("env");
    let doc = Arc::new(
        env.open_flat(FLAT_WORD, SessionKind::Package, None)
            .expect("doc"),
    );
    let cancel = Arc::new(env.create_cancel_token().expect("cancel"));
    let barrier = Arc::new(Barrier::new(5));
    let mut handles = Vec::new();
    for _ in 0..4 {
        let doc = Arc::clone(&doc);
        let cancel = Arc::clone(&cancel);
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            for _ in 0..64 {
                let _ = cancel.is_cancelled();
                let _ = doc.part("word/document.xml", Some(&cancel));
            }
        }));
    }
    barrier.wait();
    cancel.cancel().expect("request cancel");
    assert!(cancel.is_cancelled());
    for h in handles {
        h.join().expect("worker panicked");
    }
    drop(cancel);
    drop(doc);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_transaction_and_stage_cross_thread_send() {
    let env = Environment::new().expect("env");
    let doc = env
        .open_flat(FLAT_WORD, SessionKind::Package, None)
        .expect("doc");

    let mut tx = doc.begin_tx(None).expect("begin tx");
    let tx = thread::spawn(move || {
        let sp = tx.savepoint().expect("sp");
        tx.write_xml("word/document.xml", &make_word_xml("temp"), None)
            .expect("write temp");
        tx.rollback_to(sp).expect("rollback sp");
        tx.write_xml("word/document.xml", &make_word_xml("sent-across"), None)
            .expect("write final");
        tx
    })
    .join()
    .expect("thread B");

    let stage = thread::spawn(move || {
        let stage = tx
            .stage(StageFormat::Zip, None, false, None)
            .expect("stage");
        assert_eq!(stage.sha256().expect("sha256").len(), 64);
        assert!(!stage.preview().expect("preview").is_empty());
        stage
    })
    .join()
    .expect("thread C");

    let (bytes, receipt) = thread::spawn(move || {
        let (lease, receipt) = stage.finalize_memory().expect("finalize");
        (lease.to_vec(), receipt)
    })
    .join()
    .expect("thread D");

    assert!(!bytes.is_empty());
    assert_eq!(receipt.revision, 1);
    drop(doc);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_cursors_cross_thread_send() {
    let env = Environment::new().expect("env");
    let xlsx_path =
        std::env::temp_dir().join(format!("openxml_tsan_sheet_{}.xlsx", std::process::id()));
    let _ = fs::remove_file(&xlsx_path);

    let mut writer = env
        .create_sheet_stream_writer(xlsx_path.to_str().expect("utf8"), None, None)
        .expect("create writer");
    let writer = thread::spawn(move || {
        writer.begin_sheet("S1", None).expect("begin");
        writer
            .write_row(&[CellValue::Text("k"), CellValue::Number(42.0)], None)
            .expect("row");
        writer.end_sheet(None).expect("end");
        writer
    })
    .join()
    .expect("writer thread B");
    let stats = thread::spawn(move || writer.finish(None).expect("finish"))
        .join()
        .expect("writer thread C");
    assert_eq!(stats.rows_processed, 1);

    let reader = env
        .open_sheet_stream_reader(xlsx_path.to_str().expect("utf8"), None, None)
        .expect("open reader");
    let rows = thread::spawn(move || {
        let mut r = reader;
        let mut count = 0usize;
        while r.next_row(None).expect("next").is_some() {
            count += 1;
        }
        assert_eq!(r.stats().expect("stats").rows_processed, 1);
        count
    })
    .join()
    .expect("reader thread");
    assert_eq!(rows, 1);
    let _ = fs::remove_file(&xlsx_path);

    // Move WordStoryReader across threads.
    let fixture = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("..")
        .join("..")
        .join("..")
        .join("tests/fixtures");
    let docx = fixture.join("word_fields_split_cells.docx");
    if docx.is_file() {
        let story = env
            .open_word_story_reader(
                docx.to_str().expect("utf8"),
                Some(&openxml::WordStoryReaderOptions {
                    scope: Some(WordStoryScope::Body),
                    ..Default::default()
                }),
                None,
            )
            .expect("open story");
        let n = thread::spawn(move || {
            let mut s = story;
            let mut count = 0usize;
            while s.next_paragraph(None).expect("next para").is_some() {
                count += 1;
            }
            count
        })
        .join()
        .expect("story thread");
        assert!(n > 0);
    }

    // Move SlideReader across threads.
    let pptx = fixture.join("ppt_inspect_baseline.pptx");
    if pptx.is_file() {
        let slides = env
            .open_slide_reader(pptx.to_str().expect("utf8"), None, None)
            .expect("open slides");
        let n = thread::spawn(move || {
            let mut s = slides;
            let mut count = 0usize;
            while s.next_slide(None).expect("next slide").is_some() {
                count += 1;
            }
            count
        })
        .join()
        .expect("slide thread");
        assert!(n > 0);
    }

    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn tsan_live_session_concurrent() {
    let env = Environment::new().expect("env");
    let doc = env
        .open_flat(FLAT_WORD, SessionKind::Package, None)
        .expect("doc");
    let session = Arc::new(
        doc.take_session(Some(&SessionOptions {
            host_kind: Some(HostKind::OfficeJs),
            host_revision_token: Some("tsan-tok".to_string()),
            target_part_uri: Some("word/document.xml".to_string()),
            session_perms: Some(SessionPerms::ALL),
            host_perms: Some(SessionPerms::ALL),
        }))
        .expect("take session"),
    );
    let sha = session.canonical_sha256().expect("sha");
    let fence = Arc::new(HostFence::new(sha).host_token("tsan-tok"));
    let barrier = Arc::new(Barrier::new(8));
    let mut handles = Vec::new();
    for tid in 0..8usize {
        let session = Arc::clone(&session);
        let fence = Arc::clone(&fence);
        let barrier = Arc::clone(&barrier);
        handles.push(thread::spawn(move || {
            barrier.wait();
            for iter in 0..24usize {
                let _ = session.info().expect("info");
                let _ = session.canonical_sha256().expect("sha");
                session.check_fence(&fence).expect("fence");
                let view = session.acquire_view().expect("view");
                let part = view.part("word/document.xml", None).expect("part");
                assert!(!part.is_empty());
                if tid == 0 && iter == 12 {
                    session
                        .restrict_perms(SessionPerms::READ)
                        .expect("restrict");
                }
                drop(part);
                drop(view);
            }
        }));
    }
    for h in handles {
        h.join().expect("session worker panicked");
    }
    session.detach().expect("detach");
    drop(session);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}
