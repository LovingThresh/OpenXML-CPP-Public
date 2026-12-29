/**
 * @file DeckCommands.cpp
 * @brief Slide lifecycle, master, shape and text edit handlers.
 */

#include "DeckCommandSupport.hpp"
#include <algorithm>
#include <array>
#include <cmath>

#if OPENXML_ENABLE_DECK

namespace ox::abi::cmd {

namespace {
int vt_read_u32_pos(const openxml_value_tree_t* tree, uint32_t& out) noexcept {
    if (!tree || tree->nodes.len == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& root = item<openxml_value_node_t>(tree->nodes, 0);
    if (root.kind == OPENXML_VALUE_KIND_INTEGER) {
        if (root.integer_value < 0 || root.integer_value > UINT32_MAX) return OPENXML_ERR_INVALID_ARGUMENT;
        out = static_cast<uint32_t>(root.integer_value);
        return OPENXML_OK;
    }
    if (root.kind == OPENXML_VALUE_KIND_OBJECT) {
        for (uint32_t i = 1; i < tree->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree->nodes, i);
            if (n.parent_idx != 0) continue;
            if (vt_key(*tree, n) == "index" && n.kind == OPENXML_VALUE_KIND_INTEGER) {
                if (n.integer_value < 0 || n.integer_value > UINT32_MAX) return OPENXML_ERR_INVALID_ARGUMENT;
                out = static_cast<uint32_t>(n.integer_value);
                return OPENXML_OK;
            }
        }
    }
    return OPENXML_ERR_INVALID_ARGUMENT;
}

int vt_read_slide_locator(const openxml_value_tree_t* tree, ox::SlabArena& arena, Text& out) noexcept {
    if (!tree || tree->nodes.len == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& root = item<openxml_value_node_t>(tree->nodes, 0);
    if (root.kind == OPENXML_VALUE_KIND_TEXT || root.kind == OPENXML_VALUE_KIND_INTEGER) {
        return vt_scalar_to_text(*tree, root, arena, out);
    }
    if (root.kind == OPENXML_VALUE_KIND_OBJECT) {
        for (uint32_t i = 1; i < tree->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(tree->nodes, i);
            if (n.parent_idx != 0) continue;
            const Text k = vt_key(*tree, n);
            if (k == "slide_id" && n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0) {
                Text num{};
                if (auto e = vt_scalar_to_text(*tree, n, arena, num)) return e;
                auto mem = arena.take(9 + num.size(), 1);
                if (!mem) return status(mem.error());
                char* p = reinterpret_cast<char*>(*mem);
                std::memcpy(p, "slide_id:", 9);
                std::memcpy(p + 9, num.data(), num.size());
                out = Text(p, 9 + num.size());
                return OPENXML_OK;
            }
            if (k == "index" && n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0) {
                return vt_scalar_to_text(*tree, n, arena, out);
            }
            if ((k == "slide" || k == "id") && (n.kind == OPENXML_VALUE_KIND_TEXT || n.kind == OPENXML_VALUE_KIND_INTEGER)) {
                return vt_scalar_to_text(*tree, n, arena, out);
            }
        }
    }
    return OPENXML_ERR_INVALID_ARGUMENT;
}

int vt_read_u32_array(const openxml_value_tree_t* tree, ox::Vec<uint32_t>& out) noexcept {
    if (!tree || tree->nodes.len == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& root = item<openxml_value_node_t>(tree->nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    for (uint32_t i = 1; i < tree->nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree->nodes, i);
        if (n.parent_idx != 0) continue;
        if (n.kind != OPENXML_VALUE_KIND_INTEGER || n.integer_value < 0 || n.integer_value > UINT32_MAX)
            return OPENXML_ERR_INVALID_ARGUMENT;
        if (auto e = status(out.push(static_cast<uint32_t>(n.integer_value)))) return e;
    }
    return OPENXML_OK;
}
} // namespace

int deck_slides_add_slide(openxml_doc_t& doc, const openxml_cmd_deck_add_slide_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::DeckAddSlideSpec spec{};
    if (bits & (UINT64_C(1) << 0)) { spec.has_layout = true; spec.layout = text(r.layout); }
    uint32_t count = 1;
    if (bits & (UINT64_C(1) << 1)) {
        if (bits & (UINT64_C(1) << 2)) return OPENXML_ERR_INVALID_ARGUMENT;
        const auto& tree = *r.position;
        if (!tree.nodes.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(tree.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) {
            spec.has_position = true;
            if (auto e = vt_read_u32_pos(r.position, spec.position)) return e;
        } else {
            bool has_count = false;
            for (uint32_t i = 1; i < tree.nodes.len; ++i) {
                const auto& n = item<openxml_value_node_t>(tree.nodes, i);
                if (n.parent_idx != 0 || n.kind != OPENXML_VALUE_KIND_INTEGER ||
                    n.integer_value < 0 || n.integer_value > UINT32_MAX) return OPENXML_ERR_INVALID_ARGUMENT;
                const auto key = vt_key(tree, n);
                if (key == "count" && !has_count && n.integer_value) {
                    count = static_cast<uint32_t>(n.integer_value);
                    has_count = true;
                } else if (key == "index" && !spec.has_position) {
                    spec.position = static_cast<uint32_t>(n.integer_value);
                    spec.has_position = true;
                } else return OPENXML_ERR_INVALID_ARGUMENT;
            }
            if (!spec.has_position && !has_count) return OPENXML_ERR_INVALID_ARGUMENT;
        }
    }
    if (bits & (UINT64_C(1) << 2)) {
        spec.has_after = true;
        if (auto e = vt_read_slide_locator(r.after, arena, spec.after)) return e;
    }
    auto res = doc.add_deck_slides(doc.active_writer, spec, count, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_duplicate_slide(openxml_doc_t& doc, const openxml_cmd_deck_duplicate_slide_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckDuplicateSlideSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) {
        spec.has_position = true;
        if (auto e = vt_read_u32_pos(r.position, spec.position)) return e;
    }
    auto res = doc.duplicate_deck_slide(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_delete_slide(openxml_doc_t& doc, const openxml_cmd_deck_delete_slide_t& r, void* out) noexcept {
    auto res = doc.delete_deck_slide(doc.active_writer, text(r.slide_locator), doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_move_slide(openxml_doc_t& doc, const openxml_cmd_deck_move_slide_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::DeckMoveSlideSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) {
        spec.has_after = true;
        if (auto e = vt_read_slide_locator(r.after, arena, spec.after)) return e;
    }
    if (bits & (UINT64_C(1) << 1)) {
        spec.has_before = true;
        if (auto e = vt_read_slide_locator(r.before, arena, spec.before)) return e;
    }
    if (bits & (UINT64_C(1) << 2)) {
        spec.has_to_index = true;
        spec.to_index = r.to_index;
    }
    auto res = doc.move_deck_slide(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_import_slide(openxml_doc_t& doc, const openxml_cmd_deck_import_slide_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckImportSlideSpec spec{};
    if (bits & (UINT64_C(1) << 0)) {
        spec.has_source_data = true;
        spec.source_data = {static_cast<const std::byte*>(r.source_data.ptr), r.source_data.len};
    }
    if (bits & (UINT64_C(1) << 1)) {
        spec.has_source_path = true;
        spec.source_path = text(r.source_path);
    }
    ox::Vec<uint32_t> src_slides(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 2)) {
        if (auto e = vt_read_u32_array(r.source_slides, src_slides)) return e;
        spec.has_source_slides = true;
        spec.source_slides = {src_slides.data(), src_slides.size()};
    }
    if (bits & (UINT64_C(1) << 3)) {
        spec.has_source_slide_index = true;
        spec.source_slide_index = r.source_slide_index;
    }
    if (bits & (UINT64_C(1) << 4)) {
        spec.has_insert_index = true;
        spec.insert_index = r.insert_index;
    }
    ox::Blob captured_source;
    const bool capture = doc.log && doc.log->enabled && spec.has_source_path && !spec.has_source_data;
    auto res = doc.import_deck_slide(doc.active_writer, spec, doc.cancel, capture ? &captured_source : nullptr);
    if (!res) return status(res.error());
    if (capture && !captured_source.bytes().empty()) {
        doc.last_captured_blob = std::move(captured_source);
    }
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_set_slide_size(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_size_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSlideSizeSpec spec{};
    if (bits & (UINT64_C(1) << 0)) { spec.has_preset = true; spec.preset = text(r.preset); }
    if (bits & (UINT64_C(1) << 1)) { spec.has_width_emu = true; spec.width_emu = r.width_emu; }
    if (bits & (UINT64_C(1) << 2)) { spec.has_height_emu = true; spec.height_emu = r.height_emu; }
    auto res = doc.set_deck_slide_size(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_set_slide_hidden(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_hidden_t& r, void* out) noexcept {
    if (r.hidden != OPENXML_TRIBOOL_YES && r.hidden != OPENXML_TRIBOOL_NO)
        return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.set_deck_slide_hidden(doc.active_writer, text(r.slide_locator),
                                         r.hidden == OPENXML_TRIBOOL_YES, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_set_slide_background(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_background_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSlideBackgroundSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) { spec.has_kind = true; spec.kind = text(r.kind); }
    if (bits & (UINT64_C(1) << 1)) { spec.has_start = true; spec.start = text(r.start); }
    if (bits & (UINT64_C(1) << 2)) { spec.has_end = true; spec.end = text(r.end); }
    if (bits & (UINT64_C(1) << 3)) { spec.has_angle_deg = true; spec.angle_deg = r.angle_deg; }
    if (bits & (UINT64_C(1) << 4)) { spec.has_color_rgba8 = true; spec.color_rgba8 = r.color_rgba8; }
    if (bits & (UINT64_C(1) << 5)) { spec.has_alpha_pct100k = true; spec.alpha_pct100k = r.alpha_pct100k; }
    auto res = doc.set_deck_slide_background(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_set_theme_colors_fonts(openxml_doc_t& doc, const openxml_cmd_deck_set_theme_colors_fonts_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetThemeColorsFontsSpec spec{};
    if (bits & (UINT64_C(1) << 0)) spec.master_locator = text(r.master_locator);
    if (bits & (UINT64_C(1) << 1)) spec.theme_locator = text(r.theme_locator);
    if (bits & (UINT64_C(1) << 2)) { spec.has_theme_name = true; spec.theme_name = text(r.theme_name); }
    ox::Vec<ox::DeckThemeColorSlotEdit> colors(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 3)) && r.colors && r.colors->nodes.len) {
        const auto& root = item<openxml_value_node_t>(r.colors->nodes, 0);
        if (root.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        for (uint32_t i = 1; i < r.colors->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.colors->nodes, i);
            if (n.parent_idx != 0) continue;
            if (n.kind != OPENXML_VALUE_KIND_TEXT) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!colors.push({vt_key(*r.colors, n), vt_text(*r.colors, n)}))
                return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.colors = {colors.data(), colors.size()};
    }
    if (bits & (UINT64_C(1) << 4)) { spec.has_major_latin = true; spec.major_latin = text(r.major_latin_font); }
    if (bits & (UINT64_C(1) << 5)) { spec.has_major_ea = true; spec.major_ea = text(r.major_east_asia_font); }
    if (bits & (UINT64_C(1) << 6)) { spec.has_major_cs = true; spec.major_cs = text(r.major_complex_script_font); }
    if (bits & (UINT64_C(1) << 7)) { spec.has_minor_latin = true; spec.minor_latin = text(r.minor_latin_font); }
    if (bits & (UINT64_C(1) << 8)) { spec.has_minor_ea = true; spec.minor_ea = text(r.minor_east_asia_font); }
    if (bits & (UINT64_C(1) << 9)) { spec.has_minor_cs = true; spec.minor_cs = text(r.minor_complex_script_font); }
    auto res = doc.set_deck_theme_colors_fonts(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_edit_master_layout(openxml_doc_t& doc, const openxml_cmd_deck_edit_master_layout_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    const bool has_master = (bits & (UINT64_C(1) << 0)) != 0;
    const bool has_layout = (bits & (UINT64_C(1) << 1)) != 0;
    if (has_master == has_layout) return OPENXML_ERR_INVALID_ARGUMENT;
    ox::DeckEditMasterLayoutSpec spec{};
    spec.is_master = has_master;
    spec.target_locator = has_master ? text(r.master_locator) : text(r.layout_locator);
    if (bits & (UINT64_C(1) << 2)) { spec.has_name = true; spec.name = text(r.name); }
    if (bits & ((UINT64_C(1) << 3) | (UINT64_C(1) << 4) | (UINT64_C(1) << 5) |
                (UINT64_C(1) << 6) | (UINT64_C(1) << 7) | (UINT64_C(1) << 8))) {
        spec.has_background = true;
        if (bits & (UINT64_C(1) << 3)) { spec.background.has_kind = true; spec.background.kind = text(r.background_kind); }
        if (bits & (UINT64_C(1) << 4)) { spec.background.has_start = true; spec.background.start = text(r.background_start); }
        if (bits & (UINT64_C(1) << 5)) { spec.background.has_end = true; spec.background.end = text(r.background_end); }
        if (bits & (UINT64_C(1) << 6)) { spec.background.has_angle_deg = true; spec.background.angle_deg = r.background_angle_deg; }
        if (bits & (UINT64_C(1) << 7)) { spec.background.has_color_rgba8 = true; spec.background.color_rgba8 = r.background_color_rgba8; }
        if (bits & (UINT64_C(1) << 8)) { spec.background.has_alpha_pct100k = true; spec.background.alpha_pct100k = r.background_alpha_pct100k; }
    }
    if ((bits & (UINT64_C(1) << 9)) && r.show_master_shapes != OPENXML_TRIBOOL_UNSET) {
        spec.has_show_master_shapes = true;
        spec.show_master_shapes = (r.show_master_shapes == OPENXML_TRIBOOL_YES);
    }
    if ((bits & (UINT64_C(1) << 10)) && r.preserve != OPENXML_TRIBOOL_UNSET) {
        spec.has_preserve = true;
        spec.preserve = (r.preserve == OPENXML_TRIBOOL_YES);
    }
    ox::Vec<ox::DeckMasterTextStyleEdit> styles(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 11)) && r.text_styles && r.text_styles->nodes.len) {
        const auto& tree = *r.text_styles;
        const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
        if (root.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        for (uint32_t i = 1; i < tree.nodes.len; ++i) {
            const auto& role_node = item<openxml_value_node_t>(tree.nodes, i);
            if (role_node.parent_idx != 0) continue;
            if (role_node.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
            ox::DeckMasterTextStyleEdit ed{};
            ed.role = vt_key(tree, role_node);
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                Text k = vt_key(tree, c);
                if (k == "size_pt") {
                    double pt = 0;
                    if (c.kind == OPENXML_VALUE_KIND_INTEGER) pt = static_cast<double>(c.integer_value);
                    else if (c.kind == OPENXML_VALUE_KIND_NUMBER) pt = c.number_value;
                    else return OPENXML_ERR_INVALID_ARGUMENT;
                    ed.has_size_pt100 = true;
                    ed.size_pt100 = static_cast<int32_t>(std::llround(pt * 100.0));
                } else if (k == "size_pt100" && c.kind == OPENXML_VALUE_KIND_INTEGER) {
                    ed.has_size_pt100 = true;
                    ed.size_pt100 = static_cast<int32_t>(c.integer_value);
                } else if (k == "bold" && c.kind == OPENXML_VALUE_KIND_BOOL) {
                    ed.has_bold = true;
                    ed.bold = (c.integer_value != 0);
                } else if (k == "italic" && c.kind == OPENXML_VALUE_KIND_BOOL) {
                    ed.has_italic = true;
                    ed.italic = (c.integer_value != 0);
                } else if (k == "color" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                    ed.has_color = true;
                    ed.color = vt_text(tree, c);
                } else if (k == "font" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                    ed.has_font = true;
                    ed.font = vt_text(tree, c);
                } else {
                    return OPENXML_ERR_INVALID_ARGUMENT;
                }
            }
            if (!styles.push(ed)) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.text_styles = {styles.data(), styles.size()};
    }
    auto res = doc.edit_deck_master_layout(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_slides_clone_layout(openxml_doc_t& doc, const openxml_cmd_deck_clone_layout_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckCloneLayoutSpec spec{};
    spec.source_layout_locator = text(r.source_layout_locator);
    spec.name = text(r.name);
    if (bits & (UINT64_C(1) << 0)) spec.target_master_locator = text(r.target_master_locator);
    if (bits & (UINT64_C(1) << 1)) spec.type_attr = text(r.type_attr);
    if ((bits & (UINT64_C(1) << 2)) && r.preserve != OPENXML_TRIBOOL_UNSET) {
        spec.has_preserve = true;
        spec.preserve = (r.preserve == OPENXML_TRIBOOL_YES);
    }
    if ((bits & (UINT64_C(1) << 3)) && r.show_master_shapes != OPENXML_TRIBOOL_UNSET) {
        spec.has_show_master_shapes = true;
        spec.show_master_shapes = (r.show_master_shapes == OPENXML_TRIBOOL_YES);
    }
    auto res = doc.clone_deck_layout(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

static bool parse_deck_fill_tree(const openxml_value_tree_t& tree, ox::DeckFillSpec& out) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    out.present = true;
    if (root.kind == OPENXML_VALUE_KIND_TEXT) {
        Text s = vt_text(tree, root);
        if (s == "none" || s == "noFill") out.kind = "none";
        else { out.kind = "solid"; out.color = s; }
        return true;
    }
    if (root.kind == OPENXML_VALUE_KIND_BOOL) {
        out.kind = root.integer_value ? "solid" : "none";
        return true;
    }
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    out.kind = "solid";
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        Text k = vt_key(tree, n);
        if (k == "kind" || k == "type") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.kind = vt_text(tree, n); }
        else if (k == "color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.color = vt_text(tree, n); }
        else if (k == "start" || k == "start_color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.start_color = vt_text(tree, n); }
        else if (k == "end" || k == "end_color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.end_color = vt_text(tree, n); }
        else if (k == "angle_deg" || k == "angle") { vt_node_to_number(n, out.angle_deg); }
        else if (k == "alpha") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = (a <= 1.0 && a >= 0.0) ? static_cast<int32_t>(std::llround(a * 100000.0)) : static_cast<int32_t>(std::llround(a));
                out.alpha_pct100k = std::clamp<int32_t>(out.alpha_pct100k, 0, 100000);
            }
        } else if (k == "alpha_pct") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = std::clamp<int32_t>(static_cast<int32_t>(std::llround(a * 1000.0)), 0, 100000);
            }
        }
    }
    return true;
}

static Text normalize_dash_preset(Text s) noexcept {
    if (s == "long_dash" || s == "lgdash" || s == "lg_dash") return "lgDash";
    if (s == "dash_dot" || s == "dashdot") return "dashDot";
    if (s == "lg_dash_dot" || s == "lgdashdot" || s == "long_dash_dot") return "lgDashDot";
    if (s == "lg_dash_dot_dot" || s == "lgdashdotdot" || s == "long_dash_dot_dot") return "lgDashDotDot";
    if (s == "sys_dash" || s == "sysdash") return "sysDash";
    if (s == "sys_dot" || s == "sysdot") return "sysDot";
    if (s == "sys_dash_dot" || s == "sysdashdot") return "sysDashDot";
    if (s == "sys_dash_dot_dot" || s == "sysdashdotdot") return "sysDashDotDot";
    return s;
}

static bool parse_deck_line_tree(const openxml_value_tree_t& tree, ox::DeckLineSpec& out) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    out.present = true;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        Text k = vt_key(tree, n);
        if (k == "kind" || k == "type") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.kind = vt_text(tree, n); }
        else if (k == "color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.color = vt_text(tree, n); }
        else if (k == "dash" || k == "dash_style") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.dash = normalize_dash_preset(vt_text(tree, n)); }
        else if (k == "dashed") { if (n.kind == OPENXML_VALUE_KIND_BOOL && n.integer_value != 0 && out.dash.empty()) out.dash = "dash"; }
        else if (k == "cap") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.cap = vt_text(tree, n); }
        else if (k == "width_emu") { if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out.has_width_emu = true; out.width_emu = n.integer_value; } }
        else if (k == "width_pt") {
            double pt = 0;
            if (vt_node_to_number(n, pt)) { out.has_width_emu = true; out.width_emu = static_cast<int64_t>(pt * 12700.0); }
        } else if (k == "alpha") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = (a <= 1.0 && a >= 0.0) ? static_cast<int32_t>(std::llround(a * 100000.0)) : static_cast<int32_t>(std::llround(a));
                out.alpha_pct100k = std::clamp<int32_t>(out.alpha_pct100k, 0, 100000);
            }
        } else if (k == "alpha_pct") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = std::clamp<int32_t>(static_cast<int32_t>(std::llround(a * 1000.0)), 0, 100000);
            }
        }
    }
    return true;
}

static bool parse_deck_shadow_tree(const openxml_value_tree_t& tree, ox::DeckShadowSpec& out) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    out.present = true;
    if (root.kind == OPENXML_VALUE_KIND_BOOL) { out.enabled = (root.integer_value != 0); return true; }
    if (root.kind == OPENXML_VALUE_KIND_TEXT) {
        Text s = vt_text(tree, root);
        out.enabled = !(s == "none" || s == "false" || s == "off");
        out.kind = s;
        return true;
    }
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        Text k = vt_key(tree, n);
        if (k == "enabled") { if (n.kind == OPENXML_VALUE_KIND_BOOL) out.enabled = (n.integer_value != 0); }
        else if (k == "kind" || k == "type") {
            if (n.kind == OPENXML_VALUE_KIND_TEXT) {
                out.kind = vt_text(tree, n);
                if (out.kind == "none") out.enabled = false;
            }
        } else if (k == "color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.color = vt_text(tree, n); }
        else if (k == "blur_emu") { if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out.has_blur_emu = true; out.blur_emu = n.integer_value; } }
        else if (k == "dist_emu") { if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out.has_dist_emu = true; out.dist_emu = n.integer_value; } }
        else if (k == "dir_deg" || k == "angle_deg") {
            double d = 0; if (vt_node_to_number(n, d)) { out.has_dir_deg = true; out.dir_deg = d; }
        } else if (k == "alpha") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = (a <= 1.0 && a >= 0.0) ? static_cast<int32_t>(std::llround(a * 100000.0)) : static_cast<int32_t>(std::llround(a));
                out.alpha_pct100k = std::clamp<int32_t>(out.alpha_pct100k, 0, 100000);
            }
        } else if (k == "alpha_pct") {
            double a = 0;
            if (vt_node_to_number(n, a)) {
                out.has_alpha_pct100k = true;
                out.alpha_pct100k = std::clamp<int32_t>(static_cast<int32_t>(std::llround(a * 1000.0)), 0, 100000);
            }
        }
    }
    return true;
}

static bool parse_deck_bullet_node(const openxml_value_tree_t& tree, uint32_t root_idx, ox::DeckBulletSpec& out) noexcept {
    if (root_idx >= tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, root_idx);
    out.present = true;
    if (root.kind == OPENXML_VALUE_KIND_BOOL) {
        out.kind = root.integer_value ? "char" : "none";
        return true;
    }
    if (root.kind == OPENXML_VALUE_KIND_TEXT) {
        Text s = vt_text(tree, root);
        if (s == "none" || s == "off") out.kind = "none";
        else if (s == "number" || s == "numbered" || s == "auto") out.kind = "number";
        else { out.kind = "char"; if (s != "bullet" && s != "char" && s != "disc") out.char_str = s; }
        return true;
    }
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    out.kind = "char";
    for (uint32_t i = root_idx + 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != root_idx) continue;
        Text k = vt_key(tree, n);
        if (k == "kind" || k == "type") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.kind = vt_text(tree, n); }
        else if (k == "char") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.char_str = vt_text(tree, n); }
        else if (k == "scheme") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.scheme = vt_text(tree, n); }
        else if (k == "font") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.font = vt_text(tree, n); }
        else if (k == "color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.color = vt_text(tree, n); }
        else if (k == "start_at") { if (n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value > 0) { out.has_start_at = true; out.start_at = static_cast<uint32_t>(n.integer_value); } }
        else if (k == "size_pct") {
            double v = 0; if (vt_node_to_number(n, v)) { out.has_size_pct = true; out.size_pct = (v <= 1000.0) ? static_cast<int32_t>(v * 1000.0) : static_cast<int32_t>(v); }
        }
    }
    return true;
}

static bool parse_deck_run_node(const openxml_value_tree_t& tree, uint32_t root_idx, ox::DeckRunSpec& out) noexcept {
    const auto& root = item<openxml_value_node_t>(tree.nodes, root_idx);
    if (root.kind == OPENXML_VALUE_KIND_TEXT) { out.text = vt_text(tree, root); return true; }
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    for (uint32_t i = root_idx + 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != root_idx) continue;
        Text k = vt_key(tree, n);
        if (k == "text") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.text = vt_text(tree, n); }
        else if (k == "font") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.font = vt_text(tree, n); }
        else if (k == "east_asia_font") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.east_asia_font = vt_text(tree, n); }
        else if (k == "complex_script_font") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.complex_script_font = vt_text(tree, n); }
        else if (k == "color") { if (n.kind == OPENXML_VALUE_KIND_TEXT) out.color = vt_text(tree, n); }
        else if (k == "underline") {
            if (n.kind == OPENXML_VALUE_KIND_TEXT) out.underline = vt_text(tree, n);
            else if (n.kind == OPENXML_VALUE_KIND_BOOL) out.underline = n.integer_value ? "single" : "none";
        } else if (k == "bold") { if (n.kind == OPENXML_VALUE_KIND_BOOL) { out.has_bold = true; out.bold = (n.integer_value != 0); } }
        else if (k == "italic") { if (n.kind == OPENXML_VALUE_KIND_BOOL) { out.has_italic = true; out.italic = (n.integer_value != 0); } }
        else if (k == "strike") { if (n.kind == OPENXML_VALUE_KIND_BOOL) { out.has_strike = true; out.strike = (n.integer_value != 0); } }
        else if (k == "size_pt") {
            double pt = 0; if (vt_node_to_number(n, pt)) { out.has_size_pt100 = true; out.size_pt100 = static_cast<int32_t>(pt * 100.0); }
        } else if (k == "size_pt100") {
            if (n.kind == OPENXML_VALUE_KIND_INTEGER) { out.has_size_pt100 = true; out.size_pt100 = static_cast<int32_t>(n.integer_value); }
        }
    }
    return true;
}

static bool parse_deck_paragraphs_array(ox::Environment& env, const openxml_value_tree_t& tree, uint32_t arr_idx,
                                        ox::Vec<ox::DeckParagraphSpec>& out_paras,
                                        ox::Vec<ox::DeckRunSpec>& out_runs) noexcept {
    if (arr_idx >= tree.nodes.len) return false;
    const auto& arr = item<openxml_value_node_t>(tree.nodes, arr_idx);
    if (arr.kind != OPENXML_VALUE_KIND_ARRAY) return false;
    struct Range { uint32_t first, count; };
    ox::Vec<Range> run_ranges(env.memory, Budget::staging);
    for (uint32_t i = arr_idx + 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != arr_idx) continue;
        ox::DeckParagraphSpec p{};
        Range rr{static_cast<uint32_t>(out_runs.size()), 0};
        if (n.kind == OPENXML_VALUE_KIND_TEXT) {
            p.text = vt_text(tree, n);
        } else if (n.kind == OPENXML_VALUE_KIND_OBJECT) {
            for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
                const auto& c = item<openxml_value_node_t>(tree.nodes, j);
                if (c.parent_idx != i) continue;
                Text k = vt_key(tree, c);
                if (k == "text") { if (c.kind == OPENXML_VALUE_KIND_TEXT) p.text = vt_text(tree, c); }
                else if (k == "alignment") { if (c.kind == OPENXML_VALUE_KIND_TEXT) p.alignment = vt_text(tree, c); }
                else if (k == "level") { if (c.kind == OPENXML_VALUE_KIND_INTEGER && c.integer_value >= 0) { p.has_level = true; p.level = static_cast<uint32_t>(c.integer_value); } }
                else if (k == "margin_left_emu") { if (c.kind == OPENXML_VALUE_KIND_INTEGER) { p.has_margin_left_emu = true; p.margin_left_emu = c.integer_value; } }
                else if (k == "first_line_indent_emu") { if (c.kind == OPENXML_VALUE_KIND_INTEGER) { p.has_first_line_indent_emu = true; p.first_line_indent_emu = c.integer_value; } }
                else if (k == "bullet") { parse_deck_bullet_node(tree, j, p.bullet); }
                else if (k == "runs" && c.kind == OPENXML_VALUE_KIND_ARRAY) {
                    for (uint32_t ri = j + 1; ri < tree.nodes.len; ++ri) {
                        const auto& rn = item<openxml_value_node_t>(tree.nodes, ri);
                        if (rn.parent_idx != j) continue;
                        ox::DeckRunSpec rs{};
                        if (!parse_deck_run_node(tree, ri, rs)) return false;
                        if (!out_runs.push(rs)) return false;
                        ++rr.count;
                    }
                }
            }
        } else {
            return false;
        }
        if (!out_paras.push(p) || !run_ranges.push(rr)) return false;
    }
    for (std::size_t pi = 0; pi < out_paras.size(); ++pi) {
        if (run_ranges[pi].count > 0)
            out_paras[pi].runs = {out_runs.data() + run_ranges[pi].first, run_ranges[pi].count};
    }
    return true;
}

static bool parse_deck_connector_endpoint(const openxml_value_tree_t& tree, ox::DeckConnectorEndpointSpec& out) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_OBJECT) return false;
    bool has_x = false, has_y = false;
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        Text k = vt_key(tree, n);
        if (k == "shape_id" || k == "id") {
            if (n.kind != OPENXML_VALUE_KIND_INTEGER || n.integer_value <= 0 || n.integer_value > UINT32_MAX) return false;
            out.shape_id = static_cast<uint32_t>(n.integer_value);
        } else if (k == "name") {
            if (n.kind != OPENXML_VALUE_KIND_TEXT) return false;
            out.has_name = true;
            out.name = vt_text(tree, n);
        } else if (k == "site") {
            if (n.kind == OPENXML_VALUE_KIND_TEXT) out.site = vt_text(tree, n);
            else if (n.kind == OPENXML_VALUE_KIND_INTEGER && n.integer_value >= 0 && n.integer_value <= 3) {
                static constexpr Text sites[4] = {"top", "left", "bottom", "right"};
                out.site = sites[n.integer_value];
            }
        } else if (k == "x" || k == "x_emu") {
            double v = 0;
            if (!vt_node_to_number(n, v)) return false;
            out.x_emu = static_cast<int64_t>(std::llround(v));
            has_x = true;
        } else if (k == "y" || k == "y_emu") {
            double v = 0;
            if (!vt_node_to_number(n, v)) return false;
            out.y_emu = static_cast<int64_t>(std::llround(v));
            has_y = true;
        }
    }
    if (has_x && has_y) out.has_point = true;
    return out.shape_id > 0 || out.has_point;
}

static bool parse_deck_bind_slides(ox::Environment& env, const openxml_value_tree_t& tree,
                                   ox::SlabArena& arena, ox::Vec<ox::DeckBindSlideItemSpec>& out_slides,
                                   ox::Vec<ox::DeckPlaceholderBind>& out_phs) noexcept {
    if (!tree.nodes.len) return false;
    const auto& root = item<openxml_value_node_t>(tree.nodes, 0);
    if (root.kind != OPENXML_VALUE_KIND_ARRAY) return false;
    struct Range { uint32_t first, count; };
    ox::Vec<Range> ph_ranges(env.memory, Budget::staging);
    for (uint32_t i = 1; i < tree.nodes.len; ++i) {
        const auto& n = item<openxml_value_node_t>(tree.nodes, i);
        if (n.parent_idx != 0) continue;
        if (n.kind != OPENXML_VALUE_KIND_OBJECT) return false;
        ox::DeckBindSlideItemSpec s{};
        Range rr{static_cast<uint32_t>(out_phs.size()), 0};
        for (uint32_t j = i + 1; j < tree.nodes.len; ++j) {
            const auto& c = item<openxml_value_node_t>(tree.nodes, j);
            if (c.parent_idx != i) continue;
            Text k = vt_key(tree, c);
            if (k == "slide") {
                if (c.kind == OPENXML_VALUE_KIND_TEXT) { s.has_slide_locator = true; s.slide_locator = vt_text(tree, c); }
                else if (c.kind == OPENXML_VALUE_KIND_INTEGER && c.integer_value >= 0) {
                    char buf[32];
                    auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), static_cast<uint32_t>(c.integer_value));
                    if (ec != std::errc{}) return false;
                    Text kept;
                    if (keep_arena_text(arena, Text{buf, static_cast<std::size_t>(end - buf)}, kept) != OPENXML_OK) return false;
                    s.has_slide_locator = true;
                    s.slide_locator = kept;
                }
            } else if (k == "layout" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                s.has_layout = true; s.layout = vt_text(tree, c);
            } else if (k == "position" && c.kind == OPENXML_VALUE_KIND_INTEGER && c.integer_value >= 0) {
                s.has_position = true; s.position = static_cast<uint32_t>(c.integer_value);
            } else if (k == "title" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                s.has_title = true; s.title = vt_text(tree, c);
            } else if (k == "subtitle" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                s.has_subtitle = true; s.subtitle = vt_text(tree, c);
            } else if (k == "body" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                s.has_body = true; s.body = vt_text(tree, c);
            } else if (k == "notes" && c.kind == OPENXML_VALUE_KIND_TEXT) {
                s.has_notes = true; s.notes = vt_text(tree, c);
            } else if (k == "placeholders" && c.kind == OPENXML_VALUE_KIND_OBJECT) {
                for (uint32_t pi = j + 1; pi < tree.nodes.len; ++pi) {
                    const auto& pn = item<openxml_value_node_t>(tree.nodes, pi);
                    if (pn.parent_idx != j) continue;
                    ox::DeckPlaceholderBind pb{};
                    pb.role = vt_key(tree, pn);
                    if (pn.kind == OPENXML_VALUE_KIND_TEXT) pb.text = vt_text(tree, pn);
                    if (!out_phs.push(pb)) return false;
                    ++rr.count;
                }
            }
        }
        if (!out_slides.push(s) || !ph_ranges.push(rr)) return false;
    }
    for (std::size_t i = 0; i < out_slides.size(); ++i) {
        if (ph_ranges[i].count > 0)
            out_slides[i].placeholders = {out_phs.data() + ph_ranges[i].first, ph_ranges[i].count};
    }
    return true;
}

template<class Req>
static bool parse_deck_text_body_fields(ox::Environment& env, const Req& r, ox::DeckTextBodySpec& body,
                                        ox::Vec<ox::DeckParagraphSpec>& paras,
                                        ox::Vec<ox::DeckRunSpec>& runs,
                                        uint64_t b_text, uint64_t b_paras, uint64_t b_runs,
                                        uint64_t b_font, uint64_t b_ea, uint64_t b_cs,
                                        uint64_t b_ul, uint64_t b_align, uint64_t b_valign,
                                        uint64_t b_wrap, uint64_t b_afit, uint64_t b_insets,
                                        uint64_t b_bullet, uint64_t b_sz, uint64_t b_color,
                                        uint64_t b_bold, uint64_t b_italic, uint64_t b_strike) noexcept {
    const auto bits = r.present_bits[0];
    if (bits & b_text) body.text = text(r.text);
    if ((bits & b_paras) && r.paragraphs) {
        if (!parse_deck_paragraphs_array(env, *r.paragraphs, 0, paras, runs)) return false;
        body.paragraphs = {paras.data(), paras.size()};
    }
    if ((bits & b_runs) && r.runs && paras.size() == 0) {
        const auto& arr = item<openxml_value_node_t>(r.runs->nodes, 0);
        if (arr.kind != OPENXML_VALUE_KIND_ARRAY) return false;
        for (uint32_t i = 1; i < r.runs->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.runs->nodes, i);
            if (n.parent_idx != 0) continue;
            ox::DeckRunSpec rs{};
            if (!parse_deck_run_node(*r.runs, i, rs)) return false;
            if (!runs.push(rs)) return false;
        }
        body.runs = {runs.data(), runs.size()};
    }
    if (bits & b_font) body.default_run.font = text(r.font);
    if (bits & b_ea) body.default_run.east_asia_font = text(r.east_asia_font);
    if (bits & b_cs) body.default_run.complex_script_font = text(r.complex_script_font);
    if (bits & b_ul) body.default_run.underline = text(r.underline);
    if (bits & b_align) body.alignment = text(r.alignment);
    if (bits & b_valign) body.vertical_alignment = text(r.vertical_alignment);
    if (bits & b_wrap) body.word_wrap = text(r.word_wrap);
    if (bits & b_afit) body.auto_fit = text(r.auto_fit);
    if ((bits & b_insets) && r.insets && r.insets->nodes.len) {
        const auto& root = item<openxml_value_node_t>(r.insets->nodes, 0);
        if (root.kind == OPENXML_VALUE_KIND_OBJECT) {
            body.has_insets = true;
            for (uint32_t i = 1; i < r.insets->nodes.len; ++i) {
                const auto& n = item<openxml_value_node_t>(r.insets->nodes, i);
                if (n.parent_idx != 0) continue;
                double pt = 0;
                if (!vt_node_to_number(n, pt)) continue;
                const int64_t emu = static_cast<int64_t>(pt * 12700.0);
                Text k = vt_key(*r.insets, n);
                if (k == "left") body.ins_left_emu = emu;
                else if (k == "top") body.ins_top_emu = emu;
                else if (k == "right") body.ins_right_emu = emu;
                else if (k == "bottom") body.ins_bottom_emu = emu;
            }
        }
    }
    if ((bits & b_bullet) && r.bullet) parse_deck_bullet_node(*r.bullet, 0, body.bullet);
    if (bits & b_sz) { body.default_run.has_size_pt100 = true; body.default_run.size_pt100 = r.size_pt100; }
    if (bits & b_color) { body.default_run.has_color_rgba8 = true; body.default_run.color_rgba8 = r.color_rgba8; }
    if ((bits & b_bold) && r.bold != OPENXML_TRIBOOL_UNSET) { body.default_run.has_bold = true; body.default_run.bold = (r.bold == OPENXML_TRIBOOL_YES); }
    if ((bits & b_italic) && r.italic != OPENXML_TRIBOOL_UNSET) { body.default_run.has_italic = true; body.default_run.italic = (r.italic == OPENXML_TRIBOOL_YES); }
    if ((bits & b_strike) && r.strike != OPENXML_TRIBOOL_UNSET) { body.default_run.has_strike = true; body.default_run.strike = (r.strike == OPENXML_TRIBOOL_YES); }
    return true;
}

int deck_text_set_placeholder_text(openxml_doc_t& doc, const openxml_cmd_deck_set_placeholder_text_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckPlaceholderTextSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.placeholder_locator = text(r.placeholder_locator);
    if (bits & (UINT64_C(1) << 0)) { spec.has_text = true; spec.text = text(r.text); }
    ox::Vec<ox::DeckParagraphSpec> paras(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckRunSpec> runs(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 1)) && r.paragraphs) {
        if (!parse_deck_paragraphs_array(doc.env, *r.paragraphs, 0, paras, runs))
            return OPENXML_ERR_INVALID_ARGUMENT;
        spec.paragraphs = {paras.data(), paras.size()};
    }
    auto res = doc.set_deck_placeholder_text(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_set_shape_text(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_text_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetShapeTextSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if ((bits & (UINT64_C(1) << 19)) && r.append == OPENXML_TRIBOOL_YES) spec.append = true;
    ox::Vec<ox::DeckParagraphSpec> paras(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckRunSpec> runs(doc.env.memory, Budget::staging);
    if (!parse_deck_text_body_fields(doc.env, r, spec.body, paras, runs,
            UINT64_C(1) << 1, UINT64_C(1) << 2, UINT64_C(1) << 3,
            UINT64_C(1) << 4, UINT64_C(1) << 5, UINT64_C(1) << 6,
            UINT64_C(1) << 7, UINT64_C(1) << 8, UINT64_C(1) << 9,
            UINT64_C(1) << 10, UINT64_C(1) << 11, UINT64_C(1) << 12,
            UINT64_C(1) << 13, UINT64_C(1) << 17, UINT64_C(1) << 18,
            UINT64_C(1) << 20, UINT64_C(1) << 21, UINT64_C(1) << 22))
        return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.set_deck_shape_text(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_replace_text(openxml_doc_t& doc, const openxml_cmd_deck_replace_text_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckReplaceTextSpec spec{};
    spec.old_text = text(r.old);
    spec.new_text = text(r.replacement);
    if (bits & (UINT64_C(1) << 0)) spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 1)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 2)) { spec.has_expected_count = true; spec.expected_count = r.expected_count; }
    if ((bits & (UINT64_C(1) << 3)) && r.match_case == OPENXML_TRIBOOL_YES) spec.match_case = true;
    if ((bits & (UINT64_C(1) << 4)) && r.whole_word == OPENXML_TRIBOOL_YES) spec.whole_word = true;
    auto res = doc.replace_deck_text(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_add_text_box(openxml_doc_t& doc, const openxml_cmd_deck_add_text_box_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddTextBoxSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 1)) spec.name = text(r.name);
    if ((bits & (UINT64_C(1) << 15)) && r.shadow) {
        if (!parse_deck_shadow_tree(*r.shadow, spec.shadow)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    ox::Vec<ox::DeckParagraphSpec> paras(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckRunSpec> runs(doc.env.memory, Budget::staging);
    if (!parse_deck_text_body_fields(doc.env, r, spec.body, paras, runs,
            UINT64_C(1) << 2, UINT64_C(1) << 3, UINT64_C(1) << 4,
            UINT64_C(1) << 5, UINT64_C(1) << 6, UINT64_C(1) << 7,
            UINT64_C(1) << 8, UINT64_C(1) << 9, UINT64_C(1) << 10,
            UINT64_C(1) << 11, UINT64_C(1) << 12, UINT64_C(1) << 13,
            UINT64_C(1) << 14, UINT64_C(1) << 19, UINT64_C(1) << 20,
            UINT64_C(1) << 21, UINT64_C(1) << 22, UINT64_C(1) << 23))
        return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.add_deck_text_box(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_fill_template(openxml_doc_t& doc, const openxml_cmd_deck_fill_template_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckFillTemplateSpec spec{};
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckTemplateKV> kvs(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 0)) && r.data && r.data->nodes.len) {
        const auto& root = item<openxml_value_node_t>(r.data->nodes, 0);
        if (root.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        for (uint32_t i = 1; i < r.data->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.data->nodes, i);
            if (n.parent_idx != 0) continue;
            Text v{};
            if (n.kind == OPENXML_VALUE_KIND_TEXT) v = vt_text(*r.data, n);
            else if (n.kind == OPENXML_VALUE_KIND_INTEGER) {
                char buf[32];
                auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), n.integer_value);
                if (ec != std::errc{}) return OPENXML_ERR_INVALID_ARGUMENT;
                if (keep_arena_text(arena, Text{buf, static_cast<std::size_t>(end - buf)}, v) != OPENXML_OK)
                    return OPENXML_ERR_BUDGET_EXCEEDED;
            }
            if (!kvs.push({vt_key(*r.data, n), v})) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.data = {kvs.data(), kvs.size()};
    }
    ox::Vec<ox::DeckBindSlideItemSpec> slides(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckPlaceholderBind> phs(doc.env.memory, Budget::staging);
    if (bits & (UINT64_C(1) << 1)) {
        spec.has_slides = true;
        if (!r.slides || !parse_deck_bind_slides(doc.env, *r.slides, arena, slides, phs))
            return OPENXML_ERR_INVALID_ARGUMENT;
        spec.slides = {slides.data(), slides.size()};
    }
    auto res = doc.fill_deck_template(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_bind_slide_data(openxml_doc_t& doc, const openxml_cmd_deck_bind_slide_data_t& r, void* out) noexcept {
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckBindSlideItemSpec> slides(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckPlaceholderBind> phs(doc.env.memory, Budget::staging);
    if (!r.slides || !parse_deck_bind_slides(doc.env, *r.slides, arena, slides, phs))
        return OPENXML_ERR_INVALID_ARGUMENT;
    ox::DeckBindSlideDataSpec spec{{slides.data(), slides.size()}};
    auto res = doc.bind_deck_slide_data(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_text_set_list_style(openxml_doc_t& doc, const openxml_cmd_deck_set_list_style_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetListStyleSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (!r.bullet || !parse_deck_bullet_node(*r.bullet, 0, spec.bullet))
        return OPENXML_ERR_INVALID_ARGUMENT;
    ox::Vec<uint32_t> pidxs(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 0)) && r.paragraph_indices && r.paragraph_indices->nodes.len) {
        for (uint32_t i = 1; i < r.paragraph_indices->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.paragraph_indices->nodes, i);
            if (n.parent_idx != 0) continue;
            if (n.kind != OPENXML_VALUE_KIND_INTEGER || n.integer_value < 0)
                return OPENXML_ERR_INVALID_ARGUMENT;
            if (!pidxs.push(static_cast<uint32_t>(n.integer_value))) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.paragraph_indices = {pidxs.data(), pidxs.size()};
    }
    if (bits & (UINT64_C(1) << 1)) { spec.has_margin_left_emu = true; spec.margin_left_emu = r.margin_left_emu; }
    if (bits & (UINT64_C(1) << 2)) { spec.has_first_line_indent_emu = true; spec.first_line_indent_emu = r.first_line_indent_emu; }
    if (bits & (UINT64_C(1) << 3)) { spec.has_level = true; spec.level = r.level; }
    auto res = doc.set_deck_list_style(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_add_shape(openxml_doc_t& doc, const openxml_cmd_deck_add_shape_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddShapeSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) spec.preset = text(r.preset);
    if (bits & (UINT64_C(1) << 1)) parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 2)) spec.name = text(r.name);
    if ((bits & (UINT64_C(1) << 3)) && r.fill) {
        if (!parse_deck_fill_tree(*r.fill, spec.fill)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if ((bits & (UINT64_C(1) << 4)) && r.line) {
        if (!parse_deck_line_tree(*r.line, spec.line)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if ((bits & (UINT64_C(1) << 18)) && r.shadow) {
        if (!parse_deck_shadow_tree(*r.shadow, spec.shadow)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (bits & (UINT64_C(1) << 27)) {
        spec.has_corner_radius = true;
        spec.corner_radius = r.corner_radius;
    }
    if (bits & (UINT64_C(1) << 28)) {
        spec.has_corner_radius_emu = true;
        spec.corner_radius_emu = static_cast<int64_t>(r.corner_radius_pt100) * 127;
    }
    if (bits & (UINT64_C(1) << 29)) {
        spec.has_corner_radius_emu = true;
        spec.corner_radius_emu = r.corner_radius_emu;
    }
    ox::Vec<ox::DeckShapeAdjustment> adjs(doc.env.memory, Budget::staging);
    if ((bits & (UINT64_C(1) << 30)) && r.adjustments) {
        if (!r.adjustments->nodes.len) return OPENXML_ERR_INVALID_ARGUMENT;
        const auto& aroot = item<openxml_value_node_t>(r.adjustments->nodes, 0);
        if (aroot.kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
        for (uint32_t i = 1; i < r.adjustments->nodes.len; ++i) {
            const auto& n = item<openxml_value_node_t>(r.adjustments->nodes, i);
            if (n.parent_idx != 0) continue;
            Text k = vt_key(*r.adjustments, n);
            double dv = 0;
            if (k.empty() || !vt_node_to_number(n, dv)) return OPENXML_ERR_INVALID_ARGUMENT;
            if (!adjs.push({k, static_cast<int64_t>(std::llround(dv))})) return OPENXML_ERR_BUDGET_EXCEEDED;
        }
        spec.adjustments = {adjs.data(), adjs.size()};
    }
    ox::Vec<ox::DeckParagraphSpec> paras(doc.env.memory, Budget::staging);
    ox::Vec<ox::DeckRunSpec> runs(doc.env.memory, Budget::staging);
    if (!parse_deck_text_body_fields(doc.env, r, spec.body, paras, runs,
            UINT64_C(1) << 5, UINT64_C(1) << 6, UINT64_C(1) << 7,
            UINT64_C(1) << 8, UINT64_C(1) << 9, UINT64_C(1) << 10,
            UINT64_C(1) << 11, UINT64_C(1) << 12, UINT64_C(1) << 13,
            UINT64_C(1) << 14, UINT64_C(1) << 15, UINT64_C(1) << 16,
            UINT64_C(1) << 17, UINT64_C(1) << 22, UINT64_C(1) << 23,
            UINT64_C(1) << 24, UINT64_C(1) << 25, UINT64_C(1) << 26))
        return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.add_deck_shape(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_fill(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_fill_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetShapeFillSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if ((bits & (UINT64_C(1) << 0)) && r.fill) {
        if (!parse_deck_fill_tree(*r.fill, spec.fill)) return OPENXML_ERR_INVALID_ARGUMENT;
    } else {
        spec.fill.present = true;
        spec.fill.kind = "none";
    }
    auto res = doc.set_deck_shape_fill(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_shadow(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_shadow_t& r, void* out) noexcept {
    ox::DeckSetShapeShadowSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (!r.shadow || !parse_deck_shadow_tree(*r.shadow, spec.shadow))
        return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.set_deck_shape_shadow(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_geometry(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_geometry_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetShapeGeometrySpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) parse_deck_bounds(r.bounds, spec.bounds);
    if (bits & (UINT64_C(1) << 1)) { spec.has_rotation_deg = true; spec.rotation_deg = r.rotation; }
    if ((bits & (UINT64_C(1) << 2)) && r.flip_h != OPENXML_TRIBOOL_UNSET) { spec.has_flip_h = true; spec.flip_h = (r.flip_h == OPENXML_TRIBOOL_YES); }
    if ((bits & (UINT64_C(1) << 3)) && r.flip_v != OPENXML_TRIBOOL_UNSET) { spec.has_flip_v = true; spec.flip_v = (r.flip_v == OPENXML_TRIBOOL_YES); }
    auto res = doc.set_deck_shape_geometry(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_delete_shape(openxml_doc_t& doc, const openxml_cmd_deck_delete_shape_t& r, void* out) noexcept {
    auto res = doc.delete_deck_shape(doc.active_writer, text(r.shape_locator), doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_group_shapes(openxml_doc_t& doc, const openxml_cmd_deck_group_shapes_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::Vec<Text> locs(doc.env.memory, Budget::staging);
    for (uint32_t i = 0; i < r.shapes.len; ++i) {
        if (!locs.push(text(item<openxml_str_t>(r.shapes, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    ox::DeckGroupShapesSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.shapes = {locs.data(), locs.size()};
    if (bits & (UINT64_C(1) << 0)) spec.name = text(r.name);
    auto res = doc.group_deck_shapes(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_ungroup_shape(openxml_doc_t& doc, const openxml_cmd_deck_ungroup_shape_t& r, void* out) noexcept {
    auto res = doc.ungroup_deck_shape(doc.active_writer, text(r.slide_locator), text(r.shape_locator), doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_add_connector(openxml_doc_t& doc, const openxml_cmd_deck_add_connector_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckAddConnectorSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 0)) spec.preset = text(r.preset);
    if (bits & (UINT64_C(1) << 1)) spec.name = text(r.name);
    if (!r.start || !parse_deck_connector_endpoint(*r.start, spec.start)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!r.end || !parse_deck_connector_endpoint(*r.end, spec.end)) return OPENXML_ERR_INVALID_ARGUMENT;
    if ((bits & (UINT64_C(1) << 2)) && r.line) {
        if (!parse_deck_line_tree(*r.line, spec.line)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (bits & (UINT64_C(1) << 3)) spec.start_arrow = text(r.start_arrow);
    if (bits & (UINT64_C(1) << 4)) spec.end_arrow = text(r.end_arrow);
    auto res = doc.add_deck_connector(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_bind_connector(openxml_doc_t& doc, const openxml_cmd_deck_bind_connector_t& r, void* out) noexcept {
    ox::DeckBindConnectorSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.connector_id = r.connector_id;
    if (!r.start || !parse_deck_connector_endpoint(*r.start, spec.start)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!r.end || !parse_deck_connector_endpoint(*r.end, spec.end)) return OPENXML_ERR_INVALID_ARGUMENT;
    auto res = doc.bind_deck_connector(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_align_shapes(openxml_doc_t& doc, const openxml_cmd_deck_align_shapes_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::Vec<Text> locs(doc.env.memory, Budget::staging);
    for (uint32_t i = 0; i < r.shapes.len; ++i) {
        if (!locs.push(text(item<openxml_str_t>(r.shapes, i)))) return OPENXML_ERR_BUDGET_EXCEEDED;
    }
    ox::DeckAlignShapesSpec spec{};
    spec.slide_locator = text(r.slide_locator);
    spec.shapes = {locs.data(), locs.size()};
    spec.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 0)) spec.reference = text(r.reference);
    auto res = doc.align_deck_shapes(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_hyperlink(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_hyperlink_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetShapeHyperlinkSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    spec.kind = text(r.kind);
    if (bits & (UINT64_C(1) << 1)) spec.url = text(r.url);
    if (bits & (UINT64_C(1) << 2)) spec.tooltip = text(r.tooltip);
    if (bits & (UINT64_C(1) << 3)) { spec.has_target_slide_id = true; spec.target_slide_id = r.target_slide_id; }
    auto res = doc.set_deck_shape_hyperlink(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_zorder(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_zorder_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    const Text slide_loc = (bits & (UINT64_C(1) << 0)) ? text(r.slide_locator) : Text{};
    auto res = doc.set_deck_shape_zorder(doc.active_writer, text(r.shape_locator), slide_loc, r.action, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

int deck_shapes_layout_set_shape_metadata(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_metadata_t& r, void* out) noexcept {
    const auto bits = r.present_bits[0];
    ox::DeckSetShapeMetadataSpec spec{};
    spec.shape_locator = text(r.shape_locator);
    if (bits & (UINT64_C(1) << 0)) spec.slide_locator = text(r.slide_locator);
    if (bits & (UINT64_C(1) << 1)) { spec.has_alt_text = true; spec.alt_text = text(r.alt_text); }
    if (bits & (UINT64_C(1) << 2)) { spec.has_title = true; spec.title = text(r.title); }
    if ((bits & (UINT64_C(1) << 3)) && r.hidden != OPENXML_TRIBOOL_UNSET) { spec.has_hidden = true; spec.hidden = (r.hidden == OPENXML_TRIBOOL_YES); }
    auto res = doc.set_deck_shape_metadata(doc.active_writer, spec, doc.cancel);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return OPENXML_OK;
}

} // namespace ox::abi::cmd

#endif
