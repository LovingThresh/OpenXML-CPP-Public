/**
 * @file DeckRenderTypes.hpp
 * @brief PresentationML render-projection data structures.
 */
#pragma once
#include "ox/Engine.hpp"

#if OPENXML_ENABLE_DECK
namespace ox {
struct DeckRenderQuerySpec {
    Text slide_locator;
    bool has_locator{};
    uint32_t slide_index0{};
    bool has_index{};
    bool include_tables{true};
    bool include_charts{true};
    bool include_resources{true};
    bool include_notes{true};
};

struct DeckRenderThemeColorData {
    Text name;
    uint32_t slot_index{};
    uint32_t base_rgba8{};
};

struct DeckRenderThemeData {
    Text theme_uri, theme_name;
    Text major_latin_font, major_ea_font;
    Text minor_latin_font, minor_ea_font;
    uint32_t color_start{};
    uint32_t color_count{};
};

struct DeckRenderMasterData {
    Text master_uri, theme_uri, name;
    uint32_t master_id{};
    uint32_t theme_index{};
    uint32_t bg_rgba8{};
    uint32_t layout_count{};
    uint8_t has_bg_fill{};
};

struct DeckRenderLayoutData {
    Text layout_uri, master_uri, name, type_name;
    uint32_t master_index{};
    uint32_t bg_rgba8{};
    uint32_t used_by_slides{};
    uint8_t has_bg_fill{};
};

struct DeckRenderSlideSummaryData {
    Text slide_uri, layout_uri, master_uri, theme_uri, name;
    uint32_t slide_index0{};
    uint32_t slide_id{};
    uint32_t layout_index{};
    uint32_t master_index{};
    uint32_t theme_index{};
    uint8_t hidden{};
    uint8_t has_notes{};
};

struct DeckRenderPresentationData {
    SlabArena strings;
    Vec<DeckRenderThemeData> themes;
    Vec<DeckRenderThemeColorData> theme_colors;
    Vec<DeckRenderMasterData> masters;
    Vec<DeckRenderLayoutData> layouts;
    Vec<DeckRenderSlideSummaryData> slides;
    uint64_t revision{};
    int64_t slide_width_emu{};
    int64_t slide_height_emu{};
    explicit DeckRenderPresentationData(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          themes(env.memory, Budget::staging),
          theme_colors(env.memory, Budget::staging),
          masters(env.memory, Budget::staging),
          layouts(env.memory, Budget::staging),
          slides(env.memory, Budget::staging) {}
};

struct DeckRenderShapeData {
    Text name, preset_geom, placeholder_type;
    int64_t x_emu{}, y_emu{}, cx_emu{}, cy_emu{}, line_width_emu{};
    uint32_t id{}, parent_shape_id{}, kind{}, group_depth{};
    int32_t placeholder_idx{-1}, rotation_60k{};
    uint32_t fill_rgba8{}, fill_source_layer{}, line_rgba8{};
    uint32_t first_paragraph{}, paragraph_count{};
    uint32_t table_index{UINT32_MAX}, chart_index{UINT32_MAX}, resource_index{UINT32_MAX};
    int32_t crop_l_pct100k{}, crop_t_pct100k{}, crop_r_pct100k{}, crop_b_pct100k{};
    uint8_t has_fill{}, has_line{}, flip_h{}, flip_v{}, hidden{};
};

struct DeckRenderParagraphData {
    Text bullet_char, align;
    uint32_t level{}, first_run{}, run_count{};
};

struct DeckRenderRunData {
    Text text, font_name;
    int32_t font_size_pt100{};
    uint32_t color_rgba8{}, color_source_layer{};
    uint8_t bold{}, italic{}, underline{}, strike{};
};

struct DeckRenderTableData {
    uint32_t shape_id{}, row_count{}, col_count{}, first_cell{}, cell_count{};
};

struct DeckRenderTableCellData {
    Text text;
    uint32_t row0{}, col0{}, row_span{1}, col_span{1};
    uint32_t fill_rgba8{}, text_rgba8{};
    uint8_t has_fill{}, bold{}, v_merged{}, h_merged{};
};

struct DeckRenderChartSeriesData {
    Text name;
    uint32_t first_value{}, value_count{};
};

struct DeckRenderChartData {
    Text chart_uri, chart_type, title, legend, value_axis_format;
    uint32_t shape_id{}, first_category{}, category_count{}, first_series{}, series_count{};
    uint8_t show_value_labels{};
};

struct DeckRenderResourceData {
    Text part_uri, rel_id, svg_part_uri;
    uint32_t shape_id{}, kind{};
};

struct DeckRenderSlideData {
    SlabArena strings;
    Text slide_uri, layout_uri, master_uri, theme_uri, name, notes, bg_image_uri;
    Vec<DeckRenderShapeData> shapes;
    Vec<DeckRenderParagraphData> paragraphs;
    Vec<DeckRenderRunData> runs;
    Vec<DeckRenderTableData> tables;
    Vec<DeckRenderTableCellData> table_cells;
    Vec<DeckRenderChartData> charts;
    Vec<DeckRenderChartSeriesData> chart_series;
    Vec<Text> chart_categories;
    Vec<double> chart_values;
    Vec<DeckRenderResourceData> resources;
    uint64_t revision{};
    int64_t slide_width_emu{}, slide_height_emu{};
    uint32_t slide_index0{}, slide_id{}, bg_rgba8{}, bg_source_layer{};
    uint8_t hidden{}, has_bg_fill{};
    explicit DeckRenderSlideData(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          shapes(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging),
          runs(env.memory, Budget::staging),
          tables(env.memory, Budget::staging),
          table_cells(env.memory, Budget::staging),
          charts(env.memory, Budget::staging),
          chart_series(env.memory, Budget::staging),
          chart_categories(env.memory, Budget::staging),
          chart_values(env.memory, Budget::staging),
          resources(env.memory, Budget::staging) {}
};
} // namespace ox
#endif
