/**
 * @file PackageMetadata.cpp
 * @brief Package core properties, personal info cleanup, comment removal, and placeholder scanning.
 */

#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "tx/PackageRoot.hpp"

#include <charconv>
#include <cstring>

namespace ox {
namespace {

constexpr Text kCorePropsType = "application/vnd.openxmlformats-package.core-properties+xml";
constexpr Text kCorePropsRelType = "http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties";
constexpr Text kCorePropsDefaultUri = "docProps/core.xml";
constexpr Text kDcNs = "http://purl.org/dc/elements/1.1/";
constexpr Text kCpNs = "http://schemas.openxmlformats.org/package/2006/metadata/core-properties";
constexpr Text kDcTermsNs = "http://purl.org/dc/terms/";
constexpr Text kRelsNs = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text kWordNs = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
constexpr Text kStrictWordNs = "http://purl.oclc.org/ooxml/wordprocessingml/main";
constexpr Text kSheetNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr Text kStrictSheetNs = "http://purl.oclc.org/ooxml/spreadsheetml/main";
constexpr Text kDrawingNs = "http://schemas.openxmlformats.org/drawingml/2006/main";
constexpr Text kStrictDrawingNs = "http://purl.oclc.org/ooxml/drawingml/main";

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

bool ends_with_ascii(Text s, Text suffix) noexcept {
    return s.size() >= suffix.size() && eq_ascii(s.substr(s.size() - suffix.size()), suffix);
}

bool starts_with_ascii(Text s, Text prefix) noexcept {
    return s.size() >= prefix.size() && eq_ascii(s.substr(0, prefix.size()), prefix);
}

bool contains_ascii(Text haystack, Text needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        if (eq_ascii(haystack.substr(i, needle.size()), needle)) return true;
    }
    return false;
}

Text trim_ascii(Text s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
        s.remove_suffix(1);
    return s;
}

struct XmlBuf {
    String data;
    bool ok{true};
    explicit XmlBuf(EnvAllocator& alloc) noexcept : data(alloc, Budget::staging) {}
    XmlBuf& append(Text s) noexcept {
        if (ok && !s.empty() && !data.append(s.data(), s.size())) ok = false;
        return *this;
    }
    XmlBuf& append_uint(uint64_t n) noexcept {
        if (!ok) return *this;
        char buf[32];
        auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), n);
        if (ec != std::errc{}) { ok = false; return *this; }
        return append(Text(buf, static_cast<std::size_t>(end - buf)));
    }
    XmlBuf& escape_text(Text s) noexcept {
        for (char c : s) {
            if (!ok) break;
            if (c == '&') append("&amp;");
            else if (c == '<') append("&lt;");
            else if (c == '>') append("&gt;");
            else append(Text(&c, 1));
        }
        return *this;
    }
    XmlBuf& escape_attr(Text s) noexcept {
        for (char c : s) {
            if (!ok) break;
            if (c == '&') append("&amp;");
            else if (c == '<') append("&lt;");
            else if (c == '>') append("&gt;");
            else if (c == '"') append("&quot;");
            else append(Text(&c, 1));
        }
        return *this;
    }
    Text text() const noexcept { return data.size() ? Text(data.data(), data.size()) : Text{}; }
};

struct CoreRecord {
    Blob title, subject, creator, keywords, description, category, revision;
    Blob last_modified_by, created, modified;
    Blob content_status, identifier, language, version;
    Blob created_xsi_type, modified_xsi_type;
};

auto parse_core_xml(Environment& env, Text xml, CoreRecord& out, Cancel token) noexcept -> Expected<void> {
    if (xml.empty()) return {};
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = token}); !r) return r;
    int active = -1;
    String accum(env.memory, Budget::staging);
    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->depth == 2) {
            accum = String(env.memory, Budget::staging);
            active = -1;
            const auto ns = ev->ns();
            const auto loc = ev->local();
            if (ns == kDcNs) {
                if (loc == "title") active = 0;
                else if (loc == "subject") active = 1;
                else if (loc == "creator") active = 2;
                else if (loc == "description") active = 4;
                else if (loc == "identifier") active = 11;
                else if (loc == "language") active = 12;
            } else if (ns == kCpNs) {
                if (loc == "keywords") active = 3;
                else if (loc == "category") active = 5;
                else if (loc == "revision") active = 6;
                else if (loc == "lastModifiedBy") active = 7;
                else if (loc == "contentStatus") active = 10;
                else if (loc == "version") active = 13;
            } else if (ns == kDcTermsNs) {
                if (loc == "created") {
                    active = 8;
                    auto xsi = ev->attr("http://www.w3.org/2001/XMLSchema-instance\x1ftype");
                    if (!xsi.empty()) {
                        auto b = env.blobs.copy(xsi, Budget::private_chunks);
                        if (!b) return std::unexpected(b.error());
                        out.created_xsi_type = std::move(*b);
                    }
                } else if (loc == "modified") {
                    active = 9;
                    auto xsi = ev->attr("http://www.w3.org/2001/XMLSchema-instance\x1ftype");
                    if (!xsi.empty()) {
                        auto b = env.blobs.copy(xsi, Budget::private_chunks);
                        if (!b) return std::unexpected(b.error());
                        out.modified_xsi_type = std::move(*b);
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::Text && active >= 0) {
            if (!accum.append(ev->bytes.data(), ev->bytes.size()))
                return std::unexpected(InternalError::BudgetExceeded);
        } else if (ev->kind == opc::Event::Kind::End && ev->depth == 2 && active >= 0) {
            if (accum.size()) {
                auto b = env.blobs.copy(Text(accum.data(), accum.size()), Budget::private_chunks);
                if (!b) return std::unexpected(b.error());
                Blob* slots[] = {
                    &out.title, &out.subject, &out.creator, &out.keywords,
                    &out.description, &out.category, &out.revision, &out.last_modified_by,
                    &out.created, &out.modified, &out.content_status, &out.identifier,
                    &out.language, &out.version
                };
                *slots[active] = std::move(*b);
            }
            active = -1;
        }
    }
    return {};
}

auto serialize_core_xml(Environment& env, const CoreRecord& rec) noexcept -> Expected<Blob> {
    XmlBuf out(env.memory);
    out.append(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
               R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties")"
               R"( xmlns:dc="http://purl.org/dc/elements/1.1/")"
               R"( xmlns:dcterms="http://purl.org/dc/terms/")"
               R"( xmlns:dcmitype="http://purl.org/dc/dcmitype/")"
               R"( xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">)");
    auto emit = [&](Text tag, const Blob& v) {
        if (!v.text().empty()) {
            out.append("<").append(tag).append(">").escape_text(v.text()).append("</").append(tag).append(">");
        }
    };
    emit("dc:title", rec.title);
    emit("dc:subject", rec.subject);
    emit("dc:creator", rec.creator);
    emit("cp:keywords", rec.keywords);
    emit("dc:description", rec.description);
    emit("cp:lastModifiedBy", rec.last_modified_by);
    emit("cp:revision", rec.revision);
    if (!rec.created.text().empty()) {
        out.append(R"(<dcterms:created xsi:type=")");
        out.escape_attr(rec.created_xsi_type.text().empty() ? Text("dcterms:W3CDTF") : rec.created_xsi_type.text());
        out.append(R"(">)").escape_text(rec.created.text()).append("</dcterms:created>");
    }
    if (!rec.modified.text().empty()) {
        out.append(R"(<dcterms:modified xsi:type=")");
        out.escape_attr(rec.modified_xsi_type.text().empty() ? Text("dcterms:W3CDTF") : rec.modified_xsi_type.text());
        out.append(R"(">)").escape_text(rec.modified.text()).append("</dcterms:modified>");
    }
    emit("cp:category", rec.category);
    emit("cp:contentStatus", rec.content_status);
    emit("dc:identifier", rec.identifier);
    emit("dc:language", rec.language);
    emit("cp:version", rec.version);
    out.append("</cp:coreProperties>");
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

auto find_core_props_part(const PackageRoot& root, Environment& env, Cancel token) noexcept -> Expected<std::size_t> {
    if (auto rels_idx = root.find("_rels/.rels"); rels_idx) {
        auto rels_blob = root.items[*rels_idx].materialize(env.blobs, token);
        if (!rels_blob) return std::unexpected(rels_blob.error());
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, rels_blob->text(), {.cancel = token}); r) {
            for (;;) {
                auto ev = pull.next();
                if (!ev || ev->kind == opc::Event::Kind::Finished) break;
                if (ev->kind == opc::Event::Kind::Start && ev->ns() == kRelsNs && ev->local() == "Relationship") {
                    auto type = ev->attr("Type");
                    if (type == kCorePropsRelType || ends_with_ascii(type, "/metadata/core-properties")) {
                        auto target = ev->attr("Target");
                        if (!target.empty()) {
                            if (auto idx = root.find(target); idx) return *idx;
                        }
                    }
                }
            }
        }
    }
    return root.find(kCorePropsDefaultUri);
}

auto ensure_core_props_rel(PackageRoot& root, Environment& env, Cancel token) noexcept -> Expected<void> {
    auto rels_idx = root.find("_rels/.rels");
    if (!rels_idx) {
        XmlBuf out(env.memory);
        out.append(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                   R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
                   R"(<Relationship Id="rIdCoreProps" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)"
                   R"(</Relationships>)");
        if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
        auto content = env.blobs.copy(out.text(), Budget::private_chunks);
        if (!content) return std::unexpected(content.error());
        auto mime = env.blobs.copy("application/vnd.openxmlformats-package.relationships+xml", Budget::private_chunks);
        if (!mime) return std::unexpected(mime.error());
        if (auto r = root.add("_rels/.rels", std::move(*mime), opc::RawBytes{std::move(*content)}); !r) return r;
        root.payload_bytes += root.items[root.items.size() - 1].retained_bytes();
        return {};
    }
    auto rels_blob = root.items[*rels_idx].materialize(env.blobs, token);
    if (!rels_blob) return std::unexpected(rels_blob.error());
    Text xml = rels_blob->text();
    if (contains_ascii(xml, "/metadata/core-properties")) return {};
    uint64_t max_id = 0;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = token}); !r) return r;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->ns() == kRelsNs && ev->local() == "Relationship") {
            auto id = ev->attr("Id");
            if (starts_with_ascii(id, "rId") && id.size() > 3) {
                uint64_t v = 0;
                auto [p, ec] = std::from_chars(id.data() + 3, id.data() + id.size(), v);
                if (ec == std::errc{} && p == id.data() + id.size() && v > max_id) max_id = v;
            }
        }
    }
    auto close_pos = xml.rfind("</Relationships>");
    if (close_pos == Text::npos) return std::unexpected(InternalError::InvalidXml);
    XmlBuf out(env.memory);
    out.append(xml.substr(0, close_pos));
    out.append(R"(<Relationship Id="rId)").append_uint(max_id + 1)
       .append(R"(" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)");
    out.append(xml.substr(close_pos));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    auto copy = env.blobs.copy(out.text(), Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    const auto prev = root.items[*rels_idx].retained_bytes();
    if (auto r = root.replace(*rels_idx, opc::RawBytes{std::move(*copy)}); !r) return r;
    root.payload_bytes = root.payload_bytes - prev + root.items[*rels_idx].retained_bytes();
    return {};
}

auto ensure_content_type_override(PackageRoot& root, Environment& env, Text part_uri, Text content_type, Cancel token) noexcept -> Expected<void> {
    auto ct_idx = root.find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = root.items[*ct_idx].materialize(env.blobs, token);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    Text xml = ct_blob->text();
    XmlBuf needle(env.memory);
    needle.append("PartName=\"/").append(part_uri).append("\"");
    if (!needle.ok) return std::unexpected(InternalError::BudgetExceeded);
    if (contains_ascii(xml, needle.text())) return {};
    auto close_pos = xml.rfind("</Types>");
    if (close_pos == Text::npos) return std::unexpected(InternalError::InvalidXml);
    XmlBuf out(env.memory);
    out.append(xml.substr(0, close_pos));
    out.append(R"(<Override PartName="/)").escape_attr(part_uri)
       .append(R"(" ContentType=")").escape_attr(content_type).append(R"("/>)");
    out.append(xml.substr(close_pos));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    auto copy = env.blobs.copy(out.text(), Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    const auto prev = root.items[*ct_idx].retained_bytes();
    if (auto r = root.replace(*ct_idx, opc::RawBytes{std::move(*copy)}); !r) return r;
    root.payload_bytes = root.payload_bytes - prev + root.items[*ct_idx].retained_bytes();
    return {};
}

// Rewrites matching attribute values inside XML start/empty tags without altering unrelated markup.
auto rewrite_xml_attributes(Environment& env, Text xml, std::span<const Text> attr_names, Text replacement,
                            uint64_t& changed_count, Cancel token) noexcept -> Expected<Blob> {
    changed_count = 0;
    XmlBuf out(env.memory);
    std::size_t pos = 0;
    std::size_t copied = 0;
    while (pos < xml.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto lt = xml.find('<', pos);
        if (lt == Text::npos) break;
        if (lt + 1 < xml.size() && (xml[lt + 1] == '/' || xml[lt + 1] == '!' || xml[lt + 1] == '?')) {
            auto gt = xml.find('>', lt + 1);
            if (gt == Text::npos) break;
            pos = gt + 1;
            continue;
        }
        auto gt = xml.find('>', lt + 1);
        if (gt == Text::npos) break;
        // Scan attributes inside [lt+1, gt)
        std::size_t cur = lt + 1;
        while (cur < gt && xml[cur] != ' ' && xml[cur] != '\t' && xml[cur] != '\r' && xml[cur] != '\n' && xml[cur] != '/')
            ++cur;
        while (cur < gt) {
            while (cur < gt && (xml[cur] == ' ' || xml[cur] == '\t' || xml[cur] == '\r' || xml[cur] == '\n' || xml[cur] == '/'))
                ++cur;
            if (cur >= gt) break;
            const std::size_t name_start = cur;
            while (cur < gt && xml[cur] != '=' && xml[cur] != ' ' && xml[cur] != '\t' && xml[cur] != '\r' && xml[cur] != '\n' && xml[cur] != '/')
                ++cur;
            const Text attr_name = xml.substr(name_start, cur - name_start);
            while (cur < gt && (xml[cur] == ' ' || xml[cur] == '\t' || xml[cur] == '\r' || xml[cur] == '\n')) ++cur;
            if (cur >= gt || xml[cur] != '=') continue;
            ++cur;
            while (cur < gt && (xml[cur] == ' ' || xml[cur] == '\t' || xml[cur] == '\r' || xml[cur] == '\n')) ++cur;
            if (cur >= gt || (xml[cur] != '"' && xml[cur] != '\'')) continue;
            const char quote = xml[cur++];
            const std::size_t val_start = cur;
            while (cur < gt && xml[cur] != quote) ++cur;
            if (cur >= gt) break;
            const Text val = xml.substr(val_start, cur - val_start);
            bool match = false;
            for (Text target : attr_names) {
                if (attr_name == target) { match = true; break; }
            }
            if (match && val != replacement && (!val.empty() || !replacement.empty())) {
                out.append(xml.substr(copied, val_start - copied));
                out.escape_attr(replacement);
                copied = cur;
                ++changed_count;
            }
            ++cur; // skip closing quote
        }
        pos = gt + 1;
    }
    if (changed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

struct CoreFieldEdit {
    Text ns;
    Text default_prefix;
    Text local;
    Text value;
    bool active{};
};

auto decode_simple_entities(Environment& env, Text raw, String& out) noexcept -> bool {
    out = String(env.memory, Budget::staging);
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '&') {
            auto semi = raw.find(';', i + 1);
            if (semi == Text::npos) return false;
            Text ent = raw.substr(i + 1, semi - (i + 1));
            if (ent == "amp") { if (!out.append("&", 1)) return false; }
            else if (ent == "lt") { if (!out.append("<", 1)) return false; }
            else if (ent == "gt") { if (!out.append(">", 1)) return false; }
            else if (ent == "quot") { if (!out.append("\"", 1)) return false; }
            else if (ent == "apos") { if (!out.append("'", 1)) return false; }
            else if (ent.starts_with("#")) {
                uint32_t cp = 0;
                const bool hex = ent.size() >= 2 && (ent[1] == 'x' || ent[1] == 'X');
                Text digits = ent.substr(hex ? 2 : 1);
                auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), cp, hex ? 16 : 10);
                if (ec != std::errc{} || end != digits.data() + digits.size() || cp == 0 || cp > 0x10FFFFu) return false;
                char u8[4];
                std::size_t len = 0;
                if (cp < 0x80u) { u8[0] = char(cp); len = 1; }
                else if (cp < 0x800u) { u8[0] = char(0xC0u | (cp >> 6)); u8[1] = char(0x80u | (cp & 0x3Fu)); len = 2; }
                else if (cp < 0x10000u) {
                    u8[0] = char(0xE0u | (cp >> 12)); u8[1] = char(0x80u | ((cp >> 6) & 0x3Fu));
                    u8[2] = char(0x80u | (cp & 0x3Fu)); len = 3;
                } else {
                    u8[0] = char(0xF0u | (cp >> 18)); u8[1] = char(0x80u | ((cp >> 12) & 0x3Fu));
                    u8[2] = char(0x80u | ((cp >> 6) & 0x3Fu)); u8[3] = char(0x80u | (cp & 0x3Fu)); len = 4;
                }
                if (!out.append(u8, len)) return false;
            } else {
                return false;
            }
            i = semi;
        } else {
            if (!out.append(&raw[i], 1)) return false;
        }
    }
    return true;
}

struct NsScopeEntry {
    Blob prefix;
    Blob uri;
    unsigned depth{};
};

auto scan_tag_xmlns(Environment& env, Text tag_bytes, unsigned depth, Vec<NsScopeEntry>& stack,
                    Cancel token) noexcept -> Expected<void> {
    if (tag_bytes.find("xmlns") == Text::npos) return {};
    std::size_t cur = 1;
    while (cur < tag_bytes.size() && tag_bytes[cur] != ' ' && tag_bytes[cur] != '\t' &&
           tag_bytes[cur] != '\r' && tag_bytes[cur] != '\n' && tag_bytes[cur] != '/' && tag_bytes[cur] != '>')
        ++cur;
    while (cur < tag_bytes.size()) {
        if ((cur & 1023u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        while (cur < tag_bytes.size() && (tag_bytes[cur] == ' ' || tag_bytes[cur] == '\t' ||
               tag_bytes[cur] == '\r' || tag_bytes[cur] == '\n' || tag_bytes[cur] == '/' || tag_bytes[cur] == '>'))
            ++cur;
        if (cur >= tag_bytes.size()) break;
        const std::size_t ns = cur;
        while (cur < tag_bytes.size() && tag_bytes[cur] != '=' && tag_bytes[cur] != ' ' &&
               tag_bytes[cur] != '\t' && tag_bytes[cur] != '\r' && tag_bytes[cur] != '\n' &&
               tag_bytes[cur] != '/' && tag_bytes[cur] != '>')
            ++cur;
        const Text aname = tag_bytes.substr(ns, cur - ns);
        while (cur < tag_bytes.size() && (tag_bytes[cur] == ' ' || tag_bytes[cur] == '\t' ||
               tag_bytes[cur] == '\r' || tag_bytes[cur] == '\n')) ++cur;
        if (cur >= tag_bytes.size() || tag_bytes[cur] != '=') continue;
        ++cur;
        while (cur < tag_bytes.size() && (tag_bytes[cur] == ' ' || tag_bytes[cur] == '\t' ||
               tag_bytes[cur] == '\r' || tag_bytes[cur] == '\n')) ++cur;
        if (cur >= tag_bytes.size() || (tag_bytes[cur] != '"' && tag_bytes[cur] != '\'')) continue;
        const char quote = tag_bytes[cur++];
        const std::size_t vs = cur;
        while (cur < tag_bytes.size() && tag_bytes[cur] != quote) ++cur;
        if (cur >= tag_bytes.size()) break;
        const Text raw_val = tag_bytes.substr(vs, cur - vs);
        ++cur;
        if (aname == "xmlns" || aname.starts_with("xmlns:")) {
            const Text prefix = aname == "xmlns" ? Text{} : aname.substr(6);
            String decoded(env.memory, Budget::staging);
            Text uri = raw_val;
            if (raw_val.find('&') != Text::npos) {
                if (!decode_simple_entities(env, raw_val, decoded))
                    return std::unexpected(InternalError::InvalidXml);
                uri = Text(decoded.data(), decoded.size());
            }
            auto pb = env.blobs.copy(prefix, Budget::staging);
            auto ub = env.blobs.copy(uri, Budget::staging);
            if (!pb || !ub) return std::unexpected(InternalError::BudgetExceeded);
            if (!stack.push({std::move(*pb), std::move(*ub), depth}))
                return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    return {};
}

auto lookup_ns_scope(const Vec<NsScopeEntry>& stack, Text prefix) noexcept -> Text {
    for (std::size_t i = stack.size(); i > 0; --i) {
        if (stack[i - 1].prefix.text() == prefix) return stack[i - 1].uri.text();
    }
    return {};
}

auto patch_core_xml(Environment& env, Text existing_xml, std::span<const CoreFieldEdit> edits,
                    Cancel token) noexcept -> Expected<Blob> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, existing_xml, {.cancel = token}); !r) return std::unexpected(r.error());

    Vec<NsScopeEntry> ns_stack(env.memory, Budget::staging);
    std::size_t root_start_off = Text::npos;
    std::size_t root_start_end = Text::npos;
    std::size_t root_end_off = Text::npos;
    bool root_self_close = false;
    Text root_raw_name{};
    Blob dc_prefix{};
    Blob cp_prefix{};
    bool has_dc_ns = false;
    bool has_cp_ns = false;

    struct SpanMatch {
        std::size_t start{};
        std::size_t end{};
        std::size_t edit_idx{};
    };
    Vec<SpanMatch> matches(env.memory, Budget::staging);
    Vec<bool> found(env.memory, Budget::staging);
    for (std::size_t i = 0; i < edits.size(); ++i) {
        if (!found.push(false)) return std::unexpected(InternalError::BudgetExceeded);
    }

    int active_match = -1;
    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (auto r = scan_tag_xmlns(env, ev->bytes, ev->depth, ns_stack, token); !r)
                return std::unexpected(r.error());
            const std::size_t tag_off = static_cast<std::size_t>(ev->bytes.data() - existing_xml.data());
            const std::size_t tag_end = tag_off + ev->bytes.size();
            if (ev->depth == 1) {
                root_start_off = tag_off;
                root_start_end = tag_end;
                root_self_close = ev->bytes.ends_with("/>");
                std::size_t nend = 1;
                while (nend < ev->bytes.size() && ev->bytes[nend] != ' ' && ev->bytes[nend] != '\t' &&
                       ev->bytes[nend] != '\r' && ev->bytes[nend] != '\n' && ev->bytes[nend] != '/' &&
                       ev->bytes[nend] != '>')
                    ++nend;
                root_raw_name = ev->bytes.substr(1, nend - 1);
                for (std::size_t i = 0; i < ns_stack.size(); ++i) {
                    if (ns_stack[i].uri.text() == kDcNs && !has_dc_ns) {
                        dc_prefix = ns_stack[i].prefix;
                        has_dc_ns = true;
                    }
                    if (ns_stack[i].uri.text() == kCpNs && !has_cp_ns) {
                        cp_prefix = ns_stack[i].prefix;
                        has_cp_ns = true;
                    }
                }
            } else if (ev->depth == 2) {
                active_match = -1;
                for (std::size_t i = 0; i < edits.size(); ++i) {
                    if (edits[i].active && ev->ns() == edits[i].ns && ev->local() == edits[i].local) {
                        if (!matches.push({tag_off, tag_end, i}))
                            return std::unexpected(InternalError::BudgetExceeded);
                        found[i] = true;
                        if (!ev->bytes.ends_with("/>")) active_match = static_cast<int>(matches.size() - 1);
                        break;
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            const std::size_t tag_off = static_cast<std::size_t>(ev->bytes.data() - existing_xml.data());
            const std::size_t tag_end = tag_off + ev->bytes.size();
            if (ev->depth == 2 && active_match >= 0) {
                if (tag_end > matches[static_cast<std::size_t>(active_match)].end) {
                    matches[static_cast<std::size_t>(active_match)].end = tag_end;
                }
                active_match = -1;
            } else if (ev->depth == 1) {
                root_end_off = root_self_close ? (root_start_end - 2) : tag_off;
            }
            while (ns_stack.size() && ns_stack[ns_stack.size() - 1].depth == ev->depth) {
                ns_stack.truncate(ns_stack.size() - 1);
            }
        }
    }

    if (root_start_off == Text::npos || root_end_off == Text::npos) {
        return std::unexpected(InternalError::InvalidXml);
    }

    bool need_dc_decl = false;
    bool need_cp_decl = false;
    bool has_inserts = false;
    for (std::size_t i = 0; i < edits.size(); ++i) {
        if (edits[i].active && !found[i] && !edits[i].value.empty()) {
            has_inserts = true;
            if (edits[i].ns == kDcNs && !has_dc_ns) need_dc_decl = true;
            if (edits[i].ns == kCpNs && !has_cp_ns) need_cp_decl = true;
        }
    }

    auto emit_elem = [&](XmlBuf& out, const CoreFieldEdit& e) {
        Text pfx = e.default_prefix;
        if (e.ns == kDcNs && has_dc_ns) pfx = dc_prefix.text();
        else if (e.ns == kCpNs && has_cp_ns) pfx = cp_prefix.text();
        out.append("<");
        if (!pfx.empty()) out.append(pfx).append(":");
        out.append(e.local).append(">").escape_text(e.value).append("</");
        if (!pfx.empty()) out.append(pfx).append(":");
        out.append(e.local).append(">");
    };

    XmlBuf out(env.memory);
    const std::size_t decl_insert_pos = root_self_close ? (root_start_end - 2) : (root_start_end - 1);
    out.append(existing_xml.substr(0, decl_insert_pos));
    if (need_dc_decl) out.append(R"( xmlns:dc="http://purl.org/dc/elements/1.1/")");
    if (need_cp_decl) out.append(R"( xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties")");
    std::size_t copied = decl_insert_pos;
    if (root_self_close && has_inserts) {
        out.append(">");
        copied = root_start_end;
    } else if (!root_self_close) {
        for (std::size_t i = 0; i < matches.size(); ++i) {
            const auto& m = matches[i];
            const auto& e = edits[m.edit_idx];
            out.append(existing_xml.substr(copied, m.start - copied));
            if (!e.value.empty()) emit_elem(out, e);
            copied = m.end;
        }
        out.append(existing_xml.substr(copied, root_end_off - copied));
        copied = root_end_off;
    }
    for (std::size_t i = 0; i < edits.size(); ++i) {
        if (edits[i].active && !found[i] && !edits[i].value.empty()) {
            emit_elem(out, edits[i]);
        }
    }
    if (root_self_close && has_inserts) {
        out.append("</").append(root_raw_name).append(">");
        copied = root_start_end;
    }
    out.append(existing_xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

// Rewrites WordprocessingML author/initials attributes matched by expanded namespace URI.
auto rewrite_word_author_attributes(Environment& env, Text xml, Text replacement,
                                    uint64_t& changed_count, Cancel token) noexcept -> Expected<Blob> {
    changed_count = 0;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = token}); !r) return std::unexpected(r.error());

    Vec<NsScopeEntry> ns_stack(env.memory, Budget::staging);
    XmlBuf out(env.memory);
    std::size_t copied = 0;

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (auto r = scan_tag_xmlns(env, ev->bytes, ev->depth, ns_stack, token); !r)
                return std::unexpected(r.error());
            bool has_target = false;
            for (auto [aname, aval] : ev->attributes) {
                const auto sep = aname.rfind('\x1f');
                if (sep == Text::npos) continue;
                const Text ans = aname.substr(0, sep);
                const Text aloc = aname.substr(sep + 1);
                if ((ans == kWordNs || ans == kStrictWordNs) && (aloc == "author" || aloc == "initials")) {
                    if (aval != replacement && (!aval.empty() || !replacement.empty())) {
                        has_target = true;
                        break;
                    }
                }
            }
            if (!has_target) continue;

            const std::size_t tag_off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
            const Text tag = ev->bytes;
            std::size_t cur = 1;
            while (cur < tag.size() && tag[cur] != ' ' && tag[cur] != '\t' && tag[cur] != '\r' &&
                   tag[cur] != '\n' && tag[cur] != '/' && tag[cur] != '>')
                ++cur;
            while (cur < tag.size()) {
                while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' || tag[cur] == '\r' ||
                       tag[cur] == '\n' || tag[cur] == '/' || tag[cur] == '>'))
                    ++cur;
                if (cur >= tag.size()) break;
                const std::size_t ns = cur;
                while (cur < tag.size() && tag[cur] != '=' && tag[cur] != ' ' && tag[cur] != '\t' &&
                       tag[cur] != '\r' && tag[cur] != '\n' && tag[cur] != '/' && tag[cur] != '>')
                    ++cur;
                const Text aname = tag.substr(ns, cur - ns);
                while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' ||
                       tag[cur] == '\r' || tag[cur] == '\n')) ++cur;
                if (cur >= tag.size() || tag[cur] != '=') continue;
                ++cur;
                while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' ||
                       tag[cur] == '\r' || tag[cur] == '\n')) ++cur;
                if (cur >= tag.size() || (tag[cur] != '"' && tag[cur] != '\'')) continue;
                const char quote = tag[cur++];
                const std::size_t vs = cur;
                while (cur < tag.size() && tag[cur] != quote) ++cur;
                if (cur >= tag.size()) break;
                const std::size_t ve = cur;
                const Text raw_val = tag.substr(vs, ve - vs);
                ++cur;
                const auto colon = aname.find(':');
                if (colon == Text::npos || aname.starts_with("xmlns:")) continue;
                const Text prefix = aname.substr(0, colon);
                const Text local = aname.substr(colon + 1);
                if (local != "author" && local != "initials") continue;
                const Text uri = lookup_ns_scope(ns_stack, prefix);
                if (uri != kWordNs && uri != kStrictWordNs) continue;
                if (raw_val != replacement && (!raw_val.empty() || !replacement.empty())) {
                    const std::size_t abs_vs = tag_off + vs;
                    const std::size_t abs_ve = tag_off + ve;
                    out.append(xml.substr(copied, abs_vs - copied));
                    out.escape_attr(replacement);
                    copied = abs_ve;
                    ++changed_count;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            while (ns_stack.size() && ns_stack[ns_stack.size() - 1].depth == ev->depth) {
                ns_stack.truncate(ns_stack.size() - 1);
            }
        }
    }
    if (changed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

// Rewrites simple leaf element inner text (e.g., <Manager>...</Manager>, <Company>...</Company>, <author>...</author>).
auto rewrite_leaf_elements(Environment& env, Text xml, std::span<const Text> local_names, Text replacement,
                           bool remove_when_empty, uint64_t& changed_count, Cancel token) noexcept -> Expected<Blob> {
    changed_count = 0;
    XmlBuf out(env.memory);
    std::size_t pos = 0;
    std::size_t copied = 0;
    while (pos < xml.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto lt = xml.find('<', pos);
        if (lt == Text::npos) break;
        if (lt + 1 < xml.size() && (xml[lt + 1] == '/' || xml[lt + 1] == '!' || xml[lt + 1] == '?')) {
            auto gt = xml.find('>', lt + 1);
            if (gt == Text::npos) break;
            pos = gt + 1;
            continue;
        }
        auto gt = xml.find('>', lt + 1);
        if (gt == Text::npos) break;
        std::size_t name_end = lt + 1;
        while (name_end < gt && xml[name_end] != ' ' && xml[name_end] != '\t' && xml[name_end] != '\r' &&
               xml[name_end] != '\n' && xml[name_end] != '/')
            ++name_end;
        const Text full_name = xml.substr(lt + 1, name_end - (lt + 1));
        const auto colon = full_name.rfind(':');
        const Text local = colon == Text::npos ? full_name : full_name.substr(colon + 1);
        bool match = false;
        for (Text target : local_names) {
            if (local == target) { match = true; break; }
        }
        const bool self_closing = (gt > lt + 1 && xml[gt - 1] == '/');
        if (!match || self_closing) {
            pos = gt + 1;
            continue;
        }
        // Find matching closing tag </full_name>
        XmlBuf close_tag(env.memory);
        close_tag.append("</").append(full_name).append(">");
        if (!close_tag.ok) return std::unexpected(InternalError::BudgetExceeded);
        auto close_pos = xml.find(close_tag.text(), gt + 1);
        if (close_pos == Text::npos) {
            pos = gt + 1;
            continue;
        }
        const Text inner = xml.substr(gt + 1, close_pos - (gt + 1));
        const std::size_t after_close = close_pos + close_tag.text().size();
        if (!inner.empty() && inner != replacement) {
            if (remove_when_empty && replacement.empty()) {
                out.append(xml.substr(copied, lt - copied));
                copied = after_close;
            } else {
                out.append(xml.substr(copied, (gt + 1) - copied));
                out.escape_text(replacement);
                copied = close_pos;
            }
            ++changed_count;
        }
        pos = after_close;
    }
    if (changed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

// Removes self-closing or empty-bodied elements matching any tag name in tags (e.g. w:commentRangeStart).
auto strip_xml_elements(Environment& env, Text xml, std::span<const Text> local_names,
                        uint64_t& removed_count, Cancel token) noexcept -> Expected<Blob> {
    removed_count = 0;
    XmlBuf out(env.memory);
    std::size_t pos = 0;
    std::size_t copied = 0;
    while (pos < xml.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto lt = xml.find('<', pos);
        if (lt == Text::npos) break;
        if (lt + 1 < xml.size() && (xml[lt + 1] == '/' || xml[lt + 1] == '!' || xml[lt + 1] == '?')) {
            auto gt = xml.find('>', lt + 1);
            if (gt == Text::npos) break;
            pos = gt + 1;
            continue;
        }
        auto gt = xml.find('>', lt + 1);
        if (gt == Text::npos) break;
        std::size_t name_end = lt + 1;
        while (name_end < gt && xml[name_end] != ' ' && xml[name_end] != '\t' && xml[name_end] != '\r' &&
               xml[name_end] != '\n' && xml[name_end] != '/')
            ++name_end;
        const Text full_name = xml.substr(lt + 1, name_end - (lt + 1));
        const auto colon = full_name.rfind(':');
        const Text local = colon == Text::npos ? full_name : full_name.substr(colon + 1);
        bool match = false;
        for (Text target : local_names) {
            if (local == target) { match = true; break; }
        }
        if (!match) {
            pos = gt + 1;
            continue;
        }
        const bool self_closing = (gt > lt + 1 && xml[gt - 1] == '/');
        std::size_t elem_end = gt + 1;
        if (!self_closing) {
            XmlBuf close_tag(env.memory);
            close_tag.append("</").append(full_name).append(">");
            if (!close_tag.ok) return std::unexpected(InternalError::BudgetExceeded);
            auto close_pos = xml.find(close_tag.text(), gt + 1);
            if (close_pos != Text::npos) elem_end = close_pos + close_tag.text().size();
        }
        out.append(xml.substr(copied, lt - copied));
        copied = elem_end;
        pos = elem_end;
        ++removed_count;
    }
    if (removed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

bool is_word_story_part(Text key) noexcept {
    if (key == "word/document.xml" || key == "word/footnotes.xml" || key == "word/endnotes.xml") return true;
    return (key.starts_with("word/header") || key.starts_with("word/footer")) && key.ends_with(".xml");
}

bool is_comment_part(Text key) noexcept {
    if (key == "word/comments.xml" || key == "word/commentsextended.xml" ||
        key == "word/commentsids.xml" || key == "word/commentsextensible.xml")
        return true;
    if ((key.starts_with("xl/comments") && key.ends_with(".xml")) ||
        (key.starts_with("xl/threadedcomments/") && key.ends_with(".xml")))
        return true;
    if ((key.starts_with("ppt/comments/") && key.ends_with(".xml")) ||
        key == "ppt/commentauthors.xml")
        return true;
    return false;
}

uint64_t count_comment_elements(Environment& env, Text xml, Cancel token) noexcept {
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = token})) return 0;
    uint64_t count = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            auto loc = ev->local();
            if (loc == "comment" || loc == "threadedComment" || loc == "cm") ++count;
        }
    }
    return count;
}

Text get_xml_attr(Text tag, Text wanted_name) noexcept {
    std::size_t cur = 1;
    while (cur < tag.size() && tag[cur] != ' ' && tag[cur] != '\t' && tag[cur] != '\r' &&
           tag[cur] != '\n' && tag[cur] != '/' && tag[cur] != '>')
        ++cur;
    while (cur < tag.size()) {
        while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' || tag[cur] == '\r' ||
               tag[cur] == '\n' || tag[cur] == '/' || tag[cur] == '>'))
            ++cur;
        if (cur >= tag.size()) break;
        const std::size_t ns = cur;
        while (cur < tag.size() && tag[cur] != '=' && tag[cur] != ' ' && tag[cur] != '\t' &&
               tag[cur] != '\r' && tag[cur] != '\n' && tag[cur] != '/' && tag[cur] != '>')
            ++cur;
        const Text aname = tag.substr(ns, cur - ns);
        while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' ||
               tag[cur] == '\r' || tag[cur] == '\n')) ++cur;
        if (cur >= tag.size() || tag[cur] != '=') continue;
        ++cur;
        while (cur < tag.size() && (tag[cur] == ' ' || tag[cur] == '\t' ||
               tag[cur] == '\r' || tag[cur] == '\n')) ++cur;
        if (cur >= tag.size() || (tag[cur] != '"' && tag[cur] != '\'')) continue;
        const char quote = tag[cur++];
        const std::size_t vs = cur;
        while (cur < tag.size() && tag[cur] != quote) ++cur;
        if (cur >= tag.size()) break;
        const Text val = tag.substr(vs, cur - vs);
        ++cur;
        if (aname == wanted_name) return val;
    }
    return {};
}

bool is_comment_rel_type(Text type_uri) noexcept {
    return ends_with_ascii(type_uri, "/comments") ||
           ends_with_ascii(type_uri, "/commentsextended") ||
           ends_with_ascii(type_uri, "/commentsids") ||
           ends_with_ascii(type_uri, "/commentsextensible") ||
           ends_with_ascii(type_uri, "/commentauthors") ||
           ends_with_ascii(type_uri, "/threadedcomments");
}

Text rels_owner_dir(Text rels_key) noexcept {
    if (eq_ascii(rels_key, "_rels/.rels")) return {};
    const auto marker = rels_key.rfind("/_rels/");
    if (marker != Text::npos) return rels_key.substr(0, marker + 1);
    return {};
}

auto filter_rels_for_comments(Environment& env, Text rels_key, Text xml, const Vec<Blob>& removed_keys,
                              uint64_t& removed_count, Cancel token) noexcept -> Expected<Blob> {
    removed_count = 0;
    const Text base_dir = rels_owner_dir(rels_key);
    XmlBuf out(env.memory);
    std::size_t pos = 0;
    std::size_t copied = 0;
    while (pos < xml.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto lt = xml.find("<Relationship", pos);
        if (lt == Text::npos) break;
        // Require tag-name boundary so "<Relationships" is never mistaken for "<Relationship".
        if (lt + 13 < xml.size()) {
            const char after = xml[lt + 13];
            if (after != ' ' && after != '\t' && after != '\r' && after != '\n' && after != '/' && after != '>') {
                pos = lt + 13;
                continue;
            }
        }
        auto gt = xml.find('>', lt + 13);
        if (gt == Text::npos) break;
        std::size_t elem_end = gt + 1;
        if (xml[gt - 1] != '/') {
            auto close_pos = xml.find("</Relationship>", gt + 1);
            if (close_pos != Text::npos) elem_end = close_pos + 15;
        }
        const Text tag = xml.substr(lt, gt + 1 - lt);
        const Text target_mode = get_xml_attr(tag, "TargetMode");
        bool drop = false;
        if (!eq_ascii(target_mode, "External")) {
            const Text rel_type = get_xml_attr(tag, "Type");
            if (is_comment_rel_type(rel_type)) {
                drop = true;
            } else {
                const Text target = get_xml_attr(tag, "Target");
                if (!target.empty()) {
                    XmlBuf joined(env.memory);
                    if (target.starts_with("/")) {
                        joined.append(target.substr(1));
                    } else {
                        joined.append(base_dir).append(target);
                    }
                    if (!joined.ok) return std::unexpected(InternalError::BudgetExceeded);
                    const Text raw_joined = joined.text();
                    String canon_buf(env.memory, Budget::staging);
                    if (!canon_buf.reserve(raw_joined.size() + 1)) {
                        return std::unexpected(InternalError::BudgetExceeded);
                    }
                    if (auto canon = opc::canonical(raw_joined, canon_buf.data()); canon) {
                        for (std::size_t i = 0; i < removed_keys.size(); ++i) {
                            if (*canon == removed_keys[i].text()) {
                                drop = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
        if (drop) {
            out.append(xml.substr(copied, lt - copied));
            copied = elem_end;
            ++removed_count;
        }
        pos = elem_end;
    }
    if (removed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

auto filter_content_types_for_removed(Environment& env, Text xml, const Vec<Blob>& removed_keys,
                                      uint64_t& removed_count, Cancel token) noexcept -> Expected<Blob> {
    removed_count = 0;
    XmlBuf out(env.memory);
    std::size_t pos = 0;
    std::size_t copied = 0;
    while (pos < xml.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto lt = xml.find("<Override", pos);
        if (lt == Text::npos) break;
        auto gt = xml.find('>', lt + 9);
        if (gt == Text::npos) break;
        std::size_t elem_end = gt + 1;
        if (xml[gt - 1] != '/') {
            auto close_pos = xml.find("</Override>", gt + 1);
            if (close_pos != Text::npos) elem_end = close_pos + 11;
        }
        const Text tag = xml.substr(lt, elem_end - lt);
        bool drop = false;
        for (std::size_t i = 0; i < removed_keys.size(); ++i) {
            XmlBuf needle(env.memory);
            needle.append("PartName=\"/").append(removed_keys[i].text()).append("\"");
            if (!needle.ok) return std::unexpected(InternalError::BudgetExceeded);
            if (contains_ascii(tag, needle.text())) { drop = true; break; }
        }
        if (drop) {
            out.append(xml.substr(copied, lt - copied));
            copied = elem_end;
            ++removed_count;
        }
        pos = elem_end;
    }
    if (removed_count == 0) return Blob{};
    out.append(xml.substr(copied));
    if (!out.ok) return std::unexpected(InternalError::BudgetExceeded);
    return env.blobs.copy(out.text(), Budget::private_chunks);
}

auto scan_text_for_placeholders(Environment& env, Text content, Text open_delim, Text close_delim,
                                Text location, Vec<PlaceholderMatch>& out, Cancel token) noexcept -> Expected<void> {
    std::size_t pos = 0;
    while (pos < content.size()) {
        if ((pos & 4095u) == 0 && token.requested()) return std::unexpected(InternalError::Cancelled);
        auto start = content.find(open_delim, pos);
        if (start == Text::npos) break;
        auto inner_start = start + open_delim.size();
        auto close = content.find(close_delim, inner_start);
        if (close == Text::npos) break;
        // If another open delimiter appears before close, advance to the innermost opener.
        auto nested = content.find(open_delim, inner_start);
        while (nested != Text::npos && nested < close) {
            start = nested;
            inner_start = start + open_delim.size();
            nested = content.find(open_delim, inner_start);
        }
        const Text raw_key = content.substr(inner_start, close - inner_start);
        const Text key = trim_ascii(raw_key);
        const Text full = content.substr(start, (close + close_delim.size()) - start);
        if (!key.empty()) {
            auto bk = env.blobs.copy(key, Budget::staging);
            if (!bk) return std::unexpected(bk.error());
            auto bf = env.blobs.copy(full, Budget::staging);
            if (!bf) return std::unexpected(bf.error());
            auto bl = env.blobs.copy(location, Budget::staging);
            if (!bl) return std::unexpected(bl.error());
            if (auto r = out.push({std::move(*bk), std::move(*bf), std::move(*bl)}); !r)
                return std::unexpected(r.error());
        }
        pos = close + close_delim.size();
    }
    return {};
}

} // namespace

auto Document::get_core_properties(CoreProperties& out, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out = {};
    CoreRecord rec{};
    if (!parts_) {
        if (!core_props_.text().empty()) {
            if (auto r = parse_core_xml(env, core_props_.text(), rec, token); !r) return r;
        }
    } else {
        auto idx = find_core_props_part(*parts_, env, token);
        if (!idx) {
            if (idx.error() == InternalError::Stale) return {};
            return std::unexpected(idx.error());
        }
        auto blob = parts_->items[*idx].materialize(env.blobs, token);
        if (!blob) return std::unexpected(blob.error());
        if (auto r = parse_core_xml(env, blob->text(), rec, token); !r) return r;
    }
    out.title = std::move(rec.title);
    out.subject = std::move(rec.subject);
    out.creator = std::move(rec.creator);
    out.keywords = std::move(rec.keywords);
    out.description = std::move(rec.description);
    out.category = std::move(rec.category);
    out.revision = std::move(rec.revision);
    out.last_modified_by = std::move(rec.last_modified_by);
    out.created = std::move(rec.created);
    out.modified = std::move(rec.modified);
    return {};
}

auto Document::set_core_properties(HybridTxEngine* writer, const CorePropertiesPatch& patch,
                                   Cancel token) noexcept -> Expected<uint64_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);

    CoreRecord rec{};
    Blob existing_xml_blob;
    std::size_t existing_idx = SIZE_MAX;
    if (!parts_) {
        if (!core_props_.text().empty()) {
            existing_xml_blob = core_props_;
            if (auto r = parse_core_xml(env, core_props_.text(), rec, token); !r) return std::unexpected(r.error());
        }
    } else {
        if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
        auto idx = find_core_props_part(*parts_, env, token);
        if (idx) {
            existing_idx = *idx;
            auto blob = parts_->items[existing_idx].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            existing_xml_blob = std::move(*blob);
            if (auto r = parse_core_xml(env, existing_xml_blob.text(), rec, token); !r) return std::unexpected(r.error());
        } else if (idx.error() != InternalError::Stale) {
            return std::unexpected(idx.error());
        }
    }

    uint64_t updated = 0;
    auto apply_field = [&](uint32_t bit, Text value, Blob& slot) noexcept -> Expected<void> {
        if (!(patch.mask & (1u << bit))) return {};
        if (value.empty()) {
            if (!slot.text().empty()) {
                slot = {};
                ++updated;
            }
            return {};
        }
        if (slot.text() != value) {
            auto b = env.blobs.copy(value, Budget::private_chunks);
            if (!b) return std::unexpected(b.error());
            slot = std::move(*b);
            ++updated;
        }
        return {};
    };
    if (auto r = apply_field(0, patch.title, rec.title); !r) return std::unexpected(r.error());
    if (auto r = apply_field(1, patch.subject, rec.subject); !r) return std::unexpected(r.error());
    if (auto r = apply_field(2, patch.creator, rec.creator); !r) return std::unexpected(r.error());
    if (auto r = apply_field(3, patch.keywords, rec.keywords); !r) return std::unexpected(r.error());
    if (auto r = apply_field(4, patch.description, rec.description); !r) return std::unexpected(r.error());
    if (auto r = apply_field(5, patch.category, rec.category); !r) return std::unexpected(r.error());
    if (auto r = apply_field(6, patch.revision, rec.revision); !r) return std::unexpected(r.error());

    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    const CoreFieldEdit core_edits[] = {
        {kDcNs, "dc", "title", patch.title, (patch.mask & (1u << 0)) != 0},
        {kDcNs, "dc", "subject", patch.subject, (patch.mask & (1u << 1)) != 0},
        {kDcNs, "dc", "creator", patch.creator, (patch.mask & (1u << 2)) != 0},
        {kCpNs, "cp", "keywords", patch.keywords, (patch.mask & (1u << 3)) != 0},
        {kDcNs, "dc", "description", patch.description, (patch.mask & (1u << 4)) != 0},
        {kCpNs, "cp", "category", patch.category, (patch.mask & (1u << 5)) != 0},
        {kCpNs, "cp", "revision", patch.revision, (patch.mask & (1u << 6)) != 0},
    };
    auto serialized = !existing_xml_blob.text().empty()
        ? patch_core_xml(env, existing_xml_blob.text(), core_edits, token)
        : serialize_core_xml(env, rec);
    if (!serialized) return std::unexpected(serialized.error());

    if (!parts_) {
        core_props_ = std::move(*serialized);
        if (updated > 0) ++revision;
        return updated;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (existing_idx != SIZE_MAX) {
        const auto prev = parts_->items[existing_idx].retained_bytes();
        if (auto r = parts_->replace(existing_idx, opc::RawBytes{std::move(*serialized)}); !r)
            return std::unexpected(r.error());
        parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[existing_idx].retained_bytes();
    } else {
        auto mime = env.blobs.copy(kCorePropsType, Budget::private_chunks);
        if (!mime) return std::unexpected(mime.error());
        if (auto r = parts_->add(kCorePropsDefaultUri, std::move(*mime), opc::RawBytes{std::move(*serialized)}); !r)
            return std::unexpected(r.error());
        parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();
        if (auto r = ensure_core_props_rel(*parts_, env, token); !r) return std::unexpected(r.error());
        if (auto r = ensure_content_type_override(*parts_, env, kCorePropsDefaultUri, kCorePropsType, token); !r)
            return std::unexpected(r.error());
    }
    ++revision;
    return updated;
}

auto Document::remove_personal_info(HybridTxEngine* writer, Text anonymized_author, bool has_author,
                                    CleanupSummary& out, Cancel token) noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    out = {};
    const Text author = has_author ? anonymized_author : Text{};

    if (!parts_) {
        if (!core_props_.text().empty()) {
            CoreRecord rec{};
            if (auto r = parse_core_xml(env, core_props_.text(), rec, token); !r) return r;
            uint64_t removed = 0;
            auto scrub = [&](Blob& slot) noexcept -> Expected<void> {
                if (slot.text().empty() || slot.text() == author) return {};
                if (author.empty()) slot = {};
                else {
                    auto b = env.blobs.copy(author, Budget::private_chunks);
                    if (!b) return std::unexpected(b.error());
                    slot = std::move(*b);
                }
                ++removed;
                return {};
            };
            if (auto r = scrub(rec.creator); !r) return r;
            if (auto r = scrub(rec.last_modified_by); !r) return r;
            if (removed > 0) {
                const CoreFieldEdit scrub_edits[] = {
                    {kDcNs, "dc", "creator", author, true},
                    {kCpNs, "cp", "lastModifiedBy", author, true},
                };
                auto xml = patch_core_xml(env, core_props_.text(), scrub_edits, token);
                if (!xml) return std::unexpected(xml.error());
                core_props_ = std::move(*xml);
                out.removed_items = removed;
                out.modified_parts = 1;
                ++revision;
            }
        }
        return {};
    }

    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);

    struct Pending { std::size_t idx; Blob xml; };
    Vec<Pending> edits(env.memory, Budget::staging);

    // 1. Core properties
    std::size_t core_idx = SIZE_MAX;
    if (auto found = find_core_props_part(*parts_, env, token); found) {
        core_idx = *found;
        auto blob = parts_->items[core_idx].materialize(env.blobs, token);
        if (!blob) return std::unexpected(blob.error());
        CoreRecord rec{};
        if (auto r = parse_core_xml(env, blob->text(), rec, token); !r) return r;
        uint64_t removed = 0;
        auto scrub = [&](Blob& slot) noexcept -> Expected<void> {
            if (slot.text().empty() || slot.text() == author) return {};
            if (author.empty()) slot = {};
            else {
                auto b = env.blobs.copy(author, Budget::private_chunks);
                if (!b) return std::unexpected(b.error());
                slot = std::move(*b);
            }
            ++removed;
            return {};
        };
        if (auto r = scrub(rec.creator); !r) return r;
        if (auto r = scrub(rec.last_modified_by); !r) return r;
        if (removed > 0) {
            const CoreFieldEdit scrub_edits[] = {
                {kDcNs, "dc", "creator", author, true},
                {kCpNs, "cp", "lastModifiedBy", author, true},
            };
            auto xml = patch_core_xml(env, blob->text(), scrub_edits, token);
            if (!xml) return std::unexpected(xml.error());
            if (auto r = edits.push({core_idx, std::move(*xml)}); !r) return std::unexpected(r.error());
            out.removed_items += removed;
        }
    } else if (found.error() != InternalError::Stale) {
        return std::unexpected(found.error());
    }

    // 2. App properties & three-domain author/initials attributes
    constexpr Text app_tags[] = {"Manager", "Company"};
    constexpr Text sheet_author_tags[] = {"author"};
    constexpr Text sheet_person_attrs[] = {"displayName"};
    constexpr Text deck_author_attrs[] = {"name", "initials"};

    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        if (i == core_idx) continue;
        const auto key = parts_->items[i].key.text();
        uint64_t changed = 0;
        Expected<Blob> next = Blob{};
        if (key == "docprops/app.xml") {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = rewrite_leaf_elements(env, blob->text(), app_tags, Text{}, true, changed, token);
        } else if (is_word_story_part(key) || key == "word/comments.xml") {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = rewrite_word_author_attributes(env, blob->text(), author, changed, token);
        } else if (key.starts_with("xl/comments") && key.ends_with(".xml")) {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = rewrite_leaf_elements(env, blob->text(), sheet_author_tags, author, false, changed, token);
        } else if (key.starts_with("xl/persons/") && key.ends_with(".xml")) {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = rewrite_xml_attributes(env, blob->text(), sheet_person_attrs, author, changed, token);
        } else if (key == "ppt/commentauthors.xml") {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = rewrite_xml_attributes(env, blob->text(), deck_author_attrs, author, changed, token);
        } else {
            continue;
        }
        if (!next) return std::unexpected(next.error());
        if (changed > 0) {
            if (auto r = edits.push({i, std::move(*next)}); !r) return std::unexpected(r.error());
            out.removed_items += changed;
        }
    }

    if (edits.size() == 0) return {};
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return r;
    }
    for (std::size_t i = 0; i < edits.size(); ++i) {
        const auto idx = edits[i].idx;
        const auto prev = parts_->items[idx].retained_bytes();
        if (auto r = parts_->replace(idx, opc::RawBytes{std::move(edits[i].xml)}); !r) return r;
        parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[idx].retained_bytes();
    }
    out.modified_parts = edits.size();
    ++revision;
    return {};
}

auto Document::remove_comments(HybridTxEngine* writer, CleanupSummary& out, Cancel token) noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    out = {};
    if (!parts_) return {};
    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);

    Vec<std::size_t> remove_indices(env.memory, Budget::staging);
    Vec<Blob> removed_keys(env.memory, Budget::staging);
    uint64_t comment_items = 0;

    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto key = parts_->items[i].key.text();
        if (!is_comment_part(key)) continue;
        auto blob = parts_->items[i].materialize(env.blobs, token);
        if (!blob) return std::unexpected(blob.error());
        const uint64_t n = count_comment_elements(env, blob->text(), token);
        comment_items += n;
        if (auto r = remove_indices.push(i); !r) return std::unexpected(r.error());
        if (auto r = removed_keys.push(parts_->items[i].key); !r) return std::unexpected(r.error());
    }

    struct Pending { std::size_t idx; Blob xml; };
    Vec<Pending> edits(env.memory, Budget::staging);
    constexpr Text word_comment_markers[] = {"commentRangeStart", "commentRangeEnd", "commentReference"};

    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto key = parts_->items[i].key.text();
        if (is_comment_part(key)) continue;
        uint64_t changed = 0;
        Expected<Blob> next = Blob{};
        if (is_word_story_part(key)) {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = strip_xml_elements(env, blob->text(), word_comment_markers, changed, token);
        } else if (key.ends_with(".rels") && removed_keys.size() > 0) {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = filter_rels_for_comments(env, key, blob->text(), removed_keys, changed, token);
        } else if (key == "[content_types].xml" && removed_keys.size() > 0) {
            auto blob = parts_->items[i].materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            next = filter_content_types_for_removed(env, blob->text(), removed_keys, changed, token);
        } else {
            continue;
        }
        if (!next) return std::unexpected(next.error());
        if (changed > 0) {
            if (auto r = edits.push({i, std::move(*next)}); !r) return std::unexpected(r.error());
        }
    }

    if (remove_indices.size() == 0 && edits.size() == 0) return {};
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return r;
    }

    // Apply content edits first (before indices shift from removals).
    for (std::size_t i = 0; i < edits.size(); ++i) {
        const auto idx = edits[i].idx;
        const auto prev = parts_->items[idx].retained_bytes();
        if (auto r = parts_->replace(idx, opc::RawBytes{std::move(edits[i].xml)}); !r) return r;
        parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[idx].retained_bytes();
    }
    // Remove comment parts in reverse index order.
    for (std::size_t k = remove_indices.size(); k > 0; --k) {
        const auto idx = remove_indices[k - 1];
        const auto prev = parts_->items[idx].retained_bytes();
        if (auto r = parts_->remove(idx); !r) return r;
        parts_->payload_bytes -= prev;
    }

    out.removed_items = comment_items > 0 ? comment_items : remove_indices.size();
    out.modified_parts = edits.size() + remove_indices.size();
    ++revision;
    return {};
}

auto Document::scan_placeholders(Text open_delim, Text close_delim, Vec<PlaceholderMatch>& out,
                                 Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (open_delim.empty() || close_delim.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!parts_) return {};

    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = parts_->items[i];
        const auto key = part.key.text();
        const auto name = part.name.text();

        if (is_word_story_part(key)) {
            auto blob = part.materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return r;
            uint64_t para_idx = 0;
            bool in_p = false, in_t = false;
            unsigned p_depth = 0;
            String para_text(env.memory, Budget::staging);
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                const bool wns = (ev->ns() == kWordNs || ev->ns() == kStrictWordNs);
                if (ev->kind == opc::Event::Kind::Start && wns) {
                    if (ev->local() == "p" && !in_p) {
                        in_p = true;
                        p_depth = ev->depth;
                        para_text = String(env.memory, Budget::staging);
                    } else if (ev->local() == "t" && in_p) {
                        in_t = true;
                    }
                } else if (ev->kind == opc::Event::Kind::Text && in_t) {
                    if (!para_text.append(ev->bytes.data(), ev->bytes.size()))
                        return std::unexpected(InternalError::BudgetExceeded);
                } else if (ev->kind == opc::Event::Kind::End && wns) {
                    if (ev->local() == "t") in_t = false;
                    else if (ev->local() == "p" && in_p && ev->depth == p_depth) {
                        if (para_text.size()) {
                            XmlBuf loc(env.memory);
                            loc.append(name).append(":p[").append_uint(para_idx).append("]");
                            if (!loc.ok) return std::unexpected(InternalError::BudgetExceeded);
                            if (auto r = scan_text_for_placeholders(
                                    env, Text(para_text.data(), para_text.size()),
                                    open_delim, close_delim, loc.text(), out, token); !r)
                                return r;
                        }
                        ++para_idx;
                        in_p = false;
                    }
                }
            }
        } else if (key == "xl/sharedstrings.xml") {
            auto blob = part.materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return r;
            uint64_t si_idx = 0;
            bool in_si = false, in_t = false;
            String si_text(env.memory, Budget::staging);
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                const bool sns = (ev->ns() == kSheetNs || ev->ns() == kStrictSheetNs);
                if (ev->kind == opc::Event::Kind::Start && sns) {
                    if (ev->local() == "si") {
                        in_si = true;
                        si_text = String(env.memory, Budget::staging);
                    } else if (ev->local() == "t" && in_si) {
                        in_t = true;
                    }
                } else if (ev->kind == opc::Event::Kind::Text && in_t) {
                    if (!si_text.append(ev->bytes.data(), ev->bytes.size()))
                        return std::unexpected(InternalError::BudgetExceeded);
                } else if (ev->kind == opc::Event::Kind::End && sns) {
                    if (ev->local() == "t") in_t = false;
                    else if (ev->local() == "si" && in_si) {
                        if (si_text.size()) {
                            XmlBuf loc(env.memory);
                            loc.append(name).append(":si[").append_uint(si_idx).append("]");
                            if (!loc.ok) return std::unexpected(InternalError::BudgetExceeded);
                            if (auto r = scan_text_for_placeholders(
                                    env, Text(si_text.data(), si_text.size()),
                                    open_delim, close_delim, loc.text(), out, token); !r)
                                return r;
                        }
                        ++si_idx;
                        in_si = false;
                    }
                }
            }
        } else if (key.starts_with("xl/worksheets/") && key.ends_with(".xml")) {
            auto blob = part.materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return r;
            String cell_ref(env.memory, Budget::staging);
            String cell_text(env.memory, Budget::staging);
            bool in_is = false, in_t = false;
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                const bool sns = (ev->ns() == kSheetNs || ev->ns() == kStrictSheetNs);
                if (ev->kind == opc::Event::Kind::Start && sns) {
                    if (ev->local() == "c") {
                        cell_ref = String(env.memory, Budget::staging);
                        auto ref = ev->attr("r");
                        if (!ref.empty() && !cell_ref.append(ref.data(), ref.size()))
                            return std::unexpected(InternalError::BudgetExceeded);
                    } else if (ev->local() == "is") {
                        in_is = true;
                        cell_text = String(env.memory, Budget::staging);
                    } else if (ev->local() == "t" && in_is) {
                        in_t = true;
                    }
                } else if (ev->kind == opc::Event::Kind::Text && in_t) {
                    if (!cell_text.append(ev->bytes.data(), ev->bytes.size()))
                        return std::unexpected(InternalError::BudgetExceeded);
                } else if (ev->kind == opc::Event::Kind::End && sns) {
                    if (ev->local() == "t") in_t = false;
                    else if (ev->local() == "is" && in_is) {
                        if (cell_text.size()) {
                            XmlBuf loc(env.memory);
                            loc.append(name).append(":cell[")
                               .append(cell_ref.size() ? Text(cell_ref.data(), cell_ref.size()) : Text("?"))
                               .append("]");
                            if (!loc.ok) return std::unexpected(InternalError::BudgetExceeded);
                            if (auto r = scan_text_for_placeholders(
                                    env, Text(cell_text.data(), cell_text.size()),
                                    open_delim, close_delim, loc.text(), out, token); !r)
                                return r;
                        }
                        in_is = false;
                    }
                }
            }
        } else if (key.starts_with("ppt/slides/") && key.ends_with(".xml")) {
            auto blob = part.materialize(env.blobs, token);
            if (!blob) return std::unexpected(blob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return r;
            uint64_t para_idx = 0;
            bool in_p = false, in_t = false;
            String para_text(env.memory, Budget::staging);
            for (;;) {
                auto ev = pull.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == opc::Event::Kind::Finished) break;
                const bool dns = (ev->ns() == kDrawingNs || ev->ns() == kStrictDrawingNs);
                if (ev->kind == opc::Event::Kind::Start && dns) {
                    if (ev->local() == "p") {
                        in_p = true;
                        para_text = String(env.memory, Budget::staging);
                    } else if (ev->local() == "t" && in_p) {
                        in_t = true;
                    }
                } else if (ev->kind == opc::Event::Kind::Text && in_t) {
                    if (!para_text.append(ev->bytes.data(), ev->bytes.size()))
                        return std::unexpected(InternalError::BudgetExceeded);
                } else if (ev->kind == opc::Event::Kind::End && dns) {
                    if (ev->local() == "t") in_t = false;
                    else if (ev->local() == "p" && in_p) {
                        if (para_text.size()) {
                            XmlBuf loc(env.memory);
                            loc.append(name).append(":p[").append_uint(para_idx).append("]");
                            if (!loc.ok) return std::unexpected(InternalError::BudgetExceeded);
                            if (auto r = scan_text_for_placeholders(
                                    env, Text(para_text.data(), para_text.size()),
                                    open_delim, close_delim, loc.text(), out, token); !r)
                                return r;
                        }
                        ++para_idx;
                        in_p = false;
                    }
                }
            }
        }
    }
    return {};
}

} // namespace ox
