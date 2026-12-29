//! Document, ReadView, Transaction, and Stage RAII handles.

use core::cell::Cell;
use core::marker::PhantomData;
use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::cancel::CancelToken;
use crate::env::{EnvInner, SessionKind};
use crate::error::{Error, Result};
use crate::lease::BlobLease;
use crate::result::QueryResult;
use crate::session::{LiveSession, SessionOptions};
use crate::{read_bytes, to_c_str};

/// Document writer state machine values matching `OPENXML_DOC_STATE_*`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DocState {
    Ready,
    Editing,
    Pending,
    Publishing,
    Restoring,
    Quarantined,
}

impl DocState {
    fn from_u32(v: u32) -> Self {
        match v {
            sys::OPENXML_DOC_STATE_EDITING => Self::Editing,
            sys::OPENXML_DOC_STATE_PENDING => Self::Pending,
            sys::OPENXML_DOC_STATE_PUBLISHING => Self::Publishing,
            sys::OPENXML_DOC_STATE_RESTORING => Self::Restoring,
            sys::OPENXML_DOC_STATE_QUARANTINED => Self::Quarantined,
            _ => Self::Ready,
        }
    }
}

/// Extensible document metadata summary.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DocInfo {
    pub revision: u64,
    pub part_count: u32,
    pub session: SessionKind,
    pub has_digital_signatures: bool,
    pub encrypted: bool,
}

/// Revision pin token used for optimistic concurrency and `changes_since`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct BorrowToken {
    pub root: u64,
    pub revision: u64,
}

impl BorrowToken {
    pub(crate) fn as_raw(self) -> sys::openxml_borrow_t {
        sys::openxml_borrow_t {
            root: self.root,
            revision: self.revision,
        }
    }
}

/// Snapshot of active pinned read views for a document.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ViewPins {
    pub count: u64,
    pub oldest_active_view_id: u64,
    pub oldest_revision: u64,
    pub revision_lag: u64,
}

/// One changed part entry reported by [`ReadView::changes_since`].
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PartChange {
    pub uri: String,
    pub generation: u64,
    pub kind: u32,
}

/// Owned diff summary between two revisions.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ChangeSet {
    pub root: u64,
    pub base_revision: u64,
    pub revision: u64,
    pub scope: u32,
    pub count: u32,
    pub truncated: bool,
    pub parts: Vec<PartChange>,
}

/// One differential validation finding owned in Rust.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ValidationIssue {
    pub path_id: u64,
    pub code: u32,
    pub part_index: u32,
    pub occurrence: u32,
    pub introduced: bool,
}

/// Owned differential validation report.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ValidationReport {
    pub historical: u64,
    pub current: u64,
    pub introduced: u64,
    pub reported: u32,
    pub truncated: bool,
    pub issues: Vec<ValidationIssue>,
}

impl ValidationReport {
    #[inline]
    pub fn is_clean(&self) -> bool {
        self.historical == 0 && self.current == 0 && self.introduced == 0
    }

    #[inline]
    pub fn no_regressions(&self) -> bool {
        self.introduced == 0
    }
}

/// Savepoint identifier returned by [`Transaction::savepoint`].
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct SavepointId(pub u64);

/// Serialization format for [`Transaction::stage`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum StageFormat {
    Zip,
    Flat,
    Snapshot,
}

impl StageFormat {
    fn as_u32(self) -> u32 {
        match self {
            Self::Zip => sys::OPENXML_STAGE_FORMAT_ZIP,
            Self::Flat => sys::OPENXML_STAGE_FORMAT_FLAT,
            Self::Snapshot => sys::OPENXML_STAGE_FORMAT_SNAPSHOT,
        }
    }
}

/// Compound idempotency key for staging and publication.
#[derive(Debug, Clone)]
pub struct PublishKey {
    pub principal_id: String,
    pub session_epoch: u64,
    pub client_idempotency_key: String,
}

/// Publication delivery outcome matching `OPENXML_PUBLISH_OUTCOME_*`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PublishOutcome {
    NotPublished,
    Published,
    Uncertain,
}

impl PublishOutcome {
    fn from_u32(v: u32) -> Self {
        match v {
            sys::OPENXML_PUBLISH_OUTCOME_PUBLISHED => Self::Published,
            sys::OPENXML_PUBLISH_OUTCOME_UNCERTAIN => Self::Uncertain,
            _ => Self::NotPublished,
        }
    }
}

/// Receipt returned when finalizing a [`Stage`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PublishReceipt {
    pub revision: u64,
    pub written: u64,
    pub outcome: PublishOutcome,
    pub replayed: bool,
}

impl PublishReceipt {
    fn from_raw(r: &sys::openxml_publish_receipt_t) -> Self {
        Self {
            revision: r.revision,
            written: r.written,
            outcome: PublishOutcome::from_u32(r.outcome),
            replayed: r.replayed != 0,
        }
    }
}

/// Safe Rust callback sink for [`Stage::finalize_stream`].
pub trait StreamSink {
    fn write(&mut self, data: &[u8]) -> usize;
    fn commit(&mut self) -> PublishOutcome {
        PublishOutcome::Published
    }
    fn abort(&mut self) {}
}

/// Primary owning document handle backed by an immutable MVCC root and writer mutex.
///
/// Thread safety: `Send + Sync`.
pub struct Document {
    raw: NonNull<sys::openxml_doc_t>,
    env: Arc<EnvInner>,
}

// SAFETY: `openxml_doc_t` protects mutable state with `doc->gate` and uses
// registry pinning for every C ABI entry point.
unsafe impl Send for Document {}
// SAFETY: Concurrent reads, view acquisitions, and transactional attempts are
// synchronized by `doc->gate`.
unsafe impl Sync for Document {}

impl Document {
    pub(crate) fn new(raw: NonNull<sys::openxml_doc_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, env }
    }

    pub fn state(&self) -> Result<(DocState, u64)> {
        let mut state = 0u32;
        let mut revision = 0u64;
        let rc = unsafe { sys::openxml_doc_state(self.raw.as_ptr(), &mut state, &mut revision) };
        if rc == sys::OPENXML_OK {
            Ok((DocState::from_u32(state), revision))
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn info(&self) -> Result<DocInfo> {
        let mut raw = sys::openxml_doc_info_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_doc_info_t>() as u32;
        let rc = unsafe { sys::openxml_doc_info(self.raw.as_ptr(), &mut raw) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(DocInfo {
            revision: raw.revision,
            part_count: raw.part_count,
            session: SessionKind::from_u32(raw.session),
            has_digital_signatures: raw.has_digital_signatures != 0,
            encrypted: raw.encrypted != 0,
        })
    }

    pub fn session_kind(&self) -> Result<SessionKind> {
        let mut session = 0u32;
        let rc = unsafe { sys::openxml_doc_session(self.raw.as_ptr(), &mut session) };
        if rc == sys::OPENXML_OK {
            Ok(SessionKind::from_u32(session))
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn borrow(&self) -> Result<BorrowToken> {
        let mut raw = sys::openxml_borrow_t::default();
        let rc = unsafe { sys::openxml_doc_borrow(self.raw.as_ptr(), &mut raw) };
        if rc == sys::OPENXML_OK {
            Ok(BorrowToken {
                root: raw.root,
                revision: raw.revision,
            })
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn check_borrow(&self, token: &BorrowToken) -> Result<()> {
        let raw = token.as_raw();
        let rc = unsafe { sys::openxml_doc_check(self.raw.as_ptr(), &raw) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn restrict_writes(&self) -> Result<()> {
        let rc = unsafe { sys::openxml_doc_restrict_writes(self.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn validate(
        &self,
        tx: Option<&Transaction>,
        issue_capacity: u32,
        cancel: Option<&CancelToken>,
    ) -> Result<ValidationReport> {
        let mut report = sys::openxml_validation_report_t::default();
        let mut issues = vec![sys::openxml_validation_issue_t::default(); issue_capacity as usize];
        let rc = unsafe {
            sys::openxml_doc_validate(
                self.raw.as_ptr(),
                tx.map_or(core::ptr::null(), Transaction::as_ptr),
                &mut report,
                if issues.is_empty() {
                    core::ptr::null_mut()
                } else {
                    issues.as_mut_ptr()
                },
                issue_capacity,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        issues.truncate(report.reported as usize);
        let issues = issues
            .into_iter()
            .map(|i| ValidationIssue {
                path_id: i.path_id,
                code: i.code,
                part_index: i.part_index,
                occurrence: i.occurrence,
                introduced: i.introduced != 0,
            })
            .collect();
        Ok(ValidationReport {
            historical: report.historical,
            current: report.current,
            introduced: report.introduced,
            reported: report.reported,
            truncated: report.truncated != 0,
            issues,
        })
    }

    pub fn part(&self, uri: &str, cancel: Option<&CancelToken>) -> Result<BlobLease> {
        let c_uri = to_c_str(uri)?;
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_part(
                self.raw.as_ptr(),
                &c_uri,
                &mut out,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(BlobLease::new(raw, Arc::clone(&self.env)))
    }

    pub fn save_zip(&self, cancel: Option<&CancelToken>) -> Result<BlobLease> {
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_save_zip(
                self.raw.as_ptr(),
                &mut out,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(BlobLease::new(raw, Arc::clone(&self.env)))
    }

    pub fn save_flat(&self, cancel: Option<&CancelToken>) -> Result<BlobLease> {
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_save_flat(
                self.raw.as_ptr(),
                &mut out,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(BlobLease::new(raw, Arc::clone(&self.env)))
    }

    pub fn snapshot(&self) -> Result<String> {
        let mut required = 0u64;
        let rc = unsafe {
            sys::openxml_doc_snapshot(self.raw.as_ptr(), core::ptr::null_mut(), 0, &mut required)
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let cap = usize::try_from(required)
            .map_err(|_| Error::from_code(sys::OPENXML_ERR_BUDGET_EXCEEDED))?;
        let mut buf = vec![0u8; cap];
        let rc = unsafe {
            sys::openxml_doc_snapshot(
                self.raw.as_ptr(),
                buf.as_mut_ptr().cast::<core::ffi::c_char>(),
                required,
                &mut required,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        buf.truncate(required as usize);
        String::from_utf8(buf).map_err(|_| Error::from_code(sys::OPENXML_ERR_INVALID_UTF8_OR_XML))
    }

    pub fn replay(&self) -> Result<Document> {
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_doc_replay(self.raw.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.env)))
    }

    pub fn acquire_view(&self) -> Result<ReadView> {
        let mut out: *mut sys::openxml_view_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_view_acquire(self.raw.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(ReadView::new(raw, Arc::clone(&self.env)))
    }

    pub fn view_pins(&self) -> Result<ViewPins> {
        let mut raw = sys::openxml_view_pins_t::default();
        let rc = unsafe { sys::openxml_doc_view_pins(self.raw.as_ptr(), &mut raw) };
        if rc == sys::OPENXML_OK {
            Ok(ViewPins {
                count: raw.count,
                oldest_active_view_id: raw.oldest_active_view_id,
                oldest_revision: raw.oldest_revision,
                revision_lag: raw.revision_lag,
            })
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn begin_tx(&self, expected: Option<&BorrowToken>) -> Result<Transaction> {
        let raw_expected = expected.map(|b| b.as_raw());
        let mut out: *mut sys::openxml_tx_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_tx_begin(
                self.raw.as_ptr(),
                raw_expected.as_ref().map_or(core::ptr::null(), |b| b),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Transaction::new(raw, Arc::clone(&self.env)))
    }

    /// Transfer exclusive document ownership into a [`LiveSession`].
    pub fn take_session(self, opts: Option<&SessionOptions>) -> Result<LiveSession> {
        let raw_opts = opts.map(SessionOptions::to_raw).transpose()?;
        let mut out: *mut sys::openxml_session_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_session_take(
                self.raw.as_ptr(),
                raw_opts.as_ref().map_or(core::ptr::null(), |o| o),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(LiveSession::new(raw, Arc::clone(&self.env)))
    }

    /// Attach a weak [`LiveSession`] referencing this document.
    pub fn attach_session(&self, opts: Option<&SessionOptions>) -> Result<LiveSession> {
        let raw_opts = opts.map(SessionOptions::to_raw).transpose()?;
        let mut out: *mut sys::openxml_session_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_session_attach(
                self.raw.as_ptr(),
                raw_opts.as_ref().map_or(core::ptr::null(), |o| o),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(LiveSession::new(raw, Arc::clone(&self.env)))
    }

    /// Execute any mutating IDL operation directly against this document.
    ///
    /// # Safety
    /// `Req` and `Receipt` must match the exact C ABI v4 layout expected by `op_id`.
    pub unsafe fn exec_raw<Req, Receipt: Default>(
        &self,
        tx: Option<&mut Transaction>,
        op_id: u32,
        req: &Req,
        cancel: Option<&CancelToken>,
    ) -> Result<Receipt> {
        let mut receipt = Receipt::default();
        let mut err_ptr: *mut sys::openxml_error_t = core::ptr::null_mut();
        let rc = if let Some(cancel) = cancel {
            sys::openxml_cmd_exec_cancelable(
                self.raw.as_ptr(),
                tx.map_or(core::ptr::null_mut(), |t| t.raw.as_ptr()),
                op_id,
                core::ptr::from_ref(req).cast::<core::ffi::c_void>(),
                core::ptr::from_mut(&mut receipt).cast::<core::ffi::c_void>(),
                &mut err_ptr,
                cancel.as_ptr(),
            )
        } else {
            sys::openxml_cmd_exec(
                self.raw.as_ptr(),
                tx.map_or(core::ptr::null_mut(), |t| t.raw.as_ptr()),
                op_id,
                core::ptr::from_ref(req).cast::<core::ffi::c_void>(),
                core::ptr::from_mut(&mut receipt).cast::<core::ffi::c_void>(),
                &mut err_ptr,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_raw(rc, err_ptr));
        }
        Ok(receipt)
    }
}

impl Drop for Document {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_doc_release(self.raw.as_ptr());
        }
    }
}

/// Immutable fixed-revision MVCC read view.
///
/// Thread safety: `Send + Sync`.
pub struct ReadView {
    raw: NonNull<sys::openxml_view_t>,
    env: Arc<EnvInner>,
}

// SAFETY: `openxml_view_t` wraps an immutable snapshot tracked by the engine's
// reader-lane synchronized handle table.
unsafe impl Send for ReadView {}
// SAFETY: Concurrent reads across threads against a pinned `ReadView` are
// explicitly supported and lock-isolated per lane.
unsafe impl Sync for ReadView {}

impl ReadView {
    pub(crate) fn new(raw: NonNull<sys::openxml_view_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, env }
    }

    pub fn borrow(&self) -> Result<BorrowToken> {
        let mut raw = sys::openxml_borrow_t::default();
        let rc = unsafe { sys::openxml_view_borrow(self.raw.as_ptr(), &mut raw) };
        if rc == sys::OPENXML_OK {
            Ok(BorrowToken {
                root: raw.root,
                revision: raw.revision,
            })
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn changes_since(&self, base: &BorrowToken, capacity: u32) -> Result<ChangeSet> {
        let raw_base = base.as_raw();
        let mut summary = sys::openxml_change_set_t::default();
        let mut raw_parts = vec![sys::openxml_part_change_t::default(); capacity as usize];
        let rc = unsafe {
            sys::openxml_view_changes(
                self.raw.as_ptr(),
                &raw_base,
                &mut summary,
                if raw_parts.is_empty() {
                    core::ptr::null_mut()
                } else {
                    raw_parts.as_mut_ptr()
                },
                capacity,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        raw_parts.truncate(summary.reported as usize);
        let parts = raw_parts
            .into_iter()
            .map(|p| PartChange {
                uri: String::from_utf8_lossy(unsafe { read_bytes(p.uri) }).into_owned(),
                generation: p.generation,
                kind: p.kind,
            })
            .collect();
        Ok(ChangeSet {
            root: summary.root,
            base_revision: summary.base_revision,
            revision: summary.revision,
            scope: summary.scope,
            count: summary.count,
            truncated: summary.truncated != 0,
            parts,
        })
    }

    pub fn snapshot(&self) -> Result<String> {
        let mut required = 0u64;
        let rc = unsafe {
            sys::openxml_view_snapshot(self.raw.as_ptr(), core::ptr::null_mut(), 0, &mut required)
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let cap = usize::try_from(required)
            .map_err(|_| Error::from_code(sys::OPENXML_ERR_BUDGET_EXCEEDED))?;
        let mut buf = vec![0u8; cap];
        let rc = unsafe {
            sys::openxml_view_snapshot(
                self.raw.as_ptr(),
                buf.as_mut_ptr().cast::<core::ffi::c_char>(),
                required,
                &mut required,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        buf.truncate(required as usize);
        String::from_utf8(buf).map_err(|_| Error::from_code(sys::OPENXML_ERR_INVALID_UTF8_OR_XML))
    }

    pub fn part(&self, uri: &str, cancel: Option<&CancelToken>) -> Result<BlobLease> {
        let c_uri = to_c_str(uri)?;
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_part(
                self.raw.as_ptr(),
                &c_uri,
                &mut out,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(BlobLease::new(raw, Arc::clone(&self.env)))
    }

    pub fn inspect_word_style(&self, target_locator: &str) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_word_inspect_style_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_word_inspect_style_t>() as u32;
        req.target_locator = to_c_str(target_locator)?;
        let mut out: *mut sys::openxml_result_t = core::ptr::null_mut();
        let mut err: *mut sys::openxml_error_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_inspect_word_style(self.raw.as_ptr(), &req, &mut out, &mut err)
        };
        if rc != sys::OPENXML_OK {
            return Err(unsafe { Error::from_raw(rc, err) });
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(QueryResult::new(raw, Arc::clone(&self.env)))
    }

    /// Execute any read-only IDL query directly against this fixed view.
    ///
    /// # Safety
    /// `Req` must match the exact C ABI v4 request struct expected by `op_id`.
    pub unsafe fn exec_raw<Req>(&self, op_id: u32, req: &Req) -> Result<QueryResult> {
        let mut out: *mut sys::openxml_result_t = core::ptr::null_mut();
        let mut err: *mut sys::openxml_error_t = core::ptr::null_mut();
        let rc = sys::openxml_view_exec(
            self.raw.as_ptr(),
            op_id,
            core::ptr::from_ref(req).cast::<core::ffi::c_void>(),
            &mut out,
            &mut err,
        );
        if rc != sys::OPENXML_OK {
            return Err(Error::from_raw(rc, err));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(QueryResult::new(raw, Arc::clone(&self.env)))
    }

    fn finish_result(
        &self,
        rc: i32,
        out: *mut sys::openxml_result_t,
        err: *mut sys::openxml_error_t,
    ) -> Result<QueryResult> {
        if rc != sys::OPENXML_OK {
            return Err(unsafe { Error::from_raw(rc, err) });
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(QueryResult::new(raw, Arc::clone(&self.env)))
    }

    pub fn project_sheet_layout(
        &self,
        query: Option<&sys::openxml_sheet_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_sheet_layout(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_sheet_styles(
        &self,
        query: Option<&sys::openxml_sheet_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_sheet_styles(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_sheet_values(
        &self,
        query: Option<&sys::openxml_sheet_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_sheet_values(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_deck_presentation(&self) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_deck_presentation(self.raw.as_ptr(), &mut out, &mut err)
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_deck_slide(
        &self,
        query: Option<&sys::openxml_deck_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_deck_slide(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_styles(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_styles(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_numbering(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_numbering(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_layout(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_layout(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_tables(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_tables(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_text(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_text(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_fields(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_fields(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_bookmarks(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_bookmarks(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }

    pub fn project_word_media(
        &self,
        query: Option<&sys::openxml_word_render_query_t>,
    ) -> Result<QueryResult> {
        let mut out = core::ptr::null_mut();
        let mut err = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_view_project_word_media(
                self.raw.as_ptr(),
                query.map_or(core::ptr::null(), core::ptr::from_ref),
                &mut out,
                &mut err,
            )
        };
        self.finish_result(rc, out, err)
    }
}

impl Drop for ReadView {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_view_release(self.raw.as_ptr());
        }
    }
}

/// Exclusive write transaction that automatically rolls back on `Drop`.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::Transaction>();
/// ```
pub struct Transaction {
    pub(crate) raw: NonNull<sys::openxml_tx_t>,
    env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Ownership of an uncommitted transaction can move to another thread;
// all engine calls lock the owning document's `gate`.
unsafe impl Send for Transaction {}

impl Transaction {
    pub(crate) fn new(raw: NonNull<sys::openxml_tx_t>, env: Arc<EnvInner>) -> Self {
        Self {
            raw,
            env,
            _not_sync: PhantomData,
        }
    }

    #[inline]
    pub(crate) fn as_ptr(&self) -> *const sys::openxml_tx_t {
        self.raw.as_ptr()
    }

    pub fn write_xml(&mut self, uri: &str, xml: &str, cancel: Option<&CancelToken>) -> Result<()> {
        let c_uri = to_c_str(uri)?;
        let c_xml = to_c_str(xml)?;
        let rc = unsafe {
            sys::openxml_tx_write_xml(
                self.raw.as_ptr(),
                &c_uri,
                &c_xml,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn savepoint(&mut self) -> Result<SavepointId> {
        let mut id = 0u64;
        let rc = unsafe { sys::openxml_tx_savepoint(self.raw.as_ptr(), &mut id) };
        if rc == sys::OPENXML_OK {
            Ok(SavepointId(id))
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn rollback_to(&mut self, id: SavepointId) -> Result<()> {
        let rc = unsafe { sys::openxml_tx_rollback_to(self.raw.as_ptr(), id.0) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn prepare(&mut self, cancel: Option<&CancelToken>) -> Result<u64> {
        let mut candidate = 0u64;
        let rc = unsafe {
            sys::openxml_tx_prepare(
                self.raw.as_ptr(),
                &mut candidate,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(candidate)
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn publish(self, candidate: u64) -> Result<()> {
        let rc = unsafe { sys::openxml_tx_publish(self.raw.as_ptr(), candidate) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn commit(mut self, cancel: Option<&CancelToken>) -> Result<()> {
        let candidate = self.prepare(cancel)?;
        self.publish(candidate)
    }

    pub fn rollback(self) -> Result<()> {
        let rc = unsafe { sys::openxml_tx_rollback(self.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn stage(
        self,
        format: StageFormat,
        key: Option<&PublishKey>,
        dry_run: bool,
        cancel: Option<&CancelToken>,
    ) -> Result<Stage> {
        let raw_key = match key {
            Some(k) => Some(sys::openxml_publish_key_t {
                principal_id: to_c_str(&k.principal_id)?,
                session_epoch: k.session_epoch,
                client_idempotency_key: to_c_str(&k.client_idempotency_key)?,
            }),
            None => None,
        };
        let mut out: *mut sys::openxml_stage_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_tx_stage(
                self.raw.as_ptr(),
                format.as_u32(),
                raw_key.as_ref().map_or(core::ptr::null(), |k| k),
                u32::from(dry_run),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Stage::new(raw, Arc::clone(&self.env)))
    }
}

impl Drop for Transaction {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_tx_release(self.raw.as_ptr());
        }
    }
}

/// Staged publication candidate supporting preview, SHA-256 inspection, and
/// atomic memory/file/stream finalization.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::Stage>();
/// ```
pub struct Stage {
    raw: NonNull<sys::openxml_stage_t>,
    env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Exclusive ownership of a staged candidate may move between threads.
unsafe impl Send for Stage {}

impl Stage {
    pub(crate) fn new(raw: NonNull<sys::openxml_stage_t>, env: Arc<EnvInner>) -> Self {
        Self {
            raw,
            env,
            _not_sync: PhantomData,
        }
    }

    pub fn preview(&self) -> Result<BlobLease> {
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_stage_preview(self.raw.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(BlobLease::new(raw, Arc::clone(&self.env)))
    }

    pub fn sha256(&self) -> Result<String> {
        let mut buf = [0u8; 65];
        let rc = unsafe {
            sys::openxml_stage_sha256(
                self.raw.as_ptr(),
                buf.as_mut_ptr().cast::<core::ffi::c_char>(),
                buf.len() as u32,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let end = buf.iter().position(|&b| b == 0).unwrap_or(64);
        String::from_utf8(buf[..end].to_vec())
            .map_err(|_| Error::from_code(sys::OPENXML_ERR_INVALID_UTF8_OR_XML))
    }

    pub fn finalize_memory(self) -> Result<(BlobLease, PublishReceipt)> {
        let mut out: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let mut receipt = sys::openxml_publish_receipt_t::default();
        let rc = unsafe {
            sys::openxml_stage_finalize_memory(self.raw.as_ptr(), &mut out, &mut receipt)
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok((
            BlobLease::new(raw, Arc::clone(&self.env)),
            PublishReceipt::from_raw(&receipt),
        ))
    }

    pub fn finalize_file(
        self,
        path: &str,
        expected_sha256: Option<&str>,
    ) -> Result<PublishReceipt> {
        let c_path = to_c_str(path)?;
        let c_expected = expected_sha256.map(to_c_str).transpose()?;
        let mut receipt = sys::openxml_publish_receipt_t::default();
        let rc = unsafe {
            sys::openxml_stage_finalize_file(
                self.raw.as_ptr(),
                &c_path,
                c_expected.as_ref().map_or(core::ptr::null(), |e| e),
                &mut receipt,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(PublishReceipt::from_raw(&receipt))
    }

    pub fn finalize_stream<S: StreamSink>(self, sink: &mut S) -> Result<PublishReceipt> {
        unsafe extern "C" fn write_cb<S: StreamSink>(
            ctx: *mut core::ffi::c_void,
            data: *const core::ffi::c_void,
            size: u64,
        ) -> u64 {
            let sink = &mut *ctx.cast::<S>();
            let slice = if data.is_null() || size == 0 {
                &[]
            } else {
                let Ok(len) = usize::try_from(size) else {
                    return 0;
                };
                core::slice::from_raw_parts(data.cast::<u8>(), len)
            };
            std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| sink.write(slice) as u64))
                .unwrap_or(0)
        }

        unsafe extern "C" fn commit_cb<S: StreamSink>(ctx: *mut core::ffi::c_void) -> u32 {
            let sink = &mut *ctx.cast::<S>();
            let outcome = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| sink.commit()))
                .unwrap_or(PublishOutcome::Uncertain);
            match outcome {
                PublishOutcome::Published => sys::OPENXML_PUBLISH_OUTCOME_PUBLISHED,
                PublishOutcome::NotPublished => sys::OPENXML_PUBLISH_OUTCOME_NOT_PUBLISHED,
                PublishOutcome::Uncertain => sys::OPENXML_PUBLISH_OUTCOME_UNCERTAIN,
            }
        }

        unsafe extern "C" fn abort_cb<S: StreamSink>(ctx: *mut core::ffi::c_void) {
            let sink = &mut *ctx.cast::<S>();
            let _ = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| sink.abort()));
        }

        let mut receipt = sys::openxml_publish_receipt_t::default();
        let rc = unsafe {
            sys::openxml_stage_finalize_stream(
                self.raw.as_ptr(),
                core::ptr::from_mut(sink).cast::<core::ffi::c_void>(),
                Some(write_cb::<S>),
                Some(commit_cb::<S>),
                Some(abort_cb::<S>),
                &mut receipt,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(PublishReceipt::from_raw(&receipt))
    }
}

impl Drop for Stage {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_stage_release(self.raw.as_ptr());
        }
    }
}
