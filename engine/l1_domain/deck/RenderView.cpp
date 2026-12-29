/**
 * @file RenderView.cpp
 * @brief Fixed-revision MVCC PresentationML render view projections (multi-master/theme/layout/slide).
 */

#include "DeckInternal.hpp"
#include "ox/DeckRenderTypes.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

constexpr uint32_t kLayerDefault = 0u;
constexpr uint32_t kLayerTheme   = 1u;
constexpr uint32_t kLayerMaster  = 2u;
constexpr uint32_t kLayerLayout  = 3u;
constexpr uint32_t kLayerDirect  = 4u;

constexpr uint32_t kShapeKindShape       = 0u;
constexpr uint32_t kShapeKindGroup       = 1u;
constexpr uint32_t kShapeKindImage       = 2u;
constexpr uint32_t kShapeKindConnector   = 3u;
constexpr uint32_t kShapeKindTable       = 4u;
constexpr uint32_t kShapeKindChart       = 5u;
constexpr uint32_t kShapeKindOle         = 6u;
constexpr uint32_t kShapeKindContentPart = 7u;

constexpr uint32_t kResUnknown = 0u;
constexpr uint32_t kResImage   = 1u;
constexpr uint32_t kResSvg     = 2u;
constexpr uint32_t kResChart   = 3u;
constexpr uint32_t kResOle     = 4u;
constexpr uint32_t kResMedia   = 5u;
constexpr uint32_t kResOther   = 6u;

constexpr std::array<Text, 12> kThemeSlots = {
    "dk1", "lt1", "dk2", "lt2",
    "accent1", "accent2", "accent3", "accent4", "accent5", "accent6",
    "hlink", "folHlink"
};

int32_t theme_slot_index(Text name) noexcept {
    if (eq_ascii(name, "bg1")) return 1;
    if (eq_ascii(name, "tx1")) return 0;
    if (eq_ascii(name, "bg2")) return 3;
    if (eq_ascii(name, "tx2")) return 2;
    for (int32_t i = 0; i < 12; ++i) {
        if (eq_ascii(name, kThemeSlots[static_cast<std::size_t>(i)])) return i;
    }
    return -1;
}

uint32_t hex6_to_rgba8(Text hex, uint8_t alpha = 0xFFu) noexcept {
    if (hex.starts_with('#')) hex.remove_prefix(1);
    if (hex.size() < 6) return 0x000000FFu;
    uint32_t rgb = 0;
    auto [p, ec] = std::from_chars(hex.data(), hex.data() + 6, rgb, 16);
    if (ec != std::errc{} || p != hex.data() + 6) return 0x000000FFu;
    if (hex.size() == 8) {
        uint32_t a = 0xFFu;
        auto [ap, aec] = std::from_chars(hex.data() + 6, hex.data() + 8, a, 16);
        if (aec == std::errc{} && ap == hex.data() + 8) alpha = static_cast<uint8_t>(a);
    }
    return (rgb << 8) | alpha;
}

uint8_t clamp_u8(double v) noexcept {
    if (v <= 0.0) return 0u;
    if (v >= 255.0) return 255u;
    return static_cast<uint8_t>(std::llround(v));
}

void rgb_to_hsl(double r, double g, double b, double& h, double& s, double& l) noexcept {
    const double mx = std::max({r, g, b});
    const double mn = std::min({r, g, b});
    const double d = mx - mn;
    l = (mx + mn) * 0.5;
    if (d <= 1e-12) {
        h = 0.0;
        s = 0.0;
        return;
    }
    s = l > 0.5 ? d / (2.0 - mx - mn) : d / (mx + mn);
    if (mx == r) h = (g - b) / d + (g < b ? 6.0 : 0.0);
    else if (mx == g) h = (b - r) / d + 2.0;
    else h = (r - g) / d + 4.0;
    h /= 6.0;
}

double hue_to_rgb(double p, double q, double t) noexcept {
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

void hsl_to_rgb(double h, double s, double l, double& r, double& g, double& b) noexcept {
    if (s <= 1e-12) {
        r = g = b = l;
        return;
    }
    const double q = l < 0.5 ? l * (1.0 + s) : l + s - l * s;
    const double p = 2.0 * l - q;
    r = hue_to_rgb(p, q, h + 1.0 / 3.0);
    g = hue_to_rgb(p, q, h);
    b = hue_to_rgb(p, q, h - 1.0 / 3.0);
}

uint32_t apply_color_mods(uint32_t base_rgba, bool has_tint, int32_t tint_100k,
                          bool has_shade, int32_t shade_100k,
                          bool has_lum_mod, int32_t lum_mod_100k,
                          bool has_lum_off, int32_t lum_off_100k,
                          bool has_alpha, int32_t alpha_100k) noexcept {
    double r = ((base_rgba >> 24) & 0xFFu) / 255.0;
    double g = ((base_rgba >> 16) & 0xFFu) / 255.0;
    double b = ((base_rgba >> 8) & 0xFFu) / 255.0;
    uint8_t a = static_cast<uint8_t>(base_rgba & 0xFFu);

    if (has_tint) {
        const double f = std::clamp(tint_100k / 100000.0, 0.0, 1.0);
        r = r * f + (1.0 - f);
        g = g * f + (1.0 - f);
        b = b * f + (1.0 - f);
    }
    if (has_shade) {
        const double f = std::clamp(shade_100k / 100000.0, 0.0, 1.0);
        r *= f;
        g *= f;
        b *= f;
    }
    if (has_lum_mod || has_lum_off) {
        double h = 0.0, s = 0.0, l = 0.0;
        rgb_to_hsl(r, g, b, h, s, l);
        if (has_lum_mod) l *= (lum_mod_100k / 100000.0);
        if (has_lum_off) l += (lum_off_100k / 100000.0);
        l = std::clamp(l, 0.0, 1.0);
        hsl_to_rgb(h, s, l, r, g, b);
    }
    if (has_alpha) {
        a = clamp_u8(std::clamp(alpha_100k / 100000.0, 0.0, 1.0) * 255.0);
    }
    return (uint32_t(clamp_u8(r * 255.0)) << 24) |
           (uint32_t(clamp_u8(g * 255.0)) << 16) |
           (uint32_t(clamp_u8(b * 255.0)) << 8) | a;
}

bool parse_i32_attr(Text s, int32_t& out) noexcept {
    if (s.empty()) return false;
    int32_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

bool parse_i64_attr(Text s, int64_t& out) noexcept {
    if (s.empty()) return false;
    int64_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

Text attr_rel(const opc::Event& ev, Text local) noexcept {
    for (auto [k, v] : ev.attributes) {
        const auto sep = k.rfind('\x1f');
        if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == local) return v;
    }
    return {};
}

struct ParsedTheme {
    Text uri{};
    Text name{};
    Text major_latin{};
    Text major_ea{};
    Text minor_latin{};
    Text minor_ea{};
    std::array<uint32_t, 12> colors{};
};

void init_default_theme(ParsedTheme& t) noexcept {
    t.colors = {
        0x000000FFu, 0xFFFFFFFFu, 0x44546AFFu, 0xE7E6E6FFu,
        0x4472C4FFu, 0xED7D31FFu, 0xA5A5A5FFu, 0xFFC000FFu,
        0x5B9BD5FFu, 0x70AD47FFu, 0x0563C1FFu, 0x954F72FFu
    };
}

auto parse_theme_part(Environment& env, const PackageRoot* parts, SlabArena& arena,
                      Text theme_uri, ParsedTheme& out, Cancel token) noexcept -> Expected<void> {
    out = {};
    init_default_theme(out);
    auto idx = parts->find(theme_uri);
    if (!idx) return {};
    auto uc = copy_text(arena, theme_uri);
    if (!uc) return std::unexpected(uc.error());
    out.uri = *uc;
    auto blob = parts->items[*idx].materialize(parts->store, token);
    if (!blob) return std::unexpected(blob.error());

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return std::unexpected(r.error());
    bool in_clr_scheme = false, in_major = false, in_minor = false;
    int32_t cur_slot = -1;
    unsigned slot_depth = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_draw_ns(ev->ns())) {
            Text loc = ev->local();
            if (loc == "theme") {
                auto nc = copy_text(arena, ev->attr("name"));
                if (nc) out.name = *nc;
            } else if (loc == "clrScheme") {
                in_clr_scheme = true;
            } else if (in_clr_scheme && cur_slot < 0) {
                int32_t sl = theme_slot_index(loc);
                if (sl >= 0) { cur_slot = sl; slot_depth = ev->depth; }
            } else if (cur_slot >= 0) {
                if (loc == "srgbClr") {
                    out.colors[static_cast<std::size_t>(cur_slot)] = hex6_to_rgba8(ev->attr("val"));
                } else if (loc == "sysClr") {
                    Text lc = ev->attr("lastClr");
                    if (!lc.empty()) out.colors[static_cast<std::size_t>(cur_slot)] = hex6_to_rgba8(lc);
                }
            } else if (loc == "majorFont") {
                in_major = true;
            } else if (loc == "minorFont") {
                in_minor = true;
            } else if ((in_major || in_minor) && (loc == "latin" || loc == "ea")) {
                auto tf = copy_text(arena, ev->attr("typeface"));
                if (tf) {
                    if (in_major && loc == "latin") out.major_latin = *tf;
                    else if (in_major && loc == "ea") out.major_ea = *tf;
                    else if (in_minor && loc == "latin") out.minor_latin = *tf;
                    else if (in_minor && loc == "ea") out.minor_ea = *tf;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End && is_draw_ns(ev->ns())) {
            Text loc = ev->local();
            if (cur_slot >= 0 && ev->depth == slot_depth) cur_slot = -1;
            else if (loc == "clrScheme") in_clr_scheme = false;
            else if (loc == "majorFont") in_major = false;
            else if (loc == "minorFont") in_minor = false;
        }
    }
    return {};
}

// Parse a background solid color (p:bg -> p:bgPr -> a:solidFill) or blip image r:embed.
void parse_background_xml(Environment& env, Text xml, const ParsedTheme& theme,
                          bool& has_color, uint32_t& out_rgba, bool& from_theme,
                          Text& out_blip_rid, SlabArena& arena, Cancel token) noexcept {
    has_color = false;
    out_rgba = 0;
    from_theme = false;
    out_blip_rid = {};
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = token})) return;
    bool in_bg = false, in_solid = false, in_color = false;
    unsigned bg_d = 0, solid_d = 0, col_d = 0;
    uint32_t base_rgba = 0;
    bool has_tint = false, has_shade = false, has_lm = false, has_lo = false, has_a = false;
    int32_t tint = 0, shade = 0, lm = 0, lo = 0, alpha = 0;

    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            Text loc = ev->local();
            if (!in_bg && is_pres_ns(ev->ns()) && loc == "bg") {
                in_bg = true; bg_d = ev->depth;
            } else if (in_bg && is_draw_ns(ev->ns())) {
                if (loc == "solidFill") {
                    in_solid = true; solid_d = ev->depth;
                } else if (in_solid && !in_color && loc == "srgbClr") {
                    in_color = true; col_d = ev->depth;
                    base_rgba = hex6_to_rgba8(ev->attr("val"));
                    from_theme = false;
                    has_tint = has_shade = has_lm = has_lo = has_a = false;
                } else if (in_solid && !in_color && loc == "schemeClr") {
                    int32_t sl = theme_slot_index(ev->attr("val"));
                    if (sl >= 0) {
                        in_color = true; col_d = ev->depth;
                        base_rgba = theme.colors[static_cast<std::size_t>(sl)];
                        from_theme = true;
                        has_tint = has_shade = has_lm = has_lo = has_a = false;
                    }
                } else if (in_color) {
                    int32_t val = 0;
                    if (parse_i32_attr(ev->attr("val"), val)) {
                        if (loc == "tint") { has_tint = true; tint = val; }
                        else if (loc == "shade") { has_shade = true; shade = val; }
                        else if (loc == "lumMod") { has_lm = true; lm = val; }
                        else if (loc == "lumOff") { has_lo = true; lo = val; }
                        else if (loc == "alpha") { has_a = true; alpha = val; }
                    }
                } else if (loc == "blip") {
                    Text rid = attr_rel(*ev, "embed");
                    if (!rid.empty()) {
                        auto rc = copy_text(arena, rid);
                        if (rc) out_blip_rid = *rc;
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_color && ev->depth == col_d) {
                has_color = true;
                out_rgba = apply_color_mods(base_rgba, has_tint, tint, has_shade, shade,
                                            has_lm, lm, has_lo, lo, has_a, alpha);
                in_color = false;
            } else if (in_solid && ev->depth == solid_d) {
                in_solid = false;
            } else if (in_bg && ev->depth == bg_d) {
                break;
            }
        }
    }
}

void parse_xml_name_and_hidden(Environment& env, Text xml, Text& out_name, Text& out_type,
                               uint8_t& out_hidden, SlabArena& arena, Cancel token) noexcept {
    out_name = {};
    out_type = {};
    out_hidden = 0;
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = token})) return;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start || !is_pres_ns(ev->ns())) continue;
        if (ev->depth == 1) {
            Text show = ev->attr("show");
            if (show == "0" || eq_ascii(show, "false")) out_hidden = 1;
            Text ty = ev->attr("type");
            if (!ty.empty()) {
                if (auto tc = copy_text(arena, ty)) out_type = *tc;
            }
        } else if (ev->depth == 2 && ev->local() == "cSld") {
            Text nm = ev->attr("name");
            if (!nm.empty()) {
                if (auto nc = copy_text(arena, nm)) out_name = *nc;
            }
            break;
        }
    }
}

struct ColorState {
    bool active{};
    bool from_theme{};
    uint32_t base_rgba{};
    bool has_tint{}, has_shade{}, has_lm{}, has_lo{}, has_a{};
    int32_t tint{}, shade{}, lm{}, lo{}, alpha{};
    unsigned depth{};

    void begin(uint32_t rgba, bool theme_src, unsigned d) noexcept {
        active = true; from_theme = theme_src; base_rgba = rgba; depth = d;
        has_tint = has_shade = has_lm = has_lo = has_a = false;
        tint = shade = lm = lo = alpha = 0;
    }
    void mod(Text loc, Text val_s) noexcept {
        int32_t v = 0;
        if (!parse_i32_attr(val_s, v)) return;
        if (loc == "tint") { has_tint = true; tint = v; }
        else if (loc == "shade") { has_shade = true; shade = v; }
        else if (loc == "lumMod") { has_lm = true; lm = v; }
        else if (loc == "lumOff") { has_lo = true; lo = v; }
        else if (loc == "alpha") { has_a = true; alpha = v; }
    }
    uint32_t resolve() const noexcept {
        return apply_color_mods(base_rgba, has_tint, tint, has_shade, shade,
                                has_lm, lm, has_lo, lo, has_a, alpha);
    }
};

auto extract_notes_plain(Environment& env, Text xml, SlabArena& arena, Text& out_notes,
                         Cancel token) noexcept -> Expected<void> {
    out_notes = {};
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = token}); !r) return std::unexpected(r.error());
    String acc(env.memory, Budget::staging);
    String para(env.memory, Budget::staging);
    bool in_p = false, in_t = false, first = true;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_draw_ns(ev->ns())) {
            if (ev->local() == "p") { in_p = true; para.clear(); }
            else if (in_p && ev->local() == "t") in_t = true;
            else if (in_p && ev->local() == "br") (void)para.push('\n');
        } else if (ev->kind == opc::Event::Kind::Text && in_t) {
            (void)pull.append_text(*ev, para);
        } else if (ev->kind == opc::Event::Kind::End && is_draw_ns(ev->ns())) {
            if (ev->local() == "t") in_t = false;
            else if (ev->local() == "p" && in_p) {
                in_p = false;
                if (para.size() > 0) {
                    if (!first) (void)acc.push('\n');
                    (void)acc.append(para.data(), para.size());
                    first = false;
                }
                para.clear();
            }
        }
    }
    if (acc.size() > 0) {
        auto c = copy_text(arena, Text{acc.data(), acc.size()});
        if (!c) return std::unexpected(c.error());
        out_notes = *c;
    }
    return {};
}

void parse_node_chart_data(Environment& env, Text xml, DeckRenderChartData& ch,
                           Vec<Text>& cats_out, Vec<DeckRenderChartSeriesData>& sers_out,
                           Vec<double>& vals_out, SlabArena& arena, Cancel token) noexcept {
    ch.first_category = static_cast<uint32_t>(cats_out.size());
    ch.first_series = static_cast<uint32_t>(sers_out.size());
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = token})) return;
    bool in_title = false, in_ser = false, in_tx = false, in_cat = false, in_val = false;
    bool in_val_ax = false, in_t = false, in_v = false, got_cats = false;
    String tbuf(env.memory, Budget::staging);
    String vbuf(env.memory, Budget::staging);
    DeckRenderChartSeriesData cur{};
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            Text loc = ev->local();
            if (is_chart_ns(ev->ns())) {
                if (loc == "pieChart") ch.chart_type = "pie";
                else if (loc == "doughnutChart") ch.chart_type = "doughnut";
                else if (loc == "lineChart") ch.chart_type = "line";
                else if (loc == "areaChart") ch.chart_type = "area";
                else if (loc == "scatterChart") ch.chart_type = "scatter";
                else if (loc == "barChart") ch.chart_type = "column";
                else if (loc == "barDir") ch.chart_type = eq_ascii(ev->attr("val"), "bar") ? "bar" : "column";
                else if (loc == "title") { in_title = true; tbuf.clear(); }
                else if (loc == "legendPos") {
                    Text v = ev->attr("val");
                    ch.legend = (v == "t") ? "top" : (v == "b") ? "bottom" : (v == "l") ? "left" : "right";
                } else if (loc == "showVal") {
                    ch.show_value_labels = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true")) ? 1u : 0u;
                } else if (loc == "valAx") in_val_ax = true;
                else if (loc == "numFmt" && in_val_ax) {
                    if (auto fc = copy_text(arena, ev->attr("formatCode"))) ch.value_axis_format = *fc;
                } else if (loc == "ser") {
                    in_ser = true; cur = {}; cur.first_value = static_cast<uint32_t>(vals_out.size());
                } else if (in_ser && loc == "tx") in_tx = true;
                else if (in_ser && loc == "cat") in_cat = true;
                else if (in_ser && (loc == "val" || loc == "yVal")) in_val = true;
                else if (loc == "v") { in_v = true; vbuf.clear(); }
            } else if (in_title && is_draw_ns(ev->ns()) && loc == "t") {
                in_t = true;
            }
        } else if (ev->kind == opc::Event::Kind::Text) {
            if (in_t) (void)pull.append_text(*ev, tbuf);
            else if (in_v) (void)pull.append_text(*ev, vbuf);
        } else if (ev->kind == opc::Event::Kind::End) {
            Text loc = ev->local();
            if (in_t && is_draw_ns(ev->ns()) && loc == "t") {
                in_t = false;
            } else if (is_chart_ns(ev->ns())) {
                if (in_title && loc == "title") {
                    if (auto tc = copy_text(arena, tbuf.size() ? Text{tbuf.data(), tbuf.size()} : Text{})) ch.title = *tc;
                    in_title = false;
                } else if (in_v && loc == "v") {
                    Text vt = vbuf.size() ? Text{vbuf.data(), vbuf.size()} : Text{};
                    if (in_tx) {
                        if (auto nc = copy_text(arena, vt)) cur.name = *nc;
                    } else if (in_cat && !got_cats) {
                        if (auto cc = copy_text(arena, vt)) { (void)cats_out.push(*cc); ++ch.category_count; }
                    } else if (in_val) {
                        char tmp[128]{};
                        double dv = 0.0;
                        if (vt.size() < sizeof(tmp)) {
                            std::memcpy(tmp, vt.data(), vt.size());
                            dv = std::strtod(tmp, nullptr);
                        }
                        if (vals_out.push(dv)) ++cur.value_count;
                    }
                    in_v = false;
                } else if (loc == "tx") in_tx = false;
                else if (loc == "cat") { if (ch.category_count > 0) got_cats = true; in_cat = false; }
                else if (loc == "val" || loc == "yVal") in_val = false;
                else if (loc == "ser") { (void)sers_out.push(cur); ++ch.series_count; in_ser = false; }
                else if (loc == "valAx") in_val_ax = false;
            }
        }
    }
}

auto parse_master_id_list(Environment& env, const PackageRoot* parts, const PresentationInfo& info,
                          Vec<uint32_t>& ids_out, Vec<Text>& uris_out, Cancel token) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, info.xml, {.cancel = token}); !r) return std::unexpected(r.error());
    bool in_list = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (!is_pres_ns(ev->ns())) continue;
        if (ev->kind == opc::Event::Kind::Start && ev->local() == "sldMasterIdLst") in_list = true;
        else if (ev->kind == opc::Event::Kind::End && ev->local() == "sldMasterIdLst") in_list = false;
        else if (in_list && ev->kind == opc::Event::Kind::Start && ev->local() == "sldMasterId") {
            uint32_t mid = 0;
            (void)parse_u32(ev->attr("id"), mid);
            Text rid = attr_rel(*ev, "id");
            Text muri = find_rel_target_by_id(info.rels, rid);
            if (!muri.empty() && parts->find(muri)) {
                if (auto p = ids_out.push(mid); !p) return std::unexpected(p.error());
                if (auto p = uris_out.push(muri); !p) return std::unexpected(p.error());
            }
        }
    }
    return {};
}

} // namespace
} // namespace ox::deck_detail

namespace ox {
namespace {
using namespace ox::deck_detail;

struct DeckViewCache {
    struct SlideEntry {
        uint32_t id{};
        Text uri{};
    };
    struct ThemeEntry {
        Text uri{};
        uint64_t gen{};
        ParsedTheme theme{};
    };
    EnvAllocator& mem;
    SlabArena arena;
    std::size_t part_count{};
    bool has_root_rels{};
    std::size_t root_rels_idx{};
    uint64_t root_rels_gen{};
    std::size_t pres_idx{};
    uint64_t pres_gen{};
    std::size_t prels_idx{};
    uint64_t prels_gen{};
    int64_t width_emu{12192000};
    int64_t height_emu{6858000};
    Text pres_uri{};
    Text pres_theme_uri{};
    Vec<SlideEntry> slides;
    Vec<ThemeEntry> themes;

    explicit DeckViewCache(EnvAllocator& a) noexcept
        : mem(a), arena(a, Budget::staging),
          slides(a, Budget::staging), themes(a, Budget::staging) {}

    bool valid_for(const PackageRoot* parts) const noexcept {
        if (!parts || parts->items.size() != part_count) return false;
        if (has_root_rels) {
            if (root_rels_idx >= part_count || parts->items[root_rels_idx].generation != root_rels_gen ||
                !eq_ascii(parts->items[root_rels_idx].key.text(), "_rels/.rels"))
                return false;
        } else if (parts->find("_rels/.rels")) {
            return false;
        }
        if (pres_idx >= part_count || parts->items[pres_idx].generation != pres_gen ||
            !eq_ascii(parts->items[pres_idx].key.text(), pres_uri))
            return false;
        if (prels_idx >= part_count || parts->items[prels_idx].generation != prels_gen ||
            !eq_ascii(parts->items[prels_idx].key.text(), pres_rels_expected_))
            return false;
        return true;
    }
    Text pres_rels_expected_{};

    auto resolve_slide_locator(Text loc, uint32_t& out_idx) const noexcept -> Expected<void> {
        if (loc.empty()) return std::unexpected(InternalError::InvalidArgument);
        auto by_id = [&](uint32_t target_id) -> Expected<void> {
            for (std::size_t i = 0; i < slides.size(); ++i) {
                if (slides[i].id == target_id) { out_idx = static_cast<uint32_t>(i); return {}; }
            }
            return std::unexpected(InternalError::Stale);
        };
        auto by_idx = [&](uint32_t idx) -> Expected<void> {
            if (idx >= slides.size()) return std::unexpected(InternalError::Stale);
            out_idx = idx;
            return {};
        };
        if (starts_with_ascii(loc, "slide:")) {
            uint32_t idx = 0;
            if (!parse_u32(loc.substr(6), idx)) return std::unexpected(InternalError::InvalidArgument);
            return by_idx(idx);
        }
        if (starts_with_ascii(loc, "slide_id:")) {
            uint32_t id = 0;
            if (!parse_u32(loc.substr(9), id)) return std::unexpected(InternalError::InvalidArgument);
            return by_id(id);
        }
        if (starts_with_ascii(loc, "id:")) {
            uint32_t id = 0;
            if (!parse_u32(loc.substr(3), id)) return std::unexpected(InternalError::InvalidArgument);
            return by_id(id);
        }
        if ((loc[0] == 'S' || loc[0] == 's') && loc.size() >= 2 && loc[1] >= '0' && loc[1] <= '9') {
            uint32_t ord = 0;
            if (!parse_u32(loc.substr(1), ord) || ord == 0) return std::unexpected(InternalError::InvalidArgument);
            return by_idx(ord - 1);
        }
        uint32_t idx = 0;
        if (!parse_u32(loc, idx)) return std::unexpected(InternalError::InvalidArgument);
        return by_idx(idx);
    }
};

void destroy_deck_view_cache(EnvAllocator& a, void* ptr) noexcept {
    if (!ptr) return;
    auto* c = static_cast<DeckViewCache*>(ptr);
    std::destroy_at(c);
    a.release(Budget::staging, c, sizeof(DeckViewCache));
}

auto ensure_deck_view_cache(Environment& env, const PackageRoot* parts, Cancel token,
                            uint32_t& out_slide_idx, uint32_t& out_slide_id, Text& out_slide_uri,
                            int64_t& out_w, int64_t& out_h, Text& out_pres_theme_uri,
                            SlabArena& caller_arena, const DeckRenderQuerySpec& spec,
                            bool& got_cached) noexcept -> Expected<void> {
    got_cached = false;
    {
        std::lock_guard lock(parts->deck_view_gate);
        auto* c = static_cast<DeckViewCache*>(parts->deck_view_cache);
        if (c && c->valid_for(parts)) {
            uint32_t sidx = 0;
            if (spec.has_locator) {
                if (auto r = c->resolve_slide_locator(spec.slide_locator, sidx); !r) return std::unexpected(r.error());
            } else if (spec.has_index) {
                if (spec.slide_index0 >= c->slides.size()) return std::unexpected(InternalError::Stale);
                sidx = spec.slide_index0;
            } else if (c->slides.size() == 0) {
                return std::unexpected(InternalError::Stale);
            }
            out_slide_idx = sidx;
            out_slide_id = c->slides[sidx].id;
            auto su = copy_text(caller_arena, c->slides[sidx].uri);
            auto tu = copy_text(caller_arena, c->pres_theme_uri);
            if (!su || !tu) return std::unexpected(InternalError::BudgetExceeded);
            out_slide_uri = *su;
            out_pres_theme_uri = *tu;
            out_w = c->width_emu;
            out_h = c->height_emu;
            got_cached = true;
            return {};
        }
    }

    // Cache miss or stale: parse presentation once and publish cache on PackageRoot.
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, caller_arena, parts, info, pres_xml, token); !r)
        return std::unexpected(r.error());
    uint32_t sidx = 0;
    if (spec.has_locator) {
        if (auto r = resolve_slide_locator(info, spec.slide_locator, sidx); !r) return std::unexpected(r.error());
    } else if (spec.has_index) {
        if (spec.slide_index0 >= info.slides.size()) return std::unexpected(InternalError::Stale);
        sidx = spec.slide_index0;
    } else if (info.slides.size() == 0) {
        return std::unexpected(InternalError::Stale);
    }
    out_slide_idx = sidx;
    out_slide_id = info.slides[sidx].id;
    out_slide_uri = info.resolve_slide_uri(sidx);
    out_pres_theme_uri = find_rel_target_by_suffix(info.rels, kThemeRelSuffix);
    out_w = info.width_emu;
    out_h = info.height_emu;
    got_cached = true;

    auto prels_uri = rels_uri_for(caller_arena, info.uri);
    auto rrels_i = parts->find("_rels/.rels");
    auto pres_i = parts->find(info.uri);
    auto prels_i = prels_uri ? parts->find(*prels_uri) : Expected<std::size_t>(std::unexpected(InternalError::Stale));
    if (pres_i && prels_i) {
        const std::size_t snap_count = parts->items.size();
        const uint64_t snap_rrels_gen = rrels_i ? parts->items[*rrels_i].generation : 0;
        const uint64_t snap_pres_gen = parts->items[*pres_i].generation;
        const uint64_t snap_prels_gen = parts->items[*prels_i].generation;

        // Build candidate cache outside deck_view_gate to avoid blocking readers during cold parse.
        DeckViewCache* cand = nullptr;
        if (auto mem = env.memory.allocate(Budget::staging, sizeof(DeckViewCache)); mem) {
            cand = std::construct_at(static_cast<DeckViewCache*>(*mem), env.memory);
            cand->part_count = snap_count;
            cand->has_root_rels = static_cast<bool>(rrels_i);
            cand->root_rels_idx = rrels_i ? *rrels_i : 0;
            cand->root_rels_gen = snap_rrels_gen;
            cand->pres_idx = *pres_i;
            cand->pres_gen = snap_pres_gen;
            cand->prels_idx = *prels_i;
            cand->prels_gen = snap_prels_gen;
            cand->width_emu = info.width_emu;
            cand->height_emu = info.height_emu;
            auto pu = copy_text(cand->arena, info.uri);
            auto pru = copy_text(cand->arena, *prels_uri);
            auto ptu = copy_text(cand->arena, out_pres_theme_uri);
            bool ok = pu && pru && ptu;
            if (ok) {
                cand->pres_uri = *pu;
                cand->pres_rels_expected_ = *pru;
                cand->pres_theme_uri = *ptu;
                for (uint32_t i = 0; ok && i < info.slides.size(); ++i) {
                    auto su = copy_text(cand->arena, info.resolve_slide_uri(i));
                    if (!su || !cand->slides.push({info.slides[i].id, *su})) ok = false;
                }
            }
            if (!ok) {
                destroy_deck_view_cache(env.memory, cand);
                cand = nullptr;
            }
        }

        if (cand) {
            void* old_cache = nullptr;
            auto old_destroy = static_cast<void (*)(EnvAllocator&, void*) noexcept>(nullptr);
            {
                std::lock_guard lock(parts->deck_view_gate);
                auto* existing = static_cast<DeckViewCache*>(parts->deck_view_cache);
                if ((!existing || !existing->valid_for(parts)) && cand->valid_for(parts)) {
                    old_cache = parts->deck_view_cache;
                    old_destroy = parts->destroy_deck_view;
                    parts->deck_view_cache = cand;
                    parts->destroy_deck_view = destroy_deck_view_cache;
                    cand = nullptr;
                }
            }
            if (cand) destroy_deck_view_cache(env.memory, cand);
            if (old_cache && old_destroy) old_destroy(parts->store.memory, old_cache);
        }
    }
    return {};
}
} // namespace

auto Document::project_deck_presentation(DeckRenderPresentationData& out,
                                         Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    out.revision = revision;
    out.slide_width_emu = info.width_emu;
    out.slide_height_emu = info.height_emu;

    Vec<uint32_t> master_ids(env.memory, Budget::staging);
    Vec<Text> master_uris(env.memory, Budget::staging);
    if (auto r = parse_master_id_list(env, parts_, info, master_ids, master_uris, token); !r)
        return std::unexpected(r.error());

    Vec<ParsedTheme> parsed_themes(env.memory, Budget::staging);
    auto get_parsed_theme = [&](uint32_t tidx) noexcept -> const ParsedTheme& {
        return parsed_themes[tidx];
    };

    auto push_theme_record = [&](const ParsedTheme& pt) noexcept -> Expected<uint32_t> {
        const std::size_t prev_colors = out.theme_colors.size();
        const std::size_t prev_themes = out.themes.size();
        const std::size_t prev_parsed = parsed_themes.size();
        auto rollback = [&]() noexcept {
            out.theme_colors.truncate(prev_colors);
            out.themes.truncate(prev_themes);
            parsed_themes.truncate(prev_parsed);
        };
        DeckRenderThemeData td{};
        td.theme_uri = pt.uri;
        td.theme_name = pt.name;
        td.major_latin_font = pt.major_latin;
        td.major_ea_font = pt.major_ea;
        td.minor_latin_font = pt.minor_latin;
        td.minor_ea_font = pt.minor_ea;
        td.color_start = static_cast<uint32_t>(prev_colors);
        td.color_count = 12u;
        for (uint32_t ci = 0; ci < 12u; ++ci) {
            DeckRenderThemeColorData cd{};
            cd.name = kThemeSlots[ci];
            cd.slot_index = ci;
            cd.base_rgba8 = pt.colors[ci];
            if (auto p = out.theme_colors.push(cd); !p) {
                rollback();
                return std::unexpected(p.error());
            }
        }
        if (auto p = out.themes.push(td); !p) {
            rollback();
            return std::unexpected(p.error());
        }
        if (auto p = parsed_themes.push(pt); !p) {
            rollback();
            return std::unexpected(p.error());
        }
        return static_cast<uint32_t>(prev_themes);
    };

    uint32_t default_theme_idx = UINT32_MAX;
    auto register_default_theme = [&]() noexcept -> Expected<uint32_t> {
        if (default_theme_idx != UINT32_MAX) return default_theme_idx;
        ParsedTheme def{};
        init_default_theme(def);
        auto r = push_theme_record(def);
        if (!r) return std::unexpected(r.error());
        default_theme_idx = *r;
        return default_theme_idx;
    };

    auto register_theme = [&](Text turi) noexcept -> Expected<uint32_t> {
        for (std::size_t i = 0; i < out.themes.size(); ++i) {
            if (!out.themes[i].theme_uri.empty() && eq_ascii(out.themes[i].theme_uri, turi)) {
                return static_cast<uint32_t>(i);
            }
        }
        ParsedTheme pt{};
        if (auto r = parse_theme_part(env, parts_, out.strings, turi, pt, token); !r)
            return std::unexpected(r.error());
        return push_theme_record(pt);
    };

    // Fallback default theme if presentation references no master theme directly.
    Text default_theme_uri = find_rel_target_by_suffix(info.rels, kThemeRelSuffix);

    // 1. Project masters and layouts.
    for (std::size_t mi = 0; mi < master_uris.size(); ++mi) {
        Text muri = master_uris[mi];
        auto mpart = parts_->find(muri);
        if (!mpart) continue;
        auto mblob = parts_->items[*mpart].materialize(parts_->store, token);
        if (!mblob) return std::unexpected(mblob.error());
        Vec<RelEntry> mrels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, muri, mrels, token); !r) return std::unexpected(r.error());

        Text turi = find_rel_target_by_suffix(mrels, kThemeRelSuffix);
        if (turi.empty()) turi = default_theme_uri;
        uint32_t theme_idx = 0;
        if (!turi.empty()) {
            auto tr = register_theme(turi);
            if (!tr) return std::unexpected(tr.error());
            theme_idx = *tr;
        } else {
            auto tr = register_default_theme();
            if (!tr) return std::unexpected(tr.error());
            theme_idx = *tr;
        }

        DeckRenderMasterData md{};
        auto muc = copy_text(out.strings, muri);
        auto tuc = copy_text(out.strings, turi);
        if (!muc || !tuc) return std::unexpected(InternalError::BudgetExceeded);
        md.master_uri = *muc;
        md.theme_uri = *tuc;
        md.master_id = master_ids[mi];
        md.theme_index = theme_idx;
        Text dummy_type{};
        uint8_t dummy_hidden = 0;
        parse_xml_name_and_hidden(env, mblob->text(), md.name, dummy_type, dummy_hidden, out.strings, token);
        bool has_bg = false, bg_theme = false;
        Text bg_rid{};
        parse_background_xml(env, mblob->text(), get_parsed_theme(theme_idx),
                             has_bg, md.bg_rgba8, bg_theme, bg_rid, arena, token);
        md.has_bg_fill = has_bg ? 1u : 0u;

        // Discover layouts belonging to this master.
        for (std::size_t ri = 0; ri < mrels.size(); ++ri) {
            if (mrels[ri].external || !ends_with_ascii(mrels[ri].type, kSlideLayoutRelSuffix)) continue;
            Text luri = mrels[ri].resolved;
            auto lpart = parts_->find(luri);
            if (!lpart) continue;
            auto lblob = parts_->items[*lpart].materialize(parts_->store, token);
            if (!lblob) return std::unexpected(lblob.error());
            DeckRenderLayoutData ld{};
            auto luc = copy_text(out.strings, luri);
            if (!luc) return std::unexpected(luc.error());
            ld.layout_uri = *luc;
            ld.master_uri = md.master_uri;
            ld.master_index = static_cast<uint32_t>(mi);
            uint8_t lh = 0;
            parse_xml_name_and_hidden(env, lblob->text(), ld.name, ld.type_name, lh, out.strings, token);
            bool lbg = false, lbg_th = false;
            Text lbg_rid{};
            parse_background_xml(env, lblob->text(), get_parsed_theme(theme_idx),
                                 lbg, ld.bg_rgba8, lbg_th, lbg_rid, arena, token);
            ld.has_bg_fill = lbg ? 1u : 0u;
            if (auto p = out.layouts.push(ld); !p) return std::unexpected(p.error());
            ++md.layout_count;
        }
        if (auto p = out.masters.push(md); !p) return std::unexpected(p.error());
    }

    // Build case-insensitive hash index from layout URI -> layout index.
    auto hash_ci = [](Text s) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + ('a' - 'A'));
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    };
    Vec<uint32_t> layout_buckets(env.memory, Budget::staging);
    if (out.layouts.size() > 0) {
        std::size_t cap = 16;
        while (cap < out.layouts.size() * 2) cap <<= 1;
        if (layout_buckets.reserve(cap)) {
            bool ok = true;
            for (std::size_t i = 0; i < cap && ok; ++i) ok = static_cast<bool>(layout_buckets.push(0u));
            if (ok) {
                const std::size_t mask = cap - 1;
                for (std::size_t li = 0; li < out.layouts.size(); ++li) {
                    std::size_t pos = static_cast<std::size_t>(hash_ci(out.layouts[li].layout_uri)) & mask;
                    while (layout_buckets[pos] != 0) pos = (pos + 1) & mask;
                    layout_buckets[pos] = static_cast<uint32_t>(li + 1);
                }
            } else {
                layout_buckets.clear();
            }
        }
    }

    // 2. Project ordered slides & update layout usage counters.
    for (std::size_t si = 0; si < info.slides.size(); ++si) {
        Text suri = info.resolve_slide_uri(static_cast<uint32_t>(si));
        auto spart = parts_->find(suri);
        if (!spart) continue;
        auto sblob = parts_->items[*spart].materialize(parts_->store, token);
        if (!sblob) return std::unexpected(sblob.error());
        Vec<RelEntry> srels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, suri, srels, token); !r) return std::unexpected(r.error());

        Text luri = find_rel_target_by_suffix(srels, kSlideLayoutRelSuffix);
        Text nuri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);
        uint32_t lidx = UINT32_MAX, midx = UINT32_MAX, tidx = UINT32_MAX;
        Text muri{}, turi{};
        std::size_t found_li = Text::npos;
        if (layout_buckets.size() > 0 && !luri.empty()) {
            const std::size_t mask = layout_buckets.size() - 1;
            std::size_t pos = static_cast<std::size_t>(hash_ci(luri)) & mask;
            for (std::size_t probe = 0; probe <= mask; ++probe) {
                const uint32_t slot = layout_buckets[pos];
                if (slot == 0) break;
                if (eq_ascii(out.layouts[slot - 1].layout_uri, luri)) {
                    found_li = slot - 1;
                    break;
                }
                pos = (pos + 1) & mask;
            }
        } else {
            for (std::size_t li = 0; li < out.layouts.size(); ++li) {
                if (eq_ascii(out.layouts[li].layout_uri, luri)) {
                    found_li = li;
                    break;
                }
            }
        }
        if (found_li != Text::npos) {
            lidx = static_cast<uint32_t>(found_li);
            midx = out.layouts[found_li].master_index;
            muri = out.layouts[found_li].master_uri;
            out.layouts[found_li].used_by_slides += 1u;
            if (midx < out.masters.size()) {
                tidx = out.masters[midx].theme_index;
                turi = out.masters[midx].theme_uri;
            }
        }
        DeckRenderSlideSummaryData sd{};
        auto suc = copy_text(out.strings, suri);
        if (!suc) return std::unexpected(suc.error());
        sd.slide_uri = *suc;
        if (lidx != UINT32_MAX) {
            sd.layout_uri = out.layouts[lidx].layout_uri;
            sd.master_uri = muri;
            sd.theme_uri = turi;
        }
        sd.slide_index0 = static_cast<uint32_t>(si);
        sd.slide_id = info.slides[si].id;
        sd.layout_index = lidx;
        sd.master_index = midx;
        sd.theme_index = tidx;
        sd.has_notes = (!nuri.empty() && parts_->find(nuri)) ? 1u : 0u;
        Text dummy_type{};
        parse_xml_name_and_hidden(env, sblob->text(), sd.name, dummy_type, sd.hidden, out.strings, token);
        if (auto p = out.slides.push(sd); !p) return std::unexpected(p.error());
    }
    return {};
}

auto Document::project_deck_slide(const DeckRenderQuerySpec& spec,
                                  DeckRenderSlideData& out, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);

    SlabArena arena(env.memory, Budget::staging);
    uint32_t slide_idx = 0;
    uint32_t slide_id = 0;
    Text slide_uri{};
    int64_t pres_w = 12192000, pres_h = 6858000;
    Text pres_theme_uri{};
    bool got_pres = false;
    if (auto r = ensure_deck_view_cache(env, parts_, token, slide_idx, slide_id, slide_uri,
                                         pres_w, pres_h, pres_theme_uri, arena, spec, got_pres); !r)
        return std::unexpected(r.error());

    auto spart = parts_->find(slide_uri);
    if (!spart) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*spart].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());

    // Resolve layout -> master -> theme chain strictly for THIS slide.
    Text layout_uri = find_rel_target_by_suffix(srels, kSlideLayoutRelSuffix);
    Text master_uri{}, theme_uri{};
    Blob lblob, mblob;
    bool have_layout = false, have_master = false;
    if (!layout_uri.empty()) {
        if (auto lpart = parts_->find(layout_uri)) {
            if (auto b = parts_->items[*lpart].materialize(parts_->store, token); b) {
                lblob = std::move(*b);
                have_layout = true;
                Vec<RelEntry> lrels(env.memory, Budget::staging);
                if (parse_rels(env, arena, parts_, layout_uri, lrels, token)) {
                    master_uri = find_rel_target_by_suffix(lrels, kSlideMasterRelSuffix);
                    if (auto to = find_rel_target_by_suffix(lrels, kThemeOverrideRelSuffix); !to.empty()) {
                        theme_uri = to;
                    }
                }
            }
        }
    }
    if (!master_uri.empty()) {
        if (auto mpart = parts_->find(master_uri)) {
            if (auto b = parts_->items[*mpart].materialize(parts_->store, token); b) {
                mblob = std::move(*b);
                have_master = true;
                Vec<RelEntry> mrels(env.memory, Budget::staging);
                if (theme_uri.empty() && parse_rels(env, arena, parts_, master_uri, mrels, token)) {
                    theme_uri = find_rel_target_by_suffix(mrels, kThemeRelSuffix);
                }
            }
        }
    }
    if (auto sto = find_rel_target_by_suffix(srels, kThemeOverrideRelSuffix); !sto.empty()) theme_uri = sto;
    if (theme_uri.empty()) theme_uri = pres_theme_uri;

    ParsedTheme theme{};
    init_default_theme(theme);
    if (!theme_uri.empty()) {
        bool theme_hit = false;
        uint64_t theme_gen = 0;
        if (auto tpart = parts_->find(theme_uri)) {
            theme_gen = parts_->items[*tpart].generation;
            std::lock_guard lock(parts_->deck_view_gate);
            if (auto* c = static_cast<DeckViewCache*>(parts_->deck_view_cache); c && c->valid_for(parts_)) {
                for (std::size_t ti = 0; ti < c->themes.size(); ++ti) {
                    if (c->themes[ti].gen == theme_gen && eq_ascii(c->themes[ti].uri, theme_uri)) {
                        theme = c->themes[ti].theme;
                        theme_hit = true;
                        break;
                    }
                }
            }
        }
        if (!theme_hit) {
            if (auto r = parse_theme_part(env, parts_, arena, theme_uri, theme, token); !r)
                return std::unexpected(r.error());
            std::lock_guard lock(parts_->deck_view_gate);
            if (auto* c = static_cast<DeckViewCache*>(parts_->deck_view_cache);
                c && c->valid_for(parts_) && c->themes.size() < 16) {
                if (auto tu_copy = copy_text(c->arena, theme_uri)) {
                    (void)c->themes.push({*tu_copy, theme_gen, theme});
                }
            }
        }
    }

    out.revision = revision;
    out.slide_width_emu = pres_w;
    out.slide_height_emu = pres_h;
    out.slide_index0 = slide_idx;
    out.slide_id = slide_id;
    auto su = copy_text(out.strings, slide_uri);
    auto lu = copy_text(out.strings, layout_uri);
    auto mu = copy_text(out.strings, master_uri);
    auto tu = copy_text(out.strings, theme_uri);
    if (!su || !lu || !mu || !tu) return std::unexpected(InternalError::BudgetExceeded);
    out.slide_uri = *su; out.layout_uri = *lu; out.master_uri = *mu; out.theme_uri = *tu;

    Text dummy_type{};
    parse_xml_name_and_hidden(env, sblob->text(), out.name, dummy_type, out.hidden, out.strings, token);

    // Background cascade: Slide (DIRECT) -> Layout -> Master -> Default.
    {
        bool hc = false, ft = false;
        uint32_t rgba = 0;
        Text blip_rid{};
        parse_background_xml(env, sblob->text(), theme, hc, rgba, ft, blip_rid, arena, token);
        if (hc || !blip_rid.empty()) {
            out.has_bg_fill = hc ? 1u : 0u;
            out.bg_rgba8 = rgba;
            out.bg_source_layer = kLayerDirect;
            if (!blip_rid.empty()) {
                if (auto bi = copy_text(out.strings, find_rel_target_by_id(srels, blip_rid))) out.bg_image_uri = *bi;
            }
        } else if (have_layout) {
            parse_background_xml(env, lblob.text(), theme, hc, rgba, ft, blip_rid, arena, token);
            if (hc) {
                out.has_bg_fill = 1u;
                out.bg_rgba8 = rgba;
                out.bg_source_layer = kLayerLayout;
            }
        }
        if (!out.has_bg_fill && out.bg_image_uri.empty() && have_master) {
            parse_background_xml(env, mblob.text(), theme, hc, rgba, ft, blip_rid, arena, token);
            if (hc) {
                out.has_bg_fill = 1u;
                out.bg_rgba8 = rgba;
                out.bg_source_layer = kLayerMaster;
            }
        }
    }

    // Parse flat shape tree with world-space transform resolution.
    SlideShapeTree tree(env);
    if (auto r = parse_slide_shape_tree(env, arena, sblob->text(), tree, token); !r) return std::unexpected(r.error());
    compute_world_transforms(tree);

    const Text sxml = sblob->text();
    // Capture the root <p:sld ...> open tag so individual node fragments inherit all xmlns declarations.
    Text root_open{}, root_close{};
    {
        opc::XmlPull rp;
        if (rp.open(env.memory, sxml, {.cancel = token})) {
            for (;;) {
                auto ev = rp.next();
                if (!ev || ev->kind == opc::Event::Kind::Finished) break;
                if (ev->kind == opc::Event::Kind::Start && ev->depth == 1) {
                    root_open = ev->bytes;
                    // Build matching close tag from raw open tag name.
                    Text raw_name = root_open;
                    if (raw_name.starts_with('<')) raw_name.remove_prefix(1);
                    const auto end = raw_name.find_first_of(" \t\r\n/>");
                    if (end != Text::npos) raw_name = raw_name.substr(0, end);
                    if (auto c = join_text3(arena, "</", raw_name, ">")) root_close = *c;
                    break;
                }
            }
        }
    }
    String wrapped(env.memory, Budget::staging);
    for (std::size_t ni = 0; ni < tree.nodes.size(); ++ni) {
        const auto& n = tree.nodes[ni];
        DeckRenderShapeData sh{};
        if (auto c = copy_text(out.strings, n.name)) sh.name = *c;
        if (auto c = copy_text(out.strings, n.ph_type)) sh.placeholder_type = *c;
        sh.id = n.shape_id;
        sh.parent_shape_id = n.parent_idx >= 0 ? tree.nodes[static_cast<std::size_t>(n.parent_idx)].shape_id : 0u;
        uint32_t gdepth = 0;
        for (int32_t p = n.parent_idx; p >= 0; p = tree.nodes[static_cast<std::size_t>(p)].parent_idx) {
            ++gdepth;
        }
        sh.group_depth = gdepth;
        sh.placeholder_idx = n.has_ph_idx ? static_cast<int32_t>(n.ph_idx) : -1;
        sh.hidden = n.hidden ? 1u : 0u;
        sh.x_emu = n.world_x;
        sh.y_emu = n.world_y;
        sh.cx_emu = n.world_cx;
        sh.cy_emu = n.world_cy;
        sh.rotation_60k = n.xfrm.rot;
        sh.flip_h = n.xfrm.flip_h ? 1u : 0u;
        sh.flip_v = n.xfrm.flip_v ? 1u : 0u;

        if (n.local_tag == "grpSp") sh.kind = kShapeKindGroup;
        else if (n.local_tag == "pic") sh.kind = kShapeKindImage;
        else if (n.local_tag == "cxnSp") sh.kind = kShapeKindConnector;
        else if (n.local_tag == "contentPart") sh.kind = kShapeKindContentPart;
        else if (n.is_table) sh.kind = kShapeKindTable;
        else if (n.is_chart) sh.kind = kShapeKindChart;
        else if (n.is_ole) sh.kind = kShapeKindOle;
        else sh.kind = kShapeKindShape;

        sh.first_paragraph = static_cast<uint32_t>(out.paragraphs.size());
        const Text raw_node_xml = (n.end_off > n.start_off && n.end_off <= sxml.size())
                                ? sxml.substr(n.start_off, n.end_off - n.start_off)
                                : Text{};
        Text node_xml = raw_node_xml;
        if (!raw_node_xml.empty() && !root_open.empty() && !root_close.empty()) {
            wrapped.clear();
            if (wrapped.append(root_open.data(), root_open.size()) &&
                wrapped.append(raw_node_xml.data(), raw_node_xml.size()) &&
                wrapped.append(root_close.data(), root_close.size())) {
                node_xml = Text{wrapped.data(), wrapped.size()};
            }
        }

        // Detailed node parse: shape fill/line, crop, resources, paragraphs/runs, tables, charts.
        if (!node_xml.empty()) {
            opc::XmlPull np;
            if (np.open(env.memory, node_xml, {.cancel = token})) {
                bool in_sppr = false, in_ln = false, in_txbody = false, in_p = false, in_r = false;
                bool in_t = false, in_blipfill = false, in_tbl = false, in_tr = false, in_tc = false;
                bool in_tcpr = false, in_cell_tx = false, in_cell_p = false, in_cell_r = false, in_cell_t = false;
                unsigned sppr_d = 0, ln_d = 0, tx_d = 0, p_d = 0, r_d = 0, bf_d = 0;
                unsigned tbl_d = 0, tr_d = 0, tc_d = 0, tcpr_d = 0;
                ColorState cstate{};
                DeckRenderParagraphData cur_p{};
                DeckRenderRunData cur_r{};
                String rbuf(env.memory, Budget::staging);
                DeckRenderTableData cur_tbl{};
                cur_tbl.shape_id = n.shape_id;
                cur_tbl.first_cell = static_cast<uint32_t>(out.table_cells.size());
                uint32_t cur_row0 = 0, cur_col0 = 0;
                DeckRenderTableCellData cur_cell{};
                String cbuf(env.memory, Budget::staging);
                Text pic_embed{}, pic_svg{};
                Text chart_rid{};
                int fill_target = 0; // 1=shape fill, 2=shape line, 3=run text, 4=cell fill, 5=cell text
                bool is_group_direct = false;

                for (;;) {
                    auto ev = np.next();
                    if (!ev || ev->kind == opc::Event::Kind::Finished) break;
                    Text loc = ev->local();
                    if (ev->kind == opc::Event::Kind::Start) {
                        // Skip nested child shapes inside grpSp so they aren't double-counted.
                        if (n.local_tag == "grpSp" && ev->depth == 3 && is_pres_ns(ev->ns()) &&
                            (loc == "sp" || loc == "grpSp" || loc == "pic" || loc == "cxnSp" || loc == "graphicFrame")) {
                            is_group_direct = true;
                            (void)np.opaque(*ev);
                            continue;
                        }
                        (void)is_group_direct;
                        if (is_pres_ns(ev->ns())) {
                            if (loc == "spPr") { in_sppr = true; sppr_d = ev->depth; }
                            else if (loc == "txBody" && !in_tbl) { in_txbody = true; tx_d = ev->depth; }
                            else if (loc == "blipFill") { in_blipfill = true; bf_d = ev->depth; }
                        } else if (is_draw_ns(ev->ns())) {
                            if (in_sppr && loc == "ln") {
                                in_ln = true; ln_d = ev->depth;
                                (void)parse_i64_attr(ev->attr("w"), sh.line_width_emu);
                            } else if (in_sppr && loc == "prstGeom") {
                                if (auto c = copy_text(out.strings, ev->attr("prst"))) sh.preset_geom = *c;
                            } else if (in_blipfill && loc == "srcRect") {
                                (void)parse_i32_attr(ev->attr("l"), sh.crop_l_pct100k);
                                (void)parse_i32_attr(ev->attr("t"), sh.crop_t_pct100k);
                                (void)parse_i32_attr(ev->attr("r"), sh.crop_r_pct100k);
                                (void)parse_i32_attr(ev->attr("b"), sh.crop_b_pct100k);
                            } else if (in_blipfill && loc == "blip") {
                                if (auto c = copy_text(arena, attr_rel(*ev, "embed"))) pic_embed = *c;
                            } else if (in_sppr && !in_ln && loc == "solidFill") {
                                fill_target = 1;
                            } else if (in_ln && loc == "solidFill") {
                                fill_target = 2;
                            } else if (in_txbody && loc == "p") {
                                in_p = true; p_d = ev->depth; cur_p = {};
                                cur_p.first_run = static_cast<uint32_t>(out.runs.size());
                            } else if (in_p && loc == "pPr") {
                                Text algn = ev->attr("algn");
                                if (!algn.empty()) { if (auto c = copy_text(out.strings, algn)) cur_p.align = *c; }
                                uint32_t lv = 0;
                                if (parse_u32(ev->attr("lvl"), lv)) cur_p.level = lv;
                            } else if (in_p && loc == "buChar") {
                                if (auto c = copy_text(out.strings, ev->attr("char"))) cur_p.bullet_char = *c;
                            } else if (in_p && (loc == "r" || loc == "fld")) {
                                in_r = true; r_d = ev->depth; cur_r = {}; rbuf.clear();
                            } else if (in_r && loc == "rPr") {
                                int32_t sz = 0;
                                if (parse_i32_attr(ev->attr("sz"), sz)) cur_r.font_size_pt100 = sz;
                                cur_r.bold = (ev->attr("b") == "1" || eq_ascii(ev->attr("b"), "true")) ? 1u : 0u;
                                cur_r.italic = (ev->attr("i") == "1" || eq_ascii(ev->attr("i"), "true")) ? 1u : 0u;
                                Text u = ev->attr("u");
                                cur_r.underline = (!u.empty() && !eq_ascii(u, "none")) ? 1u : 0u;
                                Text st = ev->attr("strike");
                                cur_r.strike = (!st.empty() && !eq_ascii(st, "noStrike")) ? 1u : 0u;
                            } else if (in_r && (loc == "latin" || loc == "ea") && cur_r.font_name.empty()) {
                                if (auto c = copy_text(out.strings, ev->attr("typeface"))) cur_r.font_name = *c;
                            } else if (in_r && loc == "solidFill") {
                                fill_target = 3;
                            } else if (in_r && loc == "t") {
                                in_t = true;
                            } else if (spec.include_tables && loc == "tbl" && !in_tbl) {
                                in_tbl = true; tbl_d = ev->depth; cur_tbl = {};
                                cur_tbl.shape_id = n.shape_id;
                                cur_tbl.first_cell = static_cast<uint32_t>(out.table_cells.size());
                                cur_row0 = 0;
                            } else if (in_tbl && loc == "gridCol" && cur_row0 == 0) {
                                ++cur_tbl.col_count;
                            } else if (in_tbl && loc == "tr") {
                                in_tr = true; tr_d = ev->depth; cur_col0 = 0;
                            } else if (in_tr && loc == "tc") {
                                in_tc = true; tc_d = ev->depth; cur_cell = {}; cbuf.clear();
                                cur_cell.row0 = cur_row0; cur_cell.col0 = cur_col0;
                                uint32_t gs = 1, rs = 1;
                                if (parse_u32(ev->attr("gridSpan"), gs) && gs > 0) cur_cell.col_span = gs;
                                if (parse_u32(ev->attr("rowSpan"), rs) && rs > 0) cur_cell.row_span = rs;
                                if (ev->attr("vMerge") == "1" || eq_ascii(ev->attr("vMerge"), "true")) cur_cell.v_merged = 1u;
                                if (ev->attr("hMerge") == "1" || eq_ascii(ev->attr("hMerge"), "true")) cur_cell.h_merged = 1u;
                            } else if (in_tc && loc == "tcPr") {
                                in_tcpr = true; tcpr_d = ev->depth;
                            } else if (in_tcpr && loc == "solidFill") {
                                fill_target = 4;
                            } else if (in_tc && loc == "txBody") {
                                in_cell_tx = true;
                            } else if (in_cell_tx && loc == "p") {
                                in_cell_p = true;
                                if (cbuf.size() > 0) (void)cbuf.push('\n');
                            } else if (in_cell_p && loc == "r") {
                                in_cell_r = true;
                            } else if (in_cell_r && loc == "rPr") {
                                if (ev->attr("b") == "1" || eq_ascii(ev->attr("b"), "true")) cur_cell.bold = 1u;
                            } else if (in_cell_r && loc == "solidFill") {
                                fill_target = 5;
                            } else if (in_cell_r && loc == "t") {
                                in_cell_t = true;
                            }
                            if (fill_target != 0 && !cstate.active) {
                                if (loc == "srgbClr") cstate.begin(hex6_to_rgba8(ev->attr("val")), false, ev->depth);
                                else if (loc == "schemeClr") {
                                    int32_t sl = theme_slot_index(ev->attr("val"));
                                    if (sl >= 0) cstate.begin(theme.colors[static_cast<std::size_t>(sl)], true, ev->depth);
                                }
                            } else if (cstate.active) {
                                cstate.mod(loc, ev->attr("val"));
                            }
                        } else if (ev->ns() == kSvgNs && loc == "svgBlip") {
                            if (auto c = copy_text(arena, attr_rel(*ev, "embed"))) pic_svg = *c;
                        } else if (is_chart_ns(ev->ns()) && loc == "chart") {
                            if (auto c = copy_text(arena, attr_rel(*ev, "id"))) chart_rid = *c;
                        }
                    } else if (ev->kind == opc::Event::Kind::Text) {
                        if (in_t) (void)np.append_text(*ev, rbuf);
                        else if (in_cell_t) (void)np.append_text(*ev, cbuf);
                    } else if (ev->kind == opc::Event::Kind::End) {
                        if (cstate.active && ev->depth == cstate.depth) {
                            const uint32_t resolved = cstate.resolve();
                            const uint32_t layer = cstate.from_theme ? kLayerTheme : kLayerDirect;
                            if (fill_target == 1) { sh.has_fill = 1u; sh.fill_rgba8 = resolved; sh.fill_source_layer = layer; }
                            else if (fill_target == 2) { sh.has_line = 1u; sh.line_rgba8 = resolved; }
                            else if (fill_target == 3) { cur_r.color_rgba8 = resolved; cur_r.color_source_layer = layer; }
                            else if (fill_target == 4) { cur_cell.has_fill = 1u; cur_cell.fill_rgba8 = resolved; }
                            else if (fill_target == 5) { cur_cell.text_rgba8 = resolved; }
                            cstate.active = false;
                            fill_target = 0;
                        }
                        if (in_t && is_draw_ns(ev->ns()) && loc == "t") in_t = false;
                        else if (in_r && ev->depth == r_d) {
                            if (auto c = copy_text(out.strings, rbuf.size() ? Text{rbuf.data(), rbuf.size()} : Text{})) cur_r.text = *c;
                            if (out.runs.push(cur_r)) ++cur_p.run_count;
                            in_r = false;
                        } else if (in_p && ev->depth == p_d) {
                            if (out.paragraphs.push(cur_p)) ++sh.paragraph_count;
                            in_p = false;
                        } else if (in_txbody && ev->depth == tx_d) in_txbody = false;
                        else if (in_ln && ev->depth == ln_d) in_ln = false;
                        else if (in_sppr && ev->depth == sppr_d) in_sppr = false;
                        else if (in_blipfill && ev->depth == bf_d) in_blipfill = false;
                        else if (in_cell_t && is_draw_ns(ev->ns()) && loc == "t") in_cell_t = false;
                        else if (in_cell_r && is_draw_ns(ev->ns()) && loc == "r") in_cell_r = false;
                        else if (in_cell_p && is_draw_ns(ev->ns()) && loc == "p") in_cell_p = false;
                        else if (in_cell_tx && is_draw_ns(ev->ns()) && loc == "txBody") in_cell_tx = false;
                        else if (in_tcpr && ev->depth == tcpr_d) in_tcpr = false;
                        else if (in_tc && ev->depth == tc_d) {
                            if (auto c = copy_text(out.strings, cbuf.size() ? Text{cbuf.data(), cbuf.size()} : Text{})) cur_cell.text = *c;
                            if (out.table_cells.push(cur_cell)) ++cur_tbl.cell_count;
                            ++cur_col0;
                            in_tc = false;
                        } else if (in_tr && ev->depth == tr_d) {
                            ++cur_row0;
                            ++cur_tbl.row_count;
                            in_tr = false;
                        } else if (in_tbl && ev->depth == tbl_d) {
                            sh.table_index = static_cast<uint32_t>(out.tables.size());
                            (void)out.tables.push(cur_tbl);
                            in_tbl = false;
                        }
                    }
                }

                // Picture/SVG resources
                if (spec.include_resources && !pic_embed.empty()) {
                    DeckRenderResourceData rd{};
                    rd.shape_id = n.shape_id;
                    rd.kind = !pic_svg.empty() ? kResSvg : kResImage;
                    if (auto rc = copy_text(out.strings, pic_embed)) rd.rel_id = *rc;
                    if (auto uc = copy_text(out.strings, find_rel_target_by_id(srels, pic_embed))) rd.part_uri = *uc;
                    if (!pic_svg.empty()) {
                        if (auto sc = copy_text(out.strings, find_rel_target_by_id(srels, pic_svg))) rd.svg_part_uri = *sc;
                    }
                    sh.resource_index = static_cast<uint32_t>(out.resources.size());
                    (void)out.resources.push(rd);
                }

                // Chart data + chart resource
                if (spec.include_charts && !chart_rid.empty()) {
                    Text curi = find_rel_target_by_id(srels, chart_rid);
                    if (auto cpart = parts_->find(curi)) {
                        if (auto cblob = parts_->items[*cpart].materialize(parts_->store, token); cblob) {
                            DeckRenderChartData ch{};
                            ch.shape_id = n.shape_id;
                            if (auto cu = copy_text(out.strings, curi)) ch.chart_uri = *cu;
                            parse_node_chart_data(env, cblob->text(), ch, out.chart_categories,
                                                  out.chart_series, out.chart_values, out.strings, token);
                            sh.chart_index = static_cast<uint32_t>(out.charts.size());
                            (void)out.charts.push(ch);
                        }
                    }
                    if (spec.include_resources) {
                        DeckRenderResourceData rd{};
                        rd.shape_id = n.shape_id;
                        rd.kind = kResChart;
                        if (auto rc = copy_text(out.strings, chart_rid)) rd.rel_id = *rc;
                        if (auto uc = copy_text(out.strings, curi)) rd.part_uri = *uc;
                        if (sh.resource_index == UINT32_MAX) sh.resource_index = static_cast<uint32_t>(out.resources.size());
                        (void)out.resources.push(rd);
                    }
                }
            }
        }
        if (auto p = out.shapes.push(sh); !p) return std::unexpected(p.error());
    }

    if (spec.include_notes) {
        Text nuri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);
        if (!nuri.empty()) {
            if (auto npart = parts_->find(nuri)) {
                if (auto nblob = parts_->items[*npart].materialize(parts_->store, token); nblob) {
                    (void)extract_notes_plain(env, nblob->text(), out.strings, out.notes, token);
                }
            }
        }
    }
    return {};
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
