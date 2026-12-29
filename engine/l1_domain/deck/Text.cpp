/**
 * @file Text.cpp
 * @brief PresentationML placeholder, shape text, search/replace, template binding, and list style operations.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

bool is_word_char(char c) noexcept {
    const unsigned char u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u >= 0x80u;
}

bool match_at(Text hay, std::size_t pos, Text needle, bool match_case, bool whole_word) noexcept {
    if (needle.empty() || pos + needle.size() > hay.size()) return false;
    for (std::size_t i = 0; i < needle.size(); ++i) {
        char a = hay[pos + i];
        char b = needle[i];
        if (!match_case) { a = ascii_lower(a); b = ascii_lower(b); }
        if (a != b) return false;
    }
    if (whole_word) {
        if (pos > 0 && is_word_char(hay[pos - 1])) return false;
        const std::size_t end = pos + needle.size();
        if (end < hay.size() && is_word_char(hay[end])) return false;
    }
    return true;
}

auto xml_unescape_text(SlabArena& arena, Text raw) noexcept -> Expected<Text> {
    if (raw.find('&') == Text::npos) return raw;
    auto mem = arena.take(raw.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    char* out = reinterpret_cast<char*>(*mem);
    std::size_t n = 0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '&') {
            auto semi = raw.find(';', i + 1);
            if (semi != Text::npos && semi - i <= 10) {
                Text ent = raw.substr(i + 1, semi - i - 1);
                if (ent == "amp") { out[n++] = '&'; i = semi; continue; }
                if (ent == "lt") { out[n++] = '<'; i = semi; continue; }
                if (ent == "gt") { out[n++] = '>'; i = semi; continue; }
                if (ent == "quot") { out[n++] = '"'; i = semi; continue; }
                if (ent == "apos") { out[n++] = '\''; i = semi; continue; }
                if (ent.starts_with('#')) {
                    uint32_t cp = 0;
                    bool ok = false;
                    if (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')) {
                        auto [p, ec] = std::from_chars(ent.data() + 2, ent.data() + ent.size(), cp, 16);
                        ok = (ec == std::errc{} && p == ent.data() + ent.size());
                    } else if (ent.size() > 1) {
                        ok = parse_u32(ent.substr(1), cp);
                    }
                    if (ok && cp > 0 && cp < 0x80u) {
                        out[n++] = static_cast<char>(cp);
                        i = semi;
                        continue;
                    }
                }
            }
        }
        out[n++] = raw[i];
    }
    return Text{out, n};
}

struct RunSpan {
    std::size_t r_start{};
    std::size_t r_end{};
    std::size_t t_start{};
    std::size_t t_end{};
    std::size_t t_inner_start{};
    std::size_t t_inner_end{};
    Text raw_rpr{};
    Text text{};
    std::size_t flat_start{};
    std::size_t flat_end{};
};

struct ParaSpan {
    std::size_t p_start{};
    std::size_t p_end{};
    Text raw_ppr{};
    Text raw_end_rpr{};
    Vec<RunSpan> runs;
    explicit ParaSpan(Environment& env) noexcept : runs(env.memory, Budget::staging) {}
};

// Extract the opening/closing span of a child element (or raw XML slice) using XmlPull.
auto replace_para_runs_with_text(Environment& env, const ParaSpan& para, Text new_flat_text,
                                 Text first_rpr, Writer& out) noexcept -> Expected<void> {
    // Split on '\n' into multiple <a:p> paragraphs preserving pPr and first run's rPr.
    Text rem = new_flat_text;
    for (;;) {
        auto nl = rem.find('\n');
        Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        out << "<a:p>";
        if (!para.raw_ppr.empty()) out << para.raw_ppr;
        out << "<a:r>";
        if (!first_rpr.empty()) out << first_rpr;
        out << "<a:t>";
        if (!line.empty()) out.escape(line);
        out << "</a:t></a:r>";
        if (!para.raw_end_rpr.empty()) out << para.raw_end_rpr;
        else out << "<a:endParaRPr lang=\"en-US\"/>";
        out << "</a:p>";
        if (nl == Text::npos) break;
        rem = rem.substr(nl + 1);
    }
    return out.good() ? Expected<void>{} : std::unexpected(InternalError::BudgetExceeded);
}

auto collect_paragraphs_in_range(Environment& env, SlabArena& arena, Text xml,
                                 std::size_t range_start, std::size_t range_end,
                                 Vec<ParaSpan>& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_p = false;
    unsigned p_depth = 0;
    bool in_ppr = false;
    unsigned ppr_depth = 0;
    std::size_t ppr_start = 0;
    bool in_r = false;
    unsigned r_depth = 0;
    bool in_rpr = false;
    unsigned rpr_depth = 0;
    std::size_t rpr_start = 0;
    bool in_t = false;
    unsigned t_depth = 0;
    bool in_end_rpr = false;
    unsigned end_rpr_depth = 0;
    std::size_t end_rpr_start = 0;

    ParaSpan* cur_p = nullptr;
    RunSpan cur_r{};

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_p && is_draw_ns(ev->ns()) && ev->local() == "p") {
                if (off < range_start || off >= range_end) continue;
                in_p = true;
                p_depth = ev->depth;
                ParaSpan ps(env);
                ps.p_start = off;
                if (auto r = out.push(std::move(ps)); !r) return std::unexpected(r.error());
                cur_p = &out[out.size() - 1];
            } else if (in_p && !in_ppr && !in_r && ev->depth == p_depth + 1 &&
                       is_draw_ns(ev->ns()) && ev->local() == "pPr") {
                in_ppr = true;
                ppr_depth = ev->depth;
                ppr_start = off;
            } else if (in_p && !in_end_rpr && !in_r && ev->depth == p_depth + 1 &&
                       is_draw_ns(ev->ns()) && ev->local() == "endParaRPr") {
                in_end_rpr = true;
                end_rpr_depth = ev->depth;
                end_rpr_start = off;
            } else if (in_p && !in_r && ev->depth == p_depth + 1 &&
                       is_draw_ns(ev->ns()) && ev->local() == "r") {
                in_r = true;
                r_depth = ev->depth;
                cur_r = RunSpan{};
                cur_r.r_start = off;
            } else if (in_r && !in_rpr && ev->depth == r_depth + 1 &&
                       is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                in_rpr = true;
                rpr_depth = ev->depth;
                rpr_start = off;
            } else if (in_r && !in_t && ev->depth == r_depth + 1 &&
                       is_draw_ns(ev->ns()) && ev->local() == "t") {
                in_t = true;
                t_depth = ev->depth;
                cur_r.t_start = off;
                std::size_t after_gt = 0;
                bool sc = false;
                if (!find_start_tag_end(xml, off, after_gt, sc))
                    return std::unexpected(InternalError::InvalidXml);
                cur_r.t_inner_start = after_gt;
                cur_r.t_inner_end = after_gt;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_t && ev->depth == t_depth && is_draw_ns(ev->ns()) && ev->local() == "t") {
                cur_r.t_inner_end = off;
                cur_r.t_end = off + ev->bytes.size();
                if (cur_r.t_inner_end > cur_r.t_inner_start) {
                    Text raw_t = xml.substr(cur_r.t_inner_start, cur_r.t_inner_end - cur_r.t_inner_start);
                    auto unesc = xml_unescape_text(arena, raw_t);
                    if (!unesc) return std::unexpected(unesc.error());
                    cur_r.text = *unesc;
                }
                in_t = false;
            } else if (in_rpr && ev->depth == rpr_depth && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                cur_r.raw_rpr = xml.substr(rpr_start, off + ev->bytes.size() - rpr_start);
                in_rpr = false;
            } else if (in_r && ev->depth == r_depth && is_draw_ns(ev->ns()) && ev->local() == "r") {
                cur_r.r_end = off + ev->bytes.size();
                if (cur_r.t_start != 0) {
                    if (auto r = cur_p->runs.push(cur_r); !r) return std::unexpected(r.error());
                }
                in_r = false;
            } else if (in_ppr && ev->depth == ppr_depth && is_draw_ns(ev->ns()) && ev->local() == "pPr") {
                cur_p->raw_ppr = xml.substr(ppr_start, off + ev->bytes.size() - ppr_start);
                in_ppr = false;
            } else if (in_end_rpr && ev->depth == end_rpr_depth && is_draw_ns(ev->ns()) && ev->local() == "endParaRPr") {
                cur_p->raw_end_rpr = xml.substr(end_rpr_start, off + ev->bytes.size() - end_rpr_start);
                in_end_rpr = false;
            } else if (in_p && ev->depth == p_depth && is_draw_ns(ev->ns()) && ev->local() == "p") {
                cur_p->p_end = off + ev->bytes.size();
                cur_p = nullptr;
                in_p = false;
            }
        }
    }
    return {};
}

// Parse layout placeholder geometry & label so set_placeholder_text can materialize inherited placeholders.
struct LayoutPhMeta {
    bool found{};
    Text role{};
    bool has_idx{};
    uint32_t idx{};
    Text name{};
    ShapeXfrm xfrm{};
};

auto find_layout_placeholder(Environment& env, SlabArena& arena, const PackageRoot* parts,
                             Text slide_uri, const PlaceholderLocatorSpec& ph_spec,
                             LayoutPhMeta& out, Cancel cancel) noexcept -> Expected<void> {
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts, slide_uri, srels, cancel); !r) return std::unexpected(r.error());
    Text luri = find_rel_target_by_suffix(srels, kSlideLayoutRelSuffix);
    if (luri.empty()) return {};
    auto lidx = parts->find(luri);
    if (!lidx) return {};
    auto lblob = parts->items[*lidx].materialize(parts->store, cancel);
    if (!lblob) return std::unexpected(lblob.error());
    SlideShapeTree ltree(env);
    if (auto r = parse_slide_shape_tree(env, arena, lblob->text(), ltree, cancel); !r)
        return std::unexpected(r.error());
    for (std::size_t i = 0; i < ltree.nodes.size(); ++i) {
        const auto& n = ltree.nodes[i];
        if (!n.has_ph) continue;
        bool role_ok = !ph_spec.has_type || placeholder_role_matches(n.ph_type, ph_spec.type);
        bool idx_ok = !ph_spec.has_idx || (n.has_ph_idx && n.ph_idx == ph_spec.idx);
        if (role_ok && idx_ok) {
            out.found = true;
            out.role = n.ph_type;
            out.has_idx = n.has_ph_idx;
            out.idx = n.ph_idx;
            out.name = n.name;
            out.xfrm = n.xfrm;
            return {};
        }
    }
    return {};
}

// Extract existing <a:bodyPr> and <a:lstStyle> slices inside a <p:txBody> so updates preserve layout props.
void find_txbody_header_parts(Environment& env, Text xml, std::size_t tb_start, std::size_t tb_end,
                              Text& out_body_pr, Text& out_lst_style, std::size_t& out_first_p,
                              Cancel cancel) noexcept {
    out_body_pr = {};
    out_lst_style = {};
    out_first_p = tb_end;
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = cancel})) return;
    bool in_tb = false;
    unsigned tb_depth = 0;
    std::size_t bp_start = 0, ls_start = 0;
    bool in_bp = false, in_ls = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_tb && off == tb_start) {
                in_tb = true;
                tb_depth = ev->depth;
            } else if (in_tb && ev->depth == tb_depth + 1 && is_draw_ns(ev->ns())) {
                if (ev->local() == "bodyPr") { in_bp = true; bp_start = off; }
                else if (ev->local() == "lstStyle") { in_ls = true; ls_start = off; }
                else if (ev->local() == "p" && out_first_p == tb_end) { out_first_p = off; }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_bp && ev->depth == tb_depth + 1 && ev->local() == "bodyPr") {
                out_body_pr = xml.substr(bp_start, off + ev->bytes.size() - bp_start);
                in_bp = false;
            } else if (in_ls && ev->depth == tb_depth + 1 && ev->local() == "lstStyle") {
                out_lst_style = xml.substr(ls_start, off + ev->bytes.size() - ls_start);
                in_ls = false;
            } else if (in_tb && ev->depth == tb_depth) {
                break;
            }
        }
    }
}

auto set_placeholder_on_xml(Environment& env, SlabArena& arena, const PackageRoot* parts,
                            uint32_t& max_retired_shape_id, Text slide_uri, Text slide_xml,
                            const PlaceholderLocatorSpec& ph_spec, bool has_text, Text plain_text,
                            std::span<const DeckParagraphSpec> paragraphs,
                            Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    SlideShapeTree tree(env);
    if (auto r = parse_slide_shape_tree(env, arena, slide_xml, tree, cancel); !r) return std::unexpected(r.error());
    if (auto ok = tree.check_integrity(); !ok) return ok;

    int32_t matched = -1;
    uint32_t match_count = 0;
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        const auto& n = tree.nodes[i];
        if (!n.has_ph) continue;
        bool role_ok = !ph_spec.has_type || placeholder_role_matches(n.ph_type, ph_spec.type);
        bool idx_ok = !ph_spec.has_idx || (n.has_ph_idx && n.ph_idx == ph_spec.idx);
        if (role_ok && idx_ok) {
            matched = static_cast<int32_t>(i);
            ++match_count;
        }
    }
    if (match_count > 1) return std::unexpected(InternalError::Conflict);

    DeckTextBodySpec tb{};
    if (paragraphs.size() > 0) tb.paragraphs = paragraphs;
    else if (has_text) tb.text = plain_text;

    if (matched >= 0) {
        const auto& n = tree.nodes[static_cast<std::size_t>(matched)];
        if (n.local_tag != "sp") return std::unexpected(InternalError::InvalidArgument);
        Writer tw(env);
        if (n.has_txbody_span) {
            Text bpr{}, ls{};
            std::size_t first_p = n.txbody_end;
            find_txbody_header_parts(env, slide_xml, n.txbody_start, n.txbody_end, bpr, ls, first_p, cancel);
            tw << "<p:txBody>";
            if (!bpr.empty()) tw << bpr; else tw << "<a:bodyPr/>";
            if (!ls.empty()) tw << ls; else tw << "<a:lstStyle/>";
            if (!tb.paragraphs.empty()) {
                for (const auto& p : tb.paragraphs) write_paragraph_xml(tw, p, tb.default_run);
            } else if (!tb.text.empty()) {
                Text rem = tb.text;
                for (;;) {
                    auto nl = rem.find('\n');
                    Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
                    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
                    DeckParagraphSpec p{};
                    p.text = line;
                    write_paragraph_xml(tw, p, tb.default_run);
                    if (nl == Text::npos) break;
                    rem = rem.substr(nl + 1);
                }
            } else {
                DeckParagraphSpec p{};
                write_paragraph_xml(tw, p, tb.default_run);
            }
            tw << "</p:txBody>";
            if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
            return splice_xml(env, slide_xml, n.txbody_start, n.txbody_end, tw.text(), out_blob, cancel);
        } else {
            write_txbody_xml(tw, tb, false);
            if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
            return splice_xml(env, slide_xml, n.inner_end, n.inner_end, tw.text(), out_blob, cancel);
        }
    }

    // Inherited from layout: materialize a matching p:sp placeholder on the slide.
    LayoutPhMeta lph{};
    if (auto r = find_layout_placeholder(env, arena, parts, slide_uri, ph_spec, lph, cancel); !r)
        return std::unexpected(r.error());
    if (!lph.found) return std::unexpected(InternalError::Stale);

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id);
    max_retired_shape_id = std::max(max_retired_shape_id, new_id);
    Writer sw(env);
    sw << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    sw.escape(lph.name.empty() ? (lph.role.empty() ? Text{"Placeholder"} : lph.role) : lph.name);
    sw << "\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph";
    if (!lph.role.empty()) { sw << " type=\""; sw.escape(lph.role); sw << "\""; }
    if (lph.has_idx) sw << " idx=\"" << lph.idx << "\"";
    sw << "/></p:nvPr></p:nvSpPr><p:spPr>";
    if (lph.xfrm.present) write_xfrm_xml(sw, "a:xfrm", lph.xfrm);
    sw << "</p:spPr>";
    write_txbody_xml(sw, tb, false);
    sw << "</p:sp>";
    if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);
    return append_to_sp_tree(env, tree, sw.text(), out_blob, cancel);
}

auto set_notes_text_staged(Document& doc, StagedOp& staged, SlabArena& arena, ContentTypes& ct,
                           bool& ct_dirty, Vec<RelEntry>& srels, bool& srels_dirty,
                           Text slide_uri, Text notes_text, Cancel cancel) noexcept -> Expected<void> {
    Text notes_uri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);
    if (!notes_uri.empty() && doc.part(notes_uri, cancel)) {
        auto nblob = doc.part(notes_uri, cancel);
        if (!nblob) return std::unexpected(nblob.error());
        SlideShapeTree ntree(doc.env);
        if (auto r = parse_slide_shape_tree(doc.env, arena, nblob->text(), ntree, cancel); !r)
            return std::unexpected(r.error());
        for (std::size_t i = 0; i < ntree.nodes.size(); ++i) {
            const auto& n = ntree.nodes[i];
            if (n.local_tag == "sp" && n.has_ph && (n.ph_type == "body" || n.ph_type.empty())) {
                DeckTextBodySpec tb{};
                tb.text = notes_text;
                Writer tw(doc.env);
                write_txbody_xml(tw, tb, false);
                if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
                Blob updated;
                if (n.has_txbody_span) {
                    if (auto r = splice_xml(doc.env, nblob->text(), n.txbody_start, n.txbody_end, tw.text(), updated, cancel); !r)
                        return r;
                } else {
                    if (auto r = splice_xml(doc.env, nblob->text(), n.inner_end, n.inner_end, tw.text(), updated, cancel); !r)
                        return r;
                }
                return staged.stage_replace_blob(notes_uri, std::move(updated));
            }
        }
    }
    return {};
}

// Replace a single {{key}} or exact token across all slides/shapes/tables using replace_text_in_xml.
} // namespace

auto replace_text_in_xml(Environment& env, Text xml, Text old_text, Text new_text,
                         bool match_case, bool whole_word, bool restrict_range,
                         std::size_t range_start, std::size_t range_end,
                         uint32_t& out_count, Blob& out_blob, bool apply_edits,
                         Cancel cancel) noexcept -> Expected<void> {
    out_count = 0;
    if (old_text.empty()) return std::unexpected(InternalError::InvalidArgument);
    SlabArena arena(env.memory, Budget::staging);
    Vec<ParaSpan> paras(env.memory, Budget::staging);
    const std::size_t r_start = restrict_range ? range_start : 0;
    const std::size_t r_end = restrict_range ? range_end : xml.size();
    if (auto r = collect_paragraphs_in_range(env, arena, xml, r_start, r_end, paras, cancel); !r)
        return r;

    Writer w(env);
    std::size_t cursor = 0;
    bool any_newline_split = false;

    for (std::size_t pi = 0; pi < paras.size(); ++pi) {
        auto& p = paras[pi];
        if (p.runs.size() == 0) continue;

        String flat(env.memory, Budget::staging);
        for (std::size_t ri = 0; ri < p.runs.size(); ++ri) {
            p.runs[ri].flat_start = flat.size();
            if (!p.runs[ri].text.empty()) {
                if (auto r = flat.append(p.runs[ri].text.data(), p.runs[ri].text.size()); !r)
                    return std::unexpected(r.error());
            }
            p.runs[ri].flat_end = flat.size();
        }
        Text ftxt = flat.size() ? Text{flat.data(), flat.size()} : Text{};
        if (ftxt.size() < old_text.size()) continue;

        // Collect all non-overlapping matches in this paragraph.
        struct Match { std::size_t pos; };
        Vec<Match> matches(env.memory, Budget::staging);
        std::size_t scan = 0;
        while (scan + old_text.size() <= ftxt.size()) {
            if (match_at(ftxt, scan, old_text, match_case, whole_word)) {
                if (auto r = matches.push({scan}); !r) return std::unexpected(r.error());
                scan += old_text.size();
            } else {
                ++scan;
            }
        }
        if (matches.size() == 0) continue;
        out_count += static_cast<uint32_t>(matches.size());
        if (!apply_edits) continue;

        // Check if replacement has '\n' OR if any match crosses run boundaries.
        bool needs_para_rebuild = (new_text.find('\n') != Text::npos);
        if (!needs_para_rebuild) {
            for (std::size_t mi = 0; mi < matches.size(); ++mi) {
                const std::size_t ms = matches[mi].pos;
                const std::size_t me = ms + old_text.size();
                bool inside_single = false;
                for (std::size_t ri = 0; ri < p.runs.size(); ++ri) {
                    if (ms >= p.runs[ri].flat_start && me <= p.runs[ri].flat_end) {
                        inside_single = true;
                        break;
                    }
                }
                if (!inside_single) { needs_para_rebuild = true; break; }
            }
        }

        if (needs_para_rebuild) {
            String replaced(env.memory, Budget::staging);
            std::size_t fp = 0;
            for (std::size_t mi = 0; mi < matches.size(); ++mi) {
                const std::size_t ms = matches[mi].pos;
                if (ms > fp) {
                    if (auto r = replaced.append(ftxt.data() + fp, ms - fp); !r) return std::unexpected(r.error());
                }
                if (!new_text.empty()) {
                    if (auto r = replaced.append(new_text.data(), new_text.size()); !r) return std::unexpected(r.error());
                }
                fp = ms + old_text.size();
            }
            if (fp < ftxt.size()) {
                if (auto r = replaced.append(ftxt.data() + fp, ftxt.size() - fp); !r) return std::unexpected(r.error());
            }
            Text rep_txt = replaced.size() ? Text{replaced.data(), replaced.size()} : Text{};
            w << xml.substr(cursor, p.p_start - cursor);
            Text first_rpr = p.runs[0].raw_rpr;
            // Prefer the rPr of the run where the first match begins.
            for (std::size_t ri = 0; ri < p.runs.size(); ++ri) {
                if (matches[0].pos >= p.runs[ri].flat_start && matches[0].pos < p.runs[ri].flat_end) {
                    first_rpr = p.runs[ri].raw_rpr;
                    break;
                }
            }
            if (auto r = replace_para_runs_with_text(env, p, rep_txt, first_rpr, w); !r) return r;
            cursor = p.p_end;
            any_newline_split = true;
        } else {
            // In-place per-run replacement preserving every sibling run's formatting byte-for-byte.
            for (std::size_t ri = 0; ri < p.runs.size(); ++ri) {
                const auto& run = p.runs[ri];
                bool run_dirty = false;
                for (std::size_t mi = 0; mi < matches.size(); ++mi) {
                    if (matches[mi].pos >= run.flat_start && matches[mi].pos + old_text.size() <= run.flat_end) {
                        run_dirty = true;
                        break;
                    }
                }
                if (!run_dirty) continue;
                w << xml.substr(cursor, run.t_inner_start - cursor);
                std::size_t rp = 0;
                for (std::size_t mi = 0; mi < matches.size(); ++mi) {
                    const std::size_t ms = matches[mi].pos;
                    const std::size_t me = ms + old_text.size();
                    if (ms < run.flat_start || me > run.flat_end) continue;
                    const std::size_t lpos = ms - run.flat_start;
                    if (lpos > rp) w.escape(run.text.substr(rp, lpos - rp));
                    if (!new_text.empty()) w.escape(new_text);
                    rp = lpos + old_text.size();
                }
                if (rp < run.text.size()) w.escape(run.text.substr(rp));
                cursor = run.t_inner_end;
            }
        }
    }

    (void)any_newline_split;
    if (!apply_edits || out_count == 0) return {};
    w << xml.substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

auto Document::set_deck_placeholder_text(HybridTxEngine* writer, const DeckPlaceholderTextSpec& spec,
                                         Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.placeholder_locator.empty())
        return std::unexpected(InternalError::InvalidArgument);

    PlaceholderLocatorSpec ph_spec{};
    if (!parse_placeholder_locator(spec.placeholder_locator, ph_spec))
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Text slide_uri{};
    if (deck_cache_ && deck_cache_->valid_for(parts_)) {
        uint32_t slide_idx = 0;
        if (auto r = deck_cache_->resolve_slide_locator(spec.slide_locator, slide_idx); !r)
            return std::unexpected(r.error());
        if (slide_idx < deck_cache_->slides.size()) slide_uri = deck_cache_->slides[slide_idx].uri;
    }
    PresentationInfo info(env);
    Blob pres_xml;
    if (slide_uri.empty()) {
        if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r)
            return std::unexpected(r.error());
        uint32_t slide_idx = 0;
        if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r)
            return std::unexpected(r.error());
        slide_uri = info.resolve_slide_uri(slide_idx);
    }
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    uint32_t retired_next = max_retired_shape_id_;
    Blob updated;
    if (auto r = set_placeholder_on_xml(env, arena, parts_, retired_next, slide_uri, sblob->text(),
                                        ph_spec, spec.has_text, spec.text, spec.paragraphs, updated, token); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = retired_next;
    ++revision;
    return 1u;
}

auto Document::set_deck_shape_text(HybridTxEngine* writer, const DeckSetShapeTextSpec& spec,
                                   Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());

    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (n.local_tag != "sp") return std::unexpected(InternalError::InvalidArgument);

    Writer tw(env);
    if (spec.append && n.has_txbody_span) {
        // Preserve existing paragraphs and append new paragraphs before </p:txBody>.
        Text tx_raw = sblob.text().substr(n.txbody_start, n.txbody_end - n.txbody_start);
        auto close_pos = tx_raw.rfind("</");
        if (close_pos == Text::npos) return std::unexpected(InternalError::InvalidXml);
        tw << tx_raw.substr(0, close_pos);
        if (!spec.body.paragraphs.empty()) {
            for (const auto& p : spec.body.paragraphs) write_paragraph_xml(tw, p, spec.body.default_run);
        } else if (!spec.body.runs.empty()) {
            DeckParagraphSpec p{};
            p.alignment = spec.body.alignment;
            p.bullet = spec.body.bullet;
            p.runs = spec.body.runs;
            write_paragraph_xml(tw, p, spec.body.default_run);
        } else {
            DeckParagraphSpec p{};
            p.alignment = spec.body.alignment;
            p.bullet = spec.body.bullet;
            p.text = spec.body.text;
            write_paragraph_xml(tw, p, spec.body.default_run);
        }
        tw << tx_raw.substr(close_pos);
    } else {
        write_txbody_xml(tw, spec.body, false);
    }
    if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (n.has_txbody_span) {
        if (auto r = splice_xml(env, sblob.text(), n.txbody_start, n.txbody_end, tw.text(), updated, token); !r)
            return std::unexpected(r.error());
    } else {
        if (auto r = splice_xml(env, sblob.text(), n.inner_end, n.inner_end, tw.text(), updated, token); !r)
            return std::unexpected(r.error());
    }

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::read_deck_text(const DeckReadTextSpec& spec, DeckReadTextResult& out,
                              Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);

    SlabArena tmp(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, tmp, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    uint32_t s_begin = 0;
    uint32_t s_end = static_cast<uint32_t>(info.slides.size());
    if (!spec.slide_locator.empty()) {
        uint32_t target = 0;
        if (auto r = resolve_slide_locator(info, spec.slide_locator, target); !r) return std::unexpected(r.error());
        s_begin = target;
        s_end = target + 1u;
    }

    String all_buf(env.memory, Budget::staging);
    for (uint32_t si = s_begin; si < s_end; ++si) {
        Text suri = info.resolve_slide_uri(si);
        auto sidx = parts_->find(suri);
        if (!sidx) continue;
        auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
        if (!sblob) return std::unexpected(sblob.error());

        SlideShapeTree tree(env);
        if (auto r = parse_slide_shape_tree(env, tmp, sblob->text(), tree, token); !r) return std::unexpected(r.error());

        // Single-pass paragraph collection per slide (avoids O(K * slide_bytes) re-scans).
        Vec<ParaSpan> all_paras(env.memory, Budget::staging);
        if (auto r = collect_paragraphs_in_range(env, tmp, sblob->text(), 0, sblob->text().size(), all_paras, token); !r)
            return std::unexpected(r.error());

        for (std::size_t ni = 0; ni < tree.nodes.size(); ++ni) {
            const auto& n = tree.nodes[ni];
            if (n.local_tag == "grpSp") continue;
            if (n.is_table && !spec.include_tables) continue;
            if (n.local_tag != "sp" && !n.is_table) continue;

            std::size_t r_start = n.has_txbody_span ? n.txbody_start : n.inner_start;
            std::size_t r_end = n.has_txbody_span ? n.txbody_end : n.inner_end;
            if (n.is_table) { r_start = n.inner_start; r_end = n.inner_end; }

            auto p_it = std::lower_bound(all_paras.data(), all_paras.data() + all_paras.size(), r_start,
                [](const ParaSpan& ps, std::size_t off) noexcept { return ps.p_start < off; });
            const std::size_t p_first = static_cast<std::size_t>(p_it - all_paras.data());
            std::size_t p_last = p_first;
            while (p_last < all_paras.size() && all_paras[p_last].p_start < r_end) ++p_last;
            if (p_last == p_first) continue;
            std::span<const ParaSpan> paras(all_paras.data() + p_first, p_last - p_first);

            DeckTextItemInfo item{};
            item.slide_index = si;
            item.slide_id = info.slides[si].id;
            item.shape_id = n.shape_id;
            auto nm_c = copy_text(out.strings, n.name);
            if (!nm_c) return std::unexpected(nm_c.error());
            item.shape_name = *nm_c;
            item.kind = n.is_table ? Text{"table"} : (n.is_tx_box ? Text{"textbox"} : Text{"shape"});
            item.first_para = static_cast<uint32_t>(out.paragraphs.size());

            String sh_buf(env.memory, Budget::staging);
            bool any_text = false;
            for (std::size_t pi = 0; pi < paras.size(); ++pi) {
                String p_buf(env.memory, Budget::staging);
                for (std::size_t ri = 0; ri < paras[pi].runs.size(); ++ri) {
                    Text rt = paras[pi].runs[ri].text;
                    if (!rt.empty()) {
                        if (auto r = p_buf.append(rt.data(), rt.size()); !r) return std::unexpected(r.error());
                    }
                }
                Text ptxt = p_buf.size() ? Text{p_buf.data(), p_buf.size()} : Text{};
                auto pcopy = copy_text(out.strings, ptxt);
                if (!pcopy) return std::unexpected(pcopy.error());
                if (auto r = out.paragraphs.push(*pcopy); !r) return std::unexpected(r.error());
                ++item.para_count;
                if (!ptxt.empty()) {
                    any_text = true;
                    if (sh_buf.size() > 0) { if (auto r = sh_buf.push('\n'); !r) return std::unexpected(r.error()); }
                    if (auto r = sh_buf.append(ptxt.data(), ptxt.size()); !r) return std::unexpected(r.error());
                }
                if (!spec.query.empty() && ptxt.size() >= spec.query.size()) {
                    std::size_t scan = 0;
                    while (scan + spec.query.size() <= ptxt.size()) {
                        if (match_at(ptxt, scan, spec.query, spec.match_case, false)) {
                            DeckTextMatchInfo m{};
                            m.slide_index = si;
                            m.slide_id = info.slides[si].id;
                            m.shape_id = n.shape_id;
                            m.shape_name = item.shape_name;
                            m.paragraph_index = static_cast<uint32_t>(pi);
                            m.char_offset = static_cast<uint32_t>(scan);
                            m.length = static_cast<uint32_t>(spec.query.size());
                            m.matched_text = pcopy->substr(scan, spec.query.size());
                            m.context = *pcopy;
                            if (auto r = out.matches.push(m); !r) return std::unexpected(r.error());
                            scan += spec.query.size();
                        } else {
                            ++scan;
                        }
                    }
                }
            }
            if (!any_text) {
                out.paragraphs.truncate(item.first_para);
                continue;
            }
            Text stxt = sh_buf.size() ? Text{sh_buf.data(), sh_buf.size()} : Text{};
            auto scopy = copy_text(out.strings, stxt);
            if (!scopy) return std::unexpected(scopy.error());
            item.text = *scopy;
            if (all_buf.size() > 0) { if (auto r = all_buf.push('\n'); !r) return std::unexpected(r.error()); }
            if (auto r = all_buf.append(stxt.data(), stxt.size()); !r) return std::unexpected(r.error());
            if (auto r = out.items.push(item); !r) return std::unexpected(r.error());
        }
    }
    out.slides_scanned = s_end - s_begin;
    auto all_c = copy_text(out.strings, all_buf.size() ? Text{all_buf.data(), all_buf.size()} : Text{});
    if (!all_c) return std::unexpected(all_c.error());
    out.all_text = *all_c;
    return {};
}

auto Document::replace_deck_text(HybridTxEngine* writer, const DeckReplaceTextSpec& spec,
                                 Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.old_text.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    // Single-shape replacement path.
    if (!spec.shape_locator.empty()) {
        uint32_t slide_idx = 0;
        Text slide_uri{};
        Blob sblob;
        SlideShapeTree tree(env);
        int32_t node_idx = -1;
        if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                             slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
            return std::unexpected(r.error());
        const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
        if (n.local_tag != "sp" && !n.is_table && n.local_tag != "grpSp")
            return std::unexpected(InternalError::InvalidArgument);
        const std::size_t rs = n.has_txbody_span ? n.txbody_start : n.inner_start;
        const std::size_t re = n.has_txbody_span ? n.txbody_end : n.inner_end;
        uint32_t count = 0;
        Blob updated;
        if (auto r = replace_text_in_xml(env, sblob.text(), spec.old_text, spec.new_text,
                                         spec.match_case, spec.whole_word, true, rs, re,
                                         count, updated, true, token); !r)
            return std::unexpected(r.error());
        if (spec.has_expected_count && count != spec.expected_count)
            return std::unexpected(InternalError::Conflict);
        if (count == 0) return 0u;
        StagedOp staged(env);
        if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
        if (writer) {
            if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
        }
        if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
        ++revision;
        return count;
    }

    uint32_t s_begin = 0;
    uint32_t s_end = static_cast<uint32_t>(info.slides.size());
    if (!spec.slide_locator.empty()) {
        uint32_t target = 0;
        if (auto r = resolve_slide_locator(info, spec.slide_locator, target); !r) return std::unexpected(r.error());
        s_begin = target;
        s_end = target + 1u;
    }

    // Preflight count pass + stage replacements cleanly.
    uint32_t total = 0;
    StagedOp staged(env);
    for (uint32_t si = s_begin; si < s_end; ++si) {
        Text suri = info.resolve_slide_uri(si);
        auto sidx = parts_->find(suri);
        if (!sidx) continue;
        auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
        if (!sblob) return std::unexpected(sblob.error());
        uint32_t count = 0;
        Blob updated;
        if (auto r = replace_text_in_xml(env, sblob->text(), spec.old_text, spec.new_text,
                                         spec.match_case, spec.whole_word, false, 0, sblob->text().size(),
                                         count, updated, true, token); !r)
            return std::unexpected(r.error());
        if (count > 0) {
            total += count;
            if (auto r = staged.stage_replace_blob(suri, std::move(updated)); !r) return std::unexpected(r.error());
        }
    }
    if (spec.has_expected_count && total != spec.expected_count)
        return std::unexpected(InternalError::Conflict);
    if (total == 0) return 0u;
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return total;
}

auto Document::add_deck_text_box(HybridTxEngine* writer, const DeckAddTextBoxSpec& spec,
                                 Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Text slide_uri{};
    if (deck_cache_ && deck_cache_->valid_for(parts_)) {
        uint32_t slide_idx = 0;
        if (auto r = deck_cache_->resolve_slide_locator(spec.slide_locator, slide_idx); !r)
            return std::unexpected(r.error());
        if (slide_idx < deck_cache_->slides.size()) slide_uri = deck_cache_->slides[slide_idx].uri;
    }
    PresentationInfo info(env);
    Blob pres_xml;
    if (slide_uri.empty()) {
        if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r)
            return std::unexpected(r.error());
        uint32_t slide_idx = 0;
        if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r)
            return std::unexpected(r.error());
        slide_uri = info.resolve_slide_uri(slide_idx);
    }
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    SlideShapeTree tree(env);
    if (auto r = parse_slide_shape_tree(env, arena, sblob->text(), tree, token); !r) return std::unexpected(r.error());
    if (auto ok = tree.check_integrity(); !ok) return std::unexpected(ok.error());

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm x{};
    x.present = true;
    x.has_off = true;
    x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = spec.bounds.has_w ? spec.bounds.w_emu : 4572000;
    x.cy = spec.bounds.has_h ? spec.bounds.h_emu : 914400;

    Writer sw(env);
    sw << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) sw.escape(spec.name);
    else sw << "TextBox " << new_id;
    sw << "\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr>";
    write_xfrm_xml(sw, "a:xfrm", x);
    sw << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/>";
    if (spec.shadow.present) write_shadow_xml(sw, spec.shadow);
    sw << "</p:spPr>";
    write_txbody_xml(sw, spec.body, false);
    sw << "</p:sp>";
    if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (!is_valid_xml_utf8_text(sw.text())) return std::unexpected(InternalError::InvalidXml);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, sw.text(), updated, token, /*skip_validate=*/true); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

auto Document::fill_deck_template(HybridTxEngine* writer, const DeckFillTemplateSpec& spec,
                                  Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.data.empty() && !spec.has_slides) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_slides && spec.slides.empty()) return std::unexpected(InternalError::InvalidArgument);

    uint32_t changed = 0;
    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    StagedOp staged(env);
    if (!spec.data.empty()) {
        // Validate keys once upfront so empty keys always fail even if slides have no '{'.
        for (const auto& kv : spec.data) {
            if (kv.key.empty()) return std::unexpected(InternalError::InvalidArgument);
        }
        auto substitute_part = [&](Blob& cur, bool& dirty) noexcept -> Expected<void> {
            dirty = false;
            if (cur.text().find('{') == Text::npos) return {};
            SlabArena pt(env.memory, Budget::staging);
            Vec<ParaSpan> paras(env.memory, Budget::staging);
            String joined(env.memory, Budget::staging);
            bool paras_valid = false;
            auto ensure_flat = [&]() noexcept -> Expected<void> {
                if (paras_valid) return {};
                paras.clear();
                joined.clear();
                if (auto r = collect_paragraphs_in_range(env, pt, cur.text(), 0, cur.text().size(), paras, token); !r)
                    return r;
                for (std::size_t pi = 0; pi < paras.size(); ++pi) {
                    for (std::size_t ri = 0; ri < paras[pi].runs.size(); ++ri) {
                        const Text rt = paras[pi].runs[ri].text;
                        if (!rt.empty() && !joined.append(rt.data(), rt.size()))
                            return std::unexpected(InternalError::BudgetExceeded);
                    }
                    if (!joined.push('\0')) return std::unexpected(InternalError::BudgetExceeded);
                }
                paras_valid = true;
                return {};
            };
            for (const auto& kv : spec.data) {
                if (cur.text().find('{') == Text::npos) break;
                if (auto r = ensure_flat(); !r) return r;
                auto tok = join_text3(arena, "{{", kv.key, "}}");
                if (!tok) return std::unexpected(tok.error());
                const Text flat_all = joined.size() ? Text{joined.data(), joined.size()} : Text{};
                if (flat_all.find(*tok) == Text::npos) continue;
                uint32_t cnt = 0;
                Blob next;
                if (auto r = replace_text_in_xml(env, cur.text(), *tok, kv.value,
                                                 true, false, false, 0, cur.text().size(),
                                                 cnt, next, true, token); !r)
                    return r;
                if (cnt > 0) {
                    cur = std::move(next);
                    changed += cnt;
                    dirty = true;
                    paras_valid = false; // re-collect so replacement introducing a later key still matches
                }
            }
            return {};
        };

        for (uint32_t si = 0; si < info.slides.size(); ++si) {
            Text suri = info.resolve_slide_uri(si);
            auto sidx = parts_->find(suri);
            if (!sidx) continue;
            auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
            if (!sblob) return std::unexpected(sblob.error());
            Blob cur = std::move(*sblob);
            bool slide_dirty = false;
            if (auto r = substitute_part(cur, slide_dirty); !r) return std::unexpected(r.error());
            if (slide_dirty) {
                if (auto r = staged.stage_replace_blob(suri, std::move(cur)); !r) return std::unexpected(r.error());
            }
            // Also substitute tokens inside speaker notes if attached.
            Vec<RelEntry> srels(env.memory, Budget::staging);
            if (auto r = parse_rels(env, arena, parts_, suri, srels, token); !r) return std::unexpected(r.error());
            Text nuri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);
            if (!nuri.empty()) {
                if (auto nidx = parts_->find(nuri)) {
                    auto nblob = parts_->items[*nidx].materialize(parts_->store, token);
                    if (!nblob) return std::unexpected(nblob.error());
                    Blob ncur = std::move(*nblob);
                    bool notes_dirty = false;
                    if (auto r = substitute_part(ncur, notes_dirty); !r) return std::unexpected(r.error());
                    if (notes_dirty) {
                        if (auto r = staged.stage_replace_blob(nuri, std::move(ncur)); !r)
                            return std::unexpected(r.error());
                    }
                }
            }
        }
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (staged.entries.size() > 0) {
        if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    }

    if (spec.has_slides) {
        DeckBindSlideDataSpec bspec{spec.slides};
        auto bc = bind_deck_slide_data(writer, bspec, token);
        if (!bc) return std::unexpected(bc.error());
        changed += *bc;
    } else if (staged.entries.size() > 0) {
        ++revision;
    }
    return changed;
}

auto Document::bind_deck_slide_data(HybridTxEngine* writer, const DeckBindSlideDataSpec& spec,
                                    Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slides.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    // Preflight all slide specs before mutating.
    DeckLayoutsResult layouts(env);
    if (auto r = list_deck_layouts(layouts, token); !r) return std::unexpected(r.error());

    for (const auto& item : spec.slides) {
        if (item.has_slide_locator && item.has_layout)
            return std::unexpected(InternalError::InvalidArgument);
        if (item.has_slide_locator) {
            uint32_t idx = 0;
            if (auto r = resolve_slide_locator(info, item.slide_locator, idx); !r)
                return std::unexpected(r.error());
        } else if (item.has_layout) {
            bool found_layout = false;
            for (std::size_t li = 0; li < layouts.layouts.size(); ++li) {
                const auto& l = layouts.layouts[li];
                if (eq_ascii(l.name, item.layout) || eq_ascii(l.kind, item.layout)) {
                    found_layout = true;
                    break;
                }
            }
            if (!found_layout) return std::unexpected(InternalError::Stale);
        } else {
            return std::unexpected(InternalError::InvalidArgument);
        }
    }

    uint32_t touched = 0;
    uint32_t slide_count = static_cast<uint32_t>(info.slides.size());
    std::size_t pending_end = 0;
    uint32_t pending_index = 0;
    for (std::size_t i = 0; i < spec.slides.size(); ++i) {
        const auto& item = spec.slides[i];
        uint32_t target_idx = 0;
        if (item.has_slide_locator) {
            SlabArena la(env.memory, Budget::staging);
            PresentationInfo cur_info(env);
            Blob cur_pres;
            if (auto r = parse_presentation(env, la, parts_, cur_info, cur_pres, token); !r)
                return std::unexpected(r.error());
            if (auto r = resolve_slide_locator(cur_info, item.slide_locator, target_idx); !r)
                return std::unexpected(r.error());
        } else {
            if (i >= pending_end) {
                // A positioned insertion can change the meaning of subsequent
                // locators. Only coalesce consecutive same-layout appends.
                pending_end = i + 1;
                if (!item.has_position) {
                    while (pending_end < spec.slides.size()) {
                        const auto& next = spec.slides[pending_end];
                        if (next.has_slide_locator || next.has_position || next.layout != item.layout) break;
                        ++pending_end;
                    }
                }
                DeckAddSlideSpec add_spec{};
                add_spec.has_layout = true;
                add_spec.layout = item.layout;
                add_spec.has_position = item.has_position;
                add_spec.position = item.position;
                if (pending_end - i > UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
                auto added = add_deck_slides(writer, add_spec, static_cast<uint32_t>(pending_end - i), token);
                if (!added) return std::unexpected(added.error());
                pending_index = item.has_position ? item.position : slide_count;
                slide_count += *added;
            }
            target_idx = pending_index++;
        }
        char loc_buf[32];
        auto [end, ec] = std::to_chars(loc_buf, loc_buf + sizeof(loc_buf), target_idx);
        if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
        Text slide_loc{loc_buf, static_cast<std::size_t>(end - loc_buf)};

        auto bind_ph = [&](Text role, bool has_idx, uint32_t idx, Text text_val,
                           std::span<const DeckParagraphSpec> paras) -> Expected<void> {
            char ph_buf[64];
            Text ph_loc = role;
            if (has_idx) {
                Writer pw(env);
                pw << role << ":" << idx;
                if (!pw.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto pc = copy_text(arena, pw.text());
                if (!pc) return std::unexpected(pc.error());
                ph_loc = *pc;
            }
            (void)ph_buf;
            DeckPlaceholderTextSpec ps{};
            ps.slide_locator = slide_loc;
            ps.placeholder_locator = ph_loc;
            ps.has_text = true;
            ps.text = text_val;
            ps.paragraphs = paras;
            auto r = set_deck_placeholder_text(writer, ps, token);
            return r ? Expected<void>{} : std::unexpected(r.error());
        };

        if (item.has_title) {
            if (auto r = bind_ph("title", false, 0, item.title, {}); !r) return std::unexpected(r.error());
        }
        if (item.has_subtitle) {
            if (auto r = bind_ph("subTitle", false, 0, item.subtitle, {}); !r) return std::unexpected(r.error());
        }
        if (item.has_body) {
            if (auto r = bind_ph("body", false, 0, item.body, {}); !r) return std::unexpected(r.error());
        }
        for (const auto& ph : item.placeholders) {
            if (auto r = bind_ph(ph.role, ph.has_idx, ph.idx, ph.text, ph.paragraphs); !r)
                return std::unexpected(r.error());
        }
        if (item.has_notes) {
            SlabArena la(env.memory, Budget::staging);
            PresentationInfo cur_info(env);
            Blob cur_pres;
            if (auto r = parse_presentation(env, la, parts_, cur_info, cur_pres, token); !r)
                return std::unexpected(r.error());
            Text suri = cur_info.resolve_slide_uri(target_idx);
            Vec<RelEntry> srels(env.memory, Budget::staging);
            if (auto r = parse_rels(env, la, parts_, suri, srels, token); !r) return std::unexpected(r.error());
            ContentTypes ct(env);
            bool ct_dirty = false, rels_dirty = false;
            StagedOp staged(env);
            if (auto r = set_notes_text_staged(*this, staged, la, ct, ct_dirty, srels, rels_dirty, suri, item.notes, token); !r)
                return std::unexpected(r.error());
            if (staged.entries.size() > 0) {
                if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
                ++revision;
            }
        }
        ++touched;
    }
    return touched;
}

auto Document::set_deck_list_style(HybridTxEngine* writer, const DeckSetListStyleSpec& spec,
                                   Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || !spec.bullet.present)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, {}, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());

    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (n.local_tag != "sp" || !n.has_txbody_span)
        return std::unexpected(InternalError::InvalidArgument);

    Vec<ParaSpan> paras(env.memory, Budget::staging);
    if (auto r = collect_paragraphs_in_range(env, arena, sblob.text(), n.txbody_start, n.txbody_end, paras, token); !r)
        return std::unexpected(r.error());
    if (paras.size() == 0) return 0u;

    for (uint32_t idx : spec.paragraph_indices) {
        if (idx >= paras.size()) return std::unexpected(InternalError::InvalidArgument);
    }

    auto wants_para = [&](std::size_t i) -> bool {
        if (spec.paragraph_indices.empty()) return true;
        for (uint32_t idx : spec.paragraph_indices) if (idx == i) return true;
        return false;
    };

    Writer w(env);
    std::size_t cursor = 0;
    uint32_t updated_count = 0;
    for (std::size_t i = 0; i < paras.size(); ++i) {
        if (!wants_para(i)) continue;
        const auto& p = paras[i];
        std::size_t open_end = 0;
        bool sc = false;
        if (!find_start_tag_end(sblob.text(), p.p_start, open_end, sc) || sc) continue;

        // Build replacement <a:pPr> preserving non-bullet attributes when present.
        Writer ppr(env);
        ppr << "<a:pPr";
        if (spec.has_margin_left_emu) ppr << " marL=\"" << spec.margin_left_emu << "\"";
        if (spec.has_level) ppr << " lvl=\"" << spec.level << "\"";
        if (spec.has_first_line_indent_emu) ppr << " indent=\"" << spec.first_line_indent_emu << "\"";
        // Preserve existing algn attribute if present.
        if (!p.raw_ppr.empty()) {
            auto apos = p.raw_ppr.find("algn=\"");
            if (apos != Text::npos) {
                auto aend = p.raw_ppr.find('"', apos + 6);
                if (aend != Text::npos) ppr << " algn=\"" << p.raw_ppr.substr(apos + 6, aend - apos - 6) << "\"";
            }
        }
        ppr << ">";
        write_bullet_xml(ppr, spec.bullet);
        ppr << "</a:pPr>";
        if (!ppr.good()) return std::unexpected(InternalError::BudgetExceeded);

        if (!p.raw_ppr.empty()) {
            auto ppr_pos = sblob.text().find(p.raw_ppr, open_end);
            if (ppr_pos == Text::npos || ppr_pos >= p.p_end) return std::unexpected(InternalError::InvalidXml);
            w << sblob.text().substr(cursor, ppr_pos - cursor) << ppr.text();
            cursor = ppr_pos + p.raw_ppr.size();
        } else {
            w << sblob.text().substr(cursor, open_end - cursor) << ppr.text();
            cursor = open_end;
        }
        ++updated_count;
    }
    w << sblob.text().substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = token}); !v) return std::unexpected(v.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_xml(slide_uri, w.text(), token); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return updated_count;
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
