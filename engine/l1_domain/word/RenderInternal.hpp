#pragma once

/**
 * @file RenderInternal.hpp
 * @brief Shared Word projection identifiers, numeric parsing, story parts and relationships.
 */

#include "WordXml.hpp"
#include "../RowIndex.hpp"
#include "ox/WordRenderTypes.hpp"
#include "FieldInstruction.hpp"
#include "Layout.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

#if OPENXML_ENABLE_WORD

namespace ox::word_render {

using Kind = opc::Event::Kind;

inline constexpr uint32_t kLayerAppDefault = 0u;
inline constexpr uint32_t kLayerDocDefault = 1u;
inline constexpr uint32_t kLayerTable      = 2u;
inline constexpr uint32_t kLayerNumbering  = 3u;
inline constexpr uint32_t kLayerParaStyle  = 4u;
inline constexpr uint32_t kLayerCharStyle  = 5u;
inline constexpr uint32_t kLayerDirect     = 6u;

inline constexpr uint32_t kStyleParagraph = 0u;
inline constexpr uint32_t kStyleCharacter = 1u;
inline constexpr uint32_t kStyleTable     = 2u;
inline constexpr uint32_t kStyleNumbering = 3u;
inline constexpr uint32_t kStyleUnknown   = 4u;

inline constexpr uint32_t kAlignLeft       = 0u;
inline constexpr uint32_t kAlignCenter     = 1u;
inline constexpr uint32_t kAlignRight      = 2u;
inline constexpr uint32_t kAlignBoth       = 3u;
inline constexpr uint32_t kAlignDistribute = 4u;
inline constexpr uint32_t kAlignUnknown    = 5u;

inline constexpr uint32_t kResUnknown = 0u;
inline constexpr uint32_t kResImage   = 1u;
inline constexpr uint32_t kResSvg     = 2u;
inline constexpr uint32_t kResChart   = 3u;
inline constexpr uint32_t kResOle     = 4u;
inline constexpr uint32_t kResShape   = 5u;
inline constexpr uint32_t kResOther   = 6u;

inline constexpr uint32_t kScopeBody     = 0u;
inline constexpr uint32_t kScopeHeader   = 1u;
inline constexpr uint32_t kScopeFooter   = 2u;
inline constexpr uint32_t kScopeFootnote = 3u;
inline constexpr uint32_t kScopeEndnote  = 4u;
inline constexpr uint32_t kScopeComment  = 5u;

inline constexpr uint8_t kTriUnset = 0u;
inline constexpr uint8_t kTriNo    = 1u;
inline constexpr uint8_t kTriYes   = 2u;

inline constexpr uint32_t kMaxChainDepth = 32u;
inline constexpr int64_t kEmuPerDxa = 635;

inline constexpr Text kChartNs = "http://schemas.openxmlformats.org/drawingml/2006/chart";
inline constexpr Text kChartStrictNs = "http://purl.oclc.org/ooxml/drawingml/chart";

inline constexpr std::array<Text, 12> kThemeSlotNames = {
    "dk1", "lt1", "dk2", "lt2",
    "accent1", "accent2", "accent3", "accent4", "accent5", "accent6",
    "hlink", "folHlink"
};

inline bool is_draw_ns(Text ns) noexcept {
    return ns == word::drawing || ns == word::strict_drawing;
}

inline bool is_wp_ns(Text ns) noexcept {
    return ns == word::wp || ns == word::wp_strict;
}

inline bool is_pic_ns(Text ns) noexcept {
    return ns == word::pic || ns == word::strict_pic;
}

inline bool is_rel_ns(Text ns) noexcept {
    return ns == word::office || ns == word::strict_office;
}

inline bool is_chart_ns(Text ns) noexcept {
    return ns == kChartNs || ns == kChartStrictNs;
}

inline Text trim_ws(Text s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
        s.remove_suffix(1);
    return s;
}

inline bool parse_u32_exact(Text s, uint32_t& out) noexcept {
    s = trim_ws(s);
    if (s.empty()) return false;
    uint32_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i32_exact(Text s, int32_t& out) noexcept {
    s = trim_ws(s);
    if (s.empty()) return false;
    int32_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i64_exact(Text s, int64_t& out) noexcept {
    s = trim_ws(s);
    if (s.empty()) return false;
    int64_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline int32_t dxa_to_pt100(int32_t dxa) noexcept {
    return dxa * 5;
}

inline int64_t dxa_to_emu(int64_t dxa) noexcept {
    return dxa * kEmuPerDxa;
}

inline Text w_attr(const opc::Event& e, Text local) noexcept {
    for (auto [k, v] : e.attributes) {
        const auto sep = k.rfind('\x1f');
        if (sep == Text::npos) {
            if (k == local) return v;
        } else {
            Text ns = k.substr(0, sep);
            Text nm = k.substr(sep + 1);
            if (nm == local && (word::word_ns(ns) || ns == word::word14)) return v;
        }
    }
    return {};
}

inline Text rel_attr(const opc::Event& e, Text local) noexcept {
    for (auto [k, v] : e.attributes) {
        const auto sep = k.rfind('\x1f');
        if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == local) return v;
    }
    return {};
}

inline uint8_t parse_toggle(const opc::Event& e) noexcept {
    Text v = w_attr(e, "val");
    if (v.empty() || word::equal(v, "1") || word::equal(v, "true") || word::equal(v, "on")) return kTriYes;
    if (word::equal(v, "0") || word::equal(v, "false") || word::equal(v, "off")) return kTriNo;
    return kTriYes;
}

inline uint32_t map_alignment(Text s) noexcept {
    if (word::equal(s, "left") || word::equal(s, "start")) return kAlignLeft;
    if (word::equal(s, "center")) return kAlignCenter;
    if (word::equal(s, "right") || word::equal(s, "end")) return kAlignRight;
    if (word::equal(s, "both") || word::equal(s, "justify")) return kAlignBoth;
    if (word::equal(s, "distribute")) return kAlignDistribute;
    return kAlignUnknown;
}

inline void str_push(String& s, char ch) noexcept {
    (void)s.push(ch);
}

inline void str_append(String& s, Text t) noexcept {
    if (!t.empty()) (void)s.append(t.data(), t.size());
}

inline auto fmt_id(SlabArena& arena, const char* prefix, uint32_t val, Text& out) noexcept -> Expected<void> {
    char buf[48];
    int n = std::snprintf(buf, sizeof(buf), "%s%u", prefix, val);
    if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(buf)) return word::invalid;
    return word::copy_field(arena, Text(buf, static_cast<std::size_t>(n)), out);
}

// Helper: resolve block ID (`w14:paraId` or fallback `p:<ordinal>`).
inline auto para_block_id(const word::Xml& x, uint32_t p_idx, uint32_t ordinal, SlabArena& arena, Text& out) noexcept -> Expected<void> {
    Text pid = x.attr(p_idx, "paraId", word::word14);
    if (!pid.empty()) { out = pid; return {}; }
    return fmt_id(arena, "p:", ordinal, out);
}

// ===========================================================================
// Helper: Story URI Resolution & Relationships
// ===========================================================================

struct RelEntry {
    Text id{};
    Text type{};
    Text target{};
    Text uri{};
    bool external{};
};

auto load_part_rels(const Document& doc, SlabArena& arena, Text owner_uri, Vec<RelEntry>& out, Cancel token) noexcept -> Expected<void>;
const RelEntry* find_rel_by_id(const Vec<RelEntry>& rels, Text id) noexcept;
auto resolve_part_target(const Document& doc, SlabArena& arena, const WordRenderQuerySpec& spec,
                         Text& out_uri, uint32_t& out_scope, Cancel token) noexcept -> Expected<void>;
bool contains_field_name(Text xml, Text field_name) noexcept;
Text extract_plain_story_text(const Document& doc, SlabArena& arena, Text xml, Cancel token) noexcept;

} // namespace ox::word_render

#endif
