#include "WordXml.hpp"
#include <cstdio>

namespace ox::word {
auto MainStory::load() noexcept -> Expected<void> {
    auto path = main_part(xml.doc, xml.arena);
    if (!path) return std::unexpected(path.error());
    uri = *path;
    auto part = xml.doc.part(uri, xml.doc.cancel);
    if (!part) return std::unexpected(part.error());
    data = std::move(*part);
    if (auto r = xml.parse(data.text()); !r) return r;
    body = xml.child(0, "body");
    if (!xml[0].is("document") || body == none) return invalid;
    final = xml.child(body, "sectPr");
    if (final != none && xml[final].next != xml[body].next) return conflict;
    return {};
}

auto store_xml(Document& doc, PackageRoot& parts, Text uri, Text mime, Text xml) noexcept -> Expected<void> {
    if (doc.fragment) return std::unexpected(InternalError::ReadOnly);
    if (parts.refs.load(std::memory_order_acquire) != 1) return conflict;
    if (doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto r = opc::validate_xml(doc.env.memory, xml, {.cancel = doc.cancel}); !r) return r;
    auto body = doc.env.blobs.copy(xml, Budget::private_chunks);
    if (!body) return std::unexpected(body.error());
    if (auto idx = parts.find(uri)) {
        const auto prev = parts.items[*idx].retained_bytes();
        if (auto r = parts.replace(*idx, opc::RawBytes{std::move(*body)}); !r) return r;
        parts.payload_bytes = parts.payload_bytes - prev + parts.items[*idx].retained_bytes();
    } else {
        auto type = doc.env.blobs.copy(mime, Budget::shared_baseline);
        if (!type) return std::unexpected(type.error());
        if (auto r = parts.add(uri, *type, opc::RawBytes{std::move(*body)}); !r) return r;
        parts.payload_bytes += parts.items[parts.items.size() - 1].retained_bytes();
    }
    ++doc.revision;
    return {};
}

auto relationship(const Document& doc, SlabArena& arena, Text owner, Text kind, Text id) noexcept -> Expected<Text> {
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, owner, dir, path); !r) return std::unexpected(r.error());
    auto old = doc.part(path, doc.cancel);
    if (!old) {
        if (old.error() == InternalError::Stale) return Text{};
        return std::unexpected(old.error());
    }
    Xml x(doc, arena);
    if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
    if (x[0].ns != rels || x[0].name != "Relationships") return bad_xml;
    Text found;
    for (auto i = 1u; i < x[0].next; i = x[i].next) {
        if (x[i].ns != rels || x[i].name != "Relationship") continue;
        if (!id.empty() && id != x.attr(i, "Id", {})) continue;
        const Text type = x.attr(i, "Type", {});
        const auto split = type.rfind('/');
        if (split == Text::npos || (type.substr(0, split) != office && type.substr(0, split) != strict_office) ||
            type.substr(split + 1) != kind) {
            if (!id.empty()) return conflict;
            continue;
        }
        const Text target = x.attr(i, "Target", {});
        if (!found.empty() || target.empty() || x.attr(i, "TargetMode", {}) == "External") return conflict;
        auto uri = resolve_relative_uri(arena, dir, target);
        if (!uri) return std::unexpected(uri.error());
        if (uri->empty()) return conflict;
        found = *uri;
    }
    return found;
}

auto exact_relationship(const Document& doc, SlabArena& arena, Text owner, Text exact_type) noexcept -> Expected<Text> {
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, owner, dir, path); !r) return std::unexpected(r.error());
    auto old = doc.part(path, doc.cancel);
    if (!old) {
        if (old.error() == InternalError::Stale) return Text{};
        return std::unexpected(old.error());
    }
    Xml x(doc, arena);
    if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
    if (x[0].ns != rels || x[0].name != "Relationships") return bad_xml;
    Text found;
    for (auto i = 1u; i < x[0].next; i = x[i].next) {
        if (x[i].ns != rels || x[i].name != "Relationship") continue;
        if (x.attr(i, "Type", {}) != exact_type) continue;
        const Text target = x.attr(i, "Target", {});
        if (!found.empty() || target.empty() || x.attr(i, "TargetMode", {}) == "External") return conflict;
        auto uri = resolve_relative_uri(arena, dir, target);
        if (!uri) return std::unexpected(uri.error());
        if (uri->empty()) return conflict;
        found = *uri;
    }
    return found;
}

auto link_part(Document& doc, PackageRoot& parts, SlabArena& arena, Text owner, Text type, Text target) noexcept
    -> Expected<Text> {
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, owner, dir, path); !r) return std::unexpected(r.error());
    auto old = doc.part(path, doc.cancel);
    Xml x(doc, arena);
    Writer out(doc.env);
    uint32_t next = 1;
    if (old) {
        if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
        if (x[0].ns != rels || x[0].name != "Relationships") return bad_xml;
        for (auto i = 1u; i < x[0].next; i = x[i].next) {
            if (x[i].ns != rels || x[i].name != "Relationship") continue;
            Text key = x.attr(i, "Id", {});
            if (x.attr(i, "Type", {}) == type && x.attr(i, "Target", {}) == target &&
                x.attr(i, "TargetMode", {}) != "External" && !key.empty()) return key;
            uint32_t id;
            if (key.starts_with("rId") && number(key.substr(3), id)) {
                if (id == UINT32_MAX) return conflict;
                next = std::max(next, id + 1);
            }
        }
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, x[0].close);
    } else if (old.error() == InternalError::Stale) out << "<Relationships xmlns=\"" << rels << "\">";
    else return std::unexpected(old.error());
    char key[24];
    std::snprintf(key, sizeof(key), "rId%u", next);
    out << "<Relationship xmlns=\"" << rels << "\" Id=\"" << key << "\" Type=\"";
    out.escape_attr(type);
    out << "\" Target=\"";
    out.escape_attr(target);
    out << "\"/>";
    if (old) {
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
    } else out << "</Relationships>";
    if (!out.good()) return budget;
    if (auto r = store_xml(doc, parts, path, "application/vnd.openxmlformats-package.relationships+xml", out.text()); !r)
        return std::unexpected(r.error());
    return copy(arena, key);
}

auto add_override(Document& doc, PackageRoot& parts, Text uri, Text mime) noexcept -> Expected<void> {
    constexpr Text path = "[Content_Types].xml";
    auto old = doc.part(path, doc.cancel);
    if (!old) {
        if (old.error() == InternalError::Stale) return {}; // Flat OPC carries the MIME on the part.
        return std::unexpected(old.error());
    }
    SlabArena arena(doc.env.memory, Budget::staging);
    Xml x(doc, arena);
    if (auto r = x.parse(old->text()); !r) return r;
    if (x[0].ns != content_types || x[0].name != "Types") return bad_xml;
    for (auto i = 1u; i < x[0].next; i = x[i].next) {
        if (x[i].ns != content_types || x[i].name != "Override") continue;
        Text name = x.attr(i, "PartName", {});
        if (name.starts_with('/') && name.substr(1) == uri) {
            if (x.attr(i, "ContentType", {}) != mime) return conflict;
            return {};
        }
    }
    Writer out(doc.env);
    out << x.span(0, x[0].begin);
    x.start(out, 0);
    out << x.span(x[0].open, x[0].close) << "<Override xmlns=\"" << content_types << "\" PartName=\"/";
    out.escape_attr(uri);
    out << "\" ContentType=\"" << mime << "\"/>";
    x.finish(out, 0);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    return store_xml(doc, parts, path, {}, out.text());
}
} // namespace ox::word

namespace ox {
// A multi-part operation is a single publication, including inside an explicit
// transaction. Never expose an unbound relationship on an allocation failure.
auto Document::publish_word_parts(HybridTxEngine* writer, Document& candidate) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (writer) if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    candidate.revision = revision + 1;
    exchange(candidate);
    return 1;
}

auto Document::word_property(HybridTxEngine* writer, Text name, Text type, Text value) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    auto path = relationship(*this, arena, {}, "custom-properties");
    if (!path) return std::unexpected(path.error());
    const bool strict_mode = story.xml[0].ns == strict;
    const Text ns = strict_mode ? custom_strict : custom;
    const Text vt = strict_mode ? "http://purl.oclc.org/ooxml/officeDocument/docPropsVTypes"
                                : "http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes";
    const Text uri = path->empty() ? Text("docProps/custom.xml") : *path;
    auto old = part(uri, cancel);
    Xml x(*this, arena);
    uint32_t match = none, pid = 1;
    Writer out(env);
    if (old) {
        if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
        if (x[0].name != "Properties" || x[0].ns != ns) return conflict;
        for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
            if (x[i].ns != ns || x[i].name != "property") continue;
            uint32_t n;
            if (!number(x.attr(i, "pid", {}), n) || n < 2) return conflict;
            pid = std::max(pid, n);
            if (x.attr(i, "name", {}) == name) {
                if (match != none) return conflict;
                match = i;
            }
        }
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, match == none ? x[0].close : x[match].begin);
    } else if (old.error() == InternalError::Stale && path->empty()) out << "<Properties xmlns=\"" << ns << "\">";
    else return std::unexpected(old.error());
    if (type.empty()) {
        if (match == none) return stale;
        return 1;
    }
    if (match != none) x.start(out, match);
    else {
        if (pid >= INT32_MAX) return conflict;
        out << "<property xmlns=\"" << ns << "\" fmtid=\"{D5CDD505-2E9C-101B-9397-08002B2CF9AE}\" pid=\""
            << pid + 1 << "\" name=\"";
        out.escape_attr(name);
        out << "\">";
    }
    out << "<vt:" << type << " xmlns:vt=\"" << vt << "\">";
    out.escape(value);
    out << "</vt:" << type << ">";
    if (match != none) {
        x.finish(out, match);
        out << x.span(x[match].end, x[0].close);
    } else out << "</property>";
    if (old) {
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
    } else out << "</Properties>";
    if (!out.good()) return budget;
    if (old && !path->empty()) {
        if (auto r = write_xml(writer, uri, out.text(), cancel); !r) return std::unexpected(r.error());
        return 1;
    }
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    Writer rel(env);
    rel << story.office_ns() << "/custom-properties";
    if (!rel.good()) return budget;
    auto id = link_part(candidate, *candidate.parts_, arena, {}, rel.text(), uri);
    if (!id) return std::unexpected(id.error());
    constexpr Text mime = "application/vnd.openxmlformats-officedocument.custom-properties+xml";
    if (auto r = add_override(candidate, *candidate.parts_, uri, mime); !r) return std::unexpected(r.error());
    if (auto r = store_xml(candidate, *candidate.parts_, uri, mime, out.text()); !r) return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}
} // namespace ox

namespace ox {
auto Document::word_custom_xml(HybridTxEngine* writer, Text xml) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, story.uri, dir, path); !r) return std::unexpected(r.error());
    Writer type(env);
    type << story.office_ns() << "/customXml";
    if (!type.good()) return budget;
    // List reports only the main part's internal relationships. Unrelated
    // package members with a customXml-like file name do not belong to it.
    uint32_t count = 0;
    auto links = part(path, cancel);
    if (links) {
        Xml x(*this, arena);
        if (auto r = x.parse(links->text()); !r) return std::unexpected(r.error());
        if (x[0].ns != rels || x[0].name != "Relationships") return bad_xml;
        for (auto i = 1u; i < x[0].next; i = x[i].next) {
            if (x[i].ns != rels || x[i].name != "Relationship" || x.attr(i, "Type", {}) != type.text()) continue;
            if (x.attr(i, "TargetMode", {}) == "External" || x.attr(i, "Id", {}).empty()) return conflict;
            auto uri = resolve_relative_uri(arena, dir, x.attr(i, "Target", {}));
            if (!uri) return std::unexpected(uri.error());
            if (!parts_->find(*uri)) return conflict;
            ++count;
        }
    } else if (links.error() != InternalError::Stale) return std::unexpected(links.error());
    if (xml.empty()) return count;
    if (auto r = opc::validate_xml(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    char uri[48];
    for (uint32_t n = 1;; ++n) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        std::snprintf(uri, sizeof(uri), "customXml/item%u.xml", n);
        if (!parts_->find(uri)) break;
        if (n == UINT32_MAX) return conflict;
    }
    Writer target(env);
    for (char c : dir) if (c == '/') target << "../";
    target << uri;
    if (!target.good()) return budget;
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    auto& parts = *candidate.parts_;
    if (auto r = link_part(candidate, parts, arena, story.uri, type.text(), target.text()); !r)
        return std::unexpected(r.error());
    constexpr Text mime = "application/xml";
    if (auto r = add_override(candidate, parts, uri, mime); !r) return std::unexpected(r.error());
    if (auto r = store_xml(candidate, parts, uri, mime, xml); !r) return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}
} // namespace ox
