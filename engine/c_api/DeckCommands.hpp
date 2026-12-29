/**
 * @file DeckCommands.hpp
 * @brief Declarations for PresentationML command and query ABI handlers.
 */
#pragma once

#include "CommandSupport.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::abi::cmd {
int deck_slides_add_slide(openxml_doc_t& doc, const openxml_cmd_deck_add_slide_t& r, void* out) noexcept;
int deck_slides_duplicate_slide(openxml_doc_t& doc, const openxml_cmd_deck_duplicate_slide_t& r, void* out) noexcept;
int deck_slides_delete_slide(openxml_doc_t& doc, const openxml_cmd_deck_delete_slide_t& r, void* out) noexcept;
int deck_slides_move_slide(openxml_doc_t& doc, const openxml_cmd_deck_move_slide_t& r, void* out) noexcept;
int deck_slides_import_slide(openxml_doc_t& doc, const openxml_cmd_deck_import_slide_t& r, void* out) noexcept;
int deck_slides_set_slide_size(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_size_t& r, void* out) noexcept;
int deck_slides_set_slide_hidden(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_hidden_t& r, void* out) noexcept;
int deck_slides_set_slide_background(openxml_doc_t& doc, const openxml_cmd_deck_set_slide_background_t& r, void* out) noexcept;
int deck_slides_set_theme_colors_fonts(openxml_doc_t& doc, const openxml_cmd_deck_set_theme_colors_fonts_t& r, void* out) noexcept;
int deck_slides_edit_master_layout(openxml_doc_t& doc, const openxml_cmd_deck_edit_master_layout_t& r, void* out) noexcept;
int deck_slides_clone_layout(openxml_doc_t& doc, const openxml_cmd_deck_clone_layout_t& r, void* out) noexcept;
int deck_text_set_placeholder_text(openxml_doc_t& doc, const openxml_cmd_deck_set_placeholder_text_t& r, void* out) noexcept;
int deck_text_set_shape_text(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_text_t& r, void* out) noexcept;
int deck_text_replace_text(openxml_doc_t& doc, const openxml_cmd_deck_replace_text_t& r, void* out) noexcept;
int deck_text_add_text_box(openxml_doc_t& doc, const openxml_cmd_deck_add_text_box_t& r, void* out) noexcept;
int deck_text_fill_template(openxml_doc_t& doc, const openxml_cmd_deck_fill_template_t& r, void* out) noexcept;
int deck_text_bind_slide_data(openxml_doc_t& doc, const openxml_cmd_deck_bind_slide_data_t& r, void* out) noexcept;
int deck_text_set_list_style(openxml_doc_t& doc, const openxml_cmd_deck_set_list_style_t& r, void* out) noexcept;
int deck_shapes_layout_add_shape(openxml_doc_t& doc, const openxml_cmd_deck_add_shape_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_fill(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_fill_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_shadow(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_shadow_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_geometry(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_geometry_t& r, void* out) noexcept;
int deck_shapes_layout_delete_shape(openxml_doc_t& doc, const openxml_cmd_deck_delete_shape_t& r, void* out) noexcept;
int deck_shapes_layout_group_shapes(openxml_doc_t& doc, const openxml_cmd_deck_group_shapes_t& r, void* out) noexcept;
int deck_shapes_layout_ungroup_shape(openxml_doc_t& doc, const openxml_cmd_deck_ungroup_shape_t& r, void* out) noexcept;
int deck_shapes_layout_add_connector(openxml_doc_t& doc, const openxml_cmd_deck_add_connector_t& r, void* out) noexcept;
int deck_shapes_layout_bind_connector(openxml_doc_t& doc, const openxml_cmd_deck_bind_connector_t& r, void* out) noexcept;
int deck_shapes_layout_align_shapes(openxml_doc_t& doc, const openxml_cmd_deck_align_shapes_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_hyperlink(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_hyperlink_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_zorder(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_zorder_t& r, void* out) noexcept;
int deck_shapes_layout_set_shape_metadata(openxml_doc_t& doc, const openxml_cmd_deck_set_shape_metadata_t& r, void* out) noexcept;
int deck_tables_add_table(openxml_doc_t& doc, const openxml_cmd_deck_add_table_t& r, void* out) noexcept;
int deck_tables_update_table_cells(openxml_doc_t& doc, const openxml_cmd_deck_update_table_cells_t& r, void* out) noexcept;
int deck_tables_merge_table_cells(openxml_doc_t& doc, const openxml_cmd_deck_merge_table_cells_t& r, void* out) noexcept;
int deck_tables_insert_table_rows(openxml_doc_t& doc, const openxml_cmd_deck_insert_table_rows_t& r, void* out) noexcept;
int deck_tables_delete_table_rows(openxml_doc_t& doc, const openxml_cmd_deck_delete_table_rows_t& r, void* out) noexcept;
int deck_tables_insert_table_columns(openxml_doc_t& doc, const openxml_cmd_deck_insert_table_columns_t& r, void* out) noexcept;
int deck_tables_delete_table_columns(openxml_doc_t& doc, const openxml_cmd_deck_delete_table_columns_t& r, void* out) noexcept;
int deck_media_charts_add_image(openxml_doc_t& doc, const openxml_cmd_deck_add_image_t& r, void* out) noexcept;
int deck_media_charts_replace_image(openxml_doc_t& doc, const openxml_cmd_deck_replace_image_t& r, void* out) noexcept;
int deck_media_charts_set_image_crop(openxml_doc_t& doc, const openxml_cmd_deck_set_image_crop_t& r, void* out) noexcept;
int deck_media_charts_add_ole_object(openxml_doc_t& doc, const openxml_cmd_deck_add_ole_object_t& r, void* out) noexcept;
int deck_media_charts_add_chart(openxml_doc_t& doc, const openxml_cmd_deck_add_chart_t& r, void* out) noexcept;
int deck_media_charts_update_chart_data(openxml_doc_t& doc, const openxml_cmd_deck_update_chart_data_t& r, void* out) noexcept;
int deck_media_charts_edit_smartart(openxml_doc_t& doc, const openxml_cmd_deck_edit_smart_art_t& r, void* out) noexcept;
int deck_media_charts_add_av_media(openxml_doc_t& doc, const openxml_cmd_deck_add_av_media_t& r, void* out) noexcept;
int deck_review_delivery_manage_slide_notes(openxml_doc_t& doc, const openxml_cmd_deck_manage_slide_notes_t& r, void* out) noexcept;
int deck_review_delivery_set_transition(openxml_doc_t& doc, const openxml_cmd_deck_set_transition_t& r, void* out) noexcept;
int deck_review_delivery_add_animation(openxml_doc_t& doc, const openxml_cmd_deck_add_animation_t& r, void* out) noexcept;
int deck_review_delivery_manage_comments(openxml_doc_t& doc, const openxml_cmd_deck_manage_comments_t& r, void* out) noexcept;
int deck_review_delivery_remove_animation(openxml_doc_t& doc, const openxml_cmd_deck_remove_animation_t& r, void* out) noexcept;
int deck_slides_list_layouts(const openxml_view_t* view, const openxml_cmd_deck_list_layouts_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_slides_inspect_theme(const openxml_view_t* view, const openxml_cmd_deck_inspect_theme_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_slides_inspect_slide(const openxml_view_t* view, const openxml_cmd_deck_inspect_slide_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_text_read_text(const openxml_view_t* view, const openxml_cmd_deck_read_text_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_tables_inspect_table(const openxml_view_t* view, const openxml_cmd_deck_inspect_table_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_media_charts_extract_images(const openxml_view_t* view, const openxml_cmd_deck_extract_images_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_media_charts_inspect_chart(const openxml_view_t* view, const openxml_cmd_deck_inspect_chart_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_media_charts_inspect_smartart(const openxml_view_t* view, const openxml_cmd_deck_inspect_smart_art_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_review_delivery_inspect_animations(const openxml_view_t* view, const openxml_cmd_deck_inspect_animations_t* req, openxml_result_t** out, QueryDiagnostic& diag);
int deck_reader_read_slide(const openxml_view_t* view, const openxml_cmd_deck_read_slide_t* req, openxml_result_t** out, QueryDiagnostic& diag);
} // namespace ox::abi::cmd
#endif
