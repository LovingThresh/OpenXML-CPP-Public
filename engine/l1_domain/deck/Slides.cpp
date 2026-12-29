/**
 * @file Slides.cpp
 * @brief Slide lifecycle, size, visibility and background changes.
 */

#include "SlideClone.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::slides {

uint32_t allocate_slide_id(const PresentationInfo& info, uint32_t max_retired) noexcept {
    uint32_t mx = std::max<uint32_t>(255u, max_retired);
    for (std::size_t i = 0; i < info.slides.size(); ++i)
        if (info.slides[i].id > mx) mx = info.slides[i].id;
    return mx + 1;
}

auto rebuild_sld_id_lst(Environment& env, const PresentationInfo& info, const Vec<Text>& entry_xmls,
                        Blob& out_xml, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    if (info.has_sld_id_lst) {
        w << info.xml.substr(0, info.sld_id_lst_start);
        w << "<";
        write_qname(w, info.pres_prefix, "sldIdLst");
        w << ">";
        for (std::size_t i = 0; i < entry_xmls.size(); ++i) w << entry_xmls[i];
        w << "</";
        write_qname(w, info.pres_prefix, "sldIdLst");
        w << ">";
        w << info.xml.substr(info.sld_id_lst_end);
    } else {
        const std::size_t insert_off = info.has_sld_sz ? info.sld_sz_start : info.pres_close_start;
        w << info.xml.substr(0, insert_off);
        w << "<";
        write_qname(w, info.pres_prefix, "sldIdLst");
        w << ">";
        for (std::size_t i = 0; i < entry_xmls.size(); ++i) w << entry_xmls[i];
        w << "</";
        write_qname(w, info.pres_prefix, "sldIdLst");
        w << ">";
        w << info.xml.substr(insert_off);
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_xml = std::move(*b);
    return {};
}

auto format_sld_id_entry(SlabArena& arena, Text prefix, uint32_t id, Text rid) noexcept -> Expected<Text> {
    char id_buf[16];
    auto [end, ec] = std::to_chars(id_buf, id_buf + sizeof(id_buf), id);
    if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
    Text id_s{id_buf, static_cast<std::size_t>(end - id_buf)};
    // Build "<p:sldId id=\"256\" r:id=\"rId2\"/>" (or without prefix if default ns)
    std::size_t len = 1 + (prefix.empty() ? 0 : prefix.size() + 1) + 5 + 5 + id_s.size() + 8 + rid.size() + 3;
    auto mem = arena.take(len, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    auto app = [&](Text t) {
        if (!t.empty()) { std::memcpy(p, t.data(), t.size()); p += t.size(); }
    };
    app("<");
    if (!prefix.empty()) { app(prefix); app(":"); }
    app("sldId id=\"");
    app(id_s);
    app("\" r:id=\"");
    app(rid);
    app("\"/>");
    return Text{reinterpret_cast<const char*>(*mem), len};
}

Text normalize_layout_query_kind(Text q) noexcept {
    if (eq_ascii(q, "blank")) return "blank";
    if (eq_ascii(q, "title") || eq_ascii(q, "title slide")) return "title";
    if (eq_ascii(q, "title and content") || eq_ascii(q, "titleandcontent") || eq_ascii(q, "obj")) return "obj";
    if (eq_ascii(q, "section header") || eq_ascii(q, "sectionheader") || eq_ascii(q, "sechead")) return "secHead";
    if (eq_ascii(q, "two content") || eq_ascii(q, "twocontent") || eq_ascii(q, "twoobj")) return "twoObj";
    if (eq_ascii(q, "title only") || eq_ascii(q, "titleonly")) return "titleOnly";
    if (eq_ascii(q, "comparison") || eq_ascii(q, "twotxtwoobj")) return "twoTxTwoObj";
    return {};
}

bool is_shared_slide_rel(Text rel_type) noexcept {
    return ends_with_ascii(rel_type, kSlideLayoutRelSuffix) ||
           ends_with_ascii(rel_type, kImageRelSuffix) ||
           ends_with_ascii(rel_type, kAudioRelSuffix) ||
           ends_with_ascii(rel_type, kVideoRelSuffix) ||
           ends_with_ascii(rel_type, kThemeOverrideRelSuffix) ||
           ends_with_ascii(rel_type, "/media") ||
           ends_with_ascii(rel_type, kNotesMasterRelSuffix) ||
           ends_with_ascii(rel_type, kCommentAuthorsRelSuffix);
}

auto blank_slide(Environment& env, bool strict) noexcept -> Expected<Blob> {
    // Build minimal ECMA-376 slide XML
    Writer sw(env);
    sw << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
       << R"(<p:sld xmlns:a=")" << (strict ? kDrawStrictNs : kDrawNs)
       << R"(" xmlns:r=")" << (strict ? kRelStrictNs : kRelNs)
       << R"(" xmlns:p=")" << (strict ? kPresStrictNs : kPresNs) << R"(">)"
       << R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>)"
       << R"(<p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/>)"
       << R"(<a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr></p:spTree></p:cSld>)"
       << R"(<p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sld>)";
    if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(sw.text(), Budget::private_chunks);
}

} // namespace ox::deck_detail::slides

namespace ox {

void Document::clear_deck_cache() noexcept {
    using namespace deck_detail;
    if (deck_cache_) {
        DeckCache* p = deck_cache_;
        deck_cache_ = nullptr;
        std::destroy_at(p);
        env.memory.release(Budget::staging, p, sizeof(DeckCache));
    }
}

// ---------------------------------------------------------------------------
// 1. deck.slides.add_slide
// ---------------------------------------------------------------------------
auto Document::add_deck_slides(HybridTxEngine* writer, const DeckAddSlideSpec& spec,
                               uint32_t count, Cancel cancel) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_position && spec.has_after) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    if (!count) return std::unexpected(InternalError::InvalidArgument);
    if (revision == UINT64_MAX) return std::unexpected(InternalError::Conflict);
    if (parts_->items.size() > opc::Limits{}.max_parts ||
        count > (opc::Limits{}.max_parts - parts_->items.size()) / 2)
        return std::unexpected(InternalError::SecurityLimit);

    // A single append can reuse the presentation metadata in a writer.
    if (count == 1 && !spec.has_position && !spec.has_after && !spec.has_layout &&
        deck_cache_ && deck_cache_->valid_for(parts_) &&
        deck_cache_->has_sld_id_lst && !deck_cache_->sld_id_lst_self_closing) {
        DeckCache& cache = *deck_cache_;
        SlabArena arena(env.memory, Budget::staging);
        uint32_t n = cache.next_slide_num;
        Text new_uri{};
        for (; n < 100000; ++n) {
            char num[16];
            auto [end, ec] = std::to_chars(num, num + sizeof(num), n);
            if (ec != std::errc{}) break;
            auto cand = join_text3(arena, "ppt/slides/slide", Text{num, static_cast<std::size_t>(end - num)}, ".xml");
            if (!cand) return std::unexpected(cand.error());
            if (!parts_->find(*cand)) {
                new_uri = *cand;
                break;
            }
        }
        if (!new_uri.empty()) {
            auto pres_blob_old = parts_->items[cache.pres_idx].materialize(parts_->store, cancel);
            auto prels_blob_old = parts_->items[cache.prels_idx].materialize(parts_->store, cancel);
            auto ct_blob_old = parts_->items[cache.ct_idx].materialize(parts_->store, cancel);
            if (pres_blob_old && prels_blob_old && ct_blob_old) {
                const Text pres_xml = pres_blob_old->text();
                const Text prels_xml = prels_blob_old->text();
                const Text ct_xml = ct_blob_old->text();
                auto close_sld_tag = join_text3(arena, "</", cache.pres_prefix.empty() ? Text{} : cache.pres_prefix,
                                                cache.pres_prefix.empty() ? Text{"sldIdLst>"} : Text{":sldIdLst>"});
                const std::size_t pres_ins = close_sld_tag ? pres_xml.rfind(*close_sld_tag) : Text::npos;
                const std::size_t prels_ins = prels_xml.rfind("</Relationships>");
                const std::size_t ct_ins = ct_xml.rfind("</Types>");
                if (pres_ins != Text::npos && prels_ins != Text::npos && ct_ins != Text::npos &&
                    ct_xml.find(new_uri) == Text::npos) {
                    if (writer) {
                        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
                    }
                    if (std::max(cache.max_slide_id, max_retired_slide_id_) >= INT32_MAX || cache.max_rid_num == UINT32_MAX)
                        return std::unexpected(InternalError::SecurityLimit);
                    const uint32_t new_sid = std::max(cache.max_slide_id, max_retired_slide_id_) + 1;
                    const uint32_t new_rid_num = cache.max_rid_num + 1;
                    auto prid = format_rid(arena, new_rid_num);
                    auto ptarget = make_relative_target(arena, cache.pres_uri, new_uri);
                    auto srels_uri = rels_uri_for(arena, new_uri);
                    auto new_entry = format_sld_id_entry(arena, cache.pres_prefix, new_sid, prid ? *prid : Text{});
                    if (!prid || !ptarget || !srels_uri || !new_entry)
                        return std::unexpected(InternalError::BudgetExceeded);
                    if (parts_->find(*srels_uri)) return std::unexpected(InternalError::Conflict);

                    auto slide_blob = blank_slide(env, cache.strict);
                    if (!slide_blob) return std::unexpected(slide_blob.error());

                    // Slide rels XML
                    Writer srw(env);
                    srw << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                        << R"(<Relationships xmlns=")" << kPkgRelNs << R"(">)";
                    if (!cache.default_layout_uri.empty()) {
                        auto ltarget = make_relative_target(arena, new_uri, cache.default_layout_uri);
                        if (!ltarget) return std::unexpected(ltarget.error());
                        srw << R"(<Relationship Id="rId1" Type=")"
                            << (cache.strict ? Text{"http://purl.oclc.org/ooxml/officeDocument/relationships/slideLayout"} : kSlideLayoutRelType)
                            << R"(" Target=")";
                        srw.escape_attr(*ltarget);
                        srw << R"("/>)";
                    }
                    srw << "</Relationships>";
                    if (!srw.good()) return std::unexpected(InternalError::BudgetExceeded);
                    auto srels_blob = env.blobs.copy(srw.text(), Budget::private_chunks);
                    if (!srels_blob) return std::unexpected(InternalError::BudgetExceeded);

                    // Append trusted generated fragments directly to their final buffers.
                    Writer prw(env), ctw(env);
                    prw << R"(<Relationship Id=")" << *prid << R"(" Type=")"
                        << (cache.strict ? Text{"http://purl.oclc.org/ooxml/officeDocument/relationships/slide"} : kSlideRelType)
                        << R"(" Target=")";
                    prw.escape_attr(*ptarget);
                    prw << R"("/>)";
                    ctw << R"(<Override PartName="/)" << new_uri << R"(" ContentType=")"
                        << kSlideContentType << R"("/>)";
                    if (!prw.good() || !ctw.good()) return std::unexpected(InternalError::BudgetExceeded);
                    Blob prels_blob, pres_blob, ct_blob;
                    if (auto r = splice_xml(env, prels_xml, prels_ins, prels_ins, prw.text(), prels_blob, cancel, true); !r)
                        return std::unexpected(r.error());
                    if (auto r = splice_xml(env, pres_xml, pres_ins, pres_ins, *new_entry, pres_blob, cancel, true); !r)
                        return std::unexpected(r.error());
                    if (auto r = splice_xml(env, ct_xml, ct_ins, ct_ins, ctw.text(), ct_blob, cancel, true); !r)
                        return std::unexpected(r.error());

                    StagedOp staged(env);
                    if (auto r = staged.stage_add_blob(new_uri, kSlideContentType, std::move(*slide_blob)); !r)
                        return std::unexpected(r.error());
                    if (auto r = staged.stage_add_blob(*srels_uri, kRelsContentType, std::move(*srels_blob)); !r)
                        return std::unexpected(r.error());
                    if (auto r = staged.stage_replace_blob(cache.prels_uri, std::move(prels_blob)); !r)
                        return std::unexpected(r.error());
                    if (auto r = staged.stage_replace_blob(cache.pres_uri, std::move(pres_blob)); !r)
                        return std::unexpected(r.error());
                    if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r)
                        return std::unexpected(r.error());
                    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
                    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());

                    // Refresh cache in-place if existing indices still match; otherwise invalidate.
                    if (cache.pres_idx < parts_->items.size() &&
                        cache.prels_idx < parts_->items.size() &&
                        cache.ct_idx < parts_->items.size() &&
                        eq_ascii(parts_->items[cache.pres_idx].key.text(), cache.pres_uri) &&
                        eq_ascii(parts_->items[cache.prels_idx].key.text(), cache.prels_uri) &&
                        eq_ascii(parts_->items[cache.ct_idx].key.text(), "[Content_Types].xml")) {
                        cache.part_count = parts_->items.size();
                        cache.pres_gen = parts_->items[cache.pres_idx].generation;
                        cache.prels_gen = parts_->items[cache.prels_idx].generation;
                        cache.ct_gen = parts_->items[cache.ct_idx].generation;
                        cache.max_slide_id = new_sid;
                        cache.max_rid_num = new_rid_num;
                        cache.next_slide_num = n + 1;
                        if (auto uc = copy_text(cache.arena, new_uri); !uc || !cache.slides.push({new_sid, *uc})) {
                            clear_deck_cache();
                        }
                    } else {
                        clear_deck_cache();
                    }
                    ++revision;
                    return 1u;
                }
            }
        }
    }

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    uint32_t insert_at = static_cast<uint32_t>(info.slides.size());
    if (spec.has_position) {
        if (spec.position > info.slides.size()) return std::unexpected(InternalError::Stale);
        insert_at = spec.position;
    } else if (spec.has_after) {
        uint32_t anchor = 0;
        if (auto r = resolve_slide_locator(info, spec.after, anchor); !r) return std::unexpected(r.error());
        insert_at = anchor + 1;
    }

    Vec<MasterMeta> masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, info, masters, layouts, cancel); !r)
        return std::unexpected(r.error());

    Text chosen_layout_uri{};
    if (spec.has_layout && !spec.layout.empty()) {
        bool matched = false;
        if (starts_with_ascii(spec.layout, "layout_id:")) {
            uint32_t lid = 0;
            if (!parse_u32(spec.layout.substr(10), lid)) return std::unexpected(InternalError::InvalidArgument);
            for (std::size_t i = 0; i < layouts.size(); ++i) {
                if (layouts[i].has_layout_id && layouts[i].layout_id == lid) {
                    chosen_layout_uri = layouts[i].uri;
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            for (std::size_t i = 0; i < layouts.size(); ++i) {
                if (eq_ascii(layouts[i].name, spec.layout) || eq_ascii(layouts[i].uri, spec.layout) ||
                    eq_ascii(layouts[i].kind, spec.layout) || eq_ascii(layouts[i].type_attr, spec.layout)) {
                    chosen_layout_uri = layouts[i].uri;
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            Text nk = normalize_layout_query_kind(spec.layout);
            if (!nk.empty()) {
                for (std::size_t i = 0; i < layouts.size(); ++i) {
                    if (eq_ascii(layouts[i].type_attr, nk)) {
                        chosen_layout_uri = layouts[i].uri;
                        matched = true;
                        break;
                    }
                }
            }
        }
        if (!matched) return std::unexpected(InternalError::Stale);
    } else if (layouts.size() != 0) {
        for (std::size_t i = 0; i < layouts.size(); ++i) {
            if (eq_ascii(layouts[i].type_attr, "blank")) {
                chosen_layout_uri = layouts[i].uri;
                break;
            }
        }
        if (chosen_layout_uri.empty()) chosen_layout_uri = layouts[0].uri;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    const auto first_sid = allocate_slide_id(info, max_retired_slide_id_);
    const auto first_rid = next_rid_num(info.rels);
    if (!first_sid || !first_rid || uint64_t(first_sid) + count - 1 > INT32_MAX ||
        uint64_t(first_rid) + count - 1 > UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
    auto prels_uri = rels_uri_for(arena, info.uri);
    if (!prels_uri) return std::unexpected(prels_uri.error());
    const bool has_prels = parts_->find(*prels_uri).has_value();
    if (!has_prels && parts_->items.size() + 2 * count >= opc::Limits{}.max_parts)
        return std::unexpected(InternalError::SecurityLimit);
    StagedOp staged(env);
    UriReservations reserved(env.memory);
    if (!staged.entries.reserve(2 * count + 3)) return std::unexpected(InternalError::BudgetExceeded);

    // Every new slide is under ppt/slides and shares this immutable pair.
    auto slide_blob = blank_slide(env, info.strict);
    if (!slide_blob) return std::unexpected(slide_blob.error());

    // Slide rels pointing to chosen layout (if any)
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (!chosen_layout_uri.empty()) {
        auto ltarget = make_relative_target(arena, "ppt/slides/slide.xml", chosen_layout_uri);
        if (!ltarget) return std::unexpected(ltarget.error());
        RelEntry lr{};
        lr.id = "rId1";
        lr.type = info.strict ? "http://purl.oclc.org/ooxml/officeDocument/relationships/slideLayout" : kSlideLayoutRelType;
        lr.target = *ltarget;
        lr.resolved = chosen_layout_uri;
        if (auto p = srels.push(lr); !p) return std::unexpected(p.error());
    }
    Blob srels_blob{};
    if (auto r = serialize_rels(env, srels, srels_blob, cancel); !r) return std::unexpected(r.error());

    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, cancel); !r) return std::unexpected(r.error());
    Vec<RelEntry> prels(env.memory, Budget::staging);
    Vec<Text> entries(env.memory, Budget::staging), new_uris(env.memory, Budget::staging);
    if (!prels.reserve(info.rels.size() + count) || !entries.reserve(info.slides.size() + count) ||
        !new_uris.reserve(count)) return std::unexpected(InternalError::BudgetExceeded);
    if (auto r = copy_rels(info.rels, prels); !r) return std::unexpected(r.error());
    for (std::size_t i = 0; i < insert_at; ++i)
        if (!entries.push(info.slides[i].raw)) return std::unexpected(InternalError::BudgetExceeded);

    bool changed_types = false;
    for (uint32_t i = 0; i < count; ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto uri = allocate_unique_uri(arena, parts_, "ppt/slides/slide", ".xml", &reserved);
        if (!uri) return std::unexpected(uri.error());
        auto srels_uri = rels_uri_for(arena, *uri);
        if (!srels_uri) return std::unexpected(srels_uri.error());
        if (parts_->find(*srels_uri)) return std::unexpected(InternalError::Conflict);
        if (!new_uris.push(*uri)) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = staged.stage_add_blob(*uri, kSlideContentType, *slide_blob); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*srels_uri, kRelsContentType, srels_blob); !r) return std::unexpected(r.error());
        auto rid = format_rid(arena, first_rid + i);
        auto target = make_relative_target(arena, info.uri, *uri);
        if (!rid || !target) return std::unexpected(InternalError::BudgetExceeded);
        RelEntry pe{};
        pe.id = *rid;
        pe.type = info.strict ? "http://purl.oclc.org/ooxml/officeDocument/relationships/slide" : kSlideRelType;
        pe.target = *target;
        pe.resolved = *uri;
        auto entry = format_sld_id_entry(arena, info.pres_prefix, first_sid + i, *rid);
        if (!entry || !entries.push(*entry) || !prels.push(pe)) return std::unexpected(InternalError::BudgetExceeded);
        auto change = ct.set_override(arena, *uri, kSlideContentType);
        if (!change) return std::unexpected(change.error());
        changed_types |= *change;
    }
    for (std::size_t i = insert_at; i < info.slides.size(); ++i)
        if (!entries.push(info.slides[i].raw)) return std::unexpected(InternalError::BudgetExceeded);

    // Serialize each shared part only once, after all IDs and URIs have been reserved.
    Blob prels_blob, pres_blob;
    if (auto r = serialize_rels(env, prels, prels_blob, cancel); !r) return std::unexpected(r.error());
    auto staged_rels = has_prels ? staged.stage_replace_blob(*prels_uri, std::move(prels_blob))
                                 : staged.stage_add_blob(*prels_uri, kRelsContentType, std::move(prels_blob));
    if (!staged_rels) return std::unexpected(staged_rels.error());
    if (auto r = rebuild_sld_id_lst(env, info, entries, pres_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(info.uri, std::move(pres_blob)); !r) return std::unexpected(r.error());
    if (changed_types) {
        Blob ct_blob;
        if (auto r = serialize_content_types(env, ct, ct_blob, cancel); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r)
            return std::unexpected(r.error());
    }
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());

    // Retain the ordered slide directory for subsequent writer operations.
    if (!spec.has_position && !spec.has_after && !spec.has_layout) {
        clear_deck_cache();
        auto rrels_i = parts_->find("_rels/.rels");
        auto pres_i = parts_->find(info.uri);
        auto prels_i = parts_->find(*prels_uri);
        auto ct_i = parts_->find("[Content_Types].xml");
        if (pres_i && prels_i && ct_i) {
            if (auto mem = env.memory.allocate(Budget::staging, sizeof(DeckCache)); mem) {
                auto* c = std::construct_at(static_cast<DeckCache*>(*mem), env);
                c->parts_ptr = parts_;
                c->part_count = parts_->items.size();
                c->has_root_rels = static_cast<bool>(rrels_i);
                c->root_rels_idx = rrels_i ? *rrels_i : 0;
                c->root_rels_gen = rrels_i ? parts_->items[*rrels_i].generation : 0;
                c->pres_idx = *pres_i;
                c->pres_gen = parts_->items[*pres_i].generation;
                c->prels_idx = *prels_i;
                c->prels_gen = parts_->items[*prels_i].generation;
                c->ct_idx = *ct_i;
                c->ct_gen = parts_->items[*ct_i].generation;
                c->strict = info.strict;
                c->has_sld_id_lst = true;
                c->sld_id_lst_self_closing = false; // rebuild_sld_id_lst always emits non-self-closing tags
                c->max_slide_id = first_sid + count - 1;
                c->max_rid_num = next_rid_num(prels) - 1;
                c->next_slide_num = 1;
                auto pu = copy_text(c->arena, info.uri);
                auto pp = copy_text(c->arena, info.pres_prefix);
                auto pru = copy_text(c->arena, *prels_uri);
                auto lu = copy_text(c->arena, chosen_layout_uri);
                bool ok = pu && pp && pru && lu;
                if (ok) {
                    c->pres_uri = *pu;
                    c->pres_prefix = *pp;
                    c->prels_uri = *pru;
                    c->default_layout_uri = *lu;
                    for (uint32_t i = 0; ok && i < info.slides.size(); ++i) {
                        auto su = copy_text(c->arena, info.resolve_slide_uri(i));
                        if (!su || !c->slides.push({info.slides[i].id, *su})) ok = false;
                    }
                    for (uint32_t i = 0; ok && i < count; ++i) {
                        auto nsu = copy_text(c->arena, new_uris[i]);
                        if (!nsu || !c->slides.push({first_sid + i, *nsu})) ok = false;
                    }
                    c->next_slide_num = reserved.series[0].next;
                }
                if (ok) deck_cache_ = c;
                else {
                    std::destroy_at(c);
                    env.memory.release(Budget::staging, c, sizeof(DeckCache));
                }
            }
        }
    }

    ++revision;
    return count;
}

// ---------------------------------------------------------------------------
// 2. deck.slides.duplicate_slide
// ---------------------------------------------------------------------------
auto Document::duplicate_deck_slide(HybridTxEngine* writer, const DeckDuplicateSlideSpec& spec,
                                    Cancel cancel) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    uint32_t src_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, src_idx); !r) return std::unexpected(r.error());
    uint32_t insert_at = src_idx + 1;
    if (spec.has_position) {
        if (spec.position > info.slides.size()) return std::unexpected(InternalError::Stale);
        insert_at = spec.position;
    }
    const Text src_uri = info.resolve_slide_uri(src_idx);
    if (src_uri.empty() || !parts_->find(src_uri)) return std::unexpected(InternalError::Stale);

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, cancel); !r) return std::unexpected(r.error());
    StagedOp staged(env);
    UriReservations extra_taken(env.memory);
    Vec<RelEntry> prels(env.memory, Budget::staging);
    if (auto r = copy_rels(info.rels, prels); !r) return std::unexpected(r.error());
    Text new_uri{}, new_rid{};
    if (auto r = clone_slide_into(env, arena, parts_, ct, src_uri, parts_, ct, info, {}, staged,
                                  extra_taken, prels, new_uri, new_rid, cancel); !r)
        return std::unexpected(r.error());

    auto prels_uri = rels_uri_for(arena, info.uri);
    if (!prels_uri) return std::unexpected(prels_uri.error());
    Blob prels_blob{};
    if (auto r = serialize_rels(env, prels, prels_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(*prels_uri, std::move(prels_blob)); !r) return std::unexpected(r.error());

    const uint32_t new_sid = allocate_slide_id(info, max_retired_slide_id_);
    auto new_entry = format_sld_id_entry(arena, info.pres_prefix, new_sid, new_rid);
    if (!new_entry) return std::unexpected(new_entry.error());
    Vec<Text> entries(env.memory, Budget::staging);
    for (uint32_t i = 0; i <= info.slides.size(); ++i) {
        if (i == insert_at) {
            if (auto p = entries.push(*new_entry); !p) return std::unexpected(p.error());
        }
        if (i < info.slides.size()) {
            if (auto p = entries.push(info.slides[i].raw); !p) return std::unexpected(p.error());
        }
    }
    Blob pres_blob{};
    if (auto r = rebuild_sld_id_lst(env, info, entries, pres_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(info.uri, std::move(pres_blob)); !r) return std::unexpected(r.error());

    Blob ct_blob{};
    if (auto r = serialize_content_types(env, ct, ct_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r) return std::unexpected(r.error());

    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    if (revision == UINT64_MAX) return std::unexpected(InternalError::Conflict);
    ++revision;
    return 1u;
}

// ---------------------------------------------------------------------------
// 3. deck.slides.delete_slide
// ---------------------------------------------------------------------------
auto Document::delete_deck_slide(HybridTxEngine* writer, Text slide_locator,
                                 Cancel cancel) noexcept -> Expected<uint32_t> {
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
    if (auto r = resolve_slide_locator(info, slide_locator, idx); !r) return std::unexpected(r.error());
    const uint32_t retired_id = info.slides[idx].id;
    const Text target_rid = info.slides[idx].rid;
    const Text slide_uri = info.resolve_slide_uri(idx);

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    StagedOp staged(env);
    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, cancel); !r) return std::unexpected(r.error());

    // Build updated presentation rels & sldIdLst
    Vec<RelEntry> prels(env.memory, Budget::staging);
    for (std::size_t i = 0; i < info.rels.size(); ++i) {
        if (info.rels[i].id != target_rid) {
            if (auto p = prels.push(info.rels[i]); !p) return std::unexpected(p.error());
        }
    }
    auto prels_uri = rels_uri_for(arena, info.uri);
    if (!prels_uri) return std::unexpected(prels_uri.error());
    Blob prels_blob{};
    if (auto r = serialize_rels(env, prels, prels_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(*prels_uri, std::move(prels_blob)); !r) return std::unexpected(r.error());

    Vec<Text> entries(env.memory, Budget::staging);
    for (uint32_t i = 0; i < info.slides.size(); ++i) {
        if (i != idx) {
            if (auto p = entries.push(info.slides[i].raw); !p) return std::unexpected(p.error());
        }
    }
    Blob pres_blob{};
    if (auto r = rebuild_sld_id_lst(env, info, entries, pres_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(info.uri, std::move(pres_blob)); !r) return std::unexpected(r.error());

    // Track excluded rels files (deleted slide's rels + presentation rels replaced above)
    UriSet excluded(env.memory), references(env.memory);
    bool scanned_rels = false;
    if (!slide_uri.empty()) {
        auto srels_uri = rels_uri_for(arena, slide_uri);
        if (!srels_uri) return std::unexpected(srels_uri.error());
        if (auto p = excluded.push(*srels_uri); !p) return std::unexpected(p.error());
        if (auto p = excluded.push(*prels_uri); !p) return std::unexpected(p.error());

        // Inspect owned dependent parts on the deleted slide
        Vec<RelEntry> srels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, cancel); !r) return std::unexpected(r.error());
        // Stage owned parts for orphan check (never delete slideLayout/slideMaster/theme/notesMaster/shared media)
        for (std::size_t i = 0; i < srels.size(); ++i) {
            if (srels[i].external || is_shared_slide_rel(srels[i].type) || !is_owned_slide_rel(srels[i].type))
                continue;
            const Text dep_uri = srels[i].resolved;
            if (!scanned_rels) {
                if (auto r = collect_references(env, parts_, excluded, prels, references, arena, cancel); !r)
                    return std::unexpected(r.error());
                scanned_rels = true;
            }
            if (!references.contains(dep_uri)) {
                if (auto r = staged.stage_remove(dep_uri); !r) return std::unexpected(r.error());
                ct.remove_override(dep_uri);
                auto dep_rels = rels_uri_for(arena, dep_uri);
                if (dep_rels && parts_->find(*dep_rels)) {
                    if (auto r = staged.stage_remove(*dep_rels); !r) return std::unexpected(r.error());
                }
            }
        }
        if (auto r = staged.stage_remove(slide_uri); !r) return std::unexpected(r.error());
        ct.remove_override(slide_uri);
        if (parts_->find(*srels_uri)) {
            if (auto r = staged.stage_remove(*srels_uri); !r) return std::unexpected(r.error());
        }
    }

    Blob ct_blob{};
    if (auto r = serialize_content_types(env, ct, ct_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r) return std::unexpected(r.error());

    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    if (retired_id > max_retired_slide_id_) max_retired_slide_id_ = retired_id;
    if (revision == UINT64_MAX) return std::unexpected(InternalError::Conflict);
    ++revision;
    return 1u;
}

// ---------------------------------------------------------------------------
// 4. deck.slides.move_slide
// ---------------------------------------------------------------------------
auto Document::move_deck_slide(HybridTxEngine* writer, const DeckMoveSlideSpec& spec,
                               Cancel cancel) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    const unsigned target_modes = (spec.has_after ? 1u : 0u) + (spec.has_before ? 1u : 0u) + (spec.has_to_index ? 1u : 0u);
    if (target_modes != 1u) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    uint32_t from_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, from_idx); !r) return std::unexpected(r.error());
    uint32_t to_idx = from_idx;
    if (spec.has_to_index) {
        if (spec.to_index >= info.slides.size()) return std::unexpected(InternalError::Stale);
        to_idx = spec.to_index;
    } else if (spec.has_after) {
        uint32_t anchor = 0;
        if (auto r = resolve_slide_locator(info, spec.after, anchor); !r) return std::unexpected(r.error());
        if (anchor == from_idx) {
            to_idx = from_idx;
        } else {
            to_idx = from_idx < anchor ? anchor : anchor + 1;
        }
    } else if (spec.has_before) {
        uint32_t anchor = 0;
        if (auto r = resolve_slide_locator(info, spec.before, anchor); !r) return std::unexpected(r.error());
        if (anchor == from_idx) {
            to_idx = from_idx;
        } else {
            to_idx = from_idx < anchor ? anchor - 1 : anchor;
        }
    }
    if (to_idx >= info.slides.size()) return std::unexpected(InternalError::Stale);

    Vec<Text> reordered(env.memory, Budget::staging);
    Text moving = info.slides[from_idx].raw;
    for (uint32_t i = 0; i < info.slides.size(); ++i) {
        if (i != from_idx) {
            if (auto p = reordered.push(info.slides[i].raw); !p) return std::unexpected(p.error());
        }
    }
    Vec<Text> final_entries(env.memory, Budget::staging);
    for (uint32_t i = 0; i <= reordered.size(); ++i) {
        if (i == to_idx) {
            if (auto p = final_entries.push(moving); !p) return std::unexpected(p.error());
        }
        if (i < reordered.size()) {
            if (auto p = final_entries.push(reordered[i]); !p) return std::unexpected(p.error());
        }
    }

    // Build and validate updated presentation.xml in Budget::private_chunks BEFORE mutating parts_
    Blob pres_blob{};
    if (auto r = rebuild_sld_id_lst(env, info, final_entries, pres_blob, cancel); !r)
        return std::unexpected(r.error());
    return write_xml(writer, info.uri, pres_blob.text(), cancel).transform([] { return 1u; });
}

// ---------------------------------------------------------------------------
// 5. deck.slides.import_slide
// ---------------------------------------------------------------------------
auto Document::import_deck_slide(HybridTxEngine* writer, const DeckImportSlideSpec& spec,
                                 Cancel cancel, Blob* captured_source) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_source_data == spec.has_source_path) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_source_slides && spec.has_source_slide_index) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_source_slides && spec.source_slides.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    Blob file_blob{};
    Bytes src_bytes = spec.source_data;
    if (spec.has_source_path) {
        auto fb = read_file_utf8(env, spec.source_path, cancel);
        if (!fb) return std::unexpected(fb.error());
        file_blob = std::move(*fb);
        src_bytes = file_blob.bytes();
    }
    if (src_bytes.empty()) return std::unexpected(InternalError::InvalidArgument);

    Document src_doc(env);
    if (auto r = src_doc.open_package(src_bytes, false, false, cancel); !r) return std::unexpected(r.error());

    SlabArena arena(env.memory, Budget::staging);
    Blob dst_xml_holder{}, src_xml_holder{};
    PresentationInfo dst_info(env), src_info(env);
    if (auto r = parse_presentation(env, arena, parts_, dst_info, dst_xml_holder, cancel); !r)
        return std::unexpected(r.error());
    if (auto r = parse_presentation(env, arena, src_doc.parts_, src_info, src_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    uint32_t insert_at = static_cast<uint32_t>(dst_info.slides.size());
    if (spec.has_insert_index) {
        if (spec.insert_index > dst_info.slides.size()) return std::unexpected(InternalError::Stale);
        insert_at = spec.insert_index;
    }

    Vec<uint32_t> src_indices(env.memory, Budget::staging);
    if (spec.has_source_slides) {
        for (uint32_t idx : spec.source_slides) {
            if (idx >= src_info.slides.size()) return std::unexpected(InternalError::Stale);
            if (auto p = src_indices.push(idx); !p) return std::unexpected(p.error());
        }
    } else {
        uint32_t idx = spec.has_source_slide_index ? spec.source_slide_index : 0u;
        if (idx >= src_info.slides.size()) return std::unexpected(InternalError::Stale);
        if (auto p = src_indices.push(idx); !p) return std::unexpected(p.error());
    }

    // Resolve default destination layout for imported slides
    Vec<MasterMeta> dst_masters(env.memory, Budget::staging);
    Vec<EnumeratedLayout> dst_layouts(env.memory, Budget::staging);
    if (auto r = enumerate_masters_and_layouts(env, arena, parts_, dst_info, dst_masters, dst_layouts, cancel); !r)
        return std::unexpected(r.error());
    Text dst_default_layout{};
    for (std::size_t i = 0; i < dst_layouts.size(); ++i) {
        if (eq_ascii(dst_layouts[i].type_attr, "blank")) { dst_default_layout = dst_layouts[i].uri; break; }
    }
    if (dst_default_layout.empty() && dst_layouts.size() != 0) dst_default_layout = dst_layouts[0].uri;

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    ContentTypes src_ct(env), dst_ct(env);
    if (auto r = parse_content_types(env, arena, src_doc.parts_, src_ct, cancel); !r) return std::unexpected(r.error());
    if (auto r = parse_content_types(env, arena, parts_, dst_ct, cancel); !r) return std::unexpected(r.error());

    StagedOp staged(env);
    UriReservations extra_taken(env.memory);
    Vec<RelEntry> prels(env.memory, Budget::staging);
    if (auto r = copy_rels(dst_info.rels, prels); !r) return std::unexpected(r.error());
    Vec<Text> new_entries(env.memory, Budget::staging);
    uint32_t next_sid = allocate_slide_id(dst_info, max_retired_slide_id_);

    for (std::size_t k = 0; k < src_indices.size(); ++k) {
        const Text src_uri = src_info.resolve_slide_uri(src_indices[k]);
        if (src_uri.empty() || !src_doc.parts_->find(src_uri)) return std::unexpected(InternalError::Stale);
        Text new_uri{}, new_rid{};
        if (auto r = clone_slide_into(env, arena, src_doc.parts_, src_ct, src_uri, parts_, dst_ct, dst_info,
                                      dst_default_layout, staged, extra_taken, prels, new_uri, new_rid, cancel); !r)
            return std::unexpected(r.error());
        auto entry = format_sld_id_entry(arena, dst_info.pres_prefix, next_sid++, new_rid);
        if (!entry) return std::unexpected(entry.error());
        if (auto p = new_entries.push(*entry); !p) return std::unexpected(p.error());
    }

    auto prels_uri = rels_uri_for(arena, dst_info.uri);
    if (!prels_uri) return std::unexpected(prels_uri.error());
    Blob prels_blob{};
    if (auto r = serialize_rels(env, prels, prels_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(*prels_uri, std::move(prels_blob)); !r) return std::unexpected(r.error());

    Vec<Text> entries(env.memory, Budget::staging);
    for (uint32_t i = 0; i <= dst_info.slides.size(); ++i) {
        if (i == insert_at) {
            for (std::size_t k = 0; k < new_entries.size(); ++k)
                if (auto p = entries.push(new_entries[k]); !p) return std::unexpected(p.error());
        }
        if (i < dst_info.slides.size()) {
            if (auto p = entries.push(dst_info.slides[i].raw); !p) return std::unexpected(p.error());
        }
    }
    Blob pres_blob{};
    if (auto r = rebuild_sld_id_lst(env, dst_info, entries, pres_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob(dst_info.uri, std::move(pres_blob)); !r) return std::unexpected(r.error());

    Blob ct_blob{};
    if (auto r = serialize_content_types(env, dst_ct, ct_blob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r) return std::unexpected(r.error());

    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    if (spec.has_source_path && captured_source) {
        *captured_source = std::move(file_blob);
    }
    if (revision == UINT64_MAX) return std::unexpected(InternalError::Conflict);
    ++revision;
    return static_cast<uint32_t>(new_entries.size());
}

// ---------------------------------------------------------------------------
// 6. deck.slides.set_slide_size
// ---------------------------------------------------------------------------
auto Document::set_deck_slide_size(HybridTxEngine* writer, const DeckSlideSizeSpec& spec,
                                   Cancel cancel) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    int64_t cx = 0, cy = 0;
    Text type_attr{};
    if (spec.has_preset && !spec.preset.empty()) {
        if (!eq_ascii(spec.preset, "custom") && (spec.has_width_emu || spec.has_height_emu))
            return std::unexpected(InternalError::InvalidArgument);
        if (eq_ascii(spec.preset, "16x9") || eq_ascii(spec.preset, "16:9") ||
            eq_ascii(spec.preset, "widescreen16x9") || eq_ascii(spec.preset, "widescreen")) {
            cx = 12192000;
            cy = 6858000;
        } else if (eq_ascii(spec.preset, "4x3") || eq_ascii(spec.preset, "4:3") ||
                   eq_ascii(spec.preset, "standard4x3") || eq_ascii(spec.preset, "standard")) {
            cx = 9144000;
            cy = 6858000;
            type_attr = "screen4x3";
        } else if (eq_ascii(spec.preset, "a4")) {
            cx = 10692000;
            cy = 7560000;
            type_attr = "A4";
        } else if (eq_ascii(spec.preset, "custom")) {
            if (!spec.has_width_emu || !spec.has_height_emu) return std::unexpected(InternalError::InvalidArgument);
            cx = spec.width_emu;
            cy = spec.height_emu;
            type_attr = "custom";
        } else {
            return std::unexpected(InternalError::InvalidArgument);
        }
    } else if (spec.has_width_emu && spec.has_height_emu) {
        cx = spec.width_emu;
        cy = spec.height_emu;
        type_attr = "custom";
    } else {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cx <= 0 || cy <= 0 || cx > std::numeric_limits<int32_t>::max() || cy > std::numeric_limits<int32_t>::max())
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());

    Writer w(env);
    auto write_sld_sz = [&] {
        w << "<";
        write_qname(w, info.pres_prefix, "sldSz");
        w << " cx=\"" << cx << "\" cy=\"" << cy << "\"";
        if (!type_attr.empty()) w << " type=\"" << type_attr << "\"";
        w << "/>";
    };
    if (info.has_sld_sz) {
        w << info.xml.substr(0, info.sld_sz_start);
        write_sld_sz();
        w << info.xml.substr(info.sld_sz_end);
    } else {
        // ECMA-376 CT_Presentation order: sldIdLst -> sldSz -> notesSz -> ...
        const std::size_t insert_off = info.has_sld_id_lst ? info.sld_id_lst_end : info.pres_close_start;
        w << info.xml.substr(0, insert_off);
        write_sld_sz();
        w << info.xml.substr(insert_off);
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    return write_xml(writer, info.uri, w.text(), cancel).transform([] { return 1u; });
}

// ---------------------------------------------------------------------------
// 7. deck.slides.set_slide_hidden
// ---------------------------------------------------------------------------
auto Document::set_deck_slide_hidden(HybridTxEngine* writer, Text slide_locator, bool hidden,
                                     Cancel cancel) noexcept -> Expected<uint32_t> {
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
    if (auto r = resolve_slide_locator(info, slide_locator, idx); !r) return std::unexpected(r.error());
    const Text slide_uri = info.resolve_slide_uri(idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, cancel);
    if (!sblob) return std::unexpected(sblob.error());
    Text xml = sblob->text();

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    std::size_t root_off = 0, after_gt = 0;
    bool self_closing = false, found_root = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->depth == 1) {
            if (!is_pres_ns(ev->ns()) || ev->local() != "sld")
                return std::unexpected(InternalError::InvalidArgument);
            root_off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
            if (!find_start_tag_end(xml, root_off, after_gt, self_closing))
                return std::unexpected(InternalError::InvalidXml);
            found_root = true;
            break;
        }
    }
    if (!found_root) return std::unexpected(InternalError::InvalidXml);

    Text open_tag = xml.substr(root_off, after_gt - root_off);
    // Strip any existing show="..." attribute cleanly while preserving every other attribute
    Writer w(env);
    w << xml.substr(0, root_off);
    std::size_t tag_end_mark = self_closing ? open_tag.size() - 2 : open_tag.size() - 1;
    std::size_t pos = 0;
    while (pos < tag_end_mark) {
        auto sp = open_tag.find_first_of(" \t\r\n", pos);
        if (sp == Text::npos || sp >= tag_end_mark) {
            w << open_tag.substr(pos, tag_end_mark - pos);
            break;
        }
        w << open_tag.substr(pos, sp - pos);
        std::size_t ws_end = open_tag.find_first_not_of(" \t\r\n", sp);
        if (ws_end == Text::npos || ws_end >= tag_end_mark) {
            w << open_tag.substr(sp, tag_end_mark - sp);
            break;
        }
        auto eq = open_tag.find('=', ws_end);
        if (eq == Text::npos || eq >= tag_end_mark) {
            w << open_tag.substr(sp, tag_end_mark - sp);
            break;
        }
        Text aname = open_tag.substr(ws_end, eq - ws_end);
        std::size_t qpos = eq + 1;
        if (qpos >= tag_end_mark || (open_tag[qpos] != '"' && open_tag[qpos] != '\'')) {
            w << open_tag.substr(sp, qpos - sp);
            pos = qpos;
            continue;
        }
        char q = open_tag[qpos];
        auto qe = open_tag.find(q, qpos + 1);
        if (qe == Text::npos || qe >= tag_end_mark) return std::unexpected(InternalError::InvalidXml);
        if (aname != "show") w << open_tag.substr(sp, qe + 1 - sp);
        pos = qe + 1;
    }
    if (hidden) w << " show=\"0\"";
    w << (self_closing ? "/>" : ">");
    w << xml.substr(after_gt);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    return write_xml(writer, slide_uri, w.text(), cancel).transform([] { return 1u; });
}

// ---------------------------------------------------------------------------
// 8. deck.slides.set_slide_background
// ---------------------------------------------------------------------------
auto Document::set_deck_slide_background(HybridTxEngine* writer, const DeckSlideBackgroundSpec& spec,
                                         Cancel cancel) noexcept -> Expected<uint32_t> {
    using namespace deck_detail;
    using namespace deck_detail::slides;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    Text kind = spec.has_kind ? spec.kind : Text{};
    if (kind.empty()) kind = (spec.has_start || spec.has_end) ? Text{"gradient"} : Text{"solid"};

    const bool is_clear = eq_ascii(kind, "none") || eq_ascii(kind, "inherit") || eq_ascii(kind, "clear");
    const bool is_grad = eq_ascii(kind, "gradient");
    const bool is_solid = eq_ascii(kind, "solid");
    if (!is_clear && !is_grad && !is_solid) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    Text start_hex{}, end_hex{}, solid_hex{};
    int32_t grad_ang = 5400000; // 90 deg
    bool has_alpha = false;
    int32_t alpha_val = 100000;

    if (is_grad) {
        if (spec.has_start) {
            Text n{};
            if (!parse_hex_color(spec.start, n)) return std::unexpected(InternalError::InvalidArgument);
            auto h = copy_upper_hex6(arena, n);
            if (!h) return std::unexpected(h.error());
            start_hex = *h;
        } else start_hex = "FFFFFF";
        if (spec.has_end) {
            Text n{};
            if (!parse_hex_color(spec.end, n)) return std::unexpected(InternalError::InvalidArgument);
            auto h = copy_upper_hex6(arena, n);
            if (!h) return std::unexpected(h.error());
            end_hex = *h;
        } else end_hex = "000000";
        if (spec.has_angle_deg) {
            if (!std::isfinite(spec.angle_deg)) return std::unexpected(InternalError::InvalidArgument);
            grad_ang = static_cast<int32_t>(std::llround(spec.angle_deg * 60000.0));
        }
    } else if (is_solid) {
        if (!spec.has_color_rgba8) return std::unexpected(InternalError::InvalidArgument);
        char hexbuf[7];
        format_rgba_hex6(spec.color_rgba8, hexbuf);
        auto h = copy_text(arena, Text{hexbuf, 6});
        if (!h) return std::unexpected(h.error());
        solid_hex = *h;
        if (spec.has_alpha_pct100k) {
            if (spec.alpha_pct100k < 0 || spec.alpha_pct100k > 100000)
                return std::unexpected(InternalError::InvalidArgument);
            has_alpha = true;
            alpha_val = spec.alpha_pct100k;
        } else if ((spec.color_rgba8 & 0xFFu) != 0xFFu) {
            has_alpha = true;
            alpha_val = static_cast<int32_t>(std::llround((spec.color_rgba8 & 0xFFu) * 100000.0 / 255.0));
        }
    }

    Blob pres_xml_holder{};
    PresentationInfo info(env);
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml_holder, cancel); !r)
        return std::unexpected(r.error());
    uint32_t idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, idx); !r) return std::unexpected(r.error());
    const Text slide_uri = info.resolve_slide_uri(idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, cancel);
    if (!sblob) return std::unexpected(sblob.error());
    Text xml = sblob->text();

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_csld = false, in_bg = false, has_bg = false, has_sptree = false;
    std::size_t bg_start = 0, bg_end = 0, sptree_start = 0, csld_inner_start = 0;
    Text pres_pfx = "p", draw_pfx = "a";
    bool has_draw_ns = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "sld") {
                auto p = copy_text(arena, raw_tag_prefix(ev->bytes));
                if (!p) return std::unexpected(p.error());
                pres_pfx = *p;
                has_draw_ns = (ev->bytes.find("xmlns:a=") != Text::npos);
            } else if (ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                in_csld = true;
                std::size_t agt = 0;
                bool sc = false;
                if (!find_start_tag_end(xml, off, agt, sc)) return std::unexpected(InternalError::InvalidXml);
                csld_inner_start = agt;
            } else if (in_csld && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "bg") {
                in_bg = true;
                has_bg = true;
                bg_start = off;
            } else if (in_csld && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "spTree" && !has_sptree) {
                has_sptree = true;
                sptree_start = off;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_bg && ev->depth == 3 && is_pres_ns(ev->ns()) && ev->local() == "bg") {
                bg_end = off + ev->bytes.size();
                in_bg = false;
            } else if (in_csld && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "cSld") {
                in_csld = false;
            }
        }
    }
    if (csld_inner_start == 0) return std::unexpected(InternalError::InvalidArgument);

    Writer bgw(env);
    if (!is_clear) {
        bgw << "<";
        write_qname(bgw, pres_pfx, "bg");
        if (!has_draw_ns) bgw << R"( xmlns:a=")" << (info.strict ? kDrawStrictNs : kDrawNs) << R"(")";
        bgw << "><";
        write_qname(bgw, pres_pfx, "bgPr");
        bgw << ">";
        if (is_grad) {
            bgw << "<" << draw_pfx << ":gradFill><" << draw_pfx << ":gsLst>"
                << "<" << draw_pfx << ":gs pos=\"0\"><" << draw_pfx << ":srgbClr val=\"" << start_hex << "\"/></" << draw_pfx << ":gs>"
                << "<" << draw_pfx << ":gs pos=\"100000\"><" << draw_pfx << ":srgbClr val=\"" << end_hex << "\"/></" << draw_pfx << ":gs>"
                << "</" << draw_pfx << ":gsLst><" << draw_pfx << ":lin ang=\"" << grad_ang << "\"/></" << draw_pfx << ":gradFill>";
        } else {
            bgw << "<" << draw_pfx << ":solidFill><" << draw_pfx << ":srgbClr val=\"" << solid_hex << "\"";
            if (has_alpha) {
                bgw << "><" << draw_pfx << ":alpha val=\"" << alpha_val << "\"/></" << draw_pfx << ":srgbClr>";
            } else {
                bgw << "/>";
            }
            bgw << "</" << draw_pfx << ":solidFill>";
        }
        bgw << "<" << draw_pfx << ":effectLst/></";
        write_qname(bgw, pres_pfx, "bgPr");
        bgw << "></";
        write_qname(bgw, pres_pfx, "bg");
        bgw << ">";
    }
    if (!bgw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer out(env);
    if (has_bg) {
        out << xml.substr(0, bg_start) << bgw.text() << xml.substr(bg_end);
    } else if (has_sptree) {
        out << xml.substr(0, sptree_start) << bgw.text() << xml.substr(sptree_start);
    } else {
        out << xml.substr(0, csld_inner_start) << bgw.text() << xml.substr(csld_inner_start);
    }
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, out.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    return write_xml(writer, slide_uri, out.text(), cancel).transform([] { return 1u; });
}

} // namespace ox

#endif // OPENXML_ENABLE_DECK
