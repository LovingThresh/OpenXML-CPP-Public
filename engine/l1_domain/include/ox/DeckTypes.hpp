/**
 * @file DeckTypes.hpp
 * @brief PresentationML command option and inspection value types.
 */
#pragma once
#include "ox/Engine.hpp"

#if OPENXML_ENABLE_DECK
namespace ox {
struct DeckAddSlideSpec {
    bool has_layout{};
    Text layout{};
    bool has_position{};
    uint32_t position{};
    bool has_after{};
    Text after{};
};

struct DeckDuplicateSlideSpec {
    Text slide_locator{};
    bool has_position{};
    uint32_t position{};
};

struct DeckMoveSlideSpec {
    Text slide_locator{};
    bool has_after{};
    Text after{};
    bool has_before{};
    Text before{};
    bool has_to_index{};
    uint32_t to_index{};
};

struct DeckImportSlideSpec {
    bool has_source_data{};
    Bytes source_data{};
    bool has_source_path{};
    Text source_path{};
    bool has_source_slides{};
    std::span<const uint32_t> source_slides{};
    bool has_source_slide_index{};
    uint32_t source_slide_index{};
    bool has_insert_index{};
    uint32_t insert_index{};
};

struct DeckSlideSizeSpec {
    bool has_preset{};
    Text preset{};
    bool has_width_emu{};
    int64_t width_emu{};
    bool has_height_emu{};
    int64_t height_emu{};
};

struct DeckSlideBackgroundSpec {
    Text slide_locator{};
    bool has_kind{};
    Text kind{};
    bool has_start{};
    Text start{};
    bool has_end{};
    Text end{};
    bool has_angle_deg{};
    double angle_deg{};
    bool has_color_rgba8{};
    uint32_t color_rgba8{};
    bool has_alpha_pct100k{};
    int32_t alpha_pct100k{};
};

struct DeckInspectSlideSpec {
    Text slide_locator{};
    bool has_shape_ids{};
    std::span<const Text> shape_ids{};
    bool include_background{true};
    bool include_shapes{true};
    bool include_text_runs{true};
    bool include_notes{true};
    bool include_comments{true};
    bool include_transition{true};
    bool include_animations{true};
};

struct DeckSlideRect {
    bool present{};
    int64_t x_emu{}, y_emu{}, w_emu{}, h_emu{};
    bool has_x{};
    bool has_y{};
    bool has_w{};
    bool has_h{};
};

struct DeckPlaceholderInfo {
    Text role{};
    bool has_idx{};
    uint32_t idx{};
    Text name{};
    DeckSlideRect bounds{};
};

struct DeckLayoutInfo {
    uint32_t master_index{};
    uint32_t layout_index{};
    bool has_layout_id{};
    uint32_t layout_id{};
    Text uri{};
    Text name{};
    Text kind{};
    uint32_t first_placeholder{};
    uint32_t placeholder_count{};
};

struct DeckLayoutsResult {
    SlabArena strings;
    Vec<DeckLayoutInfo> layouts;
    Vec<DeckPlaceholderInfo> placeholders;
    explicit DeckLayoutsResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          layouts(env.memory, Budget::staging),
          placeholders(env.memory, Budget::staging) {}
};

struct DeckKeyValue {
    Text key{};
    Text value{};
};

struct DeckTextStyleInfo {
    Text level{};
    bool has_font_size_pt100{};
    int32_t font_size_pt100{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    Text font_name{};
    Text color{};
};

struct DeckFillInfo {
    Text kind{};
    Text color{};
    bool has_alpha_pct100k{};
    int32_t alpha_pct100k{};
    Text start_color{};
    Text end_color{};
    bool has_angle_deg{};
    double angle_deg{};
    bool inherited{};
    Text source{};
};

struct DeckMasterInfo {
    uint32_t master_index{};
    bool has_master_id{};
    uint32_t master_id{};
    Text uri{};
    Text name{};
    Text theme_uri{};
    uint32_t first_color_map{};
    uint32_t color_map_count{};
    DeckFillInfo background{};
    uint32_t first_text_style{};
    uint32_t text_style_count{};
};

struct DeckThemeInspectResult {
    SlabArena strings;
    int64_t slide_width_emu{};
    int64_t slide_height_emu{};
    Text theme_name{};
    Text theme_uri{};
    Vec<DeckKeyValue> theme_colors;
    Text major_font{};
    Text minor_font{};
    Vec<DeckMasterInfo> masters;
    Vec<DeckKeyValue> color_maps;
    Vec<DeckTextStyleInfo> text_styles;
    Vec<DeckLayoutInfo> layouts;
    Vec<DeckPlaceholderInfo> placeholders;
    explicit DeckThemeInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          theme_colors(env.memory, Budget::staging),
          masters(env.memory, Budget::staging),
          color_maps(env.memory, Budget::staging),
          text_styles(env.memory, Budget::staging),
          layouts(env.memory, Budget::staging),
          placeholders(env.memory, Budget::staging) {}
};

struct DeckRunInfo {
    Text text{};
    bool has_font_size_pt100{};
    int32_t font_size_pt100{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    Text font_name{};
    Text color{};
};

struct DeckParagraphInfo {
    Text text{};
    Text alignment{};
    uint32_t level{};
    uint32_t first_run{};
    uint32_t run_count{};
};

struct DeckShapeInfo {
    uint32_t shape_id{};
    Text name{};
    Text type{};
    bool has_placeholder{};
    Text placeholder_role{};
    bool has_placeholder_idx{};
    uint32_t placeholder_idx{};
    DeckSlideRect bounds{};
    bool has_rotation_deg{};
    double rotation_deg{};
    bool hidden{};
    DeckFillInfo fill{};
    Text text{};
    Text blip_rel_id{};
    Text image_uri{};
    uint32_t first_para{};
    uint32_t para_count{};
};

struct DeckCommentInfo {
    Text id{};
    uint32_t author_id{};
    uint32_t index{};
    Text author{};
    Text initials{};
    Text date_time{};
    Text text{};
    int64_t x{};
    int64_t y{};
};

struct DeckAnimationInfo {
    bool has_node_id{};
    uint32_t node_id{};
    uint32_t shape_id{};
    Text category{};
    bool has_preset_id{};
    uint32_t preset_id{};
    Text trigger{};
    bool has_duration_ms{};
    uint32_t duration_ms{};
};

struct DeckTransitionInfo {
    bool present{};
    Text type{};
    Text speed{};
    Text direction{};
    bool has_duration_ms{};
    uint32_t duration_ms{};
    bool has_advance_on_click{};
    bool advance_on_click{};
    bool has_advance_after_ms{};
    uint32_t advance_after_ms{};
};

struct DeckSlideInspectResult {
    SlabArena strings;
    uint32_t slide_index{};
    uint32_t slide_id{};
    Text slide_uri{};
    bool hidden{};
    Text layout_name{};
    Text layout_uri{};
    bool has_layout_id{};
    uint32_t layout_id{};
    bool has_master_index{};
    uint32_t master_index{};
    Text layout_kind{};
    bool color_map_overridden{};
    Vec<DeckKeyValue> color_map;
    DeckFillInfo background{};
    DeckTransitionInfo transition{};
    Vec<DeckAnimationInfo> animations;
    bool has_notes{};
    Text notes{};
    Vec<DeckCommentInfo> comments;
    Vec<DeckShapeInfo> shapes;
    Vec<DeckParagraphInfo> paragraphs;
    Vec<DeckRunInfo> runs;
    explicit DeckSlideInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          color_map(env.memory, Budget::staging),
          animations(env.memory, Budget::staging),
          comments(env.memory, Budget::staging),
          shapes(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging),
          runs(env.memory, Budget::staging) {}
};

// Shared DrawingML / shape / text specification structs.
struct DeckFillSpec {
    bool present{};
    Text kind{}; // "solid", "gradient", "none"
    Text color{};
    bool has_color_rgba8{};
    uint32_t color_rgba8{};
    bool has_alpha_pct100k{};
    int32_t alpha_pct100k{100000};
    Text start_color{};
    Text end_color{};
    double angle_deg{};
};

struct DeckLineSpec {
    bool present{};
    Text kind{}; // "solid", "none"
    Text color{};
    bool has_color_rgba8{};
    uint32_t color_rgba8{};
    bool has_width_emu{};
    int64_t width_emu{12700};
    Text dash{};
    Text cap{};
    bool has_alpha_pct100k{};
    int32_t alpha_pct100k{};
};

struct DeckShadowSpec {
    bool present{};
    bool enabled{true};
    Text kind{}; // "outer", "none"
    Text color{};
    bool has_alpha_pct100k{};
    int32_t alpha_pct100k{40000};
    bool has_blur_emu{};
    int64_t blur_emu{50800};
    bool has_dist_emu{};
    int64_t dist_emu{38100};
    bool has_dir_deg{};
    double dir_deg{45.0};
};

struct DeckBulletSpec {
    bool present{};
    Text kind{}; // "none", "char", "number"
    Text char_str{};
    Text scheme{};
    bool has_start_at{};
    uint32_t start_at{1};
    Text font{};
    Text color{};
    bool has_size_pct{};
    int32_t size_pct{100000};
};

struct DeckRunSpec {
    Text text{};
    Text font{};
    Text east_asia_font{};
    Text complex_script_font{};
    Text underline{};
    Text color{};
    bool has_color_rgba8{};
    uint32_t color_rgba8{};
    bool has_size_pt100{};
    int32_t size_pt100{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    bool has_strike{};
    bool strike{};
};

struct DeckParagraphSpec {
    Text text{};
    Text alignment{};
    bool has_level{};
    uint32_t level{};
    bool has_margin_left_emu{};
    int64_t margin_left_emu{};
    bool has_first_line_indent_emu{};
    int64_t first_line_indent_emu{};
    DeckBulletSpec bullet{};
    std::span<const DeckRunSpec> runs{};
};

struct DeckTextBodySpec {
    Text text{};
    std::span<const DeckParagraphSpec> paragraphs{};
    std::span<const DeckRunSpec> runs{};
    DeckRunSpec default_run{};
    Text alignment{};
    Text vertical_alignment{};
    Text word_wrap{};
    Text auto_fit{};
    bool has_insets{};
    int64_t ins_left_emu{91440}, ins_top_emu{45720}, ins_right_emu{91440}, ins_bottom_emu{45720};
    DeckBulletSpec bullet{};
};

struct DeckPlaceholderTextSpec {
    Text slide_locator{};
    Text placeholder_locator{};
    bool has_text{};
    Text text{};
    std::span<const DeckParagraphSpec> paragraphs{};
};

struct DeckSetShapeTextSpec {
    Text shape_locator{};
    Text slide_locator{};
    bool append{};
    DeckTextBodySpec body{};
};

struct DeckReadTextSpec {
    Text slide_locator{};
    Text query{};
    bool match_case{};
    bool include_tables{true};
};

struct DeckTextItemInfo {
    uint32_t slide_index{};
    uint32_t slide_id{};
    uint32_t shape_id{};
    Text shape_name{};
    Text kind{};
    Text text{};
    uint32_t first_para{};
    uint32_t para_count{};
};

struct DeckTextMatchInfo {
    uint32_t slide_index{};
    uint32_t slide_id{};
    uint32_t shape_id{};
    Text shape_name{};
    uint32_t paragraph_index{};
    uint32_t char_offset{};
    uint32_t length{};
    Text matched_text{};
    Text context{};
};

struct DeckReadTextResult {
    SlabArena strings;
    uint32_t slides_scanned{};
    Text all_text{};
    Vec<DeckTextItemInfo> items;
    Vec<Text> paragraphs;
    Vec<DeckTextMatchInfo> matches;
    explicit DeckReadTextResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          items(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging),
          matches(env.memory, Budget::staging) {}
};

struct DeckReplaceTextSpec {
    Text old_text{};
    Text new_text{};
    Text shape_locator{};
    Text slide_locator{};
    bool has_expected_count{};
    uint32_t expected_count{};
    bool match_case{};
    bool whole_word{};
};

struct DeckAddTextBoxSpec {
    Text slide_locator{};
    DeckSlideRect bounds{};
    Text name{};
    DeckShadowSpec shadow{};
    DeckTextBodySpec body{};
};

struct DeckTemplateKV {
    Text key{};
    Text value{};
};

struct DeckPlaceholderBind {
    Text role{};
    bool has_idx{};
    uint32_t idx{};
    Text text{};
    std::span<const DeckParagraphSpec> paragraphs{};
};

struct DeckBindSlideItemSpec {
    bool has_slide_locator{};
    Text slide_locator{};
    bool has_layout{};
    Text layout{};
    bool has_position{};
    uint32_t position{};
    bool has_title{};
    Text title{};
    bool has_subtitle{};
    Text subtitle{};
    bool has_body{};
    Text body{};
    bool has_notes{};
    Text notes{};
    std::span<const DeckPlaceholderBind> placeholders{};
};

struct DeckFillTemplateSpec {
    std::span<const DeckTemplateKV> data{};
    bool has_slides{};
    std::span<const DeckBindSlideItemSpec> slides{};
};

struct DeckBindSlideDataSpec {
    std::span<const DeckBindSlideItemSpec> slides{};
};

struct DeckSetListStyleSpec {
    Text shape_locator{};
    DeckBulletSpec bullet{};
    std::span<const uint32_t> paragraph_indices{};
    bool has_margin_left_emu{};
    int64_t margin_left_emu{};
    bool has_first_line_indent_emu{};
    int64_t first_line_indent_emu{};
    bool has_level{};
    uint32_t level{};
};

struct DeckShapeAdjustment {
    Text name{};
    int64_t val{};
};

struct DeckAddShapeSpec {
    Text slide_locator{};
    Text preset{};
    DeckSlideRect bounds{};
    Text name{};
    DeckFillSpec fill{};
    DeckLineSpec line{};
    DeckShadowSpec shadow{};
    DeckTextBodySpec body{};
    std::span<const DeckShapeAdjustment> adjustments{};
    bool has_corner_radius{};
    double corner_radius{};
    bool has_corner_radius_emu{};
    int64_t corner_radius_emu{};
};

struct DeckSetShapeFillSpec {
    Text shape_locator{};
    DeckFillSpec fill{};
};

struct DeckSetShapeShadowSpec {
    Text shape_locator{};
    DeckShadowSpec shadow{};
};

struct DeckSetShapeGeometrySpec {
    Text shape_locator{};
    DeckSlideRect bounds{};
    bool has_rotation_deg{};
    double rotation_deg{};
    bool has_flip_h{};
    bool flip_h{};
    bool has_flip_v{};
    bool flip_v{};
};

struct DeckGroupShapesSpec {
    Text slide_locator{};
    std::span<const Text> shapes{};
    Text name{};
};

struct DeckConnectorEndpointSpec {
    uint32_t shape_id{};
    bool has_name{};
    Text name{};
    Text site{}; // "auto", "top", "left", "bottom", "right", or "0".."3"
    bool has_point{};
    int64_t x_emu{};
    int64_t y_emu{};
};

struct DeckAddConnectorSpec {
    Text slide_locator{};
    Text preset{}; // "straight", "elbow", "curved"
    Text name{};
    DeckConnectorEndpointSpec start{};
    DeckConnectorEndpointSpec end{};
    DeckLineSpec line{};
    Text start_arrow{};
    Text end_arrow{};
};

struct DeckBindConnectorSpec {
    Text slide_locator{};
    uint32_t connector_id{};
    DeckConnectorEndpointSpec start{};
    DeckConnectorEndpointSpec end{};
};

struct DeckAlignShapesSpec {
    Text slide_locator{};
    std::span<const Text> shapes{};
    Text kind{}; // "left", "center", "right", "top", "middle", "bottom", "distribute_h", "distribute_v"
    Text reference{}; // "selection" (default) or "slide"
};

struct DeckSetShapeHyperlinkSpec {
    Text shape_locator{};
    Text slide_locator{};
    Text kind{}; // "none", "clear", "url", "external", "slide", "next", "previous", "first", "last", "end_show"
    Text url{};
    Text tooltip{};
    bool has_target_slide_id{};
    uint32_t target_slide_id{};
};

struct DeckSetShapeMetadataSpec {
    Text shape_locator{};
    Text slide_locator{};
    bool has_alt_text{};
    Text alt_text{};
    bool has_title{};
    Text title{};
    bool has_hidden{};
    bool hidden{};
};

struct DeckThemeColorSlotEdit {
    Text slot{};
    Text hex_rgb6{};
};

struct DeckSetThemeColorsFontsSpec {
    Text master_locator{};
    Text theme_locator{};
    bool has_theme_name{};
    Text theme_name{};
    std::span<const DeckThemeColorSlotEdit> colors{};
    bool has_major_latin{};
    Text major_latin{};
    bool has_major_ea{};
    Text major_ea{};
    bool has_major_cs{};
    Text major_cs{};
    bool has_minor_latin{};
    Text minor_latin{};
    bool has_minor_ea{};
    Text minor_ea{};
    bool has_minor_cs{};
    Text minor_cs{};
};

struct DeckMasterTextStyleEdit {
    Text role{};
    bool has_size_pt100{};
    int32_t size_pt100{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    bool has_color{};
    Text color{};
    bool has_font{};
    Text font{};
};

struct DeckEditMasterLayoutSpec {
    bool is_master{};
    Text target_locator{};
    bool has_name{};
    Text name{};
    bool has_background{};
    DeckSlideBackgroundSpec background{};
    bool has_show_master_shapes{};
    bool show_master_shapes{};
    bool has_preserve{};
    bool preserve{};
    std::span<const DeckMasterTextStyleEdit> text_styles{};
};

struct DeckCloneLayoutSpec {
    Text source_layout_locator{};
    Text name{};
    Text target_master_locator{};
    Text type_attr{};
    bool has_preserve{};
    bool preserve{};
    bool has_show_master_shapes{};
    bool show_master_shapes{};
};

// Stage 2: deck.tables, deck.media_charts, deck.review_delivery specs & results.
struct DeckTableRowValues {
    std::span<const Text> cells{};
};

struct DeckTableCellStyleSpec {
    uint32_t row0{};
    uint32_t col0{};
    bool has_fill_color{};
    Text fill_color{};
    bool has_text_color{};
    Text text_color{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    bool has_size_pt100{};
    int32_t size_pt100{};
    Text font{};
    Text alignment{};
    Text vertical_alignment{};
};

struct DeckAddTableSpec {
    Text slide_locator{};
    DeckSlideRect bounds{};
    std::span<const DeckTableRowValues> rows{};
    Text style_id{};
    bool header_row{true};
};

struct DeckUpdateTableCellsSpec {
    Text shape_locator{};
    uint32_t start_row0{};
    uint32_t start_col0{};
    std::span<const DeckTableRowValues> rows{};
    std::span<const int64_t> col_widths_emu{};
    std::span<const int64_t> row_heights_emu{};
    std::span<const DeckTableCellStyleSpec> cell_styles{};
};

struct DeckMergeTableCellsSpec {
    Text shape_locator{};
    uint32_t start_row0{};
    uint32_t start_col0{};
    bool has_end_row0{};
    uint32_t end_row0{};
    bool has_end_col0{};
    uint32_t end_col0{};
    bool has_row_span{};
    uint32_t row_span{};
    bool has_col_span{};
    uint32_t col_span{};
};

struct DeckInsertTableRowsSpec {
    Text shape_locator{};
    Text slide_locator{};
    uint32_t index_row0{};
    std::span<const DeckTableRowValues> rows{};
    bool has_height_emu{};
    int64_t height_emu{};
    bool has_copy_style_from_row0{};
    uint32_t copy_style_from_row0{};
    Text merge_policy{}; // "reject" (default), "adjust"/"expand"
};

struct DeckDeleteTableRowsSpec {
    Text shape_locator{};
    Text slide_locator{};
    uint32_t index_row0{};
    uint32_t count{1};
    Text merge_policy{}; // "reject" (default), "adjust"/"shrink"
};

struct DeckInsertTableColumnsSpec {
    Text shape_locator{};
    Text slide_locator{};
    bool has_index_col0{};
    uint32_t index_col0{};
    uint32_t count{1};
    bool has_width_emu{};
    int64_t width_emu{};
    std::span<const Text> values{};
};

struct DeckDeleteTableColumnsSpec {
    Text shape_locator{};
    Text slide_locator{};
    uint32_t index_col0{};
    uint32_t count{1};
};

struct DeckTableCellInfo {
    uint32_t row{};
    uint32_t col{};
    Text text{};
    uint32_t grid_span{1};
    uint32_t row_span{1};
    bool h_merge{};
    bool v_merge{};
    Text fill_color{};
};

struct DeckTableMergeInfo {
    uint32_t start_row{};
    uint32_t start_col{};
    uint32_t end_row{};
    uint32_t end_col{};
};

struct DeckTableInspectResult {
    SlabArena strings;
    uint32_t slide_index{};
    uint32_t slide_id{};
    uint32_t shape_id{};
    Text shape_name{};
    uint32_t rows{};
    uint32_t cols{};
    bool header_row{};
    Text style_id{};
    Vec<int64_t> col_widths_emu;
    Vec<int64_t> row_heights_emu;
    Vec<DeckTableMergeInfo> merges;
    Vec<DeckTableCellInfo> cells;
    explicit DeckTableInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          col_widths_emu(env.memory, Budget::staging),
          row_heights_emu(env.memory, Budget::staging),
          merges(env.memory, Budget::staging),
          cells(env.memory, Budget::staging) {}
};

struct DeckAddImageSpec {
    Text slide_locator{};
    Text source_resource{};
    Text fallback_source_resource{};
    Text svg_source_resource{};
    DeckSlideRect bounds{};
    Text name{};
    Text alt_text{};
};

struct DeckReplaceImageSpec {
    Text shape_locator{};
    Text source_resource{};
    Text fit{}; // "stretch" (default), "contain", "cover"
};

struct DeckSetImageCropSpec {
    Text shape_locator{};
    Text slide_locator{};
    bool has_left{};
    int32_t left_pct100k{};
    bool has_top{};
    int32_t top_pct100k{};
    bool has_right{};
    int32_t right_pct100k{};
    bool has_bottom{};
    int32_t bottom_pct100k{};
};

struct DeckExtractedImageInfo {
    Text id{};
    Text uri{};
    Text mime_type{};
    uint64_t size_bytes{};
    Text sha256{};
    uint32_t pixel_width{};
    uint32_t pixel_height{};
    Text base64{};
};

struct DeckExtractImagesResult {
    SlabArena strings;
    Vec<DeckExtractedImageInfo> images;
    explicit DeckExtractImagesResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          images(env.memory, Budget::staging) {}
};

struct DeckAddOleObjectSpec {
    Text slide_locator{};
    bool has_data{};
    Bytes data{};
    bool has_path{};
    Text path{};
    Text name{};
    Text prog_id{};
    Text extension{};
    Text content_type{};
    DeckSlideRect bounds{};
    Text icon_source_resource{};
    bool show_as_icon{true};
};

using DeckChartSeriesSpec = DrawingChartSeriesSpec;
using DeckChartAxisSpec = DrawingChartAxisSpec;
using DeckChartDataLabelsSpec = DrawingChartDataLabelsSpec;

struct DeckAddChartSpec {
    Text slide_locator{};
    DeckSlideRect bounds{};
    Text chart_type{}; // "column", "bar", "line", "pie", "doughnut", "area", "scatter"
    std::span<const Text> categories{};
    std::span<const DeckChartSeriesSpec> series{};
    bool has_title{};
    Text title{};
    bool has_title_overlay{};
    bool title_overlay{};
    Text legend{}; // "none", "bottom", "top", "left", "right"
    DeckChartDataLabelsSpec data_labels{};
    DeckChartAxisSpec value_axis{};
    DeckChartAxisSpec category_axis{};
};

struct DeckUpdateChartDataSpec {
    Text shape_locator{};
    bool has_categories{};
    std::span<const Text> categories{};
    bool has_series{};
    std::span<const DeckChartSeriesSpec> series{};
    bool has_title{};
    Text title{};
    bool has_title_overlay{};
    bool title_overlay{};
    bool has_legend{};
    Text legend{};
    DeckChartDataLabelsSpec data_labels{};
    DeckChartAxisSpec value_axis{};
    DeckChartAxisSpec category_axis{};
};

struct DeckChartSeriesInfo {
    Text name{};
    uint32_t first_value{};
    uint32_t value_count{};
};

struct DeckChartInspectResult {
    SlabArena strings;
    uint32_t slide_index{};
    uint32_t slide_id{};
    uint32_t shape_id{};
    Text shape_name{};
    Text chart_uri{};
    Text chart_type{};
    Text title{};
    bool title_overlay{};
    Text legend{};
    bool show_value_labels{};
    Text value_axis_format{};
    Text category_axis_format{};
    Vec<Text> categories;
    Vec<DeckChartSeriesInfo> series;
    Vec<double> values;
    explicit DeckChartInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          categories(env.memory, Budget::staging),
          series(env.memory, Budget::staging),
          values(env.memory, Budget::staging) {}
};

struct DeckSmartArtNodeInfo {
    Text model_id{};
    Text parent_id{};
    Text type{};
    Text text{};
    uint32_t level{};
    uint32_t order{};
    Text fill_color{};
    Text line_color{};
    Text text_color{};
    bool has_drawing_shape{};
    Text drawing_model_id{};
    uint32_t drawing_shape_id{};
    int64_t x_emu{};
    int64_t y_emu{};
    int64_t cx_emu{};
    int64_t cy_emu{};
};

struct DeckSmartArtInspectResult {
    SlabArena strings;
    uint32_t slide_index{};
    uint32_t slide_id{};
    uint32_t shape_id{};
    Text shape_name{};
    Text layout_id{};
    Text layout_kind{};
    bool tier2_supported{};
    Text data_uri{};
    Text drawing_uri{};
    Text layout_uri{};
    Text quick_style_uri{};
    Text colors_uri{};
    Text doc_model_id{};
    bool has_drawing{};
    uint32_t drawing_shape_count{};
    Vec<DeckSmartArtNodeInfo> nodes;
    explicit DeckSmartArtInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          nodes(env.memory, Budget::staging) {}
};

struct DeckEditSmartArtSpec {
    Text slide_locator{};
    Text shape_locator{};
    uint8_t action{}; // 0=update_text, 1=set_color, 2=add_node, 3=delete_node, 4=create
    Text node_id{};
    Text parent_id{};
    bool has_text{};
    Text text{};
    Text fill_color{};
    Text line_color{};
    Text text_color{};
    Text layout_kind{};
    DeckSlideRect bounds{};
    bool has_insert_index{};
    int32_t insert_index{-1};
    bool delete_subtree{};
};

struct DeckSetTransitionSpec {
    Text slide_locator{};
    Text kind{};
    Text speed{};
    Text direction{};
    bool has_duration_ms{};
    uint32_t duration_ms{};
};

struct DeckAddAnimationSpec {
    Text slide_locator{};
    Text shape_locator{};
    Text category{};
    Text effect{};
    Text trigger{};
    bool has_duration_ms{};
    uint32_t duration_ms{500};
};

struct DeckAddAvMediaSpec {
    Text slide_locator{};
    uint8_t media_kind{}; // 0=audio, 1=video
    bool has_data{};
    Bytes data{};
    bool has_path{};
    Text path{};
    Text poster_source_resource{};
    Text extension{};
    Text content_type{};
    Text name{};
    Text alt_text{};
    DeckSlideRect bounds{};
    bool has_volume_pct100k{};
    int32_t volume_pct100k{80000};
    bool auto_play{};
    bool loop{};
    bool muted{};
    bool full_screen{};
    bool show_when_stopped{true};
};

struct DeckRemoveAnimationSpec {
    Text slide_locator{};
    bool has_shape_locator{};
    Text shape_locator{};
    bool has_node_id{};
    uint32_t node_id{};
    bool clear_all{};
    bool remove_transition{};
};

struct DeckTransitionInspectInfo {
    bool present{};
    Text kind{};
    Text speed{};
    Text direction{};
    bool has_advance_on_click{};
    bool advance_on_click{};
    bool has_duration_ms{};
    uint32_t duration_ms{};
};

struct DeckAnimationInspectEntry {
    uint32_t node_id{};
    uint32_t preset_id{};
    uint32_t shape_id{};
    Text category{};
    Text effect{};
    Text trigger{};
    bool has_duration_ms{};
    uint32_t duration_ms{};
    bool shape_exists{};
};

struct DeckMediaTimingInspectEntry {
    uint32_t node_id{};
    uint32_t shape_id{};
    Text media_kind{}; // "audio" or "video"
    int32_t volume_pct100k{80000};
    bool muted{};
    bool loop{};
    bool full_screen{};
    bool show_when_stopped{true};
    bool shape_exists{};
};

struct DeckAnimationsInspectResult {
    SlabArena strings;
    uint32_t slide_index{};
    uint32_t slide_id{};
    Text slide_uri{};
    bool has_timing{};
    DeckTransitionInspectInfo transition{};
    Vec<DeckAnimationInspectEntry> animations;
    Vec<DeckMediaTimingInspectEntry> media_nodes;
    Vec<uint32_t> dangling_spids;
    explicit DeckAnimationsInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          animations(env.memory, Budget::staging),
          media_nodes(env.memory, Budget::staging),
          dangling_spids(env.memory, Budget::staging) {}
};

struct DeckManageCommentsSpec {
    Text slide_locator{};
    uint8_t action{}; // 0=add, 1=reply, 2=list, 3=delete
    Text text{};
    Text author{};
    Text initials{};
    Text timestamp_utc{};
    Text parent_comment_id{};
    Text comment_id{};
    bool has_x{};
    uint32_t x{};
    bool has_y{};
    uint32_t y{};
};
} // namespace ox
#endif
