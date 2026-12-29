/**
 * @file WordRenderTypes.hpp
 * @brief WordprocessingML render-projection data structures.
 */
#pragma once
#include "ox/Engine.hpp"

#if OPENXML_ENABLE_WORD
namespace ox {
struct WordRenderQuerySpec {
    Text part_uri{};
    uint32_t start_block0{};
    uint32_t max_blocks{};
    uint32_t section_index0{};
    uint32_t story_scope{};
    bool has_part_uri{};
    bool has_start_block{};
    bool has_max_blocks{};
    bool has_section_index{};
    bool has_story_scope{};
    bool include_headers_footers{true};
    bool include_theme{true};
    bool resolve_theme_rgba{true};
    bool include_table_paragraphs{true};
};

struct WordRenderThemeColorData {
    Text name{};
    uint32_t slot_index{};
    uint32_t base_rgba8{};
};

struct WordRenderStyleEntryData {
    Text style_id{};
    Text name{};
    Text based_on{};
    Text next_style{};
    Text source_style_id{};
    Text font_family{};
    Text east_asia_font{};
    uint32_t kind{};
    uint32_t source_layer{};
    int32_t font_size_pt100{1100};
    uint32_t foreground_rgba8{0x000000FFu};
    uint32_t shading_rgba8{};
    uint32_t alignment{};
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
    uint8_t is_default{};
    uint8_t is_custom{};
    uint8_t bold{1u};
    uint8_t italic{1u};
    uint8_t strike{1u};
    uint8_t caps{1u};
    uint8_t small_caps{1u};
    uint8_t vanish{1u};
    uint8_t has_foreground{};
    uint8_t has_shading{};
    uint8_t has_numbering{};
    uint8_t keep_next{};
    uint8_t keep_lines{};
    uint8_t page_break_before{};
    uint8_t cycle_detected{};
    uint8_t chain_truncated{};
};

struct WordRenderStylesData {
    SlabArena arena;
    Text theme_name{};
    Text theme_uri{};
    Text major_latin_font{};
    Text major_ea_font{};
    Text minor_latin_font{};
    Text minor_ea_font{};
    Text default_font_family{};
    Text default_east_asia_font{};
    Vec<WordRenderThemeColorData> theme_colors;
    Vec<WordRenderStyleEntryData> styles;
    uint64_t revision{};
    int32_t default_font_size_pt100{1100};
    uint32_t default_foreground_rgba8{0x000000FFu};
    int32_t default_space_after_pt100{};
    int32_t default_line_spacing_pt100{};
    explicit WordRenderStylesData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          theme_colors(env.memory, Budget::staging),
          styles(env.memory, Budget::staging) {}
};

struct WordRenderNumberingLevelData {
    Text num_fmt{};
    Text lvl_text{};
    Text font_family{};
    uint32_t abstract_num_id{};
    uint32_t num_id{};
    uint32_t ilvl{};
    uint32_t start{1u};
    int32_t indent_left_pt100{};
    int32_t hanging_pt100{};
    uint32_t restart_level{};
    uint8_t is_override{};
};

struct WordRenderNumberingDefData {
    uint32_t num_id{};
    uint32_t abstract_num_id{};
    uint32_t first_level{};
    uint32_t level_count{};
};

struct WordRenderNumberingItemData {
    Text block_id{};
    Text style_id{};
    Text rendered_label{};
    Text num_fmt{};
    Text lvl_text{};
    uint32_t para_index{};
    uint32_t num_id{};
    uint32_t abstract_num_id{};
    uint32_t ilvl{};
    uint32_t counter_value{};
    uint32_t source_layer{};
    uint8_t numbered{};
    uint8_t suppressed{};
};

struct WordRenderNumberingData {
    SlabArena arena;
    Vec<WordRenderNumberingDefData> definitions;
    Vec<WordRenderNumberingLevelData> levels;
    Vec<WordRenderNumberingItemData> items;
    uint64_t revision{};
    uint32_t total_paragraphs{};
    uint32_t total_numbered{};
    explicit WordRenderNumberingData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          definitions(env.memory, Budget::staging),
          levels(env.memory, Budget::staging),
          items(env.memory, Budget::staging) {}
};

struct WordRenderHeaderFooterRefData {
    Text rel_id{};
    Text part_uri{};
    Text text{};
    uint32_t section_index{};
    uint32_t slot{};
    uint8_t present{};
    uint8_t inherited{};
    uint8_t has_page_field{};
    uint8_t has_numpages_field{};
};

struct WordRenderSectionData {
    Text break_type{};
    Text v_align{};
    Text doc_grid_type{};
    int64_t page_width_emu{};
    int64_t page_height_emu{};
    int64_t margin_top_emu{};
    int64_t margin_right_emu{};
    int64_t margin_bottom_emu{};
    int64_t margin_left_emu{};
    int64_t margin_header_emu{};
    int64_t margin_footer_emu{};
    int64_t margin_gutter_emu{};
    int64_t column_space_emu{};
    uint32_t section_index{};
    uint32_t column_count{1u};
    uint32_t page_num_start{};
    int32_t doc_grid_pitch_pt100{};
    uint32_t first_block_index{};
    uint32_t block_count{};
    uint32_t first_story_ref{};
    uint32_t story_ref_count{};
    uint8_t landscape{};
    uint8_t different_first_page{};
    uint8_t has_page_num_start{};
    uint8_t has_margins{};
};

struct WordRenderLayoutData {
    SlabArena arena;
    Text theme_name{};
    Text theme_uri{};
    Vec<WordRenderSectionData> sections;
    Vec<WordRenderHeaderFooterRefData> header_footer_refs;
    uint64_t revision{};
    uint32_t section_count{};
    uint32_t paragraph_count{};
    uint32_t table_count{};
    int32_t default_tab_stop_pt100{};
    int32_t zoom_pct100k{100000};
    uint8_t even_odd_headers{};
    uint8_t track_revisions{};
    explicit WordRenderLayoutData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          sections(env.memory, Budget::staging),
          header_footer_refs(env.memory, Budget::staging) {}
};

struct WordRenderTableData {
    Text block_id{};
    Text tbl_style{};
    int64_t width_emu{};
    uint32_t table_index{};
    uint32_t section_index{};
    uint32_t parent_table_index{UINT32_MAX};
    uint32_t nesting_depth{};
    uint32_t row_count{};
    uint32_t col_count{};
    uint32_t alignment{};
    uint32_t first_grid_col{};
    uint32_t grid_col_count{};
    uint32_t first_row{};
    uint32_t first_cell{};
    uint32_t cell_count{};
};

struct WordRenderTableRowData {
    Text height_rule{};
    int64_t height_emu{};
    uint32_t table_index{};
    uint32_t row_index{};
    uint32_t first_cell{};
    uint32_t cell_count{};
    uint8_t is_header{};
    uint8_t cant_split{};
};

struct WordRenderTableCellData {
    Text text{};
    Text v_align{};
    int64_t width_emu{};
    uint32_t table_index{};
    uint32_t cell_row0{};
    uint32_t cell_col0{};
    uint32_t grid_span{1u};
    uint32_t fill_rgba8{};
    uint32_t border_rgba8{};
    uint32_t first_paragraph_index{};
    uint32_t paragraph_count{};
    uint8_t v_merge{};
    uint8_t has_fill{};
    uint8_t has_border{};
};

struct WordRenderTablesData {
    SlabArena arena;
    Vec<WordRenderTableData> tables;
    Vec<int64_t> grid_col_widths_emu;
    Vec<WordRenderTableRowData> rows;
    Vec<WordRenderTableCellData> cells;
    uint64_t revision{};
    explicit WordRenderTablesData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          tables(env.memory, Budget::staging),
          grid_col_widths_emu(env.memory, Budget::staging),
          rows(env.memory, Budget::staging),
          cells(env.memory, Budget::staging) {}
};

struct WordRenderParagraphData {
    Text part_uri{};
    Text block_id{};
    Text style_id{};
    Text rendered_list_label{};
    Text plain_text{};
    uint32_t para_index{};
    uint32_t section_index{};
    uint32_t story_scope{};
    uint32_t table_index{UINT32_MAX};
    uint32_t table_row0{};
    uint32_t table_col0{};
    uint32_t alignment{};
    uint32_t outline_level{9u};
    int32_t space_before_pt100{};
    int32_t space_after_pt100{};
    int32_t line_spacing_pt100{};
    int32_t indent_left_pt100{};
    int32_t indent_right_pt100{};
    int32_t first_line_pt100{};
    int32_t hanging_pt100{};
    uint32_t num_id{};
    uint32_t ilvl{};
    uint32_t first_run{};
    uint32_t run_count{};
    uint32_t table_depth{};
    uint32_t textbox_depth{};
    uint8_t keep_next{};
    uint8_t keep_lines{};
    uint8_t page_break_before{};
    uint8_t widow_control{};
    uint8_t bidi{};
    uint8_t numbered{};
};

struct WordRenderRunData {
    Text text{};
    Text r_style_id{};
    Text source_style_id{};
    Text font_family{};
    Text east_asia_font{};
    Text underline{};
    Text highlight{};
    Text hyperlink_url{};
    Text hyperlink_anchor{};
    uint32_t para_index{};
    uint32_t run_index{};
    uint32_t source_byte_offset{};
    uint32_t source_byte_len{};
    int32_t font_size_pt100{1100};
    uint32_t foreground_rgba8{0x000000FFu};
    uint32_t shading_rgba8{};
    uint32_t source_layer{};
    uint32_t resource_index{UINT32_MAX};
    uint8_t bold{1u};
    uint8_t italic{1u};
    uint8_t strike{1u};
    uint8_t caps{1u};
    uint8_t small_caps{1u};
    uint8_t vanish{1u};
    uint8_t has_foreground{};
    uint8_t has_shading{};
    uint8_t is_tab{};
    uint8_t is_break{};
    uint8_t cycle_detected{};
    uint8_t chain_truncated{};
};

struct WordRenderTextData {
    SlabArena arena;
    Text part_uri{};
    Vec<WordRenderParagraphData> paragraphs;
    Vec<WordRenderRunData> runs;
    uint64_t revision{};
    uint32_t story_scope{};
    uint32_t total_paragraphs{};
    uint32_t start_block0{};
    uint8_t truncated{};
    explicit WordRenderTextData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging),
          runs(env.memory, Budget::staging) {}
};

struct WordRenderFieldData {
    Text part_uri{};
    Text field_id{};
    Text block_id{};
    Text field_type{};
    Text instruction{};
    Text cached_text{};
    Text target_bookmark{};
    uint32_t field_index{};
    uint32_t para_index{};
    uint32_t story_scope{};
    uint8_t is_complex{};
    uint8_t is_dirty{};
    uint8_t is_locked{};
};

struct WordRenderFieldsData {
    SlabArena arena;
    Vec<WordRenderFieldData> fields;
    uint64_t revision{};
    explicit WordRenderFieldsData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          fields(env.memory, Budget::staging) {}
};

struct WordRenderBookmarkData {
    Text id{};
    Text name{};
    Text scope{};
    Text part_uri{};
    Text start_block_id{};
    Text end_block_id{};
    Text text{};
    uint32_t bookmark_index{};
    uint32_t start_para_index{};
    uint32_t end_para_index{};
    uint32_t start_offset{};
    uint32_t end_offset{};
    uint8_t spans_blocks{};
    uint8_t spans_cells{};
    uint8_t inside_field{};
    uint8_t is_column{};
    uint8_t hidden{};
    uint8_t balanced{};
    uint8_t has_end{};
};

struct WordRenderBookmarksData {
    SlabArena arena;
    Vec<WordRenderBookmarkData> bookmarks;
    uint64_t revision{};
    explicit WordRenderBookmarksData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          bookmarks(env.memory, Budget::staging) {}
};

struct WordRenderMediaItemData {
    Text part_uri{};
    Text svg_part_uri{};
    Text rel_id{};
    Text owner_part_uri{};
    Text name{};
    Text alt_text{};
    Text content_type{};
    Text wrap_mode{};
    uint64_t byte_size{};
    uint64_t svg_byte_size{};
    int64_t cx_emu{};
    int64_t cy_emu{};
    int64_t x_emu{};
    int64_t y_emu{};
    uint32_t resource_index{};
    uint32_t para_index{};
    uint32_t run_index{};
    uint32_t drawing_id{};
    uint32_t kind{};
    uint32_t story_scope{};
    int32_t rotation_60k{};
    int32_t opacity_pct100k{100000};
    int32_t crop_l_pct100k{};
    int32_t crop_t_pct100k{};
    int32_t crop_r_pct100k{};
    int32_t crop_b_pct100k{};
    uint8_t is_floating{};
    uint8_t has_svg{};
    uint8_t has_crop{};
};

struct WordRenderMediaData {
    SlabArena arena;
    Vec<WordRenderMediaItemData> items;
    uint64_t revision{};
    explicit WordRenderMediaData(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          items(env.memory, Budget::staging) {}
};
} // namespace ox
#endif
