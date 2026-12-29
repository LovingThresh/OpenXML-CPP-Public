/**
 * @file SheetRenderTypes.hpp
 * @brief SpreadsheetML render-projection data structures.
 */
#pragma once
#include "ox/Engine.hpp"

#if OPENXML_ENABLE_SHEET
namespace ox {
struct SheetRenderQuerySpec {
    Text sheet_locator{};
    uint32_t start_row0{};
    uint32_t max_rows{};
    uint32_t start_col0{};
    uint32_t max_cols{};
    bool has_start_row{};
    bool has_max_rows{};
    bool has_start_col{};
    bool has_max_cols{};
    bool include_print{true};
    bool include_resources{true};
};

struct SheetRenderRowMetricData {
    uint32_t index_row0{};
    int32_t height_pt100{};
    uint32_t style_xf_id{};
    uint8_t hidden{};
    uint8_t collapsed{};
    uint8_t custom_metric{};
    uint8_t outline_level{};
};

struct SheetRenderColMetricData {
    uint32_t min_col0{};
    uint32_t max_col0{};
    int32_t width_pt100{};
    uint32_t style_xf_id{};
    uint8_t hidden{};
    uint8_t collapsed{};
    uint8_t custom_metric{};
    uint8_t outline_level{};
};

struct SheetRenderMergeRangeData {
    uint32_t start_row0{};
    uint32_t start_col0{};
    uint32_t row_count{};
    uint32_t col_count{};
};

struct SheetRenderLayoutData {
    SlabArena arena;
    Text sheet_name{};
    Text sheet_uri{};
    Vec<SheetRenderRowMetricData> rows;
    Vec<SheetRenderColMetricData> cols;
    Vec<SheetRenderMergeRangeData> merges;
    uint64_t revision{};
    uint32_t row_count{};
    uint32_t col_count{};
    uint32_t frozen_rows{};
    uint32_t frozen_cols{};
    int32_t default_row_height_pt100{1500};
    int32_t default_col_width_pt100{6400};
    int32_t scale_pct100k{100000};
    uint32_t fit_pages_wide{};
    uint32_t fit_pages_tall{};
    uint32_t sheet_index{};
    uint8_t show_gridlines{1};
    uint8_t right_to_left{};
    uint8_t landscape{};
    uint8_t fit_to_page{};
    explicit SheetRenderLayoutData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          rows(env.memory, Budget::staging),
          cols(env.memory, Budget::staging),
          merges(env.memory, Budget::staging) {}
};

struct SheetRenderThemeColorData {
    Text name{};
    uint32_t slot_index{};
    uint32_t base_rgba8{};
};

struct SheetRenderStyleEntryData {
    Text font_name{};
    Text num_fmt_code{};
    uint32_t xf_id{};
    uint32_t font_id{};
    uint32_t fill_id{};
    uint32_t border_id{};
    uint32_t num_fmt_id{};
    uint32_t cell_style_xf_id{};
    uint32_t source_layer{};
    int32_t font_size_pt100{1100};
    uint32_t font_rgba8{0x000000FFu};
    uint32_t fill_rgba8{};
    uint32_t border_rgba8{};
    int32_t font_theme_index{-1};
    int32_t fill_theme_index{-1};
    int32_t font_tint_pct100k{};
    int32_t fill_tint_pct100k{};
    uint8_t bold{};
    uint8_t italic{};
    uint8_t underline{};
    uint8_t strike{};
    uint8_t wrap_text{};
    uint8_t horizontal{};
    uint8_t vertical{};
    uint8_t has_fill{};
    uint8_t has_border{};
};

struct SheetRenderStylesData {
    SlabArena arena;
    Text theme_name{};
    Text theme_uri{};
    Vec<SheetRenderThemeColorData> theme_colors;
    Vec<SheetRenderStyleEntryData> styles;
    uint64_t revision{};
    explicit SheetRenderStylesData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          theme_colors(env.memory, Budget::staging),
          styles(env.memory, Budget::staging) {}
};

struct SheetRenderCellData {
    Text text{};
    Text formula{};
    double number_value{};
    uint32_t cell_row0{};
    uint32_t cell_col0{};
    uint32_t style_xf_id{};
    uint8_t kind{};
    uint8_t bool_value{};
    uint8_t error_code{};
};

struct SheetRenderResourceData {
    Text rel_id{};
    Text part_uri{};
    Text content_type{};
    Text anchor_ref{};
    Text title{};
    uint64_t byte_size{};
    uint32_t kind{};
};

struct SheetRenderValuesData {
    SlabArena arena;
    Text sheet_name{};
    Text sheet_uri{};
    Vec<SheetRenderCellData> cells;
    Vec<SheetRenderResourceData> resources;
    uint64_t revision{};
    uint32_t window_start_row0{};
    uint32_t window_start_col0{};
    uint32_t total_cells_in_sheet{};
    uint8_t truncated{};
    explicit SheetRenderValuesData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          cells(env.memory, Budget::staging),
          resources(env.memory, Budget::staging) {}
};
} // namespace ox
#endif
