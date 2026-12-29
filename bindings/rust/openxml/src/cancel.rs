//! Cooperative cancellation token shared safely across threads.

use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::env::EnvInner;
use crate::error::{Error, Result};

/// Cooperative cancellation token bound to an [`Environment`](crate::Environment).
///
/// Thread safety: `Send + Sync`. The underlying engine token uses an atomic
/// flag and bucket-synchronized registry pinning.
pub struct CancelToken {
    raw: NonNull<sys::openxml_cancel_t>,
    _env: Arc<EnvInner>,
}

// SAFETY: `openxml_cancel_request` and `openxml_cancel_poll` operate on an
// atomic boolean behind the engine's synchronized handle registry.
unsafe impl Send for CancelToken {}
// SAFETY: Concurrent `cancel()` and `is_cancelled()` calls are explicitly
// thread-safe in the C ABI.
unsafe impl Sync for CancelToken {}

impl CancelToken {
    pub(crate) fn new(raw: NonNull<sys::openxml_cancel_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, _env: env }
    }

    #[inline]
    pub(crate) fn as_ptr(&self) -> *const sys::openxml_cancel_t {
        self.raw.as_ptr()
    }

    /// Signal cooperative cancellation to any operation polling this token.
    pub fn cancel(&self) -> Result<()> {
        let rc = unsafe { sys::openxml_cancel_request(self.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    /// Return `true` if cancellation has been requested.
    pub fn is_cancelled(&self) -> bool {
        unsafe { sys::openxml_cancel_poll(self.raw.as_ptr()) == sys::OPENXML_ERR_CANCELLED }
    }
}

impl Drop for CancelToken {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_cancel_release(self.raw.as_ptr());
        }
    }
}
