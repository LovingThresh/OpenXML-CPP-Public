//! Bounded-memory O(1) streaming cursors for `.xlsx`, `.pptx`, and `.docx`.

use core::cell::Cell;
use core::marker::PhantomData;
use core::ptr::NonNull;
use std::sync::Arc;

use openxml_sys as sys;

use crate::cancel::CancelToken;
use crate::env::EnvInner;
use crate::error::{Error, Result};
use crate::{read_bytes, read_slice, to_c_str};

/// Shared-string strategy for streaming `.xlsx` output.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SheetStringMode {
    Inline,
    SharedBounded,
    SharedSingleColumn,
    SharedSpill,
}

impl SheetStringMode {
    fn as_u32(self) -> u32 {
        match self {
            Self::Inline => sys::OPENXML_SHEET_STREAM_STRING_MODE_INLINE,
            Self::SharedBounded => sys::OPENXML_SHEET_STREAM_STRING_MODE_SHARED_BOUNDED,
            Self::SharedSingleColumn => sys::OPENXML_SHEET_STREAM_STRING_MODE_SHARED_SINGLE_COLUMN,
            Self::SharedSpill => sys::OPENXML_SHEET_STREAM_STRING_MODE_SHARED_SPILL,
        }
    }
}

/// Options for [`Environment::create_sheet_stream_writer`](crate::Environment::create_sheet_stream_writer).
#[derive(Debug, Default, Clone)]
pub struct SheetStreamWriterOptions {
    pub string_mode: Option<SheetStringMode>,
    pub compression_level: Option<i32>,
    pub shared_column_col0: Option<u32>,
    pub temp_dir: Option<String>,
    pub max_zip_bytes: Option<u64>,
    pub max_part_bytes: Option<u64>,
    pub max_shared_string_bytes: Option<u64>,
    pub max_shared_string_count: Option<u64>,
    pub max_temp_bytes: Option<u64>,
    pub max_row_bytes: Option<u64>,
    pub max_cells_per_row: Option<u32>,
}

impl SheetStreamWriterOptions {
    pub(crate) fn to_raw(&self) -> Result<sys::openxml_sheet_stream_writer_options_t> {
        let mut raw = sys::openxml_sheet_stream_writer_options_t::default();
        raw.hdr.struct_size =
            core::mem::size_of::<sys::openxml_sheet_stream_writer_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(m) = self.string_mode {
            raw.string_mode = m.as_u32();
            bits |= 1u64 << 0;
        }
        if let Some(v) = self.compression_level {
            raw.compression_level = v;
            bits |= 1u64 << 1;
        }
        if let Some(v) = self.shared_column_col0 {
            raw.shared_column_col0 = v;
            bits |= 1u64 << 2;
        }
        if let Some(ref d) = self.temp_dir {
            raw.temp_dir = to_c_str(d)?;
            bits |= 1u64 << 3;
        }
        if let Some(v) = self.max_zip_bytes {
            raw.max_zip_bytes = v;
            bits |= 1u64 << 4;
        }
        if let Some(v) = self.max_part_bytes {
            raw.max_part_bytes = v;
            bits |= 1u64 << 5;
        }
        if let Some(v) = self.max_shared_string_bytes {
            raw.max_shared_string_bytes = v;
            bits |= 1u64 << 6;
        }
        if let Some(v) = self.max_shared_string_count {
            raw.max_shared_string_count = v;
            bits |= 1u64 << 7;
        }
        if let Some(v) = self.max_temp_bytes {
            raw.max_temp_bytes = v;
            bits |= 1u64 << 8;
        }
        if let Some(v) = self.max_row_bytes {
            raw.max_row_bytes = v;
            bits |= 1u64 << 9;
        }
        if let Some(v) = self.max_cells_per_row {
            raw.max_cells_per_row = v;
            bits |= 1u64 << 10;
        }
        raw.present_bits[0] = bits;
        Ok(raw)
    }
}

/// Options for [`Environment::open_sheet_stream_reader`](crate::Environment::open_sheet_stream_reader).
#[derive(Debug, Default, Clone)]
pub struct SheetStreamReaderOptions {
    pub sheet_locator: Option<String>,
    pub temp_dir: Option<String>,
    pub max_zip_bytes: Option<u64>,
    pub max_part_bytes: Option<u64>,
    pub max_row_bytes: Option<u64>,
    pub max_shared_string_bytes: Option<u64>,
    pub max_shared_string_count: Option<u64>,
    pub max_cells_per_row: Option<u32>,
    pub start_row0: Option<u32>,
    pub max_rows: Option<u32>,
}

impl SheetStreamReaderOptions {
    pub(crate) fn to_raw(&self) -> Result<sys::openxml_sheet_stream_reader_options_t> {
        let mut raw = sys::openxml_sheet_stream_reader_options_t::default();
        raw.hdr.struct_size =
            core::mem::size_of::<sys::openxml_sheet_stream_reader_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(ref s) = self.sheet_locator {
            raw.sheet_locator = to_c_str(s)?;
            bits |= 1u64 << 0;
        }
        if let Some(ref d) = self.temp_dir {
            raw.temp_dir = to_c_str(d)?;
            bits |= 1u64 << 1;
        }
        if let Some(v) = self.max_zip_bytes {
            raw.max_zip_bytes = v;
            bits |= 1u64 << 2;
        }
        if let Some(v) = self.max_part_bytes {
            raw.max_part_bytes = v;
            bits |= 1u64 << 3;
        }
        if let Some(v) = self.max_row_bytes {
            raw.max_row_bytes = v;
            bits |= 1u64 << 4;
        }
        if let Some(v) = self.max_shared_string_bytes {
            raw.max_shared_string_bytes = v;
            bits |= 1u64 << 5;
        }
        if let Some(v) = self.max_shared_string_count {
            raw.max_shared_string_count = v;
            bits |= 1u64 << 6;
        }
        if let Some(v) = self.max_cells_per_row {
            raw.max_cells_per_row = v;
            bits |= 1u64 << 7;
        }
        if let Some(v) = self.start_row0 {
            raw.start_row0 = v;
            bits |= 1u64 << 8;
        }
        if let Some(v) = self.max_rows {
            raw.max_rows = v;
            bits |= 1u64 << 9;
        }
        raw.present_bits[0] = bits;
        Ok(raw)
    }
}

/// Cell value passed to streaming or matrix spreadsheet writers.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum CellValue<'a> {
    Blank,
    Number(f64),
    Text(&'a str),
    Bool(bool),
    Formula(&'a str),
    Error(u8),
}

impl<'a> CellValue<'a> {
    pub(crate) fn to_raw(self) -> Result<sys::openxml_cell_value_t> {
        let mut raw = sys::openxml_cell_value_t::default();
        match self {
            Self::Blank => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_BLANK as u8;
            }
            Self::Number(n) => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_NUMBER as u8;
                raw.number_val = n;
            }
            Self::Text(s) => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_TEXT as u8;
                raw.text_or_formula = to_c_str(s)?;
            }
            Self::Bool(b) => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_BOOL as u8;
                raw.bool_val = u8::from(b);
            }
            Self::Formula(f) => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_FORMULA as u8;
                raw.text_or_formula = to_c_str(f)?;
            }
            Self::Error(code) => {
                raw.kind = sys::OPENXML_CELL_VALUE_KIND_ERROR as u8;
                raw.error_code = code;
            }
        }
        Ok(raw)
    }
}

/// Statistics snapshot for spreadsheet stream readers and writers.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct SheetStreamStats {
    pub rows_processed: u64,
    pub cells_processed: u64,
    pub zip_bytes: u64,
    pub uncompressed_bytes: u64,
    pub shared_string_count: u64,
    pub shared_string_bytes: u64,
    pub temp_spill_bytes: u64,
    pub sheet_count: u32,
    pub spilled_to_disk: bool,
}

impl SheetStreamStats {
    fn from_raw(raw: &sys::openxml_sheet_stream_stats_t) -> Self {
        Self {
            rows_processed: raw.rows_processed,
            cells_processed: raw.cells_processed,
            zip_bytes: raw.zip_bytes,
            uncompressed_bytes: raw.uncompressed_bytes,
            shared_string_count: raw.shared_string_count,
            shared_string_bytes: raw.shared_string_bytes,
            temp_spill_bytes: raw.temp_spill_bytes,
            sheet_count: raw.sheet_count,
            spilled_to_disk: raw.spilled_to_disk != 0,
        }
    }
}

/// Borrowed cell inside a [`SheetRowView`].
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct SheetStreamCellView<'a> {
    pub col0: u32,
    pub kind: u8,
    pub text: &'a str,
    pub number: f64,
    pub boolean: bool,
    pub error_code: u8,
}

/// Borrowed row valid only until the next `next_row()` call.
pub struct SheetRowView<'a> {
    pub index_row0: u32,
    raw_cells: &'a [sys::openxml_sheet_stream_cell_t],
    _lt: PhantomData<&'a mut SheetStreamReader>,
}

impl<'a> SheetRowView<'a> {
    #[inline]
    pub fn len(&self) -> usize {
        self.raw_cells.len()
    }

    #[inline]
    pub fn is_empty(&self) -> bool {
        self.raw_cells.is_empty()
    }

    pub fn cell(&self, index: usize) -> Option<SheetStreamCellView<'a>> {
        let c = self.raw_cells.get(index)?;
        Some(SheetStreamCellView {
            col0: c.cell_col0,
            kind: c.kind,
            text: std::str::from_utf8(unsafe { read_bytes(c.text) }).unwrap_or(""),
            number: c.number_value,
            boolean: c.bool_value != 0,
            error_code: c.error_code,
        })
    }

    pub fn iter(&self) -> impl Iterator<Item = SheetStreamCellView<'a>> + '_ {
        self.raw_cells.iter().map(|c| SheetStreamCellView {
            col0: c.cell_col0,
            kind: c.kind,
            text: std::str::from_utf8(unsafe { read_bytes(c.text) }).unwrap_or(""),
            number: c.number_value,
            boolean: c.bool_value != 0,
            error_code: c.error_code,
        })
    }
}

/// Bounded-memory `.xlsx` streaming writer.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::SheetStreamWriter>();
/// ```
pub struct SheetStreamWriter {
    raw: NonNull<sys::openxml_sheet_stream_writer_t>,
    _env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Ownership of the writer cursor may transfer cleanly between threads.
unsafe impl Send for SheetStreamWriter {}

impl SheetStreamWriter {
    pub(crate) fn new(
        raw: NonNull<sys::openxml_sheet_stream_writer_t>,
        env: Arc<EnvInner>,
    ) -> Self {
        Self {
            raw,
            _env: env,
            _not_sync: PhantomData,
        }
    }

    pub fn begin_sheet(&mut self, name: &str, cancel: Option<&CancelToken>) -> Result<()> {
        let c_name = to_c_str(name)?;
        let rc = unsafe {
            sys::openxml_sheet_stream_writer_begin_sheet(
                self.raw.as_ptr(),
                &c_name,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn write_row(
        &mut self,
        cells: &[CellValue<'_>],
        cancel: Option<&CancelToken>,
    ) -> Result<()> {
        let mut raw_cells = Vec::with_capacity(cells.len());
        for &c in cells {
            raw_cells.push(c.to_raw()?);
        }
        let count = u32::try_from(raw_cells.len())
            .map_err(|_| Error::invalid_argument("row cell count overflow"))?;
        let rc = unsafe {
            sys::openxml_sheet_stream_writer_write_row(
                self.raw.as_ptr(),
                if raw_cells.is_empty() {
                    core::ptr::null()
                } else {
                    raw_cells.as_ptr()
                },
                count,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn end_sheet(&mut self, cancel: Option<&CancelToken>) -> Result<()> {
        let rc = unsafe {
            sys::openxml_sheet_stream_writer_end_sheet(
                self.raw.as_ptr(),
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn finish(self, cancel: Option<&CancelToken>) -> Result<SheetStreamStats> {
        let mut stats = sys::openxml_sheet_stream_stats_t::default();
        stats.hdr.struct_size = core::mem::size_of::<sys::openxml_sheet_stream_stats_t>() as u32;
        let rc = unsafe {
            sys::openxml_sheet_stream_writer_finish(
                self.raw.as_ptr(),
                &mut stats,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(SheetStreamStats::from_raw(&stats))
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn abort(&mut self) -> Result<()> {
        let rc = unsafe { sys::openxml_sheet_stream_writer_abort(self.raw.as_ptr()) };
        if rc == sys::OPENXML_OK {
            Ok(())
        } else {
            Err(Error::from_code(rc))
        }
    }
}

impl Drop for SheetStreamWriter {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_sheet_stream_writer_release(self.raw.as_ptr());
        }
    }
}

/// Bounded-memory `.xlsx` streaming reader.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::SheetStreamReader>();
/// ```
pub struct SheetStreamReader {
    raw: NonNull<sys::openxml_sheet_stream_reader_t>,
    _env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Exclusive ownership of the cursor may move across threads.
unsafe impl Send for SheetStreamReader {}

impl SheetStreamReader {
    pub(crate) fn new(
        raw: NonNull<sys::openxml_sheet_stream_reader_t>,
        env: Arc<EnvInner>,
    ) -> Self {
        Self {
            raw,
            _env: env,
            _not_sync: PhantomData,
        }
    }

    /// Advance to the next row. The returned view borrows `&mut self`, so it
    /// cannot be held across a subsequent `next_row()` call.
    ///
    /// ```compile_fail
    /// use openxml::Environment;
    /// let env = Environment::new().unwrap();
    /// let mut reader = env.open_sheet_stream_reader("missing.xlsx", None, None).unwrap();
    /// let first = reader.next_row(None).unwrap().unwrap();
    /// let _second = reader.next_row(None).unwrap();
    /// let _ = first.len();
    /// ```
    pub fn next_row(&mut self, cancel: Option<&CancelToken>) -> Result<Option<SheetRowView<'_>>> {
        let mut step = sys::OPENXML_SHEET_STREAM_STEP_EOF;
        let mut row = sys::openxml_sheet_stream_row_t::default();
        row.hdr.struct_size = core::mem::size_of::<sys::openxml_sheet_stream_row_t>() as u32;
        let rc = unsafe {
            sys::openxml_sheet_stream_reader_next_row(
                self.raw.as_ptr(),
                &mut step,
                &mut row,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        if step == sys::OPENXML_SHEET_STREAM_STEP_EOF {
            return Ok(None);
        }
        let raw_cells = unsafe { read_slice::<sys::openxml_sheet_stream_cell_t>(row.cells) };
        Ok(Some(SheetRowView {
            index_row0: row.index_row0,
            raw_cells,
            _lt: PhantomData,
        }))
    }

    pub fn stats(&self) -> Result<SheetStreamStats> {
        let mut stats = sys::openxml_sheet_stream_stats_t::default();
        stats.hdr.struct_size = core::mem::size_of::<sys::openxml_sheet_stream_stats_t>() as u32;
        let rc = unsafe { sys::openxml_sheet_stream_reader_stats(self.raw.as_ptr(), &mut stats) };
        if rc == sys::OPENXML_OK {
            Ok(SheetStreamStats::from_raw(&stats))
        } else {
            Err(Error::from_code(rc))
        }
    }
}

impl Drop for SheetStreamReader {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_sheet_stream_reader_release(self.raw.as_ptr());
        }
    }
}

/// Options for [`Environment::open_slide_reader`](crate::Environment::open_slide_reader).
#[derive(Debug, Default, Clone)]
pub struct SlideReaderOptions {
    pub max_zip_bytes: Option<u64>,
    pub max_slide_index_bytes: Option<u64>,
    pub max_relationship_bytes: Option<u64>,
    pub max_slide_bytes: Option<u64>,
    pub max_notes_bytes: Option<u64>,
    pub start_slide0: Option<u32>,
    pub max_slides: Option<u32>,
    pub include_notes: Option<bool>,
}

impl SlideReaderOptions {
    pub(crate) fn to_raw(&self) -> sys::openxml_slide_reader_options_t {
        let mut raw = sys::openxml_slide_reader_options_t::default();
        raw.hdr.struct_size = core::mem::size_of::<sys::openxml_slide_reader_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(v) = self.max_zip_bytes {
            raw.max_zip_bytes = v;
            bits |= 1u64 << 0;
        }
        if let Some(v) = self.max_slide_index_bytes {
            raw.max_slide_index_bytes = v;
            bits |= 1u64 << 1;
        }
        if let Some(v) = self.max_relationship_bytes {
            raw.max_relationship_bytes = v;
            bits |= 1u64 << 2;
        }
        if let Some(v) = self.max_slide_bytes {
            raw.max_slide_bytes = v;
            bits |= 1u64 << 3;
        }
        if let Some(v) = self.max_notes_bytes {
            raw.max_notes_bytes = v;
            bits |= 1u64 << 4;
        }
        if let Some(v) = self.start_slide0 {
            raw.start_slide0 = v;
            bits |= 1u64 << 5;
        }
        if let Some(v) = self.max_slides {
            raw.max_slides = v;
            bits |= 1u64 << 6;
        }
        if let Some(v) = self.include_notes {
            raw.include_notes = if v {
                sys::OPENXML_TRIBOOL_YES
            } else {
                sys::OPENXML_TRIBOOL_NO
            };
            bits |= 1u64 << 7;
        }
        raw.present_bits[0] = bits;
        raw
    }
}

/// Statistics snapshot for [`SlideReader`].
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct SlideReaderStats {
    pub slides_read: u64,
    pub slides_total: u64,
    pub shapes_read: u64,
    pub zip_bytes: u64,
    pub uncompressed_bytes: u64,
    pub peak_slide_bytes: u64,
}

/// Borrowed slide page valid only until the next `next_slide()` call.
pub struct SlidePageView<'a> {
    pub slide_index0: u32,
    pub slide_id: u32,
    pub part_uri: &'a str,
    pub name: &'a str,
    pub notes: &'a str,
    pub shapes: &'a [sys::openxml_slide_stream_shape_t],
    raw_paragraphs: &'a [sys::openxml_str_t],
    _lt: PhantomData<&'a mut SlideReader>,
}

impl<'a> SlidePageView<'a> {
    pub fn paragraph_count(&self) -> usize {
        self.raw_paragraphs.len()
    }

    pub fn paragraph(&self, index: usize) -> Option<&'a str> {
        let s = self.raw_paragraphs.get(index)?;
        Some(std::str::from_utf8(unsafe { read_bytes(*s) }).unwrap_or(""))
    }

    pub fn paragraphs(&self) -> impl Iterator<Item = &'a str> + '_ {
        self.raw_paragraphs
            .iter()
            .map(|s| std::str::from_utf8(unsafe { read_bytes(*s) }).unwrap_or(""))
    }
}

/// Bounded-memory `.pptx` slide streaming reader.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::SlideReader>();
/// ```
pub struct SlideReader {
    raw: NonNull<sys::openxml_slide_reader_t>,
    _env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Exclusive ownership of the cursor may move across threads.
unsafe impl Send for SlideReader {}

impl SlideReader {
    pub(crate) fn new(raw: NonNull<sys::openxml_slide_reader_t>, env: Arc<EnvInner>) -> Self {
        Self {
            raw,
            _env: env,
            _not_sync: PhantomData,
        }
    }

    pub fn next_slide(
        &mut self,
        cancel: Option<&CancelToken>,
    ) -> Result<Option<SlidePageView<'_>>> {
        let mut step = sys::OPENXML_SLIDE_STREAM_STEP_EOF;
        let mut page = sys::openxml_slide_stream_page_t::default();
        page.hdr.struct_size = core::mem::size_of::<sys::openxml_slide_stream_page_t>() as u32;
        let rc = unsafe {
            sys::openxml_slide_reader_next(
                self.raw.as_ptr(),
                &mut step,
                &mut page,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        if step == sys::OPENXML_SLIDE_STREAM_STEP_EOF {
            return Ok(None);
        }
        Ok(Some(SlidePageView {
            slide_index0: page.slide_index0,
            slide_id: page.slide_id,
            part_uri: std::str::from_utf8(unsafe { read_bytes(page.part_uri) }).unwrap_or(""),
            name: std::str::from_utf8(unsafe { read_bytes(page.name) }).unwrap_or(""),
            notes: std::str::from_utf8(unsafe { read_bytes(page.notes) }).unwrap_or(""),
            shapes: unsafe { read_slice::<sys::openxml_slide_stream_shape_t>(page.shapes) },
            raw_paragraphs: unsafe { read_slice::<sys::openxml_str_t>(page.paragraphs) },
            _lt: PhantomData,
        }))
    }

    pub fn skip(&mut self, count: u32, cancel: Option<&CancelToken>) -> Result<u32> {
        let mut skipped = 0u32;
        let rc = unsafe {
            sys::openxml_slide_reader_skip(
                self.raw.as_ptr(),
                count,
                &mut skipped,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(skipped)
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn stats(&self) -> Result<SlideReaderStats> {
        let mut stats = sys::openxml_slide_reader_stats_t::default();
        stats.hdr.struct_size = core::mem::size_of::<sys::openxml_slide_reader_stats_t>() as u32;
        let rc = unsafe { sys::openxml_slide_reader_stats(self.raw.as_ptr(), &mut stats) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(SlideReaderStats {
            slides_read: stats.slides_read,
            slides_total: stats.slides_total,
            shapes_read: stats.shapes_read,
            zip_bytes: stats.zip_bytes,
            uncompressed_bytes: stats.uncompressed_bytes,
            peak_slide_bytes: stats.peak_slide_bytes,
        })
    }
}

impl Drop for SlideReader {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_slide_reader_release(self.raw.as_ptr());
        }
    }
}

/// Word story scope selector for [`WordStoryReader`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WordStoryScope {
    Body,
    Header,
    Footer,
    Footnote,
    Endnote,
    Comment,
}

impl WordStoryScope {
    fn as_u32(self) -> u32 {
        match self {
            Self::Body => sys::OPENXML_WORD_STORY_SCOPE_BODY,
            Self::Header => sys::OPENXML_WORD_STORY_SCOPE_HEADER,
            Self::Footer => sys::OPENXML_WORD_STORY_SCOPE_FOOTER,
            Self::Footnote => sys::OPENXML_WORD_STORY_SCOPE_FOOTNOTE,
            Self::Endnote => sys::OPENXML_WORD_STORY_SCOPE_ENDNOTE,
            Self::Comment => sys::OPENXML_WORD_STORY_SCOPE_COMMENT,
        }
    }
}

/// Options for [`Environment::open_word_story_reader`](crate::Environment::open_word_story_reader).
#[derive(Debug, Default, Clone)]
pub struct WordStoryReaderOptions {
    pub part_uri: Option<String>,
    pub max_zip_bytes: Option<u64>,
    pub max_relationship_bytes: Option<u64>,
    pub max_part_bytes: Option<u64>,
    pub max_paragraph_group_bytes: Option<u64>,
    pub offset: Option<u64>,
    pub limit: Option<u32>,
    pub part_index: Option<u32>,
    pub scope: Option<WordStoryScope>,
}

impl WordStoryReaderOptions {
    pub(crate) fn to_raw(&self) -> Result<sys::openxml_word_story_reader_options_t> {
        let mut raw = sys::openxml_word_story_reader_options_t::default();
        raw.hdr.struct_size =
            core::mem::size_of::<sys::openxml_word_story_reader_options_t>() as u32;
        let mut bits = 0u64;
        if let Some(ref uri) = self.part_uri {
            raw.part_uri = to_c_str(uri)?;
            bits |= 1u64 << 0;
        }
        if let Some(v) = self.max_zip_bytes {
            raw.max_zip_bytes = v;
            bits |= 1u64 << 1;
        }
        if let Some(v) = self.max_relationship_bytes {
            raw.max_relationship_bytes = v;
            bits |= 1u64 << 2;
        }
        if let Some(v) = self.max_part_bytes {
            raw.max_part_bytes = v;
            bits |= 1u64 << 3;
        }
        if let Some(v) = self.max_paragraph_group_bytes {
            raw.max_paragraph_group_bytes = v;
            bits |= 1u64 << 4;
        }
        if let Some(v) = self.offset {
            raw.offset = v;
            bits |= 1u64 << 5;
        }
        if let Some(v) = self.limit {
            raw.limit = v;
            bits |= 1u64 << 6;
        }
        if let Some(v) = self.part_index {
            raw.part_index = v;
            bits |= 1u64 << 7;
        }
        if let Some(scope) = self.scope {
            raw.scope = scope.as_u32();
            bits |= 1u64 << 8;
        }
        raw.present_bits[0] = bits;
        Ok(raw)
    }
}

/// Statistics snapshot for [`WordStoryReader`].
#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub struct WordStoryReaderStats {
    pub paragraphs_read: u64,
    pub paragraphs_scanned: u64,
    pub zip_bytes: u64,
    pub declared_bytes: u64,
    pub inflated_bytes: u64,
    pub peak_parser_bytes: u64,
    pub part_uri: String,
    pub scope: u32,
}

/// Borrowed paragraph emitted by [`WordStoryReader::next_paragraph`].
pub struct WordStoryParagraphView<'a> {
    pub part_uri: &'a str,
    pub paragraph_id: &'a str,
    pub record_id: &'a str,
    pub text: &'a str,
    pub ordinal: u64,
    pub table_depth: u32,
    pub textbox_depth: u32,
    pub scope: u32,
    _lt: PhantomData<&'a mut WordStoryReader>,
}

/// Bounded-memory `.docx` story streaming reader.
///
/// Thread safety: `Send`, intentionally `!Sync`.
///
/// ```compile_fail
/// fn assert_sync<T: Sync>() {}
/// assert_sync::<openxml::WordStoryReader>();
/// ```
pub struct WordStoryReader {
    raw: NonNull<sys::openxml_word_story_reader_t>,
    _env: Arc<EnvInner>,
    _not_sync: PhantomData<Cell<()>>,
}

// SAFETY: Exclusive ownership of the cursor may move across threads.
unsafe impl Send for WordStoryReader {}

impl WordStoryReader {
    pub(crate) fn new(raw: NonNull<sys::openxml_word_story_reader_t>, env: Arc<EnvInner>) -> Self {
        Self {
            raw,
            _env: env,
            _not_sync: PhantomData,
        }
    }

    pub fn next_paragraph(
        &mut self,
        cancel: Option<&CancelToken>,
    ) -> Result<Option<WordStoryParagraphView<'_>>> {
        let mut step = sys::OPENXML_WORD_STORY_STEP_EOF;
        let mut para = sys::openxml_word_story_paragraph_t::default();
        para.hdr.struct_size = core::mem::size_of::<sys::openxml_word_story_paragraph_t>() as u32;
        let rc = unsafe {
            sys::openxml_word_story_reader_next(
                self.raw.as_ptr(),
                &mut step,
                &mut para,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        if step != sys::OPENXML_WORD_STORY_STEP_PARAGRAPH {
            return Ok(None);
        }
        Ok(Some(WordStoryParagraphView {
            part_uri: std::str::from_utf8(unsafe { read_bytes(para.part_uri) }).unwrap_or(""),
            paragraph_id: std::str::from_utf8(unsafe { read_bytes(para.paragraph_id) })
                .unwrap_or(""),
            record_id: std::str::from_utf8(unsafe { read_bytes(para.record_id) }).unwrap_or(""),
            text: std::str::from_utf8(unsafe { read_bytes(para.text) }).unwrap_or(""),
            ordinal: para.ordinal,
            table_depth: para.table_depth,
            textbox_depth: para.textbox_depth,
            scope: para.scope,
            _lt: PhantomData,
        }))
    }

    pub fn skip(&mut self, count: u64, cancel: Option<&CancelToken>) -> Result<u64> {
        let mut skipped = 0u64;
        let rc = unsafe {
            sys::openxml_word_story_reader_skip(
                self.raw.as_ptr(),
                count,
                &mut skipped,
                cancel.map_or(core::ptr::null(), CancelToken::as_ptr),
            )
        };
        if rc == sys::OPENXML_OK {
            Ok(skipped)
        } else {
            Err(Error::from_code(rc))
        }
    }

    pub fn stats(&self) -> Result<WordStoryReaderStats> {
        let mut stats = sys::openxml_word_story_reader_stats_t::default();
        stats.hdr.struct_size =
            core::mem::size_of::<sys::openxml_word_story_reader_stats_t>() as u32;
        let rc = unsafe { sys::openxml_word_story_reader_stats(self.raw.as_ptr(), &mut stats) };
        if rc != sys::OPENXML_OK {
            return Err(Error::from_code(rc));
        }
        Ok(WordStoryReaderStats {
            paragraphs_read: stats.paragraphs_read,
            paragraphs_scanned: stats.paragraphs_scanned,
            zip_bytes: stats.zip_bytes,
            declared_bytes: stats.declared_bytes,
            inflated_bytes: stats.inflated_bytes,
            peak_parser_bytes: stats.peak_parser_bytes,
            part_uri: String::from_utf8_lossy(unsafe { read_bytes(stats.part_uri) }).into_owned(),
            scope: stats.scope,
        })
    }
}

impl Drop for WordStoryReader {
    fn drop(&mut self) {
        unsafe {
            sys::openxml_word_story_reader_release(self.raw.as_ptr());
        }
    }
}
