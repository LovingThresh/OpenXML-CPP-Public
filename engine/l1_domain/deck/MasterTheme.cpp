/**
 * @file MasterTheme.cpp
 * @brief PresentationML theme palette/font updates, master/layout edits, and layout cloning.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK
namespace ox {
namespace {

using namespace ox::deck_detail;

constexpr Text kThemeColorSlots[12] = {
    "dk1", "lt1", "dk2", "lt2",
    "accent1", "accent2", "accent3", "accent4", "accent5", "accent6",
    "hlink", "folHlink"
};

constexpr Text kSlideLayoutTypes[] = {
    "title", "tx", "twoColTx", "tbl", "txAndChart", "chartAndTx", "dgm", "chart",
    "txAndClipArt", "clipArtAndTx", "titleOnly", "blank", "txAndObj", "objAndTx",
    "objOnly", "obj", "txAndMedia", "mediaAndTx", "objOverTx", "txOverObj",
    "txAndTwoObj", "twoObjAndTx", "twoObjOverTx", "fourObj", "vertTx",
    "clipArtAndVertTx", "vertTitleAndTx", "vertTitleAndTxOverChart", "twoObj",
    "objAndTwoObj", "twoObjAndObj", "cust", "secHead", "twoTxTwoObj", "objTx", "picTx"
};

bool is_valid_theme_slot(Text slot) noexcept {
    for (Text s : kThemeColorSlots) {
        if (s == slot) return true;
    }
    return false;
}

bool is_valid_layout_type(Text t) noexcept {
    for (Text s : kSlideLayoutTypes) {
        if (s == t) return true;
    }
    return false;
}

struct AttrPair {
    Text name{};
    Text value{};
};

auto rewrite_start_tag_attrs(Environment& env, SlabArena& arena, Text open_tag,
                             std::span<const Text> strip_names,
                             std::span<const AttrPair> add_attrs,
                             Text& out_tag) noexcept -> Expected<void> {
    if (open_tag.size() < 2 || open_tag.front() != '<' || open_tag.back() != '>')
        return std::unexpected(InternalError::InvalidXml);
    const bool self_closing = (open_tag.size() >= 3 && open_tag[open_tag.size() - 2] == '/');
    const std::size_t tag_end_mark = open_tag.size() - (self_closing ? 2 : 1);

    Writer w(env);
    std::size_t pos = open_tag.find_first_of(" \t\r\n");
    if (pos == Text::npos || pos >= tag_end_mark) {
        w << open_tag.substr(0, tag_end_mark);
    } else {
        w << open_tag.substr(0, pos);
        while (pos < tag_end_mark) {
            std::size_t ws_end = open_tag.find_first_not_of(" \t\r\n", pos);
            if (ws_end == Text::npos || ws_end >= tag_end_mark) break;
            std::size_t eq = open_tag.find('=', ws_end);
            if (eq == Text::npos || eq >= tag_end_mark) {
                w << open_tag.substr(pos, tag_end_mark - pos);
                break;
            }
            Text aname = trim_ws(open_tag.substr(ws_end, eq - ws_end));
            std::size_t qpos = open_tag.find_first_not_of(" \t\r\n", eq + 1);
            if (qpos == Text::npos || qpos >= tag_end_mark ||
                (open_tag[qpos] != '"' && open_tag[qpos] != '\'')) {
                return std::unexpected(InternalError::InvalidXml);
            }
            char q = open_tag[qpos];
            std::size_t qe = open_tag.find(q, qpos + 1);
            if (qe == Text::npos || qe >= tag_end_mark)
                return std::unexpected(InternalError::InvalidXml);
            bool strip = false;
            for (Text s : strip_names) {
                if (aname == s) { strip = true; break; }
            }
            if (!strip) w << open_tag.substr(pos, qe + 1 - pos);
            pos = qe + 1;
        }
    }
    for (const auto& kv : add_attrs) {
        w << " " << kv.name << "=\"";
        w.escape(kv.value);
        w << "\"";
    }
    w << (self_closing ? "/>" : ">");
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, w.text());
    if (!copied) return std::unexpected(copied.error());
    out_tag = *copied;
    return {};
}

struct SpanEdit {
    std::size_t start{};
    std::size_t end{};
    Text replacement{};
};

auto apply_span_edits(Environment& env, Text xml, Vec<SpanEdit>& edits,
                      Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    if (edits.size() == 0) {
        if (auto v = opc::validate_xml(env.memory, xml, {.cancel = cancel}); !v)
            return std::unexpected(v.error());
        auto b = env.blobs.copy(xml, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        out_blob = std::move(*b);
        return {};
    }
    // Insertion sort keeps noexcept kernel free of extra dependencies.
    for (std::size_t i = 1; i < edits.size(); ++i) {
        SpanEdit key = edits[i];
        std::size_t j = i;
        while (j > 0 && (edits[j - 1].start > key.start ||
                         (edits[j - 1].start == key.start && edits[j - 1].end > key.end))) {
            edits[j] = edits[j - 1];
            --j;
        }
        edits[j] = key;
    }
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < edits.size(); ++i) {
        const auto& e = edits[i];
        if (e.start < cursor || e.end < e.start || e.end > xml.size())
            return std::unexpected(InternalError::InvalidXml);
        w << xml.substr(cursor, e.start - cursor) << e.replacement;
        cursor = e.end;
    }
    w << xml.substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v)
        return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

auto resolve_master_index(const Vec<MasterMeta>& masters, Text loc, uint32_t& out_idx) noexcept -> Expected<void> {
    Text s = trim_ws(loc);
    if (s.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (starts_with_ascii(s, "master:")) {
        uint32_t idx = 0;
        if (!parse_u32(s.substr(7), idx) || idx >= masters.size())
            return std::unexpected(InternalError::Stale);
        out_idx = idx;
        return {};
    }
    uint32_t idx = 0;
    if (parse_u32(s, idx)) {
        if (idx >= masters.size()) return std::unexpected(InternalError::Stale);
        out_idx = idx;
        return {};
    }
    for (std::size_t i = 0; i < masters.size(); ++i) {
        if (eq_ascii(masters[i].uri, s)) { out_idx = static_cast<uint32_t>(i); return {}; }
    }
    for (std::size_t i = 0; i < masters.size(); ++i) {
        if (!masters[i].name.empty() && eq_ascii(masters[i].name, s)) {
            out_idx = static_cast<uint32_t>(i);
            return {};
        }
    }
    return std::unexpected(InternalError::Stale);
}

auto resolve_layout_index(const Vec<EnumeratedLayout>& layouts, Text loc, uint32_t& out_idx) noexcept -> Expected<void> {
    Text s = trim_ws(loc);
    if (s.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (starts_with_ascii(s, "layout:")) {
        uint32_t idx = 0;
        if (!parse_u32(s.substr(7), idx) || idx >= layouts.size())
            return std::unexpected(InternalError::Stale);
        out_idx = idx;
        return {};
    }
    uint32_t idx = 0;
    if (parse_u32(s, idx)) {
        if (idx >= layouts.size()) return std::unexpected(InternalError::Stale);
        out_idx = idx;
        return {};
    }
    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (eq_ascii(layouts[i].uri, s)) { out_idx = static_cast<uint32_t>(i); return {}; }
    }
    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (!layouts[i].name.empty() && eq_ascii(layouts[i].name, s)) {
            out_idx = static_cast<uint32_t>(i);
            return {};
        }
    }
    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (!layouts[i].type_attr.empty() && eq_ascii(layouts[i].type_attr, s)) {
            out_idx = static_cast<uint32_t>(i);
            return {};
        }
    }
    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (!layouts[i].kind.empty() && eq_ascii(layouts[i].kind, s)) {
            out_idx = static_cast<uint32_t>(i);
            return {};
        }
    }
    return std::unexpected(InternalError::Stale);
}

auto resolve_theme_uri(Environment& env, const PackageRoot* parts, const PresentationInfo& info,
                       const Vec<MasterMeta>& masters, Text loc, Text& out_uri) noexcept -> Expected<void> {
    Vec<Text> themes(env.memory, Budget::staging);
    auto push_unique = [&](Text uri) noexcept -> Expected<void> {
        if (uri.empty()) return {};
        for (std::size_t i = 0; i < themes.size(); ++i) {
            if (eq_ascii(themes[i], uri)) return {};
        }
        return themes.push(uri);
    };
    for (std::size_t i = 0; i < masters.size(); ++i) {
        if (auto r = push_unique(masters[i].theme_uri); !r) return r;
    }
    for (std::size_t i = 0; i < info.rels.size(); ++i) {
        if (ends_with_ascii(info.rels[i].type, kThemeRelSuffix) && !info.rels[i].external) {
            if (auto r = push_unique(info.rels[i].resolved); !r) return r;
        }
    }
    Text s = trim_ws(loc);
    if (s.empty()) {
        if (themes.size() == 0) return std::unexpected(InternalError::Stale);
        out_uri = themes[0];
        return {};
    }
    if (starts_with_ascii(s, "theme:")) {
        uint32_t idx = 0;
        if (!parse_u32(s.substr(6), idx) || idx >= themes.size())
            return std::unexpected(InternalError::Stale);
        out_uri = themes[idx];
        return {};
    }
    Text cand = s.starts_with('/') ? s.substr(1) : s;
    for (std::size_t i = 0; i < parts->items.size(); ++i) {
        if (eq_ascii(parts->items[i].name.text(), cand)) {
            out_uri = parts->items[i].name.text();
            return {};
        }
    }
    return std::unexpected(InternalError::Stale);
}

struct BgBuildParams {
    bool is_clear{};
    bool is_grad{};
    Text solid_hex{};
    Text start_hex{};
    Text end_hex{};
    int32_t grad_ang{5400000};
    bool has_alpha{};
    int32_t alpha_val{100000};
};

auto validate_bg_spec(SlabArena& arena, const DeckSlideBackgroundSpec& spec,
                      BgBuildParams& out) noexcept -> Expected<void> {
    out = BgBuildParams{};
    Text kind = spec.has_kind ? trim_ws(spec.kind) : Text{};
    if (kind.empty()) kind = (spec.has_start || spec.has_end) ? Text{"gradient"} : Text{"solid"};
    out.is_clear = eq_ascii(kind, "none") || eq_ascii(kind, "inherit") || eq_ascii(kind, "clear");
    out.is_grad = eq_ascii(kind, "gradient");
    const bool is_solid = eq_ascii(kind, "solid");
    if (!out.is_clear && !out.is_grad && !is_solid)
        return std::unexpected(InternalError::InvalidArgument);

    if (out.is_grad) {
        if (spec.has_start) {
            Text n{};
            if (!parse_hex_color(spec.start, n)) return std::unexpected(InternalError::InvalidArgument);
            auto h = copy_upper_hex6(arena, n);
            if (!h) return std::unexpected(h.error());
            out.start_hex = *h;
        } else {
            out.start_hex = "FFFFFF";
        }
        if (spec.has_end) {
            Text n{};
            if (!parse_hex_color(spec.end, n)) return std::unexpected(InternalError::InvalidArgument);
            auto h = copy_upper_hex6(arena, n);
            if (!h) return std::unexpected(h.error());
            out.end_hex = *h;
        } else {
            out.end_hex = "000000";
        }
        if (spec.has_angle_deg) {
            if (!std::isfinite(spec.angle_deg)) return std::unexpected(InternalError::InvalidArgument);
            out.grad_ang = static_cast<int32_t>(std::llround(spec.angle_deg * 60000.0));
        }
    } else if (is_solid) {
        if (!spec.has_color_rgba8) return std::unexpected(InternalError::InvalidArgument);
        char hexbuf[7]{};
        format_rgba_hex6(spec.color_rgba8, hexbuf);
        auto h = copy_text(arena, Text{hexbuf, 6});
        if (!h) return std::unexpected(h.error());
        out.solid_hex = *h;
        if (spec.has_alpha_pct100k) {
            if (spec.alpha_pct100k < 0 || spec.alpha_pct100k > 100000)
                return std::unexpected(InternalError::InvalidArgument);
            out.has_alpha = true;
            out.alpha_val = spec.alpha_pct100k;
        } else if ((spec.color_rgba8 & 0xFFu) != 0xFFu) {
            out.has_alpha = true;
            out.alpha_val = static_cast<int32_t>(std::llround((spec.color_rgba8 & 0xFFu) * 100000.0 / 255.0));
        }
    }
    return {};
}

auto build_bg_xml(Environment& env, SlabArena& arena, const BgBuildParams& p,
                  Text pres_pfx, bool strict, bool has_draw_ns, Text& out_xml) noexcept -> Expected<void> {
    if (p.is_clear) { out_xml = {}; return {}; }
    Writer bgw(env);
    bgw << "<";
    write_qname(bgw, pres_pfx, "bg");
    if (!has_draw_ns) bgw << R"( xmlns:a=")" << (strict ? kDrawStrictNs : kDrawNs) << R"(")";
    bgw << "><";
    write_qname(bgw, pres_pfx, "bgPr");
    bgw << ">";
    if (p.is_grad) {
        bgw << "<a:gradFill><a:gsLst>"
            << "<a:gs pos=\"0\"><a:srgbClr val=\"" << p.start_hex << "\"/></a:gs>"
            << "<a:gs pos=\"100000\"><a:srgbClr val=\"" << p.end_hex << "\"/></a:gs>"
            << "</a:gsLst><a:lin ang=\"" << p.grad_ang << "\"/></a:gradFill>";
    } else {
        bgw << "<a:solidFill><a:srgbClr val=\"" << p.solid_hex << "\"";
        if (p.has_alpha) {
            bgw << "><a:alpha val=\"" << p.alpha_val << "\"/></a:srgbClr>";
        } else {
            bgw << "/>";
        }
        bgw << "</a:solidFill>";
    }
    bgw << "<a:effectLst/></";
    write_qname(bgw, pres_pfx, "bgPr");
    bgw << "></";
    write_qname(bgw, pres_pfx, "bg");
    bgw << ">";
    if (!bgw.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, bgw.text());
    if (!copied) return std::unexpected(copied.error());
    out_xml = *copied;
    return {};
}

auto build_def_rpr_xml(Environment& env, SlabArena& arena, const DeckMasterTextStyleEdit& ed,
                       Text& out_xml) noexcept -> Expected<void> {
    Writer w(env);
    w << "<a:defRPr";
    if (ed.has_size_pt100) w << " sz=\"" << ed.size_pt100 << "\"";
    if (ed.has_bold) w << " b=\"" << (ed.bold ? "1" : "0") << "\"";
    if (ed.has_italic) w << " i=\"" << (ed.italic ? "1" : "0") << "\"";
    if (!ed.has_color && !ed.has_font) {
        w << "/>";
    } else {
        w << ">";
        if (ed.has_color) {
            w << "<a:solidFill><a:srgbClr val=\"" << ed.color << "\"/></a:solidFill>";
        }
        if (ed.has_font) {
            w << "<a:latin typeface=\"";
            w.escape(ed.font);
            w << "\"/>";
        }
        w << "</a:defRPr>";
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, w.text());
    if (!copied) return std::unexpected(copied.error());
    out_xml = *copied;
    return {};
}

Text style_role_tag(Text role) noexcept {
    if (eq_ascii(role, "title")) return "titleStyle";
    if (eq_ascii(role, "body")) return "bodyStyle";
    if (eq_ascii(role, "other")) return "otherStyle";
    return {};
}

auto build_master_style_elem(Environment& env, SlabArena& arena, Text pres_pfx,
                             const DeckMasterTextStyleEdit& ed, Text& out_xml) noexcept -> Expected<void> {
    Text tag = style_role_tag(ed.role);
    Text def_rpr{};
    if (auto r = build_def_rpr_xml(env, arena, ed, def_rpr); !r) return r;
    Writer w(env);
    w << "<"; write_qname(w, pres_pfx, tag); w << "><a:lvl1pPr>" << def_rpr << "</a:lvl1pPr></";
    write_qname(w, pres_pfx, tag); w << ">";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, w.text());
    if (!copied) return std::unexpected(copied.error());
    out_xml = *copied;
    return {};
}

auto format_font_elem(Environment& env, SlabArena& arena, Text draw_pfx, Text local,
                      Text typeface, Text& out_xml) noexcept -> Expected<void> {
    Writer w(env);
    w << "<"; write_qname(w, draw_pfx, local); w << " typeface=\"";
    w.escape(typeface);
    w << "\"/>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, w.text());
    if (!copied) return std::unexpected(copied.error());
    out_xml = *copied;
    return {};
}

auto format_color_slot_elem(Environment& env, SlabArena& arena, Text draw_pfx, Text slot,
                            Text hex6, Text& out_xml) noexcept -> Expected<void> {
    Writer w(env);
    w << "<"; write_qname(w, draw_pfx, slot); w << "><";
    write_qname(w, draw_pfx, "srgbClr"); w << " val=\"" << hex6 << "\"/></";
    write_qname(w, draw_pfx, slot); w << ">";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto copied = copy_text(arena, w.text());
    if (!copied) return std::unexpected(copied.error());
    out_xml = *copied;
    return {};
}

} // namespace

// ---------------------------------------------------------------------------
// deck.slides.set_theme_colors_fonts
// ---------------------------------------------------------------------------
auto Document::set_deck_theme_colors_fonts(HybridTxEngine* writer,
                                           const DeckSetThemeColorsFontsSpec& spec,
                                           Cancel cancel) noexcept -> Expected<uint32_t> {
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    const bool has_fonts = spec.has_major_latin || spec.has_major_ea || spec.has_major_cs ||
                           spec.has_minor_latin || spec.has_minor_ea || spec.has_minor_cs;
    if (!spec.has_theme_name && spec.colors.empty() && !has_fonts)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Text theme_name{};
    if (spec.has_theme_name) {
        theme_name = trim_ws(spec.theme_name);
        if (theme_name.empty()) return std::unexpected(InternalError::InvalidArgument);
    }

    auto validate_font = [&](bool has, Text raw, Text& out) noexcept -> Expected<void> {
        if (!has) return {};
        out = trim_ws(raw);
        if (out.empty()) return std::unexpected(InternalError::InvalidArgument);
        return {};
    };
    Text maj_lat{}, maj_ea{}, maj_cs{}, min_lat{}, min_ea{}, min_cs{};
    if (auto r = validate_font(spec.has_major_latin, spec.major_latin, maj_lat); !r) return std::unexpected(r.error());
    if (auto r = validate_font(spec.has_major_ea, spec.major_ea, maj_ea); !r) return std::unexpected(r.error());
    if (auto r = validate_font(spec.has_major_cs, spec.major_cs, maj_cs); !r) return std::unexpected(r.error());
    if (auto r = validate_font(spec.has_minor_latin, spec.minor_latin, min_lat); !r) return std::unexpected(r.error());
    if (auto r = validate_font(spec.has_minor_ea, spec.minor_ea, min_ea); !r) return std::unexpected(r.error());
    if (auto r = validate_font(spec.has_minor_cs, spec.minor_cs, min_cs); !r) return std::unexpected(r.error());

    Vec<DeckThemeColorSlotEdit> color_edits(env.memory, Budget::staging);
    for (const auto& ce : spec.colors) {
        if (!is_valid_theme_slot(ce.slot)) return std::unexpected(InternalError::InvalidArgument);
        for (std::size_t j = 0; j < color_edits.size(); ++j) {
            if (color_edits[j].slot == ce.slot) return std::unexpected(InternalError::InvalidArgument);
        }
        Text norm{};
        if (!parse_hex_color(ce.hex_rgb6, norm)) return std::unexpected(InternalError::InvalidArgument);
        auto upper = copy_upper_hex6(arena, norm);
        if (!upper) return std::unexpected(upper.error());
        if (auto p = color_edits.push({ce.slot, *upper}); !p) return std::unexpected(p.error());
    }

    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    Text theme_uri{};
    const bool has_master_loc = !trim_ws(spec.master_locator).empty();
    const bool has_theme_loc = !trim_ws(spec.theme_locator).empty();
    if (has_master_loc) {
        uint32_t midx = 0;
        if (auto r = resolve_master_index(masters, spec.master_locator, midx); !r)
            return std::unexpected(r.error());
        if (masters[midx].theme_uri.empty()) return std::unexpected(InternalError::Stale);
        theme_uri = masters[midx].theme_uri;
    }
    if (has_theme_loc) {
        Text explicit_uri{};
        if (auto r = resolve_theme_uri(env, parts_, info, masters, spec.theme_locator, explicit_uri); !r)
            return std::unexpected(r.error());
        if (has_master_loc && !eq_ascii(explicit_uri, theme_uri))
            return std::unexpected(InternalError::Conflict);
        theme_uri = explicit_uri;
    }
    if (!has_master_loc && !has_theme_loc) {
        if (auto r = resolve_theme_uri(env, parts_, info, masters, {}, theme_uri); !r)
            return std::unexpected(r.error());
    }

    auto tidx = parts_->find(theme_uri);
    if (!tidx) return std::unexpected(InternalError::Stale);
    auto tblob = parts_->items[*tidx].materialize(parts_->store, cancel);
    if (!tblob) return std::unexpected(tblob.error());
    const Text xml = tblob->text();

    // Parse theme XML spans.
    struct ElemSpan {
        bool found{};
        std::size_t start{};
        std::size_t open_end{};
        std::size_t close_start{};
        std::size_t end{};
        bool self_closing{};
    };
    struct FontGroupSpan {
        ElemSpan group{};
        ElemSpan latin{}, ea{}, cs{};
        bool has_extra_child{};
        std::size_t first_extra_start{};
    };

    Text draw_pfx = "a";
    ElemSpan theme_root{};
    ElemSpan clr_scheme{};
    ElemSpan font_scheme{};
    std::array<ElemSpan, 12> slot_spans{};
    FontGroupSpan major_grp{}, minor_grp{};

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_cs = false;
    unsigned cs_depth = 0;
    bool in_fs = false;
    unsigned fs_depth = 0;
    int active_fg = 0; // 1=major, 2=minor
    unsigned fg_depth = 0;
    int active_slot = -1;
    unsigned slot_depth = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1 && is_draw_ns(ev->ns()) && ev->local() == "theme") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                theme_root = {true, off, agt, agt, agt, sc};
                auto pfx = copy_text(arena, raw_tag_prefix(ev->bytes));
                if (!pfx) return std::unexpected(pfx.error());
                draw_pfx = *pfx;
            } else if (is_draw_ns(ev->ns()) && ev->local() == "clrScheme") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                clr_scheme = {true, off, agt, agt, agt, sc};
                in_cs = true; cs_depth = ev->depth;
            } else if (in_cs && ev->depth == cs_depth + 1 && is_draw_ns(ev->ns())) {
                for (int s = 0; s < 12; ++s) {
                    if (ev->local() == kThemeColorSlots[s]) {
                        std::size_t agt = 0; bool sc = false;
                        if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                        slot_spans[s] = {true, off, agt, agt, agt, sc};
                        active_slot = s; slot_depth = ev->depth;
                        break;
                    }
                }
            } else if (is_draw_ns(ev->ns()) && ev->local() == "fontScheme") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                font_scheme = {true, off, agt, agt, agt, sc};
                in_fs = true; fs_depth = ev->depth;
            } else if (in_fs && ev->depth == fs_depth + 1 && is_draw_ns(ev->ns())) {
                if (ev->local() == "majorFont" || ev->local() == "minorFont") {
                    std::size_t agt = 0; bool sc = false;
                    if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                    active_fg = (ev->local() == "majorFont") ? 1 : 2;
                    fg_depth = ev->depth;
                    FontGroupSpan& fg = (active_fg == 1) ? major_grp : minor_grp;
                    fg.group = {true, off, agt, agt, agt, sc};
                }
            } else if (active_fg != 0 && ev->depth == fg_depth + 1 && is_draw_ns(ev->ns())) {
                FontGroupSpan& fg = (active_fg == 1) ? major_grp : minor_grp;
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                if (ev->local() == "latin") fg.latin = {true, off, agt, agt, agt, sc};
                else if (ev->local() == "ea") fg.ea = {true, off, agt, agt, agt, sc};
                else if (ev->local() == "cs") fg.cs = {true, off, agt, agt, agt, sc};
                else if (!fg.has_extra_child) { fg.has_extra_child = true; fg.first_extra_start = off; }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (active_slot >= 0 && ev->depth == slot_depth) {
                slot_spans[active_slot].close_start = off;
                slot_spans[active_slot].end = end_off;
                active_slot = -1;
            } else if (in_cs && ev->depth == cs_depth) {
                clr_scheme.close_start = off;
                clr_scheme.end = end_off;
                in_cs = false;
            } else if (active_fg != 0 && ev->depth == fg_depth + 1 && is_draw_ns(ev->ns())) {
                FontGroupSpan& fg = (active_fg == 1) ? major_grp : minor_grp;
                if (ev->local() == "latin" && fg.latin.found && fg.latin.end == fg.latin.open_end) {
                    fg.latin.close_start = off; fg.latin.end = end_off;
                } else if (ev->local() == "ea" && fg.ea.found && fg.ea.end == fg.ea.open_end) {
                    fg.ea.close_start = off; fg.ea.end = end_off;
                } else if (ev->local() == "cs" && fg.cs.found && fg.cs.end == fg.cs.open_end) {
                    fg.cs.close_start = off; fg.cs.end = end_off;
                }
            } else if (active_fg != 0 && ev->depth == fg_depth) {
                FontGroupSpan& fg = (active_fg == 1) ? major_grp : minor_grp;
                fg.group.close_start = off; fg.group.end = end_off;
                active_fg = 0;
            } else if (in_fs && ev->depth == fs_depth) {
                font_scheme.close_start = off; font_scheme.end = end_off;
                in_fs = false;
            }
        }
    }

    if (!theme_root.found) return std::unexpected(InternalError::InvalidXml);
    if (color_edits.size() > 0 && !clr_scheme.found) return std::unexpected(InternalError::InvalidXml);
    const bool want_major = spec.has_major_latin || spec.has_major_ea || spec.has_major_cs;
    const bool want_minor = spec.has_minor_latin || spec.has_minor_ea || spec.has_minor_cs;
    if ((want_major || want_minor) && !font_scheme.found) return std::unexpected(InternalError::InvalidXml);
    if (want_major && !major_grp.group.found) return std::unexpected(InternalError::InvalidXml);
    if (want_minor && !minor_grp.group.found) return std::unexpected(InternalError::InvalidXml);

    Vec<SpanEdit> edits(env.memory, Budget::staging);
    uint32_t applied = 0;

    if (spec.has_theme_name) {
        const Text strip[1] = {"name"};
        const AttrPair add[1] = {{"name", theme_name}};
        Text updated_tag{};
        if (auto r = rewrite_start_tag_attrs(env, arena,
                                             xml.substr(theme_root.start, theme_root.open_end - theme_root.start),
                                             strip, add, updated_tag); !r)
            return std::unexpected(r.error());
        if (auto p = edits.push({theme_root.start, theme_root.open_end, updated_tag}); !p)
            return std::unexpected(p.error());
        ++applied;
    }

    // Color scheme slot replacements + missing slot insertions.
    Writer missing_slots(env);
    bool has_missing_slots = false;
    for (std::size_t i = 0; i < color_edits.size(); ++i) {
        int sidx = -1;
        for (int s = 0; s < 12; ++s) {
            if (kThemeColorSlots[s] == color_edits[i].slot) { sidx = s; break; }
        }
        Text slot_xml{};
        if (auto r = format_color_slot_elem(env, arena, draw_pfx, color_edits[i].slot,
                                            color_edits[i].hex_rgb6, slot_xml); !r)
            return std::unexpected(r.error());
        if (slot_spans[sidx].found) {
            if (auto p = edits.push({slot_spans[sidx].start, slot_spans[sidx].end, slot_xml}); !p)
                return std::unexpected(p.error());
        } else {
            missing_slots << slot_xml;
            has_missing_slots = true;
        }
        ++applied;
    }
    if (has_missing_slots) {
        if (!missing_slots.good()) return std::unexpected(InternalError::BudgetExceeded);
        auto mc = copy_text(arena, missing_slots.text());
        if (!mc) return std::unexpected(mc.error());
        if (clr_scheme.self_closing) {
            Writer rw(env);
            rw << xml.substr(clr_scheme.start, clr_scheme.open_end - clr_scheme.start - 2)
               << ">" << *mc << "</";
            write_qname(rw, draw_pfx, "clrScheme");
            rw << ">";
            if (!rw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto rc = copy_text(arena, rw.text());
            if (!rc) return std::unexpected(rc.error());
            if (auto p = edits.push({clr_scheme.start, clr_scheme.end, *rc}); !p)
                return std::unexpected(p.error());
        } else {
            if (auto p = edits.push({clr_scheme.close_start, clr_scheme.close_start, *mc}); !p)
                return std::unexpected(p.error());
        }
    }

    auto apply_font_group = [&](const FontGroupSpan& fg, Text group_tag,
                                bool h_lat, Text lat, bool h_ea, Text ea, bool h_cs, Text cs) noexcept -> Expected<void> {
        if (!h_lat && !h_ea && !h_cs) return {};
        auto patch_existing = [&](const ElemSpan& sp, Text local, Text tf) noexcept -> Expected<void> {
            const Text strip[1] = {"typeface"};
            const AttrPair add[1] = {{"typeface", tf}};
            Text updated{};
            if (auto r = rewrite_start_tag_attrs(env, arena, xml.substr(sp.start, sp.open_end - sp.start),
                                                 strip, add, updated); !r)
                return r;
            ++applied;
            (void)local;
            return edits.push({sp.start, sp.open_end, updated});
        };

        if (fg.group.self_closing) {
            Writer rw(env);
            rw << xml.substr(fg.group.start, fg.group.open_end - fg.group.start - 2) << ">";
            if (h_lat) { Text x{}; if (auto r = format_font_elem(env, arena, draw_pfx, "latin", lat, x); !r) return r; rw << x; ++applied; }
            if (h_ea)  { Text x{}; if (auto r = format_font_elem(env, arena, draw_pfx, "ea", ea, x); !r) return r; rw << x; ++applied; }
            if (h_cs)  { Text x{}; if (auto r = format_font_elem(env, arena, draw_pfx, "cs", cs, x); !r) return r; rw << x; ++applied; }
            rw << "</"; write_qname(rw, draw_pfx, group_tag); rw << ">";
            if (!rw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto rc = copy_text(arena, rw.text());
            if (!rc) return std::unexpected(rc.error());
            return edits.push({fg.group.start, fg.group.end, *rc});
        }

        if (h_lat && fg.latin.found) { if (auto r = patch_existing(fg.latin, "latin", lat); !r) return r; }
        if (h_ea && fg.ea.found) { if (auto r = patch_existing(fg.ea, "ea", ea); !r) return r; }
        if (h_cs && fg.cs.found) { if (auto r = patch_existing(fg.cs, "cs", cs); !r) return r; }

        // Insert missing latin/ea/cs strictly in ECMA-376 order: latin -> ea -> cs -> font* / extLst.
        const bool ins_lat = h_lat && !fg.latin.found;
        const bool ins_ea = h_ea && !fg.ea.found;
        const bool ins_cs = h_cs && !fg.cs.found;
        if (ins_lat || ins_ea || ins_cs) {
            // Queue inserts grouped by exact anchor offset to avoid zero-length collisions.
            std::size_t off_lat = fg.group.open_end;
            std::size_t off_ea = fg.latin.found ? fg.latin.end : off_lat;
            std::size_t off_cs = fg.ea.found ? fg.ea.end : off_ea;
            struct Ins { std::size_t off; Text local; Text val; };
            std::array<Ins, 3> items{};
            std::size_t n = 0;
            if (ins_lat) items[n++] = {off_lat, "latin", lat};
            if (ins_ea) items[n++] = {off_ea, "ea", ea};
            if (ins_cs) items[n++] = {off_cs, "cs", cs};
            std::size_t i = 0;
            while (i < n) {
                std::size_t cur_off = items[i].off;
                Writer iw(env);
                while (i < n && items[i].off == cur_off) {
                    Text x{};
                    if (auto r = format_font_elem(env, arena, draw_pfx, items[i].local, items[i].val, x); !r) return r;
                    iw << x;
                    ++applied;
                    ++i;
                }
                if (!iw.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto ic = copy_text(arena, iw.text());
                if (!ic) return std::unexpected(ic.error());
                if (auto r = edits.push({cur_off, cur_off, *ic}); !r) return r;
            }
        }
        return {};
    };

    if (auto r = apply_font_group(major_grp, "majorFont", spec.has_major_latin, maj_lat,
                                  spec.has_major_ea, maj_ea, spec.has_major_cs, maj_cs); !r)
        return std::unexpected(r.error());
    if (auto r = apply_font_group(minor_grp, "minorFont", spec.has_minor_latin, min_lat,
                                  spec.has_minor_ea, min_ea, spec.has_minor_cs, min_cs); !r)
        return std::unexpected(r.error());

    Blob out_blob{};
    if (auto r = apply_span_edits(env, xml, edits, out_blob, cancel); !r)
        return std::unexpected(r.error());
    return write_xml(writer, theme_uri, out_blob.text(), cancel).transform([applied] {
        return applied > 0 ? applied : 1u;
    });
}

// ---------------------------------------------------------------------------
// deck.slides.edit_master_layout
// ---------------------------------------------------------------------------
auto Document::edit_deck_master_layout(HybridTxEngine* writer,
                                       const DeckEditMasterLayoutSpec& spec,
                                       Cancel cancel) noexcept -> Expected<uint32_t> {
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (spec.is_master && spec.has_show_master_shapes)
        return std::unexpected(InternalError::InvalidArgument);
    if (!spec.is_master && !spec.text_styles.empty())
        return std::unexpected(InternalError::InvalidArgument);
    if (!spec.has_name && !spec.has_background && !spec.has_show_master_shapes &&
        !spec.has_preserve && spec.text_styles.empty())
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Text new_name{};
    if (spec.has_name) {
        new_name = trim_ws(spec.name);
        if (new_name.empty()) return std::unexpected(InternalError::InvalidArgument);
    }

    BgBuildParams bg_params{};
    if (spec.has_background) {
        if (auto r = validate_bg_spec(arena, spec.background, bg_params); !r)
            return std::unexpected(r.error());
    }

    Vec<DeckMasterTextStyleEdit> style_edits(env.memory, Budget::staging);
    for (const auto& st : spec.text_styles) {
        if (style_role_tag(st.role).empty()) return std::unexpected(InternalError::InvalidArgument);
        if (!st.has_size_pt100 && !st.has_bold && !st.has_italic && !st.has_color && !st.has_font)
            return std::unexpected(InternalError::InvalidArgument);
        if (st.has_size_pt100 && st.size_pt100 <= 0)
            return std::unexpected(InternalError::InvalidArgument);
        DeckMasterTextStyleEdit norm = st;
        if (st.has_color) {
            Text cnorm{};
            if (!parse_hex_color(st.color, cnorm)) return std::unexpected(InternalError::InvalidArgument);
            auto cu = copy_upper_hex6(arena, cnorm);
            if (!cu) return std::unexpected(cu.error());
            norm.color = *cu;
        }
        if (st.has_font) {
            norm.font = trim_ws(st.font);
            if (norm.font.empty()) return std::unexpected(InternalError::InvalidArgument);
        }
        for (std::size_t j = 0; j < style_edits.size(); ++j) {
            if (eq_ascii(style_edits[j].role, norm.role))
                return std::unexpected(InternalError::InvalidArgument);
        }
        if (auto p = style_edits.push(norm); !p) return std::unexpected(p.error());
    }

    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    Text target_uri{};
    if (spec.is_master) {
        uint32_t midx = 0;
        if (auto r = resolve_master_index(masters, spec.target_locator, midx); !r)
            return std::unexpected(r.error());
        target_uri = masters[midx].uri;
    } else {
        uint32_t lidx = 0;
        if (auto r = resolve_layout_index(layouts, spec.target_locator, lidx); !r)
            return std::unexpected(r.error());
        const auto& el = layouts[lidx];
        if (spec.has_name) {
            for (std::size_t i = 0; i < layouts.size(); ++i) {
                if (i == lidx) continue;
                if (layouts[i].master_index == el.master_index && eq_ascii(layouts[i].name, new_name))
                    return std::unexpected(InternalError::Conflict);
            }
        }
        target_uri = el.uri;
    }

    auto pidx = parts_->find(target_uri);
    if (!pidx) return std::unexpected(InternalError::Stale);
    auto pblob = parts_->items[*pidx].materialize(parts_->store, cancel);
    if (!pblob) return std::unexpected(pblob.error());
    const Text xml = pblob->text();

    Text pres_pfx = "p";
    bool has_draw_ns = false;
    bool root_found = false, csld_found = false, csld_sc = false, bg_found = false, sptree_found = false;
    bool tx_found = false, tx_sc = false;
    std::size_t root_start = 0, root_open_end = 0, root_close_start = 0;
    std::size_t csld_start = 0, csld_open_end = 0, csld_end = 0;
    std::size_t bg_start = 0, bg_end = 0, sptree_start = 0;
    std::size_t tx_start = 0, tx_close_start = 0, tx_end = 0, ext_lst_start = 0;
    bool has_ext_lst = false;
    struct TxRoleSpan { bool found{}; std::size_t start{}, end{}; };
    std::array<TxRoleSpan, 3> role_spans{}; // 0=title, 1=body, 2=other

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_csld = false, in_bg = false, in_tx = false;
    unsigned bg_depth = 0, tx_depth = 0;
    int active_role = -1;
    const Text expected_root = spec.is_master ? Text{"sldMaster"} : Text{"sldLayout"};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == expected_root) {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                root_found = true;
                root_start = off;
                root_open_end = agt;
                auto pfx = copy_text(arena, raw_tag_prefix(ev->bytes));
                if (!pfx) return std::unexpected(pfx.error());
                pres_pfx = *pfx;
                has_draw_ns = (ev->bytes.find("xmlns:a=") != Text::npos);
            } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                csld_found = true; csld_sc = sc;
                csld_start = off; csld_open_end = agt;
                in_csld = true;
            } else if (in_csld && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "bg") {
                bg_found = true; bg_start = off; in_bg = true; bg_depth = ev->depth;
            } else if (in_csld && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "spTree" && !sptree_found) {
                sptree_found = true; sptree_start = off;
            } else if (spec.is_master && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "txStyles") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                tx_found = true; tx_sc = sc; tx_start = off; in_tx = true; tx_depth = ev->depth;
            } else if (in_tx && ev->depth == tx_depth + 1 && is_pres_ns(ev->ns())) {
                if (ev->local() == "titleStyle") { active_role = 0; role_spans[0].found = true; role_spans[0].start = off; }
                else if (ev->local() == "bodyStyle") { active_role = 1; role_spans[1].found = true; role_spans[1].start = off; }
                else if (ev->local() == "otherStyle") { active_role = 2; role_spans[2].found = true; role_spans[2].start = off; }
            } else if (spec.is_master && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "extLst" && !has_ext_lst) {
                has_ext_lst = true; ext_lst_start = off;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (in_bg && ev->depth == bg_depth) { bg_end = end_off; in_bg = false; }
            else if (in_csld && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                csld_end = end_off; in_csld = false;
            } else if (active_role >= 0 && ev->depth == tx_depth + 1) {
                role_spans[active_role].end = end_off; active_role = -1;
            } else if (in_tx && ev->depth == tx_depth) {
                tx_close_start = off; tx_end = end_off; in_tx = false;
            } else if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == expected_root) {
                root_close_start = off;
            }
        }
    }

    if (!root_found || !csld_found) return std::unexpected(InternalError::InvalidXml);

    Vec<SpanEdit> edits(env.memory, Budget::staging);
    if (spec.has_preserve || spec.has_show_master_shapes) {
        Vec<Text> strip(env.memory, Budget::staging);
        Vec<AttrPair> add(env.memory, Budget::staging);
        if (spec.has_preserve) {
            if (auto r = strip.push("preserve"); !r) return std::unexpected(r.error());
            if (spec.preserve) {
                if (auto r = add.push({"preserve", "1"}); !r) return std::unexpected(r.error());
            } else {
                if (auto r = add.push({"preserve", "0"}); !r) return std::unexpected(r.error());
            }
        }
        if (spec.has_show_master_shapes) {
            if (auto r = strip.push("showMasterSp"); !r) return std::unexpected(r.error());
            if (auto r = add.push({"showMasterSp", spec.show_master_shapes ? "1" : "0"}); !r)
                return std::unexpected(r.error());
        }
        Text updated{};
        if (auto r = rewrite_start_tag_attrs(env, arena, xml.substr(root_start, root_open_end - root_start),
                                             {strip.data(), strip.size()}, {add.data(), add.size()}, updated); !r)
            return std::unexpected(r.error());
        if (auto p = edits.push({root_start, root_open_end, updated}); !p) return std::unexpected(p.error());
    }

    if (spec.has_name) {
        const Text strip[1] = {"name"};
        const AttrPair add[1] = {{"name", new_name}};
        Text updated{};
        if (auto r = rewrite_start_tag_attrs(env, arena, xml.substr(csld_start, csld_open_end - csld_start),
                                             strip, add, updated); !r)
            return std::unexpected(r.error());
        if (auto p = edits.push({csld_start, csld_open_end, updated}); !p) return std::unexpected(p.error());
    }

    if (spec.has_background) {
        Text bg_xml{};
        if (auto r = build_bg_xml(env, arena, bg_params, pres_pfx, info.strict, has_draw_ns, bg_xml); !r)
            return std::unexpected(r.error());
        if (bg_found) {
            if (auto p = edits.push({bg_start, bg_end, bg_xml}); !p) return std::unexpected(p.error());
        } else if (!bg_xml.empty()) {
            if (csld_sc) {
                Writer cw(env);
                cw << xml.substr(csld_start, csld_open_end - csld_start - 2) << ">" << bg_xml << "</";
                write_qname(cw, pres_pfx, "cSld");
                cw << ">";
                if (!cw.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto cc = copy_text(arena, cw.text());
                if (!cc) return std::unexpected(cc.error());
                // Replace any pending cSld start-tag edit if renamed too.
                if (spec.has_name && edits.size() > 0 && edits[edits.size() - 1].start == csld_start) {
                    Text renamed = edits[edits.size() - 1].replacement;
                    edits.truncate(edits.size() - 1);
                    Writer rw(env);
                    rw << renamed.substr(0, renamed.size() - 2) << ">" << bg_xml << "</";
                    write_qname(rw, pres_pfx, "cSld");
                    rw << ">";
                    if (!rw.good()) return std::unexpected(InternalError::BudgetExceeded);
                    auto rc = copy_text(arena, rw.text());
                    if (!rc) return std::unexpected(rc.error());
                    if (auto p = edits.push({csld_start, csld_end, *rc}); !p) return std::unexpected(p.error());
                } else {
                    if (auto p = edits.push({csld_start, csld_end, *cc}); !p) return std::unexpected(p.error());
                }
            } else {
                const std::size_t ins_at = sptree_found ? sptree_start : csld_open_end;
                if (auto p = edits.push({ins_at, ins_at, bg_xml}); !p) return std::unexpected(p.error());
            }
        }
    }

    if (style_edits.size() > 0) {
        if (!tx_found || tx_sc) {
            // Emit a complete <p:txStyles> in ECMA-376 order (titleStyle, bodyStyle, otherStyle).
            Writer tw(env);
            tw << "<"; write_qname(tw, pres_pfx, "txStyles"); tw << ">";
            static constexpr Text kOrder[3] = {"title", "body", "other"};
            for (Text rname : kOrder) {
                for (std::size_t i = 0; i < style_edits.size(); ++i) {
                    if (eq_ascii(style_edits[i].role, rname)) {
                        Text sx{};
                        if (auto r = build_master_style_elem(env, arena, pres_pfx, style_edits[i], sx); !r)
                            return std::unexpected(r.error());
                        tw << sx;
                    }
                }
            }
            tw << "</"; write_qname(tw, pres_pfx, "txStyles"); tw << ">";
            if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto tc = copy_text(arena, tw.text());
            if (!tc) return std::unexpected(tc.error());
            if (tx_found) {
                if (auto p = edits.push({tx_start, tx_end, *tc}); !p) return std::unexpected(p.error());
            } else {
                const std::size_t ins = has_ext_lst ? ext_lst_start : root_close_start;
                if (auto p = edits.push({ins, ins, *tc}); !p) return std::unexpected(p.error());
            }
        } else {
            Writer missing_tx(env);
            bool has_missing_tx = false;
            static constexpr Text kOrder[3] = {"title", "body", "other"};
            for (int ri = 0; ri < 3; ++ri) {
                for (std::size_t i = 0; i < style_edits.size(); ++i) {
                    if (!eq_ascii(style_edits[i].role, kOrder[ri])) continue;
                    Text sx{};
                    if (auto r = build_master_style_elem(env, arena, pres_pfx, style_edits[i], sx); !r)
                        return std::unexpected(r.error());
                    if (role_spans[ri].found) {
                        if (auto p = edits.push({role_spans[ri].start, role_spans[ri].end, sx}); !p)
                            return std::unexpected(p.error());
                    } else {
                        missing_tx << sx;
                        has_missing_tx = true;
                    }
                }
            }
            if (has_missing_tx) {
                if (!missing_tx.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto mc = copy_text(arena, missing_tx.text());
                if (!mc) return std::unexpected(mc.error());
                if (auto p = edits.push({tx_close_start, tx_close_start, *mc}); !p) return std::unexpected(p.error());
            }
        }
    }

    Blob out_blob{};
    if (auto r = apply_span_edits(env, xml, edits, out_blob, cancel); !r)
        return std::unexpected(r.error());
    return write_xml(writer, target_uri, out_blob.text(), cancel).transform([] { return 1u; });
}

// ---------------------------------------------------------------------------
// deck.slides.clone_layout
// ---------------------------------------------------------------------------
auto Document::clone_deck_layout(HybridTxEngine* writer, const DeckCloneLayoutSpec& spec,
                                 Cancel cancel) noexcept -> Expected<uint32_t> {
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    Text new_name = trim_ws(spec.name);
    if (new_name.empty()) return std::unexpected(InternalError::InvalidArgument);
    Text type_attr = trim_ws(spec.type_attr);
    if (!type_attr.empty() && !is_valid_layout_type(type_attr))
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    uint32_t src_lidx = 0;
    if (auto r = resolve_layout_index(layouts, spec.source_layout_locator, src_lidx); !r)
        return std::unexpected(r.error());
    const auto& src_layout = layouts[src_lidx];

    uint32_t target_midx = src_layout.master_index;
    if (!trim_ws(spec.target_master_locator).empty()) {
        if (auto r = resolve_master_index(masters, spec.target_master_locator, target_midx); !r)
            return std::unexpected(r.error());
    }
    if (target_midx >= masters.size()) return std::unexpected(InternalError::Stale);
    const auto& target_master = masters[target_midx];

    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (layouts[i].master_index == target_midx && eq_ascii(layouts[i].name, new_name))
            return std::unexpected(InternalError::Conflict);
    }

    auto src_part_idx = parts_->find(src_layout.uri);
    auto master_part_idx = parts_->find(target_master.uri);
    if (!src_part_idx || !master_part_idx) return std::unexpected(InternalError::Stale);

    auto src_blob = parts_->items[*src_part_idx].materialize(parts_->store, cancel);
    auto master_blob = parts_->items[*master_part_idx].materialize(parts_->store, cancel);
    if (!src_blob || !master_blob) return std::unexpected(InternalError::InvalidArgument);

    // Allocate unique layout URI and ECMA-376 layout ID (>= 2147483648).
    auto new_uri = allocate_unique_uri(arena, parts_, "ppt/slideLayouts/slideLayout", ".xml");
    if (!new_uri) return std::unexpected(new_uri.error());

    uint32_t max_id = 2147483647u;
    for (std::size_t i = 0; i < masters.size(); ++i) {
        if (masters[i].has_master_id && masters[i].master_id > max_id) max_id = masters[i].master_id;
    }
    for (std::size_t i = 0; i < layouts.size(); ++i) {
        if (layouts[i].has_layout_id && layouts[i].layout_id > max_id) max_id = layouts[i].layout_id;
    }
    if (max_id == std::numeric_limits<uint32_t>::max()) return std::unexpected(InternalError::BudgetExceeded);
    const uint32_t new_layout_id = max_id + 1u;

    // 1. Clone and patch source layout XML.
    Blob cloned_layout_blob{};
    {
        const Text sxml = src_blob->text();
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, sxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool root_found = false, csld_found = false;
        std::size_t root_start = 0, root_open_end = 0, csld_start = 0, csld_open_end = 0;
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind != opc::Event::Kind::Start) continue;
            const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - sxml.data());
            if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sldLayout") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(sxml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                root_found = true; root_start = off; root_open_end = agt;
            } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                std::size_t agt = 0; bool sc = false;
                if (!find_start_tag_end(sxml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                csld_found = true; csld_start = off; csld_open_end = agt;
            }
        }
        if (!root_found || !csld_found) return std::unexpected(InternalError::InvalidXml);

        Vec<SpanEdit> edits(env.memory, Budget::staging);
        if (!type_attr.empty() || spec.has_preserve || spec.has_show_master_shapes) {
            Vec<Text> strip(env.memory, Budget::staging);
            Vec<AttrPair> add(env.memory, Budget::staging);
            if (!type_attr.empty()) {
                if (auto r = strip.push("type"); !r) return std::unexpected(r.error());
                if (auto r = add.push({"type", type_attr}); !r) return std::unexpected(r.error());
            }
            if (spec.has_preserve) {
                if (auto r = strip.push("preserve"); !r) return std::unexpected(r.error());
                if (auto r = add.push({"preserve", spec.preserve ? "1" : "0"}); !r) return std::unexpected(r.error());
            }
            if (spec.has_show_master_shapes) {
                if (auto r = strip.push("showMasterSp"); !r) return std::unexpected(r.error());
                if (auto r = add.push({"showMasterSp", spec.show_master_shapes ? "1" : "0"}); !r)
                    return std::unexpected(r.error());
            }
            Text updated{};
            if (auto r = rewrite_start_tag_attrs(env, arena, sxml.substr(root_start, root_open_end - root_start),
                                                 {strip.data(), strip.size()}, {add.data(), add.size()}, updated); !r)
                return std::unexpected(r.error());
            if (auto p = edits.push({root_start, root_open_end, updated}); !p) return std::unexpected(p.error());
        }
        const Text cstrip[1] = {"name"};
        const AttrPair cadd[1] = {{"name", new_name}};
        Text updated_csld{};
        if (auto r = rewrite_start_tag_attrs(env, arena, sxml.substr(csld_start, csld_open_end - csld_start),
                                             cstrip, cadd, updated_csld); !r)
            return std::unexpected(r.error());
        if (auto p = edits.push({csld_start, csld_open_end, updated_csld}); !p) return std::unexpected(p.error());

        if (auto r = apply_span_edits(env, sxml, edits, cloned_layout_blob, cancel); !r)
            return std::unexpected(r.error());
    }

    // 2. Build cloned layout .rels preserving non-slideMaster relationships.
    Vec<RelEntry> src_lrels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, src_layout.uri, src_lrels, cancel); !r)
        return std::unexpected(r.error());
    Vec<RelEntry> new_lrels(env.memory, Budget::staging);
    for (std::size_t i = 0; i < src_lrels.size(); ++i) {
        if (ends_with_ascii(src_lrels[i].type, kSlideMasterRelSuffix)) continue;
        RelEntry copy = src_lrels[i];
        if (!copy.external && !copy.resolved.empty()) {
            auto rel_tg = make_relative_target(arena, *new_uri, copy.resolved);
            if (!rel_tg) return std::unexpected(rel_tg.error());
            copy.target = *rel_tg;
        }
        if (auto p = new_lrels.push(copy); !p) return std::unexpected(p.error());
    }
    {
        auto m_rel_tg = make_relative_target(arena, *new_uri, target_master.uri);
        if (!m_rel_tg) return std::unexpected(m_rel_tg.error());
        Text dummy_rid{};
        bool dummy_chg = false;
        const Text m_rel_type = info.strict ? kSlideMasterStrictRelType : kSlideMasterRelType;
        if (auto r = ensure_rel(arena, new_lrels, m_rel_type, *m_rel_tg, target_master.uri, false, dummy_rid, dummy_chg); !r)
            return std::unexpected(r.error());
    }

    // 3. Register new slideLayout relationship on target master .rels.
    Vec<RelEntry> mrels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, target_master.uri, mrels, cancel); !r)
        return std::unexpected(r.error());
    Text master_layout_rid{};
    {
        auto l_rel_tg = make_relative_target(arena, target_master.uri, *new_uri);
        if (!l_rel_tg) return std::unexpected(l_rel_tg.error());
        bool chg = false;
        const Text l_rel_type = info.strict ? kSlideLayoutStrictRelType : kSlideLayoutRelType;
        if (auto r = ensure_rel(arena, mrels, l_rel_type, *l_rel_tg, *new_uri, false, master_layout_rid, chg); !r)
            return std::unexpected(r.error());
    }

    // 4. Insert <p:sldLayoutId id="..." r:id="..."/> into target master XML.
    Blob updated_master_blob{};
    {
        const Text mxml = master_blob->text();
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, mxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        Text pres_pfx = "p";
        bool has_rel_ns = false;
        bool root_found = false, ll_found = false, ll_sc = false;
        std::size_t root_start = 0, root_open_end = 0, root_close_start = 0;
        std::size_t ll_start = 0, ll_open_end = 0, ll_close_start = 0, ll_end = 0;
        std::size_t clr_map_end = 0, csld_end = 0;
        bool has_clr_map = false, has_csld = false;
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - mxml.data());
            if (ev->kind == opc::Event::Kind::Start) {
                if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sldMaster") {
                    std::size_t agt = 0; bool sc = false;
                    if (!find_start_tag_end(mxml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                    root_found = true; root_start = off; root_open_end = agt;
                    auto pfx = copy_text(arena, raw_tag_prefix(ev->bytes));
                    if (!pfx) return std::unexpected(pfx.error());
                    pres_pfx = *pfx;
                    has_rel_ns = (ev->bytes.find("xmlns:r=") != Text::npos);
                } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "sldLayoutIdLst") {
                    std::size_t agt = 0; bool sc = false;
                    if (!find_start_tag_end(mxml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                    ll_found = true; ll_sc = sc; ll_start = off; ll_open_end = agt;
                }
            } else if (ev->kind == opc::Event::Kind::End) {
                const std::size_t end_off = off + ev->bytes.size();
                if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                    has_csld = true; csld_end = end_off;
                } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "clrMap") {
                    has_clr_map = true; clr_map_end = end_off;
                } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "sldLayoutIdLst") {
                    ll_close_start = off; ll_end = end_off;
                } else if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sldMaster") {
                    root_close_start = off;
                }
            }
        }
        if (!root_found) return std::unexpected(InternalError::InvalidXml);

        Writer entry_w(env);
        entry_w << "<"; write_qname(entry_w, pres_pfx, "sldLayoutId");
        entry_w << " id=\"" << new_layout_id << "\" r:id=\"";
        entry_w.escape(master_layout_rid);
        entry_w << "\"/>";
        if (!entry_w.good()) return std::unexpected(InternalError::BudgetExceeded);
        auto entry_txt = copy_text(arena, entry_w.text());
        if (!entry_txt) return std::unexpected(entry_txt.error());

        Vec<SpanEdit> edits(env.memory, Budget::staging);
        if (!has_rel_ns) {
            const AttrPair add[1] = {{"xmlns:r", info.strict ? kRelStrictNs : kRelNs}};
            Text updated_root{};
            if (auto r = rewrite_start_tag_attrs(env, arena, mxml.substr(root_start, root_open_end - root_start),
                                                 {}, add, updated_root); !r)
                return std::unexpected(r.error());
            if (auto p = edits.push({root_start, root_open_end, updated_root}); !p)
                return std::unexpected(p.error());
        }
        if (ll_found) {
            if (ll_sc) {
                Writer lw(env);
                lw << "<"; write_qname(lw, pres_pfx, "sldLayoutIdLst"); lw << ">"
                   << *entry_txt << "</"; write_qname(lw, pres_pfx, "sldLayoutIdLst"); lw << ">";
                if (!lw.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto lc = copy_text(arena, lw.text());
                if (!lc) return std::unexpected(lc.error());
                if (auto p = edits.push({ll_start, ll_end, *lc}); !p) return std::unexpected(p.error());
            } else {
                if (auto p = edits.push({ll_close_start, ll_close_start, *entry_txt}); !p)
                    return std::unexpected(p.error());
            }
        } else {
            Writer lw(env);
            lw << "<"; write_qname(lw, pres_pfx, "sldLayoutIdLst"); lw << ">"
               << *entry_txt << "</"; write_qname(lw, pres_pfx, "sldLayoutIdLst"); lw << ">";
            if (!lw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto lc = copy_text(arena, lw.text());
            if (!lc) return std::unexpected(lc.error());
            const std::size_t ins = has_clr_map ? clr_map_end : (has_csld ? csld_end : root_close_start);
            if (auto p = edits.push({ins, ins, *lc}); !p) return std::unexpected(p.error());
        }

        if (auto r = apply_span_edits(env, mxml, edits, updated_master_blob, cancel); !r)
            return std::unexpected(r.error());
    }

    // 5. Register Override in [Content_Types].xml.
    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, cancel); !r)
        return std::unexpected(r.error());
    auto ct_chg = ct.set_override(arena, *new_uri, kSlideLayoutContentType);
    if (!ct_chg) return std::unexpected(ct_chg.error());

    // 6. Stage all 5 parts atomically before mutating package state.
    StagedOp staged(env);
    if (auto r = staged.stage_add_blob(*new_uri, kSlideLayoutContentType, std::move(cloned_layout_blob)); !r)
        return std::unexpected(r.error());
    if (auto r = staged.stage_upsert_rels(*new_uri, new_lrels, cancel); !r)
        return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(target_master.uri, std::move(updated_master_blob)); !r)
        return std::unexpected(r.error());
    if (auto r = staged.stage_upsert_rels(target_master.uri, mrels, cancel); !r)
        return std::unexpected(r.error());
    if (*ct_chg) {
        Blob ct_blob{};
        if (auto r = serialize_content_types(env, ct, ct_blob, cancel); !r)
            return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r)
            return std::unexpected(r.error());
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r)
            return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
