//! Structured error types mapped from the OpenXML C ABI v4 error domain.

use core::fmt;
use core::ptr::NonNull;
use openxml_sys as sys;

/// Convenience alias for fallible SDK calls.
pub type Result<T> = std::result::Result<T, Error>;

/// Machine-readable C ABI v4 status codes.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum ErrorCode {
    Ok,
    InvalidArgument,
    InvalidUtf8OrXml,
    AbiStructMismatch,
    UnsupportedRequired,
    FeatureDisabled,
    Validation,
    ReadOnly,
    StaleLocator,
    DocDetached,
    HostFenceConflict,
    MergeCellConflict,
    TxConflict,
    BudgetExceeded,
    ViewPinBudget,
    EnvBusy,
    MalformedArchive,
    SecurityLimit,
    EncryptedPackage,
    Cancelled,
    DocQuarantined,
    PublishUncertain,
    PublishIo,
    Unknown(i32),
}

impl ErrorCode {
    #[inline]
    pub fn from_i32(code: i32) -> Self {
        match code {
            sys::OPENXML_OK => Self::Ok,
            sys::OPENXML_ERR_INVALID_ARGUMENT => Self::InvalidArgument,
            sys::OPENXML_ERR_INVALID_UTF8_OR_XML => Self::InvalidUtf8OrXml,
            sys::OPENXML_ERR_ABI_STRUCT_MISMATCH => Self::AbiStructMismatch,
            sys::OPENXML_ERR_UNSUPPORTED_REQUIRED => Self::UnsupportedRequired,
            sys::OPENXML_ERR_FEATURE_DISABLED => Self::FeatureDisabled,
            sys::OPENXML_ERR_VALIDATION => Self::Validation,
            sys::OPENXML_ERR_READ_ONLY => Self::ReadOnly,
            sys::OPENXML_ERR_STALE_LOCATOR => Self::StaleLocator,
            sys::OPENXML_ERR_DOC_DETACHED => Self::DocDetached,
            sys::OPENXML_ERR_HOST_FENCE_CONFLICT => Self::HostFenceConflict,
            sys::OPENXML_ERR_MERGE_CELL_CONFLICT => Self::MergeCellConflict,
            sys::OPENXML_ERR_TX_CONFLICT => Self::TxConflict,
            sys::OPENXML_ERR_BUDGET_EXCEEDED => Self::BudgetExceeded,
            sys::OPENXML_ERR_VIEW_PIN_BUDGET => Self::ViewPinBudget,
            sys::OPENXML_ERR_ENV_BUSY => Self::EnvBusy,
            sys::OPENXML_ERR_MALFORMED_ARCHIVE => Self::MalformedArchive,
            sys::OPENXML_ERR_SECURITY_LIMIT => Self::SecurityLimit,
            sys::OPENXML_ERR_ENCRYPTED_PACKAGE => Self::EncryptedPackage,
            sys::OPENXML_ERR_CANCELLED => Self::Cancelled,
            sys::OPENXML_ERR_DOC_QUARANTINED => Self::DocQuarantined,
            sys::OPENXML_ERR_PUBLISH_UNCERTAIN => Self::PublishUncertain,
            sys::OPENXML_ERR_PUBLISH_IO => Self::PublishIo,
            other => Self::Unknown(other),
        }
    }

    #[inline]
    pub fn as_i32(self) -> i32 {
        match self {
            Self::Ok => sys::OPENXML_OK,
            Self::InvalidArgument => sys::OPENXML_ERR_INVALID_ARGUMENT,
            Self::InvalidUtf8OrXml => sys::OPENXML_ERR_INVALID_UTF8_OR_XML,
            Self::AbiStructMismatch => sys::OPENXML_ERR_ABI_STRUCT_MISMATCH,
            Self::UnsupportedRequired => sys::OPENXML_ERR_UNSUPPORTED_REQUIRED,
            Self::FeatureDisabled => sys::OPENXML_ERR_FEATURE_DISABLED,
            Self::Validation => sys::OPENXML_ERR_VALIDATION,
            Self::ReadOnly => sys::OPENXML_ERR_READ_ONLY,
            Self::StaleLocator => sys::OPENXML_ERR_STALE_LOCATOR,
            Self::DocDetached => sys::OPENXML_ERR_DOC_DETACHED,
            Self::HostFenceConflict => sys::OPENXML_ERR_HOST_FENCE_CONFLICT,
            Self::MergeCellConflict => sys::OPENXML_ERR_MERGE_CELL_CONFLICT,
            Self::TxConflict => sys::OPENXML_ERR_TX_CONFLICT,
            Self::BudgetExceeded => sys::OPENXML_ERR_BUDGET_EXCEEDED,
            Self::ViewPinBudget => sys::OPENXML_ERR_VIEW_PIN_BUDGET,
            Self::EnvBusy => sys::OPENXML_ERR_ENV_BUSY,
            Self::MalformedArchive => sys::OPENXML_ERR_MALFORMED_ARCHIVE,
            Self::SecurityLimit => sys::OPENXML_ERR_SECURITY_LIMIT,
            Self::EncryptedPackage => sys::OPENXML_ERR_ENCRYPTED_PACKAGE,
            Self::Cancelled => sys::OPENXML_ERR_CANCELLED,
            Self::DocQuarantined => sys::OPENXML_ERR_DOC_QUARANTINED,
            Self::PublishUncertain => sys::OPENXML_ERR_PUBLISH_UNCERTAIN,
            Self::PublishIo => sys::OPENXML_ERR_PUBLISH_IO,
            Self::Unknown(other) => other,
        }
    }
}

/// High-level error category matching `OPENXML_ERROR_CATEGORY_*`.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum ErrorCategory {
    Success,
    InputReject,
    Capability,
    WriteConflict,
    StaleRef,
    ResourceLimit,
    SecurityDeny,
    Cancelled,
    RecoveryFail,
    PublishState,
    Unknown(u32),
}

impl ErrorCategory {
    #[inline]
    pub fn from_u32(value: u32) -> Self {
        match value {
            sys::OPENXML_ERROR_CATEGORY_SUCCESS => Self::Success,
            sys::OPENXML_ERROR_CATEGORY_INPUT_REJECT => Self::InputReject,
            sys::OPENXML_ERROR_CATEGORY_CAPABILITY => Self::Capability,
            sys::OPENXML_ERROR_CATEGORY_WRITE_CONFLICT => Self::WriteConflict,
            sys::OPENXML_ERROR_CATEGORY_STALE_REF => Self::StaleRef,
            sys::OPENXML_ERROR_CATEGORY_RESOURCE_LIMIT => Self::ResourceLimit,
            sys::OPENXML_ERROR_CATEGORY_SECURITY_DENY => Self::SecurityDeny,
            sys::OPENXML_ERROR_CATEGORY_CANCELLED => Self::Cancelled,
            sys::OPENXML_ERROR_CATEGORY_RECOVERY_FAIL => Self::RecoveryFail,
            sys::OPENXML_ERROR_CATEGORY_PUBLISH_STATE => Self::PublishState,
            other => Self::Unknown(other),
        }
    }
}

/// Execution phase at which an error occurred.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[non_exhaustive]
pub enum ErrorPhase {
    Preflight,
    Execution,
    Validation,
    Publication,
    Unknown(u8),
}

impl ErrorPhase {
    #[inline]
    pub fn from_u8(value: u8) -> Self {
        match u32::from(value) {
            sys::OPENXML_ERROR_PHASE_PREFLIGHT => Self::Preflight,
            sys::OPENXML_ERROR_PHASE_EXECUTION => Self::Execution,
            sys::OPENXML_ERROR_PHASE_VALIDATION => Self::Validation,
            sys::OPENXML_ERROR_PHASE_PUBLICATION => Self::Publication,
            _ => Self::Unknown(value),
        }
    }
}

/// Owned, thread-safe (`Send + Sync + 'static`) error decoded from the C ABI.
///
/// Any underlying `openxml_error_t*` handle is always released immediately
/// after copying its detail fields into this value so error objects never pin
/// environment leases.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Error {
    pub code: ErrorCode,
    pub raw_code: i32,
    pub category: ErrorCategory,
    pub phase: ErrorPhase,
    pub retryable: bool,
    pub op_id: u32,
    pub path: String,
}

impl Error {
    #[inline]
    pub fn from_code(raw_code: i32) -> Self {
        Self {
            code: ErrorCode::from_i32(raw_code),
            raw_code,
            category: infer_category(raw_code),
            phase: ErrorPhase::Preflight,
            retryable: matches!(
                raw_code,
                sys::OPENXML_ERR_CANCELLED | sys::OPENXML_ERR_TX_CONFLICT
            ),
            op_id: 0,
            path: String::new(),
        }
    }

    #[inline]
    pub fn invalid_argument(msg: impl Into<String>) -> Self {
        Self {
            code: ErrorCode::InvalidArgument,
            raw_code: sys::OPENXML_ERR_INVALID_ARGUMENT,
            category: ErrorCategory::InputReject,
            phase: ErrorPhase::Preflight,
            retryable: false,
            op_id: 0,
            path: msg.into(),
        }
    }

    /// Take ownership of `err_ptr` (if non-null), copy its fields, and release it.
    ///
    /// # Safety
    /// If `err_ptr` is non-null, it must be a valid owning `openxml_error_t*`
    /// returned by the OpenXML C ABI.
    pub(crate) unsafe fn from_raw(raw_code: i32, err_ptr: *mut sys::openxml_error_t) -> Self {
        let _guard = ErrorHandle::from_raw(err_ptr);
        let mut out = Self::from_code(raw_code);
        if let Some(handle) = _guard.as_ref() {
            let mut detail = sys::openxml_error_detail_t::default();
            if sys::openxml_error_detail(handle.0.as_ptr(), &mut detail) == sys::OPENXML_OK {
                out.code = ErrorCode::from_i32(detail.code);
                out.raw_code = detail.code;
                out.category = ErrorCategory::from_u32(detail.category);
                out.phase = ErrorPhase::from_u8(detail.phase);
                out.retryable = detail.retryable != 0;
                out.op_id = detail.op_id;
                out.path = String::from_utf8_lossy(crate::read_bytes(detail.path)).into_owned();
            }
        }
        out
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "openxml {:?} (code={}, category={:?}, phase={:?}",
            self.code, self.raw_code, self.category, self.phase
        )?;
        if self.op_id != 0 {
            write!(f, ", op=0x{:08X}", self.op_id)?;
        }
        if !self.path.is_empty() {
            write!(f, ", path={}", self.path)?;
        }
        write!(f, ")")
    }
}

impl std::error::Error for Error {}

struct ErrorHandle(NonNull<sys::openxml_error_t>);

impl ErrorHandle {
    fn from_raw(ptr: *mut sys::openxml_error_t) -> Option<Self> {
        NonNull::new(ptr).map(Self)
    }
}

impl Drop for ErrorHandle {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_error_release(self.0.as_ptr());
        }
    }
}

fn infer_category(code: i32) -> ErrorCategory {
    match code {
        sys::OPENXML_OK => ErrorCategory::Success,
        sys::OPENXML_ERR_INVALID_ARGUMENT
        | sys::OPENXML_ERR_INVALID_UTF8_OR_XML
        | sys::OPENXML_ERR_ABI_STRUCT_MISMATCH
        | sys::OPENXML_ERR_VALIDATION
        | sys::OPENXML_ERR_READ_ONLY => ErrorCategory::InputReject,
        sys::OPENXML_ERR_UNSUPPORTED_REQUIRED | sys::OPENXML_ERR_FEATURE_DISABLED => {
            ErrorCategory::Capability
        }
        sys::OPENXML_ERR_TX_CONFLICT | sys::OPENXML_ERR_MERGE_CELL_CONFLICT => {
            ErrorCategory::WriteConflict
        }
        sys::OPENXML_ERR_STALE_LOCATOR
        | sys::OPENXML_ERR_DOC_DETACHED
        | sys::OPENXML_ERR_HOST_FENCE_CONFLICT => ErrorCategory::StaleRef,
        sys::OPENXML_ERR_BUDGET_EXCEEDED
        | sys::OPENXML_ERR_VIEW_PIN_BUDGET
        | sys::OPENXML_ERR_ENV_BUSY => ErrorCategory::ResourceLimit,
        sys::OPENXML_ERR_MALFORMED_ARCHIVE
        | sys::OPENXML_ERR_SECURITY_LIMIT
        | sys::OPENXML_ERR_ENCRYPTED_PACKAGE => ErrorCategory::SecurityDeny,
        sys::OPENXML_ERR_CANCELLED => ErrorCategory::Cancelled,
        sys::OPENXML_ERR_DOC_QUARANTINED => ErrorCategory::RecoveryFail,
        sys::OPENXML_ERR_PUBLISH_UNCERTAIN | sys::OPENXML_ERR_PUBLISH_IO => {
            ErrorCategory::PublishState
        }
        _ => ErrorCategory::Unknown(0),
    }
}
