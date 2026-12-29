//! Safe, idiomatic Rust SDK for `OpenXML-CPP` over C ABI v4.
//!
//! Every handle enforces deterministic RAII release via `Drop`, lifetime-bound
//! borrowed views, structured `Result<T, Error>` reporting, and explicit
//! per-handle `Send` / `Sync` contracts backed by ThreadSanitizer tests.

pub mod cancel;
pub mod doc;
pub mod env;
pub mod error;
pub mod lease;
pub mod omml;
pub mod ops;
pub mod result;
pub mod session;
pub mod stream;

pub use openxml_sys as sys;

pub use cancel::CancelToken;
pub use doc::{
    BorrowToken, ChangeSet, DocInfo, DocState, Document, PartChange, PublishKey, PublishOutcome,
    PublishReceipt, ReadView, SavepointId, Stage, StageFormat, StreamSink, Transaction,
    ValidationIssue, ValidationReport, ViewPins,
};
pub use env::{
    can_unload, operation_at, operation_count, validate_durable_uid, BudgetAccount, BudgetStats,
    EnvOptions, Environment, OpenOptions, OperationMeta, SessionKind,
};
pub use error::{Error, ErrorCategory, ErrorCode, ErrorPhase, Result};
pub use lease::BlobLease;
pub use omml::{InsertPosition, OmmlBuilder, OmmlDisplayMode, OmmlFracType, OmmlRole, OMML_NONE};
pub use ops::{EditReceipt, MatrixExecMode, MatrixWriteReceipt, WordReplaceOptions};
pub use result::{
    QueryResult, ResolvedRunStyleView, TypedResultView, ValueKind, ValueNode, ValueTreeBuilder,
    ValueView,
};
pub use session::{
    AttachMode, HostFence, HostKind, LivePatchInfo, LivePatchKind, LivePatchOutcome, LiveSession,
    SessionInfo, SessionOptions, SessionPerms,
};
pub use stream::{
    CellValue, SheetRowView, SheetStreamCellView, SheetStreamReader, SheetStreamReaderOptions,
    SheetStreamStats, SheetStreamWriter, SheetStreamWriterOptions, SheetStringMode, SlidePageView,
    SlideReader, SlideReaderOptions, SlideReaderStats, WordStoryParagraphView, WordStoryReader,
    WordStoryReaderOptions, WordStoryReaderStats, WordStoryScope,
};

#[inline]
pub(crate) fn to_c_str(s: &str) -> Result<sys::openxml_str_t> {
    sys::str_from_bytes(s.as_bytes())
        .ok_or_else(|| Error::invalid_argument("string exceeds u32::MAX"))
}

#[inline]
pub(crate) unsafe fn read_bytes<'a>(s: sys::openxml_str_t) -> &'a [u8] {
    if s.ptr.is_null() || s.byte_len == 0 {
        return &[];
    }
    core::slice::from_raw_parts(s.ptr.cast::<u8>(), s.byte_len as usize)
}

#[inline]
pub(crate) unsafe fn read_slice<'a, T>(s: sys::openxml_slice_t) -> &'a [T] {
    if s.ptr.is_null() || s.len == 0 {
        return &[];
    }
    let expected = core::mem::size_of::<T>();
    if s.elem_stride != 0 && s.elem_stride as usize != expected {
        return &[];
    }
    core::slice::from_raw_parts(s.ptr.cast::<T>(), s.len as usize)
}
