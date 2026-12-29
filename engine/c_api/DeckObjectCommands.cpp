/**
 * @file DeckObjectCommands.cpp
 * @brief Table, media, chart, animation and review edit handlers.
 */

#include "DeckCommandSupport.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_DECK

namespace ox::abi::cmd {

static bool parse_deck_table_rows_tree(ox::Environment& env, const openxml_value_tree_t& tree,
                                       ox::SlabArena& arena,
                                       ox::Vec<ox::DeckTableRowValues>& out_rows,
                                       ox::Vec<Text>& out_cells) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_ARRAY) return false;
    struct Range { uint32_t first, count; };
    ox::Vec<Range> ranges(env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& rn = item<openxml_value_node_t>(tree.nodes, i);
        if (rn.parent_idx != 0) continue;
        if (rn.kind != OPENXML_VALUE_KIND_ARRAY) return false;
        Range rg{static_cast<uint32_t>(out_cells.size()), 0};
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            const auto& cn = item<openxml_value_node_t>(tree.nodes, j);
            if (cn.parent_idx != i) continue;
            Text val{};
            if (cn.kind == OPENXML_VALUE_KIND_TEXT) val = vt_text(tree, cn);
            else if (cn.kind == OPENXML_VALUE_KIND_INTEGER) {
                char buf[32];
                auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), cn.integer_value);
                if (ec != std::errc{}) return false;
                if (keep_arena_text(arena, Text{buf, static_cast<std::size_t>(end - buf)}, val) != OPENXML_OK) return false;
            } else if (cn.kind == OPENXML_VALUE_KIND_NUMBER) {
                char buf[64]{};
                int n = std::snprintf(buf, sizeof(buf), "%.15g", cn.number_value);
                if (keep_arena_text(arena, Text{buf, static_cast<std::size_t>(n > 0 ? n : 1)}, val) != OPENXML_OK) return false;
            } else if (cn.kind == OPENXML_VALUE_KIND_BOOL) {
                val = cn.integer_value ? "true" : "false";
            } else if (cn.kind == OPENXML_VALUE_KIND_NIL) {
                val = {};
            } else return false;
            if (!out_cells.push(val)) return false;
            ++rg.count;
        }
        if (!out_rows.push({}) || !ranges.push(rg)) return false;
    }
    for (std::size_t i = 0; i < out_rows.size(); ++i) {
        if (ranges[i].count > 0) out_rows[i].cells = {out_cells.data() + ranges[i].first, ranges[i].count};
    }
    return true;
}

static bool parse_deck_chart_series_tree(ox::Environment& env, const openxml_value_tree_t& tree,
                                         ox::Vec<ox::DeckChartSeriesSpec>& out_series,
                                         ox::Vec<double>& out_vals) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_ARRAY) return false;
    struct Range { uint32_t first, count; };
    ox::Vec<Range> ranges(env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& sn = item<openxml_value_node_t>(tree.nodes, i);
        if (sn.parent_idx != 0) continue;
        if (sn.kind != OPENXML_VALUE_KIND_OBJECT) return false;
        ox::DeckChartSeriesSpec s{};
        Range rg{static_cast<uint32_t>(out_vals.size()), 0};
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            const auto& c = item<openxml_value_node_t>(tree.nodes, j);
            if (c.parent_idx != i) continue;
            Text k = vt_key(tree, c);
            if (k == "name" && c.kind == OPENXML_VALUE_KIND_TEXT) s.name = vt_text(tree, c);
            else if (k == "color" && c.kind == OPENXML_VALUE_KIND_TEXT) s.color = vt_text(tree, c);
            else if (k == "values" && c.kind == OPENXML_VALUE_KIND_ARRAY) {
                for (uint32_t vi = j + 1; vi < tree.nodes.len; ++vi) {
                    const auto& vn = item<openxml_value_node_t>(tree.nodes, vi);
                    if (vn.parent_idx != j) continue;
                    double dv = 0;
                    if (!vt_node_to_number(vn, dv)) return false;
                    if (!out_vals.push(dv)) return false;
                    ++rg.count;
                }
            }
        }
        if (!out_series.push(s) || !ranges.push(rg)) return false;
    }
    for (std::size_t i = 0; i < out_series.size(); ++i) {
        if (ranges[i].count > 0) out_series[i].values = {out_vals.data() + ranges[i].first, ranges[i].count};
    }
    return true;
}

static void parse_deck_chart_axis_tree(const openxml_value_tree_t& tree, ox::DeckChartAxisSpec& out) noexcept {
    if (!tree.nodes.len) return;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return;
    out.present = true;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        Text k = vt_key(tree, n);
        if (k == "title" && n.kind == OPENXML_VALUE_KIND_TEXT) out.title = vt_text(tree, n);
        else if (k == "number_format" && n.kind == OPENXML_VALUE_KIND_TEXT) out.number_format = vt_text(tree, n);
        else if (k == "min") { if (vt_node_to_number(n, out.min_val)) out.has_min = true; }
        else if (k == "max") { if (vt_node_to_number(n, out.max_val)) out.has_max = true; }
    }
}

static void parse_deck_chart_dl_tree(const openxml_value_tree_t& tree, ox::DeckChartDataLabelsSpec& out) noexcept {
    if (!tree.nodes.len) return;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return;
    out.present = true;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        if (n.kind != OPENXML_VALUE_KIND_BOOL) continue;
        Text k = vt_key(tree, n);
        if (k == "show_value") out.show_value = (n.integer_value != 0);
        else if (k == "show_category_name") out.show_category_name = (n.integer_value != 0);
        else if (k == "show_series_name") out.show_series_name = (n.integer_value != 0);
        else if (k == "show_percent") out.show_percent = (n.integer_value != 0);
    }
}

static Text parse_deck_legend_tree(const openxml_value_tree_t& tree) noexcept {
    if (!tree.nodes.len) return {};
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind == OPENXML_VALUE_KIND_TEXT) return vt_text(tree, root);
    if (root.kind == OPENXML_VALUE_KIND_BOOL) return root.integer_value ? "right" : "none";
    if (root.kind == OPENXML_VALUE_KIND_OBJECT) {
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree.nodes, i);
            if (n.parent_idx != 0) continue;
            Text k = vt_key(tree, n);
            if ((k == "position" || k == "pos") && n.kind == OPENXML_VALUE_KIND_TEXT) return vt_text(tree, n);
        }
    }
    return "right";
}

int deck_tables_add_table(openxml_doc_t& doc, const openxml_cmd_deck_add_table_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckTableRowValues> rows(doc.env.memory, Budget::staging);
    ox::Vec<Text> cells(doc.env.memory, Budget::staging);
    if (!r.data || !parse_deck_table_rows_tree(doc.env, *r.data, arena, rows, cells))
        return OPENXML_ERR_INVALID_ARGUMENT;
    ox::DeckAddTableSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) parse_deck_bounds(r.bounds, spec.bounds);
    spec.rows = {rows.data(), rows.size()};
    if (bits & (UINT64_C(1) << 1)) spec.style_id = text(r.style);
    if (bits & (UINT64_C(1) << 2)) spec.header_row = (r.header_row != OPENXML_TRIBOOL_NO);
    auto res = doc.add_deck_table(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_update_table_cells(openxml_doc_t& doc, const openxml_cmd_deck_update_table_cells_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::DeckUpdateTableCellsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 4)) spec.start_row0 = r.start_row0;
    if (bits & (UINT64_C(1) << 5)) spec.start_col0 = r.start_col0;
    ox::Vec<ox::DeckTableRowValues> rows(doc.env.memory, Budget::staging);
    ox::Vec<Text> cells(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 0)) && r.data) {
        if (!parse_deck_table_rows_tree(doc.env, *r.data, arena, rows, cells))
            return OPENXML_ERR_INVALID_ARGUMENT;
        spec.rows = {rows.data(), rows.size()};
    }
    ox::Vec<int64_t> cw(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 1)) {
        for (uint32_t i = 0; i < r.col_widths_emu.len; ++i)
            if (!cw.push(item<int64_t>(r.col_widths_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        spec.col_widths_emu = {cw.data(), cw.size()};
    }
    ox::Vec<int64_t> rh(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 2)) {
        for (uint32_t i = 0; i < r.row_heights_emu.len; ++i)
            if (!rh.push(item<int64_t>(r.row_heights_emu, i))) return OPENXML_ERR_BUDGET_EXCEEDED;
        spec.row_heights_emu = {rh.data(), rh.size()};
    }
    ox::Vec<ox::DeckTableCellStyleSpec> styles(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 3)) && r.cell_styles && r.cell_styles->nodes.len) {
        const auto& st = *r.cell_styles;
        for (uint32_t i = 1; i < st.nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(st.nodes, i);
            if (n.parent_idx != 0) continue;
            if (n.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
            ox::DeckTableCellStyleSpec cs{};
            for (uint32_t j = i + 1; j < st.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(st.nodes, j);
                if (c.parent_idx != i) continue;
                Text k = vt_key(st, c);
                if (k == "row" && c.kind == OPENXML_VALUE_KIND_INTEGER && c.integer_value >= 0) cs.row0 = static_cast<uint32_t>(c.integer_value);
                else if (k == "col" && c.kind == OPENXML_VALUE_KIND_INTEGER && c.integer_value >= 0) cs.col0 = static_cast<uint32_t>(c.integer_value);
                else if ((k == "fill" || k == "fill_color") && c.kind == OPENXML_VALUE_KIND_TEXT) { cs.has_fill_color = true; cs.fill_color = vt_text(st, c); }
                else if ((k == "color" || k == "text_color") && c.kind == OPENXML_VALUE_KIND_TEXT) { cs.has_text_color = true; cs.text_color = vt_text(st, c); }
                else if (k == "bold" && c.kind == OPENXML_VALUE_KIND_BOOL) { cs.has_bold = true; cs.bold = (c.integer_value != 0); }
                else if (k == "italic" && c.kind == OPENXML_VALUE_KIND_BOOL) { cs.has_italic = true; cs.italic = (c.integer_value != 0); }
                else if (k == "font" && c.kind == OPENXML_VALUE_KIND_TEXT) cs.font = vt_text(st, c);
                else if (k == "alignment" && c.kind == OPENXML_VALUE_KIND_TEXT) cs.alignment = vt_text(st, c);
                else if (k == "vertical_alignment" && c.kind == OPENXML_VALUE_KIND_TEXT) cs.vertical_alignment = vt_text(st, c);
                else if (k == "size_pt") { double pt = 0; if (vt_node_to_number(c, pt)) { cs.has_size_pt100 = true; cs.size_pt100 = static_cast<int32_t>(pt * 100.0); } }
            }
            if (!styles.push(cs)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.cell_styles = {styles.data(), styles.size()};
    }
    auto res = doc.update_deck_table_cells(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_merge_table_cells(openxml_doc_t& doc, const openxml_cmd_deck_merge_table_cells_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckMergeTableCellsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    spec.start_row0 = r.start_row0;
    spec.start_col0 = r.start_col0;
    if (bits & (UINT64_C(1) << 2)) { spec.has_end_row0 = true; spec.end_row0 = r.end_row0; }
    if (bits & (UINT64_C(1) << 3)) { spec.has_end_col0 = true; spec.end_col0 = r.end_col0; }
    if (bits & (UINT64_C(1) << 4)) { spec.has_row_span = true; spec.row_span = r.row_span; }
    if (bits & (UINT64_C(1) << 5)) { spec.has_col_span = true; spec.col_span = r.col_span; }
    auto res = doc.merge_deck_table_cells(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_insert_table_rows(openxml_doc_t& doc, const openxml_cmd_deck_insert_table_rows_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckTableRowValues> rows(doc.env.memory, Budget::staging);
    ox::Vec<Text> cells(doc.env.memory, Budget::staging);
    if (!r.rows || !parse_deck_table_rows_tree(doc.env, *r.rows, arena, rows, cells))
        return OPENXML_ERR_INVALID_ARGUMENT;
    ox::DeckInsertTableRowsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 1)) { spec.has_height_emu = true; spec.height_emu = r.height_emu; }
    if (bits & (UINT64_C(1) << 2)) spec.merge_policy = text(r.merge_policy);
    spec.index_row0 = r.index_row0;
    if (bits & (UINT64_C(1) << 4)) { spec.has_copy_style_from_row0 = true; spec.copy_style_from_row0 = r.copy_style_from_row0; }
    spec.rows = {rows.data(), rows.size()};
    auto res = doc.insert_deck_table_rows(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_delete_table_rows(openxml_doc_t& doc, const openxml_cmd_deck_delete_table_rows_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckDeleteTableRowsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 1)) spec.merge_policy = text(r.merge_policy);
    spec.index_row0 = r.index_row0;
    spec.count = (bits & (UINT64_C(1) << 3)) ? r.count : 1u;
    auto res = doc.delete_deck_table_rows(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_insert_table_columns(openxml_doc_t& doc, const openxml_cmd_deck_insert_table_columns_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckInsertTableColumnsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 1)) { spec.has_width_emu = true; spec.width_emu = r.width_emu; }
    ox::Vec<Text> vals(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 2)) && r.values && r.values->nodes.len) {
        for (uint32_t i = 1; i < r.values->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.values->nodes, i);
            if (n.parent_idx != 0) continue;
            if (!vals.push(n.kind == OPENXML_VALUE_KIND_TEXT ? vt_text(*r.values, n) : Text{}))
                return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.values = {vals.data(), vals.size()};
    }
    if (bits & (UINT64_C(1) << 3)) { spec.has_index_col0 = true; spec.index_col0 = r.index_col0; }
    spec.count = (bits & (UINT64_C(1) << 4)) ? r.count : 1u;
    auto res = doc.insert_deck_table_columns(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_tables_delete_table_columns(openxml_doc_t& doc, const openxml_cmd_deck_delete_table_columns_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckDeleteTableColumnsSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    spec.index_col0 = r.index_col0;
    spec.count = (bits & (UINT64_C(1) << 2)) ? r.count : 1u;
    auto res = doc.delete_deck_table_columns(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_add_image(openxml_doc_t& doc, const openxml_cmd_deck_add_image_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddImageSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.source_resource = text(r.source_resource);
    if (bits & (UINT64_C(1) << 0)) spec.fallback_source_resource = text(r.fallback_source_resource);
    if (bits & (UINT64_C(1) << 1)) spec.svg_source_resource = text(r.svg_source_resource);
    parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 2)) spec.name = text(r.name);
    if (bits & (UINT64_C(1) << 3)) spec.alt_text = text(r.alt_text);
    auto res = doc.add_deck_image(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_replace_image(openxml_doc_t& doc, const openxml_cmd_deck_replace_image_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckReplaceImageSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    spec.source_resource = text(r.source_resource);
    if (bits & (UINT64_C(1) << 0)) spec.fit = text(r.fit);
    auto res = doc.replace_deck_image(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_set_image_crop(openxml_doc_t& doc, const openxml_cmd_deck_set_image_crop_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetImageCropSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 1)) { spec.has_left = true; spec.left_pct100k = r.left_pct100k; }
    if (bits & (UINT64_C(1) << 2)) { spec.has_top = true; spec.top_pct100k = r.top_pct100k; }
    if (bits & (UINT64_C(1) << 3)) { spec.has_right = true; spec.right_pct100k = r.right_pct100k; }
    if (bits & (UINT64_C(1) << 4)) { spec.has_bottom = true; spec.bottom_pct100k = r.bottom_pct100k; }
    auto res = doc.set_deck_image_crop(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_add_ole_object(openxml_doc_t& doc, const openxml_cmd_deck_add_ole_object_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddOleObjectSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) {
        if (r.data.elem_stride != 1) return OPENXML_ERR_INVALID_ARGUMENT;
        spec.has_data = true;
        spec.data = {static_cast<const std::byte*>(r.data.ptr), r.data.len};
    }
    if (bits & (UINT64_C(1) << 1)) { spec.has_path = true; spec.path = text(r.path); }
    if (bits & (UINT64_C(1) << 2)) spec.name = text(r.name);
    if (bits & (UINT64_C(1) << 3)) spec.prog_id = text(r.prog_id);
    if (bits & (UINT64_C(1) << 4)) spec.extension = text(r.extension);
    if (bits & (UINT64_C(1) << 5)) spec.content_type = text(r.content_type);
    if (bits & (UINT64_C(1) << 6)) parse_deck_bounds(r.bounds, spec.bounds);
    if ((bits & (UINT64_C(1) << 7)) && r.icon_source && r.icon_source->nodes.len) {
        for (uint32_t i = 1; i < r.icon_source->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.icon_source->nodes, i);
            if (n.parent_idx != 0) continue;
            Text k = vt_key(*r.icon_source, n);
            if ((k == "path" || k == "source" || k == "resource_id") && n.kind == OPENXML_VALUE_KIND_TEXT)
                spec.icon_source_resource = vt_text(*r.icon_source, n);
        }
    }
    if (bits & (UINT64_C(1) << 8)) spec.show_as_icon = (r.show_as_icon != OPENXML_TRIBOOL_NO);
    ox::Blob captured;
    auto res = doc.add_deck_ole_object(doc.active_writer, spec, doc.cancel,
                                       (doc.log && doc.log->enabled && spec.has_path) ? &captured : nullptr);
    if (!res) return status(res.error());
    if (doc.log && doc.log->enabled && spec.has_path && !captured.bytes().empty())
        doc.last_captured_blob = std::move(captured);
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_add_chart(openxml_doc_t& doc, const openxml_cmd_deck_add_chart_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::Vec<Text> cats(doc.env.memory, Budget::staging);
    for (uint32_t i = 0; i < r.categories.len; ++i) {
        if (!cats.push(text(item<openxml_str_t>(r.categories, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    ox::Vec<ox::DeckChartSeriesSpec> series(doc.env.memory, Budget::staging);
    ox::Vec<double> vals(doc.env.memory, Budget::staging);
    if (!r.series || !parse_deck_chart_series_tree(doc.env, *r.series, series, vals))
        return OPENXML_ERR_INVALID_ARGUMENT;
    ox::DeckAddChartSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    parse_deck_bounds(r.bounds, spec.bounds);
    spec.chart_type = text(r.chart_type);
    spec.categories = {cats.data(), cats.size()};
    spec.series = {series.data(), series.size()};
    if (bits & (UINT64_C(1) << 0)) { spec.has_title = true; spec.title = text(r.title); }
    if ((bits & (UINT64_C(1) << 1)) && r.legend) spec.legend = parse_deck_legend_tree(*r.legend);
    if ((bits & (UINT64_C(1) << 2)) && r.data_labels) parse_deck_chart_dl_tree(*r.data_labels, spec.data_labels);
    if ((bits & (UINT64_C(1) << 3)) && r.value_axis) parse_deck_chart_axis_tree(*r.value_axis, spec.value_axis);
    if ((bits & (UINT64_C(1) << 4)) && r.category_axis) parse_deck_chart_axis_tree(*r.category_axis, spec.category_axis);
    if (bits & (UINT64_C(1) << 5)) { spec.has_title_overlay = true; spec.title_overlay = (r.title_overlay == OPENXML_TRIBOOL_YES); }
    auto res = doc.add_deck_chart(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_update_chart_data(openxml_doc_t& doc, const openxml_cmd_deck_update_chart_data_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckUpdateChartDataSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    ox::Vec<Text> cats(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 0)) {
        for (uint32_t i = 0; i < r.categories.len; ++i) {
            if (!cats.push(text(item<openxml_str_t>(r.categories, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.has_categories = true;
        spec.categories = {cats.data(), cats.size()};
    }
    ox::Vec<ox::DeckChartSeriesSpec> series(doc.env.memory, Budget::staging);
    ox::Vec<double> vals(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 1)) && r.series) {
        if (!parse_deck_chart_series_tree(doc.env, *r.series, series, vals))
            return OPENXML_ERR_INVALID_ARGUMENT;
        spec.has_series = true;
        spec.series = {series.data(), series.size()};
    }
    if (bits & (UINT64_C(1) << 2)) { spec.has_title = true; spec.title = text(r.title); }
    if ((bits & (UINT64_C(1) << 3)) && r.legend) { spec.has_legend = true; spec.legend = parse_deck_legend_tree(*r.legend); }
    if ((bits & (UINT64_C(1) << 4)) && r.data_labels) parse_deck_chart_dl_tree(*r.data_labels, spec.data_labels);
    if ((bits & (UINT64_C(1) << 5)) && r.value_axis) parse_deck_chart_axis_tree(*r.value_axis, spec.value_axis);
    if ((bits & (UINT64_C(1) << 6)) && r.category_axis) parse_deck_chart_axis_tree(*r.category_axis, spec.category_axis);
    if (bits & (UINT64_C(1) << 7)) { spec.has_title_overlay = true; spec.title_overlay = (r.title_overlay == OPENXML_TRIBOOL_YES); }
    auto res = doc.update_deck_chart_data(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_edit_smartart(openxml_doc_t& doc, const openxml_cmd_deck_edit_smart_art_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckEditSmartArtSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.action = r.action;
    if (bits & (UINT64_C(1) << 0)) spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 1)) spec.node_id = text(r.node_id);
    if (bits & (UINT64_C(1) << 2)) spec.parent_id = text(r.parent_id);
    if (bits & (UINT64_C(1) << 3)) { spec.has_text = true; spec.text = text(r.text); }
    if (bits & (UINT64_C(1) << 4)) spec.fill_color = text(r.fill_hex);
    if (bits & (UINT64_C(1) << 5)) spec.line_color = text(r.line_hex);
    if (bits & (UINT64_C(1) << 6)) spec.text_color = text(r.text_hex);
    if (bits & (UINT64_C(1) << 7)) spec.layout_kind = text(r.layout_kind);
    if ((bits & (UINT64_C(1) << 8)) && r.bounds) parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 9)) { spec.has_insert_index = true; spec.insert_index = r.insert_index; }
    if (bits & (UINT64_C(1) << 11)) spec.delete_subtree = (r.delete_subtree == OPENXML_TRIBOOL_YES);
    auto res = doc.edit_deck_smartart(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_media_charts_add_av_media(openxml_doc_t& doc, const openxml_cmd_deck_add_av_media_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddAvMediaSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.media_kind = r.media_kind;
    if (bits & (UINT64_C(1) << 0)) {
        if (r.data.elem_stride != 1) return OPENXML_ERR_INVALID_ARGUMENT;
        spec.has_data = true;
        spec.data = {static_cast<const std::byte*>(r.data.ptr), r.data.len};
    }
    if (bits & (UINT64_C(1) << 1)) { spec.has_path = true; spec.path = text(r.path); }
    if (bits & (UINT64_C(1) << 2)) spec.poster_source_resource = text(r.poster_source_resource);
    if (bits & (UINT64_C(1) << 3)) spec.extension = text(r.extension);
    if (bits & (UINT64_C(1) << 4)) spec.content_type = text(r.content_type);
    if (bits & (UINT64_C(1) << 5)) spec.name = text(r.name);
    if (bits & (UINT64_C(1) << 6)) spec.alt_text = text(r.alt_text);
    if ((bits & (UINT64_C(1) << 7)) && r.bounds) parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 8)) { spec.has_volume_pct100k = true; spec.volume_pct100k = r.volume_pct100k; }
    if (bits & (UINT64_C(1) << 10)) spec.auto_play = (r.auto_play == OPENXML_TRIBOOL_YES);
    if (bits & (UINT64_C(1) << 11)) spec.loop = (r.loop == OPENXML_TRIBOOL_YES);
    if (bits & (UINT64_C(1) << 12)) spec.muted = (r.muted == OPENXML_TRIBOOL_YES);
    if (bits & (UINT64_C(1) << 13)) spec.full_screen = (r.full_screen == OPENXML_TRIBOOL_YES);
    if (bits & (UINT64_C(1) << 14)) spec.show_when_stopped = (r.show_when_stopped != OPENXML_TRIBOOL_NO);
    ox::Blob captured;
    const bool capture = doc.log && doc.log->enabled && spec.has_path;
    auto res = doc.add_deck_av_media(doc.active_writer, spec, doc.cancel, capture ? &captured : nullptr);
    if (!res) return status(res.error());
    if (capture && !captured.bytes().empty())
        doc.last_captured_blob = std::move(captured);
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_review_delivery_manage_slide_notes(openxml_doc_t& doc, const openxml_cmd_deck_manage_slide_notes_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    const bool has_text = (bits & (UINT64_C(1) << 0)) != 0;
    const uint8_t action = (bits & (UINT64_C(1) << 1)) ? r.action : 0u;
    auto res = doc.manage_deck_slide_notes(doc.active_writer, text(r.slide_locator), action, has_text, text(r.text), doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_review_delivery_set_transition(openxml_doc_t& doc, const openxml_cmd_deck_set_transition_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetTransitionSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 0)) spec.speed = text(r.speed);
    if (bits & (UINT64_C(1) << 1)) spec.direction = text(r.direction);
    if (bits & (UINT64_C(1) << 2)) { spec.has_duration_ms = true; spec.duration_ms = r.duration_ms; }
    auto res = doc.set_deck_transition(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_review_delivery_add_animation(openxml_doc_t& doc, const openxml_cmd_deck_add_animation_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddAnimationSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.category = text(r.category);
    if (bits & (UINT64_C(1) << 1)) spec.effect = text(r.effect);
    if (bits & (UINT64_C(1) << 2)) spec.trigger = text(r.trigger);
    if (bits & (UINT64_C(1) << 3)) { spec.has_duration_ms = true; spec.duration_ms = r.duration_ms; }
    auto res = doc.add_deck_animation(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_review_delivery_manage_comments(openxml_doc_t& doc, const openxml_cmd_deck_manage_comments_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckManageCommentsSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) spec.text = text(r.text);
    if (bits & (UINT64_C(1) << 1)) spec.author = text(r.author);
    if (bits & (UINT64_C(1) << 2)) spec.initials = text(r.initials);
    if (bits & (UINT64_C(1) << 3)) spec.timestamp_utc = text(r.timestamp_utc);
    if (bits & (UINT64_C(1) << 4)) spec.parent_comment_id = text(r.parent_comment_id);
    if (bits & (UINT64_C(1) << 5)) spec.comment_id = text(r.comment_id);
    if (bits & (UINT64_C(1) << 6)) { spec.has_x = true; spec.x = r.x; }
    if (bits & (UINT64_C(1) << 7)) { spec.has_y = true; spec.y = r.y; }
    spec.action = (bits & (UINT64_C(1) << 8)) ? r.action : 0u;
    auto res = doc.manage_deck_comments(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_review_delivery_remove_animation(openxml_doc_t& doc, const openxml_cmd_deck_remove_animation_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckRemoveAnimationSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) { spec.has_shape_locator = true; spec.shape_locator = text(r.shape_locator); }
    if (bits & (UINT64_C(1) << 1)) { spec.has_node_id = true; spec.node_id = r.node_id; }
    if (bits & (UINT64_C(1) << 2)) spec.clear_all = (r.clear_all == OPENXML_TRIBOOL_YES);
    if (bits & (UINT64_C(1) << 3)) spec.remove_transition = (r.remove_transition == OPENXML_TRIBOOL_YES);
    auto res = doc.remove_deck_animation(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

} // namespace ox::abi::cmd

#endif
