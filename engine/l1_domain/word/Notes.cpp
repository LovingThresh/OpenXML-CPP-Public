/**
 * @file Notes.cpp
 * @brief WordprocessingML footnote and endnote inspection, creation, update, and deletion with separator protection.
 */

#include "WordXml.hpp"
#include "ox/Package.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace ox {
namespace {

constexpr uint8_t kActionAdd = 0;
constexpr uint8_t kActionUpdate = 1;
constexpr uint8_t kActionDelete = 2;

constexpr Text kFootnotesRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes";
constexpr Text kEndnotesRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/endnotes";
constexpr Text kFootnotesStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/footnotes";
constexpr Text kEndnotesStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/endnotes";
constexpr Text kFootnotesContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml";
constexpr Text kEndnotesContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml";

bool parse_i32_exact(Text s, int32_t& out) noexcept {
    if (s.empty()) return false;
    int32_t v = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return false;
    out = v;
    return true;
}

bool is_separator_note(int32_t id, Text type) noexcept {
    return id <= 0 || (!type.empty() && !word::equal(type, "normal"));
}

struct DocNoteRef {
    bool is_endnote{};
    int32_t id{};
    uint32_t ref_idx{};
    uint32_t run_idx{word::none};
    Text block_id{};
    Text para_uid{};
};

auto format_block_id(SlabArena& arena, uint32_t body_ord) noexcept -> Expected<Text> {
    if (!body_ord) return Text{};
    char buf[24];
    const int n = std::snprintf(buf, sizeof(buf), "p:%u", body_ord);
    if (n <= 0) return Text{};
    return word::copy(arena, Text(buf, static_cast<std::size_t>(n)));
}

auto collect_note_refs(const word::MainStory& story, SlabArena& arena,
                       Vec<DocNoteRef>& out) noexcept -> Expected<void> {
    const auto& xml = story.xml;
    // Map each top-level body paragraph node index to its 1-based ordinal for readable anchors.
    Vec<uint32_t> body_p_nodes(xml.doc.env.memory, Budget::staging);
    Vec<uint32_t> body_p_ords(xml.doc.env.memory, Budget::staging);
    uint32_t ord = 0;
    for (uint32_t i = story.body + 1u; i < xml[story.body].next; i = xml[i].next) {
        if (!word::word_ns(xml[i].ns)) continue;
        if (xml[i].name == "sectPr") continue;
        ++ord;
        if (xml[i].name == "p") {
            if (!body_p_nodes.push(i) || !body_p_ords.push(ord)) return word::budget;
        }
    }

    auto find_top_para_ord = [&](uint32_t p_idx) noexcept -> uint32_t {
        uint32_t cur = p_idx;
        while (cur != word::none && xml[cur].parent != story.body) {
            cur = xml[cur].parent;
        }
        if (cur == word::none || !xml[cur].is("p")) return 0u;
        for (std::size_t k = 0; k < body_p_nodes.size(); ++k) {
            if (body_p_nodes[k] == cur) return body_p_ords[k];
        }
        return 0u;
    };

    for (uint32_t i = 0; i < xml.nodes.size(); ++i) {
        if (!word::word_ns(xml[i].ns)) continue;
        const bool is_fn = (xml[i].name == "footnoteReference");
        const bool is_en = (xml[i].name == "endnoteReference");
        if (!is_fn && !is_en) continue;
        int32_t id = 0;
        if (!parse_i32_exact(xml.w(i, "id"), id)) continue;
        DocNoteRef ref{};
        ref.is_endnote = is_en;
        ref.id = id;
        ref.ref_idx = i;
        ref.run_idx = xml.ancestor(i, "r");
        const uint32_t p_idx = xml.ancestor(i, "p");
        if (p_idx != word::none) {
            const uint32_t p_ord = find_top_para_ord(p_idx);
            if (p_ord > 0u) {
                auto bid = format_block_id(arena, p_ord);
                if (!bid) return std::unexpected(bid.error());
                ref.block_id = *bid;
            }
            if (auto uid = xml.stable_uid(p_idx); uid) {
                ref.para_uid = *uid;
            } else if (uid.error() != InternalError::Stale) {
                return std::unexpected(uid.error());
            }
        }
        if (!out.push(ref)) return word::budget;
    }
    return {};
}

// Extract plain text and paragraph count from a <w:footnote> / <w:endnote> element.
// Strips the single synthetic leading space immediately after footnoteRef/endnoteRef when present.
auto extract_note_body(const word::Xml& xml, uint32_t note_idx, Text ref_elem_name,
                       SlabArena& arena, Text& out_text, uint32_t& out_para_count) noexcept -> Expected<void> {
    String acc(xml.doc.env.memory, Budget::staging);
    out_para_count = 0;
    bool first_para = true;
    bool saw_note_ref = false;
    bool strip_next_leading_space = false;

    for (uint32_t p = note_idx + 1u; p < xml[note_idx].next; p = xml[p].next) {
        if (!xml[p].is("p")) continue;
        ++out_para_count;
        if (!first_para) {
            if (!acc.append("\n", 1)) return word::budget;
        }
        first_para = false;
        const uint32_t p_end = xml[p].next;
        for (uint32_t j = p + 1u; j < p_end; ++j) {
            if (!word::word_ns(xml[j].ns)) continue;
            if (xml[j].name == ref_elem_name) {
                saw_note_ref = true;
                strip_next_leading_space = true;
            } else if (xml[j].name == "t") {
                Text t = xml.text(j);
                if (strip_next_leading_space && !t.empty()) {
                    if (t.front() == ' ') t.remove_prefix(1);
                    strip_next_leading_space = false;
                }
                if (!t.empty() && !acc.append(t.data(), t.size())) return word::budget;
            } else if (xml[j].name == "tab") {
                if (!acc.append("\t", 1)) return word::budget;
                strip_next_leading_space = false;
            } else if (xml[j].name == "br" && saw_note_ref) {
                if (!acc.append("\n", 1)) return word::budget;
                strip_next_leading_space = false;
            }
        }
    }
    if (acc.size() > 0) {
        auto cp = word::copy(arena, Text(acc.data(), acc.size()));
        if (!cp) return std::unexpected(cp.error());
        out_text = *cp;
    } else {
        out_text = Text{};
    }
    return {};
}

// Compute the XML prefix string with trailing colon (or empty for default namespace).
Text elem_prefix_with_colon(const word::Xml& xml, uint32_t idx) noexcept {
    return xml.prefix(idx);
}

// Build note inner paragraphs containing <w:footnoteRef/> / <w:endnoteRef/> followed by text lines.
auto write_note_paragraphs(Writer& out, Text pfx, Text item_tag, Text ref_style, Text text) noexcept -> Expected<void> {
    std::size_t pos = 0;
    bool first = true;
    while (pos <= text.size()) {
        const auto nl = text.find('\n', pos);
        const Text line = (nl == Text::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        out << "<" << pfx << "p>";
        if (first) {
            first = false;
            out << "<" << pfx << "r><" << pfx << "rPr><" << pfx << "rStyle ";
            if (!pfx.empty()) out << pfx;
            out << "val=\"" << ref_style << "\"/></" << pfx << "rPr><" << pfx << item_tag << "Ref/></" << pfx << "r>";
            out << "<" << pfx << "r><" << pfx << "t xml:space=\"preserve\"> ";
            out.escape(line);
            out << "</" << pfx << "t></" << pfx << "r>";
        } else if (!line.empty()) {
            out << "<" << pfx << "r><" << pfx << "t";
            if (line.front() == ' ' || line.back() == ' ' || line.find('\t') != Text::npos) {
                out << " xml:space=\"preserve\"";
            }
            out << ">";
            out.escape(line);
            out << "</" << pfx << "t></" << pfx << "r>";
        }
        out << "</" << pfx << "p>";
        if (nl == Text::npos) break;
        pos = nl + 1u;
    }
    if (!out.good()) return word::budget;
    return {};
}

// Determine whether removing ref_idx leaves its enclosing <w:r> empty (only optional <w:rPr> children).
bool run_contains_only_ref(const word::Xml& xml, uint32_t run_idx, uint32_t ref_idx) noexcept {
    if (run_idx == word::none) return false;
    for (uint32_t c = run_idx + 1u; c < xml[run_idx].next; c = xml[c].next) {
        if (c == ref_idx) continue;
        if (xml[c].is("rPr")) continue;
        return false;
    }
    return true;
}

struct EditSpan {
    uint32_t begin{};
    uint32_t end{};
};

auto apply_excisions(Environment& env, Text xml, std::span<const EditSpan> spans,
                     Text& out_xml, SlabArena& arena) noexcept -> Expected<void> {
    Writer out(env);
    out.reserve(xml.size());
    uint32_t cursor = 0;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        if (spans[i].begin < cursor || spans[i].end > xml.size() || spans[i].begin > spans[i].end) {
            return word::conflict;
        }
        out << xml.substr(cursor, spans[i].begin - cursor);
        cursor = spans[i].end;
    }
    out << xml.substr(cursor);
    if (!out.good()) return word::budget;
    auto cp = word::copy(arena, out.text());
    if (!cp) return std::unexpected(cp.error());
    out_xml = *cp;
    return {};
}

auto resolve_note_kind(Text raw, bool allow_all, bool& out_fn, bool& out_en, Text& out_label) noexcept
    -> Expected<void> {
    if (raw.empty()) {
        if (allow_all) {
            out_fn = true;
            out_en = true;
            out_label = "all";
        } else {
            out_fn = true;
            out_en = false;
            out_label = "footnote";
        }
        return {};
    }
    if (allow_all && word::equal(raw, "all")) {
        out_fn = true;
        out_en = true;
        out_label = "all";
        return {};
    }
    if (word::equal(raw, "footnote")) {
        out_fn = true;
        out_en = false;
        out_label = "footnote";
        return {};
    }
    if (word::equal(raw, "endnote")) {
        out_fn = false;
        out_en = true;
        out_label = "endnote";
        return {};
    }
    return word::invalid;
}

auto find_paragraph_by_text(const word::Xml& xml, uint32_t body, Text needle) noexcept -> Expected<uint32_t> {
    for (uint32_t i = body + 1u; i < xml[body].next; ++i) {
        if (!xml[i].is("p")) continue;
        // Skip deleted or moveFrom content to match visible body paragraphs.
        if (xml.ancestor(i, "del") != word::none || xml.ancestor(i, "moveFrom") != word::none) continue;
        word::Paragraph para(xml, i);
        if (auto r = para.scan(); !r) return std::unexpected(r.error());
        if (para.text().find(needle) != Text::npos) return i;
    }
    return word::stale;
}

auto append_to_element(Environment& env, const word::Xml& xml, uint32_t idx, Text inner,
                       Writer& out) noexcept -> Expected<void> {
    const auto& el = xml[idx];
    out.reserve(xml.bytes.size() + inner.size() + 32u);
    if (el.empty_tag()) {
        const Text open_tag = xml.span(el.begin, el.open);
        const Text tname = xml.tag(idx);
        const auto slash = open_tag.rfind("/>");
        if (slash == Text::npos || tname.empty()) return word::bad_xml;
        out << xml.span(0, el.begin) << open_tag.substr(0, slash) << ">" << inner
            << "</" << tname << ">" << xml.bytes.substr(el.end);
    } else {
        out << xml.span(0, el.close) << inner << xml.bytes.substr(el.close);
    }
    if (!out.good()) return word::budget;
    return {};
}

} // namespace

auto Document::inspect_word_notes(const WordInspectNotesOptions& opt, WordNotesInspectResult& out) const noexcept
    -> Expected<void> {
    if (!packaged()) return word::invalid;

    bool want_fn = false;
    bool want_en = false;
    Text kind_label{};
    if (auto r = resolve_note_kind(opt.kind, /*allow_all=*/true, want_fn, want_en, kind_label); !r) return r;
    out.kind = kind_label;

    word::MainStory story(*this, out.arena);
    if (auto r = story.load(); !r) return r;

    Vec<DocNoteRef> refs(env.memory, Budget::staging);
    if (auto r = collect_note_refs(story, out.arena, refs); !r) return r;

    bool matched_requested_id = false;

    auto scan_part = [&](bool is_endnote) -> Expected<void> {
        const Text rel_kind = is_endnote ? Text("endnotes") : Text("footnotes");
        const Text item_tag = is_endnote ? Text("endnote") : Text("footnote");
        const Text ref_elem = is_endnote ? Text("endnoteRef") : Text("footnoteRef");
        const Text note_kind = is_endnote ? Text("endnote") : Text("footnote");

        Vec<int32_t> valid_ids(env.memory, Budget::staging);
        Vec<int32_t> sep_ids(env.memory, Budget::staging);

        auto nuri = word::relationship(*this, out.arena, story.uri, rel_kind);
        if (!nuri) return std::unexpected(nuri.error());

        if (!nuri->empty()) {
            auto nb = part(*nuri, cancel);
            if (nb) {
                word::Xml nxml(*this, out.arena);
                if (auto r = nxml.parse(nb->text()); !r) return r;
                if (!nxml[0].is(rel_kind)) return word::bad_xml;

                for (uint32_t i = 1u; i < nxml[0].next; i = nxml[i].next) {
                    if (!nxml[i].is(item_tag)) continue;
                    int32_t id = 0;
                    if (!parse_i32_exact(nxml.w(i, "id"), id)) continue;
                    const Text ntype = nxml.w(i, "type");
                    const bool is_sep = is_separator_note(id, ntype);

                    if (is_sep) {
                        ++out.separator_count;
                        if (!sep_ids.push(id)) return word::budget;
                        if (is_endnote) {
                            if (!out.endnote_separator_ids.push(id)) return word::budget;
                        } else {
                            if (!out.footnote_separator_ids.push(id)) return word::budget;
                        }
                    } else {
                        if (!valid_ids.push(id)) return word::budget;
                        if (is_endnote) ++out.endnote_count;
                        else ++out.footnote_count;
                    }

                    if (is_sep && !opt.include_separators) continue;
                    if (opt.has_note_id && id != opt.note_id) continue;
                    if (opt.has_note_id && id == opt.note_id) matched_requested_id = true;

                    WordNoteInfo info{};
                    info.kind = note_kind;
                    info.id = id;
                    if (!ntype.empty()) {
                        auto tcopy = word::copy(out.arena, ntype);
                        if (!tcopy) return std::unexpected(tcopy.error());
                        info.type = *tcopy;
                    }
                    info.is_separator = is_sep;
                    if (auto r = extract_note_body(nxml, i, ref_elem, out.arena, info.text, info.paragraph_count); !r) {
                        return r;
                    }
                    info.first_anchor = static_cast<uint32_t>(out.anchors.size());
                    for (std::size_t ri = 0; ri < refs.size(); ++ri) {
                        if (refs[ri].is_endnote != is_endnote || refs[ri].id != id) continue;
                        ++info.reference_count;
                        if (!out.anchors.push(WordNoteAnchor{refs[ri].block_id, refs[ri].para_uid})) {
                            return word::budget;
                        }
                    }
                    info.anchor_count = info.reference_count;
                    if (!out.notes.push(info)) return word::budget;
                }
            } else if (nb.error() != InternalError::Stale) {
                return std::unexpected(nb.error());
            }
        }

        // Collect orphan references (pointing to missing notes or to separator IDs).
        for (std::size_t ri = 0; ri < refs.size(); ++ri) {
            if (refs[ri].is_endnote != is_endnote) continue;
            const int32_t rid = refs[ri].id;
            bool is_valid = false;
            for (std::size_t vi = 0; vi < valid_ids.size(); ++vi) {
                if (valid_ids[vi] == rid) { is_valid = true; break; }
            }
            if (is_valid) continue;
            bool hits_sep = false;
            for (std::size_t si = 0; si < sep_ids.size(); ++si) {
                if (sep_ids[si] == rid) { hits_sep = true; break; }
            }
            WordOrphanNoteRef orphan{};
            orphan.kind = note_kind;
            orphan.id = rid;
            orphan.block_id = refs[ri].block_id;
            orphan.para_uid = refs[ri].para_uid;
            orphan.reason = hits_sep ? Text("references_separator") : Text("missing_note");
            if (!out.orphan_references.push(orphan)) return word::budget;
        }
        return {};
    };

    if (want_fn) {
        if (auto r = scan_part(false); !r) return r;
    }
    if (want_en) {
        if (auto r = scan_part(true); !r) return r;
    }
    if (opt.has_note_id && !matched_requested_id) {
        return word::stale;
    }
    return {};
}

auto Document::manage_word_notes(HybridTxEngine* writer, const WordManageNotesOptions& opt) noexcept
    -> Expected<uint32_t> {
    if (!packaged()) return word::invalid;

    bool want_fn = false;
    bool want_en = false;
    Text kind_label{};
    if (auto r = resolve_note_kind(opt.kind, /*allow_all=*/false, want_fn, want_en, kind_label); !r) {
        return std::unexpected(r.error());
    }
    const bool is_endnote = want_en;

    if (opt.action > kActionDelete) return word::invalid;

    if (opt.action == kActionAdd) {
        if (!opt.has_text || opt.has_note_id) return word::invalid;
        const bool has_body = !opt.body_text.empty();
        const bool has_block = !opt.block_id.empty();
        if (has_body == has_block) return word::invalid;
    } else if (opt.action == kActionUpdate) {
        if (!opt.has_note_id || !opt.has_text || !opt.body_text.empty() || !opt.block_id.empty()) {
            return word::invalid;
        }
    } else { // DELETE
        if (!opt.has_note_id || opt.has_text || !opt.body_text.empty() || !opt.block_id.empty()) {
            return word::invalid;
        }
    }

    SlabArena arena(env.memory, Budget::staging);
    word::MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    const Text root_tag = is_endnote ? Text("endnotes") : Text("footnotes");
    const Text item_tag = is_endnote ? Text("endnote") : Text("footnote");
    const Text ref_tag = is_endnote ? Text("endnoteReference") : Text("footnoteReference");
    const Text ref_style = is_endnote ? Text("EndnoteReference") : Text("FootnoteReference");
    const Text target_rel = is_endnote ? Text("endnotes.xml") : Text("footnotes.xml");
    const Text content_type = is_endnote ? kEndnotesContentType : kFootnotesContentType;
    const bool is_strict = (story.xml[0].ns == word::strict);
    const Text rel_type = is_strict
        ? (is_endnote ? kEndnotesStrictRelType : kFootnotesStrictRelType)
        : (is_endnote ? kEndnotesRelType : kFootnotesRelType);

    auto existing_uri = word::relationship(*this, arena, story.uri, root_tag);
    if (!existing_uri) return std::unexpected(existing_uri.error());

    // Resolve target notes URI (for ADD when notes part doesn't exist yet).
    Text dir{}, rels_uri{};
    if (auto r = word::word_dir_and_rels_uri(arena, story.uri, dir, rels_uri); !r) return std::unexpected(r.error());
    Text notes_uri = *existing_uri;
    if (notes_uri.empty()) {
        auto rel = word::resolve_relative_uri(arena, dir, target_rel);
        if (!rel) return std::unexpected(rel.error());
        notes_uri = *rel;
    }

    if (opt.action == kActionAdd) {
        uint32_t target_p = word::none;
        if (!opt.block_id.empty()) {
            Text loc = opt.block_id;
            if (loc.starts_with("uid:")) {
                if (loc.size() <= 4) return word::invalid;
                loc.remove_prefix(4);
            }
            auto p = story.xml.paragraph(loc);
            if (!p) return std::unexpected(p.error());
            target_p = *p;
        } else {
            auto p = find_paragraph_by_text(story.xml, story.body, opt.body_text);
            if (!p) return std::unexpected(p.error());
            target_p = *p;
        }

        uint32_t next_id = 2u;
        Blob notes_blob{};
        bool notes_creating = true;
        word::Xml nxml(*this, arena);
        if (!existing_uri->empty()) {
            auto nb = part(*existing_uri, cancel);
            if (nb) {
                notes_blob = std::move(*nb);
                if (auto r = nxml.parse(notes_blob.text()); !r) return std::unexpected(r.error());
                if (!nxml[0].is(root_tag)) return word::bad_xml;
                notes_creating = false;
                for (uint32_t i = 1u; i < nxml[0].next; i = nxml[i].next) {
                    if (!nxml[i].is(item_tag)) continue;
                    int32_t id = 0;
                    if (parse_i32_exact(nxml.w(i, "id"), id) && id > 0 && static_cast<uint32_t>(id) >= next_id) {
                        if (id == INT32_MAX) return word::conflict;
                        next_id = static_cast<uint32_t>(id) + 1u;
                    }
                }
            } else if (nb.error() != InternalError::Stale) {
                return std::unexpected(nb.error());
            }
        }

        const Text npfx = notes_creating ? Text("w:") : elem_prefix_with_colon(nxml, 0);
        const Text notes_ns = notes_creating ? story.xml[0].ns : nxml[0].ns;
        Writer entry(env);
        entry << "<" << npfx << item_tag;
        if (!notes_creating && npfx.empty()) {
            entry << " xmlns=\"" << notes_ns << "\"";
        }
        entry << " ";
        if (!npfx.empty()) entry << npfx;
        entry << "id=\"" << next_id << "\">";
        if (auto r = write_note_paragraphs(entry, npfx, item_tag, ref_style, opt.text); !r) {
            return std::unexpected(r.error());
        }
        entry << "</" << npfx << item_tag << ">";
        if (!entry.good()) return word::budget;

        Writer notes_out(env);
        if (!notes_creating) {
            if (auto r = append_to_element(env, nxml, 0, entry.text(), notes_out); !r) {
                return std::unexpected(r.error());
            }
        } else {
            notes_out << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                      << "<w:" << root_tag << " xmlns:w=\"" << notes_ns << "\">"
                      << "<w:" << item_tag << R"( w:type="separator" w:id="0"><w:p><w:r><w:separator/></w:r></w:p></w:)" << item_tag << ">"
                      << "<w:" << item_tag << R"( w:type="continuationSeparator" w:id="1"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:)" << item_tag << ">"
                      << entry.text()
                      << "</w:" << root_tag << ">";
        }
        if (!notes_out.good()) return word::budget;

        const Text bpfx = elem_prefix_with_colon(story.xml, 0);
        const Text bns = story.xml[0].ns;
        Writer ref_run(env);
        ref_run << "<" << bpfx << "r";
        if (bpfx.empty()) ref_run << " xmlns=\"" << bns << "\"";
        ref_run << "><" << bpfx << "rPr><" << bpfx << "rStyle ";
        if (!bpfx.empty()) ref_run << bpfx;
        ref_run << "val=\"" << ref_style << "\"/></" << bpfx << "rPr><" << bpfx << ref_tag << " ";
        if (!bpfx.empty()) ref_run << bpfx;
        ref_run << "id=\"" << next_id << "\"/></" << bpfx << "r>";
        if (!ref_run.good()) return word::budget;

        Writer doc_out(env);
        if (auto r = append_to_element(env, story.xml, target_p, ref_run.text(), doc_out); !r) {
            return std::unexpected(r.error());
        }

        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
        if (auto r = candidate.write_xml(nullptr, story.uri, doc_out.text(), cancel); !r) return std::unexpected(r.error());
        if (auto r = word::write_or_create_word_part(candidate, candidate.parts_, nullptr, story.uri, notes_uri,
                                                     target_rel, rel_type, content_type, notes_out.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
        return 1u;
    }

    // UPDATE and DELETE require an existing notes part and matching note entry.
    if (existing_uri->empty()) return word::stale;
    auto nb = part(*existing_uri, cancel);
    if (!nb) return std::unexpected(nb.error());
    word::Xml nxml(*this, arena);
    if (auto r = nxml.parse(nb->text()); !r) return std::unexpected(r.error());
    if (!nxml[0].is(root_tag)) return word::bad_xml;

    uint32_t target_idx = word::none;
    Text target_type{};
    for (uint32_t i = 1u; i < nxml[0].next; i = nxml[i].next) {
        if (!nxml[i].is(item_tag)) continue;
        int32_t id = 0;
        if (!parse_i32_exact(nxml.w(i, "id"), id)) continue;
        if (id == opt.note_id) {
            target_idx = i;
            target_type = nxml.w(i, "type");
            break;
        }
    }
    if (target_idx == word::none) return word::stale;
    if (is_separator_note(opt.note_id, target_type)) return word::conflict;

    const auto& el = nxml[target_idx];
    if (opt.action == kActionUpdate) {
        const Text npfx = elem_prefix_with_colon(nxml, target_idx);
        Writer inner(env);
        if (auto r = write_note_paragraphs(inner, npfx, item_tag, ref_style, opt.text); !r) {
            return std::unexpected(r.error());
        }

        Writer notes_out(env);
        notes_out.reserve(nxml.bytes.size() + inner.text().size() + 32u);
        if (el.empty_tag()) {
            const Text open_tag = nxml.span(el.begin, el.open);
            const Text tname = nxml.tag(target_idx);
            const auto slash = open_tag.rfind("/>");
            if (slash == Text::npos || tname.empty()) return word::bad_xml;
            notes_out << nxml.span(0, el.begin) << open_tag.substr(0, slash) << ">"
                      << inner.text() << "</" << tname << ">" << nxml.bytes.substr(el.end);
        } else {
            notes_out << nxml.span(0, el.open) << inner.text() << nxml.bytes.substr(el.close);
        }
        if (!notes_out.good()) return word::budget;
        if (auto r = opc::validate_xml(env.memory, notes_out.text(), {.cancel = cancel}); !r) {
            return std::unexpected(r.error());
        }

        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
        if (auto r = candidate.write_xml(nullptr, *existing_uri, notes_out.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
        return 1u;
    }

    // DELETE: excise note entry from notes part AND excise every referencing element/run from document.xml.
    Writer notes_out(env);
    notes_out.reserve(nxml.bytes.size());
    notes_out << nxml.span(0, el.begin) << nxml.bytes.substr(el.end);
    if (!notes_out.good()) return word::budget;
    if (auto r = opc::validate_xml(env.memory, notes_out.text(), {.cancel = cancel}); !r) {
        return std::unexpected(r.error());
    }

    Vec<EditSpan> doc_excisions(env.memory, Budget::staging);
    for (uint32_t i = 0; i < story.xml.nodes.size(); ++i) {
        if (!word::word_ns(story.xml[i].ns) || story.xml[i].name != ref_tag) continue;
        int32_t id = 0;
        if (!parse_i32_exact(story.xml.w(i, "id"), id) || id != opt.note_id) continue;
        const uint32_t run_idx = story.xml.ancestor(i, "r");
        EditSpan sp{};
        if (run_idx != word::none && run_contains_only_ref(story.xml, run_idx, i)) {
            sp = {story.xml[run_idx].begin, story.xml[run_idx].end};
        } else {
            sp = {story.xml[i].begin, story.xml[i].end};
        }
        if (doc_excisions.size() > 0 && sp.begin < doc_excisions[doc_excisions.size() - 1u].end) {
            continue;
        }
        if (!doc_excisions.push(sp)) return word::budget;
    }

    Text next_doc_xml = story.data.text();
    if (doc_excisions.size() > 0) {
        if (auto r = apply_excisions(env, story.data.text(), {doc_excisions.data(), doc_excisions.size()},
                                     next_doc_xml, arena); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = opc::validate_xml(env.memory, next_doc_xml, {.cancel = cancel}); !r) {
            return std::unexpected(r.error());
        }
    }

    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    if (auto r = candidate.write_xml(nullptr, *existing_uri, notes_out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    if (doc_excisions.size() > 0) {
        if (auto r = candidate.write_xml(nullptr, story.uri, next_doc_xml, cancel); !r) {
            return std::unexpected(r.error());
        }
    }
    if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
