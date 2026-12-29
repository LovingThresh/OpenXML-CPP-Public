#pragma once

/**
 * @file RenderStyles.hpp
 * @brief Word render style cascade, numbering state and paragraph resolution contracts.
 */

#include "RenderInternal.hpp"

#if OPENXML_ENABLE_WORD

namespace ox::word_render {

// ===========================================================================
// Theme Palette & Color Resolution
// ===========================================================================

struct ThemeData {
    Text uri{};
    Text name{};
    Text major_latin{};
    Text major_ea{};
    Text minor_latin{};
    Text minor_ea{};
    std::array<uint32_t, 12> colors{};
    bool loaded{};
};

// ===========================================================================
// Style Sheet Parser & 7-Level Inheritance + XOR Toggle Resolver
// ===========================================================================

struct RawRPr {
    Text r_style{};
    Text font{};
    Text font_theme{};
    Text ea_font{};
    Text ea_font_theme{};
    Text color_val{};
    Text color_theme{};
    Text color_tint{};
    Text color_shade{};
    Text shd_fill{};
    Text shd_theme{};
    Text shd_tint{};
    Text shd_shade{};
    Text underline{};
    Text highlight{};
    int32_t size_half_pt{};
    bool has_size{};
    uint8_t bold{kTriUnset};
    uint8_t italic{kTriUnset};
    uint8_t strike{kTriUnset};
    uint8_t caps{kTriUnset};
    uint8_t small_caps{kTriUnset};
    uint8_t vanish{kTriUnset};
};

struct RawPPr {
    Text p_style{};
    Text shd_fill{};
    Text shd_theme{};
    Text shd_tint{};
    Text shd_shade{};
    uint32_t alignment{kAlignUnknown};
    bool has_alignment{};
    int32_t space_before_dxa{};
    int32_t space_after_dxa{};
    int32_t line_dxa{};
    bool has_before{}, has_after{}, has_line{};
    int32_t indent_left_dxa{};
    int32_t indent_right_dxa{};
    int32_t first_line_dxa{};
    int32_t hanging_dxa{};
    bool has_left{}, has_right{}, has_first_line{}, has_hanging{};
    uint32_t num_id{};
    uint32_t ilvl{};
    bool has_num_id{}, has_ilvl{};
    uint32_t outline_level{9u};
    bool has_outline{};
    uint8_t keep_next{kTriUnset};
    uint8_t keep_lines{kTriUnset};
    uint8_t page_break_before{kTriUnset};
    uint8_t widow_control{kTriUnset};
    uint8_t bidi{kTriUnset};
};

struct RawStyle {
    Text style_id{};
    Text name{};
    Text based_on{};
    Text next_style{};
    uint32_t kind{kStyleUnknown};
    bool is_default{};
    bool is_custom{};
    RawPPr ppr{};
    RawRPr rpr{};
};

struct StyleChain {
    std::array<uint32_t, kMaxChainDepth> indices{};
    uint32_t count{};
    bool cycle{}, truncated{};
};

struct StyleSheet {
    RawPPr default_ppr{};
    RawRPr default_rpr{};
    Vec<RawStyle> styles;
    RowIndex by_id;
    Vec<StyleChain> chains;
    std::array<uint32_t, kStyleUnknown + 1> defaults{};

    explicit StyleSheet(Environment& env) noexcept
        : styles(env.memory, Budget::staging), by_id(env.memory, Budget::staging),
          chains(env.memory, Budget::staging) {
        defaults.fill(word::none);
    }

    uint32_t find(Text id) const noexcept {
        if (id.empty()) return word::none;
        return by_id.find_text(id, [&](uint32_t i) { return styles[i].style_id; });
    }

    Text find_default(uint32_t kind) const noexcept {
        const auto i = defaults[kind];
        return i == word::none ? Text{} : styles[i].style_id;
    }

    const StyleChain& chain(Text id) const noexcept {
        static constexpr StyleChain empty{};
        const auto i = find(id);
        return i == word::none ? empty : chains[i];
    }

    // Freeze after the last style. RowIndex preserves the first occurrence
    // of a duplicate ID, independently of the first default by kind.
    auto freeze(Environment& env, Cancel token) noexcept -> Expected<void> {
        if (!styles.size()) return {};
        if (auto r = by_id.index_text(styles.size(), [&](uint32_t i) { return styles[i].style_id; }); !r)
            return r;
        struct Link { uint32_t parent, visited_by; };
        Vec<Link> links(env.memory, Budget::staging);
        if (auto r = links.reserve(styles.size()); !r) return r;
        for (uint32_t i = 0; i < styles.size(); ++i) {
            const auto& style = styles[i];
            auto& def = defaults[style.kind];
            if (style.is_default && def == word::none) def = i;
            if (auto r = links.push({find(style.based_on), word::none}); !r) return r;
        }
        if (auto r = chains.reserve(styles.size()); !r) return r;
        for (uint32_t i = 0; i < styles.size(); ++i) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            StyleChain path{};
            for (auto j = i; j != word::none; j = links[j].parent) {
                // A cycle closing exactly at the depth cap is still a cycle.
                if (links[j].visited_by == i) { path.cycle = true; break; }
                if (path.count == kMaxChainDepth) { path.truncated = true; break; }
                links[j].visited_by = i;
                path.indices[path.count++] = j;
            }
            std::reverse(path.indices.begin(), path.indices.begin() + path.count);
            if (auto r = chains.push(path); !r) return r;
        }
        return {};
    }
};

struct ResolvedR {
    Text font_family{"Calibri"};
    Text east_asia_font{};
    Text underline{};
    Text highlight{};
    Text source_style_id{};
    int32_t font_size_pt100{1100};
    uint32_t foreground_rgba8{0x000000FFu};
    uint32_t shading_rgba8{};
    uint32_t source_layer{kLayerAppDefault};
    uint8_t bold{kTriNo};
    uint8_t italic{kTriNo};
    uint8_t strike{kTriNo};
    uint8_t caps{kTriNo};
    uint8_t small_caps{kTriNo};
    uint8_t vanish{kTriNo};
    bool has_foreground{};
    bool has_shading{};
    bool cycle_detected{};
    bool chain_truncated{};
};

struct ResolvedP {
    uint32_t alignment{kAlignLeft};
    int32_t space_before_pt100{};
    int32_t space_after_pt100{};
    int32_t line_spacing_pt100{};
    int32_t indent_left_pt100{};
    int32_t indent_right_pt100{};
    int32_t first_line_pt100{};
    int32_t hanging_pt100{};
    uint32_t num_id{};
    uint32_t ilvl{};
    uint32_t outline_level{9u};
    bool has_numbering{};
    bool keep_next{};
    bool keep_lines{};
    bool page_break_before{};
    bool widow_control{true};
    bool bidi{};
};

// ===========================================================================
// Numbering Definitions & O(N) State Machine
// ===========================================================================

struct NumLevel {
    uint32_t abstract_num_id{};
    uint32_t ilvl{};
    uint32_t start{1u};
    uint32_t restart_level{};
    Text num_fmt{};
    Text lvl_text{};
    Text font_family{};
    int32_t indent_left_pt100{};
    int32_t hanging_pt100{};
    RawPPr ppr{};
    RawRPr rpr{};
};

struct NumOverride {
    uint32_t num_id{};
    uint32_t ilvl{};
    uint32_t start_override{1u};
    bool has_start_override{};
    bool has_level{};
    NumLevel level{};
};

struct NumDef {
    uint32_t num_id{};
    uint32_t abstract_num_id{};
};

struct NumberingModel {
    Vec<NumLevel> levels;
    Vec<NumOverride> overrides;
    Vec<NumDef> nums;
    explicit NumberingModel(Environment& env) noexcept
        : levels(env.memory, Budget::staging),
          overrides(env.memory, Budget::staging),
          nums(env.memory, Budget::staging) {}

    const NumDef* find_num(uint32_t num_id) const noexcept {
        for (std::size_t i = 0; i < nums.size(); ++i)
            if (nums[i].num_id == num_id) return &nums[i];
        return nullptr;
    }
    const NumOverride* find_override(uint32_t num_id, uint32_t ilvl) const noexcept {
        for (std::size_t i = 0; i < overrides.size(); ++i)
            if (overrides[i].num_id == num_id && overrides[i].ilvl == ilvl) return &overrides[i];
        return nullptr;
    }
    const NumLevel* find_abstract_level(uint32_t abs_id, uint32_t ilvl) const noexcept {
        for (std::size_t i = 0; i < levels.size(); ++i)
            if (levels[i].abstract_num_id == abs_id && levels[i].ilvl == ilvl) return &levels[i];
        return nullptr;
    }
    const NumLevel* effective_level(uint32_t num_id, uint32_t ilvl, uint32_t& out_start, bool& out_is_ov,
                                    bool& out_has_start_ov, uint32_t& out_abs) const noexcept {
        out_is_ov = false;
        out_has_start_ov = false;
        out_start = 1u;
        out_abs = 0u;
        const NumDef* nd = find_num(num_id);
        if (!nd) return nullptr;
        out_abs = nd->abstract_num_id;
        const NumLevel* base = find_abstract_level(nd->abstract_num_id, ilvl);
        const NumOverride* ov = find_override(num_id, ilvl);
        const NumLevel* eff = (ov && ov->has_level) ? &ov->level : base;
        if (eff) out_start = eff->start;
        if (ov) {
            out_is_ov = true;
            if (ov->has_start_override) {
                out_start = ov->start_override;
                out_has_start_ov = true;
            }
        }
        return eff;
    }
};

auto format_counter(String& out, uint32_t value, Text fmt) noexcept -> Expected<void>;

struct CounterKey {
    uint32_t abstract_num_id{};
    uint32_t ilvl{};
    uint32_t value{};
    bool active{};
};

struct ActivatedOverride {
    uint32_t num_id{};
    uint32_t ilvl{};
};

struct NumberingState {
    Vec<CounterKey> counters;
    Vec<ActivatedOverride> activated;
    explicit NumberingState(Environment& env) noexcept
        : counters(env.memory, Budget::staging),
          activated(env.memory, Budget::staging) {}

    bool was_activated(uint32_t num_id, uint32_t ilvl) const noexcept {
        for (std::size_t i = 0; i < activated.size(); ++i)
            if (activated[i].num_id == num_id && activated[i].ilvl == ilvl) return true;
        return false;
    }
    CounterKey* find_counter(uint32_t abs_id, uint32_t ilvl) noexcept {
        for (std::size_t i = 0; i < counters.size(); ++i)
            if (counters[i].abstract_num_id == abs_id && counters[i].ilvl == ilvl) return &counters[i];
        return nullptr;
    }
    uint32_t counter_value(uint32_t abs_id, uint32_t ilvl, uint32_t fallback) noexcept {
        auto* c = find_counter(abs_id, ilvl);
        return (c && c->active) ? c->value : fallback;
    }
    auto advance(const NumberingModel& nm, Environment& env, SlabArena& arena,
                 uint32_t num_id, uint32_t ilvl, uint32_t& out_abs, uint32_t& out_val,
                 Text& out_fmt, Text& out_lvl_text, Text& out_label) noexcept -> Expected<void> {
        out_abs = 0; out_val = 0; out_fmt = {}; out_lvl_text = {}; out_label = {};
        uint32_t start = 1;
        bool is_ov = false, has_start_ov = false;
        const NumLevel* eff = nm.effective_level(num_id, ilvl, start, is_ov, has_start_ov, out_abs);
        if (!eff) return {};
        out_fmt = eff->num_fmt;
        out_lvl_text = eff->lvl_text;

        CounterKey* ck = find_counter(out_abs, ilvl);
        if (!ck) {
            if (!counters.push({out_abs, ilvl, 0u, false})) return word::budget;
            ck = &counters[counters.size() - 1];
        }
        bool first_ov = has_start_ov && !was_activated(num_id, ilvl);
        if (first_ov) {
            if (!activated.push({num_id, ilvl})) return word::budget;
            ck->value = start;
            ck->active = true;
        } else if (!ck->active) {
            ck->value = start;
            ck->active = true;
        } else {
            ck->value += 1u;
        }
        out_val = ck->value;
        // Reset deeper levels belonging to the same abstractNumId.
        for (std::size_t i = 0; i < counters.size(); ++i) {
            if (counters[i].abstract_num_id == out_abs && counters[i].ilvl > ilvl) {
                counters[i].active = false;
                counters[i].value = 0u;
            }
        }
        if (out_lvl_text.empty()) {
            out_label = {};
            return {};
        }
        if (out_fmt == "bullet") {
            out_label = out_lvl_text;
            return {};
        }
        String rendered(env.memory, Budget::staging);
        for (std::size_t i = 0; i < out_lvl_text.size(); ++i) {
            if (out_lvl_text[i] == '%' && i + 1 < out_lvl_text.size() &&
                out_lvl_text[i + 1] >= '1' && out_lvl_text[i + 1] <= '9') {
                uint32_t lv = static_cast<uint32_t>(out_lvl_text[i + 1] - '1');
                uint32_t lv_start = 1;
                bool ov_b = false, sov_b = false;
                uint32_t dummy_abs = 0;
                const NumLevel* ldef = nm.effective_level(num_id, lv, lv_start, ov_b, sov_b, dummy_abs);
                uint32_t val = counter_value(out_abs, lv, lv_start);
                if (auto r = format_counter(rendered, val, ldef ? ldef->num_fmt : Text("decimal")); !r) return r;
                ++i;
            } else {
                if (auto r = rendered.push(out_lvl_text[i]); !r) return r;
            }
        }
        if (!rendered.size()) { out_label = {}; return {}; }
        return word::copy_field(arena, Text(rendered.data(), rendered.size()), out_label);
    }
};

void init_default_theme(ThemeData& t) noexcept;
auto load_theme(const Document& doc, SlabArena& arena, Text doc_uri, ThemeData& out, Cancel token) noexcept -> Expected<void>;
auto load_styles(const Document& doc, SlabArena& arena, Text doc_uri, StyleSheet& ss, Cancel token) noexcept -> Expected<void>;
bool resolve_color(const ThemeData& theme, bool use_theme, Text val, Text theme_attr,
                   Text tint_hex, Text shade_hex, uint32_t& out_rgba) noexcept;
auto load_numbering(const Document& doc, SlabArena& arena, Text doc_uri, NumberingModel& nm, Cancel token) noexcept -> Expected<void>;
void parse_xml_ppr_into(const word::Xml& x, uint32_t ppr_node, RawPPr& p) noexcept;
void parse_xml_rpr_into(const word::Xml& x, uint32_t rpr_node, RawRPr& r) noexcept;
auto paragraph_run_base(const StyleSheet& ss, const ThemeData& theme, const NumberingModel& nm,
                        Text table, Text paragraph, uint32_t num_id, uint32_t ilvl,
                        bool use_theme_rgba) noexcept -> ResolvedR;
auto resolve_effective_run(const StyleSheet& ss, const ThemeData& theme, const ResolvedR& base,
                           const RawRPr& direct, bool use_theme_rgba) noexcept -> ResolvedR;
void resolve_effective_para(const StyleSheet& ss, const RawPPr& direct_ppr,
                            Text& out_style_id, ResolvedP& out) noexcept;

} // namespace ox::word_render

#endif
