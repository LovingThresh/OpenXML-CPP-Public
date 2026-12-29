#ifndef OPENXML_RENDER_VIEW_H
#define OPENXML_RENDER_VIEW_H
#include <openxml/c/openxml_abi.h>
#include <string.h>

/* Fixed-revision MVCC render view projection helpers for SpreadsheetML.
 * Pure C11 header. Projects immutable ReadView snapshots into flat POD views
 * (layout & merges, styles & theme, values & resources) without mutating or
 * locking the live document. */

static inline void openxml_sheet_render_query_init(openxml_sheet_render_query_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_sheet_render_query_set_sheet(
        openxml_sheet_render_query_t* query, openxml_str_t sheet_locator) {
    if (!query) return;
    query->sheet_locator = sheet_locator;
    query->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_sheet_render_query_set_window(
        openxml_sheet_render_query_t* query, uint32_t start_row0, uint32_t max_rows,
        uint32_t start_col0, uint32_t max_cols) {
    if (!query) return;
    query->start_row0 = start_row0;
    query->present_bits[0] |= UINT64_C(1) << 1;
    if (max_rows) {
        query->max_rows = max_rows;
        query->present_bits[0] |= UINT64_C(1) << 2;
    }
    query->start_col0 = start_col0;
    query->present_bits[0] |= UINT64_C(1) << 3;
    if (max_cols) {
        query->max_cols = max_cols;
        query->present_bits[0] |= UINT64_C(1) << 4;
    }
}

static inline void openxml_sheet_render_query_set_flags(
        openxml_sheet_render_query_t* query, uint8_t include_print, uint8_t include_resources) {
    if (!query) return;
    query->include_print = include_print ? 1u : 0u;
    query->include_resources = include_resources ? 1u : 0u;
    query->present_bits[0] |= (UINT64_C(1) << 5) | (UINT64_C(1) << 6);
}

static inline const openxml_sheet_render_row_metric_t* openxml_sheet_layout_row_at(
        const openxml_sheet_render_layout_view_t* view, uint64_t index) {
    if (!view || !view->rows.ptr || index >= view->rows.len) return NULL;
    return (const openxml_sheet_render_row_metric_t*)((const uint8_t*)view->rows.ptr +
                                                      index * view->rows.elem_stride);
}

static inline const openxml_sheet_render_col_metric_t* openxml_sheet_layout_col_at(
        const openxml_sheet_render_layout_view_t* view, uint64_t index) {
    if (!view || !view->cols.ptr || index >= view->cols.len) return NULL;
    return (const openxml_sheet_render_col_metric_t*)((const uint8_t*)view->cols.ptr +
                                                      index * view->cols.elem_stride);
}

static inline const openxml_sheet_render_merge_range_t* openxml_sheet_layout_merge_at(
        const openxml_sheet_render_layout_view_t* view, uint64_t index) {
    if (!view || !view->merges.ptr || index >= view->merges.len) return NULL;
    return (const openxml_sheet_render_merge_range_t*)((const uint8_t*)view->merges.ptr +
                                                       index * view->merges.elem_stride);
}

static inline const openxml_sheet_render_theme_color_t* openxml_sheet_styles_theme_color_at(
        const openxml_sheet_render_styles_view_t* view, uint64_t index) {
    if (!view || !view->theme_colors.ptr || index >= view->theme_colors.len) return NULL;
    return (const openxml_sheet_render_theme_color_t*)((const uint8_t*)view->theme_colors.ptr +
                                                       index * view->theme_colors.elem_stride);
}

static inline const openxml_sheet_render_style_entry_t* openxml_sheet_styles_entry_at(
        const openxml_sheet_render_styles_view_t* view, uint64_t index) {
    if (!view || !view->styles.ptr || index >= view->styles.len) return NULL;
    return (const openxml_sheet_render_style_entry_t*)((const uint8_t*)view->styles.ptr +
                                                       index * view->styles.elem_stride);
}

static inline const openxml_sheet_render_cell_t* openxml_sheet_values_cell_at(
        const openxml_sheet_render_values_view_t* view, uint64_t index) {
    if (!view || !view->cells.ptr || index >= view->cells.len) return NULL;
    return (const openxml_sheet_render_cell_t*)((const uint8_t*)view->cells.ptr +
                                                index * view->cells.elem_stride);
}

static inline const openxml_sheet_render_resource_t* openxml_sheet_values_resource_at(
        const openxml_sheet_render_values_view_t* view, uint64_t index) {
    if (!view || !view->resources.ptr || index >= view->resources.len) return NULL;
    return (const openxml_sheet_render_resource_t*)((const uint8_t*)view->resources.ptr +
                                                    index * view->resources.elem_stride);
}

/* Returns non-zero if a ChangeSet requires full workbook re-projection
 * (e.g., theme, styles, or multi-step escalation to Document scope). */
static inline int openxml_render_view_needs_full_reproject(const openxml_change_set_t* changes) {
    if (!changes) return 1;
    return changes->scope == OPENXML_CHANGE_SCOPE_DOCUMENT;
}

/* Fixed-revision MVCC render view projection helpers for PresentationML. */
static inline void openxml_deck_render_query_init(openxml_deck_render_query_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_deck_render_query_set_slide(
        openxml_deck_render_query_t* query, openxml_str_t slide_locator) {
    if (!query) return;
    query->slide_locator = slide_locator;
    query->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_deck_render_query_set_index(
        openxml_deck_render_query_t* query, uint32_t slide_index0) {
    if (!query) return;
    query->slide_index0 = slide_index0;
    query->present_bits[0] |= UINT64_C(1) << 1;
}

static inline void openxml_deck_render_query_set_flags(
        openxml_deck_render_query_t* query, uint8_t include_tables,
        uint8_t include_charts, uint8_t include_resources, uint8_t include_notes) {
    if (!query) return;
    query->include_tables = include_tables ? 1u : 0u;
    query->include_charts = include_charts ? 1u : 0u;
    query->include_resources = include_resources ? 1u : 0u;
    query->include_notes = include_notes ? 1u : 0u;
    query->present_bits[0] |= (UINT64_C(1) << 2) | (UINT64_C(1) << 3) |
                              (UINT64_C(1) << 4) | (UINT64_C(1) << 5);
}

static inline const openxml_deck_render_theme_t* openxml_deck_presentation_theme_at(
        const openxml_deck_render_presentation_view_t* view, uint64_t index) {
    if (!view || !view->themes.ptr || index >= view->themes.len) return NULL;
    return (const openxml_deck_render_theme_t*)((const uint8_t*)view->themes.ptr +
                                                index * view->themes.elem_stride);
}

static inline const openxml_deck_render_theme_color_t* openxml_deck_presentation_theme_color_at(
        const openxml_deck_render_presentation_view_t* view, uint64_t index) {
    if (!view || !view->theme_colors.ptr || index >= view->theme_colors.len) return NULL;
    return (const openxml_deck_render_theme_color_t*)((const uint8_t*)view->theme_colors.ptr +
                                                      index * view->theme_colors.elem_stride);
}

static inline const openxml_deck_render_master_t* openxml_deck_presentation_master_at(
        const openxml_deck_render_presentation_view_t* view, uint64_t index) {
    if (!view || !view->masters.ptr || index >= view->masters.len) return NULL;
    return (const openxml_deck_render_master_t*)((const uint8_t*)view->masters.ptr +
                                                 index * view->masters.elem_stride);
}

static inline const openxml_deck_render_layout_t* openxml_deck_presentation_layout_at(
        const openxml_deck_render_presentation_view_t* view, uint64_t index) {
    if (!view || !view->layouts.ptr || index >= view->layouts.len) return NULL;
    return (const openxml_deck_render_layout_t*)((const uint8_t*)view->layouts.ptr +
                                                 index * view->layouts.elem_stride);
}

static inline const openxml_deck_render_slide_summary_t* openxml_deck_presentation_slide_at(
        const openxml_deck_render_presentation_view_t* view, uint64_t index) {
    if (!view || !view->slides.ptr || index >= view->slides.len) return NULL;
    return (const openxml_deck_render_slide_summary_t*)((const uint8_t*)view->slides.ptr +
                                                        index * view->slides.elem_stride);
}

static inline const openxml_deck_render_shape_t* openxml_deck_slide_shape_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->shapes.ptr || index >= view->shapes.len) return NULL;
    return (const openxml_deck_render_shape_t*)((const uint8_t*)view->shapes.ptr +
                                                index * view->shapes.elem_stride);
}

static inline const openxml_deck_render_paragraph_t* openxml_deck_slide_paragraph_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->paragraphs.ptr || index >= view->paragraphs.len) return NULL;
    return (const openxml_deck_render_paragraph_t*)((const uint8_t*)view->paragraphs.ptr +
                                                    index * view->paragraphs.elem_stride);
}

static inline const openxml_deck_render_run_t* openxml_deck_slide_run_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->runs.ptr || index >= view->runs.len) return NULL;
    return (const openxml_deck_render_run_t*)((const uint8_t*)view->runs.ptr +
                                              index * view->runs.elem_stride);
}

static inline const openxml_deck_render_table_t* openxml_deck_slide_table_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->tables.ptr || index >= view->tables.len) return NULL;
    return (const openxml_deck_render_table_t*)((const uint8_t*)view->tables.ptr +
                                                index * view->tables.elem_stride);
}

static inline const openxml_deck_render_table_cell_t* openxml_deck_slide_table_cell_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->table_cells.ptr || index >= view->table_cells.len) return NULL;
    return (const openxml_deck_render_table_cell_t*)((const uint8_t*)view->table_cells.ptr +
                                                     index * view->table_cells.elem_stride);
}

static inline const openxml_deck_render_chart_t* openxml_deck_slide_chart_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->charts.ptr || index >= view->charts.len) return NULL;
    return (const openxml_deck_render_chart_t*)((const uint8_t*)view->charts.ptr +
                                                index * view->charts.elem_stride);
}

static inline const openxml_deck_render_chart_series_t* openxml_deck_slide_chart_series_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->chart_series.ptr || index >= view->chart_series.len) return NULL;
    return (const openxml_deck_render_chart_series_t*)((const uint8_t*)view->chart_series.ptr +
                                                       index * view->chart_series.elem_stride);
}

static inline const openxml_str_t* openxml_deck_slide_chart_category_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->chart_categories.ptr || index >= view->chart_categories.len) return NULL;
    return (const openxml_str_t*)((const uint8_t*)view->chart_categories.ptr +
                                  index * view->chart_categories.elem_stride);
}

static inline const double* openxml_deck_slide_chart_value_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->chart_values.ptr || index >= view->chart_values.len) return NULL;
    return (const double*)((const uint8_t*)view->chart_values.ptr +
                           index * view->chart_values.elem_stride);
}

static inline const openxml_deck_render_resource_t* openxml_deck_slide_resource_at(
        const openxml_deck_render_slide_view_t* view, uint64_t index) {
    if (!view || !view->resources.ptr || index >= view->resources.len) return NULL;
    return (const openxml_deck_render_resource_t*)((const uint8_t*)view->resources.ptr +
                                                   index * view->resources.elem_stride);
}

/* Returns non-zero if changes invalidated the given part URI (or escalated to Document scope). */
static inline int openxml_render_view_part_invalidated(
        const openxml_change_set_t* changes, const openxml_part_change_t* parts,
        uint32_t part_count, openxml_str_t part_uri) {
    uint32_t i = 0;
    if (!changes || changes->scope == OPENXML_CHANGE_SCOPE_DOCUMENT) return 1;
    if (changes->scope == OPENXML_CHANGE_SCOPE_NONE) return 0;
    if (!parts || !part_uri.ptr || !part_uri.byte_len) return 1;
    for (; i < part_count; ++i) {
        if (parts[i].uri.byte_len == part_uri.byte_len &&
            parts[i].uri.ptr &&
            memcmp(parts[i].uri.ptr, part_uri.ptr, part_uri.byte_len) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Fixed-revision MVCC render view projection helpers for WordprocessingML. */
static inline void openxml_word_render_query_init(openxml_word_render_query_t* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->hdr.struct_size = (uint32_t)sizeof(*out);
}

static inline void openxml_word_render_query_set_part(
        openxml_word_render_query_t* query, openxml_str_t part_uri) {
    if (!query) return;
    query->part_uri = part_uri;
    query->present_bits[0] |= UINT64_C(1) << 0;
}

static inline void openxml_word_render_query_set_window(
        openxml_word_render_query_t* query, uint32_t start_block0, uint32_t max_blocks) {
    if (!query) return;
    query->start_block0 = start_block0;
    query->present_bits[0] |= UINT64_C(1) << 1;
    if (max_blocks) {
        query->max_blocks = max_blocks;
        query->present_bits[0] |= UINT64_C(1) << 2;
    }
}

static inline void openxml_word_render_query_set_section(
        openxml_word_render_query_t* query, uint32_t section_index0) {
    if (!query) return;
    query->section_index0 = section_index0;
    query->present_bits[0] |= UINT64_C(1) << 3;
}

static inline void openxml_word_render_query_set_story(
        openxml_word_render_query_t* query, uint32_t story_scope) {
    if (!query) return;
    query->story_scope = story_scope;
    query->present_bits[0] |= UINT64_C(1) << 4;
}

static inline void openxml_word_render_query_set_flags(
        openxml_word_render_query_t* query, uint8_t include_headers_footers,
        uint8_t include_theme, uint8_t resolve_theme_rgba, uint8_t include_table_paragraphs) {
    if (!query) return;
    query->include_headers_footers = include_headers_footers ? 1u : 0u;
    query->include_theme = include_theme ? 1u : 0u;
    query->resolve_theme_rgba = resolve_theme_rgba ? 1u : 0u;
    query->include_table_paragraphs = include_table_paragraphs ? 1u : 0u;
    query->present_bits[0] |= (UINT64_C(1) << 5) | (UINT64_C(1) << 6) |
                              (UINT64_C(1) << 7) | (UINT64_C(1) << 8);
}

static inline const openxml_word_render_theme_color_t* openxml_word_styles_theme_color_at(
        const openxml_word_render_styles_view_t* view, uint64_t index) {
    if (!view || !view->theme_colors.ptr || index >= view->theme_colors.len) return NULL;
    return (const openxml_word_render_theme_color_t*)((const uint8_t*)view->theme_colors.ptr +
                                                      index * view->theme_colors.elem_stride);
}

static inline const openxml_word_render_style_entry_t* openxml_word_styles_entry_at(
        const openxml_word_render_styles_view_t* view, uint64_t index) {
    if (!view || !view->styles.ptr || index >= view->styles.len) return NULL;
    return (const openxml_word_render_style_entry_t*)((const uint8_t*)view->styles.ptr +
                                                      index * view->styles.elem_stride);
}

static inline const openxml_word_render_numbering_def_t* openxml_word_numbering_def_at(
        const openxml_word_render_numbering_view_t* view, uint64_t index) {
    if (!view || !view->definitions.ptr || index >= view->definitions.len) return NULL;
    return (const openxml_word_render_numbering_def_t*)((const uint8_t*)view->definitions.ptr +
                                                        index * view->definitions.elem_stride);
}

static inline const openxml_word_render_numbering_level_t* openxml_word_numbering_level_at(
        const openxml_word_render_numbering_view_t* view, uint64_t index) {
    if (!view || !view->levels.ptr || index >= view->levels.len) return NULL;
    return (const openxml_word_render_numbering_level_t*)((const uint8_t*)view->levels.ptr +
                                                          index * view->levels.elem_stride);
}

static inline const openxml_word_render_numbering_item_t* openxml_word_numbering_item_at(
        const openxml_word_render_numbering_view_t* view, uint64_t index) {
    if (!view || !view->items.ptr || index >= view->items.len) return NULL;
    return (const openxml_word_render_numbering_item_t*)((const uint8_t*)view->items.ptr +
                                                         index * view->items.elem_stride);
}

static inline const openxml_word_render_section_t* openxml_word_layout_section_at(
        const openxml_word_render_layout_view_t* view, uint64_t index) {
    if (!view || !view->sections.ptr || index >= view->sections.len) return NULL;
    return (const openxml_word_render_section_t*)((const uint8_t*)view->sections.ptr +
                                                  index * view->sections.elem_stride);
}

static inline const openxml_word_render_header_footer_ref_t* openxml_word_layout_story_ref_at(
        const openxml_word_render_layout_view_t* view, uint64_t index) {
    if (!view || !view->header_footer_refs.ptr || index >= view->header_footer_refs.len) return NULL;
    return (const openxml_word_render_header_footer_ref_t*)((const uint8_t*)view->header_footer_refs.ptr +
                                                            index * view->header_footer_refs.elem_stride);
}

static inline const openxml_word_render_table_t* openxml_word_tables_table_at(
        const openxml_word_render_tables_view_t* view, uint64_t index) {
    if (!view || !view->tables.ptr || index >= view->tables.len) return NULL;
    return (const openxml_word_render_table_t*)((const uint8_t*)view->tables.ptr +
                                                index * view->tables.elem_stride);
}

static inline const int64_t* openxml_word_tables_grid_col_at(
        const openxml_word_render_tables_view_t* view, uint64_t index) {
    if (!view || !view->grid_col_widths_emu.ptr || index >= view->grid_col_widths_emu.len) return NULL;
    return (const int64_t*)((const uint8_t*)view->grid_col_widths_emu.ptr +
                            index * view->grid_col_widths_emu.elem_stride);
}

static inline const openxml_word_render_table_row_t* openxml_word_tables_row_at(
        const openxml_word_render_tables_view_t* view, uint64_t index) {
    if (!view || !view->rows.ptr || index >= view->rows.len) return NULL;
    return (const openxml_word_render_table_row_t*)((const uint8_t*)view->rows.ptr +
                                                    index * view->rows.elem_stride);
}

static inline const openxml_word_render_table_cell_t* openxml_word_tables_cell_at(
        const openxml_word_render_tables_view_t* view, uint64_t index) {
    if (!view || !view->cells.ptr || index >= view->cells.len) return NULL;
    return (const openxml_word_render_table_cell_t*)((const uint8_t*)view->cells.ptr +
                                                     index * view->cells.elem_stride);
}

static inline const openxml_word_render_paragraph_t* openxml_word_text_paragraph_at(
        const openxml_word_render_text_view_t* view, uint64_t index) {
    if (!view || !view->paragraphs.ptr || index >= view->paragraphs.len) return NULL;
    return (const openxml_word_render_paragraph_t*)((const uint8_t*)view->paragraphs.ptr +
                                                    index * view->paragraphs.elem_stride);
}

static inline const openxml_word_render_run_t* openxml_word_text_run_at(
        const openxml_word_render_text_view_t* view, uint64_t index) {
    if (!view || !view->runs.ptr || index >= view->runs.len) return NULL;
    return (const openxml_word_render_run_t*)((const uint8_t*)view->runs.ptr +
                                              index * view->runs.elem_stride);
}

static inline const openxml_word_render_field_t* openxml_word_fields_field_at(
        const openxml_word_render_fields_view_t* view, uint64_t index) {
    if (!view || !view->fields.ptr || index >= view->fields.len) return NULL;
    return (const openxml_word_render_field_t*)((const uint8_t*)view->fields.ptr +
                                                index * view->fields.elem_stride);
}

static inline const openxml_word_render_bookmark_t* openxml_word_bookmarks_bookmark_at(
        const openxml_word_render_bookmarks_view_t* view, uint64_t index) {
    if (!view || !view->bookmarks.ptr || index >= view->bookmarks.len) return NULL;
    return (const openxml_word_render_bookmark_t*)((const uint8_t*)view->bookmarks.ptr +
                                                   index * view->bookmarks.elem_stride);
}

static inline const openxml_word_render_media_item_t* openxml_word_media_item_at(
        const openxml_word_render_media_view_t* view, uint64_t index) {
    if (!view || !view->items.ptr || index >= view->items.len) return NULL;
    return (const openxml_word_render_media_item_t*)((const uint8_t*)view->items.ptr +
                                                     index * view->items.elem_stride);
}

static inline int32_t openxml_word_media_acquire_blob(
        const openxml_view_t* view, const openxml_word_render_media_item_t* item,
        openxml_blob_lease_t** out_lease, const openxml_cancel_t* cancel) {
    if (!view || !item || !out_lease || !item->part_uri.ptr || !item->part_uri.byte_len) {
        if (out_lease) *out_lease = NULL;
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return openxml_view_part(view, &item->part_uri, out_lease, cancel);
}

static inline int32_t openxml_word_media_acquire_svg_blob(
        const openxml_view_t* view, const openxml_word_render_media_item_t* item,
        openxml_blob_lease_t** out_lease, const openxml_cancel_t* cancel) {
    if (!view || !item || !out_lease || !item->has_svg ||
        !item->svg_part_uri.ptr || !item->svg_part_uri.byte_len) {
        if (out_lease) *out_lease = NULL;
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return openxml_view_part(view, &item->svg_part_uri, out_lease, cancel);
}

#endif
