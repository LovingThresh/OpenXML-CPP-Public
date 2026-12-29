/**
 * @file ReviewDelivery.cpp
 * @brief PresentationML speaker notes, slide transitions, animation timing trees, and threaded comments.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

Text normalize_transition_dir(Text d) noexcept {
    if (d.empty()) return {};
    if (eq_ascii(d, "left") || eq_ascii(d, "l")) return "l";
    if (eq_ascii(d, "right") || eq_ascii(d, "r")) return "r";
    if (eq_ascii(d, "up") || eq_ascii(d, "u")) return "u";
    if (eq_ascii(d, "down") || eq_ascii(d, "d")) return "d";
    if (eq_ascii(d, "lu") || eq_ascii(d, "ld") || eq_ascii(d, "ru") || eq_ascii(d, "rd")) return d;
    return {};
}

Text normalize_transition_speed(Text s) noexcept {
    if (s.empty()) return {};
    if (eq_ascii(s, "slow")) return "slow";
    if (eq_ascii(s, "med") || eq_ascii(s, "medium")) return "med";
    if (eq_ascii(s, "fast")) return "fast";
    return {};
}

bool is_supported_transition(Text k) noexcept {
    return eq_ascii(k, "none") || eq_ascii(k, "fade") || eq_ascii(k, "wipe") || eq_ascii(k, "push") ||
           eq_ascii(k, "split") || eq_ascii(k, "dissolve") || eq_ascii(k, "zoom") || eq_ascii(k, "cut") ||
           eq_ascii(k, "cover") || eq_ascii(k, "uncover") || eq_ascii(k, "blinds") || eq_ascii(k, "checker") ||
           eq_ascii(k, "comb") || eq_ascii(k, "strips") || eq_ascii(k, "wheel") || eq_ascii(k, "random");
}

// Locate top-level <p:transition>, <p:timing>, <p:extLst>, and </p:sld> inside slide XML.
struct SlideSectionSpans {
    bool has_transition{};
    std::size_t trans_start{}, trans_end{};
    bool has_timing{};
    std::size_t timing_start{}, timing_end{};
    bool has_ext{};
    std::size_t ext_start{};
    std::size_t sld_close_start{};
};

auto scan_slide_sections(Environment& env, Text xml, SlideSectionSpans& out, Cancel cancel) noexcept -> Expected<void> {
    out = SlideSectionSpans{};
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start && ev->depth == 2 && is_pres_ns(ev->ns())) {
            if (ev->local() == "transition") { out.has_transition = true; out.trans_start = off; }
            else if (ev->local() == "timing") { out.has_timing = true; out.timing_start = off; }
            else if (ev->local() == "extLst") { out.has_ext = true; out.ext_start = off; }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (ev->depth == 2 && is_pres_ns(ev->ns())) {
                if (ev->local() == "transition") out.trans_end = off + ev->bytes.size();
                else if (ev->local() == "timing") out.timing_end = off + ev->bytes.size();
            } else if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sld") {
                out.sld_close_start = off;
            }
        }
    }
    return out.sld_close_start > 0 ? Expected<void>{} : std::unexpected(InternalError::InvalidXml);
}

uint32_t max_ctn_id(Text timing_xml) noexcept {
    uint32_t mx = 1;
    std::size_t pos = 0;
    while ((pos = timing_xml.find("id=\"", pos)) != Text::npos) {
        pos += 4;
        std::size_t end = pos;
        while (end < timing_xml.size() && timing_xml[end] >= '0' && timing_xml[end] <= '9') ++end;
        uint32_t v = 0;
        if (end > pos && parse_u32(timing_xml.substr(pos, end - pos), v) && v > mx) mx = v;
        pos = end;
    }
    return mx;
}

void write_anim_effect_par(Writer& w, uint32_t& next_id, uint32_t shape_id,
                           Text preset_class, uint32_t preset_id, Text node_type,
                           uint32_t dur_ms) noexcept {
    const uint32_t id_par = next_id++;
    const uint32_t id_bhvr = next_id++;
    w << "<p:par><p:cTn id=\"" << id_par << "\" presetID=\"" << preset_id
      << "\" presetClass=\"" << preset_class << "\" presetSubtype=\"0\" fill=\"hold\" nodeType=\"" << node_type
      << "\"><p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst>";
    if (preset_class == "emph" && preset_id == 8u) {
        w << "<p:animRot by=\"21600000\"><p:cBhvr><p:cTn id=\"" << id_bhvr
          << "\" dur=\"" << dur_ms << "\" fill=\"hold\"/>"
          << "<p:tgtEl><p:spTgt spid=\"" << shape_id << "\"/></p:tgtEl>"
          << "</p:cBhvr></p:animRot>";
    } else {
        w << "<p:set><p:cBhvr><p:cTn id=\"" << id_bhvr << "\" dur=\"" << dur_ms << "\" fill=\"hold\"/>"
          << "<p:tgtEl><p:spTgt spid=\"" << shape_id << "\"/></p:tgtEl>"
          << "<p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr>"
          << "<p:to><p:strVal val=\"" << (preset_class == "exit" ? "hidden" : "visible") << "\"/></p:to></p:set>";
    }
    w << "</p:childTnLst></p:cTn></p:par>";
}

void write_media_play_par(Writer& w, uint32_t& next_id, uint32_t shape_id) noexcept {
    const uint32_t id_par = next_id++;
    const uint32_t id_bhvr = next_id++;
    w << "<p:par><p:cTn id=\"" << id_par
      << "\" presetID=\"1\" presetClass=\"mediacall\" presetSubtype=\"0\" fill=\"hold\" nodeType=\"withEffect\">"
      << "<p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst>"
      << "<p:cmd type=\"call\" cmd=\"playFrom(0.0)\"><p:cBhvr>"
      << "<p:cTn id=\"" << id_bhvr << "\" dur=\"1\" fill=\"hold\"/>"
      << "<p:tgtEl><p:spTgt spid=\"" << shape_id << "\"/></p:tgtEl>"
      << "</p:cBhvr></p:cmd></p:childTnLst></p:cTn></p:par>";
}

Text effect_name_from_preset(Text category, uint32_t preset_id) noexcept {
    if (category == "mediacall") return "play";
    switch (preset_id) {
        case 1u:  return "appear";
        case 2u:  return "fly";
        case 6u:  return "grow_shrink";
        case 8u:  return "spin";
        case 10u: return "fade";
        case 22u: return "wipe";
        case 26u: return "pulse";
        case 53u: return "zoom";
        default:  return {};
    }
}

struct TimingSpan {
    std::size_t start{};
    std::size_t end{};
};

struct TimingAnchors {
    bool has_tm_root_children{};
    bool tm_root_children_self_closing{};
    std::size_t tm_root_children_start{};
    std::size_t tm_root_children_end{};
    std::size_t tm_root_close_start{};
    bool has_main_seq_children{};
    bool main_seq_children_self_closing{};
    std::size_t main_seq_children_start{};
    std::size_t main_seq_children_end{};
    bool has_main_seq{};
    std::size_t main_seq_close_start{};
};

static auto assign_blob(Environment& env, Blob& out, Text s) noexcept -> Expected<void> {
    auto b = env.blobs.intern(std::as_bytes(std::span{s.data(), s.size()}), Budget::staging);
    if (!b) return std::unexpected(b.error());
    out = std::move(*b);
    return {};
}

// Extract xmlns declarations from the root element opening tag so sliced fragments parse with exact namespaces.
static auto extract_root_xmlns_decls(Environment& env, Text slide_xml, Blob& out_decls, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, slide_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Text start_tag{};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            start_tag = ev->bytes;
            break;
        }
    }
    if (start_tag.empty()) return std::unexpected(InternalError::InvalidXml);
    Writer w(env);
    std::size_t pos = 0;
    while (pos < start_tag.size()) {
        auto found = start_tag.find("xmlns", pos);
        if (found == Text::npos) break;
        // Require attribute boundary before "xmlns".
        if (found > 0 && start_tag[found - 1] != ' ' && start_tag[found - 1] != '\t' &&
            start_tag[found - 1] != '\r' && start_tag[found - 1] != '\n') {
            pos = found + 5;
            continue;
        }
        std::size_t eq = found + 5;
        if (eq < start_tag.size() && start_tag[eq] == ':') {
            ++eq;
            while (eq < start_tag.size() && start_tag[eq] != '=' && start_tag[eq] != ' ' &&
                   start_tag[eq] != '\t' && start_tag[eq] != '\r' && start_tag[eq] != '\n' &&
                   start_tag[eq] != '>' && start_tag[eq] != '/') {
                ++eq;
            }
        }
        while (eq < start_tag.size() && (start_tag[eq] == ' ' || start_tag[eq] == '\t' ||
                                         start_tag[eq] == '\r' || start_tag[eq] == '\n')) {
            ++eq;
        }
        if (eq >= start_tag.size() || start_tag[eq] != '=') {
            pos = found + 5;
            continue;
        }
        ++eq;
        while (eq < start_tag.size() && (start_tag[eq] == ' ' || start_tag[eq] == '\t' ||
                                         start_tag[eq] == '\r' || start_tag[eq] == '\n')) {
            ++eq;
        }
        if (eq >= start_tag.size() || (start_tag[eq] != '"' && start_tag[eq] != '\'')) {
            pos = eq;
            continue;
        }
        const char quote = start_tag[eq++];
        const std::size_t close_q = start_tag.find(quote, eq);
        if (close_q == Text::npos) break;
        w << " " << start_tag.substr(found, close_q + 1 - found);
        pos = close_q + 1;
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    return assign_blob(env, out_decls, w.text());
}

static auto wrap_xml_fragment(Environment& env, Text ns_decls, Text fragment,
                              Blob& out_wrapped, std::size_t& out_prefix_len) noexcept -> Expected<void> {
    Writer w(env);
    w << "<_w" << ns_decls << ">";
    out_prefix_len = w.text().size();
    w << fragment << "</_w>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    return assign_blob(env, out_wrapped, w.text());
}

auto find_timing_anchors(Environment& env, Text ns_decls, Text timing_xml, TimingAnchors& out, Cancel cancel) noexcept -> Expected<void> {
    out = TimingAnchors{};
    Blob wrapped;
    std::size_t prefix_len = 0;
    if (auto r = wrap_xml_fragment(env, ns_decls, timing_xml, wrapped, prefix_len); !r)
        return std::unexpected(r.error());
    const Text wxml = wrapped.text();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    unsigned tm_root_depth = 0;
    unsigned main_seq_depth = 0;
    unsigned tm_child_depth = 0;
    unsigned main_child_depth = 0;
    bool in_tm_root = false;
    bool in_main_seq = false;
    bool in_tm_child = false;
    bool in_main_child = false;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t woff = static_cast<std::size_t>(ev->bytes.data() - wxml.data());
        if (woff < prefix_len || woff - prefix_len > timing_xml.size()) continue;
        const std::size_t off = woff - prefix_len;
        if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if (loc == "cTn") {
                const Text nt = ev->attr("nodeType");
                if (!in_tm_root && nt == "tmRoot") {
                    in_tm_root = true;
                    tm_root_depth = ev->depth;
                } else if (!in_main_seq && nt == "mainSeq") {
                    in_main_seq = true;
                    main_seq_depth = ev->depth;
                    out.has_main_seq = true;
                }
            } else if (loc == "childTnLst") {
                if (in_main_seq && ev->depth == main_seq_depth + 1 && !out.has_main_seq_children) {
                    std::size_t after_gt = 0;
                    bool sc = false;
                    if (!find_start_tag_end(timing_xml, off, after_gt, sc))
                        return std::unexpected(InternalError::InvalidXml);
                    out.has_main_seq_children = true;
                    out.main_seq_children_self_closing = sc;
                    out.main_seq_children_start = off;
                    out.main_seq_children_end = after_gt;
                    in_main_child = true;
                    main_child_depth = ev->depth;
                } else if (in_tm_root && ev->depth == tm_root_depth + 1 && !out.has_tm_root_children) {
                    std::size_t after_gt = 0;
                    bool sc = false;
                    if (!find_start_tag_end(timing_xml, off, after_gt, sc))
                        return std::unexpected(InternalError::InvalidXml);
                    out.has_tm_root_children = true;
                    out.tm_root_children_self_closing = sc;
                    out.tm_root_children_start = off;
                    out.tm_root_children_end = after_gt;
                    in_tm_child = true;
                    tm_child_depth = ev->depth;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if (in_main_child && loc == "childTnLst" && ev->depth == main_child_depth) {
                if (!out.main_seq_children_self_closing) out.main_seq_children_end = off;
                in_main_child = false;
            } else if (in_tm_child && loc == "childTnLst" && ev->depth == tm_child_depth) {
                if (!out.tm_root_children_self_closing) out.tm_root_children_end = off;
                in_tm_child = false;
            } else if (in_main_seq && loc == "cTn" && ev->depth == main_seq_depth) {
                out.main_seq_close_start = off;
                in_main_seq = false;
            } else if (in_tm_root && loc == "cTn" && ev->depth == tm_root_depth) {
                out.tm_root_close_start = off;
                in_tm_root = false;
            }
        }
    }
    return {};
}

static bool id_in_span(std::span<const uint32_t> ids, uint32_t v) noexcept {
    for (uint32_t x : ids) {
        if (x == v) return true;
    }
    return false;
}

static void add_unique_u32(Vec<uint32_t>& out, uint32_t v) noexcept {
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (out[i] == v) return;
    }
    (void)out.push(v);
}

static bool span_contains_only_empty_child_list(Environment& env, Text ns_decls, Text xml, Cancel cancel) noexcept {
    Blob wrapped;
    std::size_t prefix_len = 0;
    if (!wrap_xml_fragment(env, ns_decls, xml, wrapped, prefix_len)) return false;
    opc::XmlPull pull;
    if (!pull.open(env.memory, wrapped.text(), {.cancel = cancel})) return false;
    bool saw_child_list = false;
    unsigned child_list_depth = 0;
    bool in_child_list = false;
    bool has_child_elem = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_pres_ns(ev->ns()) && ev->local() == "childTnLst") {
                saw_child_list = true;
                in_child_list = true;
                child_list_depth = ev->depth;
            } else if (in_child_list && ev->depth > child_list_depth) {
                has_child_elem = true;
            }
        } else if (ev->kind == opc::Event::Kind::End && in_child_list && ev->depth == child_list_depth &&
                   is_pres_ns(ev->ns()) && ev->local() == "childTnLst") {
            in_child_list = false;
        }
    }
    return saw_child_list && !has_child_elem;
}

static bool bld_lst_is_empty(Environment& env, Text ns_decls, Text xml, Cancel cancel) noexcept {
    Blob wrapped;
    std::size_t prefix_len = 0;
    if (!wrap_xml_fragment(env, ns_decls, xml, wrapped, prefix_len)) return false;
    opc::XmlPull pull;
    if (!pull.open(env.memory, wrapped.text(), {.cancel = cancel})) return false;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->depth >= 3) return false;
    }
    return true;
}

static auto apply_sorted_removals(Environment& env, Text src, Vec<TimingSpan>& spans,
                                  Blob& out, Cancel cancel) noexcept -> Expected<void> {
    if (spans.size() == 0) {
        return assign_blob(env, out, src);
    }
    for (std::size_t i = 0; i < spans.size(); ++i) {
        for (std::size_t j = i + 1; j < spans.size(); ++j) {
            if (spans[j].start < spans[i].start ||
                (spans[j].start == spans[i].start && spans[j].end > spans[i].end)) {
                TimingSpan tmp = spans[i];
                spans[i] = spans[j];
                spans[j] = tmp;
            }
        }
    }
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (spans[i].start < cursor) {
            if (spans[i].end > cursor) cursor = spans[i].end;
            continue;
        }
        w << src.substr(cursor, spans[i].start - cursor);
        cursor = spans[i].end;
    }
    w << src.substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    return assign_blob(env, out, w.text());
}

static auto collapse_empty_timing_containers(Environment& env, Text ns_decls, Text timing_xml,
                                             Blob& out, bool& out_timing_empty,
                                             Cancel cancel) noexcept -> Expected<void> {
    Blob cur;
    if (auto r = assign_blob(env, cur, timing_xml); !r) return std::unexpected(r.error());

    // Iteratively drop wrapper <p:par> whose <p:childTnLst> became empty and empty <p:bldLst>.
    for (int pass = 0; pass < 32; ++pass) {
        const Text xml = cur.text();
        Blob wrapped;
        std::size_t prefix_len = 0;
        if (auto r = wrap_xml_fragment(env, ns_decls, xml, wrapped, prefix_len); !r)
            return std::unexpected(r.error());
        const Text wxml = wrapped.text();
        Vec<TimingSpan> drops(env.memory, Budget::staging);
        struct ParFrame { unsigned depth; std::size_t start; bool has_preset; bool has_child_list; bool child_nonempty; unsigned child_depth; bool in_child; };
        Vec<ParFrame> pars(env.memory, Budget::staging);
        bool in_bld = false;
        unsigned bld_depth = 0;
        std::size_t bld_start = 0;

        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, wxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            const std::size_t woff = static_cast<std::size_t>(ev->bytes.data() - wxml.data());
            if (woff < prefix_len || woff - prefix_len > xml.size()) continue;
            const std::size_t off = woff - prefix_len;
            if (ev->kind == opc::Event::Kind::Start) {
                for (std::size_t p = 0; p < pars.size(); ++p) {
                    if (pars[p].in_child && ev->depth > pars[p].child_depth) pars[p].child_nonempty = true;
                }
                if (is_pres_ns(ev->ns()) && ev->local() == "par") {
                    if (auto r = pars.push({ev->depth, off, false, false, false, 0, false}); !r)
                        return std::unexpected(r.error());
                } else if (is_pres_ns(ev->ns()) && ev->local() == "cTn" && pars.size() > 0 &&
                           ev->depth == pars[pars.size() - 1].depth + 1) {
                    if (!ev->attr("presetClass").empty() || ev->attr("nodeType") == "tmRoot") {
                        pars[pars.size() - 1].has_preset = true;
                    }
                } else if (is_pres_ns(ev->ns()) && ev->local() == "childTnLst" && pars.size() > 0 &&
                           ev->depth == pars[pars.size() - 1].depth + 2) {
                    pars[pars.size() - 1].has_child_list = true;
                    pars[pars.size() - 1].in_child = true;
                    pars[pars.size() - 1].child_depth = ev->depth;
                } else if (is_pres_ns(ev->ns()) && ev->local() == "bldLst" && ev->depth == 3) {
                    in_bld = true; bld_depth = ev->depth; bld_start = off;
                }
            } else if (ev->kind == opc::Event::Kind::End) {
                const std::size_t end_off = off + ev->bytes.size();
                if (pars.size() > 0 && is_pres_ns(ev->ns()) && ev->local() == "childTnLst" &&
                    pars[pars.size() - 1].in_child && ev->depth == pars[pars.size() - 1].child_depth) {
                    pars[pars.size() - 1].in_child = false;
                } else if (pars.size() > 0 && is_pres_ns(ev->ns()) && ev->local() == "par" &&
                           ev->depth == pars[pars.size() - 1].depth) {
                    const ParFrame pf = pars[pars.size() - 1];
                    pars.truncate(pars.size() - 1);
                    if (!pf.has_preset && pf.has_child_list && !pf.child_nonempty &&
                        span_contains_only_empty_child_list(env, ns_decls, xml.substr(pf.start, end_off - pf.start), cancel)) {
                        (void)drops.push({pf.start, end_off});
                    }
                } else if (in_bld && ev->depth == bld_depth && is_pres_ns(ev->ns()) && ev->local() == "bldLst") {
                    if (bld_lst_is_empty(env, ns_decls, xml.substr(bld_start, end_off - bld_start), cancel)) {
                        (void)drops.push({bld_start, end_off});
                    }
                    in_bld = false;
                }
            }
        }
        if (drops.size() == 0) break;
        Blob next;
        if (auto r = apply_sorted_removals(env, xml, drops, next, cancel); !r) return std::unexpected(r.error());
        cur = std::move(next);
    }

    // Check if any animation effect or media timing node remains inside <p:timing>.
    bool has_live = false;
    Blob wrapped_live;
    std::size_t live_prefix = 0;
    if (auto r = wrap_xml_fragment(env, ns_decls, cur.text(), wrapped_live, live_prefix); !r)
        return std::unexpected(r.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wrapped_live.text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if ((loc == "cTn" && !ev->attr("presetClass").empty()) || loc == "video" || loc == "audio") {
                has_live = true;
                break;
            }
        }
    }
    out_timing_empty = !has_live;
    out = std::move(cur);
    return {};
}

struct TimingPruneFilter {
    bool clear_all{};
    bool by_node_id{};
    uint32_t node_id{};
    std::span<const uint32_t> spids{};
};

static auto prune_timing_section(Environment& env, Text slide_xml, const SlideSectionSpans& sp,
                                 const TimingPruneFilter& filter, Blob& out_xml,
                                 uint32_t& out_removed_count, Cancel cancel) noexcept -> Expected<bool> {
    out_removed_count = 0;
    if (!sp.has_timing) return false;
    Blob ns_decls;
    if (auto r = extract_root_xmlns_decls(env, slide_xml, ns_decls, cancel); !r) return std::unexpected(r.error());
    if (filter.clear_all) {
        Text timing = slide_xml.substr(sp.timing_start, sp.timing_end - sp.timing_start);
        Blob wrapped;
        std::size_t prefix_len = 0;
        if (auto r = wrap_xml_fragment(env, ns_decls.text(), timing, wrapped, prefix_len); !r)
            return std::unexpected(r.error());
        uint32_t cnt = 0;
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, wrapped.text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns())) {
                const Text loc = ev->local();
                if ((loc == "cTn" && !ev->attr("presetClass").empty()) || loc == "video" || loc == "audio")
                    ++cnt;
            }
        }
        if (auto r = splice_xml(env, slide_xml, sp.timing_start, sp.timing_end, {}, out_xml, cancel); !r)
            return std::unexpected(r.error());
        out_removed_count = cnt;
        return true;
    }

    Text timing = slide_xml.substr(sp.timing_start, sp.timing_end - sp.timing_start);
    Blob wrapped;
    std::size_t prefix_len = 0;
    if (auto r = wrap_xml_fragment(env, ns_decls.text(), timing, wrapped, prefix_len); !r)
        return std::unexpected(r.error());
    const Text wtiming = wrapped.text();
    Vec<TimingSpan> drops(env.memory, Budget::staging);

    struct AnimPar { unsigned depth; std::size_t start; bool is_effect; uint32_t node_id; bool matched; };
    Vec<AnimPar> par_stack(env.memory, Budget::staging);
    bool in_media = false;
    unsigned media_depth = 0;
    std::size_t media_start = 0;
    uint32_t media_node_id = 0;
    bool media_matched = false;
    bool in_bld_p = false;
    unsigned bld_p_depth = 0;
    std::size_t bld_p_start = 0;
    bool bld_p_matched = false;

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wtiming, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t woff = static_cast<std::size_t>(ev->bytes.data() - wtiming.data());
        if (woff < prefix_len || woff - prefix_len > timing.size()) continue;
        const std::size_t off = woff - prefix_len;
        if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if (loc == "par") {
                if (auto r = par_stack.push({ev->depth, off, false, 0, false}); !r)
                    return std::unexpected(r.error());
            } else if (loc == "cTn") {
                uint32_t nid = 0;
                parse_u32(ev->attr("id"), nid);
                if (in_media && media_node_id == 0) {
                    media_node_id = nid;
                    if (filter.by_node_id && nid == filter.node_id) media_matched = true;
                } else if (par_stack.size() > 0 && ev->depth == par_stack[par_stack.size() - 1].depth + 1 &&
                           !ev->attr("presetClass").empty()) {
                    auto& pf = par_stack[par_stack.size() - 1];
                    pf.is_effect = true;
                    pf.node_id = nid;
                    if (filter.by_node_id && nid == filter.node_id) pf.matched = true;
                }
            } else if (!in_media && (loc == "video" || loc == "audio")) {
                in_media = true;
                media_depth = ev->depth;
                media_start = off;
                media_node_id = 0;
                media_matched = false;
            } else if (loc == "bldP") {
                in_bld_p = true;
                bld_p_depth = ev->depth;
                bld_p_start = off;
                bld_p_matched = false;
                uint32_t spid = 0;
                if (parse_u32(ev->attr("spid"), spid) && id_in_span(filter.spids, spid)) {
                    bld_p_matched = true;
                }
            } else if (loc == "spTgt") {
                uint32_t spid = 0;
                if (parse_u32(ev->attr("spid"), spid) && id_in_span(filter.spids, spid)) {
                    if (in_media) {
                        media_matched = true;
                    } else {
                        for (std::size_t k = par_stack.size(); k > 0; --k) {
                            if (par_stack[k - 1].is_effect) {
                                par_stack[k - 1].matched = true;
                                break;
                            }
                        }
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::End && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            const std::size_t end_off = off + ev->bytes.size();
            if (loc == "par" && par_stack.size() > 0 && ev->depth == par_stack[par_stack.size() - 1].depth) {
                const AnimPar pf = par_stack[par_stack.size() - 1];
                par_stack.truncate(par_stack.size() - 1);
                if (pf.is_effect && pf.matched) {
                    if (auto r = drops.push({pf.start, end_off}); !r) return std::unexpected(r.error());
                    ++out_removed_count;
                }
            } else if (in_media && ev->depth == media_depth && (loc == "video" || loc == "audio")) {
                if (media_matched) {
                    if (auto r = drops.push({media_start, end_off}); !r) return std::unexpected(r.error());
                    ++out_removed_count;
                }
                in_media = false;
            } else if (in_bld_p && ev->depth == bld_p_depth && loc == "bldP") {
                if (bld_p_matched) {
                    if (auto r = drops.push({bld_p_start, end_off}); !r) return std::unexpected(r.error());
                }
                in_bld_p = false;
            }
        }
    }

    if (drops.size() == 0) return false;
    Blob stripped;
    if (auto r = apply_sorted_removals(env, timing, drops, stripped, cancel); !r) return std::unexpected(r.error());
    Blob collapsed;
    bool timing_empty = false;
    if (auto r = collapse_empty_timing_containers(env, ns_decls.text(), stripped.text(), collapsed, timing_empty, cancel); !r)
        return std::unexpected(r.error());
    if (auto r = splice_xml(env, slide_xml, sp.timing_start, sp.timing_end,
                            timing_empty ? Text{} : collapsed.text(), out_xml, cancel); !r)
        return std::unexpected(r.error());
    return true;
}

} // namespace

auto insert_slide_media_timing_node(Environment& env, Text slide_xml,
                                    const DeckMediaTimingOptions& opt,
                                    Blob& out_xml, Cancel cancel) noexcept -> Expected<void> {
    SlideSectionSpans sp{};
    if (auto r = scan_slide_sections(env, slide_xml, sp, cancel); !r) return std::unexpected(r.error());

    auto write_media_el = [&](Writer& mw, uint32_t& nid) noexcept {
        const uint32_t media_ctn = nid++;
        const Text tag = opt.is_video ? Text{"video"} : Text{"audio"};
        mw << "<p:" << tag;
        if (opt.is_video && opt.full_screen) mw << " fullScrn=\"1\"";
        mw << "><p:cMediaNode vol=\"" << opt.volume_pct100k << "\"";
        if (opt.muted) mw << " mute=\"1\"";
        if (!opt.show_when_stopped) mw << " showWhenStopped=\"0\"";
        mw << "><p:cTn id=\"" << media_ctn << "\"";
        if (opt.loop) mw << " repeatCount=\"indefinite\"";
        mw << " fill=\"hold\"><p:stCondLst><p:cond delay=\"indefinite\"/></p:stCondLst></p:cTn>"
           << "<p:tgtEl><p:spTgt spid=\"" << opt.shape_id << "\"/></p:tgtEl>"
           << "</p:cMediaNode></p:" << tag << ">";
    };

    if (!sp.has_timing) {
        uint32_t nid = 3;
        Writer tw(env);
        tw << "<p:timing><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\">"
           << "<p:childTnLst><p:seq concurrent=\"1\" nextAc=\"seek\">"
           << "<p:cTn id=\"2\" dur=\"indefinite\" nodeType=\"mainSeq\"><p:childTnLst>";
        if (opt.auto_play) write_media_play_par(tw, nid, opt.shape_id);
        tw << "</p:childTnLst></p:cTn><p:prevCondLst><p:cond evt=\"onPrev\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:prevCondLst>"
           << "<p:nextCondLst><p:cond evt=\"onNext\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:nextCondLst>"
           << "</p:seq>";
        write_media_el(tw, nid);
        tw << "</p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>";
        if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t ins = sp.has_ext ? sp.ext_start : sp.sld_close_start;
        return splice_xml(env, slide_xml, ins, ins, tw.text(), out_xml, cancel);
    }

    Text timing = slide_xml.substr(sp.timing_start, sp.timing_end - sp.timing_start);
    Blob ns_decls;
    if (auto r = extract_root_xmlns_decls(env, slide_xml, ns_decls, cancel); !r) return std::unexpected(r.error());
    TimingAnchors anc{};
    if (auto r = find_timing_anchors(env, ns_decls.text(), timing, anc, cancel); !r) return std::unexpected(r.error());
    uint32_t nid = max_ctn_id(timing) + 1u;

    Blob cur;
    if (auto r = assign_blob(env, cur, slide_xml); !r) return std::unexpected(r.error());

    // Insert media element into tmRoot's childTnLst first (if later in buffer than mainSeq, offsets stay valid).
    struct EditOp { std::size_t s, e; Blob repl; };
    Vec<EditOp> edits(env.memory, Budget::staging);

    Writer mw(env);
    if (anc.has_tm_root_children) {
        if (anc.tm_root_children_self_closing) {
            mw << "<p:childTnLst>";
            write_media_el(mw, nid);
            mw << "</p:childTnLst>";
            if (!mw.good()) return std::unexpected(InternalError::BudgetExceeded);
            Blob rb;
            if (auto r = assign_blob(env, rb, mw.text()); !r) return std::unexpected(r.error());
            (void)edits.push({sp.timing_start + anc.tm_root_children_start, sp.timing_start + anc.tm_root_children_end, std::move(rb)});
        } else {
            write_media_el(mw, nid);
            if (!mw.good()) return std::unexpected(InternalError::BudgetExceeded);
            Blob rb;
            if (auto r = assign_blob(env, rb, mw.text()); !r) return std::unexpected(r.error());
            (void)edits.push({sp.timing_start + anc.tm_root_children_end, sp.timing_start + anc.tm_root_children_end, std::move(rb)});
        }
    } else if (anc.tm_root_close_start > 0) {
        mw << "<p:childTnLst>";
        write_media_el(mw, nid);
        mw << "</p:childTnLst>";
        if (!mw.good()) return std::unexpected(InternalError::BudgetExceeded);
        Blob rb;
        if (auto r = assign_blob(env, rb, mw.text()); !r) return std::unexpected(r.error());
        (void)edits.push({sp.timing_start + anc.tm_root_close_start, sp.timing_start + anc.tm_root_close_start, std::move(rb)});
    } else {
        return std::unexpected(InternalError::InvalidXml);
    }

    if (opt.auto_play && anc.has_main_seq_children) {
        Writer aw(env);
        if (anc.main_seq_children_self_closing) {
            aw << "<p:childTnLst>";
            write_media_play_par(aw, nid, opt.shape_id);
            aw << "</p:childTnLst>";
            if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
            Blob rb;
            if (auto r = assign_blob(env, rb, aw.text()); !r) return std::unexpected(r.error());
            (void)edits.push({sp.timing_start + anc.main_seq_children_start, sp.timing_start + anc.main_seq_children_end, std::move(rb)});
        } else {
            write_media_play_par(aw, nid, opt.shape_id);
            if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
            Blob rb;
            if (auto r = assign_blob(env, rb, aw.text()); !r) return std::unexpected(r.error());
            (void)edits.push({sp.timing_start + anc.main_seq_children_end, sp.timing_start + anc.main_seq_children_end, std::move(rb)});
        }
    }

    // Apply edits from end to start so earlier offsets remain valid.
    for (std::size_t i = 0; i < edits.size(); ++i) {
        for (std::size_t j = i + 1; j < edits.size(); ++j) {
            if (edits[j].s > edits[i].s) {
                EditOp tmp = std::move(edits[i]);
                edits[i] = std::move(edits[j]);
                edits[j] = std::move(tmp);
            }
        }
    }
    for (std::size_t i = 0; i < edits.size(); ++i) {
        Blob next;
        if (auto r = splice_xml(env, cur.text(), edits[i].s, edits[i].e, edits[i].repl.text(), next, cancel); !r)
            return std::unexpected(r.error());
        cur = std::move(next);
    }
    out_xml = std::move(cur);
    return {};
}

auto prune_slide_timing_for_shapes(Environment& env, Text slide_xml,
                                   std::span<const uint32_t> removed_ids,
                                   Blob& out_xml, uint32_t& out_removed_count,
                                   Cancel cancel) noexcept -> Expected<bool> {
    out_removed_count = 0;
    if (removed_ids.empty()) return false;
    SlideSectionSpans sp{};
    if (auto r = scan_slide_sections(env, slide_xml, sp, cancel); !r) return std::unexpected(r.error());
    if (!sp.has_timing) return false;
    TimingPruneFilter filter{};
    filter.spids = removed_ids;
    return prune_timing_section(env, slide_xml, sp, filter, out_xml, out_removed_count, cancel);
}

namespace {

struct AuthorRec {
    uint32_t id{};
    Text name{};
    Text initials{};
    uint32_t last_idx{};
    uint32_t clr_idx{};
};

struct CommentRec {
    uint32_t author_id{};
    uint32_t idx{};
    Text dt{};
    int64_t x{};
    int64_t y{};
    Text text{};
    Text parent_id{};
};

auto parse_authors_xml(Environment& env, SlabArena& arena, Text xml,
                       Vec<AuthorRec>& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns()) && ev->local() == "cmAuthor") {
            AuthorRec a{};
            parse_u32(ev->attr("id"), a.id);
            parse_u32(ev->attr("lastIdx"), a.last_idx);
            parse_u32(ev->attr("clrIdx"), a.clr_idx);
            auto nc = copy_text(arena, ev->attr("name"));
            auto ic = copy_text(arena, ev->attr("initials"));
            if (!nc || !ic) return std::unexpected(InternalError::BudgetExceeded);
            a.name = *nc; a.initials = *ic;
            if (auto p = out.push(a); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

auto parse_comments_xml(Environment& env, SlabArena& arena, Text xml,
                        Vec<CommentRec>& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_cm = false, in_text = false;
    CommentRec cur{};
    String tbuf(env.memory, Budget::staging);
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_pres_ns(ev->ns()) && ev->local() == "cm") {
                in_cm = true; cur = CommentRec{}; tbuf.clear();
                parse_u32(ev->attr("authorId"), cur.author_id);
                parse_u32(ev->attr("idx"), cur.idx);
                auto dc = copy_text(arena, ev->attr("dt"));
                if (!dc) return std::unexpected(dc.error());
                cur.dt = *dc;
            } else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "pos") {
                parse_i64(ev->attr("x"), cur.x);
                parse_i64(ev->attr("y"), cur.y);
            } else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "text") {
                in_text = true;
            } else if (in_cm && ev->local() == "threadingInfo") {
                Text pid = ev->attr("parentAuthorId");
                Text pidx = ev->attr("parentIdx");
                if (!pid.empty() && !pidx.empty()) {
                    auto jc = join_text3(arena, pid, ":", pidx);
                    if (jc) cur.parent_id = *jc;
                }
            }
        } else if (ev->kind == opc::Event::Kind::Text && in_text) {
            (void)pull.append_text(*ev, tbuf);
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_text && is_pres_ns(ev->ns()) && ev->local() == "text") in_text = false;
            else if (in_cm && is_pres_ns(ev->ns()) && ev->local() == "cm") {
                auto tc = copy_text(arena, tbuf.size() ? Text{tbuf.data(), tbuf.size()} : Text{});
                if (!tc) return std::unexpected(tc.error());
                cur.text = *tc;
                if (auto p = out.push(cur); !p) return std::unexpected(p.error());
                in_cm = false;
            }
        }
    }
    return {};
}

bool parse_comment_id_pair(Text cid, uint32_t& author_id, uint32_t& idx) noexcept {
    auto colon = cid.find(':');
    if (colon == Text::npos) return false;
    return parse_u32(cid.substr(0, colon), author_id) && parse_u32(cid.substr(colon + 1), idx);
}

} // namespace
} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

auto Document::manage_deck_slide_notes(HybridTxEngine* writer, Text slide_locator,
                                       uint8_t action, bool has_text, Text text,
                                       Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (slide_locator.empty() || action > 1u) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    Text notes_uri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);

    if (action == 1u) { // GET
        return (!notes_uri.empty() && parts_->find(notes_uri)) ? 1u : 0u;
    }

    if (!has_text) return std::unexpected(InternalError::InvalidArgument);

    DeckTextBodySpec tb{};
    tb.text = text;
    StagedOp staged(env);
    if (!notes_uri.empty() && parts_->find(notes_uri)) {
        auto nidx = parts_->find(notes_uri);
        auto nblob = parts_->items[*nidx].materialize(parts_->store, token);
        if (!nblob) return std::unexpected(nblob.error());
        SlideShapeTree ntree(env);
        if (auto r = parse_slide_shape_tree(env, arena, nblob->text(), ntree, token); !r)
            return std::unexpected(r.error());
        bool patched = false;
        for (std::size_t i = 0; i < ntree.nodes.size(); ++i) {
            const auto& n = ntree.nodes[i];
            if (n.local_tag == "sp" && n.has_ph && (n.ph_type == "body" || n.ph_type.empty())) {
                Writer tw(env);
                write_txbody_xml(tw, tb, false);
                if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
                Blob updated;
                if (n.has_txbody_span) {
                    if (auto r = splice_xml(env, nblob->text(), n.txbody_start, n.txbody_end, tw.text(), updated, token); !r)
                        return std::unexpected(r.error());
                } else {
                    if (auto r = splice_xml(env, nblob->text(), n.inner_end, n.inner_end, tw.text(), updated, token); !r)
                        return std::unexpected(r.error());
                }
                if (auto r = staged.stage_replace_blob(notes_uri, std::move(updated)); !r)
                    return std::unexpected(r.error());
                patched = true;
                break;
            }
        }
        if (!patched) return std::unexpected(InternalError::InvalidXml);
    } else {
        auto new_nuri = allocate_unique_uri(arena, parts_, "ppt/notesSlides/notesSlide", ".xml");
        if (!new_nuri) return std::unexpected(new_nuri.error());
        Writer nw(env);
        nw << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
           << R"(<p:notes xmlns:a=")" << kDrawNs << R"(" xmlns:r=")" << kRelNs << R"(" xmlns:p=")" << kPresNs << R"(">)"
           << R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
           << R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Slide Image Placeholder 1"/><p:cNvSpPr/><p:nvPr><p:ph type="sldImg"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp>)"
           << R"(<p:sp><p:nvSpPr><p:cNvPr id="3" name="Notes Placeholder 2"/><p:cNvSpPr/><p:nvPr><p:ph type="body" idx="1"/></p:nvPr></p:nvSpPr><p:spPr/>)";
        write_txbody_xml(nw, tb, false);
        nw << R"(</p:sp></p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:notes>)";
        if (!nw.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = staged.stage_add_xml(*new_nuri, kNotesSlideContentType, nw.text(), token); !r)
            return std::unexpected(r.error());

        // Bidirectional relationships: notesSlide -> slide, slide -> notesSlide.
        Vec<RelEntry> nrels(env.memory, Budget::staging);
        auto back_tgt = make_relative_target(arena, *new_nuri, slide_uri);
        if (!back_tgt) return std::unexpected(back_tgt.error());
        bool nrels_dirty = false;
        Text brid{};
        if (auto r = ensure_rel(arena, nrels, kSlideRelType, *back_tgt, slide_uri, false, brid, nrels_dirty); !r)
            return std::unexpected(r.error());
        if (auto r = staged.stage_upsert_rels(*new_nuri, nrels, token); !r) return std::unexpected(r.error());

        bool srels_dirty = false;
        auto fwd_tgt = make_relative_target(arena, slide_uri, *new_nuri);
        if (!fwd_tgt) return std::unexpected(fwd_tgt.error());
        Text frid{};
        if (auto r = ensure_rel(arena, srels, kNotesSlideRelType, *fwd_tgt, *new_nuri, false, frid, srels_dirty); !r)
            return std::unexpected(r.error());
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());

        ContentTypes ct(env);
        if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
        auto ctd = ct.set_override(arena, *new_nuri, kNotesSlideContentType);
        if (!ctd) return std::unexpected(ctd.error());
        if (*ctd) {
            Blob cb;
            if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
            if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r)
                return std::unexpected(r.error());
        }
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::set_deck_transition(HybridTxEngine* writer, const DeckSetTransitionSpec& spec,
                                    Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || !is_supported_transition(spec.kind))
        return std::unexpected(InternalError::InvalidArgument);

    Text spd = normalize_transition_speed(spec.speed);
    if (!spec.speed.empty() && spd.empty()) return std::unexpected(InternalError::InvalidArgument);
    Text dir = normalize_transition_dir(spec.direction);
    if (!spec.direction.empty() && dir.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    SlideSectionSpans sp{};
    if (auto r = scan_slide_sections(env, sblob->text(), sp, token); !r) return std::unexpected(r.error());

    Writer tw(env);
    if (!eq_ascii(spec.kind, "none")) {
        tw << "<p:transition";
        if (!spd.empty()) tw << " spd=\"" << spd << "\"";
        if (spec.has_duration_ms) {
            tw << " xmlns:p14=\"" << kP14Ns << "\" p14:dur=\"" << spec.duration_ms << "\"";
        }
        tw << "><p:";
        char lower_buf[32]{};
        const std::size_t kn = std::min<std::size_t>(spec.kind.size(), sizeof(lower_buf));
        for (std::size_t i = 0; i < kn; ++i) lower_buf[i] = ascii_lower(spec.kind[i]);
        tw << Text{lower_buf, kn};
        if (!dir.empty() && (eq_ascii(spec.kind, "wipe") || eq_ascii(spec.kind, "push") ||
                             eq_ascii(spec.kind, "cover") || eq_ascii(spec.kind, "uncover") ||
                             eq_ascii(spec.kind, "strips"))) {
            tw << " dir=\"" << dir << "\"";
        }
        tw << "/></p:transition>";
    }
    if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (sp.has_transition) {
        if (auto r = splice_xml(env, sblob->text(), sp.trans_start, sp.trans_end, tw.text(), updated, token); !r)
            return std::unexpected(r.error());
    } else if (!eq_ascii(spec.kind, "none")) {
        const std::size_t ins = sp.has_timing ? sp.timing_start : (sp.has_ext ? sp.ext_start : sp.sld_close_start);
        if (auto r = splice_xml(env, sblob->text(), ins, ins, tw.text(), updated, token); !r)
            return std::unexpected(r.error());
    } else {
        updated = std::move(*sblob);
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

auto Document::add_deck_animation(HybridTxEngine* writer, const DeckAddAnimationSpec& spec,
                                   Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.shape_locator.empty())
        return std::unexpected(InternalError::InvalidArgument);

    Text cat = spec.category.empty() ? Text{"entr"}
             : eq_ascii(spec.category, "entrance") || eq_ascii(spec.category, "entr") ? Text{"entr"}
             : eq_ascii(spec.category, "exit") ? Text{"exit"}
             : eq_ascii(spec.category, "emphasis") || eq_ascii(spec.category, "emph") ? Text{"emph"}
             : Text{};
    if (cat.empty()) return std::unexpected(InternalError::InvalidArgument);

    Text eff = spec.effect.empty() ? Text{"fade"} : spec.effect;
    uint32_t preset_id = eq_ascii(eff, "appear") ? 1u
                       : eq_ascii(eff, "fade") ? 10u
                       : eq_ascii(eff, "wipe") ? 22u
                       : eq_ascii(eff, "zoom") ? 53u
                       : eq_ascii(eff, "fly") ? 2u
                       : eq_ascii(eff, "pulse") ? 26u
                       : eq_ascii(eff, "spin") ? 8u
                       : eq_ascii(eff, "grow_shrink") ? 6u
                       : 0u;
    if (preset_id == 0u) return std::unexpected(InternalError::InvalidArgument);

    Text nt = spec.trigger.empty() || eq_ascii(spec.trigger, "on_click") ? Text{"clickEffect"}
            : eq_ascii(spec.trigger, "with_previous") ? Text{"withEffect"}
            : eq_ascii(spec.trigger, "after_previous") ? Text{"afterEffect"}
            : Text{};
    if (nt.empty()) return std::unexpected(InternalError::InvalidArgument);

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
    const uint32_t shape_id = tree.nodes[static_cast<std::size_t>(node_idx)].shape_id;

    SlideSectionSpans sp{};
    if (auto r = scan_slide_sections(env, sblob.text(), sp, token); !r) return std::unexpected(r.error());
    const uint32_t dur = spec.has_duration_ms ? spec.duration_ms : 500u;

    Blob updated;
    if (!sp.has_timing) {
        uint32_t nid = 3;
        Writer tw(env);
        tw << "<p:timing><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\">"
           << "<p:childTnLst><p:seq concurrent=\"1\" nextAc=\"seek\">"
           << "<p:cTn id=\"2\" dur=\"indefinite\" nodeType=\"mainSeq\"><p:childTnLst>";
        write_anim_effect_par(tw, nid, shape_id, cat, preset_id, nt, dur);
        tw << "</p:childTnLst></p:cTn><p:prevCondLst><p:cond evt=\"onPrev\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:prevCondLst>"
           << "<p:nextCondLst><p:cond evt=\"onNext\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:nextCondLst>"
           << "</p:seq></p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>";
        if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t ins = sp.has_ext ? sp.ext_start : sp.sld_close_start;
        if (auto r = splice_xml(env, sblob.text(), ins, ins, tw.text(), updated, token); !r)
            return std::unexpected(r.error());
    } else {
        Text timing = sblob.text().substr(sp.timing_start, sp.timing_end - sp.timing_start);
        Blob ns_decls;
        if (auto r = extract_root_xmlns_decls(env, sblob.text(), ns_decls, token); !r) return std::unexpected(r.error());
        TimingAnchors anc{};
        if (auto r = find_timing_anchors(env, ns_decls.text(), timing, anc, token); !r) return std::unexpected(r.error());
        uint32_t nid = max_ctn_id(timing) + 1u;
        Writer aw(env);
        if (anc.has_main_seq_children) {
            if (anc.main_seq_children_self_closing) {
                aw << "<p:childTnLst>";
                write_anim_effect_par(aw, nid, shape_id, cat, preset_id, nt, dur);
                aw << "</p:childTnLst>";
                if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
                if (auto r = splice_xml(env, sblob.text(),
                                        sp.timing_start + anc.main_seq_children_start,
                                        sp.timing_start + anc.main_seq_children_end,
                                        aw.text(), updated, token); !r)
                    return std::unexpected(r.error());
            } else {
                write_anim_effect_par(aw, nid, shape_id, cat, preset_id, nt, dur);
                if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
                const std::size_t ins = sp.timing_start + anc.main_seq_children_end;
                if (auto r = splice_xml(env, sblob.text(), ins, ins, aw.text(), updated, token); !r)
                    return std::unexpected(r.error());
            }
        } else if (anc.has_main_seq && anc.main_seq_close_start > 0) {
            aw << "<p:childTnLst>";
            write_anim_effect_par(aw, nid, shape_id, cat, preset_id, nt, dur);
            aw << "</p:childTnLst>";
            if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
            const std::size_t ins = sp.timing_start + anc.main_seq_close_start;
            if (auto r = splice_xml(env, sblob.text(), ins, ins, aw.text(), updated, token); !r)
                return std::unexpected(r.error());
        } else {
            return std::unexpected(InternalError::InvalidXml);
        }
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

auto Document::inspect_deck_animations(Text slide_locator, Text shape_locator,
                                         DeckAnimationsInspectResult& out,
                                         Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (slide_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    SlideShapeTree tree(env);
    if (auto r = parse_slide_shape_tree(env, arena, sblob->text(), tree, token); !r) return std::unexpected(r.error());

    bool filter_shape = false;
    uint32_t filter_spid = 0;
    if (!shape_locator.empty()) {
        int32_t node_idx = -1;
        uint32_t dummy_idx = 0;
        Text dummy_uri{};
        Blob dummy_blob;
        SlideShapeTree dummy_tree(env);
        auto resolved = resolve_slide_and_shape(env, arena, parts_, info, slide_locator, shape_locator,
                                                dummy_idx, dummy_uri, dummy_blob, dummy_tree, node_idx, token);
        if (resolved) {
            filter_shape = true;
            filter_spid = dummy_tree.nodes[static_cast<std::size_t>(node_idx)].shape_id;
        } else {
            uint32_t raw_id = 0;
            if (parse_u32(shape_locator, raw_id) && raw_id > 0) {
                filter_shape = true;
                filter_spid = raw_id;
            } else {
                return std::unexpected(resolved.error());
            }
        }
    }

    out.slide_index = slide_idx;
    out.slide_id = info.slides[slide_idx].id;
    auto su = copy_text(out.strings, slide_uri);
    if (!su) return std::unexpected(su.error());
    out.slide_uri = *su;

    SlideSectionSpans sp{};
    if (auto r = scan_slide_sections(env, sblob->text(), sp, token); !r) return std::unexpected(r.error());
    Blob ns_decls;
    if (sp.has_transition || sp.has_timing) {
        if (auto r = extract_root_xmlns_decls(env, sblob->text(), ns_decls, token); !r) return std::unexpected(r.error());
    }

    if (sp.has_transition) {
        Text trans = sblob->text().substr(sp.trans_start, sp.trans_end - sp.trans_start);
        Blob wtrans;
        std::size_t trans_prefix = 0;
        if (auto r = wrap_xml_fragment(env, ns_decls.text(), trans, wtrans, trans_prefix); !r)
            return std::unexpected(r.error());
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, wtrans.text(), {.cancel = token}); !r) return std::unexpected(r.error());
        out.transition.present = true;
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind != opc::Event::Kind::Start) continue;
            if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "transition") {
                auto spd = copy_text(out.strings, ev->attr("spd"));
                if (!spd) return std::unexpected(spd.error());
                out.transition.speed = *spd;
                Text ac = ev->attr("advClick");
                if (!ac.empty()) {
                    out.transition.has_advance_on_click = true;
                    out.transition.advance_on_click = (ac == "1" || eq_ascii(ac, "true"));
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
                if (!out.transition.has_duration_ms) {
                    uint32_t am = 0;
                    if (parse_u32(ev->attr("advTm"), am)) {
                        out.transition.has_duration_ms = true;
                        out.transition.duration_ms = am;
                    }
                }
            } else if (ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() != "sndAc" && ev->local() != "extLst") {
                auto kd = copy_text(out.strings, ev->local());
                auto dr = copy_text(out.strings, ev->attr("dir"));
                if (!kd || !dr) return std::unexpected(InternalError::BudgetExceeded);
                out.transition.kind = *kd;
                out.transition.direction = *dr;
            }
        }
    }

    if (!sp.has_timing) return {};
    out.has_timing = true;

    Text timing = sblob->text().substr(sp.timing_start, sp.timing_end - sp.timing_start);
    Blob wtiming;
    std::size_t timing_prefix = 0;
    if (auto r = wrap_xml_fragment(env, ns_decls.text(), timing, wtiming, timing_prefix); !r)
        return std::unexpected(r.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wtiming.text(), {.cancel = token}); !r) return std::unexpected(r.error());

    bool in_media = false;
    unsigned media_depth = 0;
    DeckMediaTimingInspectEntry cur_media{};
    struct ActiveAnim { unsigned depth; DeckAnimationInspectEntry info; bool pushed; };
    Vec<ActiveAnim> anim_stack(env.memory, Budget::staging);

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if (!in_media && (loc == "video" || loc == "audio")) {
                in_media = true;
                media_depth = ev->depth;
                cur_media = DeckMediaTimingInspectEntry{};
                cur_media.media_kind = (loc == "video") ? Text{"video"} : Text{"audio"};
                cur_media.full_screen = (ev->attr("fullScrn") == "1" || eq_ascii(ev->attr("fullScrn"), "true"));
            } else if (in_media && loc == "cMediaNode") {
                int32_t vol = 80000;
                if (parse_i32(ev->attr("vol"), vol)) cur_media.volume_pct100k = vol;
                cur_media.muted = (ev->attr("mute") == "1" || eq_ascii(ev->attr("mute"), "true"));
                Text sws = ev->attr("showWhenStopped");
                cur_media.show_when_stopped = sws.empty() ? true : !(sws == "0" || eq_ascii(sws, "false"));
            } else if (in_media && loc == "cTn") {
                uint32_t nid = 0;
                if (parse_u32(ev->attr("id"), nid) && cur_media.node_id == 0) cur_media.node_id = nid;
                if (eq_ascii(ev->attr("repeatCount"), "indefinite")) cur_media.loop = true;
            } else if (!in_media && loc == "cTn") {
                Text pc = ev->attr("presetClass");
                if (!pc.empty()) {
                    DeckAnimationInspectEntry a{};
                    parse_u32(ev->attr("id"), a.node_id);
                    parse_u32(ev->attr("presetID"), a.preset_id);
                    auto cc = copy_text(out.strings, pc);
                    Text nt = ev->attr("nodeType");
                    auto tc = copy_text(out.strings, nt.empty() ? Text{"clickEffect"} : nt);
                    if (!cc || !tc) return std::unexpected(InternalError::BudgetExceeded);
                    a.category = *cc;
                    a.effect = effect_name_from_preset(a.category, a.preset_id);
                    a.trigger = *tc;
                    uint32_t dur = 0;
                    if (parse_u32(ev->attr("dur"), dur)) { a.has_duration_ms = true; a.duration_ms = dur; }
                    if (auto p = anim_stack.push({ev->depth, a, false}); !p) return std::unexpected(p.error());
                } else if (anim_stack.size() > 0 && !anim_stack[anim_stack.size() - 1].info.has_duration_ms) {
                    uint32_t dur = 0;
                    if (parse_u32(ev->attr("dur"), dur)) {
                        anim_stack[anim_stack.size() - 1].info.has_duration_ms = true;
                        anim_stack[anim_stack.size() - 1].info.duration_ms = dur;
                    }
                }
            } else if (loc == "spTgt") {
                uint32_t spid = 0;
                parse_u32(ev->attr("spid"), spid);
                const bool exists = (spid > 0 && tree.find_by_id(spid) >= 0);
                if (spid > 0 && !exists) add_unique_u32(out.dangling_spids, spid);
                if (in_media) {
                    cur_media.shape_id = spid;
                    cur_media.shape_exists = exists;
                } else if (anim_stack.size() > 0) {
                    auto& top = anim_stack[anim_stack.size() - 1];
                    top.info.shape_id = spid;
                    top.info.shape_exists = exists;
                    if (!top.pushed && (!filter_shape || spid == filter_spid)) {
                        if (auto p = out.animations.push(top.info); !p) return std::unexpected(p.error());
                        top.pushed = true;
                    }
                }
            } else if (loc == "bldP") {
                uint32_t spid = 0;
                if (parse_u32(ev->attr("spid"), spid) && spid > 0 && tree.find_by_id(spid) < 0) {
                    add_unique_u32(out.dangling_spids, spid);
                }
            }
        } else if (ev->kind == opc::Event::Kind::End && is_pres_ns(ev->ns())) {
            const Text loc = ev->local();
            if (in_media && ev->depth == media_depth && (loc == "video" || loc == "audio")) {
                if (!filter_shape || cur_media.shape_id == filter_spid) {
                    if (auto p = out.media_nodes.push(cur_media); !p) return std::unexpected(p.error());
                }
                in_media = false;
            } else if (loc == "cTn" && anim_stack.size() > 0 && ev->depth == anim_stack[anim_stack.size() - 1].depth) {
                anim_stack.truncate(anim_stack.size() - 1);
            }
        }
    }
    return {};
}

auto Document::remove_deck_animation(HybridTxEngine* writer, const DeckRemoveAnimationSpec& spec,
                                     Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!spec.has_shape_locator && !spec.has_node_id && !spec.clear_all && !spec.remove_transition)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    uint32_t target_spid = 0;
    Vec<uint32_t> target_spids(env.memory, Budget::staging);
    if (spec.has_shape_locator) {
        if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
        int32_t node_idx = -1;
        uint32_t dummy_idx = 0;
        Text dummy_uri{};
        Blob dummy_blob;
        SlideShapeTree tree(env);
        auto resolved = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                                dummy_idx, dummy_uri, dummy_blob, tree, node_idx, token);
        if (resolved) {
            target_spid = tree.nodes[static_cast<std::size_t>(node_idx)].shape_id;
        } else {
            uint32_t raw_id = 0;
            if (parse_u32(spec.shape_locator, raw_id) && raw_id > 0) target_spid = raw_id;
            else return std::unexpected(resolved.error());
        }
        if (auto p = target_spids.push(target_spid); !p) return std::unexpected(p.error());
    }

    Blob cur;
    if (auto r = assign_blob(env, cur, sblob->text()); !r) return std::unexpected(r.error());

    bool dirty = false;
    uint32_t total_removed = 0;
    uint32_t timing_removed = 0;

    if (spec.clear_all || spec.has_node_id || spec.has_shape_locator) {
        SlideSectionSpans sp{};
        if (auto r = scan_slide_sections(env, cur.text(), sp, token); !r) return std::unexpected(r.error());
        if (sp.has_timing) {
            TimingPruneFilter filter{};
            filter.clear_all = spec.clear_all;
            filter.by_node_id = spec.has_node_id;
            filter.node_id = spec.node_id;
            if (target_spids.size() > 0) filter.spids = {target_spids.data(), target_spids.size()};
            Blob next;
            auto changed = prune_timing_section(env, cur.text(), sp, filter, next, timing_removed, token);
            if (!changed) return std::unexpected(changed.error());
            if (*changed) {
                cur = std::move(next);
                dirty = true;
                total_removed += timing_removed;
            }
        }
    }

    if ((spec.has_node_id || spec.has_shape_locator) && !spec.clear_all && !spec.remove_transition &&
        timing_removed == 0) {
        return std::unexpected(InternalError::Stale);
    }

    if (spec.remove_transition) {
        SlideSectionSpans sp{};
        if (auto r = scan_slide_sections(env, cur.text(), sp, token); !r) return std::unexpected(r.error());
        if (sp.has_transition) {
            Blob next;
            if (auto r = splice_xml(env, cur.text(), sp.trans_start, sp.trans_end, {}, next, token); !r)
                return std::unexpected(r.error());
            cur = std::move(next);
            dirty = true;
            ++total_removed;
        }
    }

    if (!dirty) return 0u;

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(cur)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return total_removed;
}

auto Document::manage_deck_comments(HybridTxEngine* writer, const DeckManageCommentsSpec& spec,
                                    Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.action > 3u)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    Text comments_uri = find_rel_target_by_suffix(srels, kCommentsRelSuffix);
    Text authors_uri = find_rel_target_by_suffix(info.rels, kCommentAuthorsRelSuffix);

    Vec<AuthorRec> authors(env.memory, Budget::staging);
    if (!authors_uri.empty()) {
        if (auto aidx = parts_->find(authors_uri)) {
            auto ablob = parts_->items[*aidx].materialize(parts_->store, token);
            if (!ablob) return std::unexpected(ablob.error());
            if (auto r = parse_authors_xml(env, arena, ablob->text(), authors, token); !r)
                return std::unexpected(r.error());
        }
    }

    Vec<CommentRec> comments(env.memory, Budget::staging);
    if (!comments_uri.empty()) {
        if (auto cidx = parts_->find(comments_uri)) {
            auto cblob = parts_->items[*cidx].materialize(parts_->store, token);
            if (!cblob) return std::unexpected(cblob.error());
            if (auto r = parse_comments_xml(env, arena, cblob->text(), comments, token); !r)
                return std::unexpected(r.error());
        }
    }

    if (spec.action == 2u) { // LIST
        return static_cast<uint32_t>(comments.size());
    }

    if (spec.action == 3u) { // DELETE
        uint32_t aid = 0, cidx = 0;
        if (!parse_comment_id_pair(spec.comment_id, aid, cidx))
            return std::unexpected(InternalError::InvalidArgument);
        bool found = false;
        for (std::size_t i = 0; i < comments.size(); ++i) {
            if (comments[i].author_id == aid && comments[i].idx == cidx) {
                for (std::size_t j = i + 1; j < comments.size(); ++j) comments[j - 1] = comments[j];
                comments.truncate(comments.size() - 1);
                found = true;
                break;
            }
        }
        if (!found) return std::unexpected(InternalError::Stale);
    } else { // ADD (0) or REPLY (1)
        if (spec.text.empty()) return std::unexpected(InternalError::InvalidArgument);
        if (spec.action == 1u) {
            uint32_t paid = 0, pidx = 0;
            if (!parse_comment_id_pair(spec.parent_comment_id, paid, pidx))
                return std::unexpected(InternalError::InvalidArgument);
            bool parent_found = false;
            for (std::size_t i = 0; i < comments.size(); ++i) {
                if (comments[i].author_id == paid && comments[i].idx == pidx) { parent_found = true; break; }
            }
            if (!parent_found) return std::unexpected(InternalError::Stale);
        }
        Text aname = spec.author.empty() ? Text{"Reviewer"} : spec.author;
        Text ainit = spec.initials.empty() ? Text{"R"} : spec.initials;
        int32_t a_slot = -1;
        uint32_t max_aid = 0;
        for (std::size_t i = 0; i < authors.size(); ++i) {
            if (authors[i].id > max_aid) max_aid = authors[i].id;
            if (eq_ascii(authors[i].name, aname)) { a_slot = static_cast<int32_t>(i); break; }
        }
        if (a_slot < 0) {
            AuthorRec na{};
            na.id = max_aid + 1u;
            na.name = aname;
            na.initials = ainit;
            na.last_idx = 0;
            na.clr_idx = static_cast<uint32_t>(authors.size());
            a_slot = static_cast<int32_t>(authors.size());
            if (auto p = authors.push(na); !p) return std::unexpected(p.error());
        }
        auto& author = authors[static_cast<std::size_t>(a_slot)];
        uint32_t next_idx = author.last_idx + 1u;
        for (std::size_t i = 0; i < comments.size(); ++i) {
            if (comments[i].author_id == author.id && comments[i].idx >= next_idx)
                next_idx = comments[i].idx + 1u;
        }
        author.last_idx = next_idx;

        CommentRec nc{};
        nc.author_id = author.id;
        nc.idx = next_idx;
        nc.dt = spec.timestamp_utc.empty() ? Text{"2026-12-23T00:00:00.000"} : spec.timestamp_utc;
        nc.x = spec.has_x ? static_cast<int64_t>(spec.x) : 1000;
        nc.y = spec.has_y ? static_cast<int64_t>(spec.y) : 1000;
        nc.text = spec.text;
        if (spec.action == 1u) nc.parent_id = spec.parent_comment_id;
        if (auto p = comments.push(nc); !p) return std::unexpected(p.error());
    }

    StagedOp staged(env);
    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
    bool ct_dirty = false;

    // Persist commentAuthors.xml (if adding/replying).
    if (spec.action != 3u) {
        bool new_authors_part = authors_uri.empty();
        if (new_authors_part) authors_uri = "ppt/commentAuthors.xml";
        Writer aw(env);
        aw << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
           << R"(<p:cmAuthorLst xmlns:p=")" << kPresNs << R"(">)";
        for (std::size_t i = 0; i < authors.size(); ++i) {
            const auto& a = authors[i];
            aw << "<p:cmAuthor id=\"" << a.id << "\" name=\"";
            aw.escape(a.name);
            aw << "\" initials=\"";
            aw.escape(a.initials);
            aw << "\" lastIdx=\"" << a.last_idx << "\" clrIdx=\"" << a.clr_idx << "\"/>";
        }
        aw << "</p:cmAuthorLst>";
        if (!aw.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = staged.stage_add_xml(authors_uri, kCommentAuthorsContentType, aw.text(), token); !r)
            return std::unexpected(r.error());
        if (new_authors_part) {
            auto atgt = make_relative_target(arena, info.uri, authors_uri);
            if (!atgt) return std::unexpected(atgt.error());
            Vec<RelEntry> prels(env.memory, Budget::staging);
            if (auto r = copy_rels(info.rels, prels); !r) return std::unexpected(r.error());
            bool prels_dirty = false;
            Text arid{};
            if (auto r = ensure_rel(arena, prels, kCommentAuthorsRelType, *atgt, authors_uri, false, arid, prels_dirty); !r)
                return std::unexpected(r.error());
            if (prels_dirty) {
                if (auto r = staged.stage_upsert_rels(info.uri, prels, token); !r) return std::unexpected(r.error());
            }
            auto d = ct.set_override(arena, authors_uri, kCommentAuthorsContentType);
            if (!d) return std::unexpected(d.error());
            if (*d) ct_dirty = true;
        }
    }

    // Persist comments/commentN.xml.
    bool new_cm_part = comments_uri.empty();
    if (new_cm_part) {
        auto cu = allocate_unique_uri(arena, parts_, "ppt/comments/comment", ".xml");
        if (!cu) return std::unexpected(cu.error());
        comments_uri = *cu;
    }
    Writer cw(env);
    cw << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
       << R"(<p:cmLst xmlns:p=")" << kPresNs << R"(">)";
    for (std::size_t i = 0; i < comments.size(); ++i) {
        const auto& c = comments[i];
        cw << "<p:cm authorId=\"" << c.author_id << "\" dt=\"";
        cw.escape(c.dt);
        cw << "\" idx=\"" << c.idx << "\"><p:pos x=\"" << c.x << "\" y=\"" << c.y << "\"/><p:text>";
        cw.escape(c.text);
        cw << "</p:text>";
        if (!c.parent_id.empty()) {
            uint32_t paid = 0, pidx = 0;
            if (parse_comment_id_pair(c.parent_id, paid, pidx)) {
                cw << "<p:extLst><p:ext uri=\"{6950B6BB-4D7E-4D15-99C4-2625E6DFAA36}\">"
                   << "<p15:threadingInfo xmlns:p15=\"" << kP15Ns
                   << "\" parentAuthorId=\"" << paid << "\" parentIdx=\"" << pidx << "\"/></p:ext></p:extLst>";
            }
        }
        cw << "</p:cm>";
    }
    cw << "</p:cmLst>";
    if (!cw.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto r = staged.stage_add_xml(comments_uri, kCommentsContentType, cw.text(), token); !r)
        return std::unexpected(r.error());
    if (new_cm_part) {
        auto ctgt = make_relative_target(arena, slide_uri, comments_uri);
        if (!ctgt) return std::unexpected(ctgt.error());
        bool srels_dirty = false;
        Text crid{};
        if (auto r = ensure_rel(arena, srels, kCommentsRelType, *ctgt, comments_uri, false, crid, srels_dirty); !r)
            return std::unexpected(r.error());
        if (srels_dirty) {
            if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
        }
        auto d = ct.set_override(arena, comments_uri, kCommentsContentType);
        if (!d) return std::unexpected(d.error());
        if (*d) ct_dirty = true;
    }
    if (ct_dirty) {
        Blob cb;
        if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return static_cast<uint32_t>(comments.size());
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
