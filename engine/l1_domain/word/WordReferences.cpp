/**
 * @file WordReferences.cpp
 * @brief Validate references and author tables of contents, notes and captions.
 */

#include "FieldScan.hpp"

namespace ox::word_styles {

auto bookmark_labels(const Document& doc, SlabArena& arena, Vec<DocBookmarkRec>& bookmarks) noexcept -> Expected<void> {
    WordInspectNumberingResult numbers(doc.env);
    if (auto r = doc.inspect_word_numbering({}, false, 0, false, 0, true, true, numbers); !r) return r;
    struct Counter { std::array<uint32_t, 9> count{}; };
    Vec<Counter> counters(doc.env.memory, Budget::staging);
    for (size_t i = 0; i < numbers.definitions.size(); ++i) if (!counters.push({})) return word::budget;
    for (size_t i = 0; i < numbers.paragraphs.size(); ++i) {
        const auto& p = numbers.paragraphs[i];
        if (!p.numbered || p.ilvl > 8) continue;
        size_t d = 0;
        while (d < numbers.definitions.size() && numbers.definitions[d].num_id != p.num_id) ++d;
        if (d == numbers.definitions.size()) continue;
        auto& count = counters[d].count;
        ++count[p.ilvl];
        for (auto k = p.ilvl + 1; k < count.size(); ++k) count[k] = 0;
        const auto& def = numbers.definitions[d];
        auto level = [&](uint32_t n) -> const WordNumberingLevelInfo* {
            for (uint32_t k = 0; k < def.level_count; ++k) {
                const auto& l = numbers.levels[def.first_level+k];
                if (l.ilvl == n) return &l;
            }
            return nullptr;
        };
        const auto* active = level(p.ilvl);
        if (!active || active->text.empty()) continue;
        for (size_t j = 0; j < bookmarks.size(); ++j) {
            auto& bm = bookmarks[j];
            if (bm.paragraph != i || bm.text.empty()) continue;
            Writer label(doc.env);
            Text pattern = active->text;
            bool resolved = true;
            while (!pattern.empty()) {
                auto pos = pattern.find('%');
                label << pattern.substr(0, pos);
                if (pos == Text::npos) break;
                if (pos + 1 >= pattern.size() || pattern[pos+1] < '1' || pattern[pos+1] > '9') {
                    resolved = false;
                    break;
                }
                unsigned n = pattern[pos+1] - '1';
                auto l = level(n);
                if (!l || l->format != "decimal" || !count[n]) { resolved = false; break; }
                label << uint64_t(l->start) + count[n] - 1;
                pattern.remove_prefix(pos + 2);
            }
            if (!label.good()) return word::budget;
            if (!resolved) continue;
            Text value = trim_ascii(label.text());
            if (value.ends_with('.')) value.remove_suffix(1);
            auto kept = word::copy(arena, value);
            if (!kept) return std::unexpected(kept.error());
            bm.label = *kept;
        }
    }
    return {};
}

} // namespace ox::word_styles

namespace ox {

// ===========================================================================
// 8) word.styles.validate_references
// ===========================================================================

auto Document::validate_word_references(bool check_stale_labels, WordValidateReferencesResult& out) const noexcept
    -> Expected<void> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    auto doc_uri = resolve_word_document_uri(*this, out.arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    // 1. Collect bookmarks (supporting nested/overlapping w:id) + note references
    Vec<DocBookmarkRec> bookmarks(env.memory, Budget::staging);
    Vec<uint32_t> footnote_refs(env.memory, Budget::staging);
    Vec<uint32_t> endnote_refs(env.memory, Budget::staging);
    if (auto r = collect_document_bookmarks(env, doc_xml, out.arena, bookmarks, &footnote_refs, &endnote_refs, cancel); !r) {
        return r;
    }

    auto find_bookmark = [&](Text name) -> const DocBookmarkRec* {
        for (std::size_t i = 0; i < bookmarks.size(); ++i) {
            if (eq_ascii(bookmarks[i].name, name)) return &bookmarks[i];
        }
        return nullptr;
    };

    // 2. Validate REF, NOTEREF and PAGEREF fields
    Vec<ScannedField> fields(env.memory, Budget::staging);
    if (auto r = scan_document_fields(env, doc_xml, out.arena, fields, cancel); !r) return r;
    out.total_fields = static_cast<uint32_t>(fields.size());
    if (check_stale_labels) for (size_t i = 0; i < fields.size(); ++i) {
        if (!fields[i].code.numbered) continue;
        if (auto r = bookmark_labels(*this, out.arena, bookmarks); !r) return r;
        break;
    }

    for (std::size_t i = 0; i < fields.size(); ++i) {
        const auto& sf = fields[i];
        if (!sf.code.reference()) continue;
        const Text target = sf.code.target;
        auto fid = format_text(out.arena, "f:", sf.field_index);
        if (!fid) return std::unexpected(fid.error());
        auto tgt = copy_text(out.arena, target);
        if (!tgt) return std::unexpected(tgt.error());

        const DocBookmarkRec* bm = find_bookmark(target);
        if (!bm) {
            ++out.broken_count;
            WordReferenceIssue iss{*fid, "broken_bookmark", *tgt, "Referenced bookmark does not exist"};
            if (!out.issues.push(iss)) return std::unexpected(InternalError::BudgetExceeded);
        } else if (trim_ascii(sf.cached_text).empty() || (sf.is_complex && !sf.has_separate)) {
            ++out.empty_count;
            WordReferenceIssue iss{*fid, "empty_cached_result", *tgt, "Reference has no cached display text"};
            if (!out.issues.push(iss)) return std::unexpected(InternalError::BudgetExceeded);
        } else if (check_stale_labels && eq_ascii(sf.code.type, "REF") && !sf.multiline) {
            const bool numbered = sf.code.numbered;
            Text expected = numbered ? bm->label : bm->text;
            Text cached = trim_ascii(sf.cached_text);
            if (numbered && cached.ends_with('.')) cached.remove_suffix(1);
            if (expected.empty() || expected == cached) continue;
            ++out.stale_count;
            WordReferenceIssue iss{*fid, "stale_label", *tgt, "Cached REF label differs from the bookmark target"};
            if (!out.issues.push(iss)) return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    // 3. Validate footnoteReference / endnoteReference against footnotes.xml / endnotes.xml
    auto check_notes = [&](const Vec<uint32_t>& refs, Text kind, Text note_tag, Text kind_label) -> Expected<void> {
        if (refs.size() == 0) return {};
        Vec<uint32_t> defined_ids(env.memory, Budget::staging);
        auto nuri = word::relationship(*this, out.arena, *doc_uri, kind);
        if (!nuri) return std::unexpected(nuri.error());
        if (!nuri->empty()) {
            auto nb = part(*nuri, cancel);
            if (nb) {
                word::Xml notes(*this, out.arena);
                if (auto r = notes.parse(nb->text()); !r) return r;
                if (!notes[0].is(kind)) return word::bad_xml;
                for (auto i = 1u; i < notes[0].next; i = notes[i].next) {
                    int32_t id{};
                    if (!notes[i].is(note_tag) || !parse_i32(notes.w(i, "id"), id)) continue;
                    const Text ntype = notes.w(i, "type");
                    if (id <= 0 || (!ntype.empty() && !eq_ascii(ntype, "normal"))) continue;
                    if (!defined_ids.push(static_cast<uint32_t>(id))) return word::budget;
                }
            } else if (nb.error() != InternalError::Stale) return std::unexpected(nb.error());
        }
        for (std::size_t i = 0; i < refs.size(); ++i) {
            bool found = false;
            for (std::size_t j = 0; j < defined_ids.size(); ++j) {
                if (defined_ids[j] == refs[i]) { found = true; break; }
            }
            if (!found) {
                ++out.broken_count;
                auto tgt = format_text(out.arena, "", refs[i]);
                if (!tgt) return std::unexpected(tgt.error());
                WordReferenceIssue iss{"", kind_label, *tgt, "Referenced note ID not found in notes part"};
                if (!out.issues.push(iss)) return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        return {};
    };

    if (auto r = check_notes(footnote_refs, "footnotes", "footnote", "broken_footnote"); !r) return r;
    if (auto r = check_notes(endnote_refs, "endnotes", "endnote", "broken_endnote"); !r) return r;

    out.valid = (out.broken_count == 0 && out.stale_count == 0);
    return {};
}

// ===========================================================================
// 9) word.styles.add_toc
// ===========================================================================

auto Document::add_word_toc(HybridTxEngine* writer, const WordAddTocOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (!opt.position.empty()) {
        const bool anchored = !opt.anchor.empty();
        if (anchored ? (!eq_ascii(opt.position, "before") && !eq_ascii(opt.position, "after"))
                     : (!eq_ascii(opt.position, "start") && !eq_ascii(opt.position, "end")))
            return std::unexpected(InternalError::InvalidArgument);
    }
    const uint32_t min_lv = opt.min_level == 0 ? 1u : opt.min_level;
    const uint32_t max_lv = opt.max_level == 0 ? 3u : opt.max_level;
    if (min_lv > max_lv || max_lv > 9u) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    Text body_ns = kWordNs;
    Text body_prefix{};
    opc::ParagraphIds ids(env.memory);
    if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, body_end, cancel, &body_ns, &body_prefix, &ids); !r) {
        return std::unexpected(r.error());
    }

    // Locate <w:body ...> open-tag end for position="start" when the body starts with a table.
    std::size_t body_start_off = body_end;
    {
        StylePull pull;
        if (auto r = pull.open(env.memory, doc_xml, {.cancel = cancel}); r) {
            const char* const base = doc_xml.data();
            for (;;) {
                auto e = pull.next();
                if (!e || e->kind == Kind::Finished) break;
                if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "body") {
                    body_start_off = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                    break;
                }
            }
        }
    }

    // Determine insertion byte offset
    std::size_t ins_off = body_end;
    const Text pos = opt.position.empty() ? Text("start") : opt.position;
    if (!opt.before.empty() || !opt.after.empty() || !opt.anchor.empty()) {
        const Text target = !opt.before.empty() ? opt.before : (!opt.after.empty() ? opt.after : opt.anchor);
        uint32_t pidx = 0;
        bool found = false;
        bool found_in_table = false;
        if (auto idx = resolve_para_index(paras, target); idx) {
            if (paras[*idx].in_table) return std::unexpected(InternalError::InvalidArgument);
            pidx = *idx;
            found = true;
        } else if (idx.error() == InternalError::Conflict || opc::ParagraphIds::parse(target)) {
            return std::unexpected(idx.error());
        } else {
            for (std::size_t i = 0; i < paras.size(); ++i) {
                if (paras[i].plain_text.find(target) != Text::npos) {
                    if (paras[i].in_table) { found_in_table = true; continue; }
                    pidx = static_cast<uint32_t>(i);
                    found = true;
                    break;
                }
            }
        }
        if (!found) return std::unexpected(found_in_table ? InternalError::InvalidArgument : InternalError::Stale);
        const bool place_after = !opt.after.empty() || eq_ascii(pos, "after");
        ins_off = place_after ? paras[pidx].end_byte : paras[pidx].start_byte;
    } else if (eq_ascii(pos, "start")) {
        ins_off = (paras.size() > 0 && !paras[0].in_table) ? paras[0].start_byte : body_start_off;
    } else {
        ins_off = body_end;
    }

    // Build TOC instruction: TOC \o "1-3" \h \z \u (or \n when !show_page_numbers)
    char instr_buf[96];
    const int n = std::snprintf(instr_buf, sizeof(instr_buf), "TOC \\o \"%u-%u\"%s%s \\z \\u",
                                min_lv, max_lv,
                                opt.hyperlinks ? " \\h" : "",
                                opt.show_page_numbers ? "" : " \\n");
    const Text toc_instr(instr_buf, static_cast<std::size_t>(n > 0 ? n : 0));

    const Text pfx = expanded_word_prefix(body_prefix);
    const Text emit_ns = body_prefix.empty() ? body_ns : Text{};
    Writer block(env);
    const Text title_style = opt.title_style.empty() ? Text("TOCHeading") : opt.title_style;
    const Text title_text = opt.has_title_text ? opt.title_text : Text("Table of Contents");
    if (!title_text.empty()) {
        write_word_start(block, pfx, "p");
        if (auto r = word::author_id(block, pfx, ids, arena); !r) return std::unexpected(r.error());
        if (body_prefix.empty()) write_xmlns_word(block, body_ns);
        block << ">";
        write_word_start(block, pfx, "pPr");
        block << ">";
        write_word_start(block, pfx, "pStyle");
        block << " ";
        write_word_attr(block, pfx, "val");
        block << "=\"";
        write_xml_escaped(block, title_style);
        block << "\"/>";
        write_word_end(block, pfx, "pPr");
        write_run_start(block, pfx, {});
        write_word_start(block, pfx, "t");
        block << ">";
        write_xml_escaped(block, title_text);
        write_word_end(block, pfx, "t");
        write_run_close_tag(block, pfx);
        write_word_end(block, pfx, "p");
    }
    write_word_start(block, pfx, "p");
    if (auto r = word::author_id(block, pfx, ids, arena); !r) return std::unexpected(r.error());
    if (body_prefix.empty()) write_xmlns_word(block, body_ns);
    block << ">";
    write_complex_field_runs(block, pfx, emit_ns, toc_instr, "Update table of contents");
    write_word_end(block, pfx, "p");
    if (!block.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer doc_out(env);
    doc_out.reserve(doc_xml.size() + block.text().size() + 32);
    doc_out << doc_xml.substr(0, ins_off) << block.text() << doc_xml.substr(ins_off);
    if (!doc_out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = validate_xml_well_formed(env, doc_out.text(), cancel); !v) return std::unexpected(v.error());

    // Prepare settings.xml candidate upfront when update_fields_on_open is requested
    bool need_settings_write = false;
    Text set_uri_str{};
    Writer set_out(env);
    if (opt.update_fields_on_open) {
        const Text settings_type = body_ns == kWordStrictNs
            ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/settings") : kSettingsRelType;
        auto set_uri = resolve_word_rel_target(*this, arena, *doc_uri, settings_type, "settings.xml", cancel);
        if (!set_uri) return std::unexpected(set_uri.error());
        set_uri_str = *set_uri;
        if (auto sb = part(*set_uri, cancel); sb) {
            const Text sxml = sb->text();
            StylePull pull;
            if (auto r = pull.open(env.memory, sxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
            const char* const sbase = sxml.data();
            Text settings_ns{};
            Text settings_prefix{};
            ElementSpan settings_root{};
            std::size_t uf_start = 0, uf_end = 0;
            for (;;) {
                auto e = pull.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (!is_word_ns(e->ns())) continue;
                const auto offset = static_cast<std::size_t>(e->bytes.data() - sbase);
                if (e->depth == 1 && e->local() == "settings") {
                    if (e->kind == Kind::Start) {
                        settings_ns = e->ns() == kWordStrictNs ? kWordStrictNs : kWordNs;
                        const auto colon = e->bytes.find(':');
                        const auto name_end = e->bytes.find_first_of(" />\t\r\n", 1);
                        auto spfx = copy_text(arena, colon != Text::npos && colon < name_end
                                                     ? e->bytes.substr(1, colon - 1) : Text{});
                        if (!spfx) return std::unexpected(spfx.error());
                        settings_prefix = *spfx;
                        settings_root.start_byte = offset;
                    } else if (e->kind == Kind::End) {
                        settings_root.end_tag_start_byte = offset;
                        settings_root.end_byte = offset + e->bytes.size();
                        settings_root.is_self_closing = e->bytes.empty();
                    }
                } else if (e->depth == 2 && e->local() == "updateFields") {
                    if (e->kind == Kind::Start) {
                        if (uf_end) return std::unexpected(InternalError::Conflict);
                        uf_start = offset;
                    } else if (e->kind == Kind::End) {
                        uf_end = offset + e->bytes.size();
                    }
                }
            }
            if (!settings_root.end_byte) return std::unexpected(InternalError::InvalidXml);
            const Text spfx = expanded_word_prefix(settings_prefix);
            Writer update(env);
            write_word_start(update, spfx, "updateFields");
            if (settings_prefix.empty()) write_xmlns_word(update, settings_ns);
            update << " ";
            write_word_attr(update, spfx, "val");
            update << "=\"true\"/>";
            if (!update.good()) return std::unexpected(InternalError::BudgetExceeded);
            if (uf_end) {
                set_out << sxml.substr(0, uf_start) << update.text() << sxml.substr(uf_end);
            } else if (auto r = append_element_content(sxml, settings_root, update.text(), set_out); !r) {
                return std::unexpected(r.error());
            }
            need_settings_write = true;
        } else {
            const Text spfx = expanded_word_prefix(body_prefix);
            set_out << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                    << "<" << spfx << ":settings xmlns:" << spfx << "=\"" << body_ns << "\">"
                    << "<" << spfx << ":updateFields " << spfx << R"(:val="true"/></)"
                    << spfx << ":settings>";
            need_settings_write = true;
        }
        if (need_settings_write) {
            if (!set_out.good()) return std::unexpected(InternalError::BudgetExceeded);
            if (auto v = validate_xml_well_formed(env, set_out.text(), cancel); !v) return std::unexpected(v.error());
        }
    }

    if (!need_settings_write) {
        if (auto r = write_xml(writer, *doc_uri, doc_out.text(), cancel); !r) return std::unexpected(r.error());
        return 1u;
    }
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    if (auto r = candidate.write_xml(nullptr, *doc_uri, doc_out.text(), cancel); !r) return std::unexpected(r.error());
    const Text type = body_ns == kWordStrictNs ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/settings")
                                               : kSettingsRelType;
    if (auto r = write_or_create_word_part(candidate, candidate.parts_, nullptr, *doc_uri, set_uri_str,
                                            "settings.xml", type, kSettingsContentType, set_out.text(), cancel); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}

// ===========================================================================
// 10) word.styles.add_footnote
// ===========================================================================

auto Document::add_word_footnote(HybridTxEngine* writer, const WordAddFootnoteOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.body_text.empty()) return std::unexpected(InternalError::InvalidArgument);

    const bool is_endnote = eq_ascii(opt.kind, "endnote");
    if (!opt.kind.empty() && !is_endnote && !eq_ascii(opt.kind, "footnote")) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    Text body_ns = kWordNs;
    Text body_prefix{};
    if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, body_end, cancel, &body_ns, &body_prefix); !r) {
        return std::unexpected(r.error());
    }

    uint32_t target_p = UINT32_MAX;
    for (std::size_t i = 0; i < paras.size(); ++i) {
        if (paras[i].plain_text.find(opt.body_text) != Text::npos) {
            // The selector denotes the first match. Later REF caches can repeat the same text.
            target_p = static_cast<uint32_t>(i);
            break;
        }
    }
    if (target_p == UINT32_MAX) return std::unexpected(InternalError::Stale);

    const Text rel_type = body_ns == kWordStrictNs
        ? (is_endnote ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/endnotes")
                      : Text("http://purl.oclc.org/ooxml/officeDocument/relationships/footnotes"))
        : (is_endnote ? kEndnotesRelType : kFootnotesRelType);
    const Text target_rel = is_endnote ? Text("endnotes.xml") : Text("footnotes.xml");
    const Text content_type = is_endnote ? kEndnotesContentType : kFootnotesContentType;
    const Text root_tag = is_endnote ? Text("endnotes") : Text("footnotes");
    const Text item_tag = is_endnote ? Text("endnote") : Text("footnote");
    const Text ref_tag = is_endnote ? Text("endnoteReference") : Text("footnoteReference");
    const Text ref_style = is_endnote ? Text("EndnoteReference") : Text("FootnoteReference");

    auto notes_uri = resolve_word_rel_target(*this, arena, *doc_uri, rel_type, target_rel, cancel);
    if (!notes_uri) return std::unexpected(notes_uri.error());

    uint32_t next_id = 2u;
    Blob notes_blob{};
    Text notes_xml{};
    Text notes_ns = body_ns;
    Text notes_prefix = body_prefix;
    ElementSpan notes_root{};
    if (auto nb = part(*notes_uri, cancel); nb) {
        notes_blob = std::move(*nb);
        notes_xml = notes_blob.text();
        StylePull pull;
        if (auto r = pull.open(env.memory, notes_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (!is_word_ns(e->ns())) continue;
            if (e->depth == 1 && e->local() == root_tag) {
                const auto offset = static_cast<std::size_t>(e->bytes.data() - notes_xml.data());
                if (e->kind == Kind::Start) {
                    notes_ns = e->ns() == kWordStrictNs ? kWordStrictNs : kWordNs;
                    const auto colon = e->bytes.find(':');
                    const auto name_end = e->bytes.find_first_of(" />\t\r\n", 1);
                    auto prefix = copy_text(arena, colon != Text::npos && colon < name_end
                                                    ? e->bytes.substr(1, colon - 1) : Text{});
                    if (!prefix) return std::unexpected(prefix.error());
                    notes_prefix = *prefix;
                    notes_root.start_byte = offset;
                } else if (e->kind == Kind::End) {
                    notes_root.end_tag_start_byte = offset;
                    notes_root.end_byte = offset + e->bytes.size();
                    notes_root.is_self_closing = e->bytes.empty();
                }
            } else if (e->kind == Kind::Start && e->depth == 2 && e->local() == item_tag) {
                int32_t id = 0;
                if (parse_i32(w_attr(*e, "id"), id) && id > 0 && static_cast<uint32_t>(id) >= next_id) {
                    if (id == INT32_MAX) return std::unexpected(InternalError::Conflict);
                    next_id = static_cast<uint32_t>(id) + 1u;
                }
            }
        }
        if (!notes_root.end_byte) return std::unexpected(InternalError::InvalidXml);
    }

    // Build note entry XML and full notes candidate.
    // When creating a new notes part, always use "w" to match the root <w:footnotes xmlns:w="..."> wrapper.
    const bool notes_creating = notes_xml.empty();
    const Text npfx = notes_creating ? Text("w") : expanded_word_prefix(notes_prefix);
    const bool notes_need_ns = !notes_creating && notes_prefix.empty();
    Writer note_entry(env);
    write_word_start(note_entry, npfx, item_tag);
    if (notes_need_ns) write_xmlns_word(note_entry, notes_ns);
    note_entry << " ";
    write_word_attr(note_entry, npfx, "id");
    note_entry << "=\"" << next_id << "\">";
    write_word_start(note_entry, npfx, "p");
    note_entry << ">";
    write_run_start(note_entry, npfx);
    write_word_start(note_entry, npfx, "rPr");
    note_entry << ">";
    write_word_start(note_entry, npfx, "rStyle");
    note_entry << " ";
    write_word_attr(note_entry, npfx, "val");
    note_entry << "=\"" << ref_style << "\"/>";
    write_word_end(note_entry, npfx, "rPr");
    write_word_start(note_entry, npfx, item_tag);
    note_entry << "Ref/>";
    write_run_close_tag(note_entry, npfx);
    write_run_start(note_entry, npfx);
    write_word_start(note_entry, npfx, "t");
    note_entry << R"( xml:space="preserve"> )";
    write_xml_escaped(note_entry, opt.text);
    write_word_end(note_entry, npfx, "t");
    write_run_close_tag(note_entry, npfx);
    write_word_end(note_entry, npfx, "p");
    write_word_end(note_entry, npfx, item_tag);
    if (!note_entry.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer notes_out(env);
    if (!notes_creating) {
        if (auto r = append_element_content(notes_xml, notes_root, note_entry.text(), notes_out); !r) {
            return std::unexpected(r.error());
        }
    } else {
        if (!parts_) return std::unexpected(InternalError::InvalidArgument);
        notes_out << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                  << "<w:" << root_tag << " xmlns:w=\"" << notes_ns << "\">"
                  << "<w:" << item_tag << R"( w:type="separator" w:id="0"><w:p><w:r><w:separator/></w:r></w:p></w:)" << item_tag << ">"
                  << "<w:" << item_tag << R"( w:type="continuationSeparator" w:id="1"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:)" << item_tag << ">"
                  << note_entry.text()
                  << "</w:" << root_tag << ">";
    }
    if (!notes_out.good()) return std::unexpected(InternalError::BudgetExceeded);

    // Build document candidate with reference run appended before target paragraph closing tag
    const Text bpfx = expanded_word_prefix(body_prefix);
    Writer ref_run(env);
    write_run_start(ref_run, body_prefix, body_prefix.empty() ? body_ns : Text{});
    write_word_start(ref_run, bpfx, "rPr");
    ref_run << ">";
    write_word_start(ref_run, bpfx, "rStyle");
    ref_run << " ";
    write_word_attr(ref_run, bpfx, "val");
    ref_run << "=\"" << ref_style << "\"/>";
    write_word_end(ref_run, bpfx, "rPr");
    write_word_start(ref_run, bpfx, ref_tag);
    ref_run << " ";
    write_word_attr(ref_run, bpfx, "id");
    ref_run << "=\"" << next_id << "\"/>";
    write_run_close_tag(ref_run, bpfx);
    if (!ref_run.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer doc_out(env);
    if (auto r = append_element_content(doc_xml, paras[target_p], ref_run.text(), doc_out); !r) {
        return std::unexpected(r.error());
    }

    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    if (auto r = candidate.write_xml(nullptr, *doc_uri, doc_out.text(), cancel); !r) return std::unexpected(r.error());
    if (auto r = write_or_create_word_part(candidate, candidate.parts_, nullptr, *doc_uri, *notes_uri, target_rel,
                                            rel_type, content_type, notes_out.text(), cancel); !r)
        return std::unexpected(r.error());
    if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
    return 1u;
}

// ===========================================================================
// 11) word.styles.add_caption
// ===========================================================================

auto Document::add_word_caption(HybridTxEngine* writer, const WordAddCaptionOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.kind.empty() && opt.cross_ref_target.empty()) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    Text body_ns = kWordNs;
    Text body_prefix{};
    opc::ParagraphIds ids(env.memory);
    if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, body_end, cancel, &body_ns, &body_prefix, &ids); !r) {
        return std::unexpected(r.error());
    }

    Vec<ScannedField> fields(env.memory, Budget::staging);
    if (auto r = scan_document_fields(env, doc_xml, arena, fields, cancel); !r) return std::unexpected(r.error());

    Vec<DocBookmarkRec> bookmarks(env.memory, Budget::staging);
    if (auto r = collect_document_bookmarks(env, doc_xml, arena, bookmarks, nullptr, nullptr, cancel); !r) {
        return std::unexpected(r.error());
    }

    const Text bpfx = expanded_word_prefix(body_prefix);
    const Text emit_ns = body_prefix.empty() ? body_ns : Text{};
    Writer cap(env);
    if (!opt.kind.empty()) {
        uint32_t seq_num = 1u;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& code = fields[i].code;
            if (eq_ascii(code.type, "SEQ") && eq_ascii(code.target, opt.kind)) ++seq_num;
        }
        // Allocate collision-free bookmark w:id and _RefCapN name against all existing bookmarks.
        uint32_t max_bm_id = 0u;
        for (std::size_t i = 0; i < bookmarks.size(); ++i) {
            if (bookmarks[i].has_id && bookmarks[i].id > max_bm_id) max_bm_id = bookmarks[i].id;
        }
        if (max_bm_id == UINT32_MAX) return std::unexpected(InternalError::Conflict);
        const uint32_t bm_id = max_bm_id + 1u;
        uint32_t name_seq = bm_id;
        char bm_name[32];
        for (;;) {
            std::snprintf(bm_name, sizeof(bm_name), "_RefCap%u", name_seq);
            bool collides = false;
            for (std::size_t i = 0; i < bookmarks.size(); ++i) {
                if (bookmarks[i].name == Text(bm_name)) { collides = true; break; }
            }
            if (!collides) break;
            if (name_seq == UINT32_MAX) return std::unexpected(InternalError::Conflict);
            ++name_seq;
        }
        char seq_buf[16];
        std::snprintf(seq_buf, sizeof(seq_buf), "%u", seq_num);
        Writer instruction(env);
        instruction << "SEQ " << opt.kind << " \\* ARABIC";
        if (!instruction.good()) return std::unexpected(InternalError::BudgetExceeded);

        write_word_start(cap, bpfx, "p");
        if (auto r = word::author_id(cap, bpfx, ids, arena); !r) return std::unexpected(r.error());
        if (body_prefix.empty()) write_xmlns_word(cap, body_ns);
        cap << ">";
        write_word_start(cap, bpfx, "pPr");
        cap << ">";
        write_word_start(cap, bpfx, "pStyle");
        cap << " ";
        write_word_attr(cap, bpfx, "val");
        cap << R"(="Caption"/>)";
        write_word_end(cap, bpfx, "pPr");
        write_word_start(cap, bpfx, "bookmarkStart");
        cap << " ";
        write_word_attr(cap, bpfx, "id");
        cap << "=\"" << bm_id << "\" ";
        write_word_attr(cap, bpfx, "name");
        cap << "=\"" << Text(bm_name) << "\"/>";
        write_run_start(cap, bpfx);
        write_word_start(cap, bpfx, "t");
        cap << R"( xml:space="preserve">)";
        write_xml_escaped(cap, opt.kind);
        cap << " ";
        if (opt.chapter_numbered && opt.has_chapter_number) {
            cap << opt.chapter_number << "-";
        }
        write_word_end(cap, bpfx, "t");
        write_run_close_tag(cap, bpfx);
        write_complex_field_runs(cap, bpfx, emit_ns, instruction.text(), Text(seq_buf));
        write_word_start(cap, bpfx, "bookmarkEnd");
        cap << " ";
        write_word_attr(cap, bpfx, "id");
        cap << "=\"" << bm_id << "\"/>";
        if (!opt.description.empty()) {
            write_run_start(cap, bpfx);
            write_word_start(cap, bpfx, "t");
            cap << R"( xml:space="preserve">: )";
            write_xml_escaped(cap, opt.description);
            write_word_end(cap, bpfx, "t");
            write_run_close_tag(cap, bpfx);
        }
        write_word_end(cap, bpfx, "p");
    } else {
        // Cross-reference paragraph: populate cached label from target bookmark text when available.
        Text cached_label = opt.cross_ref_target;
        for (std::size_t i = 0; i < bookmarks.size(); ++i) {
            if (bookmarks[i].name == opt.cross_ref_target && !bookmarks[i].text.empty()) {
                cached_label = bookmarks[i].text;
                break;
            }
        }
        Writer instr(env);
        instr << "REF " << opt.cross_ref_target << " \\h";
        write_word_start(cap, bpfx, "p");
        if (auto r = word::author_id(cap, bpfx, ids, arena); !r) return std::unexpected(r.error());
        if (body_prefix.empty()) write_xmlns_word(cap, body_ns);
        cap << ">";
        if (!opt.cross_ref_prefix.empty()) {
            write_run_start(cap, bpfx);
            write_word_start(cap, bpfx, "t");
            cap << R"( xml:space="preserve">)";
            write_xml_escaped(cap, opt.cross_ref_prefix);
            write_word_end(cap, bpfx, "t");
            write_run_close_tag(cap, bpfx);
        }
        write_complex_field_runs(cap, bpfx, emit_ns, instr.text(), cached_label);
        write_word_end(cap, bpfx, "p");
    }

    if (!cap.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto r = splice_and_commit(*this, writer, *doc_uri, doc_xml, body_end, body_end, cap.text()); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

} // namespace ox
