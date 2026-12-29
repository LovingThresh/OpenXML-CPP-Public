use std::fs;
use std::path::PathBuf;
use std::process::Command;
use std::sync::RwLock;

use openxml::{
    can_unload, BudgetAccount, DocState, EnvOptions, Environment, ErrorCategory, ErrorCode,
    ErrorPhase, PublishKey, PublishOutcome, PublishReceipt, SessionKind, StageFormat, StreamSink,
};

static UNLOAD_LOCK: RwLock<()> = RwLock::new(());

const FLAT_WORD: &[u8] = br#"<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>alpha</w:t></w:r></w:p></w:body></w:document></p:xmlData></p:part>
<p:part p:name="/word/styles.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml">
<p:xmlData><w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"/></p:xmlData></p:part>
</p:package>"#;

fn make_word_xml(text: &str) -> String {
    format!(
        r#"<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>{text}</w:t></w:r></w:p></w:body></w:document>"#
    )
}

fn repo_root() -> Option<PathBuf> {
    let candidate = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("..")
        .join("..")
        .join("..");
    if candidate.join("tests/conformance/vectors.py").is_file() {
        Some(candidate)
    } else {
        None
    }
}

#[test]
fn cross_scope_lease_errors_drop_order_and_unload() {
    let _exclusive = UNLOAD_LOCK.write().unwrap_or_else(|e| e.into_inner());
    let env = Environment::new().expect("create env");
    assert!(!can_unload(), "live env must block unload");

    let lease;
    let err;
    {
        let doc = env
            .open_flat(FLAT_WORD, SessionKind::Package, None)
            .expect("open flat");
        assert_eq!(doc.state().expect("doc state"), (DocState::Ready, 0));

        // Mutate and commit v1 inside a scoped transaction.
        let mut tx = doc.begin_tx(None).expect("begin tx");
        let sp = tx.savepoint().expect("savepoint");
        tx.write_xml("word/document.xml", &make_word_xml("draft"), None)
            .expect("write draft");
        tx.rollback_to(sp).expect("rollback to savepoint");
        tx.write_xml("word/document.xml", &make_word_xml("committed-v1"), None)
            .expect("write v1");
        tx.commit(None).expect("commit v1");
        assert_eq!(doc.state().expect("state").1, 1);

        // Pin view, take lease, and trigger a real engine error while view & lease live.
        let view = doc.acquire_view().expect("acquire view");
        lease = view.part("word/document.xml", None).expect("lease part");
        err = view
            .part("word/does-not-exist.xml", None)
            .err()
            .expect("missing part must fail");
        assert_eq!(err.code, ErrorCode::StaleLocator);
        assert_eq!(err.category, ErrorCategory::StaleRef);

        // Detailed structured error from view command.
        let detail_err = view
            .package_read_part_xml("word/does-not-exist.xml")
            .err()
            .expect("missing part xml must fail");
        assert_eq!(detail_err.phase, ErrorPhase::Execution);

        // `view` and `doc` both drop at the end of this block while `lease` survives.
    }

    // Lease bytes remain completely intact after Document and ReadView are dropped.
    let xml = lease.as_str().expect("utf8 lease");
    assert!(xml.contains("committed-v1"), "unexpected xml: {xml}");
    assert!(!lease.is_empty());

    // Environment cannot be destroyed while `lease` still pins a budget account.
    let env = match env.try_destroy() {
        Ok(()) => panic!("try_destroy must fail while BlobLease is alive"),
        Err((returned, busy)) => {
            assert_eq!(busy.code, ErrorCode::EnvBusy);
            assert_eq!(busy.category, ErrorCategory::ResourceLimit);
            returned
        }
    };

    drop(lease);
    for (account, stats) in BudgetAccount::ALL
        .into_iter()
        .zip(env.all_budgets().expect("budgets"))
    {
        assert_eq!(
            stats.used, 0,
            "leaked budget in {account:?}: {}",
            stats.used
        );
    }
    assert_eq!(err.raw_code, openxml::sys::OPENXML_ERR_STALE_LOCATOR);

    env.try_destroy().expect("destroy clean env");
    assert!(
        can_unload(),
        "unload must be allowed after all envs destroyed"
    );
}

#[test]
fn env_clone_try_destroy_and_budget_rejection() {
    let _shared = UNLOAD_LOCK.read().unwrap_or_else(|e| e.into_inner());
    let env = Environment::with_options(&EnvOptions::new().pinned_views(1)).expect("env");
    let clone = env.clone();
    let env = match env.try_destroy() {
        Ok(()) => panic!("try_destroy must fail while clone exists"),
        Err((returned, e)) => {
            assert_eq!(e.code, ErrorCode::EnvBusy);
            returned
        }
    };
    drop(clone);

    let doc = env.create_document().expect("doc");
    let view_err = doc
        .acquire_view()
        .err()
        .expect("1-byte view budget must fail");
    assert_eq!(view_err.code, ErrorCode::ViewPinBudget);
    assert_eq!(
        env.budget(BudgetAccount::PinnedViews).expect("budget").used,
        0
    );

    let env = match env.try_destroy() {
        Ok(()) => panic!("try_destroy must fail while doc is live"),
        Err((returned, e)) => {
            assert_eq!(e.code, ErrorCode::EnvBusy);
            returned
        }
    };
    drop(doc);
    env.try_destroy().expect("destroy");
}

#[test]
fn transaction_drop_auto_rollback_and_stage_finalizers() {
    let _shared = UNLOAD_LOCK.read().unwrap_or_else(|e| e.into_inner());
    let env = Environment::new().expect("env");
    let doc = env
        .open_flat(FLAT_WORD, SessionKind::Package, None)
        .expect("doc");

    // Dropping an uncommitted transaction automatically rolls back.
    {
        let mut tx = doc.begin_tx(None).expect("tx");
        tx.write_xml("word/document.xml", &make_word_xml("aborted"), None)
            .expect("write");
    }
    assert_eq!(doc.state().expect("state"), (DocState::Ready, 0));
    let part = doc.part("word/document.xml", None).expect("part");
    assert!(part.as_str().expect("utf8").contains("alpha"));
    drop(part);

    // Stage -> preview -> sha256 -> finalize_memory.
    let key = PublishKey {
        principal_id: "rust-test".to_string(),
        session_epoch: 1,
        client_idempotency_key: "mem-1".to_string(),
    };
    let mut tx = doc.begin_tx(None).expect("tx");
    tx.write_xml("word/document.xml", &make_word_xml("staged-mem"), None)
        .expect("write");
    let stage = tx
        .stage(StageFormat::Zip, Some(&key), false, None)
        .expect("stage");
    let sha = stage.sha256().expect("sha256");
    assert_eq!(sha.len(), 64);
    let preview = stage.preview().expect("preview");
    assert!(!preview.is_empty());
    drop(preview);
    let (finalized, receipt) = stage.finalize_memory().expect("finalize memory");
    assert_eq!(receipt.outcome, PublishOutcome::Published);
    assert_eq!(receipt.revision, 1);
    assert_eq!(finalized.len() as u64, receipt.written);
    drop(finalized);

    // Stage -> finalize_file.
    let tmp_path =
        std::env::temp_dir().join(format!("openxml_rust_stage_{}.docx", std::process::id()));
    let _ = fs::remove_file(&tmp_path);
    let mut tx = doc.begin_tx(None).expect("tx");
    tx.write_xml("word/document.xml", &make_word_xml("staged-file"), None)
        .expect("write");
    let stage = tx
        .stage(StageFormat::Zip, None, false, None)
        .expect("stage file");
    let file_receipt = stage
        .finalize_file(tmp_path.to_str().expect("utf8 path"), None)
        .expect("finalize file");
    assert_eq!(file_receipt.outcome, PublishOutcome::Published);
    let on_disk = fs::read(&tmp_path).expect("read staged file");
    let _ = fs::remove_file(&tmp_path);
    env.validate_package(&on_disk).expect("valid staged docx");

    // Stage -> finalize_stream (short-write abort does not advance revision).
    struct ShortSink {
        aborted: bool,
    }
    impl StreamSink for ShortSink {
        fn write(&mut self, data: &[u8]) -> usize {
            data.len().saturating_sub(1)
        }
        fn abort(&mut self) {
            self.aborted = true;
        }
    }
    let before_rev = doc.state().expect("state").1;
    let mut tx = doc.begin_tx(None).expect("tx");
    tx.write_xml("word/document.xml", &make_word_xml("short-write"), None)
        .expect("write");
    let stage = tx
        .stage(StageFormat::Zip, None, false, None)
        .expect("stage stream");
    let mut bad_sink = ShortSink { aborted: false };
    let short_err = stage
        .finalize_stream(&mut bad_sink)
        .expect_err("short write must fail");
    assert!(bad_sink.aborted, "abort callback must run on short write");
    assert_eq!(short_err.code, ErrorCode::PublishIo);
    assert_eq!(doc.state().expect("state").1, before_rev);

    // Stage -> finalize_stream (success).
    struct VecSink {
        buf: Vec<u8>,
        committed: bool,
    }
    impl StreamSink for VecSink {
        fn write(&mut self, data: &[u8]) -> usize {
            self.buf.extend_from_slice(data);
            data.len()
        }
        fn commit(&mut self) -> PublishOutcome {
            self.committed = true;
            PublishOutcome::Published
        }
    }
    let mut tx = doc.begin_tx(None).expect("tx");
    tx.write_xml("word/document.xml", &make_word_xml("stream-ok"), None)
        .expect("write");
    let stage = tx
        .stage(StageFormat::Zip, None, false, None)
        .expect("stage stream ok");
    let mut ok_sink = VecSink {
        buf: Vec::new(),
        committed: false,
    };
    let ok_receipt: PublishReceipt = stage
        .finalize_stream(&mut ok_sink)
        .expect("finalize stream ok");
    assert!(ok_sink.committed);
    assert_eq!(ok_receipt.outcome, PublishOutcome::Published);
    assert_eq!(ok_sink.buf.len() as u64, ok_receipt.written);
    drop(doc);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}

#[test]
fn shared_opc_conformance_vectors() {
    let Some(root) = repo_root() else {
        eprintln!("skipping repo-relative OPC vector test outside OpenXML-CPP checkout");
        return;
    };
    let _shared = UNLOAD_LOCK.read().unwrap_or_else(|e| e.into_inner());
    let work_dir =
        std::env::temp_dir().join(format!("openxml_rust_vectors_{}", std::process::id()));
    let golden_dir = work_dir.join("golden");
    let actual_dir = work_dir.join("actual");
    let attack_dir = work_dir.join("attacks");
    let _ = fs::remove_dir_all(&work_dir);
    fs::create_dir_all(&actual_dir).expect("mkdir actual");
    fs::create_dir_all(&attack_dir).expect("mkdir attacks");

    let script = r#"
import json, sys
from pathlib import Path
sys.path.insert(0, str(Path(sys.argv[1]) / "tests/conformance"))
import vectors
out = Path(sys.argv[2])
manifest = []
for i, (label, data, expected) in enumerate(vectors.attacks()):
    name = f"attack_{i:02d}.bin"
    (out / name).write_bytes(data)
    manifest.append({"file": name, "label": label, "expected": expected})
(out / "manifest.json").write_text(json.dumps(manifest), encoding="utf8")
"#;
    let status = Command::new("python3")
        .args([
            "-B",
            root.join("tests/conformance/vectors.py")
                .to_str()
                .expect("utf8"),
            "--write",
            golden_dir.to_str().expect("utf8"),
        ])
        .status()
        .expect("run vectors.py --write");
    assert!(status.success(), "vectors.py --write failed");

    let status = Command::new("python3")
        .args([
            "-B",
            "-c",
            script,
            root.to_str().expect("utf8"),
            attack_dir.to_str().expect("utf8"),
        ])
        .status()
        .expect("emit attack vectors");
    assert!(status.success(), "attack generation failed");

    let env = Environment::new().expect("env");
    let mut golden_count = 0usize;
    for entry in fs::read_dir(&golden_dir).expect("read golden dir") {
        let entry = entry.expect("dir entry");
        let name = entry.file_name();
        let bytes = fs::read(entry.path()).expect("read golden");
        env.validate_package(&bytes)
            .unwrap_or_else(|e| panic!("golden {name:?} rejected: {e}"));
        let doc = env.open_zip(&bytes, None).expect("open golden");
        let saved = doc.save_zip(None).expect("save golden");
        fs::write(actual_dir.join(name), saved.as_bytes()).expect("write actual");
        golden_count += 1;
    }
    assert!(
        golden_count >= 4,
        "expected at least 4 golden vectors, got {golden_count}"
    );

    let status = Command::new("python3")
        .args([
            "-B",
            root.join("tests/conformance/vectors.py")
                .to_str()
                .expect("utf8"),
            "--actual",
            actual_dir.to_str().expect("utf8"),
        ])
        .status()
        .expect("run vectors.py --actual");
    assert!(status.success(), "vectors.py --actual failed");

    let verify_attacks = r#"
import json, sys
from pathlib import Path
print(len(json.loads(Path(sys.argv[1]).read_text(encoding="utf8"))))
for item in json.loads(Path(sys.argv[1]).read_text(encoding="utf8")):
    print(f"{item['file']}\t{item['expected']}\t{item['label']}")
"#;
    let output = Command::new("python3")
        .args([
            "-B",
            "-c",
            verify_attacks,
            attack_dir.join("manifest.json").to_str().expect("utf8"),
        ])
        .output()
        .expect("read attack manifest");
    assert!(output.status.success());
    let text = String::from_utf8(output.stdout).expect("utf8");
    let mut lines = text.lines();
    let count: usize = lines
        .next()
        .expect("count line")
        .parse()
        .expect("parse count");
    assert_eq!(count, 17, "expected 17 attack vectors");
    for line in lines {
        let mut parts = line.splitn(3, '\t');
        let file = parts.next().expect("file");
        let expected: i32 = parts.next().expect("expected").parse().expect("parse code");
        let label = parts.next().expect("label");
        let data = fs::read(attack_dir.join(file)).expect("read attack");
        let actual = env
            .validate_package(&data)
            .err()
            .unwrap_or_else(|| panic!("attack {label} unexpectedly passed"));
        assert_eq!(
            actual.raw_code, expected,
            "attack {label}: expected {expected}, got {}",
            actual.raw_code
        );
    }

    let _ = fs::remove_dir_all(&work_dir);
    for stats in env.all_budgets().expect("budgets") {
        assert_eq!(stats.used, 0);
    }
}
