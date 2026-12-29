/**
 * @file WordCommands.hpp
 * @brief Declarations for WordprocessingML command and query ABI handlers.
 */
#pragma once

#include "CommandSupport.hpp"

#if OPENXML_ENABLE_WORD
namespace ox::abi::cmd {
namespace word_input {
int word_text_add_paragraph(openxml_doc_t& doc, const openxml_cmd_word_add_paragraph_t& r, void* out) noexcept;
int word_text_add_heading(openxml_doc_t& doc, const openxml_cmd_word_add_heading_t& r, void* out) noexcept;
int word_text_set_text(openxml_doc_t& doc, const openxml_cmd_word_set_text_t& r, void* out) noexcept;
int word_text_replace_text(openxml_doc_t& doc, const openxml_cmd_word_replace_text_t& r, void* out) noexcept;
int word_text_format_text_range(openxml_doc_t& doc, const openxml_cmd_word_format_text_range_t& r, void* out) noexcept;
int word_text_apply_style(openxml_doc_t& doc, const openxml_cmd_word_apply_style_t& r, void* out) noexcept;
int word_text_add_list(openxml_doc_t& doc, const openxml_cmd_word_add_list_t& r, void* out) noexcept;
int word_text_add_markdown(openxml_doc_t& doc, const openxml_cmd_word_add_markdown_t& r, void* out) noexcept;
int word_text_manage_hyperlinks(openxml_doc_t& doc, const openxml_cmd_word_manage_hyperlinks_t& r, void* out) noexcept;
int word_text_replace_textbox_text(openxml_doc_t& doc, const openxml_cmd_word_replace_textbox_text_t& r, void* out) noexcept;
int word_layout_set_header_footer(openxml_doc_t& doc, const openxml_cmd_word_set_header_footer_t& r, void* out) noexcept;
int word_layout_configure_section(openxml_doc_t& doc, const openxml_cmd_word_configure_section_t& r, void* out) noexcept;
int word_layout_add_page_break(openxml_doc_t& doc, const openxml_cmd_word_add_page_break_t& r, void* out) noexcept;
int word_layout_add_watermark(openxml_doc_t& doc, const openxml_cmd_word_add_watermark_t& r, void* out) noexcept;
int word_media_add_image(openxml_doc_t& doc, const openxml_cmd_word_add_image_t& r, void* out) noexcept;
int word_media_add_drawing(openxml_doc_t& doc, const openxml_cmd_word_add_drawing_t& r, void* out) noexcept;
int word_media_add_chart(openxml_doc_t& doc, const openxml_cmd_word_add_chart_t& r, void* out) noexcept;
int word_media_add_equation(openxml_doc_t& doc, const openxml_cmd_word_add_equation_t& r, void* out) noexcept;
int word_media_add_ole_object(openxml_doc_t& doc, const openxml_cmd_word_add_ole_object_t& r, void* out) noexcept;
int word_media_insert_drawing_tree(openxml_doc_t& doc, const openxml_cmd_word_insert_drawing_tree_t& r, void* out) noexcept;
int word_media_format_drawing(openxml_doc_t& doc, const openxml_cmd_word_format_drawing_t& r, void* out) noexcept;
int word_review_add_comment(openxml_doc_t& doc, const openxml_cmd_word_add_comment_t& r, void* out) noexcept;
int word_review_manage_comments(openxml_doc_t& doc, const openxml_cmd_word_manage_comments_t& r, void* out) noexcept;
int word_review_set_track_revisions(openxml_doc_t& doc, const openxml_cmd_word_set_track_revisions_t& r, void* out) noexcept;
int word_review_manage_revisions(openxml_doc_t& doc, const openxml_cmd_word_manage_revisions_t& r, void* out) noexcept;
int word_review_protect_document(openxml_doc_t& doc, const openxml_cmd_word_protect_document_t& r, void* out) noexcept;
int word_review_add_document_task(openxml_doc_t& doc, const openxml_cmd_word_add_document_task_t& r, void* out) noexcept;
int word_review_update_document_task(openxml_doc_t& doc, const openxml_cmd_word_update_document_task_t& r, void* out) noexcept;
int word_structure_delete_block(openxml_doc_t& doc, const openxml_cmd_word_delete_block_t& r, void* out) noexcept;
int word_structure_move_block(openxml_doc_t& doc, const openxml_cmd_word_move_block_t& r, void* out) noexcept;
int word_structure_split_paragraph(openxml_doc_t& doc, const openxml_cmd_word_split_paragraph_t& r, void* out) noexcept;
int word_structure_replace_bookmark_text(openxml_doc_t& doc, const openxml_cmd_word_replace_bookmark_text_t& r, void* out) noexcept;
int word_structure_set_custom_property(openxml_doc_t& doc, const openxml_cmd_word_set_custom_property_t& r, void* out) noexcept;
int word_structure_merge_documents(openxml_doc_t& doc, const openxml_cmd_word_merge_documents_t& r, void* out) noexcept;
int word_templates_fill_content_control(openxml_doc_t& doc, const openxml_cmd_word_fill_content_control_t& r, void* out) noexcept;
int word_templates_add_content_control(openxml_doc_t& doc, const openxml_cmd_word_add_content_control_t& r, void* out) noexcept;
int word_templates_fill_template(openxml_doc_t& doc, const openxml_cmd_word_fill_template_t& r, void* out) noexcept;
int word_templates_mail_merge(openxml_doc_t& doc, const openxml_cmd_word_mail_merge_t& r, void* out) noexcept;
int word_templates_manage_custom_xml(openxml_doc_t& doc, const openxml_cmd_word_manage_custom_xml_t& r, void* out) noexcept;
} // namespace word_input
using word_input::word_text_add_paragraph;
using word_input::word_text_add_heading;
using word_input::word_text_set_text;
using word_input::word_text_replace_text;
using word_input::word_text_format_text_range;
using word_input::word_text_apply_style;
using word_input::word_text_add_list;
using word_input::word_text_add_markdown;
using word_input::word_text_manage_hyperlinks;
using word_input::word_text_replace_textbox_text;
using word_input::word_layout_set_header_footer;
using word_input::word_layout_configure_section;
using word_input::word_layout_add_page_break;
using word_input::word_layout_add_watermark;
using word_input::word_media_add_image;
using word_input::word_media_add_drawing;
using word_input::word_media_add_chart;
using word_input::word_media_add_equation;
using word_input::word_media_add_ole_object;
using word_input::word_media_insert_drawing_tree;
using word_input::word_media_format_drawing;
using word_input::word_review_add_comment;
using word_input::word_review_manage_comments;
using word_input::word_review_set_track_revisions;
using word_input::word_review_manage_revisions;
using word_input::word_review_protect_document;
using word_input::word_review_add_document_task;
using word_input::word_review_update_document_task;
using word_input::word_structure_delete_block;
using word_input::word_structure_move_block;
using word_input::word_structure_split_paragraph;
using word_input::word_structure_replace_bookmark_text;
using word_input::word_structure_set_custom_property;
using word_input::word_structure_merge_documents;
using word_input::word_templates_fill_content_control;
using word_input::word_templates_add_content_control;
using word_input::word_templates_fill_template;
using word_input::word_templates_mail_merge;
using word_input::word_templates_manage_custom_xml;
int word_styles_define_style(openxml_doc_t& doc, const openxml_cmd_word_define_style_t& r, void* out) noexcept;
int word_styles_set_paragraph_numbering(openxml_doc_t& doc, const openxml_cmd_word_set_paragraph_numbering_t& r, void* out) noexcept;
int word_styles_move_field(openxml_doc_t& doc, const openxml_cmd_word_move_field_t& r, void* out) noexcept;
int word_styles_update_field(openxml_doc_t& doc, const openxml_cmd_word_update_field_t& r, void* out) noexcept;
int word_styles_add_toc(openxml_doc_t& doc, const openxml_cmd_word_add_toc_t& r, void* out) noexcept;
int word_styles_add_footnote(openxml_doc_t& doc, const openxml_cmd_word_add_footnote_t& r, void* out) noexcept;
int word_styles_add_caption(openxml_doc_t& doc, const openxml_cmd_word_add_caption_t& r, void* out) noexcept;
int word_styles_manage_notes(openxml_doc_t& doc, const openxml_cmd_word_manage_notes_t& r, void* out) noexcept;
int word_tables_add_table(openxml_doc_t& doc, const openxml_cmd_word_add_table_t& r, void* out) noexcept;
int word_tables_update_table_cells(openxml_doc_t& doc, const openxml_cmd_word_update_table_cells_t& r, void* out) noexcept;
int word_table_insert_columns(openxml_doc_t& doc, const openxml_cmd_word_insert_columns_t& r, void* out) noexcept;
int word_tables_insert_table_rows(openxml_doc_t& doc, const openxml_cmd_word_insert_table_rows_t& r, void* out) noexcept;
int word_tables_delete_table_rows(openxml_doc_t& doc, const openxml_cmd_word_delete_table_rows_t& r, void* out) noexcept;
int word_tables_delete_table_columns(openxml_doc_t& doc, const openxml_cmd_word_delete_table_columns_t& r, void* out) noexcept;
int word_tables_merge_table_cells(openxml_doc_t& doc, const openxml_cmd_word_merge_table_cells_t& r, void* out) noexcept;
int word_tables_split_table_cell(openxml_doc_t& doc, const openxml_cmd_word_split_table_cell_t& r, void* out) noexcept;
int word_math_insert_omml(openxml_doc_t& doc, const openxml_cmd_word_insert_omml_t& r, void* out) noexcept;
int inspect(const openxml_view_t* view, const openxml_cmd_word_inspect_style_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_styles_inspect_numbering(const openxml_view_t* view, const openxml_cmd_word_inspect_numbering_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_styles_list_fields(const openxml_view_t* view, const openxml_cmd_word_list_fields_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_styles_validate_references(const openxml_view_t* view, const openxml_cmd_word_validate_references_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_styles_inspect_notes(const openxml_view_t* view, const openxml_cmd_word_inspect_notes_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_text_inspect_text(const openxml_view_t* view, const openxml_cmd_word_inspect_text_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int word_tables_inspect_table(const openxml_view_t* view, const openxml_cmd_word_inspect_table_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_layout_inspect_layout(const openxml_view_t* view, const openxml_cmd_word_inspect_layout_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int word_media_extract_images(const openxml_view_t* view, const openxml_cmd_word_extract_images_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int word_structure_list_bookmarks(const openxml_view_t* view, const openxml_cmd_word_list_bookmarks_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int word_stories_read_story(const openxml_view_t* view, const openxml_cmd_word_read_story_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
int word_math_inspect_omml(const openxml_view_t* view, const openxml_cmd_word_inspect_omml_t* req, openxml_result_t** out, QueryDiagnostic& diag) noexcept;
} // namespace ox::abi::cmd
#endif
