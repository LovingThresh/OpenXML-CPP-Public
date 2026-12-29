//! Live host session bridge with atomic Take/Attach ownership and dual-factor fencing.

use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::cancel::CancelToken;
use crate::doc::ReadView;
use crate::env::{EnvInner, SessionKind};
use crate::error::{Error, Result};
use crate::lease::BlobLease;
use crate::result::QueryResult;
use crate::to_c_str;

/// Bitmask permissions intersected across document, session, and host fence.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct SessionPerms(pub u32);

impl SessionPerms {
    pub const READ: Self = Self(sys::OPENXML_SESSION_PERM_READ);
    pub const WRITE: Self = Self(sys::OPENXML_SESSION_PERM_WRITE);
    pub const STAGE: Self = Self(sys::OPENXML_SESSION_PERM_STAGE);
    pub const RAW_XML: Self = Self(sys::OPENXML_SESSION_PERM_RAW_XML);
    pub const EXTERNAL_IO: Self = Self(sys::OPENXML_SESSION_PERM_EXTERNAL_IO);
    pub const ALL: Self = Self(sys::OPENXML_SESSION_PERM_ALL);

    #[inline]
    pub const fn contains(self, other: Self) -> bool {
        (self.0 & other.0) == other.0
    }

    #[inline]
    pub const fn union(self, other: Self) -> Self {
        Self(self.0 | other.0)
    }
}

/// Host environment identifier for live sessions.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum HostKind {
    Generic,
    OfficeJs,
    WpsJsApi,
    Uno,
    OnlyOffice,
}

impl HostKind {
    fn as_u32(self) -> u32 {
        match self {
            Self::Generic => sys::OPENXML_LIVE_HOST_KIND_GENERIC,
            Self::OfficeJs => sys::OPENXML_LIVE_HOST_KIND_OFFICE_JS,
            Self::WpsJsApi => sys::OPENXML_LIVE_HOST_KIND_WPS_JSAPI,
            Self::Uno => sys::OPENXML_LIVE_HOST_KIND_UNO,
            Self::OnlyOffice => sys::OPENXML_LIVE_HOST_KIND_ONLYOFFICE,
        }
    }

    fn from_u32(v: u32) -> Self {
        match v {
            sys::OPENXML_LIVE_HOST_KIND_OFFICE_JS => Self::OfficeJs,
            sys::OPENXML_LIVE_HOST_KIND_WPS_JSAPI => Self::WpsJsApi,
            sys::OPENXML_LIVE_HOST_KIND_UNO => Self::Uno,
            sys::OPENXML_LIVE_HOST_KIND_ONLYOFFICE => Self::OnlyOffice,
            _ => Self::Generic,
        }
    }
}

/// Ownership mode used when creating a [`LiveSession`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AttachMode {
    Take,
    Attach,
}

/// Kind of minimal patch emitted for a live host.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum LivePatchKind {
    None,
    ReplaceFragmentFlatOpc,
    ReplaceXmlParts,
    ReloadDocument,
}

impl LivePatchKind {
    fn from_u32(v: u32) -> Self {
        match v {
            sys::OPENXML_LIVE_PATCH_KIND_REPLACE_FRAGMENT_FLAT_OPC => Self::ReplaceFragmentFlatOpc,
            sys::OPENXML_LIVE_PATCH_KIND_REPLACE_XML_PARTS => Self::ReplaceXmlParts,
            sys::OPENXML_LIVE_PATCH_KIND_RELOAD_DOCUMENT => Self::ReloadDocument,
            _ => Self::None,
        }
    }
}

/// Options for [`Document::take_session`](crate::Document::take_session) and
/// [`Document::attach_session`](crate::Document::attach_session).
#[derive(Debug, Default, Clone)]
pub struct SessionOptions {
    pub host_kind: Option<HostKind>,
    pub host_revision_token: Option<String>,
    pub target_part_uri: Option<String>,
    pub session_perms: Option<SessionPerms>,
    pub host_perms: Option<SessionPerms>,
}

impl SessionOptions {
    pub(crate) fn to_raw(&self) -> Result<sys::openxml_session_options_t> {
        let mut raw = sys::openxml_session_options_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_session_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(ref tok) = self.host_revision_token {
            raw.host_revision_token = to_c_str(tok)?;
            bits |= 1u64 << 0;
        }
        if let Some(ref part) = self.target_part_uri {
            raw.target_part_uri = to_c_str(part)?;
            bits |= 1u64 << 1;
        }
        if let Some(kind) = self.host_kind {
            raw.host_kind = kind.as_u32();
            bits |= 1u64 << 4;
        }
        if let Some(perms) = self.session_perms {
            raw.session_perms = perms.0;
            bits |= 1u64 << 5;
        }
        if let Some(perms) = self.host_perms {
            raw.host_perms = perms.0;
            bits |= 1u64 << 6;
        }
        raw.present_bits[0] = bits;
        Ok(raw)
    }
}

/// Dual-factor optimistic concurrency fence supplied by the host.
#[derive(Debug, Clone)]
pub struct HostFence {
    pub canonical_range_sha256: String,
    pub host_revision_token: Option<String>,
    pub expected_revision: Option<u64>,
    pub host_perms: Option<SessionPerms>,
}

impl HostFence {
    pub fn new(canonical_range_sha256: impl Into<String>) -> Self {
        Self {
            canonical_range_sha256: canonical_range_sha256.into(),
            host_revision_token: None,
            expected_revision: None,
            host_perms: None,
        }
    }

    pub fn host_token(mut self, token: impl Into<String>) -> Self {
        self.host_revision_token = Some(token.into());
        self
    }

    pub fn expected_revision(mut self, rev: u64) -> Self {
        self.expected_revision = Some(rev);
        self
    }

    pub fn host_perms(mut self, perms: SessionPerms) -> Self {
        self.host_perms = Some(perms);
        self
    }

    fn to_raw(&self) -> Result<sys::openxml_host_fence_t> {
        let mut raw = sys::openxml_host_fence_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_host_fence_t>() as u32;
        raw.canonical_range_sha256 = to_c_str(&self.canonical_range_sha256)?;
        let mut bits = 0u64;
        if let Some(ref tok) = self.host_revision_token {
            raw.host_revision_token = to_c_str(tok)?;
            bits |= 1u64 << 0;
        }
        if let Some(rev) = self.expected_revision {
            raw.expected_revision = rev;
            bits |= 1u64 << 1;
        }
        if let Some(perms) = self.host_perms {
            raw.host_perms = perms.0;
            bits |= 1u64 << 2;
        }
        raw.present_bits[0] = bits;
        Ok(raw)
    }
}

/// Snapshot of a [`LiveSession`]'s state and effective permission intersection.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SessionInfo {
    pub doc_revision: u64,
    pub base_revision: u64,
    pub attach_mode: AttachMode,
    pub host_kind: HostKind,
    pub doc_session: SessionKind,
    pub doc_perms: SessionPerms,
    pub session_perms: SessionPerms,
    pub host_perms: SessionPerms,
    pub effective_perms: SessionPerms,
    pub detached: bool,
    pub has_host_token: bool,
}

/// Metadata describing a materialized host patch.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct LivePatchInfo {
    pub base_revision: u64,
    pub target_revision: u64,
    pub payload_bytes: u64,
    pub patch_kind: LivePatchKind,
    pub change_scope: u32,
    pub changed_part_count: u32,
    pub fence_verified: bool,
}

/// Complete output of [`LiveSession::publish_patch`].
pub struct LivePatchOutcome {
    pub info: LivePatchInfo,
    pub payload: Option<BlobLease>,
    pub intent: Option<QueryResult>,
}

/// Thread-safe live host session handle.
///
/// Thread safety: `Send + Sync`. Internal state is guarded by `session->gate`
/// inside the C engine, and lock ordering ensures callbacks run outside locks.
pub struct LiveSession {
    raw: NonNull<sys::openxml_session_t>,
    env: Arc<EnvInner>,
}

// SAFETY: `openxml_session_t` synchronizes all fields with `gate` and pins
// document handles via the registry.
unsafe impl Send for LiveSession {}
// SAFETY: Concurrent calls to `info`, `canonical_sha256`, `check_fence`,
// `acquire_view`, `restrict_perms`, and `detach` are synchronized inside the C ABI.
unsafe impl Sync for LiveSession {}

impl LiveSession {
    pub(crate) fn new(raw: NonNull<sys::openxml_session_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, env }
    }

    pub fn info(&self) -> Result<SessionInfo> {
        let mut raw = sys::openxml_session_info_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_session_info_t>() as u32;
        let rc = unsafe { sys::openxml_session_info(self.raw.as_ptr(), &mut raw) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(SessionInfo {
            doc_revision: raw.doc_revision,
            base_revision: raw.base_revision,
            attach_mode: if raw.attach_mode == sys::OPENXML_SESSION_ATTACH_MODE_TAKE {
                AttachMode::Take
            } else {
                AttachMode::Attach
            },
            host_kind: HostKind::from_u32(raw.host_kind),
            doc_session: SessionKind::from_u32(raw.doc_session),
            doc_perms: SessionPerms(raw.doc_perms),
            session_perms: SessionPerms(raw.session_perms),
            host_perms: SessionPerms(raw.host_perms),
            effective_perms: SessionPerms(raw.effective_perms),
            detached: raw.detached != 0,
            has_host_token: raw.has_host_token != 0,
        })
    }

    pub fn canonical_sha256(&self) -> Result<String> {
        let mut buf = [0u8; 65];
        let rc = unsafe {
            sys::openxml_session_canonical_sha256(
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

    pub fn restrict_perms(&self, allowed: SessionPerms) -> Result<()> {
        let rc = unsafe { sys::openxml_session_restrict_perms(self.raw.as_ptr(), allowed.0) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn check_fence(&self, fence: &HostFence) -> Result<()> {
        let raw = fence.to_raw()?;
        let rc = unsafe { sys::openxml_session_check_fence(self.raw.as_ptr(), &raw) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn sync_fence(&self, fence: &HostFence) -> Result<()> {
        let raw = fence.to_raw()?;
        let rc = unsafe { sys::openxml_session_sync_fence(self.raw.as_ptr(), &raw) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn acquire_view(&self) -> Result<ReadView> {
        let mut out: *mut sys::openxml_view_t = core::ptr::null_mut();
        let rc = unsafe { sys::openxml_session_view_acquire(self.raw.as_ptr(), &mut out) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        let raw =
            NonNull::new(out).ok_or_else(|| Error::from_code(sys::OPENXML_ERR_INVALID_ARGUMENT))?;
        Ok(ReadView::new(raw, Arc::clone(&self.env)))
    }

    /// Execute an arbitrary IDL operation through the live session fence.
    ///
    /// # Safety
    /// `Req` and `Receipt` must match the exact C ABI v4 layout expected by `op_id`.
    pub unsafe fn exec_raw<Req, Receipt: Default>(
        &self,
        fence: &HostFence,
        op_id: u32,
        req: &Req,
        cancel: Option<&CancelToken>,
    ) -> Result<Receipt> {
        let raw_fence = fence.to_raw()?;
        let mut receipt = Receipt::default();
        let mut err_ptr: *mut sys::openxml_error_t = core::ptr::null_mut();
        let rc = sys::openxml_session_cmd_exec(
            self.raw.as_ptr(),
            &raw_fence,
            op_id,
            core::ptr::from_ref(req).cast::<core::ffi::c_void>(),
            core::ptr::from_mut(&mut receipt).cast::<core::ffi::c_void>(),
            &mut err_ptr,
            cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
        );
        if rc != sys::OPENXML_OK {
            return Err(Error::from_raw(rc, err_ptr));
        }
        Ok(receipt)
    }

    /// Materialize and verify a minimal patch against the host fence.
    pub fn publish_patch(
        &self,
        fence: &HostFence,
        cancel: Option<&CancelToken>,
    ) -> Result<LivePatchOutcome> {
        let raw_fence = fence.to_raw()?;
        let mut info = sys::openxml_live_patch_info_t::default();
        info.hdr.struct_size = core::mem::size_of::<sys::openxml_live_patch_info_t>() as u32;
        let mut payload: *mut sys::openxml_blob_lease_t = core::ptr::null_mut();
        let mut intent: *mut sys::openxml_result_t = core::ptr::null_mut();
        let mut err_ptr: *mut sys::openxml_error_t = core::ptr::null_mut();
        let rc = unsafe {
            sys::openxml_session_publish_patch(
                self.raw.as_ptr(),
                &raw_fence,
                None,
                core::ptr::null_mut(),
                &mut info,
                &mut payload,
                &mut intent,
                &mut err_ptr,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            if !payload.is_null() {
                unsafe { sys::openxml_blob_release(payload) };
            }
            if !intent.is_null() {
                unsafe { sys::openxml_result_release(intent) };
            }
            return Err(unsafe { Error::from_raw(rc, err_ptr) });
        }
        Ok(LivePatchOutcome {
            info: LivePatchInfo {
                base_revision: info.base_revision,
                target_revision: info.target_revision,
                payload_bytes: info.payload_bytes,
                patch_kind: LivePatchKind::from_u32(info.patch_kind),
                change_scope: info.change_scope,
                changed_part_count: info.changed_part_count,
                fence_verified: info.fence_verified != 0,
            },
            payload: NonNull::new(payload).map(|p| BlobLease::new(p, Arc::clone(&self.env))),
            intent: NonNull::new(intent).map(|p| QueryResult::new(p, Arc::clone(&self.env))),
        })
    }

    /// Explicitly detach the session from its underlying document.
    pub fn detach(&self) -> Result<()> {
        let rc = unsafe { sys::openxml_session_detach(self.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }
}

impl Drop for LiveSession {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_session_release(self.raw.as_ptr());
        }
    }
}
