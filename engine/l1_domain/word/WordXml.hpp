#pragma once

#include "ox/ParagraphIds.hpp"
#include "../XmlWriter.hpp"
#include "../tx/PackageRoot.hpp"
#include "FieldInstruction.hpp"
#include <charconv>

namespace ox::word {
constexpr auto invalid = std::unexpected(InternalError::InvalidArgument);
constexpr auto conflict = std::unexpected(InternalError::Conflict);
constexpr auto stale = std::unexpected(InternalError::Stale);
constexpr auto budget = std::unexpected(InternalError::BudgetExceeded);
constexpr auto bad_xml = std::unexpected(InternalError::InvalidXml);
constexpr uint32_t none = UINT32_MAX;
constexpr Text transitional = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
constexpr Text strict = "http://purl.oclc.org/ooxml/wordprocessingml/main";
constexpr Text word14 = opc::ParagraphIds::ns;
constexpr Text word15 = "http://schemas.microsoft.com/office/word/2012/wordml";
constexpr Text word16cid = "http://schemas.microsoft.com/office/word/2016/wordml/cid";
constexpr Text word16cex = "http://schemas.microsoft.com/office/word/2018/wordml/cex";
constexpr Text doc_tasks = "http://schemas.microsoft.com/office/tasks/2019/documenttasks";
constexpr Text content_types = "http://schemas.openxmlformats.org/package/2006/content-types";
constexpr Text custom = "http://schemas.openxmlformats.org/officeDocument/2006/custom-properties";
constexpr Text custom_strict = "http://purl.oclc.org/ooxml/officeDocument/customProperties";
constexpr Text drawing = "http://schemas.openxmlformats.org/drawingml/2006/main";
constexpr Text strict_drawing = "http://purl.oclc.org/ooxml/drawingml/main";
constexpr Text wp = "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing";
constexpr Text wp_strict = "http://purl.oclc.org/ooxml/drawingml/wordprocessingDrawing";
constexpr Text wps = "http://schemas.microsoft.com/office/word/2010/wordprocessingShape";
constexpr Text vml = "urn:schemas-microsoft-com:vml";
constexpr Text wpg = "http://schemas.microsoft.com/office/word/2010/wordprocessingGroup";
constexpr Text pic = "http://schemas.openxmlformats.org/drawingml/2006/picture";
constexpr Text strict_pic = "http://purl.oclc.org/ooxml/drawingml/picture";
constexpr Text svg = "http://schemas.microsoft.com/office/drawing/2016/SVG/main";
constexpr Text compatibility = "http://schemas.openxmlformats.org/markup-compatibility/2006";
constexpr Text math = "http://schemas.openxmlformats.org/officeDocument/2006/math";
constexpr Text strict_math = "http://purl.oclc.org/ooxml/officeDocument/math";
constexpr Text rels = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text office = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
constexpr Text strict_office = "http://purl.oclc.org/ooxml/officeDocument/relationships";

inline bool word_ns(Text s) noexcept { return s == transitional || s == strict; }
inline bool number(Text t, uint32_t& n, int radix = 10) noexcept {
    if (t.empty()) return false;
    auto [end, ec] = std::from_chars(t.data(), t.data() + t.size(), n, radix);
    return ec == std::errc{} && end == t.data() + t.size();
}
auto copy(SlabArena&, Text) noexcept -> Expected<Text>;
auto copy_field(SlabArena&, Text source, Text& destination) noexcept -> Expected<void>;
auto main_part(const Document&, SlabArena&) noexcept -> Expected<Text>;
auto word_dir_and_rels_uri(SlabArena&, Text, Text&, Text&) noexcept -> Expected<void>;
auto resolve_relative_uri(SlabArena&, Text, Text) noexcept -> Expected<Text>;
auto resolve_word_rel_target(const Document&, SlabArena&, Text, Text, Text, Cancel) noexcept -> Expected<Text>;
auto write_or_create_word_part(Document&, PackageRoot*, HybridTxEngine*, Text, Text, Text, Text, Text, Text, Cancel) noexcept
    -> Expected<void>;

// Preorder indices and byte offsets refer to one immutable XML part. Unchanged
// siblings, unknown markup and namespace declarations are copied verbatim.
struct Attr { Text ns, key, value; };
struct Element {
    uint32_t begin{}, open{}, close{}, end{}, parent{none}, next{};
    uint32_t attr{}, count{}, offset{}, length{}, field_depth{};
    Text ns{}, name{};
    bool is(Text local) const noexcept { return word_ns(ns) && name == local; }
    bool empty_tag() const noexcept { return close == end; }
};
struct Xml {
    const Document& doc;
    SlabArena& arena;
    Text bytes{};
    Vec<Element> nodes;
    Vec<Attr> attrs;
    String decoded;
    opc::ParagraphIds ids;
    mutable Text id_prefix{};
    mutable Vec<uint32_t> body_paragraphs_;
    mutable uint32_t body_scan_pos_{none};
    mutable uint32_t body_scan_end_{};
    mutable bool body_scan_init_{};
    bool root_binds_w{};
    bool root_binds_w14{};
    explicit Xml(const Document& d, SlabArena& a) noexcept
        : doc(d), arena(a), nodes(d.env.memory, Budget::staging),
          attrs(d.env.memory, Budget::staging), decoded(d.env.memory, Budget::staging), ids(d.env.memory),
          body_paragraphs_(d.env.memory, Budget::staging) {}
    auto parse(Text) noexcept -> Expected<void>;
    const Element& operator[](uint32_t i) const noexcept { return nodes[i]; }
    Text attr(uint32_t i, Text key, Text ns) const noexcept;
    Text w(uint32_t i, Text key = "val") const noexcept {
        return i == none ? Text{} : attr(i, key, nodes[i].ns);
    }
    Text text(uint32_t i) const noexcept {
        const auto& e = nodes[i];
        return e.length ? Text(decoded.data() + e.offset, e.length) : Text{};
    }
    Text span(uint32_t a, uint32_t b) const noexcept { return bytes.substr(a, b - a); }
    Text raw(uint32_t i) const noexcept { return span(nodes[i].begin, nodes[i].end); }
    Text tag(uint32_t i) const noexcept;
    Text prefix(uint32_t i) const noexcept { auto t = tag(i); return t.substr(0, t.rfind(':') + 1); }
    uint32_t child(uint32_t p, Text name) const noexcept;
    uint32_t ancestor(uint32_t i, Text name) const noexcept;
    void start(Writer&, uint32_t i) const noexcept;
    void finish(Writer&, uint32_t i) const noexcept;
    auto paragraph(Text locator) const noexcept -> Expected<uint32_t>;
    auto textbox(Text locator) const noexcept -> Expected<uint32_t>;
    auto block_id(uint32_t i, uint32_t ordinal) const noexcept -> Expected<Text>;
    auto new_id() const noexcept -> Expected<Text> { return ids.allocate(arena); }
    auto stable_uid(uint32_t i) const noexcept -> Expected<Text>;
    auto collect_retired(uint32_t first, uint32_t end, Writer& removed) const noexcept -> Expected<void>;
    auto id_attribute(Writer&, Text id) const noexcept -> Expected<void>;
    auto start_paragraph(Writer&, uint32_t i, bool expand = true) const noexcept -> Expected<void>;
    auto block(uint32_t body, Text locator) const noexcept -> Expected<uint32_t>;
};

template<class F>
void each_attribute(Text raw, F visit) noexcept {
    while (!raw.empty()) {
        auto first = raw.find_first_not_of(" \t\r\n");
        if (first == Text::npos || raw[first] == '/' || raw[first] == '>') return;
        raw.remove_prefix(first);
        auto name = raw.substr(0, raw.find_first_of("= \t\r\n"));
        auto q = raw.find_first_of("\"'");
        if (q == Text::npos) return;
        auto end = raw.find(raw[q], q + 1);
        if (end == Text::npos) return;
        visit(name, raw.substr(0, end + 1));
        raw.remove_prefix(end + 1);
    }
}

template<class F>
void each_attribute(const Xml& x, uint32_t i, F visit) noexcept {
    each_attribute(x.span(x[i].begin + 1 + static_cast<uint32_t>(x.tag(i).size()), x[i].open), visit);
}

auto write_retired(const Document&, Text xml, Text removed, Writer&, uint32_t& pos) noexcept -> Expected<void>;
bool independent(const Xml&, uint32_t start, uint32_t end) noexcept;

struct MainStory {
    Text uri{};
    Blob data{};
    Xml xml;
    uint32_t body{none}, final{none};
    explicit MainStory(const Document& doc, SlabArena& arena) noexcept : xml(doc, arena) {}
    auto load() noexcept -> Expected<void>;
    auto block(Text id) const noexcept -> Expected<uint32_t>;
    Text office_ns() const noexcept { return xml[0].ns == strict ? strict_office : office; }
    uint32_t append_at() const noexcept { return final == none ? xml[body].close : xml[final].begin; }
};

auto relationship(const Document&, SlabArena&, Text owner, Text kind, Text id = {}) noexcept -> Expected<Text>;
auto exact_relationship(const Document&, SlabArena&, Text owner, Text exact_type) noexcept -> Expected<Text>;
auto link_part(Document&, PackageRoot&, SlabArena&, Text owner, Text type, Text target) noexcept -> Expected<Text>;
auto store_xml(Document&, PackageRoot&, Text uri, Text mime, Text xml) noexcept -> Expected<void>;
auto add_override(Document&, PackageRoot&, Text uri, Text mime) noexcept -> Expected<void>;

struct Token {
    uint32_t node, run, begin, end, group;
    bool locked;
};
struct Paragraph {
    const Xml& xml;
    const uint32_t index;
    Vec<Token> tokens;
    String plain;
    explicit Paragraph(const Xml& x, uint32_t p) noexcept
        : xml(x), index(p), tokens(x.doc.env.memory, Budget::staging), plain(x.doc.env.memory, Budget::staging) {}
    auto scan() noexcept -> Expected<void>;
    Text text() const noexcept { return plain.size() ? Text(plain.data(), plain.size()) : Text{}; }
    auto hash() const noexcept -> std::array<char, 16>;
    bool matches(Text expected) const noexcept {
        const auto actual = hash();
        return expected.empty() || equal(expected, Text(actual.data(), actual.size()));
    }
};

// A scoped declaration also works when the source uses a default namespace
// or binds the conventional prefix to an unrelated vocabulary.
inline void start_word(Writer& out, Text ns, Text tag) noexcept {
    out << "<w:" << tag << " xmlns:w=\"" << ns << "\"";
}
inline void start_word_scoped(Writer& out, Text ns, Text tag, bool inherited_w) noexcept {
    if (inherited_w) out << "<w:" << tag;
    else start_word(out, ns, tag);
}
// For newly authored elements with no inherited children only.
inline void write_new_id(Writer& out, Text word_prefix, Text id, bool inherited_w14 = false) noexcept {
    const Text prefix = word_prefix == "w14" ? "paraId" : "w14";
    if (inherited_w14 && prefix == "w14") {
        out << " w14:paraId=\"" << id << "\"";
    } else {
        out << " xmlns:" << prefix << "=\"" << word14 << "\" " << prefix << ":paraId=\"" << id << "\"";
    }
}
inline auto author_id(Writer& out, Text prefix, const opc::ParagraphIds& ids, SlabArena& arena,
                      bool inherited_w14 = false) noexcept -> Expected<void> {
    auto id = ids.allocate(arena);
    if (!id) return std::unexpected(id.error());
    write_new_id(out, prefix, *id, inherited_w14);
    return {};
}
void emit_text(Writer&, Text ns, Text text, bool deleted = false, bool inherited_w = false) noexcept;
} // namespace ox::word
