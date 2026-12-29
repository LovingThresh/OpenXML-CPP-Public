/**
 * @file SmartArt.cpp
 * @brief Coordinate SmartArt edits and patch existing text and color fragments.
 */

#include "SmartArtInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::smartart {

// ---------- Tier 1 In-Place XML Splice Helpers ----------

struct TextPatch {
    std::size_t start{};
    std::size_t end{};
    Text replacement{};
};

auto apply_patches(Environment& env, SlabArena& arena, Text src, Vec<TextPatch>& patches,
                   Blob& out_blob, Cancel cancel, bool validate_full = true) noexcept -> Expected<void> {
    if (patches.size() == 0) {
        auto b = env.blobs.copy(src, Budget::private_chunks);
        if (!b) return std::unexpected(b.error());
        out_blob = std::move(*b);
        return {};
    }
    std::sort(patches.data(), patches.data() + patches.size(), [](const TextPatch& a, const TextPatch& b) {
        return a.start != b.start ? a.start < b.start : a.end < b.end;
    });
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        const auto& p = patches[i];
        if (p.start < cursor || p.end > src.size() || p.end < p.start) return std::unexpected(InternalError::InvalidXml);
        w << src.substr(cursor, p.start - cursor) << p.replacement;
        cursor = p.end;
    }
    w << src.substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (validate_full) {
        if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    }
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    (void)arena;
    return {};
}

// Extract xmlns declarations from a document's root element so fragment slices stay namespace-valid for XmlPull.
auto extract_root_ns_decls(Environment& env, SlabArena& arena, Text xml, Cancel cancel) noexcept -> Expected<Text> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->depth == 1) {
            const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
            std::size_t ag = off;
            bool sc = false;
            if (!find_start_tag_end(xml, off, ag, sc)) return std::unexpected(InternalError::InvalidXml);
            const Text tag = xml.substr(off, ag - off);
            Writer w(env);
            std::size_t i = 0;
            while (i < tag.size() && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '\r' && tag[i] != '\n' &&
                   tag[i] != '>' && tag[i] != '/') ++i;
            while (i < tag.size()) {
                while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t' || tag[i] == '\r' || tag[i] == '\n')) ++i;
                if (i >= tag.size() || tag[i] == '>' || tag[i] == '/') break;
                std::size_t ns = i;
                while (i < tag.size() && tag[i] != '=' && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '\r' && tag[i] != '\n') ++i;
                const Text attr_name = tag.substr(ns, i - ns);
                while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t' || tag[i] == '\r' || tag[i] == '\n')) ++i;
                if (i >= tag.size() || tag[i] != '=') break;
                ++i;
                while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t' || tag[i] == '\r' || tag[i] == '\n')) ++i;
                if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) break;
                const char q = tag[i++];
                const std::size_t vs = i;
                while (i < tag.size() && tag[i] != q) ++i;
                if (i >= tag.size()) break;
                const Text attr_val = tag.substr(vs, i - vs);
                ++i;
                if (attr_name == "xmlns" || attr_name.starts_with("xmlns:")) {
                    w << " " << attr_name << "=\"" << attr_val << "\"";
                }
            }
            if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
            return copy_text(arena, w.text());
        }
    }
    return Text{};
}

auto wrap_xml_fragment(Environment& env, SlabArena& arena, Text ns_decls, Text fragment,
                       Text& out_wrapped, std::size_t& out_prefix_len) noexcept -> Expected<void> {
    Writer w(env);
    w << "<_f" << ns_decls << ">";
    const std::size_t pfx = w.text().size();
    w << fragment << "</_f>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto cp = copy_text(arena, w.text());
    if (!cp) return std::unexpected(cp.error());
    out_wrapped = *cp;
    out_prefix_len = pfx;
    return {};
}

auto build_replaced_text_body(Environment& env, SlabArena& arena, Text ns_decls, Text old_body, Text new_text,
                              Cancel cancel, Text& out_xml) noexcept -> Expected<void> {
    Text wrapped{};
    std::size_t pfx_len = 0;
    if (auto wr = wrap_xml_fragment(env, arena, ns_decls, old_body, wrapped, pfx_len); !wr) return wr;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wrapped, {.cancel = cancel}); !r) return std::unexpected(r.error());

    Text root_prefix{};
    Text draw_prefix = "a";
    std::size_t first_p_start = Text::npos;
    std::size_t last_p_end = 0;
    std::size_t root_close_start = Text::npos;
    Text first_rpr{};
    Text first_ppr{};
    bool captured_rpr = false;
    bool captured_ppr = false;
    std::size_t rpr_s = 0, ppr_s = 0;
    bool in_rpr = false, in_ppr = false;
    unsigned rpr_d = 0, ppr_d = 0;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->depth < 2) continue;
        const std::size_t raw_off = static_cast<std::size_t>(ev->bytes.data() - wrapped.data());
        if (raw_off < pfx_len) continue;
        const std::size_t off = raw_off - pfx_len;
        const unsigned depth = ev->depth - 1;
        if (ev->kind == opc::Event::Kind::Start) {
            if (depth == 1) {
                root_prefix = raw_tag_prefix(ev->bytes);
            } else if (is_draw_ns(ev->ns())) {
                Text dp = raw_tag_prefix(ev->bytes);
                if (!dp.empty()) draw_prefix = dp;
                if (depth == 2 && ev->local() == "p") {
                    if (first_p_start == Text::npos) first_p_start = off;
                } else if (!captured_ppr && depth == 3 && ev->local() == "pPr") {
                    in_ppr = true; ppr_d = depth; ppr_s = off;
                } else if (!captured_rpr && depth == 4 && ev->local() == "rPr") {
                    in_rpr = true; rpr_d = depth; rpr_s = off;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (in_ppr && depth == ppr_d && is_draw_ns(ev->ns()) && ev->local() == "pPr") {
                first_ppr = old_body.substr(ppr_s, end_off - ppr_s);
                captured_ppr = true;
                in_ppr = false;
            } else if (in_rpr && depth == rpr_d && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                first_rpr = old_body.substr(rpr_s, end_off - rpr_s);
                captured_rpr = true;
                in_rpr = false;
            } else if (depth == 2 && is_draw_ns(ev->ns()) && ev->local() == "p") {
                last_p_end = end_off;
            } else if (depth == 1) {
                root_close_start = off;
            }
        }
    }

    Writer w(env);
    if (first_p_start != Text::npos && last_p_end >= first_p_start) {
        w << old_body.substr(0, first_p_start);
        write_paragraphs_for_text(w, new_text, first_rpr, first_ppr, draw_prefix);
        w << old_body.substr(last_p_end);
    } else if (root_close_start != Text::npos) {
        w << old_body.substr(0, root_close_start);
        write_paragraphs_for_text(w, new_text, first_rpr, first_ppr, draw_prefix);
        w << old_body.substr(root_close_start);
    } else {
        (void)root_prefix;
        return std::unexpected(InternalError::InvalidXml);
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto cp = copy_text(arena, w.text());
    if (!cp) return std::unexpected(cp.error());
    out_xml = *cp;
    return {};
}

// Rewrite a single <a:rPr ...> element to set <a:solidFill><a:srgbClr val="HEX"/></a:solidFill>.
auto rewrite_rpr_text_color(Environment& env, SlabArena& arena, Text ns_decls, Text rpr_xml, Text hex6, Text draw_pfx,
                            Cancel cancel, Text& out_xml) noexcept -> Expected<void> {
    const Text pfx = draw_pfx.empty() ? Text{"a"} : draw_pfx;
    Text wrapped{};
    std::size_t pfx_len = 0;
    if (auto wr = wrap_xml_fragment(env, arena, ns_decls, rpr_xml, wrapped, pfx_len); !wr) return wr;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wrapped, {.cancel = cancel}); !r) return std::unexpected(r.error());

    std::size_t fill_s = Text::npos, fill_e = 0;
    bool in_fill = false;
    unsigned fill_d = 0;
    std::size_t close_start = Text::npos;
    bool self_closing = false;
    std::size_t root_gt = 0;
    Text open_tag{};

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->depth < 2) continue;
        const std::size_t raw_off = static_cast<std::size_t>(ev->bytes.data() - wrapped.data());
        if (raw_off < pfx_len) continue;
        const std::size_t off = raw_off - pfx_len;
        const unsigned depth = ev->depth - 1;
        if (ev->kind == opc::Event::Kind::Start) {
            if (depth == 1) {
                if (!find_start_tag_end(rpr_xml, off, root_gt, self_closing))
                    return std::unexpected(InternalError::InvalidXml);
                open_tag = rpr_xml.substr(off, root_gt - off);
            } else if (!in_fill && depth == 2 && is_draw_ns(ev->ns()) &&
                       (ev->local() == "solidFill" || ev->local() == "noFill" || ev->local() == "gradFill")) {
                in_fill = true;
                fill_d = depth;
                fill_s = off;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (in_fill && depth == fill_d && is_draw_ns(ev->ns())) {
                fill_e = end_off;
                in_fill = false;
            } else if (depth == 1) {
                close_start = off;
            }
        }
    }

    Writer w(env);
    const auto write_fill = [&]() {
        w << "<" << pfx << ":solidFill><" << pfx << ":srgbClr val=\"" << hex6 << "\"/></" << pfx << ":solidFill>";
    };
    if (self_closing) {
        if (open_tag.size() < 2) return std::unexpected(InternalError::InvalidXml);
        w << open_tag.substr(0, open_tag.size() - 2) << ">";
        write_fill();
        w << "</" << pfx << ":rPr>";
    } else if (fill_s != Text::npos && fill_e > fill_s) {
        w << rpr_xml.substr(0, fill_s);
        write_fill();
        w << rpr_xml.substr(fill_e);
    } else if (close_start != Text::npos) {
        w << open_tag;
        write_fill();
        w << rpr_xml.substr(root_gt);
    } else {
        return std::unexpected(InternalError::InvalidXml);
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto cp = copy_text(arena, w.text());
    if (!cp) return std::unexpected(cp.error());
    out_xml = *cp;
    return {};
}

// Update text_color inside <dgm:t> or <dsp:txBody> without altering text or layout.
auto build_recolored_text_body(Environment& env, SlabArena& arena, Text ns_decls, Text old_body, Text text_hex6,
                               Cancel cancel, Text& out_xml) noexcept -> Expected<void> {
    Text wrapped{};
    std::size_t pfx_len = 0;
    if (auto wr = wrap_xml_fragment(env, arena, ns_decls, old_body, wrapped, pfx_len); !wr) return wr;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wrapped, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Text draw_prefix = "a";
    Vec<TextPatch> patches(env.memory, Budget::staging);
    bool in_run = false;
    unsigned run_depth = 0;
    bool run_has_rpr = false;
    std::size_t run_inner_start = 0;
    bool in_rpr = false;
    unsigned rpr_depth = 0;
    std::size_t rpr_start = 0;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->depth < 2) continue;
        const std::size_t raw_off = static_cast<std::size_t>(ev->bytes.data() - wrapped.data());
        if (raw_off < pfx_len) continue;
        const std::size_t off = raw_off - pfx_len;
        const unsigned depth = ev->depth - 1;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_draw_ns(ev->ns())) {
                Text dp = raw_tag_prefix(ev->bytes);
                if (!dp.empty()) draw_prefix = dp;
                if (!in_run && ev->local() == "r") {
                    in_run = true;
                    run_depth = depth;
                    run_has_rpr = false;
                    std::size_t ag = off;
                    bool sc = false;
                    if (!find_start_tag_end(old_body, off, ag, sc)) return std::unexpected(InternalError::InvalidXml);
                    run_inner_start = ag;
                } else if (in_run && depth == run_depth + 1 && ev->local() == "rPr") {
                    in_rpr = true;
                    rpr_depth = depth;
                    rpr_start = off;
                    run_has_rpr = true;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (in_rpr && depth == rpr_depth && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                Text repl{};
                if (auto r = rewrite_rpr_text_color(env, arena, ns_decls, old_body.substr(rpr_start, end_off - rpr_start),
                                                    text_hex6, draw_prefix, cancel, repl); !r) return r;
                if (auto p = patches.push({rpr_start, end_off, repl}); !p) return std::unexpected(p.error());
                in_rpr = false;
            } else if (in_run && depth == run_depth && is_draw_ns(ev->ns()) && ev->local() == "r") {
                if (!run_has_rpr) {
                    Writer w(env);
                    w << "<" << draw_prefix << ":rPr lang=\"zh-CN\" dirty=\"0\"><" << draw_prefix
                      << ":solidFill><" << draw_prefix << ":srgbClr val=\"" << text_hex6 << "\"/></"
                      << draw_prefix << ":solidFill></" << draw_prefix << ":rPr>";
                    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
                    auto cp = copy_text(arena, w.text());
                    if (!cp) return std::unexpected(cp.error());
                    if (auto p = patches.push({run_inner_start, run_inner_start, *cp}); !p) return std::unexpected(p.error());
                }
                in_run = false;
            }
        }
    }
    Blob b;
    if (auto r = apply_patches(env, arena, old_body, patches, b, cancel, false); !r) return r;
    auto cp = copy_text(arena, b.text());
    if (!cp) return std::unexpected(cp.error());
    out_xml = *cp;
    return {};
}

// Rewrite <dsp:spPr> or <dgm:spPr> fill and/or line while preserving <a:xfrm> and <a:prstGeom> byte-for-byte.
auto build_recolored_sppr(Environment& env, SlabArena& arena, Text ns_decls, Text old_sppr,
                          Text fill_hex6, Text line_hex6, Cancel cancel, Text& out_xml) noexcept -> Expected<void> {
    Text wrapped{};
    std::size_t pfx_len = 0;
    if (auto wr = wrap_xml_fragment(env, arena, ns_decls, old_sppr, wrapped, pfx_len); !wr) return wr;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wrapped, {.cancel = cancel}); !r) return std::unexpected(r.error());

    Text root_prefix{};
    Text root_local{};
    Text draw_prefix = "a";
    std::size_t open_end = 0;
    bool self_closing = false;
    std::size_t close_start = Text::npos;

    struct Child { Text local; std::size_t start; std::size_t end; };
    Vec<Child> children(env.memory, Budget::staging);
    bool in_child = false;
    std::size_t child_s = 0;
    Text child_local{};

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->depth < 2) continue;
        const std::size_t raw_off = static_cast<std::size_t>(ev->bytes.data() - wrapped.data());
        if (raw_off < pfx_len) continue;
        const std::size_t off = raw_off - pfx_len;
        const unsigned depth = ev->depth - 1;
        if (ev->kind == opc::Event::Kind::Start) {
            if (depth == 1) {
                root_prefix = raw_tag_prefix(ev->bytes);
                root_local = ev->local();
                if (!find_start_tag_end(old_sppr, off, open_end, self_closing))
                    return std::unexpected(InternalError::InvalidXml);
            } else if (depth == 2 && !in_child) {
                in_child = true;
                child_s = off;
                child_local = ev->local();
                if (is_draw_ns(ev->ns())) {
                    Text dp = raw_tag_prefix(ev->bytes);
                    if (!dp.empty()) draw_prefix = dp;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t end_off = off + ev->bytes.size();
            if (in_child && depth == 2) {
                if (auto p = children.push({child_local, child_s, end_off}); !p) return std::unexpected(p.error());
                in_child = false;
            } else if (depth == 1) {
                close_start = off;
            }
        }
    }

    auto sp_rank = [](Text loc) noexcept -> int {
        if (loc == "xfrm") return 0;
        if (loc == "custGeom" || loc == "prstGeom") return 1;
        if (loc == "noFill" || loc == "solidFill" || loc == "gradFill" || loc == "blipFill" ||
            loc == "pattFill" || loc == "grpFill") return 2;
        if (loc == "ln") return 3;
        return 4;
    };

    Writer w(env);
    if (self_closing) {
        if (open_end < 2) return std::unexpected(InternalError::InvalidXml);
        w << old_sppr.substr(0, open_end - 2) << ">";
    } else {
        w << old_sppr.substr(0, open_end);
    }

    const auto emit_fill = [&]() {
        if (!fill_hex6.empty()) {
            w << "<" << draw_prefix << ":solidFill><" << draw_prefix << ":srgbClr val=\""
              << fill_hex6 << "\"/></" << draw_prefix << ":solidFill>";
        }
    };
    const auto emit_ln = [&]() {
        if (!line_hex6.empty()) {
            w << "<" << draw_prefix << ":ln><" << draw_prefix << ":solidFill><" << draw_prefix
              << ":srgbClr val=\"" << line_hex6 << "\"/></" << draw_prefix << ":solidFill></" << draw_prefix << ":ln>";
        }
    };

    bool wrote_fill = fill_hex6.empty();
    bool wrote_ln = line_hex6.empty();
    for (std::size_t i = 0; i < children.size(); ++i) {
        const auto& ch = children[i];
        const int rank = sp_rank(ch.local);
        if (!wrote_fill && rank >= 2) {
            emit_fill();
            wrote_fill = true;
            if (rank == 2) continue; // replace existing fill
        }
        if (!wrote_ln && rank >= 3) {
            emit_ln();
            wrote_ln = true;
            if (rank == 3) continue; // replace existing ln
        }
        w << old_sppr.substr(ch.start, ch.end - ch.start);
    }
    if (!wrote_fill) emit_fill();
    if (!wrote_ln) emit_ln();

    if (self_closing) {
        w << "</";
        write_qname(w, root_prefix, root_local);
        w << ">";
    } else if (close_start != Text::npos) {
        w << old_sppr.substr(close_start);
    } else {
        return std::unexpected(InternalError::InvalidXml);
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto cp = copy_text(arena, w.text());
    if (!cp) return std::unexpected(cp.error());
    out_xml = *cp;
    return {};
}

} // namespace ox::deck_detail::smartart

namespace ox {

auto Document::edit_deck_smartart(HybridTxEngine* writer, const DeckEditSmartArtSpec& spec,
                                  Cancel token) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::smartart;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.action > 4u)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);

    // Validate optional hex colors up front before touching any state.
    Text fill_hex6{}, line_hex6{}, text_hex6{};
    if (!spec.fill_color.empty()) {
        Text norm{};
        if (!parse_hex_color(spec.fill_color, norm)) return std::unexpected(InternalError::InvalidArgument);
        auto up = copy_upper_hex6(arena, norm);
        if (!up) return std::unexpected(up.error());
        fill_hex6 = *up;
    }
    if (!spec.line_color.empty()) {
        Text norm{};
        if (!parse_hex_color(spec.line_color, norm)) return std::unexpected(InternalError::InvalidArgument);
        auto up = copy_upper_hex6(arena, norm);
        if (!up) return std::unexpected(up.error());
        line_hex6 = *up;
    }
    if (!spec.text_color.empty()) {
        Text norm{};
        if (!parse_hex_color(spec.text_color, norm)) return std::unexpected(InternalError::InvalidArgument);
        auto up = copy_upper_hex6(arena, norm);
        if (!up) return std::unexpected(up.error());
        text_hex6 = *up;
    }

    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    // Action 4: CREATE a new standard SmartArt diagram on a slide.
    if (spec.action == 4u) {
        StandardLayout kind = StandardLayout::BasicProcess;
        bool chevron_variant = false;
        if (!spec.layout_kind.empty()) {
            if (!parse_standard_layout_explicit(spec.layout_kind, kind, chevron_variant))
                return std::unexpected(InternalError::InvalidArgument);
        }
        int64_t x = kDefaultSmartArtX, y = kDefaultSmartArtY, w = kDefaultSmartArtW, h = kDefaultSmartArtH;
        if (spec.bounds.present) {
            if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
                return std::unexpected(InternalError::InvalidArgument);
            if (spec.bounds.has_x) x = spec.bounds.x_emu;
            if (spec.bounds.has_y) y = spec.bounds.y_emu;
            if (spec.bounds.has_w) w = spec.bounds.w_emu;
            if (spec.bounds.has_h) h = spec.bounds.h_emu;
        }
        uint32_t slide_idx = 0;
        if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r) return std::unexpected(r.error());
        Text slide_uri = info.resolve_slide_uri(slide_idx);
        auto sidx = parts_->find(slide_uri);
        if (!sidx) return std::unexpected(InternalError::Stale);
        auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
        if (!sblob) return std::unexpected(sblob.error());
        SlideShapeTree tree(env);
        if (auto r = parse_slide_shape_tree(env, arena, sblob->text(), tree, token); !r) return std::unexpected(r.error());
        if (auto ok = tree.check_integrity(); !ok) return std::unexpected(ok.error());

        // Split pipe-delimited initial labels or use default 3 items.
        Vec<Text> labels(env.memory, Budget::staging);
        if (spec.has_text && !spec.text.empty()) {
            Text rem = spec.text;
            for (;;) {
                auto sep = rem.find('|');
                Text seg = (sep == Text::npos) ? rem : rem.substr(0, sep);
                auto sc = copy_text(arena, trim_ws(seg));
                if (!sc) return std::unexpected(sc.error());
                if (auto p = labels.push(*sc); !p) return std::unexpected(p.error());
                if (sep == Text::npos) break;
                rem = rem.substr(sep + 1);
            }
        } else {
            (void)labels.push("Item 1");
            (void)labels.push("Item 2");
            (void)labels.push("Item 3");
        }

        const Text doc_id = "{DOC-0}";
        Vec<LayoutTreeNode> nodes(env.memory, Budget::staging);
        for (std::size_t i = 0; i < labels.size(); ++i) {
            LayoutTreeNode nd{};
            char buf[32];
            std::memcpy(buf, "{NODE-", 6);
            auto [end, ec] = std::to_chars(buf + 6, buf + sizeof(buf) - 1, i + 1);
            if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
            *end++ = '}';
            auto mid = copy_text(arena, Text{buf, static_cast<std::size_t>(end - buf)});
            if (!mid) return std::unexpected(mid.error());
            nd.model_id = *mid;
            nd.type = "node";
            nd.text = labels[i];
            nd.fill_hex6 = fill_hex6;
            nd.line_hex6 = line_hex6;
            nd.text_hex6 = text_hex6;
            if (kind == StandardLayout::Hierarchy && i > 0) {
                nd.parent_id = nodes[0].model_id;
                nd.parent_idx = 0;
                nd.level = 2;
            } else {
                nd.parent_id = doc_id;
                nd.parent_idx = -1;
                nd.level = 1;
            }
            if (auto p = nodes.push(nd); !p) return std::unexpected(p.error());
        }

        Vec<LayoutConnectorBox> connectors(env.memory, Budget::staging);
        if (auto r = compute_standard_layout(env, kind, chevron_variant, w, h, nodes, connectors); !r) return std::unexpected(r.error());

        // Allocate all 5 diagram part URIs.
        auto data_uri = allocate_unique_uri(arena, parts_, "ppt/diagrams/data", ".xml");
        auto layout_uri = allocate_unique_uri(arena, parts_, "ppt/diagrams/layout", ".xml");
        auto qs_uri = allocate_unique_uri(arena, parts_, "ppt/diagrams/quickStyle", ".xml");
        auto cs_uri = allocate_unique_uri(arena, parts_, "ppt/diagrams/colors", ".xml");
        auto drw_uri = allocate_unique_uri(arena, parts_, "ppt/diagrams/drawing", ".xml");
        if (!data_uri || !layout_uri || !qs_uri || !cs_uri || !drw_uri)
            return std::unexpected(InternalError::BudgetExceeded);

        Vec<RelEntry> srels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
        bool rels_dirty = false;
        auto add_rel = [&](Text rel_type, Text uri, Text& out_rid) -> Expected<void> {
            auto tgt = make_relative_target(arena, slide_uri, uri);
            if (!tgt) return std::unexpected(tgt.error());
            return ensure_rel(arena, srels, rel_type, *tgt, uri, false, out_rid, rels_dirty);
        };
        Text dm_rid{}, lo_rid{}, qs_rid{}, cs_rid{}, drw_rid{};
        if (auto r = add_rel(kDiagramDataRelType, *data_uri, dm_rid); !r) return std::unexpected(r.error());
        if (auto r = add_rel(kDiagramLayoutRelType, *layout_uri, lo_rid); !r) return std::unexpected(r.error());
        if (auto r = add_rel(kDiagramQuickStyleRelType, *qs_uri, qs_rid); !r) return std::unexpected(r.error());
        if (auto r = add_rel(kDiagramColorsRelType, *cs_uri, cs_rid); !r) return std::unexpected(r.error());
        if (auto r = add_rel(kDiagramDrawingRelType, *drw_uri, drw_rid); !r) return std::unexpected(r.error());

        Blob data_blob, layout_blob, qs_blob, cs_blob, drw_blob;
        if (auto r = emit_data_model_xml(env, doc_id, layout_office_uri(kind, chevron_variant), drw_rid, nodes, data_blob, token); !r)
            return std::unexpected(r.error());
        if (auto r = emit_layout_def_xml(env, kind, chevron_variant, layout_blob, token); !r)
            return std::unexpected(r.error());
        if (auto r = emit_quick_style_xml(env, qs_blob, token); !r) return std::unexpected(r.error());
        if (auto r = emit_colors_xml(env, cs_blob, token); !r) return std::unexpected(r.error());
        if (auto r = emit_drawing_xml(env, nodes, connectors, drw_blob, token); !r)
            return std::unexpected(r.error());

        ContentTypes ct(env);
        if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
        bool ct_dirty = false;
        auto add_ct = [&](Text uri, Text mime) -> Expected<void> {
            auto d = ct.set_override(arena, uri, mime);
            if (!d) return std::unexpected(d.error());
            if (*d) ct_dirty = true;
            return {};
        };
        if (auto r = add_ct(*data_uri, kDiagramDataContentType); !r) return std::unexpected(r.error());
        if (auto r = add_ct(*layout_uri, kDiagramLayoutContentType); !r) return std::unexpected(r.error());
        if (auto r = add_ct(*qs_uri, kDiagramQuickStyleContentType); !r) return std::unexpected(r.error());
        if (auto r = add_ct(*cs_uri, kDiagramColorsContentType); !r) return std::unexpected(r.error());
        if (auto r = add_ct(*drw_uri, kDiagramDrawingContentType); !r) return std::unexpected(r.error());

        const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
        ShapeXfrm xf{};
        xf.present = true; xf.has_off = true; xf.has_ext = true;
        xf.x = x; xf.y = y; xf.cx = w; xf.cy = h;
        Writer fw(env);
        fw << R"(<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=")" << new_id
           << R"(" name="Diagram )" << new_id << R"("/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>)";
        write_xfrm_xml(fw, "p:xfrm", xf);
        fw << R"(<a:graphic><a:graphicData uri=")" << kSmartArtGraphicUri << R"(">)"
           << R"(<dgm:relIds xmlns:dgm=")" << kDgmNs << R"(" xmlns:r=")" << kRelNs
           << R"(" r:dm=")" << dm_rid << R"(" r:lo=")" << lo_rid
           << R"(" r:qs=")" << qs_rid << R"(" r:cs=")" << cs_rid << R"("/>)"
           << R"(</a:graphicData></a:graphic></p:graphicFrame>)";
        if (!fw.good()) return std::unexpected(InternalError::BudgetExceeded);

        Blob updated_slide;
        if (auto r = append_to_sp_tree(env, tree, fw.text(), updated_slide, token); !r) return std::unexpected(r.error());

        StagedOp staged(env);
        if (auto r = staged.stage_add_blob(*data_uri, kDiagramDataContentType, std::move(data_blob)); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*layout_uri, kDiagramLayoutContentType, std::move(layout_blob)); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*qs_uri, kDiagramQuickStyleContentType, std::move(qs_blob)); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*cs_uri, kDiagramColorsContentType, std::move(cs_blob)); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*drw_uri, kDiagramDrawingContentType, std::move(drw_blob)); !r) return std::unexpected(r.error());
        if (ct_dirty) {
            Blob cb;
            if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
            if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
        }
        if (rels_dirty) {
            if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
        }
        if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated_slide)); !r) return std::unexpected(r.error());
        if (writer) {
            if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
        }
        if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
        max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
        ++revision;
        return new_id;
    }

    // All remaining actions require an existing SmartArt graphicFrame.
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& frame = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (!frame.is_smartart) return std::unexpected(InternalError::InvalidArgument);

    SmartArtRelIds rels{};
    Blob data_blob, drw_blob, layout_blob;
    if (auto r = resolve_diagram_parts(env, arena, parts_, slide_uri, sblob.text(), frame,
                                       rels, data_blob, drw_blob, layout_blob, token); !r)
        return std::unexpected(r.error());

    DiagramDataModel data(env);
    if (auto r = parse_diagram_data(env, arena, data_blob.text(), data, token); !r) return std::unexpected(r.error());
    DiagramDrawingModel drw(env);
    if (drw_blob.bytes().size() > 0) {
        if (auto r = parse_diagram_drawing(env, arena, drw_blob.text(), drw, token); !r) return std::unexpected(r.error());
    }

    // Tier 1 Action 0: UPDATE_TEXT (in-place, preserves all drawing coordinates).
    if (spec.action == 0u) {
        if (spec.node_id.empty() || !spec.has_text) return std::unexpected(InternalError::InvalidArgument);
        const int32_t pti = data.find_pt(spec.node_id);
        if (pti < 0 || !is_logical_point_type(data.pts[static_cast<std::size_t>(pti)].type))
            return std::unexpected(InternalError::Stale);
        const auto& pt = data.pts[static_cast<std::size_t>(pti)];

        auto data_ns = extract_root_ns_decls(env, arena, data.xml, token);
        if (!data_ns) return std::unexpected(data_ns.error());
        Vec<TextPatch> data_patches(env.memory, Budget::staging);
        if (pt.t_span.present && pt.t_span.end > pt.t_span.start) {
            Text repl{};
            if (auto r = build_replaced_text_body(env, arena, *data_ns,
                                                  data.xml.substr(pt.t_span.start, pt.t_span.end - pt.t_span.start),
                                                  spec.text, token, repl); !r)
                return std::unexpected(r.error());
            if (auto p = data_patches.push({pt.t_span.start, pt.t_span.end, repl}); !p)
                return std::unexpected(p.error());
        } else {
            Writer tw(env);
            tw << R"(<dgm:t><a:bodyPr/><a:lstStyle/>)";
            write_paragraphs_for_text(tw, spec.text, {}, {}, "a");
            tw << R"(</dgm:t>)";
            if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto tc = copy_text(arena, tw.text());
            if (!tc) return std::unexpected(tc.error());
            std::size_t ins = pt.ext_lst.present ? pt.ext_lst.start : pt.inner_end;
            if (pt.self_closing) {
                Writer full(env);
                full << R"(<dgm:pt modelId=")";
                full.escape_attr(pt.model_id);
                if (!pt.type.empty()) { full << R"(" type=")"; full.escape_attr(pt.type); }
                full << R"(">)" << *tc << R"(</dgm:pt>)";
                if (!full.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto fc = copy_text(arena, full.text());
                if (!fc) return std::unexpected(fc.error());
                if (auto p = data_patches.push({pt.start_off, pt.end_off, *fc}); !p)
                    return std::unexpected(p.error());
            } else {
                if (auto p = data_patches.push({ins, ins, *tc}); !p)
                    return std::unexpected(p.error());
            }
        }
        Blob new_data;
        if (auto r = apply_patches(env, arena, data.xml, data_patches, new_data, token); !r)
            return std::unexpected(r.error());

        Blob new_drw;
        bool update_drw = false;
        if (!rels.drawing_uri.empty() && drw_blob.bytes().size() > 0) {
            Vec<int32_t> targets(env.memory, Budget::staging);
            if (auto r = collect_drawing_shapes_for_pt(env, data, drw, spec.node_id, targets); !r)
                return std::unexpected(r.error());
            // Prefer updating shapes that already have txBody; if none have txBody, update the first match.
            Vec<int32_t> with_tx(env.memory, Budget::staging);
            for (std::size_t i = 0; i < targets.size(); ++i) {
                if (drw.shapes[static_cast<std::size_t>(targets[i])].tx_body.present) {
                    if (auto p = with_tx.push(targets[i]); !p) return std::unexpected(p.error());
                }
            }
            const auto& chosen = (with_tx.size() > 0) ? with_tx : targets;
            if (chosen.size() > 0) {
                auto drw_ns = extract_root_ns_decls(env, arena, drw.xml, token);
                if (!drw_ns) return std::unexpected(drw_ns.error());
                Vec<TextPatch> drw_patches(env.memory, Budget::staging);
                for (std::size_t i = 0; i < chosen.size(); ++i) {
                    const auto& ds = drw.shapes[static_cast<std::size_t>(chosen[i])];
                    if (ds.tx_body.present && ds.tx_body.end > ds.tx_body.start) {
                        Text repl{};
                        if (auto r = build_replaced_text_body(env, arena, *drw_ns,
                                                              drw.xml.substr(ds.tx_body.start, ds.tx_body.end - ds.tx_body.start),
                                                              spec.text, token, repl); !r)
                            return std::unexpected(r.error());
                        if (auto p = drw_patches.push({ds.tx_body.start, ds.tx_body.end, repl}); !p)
                            return std::unexpected(p.error());
                    } else {
                        Writer tw(env);
                        tw << R"(<dsp:txBody><a:bodyPr anchor="ctr" wrap="square"/><a:lstStyle/>)";
                        write_paragraphs_for_text(tw, spec.text, {}, {}, "a");
                        tw << R"(</dsp:txBody>)";
                        if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
                        auto tc = copy_text(arena, tw.text());
                        if (!tc) return std::unexpected(tc.error());
                        const std::size_t ins = ds.tx_xfrm.present ? ds.tx_xfrm.start
                                              : ds.ext_lst.present ? ds.ext_lst.start
                                              : ds.inner_end;
                        if (auto p = drw_patches.push({ins, ins, *tc}); !p)
                            return std::unexpected(p.error());
                    }
                }
                if (auto r = apply_patches(env, arena, drw.xml, drw_patches, new_drw, token); !r)
                    return std::unexpected(r.error());
                update_drw = true;
            }
        }

        StagedOp staged(env);
        if (auto r = staged.stage_replace_blob(rels.data_uri, std::move(new_data)); !r) return std::unexpected(r.error());
        if (update_drw) {
            if (auto r = staged.stage_replace_blob(rels.drawing_uri, std::move(new_drw)); !r) return std::unexpected(r.error());
        }
        if (writer) {
            if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
        }
        if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
        ++revision;
        return 1u;
    }

    // Tier 1 Action 1: SET_COLOR (in-place, preserves all drawing coordinates & a:xfrm).
    if (spec.action == 1u) {
        if (spec.node_id.empty()) return std::unexpected(InternalError::InvalidArgument);
        if (fill_hex6.empty() && line_hex6.empty() && text_hex6.empty())
            return std::unexpected(InternalError::InvalidArgument);
        const int32_t pti = data.find_pt(spec.node_id);
        if (pti < 0 || !is_logical_point_type(data.pts[static_cast<std::size_t>(pti)].type))
            return std::unexpected(InternalError::Stale);
        const auto& pt = data.pts[static_cast<std::size_t>(pti)];

        auto data_ns = extract_root_ns_decls(env, arena, data.xml, token);
        if (!data_ns) return std::unexpected(data_ns.error());
        Vec<TextPatch> data_patches(env.memory, Budget::staging);
        if (!fill_hex6.empty() || !line_hex6.empty()) {
            if (pt.sp_pr.present && pt.sp_pr.end > pt.sp_pr.start) {
                Text repl{};
                if (auto r = build_recolored_sppr(env, arena, *data_ns,
                                                  data.xml.substr(pt.sp_pr.start, pt.sp_pr.end - pt.sp_pr.start),
                                                  fill_hex6, line_hex6, token, repl); !r)
                    return std::unexpected(r.error());
                if (auto p = data_patches.push({pt.sp_pr.start, pt.sp_pr.end, repl}); !p)
                    return std::unexpected(p.error());
            } else {
                Writer sw(env);
                sw << "<dgm:spPr>";
                if (!fill_hex6.empty()) sw << R"(<a:solidFill><a:srgbClr val=")" << fill_hex6 << R"("/></a:solidFill>)";
                if (!line_hex6.empty()) sw << R"(<a:ln><a:solidFill><a:srgbClr val=")" << line_hex6 << R"("/></a:solidFill></a:ln>)";
                sw << "</dgm:spPr>";
                if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);
                auto sc = copy_text(arena, sw.text());
                if (!sc) return std::unexpected(sc.error());
                const std::size_t ins = pt.t_span.present ? pt.t_span.start
                                      : pt.ext_lst.present ? pt.ext_lst.start
                                      : pt.inner_end;
                if (pt.self_closing) {
                    Writer full(env);
                    full << R"(<dgm:pt modelId=")";
                    full.escape(pt.model_id);
                    if (!pt.type.empty()) { full << R"(" type=")"; full.escape(pt.type); }
                    full << R"(">)" << *sc << R"(</dgm:pt>)";
                    if (!full.good()) return std::unexpected(InternalError::BudgetExceeded);
                    auto fc = copy_text(arena, full.text());
                    if (!fc) return std::unexpected(fc.error());
                    if (auto p = data_patches.push({pt.start_off, pt.end_off, *fc}); !p)
                        return std::unexpected(p.error());
                } else {
                    if (auto p = data_patches.push({ins, ins, *sc}); !p)
                        return std::unexpected(p.error());
                }
            }
        }
        if (!text_hex6.empty() && pt.t_span.present && pt.t_span.end > pt.t_span.start) {
            Text repl{};
            if (auto r = build_recolored_text_body(env, arena, *data_ns,
                                                   data.xml.substr(pt.t_span.start, pt.t_span.end - pt.t_span.start),
                                                   text_hex6, token, repl); !r)
                return std::unexpected(r.error());
            if (auto p = data_patches.push({pt.t_span.start, pt.t_span.end, repl}); !p)
                return std::unexpected(p.error());
        }
        Blob new_data;
        if (auto r = apply_patches(env, arena, data.xml, data_patches, new_data, token); !r)
            return std::unexpected(r.error());

        Blob new_drw;
        bool update_drw = false;
        if (!rels.drawing_uri.empty() && drw_blob.bytes().size() > 0) {
            Vec<int32_t> targets(env.memory, Budget::staging);
            if (auto r = collect_drawing_shapes_for_pt(env, data, drw, spec.node_id, targets); !r)
                return std::unexpected(r.error());
            if (targets.size() > 0) {
                auto drw_ns = extract_root_ns_decls(env, arena, drw.xml, token);
                if (!drw_ns) return std::unexpected(drw_ns.error());
                Vec<TextPatch> drw_patches(env.memory, Budget::staging);
                for (std::size_t i = 0; i < targets.size(); ++i) {
                    const auto& ds = drw.shapes[static_cast<std::size_t>(targets[i])];
                    if ((!fill_hex6.empty() || !line_hex6.empty()) &&
                        ds.sp_pr.present && ds.sp_pr.end > ds.sp_pr.start) {
                        Text repl{};
                        if (auto r = build_recolored_sppr(env, arena, *drw_ns,
                                                          drw.xml.substr(ds.sp_pr.start, ds.sp_pr.end - ds.sp_pr.start),
                                                          fill_hex6, line_hex6, token, repl); !r)
                            return std::unexpected(r.error());
                        if (auto p = drw_patches.push({ds.sp_pr.start, ds.sp_pr.end, repl}); !p)
                            return std::unexpected(p.error());
                    }
                    if (!text_hex6.empty() && ds.tx_body.present && ds.tx_body.end > ds.tx_body.start) {
                        Text repl{};
                        if (auto r = build_recolored_text_body(env, arena, *drw_ns,
                                                               drw.xml.substr(ds.tx_body.start, ds.tx_body.end - ds.tx_body.start),
                                                               text_hex6, token, repl); !r)
                            return std::unexpected(r.error());
                        if (auto p = drw_patches.push({ds.tx_body.start, ds.tx_body.end, repl}); !p)
                            return std::unexpected(p.error());
                    }
                }
                if (drw_patches.size() > 0) {
                    if (auto r = apply_patches(env, arena, drw.xml, drw_patches, new_drw, token); !r)
                        return std::unexpected(r.error());
                    update_drw = true;
                }
            }
        }

        StagedOp staged(env);
        if (auto r = staged.stage_replace_blob(rels.data_uri, std::move(new_data)); !r) return std::unexpected(r.error());
        if (update_drw) {
            if (auto r = staged.stage_replace_blob(rels.drawing_uri, std::move(new_drw)); !r) return std::unexpected(r.error());
        }
        if (writer) {
            if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
        }
        if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
        ++revision;
        return 1u;
    }

    // Tier 2 Actions 2 (ADD_NODE) & 3 (DELETE_NODE).
    StandardLayout kind = StandardLayout::Custom;
    bool chevron_variant = false;
    if (!spec.layout_kind.empty()) {
        if (!parse_standard_layout_explicit(spec.layout_kind, kind, chevron_variant))
            return std::unexpected(InternalError::InvalidArgument);
    } else {
        Text lid = data.lo_type_id;
        if (lid.empty() && layout_blob.bytes().size() > 0) {
            if (auto r = parse_layout_def_id(env, arena, layout_blob.text(), lid, token); !r)
                return std::unexpected(r.error());
        }
        kind = classify_layout_id(lid, chevron_variant);
        if (kind == StandardLayout::Custom && layout_blob.bytes().size() > 0) {
            Text def_id{};
            if (parse_layout_def_id(env, arena, layout_blob.text(), def_id, token)) {
                kind = classify_layout_id(def_id, chevron_variant);
            }
        }
        if (kind == StandardLayout::Custom) return std::unexpected(InternalError::Unsupported);
    }

    const Text doc_id = data.doc_model_id.empty() ? Text{"{DOC-0}"} : data.doc_model_id;
    Vec<LogicalNode> logical(env.memory, Budget::staging);
    if (auto r = build_logical_tree(env, data, drw, logical, token); !r) return std::unexpected(r.error());
    Vec<LayoutTreeNode> nodes(env.memory, Budget::staging);
    if (auto r = convert_logical_to_layout_nodes(env, logical, nodes); !r) return std::unexpected(r.error());

    if (spec.action == 2u) {
        // ADD_NODE
        Text target_parent = spec.parent_id.empty() ? doc_id : spec.parent_id;
        bool parent_ok = (target_parent == doc_id);
        for (std::size_t i = 0; !parent_ok && i < nodes.size(); ++i) {
            if (nodes[i].model_id == target_parent) parent_ok = true;
        }
        if (!parent_ok) return std::unexpected(InternalError::Stale);

        Text new_nid{};
        if (!spec.node_id.empty()) {
            if (spec.node_id == doc_id) return std::unexpected(InternalError::Conflict);
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                if (nodes[i].model_id == spec.node_id) return std::unexpected(InternalError::Conflict);
            }
            auto cp = copy_text(arena, spec.node_id);
            if (!cp) return std::unexpected(cp.error());
            new_nid = *cp;
        } else {
            auto gen = generate_unique_node_id(arena, nodes, doc_id);
            if (!gen) return std::unexpected(gen.error());
            new_nid = *gen;
        }

        // Count existing siblings under target_parent and validate insert_index.
        uint32_t sib_count = 0;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].parent_id == target_parent) ++sib_count;
        }
        int32_t ins_pos = spec.has_insert_index ? spec.insert_index : static_cast<int32_t>(sib_count);
        if (ins_pos < 0 || ins_pos > static_cast<int32_t>(sib_count))
            return std::unexpected(InternalError::InvalidArgument);

        LayoutTreeNode added{};
        added.model_id = new_nid;
        added.parent_id = target_parent;
        added.type = "node";
        added.text = spec.has_text ? spec.text : Text{};
        if (!fill_hex6.empty()) {
            added.fill_hex6 = fill_hex6;
        } else {
            Text chosen_fill = kDefaultPalette[nodes.size() % std::size(kDefaultPalette)];
            for (std::size_t p = 0; p < std::size(kDefaultPalette); ++p) {
                bool used = false;
                for (std::size_t i = 0; i < nodes.size(); ++i) {
                    if (eq_ascii(nodes[i].fill_hex6, kDefaultPalette[p])) { used = true; break; }
                }
                if (!used) { chosen_fill = kDefaultPalette[p]; break; }
            }
            added.fill_hex6 = chosen_fill;
        }
        added.line_hex6 = line_hex6;
        added.text_hex6 = text_hex6;

        // Insert right before the ins_pos-th existing sibling (or append).
        std::size_t insert_at = nodes.size();
        if (ins_pos < static_cast<int32_t>(sib_count)) {
            int32_t seen = 0;
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                if (nodes[i].parent_id == target_parent) {
                    if (seen == ins_pos) { insert_at = i; break; }
                    ++seen;
                }
            }
        }
        Vec<LayoutTreeNode> rebuilt(env.memory, Budget::staging);
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (i == insert_at) {
                if (auto p = rebuilt.push(added); !p) return std::unexpected(p.error());
            }
            if (auto p = rebuilt.push(nodes[i]); !p) return std::unexpected(p.error());
        }
        if (insert_at == nodes.size()) {
            if (auto p = rebuilt.push(added); !p) return std::unexpected(p.error());
        }
        nodes.clear();
        for (std::size_t i = 0; i < rebuilt.size(); ++i) {
            if (auto p = nodes.push(rebuilt[i]); !p) return std::unexpected(p.error());
        }
    } else if (spec.action == 3u) {
        // DELETE_NODE
        if (spec.node_id.empty()) return std::unexpected(InternalError::InvalidArgument);
        if (spec.node_id == doc_id) return std::unexpected(InternalError::InvalidArgument);
        int32_t found = -1;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].model_id == spec.node_id) { found = static_cast<int32_t>(i); break; }
        }
        if (found < 0) return std::unexpected(InternalError::Stale);

        bool has_children = false;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].parent_id == spec.node_id) { has_children = true; break; }
        }
        if (has_children && !spec.delete_subtree) return std::unexpected(InternalError::Conflict);

        Vec<uint8_t> removed(env.memory, Budget::staging);
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (auto p = removed.push(i == static_cast<std::size_t>(found) ? 1 : 0); !p)
                return std::unexpected(p.error());
        }
        if (spec.delete_subtree) {
            bool changed = true;
            while (changed) {
                changed = false;
                for (std::size_t i = 0; i < nodes.size(); ++i) {
                    if (removed[i]) continue;
                    for (std::size_t j = 0; j < nodes.size(); ++j) {
                        if (removed[j] && nodes[i].parent_id == nodes[j].model_id) {
                            removed[i] = 1;
                            changed = true;
                            break;
                        }
                    }
                }
            }
        }
        Vec<LayoutTreeNode> kept(env.memory, Budget::staging);
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (!removed[i]) {
                if (auto p = kept.push(nodes[i]); !p) return std::unexpected(p.error());
            }
        }
        nodes.clear();
        for (std::size_t i = 0; i < kept.size(); ++i) {
            if (auto p = nodes.push(kept[i]); !p) return std::unexpected(p.error());
        }
    }

    if (auto r = reorder_layout_nodes_dfs(env, doc_id, nodes); !r) return std::unexpected(r.error());

    const int64_t fw = frame.xfrm.cx > 0 ? frame.xfrm.cx : kDefaultSmartArtW;
    const int64_t fh = frame.xfrm.cy > 0 ? frame.xfrm.cy : kDefaultSmartArtH;
    Vec<LayoutConnectorBox> connectors(env.memory, Budget::staging);
    if (auto r = compute_standard_layout(env, kind, chevron_variant, fw, fh, nodes, connectors); !r)
        return std::unexpected(r.error());

    // Ensure drawing.xml URI + slide rel + Content_Types entry exist if previously missing.
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    bool ct_dirty = false;
    Text drw_uri = rels.drawing_uri;
    Text drw_rid = rels.drawing_ext_rid;
    ContentTypes ct(env);
    if (drw_uri.empty()) {
        auto allocated = allocate_unique_uri(arena, parts_, "ppt/diagrams/drawing", ".xml");
        if (!allocated) return std::unexpected(allocated.error());
        drw_uri = *allocated;
        auto tgt = make_relative_target(arena, slide_uri, drw_uri);
        if (!tgt) return std::unexpected(tgt.error());
        if (auto r = ensure_rel(arena, srels, kDiagramDrawingRelType, *tgt, drw_uri, false, drw_rid, rels_dirty); !r)
            return std::unexpected(r.error());
        if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
        auto d = ct.set_override(arena, drw_uri, kDiagramDrawingContentType);
        if (!d) return std::unexpected(d.error());
        ct_dirty = *d;
    } else if (drw_rid.empty()) {
        for (std::size_t i = 0; i < srels.size(); ++i) {
            if (!srels[i].external && eq_ascii(srels[i].resolved, drw_uri)) {
                drw_rid = srels[i].id;
                break;
            }
        }
    }

    const Text eff_lo_id = !data.lo_type_id.empty() ? data.lo_type_id : layout_office_uri(kind, chevron_variant);
    Blob new_data, new_drw;
    if (auto r = emit_data_model_xml(env, doc_id, eff_lo_id, drw_rid, nodes, new_data, token); !r)
        return std::unexpected(r.error());
    if (auto r = emit_drawing_xml(env, nodes, connectors, new_drw, token); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(rels.data_uri, std::move(new_data)); !r) return std::unexpected(r.error());
    if (parts_->find(drw_uri)) {
        if (auto r = staged.stage_replace_blob(drw_uri, std::move(new_drw)); !r) return std::unexpected(r.error());
    } else {
        if (auto r = staged.stage_add_blob(drw_uri, kDiagramDrawingContentType, std::move(new_drw)); !r) return std::unexpected(r.error());
    }
    if (ct_dirty) {
        Blob cb;
        if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
    }
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return static_cast<uint32_t>(nodes.size());
}

} // namespace ox

#endif // OPENXML_ENABLE_DECK
