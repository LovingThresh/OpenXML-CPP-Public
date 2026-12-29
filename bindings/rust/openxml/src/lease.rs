//! Immutable leased byte buffers returned by the OpenXML engine.

use core::ops::Deref;
use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::env::EnvInner;

/// Owning lease over immutable bytes accounted against the environment's
/// `blob_leases` budget.
///
/// The bytes remain valid even after the originating `Document` or `ReadView`
/// has been dropped. All borrowed slices returned by [`Self::as_bytes`] and
/// [`Self::as_str`] are strictly tied to `&self`.
///
/// Thread safety: `Send + Sync`.
pub struct BlobLease {
    raw: NonNull<sys::openxml_blob_lease_t>,
    _env: Arc<EnvInner>,
}

// SAFETY: `openxml_blob_lease_t` holds an immutable `ox::Blob` behind the
// engine's reference-counted handle registry; releasing happens only in `Drop`.
unsafe impl Send for BlobLease {}
// SAFETY: Concurrent reads through `openxml_blob_data` are immutable and
// synchronized by the handle registry.
unsafe impl Sync for BlobLease {}

impl BlobLease {
    pub(crate) fn new(raw: NonNull<sys::openxml_blob_lease_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, _env: env }
    }

    /// Borrow the leased bytes.
    ///
    /// ```compile_fail
    /// use openxml::{BlobLease, Environment};
    /// let env = Environment::new().unwrap();
    /// let doc = env.create_document().unwrap();
    /// let bytes: &[u8];
    /// {
    ///     let lease: BlobLease = doc.save_flat(None).unwrap();
    ///     bytes = lease.as_bytes();
    /// }
    /// let _ = bytes.len();
    /// ```
    pub fn as_bytes(&self) -> &[u8] {
        let mut ptr: *const core::ffi::c_void = core::ptr::null();
        let mut size: u64 = 0;
        let rc = unsafe { sys::openxml_blob_data(self.raw.as_ptr(), &mut ptr, &mut size) };
        if rc != sys::OPENXML_OK || ptr.is_null() || size == 0 {
            return &[];
        }
        let Ok(len) = usize::try_from(size) else {
            return &[];
        };
        unsafe { core::slice::from_raw_parts(ptr.cast::<u8>(), len) }
    }

    /// Borrow the leased bytes as UTF-8 text.
    pub fn as_str(&self) -> std::result::Result<&str, std::str::Utf8Error> {
        std::str::from_utf8(self.as_bytes())
    }

    /// Length of the leased buffer in bytes.
    #[inline]
    pub fn len(&self) -> usize {
        self.as_bytes().len()
    }

    /// Return `true` when the leased buffer has zero bytes.
    #[inline]
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// Copy the leased bytes into an owned `Vec<u8>`.
    #[inline]
    pub fn to_vec(&self) -> Vec<u8> {
        self.as_bytes().to_vec()
    }
}

impl Deref for BlobLease {
    type Target = [u8];

    #[inline]
    fn deref(&self) -> &[u8] {
        self.as_bytes()
    }
}

impl AsRef<[u8]> for BlobLease {
    #[inline]
    fn as_ref(&self) -> &[u8] {
        self.as_bytes()
    }
}

impl Drop for BlobLease {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_blob_release(self.raw.as_ptr());
        }
    }
}
