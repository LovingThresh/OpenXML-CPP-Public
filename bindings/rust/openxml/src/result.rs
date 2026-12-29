//! Arena-backed query results, flat value-tree builder, and RenderView wrappers.

use core::marker::PhantomData;
use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::env::EnvInner;
use crate::{read_bytes, read_slice};

/// Owning handle over an immutable engine result arena.
///
/// Every borrowed view returned by accessors on `QueryResult` is lifetime-bound
/// to `&self`.
///
/// Thread safety: `Send + Sync`. The underlying arena is immutable after
/// publication and released strictly in `Drop`.
pub struct QueryResult {
    raw: NonNull<sys::openxml_result_t>,
    _env: Arc<EnvInner>,
}

// SAFETY: Once returned by the C ABI, `openxml_result_t` holds an immutable
// arena released exclusively by `Drop`.
unsafe impl Send for QueryResult {}
// SAFETY: All `openxml_result_as_*` accessors take `const openxml_result_t*`
// and synchronize lookups through the engine's handle bucket mutex.
unsafe impl Sync for QueryResult {}

impl QueryResult {
    pub(crate) fn new(raw: NonNull<sys::openxml_result_t>, env: Arc<EnvInner>) -> Self {
        Self { raw, _env: env }
    }

    /// Borrow the generic flat value tree view, if this result carries one.
    ///
    /// ```compile_fail
    /// use openxml::{Environment, QueryResult};
    /// let env = Environment::new().unwrap();
    /// let doc = env.create_document().unwrap();
    /// let view = doc.acquire_view().unwrap();
    /// let val;
    /// {
    ///     let res: QueryResult = view.inspect_word_style("run:0").unwrap();
    ///     val = res.as_word_style();
    /// }
    /// let _ = val.is_some();
    /// ```
    pub fn as_value(&self) -> Option<ValueView<'_>> {
        let ptr = unsafe { sys::openxml_result_as_value(self.raw.as_ptr()) };
        if ptr.is_null() {
            return None;
        }
        Some(ValueView {
            raw: unsafe { &*ptr },
            _lt: PhantomData,
        })
    }

    /// Borrow a resolved Word run style projection, if present.
    pub fn as_word_style(&self) -> Option<ResolvedRunStyleView<'_>> {
        let ptr = unsafe { sys::openxml_result_as_word_style(self.raw.as_ptr()) };
        if ptr.is_null() {
            return None;
        }
        Some(ResolvedRunStyleView {
            raw: unsafe { &*ptr },
            _lt: PhantomData,
        })
    }

    pub fn as_sheet_layout(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_sheet_render_layout_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_sheet_layout(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_sheet_styles(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_sheet_render_styles_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_sheet_styles(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_sheet_values(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_sheet_render_values_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_sheet_values(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_deck_presentation(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_deck_render_presentation_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_deck_presentation(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_deck_slide(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_deck_render_slide_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_deck_slide(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_styles(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_styles_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_styles(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_numbering(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_numbering_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_numbering(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_layout(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_layout_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_layout(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_tables(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_tables_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_tables(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_text(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_text_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_text(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_fields(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_fields_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_fields(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_bookmarks(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_bookmarks_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_bookmarks(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
    pub fn as_word_media(
        &self,
    ) -> Option<TypedResultView<'_, sys::openxml_word_render_media_view_t>> {
        let ptr = unsafe { sys::openxml_result_as_word_media(self.raw.as_ptr()) };
        unsafe { TypedResultView::from_ptr(ptr) }
    }
}

impl Drop for QueryResult {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_result_release(self.raw.as_ptr());
        }
    }
}

/// Lifetime-bound typed projection view referencing a [`QueryResult`]'s arena.
pub struct TypedResultView<'a, T> {
    raw: &'a T,
    _lt: PhantomData<&'a QueryResult>,
}

impl<'a, T> TypedResultView<'a, T> {
    unsafe fn from_ptr(ptr: *const T) -> Option<Self> {
        if ptr.is_null() {
            None
        } else {
            Some(Self {
                raw: &*ptr,
                _lt: PhantomData,
            })
        }
    }

    /// Access the raw C ABI projection struct borrowed for `'a`.
    #[inline]
    pub fn raw(&self) -> &'a T {
        self.raw
    }

    /// Safely decode a borrowed UTF-8 string field living inside this arena.
    #[inline]
    pub fn str_field(&self, s: sys::openxml_str_t) -> &'a str {
        std::str::from_utf8(unsafe { read_bytes(s) }).unwrap_or("")
    }

    /// Safely decode a borrowed slice field living inside this arena.
    #[inline]
    pub fn slice_field<U>(&self, s: sys::openxml_slice_t) -> &'a [U] {
        unsafe { read_slice(s) }
    }
}

/// Value node kind matching `OPENXML_VALUE_KIND_*`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ValueKind {
    Object,
    Array,
    Text,
    Integer,
    Number,
    Bool,
    Nil,
}

impl ValueKind {
    pub fn from_u8(v: u8) -> Self {
        match u32::from(v) {
            sys::OPENXML_VALUE_KIND_OBJECT => Self::Object,
            sys::OPENXML_VALUE_KIND_ARRAY => Self::Array,
            sys::OPENXML_VALUE_KIND_TEXT => Self::Text,
            sys::OPENXML_VALUE_KIND_INTEGER => Self::Integer,
            sys::OPENXML_VALUE_KIND_NUMBER => Self::Number,
            sys::OPENXML_VALUE_KIND_BOOL => Self::Bool,
            _ => Self::Nil,
        }
    }
}

/// Borrowed view over a single node in a [`ValueView`].
#[derive(Clone, Copy)]
pub struct ValueNode<'a> {
    raw: &'a sys::openxml_value_node_t,
    pool: &'a [u8],
}

impl<'a> ValueNode<'a> {
    #[inline]
    pub fn kind(&self) -> ValueKind {
        ValueKind::from_u8(self.raw.kind)
    }

    #[inline]
    pub fn parent_idx(&self) -> u32 {
        self.raw.parent_idx
    }

    #[inline]
    pub fn key(&self) -> &'a str {
        slice_utf8(self.pool, self.raw.key_offset, self.raw.key_len)
    }

    #[inline]
    pub fn text(&self) -> &'a str {
        slice_utf8(self.pool, self.raw.text_offset, self.raw.text_len)
    }

    #[inline]
    pub fn integer(&self) -> i64 {
        self.raw.integer_value
    }

    #[inline]
    pub fn number(&self) -> f64 {
        self.raw.number_value
    }

    #[inline]
    pub fn boolean(&self) -> bool {
        self.raw.integer_value != 0
    }
}

/// Borrowed view over a Class C `openxml_result_view_t`.
pub struct ValueView<'a> {
    raw: &'a sys::openxml_result_view_t,
    _lt: PhantomData<&'a QueryResult>,
}

impl<'a> ValueView<'a> {
    #[inline]
    pub fn revision(&self) -> u64 {
        self.raw.revision
    }

    #[inline]
    pub fn pool(&self) -> &'a str {
        std::str::from_utf8(unsafe { read_bytes(self.raw.utf8_pool) }).unwrap_or("")
    }

    #[inline]
    pub fn nodes(&self) -> &'a [sys::openxml_value_node_t] {
        unsafe { read_slice(self.raw.nodes) }
    }

    #[inline]
    pub fn len(&self) -> usize {
        self.nodes().len()
    }

    #[inline]
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    #[inline]
    pub fn node(&self, index: usize) -> Option<ValueNode<'a>> {
        let node = self.nodes().get(index)?;
        let pool = unsafe { read_bytes(self.raw.utf8_pool) };
        Some(ValueNode { raw: node, pool })
    }

    pub fn find_child(&self, parent_idx: u32, key: &str) -> Option<(usize, ValueNode<'a>)> {
        let pool = unsafe { read_bytes(self.raw.utf8_pool) };
        self.nodes().iter().enumerate().find_map(|(idx, n)| {
            if n.parent_idx == parent_idx && slice_utf8(pool, n.key_offset, n.key_len) == key {
                Some((idx, ValueNode { raw: n, pool }))
            } else {
                None
            }
        })
    }
}

/// Borrowed view over a resolved Word run style.
pub struct ResolvedRunStyleView<'a> {
    raw: &'a sys::openxml_resolved_run_style_t,
    _lt: PhantomData<&'a QueryResult>,
}

impl<'a> ResolvedRunStyleView<'a> {
    #[inline]
    pub fn raw(&self) -> &'a sys::openxml_resolved_run_style_t {
        self.raw
    }
    #[inline]
    pub fn style_id(&self) -> &'a str {
        std::str::from_utf8(unsafe { read_bytes(self.raw.style_id) }).unwrap_or("")
    }
    #[inline]
    pub fn font_family(&self) -> &'a str {
        std::str::from_utf8(unsafe { read_bytes(self.raw.font_family) }).unwrap_or("")
    }
    #[inline]
    pub fn source_style_id(&self) -> &'a str {
        std::str::from_utf8(unsafe { read_bytes(self.raw.source_style_id) }).unwrap_or("")
    }
    #[inline]
    pub fn revision(&self) -> u64 {
        self.raw.revision
    }
    #[inline]
    pub fn font_size_pt100(&self) -> i32 {
        self.raw.font_size_pt100
    }
    #[inline]
    pub fn foreground_rgba8(&self) -> u32 {
        self.raw.foreground_rgba8
    }
    #[inline]
    pub fn source_layer(&self) -> u32 {
        self.raw.source_layer
    }
    #[inline]
    pub fn bold(&self) -> u8 {
        self.raw.bold
    }
    #[inline]
    pub fn italic(&self) -> u8 {
        self.raw.italic
    }
}

/// Builder for Class B flat-indexed value trees passed to C ABI commands.
#[derive(Debug, Default, Clone)]
pub struct ValueTreeBuilder {
    nodes: Vec<sys::openxml_value_node_t>,
    utf8_pool: Vec<u8>,
    stack: Vec<u32>,
}

impl ValueTreeBuilder {
    pub fn new() -> Self {
        Self::default()
    }

    fn push_raw(
        &mut self,
        kind: u32,
        key: Option<&str>,
        text: Option<&str>,
        integer_value: i64,
        number_value: f64,
    ) -> u32 {
        let parent_idx = self.stack.last().copied().unwrap_or(u32::MAX);
        let (key_offset, key_len) = match key {
            Some(k) if !k.is_empty() => {
                let off = self.utf8_pool.len() as u32;
                self.utf8_pool.extend_from_slice(k.as_bytes());
                (off, k.len() as u32)
            }
            _ => (0, 0),
        };
        let (text_offset, text_len) = match text {
            Some(t) if !t.is_empty() => {
                let off = self.utf8_pool.len() as u32;
                self.utf8_pool.extend_from_slice(t.as_bytes());
                (off, t.len() as u32)
            }
            _ => (0, 0),
        };
        let idx = self.nodes.len() as u32;
        self.nodes.push(sys::openxml_value_node_t {
            integer_value,
            number_value,
            parent_idx,
            key_offset,
            key_len,
            text_offset,
            text_len,
            kind: kind as u8,
            reserved: 0,
            flags: 0,
        });
        idx
    }

    pub fn begin_object(&mut self, key: Option<&str>) -> &mut Self {
        let idx = self.push_raw(sys::OPENXML_VALUE_KIND_OBJECT, key, None, 0, 0.0);
        self.stack.push(idx);
        self
    }

    pub fn begin_array(&mut self, key: Option<&str>) -> &mut Self {
        let idx = self.push_raw(sys::OPENXML_VALUE_KIND_ARRAY, key, None, 0, 0.0);
        self.stack.push(idx);
        self
    }

    pub fn end(&mut self) -> &mut Self {
        self.stack.pop();
        self
    }

    pub fn text(&mut self, key: Option<&str>, value: &str) -> &mut Self {
        self.push_raw(sys::OPENXML_VALUE_KIND_TEXT, key, Some(value), 0, 0.0);
        self
    }

    pub fn integer(&mut self, key: Option<&str>, value: i64) -> &mut Self {
        self.push_raw(sys::OPENXML_VALUE_KIND_INTEGER, key, None, value, 0.0);
        self
    }

    pub fn number(&mut self, key: Option<&str>, value: f64) -> &mut Self {
        self.push_raw(sys::OPENXML_VALUE_KIND_NUMBER, key, None, 0, value);
        self
    }

    pub fn bool(&mut self, key: Option<&str>, value: bool) -> &mut Self {
        self.push_raw(
            sys::OPENXML_VALUE_KIND_BOOL,
            key,
            None,
            i64::from(value),
            0.0,
        );
        self
    }

    pub fn nil(&mut self, key: Option<&str>) -> &mut Self {
        self.push_raw(sys::OPENXML_VALUE_KIND_NIL, key, None, 0, 0.0);
        self
    }

    /// Borrow a raw `openxml_value_tree_t` pointing at `self`'s buffers.
    pub fn as_raw_tree(&self) -> Option<sys::openxml_value_tree_t> {
        let nodes = sys::slice_from_slice(&self.nodes)?;
        let utf8_pool = sys::str_from_bytes(&self.utf8_pool)?;
        Some(sys::openxml_value_tree_t {
            hdr: sys::openxml_hdr_t {
                struct_size: core::mem::size_of::<sys::openxml_value_tree_t>() as u32,
                abi_minor: 0,
                flags: 0,
            },
            present_bits: [0, 0],
            nodes,
            utf8_pool,
        })
    }
}

fn slice_utf8(pool: &[u8], offset: u32, len: u32) -> &str {
    if len == 0 {
        return "";
    }
    let start = offset as usize;
    let end = start.saturating_add(len as usize);
    if end > pool.len() {
        return "";
    }
    std::str::from_utf8(&pool[start..end]).unwrap_or("")
}
