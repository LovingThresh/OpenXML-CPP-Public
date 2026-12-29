#pragma once

/**
 * @file TableGrid.hpp
 * @brief Word table slices, cached layout, cell grid and serialization contract.
 */

#include "WordXml.hpp"
#include "ox/Package.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <numeric>

namespace ox::word_table {

using Kind = opc::Event::Kind;

inline constexpr Text kWordNs = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
inline constexpr Text kWordStrictNs = "http://purl.oclc.org/ooxml/wordprocessingml/main";
inline constexpr Text kWord14Ns = "http://schemas.microsoft.com/office/word/2010/wordml";
inline constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";
inline constexpr Text kOfficeDocRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument";
inline constexpr Text kOfficeDocStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument";

inline constexpr uint32_t kMaxWordGridCols = 63u;
inline constexpr int64_t kEmuPerDxa = 635;
inline constexpr int64_t kMinColWidthEmu = kEmuPerDxa;
inline constexpr int64_t kMaxColWidthEmu = INT64_C(31680) * kEmuPerDxa;
inline constexpr uint32_t kDefaultColWidthDxa = 2400u;

inline constexpr uint8_t kVMergeNone = 0;
inline constexpr uint8_t kVMergeRestart = 1;
inline constexpr uint8_t kVMergeContinue = 2;

inline bool is_word_ns(Text ns) noexcept {
    return ns == kWordNs || ns == kWordStrictNs;
}

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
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

inline bool parse_u32(Text s, uint32_t& out) noexcept {
    if (s.empty()) return false;
    uint32_t v = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i64(Text s, int64_t& out) noexcept {
    if (s.empty()) return false;
    int64_t v = 0;
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || ptr != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline uint32_t emu_to_dxa(int64_t emu) noexcept {
    if (emu <= kMinColWidthEmu) return 1u;
    if (emu >= kMaxColWidthEmu) return 31680u;
    return static_cast<uint32_t>((emu + (kEmuPerDxa / 2)) / kEmuPerDxa);
}

inline uint32_t pt100_to_dxa(int32_t pt100) noexcept {
    if (pt100 <= 0) return 0u;
    // 1 pt = 20 dxa => pt100 * 20 / 100 = pt100 / 5
    const int64_t dxa = (static_cast<int64_t>(pt100) + 2) / 5;
    if (dxa <= 0) return 1u;
    if (dxa > 31680) return 31680u;
    return static_cast<uint32_t>(dxa);
}

inline Text normalize_alignment(Text s) noexcept {
    if (eq_ascii(s, "left") || eq_ascii(s, "start")) return "left";
    if (eq_ascii(s, "center")) return "center";
    if (eq_ascii(s, "right") || eq_ascii(s, "end")) return "right";
    return {};
}

inline Text normalize_valign(Text s) noexcept {
    if (eq_ascii(s, "top")) return "top";
    if (eq_ascii(s, "center") || eq_ascii(s, "middle")) return "center";
    if (eq_ascii(s, "bottom")) return "bottom";
    return {};
}

inline Text normalize_height_rule(Text s) noexcept {
    if (eq_ascii(s, "exact")) return "exact";
    if (eq_ascii(s, "atLeast") || eq_ascii(s, "at_least")) return "atLeast";
    if (eq_ascii(s, "auto")) return "auto";
    return "atLeast";
}

inline Text strip_leading_slash(Text s) noexcept {
    while (!s.empty() && s.front() == '/') s.remove_prefix(1);
    return s;
}

inline auto copy_text(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    return Text{reinterpret_cast<const char*>(*mem), s.size()};
}

inline void write_attr_escaped(Writer& w, Text s) noexcept {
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

struct BodyTableSpan {
    uint32_t table_index{};
    uint32_t block_ord{}; // 1-based child ordinal under w:body (T<ord>)
    std::size_t start_byte{};
    std::size_t end_byte{};
};

struct BodyParagraphSpan {
    uint32_t para_index{};
    uint32_t block_ord{};
    std::size_t start_byte{};
    std::size_t end_byte{};
};

struct TableSliceHeader {
    bool root_empty_tag{};
    bool body_empty_tag{};
    std::size_t root_open_begin{};
    std::size_t root_open_end{};
    Text root_tag{};
    std::size_t body_open_begin{};
    std::size_t body_open_end{};
    Text body_tag{};
};

struct BodyLayout {
    bool found_body{};
    bool body_empty_tag{};
    bool root_empty_tag{};
    std::size_t root_open_begin{};
    std::size_t root_open_end{};
    Text root_tag{};
    std::size_t body_open_begin{};
    std::size_t body_open_end{};
    Text body_tag{};
    std::size_t body_content_end{}; // before </w:body> or <w:sectPr>
    std::size_t sectpr_start{};
    bool has_sectpr{};
    Text declare_word{};
    opc::ParagraphIds ids;
    Vec<BodyTableSpan> tables;
    Vec<BodyParagraphSpan> paragraphs;
    explicit BodyLayout(Environment& env) noexcept
        : ids(env.memory), tables(env.memory, Budget::staging), paragraphs(env.memory, Budget::staging) {}
};

inline TableSliceHeader slice_header(const BodyLayout& layout) noexcept {
    return TableSliceHeader{
        layout.root_empty_tag,
        layout.body_empty_tag,
        layout.root_open_begin,
        layout.root_open_end,
        layout.root_tag,
        layout.body_open_begin,
        layout.body_open_end,
        layout.body_tag,
    };
}

struct WordTableLayoutCache {
    EnvAllocator& mem;
    SlabArena arena;
    std::size_t part_count{};
    bool has_root_rels{};
    std::size_t root_rels_idx{};
    uint64_t root_rels_gen{};
    std::size_t doc_idx{};
    uint64_t doc_gen{};
    std::size_t doc_xml_size{};
    Text doc_uri{};
    TableSliceHeader header{};
    opc::ParagraphIds ids;
    Vec<BodyTableSpan> tables;

    explicit WordTableLayoutCache(EnvAllocator& a) noexcept
        : mem(a), arena(a, Budget::staging), ids(a), tables(a, Budget::staging) {}

    bool valid_for(const PackageRoot* parts) const noexcept {
        if (!parts || parts->items.size() != part_count) return false;
        if (has_root_rels) {
            if (root_rels_idx >= part_count || parts->items[root_rels_idx].generation != root_rels_gen ||
                !eq_ascii(parts->items[root_rels_idx].key.text(), "_rels/.rels"))
                return false;
        } else if (parts->find("_rels/.rels")) {
            return false;
        }
        if (doc_idx >= part_count || parts->items[doc_idx].generation != doc_gen ||
            !eq_ascii(parts->items[doc_idx].key.text(), doc_uri))
            return false;
        return true;
    }
};

inline Text extract_elem_prefix(Text open_tag) noexcept {
    if (open_tag.size() < 2 || open_tag[0] != '<') return {};
    std::size_t i = 1;
    while (i < open_tag.size() && open_tag[i] != ' ' && open_tag[i] != '\t' &&
           open_tag[i] != '\r' && open_tag[i] != '\n' && open_tag[i] != '/' && open_tag[i] != '>') {
        if (open_tag[i] == ':') return open_tag.substr(1, i - 1);
        ++i;
    }
    return {};
}

inline bool parse_word_on_off(Text val) noexcept {
    if (val.empty()) return true;
    return !(val == "0" || eq_ascii(val, "false") || eq_ascii(val, "off"));
}

struct WordTag {
    Text pfx{};       // e.g. "w", "m", or "" (default ns)
    Text attr_pfx{};  // e.g. "w", "m", or "w" when pfx is ""
    void open(Writer& w, Text local) const noexcept {
        w << "<";
        if (!pfx.empty()) w << pfx << ":";
        w << local;
    }
    void close(Writer& w, Text local) const noexcept {
        w << "</";
        if (!pfx.empty()) w << pfx << ":";
        w << local << ">";
    }
    void attr(Writer& w, Text local) const noexcept {
        w << " ";
        if (!attr_pfx.empty()) w << attr_pfx << ":";
        w << local << "=\"";
    }
};

inline WordTag make_word_tag(Text elem_prefix) noexcept {
    if (elem_prefix.empty()) return {Text{}, Text("w")};
    return {elem_prefix, elem_prefix};
}

struct ParsedCell {
    Text tc_open_tag{};    // verbatim "<w:tc ...>"
    std::size_t tc_begin{}, tc_open_end{}, tcpr_begin{}, tcpr_end{}, tc_end{};
    Text raw_tcpr_full{};  // verbatim "<w:tcPr>...</w:tcPr>"
    Text raw_tcpr_inner{}; // inner XML of <w:tcPr> excluding managed tags
    std::size_t cell_begin{}, first_paragraph{}, cell_end{};
    Text body_xml{};       // XML inside <w:tc> after <w:tcPr>
    Text plain_text{};
    uint32_t grid_span{1};
    uint32_t width_dxa{};
    Text width_type{};
    uint8_t v_merge{kVMergeNone};
    bool has_h_merge{};
    bool has_nested_table{};
    bool has_width{};
    Text v_align{};
    Text shading{};
    bool dirty_tcpr{};
    bool dirty_body{};
};

struct ParsedRow {
    Text tr_open_tag{};    // verbatim "<w:tr ...>"
    std::size_t row_begin{}, tr_open_end{}, trpr_begin{}, trpr_end{}, row_end{};
    Text raw_trpr_full{};  // verbatim "<w:trPr>...</w:trPr>"
    Text raw_trpr_inner{}; // inner XML of <w:trPr> excluding trHeight/tblHeader if dirty
    Vec<ParsedCell> cells;
    uint32_t height_dxa{};
    Text height_rule{};
    uint32_t grid_before{};
    uint32_t grid_after{};
    bool is_header{};
    bool dirty_trpr{};
    explicit ParsedRow(Environment& env) noexcept : cells(env.memory, Budget::staging) {}
};

struct ParsedTable {
    Text tbl_open_tag{}; // "<w:tbl ...>"
    Text word_prefix{};  // "w", "m", or "" (default ns)
    Text raw_tblpr{};    // full "<w:tblPr>...</w:tblPr>"
    Text tbl_style{};
    Text alignment{};
    uint32_t table_width_dxa{};
    Vec<uint32_t> grid_cols_dxa;
    Vec<ParsedRow> rows;
    bool has_tbl_grid{};
    explicit ParsedTable(Environment& env) noexcept
        : grid_cols_dxa(env.memory, Budget::staging), rows(env.memory, Budget::staging) {}
};

auto resolve_word_document_uri(const Document& doc, SlabArena& arena, Cancel token) noexcept -> Expected<Text>;
void destroy_word_table_cache(EnvAllocator& a, void* ptr) noexcept;
auto scan_body_layout(Environment& env, Text doc_xml, BodyLayout& out, Cancel token) noexcept
    -> Expected<void>;
auto resolve_table_index_in(const Vec<BodyTableSpan>& tables, const opc::ParagraphIds& ids,
                            Text locator) noexcept -> Expected<uint32_t>;
auto resolve_table_index(const BodyLayout& layout, Text locator) noexcept -> Expected<uint32_t>;
auto parse_table_at_header(Environment& env, Text doc_xml, std::size_t tbl_start, std::size_t tbl_end,
                           SlabArena& arena, ParsedTable& out, Cancel token,
                           const TableSliceHeader* header = nullptr) noexcept -> Expected<void>;
auto parse_table_at(Environment& env, Text doc_xml, std::size_t tbl_start, std::size_t tbl_end,
                    SlabArena& arena, ParsedTable& out, Cancel token,
                    const BodyLayout* layout = nullptr) noexcept -> Expected<void>;
auto scan_body_layout_into_cache(Environment& env, const PackageRoot* parts, Text doc_uri, Text doc_xml,
                                 Cancel token) noexcept -> Expected<WordTableLayoutCache*>;
uint32_t logical_col_count(const ParsedTable& tbl) noexcept;
auto write_paragraph(Writer& w, Text text, opc::ParagraphIds& ids, SlabArena& arena,
                     WordTag wt, const ParsedCell* original = nullptr) noexcept -> Expected<void>;
auto splice_and_commit(Document& doc, HybridTxEngine* writer, Text doc_uri, Text doc_xml,
                       std::size_t replace_start, std::size_t replace_end, Text replacement,
                       Text removed = {}) noexcept -> Expected<void>;
auto replace_table(Document& doc, HybridTxEngine* writer, Text uri, Text xml, const BodyTableSpan& span,
                   const ParsedTable& table, opc::ParagraphIds& ids, SlabArena& arena) noexcept -> Expected<void>;
auto patch_table_in_place(Document& doc, HybridTxEngine* writer, Text uri, Text doc_xml,
                          const ParsedTable& table, opc::ParagraphIds& ids,
                          SlabArena& arena) noexcept -> Expected<void>;
void write_borders_xml(Writer& w, Text borders_spec) noexcept;

} // namespace ox::word_table
