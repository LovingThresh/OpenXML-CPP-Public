#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_DEFINE_STYLE:
    return checked<openxml_cmd_word_define_style_t>(doc, op_id, phase, req, out_receipt, word_styles_define_style);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING:
    return checked<openxml_cmd_word_set_paragraph_numbering_t>(doc, op_id, phase, req, out_receipt, word_styles_set_paragraph_numbering);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_MOVE_FIELD:
    return checked<openxml_cmd_word_move_field_t>(doc, op_id, phase, req, out_receipt, word_styles_move_field);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_UPDATE_FIELD:
    return checked<openxml_cmd_word_update_field_t>(doc, op_id, phase, req, out_receipt, word_styles_update_field);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_ADD_TOC:
    return checked<openxml_cmd_word_add_toc_t>(doc, op_id, phase, req, out_receipt, word_styles_add_toc);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE:
    return checked<openxml_cmd_word_add_footnote_t>(doc, op_id, phase, req, out_receipt, word_styles_add_footnote);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_ADD_CAPTION:
    return checked<openxml_cmd_word_add_caption_t>(doc, op_id, phase, req, out_receipt, word_styles_add_caption);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_MANAGE_NOTES:
    return checked<openxml_cmd_word_manage_notes_t>(doc, op_id, phase, req, out_receipt, word_styles_manage_notes);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH:
    return checked<openxml_cmd_word_add_paragraph_t>(doc, op_id, phase, req, out_receipt, word_text_add_paragraph);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_ADD_HEADING:
    return checked<openxml_cmd_word_add_heading_t>(doc, op_id, phase, req, out_receipt, word_text_add_heading);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_SET_TEXT:
    return checked<openxml_cmd_word_set_text_t>(doc, op_id, phase, req, out_receipt, word_text_set_text);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_REPLACE_TEXT:
    return checked<openxml_cmd_word_replace_text_t>(doc, op_id, phase, req, out_receipt, word_text_replace_text);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE:
    return checked<openxml_cmd_word_format_text_range_t>(doc, op_id, phase, req, out_receipt, word_text_format_text_range);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_APPLY_STYLE:
    return checked<openxml_cmd_word_apply_style_t>(doc, op_id, phase, req, out_receipt, word_text_apply_style);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_ADD_LIST:
    return checked<openxml_cmd_word_add_list_t>(doc, op_id, phase, req, out_receipt, word_text_add_list);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_ADD_MARKDOWN:
    return checked<openxml_cmd_word_add_markdown_t>(doc, op_id, phase, req, out_receipt, word_text_add_markdown);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS:
    return checked<openxml_cmd_word_manage_hyperlinks_t>(doc, op_id, phase, req, out_receipt, word_text_manage_hyperlinks);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT:
    return checked<openxml_cmd_word_replace_textbox_text_t>(doc, op_id, phase, req, out_receipt, word_text_replace_textbox_text);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_ADD_TABLE:
    return checked<openxml_cmd_word_add_table_t>(doc, op_id, phase, req, out_receipt, word_tables_add_table);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS:
    return checked<openxml_cmd_word_update_table_cells_t>(doc, op_id, phase, req, out_receipt, word_tables_update_table_cells);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLE_INSERT_COLUMNS:
    return checked<openxml_cmd_word_insert_columns_t>(doc, op_id, phase, req, out_receipt, word_table_insert_columns);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS:
    return checked<openxml_cmd_word_insert_table_rows_t>(doc, op_id, phase, req, out_receipt, word_tables_insert_table_rows);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS:
    return checked<openxml_cmd_word_delete_table_rows_t>(doc, op_id, phase, req, out_receipt, word_tables_delete_table_rows);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS:
    return checked<openxml_cmd_word_delete_table_columns_t>(doc, op_id, phase, req, out_receipt, word_tables_delete_table_columns);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS:
    return checked<openxml_cmd_word_merge_table_cells_t>(doc, op_id, phase, req, out_receipt, word_tables_merge_table_cells);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL:
    return checked<openxml_cmd_word_split_table_cell_t>(doc, op_id, phase, req, out_receipt, word_tables_split_table_cell);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER:
    return checked<openxml_cmd_word_set_header_footer_t>(doc, op_id, phase, req, out_receipt, word_layout_set_header_footer);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION:
    return checked<openxml_cmd_word_configure_section_t>(doc, op_id, phase, req, out_receipt, word_layout_configure_section);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK:
    return checked<openxml_cmd_word_add_page_break_t>(doc, op_id, phase, req, out_receipt, word_layout_add_page_break);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK:
    return checked<openxml_cmd_word_add_watermark_t>(doc, op_id, phase, req, out_receipt, word_layout_add_watermark);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_ADD_IMAGE:
    return checked<openxml_cmd_word_add_image_t>(doc, op_id, phase, req, out_receipt, word_media_add_image);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_ADD_DRAWING:
    return checked<openxml_cmd_word_add_drawing_t>(doc, op_id, phase, req, out_receipt, word_media_add_drawing);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_ADD_CHART:
    return checked<openxml_cmd_word_add_chart_t>(doc, op_id, phase, req, out_receipt, word_media_add_chart);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_ADD_EQUATION:
    return checked<openxml_cmd_word_add_equation_t>(doc, op_id, phase, req, out_receipt, word_media_add_equation);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT:
    return checked<openxml_cmd_word_add_ole_object_t>(doc, op_id, phase, req, out_receipt, word_media_add_ole_object);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE:
    return checked<openxml_cmd_word_insert_drawing_tree_t>(doc, op_id, phase, req, out_receipt, word_media_insert_drawing_tree);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING:
    return checked<openxml_cmd_word_format_drawing_t>(doc, op_id, phase, req, out_receipt, word_media_format_drawing);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MATH_INSERT_OMML:
    return checked<openxml_cmd_word_insert_omml_t>(doc, op_id, phase, req, out_receipt, word_math_insert_omml);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_ADD_COMMENT:
    return checked<openxml_cmd_word_add_comment_t>(doc, op_id, phase, req, out_receipt, word_review_add_comment);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS:
    return checked<openxml_cmd_word_manage_comments_t>(doc, op_id, phase, req, out_receipt, word_review_manage_comments);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS:
    return checked<openxml_cmd_word_set_track_revisions_t>(doc, op_id, phase, req, out_receipt, word_review_set_track_revisions);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS:
    return checked<openxml_cmd_word_manage_revisions_t>(doc, op_id, phase, req, out_receipt, word_review_manage_revisions);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT:
    return checked<openxml_cmd_word_protect_document_t>(doc, op_id, phase, req, out_receipt, word_review_protect_document);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK:
    return checked<openxml_cmd_word_add_document_task_t>(doc, op_id, phase, req, out_receipt, word_review_add_document_task);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK:
    return checked<openxml_cmd_word_update_document_task_t>(doc, op_id, phase, req, out_receipt, word_review_update_document_task);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK:
    return checked<openxml_cmd_word_delete_block_t>(doc, op_id, phase, req, out_receipt, word_structure_delete_block);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK:
    return checked<openxml_cmd_word_move_block_t>(doc, op_id, phase, req, out_receipt, word_structure_move_block);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH:
    return checked<openxml_cmd_word_split_paragraph_t>(doc, op_id, phase, req, out_receipt, word_structure_split_paragraph);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT:
    return checked<openxml_cmd_word_replace_bookmark_text_t>(doc, op_id, phase, req, out_receipt, word_structure_replace_bookmark_text);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY:
    return checked<openxml_cmd_word_set_custom_property_t>(doc, op_id, phase, req, out_receipt, word_structure_set_custom_property);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS:
    return checked<openxml_cmd_word_merge_documents_t>(doc, op_id, phase, req, out_receipt, word_structure_merge_documents);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL:
    return checked<openxml_cmd_word_fill_content_control_t>(doc, op_id, phase, req, out_receipt, word_templates_fill_content_control);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL:
    return checked<openxml_cmd_word_add_content_control_t>(doc, op_id, phase, req, out_receipt, word_templates_add_content_control);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE:
    return checked<openxml_cmd_word_fill_template_t>(doc, op_id, phase, req, out_receipt, word_templates_fill_template);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE:
    return checked<openxml_cmd_word_mail_merge_t>(doc, op_id, phase, req, out_receipt, word_templates_mail_merge);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML:
    return checked<openxml_cmd_word_manage_custom_xml_t>(doc, op_id, phase, req, out_receipt, word_templates_manage_custom_xml);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_APPEND_ROWS:
    return checked<openxml_cmd_sheet_append_rows_t>(doc, op_id, phase, req, out_receipt, sheet_cells_append_rows);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_WRITE_MATRIX:
    return checked<openxml_sheet_matrix_write_req_t>(doc, op_id, phase, req, out_receipt, sheet_cells_write_matrix);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_CLEAR_RANGE:
    return checked<openxml_cmd_sheet_clear_range_t>(doc, op_id, phase, req, out_receipt, sheet_cells_clear_range);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS:
    return checked<openxml_cmd_sheet_unmerge_cells_t>(doc, op_id, phase, req, out_receipt, sheet_cells_unmerge_cells);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_MERGE_CELLS:
    return checked<openxml_cmd_sheet_merge_cells_t>(doc, op_id, phase, req, out_receipt, sheet_cells_merge_cells);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_COPY_RANGE:
    return checked<openxml_cmd_sheet_copy_range_t>(doc, op_id, phase, req, out_receipt, sheet_cells_copy_range);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_MOVE_RANGE:
    return checked<openxml_cmd_sheet_move_range_t>(doc, op_id, phase, req, out_receipt, sheet_cells_move_range);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_SET_HYPERLINK:
    return checked<openxml_cmd_sheet_set_hyperlink_t>(doc, op_id, phase, req, out_receipt, sheet_cells_set_hyperlink);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE:
    return checked<openxml_cmd_sheet_fill_template_t>(doc, op_id, phase, req, out_receipt, sheet_cells_fill_template);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_REPLACE_TEXT:
    return checked<openxml_cmd_sheet_replace_text_t>(doc, op_id, phase, req, out_receipt, sheet_cells_replace_text);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_STREAM_WRITE:
    return checked<openxml_cmd_sheet_stream_write_t>(doc, op_id, phase, req, out_receipt, sheet_cells_stream_write);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET:
    return checked<openxml_cmd_sheet_add_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_add_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET:
    return checked<openxml_cmd_sheet_rename_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_rename_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET:
    return checked<openxml_cmd_sheet_delete_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_delete_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES:
    return checked<openxml_cmd_sheet_set_sheet_properties_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_set_sheet_properties);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW:
    return checked<openxml_cmd_sheet_set_workbook_view_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_set_workbook_view);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET:
    return checked<openxml_cmd_sheet_move_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_move_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET:
    return checked<openxml_cmd_sheet_copy_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_workbook_copy_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMULAS_SET_FORMULA:
    return checked<openxml_cmd_sheet_set_formula_t>(doc, op_id, phase, req, out_receipt, sheet_formulas_set_formula);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN:
    return checked<openxml_cmd_sheet_fill_formula_down_t>(doc, op_id, phase, req, out_receipt, sheet_formulas_fill_formula_down);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMULAS_CALCULATE:
    return checked<openxml_cmd_sheet_calculate_t>(doc, op_id, phase, req, out_receipt, sheet_formulas_calculate);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES:
    return checked<openxml_cmd_sheet_manage_defined_names_t>(doc, op_id, phase, req, out_receipt, sheet_formulas_manage_defined_names);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS:
    return checked<openxml_cmd_sheet_insert_rows_t>(doc, op_id, phase, req, out_receipt, sheet_structure_insert_rows);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS:
    return checked<openxml_cmd_sheet_delete_rows_t>(doc, op_id, phase, req, out_receipt, sheet_structure_delete_rows);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE:
    return checked<openxml_cmd_sheet_set_row_col_state_t>(doc, op_id, phase, req, out_receipt, sheet_structure_set_row_col_state);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS:
    return checked<openxml_cmd_sheet_insert_columns_t>(doc, op_id, phase, req, out_receipt, sheet_structure_insert_columns);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS:
    return checked<openxml_cmd_sheet_delete_columns_t>(doc, op_id, phase, req, out_receipt, sheet_structure_delete_columns);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS:
    return checked<openxml_cmd_sheet_set_dimensions_t>(doc, op_id, phase, req, out_receipt, sheet_structure_set_dimensions);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES:
    return checked<openxml_cmd_sheet_freeze_panes_t>(doc, op_id, phase, req, out_receipt, sheet_structure_freeze_panes);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_TABLES_ADD_TABLE:
    return checked<openxml_cmd_sheet_add_table_t>(doc, op_id, phase, req, out_receipt, sheet_tables_add_table);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_TABLES_RESIZE_TABLE:
    return checked<openxml_cmd_sheet_resize_table_t>(doc, op_id, phase, req, out_receipt, sheet_tables_resize_table);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_TABLES_RENAME_TABLE:
    return checked<openxml_cmd_sheet_rename_table_t>(doc, op_id, phase, req, out_receipt, sheet_tables_rename_table);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA:
    return checked<openxml_cmd_sheet_bind_table_data_t>(doc, op_id, phase, req, out_receipt, sheet_tables_bind_table_data);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMATTING_SET_STYLE:
    return checked<openxml_cmd_sheet_set_style_t>(doc, op_id, phase, req, out_receipt, sheet_formatting_set_style);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT:
    return checked<openxml_cmd_sheet_set_number_format_t>(doc, op_id, phase, req, out_receipt, sheet_formatting_set_number_format);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER:
    return checked<openxml_cmd_sheet_set_autofilter_t>(doc, op_id, phase, req, out_receipt, sheet_analysis_set_autofilter);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE:
    return checked<openxml_cmd_sheet_sort_range_t>(doc, op_id, phase, req, out_receipt, sheet_analysis_sort_range);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION:
    return checked<openxml_cmd_sheet_add_data_validation_t>(doc, op_id, phase, req, out_receipt, sheet_analysis_add_data_validation);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT:
    return checked<openxml_cmd_sheet_add_conditional_format_t>(doc, op_id, phase, req, out_receipt, sheet_analysis_add_conditional_format);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET:
    return checked<openxml_cmd_sheet_protect_sheet_t>(doc, op_id, phase, req, out_receipt, sheet_print_protect_protect_sheet);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT:
    return checked<openxml_cmd_sheet_configure_print_t>(doc, op_id, phase, req, out_receipt, sheet_print_protect_configure_print);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES:
    return checked<openxml_cmd_sheet_manage_notes_t>(doc, op_id, phase, req, out_receipt, sheet_review_media_manage_notes);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS:
    return checked<openxml_cmd_sheet_manage_threaded_comments_t>(doc, op_id, phase, req, out_receipt, sheet_review_media_manage_threaded_comments);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART:
    return checked<openxml_cmd_sheet_add_chart_t>(doc, op_id, phase, req, out_receipt, sheet_review_media_add_chart);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE:
    return checked<openxml_cmd_sheet_add_image_t>(doc, op_id, phase, req, out_receipt, sheet_review_media_add_image);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA:
    return checked<openxml_cmd_sheet_update_chart_data_t>(doc, op_id, phase, req, out_receipt, sheet_review_media_update_chart_data);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE:
    return checked<openxml_cmd_sheet_add_pivot_table_t>(doc, op_id, phase, req, out_receipt, sheet_pivot_add_pivot_table);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT:
    return checked<openxml_cmd_sheet_refresh_pivot_t>(doc, op_id, phase, req, out_receipt, sheet_pivot_refresh_pivot);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_ADD_SLIDE:
    return checked<openxml_cmd_deck_add_slide_t>(doc, op_id, phase, req, out_receipt, deck_slides_add_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE:
    return checked<openxml_cmd_deck_duplicate_slide_t>(doc, op_id, phase, req, out_receipt, deck_slides_duplicate_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_DELETE_SLIDE:
    return checked<openxml_cmd_deck_delete_slide_t>(doc, op_id, phase, req, out_receipt, deck_slides_delete_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_MOVE_SLIDE:
    return checked<openxml_cmd_deck_move_slide_t>(doc, op_id, phase, req, out_receipt, deck_slides_move_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE:
    return checked<openxml_cmd_deck_import_slide_t>(doc, op_id, phase, req, out_receipt, deck_slides_import_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE:
    return checked<openxml_cmd_deck_set_slide_size_t>(doc, op_id, phase, req, out_receipt, deck_slides_set_slide_size);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN:
    return checked<openxml_cmd_deck_set_slide_hidden_t>(doc, op_id, phase, req, out_receipt, deck_slides_set_slide_hidden);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND:
    return checked<openxml_cmd_deck_set_slide_background_t>(doc, op_id, phase, req, out_receipt, deck_slides_set_slide_background);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS:
    return checked<openxml_cmd_deck_set_theme_colors_fonts_t>(doc, op_id, phase, req, out_receipt, deck_slides_set_theme_colors_fonts);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT:
    return checked<openxml_cmd_deck_edit_master_layout_t>(doc, op_id, phase, req, out_receipt, deck_slides_edit_master_layout);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT:
    return checked<openxml_cmd_deck_clone_layout_t>(doc, op_id, phase, req, out_receipt, deck_slides_clone_layout);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT:
    return checked<openxml_cmd_deck_set_placeholder_text_t>(doc, op_id, phase, req, out_receipt, deck_text_set_placeholder_text);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT:
    return checked<openxml_cmd_deck_set_shape_text_t>(doc, op_id, phase, req, out_receipt, deck_text_set_shape_text);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_REPLACE_TEXT:
    return checked<openxml_cmd_deck_replace_text_t>(doc, op_id, phase, req, out_receipt, deck_text_replace_text);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX:
    return checked<openxml_cmd_deck_add_text_box_t>(doc, op_id, phase, req, out_receipt, deck_text_add_text_box);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_FILL_TEMPLATE:
    return checked<openxml_cmd_deck_fill_template_t>(doc, op_id, phase, req, out_receipt, deck_text_fill_template);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA:
    return checked<openxml_cmd_deck_bind_slide_data_t>(doc, op_id, phase, req, out_receipt, deck_text_bind_slide_data);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_SET_LIST_STYLE:
    return checked<openxml_cmd_deck_set_list_style_t>(doc, op_id, phase, req, out_receipt, deck_text_set_list_style);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE:
    return checked<openxml_cmd_deck_add_shape_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_add_shape);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL:
    return checked<openxml_cmd_deck_set_shape_fill_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_fill);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW:
    return checked<openxml_cmd_deck_set_shape_shadow_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_shadow);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY:
    return checked<openxml_cmd_deck_set_shape_geometry_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_geometry);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE:
    return checked<openxml_cmd_deck_delete_shape_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_delete_shape);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES:
    return checked<openxml_cmd_deck_group_shapes_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_group_shapes);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE:
    return checked<openxml_cmd_deck_ungroup_shape_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_ungroup_shape);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR:
    return checked<openxml_cmd_deck_add_connector_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_add_connector);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR:
    return checked<openxml_cmd_deck_bind_connector_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_bind_connector);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES:
    return checked<openxml_cmd_deck_align_shapes_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_align_shapes);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK:
    return checked<openxml_cmd_deck_set_shape_hyperlink_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_hyperlink);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER:
    return checked<openxml_cmd_deck_set_shape_zorder_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_zorder);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA:
    return checked<openxml_cmd_deck_set_shape_metadata_t>(doc, op_id, phase, req, out_receipt, deck_shapes_layout_set_shape_metadata);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_ADD_TABLE:
    return checked<openxml_cmd_deck_add_table_t>(doc, op_id, phase, req, out_receipt, deck_tables_add_table);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS:
    return checked<openxml_cmd_deck_update_table_cells_t>(doc, op_id, phase, req, out_receipt, deck_tables_update_table_cells);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS:
    return checked<openxml_cmd_deck_merge_table_cells_t>(doc, op_id, phase, req, out_receipt, deck_tables_merge_table_cells);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS:
    return checked<openxml_cmd_deck_insert_table_rows_t>(doc, op_id, phase, req, out_receipt, deck_tables_insert_table_rows);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS:
    return checked<openxml_cmd_deck_delete_table_rows_t>(doc, op_id, phase, req, out_receipt, deck_tables_delete_table_rows);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS:
    return checked<openxml_cmd_deck_insert_table_columns_t>(doc, op_id, phase, req, out_receipt, deck_tables_insert_table_columns);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS:
    return checked<openxml_cmd_deck_delete_table_columns_t>(doc, op_id, phase, req, out_receipt, deck_tables_delete_table_columns);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE:
    return checked<openxml_cmd_deck_add_image_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_add_image);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE:
    return checked<openxml_cmd_deck_replace_image_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_replace_image);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP:
    return checked<openxml_cmd_deck_set_image_crop_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_set_image_crop);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT:
    return checked<openxml_cmd_deck_add_ole_object_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_add_ole_object);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART:
    return checked<openxml_cmd_deck_add_chart_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_add_chart);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA:
    return checked<openxml_cmd_deck_update_chart_data_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_update_chart_data);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART:
    return checked<openxml_cmd_deck_edit_smart_art_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_edit_smartart);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA:
    return checked<openxml_cmd_deck_add_av_media_t>(doc, op_id, phase, req, out_receipt, deck_media_charts_add_av_media);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES:
    return checked<openxml_cmd_deck_manage_slide_notes_t>(doc, op_id, phase, req, out_receipt, deck_review_delivery_manage_slide_notes);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION:
    return checked<openxml_cmd_deck_set_transition_t>(doc, op_id, phase, req, out_receipt, deck_review_delivery_set_transition);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION:
    return checked<openxml_cmd_deck_add_animation_t>(doc, op_id, phase, req, out_receipt, deck_review_delivery_add_animation);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS:
    return checked<openxml_cmd_deck_manage_comments_t>(doc, op_id, phase, req, out_receipt, deck_review_delivery_manage_comments);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION:
    return checked<openxml_cmd_deck_remove_animation_t>(doc, op_id, phase, req, out_receipt, deck_review_delivery_remove_animation);
#endif
#if 1
case OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES:
    return checked<openxml_cmd_package_set_core_properties_t>(doc, op_id, phase, req, out_receipt, package_set_core_properties);
#endif
#if 1
case OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO:
    return checked<openxml_cmd_package_remove_personal_info_t>(doc, op_id, phase, req, out_receipt, package_remove_personal_info);
#endif
#if 1
case OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS:
    return checked<openxml_cmd_package_remove_comments_t>(doc, op_id, phase, req, out_receipt, package_remove_comments);
#endif
#if 1
case OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML:
    return checked<openxml_cmd_package_write_part_xml_t>(doc, op_id, phase, req, out_receipt, package_write_part_xml);
#endif
#if 1
case OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE:
    return checked<openxml_cmd_package_add_image_resource_t>(doc, op_id, phase, req, out_receipt, package_add_image_resource);
#endif
