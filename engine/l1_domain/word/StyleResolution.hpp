#pragma once

/**
 * @file StyleResolution.hpp
 * @brief Shared run properties, style chains and numbering definitions.
 */

#include "StyleInternal.hpp"

namespace ox::word_styles {

// ---------------------------------------------------------------------------
// Parsed Run Properties & Style Definitions (7-Level Inheritance)
// ---------------------------------------------------------------------------

struct ParsedColor {
    bool present{};
    bool is_auto{};
    bool has_direct_rgb{};
    uint8_t r{}, g{}, b{};
    int theme_slot{-1};
    bool has_tint{};
    uint8_t tint{};
    bool has_shade{};
    uint8_t shade{};
};

struct ParsedRPr {
    Text font_family{};
    Text theme_font{};
    bool has_size{};
    int32_t size_pt100{};
    ParsedColor color{};
    uint8_t bold{kTriUnset};
    uint8_t italic{kTriUnset};
    Text r_style{};
};

struct ParsedStyleDef {
    Text style_id{};
    Text type{};
    Text name{};
    Text based_on{};
    bool is_default{};
    bool has_num_id{};
    uint32_t num_id{};
    uint32_t ilvl{};
    ParsedRPr rpr{};
};

struct StyleSheetData {
    ParsedRPr doc_defaults{};
    Vec<ParsedStyleDef> styles;
    Text default_para_style{};
    RowIndex by_id;
    explicit StyleSheetData(Environment& env) noexcept : styles(env.memory, Budget::staging), by_id(env.memory) {}

    const ParsedStyleDef* find(Text id) const noexcept {
        const auto i = by_id.find_text(id, [&](uint32_t row) { return styles[row].style_id; });
        return i == word::none ? nullptr : &styles[i];
    }
};

// Numbering definitions
struct ParsedAbstractLvl {
    uint32_t abstract_num_id{};
    uint32_t ilvl{};
    uint32_t start{1};
    Text format{};
    Text text{};
    ParsedRPr rpr{};
};

struct ParsedNumInst {
    uint32_t num_id{};
    uint32_t abstract_num_id{};
};

struct ParsedNumLvlOverride {
    uint32_t num_id{};
    uint32_t ilvl{};
    bool has_start_override{};
    uint32_t start_override{1};
    bool has_level{};
    ParsedAbstractLvl level{};
};

struct NumberingData {
    Vec<ParsedAbstractLvl> levels;
    Vec<ParsedNumInst> nums;
    Vec<ParsedNumLvlOverride> overrides;
    explicit NumberingData(Environment& env) noexcept
        : levels(env.memory, Budget::staging),
          nums(env.memory, Budget::staging),
          overrides(env.memory, Budget::staging) {}

    const ParsedRPr* find_rpr(uint32_t num_id, uint32_t ilvl) const noexcept {
        if (const auto* ov = find_override(num_id, ilvl); ov && ov->has_level) return &ov->level.rpr;
        uint32_t abs_id = UINT32_MAX;
        for (std::size_t i = 0; i < nums.size(); ++i) {
            if (nums[i].num_id == num_id) { abs_id = nums[i].abstract_num_id; break; }
        }
        if (abs_id == UINT32_MAX) return nullptr;
        for (std::size_t i = 0; i < levels.size(); ++i) {
            if (levels[i].abstract_num_id == abs_id && levels[i].ilvl == ilvl) return &levels[i].rpr;
        }
        return nullptr;
    }

    bool find_start_override(uint32_t num_id, uint32_t ilvl, uint32_t& out_start) const noexcept {
        const auto* ov = find_override(num_id, ilvl);
        if (!ov || !ov->has_start_override) return false;
        out_start = ov->start_override;
        return true;
    }

    const ParsedNumLvlOverride* find_override(uint32_t num_id, uint32_t ilvl) const noexcept {
        for (std::size_t i = 0; i < overrides.size(); ++i) {
            if (overrides[i].num_id == num_id && overrides[i].ilvl == ilvl) return &overrides[i];
        }
        return nullptr;
    }
};

bool parse_hex_rgb(Text s, uint8_t& r, uint8_t& g, uint8_t& b) noexcept;
int theme_slot_index(Text name) noexcept;
auto parse_rpr_element(const opc::Event& e, SlabArena& arena, ParsedRPr& out) noexcept -> Expected<void>;
auto parse_styles_part(Environment& env, Text styles_xml, SlabArena& arena, StyleSheetData& out, Cancel token) noexcept
    -> Expected<void>;
auto parse_numbering_part(Environment& env, Text num_xml, SlabArena& arena, NumberingData& out, Cancel token) noexcept
    -> Expected<void>;
void collect_style_chain(const StyleSheetData& ss, Text leaf_id, const ParsedStyleDef* chain[kMaxStyleChainDepth],
                         uint32_t& out_count, bool& cycle_detected, bool& truncated) noexcept;

} // namespace ox::word_styles
