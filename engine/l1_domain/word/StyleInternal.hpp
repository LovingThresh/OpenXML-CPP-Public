#pragma once

/**
 * @file StyleInternal.hpp
 * @brief WordprocessingML part access, XML spans, paragraph indexing and shared styling primitives.
 */

#include "WordXml.hpp"

#include "../RowIndex.hpp"
#include "ox/Package.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"
#ifdef OPENXML_WORD_SCAN_PROBES
#include "WordScanProbe.hpp"
#endif

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox::word {

auto validate_xml_well_formed(Environment& env, Text xml, Cancel cancel) noexcept -> Expected<void>;

} // namespace ox::word

namespace ox::word_styles {

using Kind = opc::Event::Kind;
#ifdef OPENXML_WORD_SCAN_PROBES
using StylePull = word::probe::CountingPull;
#else
using StylePull = opc::XmlPull;
#endif

inline constexpr Text kWordNs = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
inline constexpr Text kWordStrictNs = "http://purl.oclc.org/ooxml/wordprocessingml/main";
inline constexpr Text kWord14Ns = "http://schemas.microsoft.com/office/word/2010/wordml";
inline constexpr Text kDrawNs = "http://schemas.openxmlformats.org/drawingml/2006/main";
inline constexpr Text kDrawStrictNs = "http://purl.oclc.org/ooxml/drawingml/main";
inline constexpr Text kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
inline constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";

inline constexpr Text kStylesRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles";
inline constexpr Text kNumberingRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering";
inline constexpr Text kThemeRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme";
inline constexpr Text kSettingsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings";
inline constexpr Text kFootnotesRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes";
inline constexpr Text kEndnotesRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/endnotes";

inline constexpr Text kStylesContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml";
inline constexpr Text kNumberingContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml";
inline constexpr Text kSettingsContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml";
inline constexpr Text kFootnotesContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml";
inline constexpr Text kEndnotesContentType = "application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml";
inline constexpr Text kRelsContentType = "application/vnd.openxmlformats-package.relationships+xml";

inline constexpr uint8_t kTriUnset = 0;
inline constexpr uint8_t kTriNo = 1;
inline constexpr uint8_t kTriYes = 2;

inline constexpr uint32_t kMaxStyleChainDepth = 64u;

inline bool is_word_ns(Text ns) noexcept {
    return ns == kWordNs || ns == kWordStrictNs;
}

inline bool is_draw_ns(Text ns) noexcept {
    return ns == kDrawNs || ns == kDrawStrictNs;
}

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

inline char ascii_upper(char c) noexcept {
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 32) : c;
}

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

inline Text trim_ascii(Text s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) {
        s.remove_suffix(1);
    }
    return s;
}

inline Text w_attr(const opc::Event& e, Text local) noexcept {
    for (auto [k, v] : e.attributes) {
        const auto sep = k.rfind('\x1f');
        if (sep == Text::npos) {
            if (k == local) return v;
        } else {
            const Text ns = k.substr(0, sep);
            const Text nm = k.substr(sep + 1);
            if (nm == local && (is_word_ns(ns) || ns == kWord14Ns)) return v;
        }
    }
    return {};
}

inline Text any_attr(const opc::Event& e, Text local) noexcept {
    for (auto [k, v] : e.attributes) {
        const auto sep = k.rfind('\x1f');
        const Text nm = sep == Text::npos ? k : k.substr(sep + 1);
        if (nm == local) return v;
    }
    return {};
}

inline bool parse_u32(Text s, uint32_t& out) noexcept {
    if (s.empty()) return false;
    uint32_t v = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i32(Text s, int32_t& out) noexcept {
    if (s.empty()) return false;
    int32_t v = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline auto copy_text(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    return Text{reinterpret_cast<const char*>(*mem), s.size()};
}

inline auto format_text(SlabArena& arena, const char* prefix, uint32_t val) noexcept -> Expected<Text> {
    char buf[48];
    const int n = std::snprintf(buf, sizeof(buf), "%s%u", prefix, val);
    if (n <= 0) return Text{};
    return copy_text(arena, Text(buf, static_cast<std::size_t>(n)));
}

inline void write_xml_escaped(Writer& w, Text s) noexcept {
    for (std::size_t i = 0; i < s.size(); ++i) {
        switch (s[i]) {
        case '&': w << "&amp;"; break;
        case '<': w << "&lt;"; break;
        case '>': w << "&gt;"; break;
        case '"': w << "&quot;"; break;
        default: w << s.substr(i, 1); break;
        }
    }
}

inline auto resolve_word_document_uri(const Document& doc, SlabArena& arena, Cancel token) noexcept -> Expected<Text> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    return word::main_part(doc, arena);
}

using word::resolve_word_rel_target;
using word::validate_xml_well_formed;
using word::write_or_create_word_part;
using word::word_dir_and_rels_uri;
using word::resolve_relative_uri;

struct ElementSpan {
    std::size_t start_byte{};
    std::size_t end_tag_start_byte{};
    std::size_t end_byte{};
    bool is_self_closing{};
};

// ECMA-376 CT_PPr elements that must precede <w:numPr>.
inline bool is_before_numpr_in_ppr(Text local) noexcept {
    return local == "pStyle" || local == "keepNext" || local == "keepLines" ||
           local == "pageBreakBefore" || local == "framePr" || local == "widowControl";
}

// Offsets are relative to the paragraph. Only the numbering command needs
// this side table. Capture the first direct pPr/numPr in the existing scan.
struct ParaNumEditSpans {
    std::size_t ppr_begin{}, ppr_end{}, numpr_begin{}, numpr_end{};
    std::size_t insert_at{};
    bool empty_ppr{};

    void observe(const opc::Event& e, unsigned depth, std::size_t off) noexcept {
        if (ppr_end || !is_word_ns(e.ns())) return;
        const auto loc = e.local();
        if (e.depth == depth + 1 && loc == "pPr") {
            if (e.kind == Kind::Start) ppr_begin = off;
            else if (e.kind == Kind::End) {
                ppr_end = off + e.bytes.size();
                empty_ppr = e.bytes.empty();
                if (!insert_at) insert_at = off;
            }
        } else if (ppr_begin && e.depth == depth + 2) {
            if (loc == "numPr" && !numpr_end) {
                if (e.kind == Kind::Start) numpr_begin = off;
                else if (e.kind == Kind::End) numpr_end = off + e.bytes.size();
            } else if (e.kind == Kind::Start && !insert_at && !is_before_numpr_in_ppr(loc)) {
                insert_at = off;
            }
        }
    }
};

struct NumberingIndex {
    Vec<ParaNumEditSpans> spans;
    HashMap<uint32_t, uint32_t> by_id; // word::none denotes an ambiguous native ID.
    explicit NumberingIndex(Environment& env) noexcept
        : spans(env.memory, Budget::staging), by_id(env.memory, Budget::staging) {}
};

// ---------------------------------------------------------------------------
// Body paragraph scanner (top-level paragraphs for block_id addressing)
// ---------------------------------------------------------------------------

struct BodyParaSpan : ElementSpan {
    uint32_t index{};
    std::size_t content_start{};
    bool in_table{};
    uint32_t para_id{};
    bool ambiguous{};
    Text p_style{};
    bool has_num_id{};
    uint32_t num_id{};
    uint32_t ilvl{};
    Text plain_text{};
};

inline Text element_name(Text open_tag) noexcept {
    const auto end = open_tag.find_first_of(" \t\r\n/>", 1);
    return open_tag.substr(1, end - 1);
}

inline Text expanded_word_prefix(Text prefix) noexcept { return prefix.empty() ? Text("w") : prefix; }

inline void write_word_start(Writer& w, Text prefix, Text local) noexcept {
    w << "<";
    if (!prefix.empty()) w << prefix << ":";
    w << local;
}

inline void write_word_end(Writer& w, Text prefix, Text local) noexcept {
    w << "</";
    if (!prefix.empty()) w << prefix << ":";
    w << local << ">";
}

inline void write_word_attr(Writer& w, Text prefix, Text local) noexcept {
    const Text pfx = expanded_word_prefix(prefix);
    w << pfx << ":" << local;
}

inline void write_xmlns_word(Writer& w, Text ns) noexcept {
    w << R"( xmlns:w=")" << ns << "\"";
}

auto word_namespace(Environment& env, SlabArena& arena, Text xml, Cancel cancel, Text* prefix = nullptr) noexcept
    -> Expected<Text>;
auto splice_and_commit(Document& doc, HybridTxEngine* writer, Text doc_uri, Text doc_xml,
                       std::size_t replace_start, std::size_t replace_end, Text replacement) noexcept -> Expected<void>;
auto append_element_content(Text doc_xml, const ElementSpan& p, Text inner_xml, Writer& out) noexcept -> Expected<void>;
auto scan_word_root_span(Environment& env, SlabArena& arena, Text xml, Text local_name,
                         ElementSpan& out_span, Text& out_ns, Text& out_prefix, Cancel cancel) noexcept
    -> Expected<void>;
auto scan_body_paragraphs(Environment& env, Text doc_xml, SlabArena& arena, Vec<BodyParaSpan>& out,
                          std::size_t& body_end_offset, Cancel token, Text* body_ns = nullptr,
                          Text* body_prefix = nullptr, opc::ParagraphIds* pool = nullptr,
                          NumberingIndex* numbering = nullptr) noexcept -> Expected<void>;
auto resolve_para_index(const Vec<BodyParaSpan>& paras, Text block_id,
                        const NumberingIndex* numbering = nullptr) noexcept -> Expected<uint32_t>;

} // namespace ox::word_styles
