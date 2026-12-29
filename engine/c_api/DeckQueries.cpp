/**
 * @file DeckQueries.cpp
 * @brief Presentation layout, object and slide query handlers and result projection.
 */

#include "DeckCommands.hpp"
#include "ox/DeckTypes.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_DECK

namespace ox::abi::cmd {

namespace {
void write_deck_rect(ValueTreeBuilder& tree, uint32_t parent, const ox::DeckSlideRect& rc) noexcept {
    const uint32_t obj = tree.add_node(parent, OPENXML_VALUE_KIND_OBJECT, "bounds");
    tree.add_int(obj, "x_emu", rc.x_emu);
    tree.add_int(obj, "y_emu", rc.y_emu);
    tree.add_int(obj, "w_emu", rc.w_emu);
    tree.add_int(obj, "h_emu", rc.h_emu);
}

void write_deck_fill(ValueTreeBuilder& tree, uint32_t parent, Text key, const ox::DeckFillInfo& f) noexcept {
    const uint32_t obj = tree.add_node(parent, OPENXML_VALUE_KIND_OBJECT, key);
    tree.add_text(obj, "kind", f.kind.empty() ? Text("none") : f.kind);
    if (!f.color.empty()) tree.add_text(obj, "color", f.color);
    if (f.has_alpha_pct100k) tree.add_int(obj, "alpha_pct100k", f.alpha_pct100k);
    if (!f.start_color.empty()) tree.add_text(obj, "start", f.start_color);
    if (!f.end_color.empty()) tree.add_text(obj, "end", f.end_color);
    if (f.has_angle_deg) tree.add_double(obj, "angle_deg", f.angle_deg);
    if (!f.source.empty()) {
        tree.add_bool(obj, "inherited", f.inherited);
        tree.add_text(obj, "source", f.source);
    }
}

void write_deck_layouts_array(ValueTreeBuilder& tree, uint32_t parent, Text key,
                              const ox::Vec<ox::DeckLayoutInfo>& layouts,
                              const ox::Vec<ox::DeckPlaceholderInfo>& placeholders,
                              bool include_placeholders) noexcept {
    const uint32_t arr = tree.add_node(parent, OPENXML_VALUE_KIND_ARRAY, key);
    for (std::size_t i = 0; i < layouts.size() && tree.ok; ++i) {
        const auto& l = layouts[i];
        const uint32_t lo = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(lo, "master_index", l.master_index);
        tree.add_int(lo, "layout_index", l.layout_index);
        if (l.has_layout_id) tree.add_int(lo, "layout_id", l.layout_id);
        tree.add_text(lo, "uri", l.uri);
        tree.add_text(lo, "name", l.name);
        tree.add_text(lo, "kind", l.kind);
        if (include_placeholders) {
            const uint32_t phs = tree.add_node(lo, OPENXML_VALUE_KIND_ARRAY, "placeholders");
            for (uint32_t p = 0; p < l.placeholder_count && tree.ok; ++p) {
                const auto& ph = placeholders[l.first_placeholder + p];
                const uint32_t po = tree.add_node(phs, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_text(po, "role", ph.role);
                if (ph.has_idx) tree.add_int(po, "idx", ph.idx);
                if (!ph.name.empty()) tree.add_text(po, "name", ph.name);
                if (ph.bounds.present) write_deck_rect(tree, po, ph.bounds);
            }
        }
    }
}
} // namespace

int deck_slides_list_layouts(const openxml_view_t* view, const openxml_cmd_deck_list_layouts_t*,
                                    openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckLayoutsResult res(env);
    if (auto e = status(doc.list_deck_layouts(res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.layouts.size()));
    write_deck_layouts_array(tree, root, "layouts", res.layouts, res.placeholders, true);
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_slides_inspect_theme(const openxml_view_t* view, const openxml_cmd_deck_inspect_theme_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const bool inc_ph = !(bits & (UINT64_C(1) << 0)) || req->include_placeholders != OPENXML_TRIBOOL_NO;
    const bool inc_ts = !(bits & (UINT64_C(1) << 1)) || req->include_text_styles != OPENXML_TRIBOOL_NO;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckThemeInspectResult res(env);
    if (auto e = status(doc.inspect_deck_theme(inc_ph, inc_ts, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    const uint32_t ssz = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "slide_size");
    tree.add_int(ssz, "width_emu", res.slide_width_emu);
    tree.add_int(ssz, "height_emu", res.slide_height_emu);
    const uint32_t th = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "theme");
    tree.add_text(th, "name", res.theme_name);
    tree.add_text(th, "uri", res.theme_uri);
    tree.add_text(th, "major_font", res.major_font);
    tree.add_text(th, "minor_font", res.minor_font);
    const uint32_t cols = tree.add_node(th, OPENXML_VALUE_KIND_OBJECT, "colors");
    for (std::size_t i = 0; i < res.theme_colors.size() && tree.ok; ++i)
        tree.add_text(cols, res.theme_colors[i].key, res.theme_colors[i].value);
    const uint32_t marr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "masters");
    for (std::size_t i = 0; i < res.masters.size() && tree.ok; ++i) {
        const auto& m = res.masters[i];
        const uint32_t mo = tree.add_node(marr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(mo, "master_index", m.master_index);
        if (m.has_master_id) tree.add_int(mo, "master_id", m.master_id);
        tree.add_text(mo, "uri", m.uri);
        tree.add_text(mo, "name", m.name);
        if (!m.theme_uri.empty()) tree.add_text(mo, "theme_uri", m.theme_uri);
        const uint32_t cm = tree.add_node(mo, OPENXML_VALUE_KIND_OBJECT, "color_map");
        for (uint32_t k = 0; k < m.color_map_count && tree.ok; ++k) {
            const auto& kv = res.color_maps[m.first_color_map + k];
            tree.add_text(cm, kv.key, kv.value);
        }
        write_deck_fill(tree, mo, "background", m.background);
        if (inc_ts) {
            const uint32_t ts = tree.add_node(mo, OPENXML_VALUE_KIND_ARRAY, "text_styles");
            for (uint32_t k = 0; k < m.text_style_count && tree.ok; ++k) {
                const auto& st = res.text_styles[m.first_text_style + k];
                const uint32_t so = tree.add_node(ts, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_text(so, "level", st.level);
                if (st.has_font_size_pt100) tree.add_int(so, "font_size_pt100", st.font_size_pt100);
                if (st.has_bold) tree.add_bool(so, "bold", st.bold);
                if (st.has_italic) tree.add_bool(so, "italic", st.italic);
                if (!st.font_name.empty()) tree.add_text(so, "font_name", st.font_name);
                if (!st.color.empty()) tree.add_text(so, "color", st.color);
            }
        }
    }
    write_deck_layouts_array(tree, root, "layouts", res.layouts, res.placeholders, inc_ph);
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_tables_inspect_table(const openxml_view_t* view, const openxml_cmd_deck_inspect_table_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckTableInspectResult res(env);
    if (auto e = status(doc.inspect_deck_table(text(req->slide_locator), text(req->shape_locator), res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", res.slide_index);
    tree.add_int(root, "slide_id", res.slide_id);
    tree.add_int(root, "shape_id", res.shape_id);
    tree.add_text(root, "shape_name", res.shape_name);
    tree.add_int(root, "rows", res.rows);
    tree.add_int(root, "cols", res.cols);
    tree.add_bool(root, "header_row", res.header_row);
    if (!res.style_id.empty()) tree.add_text(root, "style_id", res.style_id);
    const uint32_t cwa = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "col_widths_emu");
    for (std::size_t i = 0; i < res.col_widths_emu.size() && tree.ok; ++i)
        tree.add_int(cwa, {}, res.col_widths_emu[i]);
    const uint32_t rha = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "row_heights_emu");
    for (std::size_t i = 0; i < res.row_heights_emu.size() && tree.ok; ++i)
        tree.add_int(rha, {}, res.row_heights_emu[i]);
    const uint32_t mga = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "merges");
    for (std::size_t i = 0; i < res.merges.size() && tree.ok; ++i) {
        const auto& m = res.merges[i];
        const uint32_t mo = tree.add_node(mga, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(mo, "start_row", m.start_row);
        tree.add_int(mo, "start_col", m.start_col);
        tree.add_int(mo, "end_row", m.end_row);
        tree.add_int(mo, "end_col", m.end_col);
    }
    const uint32_t ca = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "cells");
    for (std::size_t i = 0; i < res.cells.size() && tree.ok; ++i) {
        const auto& c = res.cells[i];
        const uint32_t co = tree.add_node(ca, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(co, "row", c.row);
        tree.add_int(co, "col", c.col);
        tree.add_text(co, "text", c.text);
        tree.add_int(co, "grid_span", c.grid_span);
        tree.add_int(co, "row_span", c.row_span);
        tree.add_bool(co, "h_merge", c.h_merge);
        tree.add_bool(co, "v_merge", c.v_merge);
        if (!c.fill_color.empty()) tree.add_text(co, "fill_color", c.fill_color);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_media_charts_extract_images(const openxml_view_t* view, const openxml_cmd_deck_extract_images_t* req,
                                            openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const Text image_id = (bits & (UINT64_C(1) << 0)) ? text(req->image_id) : Text{};
    const uint8_t action = (bits & (UINT64_C(1) << 1)) ? req->action : 0u;
    ox::DeckExtractImagesResult res(env);
    if (auto e = status(doc.extract_deck_images(image_id, action, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", static_cast<int64_t>(res.images.size()));
    const uint32_t ia = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "images");
    for (std::size_t i = 0; i < res.images.size() && tree.ok; ++i) {
        const auto& img = res.images[i];
        const uint32_t io = tree.add_node(ia, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(io, "id", img.id);
        tree.add_text(io, "uri", img.uri);
        tree.add_text(io, "content_type", img.mime_type);
        tree.add_text(io, "mime_type", img.mime_type);
        tree.add_int(io, "size_bytes", static_cast<int64_t>(img.size_bytes));
        tree.add_text(io, "sha256", img.sha256);
        tree.add_int(io, "pixel_width", img.pixel_width);
        tree.add_int(io, "pixel_height", img.pixel_height);
        if (!img.base64.empty()) tree.add_text(io, "base64", img.base64);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_media_charts_inspect_chart(const openxml_view_t* view, const openxml_cmd_deck_inspect_chart_t* req,
                                           openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckChartInspectResult res(env);
    if (auto e = status(doc.inspect_deck_chart(text(req->slide_locator), text(req->shape_locator), res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", res.slide_index);
    tree.add_int(root, "slide_id", res.slide_id);
    tree.add_int(root, "shape_id", res.shape_id);
    tree.add_text(root, "shape_name", res.shape_name);
    tree.add_text(root, "chart_uri", res.chart_uri);
    tree.add_text(root, "chart_type", res.chart_type);
    if (!res.title.empty()) tree.add_text(root, "title", res.title);
    tree.add_bool(root, "title_overlay", res.title_overlay);
    if (!res.legend.empty()) tree.add_text(root, "legend", res.legend);
    tree.add_bool(root, "show_value_labels", res.show_value_labels);
    if (!res.value_axis_format.empty()) tree.add_text(root, "value_axis_format", res.value_axis_format);
    if (!res.category_axis_format.empty()) tree.add_text(root, "category_axis_format", res.category_axis_format);
    const uint32_t ca = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "categories");
    for (std::size_t i = 0; i < res.categories.size() && tree.ok; ++i)
        tree.add_text(ca, {}, res.categories[i]);
    const uint32_t sa = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "series");
    for (std::size_t i = 0; i < res.series.size() && tree.ok; ++i) {
        const auto& s = res.series[i];
        const uint32_t so = tree.add_node(sa, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(so, "name", s.name);
        const uint32_t va = tree.add_node(so, OPENXML_VALUE_KIND_ARRAY, "values");
        for (uint32_t vi = 0; vi < s.value_count && tree.ok; ++vi)
            tree.add_double(va, {}, res.values[s.first_value + vi]);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_media_charts_inspect_smartart(const openxml_view_t* view, const openxml_cmd_deck_inspect_smart_art_t* req,
                                              openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckSmartArtInspectResult res(env);
    if (auto e = status(doc.inspect_deck_smartart(text(req->slide_locator), text(req->shape_locator), res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", res.slide_index);
    tree.add_int(root, "slide_id", res.slide_id);
    tree.add_int(root, "shape_id", res.shape_id);
    tree.add_text(root, "shape_name", res.shape_name);
    if (!res.layout_id.empty()) tree.add_text(root, "layout_id", res.layout_id);
    tree.add_text(root, "layout_kind", res.layout_kind);
    tree.add_bool(root, "tier2_supported", res.tier2_supported);
    tree.add_text(root, "data_uri", res.data_uri);
    if (!res.drawing_uri.empty()) tree.add_text(root, "drawing_uri", res.drawing_uri);
    if (!res.layout_uri.empty()) tree.add_text(root, "layout_uri", res.layout_uri);
    if (!res.quick_style_uri.empty()) tree.add_text(root, "quick_style_uri", res.quick_style_uri);
    if (!res.colors_uri.empty()) tree.add_text(root, "colors_uri", res.colors_uri);
    if (!res.doc_model_id.empty()) tree.add_text(root, "doc_model_id", res.doc_model_id);
    tree.add_bool(root, "has_drawing", res.has_drawing);
    tree.add_int(root, "drawing_shape_count", res.drawing_shape_count);
    tree.add_int(root, "node_count", static_cast<int64_t>(res.nodes.size()));
    const uint32_t na = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "nodes");
    for (std::size_t i = 0; i < res.nodes.size() && tree.ok; ++i) {
        const auto& nd = res.nodes[i];
        const uint32_t no = tree.add_node(na, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(no, "model_id", nd.model_id);
        tree.add_text(no, "parent_id", nd.parent_id);
        tree.add_text(no, "type", nd.type);
        tree.add_text(no, "text", nd.text);
        tree.add_int(no, "level", nd.level);
        tree.add_int(no, "order", nd.order);
        if (!nd.fill_color.empty()) tree.add_text(no, "fill_color", nd.fill_color);
        if (!nd.line_color.empty()) tree.add_text(no, "line_color", nd.line_color);
        if (!nd.text_color.empty()) tree.add_text(no, "text_color", nd.text_color);
        tree.add_bool(no, "has_drawing_shape", nd.has_drawing_shape);
        if (nd.has_drawing_shape) {
            tree.add_text(no, "drawing_model_id", nd.drawing_model_id);
            tree.add_int(no, "drawing_shape_id", nd.drawing_shape_id);
            tree.add_int(no, "x_emu", nd.x_emu);
            tree.add_int(no, "y_emu", nd.y_emu);
            tree.add_int(no, "cx_emu", nd.cx_emu);
            tree.add_int(no, "cy_emu", nd.cy_emu);
        }
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_review_delivery_inspect_animations(const openxml_view_t* view,
                                                   const openxml_cmd_deck_inspect_animations_t* req,
                                                   openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    const Text shape_loc = (req->present_bits[0] & (UINT64_C(1) << 0)) ? text(req->shape_locator) : Text{};
    ox::DeckAnimationsInspectResult res(env);
    if (auto e = status(doc.inspect_deck_animations(text(req->slide_locator), shape_loc, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", res.slide_index);
    tree.add_int(root, "slide_id", res.slide_id);
    tree.add_text(root, "slide_uri", res.slide_uri);
    tree.add_bool(root, "has_transition", res.transition.present);
    if (res.transition.present) {
        const uint32_t tr = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "transition");
        if (!res.transition.kind.empty()) tree.add_text(tr, "kind", res.transition.kind);
        if (!res.transition.speed.empty()) tree.add_text(tr, "speed", res.transition.speed);
        if (!res.transition.direction.empty()) tree.add_text(tr, "direction", res.transition.direction);
        if (res.transition.has_advance_on_click) tree.add_bool(tr, "advance_on_click", res.transition.advance_on_click);
        if (res.transition.has_duration_ms) tree.add_int(tr, "duration_ms", res.transition.duration_ms);
    }
    tree.add_bool(root, "has_timing", res.has_timing);
    tree.add_int(root, "animation_count", static_cast<int64_t>(res.animations.size()));
    tree.add_int(root, "media_node_count", static_cast<int64_t>(res.media_nodes.size()));
    tree.add_int(root, "dangling_spid_count", static_cast<int64_t>(res.dangling_spids.size()));
    const uint32_t da = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "dangling_spids");
    for (std::size_t i = 0; i < res.dangling_spids.size() && tree.ok; ++i)
        tree.add_int(da, {}, res.dangling_spids[i]);
    const uint32_t aa = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "animations");
    for (std::size_t i = 0; i < res.animations.size() && tree.ok; ++i) {
        const auto& a = res.animations[i];
        const uint32_t ao = tree.add_node(aa, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(ao, "node_id", a.node_id);
        tree.add_int(ao, "preset_id", a.preset_id);
        tree.add_int(ao, "shape_id", a.shape_id);
        tree.add_text(ao, "category", a.category);
        if (!a.effect.empty()) tree.add_text(ao, "effect", a.effect);
        tree.add_text(ao, "trigger", a.trigger);
        if (a.has_duration_ms) tree.add_int(ao, "duration_ms", a.duration_ms);
        tree.add_bool(ao, "shape_exists", a.shape_exists);
    }
    const uint32_t ma = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "media_nodes");
    for (std::size_t i = 0; i < res.media_nodes.size() && tree.ok; ++i) {
        const auto& m = res.media_nodes[i];
        const uint32_t mo = tree.add_node(ma, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(mo, "node_id", m.node_id);
        tree.add_int(mo, "shape_id", m.shape_id);
        tree.add_text(mo, "media_kind", m.media_kind);
        tree.add_int(mo, "volume_pct", m.volume_pct100k);
        tree.add_bool(mo, "muted", m.muted);
        tree.add_bool(mo, "loop", m.loop);
        tree.add_bool(mo, "full_screen", m.full_screen);
        tree.add_bool(mo, "show_when_stopped", m.show_when_stopped);
        tree.add_bool(mo, "shape_exists", m.shape_exists);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_reader_read_slide(const openxml_view_t* view, const openxml_cmd_deck_read_slide_t* req,
                                  openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    const bool include_notes = (bits & (UINT64_C(1) << 1)) && (req->include_notes == OPENXML_TRIBOOL_YES);
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::SlideReaderPageData page(env);
    if (auto e = status(doc.read_deck_slide(req->slide_index0, include_notes, page))) return e;

    static constexpr const char* kKinds[] = {"shape", "group", "image", "connector", "graphic_frame", "content_part"};
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", page.slide_index0);
    tree.add_int(root, "slide_id", page.slide_id);
    tree.add_text(root, "part_uri", page.part_uri);
    tree.add_text(root, "name", page.name);
    tree.add_text(root, "notes", page.notes);

    ox::String combined(env.memory, ox::Budget::staging);
    bool first_line = true;
    const uint32_t shapes_arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "shapes");
    for (std::size_t i = 0; i < page.shapes.size() && tree.ok; ++i) {
        const auto& sh = page.shapes[i];
        const uint32_t so = tree.add_node(shapes_arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(so, "id", sh.id);
        tree.add_text(so, "kind", sh.kind < 6 ? kKinds[sh.kind] : "shape");
        tree.add_int(so, "group_depth", sh.group_depth);
        tree.add_text(so, "name", sh.name);
        const uint32_t pa = tree.add_node(so, OPENXML_VALUE_KIND_ARRAY, "paragraphs");
        for (uint32_t pi = 0; pi < sh.paragraph_count && tree.ok; ++pi) {
            const ox::Text pt = page.paragraphs[sh.first_paragraph + pi];
            tree.add_text(pa, {}, pt);
            if (!pt.empty()) {
                if (!first_line) (void)combined.push('\n');
                (void)combined.append(pt.data(), pt.size());
                first_line = false;
            }
        }
    }
    tree.add_text(root, "text", combined.size() ? ox::Text{combined.data(), combined.size()} : ox::Text{});
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_slides_inspect_slide(const openxml_view_t* view, const openxml_cmd_deck_inspect_slide_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag);

int deck_text_read_text(const openxml_view_t* view, const openxml_cmd_deck_read_text_t* req,
                               openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::DeckReadTextSpec spec{};
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(req->slide_locator);
    if (bits & (UINT64_C(1) << 1)) spec.query = text(req->query);
    if ((bits & (UINT64_C(1) << 2)) && req->match_case == OPENXML_TRIBOOL_YES) spec.match_case = true;
    spec.include_tables = !(bits & (UINT64_C(1) << 3)) || req->include_tables != OPENXML_TRIBOOL_NO;

    ox::DeckReadTextResult res(env);
    if (auto e = status(doc.read_deck_text(spec, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slides_scanned", res.slides_scanned);
    tree.add_int(root, "total_items", static_cast<int64_t>(res.items.size()));
    const uint32_t ia = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "items");
    for (std::size_t i = 0; i < res.items.size() && tree.ok; ++i) {
        const auto& it = res.items[i];
        const uint32_t io = tree.add_node(ia, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(io, "slide_index", it.slide_index);
        tree.add_int(io, "slide_id", it.slide_id);
        tree.add_int(io, "shape_id", it.shape_id);
        tree.add_text(io, "shape_name", it.shape_name);
        tree.add_text(io, "kind", it.kind);
        tree.add_text(io, "text", it.text);
        const uint32_t pa = tree.add_node(io, OPENXML_VALUE_KIND_ARRAY, "paragraphs");
        for (uint32_t p = 0; p < it.para_count && tree.ok; ++p)
            tree.add_text(pa, {}, res.paragraphs[it.first_para + p]);
    }
    tree.add_int(root, "total_matches", static_cast<int64_t>(res.matches.size()));
    const uint32_t ma = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "matches");
    for (std::size_t i = 0; i < res.matches.size() && tree.ok; ++i) {
        const auto& m = res.matches[i];
        const uint32_t mo = tree.add_node(ma, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(mo, "slide_index", m.slide_index);
        tree.add_int(mo, "slide_id", m.slide_id);
        tree.add_int(mo, "shape_id", m.shape_id);
        tree.add_text(mo, "shape_name", m.shape_name);
        tree.add_int(mo, "paragraph_index", m.paragraph_index);
        tree.add_int(mo, "char_offset", m.char_offset);
        tree.add_int(mo, "length", m.length);
        tree.add_text(mo, "matched_text", m.matched_text);
        tree.add_text(mo, "context", m.context);
    }
    tree.add_text(root, "text", res.all_text);
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

int deck_slides_inspect_slide(const openxml_view_t* view, const openxml_cmd_deck_inspect_slide_t* req,
                                     openxml_result_t** out, QueryDiagnostic& diag) {
    if (!out) return OPENXML_ERR_INVALID_ARGUMENT;
    *out = nullptr;
    const auto bits = req->present_bits[0];
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::Vec<Text> filter_ids(env.memory, Budget::staging);
    ox::DeckInspectSlideSpec spec{};
    spec.slide_locator = text(req->slide_locator);
    if (bits & (UINT64_C(1) << 0)) {
        spec.has_shape_ids = true;
        for (uint32_t i = 0; i < req->shape_ids.len; ++i) {
            if (auto e = status(filter_ids.push(text(item<openxml_str_t>(req->shape_ids, i))))) return e;
        }
        spec.shape_ids = {filter_ids.data(), filter_ids.size()};
    }
    spec.include_background = !(bits & (UINT64_C(1) << 1)) || req->include_background != OPENXML_TRIBOOL_NO;
    spec.include_shapes = !(bits & (UINT64_C(1) << 2)) || req->include_shapes != OPENXML_TRIBOOL_NO;
    spec.include_text_runs = !(bits & (UINT64_C(1) << 3)) || req->include_text_runs != OPENXML_TRIBOOL_NO;
    spec.include_notes = !(bits & (UINT64_C(1) << 4)) || req->include_notes != OPENXML_TRIBOOL_NO;
    spec.include_comments = !(bits & (UINT64_C(1) << 5)) || req->include_comments != OPENXML_TRIBOOL_NO;
    spec.include_transition = !(bits & (UINT64_C(1) << 6)) || req->include_transition != OPENXML_TRIBOOL_NO;
    spec.include_animations = !(bits & (UINT64_C(1) << 7)) || req->include_animations != OPENXML_TRIBOOL_NO;

    ox::DeckSlideInspectResult res(env);
    if (auto e = status(doc.inspect_deck_slide(spec, res))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const uint32_t root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "slide_index", res.slide_index);
    tree.add_int(root, "slide_id", res.slide_id);
    tree.add_text(root, "uri", res.slide_uri);
    tree.add_bool(root, "hidden", res.hidden);
    const uint32_t lay = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "layout");
    tree.add_text(lay, "name", res.layout_name);
    if (!res.layout_uri.empty()) tree.add_text(lay, "uri", res.layout_uri);
    if (res.has_layout_id) tree.add_int(lay, "layout_id", res.layout_id);
    if (res.has_master_index) tree.add_int(lay, "master_index", res.master_index);
    tree.add_text(lay, "kind", res.layout_kind);
    tree.add_bool(root, "color_map_overridden", res.color_map_overridden);
    const uint32_t cm = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "color_map");
    for (std::size_t i = 0; i < res.color_map.size() && tree.ok; ++i)
        tree.add_text(cm, res.color_map[i].key, res.color_map[i].value);
    if (spec.include_background) write_deck_fill(tree, root, "background", res.background);
    if (spec.include_transition) {
        const uint32_t tr = tree.add_node(root, OPENXML_VALUE_KIND_OBJECT, "transition");
        tree.add_bool(tr, "present", res.transition.present);
        if (!res.transition.type.empty()) tree.add_text(tr, "type", res.transition.type);
        if (!res.transition.speed.empty()) tree.add_text(tr, "speed", res.transition.speed);
        if (!res.transition.direction.empty()) tree.add_text(tr, "direction", res.transition.direction);
        if (res.transition.has_duration_ms) tree.add_int(tr, "duration_ms", res.transition.duration_ms);
        if (res.transition.has_advance_on_click) tree.add_bool(tr, "advance_on_click", res.transition.advance_on_click);
        if (res.transition.has_advance_after_ms) tree.add_int(tr, "advance_after_ms", res.transition.advance_after_ms);
    }
    if (spec.include_animations) {
        const uint32_t aa = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "animations");
        for (std::size_t i = 0; i < res.animations.size() && tree.ok; ++i) {
            const auto& a = res.animations[i];
            const uint32_t ao = tree.add_node(aa, OPENXML_VALUE_KIND_OBJECT, {});
            if (a.has_node_id) tree.add_int(ao, "node_id", a.node_id);
            tree.add_int(ao, "shape_id", a.shape_id);
            tree.add_text(ao, "category", a.category);
            if (a.has_preset_id) tree.add_int(ao, "preset_id", a.preset_id);
            tree.add_text(ao, "trigger", a.trigger);
            if (a.has_duration_ms) tree.add_int(ao, "duration_ms", a.duration_ms);
        }
    }
    if (spec.include_notes) {
        tree.add_bool(root, "has_notes", res.has_notes);
        if (res.has_notes) tree.add_text(root, "notes", res.notes);
        else tree.add_node(root, OPENXML_VALUE_KIND_NIL, "notes");
    }
    if (spec.include_comments) {
        const uint32_t ca = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "comments");
        for (std::size_t i = 0; i < res.comments.size() && tree.ok; ++i) {
            const auto& c = res.comments[i];
            const uint32_t co = tree.add_node(ca, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(co, "id", c.id);
            tree.add_int(co, "author_id", c.author_id);
            tree.add_int(co, "index", c.index);
            tree.add_text(co, "author", c.author);
            tree.add_text(co, "initials", c.initials);
            tree.add_text(co, "date_time", c.date_time);
            tree.add_text(co, "text", c.text);
            tree.add_int(co, "x", c.x);
            tree.add_int(co, "y", c.y);
        }
    }
    if (spec.include_shapes) {
        const uint32_t sa = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "shapes");
        for (std::size_t i = 0; i < res.shapes.size() && tree.ok; ++i) {
            const auto& s = res.shapes[i];
            const uint32_t so = tree.add_node(sa, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_int(so, "shape_id", s.shape_id);
            tree.add_text(so, "name", s.name);
            tree.add_text(so, "type", s.type);
            if (s.has_placeholder) {
                const uint32_t ph = tree.add_node(so, OPENXML_VALUE_KIND_OBJECT, "placeholder");
                tree.add_text(ph, "role", s.placeholder_role);
                if (s.has_placeholder_idx) tree.add_int(ph, "idx", s.placeholder_idx);
            }
            if (s.bounds.present) write_deck_rect(tree, so, s.bounds);
            if (s.has_rotation_deg) tree.add_double(so, "rotation_deg", s.rotation_deg);
            tree.add_bool(so, "hidden", s.hidden);
            if (!s.fill.kind.empty()) write_deck_fill(tree, so, "fill", s.fill);
            if (!s.blip_rel_id.empty()) tree.add_text(so, "blip_rel_id", s.blip_rel_id);
            if (!s.image_uri.empty()) tree.add_text(so, "image_uri", s.image_uri);
            if (!s.text.empty()) tree.add_text(so, "text", s.text);
            const uint32_t pa = tree.add_node(so, OPENXML_VALUE_KIND_ARRAY, "paragraphs");
            for (uint32_t p = 0; p < s.para_count && tree.ok; ++p) {
                const auto& pr = res.paragraphs[s.first_para + p];
                const uint32_t po = tree.add_node(pa, OPENXML_VALUE_KIND_OBJECT, {});
                tree.add_text(po, "text", pr.text);
                if (!pr.alignment.empty()) tree.add_text(po, "alignment", pr.alignment);
                if (pr.level) tree.add_int(po, "level", pr.level);
                if (spec.include_text_runs) {
                    const uint32_t ra = tree.add_node(po, OPENXML_VALUE_KIND_ARRAY, "runs");
                    for (uint32_t ri = 0; ri < pr.run_count && tree.ok; ++ri) {
                        const auto& rn = res.runs[pr.first_run + ri];
                        const uint32_t ro = tree.add_node(ra, OPENXML_VALUE_KIND_OBJECT, {});
                        tree.add_text(ro, "text", rn.text);
                        if (rn.has_font_size_pt100) tree.add_int(ro, "font_size_pt100", rn.font_size_pt100);
                        if (rn.has_bold) tree.add_bool(ro, "bold", rn.bold);
                        if (rn.has_italic) tree.add_bool(ro, "italic", rn.italic);
                        if (!rn.font_name.empty()) tree.add_text(ro, "font_name", rn.font_name);
                        if (!rn.color.empty()) tree.add_text(ro, "color", rn.color);
                    }
                }
            }
        }
    }
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& result) -> int {
        return tree.materialize(result, doc.revision);
    }, env);
}

} // namespace ox::abi::cmd

#endif
