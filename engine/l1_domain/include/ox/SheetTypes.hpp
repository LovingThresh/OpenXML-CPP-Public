#pragma once

/**
 * @file SheetTypes.hpp
 * @brief Cell and matrix values, worksheet commands and streaming cursors.
 */

#include "ox/PackageTypes.hpp"

namespace ox {

struct Cell {
    unsigned kind;
    Text text;
    double number;
    unsigned boolean, error, style;
    bool apply_style;
};
struct Matrix {
    unsigned row, col, rows, cols, mode;
    const void* source;
    Cell (*get)(const void*, unsigned) noexcept;
};
auto valid_cell(const Cell&) noexcept -> bool;
struct CellRange {
    unsigned row{}, col{}, rows{}, cols{};
};
struct RangeData {
    CellRange bounds;
    Vec<Cell> cells;
    SlabArena strings;
    explicit RangeData(Environment& env) noexcept
        : cells(env.memory, Budget::staging), strings(env.memory, Budget::staging) {}
};
struct CopyOptions {
    bool values, formulas, formats, adjust;
};

#if OPENXML_ENABLE_SHEET
struct SheetStyleSpec {
    bool clear_existing{};
    bool has_font{}, has_fill{}, has_border{}, has_alignment{}, has_number_format{}, has_protection{};
    Text font_name;
    double font_size{};
    bool has_font_size{};
    int8_t bold{-1}, italic{-1}, underline{-1}, strike{-1};
    Text font_color;
    Text fill_color, fill_pattern;
    Text border_style, border_color;
    Text border_top, border_bottom, border_left, border_right;
    Text horizontal, vertical;
    int8_t wrap_text{-1};
    int32_t indent{};
    bool has_indent{};
    Text number_format;
    int8_t locked{-1}, hidden{-1};
};
struct SheetStyleEntry {
    uint32_t xf_id{}, num_fmt_id{}, font_id{}, fill_id{}, border_id{};
    Text num_fmt_code, font_name, font_color, fill_color, horizontal, vertical;
    double font_size{};
    bool bold{}, italic{}, wrap_text{}, used{};
};
struct SheetStyleInspectResult {
    SlabArena strings;
    Vec<SheetStyleEntry> styles;
    Vec<uint32_t> style_ids;
    Vec<uint32_t> sparse_rows, sparse_cols, sparse_styles;
    CellRange bounds{};
    Text sheet_name;
    explicit SheetStyleInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), styles(env.memory, Budget::staging),
          style_ids(env.memory, Budget::staging), sparse_rows(env.memory, Budget::staging),
          sparse_cols(env.memory, Budget::staging), sparse_styles(env.memory, Budget::staging) {}
};
struct SheetHyperlinkSpec {
    Text cell, url, target_sheet, target_ref, display_text, tooltip;
    bool has_url{}, has_target_sheet{}, has_target_ref{}, has_display_text{}, has_tooltip{};
};
struct SheetTemplateBinding {
    Text key, value;
};
struct SheetTemplateTable {
    Text key;
    std::span<const Text> columns;
    std::span<const Text> values;
    uint32_t row_count{};
};
struct SheetReplaceTextOptions {
    Text old_text, new_text, range;
    bool has_range{}, match_case{true}, match_entire_cell{}, has_max_replacements{};
    uint32_t max_replacements{};
};
class SheetExport {
    struct Impl;
    Impl* impl_{};
    friend class Document;
public:
    SheetExport() = default;
    SheetExport(const SheetExport&) = delete;
    SheetExport& operator=(const SheetExport&) = delete;
    ~SheetExport();
    auto commit(Cancel) noexcept -> Expected<void>;
};
struct SheetStreamWriteSheet {
    Text name;
    std::span<const uint32_t> row_numbers;
    std::span<const uint32_t> row_offsets;
    std::span<const uint32_t> cell_cols;
    std::span<const Cell> cells;
    std::span<const uint32_t> cell_style_ids;
};
struct SheetStreamReadOptions {
    Text path, sheet_locator;
    bool has_sheet_locator{};
    uint64_t max_archive_bytes{}, max_part_bytes{}, max_row_bytes{}, max_shared_string_bytes{};
    uint32_t start_row0{}, max_rows{}, limit{};
};
struct SheetStreamReadRow {
    uint32_t row1{}, first_cell{}, cell_count{};
};
struct SheetStreamReadCell {
    uint32_t col1{}, kind{}, text_offset{}, text_length{};
    double number{};
};
struct SheetStreamReadResult {
    String text;
    Vec<SheetStreamReadRow> rows;
    Vec<SheetStreamReadCell> cells;
    uint32_t sheet_name_length{};
    bool truncated{};
    explicit SheetStreamReadResult(Environment& env) noexcept
        : text(env.memory, Budget::staging), rows(env.memory, Budget::staging), cells(env.memory, Budget::staging) {}
};
struct SheetRowColStateOptions {
    Text axis;
    uint32_t start{1}, end{1};
    bool has_outline_level{}, has_hidden{}, has_collapsed{}, has_summary_below{}, has_summary_right{};
    uint32_t outline_level{};
    bool hidden{}, collapsed{}, summary_below{true}, summary_right{true};
};
struct SheetAutoFitOptions {
    bool enabled{};
    std::span<const uint32_t> columns;
    double min_width{8.0}, max_width{60.0}, padding{2.0};
};
struct SheetLayoutRowState {
    uint32_t row{};
    double height_pt{};
    bool has_height{}, hidden{}, collapsed{};
    uint32_t outline_level{};
};
struct SheetLayoutColState {
    uint32_t min_col{}, max_col{};
    double width{};
    bool has_width{}, hidden{}, collapsed{};
    uint32_t outline_level{};
};
struct SheetLayoutInspectResult {
    SlabArena strings;
    Text sheet_name, dimension, freeze_top_left, freeze_state;
    uint32_t freeze_rows{}, freeze_cols{};
    bool summary_below{true}, summary_right{true};
    Vec<Text> merged_cells;
    Vec<SheetLayoutRowState> row_states;
    Vec<SheetLayoutColState> col_states;
    bool has_print{};
    Text print_orientation;
    uint32_t paper_size{}, fit_to_width{}, fit_to_height{};
    double margin_left{}, margin_right{}, margin_top{}, margin_bottom{};
    explicit SheetLayoutInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), merged_cells(env.memory, Budget::staging),
          row_states(env.memory, Budget::staging), col_states(env.memory, Budget::staging) {}
};
struct SheetSetFormulaOptions {
    Text range, cell, formula, formula_type, spill_range;
    bool has_range{}, has_cell{}, has_formula_type{}, has_spill_range{};
    bool is_array{}, is_dynamic_array{};
    bool has_cached_value{};
    Cell cached_value{};
    std::span<const Cell> cached_values;
    uint32_t cached_rows{}, cached_cols{};
};
struct SheetCalculateOptions {
    Text sheet_locator;
    bool has_sheet{};
    std::span<const Text> cells;
    bool has_max_formula_count{}, has_max_evaluation_steps{};
    uint32_t max_formula_count{}, max_evaluation_steps{};
};
struct SheetDefinedNameOptions {
    Text name, formula, sheet_scope;
    bool has_formula{}, has_sheet_scope{}, has_hidden{}, hidden{};
    uint8_t action{};
};
struct SheetFormulaInspectResult {
    SlabArena strings;
    Text sheet_name, cell, action_name, formula, converted, anchor, spill_range;
    bool is_dynamic_array{}, has_metadata_part{}, blocked{};
    Vec<Text> refs;
    explicit SheetFormulaInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), refs(env.memory, Budget::staging) {}
};
struct SheetTableTotalsEntry {
    Text column;
    Text function;
};
struct SheetAddTableOptions {
    Text range, name, style;
    bool has_style{}, has_totals_row{};
    bool has_header{true}, show_row_stripes{true}, show_column_stripes{}, show_first_column{}, show_last_column{};
    std::span<const SheetTableTotalsEntry> totals;
};
struct SheetBindTableDataOptions {
    Text name;
    std::span<const Text> headers;
    std::span<const Cell> rows;
    uint32_t row_count{}, col_count{};
    bool auto_resize{true};
};
struct SheetTableReadResult {
    SlabArena strings;
    Text sheet_name, name, display_name, range, style;
    bool has_header{true};
    uint32_t totals_row_count{};
    uint32_t row_count{}, col_count{};
    Vec<Text> headers;
    Vec<Cell> cells;
    explicit SheetTableReadResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), headers(env.memory, Budget::staging),
          cells(env.memory, Budget::staging) {}
};
struct SheetPivotValueSpec {
    Text field;
    Text function;
    Text name;
};
struct SheetAddPivotTableOptions {
    Text name;
    Text source_sheet;
    Text source_range;
    Text target_cell;
    Text style;
    bool has_style{};
    bool show_row_grand_totals{true};
    bool show_col_grand_totals{true};
    std::span<const Text> rows;
    std::span<const Text> columns;
    std::span<const Text> filters;
    std::span<const SheetPivotValueSpec> values;
};
struct SheetRefreshPivotOptions {
    Text name;
    Text source_sheet;
    Text source_range;
};
struct SheetPivotCacheFieldInfo {
    uint32_t index{};
    Text name;
    uint32_t unique_count{};
};
struct SheetPivotValueInfo {
    Text field;
    Text name;
    Text function;
    uint32_t field_index{};
};
struct SheetPivotTableInfo {
    Text name;
    Text sheet;
    Text part_uri;
    uint32_t cache_id{};
    Text cache_definition_uri;
    Text cache_records_uri;
    Text source_type;
    Text source_sheet;
    Text source_range;
    Text location;
    uint32_t record_count{};
    Text style;
    bool row_grand_totals{true};
    bool col_grand_totals{true};
    Vec<Text> rows;
    Vec<Text> columns;
    Vec<Text> filters;
    Vec<SheetPivotValueInfo> values;
    Vec<SheetPivotCacheFieldInfo> cache_fields;
    explicit SheetPivotTableInfo(Environment& env) noexcept
        : rows(env.memory, Budget::staging), columns(env.memory, Budget::staging),
          filters(env.memory, Budget::staging), values(env.memory, Budget::staging),
          cache_fields(env.memory, Budget::staging) {}
};
struct SheetPivotInspectResult {
    SlabArena strings;
    Vec<SheetPivotTableInfo> tables;
    explicit SheetPivotInspectResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), tables(env.memory, Budget::staging) {}
};
struct SheetFilterColumnValues {
    Text column;
    uint32_t first_val{}, val_count{};
};
struct SheetCustomFilterRule {
    Text column, op1, val1, op2, val2;
    bool has_op2{}, and_op{};
};
struct SheetAutofilterOptions {
    Text range;
    bool has_range{}, clear{};
    std::span<const SheetFilterColumnValues> filter_cols;
    std::span<const Text> filter_vals;
    bool has_custom_rule{};
    SheetCustomFilterRule custom_rule{};
};
struct SheetSortKey {
    Text column;
    bool descending{}, case_sensitive{};
};
struct SheetDataValidationOptions {
    Text range, list_range, formula1, formula2, comparison;
    Text input_title, input_message, error_title, error_message;
    std::span<const Text> items;
    uint8_t kind{};
    bool has_range{}, has_kind{}, audit{}, allow_blank{true}, show_dropdown{true};
};
struct SheetConditionalFormatOptions {
    Text range, kind, comparison, formula1, formula2, fill, icon_set;
    uint32_t color_rgba8{}, min_color_rgba8{}, mid_color_rgba8{}, max_color_rgba8{}, bar_color_rgba8{};
    bool has_color{}, has_min_color{}, has_mid_color{}, has_max_color{}, has_bar_color{};
    bool has_bold{}, bold{}, has_italic{}, italic{};
    bool has_show_value{}, show_value{true}, has_reverse{}, reverse{};
};
struct SheetObjectTableInfo {
    Text name, display_name, range, style;
    bool has_header{true};
    uint32_t totals_row_count{}, first_col{}, col_count{};
};
struct SheetObjectValidationInfo {
    Text type, sqref, comparison, formula1, formula2;
    bool allow_blank{true};
};
struct SheetObjectCondFormatInfo {
    Text sqref, type, comparison, formula1, formula2, icon_set;
    int32_t priority{}, dxf_id{-1};
};
struct SheetInspectObjectsResult {
    SlabArena strings;
    Text sheet_name, autofilter_range;
    bool has_autofilter{};
    Vec<Text> autofilter_cols;
    Vec<SheetObjectTableInfo> tables;
    Vec<Text> table_columns;
    Vec<SheetObjectValidationInfo> validations;
    Vec<SheetObjectCondFormatInfo> conditional_formats;
    explicit SheetInspectObjectsResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), autofilter_cols(env.memory, Budget::staging),
          tables(env.memory, Budget::staging), table_columns(env.memory, Budget::staging),
          validations(env.memory, Budget::staging), conditional_formats(env.memory, Budget::staging) {}
};
struct SheetProtectOptions {
    uint8_t scope{};
    uint8_t action{};
    bool has_password{};
    Text password;
    bool has_lock_structure{}, lock_structure{};
    bool has_lock_windows{}, lock_windows{};
    bool has_select_locked_cells{}, select_locked_cells{};
    bool has_select_unlocked_cells{}, select_unlocked_cells{};
    bool has_format_cells{}, format_cells{};
    bool has_sort{}, sort{};
    bool has_autofilter{}, autofilter{};
};
struct SheetPrintOptions {
    bool has_paper_size{}, has_orientation{};
    Text paper_size, orientation;
    std::span<const Text> print_area;
    bool has_title_rows{};
    uint32_t title_row_start{}, title_row_end{};
    bool has_title_cols{};
    uint32_t title_col_start{}, title_col_end{};
    bool has_header_footer{};
    Text odd_header, odd_footer, even_header, even_footer, first_header, first_footer;
    bool has_diff_odd_even{}, diff_odd_even{};
    bool has_diff_first{}, diff_first{};
    bool has_grid_lines{}, grid_lines{};
    bool has_headings{}, headings{};
    bool has_horiz_centered{}, horiz_centered{};
    bool has_vert_centered{}, vert_centered{};
    std::span<const uint32_t> row_page_breaks;
    std::span<const uint32_t> col_page_breaks;
    bool has_scale{};
    uint32_t scale{};
    bool has_fit_width{};
    uint32_t fit_width{};
    bool has_fit_height{};
    uint32_t fit_height{};
    bool has_first_page{};
    uint32_t first_page{};
    bool has_black_and_white{}, black_and_white{};
    bool has_draft{}, draft{};
    bool clear_page_breaks{};
};
struct SheetManageNotesOptions {
    uint8_t action{};
    Text cell, author, text;
    bool has_visible{}, visible{};
};
struct SheetManageThreadedCommentsOptions {
    uint8_t action{};
    Text cell, comment_id, parent_comment_id, author, text, timestamp_utc;
    bool has_done{}, done{};
};
struct SheetDrawingAnchor {
    bool has_anchor{};
    uint32_t from_col{}, from_row{}, to_col{8}, to_row{15};
    uint32_t from_col_off{}, from_row_off{}, to_col_off{}, to_row_off{};
};
struct SheetChartSeriesSpec {
    Text name, categories, values;
    std::span<const Text> category_literals{};
    std::span<const double> value_literals{};
    bool has_category_literals{};
    bool has_value_literals{};
};
struct SheetChartAxisSpec {
    bool present{};
    Text title;
    bool has_min{}, has_max{};
    double min_val{}, max_val{};
};
struct SheetAddChartOptions {
    Text chart_type, secondary_chart_type, title, legend;
    SheetDrawingAnchor anchor;
    std::span<const SheetChartSeriesSpec> series;
    std::span<const SheetChartSeriesSpec> secondary_series;
    bool has_data_labels{}, dl_show_val{}, dl_show_cat{}, dl_show_ser{}, dl_show_pct{};
    SheetChartAxisSpec value_axis, category_axis, secondary_value_axis;
};
struct SheetUpdateChartOptions {
    bool has_chart_type{}, has_secondary_chart_type{}, has_title{}, has_legend{};
    bool has_categories{}, has_series{}, has_secondary_series{};
    bool has_data_labels{}, has_value_axis{}, has_category_axis{}, has_secondary_value_axis{};
    Text chart_type, secondary_chart_type, title, legend;
    std::span<const Text> categories{};
    std::span<const SheetChartSeriesSpec> series{};
    std::span<const SheetChartSeriesSpec> secondary_series{};
    bool dl_show_val{}, dl_show_cat{}, dl_show_ser{}, dl_show_pct{};
    SheetChartAxisSpec value_axis, category_axis, secondary_value_axis;
};
struct SheetChartInspectSeries {
    Text name{};
    Text categories_formula{};
    Text values_formula{};
    uint32_t first_category{};
    uint32_t category_count{};
    uint32_t first_value{};
    uint32_t value_count{};
};
struct SheetChartInspectEntry {
    Text name{};
    Text chart_uri{};
    Text drawing_uri{};
    uint32_t shape_id{};
    Text chart_type{};
    Text secondary_chart_type{};
    Text title{};
    Text legend{};
    bool has_data_labels{}, dl_show_val{}, dl_show_cat{}, dl_show_ser{}, dl_show_pct{};
    SheetChartAxisSpec category_axis{}, value_axis{}, secondary_value_axis{};
    uint32_t first_series{};
    uint32_t series_count{};
    uint32_t first_secondary_series{};
    uint32_t secondary_series_count{};
};
struct SheetInspectChartResult {
    SlabArena strings;
    Text sheet_name{};
    Vec<SheetChartInspectEntry> charts;
    Vec<SheetChartInspectSeries> series;
    Vec<Text> categories;
    Vec<double> values;
    explicit SheetInspectChartResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          charts(env.memory, Budget::staging),
          series(env.memory, Budget::staging),
          categories(env.memory, Budget::staging),
          values(env.memory, Budget::staging) {}
};
struct SheetAddImageOptions {
    Text source_resource, fallback_source_resource, svg_source_resource;
    SheetDrawingAnchor anchor;
    Text name, alt_text;
};
struct SheetExtractedImageInfo {
    Text id, uri, mime_type, sha256, base64;
    uint64_t size_bytes{};
};
struct SheetExtractImagesResult {
    SlabArena strings;
    Vec<SheetExtractedImageInfo> images;
    explicit SheetExtractImagesResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging), images(env.memory, Budget::staging) {}
};

struct SheetRenderQuerySpec;
struct SheetRenderRowMetricData;
struct SheetRenderColMetricData;
struct SheetRenderMergeRangeData;
struct SheetRenderLayoutData;
struct SheetRenderThemeColorData;
struct SheetRenderStyleEntryData;
struct SheetRenderStylesData;
struct SheetRenderCellData;
struct SheetRenderResourceData;
struct SheetRenderValuesData;

struct SheetStreamWriterConfig {
    uint32_t string_mode{};
    int32_t compression_level{1};
    uint32_t shared_column_col0{};
    Text temp_dir{};
    uint64_t max_zip_bytes{};
    uint64_t max_part_bytes{};
    uint64_t max_shared_string_bytes{};
    uint64_t max_shared_string_count{};
    uint64_t max_temp_bytes{};
    uint64_t max_row_bytes{};
    uint32_t max_cells_per_row{};
};

struct SheetStreamReaderConfig {
    Text sheet_locator{};
    Text temp_dir{};
    uint64_t max_zip_bytes{};
    uint64_t max_part_bytes{};
    uint64_t max_row_bytes{};
    uint64_t max_shared_string_bytes{};
    uint64_t max_shared_string_count{};
    uint32_t max_cells_per_row{};
    uint32_t start_row0{};
    uint32_t max_rows{};
};

struct SheetStreamCursorStats {
    uint64_t rows_processed{};
    uint64_t cells_processed{};
    uint64_t zip_bytes{};
    uint64_t uncompressed_bytes{};
    uint64_t shared_string_count{};
    uint64_t shared_string_bytes{};
    uint64_t temp_spill_bytes{};
    uint32_t sheet_count{};
    bool spilled_to_disk{};
};

struct SheetStreamCursorCell {
    Text text{};
    double number_value{};
    uint32_t cell_col0{};
    uint8_t kind{};
    uint8_t bool_value{};
    uint8_t error_code{};
};

struct SheetStreamCursorRow {
    uint32_t index_row0{};
    // The sink reserves the whole row before any descriptor is published.
    void* context{};
    bool (*reserve)(void*, std::size_t) noexcept{};
    void (*put)(void*, std::size_t, const SheetStreamCursorCell&) noexcept{};
};

class SheetStreamWriterCursor {
    struct Impl;
    Environment* env_{};
    Impl* impl_{};
public:
    SheetStreamWriterCursor() = default;
    SheetStreamWriterCursor(const SheetStreamWriterCursor&) = delete;
    auto operator=(const SheetStreamWriterCursor&) -> SheetStreamWriterCursor& = delete;
    ~SheetStreamWriterCursor();

    auto open(Environment& env, Text path, const SheetStreamWriterConfig& cfg, Cancel cancel = {}) noexcept -> Expected<void>;
    auto begin_sheet(Text name, Cancel cancel = {}) noexcept -> Expected<void>;
    auto write_row(std::span<const Cell> cells, Cancel cancel = {}) noexcept -> Expected<void>;
    auto end_sheet(Cancel cancel = {}) noexcept -> Expected<void>;
    auto finish(SheetStreamCursorStats* stats, Cancel cancel = {}) noexcept -> Expected<void>;
    void abort() noexcept;
};

class SheetStreamReaderCursor {
    struct Impl;
    Environment* env_{};
    Impl* impl_{};
public:
    SheetStreamReaderCursor() = default;
    SheetStreamReaderCursor(const SheetStreamReaderCursor&) = delete;
    auto operator=(const SheetStreamReaderCursor&) -> SheetStreamReaderCursor& = delete;
    ~SheetStreamReaderCursor();

    auto open(Environment& env, Text path, const SheetStreamReaderConfig& cfg, Cancel cancel = {}) noexcept -> Expected<void>;
    auto next_row(bool& has_row, SheetStreamCursorRow& out_row, Cancel cancel = {}) noexcept -> Expected<void>;
    auto stats() const noexcept -> SheetStreamCursorStats;
    void close() noexcept;
};
#endif

} // namespace ox
