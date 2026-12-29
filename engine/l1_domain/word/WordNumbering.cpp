/**
 * @file WordNumbering.cpp
 * @brief Inspect Word numbering and update paragraph list assignments.
 */

#include "StyleResolution.hpp"

namespace ox {

// ===========================================================================
// 3) word.styles.inspect_numbering
// ===========================================================================

auto Document::inspect_word_numbering(Text block_id, bool has_offset, uint32_t offset, bool has_limit,
                                      uint32_t limit, bool include_definitions, bool include_paragraphs,
                                      WordInspectNumberingResult& out) const noexcept -> Expected<void> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    auto doc_uri = resolve_word_document_uri(*this, out.arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());

    StyleSheetData ss(env);
    auto styles_uri = resolve_word_rel_target(*this, out.arena, *doc_uri, kStylesRelType, "styles.xml", cancel);
    if (styles_uri) {
        if (auto sb = part(*styles_uri, cancel); sb) {
            if (auto r = parse_styles_part(env, sb->text(), out.arena, ss, cancel); !r) return r;
        }
    }

    NumberingData num_data(env);
    auto num_uri = resolve_word_rel_target(*this, out.arena, *doc_uri, kNumberingRelType, "numbering.xml", cancel);
    if (num_uri) {
        if (auto nb = part(*num_uri, cancel); nb) {
            if (auto r = parse_numbering_part(env, nb->text(), out.arena, num_data, cancel); !r) return r;
        }
    }

    if (include_definitions) {
        for (std::size_t i = 0; i < num_data.nums.size(); ++i) {
            const auto& n = num_data.nums[i];
            WordNumberingDefInfo def{};
            def.num_id = n.num_id;
            def.abstract_num_id = n.abstract_num_id;
            def.first_level = static_cast<uint32_t>(out.levels.size());
            uint32_t cnt = 0;
            for (std::size_t j = 0; j < num_data.levels.size(); ++j) {
                if (num_data.levels[j].abstract_num_id == n.abstract_num_id) {
                    const auto* ov = num_data.find_override(n.num_id, num_data.levels[j].ilvl);
                    const ParsedAbstractLvl& effective_level = ov && ov->has_level ? ov->level : num_data.levels[j];
                    WordNumberingLevelInfo lv{};
                    lv.ilvl = num_data.levels[j].ilvl;
                    lv.start = effective_level.start;
                    uint32_t ov_start = 0;
                    if (num_data.find_start_override(n.num_id, lv.ilvl, ov_start)) {
                        lv.start = ov_start;
                    }
                    lv.format = effective_level.format;
                    lv.text = effective_level.text;
                    if (!out.levels.push(lv)) return std::unexpected(InternalError::BudgetExceeded);
                    ++cnt;
                }
            }
            def.level_count = cnt;
            if (!out.definitions.push(def)) return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    if (auto r = scan_body_paragraphs(env, doc_blob->text(), out.arena, paras, body_end, cancel); !r) return r;

    bool has_filter = !block_id.empty();
    uint32_t filter_idx = 0;
    if (has_filter) {
        auto idx = resolve_para_index(paras, block_id);
        if (!idx) return std::unexpected(idx.error());
        filter_idx = *idx;
    }

    uint32_t total_numbered = 0;
    uint32_t emitted = 0;
    const uint32_t start_off = has_offset ? offset : 0u;
    const uint32_t max_lim = has_limit ? limit : UINT32_MAX;

    for (std::size_t i = 0; i < paras.size(); ++i) {
        const auto& p = paras[i];
        bool suppressed = false;
        uint32_t eff_num = 0;
        uint32_t eff_ilvl = 0;
        if (!p.p_style.empty()) {
            const ParsedStyleDef* chain[kMaxStyleChainDepth]{};
            uint32_t cnt = 0;
            bool cyc = false;
            bool trunc = false;
            collect_style_chain(ss, p.p_style, chain, cnt, cyc, trunc);
            for (uint32_t c = 0; c < cnt; ++c) {
                if (chain[c]->has_num_id) {
                    eff_num = chain[c]->num_id;
                    eff_ilvl = chain[c]->ilvl;
                    suppressed = (eff_num == 0);
                }
            }
        }
        if (p.has_num_id) {
            eff_num = p.num_id;
            eff_ilvl = p.ilvl;
            suppressed = (eff_num == 0);
        }
        const bool is_numbered = (eff_num > 0);
        if (is_numbered) ++total_numbered;

        if (!include_paragraphs) continue;
        if (has_filter && static_cast<uint32_t>(i) != filter_idx) continue;
        if (!has_filter && static_cast<uint32_t>(i) < start_off) continue;
        if (!has_filter && emitted >= max_lim) continue;

        auto bid = format_text(out.arena, "p:", static_cast<uint32_t>(i));
        if (!bid) return std::unexpected(bid.error());
        WordNumberingParaInfo info{};
        info.para_index = static_cast<uint32_t>(i);
        info.block_id = *bid;
        info.numbered = is_numbered;
        info.suppressed = suppressed;
        info.num_id = eff_num;
        info.ilvl = eff_ilvl;
        info.style_id = p.p_style;
        info.text = p.plain_text;
        if (!out.paragraphs.push(info)) return std::unexpected(InternalError::BudgetExceeded);
        ++emitted;
    }

    out.total_numbered = total_numbered;
    return {};
}

// ===========================================================================
// 4) word.styles.set_paragraph_numbering
// ===========================================================================

auto Document::set_word_paragraph_numbering(HybridTxEngine* writer, const WordSetParagraphNumberingOptions& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.suppress_numbering == kTriYes && ((opt.has_num_id && opt.num_id > 0) || opt.has_restart_at)) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (opt.has_ilvl && opt.ilvl > 8u) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();
    Text word_ns{}, word_prefix{};
    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    NumberingIndex numbering(env);
    if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, body_end, cancel,
                                      &word_ns, &word_prefix, nullptr, &numbering); !r) {
        return std::unexpected(r.error());
    }
    if (word_ns.empty()) return word::bad_xml;

    Vec<uint32_t> targets(env.memory, Budget::staging);
    auto add_target = [&](Text id) noexcept -> Expected<void> {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto idx = resolve_para_index(paras, id, &numbering);
        if (!idx) return std::unexpected(idx.error());
        return targets.push(*idx);
    };
    if (!opt.block_id.empty()) {
        if (auto r = add_target(opt.block_id); !r) return std::unexpected(r.error());
    }
    for (const auto id : opt.block_ids) {
        if (auto r = add_target(id); !r) return std::unexpected(r.error());
    }
    if (!targets.size()) return word::invalid;
    // Hash the caller's first target, even when an earlier paragraph follows it.
    const auto first_target = targets[0];
    if (!opt.expected_content_hash.empty()) {
        const Text txt = paras[first_target].plain_text;
        const auto h = sha256(Bytes{reinterpret_cast<const std::byte*>(txt.data()), txt.size()});
        if (!eq_ascii(Text(h.data(), h.size()), opt.expected_content_hash)) {
            return std::unexpected(InternalError::Conflict);
        }
    }

    // Clean no-op when no numbering mutation field was specified.
    if (opt.suppress_numbering != kTriYes && !opt.has_num_id && !opt.has_ilvl && !opt.has_restart_at) {
        return 0u;
    }

    // Sort targets ascending so we can splice in a single pass
    auto* begin = targets.data();
    auto* end = begin + targets.size();
    std::sort(begin, end);
    targets.truncate(static_cast<std::size_t>(std::unique(begin, end) - begin));

    // Load styles once if any target paragraph needs inherited (num_id, ilvl)
    bool need_styles = false;
    for (std::size_t t = 0; t < targets.size(); ++t) {
        const auto& p = paras[targets[t]];
        if (!p.has_num_id && !p.p_style.empty() && opt.suppress_numbering != kTriYes &&
            (!opt.has_num_id || !opt.has_ilvl)) {
            need_styles = true;
            break;
        }
    }
    StyleSheetData ss(env);
    if (need_styles) {
        auto styles_uri = resolve_word_rel_target(*this, arena, *doc_uri, kStylesRelType, "styles.xml", cancel);
        if (!styles_uri) return std::unexpected(styles_uri.error());
        auto sb = part(*styles_uri, cancel);
        if (!sb && sb.error() != InternalError::Stale) return std::unexpected(sb.error());
        if (sb) {
            if (auto r = parse_styles_part(env, sb->text(), arena, ss, cancel); !r)
                return std::unexpected(r.error());
        }
    }

    struct ResolvedParaNum {
        uint32_t base_num_id{};
        uint32_t base_ilvl{};
        uint32_t target_num_id{};
        uint32_t target_ilvl{};
    };
    Vec<ResolvedParaNum> resolved(env.memory, Budget::staging);
    for (std::size_t t = 0; t < targets.size(); ++t) {
        const auto& p = paras[targets[t]];
        uint32_t base_nid = p.num_id;
        uint32_t base_ilvl = p.ilvl;
        if (!p.has_num_id && !p.p_style.empty() && need_styles) {
            const ParsedStyleDef* chain[kMaxStyleChainDepth]{};
            uint32_t cnt = 0;
            bool cyc = false;
            bool trunc = false;
            collect_style_chain(ss, p.p_style, chain, cnt, cyc, trunc);
            for (uint32_t c = 0; c < cnt; ++c) {
                if (chain[c]->has_num_id) {
                    base_nid = chain[c]->num_id;
                    base_ilvl = chain[c]->ilvl;
                }
            }
        }
        ResolvedParaNum rpn{};
        rpn.base_num_id = base_nid;
        rpn.base_ilvl = base_ilvl;
        rpn.target_num_id = opt.suppress_numbering == kTriYes ? 0u : (opt.has_num_id ? opt.num_id : base_nid);
        rpn.target_ilvl = opt.has_ilvl ? opt.ilvl : base_ilvl;
        if (!resolved.push(rpn)) return std::unexpected(InternalError::BudgetExceeded);
    }

    // Prepare numbering.xml candidate upfront before mutating any part.
    Writer pending_num_xml(env);
    Text pending_num_uri{};
    bool has_pending_num_write = false;
    if (opt.has_restart_at) {
        uint32_t clone_base_num_id = resolved[0].target_num_id;
        uint32_t clone_ilvl = resolved[0].target_ilvl;
        for (std::size_t t = 0; t < resolved.size(); ++t) {
            if (resolved[t].target_num_id == 0) return std::unexpected(InternalError::InvalidArgument);
            if (resolved[t].target_num_id != clone_base_num_id) return std::unexpected(InternalError::InvalidArgument);
        }
        auto num_uri = resolve_word_rel_target(*this, arena, *doc_uri, kNumberingRelType, "numbering.xml", cancel);
        if (!num_uri) return std::unexpected(num_uri.error());
        auto nb = part(*num_uri, cancel);
        if (!nb) return std::unexpected(nb.error() == InternalError::Stale ? InternalError::InvalidArgument : nb.error());
        const Text existing_nxml = nb->text();
        ElementSpan num_root{};
        Text num_ns = word_ns;
        Text num_prefix{};
        if (auto r = scan_word_root_span(env, arena, existing_nxml, "numbering", num_root, num_ns, num_prefix, cancel); !r) {
            return std::unexpected(r.error());
        }
        NumberingData num_data(env);
        if (auto r = parse_numbering_part(env, existing_nxml, arena, num_data, cancel); !r) {
            return std::unexpected(r.error());
        }
        uint32_t base_abs_id = 0;
        uint32_t max_num_id = 0;
        bool found_base = false;
        for (std::size_t i = 0; i < num_data.nums.size(); ++i) {
            if (num_data.nums[i].num_id > max_num_id) max_num_id = num_data.nums[i].num_id;
            if (num_data.nums[i].num_id == clone_base_num_id) {
                base_abs_id = num_data.nums[i].abstract_num_id;
                found_base = true;
            }
        }
        if (!found_base) return std::unexpected(InternalError::InvalidArgument);
        if (max_num_id == UINT32_MAX) return word::conflict;
        const uint32_t cloned_num_id = max_num_id + 1u;
        const Text npfx = expanded_word_prefix(num_prefix);
        Writer num_entry(env);
        write_word_start(num_entry, npfx, "num");
        if (num_prefix.empty()) write_xmlns_word(num_entry, num_ns);
        num_entry << " ";
        write_word_attr(num_entry, npfx, "numId");
        num_entry << "=\"" << cloned_num_id << "\">";
        write_word_start(num_entry, npfx, "abstractNumId");
        num_entry << " ";
        write_word_attr(num_entry, npfx, "val");
        num_entry << "=\"" << base_abs_id << "\"/>";
        write_word_start(num_entry, npfx, "lvlOverride");
        num_entry << " ";
        write_word_attr(num_entry, npfx, "ilvl");
        num_entry << "=\"" << clone_ilvl << "\">";
        write_word_start(num_entry, npfx, "startOverride");
        num_entry << " ";
        write_word_attr(num_entry, npfx, "val");
        num_entry << "=\"" << opt.restart_at << "\"/>";
        write_word_end(num_entry, npfx, "lvlOverride");
        write_word_end(num_entry, npfx, "num");
        if (!num_entry.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = append_element_content(existing_nxml, num_root, num_entry.text(), pending_num_xml); !r) {
            return std::unexpected(r.error());
        }
        if (!pending_num_xml.good()) return std::unexpected(InternalError::BudgetExceeded);
        pending_num_uri = *num_uri;
        has_pending_num_write = true;
        for (std::size_t t = 0; t < resolved.size(); ++t) {
            resolved[t].target_num_id = cloned_num_id;
        }
    }

    const Text pfx = expanded_word_prefix(word_prefix);
    auto build_numpr = [&](uint32_t nid, uint32_t ilvl, bool declare_ns, Writer& w) {
        write_word_start(w, pfx, "numPr");
        if (declare_ns) write_xmlns_word(w, word_ns);
        w << ">";
        if (nid > 0) {
            write_word_start(w, pfx, "ilvl");
            w << " ";
            write_word_attr(w, pfx, "val");
            w << "=\"" << ilvl << "\"/>";
        }
        write_word_start(w, pfx, "numId");
        w << " ";
        write_word_attr(w, pfx, "val");
        w << "=\"" << nid << "\"/>";
        write_word_end(w, pfx, "numPr");
    };

    Writer out(env);
    if (targets.size() > (SIZE_MAX - doc_xml.size()) / 96u) return word::budget;
    out.reserve(doc_xml.size() + targets.size() * 96u);
    std::size_t cursor = 0;
    for (std::size_t t = 0; t < targets.size(); ++t) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& p = paras[targets[t]];
        const auto& rpn = resolved[t];
        out << doc_xml.substr(cursor, p.start_byte - cursor);
        const Text pxml = doc_xml.substr(p.start_byte, p.end_byte - p.start_byte);

        const auto& spans = numbering.spans[targets[t]];
        if (spans.ppr_begin && !spans.empty_ppr) {
            const auto from = spans.numpr_begin ? spans.numpr_begin : spans.insert_at;
            const auto to = spans.numpr_begin ? spans.numpr_end : spans.insert_at;
            out << pxml.substr(0, from);
            build_numpr(rpn.target_num_id, rpn.target_ilvl, word_prefix.empty(), out);
            out << pxml.substr(to);
        } else {
            // Expand <p/> or <pPr/> in place, preserving attributes and the
            // original qualified name. Emit directly into the batch writer.
            Text close_tag{};
            auto tail = p.content_start - p.start_byte;
            if (p.is_self_closing || spans.empty_ppr) {
                const auto start = spans.ppr_begin;
                tail = spans.empty_ppr ? spans.ppr_end : pxml.size();
                const auto tag = pxml.substr(start, tail - start);
                close_tag = element_name(tag);
                const auto slash = tag.rfind("/>");
                if (slash == Text::npos || close_tag.empty()) return word::bad_xml;
                out << pxml.substr(0, start + slash) << ">";
            } else {
                out << pxml.substr(0, tail);
            }
            if (!spans.empty_ppr) {
                write_word_start(out, pfx, "pPr");
                if (word_prefix.empty()) write_xmlns_word(out, word_ns);
                out << ">";
            }
            build_numpr(rpn.target_num_id, rpn.target_ilvl, spans.empty_ppr && word_prefix.empty(), out);
            if (!spans.empty_ppr) write_word_end(out, pfx, "pPr");
            if (!close_tag.empty()) out << "</" << close_tag << ">";
            out << pxml.substr(tail);
        }
        if (!out.good()) return word::budget;
        cursor = p.end_byte;
    }
    out << doc_xml.substr(cursor);
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = validate_xml_well_formed(env, out.text(), cancel); !v) return std::unexpected(v.error());
    if (has_pending_num_write) {
        if (auto v = validate_xml_well_formed(env, pending_num_xml.text(), cancel); !v) {
            return std::unexpected(v.error());
        }
        // Publish only after both writes succeed, including direct L1 callers
        // without an enclosing command savepoint.
        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
        if (auto r = candidate.write_xml(nullptr, pending_num_uri, pending_num_xml.text(), cancel); !r)
            return std::unexpected(r.error());
        if (auto r = candidate.write_xml(nullptr, *doc_uri, out.text(), cancel); !r)
            return std::unexpected(r.error());
        if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
    } else if (auto r = write_xml(writer, *doc_uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return static_cast<uint32_t>(targets.size());
}

} // namespace ox
