//! Raw C ABI v4 FFI bindings for `OpenXML-CPP` (`OpenXML::C`).
//!
//! Types and function declarations in [`generated`] are emitted directly from
//! `spec/openxml_v4.idl.yaml` together with compile-time `size_of`, `align_of`,
//! and `offset_of!` assertions covering every struct in the ABI.

#![allow(non_camel_case_types, non_snake_case, dead_code, clippy::all)]

#[rustfmt::skip]
mod generated;
pub use generated::*;

pub const OPENXML_SESSION_PERM_READ: u32 = 1u32 << 0;
pub const OPENXML_SESSION_PERM_WRITE: u32 = 1u32 << 1;
pub const OPENXML_SESSION_PERM_STAGE: u32 = 1u32 << 2;
pub const OPENXML_SESSION_PERM_RAW_XML: u32 = 1u32 << 3;
pub const OPENXML_SESSION_PERM_EXTERNAL_IO: u32 = 1u32 << 4;
pub const OPENXML_SESSION_PERM_ALL: u32 = 0x1Fu32;

/// Construct a borrowed `openxml_str_t` from a byte slice.
/// Returns `None` if `bytes.len()` exceeds `u32::MAX`.
#[inline]
pub fn str_from_bytes(bytes: &[u8]) -> Option<openxml_str_t> {
    let byte_len = u32::try_from(bytes.len()).ok()?;
    let ptr = if bytes.is_empty() {
        core::ptr::null()
    } else {
        bytes.as_ptr().cast::<core::ffi::c_char>()
    };
    Some(openxml_str_t {
        ptr,
        #[cfg(target_pointer_width = "32")]
        _ptr_pad_ptr: 0,
        byte_len,
        reserved: 0,
    })
}

/// Construct a borrowed `openxml_slice_t` from a typed slice.
/// Returns `None` if length or stride exceeds `u32::MAX`.
#[inline]
pub fn slice_from_slice<T>(items: &[T]) -> Option<openxml_slice_t> {
    let len = u32::try_from(items.len()).ok()?;
    let elem_stride = u32::try_from(core::mem::size_of::<T>()).ok()?;
    let ptr = if items.is_empty() {
        core::ptr::null()
    } else {
        items.as_ptr().cast::<core::ffi::c_void>()
    };
    Some(openxml_slice_t {
        ptr,
        #[cfg(target_pointer_width = "32")]
        _ptr_pad_ptr: 0,
        len,
        elem_stride,
    })
}
