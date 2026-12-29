/// @file Revisions.cpp
/// @brief Word track-revisions settings, revision accept/reject and document protection.

#include "WordXml.hpp"
#include <cstdio>

namespace ox::word {
namespace {

constexpr Text kSettingsMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml";

constexpr uint8_t kRevList = 0;
constexpr uint8_t kRevAcceptAll = 1;
constexpr uint8_t kRevRejectAll = 2;
constexpr uint8_t kRevAcceptOne = 3;
constexpr uint8_t kRevRejectOne = 4;
constexpr uint8_t kRevAcceptSelected = 5;
constexpr uint8_t kRevRejectSelected = 6;

// Canonical ECMA-376 CT_Settings sequence order (subset through tail).
constexpr Text kSettingsOrder[] = {
    "writeProtection", "view", "zoom", "removePersonalInformation", "removeDateAndTime",
    "doNotDisplayPageBoundaries", "displayBackgroundShape", "printPostScriptOverText",
    "printFractionalCharacterWidth", "printFormsData", "embedTrueTypeFonts", "embedSystemFonts",
    "saveSubsetFonts", "saveFormsData", "mirrorMargins", "alignBordersAndEdges",
    "bordersDoNotSurroundHeader", "bordersDoNotSurroundFooter", "gutterAtTop", "hideSpellingErrors",
    "hideGrammaticalErrors", "activeWritingStyle", "proofState", "formsDesign", "attachedTemplate",
    "linkStyles", "stylePaneFormatFilter", "stylePaneSortMethod", "documentType", "mailMerge",
    "revisionView", "trackRevisions", "doNotTrackMoves", "doNotTrackFormatting",
    "documentProtection", "autoFormatOverride", "styleLockTheme", "styleLockQFSet",
    "defaultTabStop", "autoHyphenation", "consecutiveHyphenLimit", "hyphenationZone",
    "doNotHyphenateCaps", "showEnvelope", "summaryLength", "clickAndTypeStyle", "defaultTableStyle",
    "evenAndOddHeaders", "bookFoldRevPrinting", "bookFoldPrinting", "bookFoldPrintingSheets",
    "drawingGridHorizontalSpacing", "drawingGridVerticalSpacing", "displayHorizontalDrawingGridEvery",
    "displayVerticalDrawingGridEvery", "doNotUseMarginsForDrawingGridOrigin",
    "drawingGridHorizontalOrigin", "drawingGridVerticalOrigin", "doNotShadeFormData",
    "noPunctuationKerning", "characterSpacingControl", "printTwoOnOne", "strictFirstAndLastChars",
    "noLineBreaksAfter", "noLineBreaksBefore", "savePreviewPicture", "doNotValidateAgainstSchema",
    "saveInvalidXml", "ignoreMixedContent", "alwaysShowPlaceholderText", "doNotDemarcateInvalidXml",
    "saveXmlDataOnly", "useXSLTWhenSaving", "saveThroughXslt", "showXMLTags",
    "alwaysMergeEmptyNamespace", "updateFields", "hdrShapeDefaults", "footnotePr", "endnotePr",
    "compat", "docVars", "rsids", "mathPr", "uiCompat97To2003", "attachedSchema", "themeFontLang",
    "clrSchemeMapping", "doNotIncludeSubdocsInStats", "doNotAutoCompressPictures", "forceUpgrade",
    "captions", "readModeInkLockDown", "schemaLibrary", "shapeDefaults", "decimalSymbol",
    "listSeparator", "docId", "discardImageEditingData", "defaultImageDpi", "conflictMode",
    "chartTrackingRefBased",
};

std::size_t settings_rank(Text local_name) noexcept {
    for (std::size_t i = 0; i < std::size(kSettingsOrder); ++i) {
        if (kSettingsOrder[i] == local_name) return i;
    }
    return std::size(kSettingsOrder);
}

bool is_on_off_false(Text val) noexcept {
    return val == "0" || val == "false" || val == "off";
}

auto map_protection_kind(Text kind) noexcept -> Expected<Text> {
    if (kind.empty() || kind == "read_only" || kind == "readOnly") return Text("readOnly");
    if (kind == "comments") return Text("comments");
    if (kind == "tracked_changes" || kind == "trackedChanges") return Text("trackedChanges");
    if (kind == "forms") return Text("forms");
    if (kind == "none") return Text("none");
    return invalid;
}

auto rewrite_settings_element(Document& doc, Text old_xml, Text ns, Text target_name,
                              Text replacement_xml, bool& changed, Writer& out) noexcept -> Expected<void> {
    if (old_xml.empty()) {
        if (replacement_xml.empty()) {
            changed = false;
            return {};
        }
        changed = true;
        start_word(out, ns, "settings");
        out << ">" << replacement_xml << "</w:settings>";
        if (!out.good()) return budget;
        return {};
    }
    SlabArena arena(doc.env.memory, Budget::staging);
    Xml x(doc, arena);
    if (auto r = x.parse(old_xml); !r) return r;
    if (!x[0].is("settings")) return bad_xml;

    uint32_t existing = none;
    uint32_t insert_at = x[0].close;
    const std::size_t target_rank = settings_rank(target_name);
    for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
        if (!word_ns(x[i].ns)) continue;
        if (x[i].name == target_name) {
            existing = i;
            break;
        }
        if (insert_at == x[0].close && settings_rank(x[i].name) > target_rank) {
            insert_at = x[i].begin;
        }
    }

    if (replacement_xml.empty()) {
        if (existing == none) {
            changed = false;
            return {};
        }
        changed = true;
        out << x.span(0, x[existing].begin) << x.bytes.substr(x[existing].end);
        if (!out.good()) return budget;
        return {};
    }

    // For trackRevisions, treat an already-enabled element as a no-op.
    if (existing != none && target_name == "trackRevisions" && !is_on_off_false(x.w(existing, "val"))) {
        changed = false;
        return {};
    }

    changed = true;
    out << x.span(0, x[0].begin);
    x.start(out, 0);
    if (existing != none) {
        out << x.span(x[0].open, x[existing].begin)
            << replacement_xml
            << x.span(x[existing].end, x[0].close);
    } else {
        out << x.span(x[0].open, insert_at)
            << replacement_xml
            << x.span(insert_at, x[0].close);
    }
    x.finish(out, 0);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    return {};
}

bool is_ins_or_del(const Element& e) noexcept {
    return e.is("ins") || e.is("del");
}

bool is_any_revision(const Element& e) noexcept {
    return e.is("ins") || e.is("del") || e.is("moveFrom") || e.is("moveTo");
}

bool is_range_marker(const Element& e, bool& is_start, Text& stem) noexcept {
    if (!word_ns(e.ns)) return false;
    if (e.name.ends_with("Start")) {
        Text s = e.name.substr(0, e.name.size() - 5);
        if (s == "bookmark" || s == "commentRange" || s == "perm" || s == "moveFromRange" || s == "moveToRange") {
            is_start = true;
            stem = s;
            return true;
        }
    } else if (e.name.ends_with("End")) {
        Text s = e.name.substr(0, e.name.size() - 3);
        if (s == "bookmark" || s == "commentRange" || s == "perm" || s == "moveFromRange" || s == "moveToRange") {
            is_start = false;
            stem = s;
            return true;
        }
    }
    return false;
}

bool has_partner_outside(const Xml& x, uint32_t body, uint32_t rev_idx, uint32_t marker_idx) noexcept {
    bool is_start = false;
    Text stem;
    if (!is_range_marker(x[marker_idx], is_start, stem)) return false;
    const Text id = x.w(marker_idx, "id");
    if (id.empty()) return false;
    const Text partner_suffix = is_start ? Text("End") : Text("Start");
    const uint32_t rev_end = x[rev_idx].next;
    for (uint32_t i = body + 1; i < x[body].next; ++i) {
        if (i >= rev_idx && i < rev_end) continue;
        if (!word_ns(x[i].ns)) continue;
        if (x[i].name.size() == stem.size() + partner_suffix.size() &&
            x[i].name.starts_with(stem) &&
            x[i].name.ends_with(partner_suffix) &&
            x.w(i, "id") == id) {
            return true;
        }
    }
    return false;
}

bool is_paragraph_mark_revision(const Xml& x, uint32_t idx) noexcept {
    uint32_t p = x[idx].parent;
    if (p == none || !x[p].is("rPr")) return false;
    uint32_t pp = x[p].parent;
    return pp != none && x[pp].is("pPr");
}

bool contains_bool(const Vec<uint8_t>& flags, uint32_t idx) noexcept {
    return idx < flags.size() && flags[idx] != 0;
}

// Emit unpaired range markers located inside a dropped revision so marker pairing stays balanced.
void emit_unpaired_markers(Writer& out, const Xml& x, uint32_t body, uint32_t rev_idx) noexcept {
    for (uint32_t i = rev_idx + 1; i < x[rev_idx].next; ++i) {
        bool is_start = false;
        Text stem;
        if (is_range_marker(x[i], is_start, stem) && has_partner_outside(x, body, rev_idx, i)) {
            out << x.raw(i);
            i = x[i].next - 1;
        }
    }
}

void emit_renamed_tag(Writer& out, const Xml& x, uint32_t idx, Text new_local) noexcept {
    const auto& e = x[idx];
    const Text qname = x.tag(idx);
    const Text pfx = x.prefix(idx);
    const Text attr_span = x.span(e.begin + 1 + static_cast<uint32_t>(qname.size()),
                                  e.empty_tag() ? e.open - 2 : e.open - 1);
    out << "<" << pfx << new_local << attr_span;
    if (e.empty_tag()) {
        out << "/>";
        return;
    }
    out << ">" << x.span(e.open, e.close) << "</" << pfx << new_local << ">";
}

// Recursively emit nodes in `x` while applying selected/all revision folds.
// `restore_del` is true when unwrapping a rejected <w:del> whose immediate text should become <w:t>.
void emit_body_revisions(Writer& out, const Xml& x, uint32_t body, uint32_t node_idx,
                         const Vec<uint8_t>& targets, bool all, bool accept,
                         bool restore_del, uint32_t& processed) noexcept {
    const auto& e = x[node_idx];
    if (is_ins_or_del(e) && (all || contains_bool(targets, node_idx))) {
        ++processed;
        if (is_paragraph_mark_revision(x, node_idx)) {
            return;
        }
        const bool is_ins = e.is("ins");
        const bool unwrap = (is_ins && accept) || (!is_ins && !accept);
        if (!unwrap) {
            emit_unpaired_markers(out, x, body, node_idx);
            return;
        }
        if (e.empty_tag()) return;
        const bool child_restore_del = !is_ins ? true : restore_del;
        uint32_t cursor = e.open;
        for (uint32_t k = node_idx + 1; k < e.next; k = x[k].next) {
            out << x.span(cursor, x[k].begin);
            emit_body_revisions(out, x, body, k, targets, all, accept, child_restore_del, processed);
            cursor = x[k].end;
        }
        out << x.span(cursor, e.close);
        return;
    }

    if (restore_del && e.is("delText")) {
        emit_renamed_tag(out, x, node_idx, "t");
        return;
    }
    if (restore_del && e.is("delInstrText")) {
        emit_renamed_tag(out, x, node_idx, "instrText");
        return;
    }

    if (e.empty_tag()) {
        out << x.raw(node_idx);
        return;
    }

    bool subtree_needs_visit = false;
    for (uint32_t k = node_idx + 1; k < e.next; ++k) {
        if ((is_ins_or_del(x[k]) && (all || contains_bool(targets, k))) ||
            (restore_del && (x[k].is("delText") || x[k].is("delInstrText")))) {
            subtree_needs_visit = true;
            break;
        }
    }
    if (!subtree_needs_visit) {
        out << x.raw(node_idx);
        return;
    }

    x.start(out, node_idx);
    uint32_t cursor = e.open;
    const bool child_restore = is_any_revision(e) ? false : restore_del;
    for (uint32_t k = node_idx + 1; k < e.next; k = x[k].next) {
        out << x.span(cursor, x[k].begin);
        emit_body_revisions(out, x, body, k, targets, all, accept, child_restore, processed);
        cursor = x[k].end;
    }
    out << x.span(cursor, e.close);
    x.finish(out, node_idx);
}

bool has_revision_ancestor(const Xml& x, uint32_t body, uint32_t idx) noexcept {
    for (uint32_t p = x[idx].parent; p != none && p != body; p = x[p].parent) {
        if (is_any_revision(x[p])) return true;
    }
    return false;
}

bool has_revision_descendant(const Xml& x, uint32_t idx) noexcept {
    for (uint32_t k = idx + 1; k < x[idx].next; ++k) {
        if (is_any_revision(x[k])) return true;
    }
    return false;
}

} // namespace
} // namespace ox::word

namespace ox {

auto Document::set_word_track_revisions(HybridTxEngine* writer, bool enabled) noexcept -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    const Text rel_uri = story.office_ns() == strict
        ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/settings")
        : Text("http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings");
    auto settings_uri = resolve_word_rel_target(*this, arena, story.uri, rel_uri, "settings.xml", cancel);
    if (!settings_uri) return std::unexpected(settings_uri.error());
    Blob old_blob;
    bool existed = false;
    if (auto got = part(*settings_uri, cancel); got) {
        old_blob = std::move(*got);
        existed = true;
    } else if (got.error() != InternalError::Stale) {
        return std::unexpected(got.error());
    }

    Writer repl(env);
    if (enabled) {
        start_word(repl, story.xml[0].ns, "trackRevisions");
        repl << "/>";
        if (!repl.good()) return budget;
    }

    bool changed = false;
    Writer out(env);
    if (auto r = rewrite_settings_element(*this, old_blob.text(), story.xml[0].ns, "trackRevisions",
                                          enabled ? repl.text() : Text{}, changed, out); !r)
        return std::unexpected(r.error());
    if (!changed) return 0u;
    if (existed) {
        if (auto r = write_xml(writer, *settings_uri, out.text(), cancel); !r)
            return std::unexpected(r.error());
        return 1u;
    }
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    if (auto r = write_or_create_word_part(candidate, candidate.parts_, nullptr, story.uri, *settings_uri,
                                           "settings.xml", rel_uri, kSettingsMime, out.text(), cancel); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}

auto Document::protect_word_document(HybridTxEngine* writer, const WordDocumentProtect& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    auto mode = map_protection_kind(opt.kind);
    if (!mode) return std::unexpected(mode.error());

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    const Text rel_uri = story.office_ns() == strict
        ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/settings")
        : Text("http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings");
    auto settings_uri = resolve_word_rel_target(*this, arena, story.uri, rel_uri, "settings.xml", cancel);
    if (!settings_uri) return std::unexpected(settings_uri.error());
    Blob old_blob;
    bool existed = false;
    if (auto got = part(*settings_uri, cancel); got) {
        old_blob = std::move(*got);
        existed = true;
    } else if (got.error() != InternalError::Stale) {
        return std::unexpected(got.error());
    }

    Writer repl(env);
    start_word(repl, story.xml[0].ns, "documentProtection");
    repl << " w:edit=\"" << *mode
         << "\" w:formatting=\"" << (opt.allow_formatting ? "1" : "0")
         << "\" w:enforcement=\"" << (opt.enforce ? "1" : "0") << "\"/>";
    if (!repl.good()) return budget;

    bool changed = false;
    Writer out(env);
    if (auto r = rewrite_settings_element(*this, old_blob.text(), story.xml[0].ns, "documentProtection",
                                          repl.text(), changed, out); !r)
        return std::unexpected(r.error());
    if (existed) {
        if (auto r = write_xml(writer, *settings_uri, out.text(), cancel); !r)
            return std::unexpected(r.error());
        return 1u;
    }
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    if (auto r = write_or_create_word_part(candidate, candidate.parts_, nullptr, story.uri, *settings_uri,
                                           "settings.xml", rel_uri, kSettingsMime, out.text(), cancel); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}

auto Document::manage_word_revisions(HybridTxEngine* writer, const WordRevisionManage& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;

    if (opt.action == kRevList) {
        uint32_t count = 0;
        for (uint32_t i = story.body + 1; i < x[story.body].next; ++i) {
            if (is_ins_or_del(x[i])) ++count;
        }
        return count;
    }

    const bool is_all = (opt.action == kRevAcceptAll || opt.action == kRevRejectAll);
    const bool accept = (opt.action == kRevAcceptAll || opt.action == kRevAcceptOne || opt.action == kRevAcceptSelected);
    if (!is_all && !accept &&
        opt.action != kRevRejectOne && opt.action != kRevRejectSelected) {
        return invalid;
    }

    Vec<uint8_t> targets(env.memory, Budget::staging);
    if (!is_all) {
        auto mem = targets.append_uninitialized(x.nodes.size());
        if (!mem) return std::unexpected(mem.error());
        std::memset(*mem, 0, x.nodes.size());
        std::span<const Text> requested = opt.revision_ids.empty()
            ? std::span<const Text>(&opt.revision_id, 1)
            : opt.revision_ids;
        if (requested.empty()) return invalid;

        for (std::size_t r = 0; r < requested.size(); ++r) {
            const Text id = requested[r];
            if (id.empty()) return invalid;
            uint32_t found = none;
            uint32_t matches = 0;
            for (uint32_t i = story.body + 1; i < x[story.body].next; ++i) {
                if (!is_any_revision(x[i])) continue;
                if (x.w(i, "id") == id) {
                    ++matches;
                    found = i;
                }
            }
            if (matches == 0) return stale;
            if (matches > 1) return conflict;
            if (!is_ins_or_del(x[found])) return conflict;
            if (has_revision_ancestor(x, story.body, found) || has_revision_descendant(x, found)) {
                return conflict;
            }
            targets[found] = 1;
        }
    } else {
        uint32_t count = 0;
        for (uint32_t i = story.body + 1; i < x[story.body].next; ++i) {
            if (is_ins_or_del(x[i])) ++count;
        }
        if (count == 0) return 0u;
    }

    uint32_t processed = 0;
    Writer out(env);
    out << x.span(0, x[0].begin);
    emit_body_revisions(out, x, story.body, 0, targets, is_all, accept, false, processed);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, story.uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return processed;
}

} // namespace ox
