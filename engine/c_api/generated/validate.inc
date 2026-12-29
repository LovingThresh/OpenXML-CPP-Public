template<class T> struct AbiMeta;
[[maybe_unused]] static int check(const openxml_operation_info_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_bounds_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_bounds_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_bounds_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_value_node_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_value_tree_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_value_tree_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_value_tree_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_result_view_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_result_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_result_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_publish_key_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_publish_receipt_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_validation_report_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_validation_issue_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_borrow_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_view_pins_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_change_set_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_part_change_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_error_detail_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_durable_uid_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_env_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_env_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_env_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_open_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_open_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_open_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_doc_info_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_doc_info_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_doc_info_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_writer_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_writer_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_writer_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_stream_writer_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_stream_writer_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_stream_writer_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_stream_reader_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_stream_reader_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_stream_reader_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_slide_reader_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_slide_reader_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_slide_reader_options_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_slide_stream_shape_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_slide_stream_page_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_slide_stream_page_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_slide_stream_page_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_slide_reader_stats_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_slide_reader_stats_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_slide_reader_stats_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_story_reader_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_story_reader_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_story_reader_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_story_paragraph_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_story_paragraph_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_story_paragraph_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_story_reader_stats_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_story_reader_stats_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_story_reader_stats_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_stream_cell_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_stream_row_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_stream_row_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_stream_row_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_stream_stats_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_stream_stats_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_stream_stats_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_render_query_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_render_query_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_query_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_row_metric_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_col_metric_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_merge_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_render_layout_view_t> {
    static constexpr size_t min_size = 168u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_sheet_render_layout_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_layout_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_theme_color_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_style_entry_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_render_styles_view_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_render_styles_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_styles_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_cell_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_resource_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_render_values_view_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_render_values_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_render_values_view_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_deck_render_query_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_deck_render_query_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_query_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_theme_color_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_theme_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_master_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_layout_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_slide_summary_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_deck_render_presentation_view_t> {
    static constexpr size_t min_size = 144u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_deck_render_presentation_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_presentation_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_shape_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_paragraph_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_run_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_table_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_table_cell_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_chart_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_chart_series_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_resource_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_deck_render_slide_view_t> {
    static constexpr size_t min_size = 352u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_deck_render_slide_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_deck_render_slide_view_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_query_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_query_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_query_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_theme_color_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_style_entry_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_styles_view_t> {
    static constexpr size_t min_size = 216u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_styles_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_styles_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_numbering_level_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_numbering_def_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_numbering_item_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_numbering_view_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_numbering_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_numbering_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_header_footer_ref_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_section_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_layout_view_t> {
    static constexpr size_t min_size = 120u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_layout_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_layout_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_table_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_table_row_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_table_cell_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_tables_view_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_tables_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_tables_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_paragraph_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_run_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_text_view_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_text_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_text_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_field_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_fields_view_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_fields_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_fields_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_bookmark_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_bookmarks_view_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_bookmarks_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_bookmarks_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_media_item_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_word_render_media_view_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_word_render_media_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_word_render_media_view_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_edit_receipt_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_matrix_write_receipt_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_matrix_write_receipt_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_matrix_write_receipt_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_resolved_run_style_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_resolved_run_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_resolved_run_style_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_omml_node_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_omml_props_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_omml_props_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_omml_props_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_omml_tree_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_omml_tree_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_omml_tree_t& v, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cell_value_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_session_options_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_session_options_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_session_options_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_host_fence_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_host_fence_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_host_fence_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_session_info_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_session_info_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_session_info_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_live_patch_info_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_live_patch_info_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_live_patch_info_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_insert_columns_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_insert_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_insert_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_insert_omml_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_insert_omml_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_insert_omml_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_sheet_matrix_write_req_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_sheet_matrix_write_req_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_sheet_matrix_write_req_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_style_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_style_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_get_core_properties_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_get_core_properties_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_get_core_properties_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_set_core_properties_t> {
    static constexpr size_t min_size = 136u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_set_core_properties_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_set_core_properties_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_remove_personal_info_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_remove_personal_info_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_remove_personal_info_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_remove_comments_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_remove_comments_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_remove_comments_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_copy_package_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_copy_package_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_copy_package_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_validate_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_validate_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_validate_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_scan_placeholders_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_scan_placeholders_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_scan_placeholders_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_list_parts_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_list_parts_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_list_parts_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_read_part_xml_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_read_part_xml_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_read_part_xml_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_write_part_xml_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_write_part_xml_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_write_part_xml_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_add_image_resource_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_add_image_resource_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_add_image_resource_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_paragraph_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_paragraph_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_paragraph_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_heading_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_heading_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_heading_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_set_text_t> {
    static constexpr size_t min_size = 120u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_set_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_set_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_replace_text_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_replace_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_replace_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_format_text_range_t> {
    static constexpr size_t min_size = 232u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_format_text_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_format_text_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_apply_style_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_apply_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_apply_style_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_list_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_list_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_list_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_markdown_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_markdown_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_markdown_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_text_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_manage_hyperlinks_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_manage_hyperlinks_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_manage_hyperlinks_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_delete_block_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_delete_block_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_delete_block_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_move_block_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_move_block_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_move_block_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_split_paragraph_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_split_paragraph_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_split_paragraph_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_list_bookmarks_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_list_bookmarks_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_list_bookmarks_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_replace_bookmark_text_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_replace_bookmark_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_replace_bookmark_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_set_custom_property_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_set_custom_property_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_set_custom_property_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_merge_documents_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_merge_documents_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_merge_documents_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_set_header_footer_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_set_header_footer_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_set_header_footer_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_configure_section_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_configure_section_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_configure_section_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_page_break_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_page_break_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_page_break_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_watermark_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_watermark_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_watermark_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_layout_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_layout_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_layout_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_define_style_t> {
    static constexpr size_t min_size = 320u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_define_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_define_style_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_numbering_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_numbering_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_numbering_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_set_paragraph_numbering_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_set_paragraph_numbering_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_set_paragraph_numbering_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_list_fields_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_list_fields_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_list_fields_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_move_field_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_move_field_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_move_field_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_update_field_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_update_field_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_update_field_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_validate_references_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_validate_references_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_validate_references_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_toc_t> {
    static constexpr size_t min_size = 136u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_toc_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_toc_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_footnote_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_footnote_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_footnote_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_caption_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_caption_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_caption_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_notes_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_notes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_notes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_manage_notes_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_manage_notes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_manage_notes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_table_t> {
    static constexpr size_t min_size = 200u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_table_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_update_table_cells_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_update_table_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_update_table_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_insert_table_rows_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_insert_table_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_insert_table_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_delete_table_rows_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_delete_table_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_delete_table_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_delete_table_columns_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_delete_table_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_delete_table_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_merge_table_cells_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_merge_table_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_merge_table_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_split_table_cell_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_split_table_cell_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_split_table_cell_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_comment_t> {
    static constexpr size_t min_size = 152u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_comment_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_comment_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_manage_comments_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_manage_comments_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_manage_comments_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_set_track_revisions_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_set_track_revisions_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_set_track_revisions_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_manage_revisions_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_manage_revisions_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_manage_revisions_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_protect_document_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_protect_document_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_protect_document_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_fill_content_control_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_fill_content_control_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_fill_content_control_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_content_control_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_content_control_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_content_control_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_fill_template_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_fill_template_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_fill_template_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_mail_merge_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_mail_merge_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_mail_merge_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_manage_custom_xml_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_manage_custom_xml_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_manage_custom_xml_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_image_t> {
    static constexpr size_t min_size = 160u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_image_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_image_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_extract_images_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_extract_images_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_extract_images_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_drawing_t> {
    static constexpr size_t min_size = 248u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_drawing_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_drawing_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_chart_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_chart_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_chart_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_equation_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_equation_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_equation_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_ole_object_t> {
    static constexpr size_t min_size = 136u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_ole_object_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_ole_object_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_sheet_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_rename_sheet_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_rename_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_rename_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_delete_sheet_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_sheet_properties_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_sheet_properties_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_sheet_properties_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_workbook_view_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_workbook_view_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_workbook_view_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_move_sheet_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_move_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_move_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_copy_sheet_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_copy_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_copy_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_append_rows_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_append_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_append_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_clear_range_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_clear_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_clear_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_unmerge_cells_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_unmerge_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_unmerge_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_merge_cells_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_merge_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_merge_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_copy_range_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_copy_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_copy_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_move_range_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_move_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_move_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_hyperlink_t> {
    static constexpr size_t min_size = 136u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_hyperlink_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_hyperlink_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_read_range_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_read_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_read_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_fill_template_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_fill_template_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_fill_template_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_replace_text_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_replace_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_replace_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_stream_write_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_stream_write_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_stream_write_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_stream_read_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_stream_read_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_stream_read_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_formula_t> {
    static constexpr size_t min_size = 144u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_formula_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_formula_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_fill_formula_down_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_fill_formula_down_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_fill_formula_down_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_calculate_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_calculate_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_calculate_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_manage_defined_names_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_defined_names_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_defined_names_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_formula_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_formula_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_formula_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_insert_rows_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_insert_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_insert_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_delete_rows_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_row_col_state_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_row_col_state_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_row_col_state_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_insert_columns_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_insert_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_insert_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_delete_columns_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_delete_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_dimensions_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_dimensions_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_dimensions_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_freeze_panes_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_freeze_panes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_freeze_panes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_layout_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_layout_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_layout_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_table_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_resize_table_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_resize_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_resize_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_rename_table_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_rename_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_rename_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_bind_table_data_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_bind_table_data_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_bind_table_data_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_read_table_data_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_read_table_data_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_read_table_data_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_style_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_style_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_number_format_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_number_format_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_number_format_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_styles_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_styles_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_styles_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_set_autofilter_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_autofilter_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_set_autofilter_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_sort_range_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_sort_range_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_sort_range_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_data_validation_t> {
    static constexpr size_t min_size = 200u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_data_validation_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_data_validation_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_conditional_format_t> {
    static constexpr size_t min_size = 176u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_conditional_format_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_conditional_format_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_objects_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_objects_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_objects_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_protect_sheet_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_protect_sheet_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_protect_sheet_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_configure_print_t> {
    static constexpr size_t min_size = 152u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_configure_print_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_configure_print_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_manage_notes_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_notes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_notes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_manage_threaded_comments_t> {
    static constexpr size_t min_size = 144u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_threaded_comments_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_manage_threaded_comments_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_chart_t> {
    static constexpr size_t min_size = 160u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_chart_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_chart_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_image_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_image_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_image_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_extract_images_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_extract_images_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_extract_images_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_chart_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_chart_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_chart_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_update_chart_data_t> {
    static constexpr size_t min_size = 184u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_update_chart_data_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_update_chart_data_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_add_pivot_table_t> {
    static constexpr size_t min_size = 184u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_pivot_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_add_pivot_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_inspect_pivot_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_pivot_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_inspect_pivot_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_sheet_refresh_pivot_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_sheet_refresh_pivot_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_sheet_refresh_pivot_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_slide_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_duplicate_slide_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_duplicate_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_duplicate_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_delete_slide_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_move_slide_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_move_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_move_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_import_slide_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_import_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_import_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_slide_size_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_size_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_size_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_slide_hidden_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_hidden_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_hidden_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_slide_background_t> {
    static constexpr size_t min_size = 104u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_background_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_slide_background_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_list_layouts_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_list_layouts_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_list_layouts_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_theme_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_theme_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_theme_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_slide_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_theme_colors_fonts_t> {
    static constexpr size_t min_size = 176u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_theme_colors_fonts_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_theme_colors_fonts_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_edit_master_layout_t> {
    static constexpr size_t min_size = 152u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_edit_master_layout_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_edit_master_layout_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_clone_layout_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_clone_layout_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_clone_layout_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_placeholder_text_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_placeholder_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_placeholder_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_text_t> {
    static constexpr size_t min_size = 280u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_read_text_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_read_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_read_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_replace_text_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_replace_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_replace_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_text_box_t> {
    static constexpr size_t min_size = 296u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_text_box_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_text_box_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_fill_template_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_fill_template_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_fill_template_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_bind_slide_data_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_bind_slide_data_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_bind_slide_data_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_list_style_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_list_style_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_list_style_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_shape_t> {
    static constexpr size_t min_size = 352u;
    static constexpr size_t bitmap_words = 3u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_shape_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_shape_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_fill_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_fill_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_fill_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_shadow_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_shadow_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_shadow_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_geometry_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_geometry_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_geometry_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_delete_shape_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_shape_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_shape_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_group_shapes_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_group_shapes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_group_shapes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_ungroup_shape_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_ungroup_shape_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_ungroup_shape_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_connector_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_connector_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_connector_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_bind_connector_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_bind_connector_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_bind_connector_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_align_shapes_t> {
    static constexpr size_t min_size = 88u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_align_shapes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_align_shapes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_hyperlink_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_hyperlink_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_hyperlink_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_zorder_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_zorder_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_zorder_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_shape_metadata_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_metadata_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_shape_metadata_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_table_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_update_table_cells_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_update_table_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_update_table_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_merge_table_cells_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_merge_table_cells_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_merge_table_cells_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_insert_table_rows_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_insert_table_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_insert_table_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_delete_table_rows_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_table_rows_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_table_rows_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_insert_table_columns_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_insert_table_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_insert_table_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_delete_table_columns_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_table_columns_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_delete_table_columns_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_table_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_table_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_table_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_image_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_image_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_image_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_replace_image_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_replace_image_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_replace_image_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_image_crop_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_image_crop_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_image_crop_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_extract_images_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_extract_images_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_extract_images_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_ole_object_t> {
    static constexpr size_t min_size = 160u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_ole_object_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_ole_object_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_chart_t> {
    static constexpr size_t min_size = 144u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_chart_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_chart_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_update_chart_data_t> {
    static constexpr size_t min_size = 120u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_update_chart_data_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_update_chart_data_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_chart_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_chart_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_chart_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_smart_art_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_smart_art_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_smart_art_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_edit_smart_art_t> {
    static constexpr size_t min_size = 184u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_edit_smart_art_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_edit_smart_art_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_av_media_t> {
    static constexpr size_t min_size = 176u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_av_media_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_av_media_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_manage_slide_notes_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_manage_slide_notes_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_manage_slide_notes_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_set_transition_t> {
    static constexpr size_t min_size = 96u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_set_transition_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_set_transition_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_add_animation_t> {
    static constexpr size_t min_size = 112u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_add_animation_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_add_animation_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_manage_comments_t> {
    static constexpr size_t min_size = 152u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_manage_comments_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_manage_comments_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_inspect_animations_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_animations_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_inspect_animations_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_remove_animation_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_remove_animation_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_remove_animation_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_open_flat_opc_t> {
    static constexpr size_t min_size = 48u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_open_flat_opc_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_open_flat_opc_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_save_flat_opc_t> {
    static constexpr size_t min_size = 24u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_save_flat_opc_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_save_flat_opc_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_replace_textbox_text_t> {
    static constexpr size_t min_size = 80u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_replace_textbox_text_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_replace_textbox_text_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_add_document_task_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_add_document_task_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_add_document_task_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_update_document_task_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_update_document_task_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_update_document_task_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_insert_drawing_tree_t> {
    static constexpr size_t min_size = 56u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_insert_drawing_tree_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_insert_drawing_tree_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_format_drawing_t> {
    static constexpr size_t min_size = 128u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_format_drawing_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_format_drawing_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_inspect_omml_t> {
    static constexpr size_t min_size = 40u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_omml_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_inspect_omml_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_word_read_story_t> {
    static constexpr size_t min_size = 72u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_word_read_story_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_word_read_story_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_deck_read_slide_t> {
    static constexpr size_t min_size = 32u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_deck_read_slide_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_deck_read_slide_t& v, ox::Cancel cancel = {}) noexcept;
template<> struct AbiMeta<openxml_cmd_package_patch_intent_t> {
    static constexpr size_t min_size = 64u;
    static constexpr size_t bitmap_words = 2u;
};
[[maybe_unused]] static int check(const openxml_cmd_package_patch_intent_t& v, uint32_t caller_size, ox::Cancel cancel = {}) noexcept;
[[maybe_unused]] static int check(const openxml_cmd_package_patch_intent_t& v, ox::Cancel cancel = {}) noexcept;
template<class T>
[[maybe_unused]] static int copy_and_check_extensible(const T* src, uint32_t buffer_bytes, T& out, ox::Cancel cancel = {}) noexcept {
    if (!aligned(src)) return OPENXML_ERR_INVALID_ARGUMENT;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(src);
    if (buffer_bytes < AbiMeta<T>::min_size || AbiMeta<T>::min_size > UINTPTR_MAX - addr)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    const uint32_t caller_size = src->hdr.struct_size;
    if (caller_size < AbiMeta<T>::min_size || caller_size > buffer_bytes ||
        caller_size > UINTPTR_MAX - addr || src->hdr.flags || src->hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    out = {};
    std::memcpy(&out, src, std::min<size_t>(caller_size, sizeof(T)));
    out.hdr.struct_size = sizeof(T);
    return check(out, caller_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_operation_info_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.op_key, cancel)) return e;
    if (int e = check(v.partition, cancel)) return e;
    if (int e = check(v.legacy_name, cancel)) return e;
    if (int e = check(v.wire_name, cancel)) return e;
    if (int e = check(v.request_type, cancel)) return e;
    if (v.payload_class >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_bounds_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_bounds_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_bounds_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.width_emu < 1 || v.width_emu > 9223372036854775807) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.height_emu < 1 || v.height_emu > 9223372036854775807) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_value_node_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (!std::isfinite(v.number_value)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.kind >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_value_tree_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_value_tree_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_value_tree_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.nodes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_value_node_t>(v.nodes, cancel)) return e;
    if (int e = check(v.utf8_pool, cancel)) return e;
    return check_pool(v, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_result_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_result_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_result_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.nodes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_value_node_t>(v.nodes, cancel)) return e;
    if (int e = check(v.utf8_pool, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_publish_key_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.principal_id, cancel)) return e;
    if (int e = check(v.client_idempotency_key, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_publish_receipt_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.outcome >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_validation_report_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_validation_issue_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.code >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_borrow_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_view_pins_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_change_set_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.scope >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_part_change_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.uri, cancel)) return e;
    if (v.kind >= 10) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_error_detail_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (int e = check(v.path, cancel)) return e;
    if (v.phase >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_durable_uid_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.scheme >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_env_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_env_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_env_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_flight_recorder_hook) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_flight_recorder_context) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_open_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_open_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_open_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.session >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_password_provider) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_password_context) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_doc_info_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_doc_info_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_doc_info_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 36u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 42u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.session >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.document_uid, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_writer_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_writer_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_writer_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.flags_reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_writer_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_writer_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_stream_writer_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 36u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.string_mode >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.compression_level < -1 || v.compression_level > 9) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.shared_column_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.temp_dir, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.max_cells_per_row < 1 || v.max_cells_per_row > 16384) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_reader_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_reader_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_stream_reader_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.temp_dir, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.max_cells_per_row < 1 || v.max_cells_per_row > 16384) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.max_rows < 1 || v.max_rows > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_reader_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_reader_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_slide_reader_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.include_notes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_stream_shape_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    if (v.kind >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_stream_page_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_stream_page_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_slide_stream_page_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.notes, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check_slice<openxml_slide_stream_shape_t>(v.shapes, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check_slice<openxml_str_t>(v.paragraphs, cancel)) return e;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_reader_stats_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_slide_reader_stats_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_slide_reader_stats_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_reader_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_reader_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_story_reader_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_paragraph_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_paragraph_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_story_paragraph_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.paragraph_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.record_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_reader_stats_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_story_reader_stats_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_story_reader_stats_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_cell_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (!std::isfinite(v.number_value)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.kind >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.error_code >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_row_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_row_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_stream_row_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<openxml_sheet_stream_cell_t>(v.cells, cancel)) return e;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_stats_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_stream_stats_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_stream_stats_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 85u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad2) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_query_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_query_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_render_query_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.max_rows < 1 || v.max_rows > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.start_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.max_cols < 1 || v.max_cols > 16384) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_row_metric_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_col_metric_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_merge_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_layout_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_layout_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_render_layout_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.sheet_name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_name, cancel)) return e;
    if (!v.sheet_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_uri, cancel)) return e;
    if (!v.rows.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_row_metric_t>(v.rows, cancel)) return e;
    if (!v.cols.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_col_metric_t>(v.cols, cancel)) return e;
    if (!v.merges.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_merge_range_t>(v.merges, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_theme_color_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_style_entry_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.font_name, cancel)) return e;
    if (int e = check(v.num_fmt_code, cancel)) return e;
    if (v.source_layer >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.horizontal >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.vertical >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_styles_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_styles_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_render_styles_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.theme_name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_name, cancel)) return e;
    if (!v.theme_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (!v.theme_colors.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_theme_color_t>(v.theme_colors, cancel)) return e;
    if (!v.styles.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_style_entry_t>(v.styles, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_cell_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (int e = check(v.formula, cancel)) return e;
    if (!std::isfinite(v.number_value)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.kind >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.error_code >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_resource_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.rel_id, cancel)) return e;
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.content_type, cancel)) return e;
    if (int e = check(v.anchor_ref, cancel)) return e;
    if (int e = check(v.title, cancel)) return e;
    if (v.kind >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_values_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_render_values_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_render_values_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.sheet_name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_name, cancel)) return e;
    if (!v.sheet_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_uri, cancel)) return e;
    if (!v.cells.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_cell_t>(v.cells, cancel)) return e;
    if (!v.resources.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_sheet_render_resource_t>(v.resources, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_query_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_query_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_deck_render_query_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 45u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 46u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 47u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_theme_color_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_theme_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.theme_uri, cancel)) return e;
    if (int e = check(v.theme_name, cancel)) return e;
    if (int e = check(v.major_latin_font, cancel)) return e;
    if (int e = check(v.major_ea_font, cancel)) return e;
    if (int e = check(v.minor_latin_font, cancel)) return e;
    if (int e = check(v.minor_ea_font, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_master_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.master_uri, cancel)) return e;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_layout_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.layout_uri, cancel)) return e;
    if (int e = check(v.master_uri, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (int e = check(v.type_name, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_slide_summary_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.slide_uri, cancel)) return e;
    if (int e = check(v.layout_uri, cancel)) return e;
    if (int e = check(v.master_uri, cancel)) return e;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_presentation_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_presentation_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_deck_render_presentation_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.themes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_theme_t>(v.themes, cancel)) return e;
    if (!v.theme_colors.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_theme_color_t>(v.theme_colors, cancel)) return e;
    if (!v.masters.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_master_t>(v.masters, cancel)) return e;
    if (!v.layouts.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_layout_t>(v.layouts, cancel)) return e;
    if (!v.slides.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_slide_summary_t>(v.slides, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_shape_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    if (int e = check(v.preset_geom, cancel)) return e;
    if (int e = check(v.placeholder_type, cancel)) return e;
    if (v.kind >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.fill_source_layer >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_paragraph_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.bullet_char, cancel)) return e;
    if (int e = check(v.align, cancel)) return e;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_run_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (int e = check(v.font_name, cancel)) return e;
    if (v.color_source_layer >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_table_cell_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.chart_uri, cancel)) return e;
    if (int e = check(v.chart_type, cancel)) return e;
    if (int e = check(v.title, cancel)) return e;
    if (int e = check(v.legend, cancel)) return e;
    if (int e = check(v.value_axis_format, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_chart_series_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_resource_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.rel_id, cancel)) return e;
    if (int e = check(v.svg_part_uri, cancel)) return e;
    if (v.kind >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_slide_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_deck_render_slide_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_deck_render_slide_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_uri, cancel)) return e;
    if (!v.layout_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.layout_uri, cancel)) return e;
    if (!v.master_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.master_uri, cancel)) return e;
    if (!v.theme_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (!v.name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (!v.notes.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.notes, cancel)) return e;
    if (!v.bg_image_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.bg_image_uri, cancel)) return e;
    if (!v.shapes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_shape_t>(v.shapes, cancel)) return e;
    if (!v.paragraphs.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_paragraph_t>(v.paragraphs, cancel)) return e;
    if (!v.runs.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_run_t>(v.runs, cancel)) return e;
    if (!v.tables.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_table_t>(v.tables, cancel)) return e;
    if (!v.table_cells.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_table_cell_t>(v.table_cells, cancel)) return e;
    if (!v.charts.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_chart_t>(v.charts, cancel)) return e;
    if (!v.chart_series.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_chart_series_t>(v.chart_series, cancel)) return e;
    if (!v.chart_categories.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_str_t>(v.chart_categories, cancel)) return e;
    if (!v.chart_values.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<double>(v.chart_values, cancel)) return e;
    if (!v.resources.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_deck_render_resource_t>(v.resources, cancel)) return e;
    if (v.bg_source_layer >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_query_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_query_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_query_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 59u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.story_scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_theme_color_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_style_entry_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.style_id, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (int e = check(v.based_on, cancel)) return e;
    if (int e = check(v.next_style, cancel)) return e;
    if (int e = check(v.source_style_id, cancel)) return e;
    if (int e = check(v.font_family, cancel)) return e;
    if (int e = check(v.east_asia_font, cancel)) return e;
    if (v.kind >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.source_layer >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.alignment >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.caps >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.small_caps >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.vanish >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_styles_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_styles_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_styles_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.theme_name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_name, cancel)) return e;
    if (!v.theme_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (!v.major_latin_font.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.major_latin_font, cancel)) return e;
    if (!v.major_ea_font.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.major_ea_font, cancel)) return e;
    if (!v.minor_latin_font.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.minor_latin_font, cancel)) return e;
    if (!v.minor_ea_font.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.minor_ea_font, cancel)) return e;
    if (!v.default_font_family.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.default_font_family, cancel)) return e;
    if (!v.default_east_asia_font.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.default_east_asia_font, cancel)) return e;
    if (!v.theme_colors.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_theme_color_t>(v.theme_colors, cancel)) return e;
    if (!v.styles.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_style_entry_t>(v.styles, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_numbering_level_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.num_fmt, cancel)) return e;
    if (int e = check(v.lvl_text, cancel)) return e;
    if (int e = check(v.font_family, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_numbering_def_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_numbering_item_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.block_id, cancel)) return e;
    if (int e = check(v.style_id, cancel)) return e;
    if (int e = check(v.rendered_label, cancel)) return e;
    if (int e = check(v.num_fmt, cancel)) return e;
    if (int e = check(v.lvl_text, cancel)) return e;
    if (v.source_layer >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_numbering_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_numbering_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_numbering_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.definitions.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_numbering_def_t>(v.definitions, cancel)) return e;
    if (!v.levels.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_numbering_level_t>(v.levels, cancel)) return e;
    if (!v.items.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_numbering_item_t>(v.items, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_header_footer_ref_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.rel_id, cancel)) return e;
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.text, cancel)) return e;
    if (v.slot >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_section_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.break_type, cancel)) return e;
    if (int e = check(v.v_align, cancel)) return e;
    if (int e = check(v.doc_grid_type, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_layout_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_layout_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_layout_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.theme_name.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_name, cancel)) return e;
    if (!v.theme_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.theme_uri, cancel)) return e;
    if (!v.sections.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_section_t>(v.sections, cancel)) return e;
    if (!v.header_footer_refs.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_header_footer_ref_t>(v.header_footer_refs, cancel)) return e;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.block_id, cancel)) return e;
    if (int e = check(v.tbl_style, cancel)) return e;
    if (v.alignment >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_table_row_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.height_rule, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_table_cell_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (int e = check(v.v_align, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_tables_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_tables_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_tables_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.tables.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_table_t>(v.tables, cancel)) return e;
    if (!v.grid_col_widths_emu.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<int64_t>(v.grid_col_widths_emu, cancel)) return e;
    if (!v.rows.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_table_row_t>(v.rows, cancel)) return e;
    if (!v.cells.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_table_cell_t>(v.cells, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_paragraph_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.block_id, cancel)) return e;
    if (int e = check(v.style_id, cancel)) return e;
    if (int e = check(v.rendered_list_label, cancel)) return e;
    if (int e = check(v.plain_text, cancel)) return e;
    if (v.story_scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.alignment >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_run_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text, cancel)) return e;
    if (int e = check(v.r_style_id, cancel)) return e;
    if (int e = check(v.source_style_id, cancel)) return e;
    if (int e = check(v.font_family, cancel)) return e;
    if (int e = check(v.east_asia_font, cancel)) return e;
    if (int e = check(v.underline, cancel)) return e;
    if (int e = check(v.highlight, cancel)) return e;
    if (int e = check(v.hyperlink_url, cancel)) return e;
    if (int e = check(v.hyperlink_anchor, cancel)) return e;
    if (v.source_layer >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.caps >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.small_caps >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.vanish >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_text_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_text_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_text_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.part_uri.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.part_uri, cancel)) return e;
    if (!v.paragraphs.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_paragraph_t>(v.paragraphs, cancel)) return e;
    if (!v.runs.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_run_t>(v.runs, cancel)) return e;
    if (v.story_scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_pad1) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_field_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.field_id, cancel)) return e;
    if (int e = check(v.block_id, cancel)) return e;
    if (int e = check(v.field_type, cancel)) return e;
    if (int e = check(v.instruction, cancel)) return e;
    if (int e = check(v.cached_text, cancel)) return e;
    if (int e = check(v.target_bookmark, cancel)) return e;
    if (v.story_scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_fields_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_fields_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_fields_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.fields.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_field_t>(v.fields, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_bookmark_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.id, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (int e = check(v.scope, cancel)) return e;
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.start_block_id, cancel)) return e;
    if (int e = check(v.end_block_id, cancel)) return e;
    if (int e = check(v.text, cancel)) return e;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_bookmarks_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_bookmarks_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_bookmarks_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.bookmarks.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_bookmark_t>(v.bookmarks, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_media_item_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.part_uri, cancel)) return e;
    if (int e = check(v.svg_part_uri, cancel)) return e;
    if (int e = check(v.rel_id, cancel)) return e;
    if (int e = check(v.owner_part_uri, cancel)) return e;
    if (int e = check(v.name, cancel)) return e;
    if (int e = check(v.alt_text, cancel)) return e;
    if (int e = check(v.content_type, cancel)) return e;
    if (int e = check(v.wrap_mode, cancel)) return e;
    if (v.kind >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.story_scope >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.reserved_pad0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_media_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_word_render_media_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_word_render_media_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.items.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_word_render_media_item_t>(v.items, cancel)) return e;
    if (v.reserved_tail) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_edit_receipt_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_matrix_write_receipt_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_matrix_write_receipt_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_matrix_write_receipt_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_resolved_run_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_resolved_run_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_resolved_run_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 93u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 94u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 97u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 98u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.style_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.font_family, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.source_style_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.cycle_detected >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.chain_truncated >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_omml_node_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (v.kind >= 13) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.role >= 10) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_omml_props_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_omml_props_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_omml_props_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 34u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 36u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 37u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 38u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 39u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.frac_type >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.delim_grow >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.rad_hide_deg >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.script_style >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_omml_tree_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_omml_tree_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_omml_tree_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 77u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.nodes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_omml_node_t>(v.nodes, cancel)) return e;
    if (int e = check(v.utf8_pool, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<openxml_omml_props_t>(v.props_pool, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.display_mode >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return check_pool(v, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cell_value_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (int e = check(v.text_or_formula, cancel)) return e;
    if (v.kind >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.error_code >= 8) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.apply_style_xf >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_session_options_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_session_options_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_session_options_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.host_revision_token, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.target_part_uri, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_event_callback) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_event_context) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.host_kind >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_host_fence_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_host_fence_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_host_fence_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.canonical_range_sha256.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.canonical_range_sha256, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.host_revision_token, cancel)) return e;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_session_info_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_session_info_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_session_info_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 69u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 70u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.attach_mode >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.host_kind >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.doc_session >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved_flags) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_live_patch_info_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_live_patch_info_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_live_patch_info_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.patch_kind >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.change_scope >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_insert_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 90u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 91u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<int64_t>(v.col_widths_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.initial_cell_texts, cancel)) return e;
    }
    if (v.col_count < 1 || v.col_count > 63) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.copy_adjacent_style >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.adjust_table_grid >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.merge_conflict_policy >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (((v.present_bits[0] & 1) && v.col_widths_emu.len != v.col_count) ||
        ((v.present_bits[0] & 2) && v.initial_cell_texts.len != v.col_count)) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_omml_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_omml_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_insert_omml_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.anchor_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.anchor_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_tree) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_omml_tree_t nested_tree{};
    if (int e = copy_and_check_extensible(v.tree, UINT32_MAX, nested_tree, cancel)) return e;
    if (v.insert_position >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_matrix_write_req_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_sheet_matrix_write_req_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_sheet_matrix_write_req_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 74u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 75u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.row_count || !v.col_count ||
        v.row_count > 1048576u || v.col_count > 16384u ||
        v.start_row0 > 1048576u - v.row_count || v.start_col0 > 16384u - v.col_count ||
        uint64_t(v.row_count) * v.col_count != v.cells.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_locator, cancel)) return e;
    if (!v.cells.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_cell_value_t>(v.cells, cancel)) return e;
    if (v.exec_mode >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.calc_trigger >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.preserve_existing_style >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.clear_spill_blockers >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 42u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.target_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.target_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.include_chain >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.resolve_theme_rgba >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_get_core_properties_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_get_core_properties_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_get_core_properties_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_set_core_properties_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_set_core_properties_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_set_core_properties_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.subject, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.creator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.keywords, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.description, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.category, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.revision, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_remove_personal_info_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_remove_personal_info_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_remove_personal_info_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.anonymized_author, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_remove_comments_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_remove_comments_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_remove_comments_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_copy_package_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_copy_package_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_copy_package_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 42u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 2)) && v.output_memory == OPENXML_TRIBOOL_YES) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.overwrite >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.output_memory >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_validate_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_validate_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_validate_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 45u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.scope, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.fail_on_error >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_scan_placeholders_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_scan_placeholders_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_scan_placeholders_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.open_delimiter.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.open_delimiter, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.close_delimiter.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.close_delimiter, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_list_parts_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_list_parts_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_list_parts_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.prefix, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.content_type_contains, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_read_part_xml_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_read_part_xml_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_read_part_xml_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.part_uri.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.part_uri, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_write_part_xml_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_write_part_xml_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_write_part_xml_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 74u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.part_uri.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.part_uri, cancel)) return e;
    if (!v.xml.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.xml, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.expected_sha256, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.allow_opc_metadata >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.validate >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_add_image_resource_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_add_image_resource_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_add_image_resource_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.mime_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.name, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_paragraph_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_paragraph_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_paragraph_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 121u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraph_format) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraph_format{};
        if (int e = copy_and_check_extensible(v.paragraph_format, UINT32_MAX, nested_paragraph_format, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraph_format.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.track_revisions >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_heading_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_heading_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_heading_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 4))) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_set_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 113u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && ((v.present_bits[0] & (UINT64_C(1) << 2)) || (v.present_bits[0] & (UINT64_C(1) << 3)) || (v.present_bits[0] & (UINT64_C(1) << 4)))) return OPENXML_ERR_INVALID_ARGUMENT;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && ((v.present_bits[0] & (UINT64_C(1) << 3)) || (v.present_bits[0] & (UINT64_C(1) << 4)))) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.block_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.block_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_prepend_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_prepend_runs{};
        if (int e = copy_and_check_extensible(v.prepend_runs, UINT32_MAX, nested_prepend_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_prepend_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_append_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_append_runs{};
        if (int e = copy_and_check_extensible(v.append_runs, UINT32_MAX, nested_append_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_append_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.track_revisions >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_replace_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 116u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 121u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 122u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 123u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 3))) + !!((v.present_bits[0] & (UINT64_C(1) << 0))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_occurrence) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_occurrence{};
        if (int e = copy_and_check_extensible(v.text_occurrence, UINT32_MAX, nested_text_occurrence, cancel)) return e;
        if (item<openxml_value_node_t>(nested_text_occurrence.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (!v.old.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.old, cancel)) return e;
    }
    if (!v.replacement.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.replacement, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.interpret_escapes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.track_revisions >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_format_text_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_format_text_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_format_text_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(8388607)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 200u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 204u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 208u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 212u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 216u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 220u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 221u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 222u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 223u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 19)) && caller_size < 224u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 20)) && caller_size < 225u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 21)) && caller_size < 226u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 22)) && caller_size < 227u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_occurrence) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_occurrence{};
        if (int e = copy_and_check_extensible(v.text_occurrence, UINT32_MAX, nested_text_occurrence, cancel)) return e;
        if (item<openxml_value_node_t>(nested_text_occurrence.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_format) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_format{};
    if (int e = copy_and_check_extensible(v.format, UINT32_MAX, nested_format, cancel)) return e;
    if (item<openxml_value_node_t>(nested_format.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraph_format) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraph_format{};
        if (int e = copy_and_check_extensible(v.paragraph_format, UINT32_MAX, nested_paragraph_format, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraph_format.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.underline, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.highlight, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (int e = check(v.borders, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 16)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 17)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 18)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 19)) {
        if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 20)) {
        if (v.hidden >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 21)) {
        if (v.page_break_before >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 22)) {
        if (v.suppress_numbering >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_apply_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_apply_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_apply_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.block_ids, cancel)) return e;
    }
    if (!v.style.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.style, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.clear_direct_formatting >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_list_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_list_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_list_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_items) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_items{};
    if (int e = copy_and_check_extensible(v.items, UINT32_MAX, nested_items, cancel)) return e;
    if (item<openxml_value_node_t>(nested_items.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.number_format, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_markdown_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_markdown_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_markdown_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.markdown.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.markdown, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_style_map) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_style_map{};
        if (int e = copy_and_check_extensible(v.style_map, UINT32_MAX, nested_style_map, cancel)) return e;
        if (item<openxml_value_node_t>(nested_style_map.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 65u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 66u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.story, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.include_inline_tokens >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_hyperlinks_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_hyperlinks_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_manage_hyperlinks_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 105u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.url, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (!v.new_anchor.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.new_anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.action >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_block_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_block_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_delete_block_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 81u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.block_ids, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_range) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_range{};
        if (int e = copy_and_check_extensible(v.range, UINT32_MAX, nested_range, cancel)) return e;
        if (item<openxml_value_node_t>(nested_range.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.track_revisions >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_move_block_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_move_block_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_move_block_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.block_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.block_id, cancel)) return e;
    if (!v.anchor.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.anchor, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_split_paragraph_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_split_paragraph_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_split_paragraph_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.block_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.block_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.bookmark_split_policy, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.second_style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_second_paragraph_format) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_second_paragraph_format{};
        if (int e = copy_and_check_extensible(v.second_paragraph_format, UINT32_MAX, nested_second_paragraph_format, cancel)) return e;
        if (item<openxml_value_node_t>(nested_second_paragraph_format.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_second_prepend_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_second_prepend_runs{};
        if (int e = copy_and_check_extensible(v.second_prepend_runs, UINT32_MAX, nested_second_prepend_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_second_prepend_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_list_bookmarks_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_list_bookmarks_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_list_bookmarks_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.scope, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_bookmark_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_bookmark_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_replace_bookmark_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 59u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 61u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 62u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 63u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (!v.text.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.text, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.preserve_first_run_formatting >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.allow_internal_bookmarks >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.allow_inside_field >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.allow_column_range >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.allow_duplicate_name >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.keep_text >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.update_references >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (!v.new_name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.new_name, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_custom_property_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_custom_property_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_set_custom_property_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 49u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_value) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_value{};
        if (int e = copy_and_check_extensible(v.value, UINT32_MAX, nested_value, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_merge_documents_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_merge_documents_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_merge_documents_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.source_data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.source_data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.source_path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.source_path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.insert_page_break >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_header_footer_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_header_footer_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_set_header_footer_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 61u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 62u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 4))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_header) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_header{};
        if (int e = copy_and_check_extensible(v.header, UINT32_MAX, nested_header, cancel)) return e;
        if (nested_header.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(nested_header.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_footer) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_footer{};
        if (int e = copy_and_check_extensible(v.footer, UINT32_MAX, nested_footer, cancel)) return e;
        if (nested_footer.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(nested_footer.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.different_first_page >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.clear_existing >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_configure_section_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_configure_section_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_configure_section_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 105u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.break_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.page_size, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.orientation, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_margins) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_margins{};
        if (int e = copy_and_check_extensible(v.margins, UINT32_MAX, nested_margins, cancel)) return e;
        if (item<openxml_value_node_t>(nested_margins.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_page_borders) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_page_borders{};
        if (int e = copy_and_check_extensible(v.page_borders, UINT32_MAX, nested_page_borders, cancel)) return e;
        if (item<openxml_value_node_t>(nested_page_borders.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.action >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_page_break_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_page_break_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_page_break_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_watermark_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_watermark_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_watermark_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 105u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 106u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.opacity_pct100k < 0 || v.opacity_pct100k > 100000) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.diagonal >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.washout >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_layout_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_layout_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_layout_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 29u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 30u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.include_headers_footers >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.include_theme >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_define_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_define_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_define_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(8589934591)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 200u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 208u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 216u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 232u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 248u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 264u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 268u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 272u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 276u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 280u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 19)) && caller_size < 284u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 20)) && caller_size < 288u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 21)) && caller_size < 292u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 22)) && caller_size < 296u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 23)) && caller_size < 300u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 24)) && caller_size < 304u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 25)) && caller_size < 308u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 26)) && caller_size < 309u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 27)) && caller_size < 310u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 28)) && caller_size < 311u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 29)) && caller_size < 312u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 30)) && caller_size < 313u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 31)) && caller_size < 314u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 32)) && caller_size < 315u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (!v.style_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.style_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.based_on, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.next_style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (!std::isfinite(v.line_spacing)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.line_spacing_rule, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_tab_stops) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_tab_stops{};
        if (int e = copy_and_check_extensible(v.tab_stops, UINT32_MAX, nested_tab_stops, cancel)) return e;
        if (item<openxml_value_node_t>(nested_tab_stops.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraph_format) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraph_format{};
        if (int e = copy_and_check_extensible(v.paragraph_format, UINT32_MAX, nested_paragraph_format, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraph_format.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (int e = check(v.borders, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (int e = check(v.fill, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 26)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 27)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 28)) {
        if (v.keep_next >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 29)) {
        if (v.keep_lines >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 30)) {
        if (v.widow_control >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 31)) {
        if (v.page_break_before >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 32)) {
        if (v.suppress_numbering >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_numbering_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_numbering_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_numbering_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 49u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 50u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.include_definitions >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.include_paragraphs >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_paragraph_numbering_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_paragraph_numbering_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_set_paragraph_numbering_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 84u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 85u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.block_ids, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.suppress_numbering >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_list_fields_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_list_fields_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_list_fields_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.field_type, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_move_field_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_move_field_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_move_field_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.field_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.field_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.anchor_text, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_field_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_field_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_update_field_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 121u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.field_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.field_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.target_bookmark, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.switches, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.instruction, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.cached_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.extract_trailing_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.evaluate >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_validate_references_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_validate_references_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_validate_references_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 25u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.check_stale_labels >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_toc_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_toc_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_toc_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 124u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 129u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 130u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 131u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.title_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.title_style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.before, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.after, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.hyperlinks >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.show_page_numbers >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.update_fields_on_open >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_footnote_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_footnote_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_footnote_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (!v.body_text.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.body_text, cancel)) return e;
    if (!v.text.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.text, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_caption_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_caption_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_caption_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 93u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 2))) + !!((v.present_bits[0] & (UINT64_C(1) << 0))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.kind.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.description, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.cross_ref_target.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.cross_ref_target, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.cross_ref_prefix, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.chapter_numbered >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    const bool ref = (v.present_bits[0] & (UINT64_C(1) << 2));
    if (ref == !!(v.present_bits[0] & (UINT64_C(1) << 0)) || ref == !!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_notes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_notes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_notes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 45u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.include_separators >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_notes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_notes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_manage_notes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 93u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.body_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.block_id, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 5))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.action >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(65535)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 180u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 188u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 192u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 193u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 194u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data{};
        if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check_slice<int64_t>(v.col_widths_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check_slice<int64_t>(v.row_heights_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.row_height_rule, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.borders, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (v.header_row >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        if (v.repeat_header >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.table_id, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_table_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_table_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_update_table_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_cells) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_cells{};
    if (int e = copy_and_check_extensible(v.cells, UINT32_MAX, nested_cells, cancel)) return e;
    if (item<openxml_value_node_t>(nested_cells.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<int64_t>(v.row_heights_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.row_height_rule, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_table_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_table_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_insert_table_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_values{};
        if (int e = copy_and_check_extensible(v.values, UINT32_MAX, nested_values, cancel)) return e;
        if (item<openxml_value_node_t>(nested_values.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.row_height_rule, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_table_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_table_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_delete_table_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_rows) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_rows{};
        if (int e = copy_and_check_extensible(v.rows, UINT32_MAX, nested_rows, cancel)) return e;
        if (item<openxml_value_node_t>(nested_rows.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_table_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_delete_table_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_delete_table_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_merge_table_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_merge_table_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_merge_table_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.start_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 2))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.end_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 3))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.end_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.discard_content >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.allow_overwrite_existing_merge >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_split_table_cell_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_split_table_cell_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_split_table_cell_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.table_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.table_id, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.target_rows < 1 || v.target_rows > 64) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.target_cols < 1 || v.target_cols > 63) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.distribute_content >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_comment_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_comment_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_comment_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 140u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 145u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.block_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.block_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.quote, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.expected_content_hash, cancel)) return e;
    }
    if (!v.text.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.text, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.initials, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.timestamp_utc, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.allow_overlap >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_comments_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_comments_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_manage_comments_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 105u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 106u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.comment_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.initials, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.timestamp_utc, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 5))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.action >= 6) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.done >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_track_revisions_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_set_track_revisions_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_set_track_revisions_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.enabled) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.enabled >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_revisions_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_revisions_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_manage_revisions_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.revision_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.revision_ids, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 2))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.action >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_protect_document_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_protect_document_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_protect_document_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 42u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.enforce >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.allow_formatting >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_fill_content_control_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_fill_content_control_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_fill_content_control_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.tag.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.tag, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.alias.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.alias, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_value) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_value{};
    if (int e = copy_and_check_extensible(v.value, UINT32_MAX, nested_value, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_content_control_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_content_control_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_content_control_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.tag.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.tag, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.alias.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.alias, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_items) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_items{};
        if (int e = copy_and_check_extensible(v.items, UINT32_MAX, nested_items, cancel)) return e;
        if (item<openxml_value_node_t>(nested_items.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_fill_template_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_fill_template_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_fill_template_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data{};
        if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_tables) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_tables{};
        if (int e = copy_and_check_extensible(v.tables, UINT32_MAX, nested_tables, cancel)) return e;
        if (item<openxml_value_node_t>(nested_tables.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.open_delimiter, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.close_delimiter, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_mail_merge_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_mail_merge_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_mail_merge_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_data{};
    if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
    if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_regions) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_regions{};
        if (int e = copy_and_check_extensible(v.regions, UINT32_MAX, nested_regions, cancel)) return e;
        if (item<openxml_value_node_t>(nested_regions.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.empty_region, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.unmatched_field, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_custom_xml_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_manage_custom_xml_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_manage_custom_xml_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.xml.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.xml, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    const int inputs = !!(v.present_bits[0] & (UINT64_C(1) << 0)) + !!(v.present_bits[0] & (UINT64_C(1) << 1));
    const bool list = (v.present_bits[0] & (UINT64_C(1) << 2)) && v.action == OPENXML_WORD_ACTION_MANAGE_CUSTOM_XML_LIST;
    if (inputs != (list ? 0 : 1)) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_image_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_image_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_image_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 148u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 153u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.source_resource.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_resource, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.fallback_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.svg_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.wrap_mode, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.floating >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_extract_images_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_extract_images_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_extract_images_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.image_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_drawing_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_drawing_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_drawing_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(524287)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 200u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 216u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 232u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 236u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 240u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 241u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 242u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraphs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraphs{};
        if (int e = copy_and_check_extensible(v.paragraphs, UINT32_MAX, nested_paragraphs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraphs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.preset, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.fill, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.borders, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_insets) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_insets{};
        if (int e = copy_and_check_extensible(v.insets, UINT32_MAX, nested_insets, cancel)) return e;
        if (item<openxml_value_node_t>(nested_insets.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (int e = check(v.anchor, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 17)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 18)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_chart_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_chart_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.chart_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (!v.categories.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_str_t>(v.categories, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_series{};
    if (int e = copy_and_check_extensible(v.series, UINT32_MAX, nested_series, cancel)) return e;
    if (item<openxml_value_node_t>(nested_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_equation_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_equation_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_equation_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.omml_xml.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.omml_xml, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_ole_object_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_ole_object_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_ole_object_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(127)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.file_name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.extension, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.content_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.label_text, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_rename_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_rename_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_rename_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_locator, cancel)) return e;
    if (!v.new_name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.new_name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_delete_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.sheet_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_sheet_properties_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_sheet_properties_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_sheet_properties_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.visibility, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_workbook_view_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_workbook_view_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_workbook_view_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.active_sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.active_sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.calc_mode, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.full_calc_on_load >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_move_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_move_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_move_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_copy_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_copy_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_copy_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && ((v.present_bits[0] & (UINT64_C(1) << 3)))) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.source_sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.source_sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.source_data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.source_data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (!v.source_path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.source_path, cancel)) return e;
    }
    if (!v.new_name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.new_name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_append_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_append_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_append_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_values{};
    if (int e = copy_and_check_extensible(v.values, UINT32_MAX, nested_values, cancel)) return e;
    if (item<openxml_value_node_t>(nested_values.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.start_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_clear_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_clear_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_clear_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.scope, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_unmerge_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_unmerge_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_unmerge_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_merge_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_merge_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_merge_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_copy_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_copy_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_copy_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 74u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 75u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.source.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source, cancel)) return e;
    if (!v.destination.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.destination, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.copy_values >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.copy_formulas >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.copy_formats >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.adjust_formulas >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_move_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_move_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_move_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.source.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source, cancel)) return e;
    if (!v.destination.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.destination, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_hyperlink_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_hyperlink_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_hyperlink_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.cell.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.cell, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.url, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.target_sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.target_sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.target_ref, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.display_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.tooltip, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_read_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_read_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_read_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 74u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 75u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.resolve, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.calculated >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.include_style_id >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.include_styles >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_fill_template_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_fill_template_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_fill_template_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data{};
        if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_tables) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_tables{};
        if (int e = copy_and_check_extensible(v.tables, UINT32_MAX, nested_tables, cancel)) return e;
        if (item<openxml_value_node_t>(nested_tables.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_replace_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_replace_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_replace_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 93u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 94u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.old.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.old, cancel)) return e;
    if (!v.replacement.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.replacement, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.match_entire_cell >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_stream_write_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_stream_write_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_stream_write_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.path, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.string_storage, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_styles) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_styles{};
        if (int e = copy_and_check_extensible(v.styles, UINT32_MAX, nested_styles, cancel)) return e;
        if (item<openxml_value_node_t>(nested_styles.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_sheets) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_sheets{};
    if (int e = copy_and_check_extensible(v.sheets, UINT32_MAX, nested_sheets, cancel)) return e;
    if (item<openxml_value_node_t>(nested_sheets.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.overwrite >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_stream_read_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_stream_read_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_stream_read_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 105u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 106u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.path, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.include_empty >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_formula_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_formula_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_formula_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 137u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 138u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.cell, cancel)) return e;
    }
    if (!v.formula.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.formula, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_cached_value) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_cached_value{};
        if (int e = copy_and_check_extensible(v.cached_value, UINT32_MAX, nested_cached_value, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.formula_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.spill_range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_cached_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_cached_values{};
        if (int e = copy_and_check_extensible(v.cached_values, UINT32_MAX, nested_cached_values, cancel)) return e;
        if (item<openxml_value_node_t>(nested_cached_values.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.array >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.dynamic_array >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_fill_formula_down_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_fill_formula_down_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_fill_formula_down_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.source.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.until_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_calculate_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_calculate_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_calculate_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_cells) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_cells{};
        if (int e = copy_and_check_extensible(v.cells, UINT32_MAX, nested_cells, cancel)) return e;
        if (item<openxml_value_node_t>(nested_cells.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_defined_names_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_defined_names_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_manage_defined_names_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 74u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.formula, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.sheet_scope, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.hidden >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_formula_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_formula_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_formula_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.cell.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.cell, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.formula, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.action >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_insert_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_insert_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_insert_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.copy_format_from, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 2))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.count > 1048576u - v.index_row0) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_delete_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (((v.present_bits[0] & (UINT64_C(1) << 2)) ? v.count : 1) > 1048576u - v.index_row0) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_row_col_state_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_row_col_state_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_row_col_state_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 69u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 70u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 71u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.axis.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.axis, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.hidden >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.collapsed >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.summary_below >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.summary_right >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_insert_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_insert_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_insert_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_delete_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_delete_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_dimensions_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_dimensions_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_dimensions_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<int64_t>(v.row_heights_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check_slice<int64_t>(v.column_widths_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_auto_fit_columns) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_auto_fit_columns{};
        if (int e = copy_and_check_extensible(v.auto_fit_columns, UINT32_MAX, nested_auto_fit_columns, cancel)) return e;
        if (item<openxml_value_node_t>(nested_auto_fit_columns.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_freeze_panes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_freeze_panes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_freeze_panes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_layout_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_layout_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_layout_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<uint32_t>(v.row_range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check_slice<uint32_t>(v.col_range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.include_print >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 97u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 98u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 99u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 101u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_totals_row) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_totals_row{};
        if (int e = copy_and_check_extensible(v.totals_row, UINT32_MAX, nested_totals_row, cancel)) return e;
        if (item<openxml_value_node_t>(nested_totals_row.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.has_header >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.show_row_stripes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.show_column_stripes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.show_first_column >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.show_last_column >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_resize_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_resize_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_resize_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_rename_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_rename_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_rename_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (!v.new_name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.new_name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.new_display_name, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_bind_table_data_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_bind_table_data_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_bind_table_data_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 81u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.headers, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_rows) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_rows{};
    if (int e = copy_and_check_extensible(v.rows, UINT32_MAX, nested_rows, cancel)) return e;
    if (item<openxml_value_node_t>(nested_rows.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.auto_resize >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_read_table_data_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_read_table_data_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_read_table_data_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 65u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_style) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_style{};
    if (int e = copy_and_check_extensible(v.style, UINT32_MAX, nested_style, cancel)) return e;
    if (item<openxml_value_node_t>(nested_style.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.clear_existing >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_number_format_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_number_format_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_number_format_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (!v.format_code.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.format_code, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_styles_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_styles_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_styles_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 90u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.scope, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.resolve, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.used_only >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.sparse >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_autofilter_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_set_autofilter_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_set_autofilter_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_filter_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_filter_values{};
        if (int e = copy_and_check_extensible(v.filter_values, UINT32_MAX, nested_filter_values, cancel)) return e;
        if (item<openxml_value_node_t>(nested_filter_values.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_custom_rule) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_custom_rule{};
        if (int e = copy_and_check_extensible(v.custom_rule, UINT32_MAX, nested_custom_rule, cancel)) return e;
        if (item<openxml_value_node_t>(nested_custom_rule.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.clear >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_sort_range_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_sort_range_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_sort_range_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_keys) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_keys{};
    if (int e = copy_and_check_extensible(v.keys, UINT32_MAX, nested_keys, cancel)) return e;
    if (item<openxml_value_node_t>(nested_keys.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_data_validation_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_data_validation_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_data_validation_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(32767)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 192u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 193u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 194u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 195u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 196u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 12)) && v.audit == OPENXML_TRIBOOL_YES) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_items) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_items{};
        if (int e = copy_and_check_extensible(v.items, UINT32_MAX, nested_items, cancel)) return e;
        if (item<openxml_value_node_t>(nested_items.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.list_range, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.formula1, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.formula2, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.comparison, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.input_title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.input_message, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (int e = check(v.error_title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (int e = check(v.error_message, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.kind >= 7) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (v.audit >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (v.allow_blank >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (v.show_dropdown >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) {
        if ((v.present_bits[0] & (UINT64_C(1) << 1)) || (v.present_bits[0] & (UINT64_C(1) << 3)) || (v.present_bits[0] & (UINT64_C(1) << 4)) || (v.present_bits[0] & (UINT64_C(1) << 5)) || (v.present_bits[0] & (UINT64_C(1) << 6)) || (v.present_bits[0] & (UINT64_C(1) << 7)) || (v.present_bits[0] & (UINT64_C(1) << 8)) || (v.present_bits[0] & (UINT64_C(1) << 9)) || (v.present_bits[0] & (UINT64_C(1) << 10)) || (v.present_bits[0] & (UINT64_C(1) << 11)) || (v.present_bits[0] & (UINT64_C(1) << 2)) || (v.present_bits[0] & (UINT64_C(1) << 13)) || (v.present_bits[0] & (UINT64_C(1) << 14))) return OPENXML_ERR_INVALID_ARGUMENT;
    } else if (!(v.present_bits[0] & (UINT64_C(1) << 2)) || v.kind == OPENXML_SHEET_VALIDATION_KIND_LIST) {
        if (!!(v.present_bits[0] & (UINT64_C(1) << 3)) + !!(v.present_bits[0] & (UINT64_C(1) << 4)) + !!(v.present_bits[0] & (UINT64_C(1) << 5)) != 1)
            return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_conditional_format_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_conditional_format_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_conditional_format_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(65535)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 156u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 164u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 172u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 173u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 174u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 175u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.range, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.comparison, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.formula1, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.formula2, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.fill, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.icon_set, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (v.show_value >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        if (v.reverse >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_objects_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_objects_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_objects_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<openxml_str_t>(v.categories, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_protect_sheet_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_protect_sheet_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_protect_sheet_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 59u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 61u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 62u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 63u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 65u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.password, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.scope >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.lock_structure >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.lock_windows >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.select_locked_cells >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.select_unlocked_cells >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.format_cells >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.sort >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.autofilter >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    const bool workbook = (v.present_bits[0] & (UINT64_C(1) << 0)) && v.scope == OPENXML_SHEET_PROTECTION_SCOPE_WORKBOOK;
    if (workbook ? ((v.present_bits[0] & (UINT64_C(1) << 1)) || (v.present_bits[0] & (UINT64_C(1) << 6)) || (v.present_bits[0] & (UINT64_C(1) << 7)) || (v.present_bits[0] & (UINT64_C(1) << 8)) || (v.present_bits[0] & (UINT64_C(1) << 9)) || (v.present_bits[0] & (UINT64_C(1) << 10))) : ((v.present_bits[0] & (UINT64_C(1) << 4)) || (v.present_bits[0] & (UINT64_C(1) << 5))))
        return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_configure_print_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_configure_print_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_configure_print_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(131071)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 132u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 140u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 145u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 146u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 147u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.paper_size, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.orientation, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_print_area) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_print_area{};
        if (int e = copy_and_check_extensible(v.print_area, UINT32_MAX, nested_print_area, cancel)) return e;
        if (item<openxml_value_node_t>(nested_print_area.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_print_title_rows) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_print_title_rows{};
        if (int e = copy_and_check_extensible(v.print_title_rows, UINT32_MAX, nested_print_title_rows, cancel)) return e;
        if (item<openxml_value_node_t>(nested_print_title_rows.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_print_title_cols) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_print_title_cols{};
        if (int e = copy_and_check_extensible(v.print_title_cols, UINT32_MAX, nested_print_title_cols, cancel)) return e;
        if (item<openxml_value_node_t>(nested_print_title_cols.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_header_footer) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_header_footer{};
        if (int e = copy_and_check_extensible(v.header_footer, UINT32_MAX, nested_header_footer, cancel)) return e;
        if (item<openxml_value_node_t>(nested_header_footer.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_print_options) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_print_options{};
        if (int e = copy_and_check_extensible(v.print_options, UINT32_MAX, nested_print_options, cancel)) return e;
        if (item<openxml_value_node_t>(nested_print_options.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_row_page_breaks) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_row_page_breaks{};
        if (int e = copy_and_check_extensible(v.row_page_breaks, UINT32_MAX, nested_row_page_breaks, cancel)) return e;
        if (item<openxml_value_node_t>(nested_row_page_breaks.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_col_page_breaks) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_col_page_breaks{};
        if (int e = copy_and_check_extensible(v.col_page_breaks, UINT32_MAX, nested_col_page_breaks, cancel)) return e;
        if (item<openxml_value_node_t>(nested_col_page_breaks.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (v.black_and_white >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        if (v.draft >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 16)) {
        if (v.clear_page_breaks >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_notes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_notes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_manage_notes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 90u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.cell, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.action >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.visible >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_threaded_comments_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_manage_threaded_comments_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_manage_threaded_comments_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 137u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 138u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.cell, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.comment_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.parent_comment_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.timestamp_utc, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.action >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.done >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_chart_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_chart_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2047)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.chart_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.secondary_chart_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_anchor) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_anchor{};
        if (int e = copy_and_check_extensible(v.anchor, UINT32_MAX, nested_anchor, cancel)) return e;
        if (item<openxml_value_node_t>(nested_anchor.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.legend, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_series{};
    if (int e = copy_and_check_extensible(v.series, UINT32_MAX, nested_series, cancel)) return e;
    if (item<openxml_value_node_t>(nested_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_secondary_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_secondary_series{};
        if (int e = copy_and_check_extensible(v.secondary_series, UINT32_MAX, nested_secondary_series, cancel)) return e;
        if (item<openxml_value_node_t>(nested_secondary_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data_labels) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data_labels{};
        if (int e = copy_and_check_extensible(v.data_labels, UINT32_MAX, nested_data_labels, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data_labels.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_value_axis{};
        if (int e = copy_and_check_extensible(v.value_axis, UINT32_MAX, nested_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_category_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_category_axis{};
        if (int e = copy_and_check_extensible(v.category_axis, UINT32_MAX, nested_category_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_category_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_secondary_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_secondary_value_axis{};
        if (int e = copy_and_check_extensible(v.secondary_value_axis, UINT32_MAX, nested_secondary_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_secondary_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_image_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_image_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_image_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.source_resource.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_resource, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.fallback_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.svg_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_anchor) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_anchor{};
        if (int e = copy_and_check_extensible(v.anchor, UINT32_MAX, nested_anchor, cancel)) return e;
        if (item<openxml_value_node_t>(nested_anchor.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_extract_images_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_extract_images_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_extract_images_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.image_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_chart_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_chart_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.chart_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.chart_locator, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_update_chart_data_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_update_chart_data_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_update_chart_data_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(4095)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.chart_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.chart_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.chart_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.secondary_chart_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.legend, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check_slice<openxml_str_t>(v.categories, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_series{};
        if (int e = copy_and_check_extensible(v.series, UINT32_MAX, nested_series, cancel)) return e;
        if (item<openxml_value_node_t>(nested_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_secondary_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_secondary_series{};
        if (int e = copy_and_check_extensible(v.secondary_series, UINT32_MAX, nested_secondary_series, cancel)) return e;
        if (item<openxml_value_node_t>(nested_secondary_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data_labels) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data_labels{};
        if (int e = copy_and_check_extensible(v.data_labels, UINT32_MAX, nested_data_labels, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data_labels.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_value_axis{};
        if (int e = copy_and_check_extensible(v.value_axis, UINT32_MAX, nested_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_category_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_category_axis{};
        if (int e = copy_and_check_extensible(v.category_axis, UINT32_MAX, nested_category_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_category_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_secondary_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_secondary_value_axis{};
        if (int e = copy_and_check_extensible(v.secondary_value_axis, UINT32_MAX, nested_secondary_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_secondary_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_pivot_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_add_pivot_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_add_pivot_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 177u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 178u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.source_sheet, cancel)) return e;
    }
    if (!v.source_range.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_range, cancel)) return e;
    if (!v.target_cell.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.target_cell, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check_slice<openxml_str_t>(v.rows, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check_slice<openxml_str_t>(v.columns, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_values{};
    if (int e = copy_and_check_extensible(v.values, UINT32_MAX, nested_values, cancel)) return e;
    if (item<openxml_value_node_t>(nested_values.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check_slice<openxml_str_t>(v.filters, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.show_row_grand_totals >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.show_col_grand_totals >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_pivot_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_inspect_pivot_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_inspect_pivot_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.name, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_refresh_pivot_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_sheet_refresh_pivot_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_sheet_refresh_pivot_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.sheet_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.sheet_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.source_sheet, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.source_range, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.layout, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_position) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_position{};
        if (int e = copy_and_check_extensible(v.position, UINT32_MAX, nested_position, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_after) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_after{};
        if (int e = copy_and_check_extensible(v.after, UINT32_MAX, nested_after, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_duplicate_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_duplicate_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_duplicate_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_position) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_position{};
        if (int e = copy_and_check_extensible(v.position, UINT32_MAX, nested_position, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_delete_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_move_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_move_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_move_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_after) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_after{};
        if (int e = copy_and_check_extensible(v.after, UINT32_MAX, nested_after, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_before) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_before{};
        if (int e = copy_and_check_extensible(v.before, UINT32_MAX, nested_before, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_import_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_import_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_import_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.source_data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.source_data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.source_path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.source_path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_source_slides) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_source_slides{};
        if (int e = copy_and_check_extensible(v.source_slides, UINT32_MAX, nested_source_slides, cancel)) return e;
        if (item<openxml_value_node_t>(nested_source_slides.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_size_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_size_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_slide_size_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.preset, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_hidden_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_hidden_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_slide_hidden_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.hidden) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.hidden >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_background_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_slide_background_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_slide_background_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 100u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.start, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.end, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (!std::isfinite(v.angle_deg)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.alpha_pct100k < 0 || v.alpha_pct100k > 100000) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_list_layouts_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_list_layouts_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_list_layouts_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_theme_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_theme_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_theme_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 25u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 26u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.include_placeholders >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.include_text_styles >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 59u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 61u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 62u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 63u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<openxml_str_t>(v.shape_ids, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.include_background >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.include_shapes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.include_text_runs >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.include_notes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.include_comments >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (v.include_transition >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.include_animations >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_theme_colors_fonts_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_theme_colors_fonts_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_theme_colors_fonts_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1023)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 2))) + !!((v.present_bits[0] & (UINT64_C(1) << 3))) + !!((v.present_bits[0] & (UINT64_C(1) << 4))) + !!((v.present_bits[0] & (UINT64_C(1) << 5))) + !!((v.present_bits[0] & (UINT64_C(1) << 6))) + !!((v.present_bits[0] & (UINT64_C(1) << 7))) + !!((v.present_bits[0] & (UINT64_C(1) << 8))) + !!((v.present_bits[0] & (UINT64_C(1) << 9))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.master_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.master_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.theme_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.theme_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.theme_name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.theme_name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_colors) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_colors{};
        if (int e = copy_and_check_extensible(v.colors, UINT32_MAX, nested_colors, cancel)) return e;
        if (nested_colors.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(nested_colors.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (!v.major_latin_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.major_latin_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (!v.major_east_asia_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.major_east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (!v.major_complex_script_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.major_complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (!v.minor_latin_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.minor_latin_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (!v.minor_east_asia_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.minor_east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (!v.minor_complex_script_font.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.minor_complex_script_font, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_edit_master_layout_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_edit_master_layout_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_edit_master_layout_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(4095)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 140u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 145u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 146u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.master_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.master_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.layout_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.layout_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.background_kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.background_start, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.background_end, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (!std::isfinite(v.background_angle_deg)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_styles) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_styles{};
        if (int e = copy_and_check_extensible(v.text_styles, UINT32_MAX, nested_text_styles, cancel)) return e;
        if (nested_text_styles.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(nested_text_styles.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.background_alpha_pct100k < 0 || v.background_alpha_pct100k > 100000) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (v.show_master_shapes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.preserve >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_clone_layout_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_clone_layout_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_clone_layout_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 90u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.source_layout_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_layout_locator, cancel)) return e;
    if (!v.name.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.name, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.target_master_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.target_master_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.type_attr.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.type_attr, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.preserve >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.show_master_shapes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_placeholder_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_placeholder_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_placeholder_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.placeholder_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.placeholder_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraphs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraphs{};
        if (int e = copy_and_check_extensible(v.paragraphs, UINT32_MAX, nested_paragraphs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraphs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(8388607)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 192u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 208u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 224u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 232u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 240u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 248u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 256u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 264u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 268u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 272u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 19)) && caller_size < 273u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 20)) && caller_size < 274u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 21)) && caller_size < 275u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 22)) && caller_size < 276u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraphs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraphs{};
        if (int e = copy_and_check_extensible(v.paragraphs, UINT32_MAX, nested_paragraphs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraphs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.underline, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (int e = check(v.word_wrap, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (int e = check(v.auto_fit, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_insets) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_insets{};
        if (int e = copy_and_check_extensible(v.insets, UINT32_MAX, nested_insets, cancel)) return e;
        if (item<openxml_value_node_t>(nested_insets.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bullet) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_bullet{};
        if (int e = copy_and_check_extensible(v.bullet, UINT32_MAX, nested_bullet, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_body) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_body{};
        if (int e = copy_and_check_extensible(v.text_body, UINT32_MAX, nested_text_body, cancel)) return e;
        if (item<openxml_value_node_t>(nested_text_body.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_body_pr) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_body_pr{};
        if (int e = copy_and_check_extensible(v.body_pr, UINT32_MAX, nested_body_pr, cancel)) return e;
        if (item<openxml_value_node_t>(nested_body_pr.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 16)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_style) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_style{};
        if (int e = copy_and_check_extensible(v.style, UINT32_MAX, nested_style, cancel)) return e;
        if (item<openxml_value_node_t>(nested_style.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 19)) {
        if (v.append >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 20)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 21)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 22)) {
        if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_read_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_read_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_read_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.query, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.include_tables >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_replace_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_replace_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_replace_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 93u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 94u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.old.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.old, cancel)) return e;
    if (!v.replacement.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.replacement, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.shape_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.whole_word >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_text_box_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_text_box_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_text_box_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(16777215)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 200u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 216u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 232u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 240u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 248u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 256u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 264u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 272u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 280u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 19)) && caller_size < 284u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 20)) && caller_size < 288u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 21)) && caller_size < 289u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 22)) && caller_size < 290u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 23)) && caller_size < 291u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraphs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraphs{};
        if (int e = copy_and_check_extensible(v.paragraphs, UINT32_MAX, nested_paragraphs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraphs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.underline, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (int e = check(v.word_wrap, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (int e = check(v.auto_fit, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_insets) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_insets{};
        if (int e = copy_and_check_extensible(v.insets, UINT32_MAX, nested_insets, cancel)) return e;
        if (item<openxml_value_node_t>(nested_insets.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bullet) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_bullet{};
        if (int e = copy_and_check_extensible(v.bullet, UINT32_MAX, nested_bullet, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_shadow) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_shadow{};
        if (int e = copy_and_check_extensible(v.shadow, UINT32_MAX, nested_shadow, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 16)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_body) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_body{};
        if (int e = copy_and_check_extensible(v.text_body, UINT32_MAX, nested_text_body, cancel)) return e;
        if (item<openxml_value_node_t>(nested_text_body.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 17)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_body_pr) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_body_pr{};
        if (int e = copy_and_check_extensible(v.body_pr, UINT32_MAX, nested_body_pr, cancel)) return e;
        if (item<openxml_value_node_t>(nested_body_pr.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 18)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_style) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_style{};
        if (int e = copy_and_check_extensible(v.style, UINT32_MAX, nested_style, cancel)) return e;
        if (item<openxml_value_node_t>(nested_style.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 21)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 22)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 23)) {
        if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_fill_template_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_fill_template_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_fill_template_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 32u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data{};
        if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_slides) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_slides{};
        if (int e = copy_and_check_extensible(v.slides, UINT32_MAX, nested_slides, cancel)) return e;
        if (nested_slides.nodes.len < 2) return OPENXML_ERR_INVALID_ARGUMENT;
        if (item<openxml_value_node_t>(nested_slides.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_bind_slide_data_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_bind_slide_data_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_bind_slide_data_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_slides) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_slides{};
    if (int e = copy_and_check_extensible(v.slides, UINT32_MAX, nested_slides, cancel)) return e;
    if (item<openxml_value_node_t>(nested_slides.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_list_style_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_list_style_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_list_style_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_bullet) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_bullet{};
    if (int e = copy_and_check_extensible(v.bullet, UINT32_MAX, nested_bullet, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraph_indices) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraph_indices{};
        if (int e = copy_and_check_extensible(v.paragraph_indices, UINT32_MAX, nested_paragraph_indices, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraph_indices.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_shape_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_shape_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_shape_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(2147483647)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[2] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 184u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 200u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 216u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 232u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 248u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 15)) && caller_size < 264u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 16)) && caller_size < 272u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 17)) && caller_size < 280u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 18)) && caller_size < 288u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 19)) && caller_size < 296u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 20)) && caller_size < 304u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 21)) && caller_size < 312u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 27)) && caller_size < 320u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 29)) && caller_size < 328u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 30)) && caller_size < 336u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 28)) && caller_size < 340u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 22)) && caller_size < 344u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 23)) && caller_size < 348u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 24)) && caller_size < 349u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 25)) && caller_size < 350u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 26)) && caller_size < 351u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.preset, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_fill) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_fill{};
        if (int e = copy_and_check_extensible(v.fill, UINT32_MAX, nested_fill, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_line) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_line{};
        if (int e = copy_and_check_extensible(v.line, UINT32_MAX, nested_line, cancel)) return e;
        if (item<openxml_value_node_t>(nested_line.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_paragraphs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_paragraphs{};
        if (int e = copy_and_check_extensible(v.paragraphs, UINT32_MAX, nested_paragraphs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_paragraphs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_runs) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_runs{};
        if (int e = copy_and_check_extensible(v.runs, UINT32_MAX, nested_runs, cancel)) return e;
        if (item<openxml_value_node_t>(nested_runs.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (int e = check(v.font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 9)) {
        if (int e = check(v.east_asia_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (int e = check(v.complex_script_font, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (int e = check(v.underline, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (int e = check(v.vertical_alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (int e = check(v.word_wrap, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 15)) {
        if (int e = check(v.auto_fit, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 16)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_insets) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_insets{};
        if (int e = copy_and_check_extensible(v.insets, UINT32_MAX, nested_insets, cancel)) return e;
        if (item<openxml_value_node_t>(nested_insets.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 17)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bullet) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_bullet{};
        if (int e = copy_and_check_extensible(v.bullet, UINT32_MAX, nested_bullet, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 18)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_shadow) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_shadow{};
        if (int e = copy_and_check_extensible(v.shadow, UINT32_MAX, nested_shadow, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 19)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_text_body) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_text_body{};
        if (int e = copy_and_check_extensible(v.text_body, UINT32_MAX, nested_text_body, cancel)) return e;
        if (item<openxml_value_node_t>(nested_text_body.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 20)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_body_pr) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_body_pr{};
        if (int e = copy_and_check_extensible(v.body_pr, UINT32_MAX, nested_body_pr, cancel)) return e;
        if (item<openxml_value_node_t>(nested_body_pr.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 21)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_style) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_style{};
        if (int e = copy_and_check_extensible(v.style, UINT32_MAX, nested_style, cancel)) return e;
        if (item<openxml_value_node_t>(nested_style.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 27)) {
        if (!std::isfinite(v.corner_radius)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 30)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_adjustments) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_adjustments{};
        if (int e = copy_and_check_extensible(v.adjustments, UINT32_MAX, nested_adjustments, cancel)) return e;
        if (item<openxml_value_node_t>(nested_adjustments.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 24)) {
        if (v.bold >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 25)) {
        if (v.italic >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 26)) {
        if (v.strike >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_fill_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_fill_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_fill_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_fill) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_fill{};
        if (int e = copy_and_check_extensible(v.fill, UINT32_MAX, nested_fill, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_shadow_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_shadow_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_shadow_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_shadow) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_shadow{};
    if (int e = copy_and_check_extensible(v.shadow, UINT32_MAX, nested_shadow, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_geometry_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_geometry_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_geometry_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 58u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!std::isfinite(v.rotation)) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.flip_h >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.flip_v >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_shape_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_shape_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_delete_shape_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_group_shapes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_group_shapes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_group_shapes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shapes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_str_t>(v.shapes, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.name, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_ungroup_shape_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_ungroup_shape_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_ungroup_shape_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_connector_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_connector_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_connector_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.preset, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.name, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_start) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_start{};
    if (int e = copy_and_check_extensible(v.start, UINT32_MAX, nested_start, cancel)) return e;
    if (item<openxml_value_node_t>(nested_start.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_end) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_end{};
    if (int e = copy_and_check_extensible(v.end, UINT32_MAX, nested_end, cancel)) return e;
    if (item<openxml_value_node_t>(nested_end.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_line) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_line{};
        if (int e = copy_and_check_extensible(v.line, UINT32_MAX, nested_line, cancel)) return e;
        if (item<openxml_value_node_t>(nested_line.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.start_arrow, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.end_arrow, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_bind_connector_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_bind_connector_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_bind_connector_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_start) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_start{};
    if (int e = copy_and_check_extensible(v.start, UINT32_MAX, nested_start, cancel)) return e;
    if (item<openxml_value_node_t>(nested_start.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_end) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_end{};
    if (int e = copy_and_check_extensible(v.end, UINT32_MAX, nested_end, cancel)) return e;
    if (item<openxml_value_node_t>(nested_end.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_align_shapes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_align_shapes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_align_shapes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shapes.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_str_t>(v.shapes, cancel)) return e;
    if (!v.kind.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.kind, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.reference, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_hyperlink_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_hyperlink_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_hyperlink_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (!v.kind.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.kind, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.url, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.tooltip, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_zorder_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_zorder_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_zorder_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.action >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_metadata_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_shape_metadata_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_shape_metadata_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 89u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.hidden >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_data{};
    if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
    if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.style, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.header_row >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_update_table_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_update_table_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_update_table_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2))) + !!((v.present_bits[0] & (UINT64_C(1) << 3))) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data{};
        if (int e = copy_and_check_extensible(v.data, UINT32_MAX, nested_data, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check_slice<int64_t>(v.col_widths_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check_slice<int64_t>(v.row_heights_emu, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_cell_styles) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_cell_styles{};
        if (int e = copy_and_check_extensible(v.cell_styles, UINT32_MAX, nested_cell_styles, cancel)) return e;
        if (item<openxml_value_node_t>(nested_cell_styles.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.start_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_merge_table_cells_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_merge_table_cells_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_merge_table_cells_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 44u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 52u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.start_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.start_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.end_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.end_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.row_span < 1 || v.row_span > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.col_span < 1 || v.col_span > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_insert_table_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_insert_table_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_insert_table_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_rows) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_rows{};
    if (int e = copy_and_check_extensible(v.rows, UINT32_MAX, nested_rows, cancel)) return e;
    if (item<openxml_value_node_t>(nested_rows.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.merge_policy, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 3))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.copy_style_from_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_table_rows_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_table_rows_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_delete_table_rows_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.merge_policy, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 2))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_row0 > 1048575) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_insert_table_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_insert_table_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_insert_table_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 76u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_values) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_values{};
        if (int e = copy_and_check_extensible(v.values, UINT32_MAX, nested_values, cancel)) return e;
        if (item<openxml_value_node_t>(nested_values.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_table_columns_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_delete_table_columns_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_delete_table_columns_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 1))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.index_col0 > 16383) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.count < 1 || v.count > 1048576) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_table_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_table_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_table_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_image_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_image_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_image_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.source_resource.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_resource, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.fallback_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.svg_source_resource, cancel)) return e;
    }
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_bounds_t nested_bounds{};
    if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_replace_image_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_replace_image_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_replace_image_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (!v.source_resource.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.source_resource, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.fit, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_image_crop_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_image_crop_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_image_crop_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(31)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.slide_locator, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_extract_images_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_extract_images_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_extract_images_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 40u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.image_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_ole_object_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_ole_object_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_ole_object_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 153u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.prog_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.extension, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.content_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_icon_source) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_icon_source{};
        if (int e = copy_and_check_extensible(v.icon_source, UINT32_MAX, nested_icon_source, cancel)) return e;
        if (item<openxml_value_node_t>(nested_icon_source.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.show_as_icon >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_chart_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_chart_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 128u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 137u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_bounds_t nested_bounds{};
    if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    if (!v.chart_type.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.chart_type, cancel)) return e;
    if (!v.categories.len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check_slice<openxml_str_t>(v.categories, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_series{};
    if (int e = copy_and_check_extensible(v.series, UINT32_MAX, nested_series, cancel)) return e;
    if (item<openxml_value_node_t>(nested_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_legend) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_legend{};
        if (int e = copy_and_check_extensible(v.legend, UINT32_MAX, nested_legend, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data_labels) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data_labels{};
        if (int e = copy_and_check_extensible(v.data_labels, UINT32_MAX, nested_data_labels, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data_labels.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_value_axis{};
        if (int e = copy_and_check_extensible(v.value_axis, UINT32_MAX, nested_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_category_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_category_axis{};
        if (int e = copy_and_check_extensible(v.category_axis, UINT32_MAX, nested_category_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_category_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.title_overlay >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_update_chart_data_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_update_chart_data_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_update_chart_data_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(255)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 80u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 96u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 112u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 113u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check_slice<openxml_str_t>(v.categories, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_series) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_series{};
        if (int e = copy_and_check_extensible(v.series, UINT32_MAX, nested_series, cancel)) return e;
        if (item<openxml_value_node_t>(nested_series.nodes, 0).kind != OPENXML_VALUE_KIND_ARRAY) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.title, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_legend) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_legend{};
        if (int e = copy_and_check_extensible(v.legend, UINT32_MAX, nested_legend, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_data_labels) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_data_labels{};
        if (int e = copy_and_check_extensible(v.data_labels, UINT32_MAX, nested_data_labels, cancel)) return e;
        if (item<openxml_value_node_t>(nested_data_labels.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_value_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_value_axis{};
        if (int e = copy_and_check_extensible(v.value_axis, UINT32_MAX, nested_value_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_value_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_category_axis) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_value_tree_t nested_category_axis{};
        if (int e = copy_and_check_extensible(v.category_axis, UINT32_MAX, nested_category_axis, cancel)) return e;
        if (item<openxml_value_node_t>(nested_category_axis.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (v.title_overlay >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_chart_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_chart_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_chart_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_smart_art_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_smart_art_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_smart_art_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_edit_smart_art_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_edit_smart_art_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_edit_smart_art_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(4095)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 168u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 176u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 180u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 181u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 182u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.shape_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.node_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.parent_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.fill_hex, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.line_hex, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.text_hex, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        if (int e = check(v.layout_kind, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (!(v.present_bits[0] & (UINT64_C(1) << 10))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.action >= 5) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (v.delete_subtree >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_av_media_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_av_media_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_av_media_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(32767)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 152u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 160u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 164u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 9)) && caller_size < 169u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 10)) && caller_size < 170u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 11)) && caller_size < 171u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 12)) && caller_size < 172u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 13)) && caller_size < 173u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 14)) && caller_size < 174u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) != 1) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.data.len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check_slice<uint8_t>(v.data, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.path.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.path, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.poster_source_resource, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.extension, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.content_type, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.name, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 6)) {
        if (int e = check(v.alt_text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 7)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    if (v.reserved0) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!(v.present_bits[0] & (UINT64_C(1) << 9))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.media_kind >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 10)) {
        if (v.auto_play >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 11)) {
        if (v.loop >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 12)) {
        if (v.muted >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 13)) {
        if (v.full_screen >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 14)) {
        if (v.show_when_stopped >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_manage_slide_notes_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_manage_slide_notes_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_manage_slide_notes_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 57u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.action >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_transition_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_set_transition_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_set_transition_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 92u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.kind.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.kind, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.speed, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.direction, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_animation_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_add_animation_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_add_animation_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 108u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.category, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.effect, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.trigger, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_manage_comments_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_manage_comments_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_manage_comments_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(511)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 136u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 6)) && caller_size < 140u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 7)) && caller_size < 144u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 8)) && caller_size < 145u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (int e = check(v.text, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (int e = check(v.author, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (int e = check(v.initials, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (int e = check(v.timestamp_utc, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (int e = check(v.parent_comment_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (int e = check(v.comment_id, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 8)) {
        if (v.action >= 4) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_animations_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_inspect_animations_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_inspect_animations_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.shape_locator, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_remove_animation_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_remove_animation_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_remove_animation_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(15)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 60u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 61u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 62u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!!((v.present_bits[0] & (UINT64_C(1) << 0))) + !!((v.present_bits[0] & (UINT64_C(1) << 1))) + !!((v.present_bits[0] & (UINT64_C(1) << 2)) && v.clear_all == OPENXML_TRIBOOL_YES) + !!((v.present_bits[0] & (UINT64_C(1) << 3)) && v.remove_transition == OPENXML_TRIBOOL_YES) == 0) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!v.slide_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.slide_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.shape_locator, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (v.clear_all >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (v.remove_transition >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    if (v.reserved) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_open_flat_opc_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_open_flat_opc_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_open_flat_opc_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 41u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.xml.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.xml, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.session >= 2) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_save_flat_opc_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_save_flat_opc_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_save_flat_opc_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_textbox_text_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_replace_textbox_text_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_replace_textbox_text_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 73u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (!v.old.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.old, cancel)) return e;
    if (!v.replacement.ptr) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.replacement, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (v.match_case >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_document_task_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_add_document_task_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_add_document_task_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.comment_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.comment_id, cancel)) return e;
    if (!v.assignee.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.assignee, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.due_utc.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.due_utc, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_document_task_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_update_document_task_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_update_document_task_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.task_id.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.task_id, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.assignee.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.assignee, cancel)) return e;
    }
    if (!v.done) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.done >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_drawing_tree_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_insert_drawing_tree_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_insert_drawing_tree_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.anchor_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.anchor_locator, cancel)) return e;
    #if UINTPTR_MAX == 0xFFFFFFFFu
    if (v._ptr_pad_drawing) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    #endif
    openxml_value_tree_t nested_drawing{};
    if (int e = copy_and_check_extensible(v.drawing, UINT32_MAX, nested_drawing, cancel)) return e;
    if (item<openxml_value_node_t>(nested_drawing.nodes, 0).kind != OPENXML_VALUE_KIND_OBJECT) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        #if UINTPTR_MAX == 0xFFFFFFFFu
        if (v._ptr_pad_bounds) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
        #endif
        openxml_bounds_t nested_bounds{};
        if (int e = copy_and_check_extensible(v.bounds, UINT32_MAX, nested_bounds, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_format_drawing_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_format_drawing_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_format_drawing_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(63)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 72u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 88u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 3)) && caller_size < 104u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 4)) && caller_size < 120u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 5)) && caller_size < 124u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.shape_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.shape_locator, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.dash.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.dash, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (!v.line_cap.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.line_cap, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 2)) {
        if (!v.start_arrow.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.start_arrow, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 3)) {
        if (!v.end_arrow.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.end_arrow, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 4)) {
        if (!v.alignment.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.alignment, cancel)) return e;
    }
    if (v.present_bits[0] & (UINT64_C(1) << 5)) {
        if (v.opacity_pct100k < 0 || v.opacity_pct100k > 100000) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_omml_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_inspect_omml_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_inspect_omml_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (!v.anchor_locator.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.anchor_locator, cancel)) return e;
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_read_story_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_word_read_story_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_word_read_story_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(7)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 56u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 64u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 2)) && caller_size < 68u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.story.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.story, cancel)) return e;
    if (v.present_bits[0] & (UINT64_C(1) << 0)) {
        if (!v.part_uri.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
        if (int e = check(v.part_uri, cancel)) return e;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_read_slide_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_deck_read_slide_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_deck_read_slide_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(3)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 28u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if ((v.present_bits[0] & (UINT64_C(1) << 1)) && caller_size < 29u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    for (auto b : v._reserved_tail) if (b) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (v.present_bits[0] & (UINT64_C(1) << 1)) {
        if (v.include_notes >= 3) return OPENXML_ERR_INVALID_ARGUMENT;
    }
    return OPENXML_OK;
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_patch_intent_t& v, [[maybe_unused]] ox::Cancel cancel) noexcept {
    return check(v, v.hdr.struct_size, cancel);
}
[[maybe_unused]] static int check([[maybe_unused]] const openxml_cmd_package_patch_intent_t& v, [[maybe_unused]] uint32_t caller_size, [[maybe_unused]] ox::Cancel cancel) noexcept {
    if (caller_size < AbiMeta<openxml_cmd_package_patch_intent_t>::min_size || v.hdr.flags || v.hdr.abi_minor > OPENXML_ABI_MINOR)
        return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (v.present_bits[0] & ~UINT64_C(1)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if (v.present_bits[1] & ~UINT64_C(0)) return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    if ((v.present_bits[0] & (UINT64_C(1) << 0)) && caller_size < 48u) return OPENXML_ERR_ABI_STRUCT_MISMATCH;
    if (!v.host_token.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.host_token, cancel)) return e;
    if (!(v.present_bits[0] & (UINT64_C(1) << 0))) return OPENXML_ERR_INVALID_ARGUMENT;
    if (!v.selection_hash.byte_len) return OPENXML_ERR_INVALID_ARGUMENT;
    if (int e = check(v.selection_hash, cancel)) return e;
    return OPENXML_OK;
}
