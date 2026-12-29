/**
 * @file SheetCommands.hpp
 * @brief Declarations for SpreadsheetML command and query ABI handlers.
 */
#pragma once

#include "CommandSupport.hpp"

#if OPENXML_ENABLE_SHEET
namespace ox::abi::cmd {
int sheet_cells_append_rows(openxml_doc_t& doc, const openxml_cmd_sheet_append_rows_t& r, void* out) noexcept;
int sheet_cells_write_matrix(openxml_doc_t& doc, const openxml_sheet_matrix_write_req_t& r, void* out) noexcept;
int sheet_cells_clear_range(openxml_doc_t& doc, const openxml_cmd_sheet_clear_range_t& r, void* out) noexcept;
int sheet_cells_unmerge_cells(openxml_doc_t& doc, const openxml_cmd_sheet_unmerge_cells_t& r, void* out) noexcept;
int sheet_cells_merge_cells(openxml_doc_t& doc, const openxml_cmd_sheet_merge_cells_t& r, void* out) noexcept;
int sheet_cells_copy_range(openxml_doc_t& doc, const openxml_cmd_sheet_copy_range_t& r, void* out) noexcept;
int sheet_cells_move_range(openxml_doc_t& doc, const openxml_cmd_sheet_move_range_t& r, void* out) noexcept;
int sheet_cells_set_hyperlink(openxml_doc_t& doc, const openxml_cmd_sheet_set_hyperlink_t& r, void* out) noexcept;
int sheet_cells_fill_template(openxml_doc_t& doc, const openxml_cmd_sheet_fill_template_t& r, void* out) noexcept;
int sheet_cells_replace_text(openxml_doc_t& doc, const openxml_cmd_sheet_replace_text_t& r, void* out) noexcept;
int sheet_cells_stream_write(openxml_doc_t& doc, const openxml_cmd_sheet_stream_write_t& r, void* out) noexcept;
int sheet_workbook_add_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_add_sheet_t& r, void* out) noexcept;
int sheet_workbook_rename_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_rename_sheet_t& r, void* out) noexcept;
int sheet_workbook_delete_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_delete_sheet_t& r, void* out) noexcept;
int sheet_workbook_set_sheet_properties(openxml_doc_t& doc, const openxml_cmd_sheet_set_sheet_properties_t& r, void* out) noexcept;
int sheet_workbook_set_workbook_view(openxml_doc_t& doc, const openxml_cmd_sheet_set_workbook_view_t& r, void* out) noexcept;
int sheet_workbook_move_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_move_sheet_t& r, void* out) noexcept;
int sheet_workbook_copy_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_copy_sheet_t& r, void* out) noexcept;
int sheet_formulas_set_formula(openxml_doc_t& doc, const openxml_cmd_sheet_set_formula_t& r, void* out) noexcept;
int sheet_formulas_fill_formula_down(openxml_doc_t& doc, const openxml_cmd_sheet_fill_formula_down_t& r, void* out) noexcept;
int sheet_formulas_calculate(openxml_doc_t& doc, const openxml_cmd_sheet_calculate_t& r, void* out) noexcept;
int sheet_formulas_manage_defined_names(openxml_doc_t& doc, const openxml_cmd_sheet_manage_defined_names_t& r, void* out) noexcept;
int sheet_structure_insert_rows(openxml_doc_t& doc, const openxml_cmd_sheet_insert_rows_t& r, void* out) noexcept;
int sheet_structure_delete_rows(openxml_doc_t& doc, const openxml_cmd_sheet_delete_rows_t& r, void* out) noexcept;
int sheet_structure_set_row_col_state(openxml_doc_t& doc, const openxml_cmd_sheet_set_row_col_state_t& r, void* out) noexcept;
int sheet_structure_insert_columns(openxml_doc_t& doc, const openxml_cmd_sheet_insert_columns_t& r, void* out) noexcept;
int sheet_structure_delete_columns(openxml_doc_t& doc, const openxml_cmd_sheet_delete_columns_t& r, void* out) noexcept;
int sheet_structure_set_dimensions(openxml_doc_t& doc, const openxml_cmd_sheet_set_dimensions_t& r, void* out) noexcept;
int sheet_structure_freeze_panes(openxml_doc_t& doc, const openxml_cmd_sheet_freeze_panes_t& r, void* out) noexcept;
int sheet_tables_add_table(openxml_doc_t& doc, const openxml_cmd_sheet_add_table_t& r, void* out) noexcept;
int sheet_tables_resize_table(openxml_doc_t& doc, const openxml_cmd_sheet_resize_table_t& r, void* out) noexcept;
int sheet_tables_rename_table(openxml_doc_t& doc, const openxml_cmd_sheet_rename_table_t& r, void* out) noexcept;
int sheet_tables_bind_table_data(openxml_doc_t& doc, const openxml_cmd_sheet_bind_table_data_t& r, void* out) noexcept;
int sheet_formatting_set_style(openxml_doc_t& doc, const openxml_cmd_sheet_set_style_t& r, void* out) noexcept;
int sheet_formatting_set_number_format(openxml_doc_t& doc, const openxml_cmd_sheet_set_number_format_t& r, void* out) noexcept;
int sheet_analysis_set_autofilter(openxml_doc_t& doc, const openxml_cmd_sheet_set_autofilter_t& r, void* out) noexcept;
int sheet_analysis_sort_range(openxml_doc_t& doc, const openxml_cmd_sheet_sort_range_t& r, void* out) noexcept;
int sheet_analysis_add_data_validation(openxml_doc_t& doc, const openxml_cmd_sheet_add_data_validation_t& r, void* out) noexcept;
int sheet_analysis_add_conditional_format(openxml_doc_t& doc, const openxml_cmd_sheet_add_conditional_format_t& r, void* out) noexcept;
int sheet_print_protect_protect_sheet(openxml_doc_t& doc, const openxml_cmd_sheet_protect_sheet_t& r, void* out) noexcept;
int sheet_print_protect_configure_print(openxml_doc_t& doc, const openxml_cmd_sheet_configure_print_t& r, void* out) noexcept;
int sheet_review_media_manage_notes(openxml_doc_t& doc, const openxml_cmd_sheet_manage_notes_t& r, void* out) noexcept;
int sheet_review_media_manage_threaded_comments(openxml_doc_t& doc, const openxml_cmd_sheet_manage_threaded_comments_t& r, void* out) noexcept;
int sheet_review_media_add_chart(openxml_doc_t& doc, const openxml_cmd_sheet_add_chart_t& r, void* out) noexcept;
int sheet_review_media_add_image(openxml_doc_t& doc, const openxml_cmd_sheet_add_image_t& r, void* out) noexcept;
int sheet_review_media_update_chart_data(openxml_doc_t& doc, const openxml_cmd_sheet_update_chart_data_t& r, void* out) noexcept;
int sheet_pivot_add_pivot_table(openxml_doc_t& doc, const openxml_cmd_sheet_add_pivot_table_t& r, void* out) noexcept;
int sheet_pivot_refresh_pivot(openxml_doc_t& doc, const openxml_cmd_sheet_refresh_pivot_t& r, void* out) noexcept;
int sheet_cells_read_range(const openxml_view_t* view, const openxml_cmd_sheet_read_range_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_cells_stream_read(const openxml_view_t* view, const openxml_cmd_sheet_stream_read_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_formulas_inspect_formula(const openxml_view_t* view, const openxml_cmd_sheet_inspect_formula_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_structure_inspect_layout(const openxml_view_t* view, const openxml_cmd_sheet_inspect_layout_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_tables_read_table_data(const openxml_view_t* view, const openxml_cmd_sheet_read_table_data_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_formatting_inspect_styles(const openxml_view_t* view, const openxml_cmd_sheet_inspect_styles_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_analysis_inspect_objects(const openxml_view_t* view, const openxml_cmd_sheet_inspect_objects_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int sheet_review_media_extract_images(const openxml_view_t* view, const openxml_cmd_sheet_extract_images_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int sheet_review_media_inspect_chart(const openxml_view_t* view, const openxml_cmd_sheet_inspect_chart_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int sheet_pivot_inspect_pivot(const openxml_view_t* view, const openxml_cmd_sheet_inspect_pivot_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
} // namespace ox::abi::cmd
#endif
