/**
 * @file SheetAnalysisCommands.cpp
 * @brief Formula, table, pivot and analysis command and query handlers.
 */

#include "SheetCommandSupport.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_SHEET

namespace ox::abi::cmd {

int vt_node_to_cell(const openxml_value_tree_t& tree, const openxml_value_node_t& n, ox::Cell& out) noexcept {
    out = {};
    switch (n.kind) {
    case OPENXML_VALUE_KIND_NIL:
        out.kind = OPENXML_CELL_VALUE_KIND_BLANK;
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_BOOL:
        out.kind = OPENXML_CELL_VALUE_KIND_BOOL;
        out.boolean = n.integer_value ? 1u : 0u;
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_INTEGER:
        out.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        out.number = static_cast<double>(n.integer_value);
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_NUMBER:
        if (!std::isfinite(n.number_value)) return OPENXML_ERR_INVALID_ARGUMENT;
        out.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        out.number = n.number_value;
        return OPENXML_OK;
    case OPENXML_VALUE_KIND_TEXT:
        out.kind = OPENXML_CELL_VALUE_KIND_TEXT;
        out.text = vt_text(tree, n);
        return OPENXML_OK;
    default:
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
}

static int decode_formula_grid(const openxml_value_tree_t& tree, ox::Cancel cancel,
                               ox::Vec<ox::Cell>& grid, ox::SheetSetFormulaOptions& opt) noexcept {
    const auto nodes = tree.nodes;
    if (nodes.len < 2 || item<openxml_value_node_t>(nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY)
        return OPENXML_ERR_INVALID_ARGUMENT;

    // check_pool validates preorder: each row's children are contiguous. A flat
    // array represents one row. Never restart a search at each row header.
    const bool nested = item<openxml_value_node_t>(nodes, 1).kind == OPENXML_VALUE_KIND_ARRAY;
    uint32_t rows = nested ? 0u : 1u;
    uint32_t parent = 0, cols = 0, width = 0;
    for (uint32_t i = 1; i < nodes.len; ++i) {
        if (cancel.requested()) return OPENXML_ERR_CANCELLED;
        const auto& node = item<openxml_value_node_t>(nodes, i);
        if (nested && node.parent_idx == 0) {
            if (node.kind != OPENXML_VALUE_KIND_ARRAY || ++rows > kMaxSheetRows)
                return OPENXML_ERR_INVALID_ARGUMENT;
            parent = i;
            cols = 0;
        } else {
            if (node.parent_idx != parent || node.kind < OPENXML_VALUE_KIND_TEXT ||
                node.kind > OPENXML_VALUE_KIND_NIL || ++cols > kMaxSheetCols)
                return OPENXML_ERR_INVALID_ARGUMENT;
            width = std::max(width, cols);
        }
    }
    if (!width) return OPENXML_ERR_INVALID_ARGUMENT;
    const uint64_t count = uint64_t(rows) * width;
    if (count > UINT32_MAX) return OPENXML_ERR_SECURITY_LIMIT;
    if (!grid.reserve(static_cast<std::size_t>(count))) return OPENXML_ERR_BUDGET_EXCEEDED;

    uint32_t i = 1;
    for (uint32_t row = 0; row < rows; ++row) {
        if (cancel.requested()) return OPENXML_ERR_CANCELLED;
        const uint32_t row_parent = nested ? i++ : 0;
        uint32_t col = 0;
        while (i < nodes.len) {
            const auto& node = item<openxml_value_node_t>(nodes, i);
            if (node.parent_idx != row_parent) break;
            ox::Cell cell{};
            if (int rc = vt_node_to_cell(tree, node, cell)) return rc;
            if (!grid.push(cell)) return OPENXML_ERR_BUDGET_EXCEEDED;
            ++i;
            ++col;
        }
        for (; col < width; ++col) {
            ox::Cell blank{};
            blank.kind = OPENXML_CELL_VALUE_KIND_BLANK;
            if (!grid.push(blank)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    opt.cached_rows = rows;
    opt.cached_cols = width;
    return OPENXML_OK;
}

int sheet_formulas_set_formula(openxml_doc_t& doc, const openxml_cmd_sheet_set_formula_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetSetFormulaOptions opt{};
    opt.formula = text(r.formula);
    if (bits & (1u << 1)) { opt.has_range = true; opt.range = text(r.range); }
    if (bits & (1u << 2)) { opt.has_cell = true; opt.cell = text(r.cell); }
    if (bits & (1u << 4)) { opt.has_formula_type = true; opt.formula_type = text(r.formula_type); }
    if (bits & (1u << 5)) { opt.has_spill_range = true; opt.spill_range = text(r.spill_range); }
    if (bits & (1u << 7)) opt.is_array = (r.array == OPENXML_TRIBOOL_YES);
    if (bits & (1u << 8)) opt.is_dynamic_array = (r.dynamic_array == OPENXML_TRIBOOL_YES);
    if ((bits & (1u << 3)) && r.cached_value) {
        const auto& tree = *r.cached_value;
        if (tree.nodes.len == 0) return OPENXML_ERR_INVALID_ARGUMENT;
        if (auto e = vt_node_to_cell(tree, item<openxml_value_node_t>(tree.nodes, 0), opt.cached_value)) return e;
        opt.has_cached_value = true;
    }
    ox::Vec<ox::Cell> cached_grid(doc.env.memory, Budget::staging);
    if ((bits & (1u << 6)) && r.cached_values) {
        const auto& tree = *r.cached_values;
        if (int rc = decode_formula_grid(tree, doc.cancel, cached_grid, opt)) return rc;
        opt.cached_values = std::span<const ox::Cell>(cached_grid.data(), cached_grid.size());
    }
    auto result = doc.set_sheet_formula(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_formulas_fill_formula_down(openxml_doc_t& doc, const openxml_cmd_sheet_fill_formula_down_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    const bool has_count = (bits & (1u << 1)) != 0;
    const bool has_until = (bits & (1u << 2)) != 0;
    auto result = doc.fill_sheet_formula_down(doc.active_writer, sheet_name(r), text(r.source),
                                              has_count, r.count, has_until, r.until_row0);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_formulas_calculate(openxml_doc_t& doc, const openxml_cmd_sheet_calculate_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetCalculateOptions opt{};
    if (bits & (1u << 0)) { opt.has_sheet = true; opt.sheet_locator = text(r.sheet_locator); }
    if (bits & (1u << 2)) { opt.has_max_formula_count = true; opt.max_formula_count = r.max_formula_count; }
    if (bits & (1u << 3)) { opt.has_max_evaluation_steps = true; opt.max_evaluation_steps = r.max_evaluation_steps; }
    ox::Vec<Text> cell_list(doc.env.memory, Budget::staging);
    if ((bits & (1u << 1)) && r.cells) {
        const auto& tree = *r.cells;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            if (n.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!cell_list.push(vt_text(tree, n))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.cells = std::span<const Text>(cell_list.data(), cell_list.size());
    }
    auto result = doc.calculate_sheet(doc.active_writer, opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_formulas_manage_defined_names(openxml_doc_t& doc, const openxml_cmd_sheet_manage_defined_names_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetDefinedNameOptions opt{};
    opt.name = text(r.name);
    if (bits & (1u << 0)) { opt.has_formula = true; opt.formula = text(r.formula); }
    if (bits & (1u << 1)) { opt.has_sheet_scope = true; opt.sheet_scope = text(r.sheet_scope); }
    opt.action = (bits & (1u << 2)) ? r.action : static_cast<uint8_t>(OPENXML_SHEET_ACTION_MANAGE_DEFINED_NAMES_DEFINE);
    if (bits & (1u << 3)) { opt.has_hidden = true; opt.hidden = (r.hidden == OPENXML_TRIBOOL_YES); }
    auto result = doc.manage_defined_names(doc.active_writer, opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_tables_add_table(openxml_doc_t& doc, const openxml_cmd_sheet_add_table_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetAddTableOptions opt{};
    opt.range = text(r.range);
    opt.name = text(r.name);
    if (bits & (1u << 1)) { opt.has_style = true; opt.style = text(r.style); }
    if (bits & (1u << 3)) opt.has_header = (r.has_header != OPENXML_TRIBOOL_NO);
    if (bits & (1u << 4)) opt.show_row_stripes = (r.show_row_stripes != OPENXML_TRIBOOL_NO);
    if (bits & (1u << 5)) opt.show_column_stripes = (r.show_column_stripes == OPENXML_TRIBOOL_YES);
    if (bits & (1u << 6)) opt.show_first_column = (r.show_first_column == OPENXML_TRIBOOL_YES);
    if (bits & (1u << 7)) opt.show_last_column = (r.show_last_column == OPENXML_TRIBOOL_YES);
    ox::Vec<ox::SheetTableTotalsEntry> totals(doc.env.memory, Budget::staging);
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    if ((bits & (1u << 2)) && r.totals_row) {
        const auto& tree = *r.totals_row;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        opt.has_totals_row = true;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            Text fn{};
            if (auto e = vt_scalar_to_text(tree, n, arena, fn)) return e;
            if (!totals.push(ox::SheetTableTotalsEntry{vt_key(tree, n), fn})) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.totals = {totals.data(), totals.size()};
    }
    auto result = doc.add_sheet_table(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_tables_resize_table(openxml_doc_t& doc, const openxml_cmd_sheet_resize_table_t& r, void* out) noexcept {
    auto result = doc.resize_sheet_table(doc.active_writer, sheet_name(r), text(r.name), text(r.range));
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_tables_rename_table(openxml_doc_t& doc, const openxml_cmd_sheet_rename_table_t& r, void* out) noexcept {
    const bool has_disp = (r.present_bits[0] & (1u << 1)) != 0;
    auto result = doc.rename_sheet_table(doc.active_writer, sheet_name(r), text(r.name), text(r.new_name),
                                         has_disp, has_disp ? text(r.new_display_name) : Text{});
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_tables_bind_table_data(openxml_doc_t& doc, const openxml_cmd_sheet_bind_table_data_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetBindTableDataOptions opt{};
    opt.name = text(r.name);
    if (bits & (1u << 2)) opt.auto_resize = (r.auto_resize != OPENXML_TRIBOOL_NO);
    ox::Vec<Text> hdrs(doc.env.memory, Budget::staging);
    if (bits & (1u << 1)) {
        for (uint32_t i = 0; i < r.headers.len; ++i) {
            if (!hdrs.push(text(item<openxml_str_t>(r.headers, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.headers = {hdrs.data(), hdrs.size()};
    }
    ox::Vec<ox::Cell> grid(doc.env.memory, Budget::staging);
    if (!r.rows) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& tree = *r.rows;
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    uint32_t row_count = 0;
    uint32_t max_cols = static_cast<uint32_t>(hdrs.size());
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        if (n.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
        ++row_count;
        uint32_t cols = 0;
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            if (item<openxml_value_node_t>(tree.nodes, j).parent_idx == i) ++cols;
        }
        if (cols > max_cols) max_cols = cols;
    }
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        uint32_t col = 0;
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            const auto& c = item<openxml_value_node_t>(tree.nodes, j);
            if (c.parent_idx != i) continue;
            ox::Cell cell{};
            if (auto e = vt_node_to_cell(tree, c, cell)) return e;
            if (!grid.push(cell)) return OPENXML_ERR_BUDGET_EXCEEDED;
            ++col;
        }
        while (col < max_cols) {
            ox::Cell blank{};
            blank.kind = OPENXML_CELL_VALUE_KIND_BLANK;
            if (!grid.push(blank)) return OPENXML_ERR_BUDGET_EXCEEDED;
            ++col;
        }
    }
    opt.row_count = row_count;
    opt.col_count = max_cols;
    opt.rows = {grid.data(), grid.size()};
    auto result = doc.bind_sheet_table_data(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_analysis_set_autofilter(openxml_doc_t& doc, const openxml_cmd_sheet_set_autofilter_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetAutofilterOptions opt{};
    if (bits & (1u << 1)) { opt.has_range = true; opt.range = text(r.range); }
    if (bits & (1u << 4)) opt.clear = (r.clear == OPENXML_TRIBOOL_YES);
    ox::Vec<ox::SheetFilterColumnValues> fcols(doc.env.memory, Budget::staging);
    ox::Vec<Text> fvals(doc.env.memory, Budget::staging);
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    if ((bits & (1u << 2)) && r.filter_values) {
        const auto& tree = *r.filter_values;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            ox::SheetFilterColumnValues fc{};
            fc.column = vt_key(tree, n);
            fc.first_val = static_cast<uint32_t>(fvals.size());
            if (n.kind == OPENXML_VALUE_KIND_ARRAY) {
                for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                    const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                    if (c.parent_idx != i) continue;
                    Text sv{};
                    if (auto e = vt_scalar_to_text(tree, c, arena, sv)) return e;
                    if (!fvals.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
                    ++fc.val_count;
                }
            } else {
                Text sv{};
                if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
                if (!fvals.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
                fc.val_count = 1;
            }
            if (!fcols.push(fc)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.filter_cols = {fcols.data(), fcols.size()};
        opt.filter_vals = {fvals.data(), fvals.size()};
    }
    if ((bits & (1u << 3)) && r.custom_rule) {
        const auto& tree = *r.custom_rule;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        opt.has_custom_rule = true;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = vt_key(tree, n);
            if (k == "and" || k == "and_op") {
                opt.custom_rule.and_op = (n.kind == OPENXML_VALUE_KIND_BOOL) ? (n.integer_value != 0) : (n.integer_value != 0);
            } else {
                Text sv{};
                if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
                if (k == "column" || k == "col") opt.custom_rule.column = sv;
                else if (k == "operator" || k == "op" || k == "op1") opt.custom_rule.op1 = sv;
                else if (k == "value" || k == "val" || k == "val1") opt.custom_rule.val1 = sv;
                else if (k == "operator2" || k == "op2") { opt.custom_rule.op2 = sv; opt.custom_rule.has_op2 = true; }
                else if (k == "value2" || k == "val2") { opt.custom_rule.val2 = sv; opt.custom_rule.has_op2 = true; }
            }
        }
    }
    auto result = doc.set_sheet_autofilter(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_analysis_sort_range(openxml_doc_t& doc, const openxml_cmd_sheet_sort_range_t& r, void* out) noexcept {
    if (!r.keys) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& tree = *r.keys;
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    ox::Vec<ox::SheetSortKey> keys(doc.env.memory, Budget::staging);
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        ox::SheetSortKey sk{};
        if (n.kind == OPENXML_VALUE_KIND_TEXT || n.kind == OPENXML_VALUE_KIND_INTEGER) {
            Text sv{};
            if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
            if (!sv.empty() && sv.front() == '-') { sk.descending = true; sv.remove_prefix(1); }
            sk.column = sv;
        } else if (n.kind == OPENXML_VALUE_KIND_OBJECT) {
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text ck = vt_key(tree, c);
                if (ck == "descending" || ck == "desc") {
                    sk.descending = (c.integer_value != 0);
                } else if (ck == "case_sensitive") {
                    sk.case_sensitive = (c.integer_value != 0);
                } else {
                    Text sv{};
                    if (auto e = vt_scalar_to_text(tree, c, arena, sv)) return e;
                    if (ck == "column" || ck == "col" || ck == "key") sk.column = sv;
                    else if (ck == "order" || ck == "direction") {
                        sk.descending = (sv == "desc" || sv == "DESC" || sv == "descending" || sv == "DESCENDING");
                    }
                }
            }
        } else {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        if (!keys.push(sk)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    auto result = doc.sort_sheet_range(doc.active_writer, sheet_name(r), text(r.range), {keys.data(), keys.size()});
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_analysis_add_data_validation(openxml_doc_t& doc, const openxml_cmd_sheet_add_data_validation_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetDataValidationOptions opt{};
    if (bits & (1u << 1)) { opt.has_range = true; opt.range = text(r.range); }
    if (bits & (1u << 2)) { opt.has_kind = true; opt.kind = r.kind; }
    if (bits & (1u << 4)) opt.list_range = text(r.list_range);
    if (bits & (1u << 5)) opt.formula1 = text(r.formula1);
    if (bits & (1u << 6)) opt.formula2 = text(r.formula2);
    if (bits & (1u << 7)) opt.comparison = text(r.comparison);
    if (bits & (1u << 8)) opt.input_title = text(r.input_title);
    if (bits & (1u << 9)) opt.input_message = text(r.input_message);
    if (bits & (1u << 10)) opt.error_title = text(r.error_title);
    if (bits & (1u << 11)) opt.error_message = text(r.error_message);
    if (bits & (1u << 12)) opt.audit = (r.audit == OPENXML_TRIBOOL_YES);
    if (bits & (1u << 13)) opt.allow_blank = (r.allow_blank != OPENXML_TRIBOOL_NO);
    if (bits & (1u << 14)) opt.show_dropdown = (r.show_dropdown != OPENXML_TRIBOOL_NO);
    ox::Vec<Text> items(doc.env.memory, Budget::staging);
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    if ((bits & (1u << 3)) && r.items) {
        const auto& tree = *r.items;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            Text sv{};
            if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
            if (!items.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.items = {items.data(), items.size()};
    }
    auto result = doc.add_sheet_data_validation(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_analysis_add_conditional_format(openxml_doc_t& doc, const openxml_cmd_sheet_add_conditional_format_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetConditionalFormatOptions opt{};
    opt.range = text(r.range);
    if (bits & (1u << 1)) opt.kind = text(r.kind);
    if (bits & (1u << 2)) opt.comparison = text(r.comparison);
    if (bits & (1u << 3)) opt.formula1 = text(r.formula1);
    if (bits & (1u << 4)) opt.formula2 = text(r.formula2);
    if (bits & (1u << 5)) opt.fill = text(r.fill);
    if (bits & (1u << 6)) opt.icon_set = text(r.icon_set);
    if (bits & (1u << 7)) { opt.has_color = true; opt.color_rgba8 = r.color_rgba8; }
    if (bits & (1u << 8)) { opt.has_min_color = true; opt.min_color_rgba8 = r.min_color_rgba8; }
    if (bits & (1u << 9)) { opt.has_mid_color = true; opt.mid_color_rgba8 = r.mid_color_rgba8; }
    if (bits & (1u << 10)) { opt.has_max_color = true; opt.max_color_rgba8 = r.max_color_rgba8; }
    if (bits & (1u << 11)) { opt.has_bar_color = true; opt.bar_color_rgba8 = r.bar_color_rgba8; }
    if (bits & (1u << 12)) { opt.has_bold = true; opt.bold = (r.bold == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 13)) { opt.has_italic = true; opt.italic = (r.italic == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 14)) { opt.has_show_value = true; opt.show_value = (r.show_value != OPENXML_TRIBOOL_NO); }
    if (bits & (1u << 15)) { opt.has_reverse = true; opt.reverse = (r.reverse == OPENXML_TRIBOOL_YES); }
    auto result = doc.add_sheet_conditional_format(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_pivot_add_pivot_table(openxml_doc_t& doc, const openxml_cmd_sheet_add_pivot_table_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetAddPivotTableOptions opt{};
    opt.name = text(r.name);
    if (bits & (1u << 1)) opt.source_sheet = text(r.source_sheet);
    opt.source_range = text(r.source_range);
    opt.target_cell = text(r.target_cell);
    if (bits & (1u << 5)) { opt.has_style = true; opt.style = text(r.style); }
    if (bits & (1u << 6)) opt.show_row_grand_totals = (r.show_row_grand_totals != OPENXML_TRIBOOL_NO);
    if (bits & (1u << 7)) opt.show_col_grand_totals = (r.show_col_grand_totals != OPENXML_TRIBOOL_NO);

    ox::Vec<Text> rows(doc.env.memory, Budget::staging);
    ox::Vec<Text> cols(doc.env.memory, Budget::staging);
    ox::Vec<Text> filters(doc.env.memory, Budget::staging);
    if (bits & (1u << 2)) {
        for (uint32_t i = 0; i < r.rows.len; ++i) {
            if (!rows.push(text(item<openxml_str_t>(r.rows, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.rows = {rows.data(), rows.size()};
    }
    if (bits & (1u << 3)) {
        for (uint32_t i = 0; i < r.columns.len; ++i) {
            if (!cols.push(text(item<openxml_str_t>(r.columns, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.columns = {cols.data(), cols.size()};
    }
    if (bits & (1u << 4)) {
        for (uint32_t i = 0; i < r.filters.len; ++i) {
            if (!filters.push(text(item<openxml_str_t>(r.filters, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.filters = {filters.data(), filters.size()};
    }

    if (!r.values) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& tree = *r.values;
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    ox::Vec<ox::SheetPivotValueSpec> vals(doc.env.memory, Budget::staging);
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        ox::SheetPivotValueSpec spec{};
        if (n.kind == OPENXML_VALUE_KIND_TEXT) {
            if (auto e = vt_scalar_to_text(tree, n, arena, spec.field)) return e;
            spec.function = "sum";
        } else if (n.kind == OPENXML_VALUE_KIND_OBJECT) {
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                const Text k = vt_key(tree, c);
                if (k == "field") {
                    if (auto e = vt_scalar_to_text(tree, c, arena, spec.field)) return e;
                } else if (k == "function" || k == "subtotal" || k == "agg") {
                    if (auto e = vt_scalar_to_text(tree, c, arena, spec.function)) return e;
                } else if (k == "name" || k == "caption") {
                    if (auto e = vt_scalar_to_text(tree, c, arena, spec.name)) return e;
                } else {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
            }
        } else {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        if (spec.field.empty()) return OPENXML_ERR_INVALID_ARGUMENT;
        if (!vals.push(spec)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    opt.values = {vals.data(), vals.size()};

    auto result = doc.add_sheet_pivot_table(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_pivot_refresh_pivot(openxml_doc_t& doc, const openxml_cmd_sheet_refresh_pivot_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetRefreshPivotOptions opt{};
    if (bits & (1u << 1)) opt.name = text(r.name);
    if (bits & (1u << 2)) opt.source_sheet = text(r.source_sheet);
    if (bits & (1u << 3)) opt.source_range = text(r.source_range);
    auto result = doc.refresh_sheet_pivot(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_formulas_inspect_formula(const openxml_view_t* view, const openxml_cmd_sheet_inspect_formula_t* req,
                                          openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const Text sheet = (bits & (1u << 0)) ? text(req->sheet_locator) : Text("sheet:0");
    const bool has_formula = (bits & (1u << 1)) != 0;
    const Text formula = has_formula ? text(req->formula) : Text{};
    const uint8_t action = (bits & (1u << 2)) ? req->action
                                              : static_cast<uint8_t>(OPENXML_SHEET_ACTION_INSPECT_FORMULA_PRECEDENTS);
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SheetFormulaInspectResult res(env);
    if (auto e = status(doc.inspect_sheet_formula(sheet, text(req->cell), has_formula, formula, action, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", res.sheet_name);
    tree.add_text(root, "cell", res.cell);
    tree.add_text(root, "action", res.action_name);
    if (!res.formula.empty()) tree.add_text(root, "formula", res.formula);
    if (!res.converted.empty()) tree.add_text(root, "converted", res.converted);
    tree.add_bool(root, "is_dynamic_array", res.is_dynamic_array);
    if (!res.anchor.empty()) tree.add_text(root, "anchor", res.anchor);
    if (!res.spill_range.empty()) tree.add_text(root, "spill_range", res.spill_range);
    tree.add_bool(root, "has_metadata_part", res.has_metadata_part);
    tree.add_bool(root, "blocked", res.blocked);
    const Text list_key = (action == OPENXML_SHEET_ACTION_INSPECT_FORMULA_DEPENDENTS) ? Text("dependents")
                                                                                      : Text("precedents");
    if (action == OPENXML_SHEET_ACTION_INSPECT_FORMULA_PRECEDENTS ||
        action == OPENXML_SHEET_ACTION_INSPECT_FORMULA_DEPENDENTS) {
        const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, list_key);
        for (std::size_t i = 0; i < res.refs.size() && tree.ok; ++i) {
            tree.add_text(arr, {}, res.refs[i]);
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int sheet_tables_read_table_data(const openxml_view_t* view, const openxml_cmd_sheet_read_table_data_t* req,
                                        openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SheetTableReadResult res(env);
    if (auto e = status(doc.read_sheet_table_data(sheet_name(*req), text(req->name), res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", res.sheet_name);
    tree.add_text(root, "name", res.name);
    tree.add_text(root, "display_name", res.display_name);
    tree.add_text(root, "range", res.range);
    if (!res.style.empty()) tree.add_text(root, "style", res.style);
    tree.add_bool(root, "has_header", res.has_header);
    tree.add_int(root, "totals_row_count", static_cast<int64_t>(res.totals_row_count));
    const uint32_t hdrs = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "headers");
    for (std::size_t i = 0; i < res.headers.size() && tree.ok; ++i) {
        tree.add_text(hdrs, {}, res.headers[i]);
    }
    const uint32_t rows = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "rows");
    for (uint32_t r = 0; r < res.row_count && tree.ok; ++r) {
        const uint32_t row = tree.add_node(rows, OPENXML_VALUE_KIND_ARRAY, {});
        for (uint32_t c = 0; c < res.col_count && tree.ok; ++c) {
            const auto& cell = res.cells[static_cast<std::size_t>(r) * res.col_count + c];
            if (cell.kind == OPENXML_CELL_VALUE_KIND_BLANK) tree.add_node(row, OPENXML_VALUE_KIND_NIL, {});
            else if (cell.kind == OPENXML_CELL_VALUE_KIND_NUMBER) {
                const uint32_t idx = tree.add_node(row, OPENXML_VALUE_KIND_NUMBER, {});
                if (tree.ok) tree.nodes[idx].number_value = cell.number;
            } else if (cell.kind == OPENXML_CELL_VALUE_KIND_BOOL) {
                tree.add_bool(row, {}, cell.boolean != 0);
            } else {
                tree.add_text(row, {}, cell.text);
            }
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int sheet_analysis_inspect_objects(const openxml_view_t* view, const openxml_cmd_sheet_inspect_objects_t* req,
                                          openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::Vec<Text> cats(env.memory, Budget::staging);
    if (req->present_bits[0] & (1u << 1)) {
        for (uint32_t i = 0; i < req->categories.len; ++i) {
            if (!cats.push(text(item<openxml_str_t>(req->categories, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
    }
    ox::SheetInspectObjectsResult res(env);
    if (auto e = status(doc.inspect_sheet_objects(sheet_name(*req), {cats.data(), cats.size()}, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", res.sheet_name);
    const uint32_t tables = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "tables");
    for (std::size_t i = 0; i < res.tables.size() && tree.ok; ++i) {
        const auto& t = res.tables[i];
        const uint32_t obj = tree.add_node(tables, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "name", t.name);
        tree.add_text(obj, "display_name", t.display_name);
        tree.add_text(obj, "range", t.range);
        if (!t.style.empty()) tree.add_text(obj, "style", t.style);
        tree.add_bool(obj, "has_header", t.has_header);
        tree.add_int(obj, "totals_row_count", static_cast<int64_t>(t.totals_row_count));
        const uint32_t cols = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "columns");
        for (uint32_t c = 0; c < t.col_count && tree.ok; ++c) {
            tree.add_text(cols, {}, res.table_columns[t.first_col + c]);
        }
    }
    const uint32_t af = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "autofilter");
    tree.add_bool(af, "present", res.has_autofilter);
    if (res.has_autofilter) {
        tree.add_text(af, "range", res.autofilter_range);
        const uint32_t afc = tree.add_node(af, OPENXML_VALUE_KIND_ARRAY, "columns");
        for (std::size_t i = 0; i < res.autofilter_cols.size() && tree.ok; ++i) {
            tree.add_text(afc, {}, res.autofilter_cols[i]);
        }
    }
    const uint32_t dvs = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "validations");
    for (std::size_t i = 0; i < res.validations.size() && tree.ok; ++i) {
        const auto& v = res.validations[i];
        const uint32_t obj = tree.add_node(dvs, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "type", v.type);
        tree.add_text(obj, "sqref", v.sqref);
        if (!v.comparison.empty()) tree.add_text(obj, "operator", v.comparison);
        if (!v.formula1.empty()) tree.add_text(obj, "formula1", v.formula1);
        if (!v.formula2.empty()) tree.add_text(obj, "formula2", v.formula2);
        tree.add_bool(obj, "allow_blank", v.allow_blank);
    }
    const uint32_t cfs = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "conditional_formats");
    for (std::size_t i = 0; i < res.conditional_formats.size() && tree.ok; ++i) {
        const auto& cf = res.conditional_formats[i];
        const uint32_t obj = tree.add_node(cfs, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "sqref", cf.sqref);
        tree.add_text(obj, "type", cf.type);
        if (!cf.comparison.empty()) tree.add_text(obj, "operator", cf.comparison);
        if (!cf.formula1.empty()) tree.add_text(obj, "formula1", cf.formula1);
        if (!cf.formula2.empty()) tree.add_text(obj, "formula2", cf.formula2);
        if (!cf.icon_set.empty()) tree.add_text(obj, "icon_set", cf.icon_set);
        tree.add_int(obj, "priority", cf.priority);
        if (cf.dxf_id >= 0) tree.add_int(obj, "dxf_id", cf.dxf_id);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int sheet_pivot_inspect_pivot(const openxml_view_t* view, const openxml_cmd_sheet_inspect_pivot_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const auto bits = req->present_bits[0];
    const Text locator = (bits & (1u << 0)) ? text(req->sheet_locator) : Text{};
    const Text name = (bits & (1u << 1)) ? text(req->name) : Text{};
    ox::SheetPivotInspectResult res(env);
    if (auto e = status(doc.inspect_sheet_pivot(locator, name, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.tables.size()));
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "pivot_tables");
    for (std::size_t i = 0; i < res.tables.size() && tree.ok; ++i) {
        const auto& pt = res.tables[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "name", pt.name);
        tree.add_text(obj, "sheet", pt.sheet);
        tree.add_text(obj, "part_uri", pt.part_uri);
        tree.add_int(obj, "cache_id", static_cast<int64_t>(pt.cache_id));
        tree.add_text(obj, "cache_definition_uri", pt.cache_definition_uri);
        tree.add_text(obj, "cache_records_uri", pt.cache_records_uri);
        tree.add_text(obj, "source_type", pt.source_type);
        tree.add_text(obj, "source_sheet", pt.source_sheet);
        tree.add_text(obj, "source_range", pt.source_range);
        tree.add_text(obj, "location", pt.location);
        tree.add_int(obj, "record_count", static_cast<int64_t>(pt.record_count));
        tree.add_text(obj, "style", pt.style);
        tree.add_bool(obj, "row_grand_totals", pt.row_grand_totals);
        tree.add_bool(obj, "col_grand_totals", pt.col_grand_totals);
        const uint32_t rows = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "rows");
        for (std::size_t k = 0; k < pt.rows.size() && tree.ok; ++k) tree.add_text(rows, {}, pt.rows[k]);
        const uint32_t cols = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "columns");
        for (std::size_t k = 0; k < pt.columns.size() && tree.ok; ++k) tree.add_text(cols, {}, pt.columns[k]);
        const uint32_t flts = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "filters");
        for (std::size_t k = 0; k < pt.filters.size() && tree.ok; ++k) tree.add_text(flts, {}, pt.filters[k]);
        const uint32_t vals = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "values");
        for (std::size_t k = 0; k < pt.values.size() && tree.ok; ++k) {
            const uint32_t vo = tree.add_node(vals, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(vo, "field", pt.values[k].field);
            tree.add_text(vo, "name", pt.values[k].name);
            tree.add_text(vo, "function", pt.values[k].function);
            tree.add_int(vo, "field_index", static_cast<int64_t>(pt.values[k].field_index));
        }
        const uint32_t cfs = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "cache_fields");
        for (std::size_t k = 0; k < pt.cache_fields.size() && tree.ok; ++k) {
            const uint32_t co = tree.add_node(cfs, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(co, "index", static_cast<int64_t>(pt.cache_fields[k].index));
            tree.add_text(co, "name", pt.cache_fields[k].name);
            tree.add_int(co, "unique_count", static_cast<int64_t>(pt.cache_fields[k].unique_count));
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

} // namespace ox::abi::cmd

#endif
