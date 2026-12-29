/**
 * @file RenderStyles.cpp
 * @brief Resolve theme, numbering and inherited formatting for render projections.
 */

#include "RenderStyles.hpp"

#if OPENXML_ENABLE_WORD

namespace ox::word_render {

int hex_val(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

bool parse_hex_u8(Text s, uint8_t& out) noexcept {
    if (s.size() != 2) return false;
    int hi = hex_val(s[0]), lo = hex_val(s[1]);
    if (hi < 0 || lo < 0) return false;
    out = static_cast<uint8_t>((hi << 4) | lo);
    return true;
}

bool parse_rgb_hex(Text s, uint8_t& r, uint8_t& g, uint8_t& b) noexcept {
    s = trim_ws(s);
    if (!s.empty() && s.front() == '#') s.remove_prefix(1);
    if (s.size() != 6) return false;
    return parse_hex_u8(s.substr(0, 2), r) &&
           parse_hex_u8(s.substr(2, 2), g) &&
           parse_hex_u8(s.substr(4, 2), b);
}

uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 0xFFu) noexcept {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

uint32_t map_style_kind(Text s) noexcept {
    if (word::equal(s, "paragraph")) return kStyleParagraph;
    if (word::equal(s, "character")) return kStyleCharacter;
    if (word::equal(s, "table")) return kStyleTable;
    if (word::equal(s, "numbering")) return kStyleNumbering;
    return kStyleUnknown;
}

void init_default_theme(ThemeData& t) noexcept {
    t.colors = {
        0x000000FFu, 0xFFFFFFFFu, 0x44546AFFu, 0xE7E6E6FFu,
        0x4472C4FFu, 0xED7D31FFu, 0xA5A5A5FFu, 0xFFC000FFu,
        0x5B9BD5FFu, 0x70AD47FFu, 0x0563C1FFu, 0x954F72FFu
    };
}

int32_t word_theme_slot(Text name) noexcept {
    if (word::equal(name, "dark1") || word::equal(name, "dk1") || word::equal(name, "text1") || word::equal(name, "tx1")) return 0;
    if (word::equal(name, "light1") || word::equal(name, "lt1") || word::equal(name, "background1") || word::equal(name, "bg1")) return 1;
    if (word::equal(name, "dark2") || word::equal(name, "dk2") || word::equal(name, "text2") || word::equal(name, "tx2")) return 2;
    if (word::equal(name, "light2") || word::equal(name, "lt2") || word::equal(name, "background2") || word::equal(name, "bg2")) return 3;
    if (word::equal(name, "accent1")) return 4;
    if (word::equal(name, "accent2")) return 5;
    if (word::equal(name, "accent3")) return 6;
    if (word::equal(name, "accent4")) return 7;
    if (word::equal(name, "accent5")) return 8;
    if (word::equal(name, "accent6")) return 9;
    if (word::equal(name, "hyperlink") || word::equal(name, "hlink")) return 10;
    if (word::equal(name, "followedHyperlink") || word::equal(name, "folHlink")) return 11;
    return -1;
}

uint32_t apply_word_tint_shade(uint32_t rgba, Text tint_hex, Text shade_hex) noexcept {
    uint8_t r = static_cast<uint8_t>((rgba >> 24) & 0xFFu);
    uint8_t g = static_cast<uint8_t>((rgba >> 16) & 0xFFu);
    uint8_t b = static_cast<uint8_t>((rgba >> 8) & 0xFFu);
    uint8_t a = static_cast<uint8_t>(rgba & 0xFFu);
    uint8_t tv = 0, sv = 0;
    if (parse_hex_u8(tint_hex, tv)) {
        double f = tv / 255.0;
        r = static_cast<uint8_t>(std::clamp(std::llround(r * f + 255.0 * (1.0 - f)), 0LL, 255LL));
        g = static_cast<uint8_t>(std::clamp(std::llround(g * f + 255.0 * (1.0 - f)), 0LL, 255LL));
        b = static_cast<uint8_t>(std::clamp(std::llround(b * f + 255.0 * (1.0 - f)), 0LL, 255LL));
    }
    if (parse_hex_u8(shade_hex, sv)) {
        double f = sv / 255.0;
        r = static_cast<uint8_t>(std::clamp(std::llround(r * f), 0LL, 255LL));
        g = static_cast<uint8_t>(std::clamp(std::llround(g * f), 0LL, 255LL));
        b = static_cast<uint8_t>(std::clamp(std::llround(b * f), 0LL, 255LL));
    }
    return pack_rgba(r, g, b, a);
}

auto load_theme(const Document& doc, SlabArena& arena, Text doc_uri, ThemeData& out, Cancel token) noexcept -> Expected<void> {
    out = {};
    init_default_theme(out);
    auto rel = word::relationship(doc, arena, doc_uri, "theme");
    if (!rel) return std::unexpected(rel.error());
    if (rel->empty()) return {};
    auto blob = doc.part(*rel, token);
    if (!blob) return std::unexpected(blob.error());
    out.uri = *rel;
    out.loaded = true;
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = token}); !r) return r;
    bool in_clr = false, in_major = false, in_minor = false;
    int32_t slot = -1;
    unsigned slot_d = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && is_draw_ns(ev->ns())) {
            Text loc = ev->local();
            if (loc == "theme") {
                if (auto result = word::copy_field(arena, ev->attr("name"), out.name); !result) return result;
            } else if (loc == "clrScheme") {
                in_clr = true;
            } else if (in_clr && slot < 0) {
                int32_t s = word_theme_slot(loc);
                if (s >= 0) { slot = s; slot_d = ev->depth; }
            } else if (slot >= 0) {
                uint8_t r = 0, g = 0, b = 0;
                if (loc == "srgbClr" && parse_rgb_hex(ev->attr("val"), r, g, b)) {
                    out.colors[static_cast<std::size_t>(slot)] = pack_rgba(r, g, b);
                } else if (loc == "sysClr" && parse_rgb_hex(ev->attr("lastClr"), r, g, b)) {
                    out.colors[static_cast<std::size_t>(slot)] = pack_rgba(r, g, b);
                }
            } else if (loc == "majorFont") {
                in_major = true;
            } else if (loc == "minorFont") {
                in_minor = true;
            } else if ((in_major || in_minor) && (loc == "latin" || loc == "ea")) {
                auto& family = in_major ? (loc == "latin" ? out.major_latin : out.major_ea)
                                        : (loc == "latin" ? out.minor_latin : out.minor_ea);
                if (auto r = word::copy_field(arena, ev->attr("typeface"), family); !r) return r;
            }
        } else if (ev->kind == Kind::End && is_draw_ns(ev->ns())) {
            Text loc = ev->local();
            if (slot >= 0 && ev->depth == slot_d) slot = -1;
            else if (loc == "clrScheme") in_clr = false;
            else if (loc == "majorFont") in_major = false;
            else if (loc == "minorFont") in_minor = false;
        }
    }
    return {};
}

Text resolve_theme_font(const ThemeData& t, Text theme_attr) noexcept {
    if (theme_attr.empty()) return {};
    if (word::equal(theme_attr, "majorHAnsi") || word::equal(theme_attr, "majorAscii")) return t.major_latin;
    if (word::equal(theme_attr, "minorHAnsi") || word::equal(theme_attr, "minorAscii")) return t.minor_latin;
    if (word::equal(theme_attr, "majorEastAsia")) return t.major_ea.empty() ? t.major_latin : t.major_ea;
    if (word::equal(theme_attr, "minorEastAsia")) return t.minor_ea.empty() ? t.minor_latin : t.minor_ea;
    return {};
}

// Missing optional attributes leave earlier values intact. The hAnsi
// fallback applies only if the primary font has not been set.
auto copy_attr(const opc::Event& e, SlabArena& arena, Text name, Text& out,
               Text fallback = {}) noexcept -> Expected<void> {
    Text value = w_attr(e, name);
    if (value.empty() && out.empty() && !fallback.empty()) value = w_attr(e, fallback);
    if (value.empty()) return {};
    return word::copy_field(arena, value, out);
}

auto copy_shading(const opc::Event& e, SlabArena& arena, auto& props) noexcept -> Expected<void> {
    if (auto r = copy_attr(e, arena, "fill", props.shd_fill); !r) return r;
    if (auto r = copy_attr(e, arena, "themeFill", props.shd_theme); !r) return r;
    if (auto r = copy_attr(e, arena, "themeFillTint", props.shd_tint); !r) return r;
    return copy_attr(e, arena, "themeFillShade", props.shd_shade);
}

auto parse_rpr_event(const opc::Event& e, SlabArena& arena, RawRPr& r) noexcept -> Expected<void> {
    Text loc = e.local();
    if (loc == "rStyle") {
        return word::copy_field(arena, w_attr(e, "val"), r.r_style);
    } else if (loc == "rFonts") {
        if (auto s = copy_attr(e, arena, "ascii", r.font, "hAnsi"); !s) return s;
        if (auto s = copy_attr(e, arena, "asciiTheme", r.font_theme, "hAnsiTheme"); !s) return s;
        if (auto s = copy_attr(e, arena, "eastAsia", r.ea_font); !s) return s;
        return copy_attr(e, arena, "eastAsiaTheme", r.ea_font_theme);
    } else if (loc == "sz") {
        int32_t v = 0;
        if (parse_i32_exact(w_attr(e, "val"), v) && v > 0) { r.size_half_pt = v; r.has_size = true; }
    } else if (loc == "color") {
        if (auto s = copy_attr(e, arena, "val", r.color_val); !s) return s;
        if (auto s = copy_attr(e, arena, "themeColor", r.color_theme); !s) return s;
        if (auto s = copy_attr(e, arena, "themeTint", r.color_tint); !s) return s;
        return copy_attr(e, arena, "themeShade", r.color_shade);
    } else if (loc == "shd") {
        return copy_shading(e, arena, r);
    } else if (loc == "u") {
        return copy_attr(e, arena, "val", r.underline);
    } else if (loc == "highlight") {
        return copy_attr(e, arena, "val", r.highlight);
    } else if (loc == "b") {
        r.bold = parse_toggle(e);
    } else if (loc == "i") {
        r.italic = parse_toggle(e);
    } else if (loc == "strike") {
        r.strike = parse_toggle(e);
    } else if (loc == "caps") {
        r.caps = parse_toggle(e);
    } else if (loc == "smallCaps") {
        r.small_caps = parse_toggle(e);
    } else if (loc == "vanish") {
        r.vanish = parse_toggle(e);
    }
    return {};
}

auto parse_ppr_event(const opc::Event& e, SlabArena& arena, RawPPr& p, bool in_numpr) noexcept -> Expected<void> {
    Text loc = e.local();
    if (in_numpr) {
        if (loc == "numId") {
            uint32_t v = 0;
            if (parse_u32_exact(w_attr(e, "val"), v)) { p.num_id = v; p.has_num_id = true; }
        } else if (loc == "ilvl") {
            uint32_t v = 0;
            if (parse_u32_exact(w_attr(e, "val"), v)) { p.ilvl = std::min(v, 8u); p.has_ilvl = true; }
        }
        return {};
    }
    if (loc == "pStyle") {
        return word::copy_field(arena, w_attr(e, "val"), p.p_style);
    } else if (loc == "jc") {
        uint32_t a = map_alignment(w_attr(e, "val"));
        if (a != kAlignUnknown) { p.alignment = a; p.has_alignment = true; }
    } else if (loc == "spacing") {
        int32_t v = 0;
        if (parse_i32_exact(w_attr(e, "before"), v)) { p.space_before_dxa = v; p.has_before = true; }
        if (parse_i32_exact(w_attr(e, "after"), v)) { p.space_after_dxa = v; p.has_after = true; }
        if (parse_i32_exact(w_attr(e, "line"), v)) { p.line_dxa = v; p.has_line = true; }
    } else if (loc == "ind") {
        int32_t v = 0;
        if (parse_i32_exact(w_attr(e, "left"), v) || parse_i32_exact(w_attr(e, "start"), v)) {
            p.indent_left_dxa = v; p.has_left = true;
        }
        if (parse_i32_exact(w_attr(e, "right"), v) || parse_i32_exact(w_attr(e, "end"), v)) {
            p.indent_right_dxa = v; p.has_right = true;
        }
        if (parse_i32_exact(w_attr(e, "firstLine"), v)) {
            p.first_line_dxa = v; p.has_first_line = true;
            p.hanging_dxa = 0; p.has_hanging = false;
        }
        if (parse_i32_exact(w_attr(e, "hanging"), v)) {
            p.hanging_dxa = v; p.has_hanging = true;
            p.first_line_dxa = 0; p.has_first_line = false;
        }
    } else if (loc == "shd") {
        return copy_shading(e, arena, p);
    } else if (loc == "outlineLvl") {
        uint32_t v = 0;
        if (parse_u32_exact(w_attr(e, "val"), v)) { p.outline_level = v; p.has_outline = true; }
    } else if (loc == "keepNext") {
        p.keep_next = parse_toggle(e);
    } else if (loc == "keepLines") {
        p.keep_lines = parse_toggle(e);
    } else if (loc == "pageBreakBefore") {
        p.page_break_before = parse_toggle(e);
    } else if (loc == "widowControl") {
        p.widow_control = parse_toggle(e);
    } else if (loc == "bidi") {
        p.bidi = parse_toggle(e);
    }
    return {};
}

auto load_styles(const Document& doc, SlabArena& arena, Text doc_uri, StyleSheet& ss, Cancel token) noexcept -> Expected<void> {
    auto rel = word::relationship(doc, arena, doc_uri, "styles");
    if (!rel) return std::unexpected(rel.error());
    if (rel->empty()) return {};
    auto blob = doc.part(*rel, token);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = token}); !r) return r;
    bool in_doc_def = false, in_def_rpr = false, in_def_ppr = false, in_def_numpr = false;
    bool in_style = false, in_st_ppr = false, in_st_rpr = false, in_st_numpr = false;
    unsigned st_d = 0, ppr_d = 0, rpr_d = 0, num_d = 0;
    RawStyle cur{};
    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (!word::word_ns(ev->ns())) continue;
        Text loc = ev->local();
        if (ev->kind == Kind::Start) {
            if (loc == "docDefaults") { in_doc_def = true; }
            else if (in_doc_def && loc == "rPrDefault") {}
            else if (in_doc_def && loc == "pPrDefault") {}
            else if (in_doc_def && loc == "rPr" && !in_def_rpr) { in_def_rpr = true; rpr_d = ev->depth; }
            else if (in_doc_def && loc == "pPr" && !in_def_ppr) { in_def_ppr = true; ppr_d = ev->depth; }
            else if (in_def_ppr && loc == "numPr" && !in_def_numpr) { in_def_numpr = true; num_d = ev->depth; }
            else if (in_def_rpr) {
                if (auto r = parse_rpr_event(*ev, arena, ss.default_rpr); !r) return r;
            } else if (in_def_ppr) {
                if (auto r = parse_ppr_event(*ev, arena, ss.default_ppr, in_def_numpr); !r) return r;
            } else if (loc == "style" && !in_style) {
                in_style = true; st_d = ev->depth; cur = {};
                cur.kind = map_style_kind(w_attr(*ev, "type"));
                if (auto result = word::copy_field(arena, w_attr(*ev, "styleId"), cur.style_id); !result) return result;
                Text def = w_attr(*ev, "default");
                cur.is_default = (word::equal(def, "1") || word::equal(def, "true"));
                Text cust = w_attr(*ev, "customStyle");
                cur.is_custom = (word::equal(cust, "1") || word::equal(cust, "true"));
            } else if (in_style) {
                if (loc == "name" && !in_st_ppr && !in_st_rpr) {
                    if (auto result = word::copy_field(arena, w_attr(*ev, "val"), cur.name); !result) return result;
                } else if (loc == "basedOn" && !in_st_ppr && !in_st_rpr) {
                    if (auto result = word::copy_field(arena, w_attr(*ev, "val"), cur.based_on); !result) return result;
                } else if (loc == "next" && !in_st_ppr && !in_st_rpr) {
                    if (auto result = word::copy_field(arena, w_attr(*ev, "val"), cur.next_style); !result) return result;
                } else if (loc == "pPr" && !in_st_ppr && !in_st_rpr) {
                    in_st_ppr = true; ppr_d = ev->depth;
                } else if (loc == "rPr" && !in_st_rpr) {
                    in_st_rpr = true; rpr_d = ev->depth;
                } else if (in_st_ppr && !in_st_rpr && loc == "numPr" && !in_st_numpr) {
                    in_st_numpr = true; num_d = ev->depth;
                } else if (in_st_rpr) {
                    if (auto r = parse_rpr_event(*ev, arena, cur.rpr); !r) return r;
                } else if (in_st_ppr) {
                    if (auto r = parse_ppr_event(*ev, arena, cur.ppr, in_st_numpr); !r) return r;
                }
            }
        } else if (ev->kind == Kind::End) {
            if (in_def_numpr && ev->depth == num_d) in_def_numpr = false;
            else if (in_def_rpr && ev->depth == rpr_d) in_def_rpr = false;
            else if (in_def_ppr && ev->depth == ppr_d) in_def_ppr = false;
            else if (in_doc_def && loc == "docDefaults") in_doc_def = false;
            else if (in_st_numpr && ev->depth == num_d) in_st_numpr = false;
            else if (in_st_rpr && ev->depth == rpr_d) in_st_rpr = false;
            else if (in_st_ppr && ev->depth == ppr_d) in_st_ppr = false;
            else if (in_style && ev->depth == st_d) {
                if (!cur.style_id.empty()) {
                    if (!ss.styles.push(cur)) return word::budget;
                }
                in_style = false;
            }
        }
    }
    return ss.freeze(doc.env, token);
}

bool resolve_color(const ThemeData& theme, bool use_theme, Text val, Text theme_attr,
                   Text tint_hex, Text shade_hex, uint32_t& out_rgba) noexcept {
    uint8_t r = 0, g = 0, b = 0;
    if (use_theme && !theme_attr.empty()) {
        int32_t slot = word_theme_slot(theme_attr);
        if (slot >= 0) {
            out_rgba = apply_word_tint_shade(theme.colors[static_cast<std::size_t>(slot)], tint_hex, shade_hex);
            return true;
        }
    }
    if (!val.empty() && !word::equal(val, "auto") && parse_rgb_hex(val, r, g, b)) {
        out_rgba = pack_rgba(r, g, b);
        return true;
    }
    return false;
}

void apply_rpr_layer(ResolvedR& dst, const RawRPr& src, const ThemeData& theme,
                     uint32_t layer, Text style_id, bool use_theme_rgba, bool xor_toggle) noexcept {
    bool touched = false;
    if (!src.font.empty()) { dst.font_family = src.font; touched = true; }
    else if (!src.font_theme.empty()) {
        Text tf = resolve_theme_font(theme, src.font_theme);
        if (!tf.empty()) { dst.font_family = tf; touched = true; }
    }
    if (!src.ea_font.empty()) { dst.east_asia_font = src.ea_font; touched = true; }
    else if (!src.ea_font_theme.empty()) {
        Text tf = resolve_theme_font(theme, src.ea_font_theme);
        if (!tf.empty()) { dst.east_asia_font = tf; touched = true; }
    }
    if (src.has_size) { dst.font_size_pt100 = src.size_half_pt * 50; touched = true; }
    if (!src.underline.empty()) { dst.underline = src.underline; touched = true; }
    if (!src.highlight.empty()) { dst.highlight = src.highlight; touched = true; }
    uint32_t rgba = 0;
    if (resolve_color(theme, use_theme_rgba, src.color_val, src.color_theme, src.color_tint, src.color_shade, rgba)) {
        dst.foreground_rgba8 = rgba;
        dst.has_foreground = true;
        touched = true;
    }
    uint32_t shd = 0;
    if (resolve_color(theme, use_theme_rgba, src.shd_fill, src.shd_theme, src.shd_tint, src.shd_shade, shd)) {
        dst.shading_rgba8 = shd;
        dst.has_shading = true;
        touched = true;
    }
    auto apply_tog = [&](uint8_t& field, uint8_t v) {
        if (v == kTriUnset) return;
        touched = true;
        if (xor_toggle && v == kTriYes) {
            field = (field == kTriYes) ? kTriNo : kTriYes;
        } else {
            field = v;
        }
    };
    apply_tog(dst.bold, src.bold);
    apply_tog(dst.italic, src.italic);
    apply_tog(dst.strike, src.strike);
    apply_tog(dst.caps, src.caps);
    apply_tog(dst.small_caps, src.small_caps);
    apply_tog(dst.vanish, src.vanish);
    if (touched) {
        dst.source_layer = layer;
        if (!style_id.empty()) dst.source_style_id = style_id;
    }
}

void apply_ppr_layer(ResolvedP& dst, const RawPPr& src) noexcept {
    if (src.has_alignment) dst.alignment = src.alignment;
    if (src.has_before) dst.space_before_pt100 = dxa_to_pt100(src.space_before_dxa);
    if (src.has_after) dst.space_after_pt100 = dxa_to_pt100(src.space_after_dxa);
    if (src.has_line) dst.line_spacing_pt100 = dxa_to_pt100(src.line_dxa);
    if (src.has_left) dst.indent_left_pt100 = dxa_to_pt100(src.indent_left_dxa);
    if (src.has_right) dst.indent_right_pt100 = dxa_to_pt100(src.indent_right_dxa);
    if (src.has_first_line) {
        dst.first_line_pt100 = dxa_to_pt100(src.first_line_dxa);
        dst.hanging_pt100 = 0;
    }
    if (src.has_hanging) {
        dst.hanging_pt100 = dxa_to_pt100(src.hanging_dxa);
        dst.first_line_pt100 = 0;
    }
    if (src.has_num_id) { dst.num_id = src.num_id; dst.has_numbering = true; }
    if (src.has_ilvl) dst.ilvl = src.ilvl;
    if (src.has_outline) dst.outline_level = src.outline_level;
    if (src.keep_next != kTriUnset) dst.keep_next = (src.keep_next == kTriYes);
    if (src.keep_lines != kTriUnset) dst.keep_lines = (src.keep_lines == kTriYes);
    if (src.page_break_before != kTriUnset) dst.page_break_before = (src.page_break_before == kTriYes);
    if (src.widow_control != kTriUnset) dst.widow_control = (src.widow_control == kTriYes);
    if (src.bidi != kTriUnset) dst.bidi = (src.bidi == kTriYes);
}

auto load_numbering(const Document& doc, SlabArena& arena, Text doc_uri, NumberingModel& nm, Cancel token) noexcept -> Expected<void> {
    auto rel = word::relationship(doc, arena, doc_uri, "numbering");
    if (!rel) return std::unexpected(rel.error());
    if (rel->empty()) return {};
    auto blob = doc.part(*rel, token);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = token}); !r) return r;
    bool in_abs = false, in_num = false, in_lvl = false, in_ov = false;
    bool in_ppr = false, in_rpr = false, in_numpr = false;
    unsigned abs_d = 0, num_d = 0, lvl_d = 0, ov_d = 0, ppr_d = 0, rpr_d = 0;
    uint32_t cur_abs = 0, cur_num = 0;
    NumLevel cur_lvl{};
    NumOverride cur_ov{};
    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (!word::word_ns(ev->ns())) continue;
        Text loc = ev->local();
        if (ev->kind == Kind::Start) {
            if (loc == "abstractNum" && !in_abs) {
                in_abs = true; abs_d = ev->depth;
                parse_u32_exact(w_attr(*ev, "abstractNumId"), cur_abs);
            } else if (loc == "num" && !in_num) {
                in_num = true; num_d = ev->depth; cur_num = 0;
                parse_u32_exact(w_attr(*ev, "numId"), cur_num);
            } else if (in_num && loc == "abstractNumId") {
                uint32_t aid = 0;
                if (parse_u32_exact(w_attr(*ev, "val"), aid) && cur_num > 0) {
                    if (!nm.nums.push({cur_num, aid})) return word::budget;
                }
            } else if (in_num && loc == "lvlOverride" && !in_ov) {
                in_ov = true; ov_d = ev->depth; cur_ov = {};
                cur_ov.num_id = cur_num;
                parse_u32_exact(w_attr(*ev, "ilvl"), cur_ov.ilvl);
            } else if (in_ov && loc == "startOverride") {
                uint32_t sv = 1;
                if (parse_u32_exact(w_attr(*ev, "val"), sv)) {
                    cur_ov.start_override = sv;
                    cur_ov.has_start_override = true;
                }
            } else if ((in_abs || in_ov) && loc == "lvl" && !in_lvl) {
                in_lvl = true; lvl_d = ev->depth; cur_lvl = {};
                cur_lvl.abstract_num_id = cur_abs;
                parse_u32_exact(w_attr(*ev, "ilvl"), cur_lvl.ilvl);
            } else if (in_lvl) {
                if (loc == "pPr" && !in_ppr) { in_ppr = true; ppr_d = ev->depth; }
                else if (loc == "rPr" && !in_rpr) { in_rpr = true; rpr_d = ev->depth; }
                else if (in_ppr && loc == "numPr") in_numpr = true;
                else if (in_ppr) {
                    if (auto r = parse_ppr_event(*ev, arena, cur_lvl.ppr, in_numpr); !r) return r;
                }
                else if (in_rpr) {
                    if (auto r = parse_rpr_event(*ev, arena, cur_lvl.rpr); !r) return r;
                    if (loc == "rFonts" && !cur_lvl.rpr.font.empty()) cur_lvl.font_family = cur_lvl.rpr.font;
                } else if (loc == "start") parse_u32_exact(w_attr(*ev, "val"), cur_lvl.start);
                else if (loc == "lvlRestart") parse_u32_exact(w_attr(*ev, "val"), cur_lvl.restart_level);
                else if (loc == "numFmt") {
                    if (auto result = word::copy_field(arena, w_attr(*ev, "val"), cur_lvl.num_fmt); !result) return result;
                } else if (loc == "lvlText") {
                    if (auto result = word::copy_field(arena, w_attr(*ev, "val"), cur_lvl.lvl_text); !result) return result;
                }
            }
        } else if (ev->kind == Kind::End) {
            if (in_ppr && loc == "numPr") in_numpr = false;
            else if (in_ppr && ev->depth == ppr_d) in_ppr = false;
            else if (in_rpr && ev->depth == rpr_d) in_rpr = false;
            else if (in_lvl && ev->depth == lvl_d) {
                cur_lvl.indent_left_pt100 = cur_lvl.ppr.has_left ? dxa_to_pt100(cur_lvl.ppr.indent_left_dxa) : 0;
                cur_lvl.hanging_pt100 = cur_lvl.ppr.has_hanging ? dxa_to_pt100(cur_lvl.ppr.hanging_dxa) : 0;
                if (in_ov) { cur_ov.has_level = true; cur_ov.level = cur_lvl; }
                else { if (!nm.levels.push(cur_lvl)) return word::budget; }
                in_lvl = false;
            } else if (in_ov && ev->depth == ov_d) {
                if (!nm.overrides.push(cur_ov)) return word::budget;
                in_ov = false;
            } else if (in_num && ev->depth == num_d) {
                in_num = false;
            } else if (in_abs && ev->depth == abs_d) {
                in_abs = false;
            }
        }
    }
    return {};
}

auto format_counter(String& out, uint32_t value, Text fmt) noexcept -> Expected<void> {
    if (fmt == "none") return {};
    if (fmt == "lowerLetter" || fmt == "upperLetter") {
        if (value == 0) value = 1;
        char ch = static_cast<char>((fmt == "upperLetter" ? 'A' : 'a') + ((value - 1u) % 26u));
        uint32_t rep = ((value - 1u) / 26u) + 1u;
        for (uint32_t i = 0; i < std::min(rep, 8u); ++i)
            if (auto r = out.push(ch); !r) return r;
        return {};
    }
    if (fmt == "lowerRoman" || fmt == "upperRoman") {
        struct R { uint32_t v; const char* u; const char* l; };
        static constexpr R kTbl[] = {
            {1000,"M","m"},{900,"CM","cm"},{500,"D","d"},{400,"CD","cd"},
            {100,"C","c"},{90,"XC","xc"},{50,"L","l"},{40,"XL","xl"},
            {10,"X","x"},{9,"IX","ix"},{5,"V","v"},{4,"IV","iv"},{1,"I","i"}
        };
        uint32_t rem = value == 0 ? 1u : std::min(value, 3999u);
        const bool upper = (fmt == "upperRoman");
        for (const auto& e : kTbl) {
            const Text digits = upper ? Text(e.u) : Text(e.l);
            while (rem >= e.v) {
                if (auto r = out.append(digits.data(), digits.size()); !r) return r;
                rem -= e.v;
            }
        }
        return {};
    }
    char buf[32];
    int n = std::snprintf(buf, sizeof(buf), "%u", value);
    if (n <= 0) return word::invalid;
    return out.append(buf, static_cast<std::size_t>(n));
}

// Xml::parse already copied every attribute into the projection's output arena.
void parse_xml_ppr_into(const word::Xml& x, uint32_t ppr_node, RawPPr& p) noexcept {
    if (ppr_node == word::none) return;
    for (uint32_t i = ppr_node + 1; i < x[ppr_node].next; i = x[i].next) {
        if (!word::word_ns(x[i].ns)) continue;
        Text nm = x[i].name;
        if (nm == "pStyle") {
            p.p_style = x.w(i, "val");
        } else if (nm == "jc") {
            uint32_t a = map_alignment(x.w(i, "val"));
            if (a != kAlignUnknown) { p.alignment = a; p.has_alignment = true; }
        } else if (nm == "spacing") {
            int32_t v = 0;
            if (parse_i32_exact(x.w(i, "before"), v)) { p.space_before_dxa = v; p.has_before = true; }
            if (parse_i32_exact(x.w(i, "after"), v)) { p.space_after_dxa = v; p.has_after = true; }
            if (parse_i32_exact(x.w(i, "line"), v)) { p.line_dxa = v; p.has_line = true; }
        } else if (nm == "ind") {
            int32_t v = 0;
            if (parse_i32_exact(x.w(i, "left"), v) || parse_i32_exact(x.w(i, "start"), v)) {
                p.indent_left_dxa = v; p.has_left = true;
            }
            if (parse_i32_exact(x.w(i, "right"), v) || parse_i32_exact(x.w(i, "end"), v)) {
                p.indent_right_dxa = v; p.has_right = true;
            }
            if (parse_i32_exact(x.w(i, "firstLine"), v)) {
                p.first_line_dxa = v; p.has_first_line = true; p.has_hanging = false; p.hanging_dxa = 0;
            }
            if (parse_i32_exact(x.w(i, "hanging"), v)) {
                p.hanging_dxa = v; p.has_hanging = true; p.has_first_line = false; p.first_line_dxa = 0;
            }
        } else if (nm == "outlineLvl") {
            uint32_t v = 0;
            if (parse_u32_exact(x.w(i, "val"), v)) { p.outline_level = v; p.has_outline = true; }
        } else if (nm == "keepNext") {
            p.keep_next = word::on(x, i) ? kTriYes : kTriNo;
        } else if (nm == "keepLines") {
            p.keep_lines = word::on(x, i) ? kTriYes : kTriNo;
        } else if (nm == "pageBreakBefore") {
            p.page_break_before = word::on(x, i) ? kTriYes : kTriNo;
        } else if (nm == "widowControl") {
            p.widow_control = word::on(x, i) ? kTriYes : kTriNo;
        } else if (nm == "bidi") {
            p.bidi = word::on(x, i) ? kTriYes : kTriNo;
        } else if (nm == "numPr") {
            uint32_t nid = x.child(i, "numId");
            uint32_t il = x.child(i, "ilvl");
            uint32_t v = 0;
            if (nid != word::none && parse_u32_exact(x.w(nid, "val"), v)) { p.num_id = v; p.has_num_id = true; }
            if (il != word::none && parse_u32_exact(x.w(il, "val"), v)) { p.ilvl = std::min(v, 8u); p.has_ilvl = true; }
        }
    }
}

void parse_xml_rpr_into(const word::Xml& x, uint32_t rpr_node, RawRPr& r) noexcept {
    if (rpr_node == word::none) return;
    for (uint32_t i = rpr_node + 1; i < x[rpr_node].next; i = x[i].next) {
        if (!word::word_ns(x[i].ns)) continue;
        Text nm = x[i].name;
        if (nm == "rStyle") {
            r.r_style = x.w(i, "val");
        } else if (nm == "rFonts") {
            Text f = x.w(i, "ascii");
            if (f.empty()) f = x.w(i, "hAnsi");
            if (!f.empty()) r.font = f;
            Text ft = x.w(i, "asciiTheme");
            if (ft.empty()) ft = x.w(i, "hAnsiTheme");
            if (!ft.empty()) r.font_theme = ft;
            Text ea = x.w(i, "eastAsia");
            if (!ea.empty()) r.ea_font = ea;
            Text eat = x.w(i, "eastAsiaTheme");
            if (!eat.empty()) r.ea_font_theme = eat;
        } else if (nm == "sz") {
            int32_t v = 0;
            if (parse_i32_exact(x.w(i, "val"), v) && v > 0) { r.size_half_pt = v; r.has_size = true; }
        } else if (nm == "color") {
            if (auto v = x.w(i, "val"); !v.empty()) r.color_val = v;
            if (auto vt = x.w(i, "themeColor"); !vt.empty()) r.color_theme = vt;
            if (auto ti = x.w(i, "themeTint"); !ti.empty()) r.color_tint = ti;
            if (auto sh = x.w(i, "themeShade"); !sh.empty()) r.color_shade = sh;
        } else if (nm == "shd") {
            if (auto f = x.w(i, "fill"); !f.empty()) r.shd_fill = f;
            if (auto tf = x.w(i, "themeFill"); !tf.empty()) r.shd_theme = tf;
            if (auto ti = x.w(i, "themeFillTint"); !ti.empty()) r.shd_tint = ti;
            if (auto sh = x.w(i, "themeFillShade"); !sh.empty()) r.shd_shade = sh;
        } else if (nm == "u") {
            if (auto v = x.w(i, "val"); !v.empty()) r.underline = v;
        } else if (nm == "highlight") {
            if (auto v = x.w(i, "val"); !v.empty()) r.highlight = v;
        } else if (nm == "b") r.bold = word::on(x, i) ? kTriYes : kTriNo;
        else if (nm == "i") r.italic = word::on(x, i) ? kTriYes : kTriNo;
        else if (nm == "strike") r.strike = word::on(x, i) ? kTriYes : kTriNo;
        else if (nm == "caps") r.caps = word::on(x, i) ? kTriYes : kTriNo;
        else if (nm == "smallCaps") r.small_caps = word::on(x, i) ? kTriYes : kTriNo;
        else if (nm == "vanish") r.vanish = word::on(x, i) ? kTriYes : kTriNo;
    }
}

void apply_run_chain(const StyleSheet& ss, const ThemeData& theme, Text id, uint32_t layer,
                     bool use_theme_rgba, ResolvedR& out) noexcept {
    const auto& path = ss.chain(id);
    out.cycle_detected |= path.cycle;
    out.chain_truncated |= path.truncated;
    for (uint32_t i = 0; i < path.count; ++i) {
        const auto& style = ss.styles[path.indices[i]];
        apply_rpr_layer(out, style.rpr, theme, layer, style.style_id, use_theme_rgba, true);
    }
}

// Shared only by runs in this paragraph. In particular, table toggles
// precede paragraph toggles and numbering precedes character formatting.
auto paragraph_run_base(const StyleSheet& ss, const ThemeData& theme, const NumberingModel& nm,
                        Text table, Text paragraph, uint32_t num_id, uint32_t ilvl,
                        bool use_theme_rgba) noexcept -> ResolvedR {
    ResolvedR out{};
    apply_rpr_layer(out, ss.default_rpr, theme, kLayerDocDefault, {}, use_theme_rgba, false);
    apply_run_chain(ss, theme, table, kLayerTable, use_theme_rgba, out);
    apply_run_chain(ss, theme, paragraph, kLayerParaStyle, use_theme_rgba, out);
    if (num_id > 0) {
        uint32_t start = 1, abs_id = 0;
        bool is_ov = false, hov = false;
        if (const auto* lv = nm.effective_level(num_id, ilvl, start, is_ov, hov, abs_id))
            apply_rpr_layer(out, lv->rpr, theme, kLayerNumbering, {}, use_theme_rgba, true);
    }
    return out;
}

auto resolve_effective_run(const StyleSheet& ss, const ThemeData& theme, const ResolvedR& base,
                           const RawRPr& direct, bool use_theme_rgba) noexcept -> ResolvedR {
    ResolvedR out = base;
    apply_run_chain(ss, theme, direct.r_style, kLayerCharStyle, use_theme_rgba, out);
    apply_rpr_layer(out, direct, theme, kLayerDirect, {}, use_theme_rgba, false);
    return out;
}

void resolve_effective_para(const StyleSheet& ss, const RawPPr& direct_ppr,
                            Text& out_style_id, ResolvedP& out) noexcept {
    out = {};
    apply_ppr_layer(out, ss.default_ppr);
    out_style_id = direct_ppr.p_style.empty() ? ss.find_default(kStyleParagraph) : direct_ppr.p_style;
    const auto& path = ss.chain(out_style_id);
    for (uint32_t i = 0; i < path.count; ++i) apply_ppr_layer(out, ss.styles[path.indices[i]].ppr);
    apply_ppr_layer(out, direct_ppr);
}

} // namespace ox::word_render

namespace ox {

// ===========================================================================
// View 1: Styles
// ===========================================================================
auto Document::project_word_styles(const WordRenderQuerySpec& spec, WordRenderStylesData& out,
                                   Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) {
        if (auto r = word::copy_field(out.arena, style.font, out.default_font_family); !r) return r;
        out.default_font_size_pt100 = style.size_pt100;
        out.default_foreground_rgba8 = style.rgba;
        WordRenderStyleEntryData se{};
        if (auto r = word::copy_field(out.arena, style.name, se.style_id); !r) return r;
        se.name = se.style_id;
        se.font_family = out.default_font_family;
        se.font_size_pt100 = style.size_pt100;
        se.foreground_rgba8 = style.rgba;
        se.has_foreground = 1u;
        se.kind = kStyleParagraph;
        se.source_layer = kLayerAppDefault;
        se.is_default = 1u;
        se.bold = style.bold ? kTriYes : kTriNo;
        se.italic = style.italic ? kTriYes : kTriNo;
        if (!out.styles.push(se)) return word::budget;
        return {};
    }

    auto main_uri = word::main_part(*this, out.arena);
    if (!main_uri) return std::unexpected(main_uri.error());

    ThemeData theme{};
    init_default_theme(theme);
    if (spec.include_theme) {
        if (auto r = load_theme(*this, out.arena, *main_uri, theme, token); !r) return r;
        out.theme_name = theme.name;
        out.theme_uri = theme.uri;
        out.major_latin_font = theme.major_latin;
        out.major_ea_font = theme.major_ea;
        out.minor_latin_font = theme.minor_latin;
        out.minor_ea_font = theme.minor_ea;
        for (uint32_t i = 0; i < 12; ++i) {
            WordRenderThemeColorData tc{};
            tc.name = kThemeSlotNames[i];
            tc.slot_index = i;
            tc.base_rgba8 = theme.colors[i];
            if (!out.theme_colors.push(tc)) return word::budget;
        }
    }

    StyleSheet ss(env);
    if (auto r = load_styles(*this, out.arena, *main_uri, ss, token); !r) return r;

    ResolvedR def_r{};
    apply_rpr_layer(def_r, ss.default_rpr, theme, kLayerDocDefault, {}, spec.resolve_theme_rgba, false);
    ResolvedP def_p{};
    apply_ppr_layer(def_p, ss.default_ppr);
    out.default_font_family = def_r.font_family;
    out.default_east_asia_font = def_r.east_asia_font;
    out.default_font_size_pt100 = def_r.font_size_pt100;
    out.default_foreground_rgba8 = def_r.foreground_rgba8;
    out.default_space_after_pt100 = def_p.space_after_pt100;
    out.default_line_spacing_pt100 = def_p.line_spacing_pt100;

    for (std::size_t i = 0; i < ss.styles.size(); ++i) {
        const auto& raw = ss.styles[i];
        const auto& chain = ss.chain(raw.style_id);

        ResolvedR rr{};
        apply_rpr_layer(rr, ss.default_rpr, theme, kLayerDocDefault, {}, spec.resolve_theme_rgba, false);
        ResolvedP rp{};
        apply_ppr_layer(rp, ss.default_ppr);
        uint32_t layer = (raw.kind == kStyleCharacter) ? kLayerCharStyle :
                         (raw.kind == kStyleTable) ? kLayerTable :
                         (raw.kind == kStyleNumbering) ? kLayerNumbering : kLayerParaStyle;
        for (uint32_t c = 0; c < chain.count; ++c) {
            const auto& entry = ss.styles[chain.indices[c]];
            apply_rpr_layer(rr, entry.rpr, theme, layer, entry.style_id, spec.resolve_theme_rgba, true);
            apply_ppr_layer(rp, entry.ppr);
        }

        WordRenderStyleEntryData se{};
        se.style_id = raw.style_id;
        se.name = raw.name;
        se.based_on = raw.based_on;
        se.next_style = raw.next_style;
        se.source_style_id = rr.source_style_id;
        se.font_family = rr.font_family;
        se.east_asia_font = rr.east_asia_font;
        se.kind = raw.kind;
        se.source_layer = rr.source_layer;
        se.font_size_pt100 = rr.font_size_pt100;
        se.foreground_rgba8 = rr.foreground_rgba8;
        se.shading_rgba8 = rr.shading_rgba8;
        se.alignment = rp.alignment;
        se.space_before_pt100 = rp.space_before_pt100;
        se.space_after_pt100 = rp.space_after_pt100;
        se.line_spacing_pt100 = rp.line_spacing_pt100;
        se.indent_left_pt100 = rp.indent_left_pt100;
        se.indent_right_pt100 = rp.indent_right_pt100;
        se.first_line_pt100 = rp.first_line_pt100;
        se.hanging_pt100 = rp.hanging_pt100;
        se.num_id = rp.num_id;
        se.ilvl = rp.ilvl;
        se.outline_level = rp.outline_level;
        se.is_default = raw.is_default ? 1u : 0u;
        se.is_custom = raw.is_custom ? 1u : 0u;
        se.bold = rr.bold;
        se.italic = rr.italic;
        se.strike = rr.strike;
        se.caps = rr.caps;
        se.small_caps = rr.small_caps;
        se.vanish = rr.vanish;
        se.has_foreground = rr.has_foreground ? 1u : 0u;
        se.has_shading = rr.has_shading ? 1u : 0u;
        se.has_numbering = (rp.has_numbering && rp.num_id > 0) ? 1u : 0u;
        se.keep_next = rp.keep_next ? 1u : 0u;
        se.keep_lines = rp.keep_lines ? 1u : 0u;
        se.page_break_before = rp.page_break_before ? 1u : 0u;
        se.cycle_detected = chain.cycle ? 1u : 0u;
        se.chain_truncated = chain.truncated ? 1u : 0u;
        if (!out.styles.push(se)) return word::budget;
    }
    return {};
}

// ===========================================================================
// View 2: Numbering
// ===========================================================================
auto Document::project_word_numbering(const WordRenderQuerySpec& spec, WordRenderNumberingData& out,
                                      Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    auto main_uri = word::main_part(*this, out.arena);
    if (!main_uri) return std::unexpected(main_uri.error());

    StyleSheet ss(env);
    if (auto r = load_styles(*this, out.arena, *main_uri, ss, token); !r) return r;
    NumberingModel nm(env);
    if (auto r = load_numbering(*this, out.arena, *main_uri, nm, token); !r) return r;

    for (std::size_t i = 0; i < nm.nums.size(); ++i) {
        const auto& nd = nm.nums[i];
        WordRenderNumberingDefData d{};
        d.num_id = nd.num_id;
        d.abstract_num_id = nd.abstract_num_id;
        d.first_level = static_cast<uint32_t>(out.levels.size());
        uint32_t cnt = 0;
        for (std::size_t j = 0; j < nm.levels.size(); ++j) {
            if (nm.levels[j].abstract_num_id != nd.abstract_num_id) continue;
            uint32_t start = 1, dummy_abs = 0;
            bool is_ov = false, hov = false;
            const NumLevel* eff = nm.effective_level(nd.num_id, nm.levels[j].ilvl, start, is_ov, hov, dummy_abs);
            if (!eff) continue;
            WordRenderNumberingLevelData ld{};
            ld.num_fmt = eff->num_fmt;
            ld.lvl_text = eff->lvl_text;
            ld.font_family = eff->font_family;
            ld.abstract_num_id = nd.abstract_num_id;
            ld.num_id = nd.num_id;
            ld.ilvl = nm.levels[j].ilvl;
            ld.start = start;
            ld.indent_left_pt100 = eff->indent_left_pt100;
            ld.hanging_pt100 = eff->hanging_pt100;
            ld.restart_level = eff->restart_level;
            ld.is_override = is_ov ? 1u : 0u;
            if (!out.levels.push(ld)) return word::budget;
            ++cnt;
        }
        d.level_count = cnt;
        if (!out.definitions.push(d)) return word::budget;
    }

    auto blob = part(*main_uri, token);
    if (!blob) return std::unexpected(blob.error());
    word::Xml x(*this, out.arena);
    if (auto r = x.parse(blob->text()); !r) return r;
    uint32_t body = x.child(0, "body");
    if (body == word::none) return {};

    NumberingState state(env);
    const uint32_t start_b = spec.has_start_block ? spec.start_block0 : 0u;
    const uint32_t max_b = spec.has_max_blocks ? spec.max_blocks : UINT32_MAX;
    uint32_t p_idx = 0, emitted = 0;

    for (uint32_t i = body + 1; i < x[body].next; ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        if (!x[i].is("p")) continue;
        if (!spec.include_table_paragraphs && x.ancestor(i, "tbl") != word::none) continue;

        RawPPr direct{};
        parse_xml_ppr_into(x, x.child(i, "pPr"), direct);
        Text eff_style{};
        ResolvedP rp{};
        resolve_effective_para(ss, direct, eff_style, rp);

        uint32_t src_layer = direct.has_num_id ? kLayerDirect :
                             (rp.has_numbering ? kLayerParaStyle : kLayerAppDefault);
        bool suppressed = rp.has_numbering && rp.num_id == 0;
        bool numbered = rp.has_numbering && rp.num_id > 0;
        uint32_t abs_id = 0, cval = 0;
        Text nfmt{}, ltxt{}, label{};
        if (numbered) {
            if (auto r = state.advance(nm, env, out.arena, rp.num_id, rp.ilvl,
                                       abs_id, cval, nfmt, ltxt, label); !r) return r;
            ++out.total_numbered;
        }
        ++out.total_paragraphs;
        if (p_idx >= start_b && emitted < max_b) {
            WordRenderNumberingItemData it{};
            if (auto r = para_block_id(x, i, p_idx, out.arena, it.block_id); !r) return r;
            it.style_id = eff_style;
            it.rendered_label = label;
            it.num_fmt = nfmt;
            it.lvl_text = ltxt;
            it.para_index = p_idx;
            it.num_id = rp.num_id;
            it.abstract_num_id = abs_id;
            it.ilvl = rp.ilvl;
            it.counter_value = cval;
            it.source_layer = src_layer;
            it.numbered = numbered ? 1u : 0u;
            it.suppressed = suppressed ? 1u : 0u;
            if (!out.items.push(it)) return word::budget;
            ++emitted;
        }
        ++p_idx;
    }
    return {};
}

} // namespace ox

#endif
