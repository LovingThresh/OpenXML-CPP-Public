/**
 * @file SheetMediaCommands.cpp
 * @brief Print, protection, review, chart and image command and query handlers.
 */

#include "SheetCommandSupport.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_SHEET

namespace ox::abi::cmd {

static bool parse_a1_zero_based(Text ref, uint32_t& col0, uint32_t& row0) noexcept {
    std::size_t i = 0;
    if (i < ref.size() && ref[i] == '$') ++i;
    uint32_t col = 0;
    std::size_t letters = 0;
    while (i < ref.size()) {
        const char c = ref[i];
        if (c >= 'A' && c <= 'Z') { col = col * 26u + static_cast<uint32_t>(c - 'A' + 1); ++letters; ++i; }
        else if (c >= 'a' && c <= 'z') { col = col * 26u + static_cast<uint32_t>(c - 'a' + 1); ++letters; ++i; }
        else break;
    }
    if (letters == 0 || letters > 3) return false;
    if (i < ref.size() && ref[i] == '$') ++i;
    uint32_t row = 0;
    std::size_t digits = 0;
    while (i < ref.size() && ref[i] >= '0' && ref[i] <= '9') {
        row = row * 10u + static_cast<uint32_t>(ref[i] - '0');
        ++digits;
        ++i;
    }
    if (digits == 0 || i != ref.size() || col == 0 || row == 0) return false;
    col0 = col - 1u;
    row0 = row - 1u;
    return true;
}

static bool vt_node_u32(const openxml_value_node_t& n, uint32_t& out) noexcept {
    if (n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0 && n.integer_value <= UINT32_MAX) {
        out = static_cast<uint32_t>(n.integer_value);
        return true;
    }
    if (n.kind == OPENXML_VALUE_KIND_NUMBER && std::isfinite(n.number_value) && n.number_value >= 0.0 && n.number_value <= static_cast<double>(UINT32_MAX)) {
        out = static_cast<uint32_t>(n.number_value);
        return true;
    }
    return false;
}

static bool vt_node_double(const openxml_value_node_t& n, double& out) noexcept {
    if (n.kind == OPENXML_VALUE_KIND_NUMBER && std::isfinite(n.number_value)) {
        out = n.number_value;
        return true;
    }
    if (n.kind == OPENXML_VALUE_KIND_INTEGER) {
        out = static_cast<double>(n.integer_value);
        return true;
    }
    return false;
}

static bool vt_node_bool(const openxml_value_node_t& n, bool& out) noexcept {
    if (n.kind == OPENXML_VALUE_KIND_BOOL) { out = (n.integer_value != 0); return true; }
    if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out = (n.integer_value != 0); return true; }
    return false;
}

static int parse_drawing_anchor(const openxml_value_tree_t& tree, ox::SheetDrawingAnchor& anchor) noexcept {
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    anchor.has_anchor = true;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        const Text k = vt_key(tree, n);
        uint32_t v = 0;
        if (k == "from_col" || k == "col") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.from_col = v; }
        else if (k == "from_row" || k == "row") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.from_row = v; }
        else if (k == "to_col") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.to_col = v; }
        else if (k == "to_row") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.to_row = v; }
        else if (k == "from_col_off") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.from_col_off = v; }
        else if (k == "from_row_off") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.from_row_off = v; }
        else if (k == "to_col_off") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.to_col_off = v; }
        else if (k == "to_row_off") { if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT; anchor.to_row_off = v; }
        else if ((k == "from" || k == "cell") && n.kind == OPENXML_VALUE_KIND_TEXT) {
            uint32_t c0 = 0, r0 = 0;
            if (!parse_a1_zero_based(vt_text(tree, n), c0, r0)) return OPENXML_ERR_INVALID_ARGUMENT;
            anchor.from_col = c0; anchor.from_row = r0;
            if (anchor.to_col <= c0) anchor.to_col = c0 + 8u;
            if (anchor.to_row <= r0) anchor.to_row = r0 + 15u;
        } else if (k == "to" && n.kind == OPENXML_VALUE_KIND_TEXT) {
            uint32_t c0 = 0, r0 = 0;
            if (!parse_a1_zero_based(vt_text(tree, n), c0, r0)) return OPENXML_ERR_INVALID_ARGUMENT;
            anchor.to_col = c0; anchor.to_row = r0;
        }
    }
    return OPENXML_OK;
}

static int parse_chart_axis(const openxml_value_tree_t& tree, ox::SheetChartAxisSpec& axis) noexcept {
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    axis.present = true;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        const Text k = vt_key(tree, n);
        double d = 0.0;
        if (k == "title" && n.kind == OPENXML_VALUE_KIND_TEXT) axis.title = vt_text(tree, n);
        else if (k == "min") { if (!vt_node_double(n, d)) return OPENXML_ERR_INVALID_ARGUMENT; axis.has_min = true; axis.min_val = d; }
        else if (k == "max") { if (!vt_node_double(n, d)) return OPENXML_ERR_INVALID_ARGUMENT; axis.has_max = true; axis.max_val = d; }
    }
    return OPENXML_OK;
}

static int parse_chart_data_labels(const openxml_value_tree_t& tree,
                                   bool& dl_show_val, bool& dl_show_cat,
                                   bool& dl_show_ser, bool& dl_show_pct) noexcept {
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        const Text k = vt_key(tree, n);
        bool b = false;
        if (!vt_node_bool(n, b)) return OPENXML_ERR_INVALID_ARGUMENT;
        if (k == "show_val" || k == "show_value" || k == "values") dl_show_val = b;
        else if (k == "show_cat" || k == "show_category" || k == "categories") dl_show_cat = b;
        else if (k == "show_ser" || k == "show_series" || k == "series_name") dl_show_ser = b;
        else if (k == "show_pct" || k == "show_percent" || k == "percent") dl_show_pct = b;
    }
    return OPENXML_OK;
}

static int parse_chart_series_list(ox::Environment& env,
                                   const openxml_value_tree_t& tree,
                                   ox::SlabArena& arena,
                                   ox::Vec<ox::SheetChartSeriesSpec>& out,
                                   ox::Vec<Text>& cat_pool,
                                   ox::Vec<double>& val_pool) noexcept {
    if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    // Two-pass per series keeps pool slices valid even if Vec reallocates across series.
    struct PendingSeries {
        Text name, categories, values;
        std::size_t cat_off{}, cat_cnt{};
        std::size_t val_off{}, val_cnt{};
        bool has_cat_lits{}, has_val_lits{};
    };
    ox::Vec<PendingSeries> pending(env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& elem = item<openxml_value_node_t>(tree.nodes, i);
        if (elem.parent_idx != 0) continue;
        if (elem.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        PendingSeries ps{};
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            const auto& f = item<openxml_value_node_t>(tree.nodes, j);
            if (f.parent_idx != i) continue;
            const Text k = vt_key(tree, f);
            if (k == "name") {
                if (f.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
                ps.name = vt_text(tree, f);
            } else if (k == "categories") {
                if (f.kind == OPENXML_VALUE_KIND_TEXT) {
                    ps.categories = vt_text(tree, f);
                } else if (f.kind == OPENXML_VALUE_KIND_ARRAY) {
                    ps.has_cat_lits = true;
                    ps.cat_off = cat_pool.size();
                    for (uint32_t m = j + 1; m < tree.nodes.len; ++m) {
                        const auto& cn = item<openxml_value_node_t>(tree.nodes, m);
                        if (cn.parent_idx != j) continue;
                        Text sv{};
                        if (auto e = vt_scalar_to_text(tree, cn, arena, sv)) return e;
                        if (!cat_pool.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
                        ++ps.cat_cnt;
                    }
                } else {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
            } else if (k == "values") {
                if (f.kind == OPENXML_VALUE_KIND_TEXT) {
                    ps.values = vt_text(tree, f);
                } else if (f.kind == OPENXML_VALUE_KIND_ARRAY) {
                    ps.has_val_lits = true;
                    ps.val_off = val_pool.size();
                    for (uint32_t m = j + 1; m < tree.nodes.len; ++m) {
                        const auto& vn = item<openxml_value_node_t>(tree.nodes, m);
                        if (vn.parent_idx != j) continue;
                        double d = 0.0;
                        if (!vt_node_double(vn, d)) return OPENXML_ERR_INVALID_ARGUMENT;
                        if (!val_pool.push(d)) return OPENXML_ERR_BUDGET_EXCEEDED;
                        ++ps.val_cnt;
                    }
                } else {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
            } else {
                return OPENXML_ERR_INVALID_ARGUMENT;
            }
        }
        if (!pending.push(ps)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    for (std::size_t i = 0; i < pending.size(); ++i) {
        const auto& ps = pending[i];
        ox::SheetChartSeriesSpec spec{};
        spec.name = ps.name;
        spec.categories = ps.categories;
        spec.values = ps.values;
        spec.has_category_literals = ps.has_cat_lits;
        spec.has_value_literals = ps.has_val_lits;
        if (ps.cat_cnt > 0) spec.category_literals = {cat_pool.data() + ps.cat_off, ps.cat_cnt};
        if (ps.val_cnt > 0) spec.value_literals = {val_pool.data() + ps.val_off, ps.val_cnt};
        if (!out.push(spec)) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    return OPENXML_OK;
}

int sheet_print_protect_protect_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_protect_sheet_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    const Text locator = (bits & (1u << 1)) ? text(r.sheet_locator) : Text{};
    ox::SheetProtectOptions opt{};
    if (bits & (1u << 0)) opt.scope = r.scope;
    if (bits & (1u << 2)) { opt.has_password = true; opt.password = text(r.password); }
    if (bits & (1u << 3)) opt.action = r.action;
    if (bits & (1u << 4)) { opt.has_lock_structure = true; opt.lock_structure = (r.lock_structure == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 5)) { opt.has_lock_windows = true; opt.lock_windows = (r.lock_windows == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 6)) { opt.has_select_locked_cells = true; opt.select_locked_cells = (r.select_locked_cells == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 7)) { opt.has_select_unlocked_cells = true; opt.select_unlocked_cells = (r.select_unlocked_cells == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 8)) { opt.has_format_cells = true; opt.format_cells = (r.format_cells == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 9)) { opt.has_sort = true; opt.sort = (r.sort == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 10)) { opt.has_autofilter = true; opt.autofilter = (r.autofilter == OPENXML_TRIBOOL_YES); }
    auto result = doc.protect_sheet(doc.active_writer, locator, opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_print_protect_configure_print(openxml_doc_t& doc, const openxml_cmd_sheet_configure_print_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetPrintOptions opt{};
    if (bits & (1u << 1)) { opt.has_paper_size = true; opt.paper_size = text(r.paper_size); }
    if (bits & (1u << 2)) { opt.has_orientation = true; opt.orientation = text(r.orientation); }
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<Text> areas(doc.env.memory, Budget::staging);
    if ((bits & (1u << 3)) && r.print_area) {
        const auto& tree = *r.print_area;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            Text sv{};
            if (auto e = vt_scalar_to_text(tree, n, arena, sv)) return e;
            if (!areas.push(sv)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.print_area = {areas.data(), areas.size()};
    }
    if ((bits & (1u << 4)) && r.print_title_rows) {
        const auto& tree = *r.print_title_rows;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        uint32_t vals[2]{0, 0}; uint32_t cnt = 0;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            if (cnt >= 2 || !vt_node_u32(n, vals[cnt])) return OPENXML_ERR_INVALID_ARGUMENT;
            ++cnt;
        }
        if (cnt == 0) return OPENXML_ERR_INVALID_ARGUMENT;
        opt.has_title_rows = true;
        opt.title_row_start = vals[0];
        opt.title_row_end = (cnt == 2) ? vals[1] : vals[0];
    }
    if ((bits & (1u << 5)) && r.print_title_cols) {
        const auto& tree = *r.print_title_cols;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        uint32_t vals[2]{0, 0}; uint32_t cnt = 0;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            if (cnt >= 2 || !vt_node_u32(n, vals[cnt])) return OPENXML_ERR_INVALID_ARGUMENT;
            ++cnt;
        }
        if (cnt == 0) return OPENXML_ERR_INVALID_ARGUMENT;
        opt.has_title_cols = true;
        opt.title_col_start = vals[0];
        opt.title_col_end = (cnt == 2) ? vals[1] : vals[0];
    }
    if ((bits & (1u << 6)) && r.header_footer) {
        const auto& tree = *r.header_footer;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        opt.has_header_footer = true;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = vt_key(tree, n);
            bool b = false;
            if (k == "odd_header" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.odd_header = vt_text(tree, n);
            else if (k == "odd_footer" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.odd_footer = vt_text(tree, n);
            else if (k == "even_header" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.even_header = vt_text(tree, n);
            else if (k == "even_footer" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.even_footer = vt_text(tree, n);
            else if (k == "first_header" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.first_header = vt_text(tree, n);
            else if (k == "first_footer" && n.kind == OPENXML_VALUE_KIND_TEXT) opt.first_footer = vt_text(tree, n);
            else if (k == "different_odd_even" && vt_node_bool(n, b)) { opt.has_diff_odd_even = true; opt.diff_odd_even = b; }
            else if (k == "different_first" && vt_node_bool(n, b)) { opt.has_diff_first = true; opt.diff_first = b; }
        }
    }
    if ((bits & (1u << 7)) && r.print_options) {
        const auto& tree = *r.print_options;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = vt_key(tree, n);
            bool b = false;
            if (!vt_node_bool(n, b)) return OPENXML_ERR_INVALID_ARGUMENT;
            if (k == "grid_lines") { opt.has_grid_lines = true; opt.grid_lines = b; }
            else if (k == "headings") { opt.has_headings = true; opt.headings = b; }
            else if (k == "horizontal_centered") { opt.has_horiz_centered = true; opt.horiz_centered = b; }
            else if (k == "vertical_centered") { opt.has_vert_centered = true; opt.vert_centered = b; }
        }
    }
    ox::Vec<uint32_t> rbreaks(doc.env.memory, Budget::staging);
    if ((bits & (1u << 8)) && r.row_page_breaks) {
        const auto& tree = *r.row_page_breaks;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            uint32_t v = 0;
            if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!rbreaks.push(v)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.row_page_breaks = {rbreaks.data(), rbreaks.size()};
    }
    ox::Vec<uint32_t> cbreaks(doc.env.memory, Budget::staging);
    if ((bits & (1u << 9)) && r.col_page_breaks) {
        const auto& tree = *r.col_page_breaks;
        if (tree.nodes.len == 0 || item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) {
            return OPENXML_ERR_INVALID_ARGUMENT;
        }
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            uint32_t v = 0;
            if (!vt_node_u32(n, v)) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!cbreaks.push(v)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.col_page_breaks = {cbreaks.data(), cbreaks.size()};
    }
    if (bits & (1u << 10)) { opt.has_scale = true; opt.scale = r.scale; }
    if (bits & (1u << 11)) { opt.has_fit_width = true; opt.fit_width = r.fit_to_width_pages; }
    if (bits & (1u << 12)) { opt.has_fit_height = true; opt.fit_height = r.fit_to_height_pages; }
    if (bits & (1u << 13)) { opt.has_first_page = true; opt.first_page = r.first_page_number; }
    if (bits & (1u << 14)) { opt.has_black_and_white = true; opt.black_and_white = (r.black_and_white == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 15)) { opt.has_draft = true; opt.draft = (r.draft == OPENXML_TRIBOOL_YES); }
    if (bits & (1u << 16)) { opt.clear_page_breaks = (r.clear_page_breaks == OPENXML_TRIBOOL_YES); }
    auto result = doc.configure_sheet_print(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_manage_notes(openxml_doc_t& doc, const openxml_cmd_sheet_manage_notes_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetManageNotesOptions opt{};
    if (bits & (1u << 1)) opt.cell = text(r.cell);
    if (bits & (1u << 2)) opt.author = text(r.author);
    if (bits & (1u << 3)) opt.text = text(r.text);
    if (bits & (1u << 4)) opt.action = r.action;
    if (bits & (1u << 5)) { opt.has_visible = true; opt.visible = (r.visible == OPENXML_TRIBOOL_YES); }
    auto result = doc.manage_sheet_notes(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_manage_threaded_comments(openxml_doc_t& doc, const openxml_cmd_sheet_manage_threaded_comments_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetManageThreadedCommentsOptions opt{};
    if (bits & (1u << 1)) opt.cell = text(r.cell);
    if (bits & (1u << 2)) opt.comment_id = text(r.comment_id);
    if (bits & (1u << 3)) opt.parent_comment_id = text(r.parent_comment_id);
    if (bits & (1u << 4)) opt.author = text(r.author);
    if (bits & (1u << 5)) opt.text = text(r.text);
    if (bits & (1u << 6)) opt.timestamp_utc = text(r.timestamp_utc);
    if (bits & (1u << 7)) opt.action = r.action;
    if (bits & (1u << 8)) { opt.has_done = true; opt.done = (r.done == OPENXML_TRIBOOL_YES); }
    auto result = doc.manage_sheet_threaded_comments(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_add_chart(openxml_doc_t& doc, const openxml_cmd_sheet_add_chart_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetAddChartOptions opt{};
    if (bits & (1u << 1)) opt.chart_type = text(r.chart_type);
    if (bits & (1u << 2)) opt.secondary_chart_type = text(r.secondary_chart_type);
    if ((bits & (1u << 3)) && r.anchor) {
        if (auto e = parse_drawing_anchor(*r.anchor, opt.anchor)) return e;
    }
    if (bits & (1u << 4)) opt.title = text(r.title);
    if (bits & (1u << 5)) opt.legend = text(r.legend);
    if (!r.series) return OPENXML_ERR_INVALID_ARGUMENT;
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<Text> cat_pool(doc.env.memory, Budget::staging);
    ox::Vec<double> val_pool(doc.env.memory, Budget::staging);
    ox::Vec<Text> sec_cat_pool(doc.env.memory, Budget::staging);
    ox::Vec<double> sec_val_pool(doc.env.memory, Budget::staging);
    ox::Vec<ox::SheetChartSeriesSpec> primary(doc.env.memory, Budget::staging);
    if (auto e = parse_chart_series_list(doc.env, *r.series, arena, primary, cat_pool, val_pool)) return e;
    opt.series = {primary.data(), primary.size()};
    ox::Vec<ox::SheetChartSeriesSpec> secondary(doc.env.memory, Budget::staging);
    if ((bits & (1u << 6)) && r.secondary_series) {
        if (auto e = parse_chart_series_list(doc.env, *r.secondary_series, arena, secondary, sec_cat_pool, sec_val_pool)) return e;
        opt.secondary_series = {secondary.data(), secondary.size()};
    }
    if ((bits & (1u << 7)) && r.data_labels) {
        opt.has_data_labels = true;
        if (auto e = parse_chart_data_labels(*r.data_labels, opt.dl_show_val, opt.dl_show_cat,
                                             opt.dl_show_ser, opt.dl_show_pct)) return e;
    }
    if ((bits & (1u << 8)) && r.value_axis) {
        if (auto e = parse_chart_axis(*r.value_axis, opt.value_axis)) return e;
    }
    if ((bits & (1u << 9)) && r.category_axis) {
        if (auto e = parse_chart_axis(*r.category_axis, opt.category_axis)) return e;
    }
    if ((bits & (1u << 10)) && r.secondary_value_axis) {
        if (auto e = parse_chart_axis(*r.secondary_value_axis, opt.secondary_value_axis)) return e;
    }
    auto result = doc.add_sheet_chart(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_update_chart_data(openxml_doc_t& doc, const openxml_cmd_sheet_update_chart_data_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetUpdateChartOptions opt{};
    if (bits & (1u << 1)) { opt.has_chart_type = true; opt.chart_type = text(r.chart_type); }
    if (bits & (1u << 2)) { opt.has_secondary_chart_type = true; opt.secondary_chart_type = text(r.secondary_chart_type); }
    if (bits & (1u << 3)) { opt.has_title = true; opt.title = text(r.title); }
    if (bits & (1u << 4)) { opt.has_legend = true; opt.legend = text(r.legend); }

    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<Text> cats(doc.env.memory, Budget::staging);
    if (bits & (1u << 5)) {
        opt.has_categories = true;
        for (uint32_t i = 0; i < r.categories.len; ++i) {
            if (!cats.push(text(item<openxml_str_t>(r.categories, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        opt.categories = {cats.data(), cats.size()};
    }
    ox::Vec<Text> cat_pool(doc.env.memory, Budget::staging);
    ox::Vec<double> val_pool(doc.env.memory, Budget::staging);
    ox::Vec<Text> sec_cat_pool(doc.env.memory, Budget::staging);
    ox::Vec<double> sec_val_pool(doc.env.memory, Budget::staging);
    ox::Vec<ox::SheetChartSeriesSpec> primary(doc.env.memory, Budget::staging);
    if ((bits & (1u << 6)) && r.series) {
        opt.has_series = true;
        if (auto e = parse_chart_series_list(doc.env, *r.series, arena, primary, cat_pool, val_pool)) return e;
        opt.series = {primary.data(), primary.size()};
    }
    ox::Vec<ox::SheetChartSeriesSpec> secondary(doc.env.memory, Budget::staging);
    if ((bits & (1u << 7)) && r.secondary_series) {
        opt.has_secondary_series = true;
        if (auto e = parse_chart_series_list(doc.env, *r.secondary_series, arena, secondary, sec_cat_pool, sec_val_pool)) return e;
        opt.secondary_series = {secondary.data(), secondary.size()};
    }
    if ((bits & (1u << 8)) && r.data_labels) {
        opt.has_data_labels = true;
        if (auto e = parse_chart_data_labels(*r.data_labels, opt.dl_show_val, opt.dl_show_cat,
                                             opt.dl_show_ser, opt.dl_show_pct)) return e;
    }
    if ((bits & (1u << 9)) && r.value_axis) {
        opt.has_value_axis = true;
        if (auto e = parse_chart_axis(*r.value_axis, opt.value_axis)) return e;
    }
    if ((bits & (1u << 10)) && r.category_axis) {
        opt.has_category_axis = true;
        if (auto e = parse_chart_axis(*r.category_axis, opt.category_axis)) return e;
    }
    if ((bits & (1u << 11)) && r.secondary_value_axis) {
        opt.has_secondary_value_axis = true;
        if (auto e = parse_chart_axis(*r.secondary_value_axis, opt.secondary_value_axis)) return e;
    }
    auto result = doc.update_sheet_chart_data(doc.active_writer, sheet_name(r), text(r.chart_locator), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_add_image(openxml_doc_t& doc, const openxml_cmd_sheet_add_image_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SheetAddImageOptions opt{};
    opt.source_resource = text(r.source_resource);
    if (bits & (1u << 1)) opt.fallback_source_resource = text(r.fallback_source_resource);
    if (bits & (1u << 2)) opt.svg_source_resource = text(r.svg_source_resource);
    if ((bits & (1u << 3)) && r.anchor) {
        if (auto e = parse_drawing_anchor(*r.anchor, opt.anchor)) return e;
    }
    if (bits & (1u << 4)) opt.name = text(r.name);
    if (bits & (1u << 5)) opt.alt_text = text(r.alt_text);
    auto result = doc.add_sheet_image(doc.active_writer, sheet_name(r), opt);
    if (!result) return status(result.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *result, 0};
    return OPENXML_OK;
}

int sheet_review_media_extract_images(const openxml_view_t* view, const openxml_cmd_sheet_extract_images_t* req,
                                             openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const auto bits = req->present_bits[0];
    const Text image_id = (bits & (1u << 0)) ? text(req->image_id) : Text{};
    const uint8_t action = (bits & (1u << 1)) ? req->action : 0u;
    ox::SheetExtractImagesResult res(env);
    if (auto e = status(doc.extract_sheet_images(image_id, action, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.images.size()));
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "images");
    for (std::size_t i = 0; i < res.images.size() && tree.ok; ++i) {
        const auto& img = res.images[i];
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(obj, "id", img.id);
        tree.add_text(obj, "uri", img.uri);
        tree.add_text(obj, "mime_type", img.mime_type);
        tree.add_int(obj, "size_bytes", static_cast<int64_t>(img.size_bytes));
        tree.add_text(obj, "sha256", img.sha256);
        if (!img.base64.empty()) tree.add_text(obj, "base64", img.base64);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

static void emit_sheet_chart_entry(ValueTreeBuilder& tree, uint32_t obj,
                                   const ox::SheetChartInspectEntry& ch,
                                   const ox::SheetInspectChartResult& res) noexcept {
    tree.add_text(obj, "name", ch.name);
    tree.add_text(obj, "chart_uri", ch.chart_uri);
    tree.add_text(obj, "drawing_uri", ch.drawing_uri);
    tree.add_int(obj, "shape_id", static_cast<int64_t>(ch.shape_id));
    tree.add_text(obj, "chart_type", ch.chart_type);
    if (!ch.secondary_chart_type.empty()) tree.add_text(obj, "secondary_chart_type", ch.secondary_chart_type);
    if (!ch.title.empty()) tree.add_text(obj, "title", ch.title);
    tree.add_text(obj, "legend", ch.legend);
    tree.add_bool(obj, "show_value_labels", ch.dl_show_val);

    if (ch.has_data_labels) {
        const uint32_t dl = tree.add_node(obj, OPENXML_VALUE_KIND_OBJECT, "data_labels");
        tree.add_bool(dl, "show_val", ch.dl_show_val);
        tree.add_bool(dl, "show_cat", ch.dl_show_cat);
        tree.add_bool(dl, "show_ser", ch.dl_show_ser);
        tree.add_bool(dl, "show_pct", ch.dl_show_pct);
    }
    auto emit_axis = [&](Text key, const ox::SheetChartAxisSpec& ax) {
        if (!ax.present) return;
        const uint32_t ao = tree.add_node(obj, OPENXML_VALUE_KIND_OBJECT, key);
        if (!ax.title.empty()) tree.add_text(ao, "title", ax.title);
        if (ax.has_min) tree.add_double(ao, "min", ax.min_val);
        if (ax.has_max) tree.add_double(ao, "max", ax.max_val);
    };
    emit_axis("category_axis", ch.category_axis);
    emit_axis("value_axis", ch.value_axis);
    emit_axis("secondary_value_axis", ch.secondary_value_axis);

    if (ch.series_count > 0 && res.series[ch.first_series].category_count > 0) {
        const auto& s0 = res.series[ch.first_series];
        const uint32_t ca = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, "categories");
        for (uint32_t k = 0; k < s0.category_count && tree.ok; ++k) {
            tree.add_text(ca, {}, res.categories[s0.first_category + k]);
        }
    }
    auto emit_series_arr = [&](Text key, uint32_t first, uint32_t count) {
        const uint32_t sa = tree.add_node(obj, OPENXML_VALUE_KIND_ARRAY, key);
        for (uint32_t i = 0; i < count && tree.ok; ++i) {
            const auto& s = res.series[first + i];
            const uint32_t so = tree.add_node(sa, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(so, "name", s.name);
            if (!s.categories_formula.empty()) tree.add_text(so, "categories_formula", s.categories_formula);
            if (!s.values_formula.empty()) tree.add_text(so, "values_formula", s.values_formula);
            const uint32_t ca = tree.add_node(so, OPENXML_VALUE_KIND_ARRAY, "categories");
            for (uint32_t k = 0; k < s.category_count && tree.ok; ++k) {
                tree.add_text(ca, {}, res.categories[s.first_category + k]);
            }
            const uint32_t va = tree.add_node(so, OPENXML_VALUE_KIND_ARRAY, "values");
            for (uint32_t k = 0; k < s.value_count && tree.ok; ++k) {
                tree.add_double(va, {}, res.values[s.first_value + k]);
            }
        }
    };
    emit_series_arr("series", ch.first_series, ch.series_count);
    if (ch.secondary_series_count > 0) {
        emit_series_arr("secondary_series", ch.first_secondary_series, ch.secondary_series_count);
    }
}

int sheet_review_media_inspect_chart(const openxml_view_t* view, const openxml_cmd_sheet_inspect_chart_t* req,
                                            openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const auto bits = req->present_bits[0];
    const Text sheet_loc = (bits & (1u << 0)) ? text(req->sheet_locator) : Text{};
    const Text chart_loc = (bits & (1u << 1)) ? text(req->chart_locator) : Text{};
    ox::SheetInspectChartResult res(env);
    if (auto e = status(doc.inspect_sheet_chart(sheet_loc, chart_loc, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "sheet", res.sheet_name);
    tree.add_int(root, "chart_count", static_cast<int64_t>(res.charts.size()));
    if (res.charts.size() > 0) {
        emit_sheet_chart_entry(tree, root, res.charts[0], res);
    }
    const uint32_t arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "charts");
    for (std::size_t i = 0; i < res.charts.size() && tree.ok; ++i) {
        const uint32_t obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        emit_sheet_chart_entry(tree, obj, res.charts[i], res);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

} // namespace ox::abi::cmd

#endif
