#include "WordXml.hpp"
#include <cstdio>

namespace ox::word {
namespace {
constexpr Text xml_ns = "http://www.w3.org/XML/1998/namespace";

Text vocabulary(Text name) noexcept {
    for (Text ns : {transitional, strict, word14, opc::ParagraphIds::identity_ns, word15, word16cid, word16cex, doc_tasks,
                    wp, wp_strict, wps, vml, rels, office, strict_office, xml_ns,
                    custom, custom_strict, content_types, drawing, strict_drawing,
                    wpg, pic, strict_pic, svg, compatibility, math, strict_math})
        if (name == ns) return ns;
    return name.empty() ? Text{} : Text("other");
}
} // namespace

auto copy(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    return Text(static_cast<char*>(*mem), s.size());
}

auto copy_field(SlabArena& arena, Text source, Text& destination) noexcept -> Expected<void> {
    auto value = copy(arena, source);
    if (!value) return std::unexpected(value.error());
    destination = *value;
    return {};
}

auto main_part(const Document& doc, SlabArena& arena) noexcept -> Expected<Text> {
    if (!doc.packaged()) return invalid;
    auto root = doc.part("_rels/.rels", doc.cancel);
    if (!root) {
        if (root.error() != InternalError::Stale) return std::unexpected(root.error());
        return Text("word/document.xml");
    }
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, root->text(), {.cancel = doc.cancel}); !r) return std::unexpected(r.error());
    Text uri;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == opc::Event::Kind::Finished) break;
        if (e->kind != opc::Event::Kind::Start || e->ns() != rels || e->local() != "Relationship") continue;
        auto type = e->attr("Type");
        if (!type.ends_with("/officeDocument")) continue;
        type.remove_suffix(sizeof("/officeDocument") - 1);
        if (type != office && type != strict_office) continue;
        if (!uri.empty() || e->attr("TargetMode") == "External" || e->attr("Target").empty()) return conflict;
        auto name = resolve_relative_uri(arena, {}, e->attr("Target"));
        if (!name) return std::unexpected(name.error());
        uri = *name;
    }
    return uri.empty() ? Text("word/document.xml") : uri;
}

auto Xml::parse(Text data) noexcept -> Expected<void> {
    bytes = data;
    body_paragraphs_.clear();
    body_scan_pos_ = none;
    body_scan_end_ = 0;
    body_scan_init_ = false;
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, data, {.cancel = doc.cancel}); !r) return r;
    // Complex fields may start before this paragraph. A separate story or
    // deleted range must not change the field state of its enclosing text.
    uint32_t parent = none, depth = 0;
    auto isolated = [](const Element& e) {
        return e.is("txbxContent") || e.is("del") || e.is("moveFrom") || e.is("footnote") ||
               e.is("endnote") || e.is("comment");
    };
    using Kind = opc::Event::Kind;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Text) {
            if (parent != none && (nodes[parent].is("t") || nodes[parent].is("instrText") ||
                                   ((nodes[parent].ns == math || nodes[parent].ns == strict_math) &&
                                    nodes[parent].name == "t"))) {
                if (auto r = pull.append_text(*e, decoded); !r) return r;
                nodes[parent].length = static_cast<uint32_t>(decoded.size()) - nodes[parent].offset;
            }
            continue;
        }
        const auto pos = static_cast<uint32_t>(e->bytes.data() - data.data());
        const auto end = pos + static_cast<uint32_t>(e->bytes.size());
        if (e->kind == Kind::End) {
            if (parent == none) return bad_xml;
            auto& n = nodes[parent];
            if (isolated(n)) depth = n.field_depth;
            n.close = pos;
            n.end = end;
            n.next = static_cast<uint32_t>(nodes.size());
            parent = n.parent;
            continue;
        }
        Element n{};
        n.field_depth = depth;
        n.begin = pos;
        n.open = end;
        n.parent = parent;
        n.ns = vocabulary(e->ns());
        Text qname = e->bytes.substr(1);
        qname = qname.substr(0, qname.find_first_of(" \r\n\t/>"));
        n.name = qname.substr(qname.rfind(':') + 1);
        n.offset = static_cast<uint32_t>(decoded.size());
        n.attr = static_cast<uint32_t>(attrs.size());
        for (auto [k, v] : e->attributes) {
            auto sep = k.rfind('\x1f');
            auto key = copy(arena, k.substr(sep + 1));
            if (!key) return std::unexpected(key.error());
            auto value = copy(arena, v);
            if (!value) return std::unexpected(value.error());
            if (auto r = attrs.push({sep == Text::npos ? Text{} : vocabulary(k.substr(0, sep)), *key, *value}); !r)
                return r;
            ++n.count;
        }
        parent = static_cast<uint32_t>(nodes.size());
        if (!nodes.push(n)) return budget;
        if (n.is("body")) {
            if (auto r = ids.read_retired(*e); !r) return r;
        } else if (n.is("p")) {
            if (auto r = ids.observe(*e, pos); !r) return r;
        }
        if (isolated(n)) depth = 0;
        else if (n.is("fldChar")) {
            const auto type = w(parent, "fldCharType");
            if (type == "begin") ++depth;
            if (type == "end" && depth) --depth;
        }
    }
    if (!nodes.size() || parent != none) return bad_xml;
    auto unquote_ns = [](Text raw) noexcept -> Text {
        auto q = raw.find_first_of("\"'");
        if (q == Text::npos || raw.size() < q + 2) return {};
        auto end = raw.find(raw[q], q + 1);
        return end == Text::npos ? Text{} : raw.substr(q + 1, end - q - 1);
    };
    root_binds_w = false;
    root_binds_w14 = false;
    if (word_ns(nodes[0].ns)) {
        each_attribute(span(nodes[0].begin + 1 + static_cast<uint32_t>(tag(0).size()), nodes[0].open),
                       [&](Text name, Text raw) {
            if (name == "xmlns:w" && unquote_ns(raw) == nodes[0].ns) root_binds_w = true;
            if (name == "xmlns:w14" && unquote_ns(raw) == word14) root_binds_w14 = true;
        });
        if (const uint32_t body = child(0, "body"); body != none) {
            each_attribute(span(nodes[body].begin + 1 + static_cast<uint32_t>(tag(body).size()), nodes[body].open),
                           [&](Text name, Text raw) {
                if (name == "xmlns:w" && unquote_ns(raw) != nodes[0].ns) root_binds_w = false;
                if (name == "xmlns:w14" && unquote_ns(raw) != word14) root_binds_w14 = false;
            });
        }
    }
    return ids.finish();
}

Text Xml::attr(uint32_t i, Text key, Text ns) const noexcept {
    if (i == none) return {};
    const auto& e = nodes[i];
    for (uint32_t j = e.attr; j < e.attr + e.count; ++j)
        if (attrs[j].key == key && attrs[j].ns == ns) return attrs[j].value;
    return {};
}
Text Xml::tag(uint32_t i) const noexcept {
    auto s = span(nodes[i].begin + 1, nodes[i].open);
    return s.substr(0, s.find_first_of(" \r\n\t/>"));
}
uint32_t Xml::child(uint32_t p, Text name) const noexcept {
    if (p != none) for (auto i = p + 1; i < nodes[p].next; i = nodes[i].next)
        if (nodes[i].is(name)) return i;
    return none;
}
uint32_t Xml::ancestor(uint32_t i, Text name) const noexcept {
    for (auto p = nodes[i].parent; p != none; p = nodes[p].parent)
        if (nodes[p].is(name)) return p;
    return none;
}
void Xml::start(Writer& out, uint32_t i) const noexcept {
    auto& e = nodes[i];
    if (e.empty_tag()) out << span(e.begin, e.open - 2) << ">";
    else out << span(e.begin, e.open);
}
void Xml::finish(Writer& out, uint32_t i) const noexcept {
    auto& e = nodes[i];
    if (e.empty_tag()) out << "</" << tag(i) << ">";
    else out << span(e.close, e.end);
}

namespace {
bool parse_positional_paragraph(Text id, uint32_t& index) noexcept {
    if (id.starts_with("p:") || id.starts_with("P:")) {
        return number(id.substr(2), index);
    }
    if (lower(id.front()) == 'p') {
        if (!number(id.substr(1), index) || !index) return false;
        --index;
        return true;
    }
    return id.size() < 8 && number(id, index);
}
} // namespace

auto Xml::paragraph(Text id) const noexcept -> Expected<uint32_t> {
    if (id.empty()) return invalid;
    if (auto value = opc::ParagraphIds::parse(id)) {
        auto entry = ids.find(value);
        if (!entry) return stale;
        if (entry->ambiguous) return conflict;
        auto p = std::lower_bound(nodes.data(), nodes.data() + nodes.size(), entry->offset,
            [](const Element& e, std::size_t offset) { return e.begin < offset; });
        auto i = static_cast<uint32_t>(p - nodes.data());
        if (ancestor(i, "txbxContent") != none || ancestor(i, "del") != none || ancestor(i, "moveFrom") != none)
            return stale;
        return i;
    }
    uint32_t index{};
    if (!parse_positional_paragraph(id, index)) return stale;
    if (index < body_paragraphs_.size()) return body_paragraphs_[index];
    if (!body_scan_init_) {
        const auto body = child(0, "body");
        body_scan_init_ = true;
        if (body != none) {
            body_scan_pos_ = body + 1;
            body_scan_end_ = nodes[body].next;
        } else {
            body_scan_pos_ = 0;
            body_scan_end_ = 0;
        }
    }
    while (body_scan_pos_ < body_scan_end_ && body_paragraphs_.size() <= index) {
        const uint32_t cur = body_scan_pos_;
        if (nodes[cur].is("p")) {
            if (!body_paragraphs_.push(cur)) return budget;
        }
        body_scan_pos_ = nodes[cur].next;
    }
    if (index < body_paragraphs_.size()) return body_paragraphs_[index];
    return stale;
}

auto Xml::stable_uid(uint32_t i) const noexcept -> Expected<Text> {
    auto entry = ids.first(nodes[i].begin, nodes[i].open);
    return opc::ParagraphIds::format(arena, entry ? entry->stable_uid() : 0);
}

auto Xml::block_id(uint32_t i, uint32_t ordinal) const noexcept -> Expected<Text> {
    auto entry = ids.first(nodes[i].begin, nodes[i].open);
    if (entry && entry->stable_uid()) {
        if (entry->native) return attr(i, "paraId", word14);
        return stable_uid(i);
    }
    if (nodes[i].parent == none || !nodes[nodes[i].parent].is("body")) return Text{};
    char buf[24];
    std::snprintf(buf, sizeof(buf), "p:%u", ordinal);
    return copy(arena, buf);
}

// A local declaration must not rebind an inherited name in any descendant.
static auto unused_prefix(SlabArena& arena, Text bytes, Text stem) noexcept -> Expected<Text> {
    char prefix[32];
    if (stem.size() > sizeof(prefix) - 11) return invalid;
    std::memcpy(prefix, stem.data(), stem.size());
    for (uint32_t suffix = 0; ; ++suffix) {
        auto end = std::to_chars(prefix + stem.size(), prefix + sizeof(prefix), suffix).ptr;
        Text value(prefix, end - prefix);
        if (!bytes.contains(value)) return copy(arena, value);
    }
}

// Reserving holes on the body distinguishes byte-identical survivors
// without stamping or rewriting any untouched paragraphs.
auto Xml::collect_retired(uint32_t first, uint32_t end, Writer& removed) const noexcept -> Expected<void> {
    for (auto i = first; i < end; ++i) {
        if (!nodes[i].is("p")) continue;
        auto uid = stable_uid(i);
        if (!uid) return std::unexpected(uid.error());
        if (uid->empty()) continue;
        if (!removed.text().empty()) removed << " ";
        removed << *uid;
    }
    if (!removed.good()) return budget;
    return {};
}

// Only inspect the opening tags, even for operations using the streaming
// table scanner. Copy all unrelated attributes, namespace bindings and
// markup compatibility tokens byte-for-byte.
auto write_retired(const Document& doc, Text xml, Text removed, Writer& out, uint32_t& pos) noexcept
    -> Expected<void> {
    if (removed.empty()) return {};
    SlabArena arena(doc.env.memory, Budget::staging);
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel = doc.cancel}); !r) return r;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == opc::Event::Kind::Finished) return bad_xml;
        if (e->kind != opc::Event::Kind::Start || !word_ns(e->ns()) || e->local() != "body") continue;
        Text retired, ignorable;
        std::size_t a{};
        const auto tail = e->bytes.find_first_of(" \t\r\n/>");
        each_attribute(e->bytes.substr(tail), [&](Text name, Text raw) {
            if (name == "xmlns" || name.starts_with("xmlns:") || a >= e->attributes.size()) return;
            const auto key = e->attributes[a++].name;
            auto sep = key.rfind('\x1f');
            if (sep == key.npos) return;
            auto ns = key.substr(0, sep), local = key.substr(sep + 1);
            if (ns == opc::ParagraphIds::identity_ns && local == "retired") retired = raw;
            if (ns == compatibility && local == "Ignorable") ignorable = raw;
        });
        auto append = [&](Text raw, Text token) {
            auto end = static_cast<uint32_t>(raw.data() + raw.size() - 1 - xml.data());
            out << xml.substr(pos, end - pos) << " " << token;
            pos = end;
        };
        if (!retired.empty()) {
            append(retired, removed);
            return {};
        }
        auto prefix = unused_prefix(arena, xml, "oxpid");
        if (!prefix) return std::unexpected(prefix.error());
        if (!ignorable.empty()) append(ignorable, *prefix);
        auto end = static_cast<uint32_t>(e->bytes.data() + e->bytes.size() - 1 - xml.data());
        out << xml.substr(pos, end - pos) << " xmlns:" << *prefix << "=\"" << opc::ParagraphIds::identity_ns << "\"";
        if (ignorable.empty()) {
            auto mc = unused_prefix(arena, xml, "oxmc");
            if (!mc) return std::unexpected(mc.error());
            out << " xmlns:" << *mc << "=\"" << compatibility << "\" " << *mc << ":Ignorable=\"" << *prefix << "\"";
        }
        out << " " << *prefix << ":retired=\"" << removed << "\"";
        pos = end;
        return {};
    }
}

auto Xml::id_attribute(Writer& out, Text id) const noexcept -> Expected<void> {
    if (id_prefix.empty()) {
        auto name = unused_prefix(arena, bytes, "paraId");
        if (!name) return budget;
        id_prefix = *name;
    }
    out << " xmlns:" << id_prefix << "=\"" << word14 << "\" " << id_prefix << ":paraId=\"" << id << "\"";
    return {};
}

auto Xml::start_paragraph(Writer& out, uint32_t i, bool expand) const noexcept -> Expected<void> {
    const auto& e = nodes[i];
    auto entry = ids.first(e.begin, e.open);
    if (!entry || entry->native) {
        if (expand) start(out, i);
        else out << span(e.begin, e.open);
        return {};
    }
    auto id = stable_uid(i);
    if (!id) return std::unexpected(id.error());
    out << span(e.begin, e.open - (e.empty_tag() ? 2 : 1));
    if (auto r = id_attribute(out, *id); !r) return r;
    out << (e.empty_tag() && !expand ? "/>" : ">");
    return {};
}

auto Xml::textbox(Text locator) const noexcept -> Expected<uint32_t> {
    if (locator.empty()) return invalid;
    uint32_t found = none;
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (!nodes[i].is("txbxContent")) continue;
        bool hit = false;
        for (auto p = nodes[i].parent; p != none && !nodes[p].is("txbxContent"); p = nodes[p].parent) {
            const auto& e = nodes[p];
            if (e.ns == vml && e.name == "shape") {
                hit = attr(p, "id", {}) == locator;
                break;
            }
            if (e.ns == wps && e.name == "txbx") hit |= attr(p, "id", {}) == locator;
            if ((e.ns == wp || e.ns == wp_strict) && (e.name == "anchor" || e.name == "inline")) {
                for (auto j = p + 1; j < e.next; j = nodes[j].next)
                    if (nodes[j].ns == e.ns && nodes[j].name == "docPr")
                        hit |= attr(j, "id", {}) == locator || attr(j, "name", {}) == locator;
                break;
            }
        }
        if (hit) {
            if (found != none) return conflict;
            found = i;
        }
    }
    if (found == none) return stale;
    return found;
}

auto Paragraph::scan() noexcept -> Expected<void> {
    const auto& x = xml;
    uint32_t group = 0;
    for (auto i = index + 1; i < x[index].next; ++i) {
        const auto& e = x[i];
        if (e.is("pPr") || e.is("rPr")) { i = e.next - 1; continue; }
        if (e.is("del") || e.is("moveFrom") || e.is("txbxContent") || e.is("p")) {
            ++group;
            i = e.next - 1;
            continue;
        }
        if (e.is("r")) continue;
        Text value;
        if (e.is("t")) value = x.text(i);
        else if (e.is("tab")) value = "\t";
        else if (e.is("cr") || e.is("br")) value = "\n";
        else { ++group; continue; }
        const uint32_t run = e.parent;
        if (!x[run].is("r")) { ++group; continue; }
        const bool locked = e.field_depth || x[run].parent != index || (e.is("br") && !x.w(i, "type").empty()
                             && x.w(i, "type") != "textWrapping");
        auto a = static_cast<uint32_t>(plain.size());
        if (!plain.append(value.data(), value.size()) ||
            !tokens.push({i, run, a, static_cast<uint32_t>(plain.size()), group, locked})) return budget;
    }
    return {};
}

auto Paragraph::hash() const noexcept -> std::array<char, 16> {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : text()) hash = (hash ^ c) * 1099511628211ULL;
    std::array<char, 16> buf;
    for (int i = 15; i >= 0; --i, hash >>= 4) buf[i] = "0123456789abcdef"[hash & 15];
    return buf;
}

void emit_text(Writer& out, Text ns, Text text, bool deleted, bool inherited_w) noexcept {
    while (!text.empty()) {
        auto n = text.find_first_of("\r\n\t");
        auto part = text.substr(0, n);
        if (!part.empty()) {
            start_word_scoped(out, ns, deleted ? "delText" : "t", inherited_w);
            if (preserve_space(part)) out << " xml:space=\"preserve\"";
            out << ">";
            out.escape(part);
            out << (deleted ? "</w:delText>" : "</w:t>");
        }
        if (n == Text::npos) break;
        start_word_scoped(out, ns, text[n] == '\t' ? "tab" : "br", inherited_w);
        out << "/>";
        text.remove_prefix(n + (text.substr(n).starts_with("\r\n") ? 2 : 1));
    }
}
} // namespace ox::word
