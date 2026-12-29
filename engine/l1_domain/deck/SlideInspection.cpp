/**
 * @file SlideInspection.cpp
 * @brief Enumerate masters and layouts and read slide content, notes, comments and themes.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::slides {

Text layout_kind_name(Text type_attr) noexcept {
    if (type_attr.empty()) return "Custom";
    if (type_attr == "title") return "Title";
    if (type_attr == "obj") return "TitleAndContent";
    if (type_attr == "secHead") return "SectionHeader";
    if (type_attr == "twoObj") return "TwoContent";
    if (type_attr == "twoTxTwoObj") return "Comparison";
    if (type_attr == "titleOnly") return "TitleOnly";
    if (type_attr == "blank") return "Blank";
    if (type_attr == "objTx") return "ContentWithCaption";
    if (type_attr == "picTx") return "PictureWithCaption";
    if (type_attr == "tx") return "Text";
    return type_attr;
}

auto parse_layout_meta(Environment& env, SlabArena& arena, const PackageRoot* parts, Text layout_uri,
                       Text& out_name, Text& out_type, Vec<DeckPlaceholderInfo>* out_phs,
                       Cancel cancel) noexcept -> Expected<void> {
    auto idx = parts->find(layout_uri);
    if (!idx) return {};
    auto blob = parts->items[*idx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_sp = false;
    bool in_nv = false;
    DeckPlaceholderInfo cur_ph{};
    bool cur_is_ph = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sldLayout") {
                auto tc = copy_text(arena, ev->attr("type"));
                if (!tc) return std::unexpected(tc.error());
                out_type = *tc;
            } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                auto nc = copy_text(arena, ev->attr("name"));
                if (!nc) return std::unexpected(nc.error());
                out_name = *nc;
            } else if (out_phs && is_pres_ns(ev->ns()) && ev->local() == "sp") {
                in_sp = true;
                cur_ph = DeckPlaceholderInfo{};
                cur_is_ph = false;
            } else if (in_sp && is_pres_ns(ev->ns()) && ev->local() == "nvSpPr") {
                in_nv = true;
            } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "cNvPr") {
                auto nc = copy_text(arena, ev->attr("name"));
                if (!nc) return std::unexpected(nc.error());
                cur_ph.name = *nc;
            } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "ph") {
                cur_is_ph = true;
                Text pt = ev->attr("type");
                auto rc = copy_text(arena, pt.empty() ? Text{"body"} : pt);
                if (!rc) return std::unexpected(rc.error());
                cur_ph.role = *rc;
                uint32_t pi = 0;
                if (parse_u32(ev->attr("idx"), pi)) {
                    cur_ph.has_idx = true;
                    cur_ph.idx = pi;
                }
            } else if (in_sp && cur_is_ph && is_draw_ns(ev->ns()) && ev->local() == "off") {
                if (parse_i64(ev->attr("x"), cur_ph.bounds.x_emu)) cur_ph.bounds.has_x = true;
                if (parse_i64(ev->attr("y"), cur_ph.bounds.y_emu)) cur_ph.bounds.has_y = true;
                cur_ph.bounds.present = true;
            } else if (in_sp && cur_is_ph && is_draw_ns(ev->ns()) && ev->local() == "ext") {
                if (parse_i64(ev->attr("cx"), cur_ph.bounds.w_emu)) cur_ph.bounds.has_w = true;
                if (parse_i64(ev->attr("cy"), cur_ph.bounds.h_emu)) cur_ph.bounds.has_h = true;
                cur_ph.bounds.present = true;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "nvSpPr") {
                in_nv = false;
            } else if (in_sp && is_pres_ns(ev->ns()) && ev->local() == "sp") {
                if (cur_is_ph && out_phs) {
                    if (auto r = out_phs->push(cur_ph); !r) return std::unexpected(r.error());
                }
                in_sp = false;
            }
        }
    }
    if (out_name.empty()) {
        auto nc = copy_text(arena, layout_kind_name(out_type));
        if (!nc) return std::unexpected(nc.error());
        out_name = *nc;
    }
    return {};
}

// namespace-aware XmlPull pass over the complete document.
auto parse_part_background(Environment& env, SlabArena& arena, const PackageRoot* parts, Text uri,
                           DeckFillInfo& out, bool& found, Cancel cancel) noexcept -> Expected<void> {
    found = false;
    auto idx = parts->find(uri);
    if (!idx) return {};
    auto blob = parts->items[*idx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    Text xml = blob->text();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_bg = false, in_bgpr = false;
    unsigned bg_depth = 0, bgpr_depth = 0;
    bool in_solid = false, in_grad = false, in_gs = false, in_blip = false;
    int32_t cur_gs_pos = -1;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_bg && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "bg") {
                in_bg = true;
                bg_depth = ev->depth;
                found = true;
            } else if (in_bg && !in_bgpr && is_pres_ns(ev->ns()) && ev->local() == "bgPr") {
                in_bgpr = true;
                bgpr_depth = ev->depth;
            } else if (in_bgpr) {
                if (is_draw_ns(ev->ns()) && ev->local() == "noFill") {
                    out.kind = "none";
                } else if (is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                    out.kind = "solid";
                    in_solid = true;
                } else if (is_draw_ns(ev->ns()) && ev->local() == "gradFill") {
                    out.kind = "gradient";
                    in_grad = true;
                } else if (is_draw_ns(ev->ns()) && ev->local() == "blipFill") {
                    out.kind = "picture";
                    in_blip = true;
                } else if (in_grad && is_draw_ns(ev->ns()) && ev->local() == "gs") {
                    in_gs = true;
                    cur_gs_pos = -1;
                    parse_i32(ev->attr("pos"), cur_gs_pos);
                } else if (in_grad && is_draw_ns(ev->ns()) && ev->local() == "lin") {
                    int64_t ang = 0;
                    if (parse_i64(ev->attr("ang"), ang)) {
                        out.has_angle_deg = true;
                        out.angle_deg = static_cast<double>(ang) / 60000.0;
                    }
                } else if ((in_solid || in_gs) && is_draw_ns(ev->ns()) && ev->local() == "srgbClr") {
                    Text norm{};
                    if (parse_hex_color(ev->attr("val"), norm)) {
                        auto hc = copy_upper_hex6(arena, norm);
                        if (!hc) return std::unexpected(hc.error());
                        if (in_solid) out.color = *hc;
                        else if (cur_gs_pos <= 0 || out.start_color.empty()) out.start_color = *hc;
                        else out.end_color = *hc;
                    }
                } else if (in_solid && is_draw_ns(ev->ns()) && ev->local() == "schemeClr") {
                    auto vc = copy_text(arena, ev->attr("val"));
                    if (!vc) return std::unexpected(vc.error());
                    if (out.color.empty()) out.color = *vc;
                } else if (in_solid && is_draw_ns(ev->ns()) && ev->local() == "alpha") {
                    int32_t av = 0;
                    if (parse_i32(ev->attr("val"), av)) {
                        out.has_alpha_pct100k = true;
                        out.alpha_pct100k = av;
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_gs && is_draw_ns(ev->ns()) && ev->local() == "gs") in_gs = false;
            else if (in_grad && is_draw_ns(ev->ns()) && ev->local() == "gradFill") in_grad = false;
            else if (in_solid && is_draw_ns(ev->ns()) && ev->local() == "solidFill") in_solid = false;
            else if (in_blip && is_draw_ns(ev->ns()) && ev->local() == "blipFill") in_blip = false;
            else if (in_bgpr && ev->depth == bgpr_depth && is_pres_ns(ev->ns()) && ev->local() == "bgPr") in_bgpr = false;
            else if (in_bg && ev->depth == bg_depth && is_pres_ns(ev->ns()) && ev->local() == "bg") break;
        }
    }
    return {};
}

auto parse_clr_map(Environment& env, SlabArena& arena, Text xml, Text elem_local,
                   Vec<DeckKeyValue>& out, bool& found, Cancel cancel) noexcept -> Expected<void> {
    found = false;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->local() == elem_local) {
            found = true;
            for (auto [k, v] : ev->attributes) {
                if (k.find('\x1f') != Text::npos) continue;
                auto kc = copy_text(arena, k);
                auto vc = copy_text(arena, v);
                if (!kc || !vc) return std::unexpected(InternalError::BudgetExceeded);
                if (auto r = out.push({*kc, *vc}); !r) return std::unexpected(r.error());
            }
            return {};
        }
    }
    return {};
}

// Parse <a:lvlNpPr> text style entry summaries inside <p:txStyles>.
auto parse_master_text_styles(Environment& env, SlabArena& arena, Text xml,
                              Vec<DeckTextStyleInfo>& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Text section{};
    bool in_tx = false, in_lvl = false;
    DeckTextStyleInfo cur{};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_pres_ns(ev->ns()) && ev->local() == "txStyles") {
                in_tx = true;
            } else if (in_tx && ev->depth == 3 && is_pres_ns(ev->ns())) {
                section = ev->local();
            } else if (in_tx && !section.empty() && is_draw_ns(ev->ns()) && ev->local().starts_with("lvl") &&
                       ev->local().ends_with("pPr")) {
                in_lvl = true;
                cur = DeckTextStyleInfo{};
                auto lc = join_text3(arena, section, ".", ev->local());
                if (!lc) return std::unexpected(lc.error());
                cur.level = *lc;
            } else if (in_lvl && is_draw_ns(ev->ns()) && ev->local() == "defRPr") {
                int32_t sz = 0;
                if (parse_i32(ev->attr("sz"), sz)) { cur.has_font_size_pt100 = true; cur.font_size_pt100 = sz; }
                Text b = ev->attr("b");
                if (!b.empty()) { cur.has_bold = true; cur.bold = (b == "1" || eq_ascii(b, "true")); }
                Text it = ev->attr("i");
                if (!it.empty()) { cur.has_italic = true; cur.italic = (it == "1" || eq_ascii(it, "true")); }
            } else if (in_lvl && is_draw_ns(ev->ns()) && ev->local() == "latin") {
                auto fc = copy_text(arena, ev->attr("typeface"));
                if (!fc) return std::unexpected(fc.error());
                cur.font_name = *fc;
            } else if (in_lvl && is_draw_ns(ev->ns()) && ev->local() == "srgbClr" && cur.color.empty()) {
                Text norm{};
                if (parse_hex_color(ev->attr("val"), norm)) {
                    auto cc = copy_upper_hex6(arena, norm);
                    if (!cc) return std::unexpected(cc.error());
                    cur.color = *cc;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_lvl && is_draw_ns(ev->ns()) && ev->local().starts_with("lvl") && ev->local().ends_with("pPr")) {
                if (auto r = out.push(cur); !r) return std::unexpected(r.error());
                in_lvl = false;
            } else if (in_tx && is_pres_ns(ev->ns()) && ev->local() == "txStyles") {
                in_tx = false;
            }
        }
    }
    return {};
}

// Parse plain text paragraphs inside a notesSlide XML part.
auto parse_notes_text(Environment& env, SlabArena& arena, const PackageRoot* parts, Text notes_uri,
                      Text& out_text, Cancel cancel) noexcept -> Expected<void> {
    auto idx = parts->find(notes_uri);
    if (!idx) return {};
    auto blob = parts->items[*idx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    String buf(env.memory, Budget::staging);
    bool in_sp = false, is_body_ph = false, in_t = false, any_para = false;
    bool cur_para_has_text = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_pres_ns(ev->ns()) && ev->local() == "sp") {
                in_sp = true;
                is_body_ph = false;
            } else if (in_sp && is_pres_ns(ev->ns()) && ev->local() == "ph") {
                Text t = ev->attr("type");
                if (t == "body" || t.empty()) is_body_ph = true;
            } else if (in_sp && is_body_ph && is_draw_ns(ev->ns()) && ev->local() == "p") {
                cur_para_has_text = false;
            } else if (in_sp && is_body_ph && is_draw_ns(ev->ns()) && ev->local() == "t") {
                in_t = true;
            }
        } else if (ev->kind == opc::Event::Kind::Text && in_t) {
            if (!cur_para_has_text && any_para && !ev->bytes.empty()) {
                if (auto r = buf.push('\n'); !r) return std::unexpected(r.error());
            }
            if (auto r = pull.append_text(*ev, buf); !r) return std::unexpected(r.error());
            if (!ev->bytes.empty()) { cur_para_has_text = true; any_para = true; }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_t && is_draw_ns(ev->ns()) && ev->local() == "t") in_t = false;
            else if (in_sp && is_pres_ns(ev->ns()) && ev->local() == "sp") { in_sp = false; is_body_ph = false; }
        }
    }
    auto tc = copy_text(arena, buf.size() ? Text{buf.data(), buf.size()} : Text{});
    if (!tc) return std::unexpected(tc.error());
    out_text = *tc;
    return {};
}

struct AuthorEntry { uint32_t id{}; Text name{}, initials{}; };

auto parse_comments(Environment& env, SlabArena& arena, const PackageRoot* parts,
                    const PresentationInfo& info, Text comments_uri, Vec<DeckCommentInfo>& out,
                    Cancel cancel) noexcept -> Expected<void> {
    Vec<AuthorEntry> authors(env.memory, Budget::staging);
    for (std::size_t i = 0; i < info.rels.size(); ++i) {
        if (ends_with_ascii(info.rels[i].type, kCommentAuthorsRelSuffix) && !info.rels[i].external) {
            if (auto aidx = parts->find(info.rels[i].resolved)) {
                auto ablob = parts->items[*aidx].materialize(parts->store, cancel);
                if (!ablob) return std::unexpected(ablob.error());
                opc::XmlPull apull;
                if (auto r = apull.open(env.memory, ablob->text(), {.cancel = cancel}); !r)
                    return std::unexpected(r.error());
                for (;;) {
                    auto ev = apull.next();
                    if (!ev) return std::unexpected(ev.error());
                    if (ev->kind == opc::Event::Kind::Finished) break;
                    if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns()) && ev->local() == "cmAuthor") {
                        AuthorEntry ae{};
                        parse_u32(ev->attr("id"), ae.id);
                        auto nc = copy_text(arena, ev->attr("name"));
                        auto ic = copy_text(arena, ev->attr("initials"));
                        if (!nc || !ic) return std::unexpected(InternalError::BudgetExceeded);
                        ae.name = *nc;
                        ae.initials = *ic;
                        if (auto p = authors.push(ae); !p) return std::unexpected(p.error());
                    }
                }
            }
            break;
        }
    }
    auto cidx = parts->find(comments_uri);
    if (!cidx) return {};
    auto cblob = parts->items[*cidx].materialize(parts->store, cancel);
    if (!cblob) return std::unexpected(cblob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, cblob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_cm = false, in_text = false;
    DeckCommentInfo cur{};
    String tbuf(env.memory, Budget::staging);
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_pres_ns(ev->ns()) && ev->local() == "cm") {
                in_cm = true;
                cur = DeckCommentInfo{};
                tbuf.clear();
                parse_u32(ev->attr("authorId"), cur.author_id);
                parse_u32(ev->attr("idx"), cur.index);
                auto dc = copy_text(arena, ev->attr("dt"));
                if (!dc) return std::unexpected(dc.error());
                cur.date_time = *dc;
                char idb[32];
                auto [p1, ec1] = std::to_chars(idb, idb + sizeof(idb) - 2, cur.author_id);
                if (ec1 == std::errc{}) {
                    *p1++ = ':';
                    auto [p2, ec2] = std::to_chars(p1, idb + sizeof(idb), cur.index);
                    if (ec2 == std::errc{}) {
                        auto ic = copy_text(arena, Text{idb, static_cast<std::size_t>(p2 - idb)});
                        if (!ic) return std::unexpected(ic.error());
                        cur.id = *ic;
                    }
                }
                for (std::size_t a = 0; a < authors.size(); ++a) {
                    if (authors[a].id == cur.author_id) {
                        cur.author = authors[a].name;
                        cur.initials = authors[a].initials;
                        break;
                    }
                }
            } else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "pos") {
                parse_i64(ev->attr("x"), cur.x);
                parse_i64(ev->attr("y"), cur.y);
            } else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "text") {
                in_text = true;
            }
        } else if (ev->kind == opc::Event::Kind::Text && in_text) {
            if (auto r = pull.append_text(*ev, tbuf); !r) return std::unexpected(r.error());
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_text && is_pres_ns(ev->ns()) && ev->local() == "text") {
                in_text = false;
            } else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "cm") {
                auto tc = copy_text(arena, tbuf.size() ? Text{tbuf.data(), tbuf.size()} : Text{});
                if (!tc) return std::unexpected(tc.error());
                cur.text = *tc;
                if (auto r = out.push(cur); !r) return std::unexpected(r.error());
                in_cm = false;
            }
        }
    }
    return {};
}

} // namespace ox::deck_detail::slides

namespace ox::deck_detail {

auto enumerate_masters_and_layouts(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                   const PresentationInfo& info, Vec<MasterMeta>& masters,
                                   Vec<EnumeratedLayout>& layouts, Cancel cancel) noexcept -> Expected<void> {
    using namespace slides;
    // Gather master URIs from presentation.xml sldMasterIdLst (or fallback to presentation rels)
    Vec<Text> master_uris(env.memory, Budget::staging);
    Vec<uint32_t> master_ids(env.memory, Budget::staging);
    Vec<bool> master_has_id(env.memory, Budget::staging);
    {
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, info.xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_list = false;
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind == opc::Event::Kind::Start) {
                if (is_pres_ns(ev->ns()) && ev->local() == "sldMasterIdLst") {
                    in_list = true;
                } else if (in_list && is_pres_ns(ev->ns()) && ev->local() == "sldMasterId") {
                    uint32_t mid = 0;
                    const bool hid = parse_u32(ev->attr("id"), mid);
                    Text rid{};
                    for (auto [k, v] : ev->attributes) {
                        auto sep = k.rfind('\x1f');
                        if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "id") {
                            rid = v;
                            break;
                        }
                    }
                    for (std::size_t i = 0; i < info.rels.size(); ++i) {
                        if (info.rels[i].id == rid && !info.rels[i].external) {
                            if (auto p = master_uris.push(info.rels[i].resolved); !p) return std::unexpected(p.error());
                            if (auto p = master_ids.push(mid); !p) return std::unexpected(p.error());
                            if (auto p = master_has_id.push(hid); !p) return std::unexpected(p.error());
                            break;
                        }
                    }
                }
            } else if (ev->kind == opc::Event::Kind::End && is_pres_ns(ev->ns()) && ev->local() == "sldMasterIdLst") {
                in_list = false;
            }
        }
    }
    if (master_uris.size() == 0) {
        for (std::size_t i = 0; i < info.rels.size(); ++i) {
            if (ends_with_ascii(info.rels[i].type, kSlideMasterRelSuffix) && !info.rels[i].external) {
                if (auto p = master_uris.push(info.rels[i].resolved); !p) return std::unexpected(p.error());
                if (auto p = master_ids.push(0); !p) return std::unexpected(p.error());
                if (auto p = master_has_id.push(false); !p) return std::unexpected(p.error());
            }
        }
    }
    uint32_t next_layout_idx = 0;
    for (std::size_t m = 0; m < master_uris.size(); ++m) {
        MasterMeta mm{};
        mm.master_index = static_cast<uint32_t>(m);
        mm.has_master_id = master_has_id[m];
        mm.master_id = master_ids[m];
        mm.uri = master_uris[m];

        Vec<RelEntry> mrels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts, mm.uri, mrels, cancel); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < mrels.size(); ++i) {
            if (ends_with_ascii(mrels[i].type, kThemeRelSuffix) && !mrels[i].external) {
                mm.theme_uri = mrels[i].resolved;
                break;
            }
        }
        auto midx = parts->find(mm.uri);
        Vec<Text> layout_uris_from_list(env.memory, Budget::staging);
        Vec<uint32_t> layout_ids_from_list(env.memory, Budget::staging);
        Vec<bool> layout_has_id(env.memory, Budget::staging);
        if (midx) {
            auto mblob = parts->items[*midx].materialize(parts->store, cancel);
            if (!mblob) return std::unexpected(mblob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, mblob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
            bool in_ll = false;
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                if (ev->kind == opc::Event::Kind::Start) {
                    if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                        auto nc = copy_text(arena, ev->attr("name"));
                        if (!nc) return std::unexpected(nc.error());
                        mm.name = *nc;
                    } else if (is_pres_ns(ev->ns()) && ev->local() == "sldLayoutIdLst") {
                        in_ll = true;
                    } else if (in_ll && is_pres_ns(ev->ns()) && ev->local() == "sldLayoutId") {
                        uint32_t lid = 0;
                        const bool hlid = parse_u32(ev->attr("id"), lid);
                        Text rid{};
                        for (auto [k, v] : ev->attributes) {
                            auto sep = k.rfind('\x1f');
                            if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "id") {
                                rid = v;
                                break;
                            }
                        }
                        for (std::size_t i = 0; i < mrels.size(); ++i) {
                            if (mrels[i].id == rid && !mrels[i].external) {
                                if (auto p = layout_uris_from_list.push(mrels[i].resolved); !p) return std::unexpected(p.error());
                                if (auto p = layout_ids_from_list.push(lid); !p) return std::unexpected(p.error());
                                if (auto p = layout_has_id.push(hlid); !p) return std::unexpected(p.error());
                                break;
                            }
                        }
                    }
                } else if (ev->kind == opc::Event::Kind::End && is_pres_ns(ev->ns()) && ev->local() == "sldLayoutIdLst") {
                    in_ll = false;
                }
            }
        }
        if (layout_uris_from_list.size() == 0) {
            for (std::size_t i = 0; i < mrels.size(); ++i) {
                if (ends_with_ascii(mrels[i].type, kSlideLayoutRelSuffix) && !mrels[i].external) {
                    if (auto p = layout_uris_from_list.push(mrels[i].resolved); !p) return std::unexpected(p.error());
                    if (auto p = layout_ids_from_list.push(0); !p) return std::unexpected(p.error());
                    if (auto p = layout_has_id.push(false); !p) return std::unexpected(p.error());
                }
            }
        }
        if (auto p = masters.push(mm); !p) return std::unexpected(p.error());
        for (std::size_t li = 0; li < layout_uris_from_list.size(); ++li) {
            EnumeratedLayout el{};
            el.master_index = static_cast<uint32_t>(m);
            el.layout_index = next_layout_idx++;
            el.has_layout_id = layout_has_id[li];
            el.layout_id = layout_ids_from_list[li];
            el.uri = layout_uris_from_list[li];
            if (auto r = parse_layout_meta(env, arena, parts, el.uri, el.name, el.type_attr, nullptr, cancel); !r)
                return std::unexpected(r.error());
            auto kc = copy_text(arena, layout_kind_name(el.type_attr));
            if (!kc) return std::unexpected(kc.error());
            el.kind = *kc;
            if (auto p = layouts.push(el); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

} // namespace ox::deck_detail

namespace ox {

// ---------------------------------------------------------------------------
// 9. deck.slides.list_layouts
// ---------------------------------------------------------------------------
auto Document::list_deck_layouts(DeckLayoutsResult& out, Cancel cancel) const noexcept -> Expected<void> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    for (std::size_t i = 0; i < layouts.size(); ++i) {
        const auto& el = layouts[i];
        DeckLayoutInfo li{};
        li.master_index = el.master_index;
        li.layout_index = el.layout_index;
        li.has_layout_id = el.has_layout_id;
        li.layout_id = el.layout_id;
        auto uc = copy_text(out.strings, el.uri);
        auto nc = copy_text(out.strings, el.name);
        auto kc = copy_text(out.strings, el.kind);
        if (!uc || !nc || !kc) return std::unexpected(InternalError::BudgetExceeded);
        li.uri = *uc;
        li.name = *nc;
        li.kind = *kc;
        li.first_placeholder = static_cast<uint32_t>(out.placeholders.size());
        Text dummy_n{}, dummy_t{};
        if (auto r = parse_layout_meta(env, out.strings, parts_, el.uri, dummy_n, dummy_t, &out.placeholders, cancel); !r)
            return std::unexpected(r.error());
        li.placeholder_count = static_cast<uint32_t>(out.placeholders.size()) - li.first_placeholder;
        if (auto r = out.layouts.push(li); !r) return std::unexpected(r.error());
    }
    return {};
}

// ---------------------------------------------------------------------------
// 10. deck.slides.inspect_theme
// ---------------------------------------------------------------------------
auto Document::inspect_deck_theme(bool include_placeholders, bool include_text_styles,
                                  DeckThemeInspectResult& out, Cancel cancel) const noexcept -> Expected<void> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    out.slide_width_emu = info.width_emu;
    out.slide_height_emu = info.height_emu;

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    // Find primary theme URI (from first master or presentation rels)
    Text theme_uri{};
    if (masters.size() != 0 && !masters[0].theme_uri.empty()) {
        theme_uri = masters[0].theme_uri;
    } else {
        for (std::size_t i = 0; i < info.rels.size(); ++i) {
            if (ends_with_ascii(info.rels[i].type, kThemeRelSuffix) && !info.rels[i].external) {
                theme_uri = info.rels[i].resolved;
                break;
            }
        }
    }
    if (!theme_uri.empty()) {
        auto tuc = copy_text(out.strings, theme_uri);
        if (!tuc) return std::unexpected(tuc.error());
        out.theme_uri = *tuc;
        if (auto tidx = parts_->find(theme_uri)) {
            auto tblob = parts_->items[*tidx].materialize(parts_->store, cancel);
            if (!tblob) return std::unexpected(tblob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, tblob->text(), {.cancel = cancel}); !r)
                return std::unexpected(r.error());
            bool in_cs = false, in_major = false, in_minor = false;
            Text cur_color_key{};
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                if (ev->kind == opc::Event::Kind::Start) {
                    if (ev->depth == 1 && is_draw_ns(ev->ns()) && ev->local() == "theme") {
                        auto nc = copy_text(out.strings, ev->attr("name"));
                        if (!nc) return std::unexpected(nc.error());
                        out.theme_name = *nc;
                    } else if (is_draw_ns(ev->ns()) && ev->local() == "clrScheme") {
                        in_cs = true;
                    } else if (in_cs && ev->depth == 4 && is_draw_ns(ev->ns())) {
                        auto kc = copy_text(out.strings, ev->local());
                        if (!kc) return std::unexpected(kc.error());
                        cur_color_key = *kc;
                    } else if (in_cs && !cur_color_key.empty() && is_draw_ns(ev->ns()) &&
                               (ev->local() == "srgbClr" || ev->local() == "sysClr")) {
                        Text raw = ev->local() == "srgbClr" ? ev->attr("val") : ev->attr("lastClr");
                        Text norm{};
                        if (parse_hex_color(raw, norm)) {
                            auto vc = copy_upper_hex6(out.strings, norm);
                            if (!vc) return std::unexpected(vc.error());
                            if (auto p = out.theme_colors.push({cur_color_key, *vc}); !p)
                                return std::unexpected(p.error());
                        }
                        cur_color_key = {};
                    } else if (is_draw_ns(ev->ns()) && ev->local() == "majorFont") {
                        in_major = true;
                    } else if (is_draw_ns(ev->ns()) && ev->local() == "minorFont") {
                        in_minor = true;
                    } else if ((in_major || in_minor) && is_draw_ns(ev->ns()) && ev->local() == "latin") {
                        auto fc = copy_text(out.strings, ev->attr("typeface"));
                        if (!fc) return std::unexpected(fc.error());
                        if (in_major && out.major_font.empty()) out.major_font = *fc;
                        if (in_minor && out.minor_font.empty()) out.minor_font = *fc;
                    }
                } else if (ev->kind == opc::Event::Kind::End) {
                    if (in_cs && is_draw_ns(ev->ns()) && ev->local() == "clrScheme") in_cs = false;
                    else if (in_major && is_draw_ns(ev->ns()) && ev->local() == "majorFont") in_major = false;
                    else if (in_minor && is_draw_ns(ev->ns()) && ev->local() == "minorFont") in_minor = false;
                }
            }
        }
    }

    for (std::size_t m = 0; m < masters.size(); ++m) {
        const auto& mm = masters[m];
        DeckMasterInfo mi{};
        mi.master_index = mm.master_index;
        mi.has_master_id = mm.has_master_id;
        mi.master_id = mm.master_id;
        auto uc = copy_text(out.strings, mm.uri);
        auto nc = copy_text(out.strings, mm.name);
        auto tc = copy_text(out.strings, mm.theme_uri);
        if (!uc || !nc || !tc) return std::unexpected(InternalError::BudgetExceeded);
        mi.uri = *uc;
        mi.name = *nc;
        mi.theme_uri = *tc;
        mi.first_color_map = static_cast<uint32_t>(out.color_maps.size());
        mi.first_text_style = static_cast<uint32_t>(out.text_styles.size());
        if (auto midx = parts_->find(mm.uri)) {
            auto mblob = parts_->items[*midx].materialize(parts_->store, cancel);
            if (!mblob) return std::unexpected(mblob.error());
            bool found_cm = false;
            if (auto r = parse_clr_map(env, out.strings, mblob->text(), "clrMap", out.color_maps, found_cm, cancel); !r)
                return std::unexpected(r.error());
            bool found_bg = false;
            if (auto r = parse_part_background(env, out.strings, parts_, mm.uri, mi.background, found_bg, cancel); !r)
                return std::unexpected(r.error());
            mi.background.source = found_bg ? Text{"master"} : Text{"none"};
            if (include_text_styles) {
                if (auto r = parse_master_text_styles(env, out.strings, mblob->text(), out.text_styles, cancel); !r)
                    return std::unexpected(r.error());
            }
        }
        mi.color_map_count = static_cast<uint32_t>(out.color_maps.size()) - mi.first_color_map;
        mi.text_style_count = static_cast<uint32_t>(out.text_styles.size()) - mi.first_text_style;
        if (auto r = out.masters.push(mi); !r) return std::unexpected(r.error());
    }

    for (std::size_t i = 0; i < layouts.size(); ++i) {
        const auto& el = layouts[i];
        DeckLayoutInfo li{};
        li.master_index = el.master_index;
        li.layout_index = el.layout_index;
        li.has_layout_id = el.has_layout_id;
        li.layout_id = el.layout_id;
        auto uc = copy_text(out.strings, el.uri);
        auto nc = copy_text(out.strings, el.name);
        auto kc = copy_text(out.strings, el.kind);
        if (!uc || !nc || !kc) return std::unexpected(InternalError::BudgetExceeded);
        li.uri = *uc;
        li.name = *nc;
        li.kind = *kc;
        li.first_placeholder = static_cast<uint32_t>(out.placeholders.size());
        if (include_placeholders) {
            Text dn{}, dt{};
            if (auto r = parse_layout_meta(env, out.strings, parts_, el.uri, dn, dt, &out.placeholders, cancel); !r)
                return std::unexpected(r.error());
        }
        li.placeholder_count = static_cast<uint32_t>(out.placeholders.size()) - li.first_placeholder;
        if (auto r = out.layouts.push(li); !r) return std::unexpected(r.error());
    }
    return {};
}

// ---------------------------------------------------------------------------
// 11. deck.slides.inspect_slide
// ---------------------------------------------------------------------------
auto Document::inspect_deck_slide(const DeckInspectSlideSpec& spec, DeckSlideInspectResult& out,
                                  Cancel cancel) const noexcept -> Expected<void> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    uint32_t idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, idx); !r) return std::unexpected(r.error());
    const Text slide_uri = info.resolve_slide_uri(idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);

    out.slide_index = idx;
    out.slide_id = info.slides[idx].id;
    auto suc = copy_text(out.strings, slide_uri);
    if (!suc) return std::unexpected(suc.error());
    out.slide_uri = *suc;

    // Validate shape_ids filter strings upfront
    Vec<uint32_t> filter_ids(env.memory, Budget::staging);
    if (spec.has_shape_ids) {
        for (Text sid_s : spec.shape_ids) {
            uint32_t sid_v = 0;
            if (!parse_u32(sid_s, sid_v) || sid_v == 0) return std::unexpected(InternalError::InvalidArgument);
            if (auto p = filter_ids.push(sid_v); !p) return std::unexpected(p.error());
        }
    }

    auto sblob = parts_->items[*sidx].materialize(parts_->store, cancel);
    if (!sblob) return std::unexpected(sblob.error());
    const Text sxml = sblob->text();

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, cancel); !r) return std::unexpected(r.error());
    Text layout_uri{}, notes_uri{}, comments_uri{};
    for (std::size_t i = 0; i < srels.size(); ++i) {
        if (srels[i].external) continue;
        if (ends_with_ascii(srels[i].type, kSlideLayoutRelSuffix)) layout_uri = srels[i].resolved;
        else if (ends_with_ascii(srels[i].type, kNotesSlideRelSuffix)) notes_uri = srels[i].resolved;
        else if (ends_with_ascii(srels[i].type, kCommentsRelSuffix)) comments_uri = srels[i].resolved;
    }

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    Text master_uri{};
    if (!layout_uri.empty()) {
        auto luc = copy_text(out.strings, layout_uri);
        if (!luc) return std::unexpected(luc.error());
        out.layout_uri = *luc;
        for (std::size_t i = 0; i < layouts.size(); ++i) {
            if (eq_ascii(layouts[i].uri, layout_uri)) {
                auto nc = copy_text(out.strings, layouts[i].name);
                auto kc = copy_text(out.strings, layouts[i].kind);
                if (!nc || !kc) return std::unexpected(InternalError::BudgetExceeded);
                out.layout_name = *nc;
                out.layout_kind = *kc;
                out.has_layout_id = layouts[i].has_layout_id;
                out.layout_id = layouts[i].layout_id;
                out.has_master_index = true;
                out.master_index = layouts[i].master_index;
                if (layouts[i].master_index < masters.size()) master_uri = masters[layouts[i].master_index].uri;
                break;
            }
        }
    }

    // Effective color map: slide overrideClrMapping vs master clrMap
    bool found_ovr = false;
    if (auto r = parse_clr_map(env, out.strings, sxml, "overrideClrMapping", out.color_map, found_ovr, cancel); !r)
        return std::unexpected(r.error());
    out.color_map_overridden = found_ovr;
    if (!found_ovr && !master_uri.empty()) {
        if (auto midx = parts_->find(master_uri)) {
            auto mblob = parts_->items[*midx].materialize(parts_->store, cancel);
            if (!mblob) return std::unexpected(mblob.error());
            bool found_mcm = false;
            if (auto r = parse_clr_map(env, out.strings, mblob->text(), "clrMap", out.color_map, found_mcm, cancel); !r)
                return std::unexpected(r.error());
        }
    }

    // Effective background: slide -> layout -> master -> none
    if (spec.include_background) {
        bool found_bg = false;
        if (auto r = parse_part_background(env, out.strings, parts_, slide_uri, out.background, found_bg, cancel); !r)
            return std::unexpected(r.error());
        if (found_bg) {
            out.background.inherited = false;
            out.background.source = "slide";
        } else if (!layout_uri.empty()) {
            if (auto r = parse_part_background(env, out.strings, parts_, layout_uri, out.background, found_bg, cancel); !r)
                return std::unexpected(r.error());
            if (found_bg) {
                out.background.inherited = true;
                out.background.source = "layout";
            }
        }
        if (!found_bg && !master_uri.empty()) {
            if (auto r = parse_part_background(env, out.strings, parts_, master_uri, out.background, found_bg, cancel); !r)
                return std::unexpected(r.error());
            if (found_bg) {
                out.background.inherited = true;
                out.background.source = "master";
            }
        }
        if (!found_bg) {
            out.background.kind = "none";
            out.background.inherited = true;
            out.background.source = "none";
        }
    }

    // Single streaming pass over slide XML for show flag, shapes, transition, and animations
    {
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, sxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_shape = false;
        unsigned shape_depth = 0;
        Text cur_shape_tag{};
        bool in_nv = false, in_sppr = false, in_txbody = false, in_p = false, in_r = false, in_t = false;
        bool in_trans = false, in_timing = false;
        DeckShapeInfo cur_sh{};
        DeckParagraphInfo cur_para{};
        DeckRunInfo cur_run{};
        DeckAnimationInfo cur_anim{};
        String sh_text(env.memory, Budget::staging);
        String p_text(env.memory, Budget::staging);
        String r_text(env.memory, Budget::staging);
        bool in_rpr = false, in_solid = false;

        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind == opc::Event::Kind::Start) {
                if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sld") {
                    Text sh = ev->attr("show");
                    out.hidden = (sh == "0" || eq_ascii(sh, "false"));
                } else if (spec.include_shapes && !in_shape && is_pres_ns(ev->ns()) &&
                           (ev->local() == "sp" || ev->local() == "pic" || ev->local() == "graphicFrame" ||
                            ev->local() == "cxnSp" || ev->local() == "grpSp")) {
                    in_shape = true;
                    shape_depth = ev->depth;
                    cur_shape_tag = ev->local();
                    cur_sh = DeckShapeInfo{};
                    cur_sh.type = (ev->local() == "sp") ? "shape"
                                : (ev->local() == "pic") ? "picture"
                                : (ev->local() == "graphicFrame") ? "table"
                                : (ev->local() == "cxnSp") ? "connector" : "group";
                    cur_sh.first_para = static_cast<uint32_t>(out.paragraphs.size());
                    sh_text.clear();
                } else if (in_shape) {
                    if (is_pres_ns(ev->ns()) && (ev->local() == "nvSpPr" || ev->local() == "nvPicPr" ||
                                                  ev->local() == "nvGraphicFramePr" || ev->local() == "nvCxnSpPr" || ev->local() == "nvGrpSpPr")) {
                        in_nv = true;
                    } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "cNvPr") {
                        parse_u32(ev->attr("id"), cur_sh.shape_id);
                        auto nc = copy_text(out.strings, ev->attr("name"));
                        if (!nc) return std::unexpected(nc.error());
                        cur_sh.name = *nc;
                        Text hd = ev->attr("hidden");
                        cur_sh.hidden = (hd == "1" || eq_ascii(hd, "true"));
                    } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "ph") {
                        cur_sh.has_placeholder = true;
                        Text pt = ev->attr("type");
                        auto rc = copy_text(out.strings, pt.empty() ? Text{"body"} : pt);
                        if (!rc) return std::unexpected(rc.error());
                        cur_sh.placeholder_role = *rc;
                        uint32_t pi = 0;
                        if (parse_u32(ev->attr("idx"), pi)) {
                            cur_sh.has_placeholder_idx = true;
                            cur_sh.placeholder_idx = pi;
                        }
                    } else if (is_pres_ns(ev->ns()) && (ev->local() == "spPr" || ev->local() == "grpSpPr" || (cur_shape_tag == "graphicFrame" && ev->local() == "xfrm"))) {
                        in_sppr = true;
                    } else if (in_sppr && is_draw_ns(ev->ns()) && ev->local() == "xfrm") {
                        int64_t rot = 0;
                        if (parse_i64(ev->attr("rot"), rot)) {
                            cur_sh.has_rotation_deg = true;
                            cur_sh.rotation_deg = static_cast<double>(rot) / 60000.0;
                        }
                    } else if (in_sppr && is_draw_ns(ev->ns()) && ev->local() == "off") {
                        if (parse_i64(ev->attr("x"), cur_sh.bounds.x_emu)) cur_sh.bounds.has_x = true;
                        if (parse_i64(ev->attr("y"), cur_sh.bounds.y_emu)) cur_sh.bounds.has_y = true;
                        cur_sh.bounds.present = true;
                    } else if (in_sppr && is_draw_ns(ev->ns()) && ev->local() == "ext") {
                        if (parse_i64(ev->attr("cx"), cur_sh.bounds.w_emu)) cur_sh.bounds.has_w = true;
                        if (parse_i64(ev->attr("cy"), cur_sh.bounds.h_emu)) cur_sh.bounds.has_h = true;
                        cur_sh.bounds.present = true;
                    } else if (in_sppr && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                        cur_sh.fill.kind = "solid";
                        in_solid = true;
                    } else if (in_sppr && is_draw_ns(ev->ns()) && ev->local() == "noFill") {
                        cur_sh.fill.kind = "none";
                    } else if (in_sppr && in_solid && is_draw_ns(ev->ns()) && ev->local() == "srgbClr") {
                        Text norm{};
                        if (parse_hex_color(ev->attr("val"), norm)) {
                            auto hc = copy_upper_hex6(out.strings, norm);
                            if (!hc) return std::unexpected(hc.error());
                            cur_sh.fill.color = *hc;
                        }
                    } else if (in_sppr && in_solid && is_draw_ns(ev->ns()) && ev->local() == "alpha") {
                        int32_t av = 0;
                        if (parse_i32(ev->attr("val"), av)) {
                            cur_sh.fill.has_alpha_pct100k = true;
                            cur_sh.fill.alpha_pct100k = av;
                        }
                    } else if (is_draw_ns(ev->ns()) && ev->local() == "blip") {
                        for (auto [k, v] : ev->attributes) {
                            auto sep = k.rfind('\x1f');
                            if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "embed") {
                                auto bc = copy_text(out.strings, v);
                                if (!bc) return std::unexpected(bc.error());
                                cur_sh.blip_rel_id = *bc;
                                for (std::size_t ri = 0; ri < srels.size(); ++ri) {
                                    if (srels[ri].id == v && !srels[ri].external) {
                                        auto ic = copy_text(out.strings, srels[ri].resolved);
                                        if (!ic) return std::unexpected(ic.error());
                                        cur_sh.image_uri = *ic;
                                        break;
                                    }
                                }
                                break;
                            }
                        }
                    } else if (is_pres_ns(ev->ns()) && ev->local() == "txBody") {
                        in_txbody = true;
                    } else if (in_txbody && is_draw_ns(ev->ns()) && ev->local() == "p") {
                        in_p = true;
                        cur_para = DeckParagraphInfo{};
                        cur_para.first_run = static_cast<uint32_t>(out.runs.size());
                        p_text.clear();
                    } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "pPr") {
                        auto ac = copy_text(out.strings, ev->attr("algn"));
                        if (!ac) return std::unexpected(ac.error());
                        cur_para.alignment = *ac;
                        uint32_t lvl = 0;
                        if (parse_u32(ev->attr("lvl"), lvl)) cur_para.level = lvl;
                    } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "r") {
                        in_r = true;
                        cur_run = DeckRunInfo{};
                        r_text.clear();
                    } else if (in_r && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                        in_rpr = true;
                        int32_t sz = 0;
                        if (parse_i32(ev->attr("sz"), sz)) { cur_run.has_font_size_pt100 = true; cur_run.font_size_pt100 = sz; }
                        Text b = ev->attr("b");
                        if (!b.empty()) { cur_run.has_bold = true; cur_run.bold = (b == "1" || eq_ascii(b, "true")); }
                        Text it = ev->attr("i");
                        if (!it.empty()) { cur_run.has_italic = true; cur_run.italic = (it == "1" || eq_ascii(it, "true")); }
                    } else if (in_rpr && is_draw_ns(ev->ns()) && ev->local() == "latin") {
                        auto fc = copy_text(out.strings, ev->attr("typeface"));
                        if (!fc) return std::unexpected(fc.error());
                        cur_run.font_name = *fc;
                    } else if (in_rpr && is_draw_ns(ev->ns()) && ev->local() == "srgbClr" && cur_run.color.empty()) {
                        Text norm{};
                        if (parse_hex_color(ev->attr("val"), norm)) {
                            auto cc = copy_upper_hex6(out.strings, norm);
                            if (!cc) return std::unexpected(cc.error());
                            cur_run.color = *cc;
                        }
                    } else if (in_r && is_draw_ns(ev->ns()) && ev->local() == "t") {
                        in_t = true;
                    }
                } else if (spec.include_transition && ev->depth == 2 && is_pres_ns(ev->ns()) &&
                           ev->local() == "transition") {
                    in_trans = true;
                    out.transition.present = true;
                    auto sp = copy_text(out.strings, ev->attr("spd"));
                    if (!sp) return std::unexpected(sp.error());
                    out.transition.speed = *sp;
                    Text ac = ev->attr("advClick");
                    if (!ac.empty()) {
                        out.transition.has_advance_on_click = true;
                        out.transition.advance_on_click = (ac == "1" || eq_ascii(ac, "true"));
                    }
                    uint32_t am = 0;
                    if (parse_u32(ev->attr("advTm"), am)) {
                        out.transition.has_advance_after_ms = true;
                        out.transition.advance_after_ms = am;
                    }
                    for (auto [k, v] : ev->attributes) {
                        auto sep = k.rfind('\x1f');
                        if (sep != Text::npos && k.substr(0, sep) == kP14Ns && k.substr(sep + 1) == "dur") {
                            uint32_t p14d = 0;
                            if (parse_u32(v, p14d)) {
                                out.transition.has_duration_ms = true;
                                out.transition.duration_ms = p14d;
                            }
                        }
                    }
                } else if (in_trans && ev->depth == 3 && is_pres_ns(ev->ns())) {
                    auto ty = copy_text(out.strings, ev->local());
                    if (!ty) return std::unexpected(ty.error());
                    out.transition.type = *ty;
                    auto dr = copy_text(out.strings, ev->attr("dir"));
                    if (!dr) return std::unexpected(dr.error());
                    out.transition.direction = *dr;
                } else if (spec.include_animations && ev->depth == 2 && is_pres_ns(ev->ns()) &&
                           ev->local() == "timing") {
                    in_timing = true;
                } else if (in_timing && is_pres_ns(ev->ns()) && ev->local() == "cTn") {
                    Text pc = ev->attr("presetClass");
                    if (!pc.empty()) {
                        cur_anim = DeckAnimationInfo{};
                        uint32_t nid = 0, pid = 0;
                        if (parse_u32(ev->attr("id"), nid)) { cur_anim.has_node_id = true; cur_anim.node_id = nid; }
                        if (parse_u32(ev->attr("presetID"), pid)) { cur_anim.has_preset_id = true; cur_anim.preset_id = pid; }
                        auto cc = copy_text(out.strings, pc);
                        if (!cc) return std::unexpected(cc.error());
                        cur_anim.category = *cc;
                        Text nt = ev->attr("nodeType");
                        auto tc = copy_text(out.strings, nt.empty() ? Text{"clickEffect"} : nt);
                        if (!tc) return std::unexpected(tc.error());
                        cur_anim.trigger = *tc;
                        uint32_t dur = 0;
                        if (parse_u32(ev->attr("dur"), dur)) { cur_anim.has_duration_ms = true; cur_anim.duration_ms = dur; }
                    }
                } else if (in_timing && is_pres_ns(ev->ns()) && ev->local() == "spTgt" && !cur_anim.category.empty()) {
                    parse_u32(ev->attr("spid"), cur_anim.shape_id);
                    if (auto r = out.animations.push(cur_anim); !r) return std::unexpected(r.error());
                    cur_anim = DeckAnimationInfo{};
                }
            } else if (ev->kind == opc::Event::Kind::Text && in_t) {
                if (auto r = pull.append_text(*ev, r_text); !r) return std::unexpected(r.error());
                if (auto r = pull.append_text(*ev, p_text); !r) return std::unexpected(r.error());
                if (auto r = pull.append_text(*ev, sh_text); !r) return std::unexpected(r.error());
            } else if (ev->kind == opc::Event::Kind::End) {
                if (in_t && is_draw_ns(ev->ns()) && ev->local() == "t") {
                    in_t = false;
                } else if (in_rpr && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                    in_rpr = false;
                } else if (in_r && is_draw_ns(ev->ns()) && ev->local() == "r") {
                    if (spec.include_text_runs) {
                        auto tc = copy_text(out.strings, r_text.size() ? Text{r_text.data(), r_text.size()} : Text{});
                        if (!tc) return std::unexpected(tc.error());
                        cur_run.text = *tc;
                        if (auto r = out.runs.push(cur_run); !r) return std::unexpected(r.error());
                        ++cur_para.run_count;
                    }
                    in_r = false;
                } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "p") {
                    auto tc = copy_text(out.strings, p_text.size() ? Text{p_text.data(), p_text.size()} : Text{});
                    if (!tc) return std::unexpected(tc.error());
                    cur_para.text = *tc;
                    if (auto r = out.paragraphs.push(cur_para); !r) return std::unexpected(r.error());
                    ++cur_sh.para_count;
                    if (sh_text.size()) {
                        if (auto r = sh_text.push('\n'); !r) return std::unexpected(r.error());
                    }
                    in_p = false;
                } else if (in_txbody && is_pres_ns(ev->ns()) && ev->local() == "txBody") {
                    in_txbody = false;
                } else if (in_solid && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                    in_solid = false;
                } else if (in_sppr && is_pres_ns(ev->ns()) && (ev->local() == "spPr" || ev->local() == "grpSpPr" || (cur_shape_tag == "graphicFrame" && ev->local() == "xfrm"))) {
                    in_sppr = false;
                } else if (in_nv && is_pres_ns(ev->ns()) &&
                           (ev->local() == "nvSpPr" || ev->local() == "nvPicPr" ||
                            ev->local() == "nvGraphicFramePr" || ev->local() == "nvCxnSpPr" || ev->local() == "nvGrpSpPr")) {
                    in_nv = false;
                } else if (in_shape && ev->depth == shape_depth && is_pres_ns(ev->ns()) &&
                           ev->local() == cur_shape_tag) {
                    Text raw_st = sh_text.size() ? Text{sh_text.data(), sh_text.size()} : Text{};
                    if (!raw_st.empty() && raw_st.back() == '\n') raw_st.remove_suffix(1);
                    auto tc = copy_text(out.strings, raw_st);
                    if (!tc) return std::unexpected(tc.error());
                    cur_sh.text = *tc;
                    if (auto r = out.shapes.push(cur_sh); !r) return std::unexpected(r.error());
                    in_shape = false;
                } else if (in_trans && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "transition") {
                    in_trans = false;
                } else if (in_timing && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "timing") {
                    in_timing = false;
                }
            }
        }
    }

    // Apply shape_ids filter if requested (reject missing shape IDs)
    if (spec.include_shapes && filter_ids.size() != 0) {
        Vec<DeckShapeInfo> filtered(env.memory, Budget::staging);
        for (std::size_t f = 0; f < filter_ids.size(); ++f) {
            bool found_sh = false;
            for (std::size_t s = 0; s < out.shapes.size(); ++s) {
                if (out.shapes[s].shape_id == filter_ids[f]) {
                    if (auto p = filtered.push(out.shapes[s]); !p) return std::unexpected(p.error());
                    found_sh = true;
                    break;
                }
            }
            if (!found_sh) return std::unexpected(InternalError::Stale);
        }
        out.shapes = std::move(filtered);
    }

    if (spec.include_notes && !notes_uri.empty()) {
        out.has_notes = true;
        if (auto r = parse_notes_text(env, out.strings, parts_, notes_uri, out.notes, cancel); !r)
            return std::unexpected(r.error());
    }
    if (spec.include_comments && !comments_uri.empty()) {
        if (auto r = parse_comments(env, out.strings, parts_, info, comments_uri, out.comments, cancel); !r)
            return std::unexpected(r.error());
    }
    return {};
}

} // namespace ox

#endif // OPENXML_ENABLE_DECK
