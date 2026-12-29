#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_INSPECT:
    return checked_query<openxml_cmd_word_inspect_style_t>(view, req, out, err, inspect);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING:
    return checked_query<openxml_cmd_word_inspect_numbering_t>(view, req, out, err, word_styles_inspect_numbering);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_LIST_FIELDS:
    return checked_query<openxml_cmd_word_list_fields_t>(view, req, out, err, word_styles_list_fields);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES:
    return checked_query<openxml_cmd_word_validate_references_t>(view, req, out, err, word_styles_validate_references);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STYLES_INSPECT_NOTES:
    return checked_query<openxml_cmd_word_inspect_notes_t>(view, req, out, err, word_styles_inspect_notes);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TEXT_INSPECT_TEXT:
    return checked_query<openxml_cmd_word_inspect_text_t>(view, req, out, err, word_text_inspect_text);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_TABLES_INSPECT_TABLE:
    return checked_query<openxml_cmd_word_inspect_table_t>(view, req, out, err, word_tables_inspect_table);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT:
    return checked_query<openxml_cmd_word_inspect_layout_t>(view, req, out, err, word_layout_inspect_layout);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES:
    return checked_query<openxml_cmd_word_extract_images_t>(view, req, out, err, word_media_extract_images);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS:
    return checked_query<openxml_cmd_word_list_bookmarks_t>(view, req, out, err, word_structure_list_bookmarks);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_STORIES_READ_STORY:
    return checked_query<openxml_cmd_word_read_story_t>(view, req, out, err, word_stories_read_story);
#endif
#if OPENXML_ENABLE_WORD
case OPENXML_OP_WORD_MATH_INSPECT_OMML:
    return checked_query<openxml_cmd_word_inspect_omml_t>(view, req, out, err, word_math_inspect_omml);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_READ_RANGE:
    return checked_query<openxml_cmd_sheet_read_range_t>(view, req, out, err, sheet_cells_read_range);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_CELLS_STREAM_READ:
    return checked_query<openxml_cmd_sheet_stream_read_t>(view, req, out, err, sheet_cells_stream_read);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA:
    return checked_query<openxml_cmd_sheet_inspect_formula_t>(view, req, out, err, sheet_formulas_inspect_formula);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT:
    return checked_query<openxml_cmd_sheet_inspect_layout_t>(view, req, out, err, sheet_structure_inspect_layout);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA:
    return checked_query<openxml_cmd_sheet_read_table_data_t>(view, req, out, err, sheet_tables_read_table_data);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES:
    return checked_query<openxml_cmd_sheet_inspect_styles_t>(view, req, out, err, sheet_formatting_inspect_styles);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS:
    return checked_query<openxml_cmd_sheet_inspect_objects_t>(view, req, out, err, sheet_analysis_inspect_objects);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES:
    return checked_query<openxml_cmd_sheet_extract_images_t>(view, req, out, err, sheet_review_media_extract_images);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART:
    return checked_query<openxml_cmd_sheet_inspect_chart_t>(view, req, out, err, sheet_review_media_inspect_chart);
#endif
#if OPENXML_ENABLE_SHEET
case OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT:
    return checked_query<openxml_cmd_sheet_inspect_pivot_t>(view, req, out, err, sheet_pivot_inspect_pivot);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS:
    return checked_query<openxml_cmd_deck_list_layouts_t>(view, req, out, err, deck_slides_list_layouts);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_INSPECT_THEME:
    return checked_query<openxml_cmd_deck_inspect_theme_t>(view, req, out, err, deck_slides_inspect_theme);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE:
    return checked_query<openxml_cmd_deck_inspect_slide_t>(view, req, out, err, deck_slides_inspect_slide);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TEXT_READ_TEXT:
    return checked_query<openxml_cmd_deck_read_text_t>(view, req, out, err, deck_text_read_text);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_TABLES_INSPECT_TABLE:
    return checked_query<openxml_cmd_deck_inspect_table_t>(view, req, out, err, deck_tables_inspect_table);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES:
    return checked_query<openxml_cmd_deck_extract_images_t>(view, req, out, err, deck_media_charts_extract_images);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART:
    return checked_query<openxml_cmd_deck_inspect_chart_t>(view, req, out, err, deck_media_charts_inspect_chart);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART:
    return checked_query<openxml_cmd_deck_inspect_smart_art_t>(view, req, out, err, deck_media_charts_inspect_smartart);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS:
    return checked_query<openxml_cmd_deck_inspect_animations_t>(view, req, out, err, deck_review_delivery_inspect_animations);
#endif
#if OPENXML_ENABLE_DECK
case OPENXML_OP_DECK_READER_READ_SLIDE:
    return checked_query<openxml_cmd_deck_read_slide_t>(view, req, out, err, deck_reader_read_slide);
#endif
#if 1
case OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES:
    return checked_query<openxml_cmd_package_get_core_properties_t>(view, req, out, err, package_get_core_properties);
#endif
#if 1
case OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE:
    return checked_query<openxml_cmd_package_copy_package_t>(view, req, out, err, package_copy_package);
#endif
#if 1
case OPENXML_OP_PACKAGE_INSPECT_VALIDATE:
    return checked_query<openxml_cmd_package_validate_t>(view, req, out, err, package_validate);
#endif
#if 1
case OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS:
    return checked_query<openxml_cmd_package_scan_placeholders_t>(view, req, out, err, package_scan_placeholders);
#endif
#if 1
case OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS:
    return checked_query<openxml_cmd_package_list_parts_t>(view, req, out, err, package_list_parts);
#endif
#if 1
case OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML:
    return checked_query<openxml_cmd_package_read_part_xml_t>(view, req, out, err, package_read_part_xml);
#endif
#if 1
case OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT:
    return checked_query<openxml_cmd_package_patch_intent_t>(view, req, out, err, package_live_patch_intent);
#endif
