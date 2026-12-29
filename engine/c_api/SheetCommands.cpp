/**
 * @file SheetCommands.cpp
 * @brief Cell, formatting, streaming, workbook and structure ABI handlers.
 */

#include "SheetCommandSupport.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_SHEET

namespace ox::abi::cmd {

int sheet_cells_write_matrix(openxml_doc_t& doc, const openxml_sheet_matrix_write_req_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    if (((bits & 1) && r.calc_trigger == OPENXML_CALC_TRIGGER_AUTO) ||
        ((bits & 4) && r.clear_spill_blockers == OPENXML_TRIBOOL_YES)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    ox::Matrix matrix{r.start_row0, r.start_col0, r.row_count, r.col_count, r.exec_mode, &r.cells,
        [](const void* src, unsigned i) noexcept {
            auto& v = item<openxml_cell_value_t>(*static_cast<const openxml_slice_t*>(src), i);
            return ox::Cell{v.kind, text(v.text_or_formula), v.number_val, v.bool_val, v.error_code,
                            v.style_xf_id, v.apply_style_xf == OPENXML_TRIBOOL_YES};
        }};
    ox::Receipt receipt;
    const bool preserve = !(bits & 2) || r.preserve_existing_style != OPENXML_TRIBOOL_NO;
    auto code = status(doc.write_matrix(doc.active_writer, text(r.sheet_locator), matrix, receipt, preserve));
    openxml_matrix_write_receipt_t result{};
    result.hdr.struct_size = sizeof(result);
    result.revision = doc.revision;
    result.processed = receipt.processed;
    result.failed_index0 = receipt.failed;
    result.status = code;
    *static_cast<openxml_matrix_write_receipt_t*>(out) = result;
    return code;
}

int sheet_cells_append_rows(openxml_doc_t& doc, const openxml_cmd_sheet_append_rows_t& r, void* out) noexcept {
    const auto& tree = *r.values;
    auto nodes = tree.nodes;
    const auto start = r.present_bits[0] & 2 ? r.start_col0 : 0u;
    unsigned rows = 0, width = 0, row = 0, cols = 0;
    for (unsigned i = 1; i < nodes.len; ++i) {
        if (doc.cancel.requested()) return OPENXML_ERR_CANCELLED;
        const auto& n = item<openxml_value_node_t>(nodes, i);
        if (!n.parent_idx) {
            if (n.kind != OPENXML_VALUE_KIND_ARRAY || (rows && (!cols || (width && cols != width))))
                return OPENXML_ERR_INVALID_ARGUMENT;
            row = i;
            width = cols;
            cols = 0;
            ++rows;
        } else if (n.parent_idx != row || n.kind < OPENXML_VALUE_KIND_TEXT || ++cols > kMaxSheetCols - start) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
    }
    if (!rows || !cols || (rows > 1 && cols != width)) return OPENXML_ERR_INVALID_ARGUMENT;
    // Preorder validation plus rectangular rows gives constant-time indexing
    // without allocating a second matrix or assuming tightly packed nodes.
    struct Input { openxml_slice_t nodes; Text pool; unsigned cols; } input{nodes, text(tree.utf8_pool), cols};
    ox::Matrix matrix{0, start, rows, cols, OPENXML_MATRIX_EXEC_MODE_ATOMIC, &input,
        [](const void* src, unsigned i) noexcept {
            const auto& data = *static_cast<const Input*>(src);
            const auto& v = item<openxml_value_node_t>(data.nodes, 2 + i + i / data.cols);
            ox::Cell cell{};
            switch (v.kind) {
            case OPENXML_VALUE_KIND_TEXT:
                cell.kind = OPENXML_CELL_VALUE_KIND_TEXT;
                cell.text = data.pool.substr(v.text_offset, v.text_len);
                break;
            case OPENXML_VALUE_KIND_BOOL:
                cell.kind = OPENXML_CELL_VALUE_KIND_BOOL;
                cell.boolean = static_cast<unsigned>(v.integer_value);
                break;
            case OPENXML_VALUE_KIND_INTEGER:
            case OPENXML_VALUE_KIND_NUMBER:
                cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
                cell.number = v.kind == OPENXML_VALUE_KIND_INTEGER ? static_cast<double>(v.integer_value) : v.number_value;
                break;
            }
            return cell;
        }};
    ox::Receipt result;
    if (auto e = status(doc.write_matrix(doc.active_writer, sheet_name(r), matrix, result, true, true))) return e;
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, rows, 0};
    return OPENXML_OK;
}

int sheet_cells_clear_range(openxml_doc_t& doc, const openxml_cmd_sheet_clear_range_t& r, void* out) noexcept {
    auto scope = r.present_bits[0] & 2 ? text(r.scope) : Text("contents");
    auto result = doc.clear_range(doc.active_writer, sheet_name(r), text(r.range), scope);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_copy_range(openxml_doc_t& doc, const openxml_cmd_sheet_copy_range_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::CopyOptions options{
        !(bits & 2) || r.copy_values != OPENXML_TRIBOOL_NO,
        !(bits & 4) || r.copy_formulas != OPENXML_TRIBOOL_NO,
        !(bits & 8) || r.copy_formats != OPENXML_TRIBOOL_NO,
        !(bits & 16) || r.adjust_formulas != OPENXML_TRIBOOL_NO};
    auto result = doc.copy_range(doc.active_writer, sheet_name(r), text(r.source), text(r.destination), options);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

bool parse_style_spec(const openxml_value_tree_t& tree, uint32_t obj_idx,
                      ox::SheetStyleSpec& spec, bool clear_existing) noexcept {
    spec = {};
    spec.clear_existing = clear_existing;
    if (obj_idx >= tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, obj_idx);
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    for (uint32_t i = obj_idx + 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != obj_idx) continue;
        const Text k = vt_key(tree, n);
        if (k == "font") {
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
            spec.has_font = true;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (ck == "name" || ck == "family") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.font_name = vt_text(tree, c);
                } else if (ck == "size") {
                    if (c.kind == OPENXML_VALUE_KIND_INTEGER) spec.font_size = static_cast<double>(c.integer_value);
                    else if (c.kind == OPENXML_VALUE_KIND_NUMBER) spec.font_size = c.number_value;
                    else return false;
                    spec.has_font_size = true;
                } else if (ck == "bold") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.bold = c.integer_value ? 1 : 0;
                } else if (ck == "italic") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.italic = c.integer_value ? 1 : 0;
                } else if (ck == "underline") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.underline = c.integer_value ? 1 : 0;
                } else if (ck == "strike" || ck == "strikethrough") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.strike = c.integer_value ? 1 : 0;
                } else if (ck == "color") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.font_color = vt_text(tree, c);
                }
            }
        } else if (k == "fill") {
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
            spec.has_fill = true;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (ck == "color" || ck == "fg_color") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.fill_color = vt_text(tree, c);
                } else if (ck == "pattern" || ck == "pattern_type") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.fill_pattern = vt_text(tree, c);
                }
            }
        } else if (k == "border") {
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
            spec.has_border = true;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                if (ck == "style") spec.border_style = vt_text(tree, c);
                else if (ck == "color") spec.border_color = vt_text(tree, c);
                else if (ck == "top") spec.border_top = vt_text(tree, c);
                else if (ck == "bottom") spec.border_bottom = vt_text(tree, c);
                else if (ck == "left") spec.border_left = vt_text(tree, c);
                else if (ck == "right") spec.border_right = vt_text(tree, c);
            }
        } else if (k == "alignment") {
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
            spec.has_alignment = true;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (ck == "horizontal") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.horizontal = vt_text(tree, c);
                } else if (ck == "vertical") {
                    if (c.kind != OPENXML_VALUE_KIND_TEXT) return false;
                    spec.vertical = vt_text(tree, c);
                } else if (ck == "wrap_text") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.wrap_text = c.integer_value ? 1 : 0;
                } else if (ck == "indent") {
                    if (c.kind != OPENXML_VALUE_KIND_INTEGER) return false;
                    spec.indent = static_cast<int32_t>(c.integer_value);
                    spec.has_indent = true;
                }
            }
        } else if (k == "number_format") {
            if (n.kind != OPENXML_VALUE_KIND_TEXT) return false;
            spec.has_number_format = true;
            spec.number_format = vt_text(tree, n);
        } else if (k == "protection") {
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
            spec.has_protection = true;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (ck == "locked") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.locked = c.integer_value ? 1 : 0;
                } else if (ck == "hidden") {
                    if (c.kind != OPENXML_VALUE_KIND_BOOL) return false;
                    spec.hidden = c.integer_value ? 1 : 0;
                }
            }
        }
    }
    return true;
}

int sheet_cells_merge_cells(openxml_doc_t& doc, const openxml_cmd_sheet_merge_cells_t& r, void* out) noexcept {
    auto result = doc.merge_cells(doc.active_writer, sheet_name(r), text(r.range));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_unmerge_cells(openxml_doc_t& doc, const openxml_cmd_sheet_unmerge_cells_t& r, void* out) noexcept {
    const Text kind = (r.present_bits[0] & 2) ? text(r.kind) : Text("exact");
    auto result = doc.unmerge_cells(doc.active_writer, sheet_name(r), text(r.range), kind);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_move_range(openxml_doc_t& doc, const openxml_cmd_sheet_move_range_t& r, void* out) noexcept {
    auto result = doc.move_range(doc.active_writer, sheet_name(r), text(r.source), text(r.destination));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_set_hyperlink(openxml_doc_t& doc, const openxml_cmd_sheet_set_hyperlink_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetHyperlinkSpec spec{};
    spec.cell = text(r.cell);
    if (bits & 2) { spec.has_url = true; spec.url = text(r.url); }
    if (bits & 4) { spec.has_target_sheet = true; spec.target_sheet = text(r.target_sheet_locator); }
    if (bits & 8) { spec.has_target_ref = true; spec.target_ref = text(r.target_ref); }
    if (bits & 16) { spec.has_display_text = true; spec.display_text = text(r.display_text); }
    if (bits & 32) { spec.has_tooltip = true; spec.tooltip = text(r.tooltip); }
    auto result = doc.set_hyperlink(doc.active_writer, sheet_name(r), spec);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_fill_template(openxml_doc_t& doc, const openxml_cmd_sheet_fill_template_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::SheetTemplateBinding> bindings(doc.env.memory, Budget::staging);
    if ((bits & 2) && r.data) {
        const auto& tree = *r.data;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            Text val{};
            if (auto e = vt_scalar_to_text(tree, n, arena, val)) return e;
            if (!bindings.push({vt_key(tree, n), val})) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    ox::Vec<ox::SheetTemplateTable> tables(doc.env.memory, Budget::staging);
    ox::Vec<Text> all_cols(doc.env.memory, Budget::staging);
    ox::Vec<Text> all_vals(doc.env.memory, Budget::staging);
    struct TableSlice { Text key; std::size_t col_off, col_cnt, val_off; uint32_t row_cnt; };
    ox::Vec<TableSlice> slices(doc.env.memory, Budget::staging);
    if ((bits & 4) && r.tables) {
        const auto& tree = *r.tables;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& tnode = item<openxml_value_node_t>(tree.nodes, i);
            if (tnode.parent_idx != 0) continue;
            if (tnode.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
            const std::size_t col_off = all_cols.size();
            ox::Vec<uint32_t> row_indices(doc.env.memory, Budget::staging);
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& rnode = item<openxml_value_node_t>(tree.nodes, j);
                if (rnode.parent_idx != i) continue;
                if (rnode.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
                if (!row_indices.push(j)) return OPENXML_ERR_BUDGET_EXCEEDED;
                for (uint32_t k = j + 1; k < tree.nodes.len; ++k) {
                    const auto& fnode = item<openxml_value_node_t>(tree.nodes, k);
                    if (fnode.parent_idx != j) continue;
                    const Text fk = vt_key(tree, fnode);
                    bool found = false;
                    for (std::size_t c = col_off; c < all_cols.size(); ++c) {
                        if (all_cols[c] == fk) { found = true; break; }
                    }
                    if (!found && !all_cols.push(fk)) return OPENXML_ERR_BUDGET_EXCEEDED;
                }
            }
            const std::size_t col_cnt = all_cols.size() - col_off;
            const std::size_t val_off = all_vals.size();
            for (std::size_t ri = 0; ri < row_indices.size(); ++ri) {
                const uint32_t ridx = row_indices[ri];
                for (std::size_t ci = 0; ci < col_cnt; ++ci) {
                    const Text cname = all_cols[col_off + ci];
                    Text val{};
                    for (uint32_t k = ridx + 1; k < tree.nodes.len; ++k) {
                        const auto& fnode = item<openxml_value_node_t>(tree.nodes, k);
                        if (fnode.parent_idx != ridx) continue;
                        if (vt_key(tree, fnode) == cname) {
                            if (auto e = vt_scalar_to_text(tree, fnode, arena, val)) return e;
                            break;
                        }
                    }
                    if (!all_vals.push(val)) return OPENXML_ERR_BUDGET_EXCEEDED;
                }
            }
            if (!slices.push({vt_key(tree, tnode), col_off, col_cnt, val_off,
                              static_cast<uint32_t>(row_indices.size())})) {
                return OPENXML_ERR_BUDGET_EXCEEDED;
            }
        }
    }
    for (std::size_t i = 0; i < slices.size(); ++i) {
        const auto& s = slices[i];
        ox::SheetTemplateTable tbl{};
        tbl.key = s.key;
        tbl.columns = std::span<const Text>(all_cols.data() + s.col_off, s.col_cnt);
        tbl.values = std::span<const Text>(all_vals.data() + s.val_off, s.col_cnt * s.row_cnt);
        tbl.row_count = s.row_cnt;
        if (!tables.push(tbl)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    auto result = doc.fill_sheet_template(doc.active_writer, sheet_name(r),
        std::span<const ox::SheetTemplateBinding>(bindings.data(), bindings.size()),
        std::span<const ox::SheetTemplateTable>(tables.data(), tables.size()));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_replace_text(openxml_doc_t& doc, const openxml_cmd_sheet_replace_text_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetReplaceTextOptions opt{};
    opt.old_text = text(r.old);
    opt.new_text = text(r.replacement);
    if (bits & 2) { opt.has_range = true; opt.range = text(r.range); }
    if (bits & 4) { opt.has_max_replacements = true; opt.max_replacements = r.max_replacements; }
    if (bits & 8) opt.match_case = (r.match_case != OPENXML_TRIBOOL_NO);
    if (bits & 16) opt.match_entire_cell = (r.match_entire_cell == OPENXML_TRIBOOL_YES);
    auto result = doc.replace_sheet_text(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

static int prepare_export(openxml_doc_t& doc, const openxml_cmd_sheet_stream_write_t& r,
                          SheetExportContext& pending) noexcept {
    const auto bits = r.present_bits[0];
    const Text storage = (bits & 1) ? text(r.string_storage) : Text("inline");
    const bool overwrite = (bits & 4) && r.overwrite == OPENXML_TRIBOOL_YES;

    ox::Vec<Text> style_names(doc.env.memory, Budget::staging);
    ox::Vec<ox::SheetStyleSpec> style_specs(doc.env.memory, Budget::staging);
    if ((bits & 2) && r.styles) {
        const auto& st = *r.styles;
        ox::Vec<uint32_t> st_ends(doc.env.memory, Budget::staging);
        if (!build_subtree_ends(st, st_ends)) return OPENXML_ERR_BUDGET_EXCEEDED;
        for (uint32_t i = 1; i < st_ends[0]; i = st_ends[i]) {
            const auto& n = item<openxml_value_node_t>(st.nodes, i);
            ox::SheetStyleSpec spec{};
            if (!parse_style_spec(st, i, spec, false)) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!style_names.push(vt_key(st, n)) || !style_specs.push(spec)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    auto find_style = [&](Text name) noexcept -> uint32_t {
        for (std::size_t i = 0; i < style_names.size(); ++i) {
            if (style_names[i] == name) return static_cast<uint32_t>(i);
        }
        return UINT32_MAX;
    };

    const auto& shtree = *r.sheets;
    ox::Vec<uint32_t> sh_ends(doc.env.memory, Budget::staging);
    if (!build_subtree_ends(shtree, sh_ends)) return OPENXML_ERR_BUDGET_EXCEEDED;
    ox::Vec<uint32_t> all_row_nums(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> all_row_offs(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> all_cell_cols(doc.env.memory, Budget::staging);
    ox::Vec<ox::Cell> all_cells(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> all_cell_styles(doc.env.memory, Budget::staging);
    struct SheetSlice { Text name; std::size_t rnum_off, rnum_cnt, roff_off, roff_cnt, cell_off, cell_cnt; };
    ox::Vec<SheetSlice> sheet_slices(doc.env.memory, Budget::staging);

    auto parse_checked_coord = [](const openxml_value_node_t& n, int64_t max_val, uint32_t& out) noexcept -> bool {
        if (n.kind != OPENXML_VALUE_KIND_INTEGER || n.integer_value < 1 || n.integer_value > max_val) {
            return false;
        }
        out = static_cast<uint32_t>(n.integer_value);
        return true;
    };

    auto parse_cell_node = [&](uint32_t idx, ox::Cell& cell, uint32_t& style_id,
                               uint32_t& explicit_col, bool& has_explicit_col) noexcept -> int {
        const auto& cn = item<openxml_value_node_t>(shtree.nodes, idx);
        cell = {};
        style_id = UINT32_MAX;
        explicit_col = 0;
        has_explicit_col = false;
        switch (cn.kind) {
        case OPENXML_VALUE_KIND_NIL:
            cell.kind = OPENXML_CELL_VALUE_KIND_BLANK;
            return OPENXML_OK;
        case OPENXML_VALUE_KIND_INTEGER:
            cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
            cell.number = static_cast<double>(cn.integer_value);
            return OPENXML_OK;
        case OPENXML_VALUE_KIND_NUMBER:
            cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
            cell.number = cn.number_value;
            return OPENXML_OK;
        case OPENXML_VALUE_KIND_BOOL:
            cell.kind = OPENXML_CELL_VALUE_KIND_BOOL;
            cell.boolean = cn.integer_value ? 1u : 0u;
            return OPENXML_OK;
        case OPENXML_VALUE_KIND_TEXT:
            cell.kind = OPENXML_CELL_VALUE_KIND_TEXT;
            cell.text = vt_text(shtree, cn);
            return OPENXML_OK;
        case OPENXML_VALUE_KIND_OBJECT:
            for (uint32_t k = idx + 1; k < sh_ends[idx]; k = sh_ends[k]) {
                const auto& fn = item<openxml_value_node_t>(shtree.nodes, k);
                const Text fk = vt_key(shtree, fn);
                if (fk == "value") {
                    if (fn.kind == OPENXML_VALUE_KIND_INTEGER) { cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER; cell.number = static_cast<double>(fn.integer_value); }
                    else if (fn.kind == OPENXML_VALUE_KIND_NUMBER) { cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER; cell.number = fn.number_value; }
                    else if (fn.kind == OPENXML_VALUE_KIND_BOOL) { cell.kind = OPENXML_CELL_VALUE_KIND_BOOL; cell.boolean = fn.integer_value ? 1u : 0u; }
                    else if (fn.kind == OPENXML_VALUE_KIND_TEXT) { cell.kind = OPENXML_CELL_VALUE_KIND_TEXT; cell.text = vt_text(shtree, fn); }
                    else if (fn.kind == OPENXML_VALUE_KIND_NIL) { cell.kind = OPENXML_CELL_VALUE_KIND_BLANK; }
                    else return OPENXML_ERR_INVALID_ARGUMENT;
                } else if (fk == "formula") {
                    if (fn.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
                    cell.kind = OPENXML_CELL_VALUE_KIND_FORMULA;
                    cell.text = vt_text(shtree, fn);
                } else if (fk == "style") {
                    if (fn.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
                    const uint32_t sid = find_style(vt_text(shtree, fn));
                    if (sid == UINT32_MAX) return OPENXML_ERR_INVALID_ARGUMENT;
                    style_id = sid;
                } else if (fk == "col") {
                    if (has_explicit_col || !parse_checked_coord(fn, kMaxSheetCols, explicit_col)) {
                        return OPENXML_ERR_INVALID_ARGUMENT;
                    }
                    has_explicit_col = true;
                }
            }
            return OPENXML_OK;
        default:
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
    };

    for (uint32_t i = 1; i < sh_ends[0]; i = sh_ends[i]) {
        const auto& snode = item<openxml_value_node_t>(shtree.nodes, i);
        if (snode.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        Text sname{};
        uint32_t rows_idx = UINT32_MAX;
        for (uint32_t j = i + 1; j < sh_ends[i]; j = sh_ends[j]) {
            const auto& fn = item<openxml_value_node_t>(shtree.nodes, j);
            const Text fk = vt_key(shtree, fn);
            if (fk == "name") {
                if (fn.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
                sname = vt_text(shtree, fn);
            } else if (fk == "rows") {
                if (fn.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
                rows_idx = j;
            }
        }
        if (sname.empty()) return OPENXML_ERR_INVALID_ARGUMENT;
        const std::size_t rnum_off = all_row_nums.size();
        const std::size_t roff_off = all_row_offs.size();
        const std::size_t cell_off = all_cells.size();
        if (!all_row_offs.push(0)) return OPENXML_ERR_BUDGET_EXCEEDED;
        uint32_t auto_row = 1;
        if (rows_idx != UINT32_MAX) {
            for (uint32_t j = rows_idx + 1; j < sh_ends[rows_idx]; j = sh_ends[j]) {
                const auto& rnode = item<openxml_value_node_t>(shtree.nodes, j);
                uint32_t row_num = auto_row;
                bool has_explicit_row = false;
                uint32_t cells_parent = UINT32_MAX;
                if (rnode.kind == OPENXML_VALUE_KIND_ARRAY) {
                    cells_parent = j;
                } else if (rnode.kind == OPENXML_VALUE_KIND_OBJECT) {
                    for (uint32_t k = j + 1; k < sh_ends[j]; k = sh_ends[k]) {
                        const auto& rf = item<openxml_value_node_t>(shtree.nodes, k);
                        const Text rfk = vt_key(shtree, rf);
                        if (rfk == "row") {
                            if (has_explicit_row || !parse_checked_coord(rf, kMaxSheetRows, row_num)) {
                                return OPENXML_ERR_INVALID_ARGUMENT;
                            }
                            has_explicit_row = true;
                        } else if (rfk == "cells") {
                            if (rf.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
                            cells_parent = k;
                        }
                    }
                } else {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
                if (!has_explicit_row && row_num > kMaxSheetRows) {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
                auto_row = row_num + 1;
                if (!all_row_nums.push(row_num)) return OPENXML_ERR_BUDGET_EXCEEDED;
                uint32_t auto_col = 1;
                if (cells_parent != UINT32_MAX) {
                    for (uint32_t k = cells_parent + 1; k < sh_ends[cells_parent]; k = sh_ends[k]) {
                        ox::Cell cell{};
                        uint32_t sid = UINT32_MAX, exp_col = 0;
                        bool has_exp_col = false;
                        if (auto e = parse_cell_node(k, cell, sid, exp_col, has_exp_col)) return e;
                        const uint32_t col_num = has_exp_col ? exp_col : auto_col;
                        if (!has_exp_col && col_num > kMaxSheetCols) {
                            return OPENXML_ERR_INVALID_ARGUMENT;
                        }
                        auto_col = col_num + 1;
                        if (!all_cell_cols.push(col_num) || !all_cells.push(cell) || !all_cell_styles.push(sid))
                            return OPENXML_ERR_BUDGET_EXCEEDED;
                    }
                }
                if (!all_row_offs.push(static_cast<uint32_t>(all_cells.size() - cell_off)))
                    return OPENXML_ERR_BUDGET_EXCEEDED;
            }
        }
        if (!sheet_slices.push({sname, rnum_off, all_row_nums.size() - rnum_off,
                                roff_off, all_row_offs.size() - roff_off,
                                cell_off, all_cells.size() - cell_off})) {
            return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    ox::Vec<ox::SheetStreamWriteSheet> sheets(doc.env.memory, Budget::staging);
    for (std::size_t i = 0; i < sheet_slices.size(); ++i) {
        const auto& s = sheet_slices[i];
        ox::SheetStreamWriteSheet sw{};
        sw.name = s.name;
        sw.row_numbers = std::span<const uint32_t>(all_row_nums.data() + s.rnum_off, s.rnum_cnt);
        sw.row_offsets = std::span<const uint32_t>(all_row_offs.data() + s.roff_off, s.roff_cnt);
        sw.cell_cols = std::span<const uint32_t>(all_cell_cols.data() + s.cell_off, s.cell_cnt);
        sw.cells = std::span<const ox::Cell>(all_cells.data() + s.cell_off, s.cell_cnt);
        sw.cell_style_ids = std::span<const uint32_t>(all_cell_styles.data() + s.cell_off, s.cell_cnt);
        if (!sheets.push(sw)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    auto result = doc.stream_write_sheet(pending.archive, text(r.path), storage, overwrite,
        std::span<const ox::SheetStyleSpec>(style_specs.data(), style_specs.size()),
        std::span<const ox::SheetStreamWriteSheet>(sheets.data(), sheets.size()));
    if (!result) return status(result.error());
    pending.receipt = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_stream_write(openxml_doc_t& doc, const openxml_cmd_sheet_stream_write_t& r, void*) noexcept {
    auto* pending = doc.sheet_export;
    if (!pending) return OPENXML_ERR_TX_CONFLICT;
    // checked() has already captured the complete validated tree when recording.
    // Otherwise own it on the staging ledger for just this call.
    RecordedCommand scratch(doc.env.memory, Budget::staging);
    auto& tape = *doc.log;
    if (!tape.enabled && !scratch.capture(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, r))
        return OPENXML_ERR_BUDGET_EXCEEDED;
    const auto& copy = tape.enabled ? tape.entries[tape.entries.size() - 1] : scratch;
    const auto* input = static_cast<const openxml_cmd_sheet_stream_write_t*>(copy.request);
    pending->lock.unlock();
    const int code = prepare_export(doc, *input, *pending);
    pending->lock.lock();
    return code;
}

int sheet_formatting_set_style(openxml_doc_t& doc, const openxml_cmd_sheet_set_style_t& r, void* out) noexcept {
    ox::SheetStyleSpec spec{};
    const bool clear_existing = (r.present_bits[0] & 2) && r.clear_existing == OPENXML_TRIBOOL_YES;
    if (!parse_style_spec(*r.style, 0, spec, clear_existing)) return OPENXML_ERR_INVALID_ARGUMENT;
    auto result = doc.set_sheet_style(doc.active_writer, sheet_name(r), text(r.range), spec);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_formatting_set_number_format(openxml_doc_t& doc, const openxml_cmd_sheet_set_number_format_t& r, void* out) noexcept {
    auto result = doc.set_sheet_number_format(doc.active_writer, sheet_name(r), text(r.range), text(r.format_code));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_add_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_add_sheet_t& r, void* out) noexcept {
    const Text pos = (r.present_bits[0] & (1u << 0)) ? text(r.position) : Text{};
    auto result = doc.add_sheet(doc.active_writer, text(r.name), pos);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_rename_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_rename_sheet_t& r, void* out) noexcept {
    auto result = doc.rename_sheet(doc.active_writer, text(r.sheet_locator), text(r.new_name));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_delete_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_delete_sheet_t& r, void* out) noexcept {
    auto result = doc.delete_sheet(doc.active_writer, text(r.sheet_locator));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_set_sheet_properties(openxml_doc_t& doc, const openxml_cmd_sheet_set_sheet_properties_t& r, void* out) noexcept {
    const bool has_vis = (r.present_bits[0] & (1u << 1)) != 0;
    const Text vis = has_vis ? text(r.visibility) : Text{};
    const bool has_color = (r.present_bits[0] & (1u << 2)) != 0;
    auto result = doc.set_sheet_properties(doc.active_writer, sheet_name(r), has_vis, vis, has_color, r.tab_color_rgba8);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_set_workbook_view(openxml_doc_t& doc, const openxml_cmd_sheet_set_workbook_view_t& r, void* out) noexcept {
    const bool has_active = (r.present_bits[0] & (1u << 0)) != 0;
    const Text active = has_active ? text(r.active_sheet_locator) : Text{};
    const bool has_calc = (r.present_bits[0] & (1u << 1)) != 0;
    const Text calc = has_calc ? text(r.calc_mode) : Text{};
    const bool has_full = (r.present_bits[0] & (1u << 2)) != 0;
    const bool full_calc = has_full && r.full_calc_on_load == OPENXML_TRIBOOL_YES;
    auto result = doc.set_workbook_view(doc.active_writer, has_active, active, has_calc, calc, has_full, full_calc);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_move_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_move_sheet_t& r, void* out) noexcept {
    auto result = doc.move_sheet(doc.active_writer, r.from_index, r.to_index);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_workbook_copy_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_copy_sheet_t& r, void* out) noexcept {
    Text src_loc = Text("sheet:0");
    if (r.present_bits[0] & (1u << 0)) src_loc = text(r.source_sheet_locator);
    else if (r.present_bits[0] & (1u << 1)) src_loc = text(r.sheet_locator);
    ox::Bytes src_data{};
    if ((r.present_bits[0] & (1u << 2)) && r.source_data.ptr && r.source_data.len > 0) {
        src_data = ox::Bytes(static_cast<const std::byte*>(r.source_data.ptr), r.source_data.len);
    }
    const Text src_path = (r.present_bits[0] & (1u << 3)) ? text(r.source_path) : Text{};
    const bool has_idx = (r.present_bits[0] & (1u << 4)) != 0;
    ox::Blob captured_source;
    const bool capture = doc.log && doc.log->enabled && !src_path.empty() && src_data.empty();
    auto result = doc.copy_sheet(doc.active_writer, src_loc, src_data, src_path, text(r.new_name),
                                 has_idx, r.insert_index, capture ? &captured_source : nullptr);
    if (!result) return status(result.error());
    if (capture && !captured_source.bytes().empty()) {
        doc.last_captured_blob = std::move(captured_source);
    }
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_insert_rows(openxml_doc_t& doc, const openxml_cmd_sheet_insert_rows_t& r, void* out) noexcept {
    const Text copy_fmt = (r.present_bits[0] & (1u << 1)) ? text(r.copy_format_from) : Text{};
    auto result = doc.insert_sheet_rows(doc.active_writer, sheet_name(r), r.index_row0, r.count, copy_fmt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_delete_rows(openxml_doc_t& doc, const openxml_cmd_sheet_delete_rows_t& r, void* out) noexcept {
    const uint32_t cnt = (r.present_bits[0] & (1u << 2)) ? r.count : 1u;
    auto result = doc.delete_sheet_rows(doc.active_writer, sheet_name(r), r.index_row0, cnt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_set_row_col_state(openxml_doc_t& doc, const openxml_cmd_sheet_set_row_col_state_t& r, void* out) noexcept {
    ox::SheetRowColStateOptions opt{};
    opt.axis = text(r.axis);
    opt.start = r.start;
    opt.end = (r.present_bits[0] & (1u << 2)) ? r.end : r.start;
    if (r.present_bits[0] & (1u << 3)) { opt.has_outline_level = true; opt.outline_level = r.outline_level; }
    if (r.present_bits[0] & (1u << 4)) { opt.has_hidden = true; opt.hidden = (r.hidden == OPENXML_TRIBOOL_YES); }
    if (r.present_bits[0] & (1u << 5)) { opt.has_collapsed = true; opt.collapsed = (r.collapsed == OPENXML_TRIBOOL_YES); }
    if (r.present_bits[0] & (1u << 6)) { opt.has_summary_below = true; opt.summary_below = (r.summary_below == OPENXML_TRIBOOL_YES); }
    if (r.present_bits[0] & (1u << 7)) { opt.has_summary_right = true; opt.summary_right = (r.summary_right == OPENXML_TRIBOOL_YES); }
    auto result = doc.set_sheet_row_col_state(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_insert_columns(openxml_doc_t& doc, const openxml_cmd_sheet_insert_columns_t& r, void* out) noexcept {
    const uint32_t cnt = (r.present_bits[0] & (1u << 2)) ? r.count : 1u;
    auto result = doc.insert_sheet_columns(doc.active_writer, sheet_name(r), r.index_col0, cnt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_delete_columns(openxml_doc_t& doc, const openxml_cmd_sheet_delete_columns_t& r, void* out) noexcept {
    const uint32_t cnt = (r.present_bits[0] & (1u << 2)) ? r.count : 1u;
    auto result = doc.delete_sheet_columns(doc.active_writer, sheet_name(r), r.index_col0, cnt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_set_dimensions(openxml_doc_t& doc, const openxml_cmd_sheet_set_dimensions_t& r, void* out) noexcept {
    std::span<const int64_t> row_h{};
    if ((r.present_bits[0] & (1u << 1)) && r.row_heights_emu.ptr && r.row_heights_emu.len > 0) {
        row_h = {static_cast<const int64_t*>(r.row_heights_emu.ptr), r.row_heights_emu.len};
    }
    std::span<const int64_t> col_w{};
    if ((r.present_bits[0] & (1u << 2)) && r.column_widths_emu.ptr && r.column_widths_emu.len > 0) {
        col_w = {static_cast<const int64_t*>(r.column_widths_emu.ptr), r.column_widths_emu.len};
    }
    ox::SheetAutoFitOptions af{};
    ox::Vec<uint32_t> af_cols(doc.env.memory, Budget::staging);
    if ((r.present_bits[0] & (1u << 3)) && r.auto_fit_columns) {
        const auto& tree = *r.auto_fit_columns;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        af.enabled = true;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = vt_key(tree, n);
            if (k == "enabled") {
                if (n.kind != OPENXML_VALUE_KIND_BOOL) return OPENXML_ERR_INVALID_ARGUMENT;
                af.enabled = (n.integer_value != 0);
            } else if (k == "min_width") {
                if (n.kind == OPENXML_VALUE_KIND_INTEGER) af.min_width = static_cast<double>(n.integer_value);
                else if (n.kind == OPENXML_VALUE_KIND_NUMBER) af.min_width = n.number_value;
                else return OPENXML_ERR_INVALID_ARGUMENT;
            } else if (k == "max_width") {
                if (n.kind == OPENXML_VALUE_KIND_INTEGER) af.max_width = static_cast<double>(n.integer_value);
                else if (n.kind == OPENXML_VALUE_KIND_NUMBER) af.max_width = n.number_value;
                else return OPENXML_ERR_INVALID_ARGUMENT;
            } else if (k == "padding") {
                if (n.kind == OPENXML_VALUE_KIND_INTEGER) af.padding = static_cast<double>(n.integer_value);
                else if (n.kind == OPENXML_VALUE_KIND_NUMBER) af.padding = n.number_value;
                else return OPENXML_ERR_INVALID_ARGUMENT;
            } else if (k == "columns") {
                if (n.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
                for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                    const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                    if (c.parent_idx != i) continue;
                    if (c.kind != OPENXML_VALUE_KIND_INTEGER || c.integer_value <= 0) return OPENXML_ERR_INVALID_ARGUMENT;
                    if (!af_cols.push(static_cast<uint32_t>(c.integer_value))) return OPENXML_ERR_BUDGET_EXCEEDED;
                }
            }
        }
        af.columns = std::span<const uint32_t>(af_cols.data(), af_cols.size());
    }
    auto result = doc.set_sheet_dimensions(doc.active_writer, sheet_name(r), row_h, col_w, af);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_structure_freeze_panes(openxml_doc_t& doc, const openxml_cmd_sheet_freeze_panes_t& r, void* out) noexcept {
    const uint32_t rows = (r.present_bits[0] & (1u << 1)) ? r.rows : 0u;
    const uint32_t cols = (r.present_bits[0] & (1u << 2)) ? r.columns : 0u;
    auto result = doc.freeze_sheet_panes(doc.active_writer, sheet_name(r), rows, cols);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_cells_read_range(const openxml_view_t* view, const openxml_cmd_sheet_read_range_t* req,
                                  openxml_result_t** out, QueryDiagnostic& diag) {
    const auto bits = req->present_bits[0];
    if (((bits & 2) && text(req->resolve) != "stored") ||
        ((bits & 4) && req->calculated == OPENXML_TRIBOOL_YES) ||
        ((bits & 16) && req->include_styles == OPENXML_TRIBOOL_YES)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::RangeData data(env);
    if (auto e = status(doc.read_range(sheet_name(*req), text(req->range), data))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    auto root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", sheet_name(*req));
    tree.add_text(root, "range", text(req->range));
    const bool styles = (bits & 8) && req->include_style_id == OPENXML_TRIBOOL_YES;
    for (unsigned pass = 0; pass <= unsigned(styles); ++pass) {
        auto rows = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, pass ? "style_ids" : "rows");
        for (unsigned i = 0; i < data.cells.size() && tree.ok;) {
            auto row = tree.add_node(rows, OPENXML_VALUE_KIND_ARRAY, {});
            for (unsigned j = 0; j < data.bounds.cols && tree.ok; ++j, ++i) {
                const auto& cell = data.cells[i];
                if (pass) tree.add_int(row, {}, cell.style);
                else if (cell.kind == OPENXML_CELL_VALUE_KIND_BLANK) tree.add_node(row, OPENXML_VALUE_KIND_NIL, {});
                else if (cell.kind == OPENXML_CELL_VALUE_KIND_NUMBER) {
                    auto index = tree.add_node(row, OPENXML_VALUE_KIND_NUMBER, {});
                    if (tree.ok) tree.nodes[index].number_value = cell.number;
                } else if (cell.kind == OPENXML_CELL_VALUE_KIND_BOOL) {
                    auto index = tree.add_node(row, OPENXML_VALUE_KIND_BOOL, {});
                    if (tree.ok) tree.nodes[index].integer_value = cell.boolean;
                } else tree.add_text(row, {}, cell.text);
            }
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int sheet_cells_stream_read(const openxml_view_t* view, const openxml_cmd_sheet_stream_read_t* req,
                                   openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    ox::SheetStreamReadOptions opt{};
    opt.path = text(req->path);
    if (bits & (1u << 0)) { opt.has_sheet_locator = true; opt.sheet_locator = text(req->sheet_locator); }
    if (bits & (1u << 1)) opt.max_archive_bytes = req->max_archive_bytes;
    if (bits & (1u << 2)) opt.max_part_bytes = req->max_part_bytes;
    if (bits & (1u << 3)) opt.max_row_bytes = req->max_row_bytes;
    if (bits & (1u << 4)) opt.max_shared_string_bytes = req->max_shared_string_bytes;
    if (bits & (1u << 5)) opt.start_row0 = req->start_row0;
    if (bits & (1u << 6)) opt.max_rows = req->max_rows;
    if (bits & (1u << 7)) opt.limit = req->limit;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SheetStreamReadResult res(env);
    if (auto e = status(doc.stream_read_sheet(opt, res))) return e;
    diag.phase = OPENXML_ERROR_PHASE_PUBLICATION;
    // Each row and cell contributes exactly three nodes. Share key strings (including
    // "row" within "rows") and write directly into the unpublished result lease.
    static constexpr Text keys = "sheettruncatedrowscellscolvalue";
    struct Key { uint32_t offset{}, length{}; };
    constexpr auto key = [](Text name) consteval {
        const auto token = keys.substr(keys.find(name), name.size());
        return Key{static_cast<uint32_t>(token.data() - keys.data()), static_cast<uint32_t>(name.size())};
    };
    const uint64_t count = 4 + 3 * (uint64_t(res.rows.size()) + res.cells.size());
    if (count > UINT32_MAX || !fits_pool(res.text.size(), keys.size())) return OPENXML_ERR_SECURITY_LIMIT;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        ValueStorage dst;
        if (int e = dst.allocate(result, doc.revision, static_cast<size_t>(count), res.text.size() + keys.size()))
            return e;
        if (res.text.size()) std::memcpy(dst.pool, res.text.data(), res.text.size());
        std::memcpy(dst.pool + res.text.size(), keys.data(), keys.size());
        uint32_t next = 0;
        auto add = [&](uint32_t parent, uint8_t kind, Key field = {}) noexcept -> uint32_t {
            const uint32_t index = next++;
            auto& n = *std::construct_at(dst.nodes + index);
            n.kind = kind;
            n.parent_idx = parent;
            if (field.length) {
                n.key_offset = static_cast<uint32_t>(res.text.size() + field.offset);
                n.key_len = field.length;
            }
            return index;
        };
        const auto root = add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        dst.nodes[add(root, OPENXML_VALUE_KIND_TEXT, key("sheet"))].text_len = res.sheet_name_length;
        dst.nodes[add(root, OPENXML_VALUE_KIND_BOOL, key("truncated"))].integer_value = res.truncated;
        const auto rows = add(root, OPENXML_VALUE_KIND_ARRAY, key("rows"));
        for (std::size_t i = 0; i < res.rows.size(); ++i) {
            const auto& r = res.rows[i];
            const auto row = add(rows, OPENXML_VALUE_KIND_OBJECT);
            dst.nodes[add(row, OPENXML_VALUE_KIND_INTEGER, key("row"))].integer_value = r.row1;
            const auto cells = add(row, OPENXML_VALUE_KIND_ARRAY, key("cells"));
            for (uint32_t k = 0; k < r.cell_count; ++k) {
                const auto& c = res.cells[r.first_cell + k];
                const auto cell = add(cells, OPENXML_VALUE_KIND_OBJECT);
                dst.nodes[add(cell, OPENXML_VALUE_KIND_INTEGER, key("col"))].integer_value = c.col1;
                auto& value = dst.nodes[add(cell, OPENXML_VALUE_KIND_TEXT, key("value"))];
                if (c.kind == OPENXML_CELL_VALUE_KIND_BLANK) value.kind = OPENXML_VALUE_KIND_NIL;
                else if (c.kind == OPENXML_CELL_VALUE_KIND_NUMBER) {
                    value.kind = OPENXML_VALUE_KIND_NUMBER;
                    value.number_value = c.number;
                } else if (c.kind == OPENXML_CELL_VALUE_KIND_BOOL) {
                    value.kind = OPENXML_VALUE_KIND_BOOL;
                    value.integer_value = c.number != 0;
                } else {
                    value.text_offset = c.text_offset;
                    value.text_len = c.text_length;
                }
            }
        }
        return OPENXML_OK;
    }, env);
}

int sheet_formatting_inspect_styles(const openxml_view_t* view, const openxml_cmd_sheet_inspect_styles_t* req,
                                           openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const Text scope = (bits & (1u << 0)) ? text(req->scope) : Text("workbook");
    const Text sheet = (bits & (1u << 1)) ? text(req->sheet_locator) : Text("sheet:0");
    const Text range = (bits & (1u << 2)) ? text(req->range) : Text{};
    const bool effective = !(bits & (1u << 3)) || text(req->resolve) == "effective";
    const bool used_only = (bits & (1u << 4)) && req->used_only == OPENXML_TRIBOOL_YES;
    const bool sparse = (bits & (1u << 5)) && req->sparse == OPENXML_TRIBOOL_YES;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SheetStyleInspectResult res(env);
    if (auto e = status(doc.inspect_sheet_styles(scope, sheet, range, effective, used_only, sparse, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "scope", scope);
    tree.add_text(root, "sheet", res.sheet_name);
    const uint32_t styles = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "styles");
    for (std::size_t i = 0; i < res.styles.size() && tree.ok; ++i) {
        const auto& s = res.styles[i];
        const uint32_t sobj = tree.add_node(styles, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(sobj, "xf_id", s.xf_id);
        tree.add_int(sobj, "num_fmt_id", s.num_fmt_id);
        if (!s.num_fmt_code.empty()) tree.add_text(sobj, "num_fmt_code", s.num_fmt_code);
        tree.add_int(sobj, "font_id", s.font_id);
        if (!s.font_name.empty()) tree.add_text(sobj, "font_name", s.font_name);
        if (s.font_size > 0.0) {
            const uint32_t idx = tree.add_node(sobj, OPENXML_VALUE_KIND_NUMBER, "font_size");
            if (tree.ok) tree.nodes[idx].number_value = s.font_size;
        }
        tree.add_bool(sobj, "bold", s.bold);
        tree.add_bool(sobj, "italic", s.italic);
        if (!s.font_color.empty()) tree.add_text(sobj, "font_color", s.font_color);
        tree.add_int(sobj, "fill_id", s.fill_id);
        if (!s.fill_color.empty()) tree.add_text(sobj, "fill_color", s.fill_color);
        tree.add_int(sobj, "border_id", s.border_id);
        if (!s.horizontal.empty()) tree.add_text(sobj, "horizontal", s.horizontal);
        if (!s.vertical.empty()) tree.add_text(sobj, "vertical", s.vertical);
        tree.add_bool(sobj, "wrap_text", s.wrap_text);
        tree.add_bool(sobj, "used", s.used);
    }
    if (scope == "range") {
        if (sparse) {
            const uint32_t cells = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "cells");
            for (std::size_t i = 0; i < res.sparse_rows.size() && tree.ok; ++i) {
                const uint32_t cobj = tree.add_node(cells, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_int(cobj, "row", res.sparse_rows[i]);
                tree.add_int(cobj, "col", res.sparse_cols[i]);
                tree.add_int(cobj, "xf_id", res.sparse_styles[i]);
            }
        } else {
            const uint32_t sids = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "style_ids");
            for (unsigned r = 0; r < res.bounds.rows && tree.ok; ++r) {
                const uint32_t row = tree.add_node(sids, OPENXML_VALUE_KIND_ARRAY, {});
                for (unsigned c = 0; c < res.bounds.cols && tree.ok; ++c) {
                    tree.add_int(row, {}, res.style_ids[std::size_t(r) * res.bounds.cols + c]);
                }
            }
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int sheet_structure_inspect_layout(const openxml_view_t* view, const openxml_cmd_sheet_inspect_layout_t* req,
                                          openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const Text sheet = (bits & (1u << 0)) ? text(req->sheet_locator) : Text("sheet:0");
    std::span<const uint32_t> row_range{};
    if ((bits & (1u << 1)) && req->row_range.ptr && req->row_range.len > 0) {
        row_range = {static_cast<const uint32_t*>(req->row_range.ptr), req->row_range.len};
    }
    std::span<const uint32_t> col_range{};
    if ((bits & (1u << 2)) && req->col_range.ptr && req->col_range.len > 0) {
        col_range = {static_cast<const uint32_t*>(req->col_range.ptr), req->col_range.len};
    }
    const bool include_print = (bits & (1u << 3)) && req->include_print == OPENXML_TRIBOOL_YES;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SheetLayoutInspectResult res(env);
    if (auto e = status(doc.inspect_sheet_layout(sheet, row_range, col_range, include_print, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", res.sheet_name);
    if (!res.dimension.empty()) tree.add_text(root, "dimension", res.dimension);
    const uint32_t freeze = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "freeze_panes");
    tree.add_int(freeze, "rows", res.freeze_rows);
    tree.add_int(freeze, "columns", res.freeze_cols);
    if (!res.freeze_top_left.empty()) tree.add_text(freeze, "top_left", res.freeze_top_left);
    if (!res.freeze_state.empty()) tree.add_text(freeze, "state", res.freeze_state);
    const uint32_t outline = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "outline");
    tree.add_bool(outline, "summary_below", res.summary_below);
    tree.add_bool(outline, "summary_right", res.summary_right);
    const uint32_t merges = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "merged_cells");
    for (std::size_t i = 0; i < res.merged_cells.size() && tree.ok; ++i) {
        tree.add_text(merges, {}, res.merged_cells[i]);
    }
    const uint32_t rows = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "rows");
    for (std::size_t i = 0; i < res.row_states.size() && tree.ok; ++i) {
        const auto& rs = res.row_states[i];
        const uint32_t robj = tree.add_node(rows, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(robj, "row", rs.row);
        if (rs.has_height) {
            const uint32_t idx = tree.add_node(robj, OPENXML_VALUE_KIND_NUMBER, "height");
            if (tree.ok) tree.nodes[idx].number_value = rs.height_pt;
        }
        tree.add_bool(robj, "hidden", rs.hidden);
        tree.add_bool(robj, "collapsed", rs.collapsed);
        tree.add_int(robj, "outline_level", rs.outline_level);
    }
    const uint32_t cols = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "columns");
    for (std::size_t i = 0; i < res.col_states.size() && tree.ok; ++i) {
        const auto& cs = res.col_states[i];
        const uint32_t cobj = tree.add_node(cols, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(cobj, "min_col", cs.min_col);
        tree.add_int(cobj, "max_col", cs.max_col);
        if (cs.has_width) {
            const uint32_t idx = tree.add_node(cobj, OPENXML_VALUE_KIND_NUMBER, "width");
            if (tree.ok) tree.nodes[idx].number_value = cs.width;
        }
        tree.add_bool(cobj, "hidden", cs.hidden);
        tree.add_bool(cobj, "collapsed", cs.collapsed);
        tree.add_int(cobj, "outline_level", cs.outline_level);
    }
    if (include_print && res.has_print) {
        const uint32_t pr = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "print");
        if (!res.print_orientation.empty()) tree.add_text(pr, "orientation", res.print_orientation);
        tree.add_int(pr, "paper_size", res.paper_size);
        tree.add_int(pr, "fit_to_width", res.fit_to_width);
        tree.add_int(pr, "fit_to_height", res.fit_to_height);
        auto add_num = [&](Text key, double val) {
            const uint32_t idx = tree.add_node(pr, OPENXML_VALUE_KIND_NUMBER, key);
            if (tree.ok) tree.nodes[idx].number_value = val;
        };
        add_num("margin_left", res.margin_left);
        add_num("margin_right", res.margin_right);
        add_num("margin_top", res.margin_top);
        add_num("margin_bottom", res.margin_bottom);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

} // namespace ox::abi::cmd

#endif
