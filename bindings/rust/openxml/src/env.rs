//! Isolated runtime environment, 7-account memory accounting, and package entry points.

use core::ptr::NonNull;
use core::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::sync::Arc;

use openxml_sys as sys;

use crate::cancel::CancelToken;
use crate::doc::Document;
use crate::error::{Error, Result};
use crate::stream::{
    SheetStreamReader, SheetStreamReaderOptions, SheetStreamWriter, SheetStreamWriterOptions,
    SlideReader, SlideReaderOptions, WordStoryReader, WordStoryReaderOptions,
};
use crate::{read_bytes, to_c_str};

/// The 7 isolated memory budget accounts owned by an [`Environment`].
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum BudgetAccount {
    SharedBaseline,
    PrivateChunks,
    Undo,
    Staging,
    Decompress,
    PinnedViews,
    BlobLeases,
}

impl BudgetAccount {
    pub const ALL: [Self; 7] = [
        Self::SharedBaseline,
        Self::PrivateChunks,
        Self::Undo,
        Self::Staging,
        Self::Decompress,
        Self::PinnedViews,
        Self::BlobLeases,
    ];

    pub fn as_u32(self) -> u32 {
        match self {
            Self::SharedBaseline => sys::OPENXML_BUDGET_SHARED_BASELINE,
            Self::PrivateChunks => sys::OPENXML_BUDGET_PRIVATE_CHUNKS,
            Self::Undo => sys::OPENXML_BUDGET_UNDO,
            Self::Staging => sys::OPENXML_BUDGET_STAGING,
            Self::Decompress => sys::OPENXML_BUDGET_DECOMPRESS,
            Self::PinnedViews => sys::OPENXML_BUDGET_PINNED_VIEWS,
            Self::BlobLeases => sys::OPENXML_BUDGET_BLOB_LEASES,
        }
    }
}

/// Current usage and configured ceiling for one budget account.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct BudgetStats {
    pub used: u64,
    pub limit: u64,
}

/// Configuration options for creating an [`Environment`].
#[derive(Debug, Default, Clone)]
pub struct EnvOptions {
    pub shared_baseline: Option<u64>,
    pub private_chunks: Option<u64>,
    pub undo: Option<u64>,
    pub staging: Option<u64>,
    pub decompress: Option<u64>,
    pub pinned_views: Option<u64>,
    pub blob_leases: Option<u64>,
}

impl EnvOptions {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn pinned_views(mut self, bytes: u64) -> Self {
        self.pinned_views = Some(bytes);
        self
    }

    pub fn blob_leases(mut self, bytes: u64) -> Self {
        self.blob_leases = Some(bytes);
        self
    }

    pub fn private_chunks(mut self, bytes: u64) -> Self {
        self.private_chunks = Some(bytes);
        self
    }

    pub fn staging(mut self, bytes: u64) -> Self {
        self.staging = Some(bytes);
        self
    }

    fn to_raw(&self) -> sys::openxml_env_options_t {
        let mut raw = sys::openxml_env_options_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_env_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(v) = self.shared_baseline {
            raw.shared_baseline = v;
            bits |= 1u64 << 0;
        }
        if let Some(v) = self.private_chunks {
            raw.private_chunks = v;
            bits |= 1u64 << 1;
        }
        if let Some(v) = self.undo {
            raw.undo = v;
            bits |= 1u64 << 2;
        }
        if let Some(v) = self.staging {
            raw.staging = v;
            bits |= 1u64 << 3;
        }
        if let Some(v) = self.decompress {
            raw.decompress = v;
            bits |= 1u64 << 4;
        }
        if let Some(v) = self.pinned_views {
            raw.pinned_views = v;
            bits |= 1u64 << 5;
        }
        if let Some(v) = self.blob_leases {
            raw.blob_leases = v;
            bits |= 1u64 << 6;
        }
        raw.present_bits[0] = bits;
        raw
    }
}

/// Container session kind (`package` vs. fragment `selection`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SessionKind {
    Package,
    Fragment,
}

impl SessionKind {
    pub(crate) fn as_u32(self) -> u32 {
        match self {
            Self::Package => sys::OPENXML_SESSION_PACKAGE,
            Self::Fragment => sys::OPENXML_SESSION_FRAGMENT,
        }
    }

    pub(crate) fn from_u32(v: u32) -> Self {
        if v == sys::OPENXML_SESSION_FRAGMENT {
            Self::Fragment
        } else {
            Self::Package
        }
    }
}

/// Extensible options for `open_zip_with` and `open_flat_with`.
#[derive(Debug, Default, Clone)]
pub struct OpenOptions {
    pub session: Option<SessionKind>,
}

impl OpenOptions {
    fn to_raw(&self) -> sys::openxml_open_options_t {
        let mut raw = sys::openxml_open_options_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_open_options_t>() as u32;
        if let Some(session) = self.session {
            raw.session = session.as_u32();
            raw.present_bits[0] |= 1u64 << 0;
        }
        raw
    }
}

/// Metadata for a single operation in the IDL-generated catalog.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct OperationMeta {
    pub op_id: u32,
    pub op_key: String,
    pub partition: String,
    pub legacy_name: String,
    pub wire_name: String,
    pub request_type: String,
    pub request_size: u32,
    pub request_min_size: u32,
    pub min_abi_minor: u8,
    pub payload_class: u8,
    pub mutates: bool,
    pub available: bool,
}

pub(crate) struct EnvInner {
    pub(crate) raw: NonNull<sys::openxml_env_t>,
    destroyed: AtomicBool,
    env_clones: AtomicUsize,
}

// SAFETY: `openxml_env_t` uses atomic reference counting, atomic recording flags,
// and synchronized per-bucket handle tables inside the engine.
unsafe impl Send for EnvInner {}
// SAFETY: All `Environment` methods are explicitly synchronized inside the C ABI.
unsafe impl Sync for EnvInner {}

impl Drop for EnvInner {
    fn drop(&mut self) {
        if !self.destroyed.load(Ordering::Acquire) {
            unsafe {
                let _ = sys::openxml_env_destroy(self.raw.as_ptr());
            }
        }
    }
}

/// Isolated execution environment owning budgets, handle leases, and security limits.
///
/// Cloning `Environment` shares the same underlying engine environment.
/// Child handles (`Document`, `ReadView`, `BlobLease`, `QueryResult`, `CancelToken`,
/// `Transaction`, `Stage`, stream cursors, and `LiveSession`) retain an internal
/// reference so the underlying `openxml_env_t` is never destroyed while any Rust
/// handle remains reachable.
///
/// Thread safety: `Send + Sync`.
pub struct Environment {
    inner: Arc<EnvInner>,
}

impl Clone for Environment {
    fn clone(&self) -> Self {
        self.inner.env_clones.fetch_add(1, Ordering::Relaxed);
        Self {
            inner: Arc::clone(&self.inner),
        }
    }
}

impl Drop for Environment {
    fn drop(&mut self) {
        self.inner.env_clones.fetch_sub(1, Ordering::AcqRel);
    }
}

impl core::fmt::Debug for Environment {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.debug_struct("Environment")
            .field("destroyed", &self.inner.destroyed.load(Ordering::Acquire))
            .field("env_clones", &self.inner.env_clones.load(Ordering::Acquire))
            .finish()
    }
}

impl Environment {
    /// Create an environment with default engine limits.
    pub fn new() -> Result<Self> {
        Self::create_raw(core::ptr::null())
    }

    /// Create an environment with explicit budget limits.
    pub fn with_options(opts: &EnvOptions) -> Result<Self> {
        let raw = opts.to_raw();
        Self::create_raw(&raw)
    }

    fn create_raw(opts: *const sys::openxml_env_options_t) -> Result<Self> {
        let mut out: *mut sys::openxml_env_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_env_create(opts, &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Self {
            inner: Arc::new(EnvInner {
                raw,
                destroyed: AtomicBool::new(false),
                env_clones: AtomicUsize::new(1),
            }),
        })
    }

    #[inline]
    pub(crate) fn as_ptr(&self) -> *mut sys::openxml_env_t {
        self.inner.raw.as_ptr()
    }

    /// Explicitly attempt to destroy this environment.
    ///
    /// If any clone or child handle is still alive, returns `Err((self, err))`
    /// with `ErrorCode::EnvBusy` (directly queried from the C engine when this
    /// is the sole `Environment` handle).
    pub fn try_destroy(self) -> std::result::Result<(), (Self, Error)> {
        if self.inner.env_clones.load(Ordering::Acquire) > 1 {
            return Err((self, Error::from_code(sys::OPENXML_ERR_ENV_BUSY)));
        }
        let rc = unsafe { sys::openxml_env_destroy(self.inner.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            self.inner.destroyed.store(true, Ordering::Release);
            Ok(())
        } else {
            Err((self, Error::from_code(rc)))
        }
    }

    /// Read usage and limit for one memory budget account.
    pub fn budget(&self, account: BudgetAccount) -> Result<BudgetStats> {
        let mut used = 0u64;
        let mut limit = 0u64;
        let rc = unsafe {
            sys::openxml_env_budget(self.as_ptr(), account.as_u32(), &mut used, &mut limit)
        };
        if rc == sys::OPENXML_OK {
            Ok(BudgetStats { used, limit })
        } else {
            Err(Error::from_code(rc))
        }
    }

    /// Snapshot all 7 memory budget accounts.
    pub fn all_budgets(&self) -> Result<[BudgetStats; 7]> {
        let mut out = [BudgetStats { used: 0, limit: 0 }; 7];
        for (slot, account) in out.iter_mut().zip(BudgetAccount::ALL) {
            *slot = self.budget(account)?;
        }
        Ok(out)
    }

    /// Enable or disable command flight recording for new documents.
    pub fn set_recording(&self, enabled: bool) -> Result<()> {
        let rc = unsafe { sys::openxml_env_record(self.as_ptr(), u32::from(enabled)) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    /// Validate raw OPC package bytes against security and container invariants.
    pub fn validate_package(&self, bytes: &[u8]) -> Result<()> {
        let rc = unsafe {
            sys::openxml_package_validate(
                self.as_ptr(),
                bytes.as_ptr().cast::<core::ffi::c_void>(),
                bytes.len() as u64,
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    /// Create an empty in-memory document.
    pub fn create_document(&self) -> Result<Document> {
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_doc_create(self.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a ZIP OPC container (`.docx`, `.xlsx`, `.pptx`).
    pub fn open_zip(&self, bytes: &[u8], cancel: Option<&CancelToken>) -> Result<Document> {
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_open_zip(
                self.as_ptr(),
                bytes.as_ptr().cast::<core::ffi::c_void>(),
                bytes.len() as u64,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a ZIP OPC container with extensible [`OpenOptions`].
    pub fn open_zip_with(
        &self,
        bytes: &[u8],
        opts: &OpenOptions,
        cancel: Option<&CancelToken>,
    ) -> Result<Document> {
        let raw_opts = opts.to_raw();
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_open_zip_ex(
                self.as_ptr(),
                bytes.as_ptr().cast::<core::ffi::c_void>(),
                bytes.len() as u64,
                &raw_opts,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a Flat OPC XML package or fragment selection.
    pub fn open_flat(
        &self,
        bytes: &[u8],
        session: SessionKind,
        cancel: Option<&CancelToken>,
    ) -> Result<Document> {
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_open_flat(
                self.as_ptr(),
                bytes.as_ptr().cast::<core::ffi::c_void>(),
                bytes.len() as u64,
                session.as_u32(),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a Flat OPC XML package with extensible [`OpenOptions`].
    pub fn open_flat_with(
        &self,
        bytes: &[u8],
        opts: &OpenOptions,
        cancel: Option<&CancelToken>,
    ) -> Result<Document> {
        let raw_opts = opts.to_raw();
        let mut out: *mut sys::openxml_doc_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_doc_open_flat_ex(
                self.as_ptr(),
                bytes.as_ptr().cast::<core::ffi::c_void>(),
                bytes.len() as u64,
                &raw_opts,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(Document::new(raw, Arc::clone(&self.inner)))
    }

    /// Create a cooperative cancellation token bound to this environment.
    pub fn create_cancel_token(&self) -> Result<CancelToken> {
        let mut out: *mut sys::openxml_cancel_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_cancel_create(self.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(CancelToken::new(raw, Arc::clone(&self.inner)))
    }

    /// Create a bounded-memory streaming `.xlsx` writer.
    pub fn create_sheet_stream_writer(
        &self,
        path: &str,
        opts: Option<&SheetStreamWriterOptions>,
        cancel: Option<&CancelToken>,
    ) -> Result<SheetStreamWriter> {
        let c_path = to_c_str(path)?;
        let raw_opts = opts.map(SheetStreamWriterOptions::to_raw).transpose()?;
        let mut out: *mut sys::openxml_sheet_stream_writer_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_sheet_stream_writer_create(
                self.as_ptr(),
                &c_path,
                raw_opts.as_ref().map_or(core::ptr::null(), |r| r),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(SheetStreamWriter::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a bounded-memory streaming `.xlsx` reader.
    pub fn open_sheet_stream_reader(
        &self,
        path: &str,
        opts: Option<&SheetStreamReaderOptions>,
        cancel: Option<&CancelToken>,
    ) -> Result<SheetStreamReader> {
        let c_path = to_c_str(path)?;
        let raw_opts = opts.map(SheetStreamReaderOptions::to_raw).transpose()?;
        let mut out: *mut sys::openxml_sheet_stream_reader_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_sheet_stream_reader_open(
                self.as_ptr(),
                &c_path,
                raw_opts.as_ref().map_or(core::ptr::null(), |r| r),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(SheetStreamReader::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a bounded-memory streaming `.pptx` slide reader.
    pub fn open_slide_reader(
        &self,
        path: &str,
        opts: Option<&SlideReaderOptions>,
        cancel: Option<&CancelToken>,
    ) -> Result<SlideReader> {
        let c_path = to_c_str(path)?;
        let raw_opts = opts.map(SlideReaderOptions::to_raw);
        let mut out: *mut sys::openxml_slide_reader_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_slide_reader_open(
                self.as_ptr(),
                &c_path,
                raw_opts.as_ref().map_or(core::ptr::null(), |r| r),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(SlideReader::new(raw, Arc::clone(&self.inner)))
    }

    /// Open a bounded-memory streaming `.docx` story reader.
    pub fn open_word_story_reader(
        &self,
        path: &str,
        opts: Option<&WordStoryReaderOptions>,
        cancel: Option<&CancelToken>,
    ) -> Result<WordStoryReader> {
        let c_path = to_c_str(path)?;
        let raw_opts = opts.map(WordStoryReaderOptions::to_raw).transpose()?;
        let mut out: *mut sys::openxml_word_story_reader_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_word_story_reader_open(
                self.as_ptr(),
                &c_path,
                raw_opts.as_ref().map_or(core::ptr::null(), |r| r),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
                &mut out,
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(WordStoryReader::new(raw, Arc::clone(&self.inner)))
    }
}

/// Return `true` when zero live environments remain in the loaded engine.
#[inline]
pub fn can_unload() -> bool {
    unsafe { sys::openxml_can_unload() != 0 }
}

/// Total number of operations registered in the IDL-generated catalog.
#[inline]
pub fn operation_count() -> u32 {
    unsafe { sys::openxml_operation_count() }
}

/// Inspect catalog metadata for one operation by index.
pub fn operation_at(index: u32) -> Option<OperationMeta> {
    let ptr = unsafe { sys::openxml_operation_at(index) };
    if ptr.is_null() {
        return None;
    }
    let info = unsafe { &*ptr };
    Some(OperationMeta {
        op_id: info.op_id,
        op_key: String::from_utf8_lossy(unsafe { read_bytes(info.op_key) }).into_owned(),
        partition: String::from_utf8_lossy(unsafe { read_bytes(info.partition) }).into_owned(),
        legacy_name: String::from_utf8_lossy(unsafe { read_bytes(info.legacy_name) }).into_owned(),
        wire_name: String::from_utf8_lossy(unsafe { read_bytes(info.wire_name) }).into_owned(),
        request_type: String::from_utf8_lossy(unsafe { read_bytes(info.request_type) })
            .into_owned(),
        request_size: info.request_size,
        request_min_size: info.request_min_size,
        min_abi_minor: info.min_abi_minor,
        payload_class: info.payload_class,
        mutates: info.mutates != 0,
        available: info.available != 0,
    })
}

/// Validate a durable object identifier record.
pub fn validate_durable_uid(uid: &sys::openxml_durable_uid_t) -> Result<()> {
    let rc = unsafe { sys::openxml_durable_uid_validate(uid) };
    if rc == sys::OPENXML_OK {
        Ok(())
    } else {
        Err(Error::from_code(rc))
    }
}
