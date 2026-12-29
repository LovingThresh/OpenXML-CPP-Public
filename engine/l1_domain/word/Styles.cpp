/**
 * @file Styles.cpp
 * @brief Theme and style inheritance, effective run inspection and style authoring.
 */

#include "StyleResolution.hpp"

namespace ox::word_styles {

uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 0xFFu) noexcept {
    return (static_cast<uint32_t>(r) << 24) |
           (static_cast<uint32_t>(g) << 16) |
           (static_cast<uint32_t>(b) << 8) |
           static_cast<uint32_t>(a);
}

int32_t pt100_to_dxa(int32_t pt100) noexcept {
    // 1 pt = 20 dxa => pt100 / 5
    return (pt100 >= 0) ? (pt100 + 2) / 5 : (pt100 - 2) / 5;
}

uint32_t pt100_to_half_pt(int32_t pt100) noexcept {
    if (pt100 <= 0) return 2u;
    const int64_t hp = (static_cast<int64_t>(pt100) + 25) / 50;
    return hp <= 0 ? 2u : static_cast<uint32_t>(hp);
}

// ---------------------------------------------------------------------------
// Theme color palette (ECMA-376 DrawingML clrScheme + Word themeTint/themeShade)
// ---------------------------------------------------------------------------

struct ThemePalette {
    // 0:dk1, 1:lt1, 2:dk2, 3:lt2, 4..9:accent1..accent6, 10:hlink, 11:folHlink
    uint32_t rgb[12] = {
        0x000000u, 0xFFFFFFu, 0x44546Au, 0xE7E6E6u,
        0x4472C4u, 0xED7D31u, 0xA5A5A5u, 0xFFC000u,
        0x5B9BD5u, 0x70AD47u, 0x0563C1u, 0x954F72u
    };
    Text major_latin{"Calibri Light"};
    Text minor_latin{"Calibri"};
};

void parse_theme_palette(Environment& env, Text theme_xml, SlabArena& arena, ThemePalette& out, Cancel token) noexcept {
    StylePull pull;
    if (!pull.open(env.memory, theme_xml, {.cancel = token})) return;
    bool in_clr = false;
    unsigned clr_depth = 0;
    int cur_slot = -1;
    bool in_major = false;
    bool in_minor = false;
    for (;;) {
        auto e = pull.next();
        if (!e || e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && is_draw_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "clrScheme") {
                in_clr = true;
                clr_depth = e->depth;
            } else if (in_clr && e->depth == clr_depth + 1) {
                cur_slot = theme_slot_index(loc);
            } else if (in_clr && cur_slot >= 0 && (loc == "srgbClr" || loc == "sysClr")) {
                const Text hex = loc == "sysClr" ? any_attr(*e, "lastClr") : any_attr(*e, "val");
                uint8_t r{}, g{}, b{};
                if (parse_hex_rgb(hex, r, g, b)) {
                    out.rgb[cur_slot] = (static_cast<uint32_t>(r) << 16) |
                                        (static_cast<uint32_t>(g) << 8) |
                                        static_cast<uint32_t>(b);
                }
            } else if (loc == "majorFont") {
                in_major = true;
            } else if (loc == "minorFont") {
                in_minor = true;
            } else if (loc == "latin" && (in_major || in_minor)) {
                const Text tf = any_attr(*e, "typeface");
                if (!tf.empty()) {
                    if (auto cp = copy_text(arena, tf); cp) {
                        if (in_major) out.major_latin = *cp;
                        if (in_minor) out.minor_latin = *cp;
                    }
                }
            }
        } else if (e->kind == Kind::End && is_draw_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "clrScheme") { in_clr = false; cur_slot = -1; }
            else if (in_clr && e->depth == clr_depth + 1) { cur_slot = -1; }
            else if (loc == "majorFont") { in_major = false; }
            else if (loc == "minorFont") { in_minor = false; }
        }
    }
}

uint8_t apply_tint_channel(uint8_t c, uint8_t tint) noexcept {
    // ECMA-376 §17.3.2.6 themeTint: c' = round(c * (tint/255) + 255 * (1 - tint/255))
    const double t = static_cast<double>(tint) / 255.0;
    const double v = static_cast<double>(c) * t + 255.0 * (1.0 - t);
    const int iv = static_cast<int>(std::lround(v));
    return static_cast<uint8_t>(iv < 0 ? 0 : (iv > 255 ? 255 : iv));
}

uint8_t apply_shade_channel(uint8_t c, uint8_t shade) noexcept {
    // ECMA-376 §17.3.2.6 themeShade: c' = round(c * (shade/255))
    const double s = static_cast<double>(shade) / 255.0;
    const double v = static_cast<double>(c) * s;
    const int iv = static_cast<int>(std::lround(v));
    return static_cast<uint8_t>(iv < 0 ? 0 : (iv > 255 ? 255 : iv));
}

// Style resolution accumulator
struct ResolveAcc {
    Text font_family{"Calibri"};
    int32_t size_pt100{1100};
    uint32_t rgba{0x000000ffu};
    bool has_rgba{true};
    bool bold{false};
    bool italic{false};
    uint32_t source_layer{0};
    Text source_style_id{"Normal"};
};

bool apply_rpr(const ParsedRPr& rpr, const ThemePalette& theme, bool resolve_theme_rgba,
               uint32_t layer, Text layer_source_id, bool xor_toggle, ResolveAcc& acc) noexcept {
    bool touched = false;
    if (!rpr.font_family.empty()) {
        acc.font_family = rpr.font_family;
        touched = true;
    } else if (!rpr.theme_font.empty()) {
        acc.font_family = (rpr.theme_font.find("major") != Text::npos) ? theme.major_latin : theme.minor_latin;
        touched = true;
    }
    if (rpr.has_size) {
        acc.size_pt100 = rpr.size_pt100;
        touched = true;
    }
    if (rpr.color.present) {
        if (rpr.color.is_auto) {
            // Explicit w:val="auto" clears inherited theme/RGB color.
            acc.rgba = 0u;
            acc.has_rgba = false;
            touched = true;
        } else if (rpr.color.theme_slot >= 0) {
            if (resolve_theme_rgba) {
                const uint32_t base = theme.rgb[rpr.color.theme_slot];
                uint8_t r = static_cast<uint8_t>((base >> 16) & 0xFFu);
                uint8_t g = static_cast<uint8_t>((base >> 8) & 0xFFu);
                uint8_t b = static_cast<uint8_t>(base & 0xFFu);
                if (rpr.color.has_tint) {
                    r = apply_tint_channel(r, rpr.color.tint);
                    g = apply_tint_channel(g, rpr.color.tint);
                    b = apply_tint_channel(b, rpr.color.tint);
                }
                if (rpr.color.has_shade) {
                    r = apply_shade_channel(r, rpr.color.shade);
                    g = apply_shade_channel(g, rpr.color.shade);
                    b = apply_shade_channel(b, rpr.color.shade);
                }
                acc.rgba = pack_rgba(r, g, b);
                acc.has_rgba = true;
                touched = true;
            } else if (rpr.color.has_direct_rgb) {
                acc.rgba = pack_rgba(rpr.color.r, rpr.color.g, rpr.color.b);
                acc.has_rgba = true;
                touched = true;
            } else {
                acc.rgba = 0u;
                acc.has_rgba = false;
                touched = true;
            }
        } else if (rpr.color.has_direct_rgb) {
            acc.rgba = pack_rgba(rpr.color.r, rpr.color.g, rpr.color.b);
            acc.has_rgba = true;
            touched = true;
        }
    }
    // Toggle properties (ECMA-376 17.7.3.3): in styles, explicit false preserves
    // inherited state without touching source; true XOR-flips. In direct formatting,
    // both true and false apply unconditionally.
    if (rpr.bold == kTriYes) {
        acc.bold = xor_toggle ? !acc.bold : true;
        touched = true;
    } else if (rpr.bold == kTriNo && !xor_toggle) {
        acc.bold = false;
        touched = true;
    }
    if (rpr.italic == kTriYes) {
        acc.italic = xor_toggle ? !acc.italic : true;
        touched = true;
    } else if (rpr.italic == kTriNo && !xor_toggle) {
        acc.italic = false;
        touched = true;
    }
    if (touched && layer >= acc.source_layer) {
        acc.source_layer = layer;
        if (!layer_source_id.empty()) acc.source_style_id = layer_source_id;
    }
    return touched;
}

} // namespace ox::word_styles

namespace ox {

// ===========================================================================
// 1) word.styles.inspect — 7-Level Style Inheritance + XOR Toggle + Theme RGBA
// ===========================================================================

auto Document::inspect_word_style(Text target_locator, bool include_chain, bool resolve_theme_rgba,
                                  WordStyleInspectResult& out) const noexcept -> Expected<void> {
    using namespace word_styles;
    if (!packaged()) {
        if (target_locator != "run:0") return std::unexpected(InternalError::Stale);
        // The immutable snapshot stays pinned until inspect() copies the
        // strings into the ABI result. Avoid a staging slab for these views.
        out.style_id = style.name;
        out.font_family = style.font;
        out.source_style_id = include_chain ? style.name : Text{};
        out.font_size_pt100 = style.size_pt100;
        out.foreground_rgba8 = resolve_theme_rgba ? style.rgba : 0u;
        out.has_foreground = resolve_theme_rgba;
        out.source_layer = 0u;
        out.bold = style.bold ? kTriYes : kTriNo;
        out.italic = style.italic ? kTriYes : kTriNo;
        return {};
    }

    auto doc_uri = resolve_word_document_uri(*this, out.arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());

    // Load Theme
    ThemePalette theme{};
    auto theme_uri = resolve_word_rel_target(*this, out.arena, *doc_uri, kThemeRelType, "theme/theme1.xml", cancel);
    if (theme_uri) {
        if (auto tb = part(*theme_uri, cancel); tb) {
            parse_theme_palette(env, tb->text(), out.arena, theme, cancel);
        }
    }

    // Load Styles
    StyleSheetData ss(env);
    auto styles_uri = resolve_word_rel_target(*this, out.arena, *doc_uri, kStylesRelType, "styles.xml", cancel);
    if (styles_uri) {
        if (auto sb = part(*styles_uri, cancel); sb) {
            if (auto r = parse_styles_part(env, sb->text(), out.arena, ss, cancel); !r) return r;
        }
    }

    // Load Numbering
    NumberingData num_data(env);
    auto num_uri = resolve_word_rel_target(*this, out.arena, *doc_uri, kNumberingRelType, "numbering.xml", cancel);
    if (num_uri) {
        if (auto nb = part(*num_uri, cancel); nb) {
            if (auto r = parse_numbering_part(env, nb->text(), out.arena, num_data, cancel); !r) return r;
        }
    }

    // Determine target mode: style:<id>, run:<N>, p:<P>/r:<R>, p:<P>/num, p:<P>/mark, or p:<P>
    bool style_mode = false;
    Text style_mode_id{};
    bool global_run_mode = false;
    bool numbering_marker_mode = false;
    bool para_mark_mode = false;
    uint32_t target_global_run = 0;
    uint32_t target_p = 0;
    uint32_t target_r = 0;
    bool has_target_r = false;

    if (target_locator.size() > 6 && eq_ascii(target_locator.substr(0, 6), "style:")) {
        style_mode = true;
        style_mode_id = target_locator.substr(6);
        if (style_mode_id.empty() || !ss.find(style_mode_id)) return std::unexpected(InternalError::Stale);
    } else if (target_locator.size() > 4 && eq_ascii(target_locator.substr(0, 4), "run:")) {
        global_run_mode = true;
        if (!parse_u32(target_locator.substr(4), target_global_run)) return std::unexpected(InternalError::Stale);
    } else if (target_locator.size() > 2 && (target_locator[0] == 'p' || target_locator[0] == 'P') && target_locator[1] == ':') {
        const auto slash = target_locator.find('/');
        if (slash == Text::npos) {
            if (!parse_u32(target_locator.substr(2), target_p)) return std::unexpected(InternalError::Stale);
        } else {
            if (!parse_u32(target_locator.substr(2, slash - 2), target_p)) return std::unexpected(InternalError::Stale);
            const Text rest = target_locator.substr(slash + 1);
            if (eq_ascii(rest, "num") || eq_ascii(rest, "marker")) {
                numbering_marker_mode = true;
            } else if (eq_ascii(rest, "mark") || eq_ascii(rest, "pPr")) {
                para_mark_mode = true;
            } else if (rest.size() > 2 && (rest[0] == 'r' || rest[0] == 'R') && rest[1] == ':') {
                if (!parse_u32(rest.substr(2), target_r)) return std::unexpected(InternalError::Stale);
                has_target_r = true;
            } else {
                return std::unexpected(InternalError::Stale);
            }
        }
    } else {
        return std::unexpected(InternalError::Stale);
    }

    Text tbl_style_id{};
    Text p_style_id{};
    bool has_direct_num = false;
    uint32_t direct_num_id = 0;
    uint32_t direct_ilvl = 0;
    ParsedRPr p_direct_rpr{};
    ParsedRPr run_direct_rpr{};

    if (!style_mode) {
        // Scan word/document.xml for the target paragraph/run (including paragraphs inside tables!)
        StylePull pull;
        if (auto r = pull.open(env.memory, doc_blob->text(), {.cancel = cancel}); !r) return r;
        bool in_body = false;
        unsigned body_depth = 0;
        uint32_t para_count = 0;
        uint32_t global_run_count = 0;
        bool found_target = false;

        // Track enclosing table style (supports nested tables via depth stack up to 16)
        Text tbl_stack[16]{};
        unsigned tbl_depths[16]{};
        unsigned tbl_top = 0;
        bool in_tblpr = false;

        bool in_p = false;
        unsigned p_depth = 0;
        uint32_t cur_p_idx = 0;
        uint32_t cur_p_run_count = 0;
        bool in_ppr = false;
        bool in_ppr_rpr = false;
        bool in_ppr_numpr = false;
        Text cur_p_style{};
        bool cur_has_num = false;
        uint32_t cur_num_id = 0;
        uint32_t cur_ilvl = 0;
        ParsedRPr cur_p_rpr{};

        bool in_r = false;
        unsigned r_depth = 0;
        bool in_r_rpr = false;
        ParsedRPr cur_r_rpr{};
        bool capture_this_run = false;

        for (;;) {
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (!is_word_ns(e->ns())) continue;
            const Text loc = e->local();

            if (!in_body) {
                if (e->kind == Kind::Start && loc == "body") { in_body = true; body_depth = e->depth; }
                continue;
            }
            if (e->kind == Kind::End && e->depth == body_depth && loc == "body") break;

            if (e->kind == Kind::Start) {
                if (loc == "tbl") {
                    if (tbl_top < 16) {
                        tbl_stack[tbl_top] = {};
                        tbl_depths[tbl_top] = e->depth;
                        ++tbl_top;
                    }
                } else if (loc == "tblPr" && tbl_top > 0 && e->depth == tbl_depths[tbl_top - 1] + 1) {
                    in_tblpr = true;
                } else if (in_tblpr && loc == "tblStyle" && tbl_top > 0) {
                    auto cp = copy_text(out.arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    tbl_stack[tbl_top - 1] = *cp;
                } else if (loc == "p" && !in_p) {
                    in_p = true;
                    p_depth = e->depth;
                    cur_p_idx = para_count++;
                    cur_p_run_count = 0;
                    cur_p_style = {};
                    cur_has_num = false;
                    cur_num_id = 0;
                    cur_ilvl = 0;
                    cur_p_rpr = {};
                } else if (in_p && e->depth == p_depth + 1 && loc == "pPr") {
                    in_ppr = true;
                } else if (in_ppr && !in_ppr_rpr) {
                    if (loc == "pStyle") {
                        auto cp = copy_text(out.arena, w_attr(*e, "val"));
                        if (!cp) return std::unexpected(cp.error());
                        cur_p_style = *cp;
                    } else if (loc == "numPr") {
                        in_ppr_numpr = true;
                    } else if (in_ppr_numpr && loc == "numId") {
                        uint32_t nid = 0;
                        if (parse_u32(w_attr(*e, "val"), nid)) { cur_has_num = true; cur_num_id = nid; }
                    } else if (in_ppr_numpr && loc == "ilvl") {
                        parse_u32(w_attr(*e, "val"), cur_ilvl);
                    } else if (loc == "rPr") {
                        in_ppr_rpr = true;
                    }
                } else if (in_ppr_rpr) {
                    if (auto r = parse_rpr_element(*e, out.arena, cur_p_rpr); !r) return r;
                } else if (in_p && loc == "r" && !in_r) {
                    in_r = true;
                    r_depth = e->depth;
                    cur_r_rpr = {};
                    const uint32_t this_r = cur_p_run_count++;
                    const uint32_t this_g = global_run_count++;
                    capture_this_run = global_run_mode
                        ? (this_g == target_global_run)
                        : (!numbering_marker_mode && !para_mark_mode && cur_p_idx == target_p &&
                           (has_target_r ? (this_r == target_r) : (this_r == 0)));
                } else if (in_r && capture_this_run && loc == "rPr" && e->depth == r_depth + 1) {
                    in_r_rpr = true;
                } else if (in_r_rpr) {
                    if (auto r = parse_rpr_element(*e, out.arena, cur_r_rpr); !r) return r;
                }
            } else if (e->kind == Kind::End) {
                if (in_tblpr && loc == "tblPr") {
                    in_tblpr = false;
                } else if (loc == "tbl" && tbl_top > 0 && e->depth == tbl_depths[tbl_top - 1]) {
                    --tbl_top;
                } else if (in_ppr_rpr && loc == "rPr") {
                    in_ppr_rpr = false;
                } else if (in_ppr_numpr && loc == "numPr") {
                    in_ppr_numpr = false;
                } else if (in_ppr && loc == "pPr" && e->depth == p_depth + 1) {
                    in_ppr = false;
                } else if (in_r_rpr && loc == "rPr" && e->depth == r_depth + 1) {
                    in_r_rpr = false;
                } else if (in_r && loc == "r" && e->depth == r_depth) {
                    if (capture_this_run) {
                        tbl_style_id = tbl_top > 0 ? tbl_stack[tbl_top - 1] : Text{};
                        p_style_id = cur_p_style;
                        has_direct_num = cur_has_num;
                        direct_num_id = cur_num_id;
                        direct_ilvl = cur_ilvl;
                        p_direct_rpr = cur_p_rpr;
                        run_direct_rpr = cur_r_rpr;
                        found_target = true;
                        break;
                    }
                    in_r = false;
                    in_r_rpr = false;
                } else if (in_p && loc == "p" && e->depth == p_depth) {
                    if (!global_run_mode && !has_target_r && cur_p_idx == target_p) {
                        tbl_style_id = tbl_top > 0 ? tbl_stack[tbl_top - 1] : Text{};
                        p_style_id = cur_p_style;
                        has_direct_num = cur_has_num;
                        direct_num_id = cur_num_id;
                        direct_ilvl = cur_ilvl;
                        p_direct_rpr = cur_p_rpr;
                        found_target = true;
                        break;
                    }
                    in_p = false;
                    in_ppr = false;
                    in_ppr_rpr = false;
                    in_ppr_numpr = false;
                }
            }
        }
        if (!found_target) return std::unexpected(InternalError::Stale);
    }

    // 7-Level Resolution Pipeline
    ResolveAcc acc{};
    acc.rgba = resolve_theme_rgba ? 0x000000ffu : 0u;
    acc.has_rgba = resolve_theme_rgba;

    // Layer 1: Document Defaults
    apply_rpr(ss.doc_defaults, theme, resolve_theme_rgba, 1u, "docDefaults", false, acc);

    if (style_mode) {
        const ParsedStyleDef* def = ss.find(style_mode_id);
        const uint32_t layer = eq_ascii(def->type, "character") ? 5u
                             : eq_ascii(def->type, "table") ? 2u : 4u;
        const ParsedStyleDef* chain[kMaxStyleChainDepth]{};
        uint32_t count = 0;
        collect_style_chain(ss, style_mode_id, chain, count, out.cycle_detected, out.chain_truncated);
        for (uint32_t i = 0; i < count; ++i) {
            apply_rpr(chain[i]->rpr, theme, resolve_theme_rgba, layer, chain[i]->style_id, true, acc);
        }
        out.style_id = def->style_id;
    } else {
        // Layer 2: Table Style
        if (!tbl_style_id.empty()) {
            const ParsedStyleDef* chain[kMaxStyleChainDepth]{};
            uint32_t count = 0;
            collect_style_chain(ss, tbl_style_id, chain, count, out.cycle_detected, out.chain_truncated);
            for (uint32_t i = 0; i < count; ++i) {
                apply_rpr(chain[i]->rpr, theme, resolve_theme_rgba, 2u, chain[i]->style_id, true, acc);
            }
        }

        // Resolve paragraph style chain
        const Text eff_p_style = !p_style_id.empty() ? p_style_id
                               : (!ss.default_para_style.empty() ? ss.default_para_style : Text("Normal"));
        const ParsedStyleDef* p_chain[kMaxStyleChainDepth]{};
        uint32_t p_count = 0;
        collect_style_chain(ss, eff_p_style, p_chain, p_count, out.cycle_detected, out.chain_truncated);

        uint32_t eff_num_id = 0;
        uint32_t eff_ilvl = 0;
        for (uint32_t i = 0; i < p_count; ++i) {
            if (p_chain[i]->has_num_id) {
                eff_num_id = p_chain[i]->num_id;
                eff_ilvl = p_chain[i]->ilvl;
            }
        }
        if (has_direct_num) {
            eff_num_id = direct_num_id;
            eff_ilvl = direct_ilvl;
        }

        // Layer 4: Paragraph Style chain (root -> leaf, XOR toggle)
        for (uint32_t i = 0; i < p_count; ++i) {
            apply_rpr(p_chain[i]->rpr, theme, resolve_theme_rgba, 4u, p_chain[i]->style_id, true, acc);
        }

        if (numbering_marker_mode) {
            // Numbering symbol formatting (lvl/rPr) applies exclusively to the list marker.
            if (eff_num_id > 0) {
                if (const ParsedRPr* nrpr = num_data.find_rpr(eff_num_id, eff_ilvl)) {
                    if (apply_rpr(*nrpr, theme, resolve_theme_rgba, 3u, "numbering", false, acc)) {
                        acc.source_layer = 3u;
                        acc.source_style_id = "numbering";
                    }
                }
            }
            out.style_id = eff_p_style;
        } else if (para_mark_mode) {
            // Paragraph mark formatting (pPr/rPr) applies exclusively to the paragraph mark.
            apply_rpr(p_direct_rpr, theme, resolve_theme_rgba, 6u, "direct", false, acc);
            out.style_id = eff_p_style;
        } else {
            // Body run text: Layer 5 Character Style chain, then Layer 6 direct run rPr.
            // Numbering lvl/rPr and paragraph mark pPr/rPr do not pollute body run text.
            if (!run_direct_rpr.r_style.empty()) {
                const ParsedStyleDef* c_chain[kMaxStyleChainDepth]{};
                uint32_t c_count = 0;
                collect_style_chain(ss, run_direct_rpr.r_style, c_chain, c_count, out.cycle_detected, out.chain_truncated);
                for (uint32_t i = 0; i < c_count; ++i) {
                    apply_rpr(c_chain[i]->rpr, theme, resolve_theme_rgba, 5u, c_chain[i]->style_id, true, acc);
                }
            }
            apply_rpr(run_direct_rpr, theme, resolve_theme_rgba, 6u, "direct", false, acc);
            out.style_id = !run_direct_rpr.r_style.empty() ? run_direct_rpr.r_style : eff_p_style;
        }
    }

    auto fnt = copy_text(out.arena, acc.font_family);
    auto sid = copy_text(out.arena, out.style_id);
    auto src = include_chain ? copy_text(out.arena, acc.source_style_id) : Expected<Text>{Text{}};
    if (!fnt || !sid || !src) return std::unexpected(InternalError::BudgetExceeded);

    out.style_id = *sid;
    out.font_family = *fnt;
    out.source_style_id = *src;
    out.font_size_pt100 = acc.size_pt100;
    out.foreground_rgba8 = acc.has_rgba ? acc.rgba : 0u;
    out.has_foreground = acc.has_rgba;
    out.source_layer = acc.source_layer;
    out.bold = acc.bold ? kTriYes : kTriNo;
    out.italic = acc.italic ? kTriYes : kTriNo;
    return {};
}

// ===========================================================================
// 2) word.styles.define_style
// ===========================================================================

auto Document::define_word_style(HybridTxEngine* writer, const WordDefineStyleOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.style_id.empty()) return std::unexpected(InternalError::InvalidArgument);

    Text kind = opt.kind.empty() ? Text("paragraph") : opt.kind;
    if (!eq_ascii(kind, "paragraph") && !eq_ascii(kind, "character") &&
        !eq_ascii(kind, "table") && !eq_ascii(kind, "numbering")) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (!opt.based_on.empty() && opt.based_on == opt.style_id) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (opt.suppress_numbering == kTriYes && opt.has_num_id && opt.num_id > 0) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (opt.has_line_spacing && opt.line_spacing <= 0.0) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    auto word_ns = word_namespace(env, arena, doc_blob->text(), cancel);
    if (!word_ns) return std::unexpected(word_ns.error());
    auto styles_uri = resolve_word_rel_target(*this, arena, *doc_uri, kStylesRelType, "styles.xml", cancel);
    if (!styles_uri) return std::unexpected(styles_uri.error());

    const bool is_default_normal = eq_ascii(kind, "paragraph") && opt.style_id == "Normal";

    // Validate candidate style graph against direct/indirect cycles and max depth.
    auto existing_styles_blob = part(*styles_uri, cancel);
    Text emit_ns = *word_ns;
    Text emit_prefix{};
    ElementSpan styles_root{};
    ElementSpan existing_style_span{};
    bool found_existing = false;
    if (existing_styles_blob) {
        const Text sxml = existing_styles_blob->text();
        if (auto r = scan_word_root_span(env, arena, sxml, "styles", styles_root, emit_ns, emit_prefix, cancel); !r) {
            return std::unexpected(r.error());
        }
        StyleSheetData ss(env);
        if (auto r = parse_styles_part(env, sxml, arena, ss, cancel); !r) {
            return std::unexpected(r.error());
        }
        auto next_parent = [&](Text id) -> Text {
            if (id == opt.style_id) return opt.based_on;
            if (const ParsedStyleDef* d = ss.find(id)) return d->based_on;
            return {};
        };
        auto check_node = [&](Text start_id) -> bool {
            Text visited[kMaxStyleChainDepth + 1]{};
            uint32_t count = 0;
            bool touched_target = false;
            Text cur = start_id;
            while (!cur.empty()) {
                if (cur == opt.style_id) touched_target = true;
                for (uint32_t i = 0; i < count; ++i) {
                    if (visited[i] == cur) return !touched_target; // reject only cycles involving opt.style_id
                }
                if (count >= kMaxStyleChainDepth) return !touched_target; // reject only chains > max depth involving opt.style_id
                visited[count++] = cur;
                cur = next_parent(cur);
            }
            return true;
        };
        if (!check_node(opt.style_id)) return std::unexpected(InternalError::InvalidArgument);
        for (std::size_t i = 0; i < ss.styles.size(); ++i) {
            if (!check_node(ss.styles[i].style_id)) return std::unexpected(InternalError::InvalidArgument);
        }

        // Locate existing <style styleId="..."> span if present
        StylePull pull;
        if (auto r = pull.open(env.memory, sxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        const char* const base = sxml.data();
        bool in_target = false;
        unsigned target_depth = 0;
        for (;;) {
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (!is_word_ns(e->ns())) continue;
            if (e->kind == Kind::Start && e->local() == "style") {
                if (w_attr(*e, "styleId") == opt.style_id) {
                    in_target = true;
                    target_depth = e->depth;
                    existing_style_span.start_byte = static_cast<std::size_t>(e->bytes.data() - base);
                }
            } else if (e->kind == Kind::End && in_target && e->depth == target_depth && e->local() == "style") {
                existing_style_span.end_tag_start_byte = static_cast<std::size_t>(e->bytes.data() - base);
                existing_style_span.end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                existing_style_span.is_self_closing = e->bytes.empty();
                found_existing = true;
                break;
            }
        }
    }

    const Text pfx = expanded_word_prefix(emit_prefix);
    const bool need_ns_decl = existing_styles_blob && emit_prefix.empty();

    // Build the <style> XML element using the target part's prefix (binding xmlns:w only when target uses default ns).
    Writer st(env);
    write_word_start(st, pfx, "style");
    if (need_ns_decl) write_xmlns_word(st, emit_ns);
    st << " ";
    write_word_attr(st, pfx, "type");
    st << "=\"" << (eq_ascii(kind, "character") ? "character"
                    : eq_ascii(kind, "table") ? "table"
                    : eq_ascii(kind, "numbering") ? "numbering" : "paragraph")
       << "\" ";
    write_word_attr(st, pfx, is_default_normal ? "default" : "customStyle");
    st << "=\"1\" ";
    write_word_attr(st, pfx, "styleId");
    st << "=\"";
    write_xml_escaped(st, opt.style_id);
    st << "\">";

    write_word_start(st, pfx, "name");
    st << " ";
    write_word_attr(st, pfx, "val");
    st << "=\"";
    write_xml_escaped(st, opt.name.empty() ? opt.style_id : opt.name);
    st << "\"/>";

    if (!opt.based_on.empty()) {
        write_word_start(st, pfx, "basedOn");
        st << " ";
        write_word_attr(st, pfx, "val");
        st << "=\"";
        write_xml_escaped(st, opt.based_on);
        st << "\"/>";
    }
    if (!opt.next_style.empty()) {
        write_word_start(st, pfx, "next");
        st << " ";
        write_word_attr(st, pfx, "val");
        st << "=\"";
        write_xml_escaped(st, opt.next_style);
        st << "\"/>";
    }

    // Paragraph properties <pPr>
    const bool has_ppr = !opt.alignment.empty() || opt.has_line_spacing || !opt.line_spacing_rule.empty() ||
                         !opt.tab_stops.empty() || !opt.borders.empty() || !opt.fill.empty() ||
                         opt.has_space_before || opt.has_space_after || opt.has_indent_left ||
                         opt.has_indent_right || opt.has_first_line || opt.has_hanging ||
                         opt.has_num_id || opt.suppress_numbering == kTriYes ||
                         opt.keep_next != kTriUnset || opt.keep_lines != kTriUnset ||
                         opt.widow_control != kTriUnset || opt.page_break_before != kTriUnset;
    if (has_ppr && !eq_ascii(kind, "character")) {
        write_word_start(st, pfx, "pPr");
        st << ">";
        if (opt.keep_next == kTriYes) { write_word_start(st, pfx, "keepNext"); st << "/>"; }
        else if (opt.keep_next == kTriNo) { write_word_start(st, pfx, "keepNext"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }
        if (opt.keep_lines == kTriYes) { write_word_start(st, pfx, "keepLines"); st << "/>"; }
        else if (opt.keep_lines == kTriNo) { write_word_start(st, pfx, "keepLines"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }
        if (opt.page_break_before == kTriYes) { write_word_start(st, pfx, "pageBreakBefore"); st << "/>"; }
        else if (opt.page_break_before == kTriNo) { write_word_start(st, pfx, "pageBreakBefore"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }
        if (opt.widow_control == kTriYes) { write_word_start(st, pfx, "widowControl"); st << "/>"; }
        else if (opt.widow_control == kTriNo) { write_word_start(st, pfx, "widowControl"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }

        if (opt.suppress_numbering == kTriYes) {
            write_word_start(st, pfx, "numPr"); st << ">";
            write_word_start(st, pfx, "numId"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>";
            write_word_end(st, pfx, "numPr");
        } else if (opt.has_num_id) {
            write_word_start(st, pfx, "numPr"); st << ">";
            if (opt.has_ilvl) {
                write_word_start(st, pfx, "ilvl"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << opt.ilvl << "\"/>";
            }
            write_word_start(st, pfx, "numId"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << opt.num_id << "\"/>";
            write_word_end(st, pfx, "numPr");
        }

        if (!opt.borders.empty() && !eq_ascii(opt.borders, "none")) {
            write_word_start(st, pfx, "pBdr"); st << ">";
            write_word_start(st, pfx, "bottom"); st << " ";
            write_word_attr(st, pfx, "val"); st << "=\"single\" ";
            write_word_attr(st, pfx, "sz"); st << "=\"4\" ";
            write_word_attr(st, pfx, "space"); st << "=\"1\" ";
            write_word_attr(st, pfx, "color"); st << "=\"auto\"/>";
            write_word_end(st, pfx, "pBdr");
        }
        if (!opt.fill.empty() && !eq_ascii(opt.fill, "none")) {
            write_word_start(st, pfx, "shd"); st << " ";
            write_word_attr(st, pfx, "val"); st << "=\"clear\" ";
            write_word_attr(st, pfx, "color"); st << "=\"auto\" ";
            write_word_attr(st, pfx, "fill"); st << "=\"";
            write_xml_escaped(st, opt.fill);
            st << "\"/>";
        }
        if (!opt.tab_stops.empty()) {
            write_word_start(st, pfx, "tabs"); st << ">";
            for (const auto& ts : opt.tab_stops) {
                Text alg = ts.alignment.empty() ? Text("left") : ts.alignment;
                write_word_start(st, pfx, "tab"); st << " ";
                write_word_attr(st, pfx, "val"); st << "=\"" << alg << "\"";
                if (!ts.leader.empty()) {
                    st << " "; write_word_attr(st, pfx, "leader"); st << "=\"" << ts.leader << "\"";
                }
                st << " "; write_word_attr(st, pfx, "pos"); st << "=\"" << pt100_to_dxa(ts.position_pt100) << "\"/>";
            }
            write_word_end(st, pfx, "tabs");
        }
        if (opt.has_space_before || opt.has_space_after || opt.has_line_spacing) {
            write_word_start(st, pfx, "spacing");
            if (opt.has_space_before) { st << " "; write_word_attr(st, pfx, "before"); st << "=\"" << pt100_to_dxa(opt.space_before_pt100) << "\""; }
            if (opt.has_space_after) { st << " "; write_word_attr(st, pfx, "after"); st << "=\"" << pt100_to_dxa(opt.space_after_pt100) << "\""; }
            if (opt.has_line_spacing) {
                Text rule = opt.line_spacing_rule.empty() ? Text("auto") : opt.line_spacing_rule;
                int32_t line_val = 240;
                if (eq_ascii(rule, "exact") || eq_ascii(rule, "atLeast") || eq_ascii(rule, "at_least")) {
                    line_val = static_cast<int32_t>(std::lround(opt.line_spacing * 20.0));
                    if (eq_ascii(rule, "at_least")) rule = "atLeast";
                } else {
                    line_val = static_cast<int32_t>(std::lround(opt.line_spacing * 240.0));
                    rule = "auto";
                }
                st << " "; write_word_attr(st, pfx, "line"); st << "=\"" << line_val << "\" ";
                write_word_attr(st, pfx, "lineRule"); st << "=\"" << rule << "\"";
            }
            st << "/>";
        }
        if (opt.has_indent_left || opt.has_indent_right || opt.has_first_line || opt.has_hanging) {
            write_word_start(st, pfx, "ind");
            if (opt.has_indent_left) { st << " "; write_word_attr(st, pfx, "left"); st << "=\"" << pt100_to_dxa(opt.indent_left_pt100) << "\""; }
            if (opt.has_indent_right) { st << " "; write_word_attr(st, pfx, "right"); st << "=\"" << pt100_to_dxa(opt.indent_right_pt100) << "\""; }
            if (opt.has_hanging) { st << " "; write_word_attr(st, pfx, "hanging"); st << "=\"" << pt100_to_dxa(opt.hanging_pt100) << "\""; }
            else if (opt.has_first_line) { st << " "; write_word_attr(st, pfx, "firstLine"); st << "=\"" << pt100_to_dxa(opt.first_line_pt100) << "\""; }
            st << "/>";
        }
        if (!opt.alignment.empty()) {
            Text jc = opt.alignment;
            if (eq_ascii(jc, "justify")) jc = "both";
            write_word_start(st, pfx, "jc"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << jc << "\"/>";
        }
        write_word_end(st, pfx, "pPr");
    }

    // Run properties <rPr>
    const bool has_rpr = !opt.font.empty() || !opt.east_asia_font.empty() || !opt.complex_script_font.empty() ||
                         opt.bold != kTriUnset || opt.italic != kTriUnset || opt.has_color ||
                         opt.has_char_spacing || opt.has_size;
    if (has_rpr) {
        write_word_start(st, pfx, "rPr"); st << ">";
        if (!opt.font.empty() || !opt.east_asia_font.empty() || !opt.complex_script_font.empty()) {
            write_word_start(st, pfx, "rFonts");
            if (!opt.font.empty()) {
                st << " "; write_word_attr(st, pfx, "ascii"); st << "=\""; write_xml_escaped(st, opt.font);
                st << "\" "; write_word_attr(st, pfx, "hAnsi"); st << "=\""; write_xml_escaped(st, opt.font);
                st << "\"";
            }
            if (!opt.east_asia_font.empty()) {
                st << " "; write_word_attr(st, pfx, "eastAsia"); st << "=\""; write_xml_escaped(st, opt.east_asia_font); st << "\"";
            }
            if (!opt.complex_script_font.empty()) {
                st << " "; write_word_attr(st, pfx, "cs"); st << "=\""; write_xml_escaped(st, opt.complex_script_font); st << "\"";
            }
            st << "/>";
        }
        if (opt.bold == kTriYes) { write_word_start(st, pfx, "b"); st << "/>"; }
        else if (opt.bold == kTriNo) { write_word_start(st, pfx, "b"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }
        if (opt.italic == kTriYes) { write_word_start(st, pfx, "i"); st << "/>"; }
        else if (opt.italic == kTriNo) { write_word_start(st, pfx, "i"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"0\"/>"; }
        if (opt.has_color) {
            char hex[8];
            std::snprintf(hex, sizeof(hex), "%02X%02X%02X",
                          (opt.color_rgba8 >> 24) & 0xFFu,
                          (opt.color_rgba8 >> 16) & 0xFFu,
                          (opt.color_rgba8 >> 8) & 0xFFu);
            write_word_start(st, pfx, "color"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << Text(hex, 6) << "\"/>";
        }
        if (opt.has_char_spacing) {
            write_word_start(st, pfx, "spacing"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << pt100_to_dxa(opt.character_spacing_pt100) << "\"/>";
        }
        if (opt.has_size) {
            const uint32_t hp = pt100_to_half_pt(opt.size_pt100);
            write_word_start(st, pfx, "sz"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << hp << "\"/>";
            write_word_start(st, pfx, "szCs"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << hp << "\"/>";
        }
        write_word_end(st, pfx, "rPr");
    }

    if (!opt.vertical_alignment.empty() && eq_ascii(kind, "table")) {
        write_word_start(st, pfx, "tcPr"); st << ">";
        write_word_start(st, pfx, "vAlign"); st << " "; write_word_attr(st, pfx, "val"); st << "=\"" << opt.vertical_alignment << "\"/>";
        write_word_end(st, pfx, "tcPr");
    }

    write_word_end(st, pfx, "style");
    if (!st.good()) return std::unexpected(InternalError::BudgetExceeded);

    // Check if styles part exists
    if (existing_styles_blob) {
        const Text sxml = existing_styles_blob->text();
        Writer out(env);
        if (found_existing) {
            out.reserve(sxml.size() + st.text().size() + 64);
            out << sxml.substr(0, existing_style_span.start_byte)
                << st.text()
                << sxml.substr(existing_style_span.end_byte);
        } else if (auto r = append_element_content(sxml, styles_root, st.text(), out); !r) {
            return std::unexpected(r.error());
        }
        if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = write_xml(writer, *styles_uri, out.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        return 1u;
    }

    // Create minimal styles part (avoid duplicating Normal when Normal itself is being defined)
    Writer full(env);
    full << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         << "<w:styles xmlns:w=\"" << *word_ns << "\">"
         << R"(<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri"/><w:sz w:val="22"/><w:szCs w:val="22"/></w:rPr></w:rPrDefault><w:pPrDefault/></w:docDefaults>)";
    if (!is_default_normal) {
        full << R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)";
    }
    full << st.text() << "</w:styles>";
    if (!full.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    if (auto r = write_or_create_word_part(*this, parts_, writer, *doc_uri, *styles_uri, "styles.xml",
                                           kStylesRelType, kStylesContentType, full.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

} // namespace ox
