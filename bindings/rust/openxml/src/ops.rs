//! Typed ergonomic wrappers over common Word, Sheet, Deck, and Package operations.

use openxml_sys as sys;

use crate::cancel::CancelToken;
use crate::doc::{Document, ReadView, Transaction};
use crate::error::{Error, Result};
use crate::omml::{InsertPosition, OmmlBuilder};
use crate::result::QueryResult;
use crate::stream::CellValue;
use crate::to_c_str;

/// Execution mode for spreadsheet matrix writes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MatrixExecMode {
    Atomic,
    Incremental,
    DryRun,
}

impl MatrixExecMode {
    fn as_u8(self) -> u8 {
        match self {
            Self::Atomic => sys::OPENXML_MATRIX_EXEC_MODE_ATOMIC as u8,
            Self::Incremental => sys::OPENXML_MATRIX_EXEC_MODE_INCREMENTAL as u8,
            Self::DryRun => sys::OPENXML_MATRIX_EXEC_MODE_DRY_RUN as u8,
        }
    }
}

/// Receipt returned by typed mutating operations.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct EditReceipt {
    pub revision: u64,
    pub changed: u32,
}

impl EditReceipt {
    fn from_raw(r: sys::openxml_edit_receipt_t) -> Self {
        Self {
            revision: r.revision,
            changed: r.changed,
        }
    }
}

/// Receipt returned by [`Document::sheet_write_matrix`].
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MatrixWriteReceipt {
    pub revision: u64,
    pub processed: u64,
    pub failed_index0: u64,
    pub status: i32,
}

impl MatrixWriteReceipt {
    fn from_raw(r: sys::openxml_matrix_write_receipt_t) -> Self {
        Self {
            revision: r.revision,
            processed: r.processed,
            failed_index0: r.failed_index0,
            status: r.status,
        }
    }
}

/// Options for [`Document::word_replace_text`].
#[derive(Debug, Default, Clone)]
pub struct WordReplaceOptions<'a> {
    pub block_id: Option<&'a str>,
    pub expected_content_hash: Option<&'a str>,
    pub author: Option<&'a str>,
    pub expected_count: Option<u32>,
    pub max_replacements: Option<u32>,
    pub match_case: Option<bool>,
    pub interpret_escapes: Option<bool>,
    pub track_revisions: Option<bool>,
}

fn tribool(v: bool) -> u8 {
    if v {
        sys::OPENXML_TRIBOOL_YES
    } else {
        sys::OPENXML_TRIBOOL_NO
    }
}

impl Document {
    /// Replace text in a Word document body or target block.
    pub fn word_replace_text(
        &self,
        tx: Option<&mut Transaction>,
        old: &str,
        replacement: &str,
        opts: &WordReplaceOptions<'_>,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_word_replace_text_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_word_replace_text_t>() as u32;
        let mut bits = 0u64;
        req.old = to_c_str(old)?;
        bits |= 1u64 << 3;
        req.replacement = to_c_str(replacement)?;
        if let Some(b) = opts.block_id {
            req.block_id = to_c_str(b)?;
            bits |= 1u64 << 1;
        }
        if let Some(h) = opts.expected_content_hash {
            req.expected_content_hash = to_c_str(h)?;
            bits |= 1u64 << 2;
        }
        if let Some(a) = opts.author {
            req.author = to_c_str(a)?;
            bits |= 1u64 << 4;
        }
        if let Some(c) = opts.expected_count {
            req.expected_count = c;
            bits |= 1u64 << 5;
        }
        if let Some(m) = opts.max_replacements {
            req.max_replacements = m;
            bits |= 1u64 << 6;
        }
        if let Some(mc) = opts.match_case {
            req.match_case = tribool(mc);
            bits |= 1u64 << 7;
        }
        if let Some(ie) = opts.interpret_escapes {
            req.interpret_escapes = tribool(ie);
            bits |= 1u64 << 8;
        }
        if let Some(tr) = opts.track_revisions {
            req.track_revisions = tribool(tr);
            bits |= 1u64 << 9;
        }
        req.present_bits[0] = bits;
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_WORD_TEXT_REPLACE_TEXT, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Append or insert a paragraph in a Word document.
    pub fn word_add_paragraph(
        &self,
        tx: Option<&mut Transaction>,
        text: &str,
        style: Option<&str>,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_word_add_paragraph_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_word_add_paragraph_t>() as u32;
        let mut bits = 0u64;
        req.text = to_c_str(text)?;
        bits |= 1u64 << 2;
        if let Some(s) = style {
            req.style = to_c_str(s)?;
            bits |= 1u64 << 4;
        }
        req.present_bits[0] = bits;
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Insert a flat-indexed OMML math formula built with [`OmmlBuilder`].
    pub fn word_insert_omml(
        &self,
        tx: Option<&mut Transaction>,
        anchor_locator: &str,
        builder: &OmmlBuilder,
        position: InsertPosition,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        if !builder.is_balanced() {
            return Err(Error::invalid_argument("unbalanced OMML builder stack"));
        }
        let tree = builder
            .as_raw_tree()
            .ok_or_else(|| Error::invalid_argument("OMML tree exceeds u32 bounds"))?;
        let mut req = sys::openxml_cmd_word_insert_omml_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_word_insert_omml_t>() as u32;
        req.anchor_locator = to_c_str(anchor_locator)?;
        req.tree = core::ptr::from_ref(&tree);
        match position {
            InsertPosition::Before => {
                req.insert_position = sys::OPENXML_INSERT_POS_BEFORE;
            }
            InsertPosition::After => {
                req.insert_position = sys::OPENXML_INSERT_POS_AFTER;
            }
            InsertPosition::AtOffset(off) => {
                req.insert_position = sys::OPENXML_INSERT_POS_AT_OFFSET;
                req.char_offset_utf8 = off;
                req.present_bits[0] |= 1u64 << 0;
            }
        }
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_WORD_MATH_INSERT_OMML, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Write a dense rectangular cell matrix onto a worksheet.
    #[allow(clippy::too_many_arguments)]
    pub fn sheet_write_matrix(
        &self,
        tx: Option<&mut Transaction>,
        sheet_locator: &str,
        start_row0: u32,
        start_col0: u32,
        row_count: u32,
        col_count: u32,
        cells: &[CellValue<'_>],
        exec_mode: MatrixExecMode,
        cancel: Option<&CancelToken>,
    ) -> Result<MatrixWriteReceipt> {
        let mut raw_cells = Vec::with_capacity(cells.len());
        for &c in cells {
            raw_cells.push(c.to_raw()?);
        }
        let mut req = sys::openxml_sheet_matrix_write_req_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_sheet_matrix_write_req_t>() as u32;
        req.sheet_locator = to_c_str(sheet_locator)?;
        req.cells = sys::slice_from_slice(&raw_cells)
            .ok_or_else(|| Error::invalid_argument("cell slice exceeds u32 bounds"))?;
        req.start_row0 = start_row0;
        req.start_col0 = start_col0;
        req.row_count = row_count;
        req.col_count = col_count;
        req.exec_mode = exec_mode.as_u8();
        let raw: sys::openxml_matrix_write_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &req, cancel)? };
        Ok(MatrixWriteReceipt::from_raw(raw))
    }

    /// Set a formula in a worksheet cell.
    pub fn sheet_set_formula(
        &self,
        tx: Option<&mut Transaction>,
        sheet_locator: &str,
        cell: &str,
        formula: &str,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_sheet_set_formula_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_sheet_set_formula_t>() as u32;
        req.sheet_locator = to_c_str(sheet_locator)?;
        req.cell = to_c_str(cell)?;
        req.formula = to_c_str(formula)?;
        req.present_bits[0] = (1u64 << 0) | (1u64 << 2);
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Trigger formula recalculation on a worksheet or entire workbook.
    pub fn sheet_calculate(
        &self,
        tx: Option<&mut Transaction>,
        sheet_locator: Option<&str>,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_sheet_calculate_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_sheet_calculate_t>() as u32;
        if let Some(s) = sheet_locator {
            req.sheet_locator = to_c_str(s)?;
            req.present_bits[0] |= 1u64 << 0;
        }
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_SHEET_FORMULAS_CALCULATE, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Add a new slide to a presentation.
    pub fn deck_add_slide(
        &self,
        tx: Option<&mut Transaction>,
        layout: Option<&str>,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_deck_add_slide_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_deck_add_slide_t>() as u32;
        if let Some(l) = layout {
            req.layout = to_c_str(l)?;
            req.present_bits[0] |= 1u64 << 0;
        }
        let raw: sys::openxml_edit_receipt_t =
            unsafe { self.exec_raw(tx, sys::OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &req, cancel)? };
        Ok(EditReceipt::from_raw(raw))
    }

    /// Write raw XML into a package part via the guarded escape hatch.
    pub fn package_write_part_xml(
        &self,
        tx: Option<&mut Transaction>,
        part_uri: &str,
        xml: &str,
        cancel: Option<&CancelToken>,
    ) -> Result<EditReceipt> {
        let mut req = sys::openxml_cmd_package_write_part_xml_t::default();
        req.hdr.struct_size =
            core::mem::size_of::<sys::openxml_cmd_package_write_part_xml_t>() as u32;
        req.part_uri = to_c_str(part_uri)?;
        req.xml = to_c_str(xml)?;
        let raw: sys::openxml_edit_receipt_t = unsafe {
            self.exec_raw(
                tx,
                sys::OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
                &req,
                cancel,
            )?
        };
        Ok(EditReceipt::from_raw(raw))
    }
}

impl ReadView {
    /// Inspect Word body or story text through this fixed view.
    pub fn word_inspect_text(&self, block_id: Option<&str>) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_word_inspect_text_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_word_inspect_text_t>() as u32;
        if let Some(b) = block_id {
            req.block_id = to_c_str(b)?;
            req.present_bits[0] |= 1u64 << 0;
        }
        unsafe { self.exec_raw(sys::OPENXML_OP_WORD_TEXT_INSPECT_TEXT, &req) }
    }

    /// Read a spreadsheet cell range through this fixed view.
    pub fn sheet_read_range(
        &self,
        sheet_locator: Option<&str>,
        range: &str,
        calculated: Option<bool>,
    ) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_sheet_read_range_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_sheet_read_range_t>() as u32;
        let mut bits = 0u64;
        if let Some(s) = sheet_locator {
            req.sheet_locator = to_c_str(s)?;
            bits |= 1u64 << 0;
        }
        req.range = to_c_str(range)?;
        if let Some(c) = calculated {
            req.calculated = tribool(c);
            bits |= 1u64 << 2;
        }
        req.present_bits[0] = bits;
        unsafe { self.exec_raw(sys::OPENXML_OP_SHEET_CELLS_READ_RANGE, &req) }
    }

    /// Read presentation text through this fixed view.
    pub fn deck_read_text(&self, slide_locator: Option<&str>) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_deck_read_text_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_deck_read_text_t>() as u32;
        if let Some(s) = slide_locator {
            req.slide_locator = to_c_str(s)?;
            req.present_bits[0] |= 1u64 << 0;
        }
        unsafe { self.exec_raw(sys::OPENXML_OP_DECK_TEXT_READ_TEXT, &req) }
    }

    /// List OPC parts matching optional prefix and content-type filters.
    pub fn package_list_parts(
        &self,
        prefix: Option<&str>,
        content_type_contains: Option<&str>,
    ) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_package_list_parts_t::default();
        req.hdr.struct_size = core::mem::size_of::<sys::openxml_cmd_package_list_parts_t>() as u32;
        let mut bits = 0u64;
        if let Some(p) = prefix {
            req.prefix = to_c_str(p)?;
            bits |= 1u64 << 0;
        }
        if let Some(ct) = content_type_contains {
            req.content_type_contains = to_c_str(ct)?;
            bits |= 1u64 << 1;
        }
        req.present_bits[0] = bits;
        unsafe { self.exec_raw(sys::OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, &req) }
    }

    /// Read raw XML for one package part through this fixed view.
    pub fn package_read_part_xml(&self, part_uri: &str) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_package_read_part_xml_t::default();
        req.hdr.struct_size =
            core::mem::size_of::<sys::openxml_cmd_package_read_part_xml_t>() as u32;
        req.part_uri = to_c_str(part_uri)?;
        unsafe { self.exec_raw(sys::OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req) }
    }

    /// Read OPC core properties (`docProps/core.xml`).
    pub fn package_get_core_properties(&self) -> Result<QueryResult> {
        let mut req = sys::openxml_cmd_package_get_core_properties_t::default();
        req.hdr.struct_size =
            core::mem::size_of::<sys::openxml_cmd_package_get_core_properties_t>() as u32;
        unsafe { self.exec_raw(sys::OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, &req) }
    }
}
