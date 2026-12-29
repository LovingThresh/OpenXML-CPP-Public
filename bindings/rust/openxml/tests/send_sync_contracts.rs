use openxml::{
    operation_at, operation_count, sys, BlobLease, CancelToken, Document, Environment, Error,
    LiveSession, QueryResult, ReadView, SheetStreamReader, SheetStreamWriter, SlideReader, Stage,
    Transaction, WordStoryReader,
};

fn assert_send<T: Send>() {}
fn assert_sync<T: Sync>() {}

#[test]
fn per_handle_send_sync_matrix() {
    // Shared immutable / mutex-protected handles: Send + Sync.
    assert_send::<Environment>();
    assert_sync::<Environment>();
    assert_send::<Document>();
    assert_sync::<Document>();
    assert_send::<ReadView>();
    assert_sync::<ReadView>();
    assert_send::<BlobLease>();
    assert_sync::<BlobLease>();
    assert_send::<QueryResult>();
    assert_sync::<QueryResult>();
    assert_send::<CancelToken>();
    assert_sync::<CancelToken>();
    assert_send::<LiveSession>();
    assert_sync::<LiveSession>();
    assert_send::<Error>();
    assert_sync::<Error>();

    // Exclusive-mutation handles and cursors: Send (and compile-fail doctests prove !Sync).
    assert_send::<Transaction>();
    assert_send::<Stage>();
    assert_send::<SheetStreamWriter>();
    assert_send::<SheetStreamReader>();
    assert_send::<SlideReader>();
    assert_send::<WordStoryReader>();
}

#[test]
fn abi_catalog_and_layout_sanity() {
    assert_eq!(operation_count(), 201);
    let first = operation_at(0).expect("first op");
    assert!(!first.op_key.is_empty());
    let last = operation_at(200).expect("last op");
    assert!(!last.op_key.is_empty());
    assert!(operation_at(201).is_none());

    assert!(first.request_min_size >= 24 && first.request_min_size <= first.request_size);
    assert_eq!(first.min_abi_minor, 0);

    assert_eq!(
        core::mem::size_of::<sys::openxml_cmd_word_insert_columns_t>(),
        96
    );
    assert_eq!(
        core::mem::size_of::<sys::openxml_cmd_word_insert_omml_t>(),
        56
    );
    assert_eq!(
        core::mem::size_of::<sys::openxml_sheet_matrix_write_req_t>(),
        80
    );
    assert_eq!(
        core::mem::size_of::<sys::openxml_cmd_word_inspect_style_t>(),
        48
    );
}
