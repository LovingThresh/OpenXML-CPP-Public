/**
 * @file WordCommands.cpp
 * @brief WordprocessingML command and query ABI handlers.
 */
#include "CommandSupport.hpp"
#include "WordCommands.hpp"
#include "ox/WordMedia.hpp"
#include <algorithm>
#include <array>

#if OPENXML_ENABLE_WORD
namespace ox::abi::cmd {
#include "WordText.inc"
#include "WordMedia.inc"
#include "WordStructure.inc"
#include "WordTemplates.inc"
#include "WordReview.inc"

int word_table_insert_columns(openxml_doc_t& doc, const openxml_cmd_word_insert_columns_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    if (!doc.packaged()) {
        if (text(r.table_locator) != "table:0") return OPENXML_ERR_STALE_LOCATOR;
        if ((bits & 16) && r.adjust_table_grid == OPENXML_TRIBOOL_NO) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
        std::array<ox::Column, 63> columns{};
        for (unsigned i = 0; i < r.col_count; ++i) {
            columns[i].width = bits & 1 ? item<int64_t>(r.col_widths_emu, i) : bits & 4 ? r.default_width_emu : 914400;
            if (bits & 2) columns[i].text = text(item<openxml_str_t>(r.initial_cell_texts, i));
        }
        if (auto e = status(doc.insert(r.insert_at_col0, {columns.data(), r.col_count}))) return e;
        *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, r.col_count, 0};
        return OPENXML_OK;
    }
    ox::WordTableInsertColumnsOptions opt{};
    opt.table_locator = text(r.table_locator);
    opt.insert_at_col0 = r.insert_at_col0;
    opt.col_count = r.col_count;
    opt.has_default_width = (bits & (1u << 2)) != 0;
    if (opt.has_default_width) opt.default_width_emu = r.default_width_emu;
    opt.copy_adjacent_style = !(bits & (1u << 3)) || r.copy_adjacent_style != OPENXML_TRIBOOL_NO;
    opt.adjust_table_grid = !(bits & (1u << 4)) || r.adjust_table_grid != OPENXML_TRIBOOL_NO;
    opt.merge_conflict_policy = (bits & (1u << 5)) ? r.merge_conflict_policy : 0u;
    ox::Vec<int64_t> widths(doc.env.memory, Budget::staging);
    if (bits & (1u << 0)) {
        for (uint32_t i = 0; i < r.col_widths_emu.len; ++i) {
            if (!widths.push(item<int64_t>(r.col_widths_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.col_widths_emu = {widths.data(), widths.size()};
    }
    ox::Vec<Text> texts(doc.env.memory, Budget::staging);
    if (bits & (1u << 1)) {
        for (uint32_t i = 0; i < r.initial_cell_texts.len; ++i) {
            if (!texts.push(text(item<openxml_str_t>(r.initial_cell_texts, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.initial_cell_texts = {texts.data(), texts.size()};
    }
    auto res = doc.insert_word_table_columns(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_add_table(openxml_doc_t& doc, const openxml_cmd_word_add_table_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordTableAddOptions opt{};
    if (bits & (1u << 1)) opt.style = text(r.style);
    if (bits & (1u << 4)) opt.row_height_rule = text(r.row_height_rule);
    if (bits & (1u << 5)) opt.alignment = text(r.alignment);
    if (bits & (1u << 6)) opt.borders = text(r.borders);
    if (bits & (1u << 7)) opt.vertical_alignment = text(r.vertical_alignment);
    if (bits & (1u << 8)) opt.anchor = text(r.anchor);
    if (bits & (1u << 9)) opt.position = text(r.position);
    if (bits & (1u << 10)) { opt.has_rows = true; opt.rows = r.rows; }
    if (bits & (1u << 11)) { opt.has_columns = true; opt.columns = r.columns; }
    if (bits & (1u << 12)) { opt.has_table_width = true; opt.table_width_pt100 = r.table_width_pt100; }
    if (bits & (1u << 13)) { opt.has_row_height = true; opt.row_height_pt100 = r.row_height_pt100; }
    if (bits & (1u << 14)) {
        if (r.header_row != OPENXML_TRIBOOL_UNSET) {
            opt.has_header_row = true;
            opt.header_row = (r.header_row == OPENXML_TRIBOOL_YES);
        }
    }
    if (bits & (1u << 15)) {
        if (r.repeat_header != OPENXML_TRIBOOL_UNSET) {
            opt.has_repeat_header = true;
            opt.repeat_header = (r.repeat_header == OPENXML_TRIBOOL_YES);
        }
    }

    ox::Vec<int64_t> col_w(doc.env.memory, Budget::staging);
    if (bits & (1u << 2)) {
        for (uint32_t i = 0; i < r.col_widths_emu.len; ++i) {
            if (!col_w.push(item<int64_t>(r.col_widths_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.col_widths_emu = {col_w.data(), col_w.size()};
    }
    ox::Vec<int64_t> row_h(doc.env.memory, Budget::staging);
    if (bits & (1u << 3)) {
        for (uint32_t i = 0; i < r.row_heights_emu.len; ++i) {
            if (!row_h.push(item<int64_t>(r.row_heights_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.row_heights_emu = {row_h.data(), row_h.size()};
    }

    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::WordTableCellInit> cells(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> row_offsets(doc.env.memory, Budget::staging);
    if ((bits & (1u << 0)) && r.data) {
        const auto& tree = *r.data;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        opt.has_data = true;
        if (!row_offsets.push(0u)) return OPENXML_ERR_BUDGET_EXCEEDED;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& rn = item<openxml_value_node_t>(tree.nodes, i);
            if (rn.parent_idx != 0) continue;
            if (rn.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& cn = item<openxml_value_node_t>(tree.nodes, j);
                if (cn.parent_idx != i) continue;
                ox::WordTableCellInit init{};
                if (cn.kind == OPENXML_VALUE_KIND_OBJECT) {
                    for (uint32_t k = j + 1; k < tree.nodes.len; ++k) {
                        const auto& fn = item<openxml_value_node_t>(tree.nodes, k);
                        if (fn.parent_idx != j) continue;
                        const Text fk = vt_key(tree, fn);
                        Text sv{};
                        if (auto e = vt_scalar_to_text(tree, fn, arena, sv)) return e;
                        if (fk == "text") init.text = sv;
                        else if (fk == "shading" || fk == "fill") { init.has_shading = true; init.shading = sv; }
                        else if (fk == "vertical_alignment" || fk == "v_align") { init.has_v_align = true; init.v_align = sv; }
                    }
                } else {
                    if (auto e = vt_scalar_to_text(tree, cn, arena, init.text)) return e;
                }
                if (!cells.push(init)) return OPENXML_ERR_BUDGET_EXCEEDED;
            }
            if (!row_offsets.push(static_cast<uint32_t>(cells.size()))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.cells = {cells.data(), cells.size()};
        opt.row_offsets = {row_offsets.data(), row_offsets.size()};
    }
    auto res = doc.add_word_table(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_update_table_cells(openxml_doc_t& doc, const openxml_cmd_word_update_table_cells_t& r, void* out) noexcept {
    if (!r.cells) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto bits = r.present_bits[0];
    const auto& tree = *r.cells;
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> ends(doc.env.memory, Budget::staging);
    if (!build_subtree_ends(tree, ends)) return OPENXML_ERR_BUDGET_EXCEEDED;
    ox::Vec<ox::WordTableCellUpdate> updates(doc.env.memory, Budget::staging);
    for (uint32_t i = 1; i < ends[0]; i = ends[i]) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        ox::WordTableCellUpdate u{};
        bool has_row = false, has_col = false;
        for (uint32_t j = i + 1; j < ends[i]; j = ends[j]) {
            const auto& fn = item<openxml_value_node_t>(tree.nodes, j);
            const Text fk = vt_key(tree, fn);
            if (fk == "row") {
                if (has_row) return OPENXML_ERR_INVALID_ARGUMENT;
                if (fn.kind != OPENXML_VALUE_KIND_INTEGER || fn.integer_value < 0 || fn.integer_value > UINT32_MAX)
                    return OPENXML_ERR_INVALID_ARGUMENT;
                u.row = static_cast<uint32_t>(fn.integer_value);
                has_row = true;
            } else if (fk == "column" || fk == "col") {
                if (has_col) return OPENXML_ERR_INVALID_ARGUMENT;
                if (fn.kind != OPENXML_VALUE_KIND_INTEGER || fn.integer_value < 0 || fn.integer_value > UINT32_MAX)
                    return OPENXML_ERR_INVALID_ARGUMENT;
                u.col = static_cast<uint32_t>(fn.integer_value);
                has_col = true;
            } else if (fk == "row_height_pt") {
                if (u.has_row_height) return OPENXML_ERR_INVALID_ARGUMENT;
                double pt = 0.0;
                if (fn.kind == OPENXML_VALUE_KIND_INTEGER) pt = static_cast<double>(fn.integer_value);
                else if (fn.kind == OPENXML_VALUE_KIND_NUMBER) pt = fn.number_value;
                else return OPENXML_ERR_INVALID_ARGUMENT;
                if (!std::isfinite(pt) || pt <= 0.0) return OPENXML_ERR_INVALID_ARGUMENT;
                u.has_row_height = true;
                u.row_height_pt100 = static_cast<int32_t>(std::llround(pt * 100.0));
            } else {
                Text sv{};
                if (auto e = vt_scalar_to_text(tree, fn, arena, sv)) return e;
                if (fk == "text") {
                    if (u.has_text) return OPENXML_ERR_INVALID_ARGUMENT;
                    u.has_text = true;
                    u.text = sv;
                } else if (fk == "shading" || fk == "fill") {
                    if (u.has_shading) return OPENXML_ERR_INVALID_ARGUMENT;
                    u.has_shading = true;
                    u.shading = sv;
                } else if (fk == "vertical_alignment" || fk == "v_align") {
                    if (u.has_v_align) return OPENXML_ERR_INVALID_ARGUMENT;
                    u.has_v_align = true;
                    u.v_align = sv;
                } else if (fk == "row_height_rule") {
                    u.row_height_rule = sv;
                }
            }
        }
        if (!has_row || !has_col) return OPENXML_ERR_INVALID_ARGUMENT;
        if (!updates.push(u)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    ox::Vec<int64_t> row_h(doc.env.memory, Budget::staging);
    if (bits & (1u << 0)) {
        for (uint32_t i = 0; i < r.row_heights_emu.len; ++i) {
            if (!row_h.push(item<int64_t>(r.row_heights_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    const Text hr = (bits & (1u << 1)) ? text(r.row_height_rule) : Text{};
    auto res = doc.update_word_table_cells(doc.active_writer, text(r.table_id), {updates.data(), updates.size()},
                                           {row_h.data(), row_h.size()}, hr);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_insert_table_rows(openxml_doc_t& doc, const openxml_cmd_word_insert_table_rows_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordTableInsertRowsOptions opt{};
    opt.table_id = text(r.table_id);
    if (bits & (1u << 1)) opt.row_height_rule = text(r.row_height_rule);
    if (bits & (1u << 2)) { opt.has_index = true; opt.index_row0 = r.index_row0; }
    if (bits & (1u << 3)) opt.count = r.count;
    if (bits & (1u << 4)) { opt.has_row_height = true; opt.row_height_pt100 = r.row_height_pt100; }
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<Text> vals(doc.env.memory, Budget::staging);
    ox::Vec<uint32_t> offsets(doc.env.memory, Budget::staging);
    if ((bits & (1u << 0)) && r.values) {
        const auto& tree = *r.values;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        bool any_subarray = false;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx == 0 && n.kind == OPENXML_VALUE_KIND_ARRAY) { any_subarray = true; break; }
        }
        if (any_subarray) {
            opt.has_values_2d = true;
            if (!offsets.push(0u)) return OPENXML_ERR_BUDGET_EXCEEDED;
            for (uint32_t i = 1; i < tree.nodes.len; ++i) {
                const auto& rn = item<openxml_value_node_t>(tree.nodes, i);
                if (rn.parent_idx != 0) continue;
                if (rn.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
                for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                    const auto& cn = item<openxml_value_node_t>(tree.nodes, j);
                    if (cn.parent_idx != i) continue;
                    Text sv{};
                    if (auto e = vt_scalar_to_text(tree, cn, arena, sv)) return e;
                    if (!vals.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
                }
                if (!offsets.push(static_cast<uint32_t>(vals.size()))) return OPENXML_ERR_BUDGET_EXCEEDED;
            }
            opt.row_offsets = {offsets.data(), offsets.size()};
        } else {
            for (uint32_t i = 1; i < tree.nodes.len; ++i) {
                const auto& n = item<openxml_value_node_t>(tree.nodes, i);
                if (n.parent_idx != 0) continue;
                Text sv{};
                if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
                if (!vals.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
            }
        }
        opt.values = {vals.data(), vals.size()};
    }
    auto res = doc.insert_word_table_rows(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_delete_table_rows(openxml_doc_t& doc, const openxml_cmd_word_delete_table_rows_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::Vec<uint32_t> idxs(doc.env.memory, Budget::staging);
    if (bits & (1u << 1)) {
        if (!idxs.push(r.index_row0)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    if ((bits & (1u << 0)) && r.rows) {
        const auto& tree = *r.rows;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            if (n.kind != OPENXML_VALUE_KIND_INTEGER || n.integer_value < 0 || n.integer_value > UINT32_MAX) {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
            if (!idxs.push(static_cast<uint32_t>(n.integer_value))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    auto res = doc.delete_word_table_rows(doc.active_writer, text(r.table_id), {idxs.data(), idxs.size()});
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_delete_table_columns(openxml_doc_t& doc, const openxml_cmd_word_delete_table_columns_t& r, void* out) noexcept {
    auto res = doc.delete_word_table_columns(doc.active_writer, text(r.table_id), r.index_col0);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_merge_table_cells(openxml_doc_t& doc, const openxml_cmd_word_merge_table_cells_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordTableMergeOptions opt{};
    opt.table_id = text(r.table_id);
    opt.start_row0 = r.start_row0;
    opt.start_col0 = r.start_col0;
    opt.end_row0 = r.end_row0;
    opt.end_col0 = r.end_col0;
    // Tribool fix: only explicit YES (2) enables discard_content / allow_overwrite_existing_merge;
    // unset bit, UNSET (0), and NO (1) all default to false.
    opt.discard_content = (bits & (1u << 4)) && (r.discard_content == OPENXML_TRIBOOL_YES);
    opt.allow_overwrite_existing_merge = (bits & (1u << 5)) && (r.allow_overwrite_existing_merge == OPENXML_TRIBOOL_YES);
    auto res = doc.merge_word_table_cells(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_tables_split_table_cell(openxml_doc_t& doc, const openxml_cmd_word_split_table_cell_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordTableSplitOptions opt{};
    opt.table_id = text(r.table_id);
    opt.row0 = r.index_row0;
    opt.col0 = r.index_col0;
    if (bits & (UINT64_C(1) << 2)) { opt.has_target_rows = true; opt.target_rows = r.target_rows; }
    if (bits & (UINT64_C(1) << 3)) { opt.has_target_cols = true; opt.target_cols = r.target_cols; }
    opt.distribute_content = (bits & (UINT64_C(1) << 4)) && (r.distribute_content == OPENXML_TRIBOOL_YES);
    auto res = doc.split_word_table_cell(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

static bool parse_tab_stops_tree(const openxml_value_tree_t* tree, uint32_t array_idx, ox::Vec<ox::WordTabStopSpec>& out) noexcept {
    if (!tree || array_idx >= tree->nodes.len) return true;
    const Text pool = text(tree->utf8_pool);
    for (uint32_t i = array_idx + 1; i < tree->nodes.len; ++i) {
        const auto& en = item<openxml_value_node_t>(tree->nodes, i);
        if (en.parent_idx != array_idx || en.kind != OPENXML_VALUE_KIND_OBJECT) continue;
        ox::WordTabStopSpec ts{};
        bool has_pos = false;
        for (uint32_t j = i + 1; j < tree->nodes.len; ++j) {
            const auto& fn = item<openxml_value_node_t>(tree->nodes, j);
            if (fn.parent_idx != i) continue;
            const Text k = pool.substr(fn.key_offset, fn.key_len);
            if (k == "position_pt" || k == "pos_pt") {
                if (fn.kind == OPENXML_VALUE_KIND_INTEGER) { ts.position_pt100 = static_cast<int32_t>(fn.integer_value * 100); has_pos = true; }
                else if (fn.kind == OPENXML_VALUE_KIND_NUMBER) { ts.position_pt100 = static_cast<int32_t>(fn.number_value * 100.0); has_pos = true; }
            } else if (k == "position_pt100" && fn.kind == OPENXML_VALUE_KIND_INTEGER) {
                ts.position_pt100 = static_cast<int32_t>(fn.integer_value); has_pos = true;
            } else if (k == "alignment" && fn.kind == OPENXML_VALUE_KIND_TEXT) {
                ts.alignment = pool.substr(fn.text_offset, fn.text_len);
            } else if (k == "leader" && fn.kind == OPENXML_VALUE_KIND_TEXT) {
                ts.leader = pool.substr(fn.text_offset, fn.text_len);
            }
        }
        if (has_pos) {
            if (!out.push(ts)) return false;
        }
    }
    return true;
}

int word_styles_define_style(openxml_doc_t& doc, const openxml_cmd_word_define_style_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordDefineStyleOptions opt{};
    opt.style_id = text(r.style_id);
    if (bits & (UINT64_C(1) << 0)) opt.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 1)) opt.name = text(r.name);
    if (bits & (UINT64_C(1) << 2)) opt.based_on = text(r.based_on);
    if (bits & (UINT64_C(1) << 3)) opt.next_style = text(r.next_style);
    if (bits & (UINT64_C(1) << 4)) opt.font = text(r.font);
    if (bits & (UINT64_C(1) << 5)) opt.east_asia_font = text(r.east_asia_font);
    if (bits & (UINT64_C(1) << 6)) opt.complex_script_font = text(r.complex_script_font);
    if (bits & (UINT64_C(1) << 7)) opt.alignment = text(r.alignment);
    if (bits & (UINT64_C(1) << 8)) { opt.has_line_spacing = true; opt.line_spacing = r.line_spacing; }
    if (bits & (UINT64_C(1) << 9)) opt.line_spacing_rule = text(r.line_spacing_rule);
    if (bits & (UINT64_C(1) << 12)) opt.borders = text(r.borders);
    if (bits & (UINT64_C(1) << 13)) opt.fill = text(r.fill);
    if (bits & (UINT64_C(1) << 14)) opt.vertical_alignment = text(r.vertical_alignment);
    if (bits & (UINT64_C(1) << 15)) { opt.has_size = true; opt.size_pt100 = r.size_pt100; }
    if (bits & (UINT64_C(1) << 16)) { opt.has_color = true; opt.color_rgba8 = r.color_rgba8; }
    if (bits & (UINT64_C(1) << 17)) { opt.has_char_spacing = true; opt.character_spacing_pt100 = r.character_spacing_pt100; }
    if (bits & (UINT64_C(1) << 18)) { opt.has_space_before = true; opt.space_before_pt100 = r.space_before_pt100; }
    if (bits & (UINT64_C(1) << 19)) { opt.has_space_after = true; opt.space_after_pt100 = r.space_after_pt100; }
    if (bits & (UINT64_C(1) << 20)) { opt.has_indent_left = true; opt.indent_left_pt100 = r.indent_left_pt100; }
    if (bits & (UINT64_C(1) << 21)) { opt.has_indent_right = true; opt.indent_right_pt100 = r.indent_right_pt100; }
    if (bits & (UINT64_C(1) << 22)) { opt.has_first_line = true; opt.first_line_pt100 = r.first_line_pt100; }
    if (bits & (UINT64_C(1) << 23)) { opt.has_hanging = true; opt.hanging_pt100 = r.hanging_pt100; }
    if (bits & (UINT64_C(1) << 24)) { opt.has_num_id = true; opt.num_id = r.num_id; }
    if (bits & (UINT64_C(1) << 25)) { opt.has_ilvl = true; opt.ilvl = r.ilvl; }
    if (bits & (UINT64_C(1) << 26)) opt.bold = r.bold;
    if (bits & (UINT64_C(1) << 27)) opt.italic = r.italic;
    if (bits & (UINT64_C(1) << 28)) opt.keep_next = r.keep_next;
    if (bits & (UINT64_C(1) << 29)) opt.keep_lines = r.keep_lines;
    if (bits & (UINT64_C(1) << 30)) opt.widow_control = r.widow_control;
    if (bits & (UINT64_C(1) << 31)) opt.page_break_before = r.page_break_before;
    if (bits & (UINT64_C(1) << 32)) opt.suppress_numbering = r.suppress_numbering;

    ox::Vec<ox::WordTabStopSpec> tabs(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 10)) && r.tab_stops) {
        if (!parse_tab_stops_tree(r.tab_stops, 0, tabs)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    if ((bits & (UINT64_C(1) << 11)) && r.paragraph_format) {
        const auto& pf = *r.paragraph_format;
        const Text pool = text(pf.utf8_pool);
        auto read_pt100 = [](const openxml_value_node_t& n, int32_t& dest, bool& flag) {
            if (n.kind == OPENXML_VALUE_KIND_INTEGER) { dest = static_cast<int32_t>(n.integer_value * 100); flag = true; }
            else if (n.kind == OPENXML_VALUE_KIND_NUMBER) { dest = static_cast<int32_t>(n.number_value * 100.0); flag = true; }
        };
        for (uint32_t i = 1; i < pf.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(pf.nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = pool.substr(n.key_offset, n.key_len);
            if (k == "alignment" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.alignment = pool.substr(n.text_offset, n.text_len);
            else if (k == "line_spacing") {
                if (n.kind == OPENXML_VALUE_KIND_NUMBER) { opt.has_line_spacing = true; opt.line_spacing = n.number_value; }
                else if (n.kind == OPENXML_VALUE_KIND_INTEGER) { opt.has_line_spacing = true; opt.line_spacing = static_cast<double>(n.integer_value); }
            } else if (k == "line_spacing_rule" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.line_spacing_rule = pool.substr(n.text_offset, n.text_len);
            else if (k == "space_before_pt") read_pt100(n, opt.space_before_pt100, opt.has_space_before);
            else if (k == "space_after_pt") read_pt100(n, opt.space_after_pt100, opt.has_space_after);
            else if (k == "indent_left_pt") read_pt100(n, opt.indent_left_pt100, opt.has_indent_left);
            else if (k == "indent_right_pt") read_pt100(n, opt.indent_right_pt100, opt.has_indent_right);
            else if (k == "first_line_pt") read_pt100(n, opt.first_line_pt100, opt.has_first_line);
            else if (k == "hanging_pt") read_pt100(n, opt.hanging_pt100, opt.has_hanging);
            else if (k == "num_id" && n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0) { opt.has_num_id = true; opt.num_id = static_cast<uint32_t>(n.integer_value); }
            else if (k == "ilvl" && n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0) { opt.has_ilvl = true; opt.ilvl = static_cast<uint32_t>(n.integer_value); }
            else if (k == "keep_next" && n.kind == OPENXML_VALUE_KIND_BOOL) opt.keep_next = n.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
            else if (k == "keep_lines" && n.kind == OPENXML_VALUE_KIND_BOOL) opt.keep_lines = n.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
            else if (k == "widow_control" && n.kind == OPENXML_VALUE_KIND_BOOL) opt.widow_control = n.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
            else if (k == "page_break_before" && n.kind == OPENXML_VALUE_KIND_BOOL) opt.page_break_before = n.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
            else if (k == "suppress_numbering" && n.kind == OPENXML_VALUE_KIND_BOOL) opt.suppress_numbering = n.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
            else if (k == "tab_stops" && n.kind == OPENXML_VALUE_KIND_ARRAY) {
                if (!parse_tab_stops_tree(r.paragraph_format, i, tabs)) return OPENXML_ERR_BUDGET_EXCEEDED;
            }
        }
    }
    if (tabs.size() > 0) opt.tab_stops = {tabs.data(), tabs.size()};

    auto res = doc.define_word_style(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_set_paragraph_numbering(openxml_doc_t& doc, const openxml_cmd_word_set_paragraph_numbering_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordSetParagraphNumberingOptions opt{};
    if (bits & (UINT64_C(1) << 0)) opt.block_id = text(r.block_id);
    ox::Vec<Text> bids(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 1)) {
        for (uint32_t i = 0; i < r.block_ids.len; ++i) {
            if (!bids.push(text(item<openxml_str_t>(r.block_ids, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.block_ids = {bids.data(), bids.size()};
    }
    if (bits & (UINT64_C(1) << 2)) opt.expected_content_hash = text(r.expected_content_hash);
    if (bits & (UINT64_C(1) << 3)) { opt.has_num_id = true; opt.num_id = r.num_id; }
    if (bits & (UINT64_C(1) << 4)) { opt.has_ilvl = true; opt.ilvl = r.ilvl; }
    if (bits & (UINT64_C(1) << 5)) { opt.has_restart_at = true; opt.restart_at = r.restart_at; }
    if (bits & (UINT64_C(1) << 6)) opt.suppress_numbering = r.suppress_numbering;
    auto res = doc.set_word_paragraph_numbering(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_move_field(openxml_doc_t& doc, const openxml_cmd_word_move_field_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordMoveFieldOptions opt{};
    opt.field_id = text(r.field_id);
    if (bits & (UINT64_C(1) << 0)) opt.block_id = text(r.block_id);
    if (bits & (UINT64_C(1) << 1)) opt.position = text(r.position);
    if (bits & (UINT64_C(1) << 2)) opt.anchor_text = text(r.anchor_text);
    if (bits & (UINT64_C(1) << 3)) { opt.has_occurrence = true; opt.occurrence = r.occurrence; }
    if (((bits & 1) && opt.block_id.empty()) || ((bits & 2) && opt.position.empty()) ||
        ((bits & 4) && opt.anchor_text.empty())) return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.move_word_field(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_update_field(openxml_doc_t& doc, const openxml_cmd_word_update_field_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordUpdateFieldOptions opt{};
    opt.field_id = text(r.field_id);
    if (bits & (UINT64_C(1) << 0)) opt.target_bookmark = text(r.target_bookmark);
    ox::Vec<Text> sws(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 1)) {
        for (uint32_t i = 0; i < r.switches.len; ++i) {
            if (!sws.push(text(item<openxml_str_t>(r.switches, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.switches = {sws.data(), sws.size()};
    }
    if (bits & (UINT64_C(1) << 2)) { opt.has_instruction = true; opt.instruction = text(r.instruction); }
    if (bits & (UINT64_C(1) << 3)) { opt.has_cached_text = true; opt.cached_text = text(r.cached_text); }
    if (bits & (UINT64_C(1) << 4)) { opt.has_extract_trailing = true; opt.extract_trailing_text = text(r.extract_trailing_text); }
    if (bits & (UINT64_C(1) << 5)) opt.evaluate = (r.evaluate == OPENXML_TRIBOOL_YES);
    if (!bits) return OPENXML_ERR_INVALID_ARGUMENT;
    if (opt.evaluate) {
        if (bits & 0x1Fu) return OPENXML_ERR_INVALID_ARGUMENT;
    } else {
        const uint64_t manual_bits = bits & 0x1Fu;
        if (!manual_bits || ((bits & 1) && (opt.target_bookmark.empty() || opt.has_instruction)) ||
            ((bits & 2) && !r.switches.len) || (opt.has_instruction && opt.instruction.empty()) ||
            (opt.has_extract_trailing && opt.extract_trailing_text.empty())) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    auto res = doc.update_word_field(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_add_toc(openxml_doc_t& doc, const openxml_cmd_word_add_toc_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordAddTocOptions opt{};
    if (bits & (UINT64_C(1) << 0)) { opt.has_title_text = true; opt.title_text = text(r.title_text); }
    if (bits & (UINT64_C(1) << 1)) opt.title_style = text(r.title_style);
    if (bits & (UINT64_C(1) << 2)) opt.position = text(r.position);
    if (bits & (UINT64_C(1) << 3)) opt.anchor = text(r.anchor);
    if (bits & (UINT64_C(1) << 4)) opt.before = text(r.before);
    if (bits & (UINT64_C(1) << 5)) opt.after = text(r.after);
    if (bits & (UINT64_C(1) << 6)) opt.min_level = r.min_level;
    if (bits & (UINT64_C(1) << 7)) opt.max_level = r.max_level;
    if (bits & (UINT64_C(1) << 8)) opt.hyperlinks = (r.hyperlinks != OPENXML_TRIBOOL_NO);
    if (bits & (UINT64_C(1) << 9)) opt.show_page_numbers = (r.show_page_numbers != OPENXML_TRIBOOL_NO);
    if (bits & (UINT64_C(1) << 10)) opt.update_fields_on_open = (r.update_fields_on_open != OPENXML_TRIBOOL_NO);
    if (((bits & 4) && opt.position.empty()) || ((bits & 8) && opt.anchor.empty()) ||
        ((bits & 16) && opt.before.empty()) || ((bits & 32) && opt.after.empty()) ||
        ((bits & 48) && ((bits & 12) || (bits & 48) == 48)) ||
        ((bits & 64) && !r.min_level) || ((bits & 128) && !r.max_level)) return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.add_word_toc(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_add_footnote(openxml_doc_t& doc, const openxml_cmd_word_add_footnote_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordAddFootnoteOptions opt{};
    if (bits & (UINT64_C(1) << 0)) opt.kind = text(r.kind);
    opt.body_text = text(r.body_text);
    opt.text = text(r.text);
    auto res = doc.add_word_footnote(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_add_caption(openxml_doc_t& doc, const openxml_cmd_word_add_caption_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordAddCaptionOptions opt{};
    if (bits & (UINT64_C(1) << 0)) opt.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 1)) opt.description = text(r.description);
    if (bits & (UINT64_C(1) << 2)) opt.cross_ref_target = text(r.cross_ref_target);
    if (bits & (UINT64_C(1) << 3)) opt.cross_ref_prefix = text(r.cross_ref_prefix);
    if (bits & (UINT64_C(1) << 4)) { opt.has_chapter_number = true; opt.chapter_number = r.chapter_number; }
    if (bits & (UINT64_C(1) << 5)) opt.chapter_numbered = (r.chapter_numbered == OPENXML_TRIBOOL_YES);
    auto res = doc.add_word_caption(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int word_styles_manage_notes(openxml_doc_t& doc, const openxml_cmd_word_manage_notes_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::WordManageNotesOptions opt{};
    if (bits & (UINT64_C(1) << 0)) opt.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 1)) { opt.has_text = true; opt.text = text(r.text); }
    if (bits & (UINT64_C(1) << 2)) opt.body_text = text(r.body_text);
    if (bits & (UINT64_C(1) << 3)) opt.block_id = text(r.block_id);
    if (bits & (UINT64_C(1) << 4)) { opt.has_note_id = true; opt.note_id = r.note_id; }
    opt.action = r.action;
    auto res = doc.manage_word_notes(doc.active_writer, opt);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

#include "WordMath.inc"

int inspect(const openxml_view_t* view, const openxml_cmd_word_inspect_style_t* req,
                                        openxml_result_t** out_result, QueryDiagnostic& diag) {
    if (!out_result) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const bool include_chain = !(req->present_bits[0] & (UINT64_C(1) << 0)) || req->include_chain != OPENXML_TRIBOOL_NO;
    const bool resolve_theme = !(req->present_bits[0] & (UINT64_C(1) << 1)) || req->resolve_theme_rgba != OPENXML_TRIBOOL_NO;
    ox::WordStyleInspectResult resolved(env);
    if (auto e = status(doc.inspect_word_style(text(req->target_locator), include_chain, resolve_theme, resolved))) return e;
    diag.phase = OPENXML_ERROR_PHASE_PUBLICATION;
    return acquire_initialized(env, Budget::blob_leases, out_result, [&](openxml_result_t& result) -> int {
        using Style = openxml_resolved_run_style_t;
        const std::size_t needed = sizeof(Style) + resolved.style_id.size() + resolved.font_family.size() +
                                   resolved.source_style_id.size();
        std::byte* storage = nullptr;
        if (needed <= sizeof(result.inline_buf)) {
            storage = result.inline_buf;
        } else {
            auto r = result.arena.reserve(needed);
            if (!r) return status(r.error());
            auto block = result.arena.take(needed, alignof(Style));
            if (!block) return status(block.error());
            storage = static_cast<std::byte*>(*block);
        }
        auto& v = *(result.style = std::construct_at(reinterpret_cast<Style*>(storage)));
        std::size_t cursor = sizeof(Style);
        auto copy = [&](Text t) {
            openxml_str_t s{};
            if (t.size()) {
                s.ptr = static_cast<const char*>(std::memcpy(storage + cursor, t.data(), t.size()));
                s.byte_len = static_cast<uint32_t>(t.size());
                cursor += t.size();
            }
            return s;
        };
        v.hdr.struct_size = sizeof(v);
        v.hdr.abi_minor = OPENXML_ABI_MINOR;
        uint64_t bits = 0;
        if (!resolved.style_id.empty()) { v.style_id = copy(resolved.style_id); bits |= (UINT64_C(1) << 0); }
        if (!resolved.font_family.empty()) { v.font_family = copy(resolved.font_family); bits |= (UINT64_C(1) << 1); }
        if (include_chain && !resolved.source_style_id.empty()) { v.source_style_id = copy(resolved.source_style_id); bits |= (UINT64_C(1) << 2); }
        v.revision = doc.revision;
        v.font_size_pt100 = resolved.font_size_pt100;
        bits |= (UINT64_C(1) << 3);
        v.foreground_rgba8 = resolved.has_foreground ? resolved.foreground_rgba8 : 0u;
        if (resolved.has_foreground) bits |= (UINT64_C(1) << 4);
        v.source_layer = resolved.source_layer;
        v.bold = resolved.bold;
        bits |= (UINT64_C(1) << 5);
        v.italic = resolved.italic;
        bits |= (UINT64_C(1) << 6);
        v.cycle_detected = resolved.cycle_detected ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        bits |= (UINT64_C(1) << 7);
        v.chain_truncated = resolved.chain_truncated ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        bits |= (UINT64_C(1) << 8);
        v.present_bits[0] = bits;
        return OPENXML_OK;
    }, env);
}

#include "WordViews.inc"
int word_media_extract_images(const openxml_view_t* view, const openxml_cmd_word_extract_images_t* req,
                                            openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const Text image_id = (bits & (UINT64_C(1) << 0)) ? text(req->image_id) : Text{};
    if ((bits & 1) && image_id.empty()) return OPENXML_ERR_INVALID_ARGUMENT;
    const uint8_t action = (bits & (UINT64_C(1) << 1)) ? req->action : 0u;
    ox::WordImageList res(env);
    if (auto e = status(ox::list_word_images(doc, image_id, action == OPENXML_WORD_ACTION_EXTRACT_IMAGES_EXTRACT, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.items.size()));
    const uint32_t ia = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "images");
    for (std::size_t i = 0; i < res.items.size() && tree.ok; ++i) {
        const auto& img = res.items[i];
        const uint32_t io = tree.add_node(ia, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(io, "id", img.id);
        tree.add_text(io, "uri", img.uri);
        tree.add_text(io, "content_type", img.mime);
        tree.add_text(io, "mime_type", img.mime);
        tree.add_int(io, "size_bytes", static_cast<int64_t>(img.size));
        tree.add_text(io, "sha256", img.hash);
        tree.add_int(io, "pixel_width", img.width);
        tree.add_int(io, "pixel_height", img.height);
        if (!img.base64.empty()) tree.add_text(io, "base64", img.base64);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int word_text_inspect_text(const openxml_view_t* view, const openxml_cmd_word_inspect_text_t* req,
                                  openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    word_input::Bits b{req->present_bits[0]};
    ox::WordTextQuery q{};
    if (!b.read(0, req->block_id, q.block) || !b.read(1, req->story, q.story)) return OPENXML_ERR_INVALID_ARGUMENT;
    q.runs = b.has(4) && req->action == OPENXML_WORD_ACTION_INSPECT_TEXT_RUNS;
    q.tokens = b.yes(5, req->include_inline_tokens);
    if (b.has(2)) q.offset = req->offset;
    if (b.has(3)) q.limit = req->limit;
    if (!q.limit || (q.runs && (b.has(2) || b.has(3)))) return OPENXML_ERR_INVALID_ARGUMENT;
    ox::WordTextResult data(env);
    if (auto e = status(doc.inspect_word_text(q, data))) return e;
    if (q.runs && data.lines.size() != 1) return OPENXML_ERR_STALE_LOCATOR;
    ValueTreeBuilder tree(env, &diag.phase);
    auto root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    auto line = [&](uint32_t parent, const ox::WordTextLine& l) {
        tree.add_text(parent, "block_id", l.block);
        if (!l.stable_uid.empty()) tree.add_text(parent, "stable_uid", l.stable_uid);
        tree.add_text(parent, "text", l.text);
        tree.add_text(parent, "content_hash", l.hash);
        tree.add_text(parent, "story", l.story);
        tree.add_text(parent, "part_uri", l.part);
        if (!l.style.empty()) tree.add_text(parent, "style_id", l.style);
    };
    if (q.runs) {
        line(root, data.lines[0]);
        auto runs = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "runs");
        for (std::size_t i = 0; i < data.runs.size() && tree.ok; ++i) {
            const auto& r = data.runs[i];
            auto obj = tree.add_node(runs, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(obj, "text", r.text);
            tree.add_bool(obj, "bold", r.bold);
            tree.add_bool(obj, "italic", r.italic);
            tree.add_bool(obj, "strike", r.strike);
            tree.add_bool(obj, "hidden", r.hidden);
            if (r.half_points) tree.add_double(obj, "size_pt", r.half_points / 2.0);
            if (!r.style.empty()) tree.add_text(obj, "style", r.style);
            if (!r.color.empty()) tree.add_text(obj, "color", r.color);
            if (!r.font.empty()) tree.add_text(obj, "font", r.font);
            if (!r.east_asia.empty()) tree.add_text(obj, "east_asia_font", r.east_asia);
            if (!r.underline.empty()) tree.add_text(obj, "underline", r.underline);
            if (!r.highlight.empty()) tree.add_text(obj, "highlight", r.highlight);
            if (!r.relationship.empty()) tree.add_text(obj, "relationship_id", r.relationship);
            if (!r.url.empty()) tree.add_text(obj, "url", r.url);
            if (!r.anchor.empty()) tree.add_text(obj, "anchor", r.anchor);
        }
        if (q.tokens) {
            auto tokens = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "inline_tokens");
            for (std::size_t i = 0; i < data.runs.size() && tree.ok; ++i) {
                const auto& r = data.runs[i];
                for (uint32_t j = 0; j < r.count; ++j) {
                    const auto& t = data.tokens[r.first + j];
                    auto obj = tree.add_node(tokens, OPENXML_VALUE_KIND_OBJECT, {});
                    tree.add_int(obj, "run_index", i);
                    tree.add_text(obj, "kind", t.kind);
                    tree.add_text(obj, "text", t.text);
                }
            }
        }
    } else {
        tree.add_int(root, "total_count", data.total);
        tree.add_int(root, "count", data.lines.size());
        auto items = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "items");
        for (std::size_t i = 0; i < data.lines.size() && tree.ok; ++i) {
            auto obj = tree.add_node(items, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(obj, "index", q.offset + i);
            line(obj, data.lines[i]);
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}


int word_tables_inspect_table(const openxml_view_t* view, const openxml_cmd_word_inspect_table_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const bool has_tid = (req->present_bits[0] & (1u << 0)) != 0;
    const Text tid = has_tid ? text(req->table_id) : Text{};
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::WordTableInspectResult res(env);
    if (auto e = status(doc.inspect_word_table(has_tid, tid, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    if (!res.is_detail) {
        tree.add_int(root, "table_count", static_cast<int64_t>(res.summaries.size()));
        const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "tables");
        for (std::size_t i = 0; i < res.summaries.size() && tree.ok; ++i) {
            const auto& s = res.summaries[i];
            const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(obj, "table_index", s.table_index);
            tree.add_text(obj, "block_id", s.block_id);
            if (!s.stable_uid.empty()) tree.add_text(obj, "stable_uid", s.stable_uid);
            tree.add_int(obj, "row_count", s.row_count);
            tree.add_int(obj, "col_count", s.col_count);
            if (!s.tbl_style.empty()) tree.add_text(obj, "tbl_style", s.tbl_style);
        }
    } else {
        tree.add_int(root, "table_index", res.table_index);
        tree.add_text(root, "block_id", res.block_id);
        if (!res.stable_uid.empty()) tree.add_text(root, "stable_uid", res.stable_uid);
        tree.add_int(root, "row_count", res.row_count);
        tree.add_int(root, "col_count", res.col_count);
        if (!res.tbl_style.empty()) tree.add_text(root, "tbl_style", res.tbl_style);
        if (!res.alignment.empty()) tree.add_text(root, "alignment", res.alignment);
        if (res.table_width_dxa > 0) tree.add_int(root, "table_width_dxa", res.table_width_dxa);
        const uint32_t gcols = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "grid_cols_dxa");
        for (std::size_t i = 0; i < res.grid_cols_dxa.size() && tree.ok; ++i) {
            tree.add_int(gcols, {}, res.grid_cols_dxa[i]);
        }
        const uint32_t rows = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "rows");
        for (std::size_t r = 0; r < res.rows.size() && tree.ok; ++r) {
            const auto& row = res.rows[r];
            const uint32_t robj = tree.add_node(rows, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(robj, "row", row.row);
            if (row.height_dxa > 0) tree.add_int(robj, "height_dxa", row.height_dxa);
            if (!row.height_rule.empty()) tree.add_text(robj, "height_rule", row.height_rule);
            tree.add_bool(robj, "is_header", row.is_header);
            const uint32_t carr = tree.add_node(robj, OPENXML_VALUE_KIND_ARRAY, "cells");
            for (uint32_t ci = 0; ci < row.cell_count && tree.ok; ++ci) {
                const auto& c = res.cells[row.first_cell + ci];
                const uint32_t cobj = tree.add_node(carr, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_int(cobj, "row", c.row);
                tree.add_int(cobj, "col", c.col);
                tree.add_int(cobj, "grid_span", c.grid_span);
                tree.add_text(cobj, "v_merge", c.v_merge == 1 ? Text("restart") : (c.v_merge == 2 ? Text("continue") : Text("none")));
                tree.add_text(cobj, "text", c.text);
                if (c.width_dxa > 0) tree.add_int(cobj, "width_dxa", c.width_dxa);
                if (!c.v_align.empty()) tree.add_text(cobj, "v_align", c.v_align);
                if (!c.shading.empty()) tree.add_text(cobj, "shading", c.shading);
            }
        }
    }
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int word_styles_inspect_numbering(const openxml_view_t* view, const openxml_cmd_word_inspect_numbering_t* req,
                                         openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const Text block_id = (bits & (UINT64_C(1) << 0)) ? text(req->block_id) : Text{};
    const bool has_offset = (bits & (UINT64_C(1) << 1)) != 0;
    const bool has_limit = (bits & (UINT64_C(1) << 2)) != 0;
    const bool inc_defs = !(bits & (UINT64_C(1) << 3)) || req->include_definitions != OPENXML_TRIBOOL_NO;
    const bool inc_paras = !(bits & (UINT64_C(1) << 4)) || req->include_paragraphs != OPENXML_TRIBOOL_NO;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::WordInspectNumberingResult res(env);
    if (auto e = status(doc.inspect_word_numbering(block_id, has_offset, req->offset, has_limit, req->limit, inc_defs, inc_paras, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "total_numbered", res.total_numbered);
    if (inc_defs) {
        const uint32_t darr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "definitions");
        for (std::size_t i = 0; i < res.definitions.size() && tree.ok; ++i) {
            const auto& d = res.definitions[i];
            const uint32_t dobj = tree.add_node(darr, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(dobj, "num_id", d.num_id);
            tree.add_int(dobj, "abstract_num_id", d.abstract_num_id);
            const uint32_t larr = tree.add_node(dobj, OPENXML_VALUE_KIND_ARRAY, "levels");
            for (uint32_t li = 0; li < d.level_count && tree.ok; ++li) {
                const auto& lv = res.levels[d.first_level + li];
                const uint32_t lobj = tree.add_node(larr, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_int(lobj, "ilvl", lv.ilvl);
                tree.add_int(lobj, "start", lv.start);
                if (!lv.format.empty()) tree.add_text(lobj, "format", lv.format);
                if (!lv.text.empty()) tree.add_text(lobj, "text", lv.text);
            }
        }
    }
    if (inc_paras) {
        const uint32_t parr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "paragraphs");
        for (std::size_t i = 0; i < res.paragraphs.size() && tree.ok; ++i) {
            const auto& p = res.paragraphs[i];
            const uint32_t pobj = tree.add_node(parr, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(pobj, "block_id", p.block_id);
            tree.add_bool(pobj, "numbered", p.numbered);
            tree.add_bool(pobj, "suppressed", p.suppressed);
            tree.add_int(pobj, "num_id", p.num_id);
            tree.add_int(pobj, "ilvl", p.ilvl);
            if (!p.style_id.empty()) tree.add_text(pobj, "style_id", p.style_id);
            if (!p.text.empty()) tree.add_text(pobj, "text", p.text);
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int word_styles_list_fields(const openxml_view_t* view, const openxml_cmd_word_list_fields_t* req,
                                   openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const Text block_id = (bits & (UINT64_C(1) << 0)) ? text(req->block_id) : Text{};
    const Text field_type = (bits & (UINT64_C(1) << 1)) ? text(req->field_type) : Text{};
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    if (((bits & 1) && block_id.empty()) || ((bits & 2) && field_type.empty())) return OPENXML_ERR_INVALID_ARGUMENT;
    ox::WordListFieldsResult res(env);
    if (auto e = status(doc.list_word_fields(block_id, field_type, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.fields.size()));
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "fields");
    for (std::size_t i = 0; i < res.fields.size() && tree.ok; ++i) {
        const auto& f = res.fields[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "field_id", f.field_id);
        tree.add_text(obj, "block_id", f.block_id);
        tree.add_text(obj, "field_type", f.field_type);
        tree.add_text(obj, "instruction", f.instruction);
        tree.add_text(obj, "cached_text", f.cached_text);
        tree.add_bool(obj, "is_complex", f.is_complex);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int word_styles_validate_references(const openxml_view_t* view, const openxml_cmd_word_validate_references_t* req,
                                           openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const bool check_stale = !(bits & (UINT64_C(1) << 0)) || req->check_stale_labels != OPENXML_TRIBOOL_NO;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::WordValidateReferencesResult res(env);
    if (auto e = status(doc.validate_word_references(check_stale, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_bool(root, "valid", res.valid);
    tree.add_int(root, "broken_count", res.broken_count);
    tree.add_int(root, "stale_count", res.stale_count);
    tree.add_int(root, "total_fields", res.total_fields);
    tree.add_int(root, "empty_count", res.empty_count);
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "issues");
    for (std::size_t i = 0; i < res.issues.size() && tree.ok; ++i) {
        const auto& iss = res.issues[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        if (!iss.field_id.empty()) tree.add_text(obj, "field_id", iss.field_id);
        tree.add_text(obj, "kind", iss.kind);
        tree.add_text(obj, "target", iss.target);
        tree.add_text(obj, "message", iss.message);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int word_styles_inspect_notes(const openxml_view_t* view, const openxml_cmd_word_inspect_notes_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    ox::WordInspectNotesOptions opt{};
    if (bits & (UINT64_C(1) << 0)) opt.kind = text(req->kind);
    if (bits & (UINT64_C(1) << 1)) { opt.has_note_id = true; opt.note_id = req->note_id; }
    opt.include_separators = (bits & (UINT64_C(1) << 2)) && (req->include_separators == OPENXML_TRIBOOL_YES);
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::WordNotesInspectResult res(env);
    if (auto e = status(doc.inspect_word_notes(opt, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "kind", res.kind);
    tree.add_int(root, "note_count", static_cast<int64_t>(res.notes.size()));
    tree.add_int(root, "footnote_count", res.footnote_count);
    tree.add_int(root, "endnote_count", res.endnote_count);
    tree.add_int(root, "separator_count", res.separator_count);
    tree.add_int(root, "orphan_reference_count", static_cast<int64_t>(res.orphan_references.size()));
    const uint32_t fseps = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "footnote_separator_ids");
    for (std::size_t i = 0; i < res.footnote_separator_ids.size() && tree.ok; ++i) {
        tree.add_int(fseps, {}, res.footnote_separator_ids[i]);
    }
    const uint32_t eseps = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "endnote_separator_ids");
    for (std::size_t i = 0; i < res.endnote_separator_ids.size() && tree.ok; ++i) {
        tree.add_int(eseps, {}, res.endnote_separator_ids[i]);
    }
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "notes");
    for (std::size_t i = 0; i < res.notes.size() && tree.ok; ++i) {
        const auto& n = res.notes[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "kind", n.kind);
        tree.add_int(obj, "id", n.id);
        if (!n.type.empty()) tree.add_text(obj, "type", n.type);
        tree.add_bool(obj, "is_separator", n.is_separator);
        tree.add_text(obj, "text", n.text);
        tree.add_int(obj, "paragraph_count", n.paragraph_count);
        tree.add_int(obj, "reference_count", n.reference_count);
        const uint32_t anchors = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "anchors");
        for (uint32_t ai = 0; ai < n.anchor_count && tree.ok; ++ai) {
            const auto& anc = res.anchors[n.first_anchor + ai];
            const uint32_t aobj = tree.add_node(anchors, OPENXML_VALUE_KIND_OBJECT, {});
            if (!anc.block_id.empty()) tree.add_text(aobj, "block_id", anc.block_id);
            if (!anc.para_uid.empty()) tree.add_text(aobj, "para_uid", anc.para_uid);
        }
    }
    const uint32_t orphans = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "orphan_references");
    for (std::size_t i = 0; i < res.orphan_references.size() && tree.ok; ++i) {
        const auto& o = res.orphan_references[i];
        const uint32_t obj = tree.add_node(orphans, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "kind", o.kind);
        tree.add_int(obj, "id", o.id);
        if (!o.block_id.empty()) tree.add_text(obj, "block_id", o.block_id);
        if (!o.para_uid.empty()) tree.add_text(obj, "para_uid", o.para_uid);
        tree.add_text(obj, "reason", o.reason);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}
} // namespace ox::abi::cmd
#endif
