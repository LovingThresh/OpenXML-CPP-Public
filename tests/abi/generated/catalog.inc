{
    openxml_cmd_word_inspect_style_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.target_locator = string_value("run:0");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT, openxml_cmd_word_inspect_style_t, bad.target_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT, openxml_cmd_word_inspect_style_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.include_chain = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT, openxml_cmd_word_inspect_style_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.resolve_theme_rgba = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_INSPECT, 0, 0,
             "word.styles.inspect", "word.op:inspect_styles", "openxml_cmd_word_inspect_style_t");
}
{
    openxml_cmd_word_define_style_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.style_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.style_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.based_on = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.next_style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.line_spacing_rule = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.tab_stops = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.paragraph_format = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.borders = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.fill = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 26); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 27); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 28); bad.keep_next = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 29); bad.keep_lines = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 30); bad.widow_control = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 31); bad.page_break_before = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, openxml_cmd_word_define_style_t, bad.present_bits[0] |= (UINT64_C(1) << 32); bad.suppress_numbering = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_DEFINE_STYLE, 1, 0,
             "word.styles.define_style", "word.op:define_style", "openxml_cmd_word_define_style_t");
}
{
    openxml_cmd_word_inspect_numbering_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, openxml_cmd_word_inspect_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, openxml_cmd_word_inspect_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.include_definitions = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, openxml_cmd_word_inspect_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.include_paragraphs = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, 0, 1,
             "word.styles.inspect_numbering", "word.op:inspect_numbering", "openxml_cmd_word_inspect_numbering_t");
}
{
    openxml_cmd_word_set_paragraph_numbering_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.block_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, openxml_cmd_word_set_paragraph_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, openxml_cmd_word_set_paragraph_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.block_ids.len = 1; bad.block_ids.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, openxml_cmd_word_set_paragraph_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.expected_content_hash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, openxml_cmd_word_set_paragraph_numbering_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.suppress_numbering = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, 1, 0,
             "word.styles.set_paragraph_numbering", "word.op:set_paragraph_numbering", "openxml_cmd_word_set_paragraph_numbering_t");
}
{
    openxml_cmd_word_list_fields_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_LIST_FIELDS, openxml_cmd_word_list_fields_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_LIST_FIELDS, openxml_cmd_word_list_fields_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.field_type = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STYLES_LIST_FIELDS, 0, 1,
             "word.styles.list_fields", "word.op:list_fields", "openxml_cmd_word_list_fields_t");
}
{
    openxml_cmd_word_move_field_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.field_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MOVE_FIELD, openxml_cmd_word_move_field_t, bad.field_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MOVE_FIELD, openxml_cmd_word_move_field_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MOVE_FIELD, openxml_cmd_word_move_field_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MOVE_FIELD, openxml_cmd_word_move_field_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.anchor_text = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STYLES_MOVE_FIELD, 1, 0,
             "word.styles.move_field", "word.op:move_field", "openxml_cmd_word_move_field_t");
}
{
    openxml_cmd_word_update_field_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.field_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.field_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.target_bookmark = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.switches.len = 1; bad.switches.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.instruction = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.cached_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.extract_trailing_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, openxml_cmd_word_update_field_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.evaluate = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_UPDATE_FIELD, 1, 0,
             "word.styles.update_field", "word.op:update_field", "openxml_cmd_word_update_field_t");
}
{
    openxml_cmd_word_validate_references_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, openxml_cmd_word_validate_references_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.check_stale_labels = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, 0, 1,
             "word.styles.validate_references", "word.op:validate_references", "openxml_cmd_word_validate_references_t");
}
{
    openxml_cmd_word_add_toc_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.title_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.title_style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.before = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.after = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.hyperlinks = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.show_page_numbers = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_TOC, openxml_cmd_word_add_toc_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.update_fields_on_open = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_ADD_TOC, 1, 1,
             "word.styles.add_toc", "word.op:add_toc", "openxml_cmd_word_add_toc_t");
}
{
    openxml_cmd_word_add_footnote_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.body_text = string_value("x");
    q.text = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, openxml_cmd_word_add_footnote_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, openxml_cmd_word_add_footnote_t, bad.body_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, openxml_cmd_word_add_footnote_t, bad.text = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, 1, 0,
             "word.styles.add_footnote", "word.op:add_footnote", "openxml_cmd_word_add_footnote_t");
}
{
    openxml_cmd_word_add_caption_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.cross_ref_target = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_CAPTION, openxml_cmd_word_add_caption_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_CAPTION, openxml_cmd_word_add_caption_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.description = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_CAPTION, openxml_cmd_word_add_caption_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.cross_ref_target = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_CAPTION, openxml_cmd_word_add_caption_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.cross_ref_prefix = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_ADD_CAPTION, openxml_cmd_word_add_caption_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.chapter_numbered = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_ADD_CAPTION, 1, 0,
             "word.styles.add_caption", "word.op:add_caption", "openxml_cmd_word_add_caption_t");
}
{
    openxml_cmd_word_inspect_notes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT_NOTES, openxml_cmd_word_inspect_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_INSPECT_NOTES, openxml_cmd_word_inspect_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.include_separators = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_INSPECT_NOTES, 0, 1,
             "word.styles.inspect_notes", "", "openxml_cmd_word_inspect_notes_t");
}
{
    openxml_cmd_word_manage_notes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 5;
    q.action = 0;
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.body_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.present_bits[0] &= ~(UINT64_C(1) << 5));
    REJECT_FIELD(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, openxml_cmd_word_manage_notes_t, bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STYLES_MANAGE_NOTES, 1, 0,
             "word.styles.manage_notes", "", "openxml_cmd_word_manage_notes_t");
}
{
    openxml_cmd_word_add_paragraph_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.paragraph_format = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, openxml_cmd_word_add_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.track_revisions = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, 1, 1,
             "word.text.add_paragraph", "word.op:add_paragraph", "openxml_cmd_word_add_paragraph_t");
}
{
    openxml_cmd_word_add_heading_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 4;
    q.level = 1;
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_HEADING, openxml_cmd_word_add_heading_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_HEADING, openxml_cmd_word_add_heading_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_HEADING, openxml_cmd_word_add_heading_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_HEADING, openxml_cmd_word_add_heading_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_HEADING, openxml_cmd_word_add_heading_t, bad.present_bits[0] &= ~(UINT64_C(1) << 4));
    EXERCISE(OPENXML_OP_WORD_TEXT_ADD_HEADING, 1, 0,
             "word.text.add_heading", "word.op:add_heading", "openxml_cmd_word_add_heading_t");
}
{
    openxml_cmd_word_set_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.block_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.expected_content_hash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.prepend_runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.append_runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_SET_TEXT, openxml_cmd_word_set_text_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.track_revisions = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_SET_TEXT, 1, 0,
             "word.text.set_text", "word.op:set_text", "openxml_cmd_word_set_text_t");
}
{
    openxml_cmd_word_replace_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 3;
    q.old = string_value("x");
    q.replacement = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text_occurrence = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.expected_content_hash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.old = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.replacement = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.interpret_escapes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, openxml_cmd_word_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.track_revisions = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_REPLACE_TEXT, 1, 0,
             "word.text.replace_text", "word.op:replace_text", "openxml_cmd_word_replace_text_t");
}
{
    openxml_cmd_word_format_text_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.format = &object_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text_occurrence = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.expected_content_hash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.format = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.paragraph_format = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.underline = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.highlight = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.borders = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 16); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 17); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 18); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 19); bad.strike = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 20); bad.hidden = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 21); bad.page_break_before = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, openxml_cmd_word_format_text_range_t, bad.present_bits[0] |= (UINT64_C(1) << 22); bad.suppress_numbering = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, 1, 0,
             "word.text.format_text_range", "word.op:format_text_range", "openxml_cmd_word_format_text_range_t");
}
{
    openxml_cmd_word_apply_style_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.block_id = string_value("x");
    q.style = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_APPLY_STYLE, openxml_cmd_word_apply_style_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_APPLY_STYLE, openxml_cmd_word_apply_style_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.block_ids.len = 1; bad.block_ids.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_APPLY_STYLE, openxml_cmd_word_apply_style_t, bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_APPLY_STYLE, openxml_cmd_word_apply_style_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.clear_direct_formatting = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_APPLY_STYLE, 1, 0,
             "word.text.apply_style", "word.op:apply_style", "openxml_cmd_word_apply_style_t");
}
{
    openxml_cmd_word_add_list_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.items = &array_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_LIST, openxml_cmd_word_add_list_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_LIST, openxml_cmd_word_add_list_t, bad.items = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_LIST, openxml_cmd_word_add_list_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.number_format = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_LIST, openxml_cmd_word_add_list_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_LIST, openxml_cmd_word_add_list_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.position = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TEXT_ADD_LIST, 1, 0,
             "word.text.add_list", "word.op:add_list", "openxml_cmd_word_add_list_t");
}
{
    openxml_cmd_word_add_markdown_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.markdown = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, openxml_cmd_word_add_markdown_t, bad.markdown = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, openxml_cmd_word_add_markdown_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.style_map = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, openxml_cmd_word_add_markdown_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, openxml_cmd_word_add_markdown_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.position = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, 1, 0,
             "word.text.add_markdown", "word.op:add_markdown", "openxml_cmd_word_add_markdown_t");
}
{
    openxml_cmd_word_inspect_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, openxml_cmd_word_inspect_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, openxml_cmd_word_inspect_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.story = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, openxml_cmd_word_inspect_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, openxml_cmd_word_inspect_text_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.include_inline_tokens = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, 0, 1,
             "word.text.inspect_text", "word.op:inspect_text", "openxml_cmd_word_inspect_text_t");
}
{
    openxml_cmd_word_manage_hyperlinks_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.url = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.new_anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, openxml_cmd_word_manage_hyperlinks_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, 1, 1,
             "word.text.manage_hyperlinks", "word.op:manage_hyperlinks", "openxml_cmd_word_manage_hyperlinks_t");
}
{
    openxml_cmd_word_replace_textbox_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.old = string_value("x");
    q.replacement = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, openxml_cmd_word_replace_textbox_text_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, openxml_cmd_word_replace_textbox_text_t, bad.old = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, openxml_cmd_word_replace_textbox_text_t, bad.replacement = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, openxml_cmd_word_replace_textbox_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.match_case = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, 1, 0,
             "word.text.replace_textbox_text", "", "openxml_cmd_word_replace_textbox_text_t");
}
{
    openxml_cmd_word_add_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.col_widths_emu.len = 1; bad.col_widths_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.row_heights_emu.len = 1; bad.row_heights_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.row_height_rule = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.borders = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.header_row = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_ADD_TABLE, openxml_cmd_word_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.repeat_header = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TABLES_ADD_TABLE, 1, 1,
             "word.tables.add_table", "word.op:add_table", "openxml_cmd_word_add_table_t");
}
{
    openxml_cmd_word_inspect_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSPECT_TABLE, openxml_cmd_word_inspect_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.table_id = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TABLES_INSPECT_TABLE, 0, 1,
             "word.tables.inspect_table", "word.op:inspect_table", "openxml_cmd_word_inspect_table_t");
}
{
    openxml_cmd_word_update_table_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    q.cells = &array_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_word_update_table_cells_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_word_update_table_cells_t, bad.cells = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_word_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.row_heights_emu.len = 1; bad.row_heights_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_word_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.row_height_rule = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, 1, 0,
             "word.tables.update_table_cells", "word.op:update_table_cells", "openxml_cmd_word_update_table_cells_t");
}
{
    openxml_cmd_word_insert_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_locator = string_value("table:0");
    q.insert_at_col0 = 0;
    q.col_count = 1;
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.table_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.col_widths_emu.len = 1; bad.col_widths_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.initial_cell_texts.len = 1; bad.initial_cell_texts.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.col_count = 0);
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.copy_adjacent_style = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.adjust_table_grid = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, openxml_cmd_word_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.merge_conflict_policy = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, 1, 0,
             "word.table.insert_columns", "word.op:insert_table_columns", "openxml_cmd_word_insert_columns_t");
}
{
    openxml_cmd_word_insert_table_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, openxml_cmd_word_insert_table_rows_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, openxml_cmd_word_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.values = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, openxml_cmd_word_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.row_height_rule = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, openxml_cmd_word_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, openxml_cmd_word_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.count = 0);
    EXERCISE(OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, 1, 0,
             "word.tables.insert_table_rows", "word.op:insert_table_rows", "openxml_cmd_word_insert_table_rows_t");
}
{
    openxml_cmd_word_delete_table_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS, openxml_cmd_word_delete_table_rows_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS, openxml_cmd_word_delete_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.rows = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS, openxml_cmd_word_delete_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.index_row0 = 1048576);
    EXERCISE(OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS, 1, 0,
             "word.tables.delete_table_rows", "word.op:delete_table_rows", "openxml_cmd_word_delete_table_rows_t");
}
{
    openxml_cmd_word_delete_table_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.index_col0 = 1;
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_word_delete_table_columns_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_word_delete_table_columns_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_word_delete_table_columns_t, bad.index_col0 = 16384);
    EXERCISE(OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS, 1, 0,
             "word.tables.delete_table_columns", "word.op:delete_table_columns", "openxml_cmd_word_delete_table_columns_t");
}
{
    openxml_cmd_word_merge_table_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.start_row0 = 1;
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.start_col0 = 1;
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.end_row0 = 1;
    q.present_bits[0] |= UINT64_C(1) << 3;
    q.end_col0 = 1;
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.start_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.start_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 2));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.end_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 3));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.end_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.discard_content = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, openxml_cmd_word_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.allow_overwrite_existing_merge = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, 1, 0,
             "word.tables.merge_table_cells", "word.op:merge_table_cells", "openxml_cmd_word_merge_table_cells_t");
}
{
    openxml_cmd_word_split_table_cell_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.table_id = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.index_row0 = 1;
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.index_col0 = 1;
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.table_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.index_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.target_rows = 0);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.target_cols = 0);
    REJECT_FIELD(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, openxml_cmd_word_split_table_cell_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.distribute_content = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, 1, 0,
             "word.tables.split_table_cell", "", "openxml_cmd_word_split_table_cell_t");
}
{
    openxml_cmd_word_set_header_footer_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 4;
    q.different_first_page = OPENXML_TRIBOOL_YES;
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, openxml_cmd_word_set_header_footer_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, openxml_cmd_word_set_header_footer_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.header = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, openxml_cmd_word_set_header_footer_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.footer = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, openxml_cmd_word_set_header_footer_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.different_first_page = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, openxml_cmd_word_set_header_footer_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.clear_existing = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, 1, 0,
             "word.layout.set_header_footer", "word.op:set_header_footer", "openxml_cmd_word_set_header_footer_t");
}
{
    openxml_cmd_word_configure_section_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.break_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.page_size = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.orientation = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.margins = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.page_borders = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, openxml_cmd_word_configure_section_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, 1, 1,
             "word.layout.configure_section", "word.op:configure_section", "openxml_cmd_word_configure_section_t");
}
{
    openxml_cmd_word_add_page_break_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK, openxml_cmd_word_add_page_break_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK, openxml_cmd_word_add_page_break_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK, openxml_cmd_word_add_page_break_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.position = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK, 1, 1,
             "word.layout.add_page_break", "word.op:add_page_break", "openxml_cmd_word_add_page_break_t");
}
{
    openxml_cmd_word_add_watermark_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.text = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.opacity_pct100k = 100001);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.diagonal = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, openxml_cmd_word_add_watermark_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.washout = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, 1, 0,
             "word.layout.add_watermark", "word.op:add_watermark", "openxml_cmd_word_add_watermark_t");
}
{
    openxml_cmd_word_inspect_layout_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT, openxml_cmd_word_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.include_headers_footers = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT, openxml_cmd_word_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.include_theme = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT, 0, 1,
             "word.layout.inspect_layout", "word.op:inspect_layout", "openxml_cmd_word_inspect_layout_t");
}
{
    openxml_cmd_word_add_image_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source_resource = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.fallback_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.svg_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.alt_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.wrap_mode = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, openxml_cmd_word_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.floating = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_MEDIA_ADD_IMAGE, 1, 0,
             "word.media.add_image", "word.op:add_image", "openxml_cmd_word_add_image_t");
}
{
    openxml_cmd_word_extract_images_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES, openxml_cmd_word_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.image_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES, openxml_cmd_word_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES, 0, 1,
             "word.media.extract_images", "word.op:extract_images", "openxml_cmd_word_extract_images_t");
}
{
    openxml_cmd_word_add_drawing_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.paragraphs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.preset = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.fill = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.borders = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.alt_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.insets = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 17); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, openxml_cmd_word_add_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 18); bad.italic = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_MEDIA_ADD_DRAWING, 1, 1,
             "word.media.add_drawing", "word.op:add_drawing", "openxml_cmd_word_add_drawing_t");
}
{
    openxml_cmd_word_add_chart_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.categories = strings;
    q.series = &array_tree;
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_CHART, openxml_cmd_word_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_CHART, openxml_cmd_word_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_CHART, openxml_cmd_word_add_chart_t, bad.categories.len = 1; bad.categories.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_CHART, openxml_cmd_word_add_chart_t, bad.series = NULL);
    EXERCISE(OPENXML_OP_WORD_MEDIA_ADD_CHART, 1, 0,
             "word.media.add_chart", "word.op:add_chart", "openxml_cmd_word_add_chart_t");
}
{
    openxml_cmd_word_add_equation_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.omml_xml = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_EQUATION, openxml_cmd_word_add_equation_t, bad.omml_xml = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_MEDIA_ADD_EQUATION, 1, 0,
             "word.media.add_equation", "word.op:add_equation", "openxml_cmd_word_add_equation_t");
}
{
    openxml_cmd_word_add_ole_object_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = bytes;
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data.len = 1; bad.data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.file_name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.extension = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.content_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, openxml_cmd_word_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.label_text = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT, 1, 0,
             "word.media.add_ole_object", "word.op:add_ole_object", "openxml_cmd_word_add_ole_object_t");
}
{
    openxml_cmd_word_insert_drawing_tree_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.anchor_locator = string_value("p:0");
    q.drawing = &object_tree;
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE, openxml_cmd_word_insert_drawing_tree_t, bad.anchor_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE, openxml_cmd_word_insert_drawing_tree_t, bad.drawing = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE, openxml_cmd_word_insert_drawing_tree_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.bounds = NULL);
    EXERCISE(OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE, 1, 0,
             "word.media.insert_drawing_tree", "", "openxml_cmd_word_insert_drawing_tree_t");
}
{
    openxml_cmd_word_format_drawing_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.dash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.line_cap = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.start_arrow = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.end_arrow = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, openxml_cmd_word_format_drawing_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.opacity_pct100k = 100001);
    EXERCISE(OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, 1, 0,
             "word.media.format_drawing", "", "openxml_cmd_word_format_drawing_t");
}
{
    openxml_cmd_word_insert_omml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.anchor_locator = string_value("p:0");
    q.tree = &math;
    q.insert_position = 0;
    REJECT_FIELD(OPENXML_OP_WORD_MATH_INSERT_OMML, openxml_cmd_word_insert_omml_t, bad.anchor_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_MATH_INSERT_OMML, openxml_cmd_word_insert_omml_t, bad.tree = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_MATH_INSERT_OMML, openxml_cmd_word_insert_omml_t, bad.insert_position = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_MATH_INSERT_OMML, 1, 0,
             "word.math.insert_omml", "", "openxml_cmd_word_insert_omml_t");
}
{
    openxml_cmd_word_add_comment_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.block_id = string_value("x");
    q.text = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.quote = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.expected_content_hash = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.initials = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.timestamp_utc = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, openxml_cmd_word_add_comment_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.allow_overlap = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_ADD_COMMENT, 1, 0,
             "word.review.add_comment", "word.op:add_comment", "openxml_cmd_word_add_comment_t");
}
{
    openxml_cmd_word_manage_comments_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 5;
    q.action = 0;
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.initials = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.timestamp_utc = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] &= ~(UINT64_C(1) << 5));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, openxml_cmd_word_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.done = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS, 1, 0,
             "word.review.manage_comments", "word.op:manage_comments", "openxml_cmd_word_manage_comments_t");
}
{
    openxml_cmd_word_set_track_revisions_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.enabled = OPENXML_TRIBOOL_YES;
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS, openxml_cmd_word_set_track_revisions_t, bad.enabled = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS, 1, 0,
             "word.review.set_track_revisions", "word.op:set_track_revisions", "openxml_cmd_word_set_track_revisions_t");
}
{
    openxml_cmd_word_manage_revisions_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.action = 0;
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, openxml_cmd_word_manage_revisions_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.revision_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, openxml_cmd_word_manage_revisions_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.revision_ids.len = 1; bad.revision_ids.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, openxml_cmd_word_manage_revisions_t, bad.present_bits[0] &= ~(UINT64_C(1) << 2));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, openxml_cmd_word_manage_revisions_t, bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, 1, 0,
             "word.review.manage_revisions", "word.op:manage_revisions", "openxml_cmd_word_manage_revisions_t");
}
{
    openxml_cmd_word_protect_document_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT, openxml_cmd_word_protect_document_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT, openxml_cmd_word_protect_document_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.enforce = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT, openxml_cmd_word_protect_document_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.allow_formatting = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT, 1, 1,
             "word.review.protect_document", "word.op:protect_document", "openxml_cmd_word_protect_document_t");
}
{
    openxml_cmd_word_add_document_task_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.comment_id = string_value("x");
    q.assignee = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK, openxml_cmd_word_add_document_task_t, bad.comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK, openxml_cmd_word_add_document_task_t, bad.assignee = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK, openxml_cmd_word_add_document_task_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.due_utc = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK, 1, 0,
             "word.review.add_document_task", "", "openxml_cmd_word_add_document_task_t");
}
{
    openxml_cmd_word_update_document_task_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.task_id = string_value("x");
    q.done = OPENXML_TRIBOOL_YES;
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK, openxml_cmd_word_update_document_task_t, bad.task_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK, openxml_cmd_word_update_document_task_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.assignee = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK, openxml_cmd_word_update_document_task_t, bad.done = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK, 1, 0,
             "word.review.update_document_task", "", "openxml_cmd_word_update_document_task_t");
}
{
    openxml_cmd_word_delete_block_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.block_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, openxml_cmd_word_delete_block_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, openxml_cmd_word_delete_block_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.block_ids.len = 1; bad.block_ids.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, openxml_cmd_word_delete_block_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.range = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, openxml_cmd_word_delete_block_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, openxml_cmd_word_delete_block_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.track_revisions = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, 1, 0,
             "word.structure.delete_block", "word.op:delete_block", "openxml_cmd_word_delete_block_t");
}
{
    openxml_cmd_word_move_block_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.block_id = string_value("x");
    q.anchor = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK, openxml_cmd_word_move_block_t, bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK, openxml_cmd_word_move_block_t, bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK, openxml_cmd_word_move_block_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.position = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK, 1, 0,
             "word.structure.move_block", "word.op:move_block", "openxml_cmd_word_move_block_t");
}
{
    openxml_cmd_word_split_paragraph_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.block_id = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.block_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.bookmark_split_policy = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.second_style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.second_paragraph_format = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.second_prepend_runs = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, openxml_cmd_word_split_paragraph_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.expected_content_hash = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, 1, 0,
             "word.structure.split_paragraph", "word.op:split_paragraph", "openxml_cmd_word_split_paragraph_t");
}
{
    openxml_cmd_word_list_bookmarks_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS, openxml_cmd_word_list_bookmarks_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.scope = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS, 0, 1,
             "word.structure.list_bookmarks", "word.op:list_bookmarks", "openxml_cmd_word_list_bookmarks_t");
}
{
    openxml_cmd_word_replace_bookmark_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    q.text = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.preserve_first_run_formatting = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.allow_internal_bookmarks = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.allow_inside_field = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.allow_column_range = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.allow_duplicate_name = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.keep_text = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.update_references = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, openxml_cmd_word_replace_bookmark_text_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.new_name = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, 1, 0,
             "word.structure.replace_bookmark_text", "word.op:replace_bookmark_text", "openxml_cmd_word_replace_bookmark_text_t");
}
{
    openxml_cmd_word_set_custom_property_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY, openxml_cmd_word_set_custom_property_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY, openxml_cmd_word_set_custom_property_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.value = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY, openxml_cmd_word_set_custom_property_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY, 1, 0,
             "word.structure.set_custom_property", "word.op:set_custom_property", "openxml_cmd_word_set_custom_property_t");
}
{
    openxml_cmd_word_merge_documents_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.source_data = bytes;
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, openxml_cmd_word_merge_documents_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.source_data.len = 1; bad.source_data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, openxml_cmd_word_merge_documents_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.source_path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, openxml_cmd_word_merge_documents_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.anchor = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, openxml_cmd_word_merge_documents_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.position = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, openxml_cmd_word_merge_documents_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.insert_page_break = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, 1, 0,
             "word.structure.merge_documents", "word.op:merge_documents", "openxml_cmd_word_merge_documents_t");
}
{
    openxml_cmd_word_fill_content_control_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.tag = string_value("x");
    q.value = &object_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL, openxml_cmd_word_fill_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.tag = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL, openxml_cmd_word_fill_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.alias = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL, openxml_cmd_word_fill_content_control_t, bad.value = NULL);
    EXERCISE(OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL, 1, 0,
             "word.templates.fill_content_control", "word.op:fill_content_control", "openxml_cmd_word_fill_content_control_t");
}
{
    openxml_cmd_word_add_content_control_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.tag = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, openxml_cmd_word_add_content_control_t, bad.tag = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, openxml_cmd_word_add_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.alias = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, openxml_cmd_word_add_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, openxml_cmd_word_add_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, openxml_cmd_word_add_content_control_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.items = NULL);
    EXERCISE(OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL, 1, 0,
             "word.templates.add_content_control", "word.op:add_content_control", "openxml_cmd_word_add_content_control_t");
}
{
    openxml_cmd_word_fill_template_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = &object_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, openxml_cmd_word_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, openxml_cmd_word_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.tables = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, openxml_cmd_word_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.open_delimiter = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, openxml_cmd_word_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.close_delimiter = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, 1, 0,
             "word.templates.fill_template", "word.op:fill_template", "openxml_cmd_word_fill_template_t");
}
{
    openxml_cmd_word_mail_merge_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.data = &array_tree;
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, openxml_cmd_word_mail_merge_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, openxml_cmd_word_mail_merge_t, bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, openxml_cmd_word_mail_merge_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.regions = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, openxml_cmd_word_mail_merge_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.empty_region = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, openxml_cmd_word_mail_merge_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.unmatched_field = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE, 1, 0,
             "word.templates.mail_merge", "word.op:mail_merge", "openxml_cmd_word_mail_merge_t");
}
{
    openxml_cmd_word_manage_custom_xml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.xml = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML, openxml_cmd_word_manage_custom_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.xml = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML, openxml_cmd_word_manage_custom_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.data.len = 1; bad.data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML, openxml_cmd_word_manage_custom_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML, 1, 0,
             "word.templates.manage_custom_xml", "word.op:manage_custom_xml", "openxml_cmd_word_manage_custom_xml_t");
}
{
    openxml_cmd_word_read_story_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.story = string_value("x");
    REJECT_FIELD(OPENXML_OP_WORD_STORIES_READ_STORY, openxml_cmd_word_read_story_t, bad.story = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_WORD_STORIES_READ_STORY, openxml_cmd_word_read_story_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.part_uri = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_STORIES_READ_STORY, 0, 0,
             "word.stories.read_story", "", "openxml_cmd_word_read_story_t");
}
{
    openxml_cmd_word_inspect_omml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.anchor_locator = string_value("p:0");
    REJECT_FIELD(OPENXML_OP_WORD_MATH_INSPECT_OMML, openxml_cmd_word_inspect_omml_t, bad.anchor_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_WORD_MATH_INSPECT_OMML, 0, 0,
             "word.math.inspect_omml", "", "openxml_cmd_word_inspect_omml_t");
}
{
    openxml_cmd_sheet_append_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.values = &matrix_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_APPEND_ROWS, openxml_cmd_sheet_append_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_APPEND_ROWS, openxml_cmd_sheet_append_rows_t, bad.values = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_APPEND_ROWS, openxml_cmd_sheet_append_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.start_col0 = 16384);
    EXERCISE(OPENXML_OP_SHEET_CELLS_APPEND_ROWS, 1, 0,
             "sheet.cells.append_rows", "sheet.op:append_rows", "openxml_cmd_sheet_append_rows_t");
}
{
    openxml_sheet_matrix_write_req_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.sheet_locator = string_value("sheet:0");
    q.cells = cells;
    q.start_row0 = 1;
    q.start_col0 = 1;
    q.row_count = 1;
    q.col_count = 1;
    q.exec_mode = 0;
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.cells.len = 1; bad.cells.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.exec_mode = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.calc_trigger = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.preserve_existing_style = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, openxml_sheet_matrix_write_req_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.clear_spill_blockers = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, 1, 0,
             "sheet.cells.write_matrix", "sheet.op:set_cells", "openxml_sheet_matrix_write_req_t");
}
{
    openxml_cmd_sheet_clear_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, openxml_cmd_sheet_clear_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, openxml_cmd_sheet_clear_range_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, openxml_cmd_sheet_clear_range_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.scope = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, 1, 0,
             "sheet.cells.clear_range", "sheet.op:clear_range", "openxml_cmd_sheet_clear_range_t");
}
{
    openxml_cmd_sheet_unmerge_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1:B1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS, openxml_cmd_sheet_unmerge_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS, openxml_cmd_sheet_unmerge_cells_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS, openxml_cmd_sheet_unmerge_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.kind = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS, 1, 0,
             "sheet.cells.unmerge_cells", "sheet.op:unmerge_cells", "openxml_cmd_sheet_unmerge_cells_t");
}
{
    openxml_cmd_sheet_merge_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1:B1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_MERGE_CELLS, openxml_cmd_sheet_merge_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_MERGE_CELLS, openxml_cmd_sheet_merge_cells_t, bad.range = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_CELLS_MERGE_CELLS, 1, 0,
             "sheet.cells.merge_cells", "sheet.op:merge_cells", "openxml_cmd_sheet_merge_cells_t");
}
{
    openxml_cmd_sheet_copy_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source = string_value("A1");
    q.destination = string_value("B1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.source = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.destination = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.copy_values = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.copy_formulas = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.copy_formats = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_COPY_RANGE, openxml_cmd_sheet_copy_range_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.adjust_formulas = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_COPY_RANGE, 1, 0,
             "sheet.cells.copy_range", "sheet.op:copy_range", "openxml_cmd_sheet_copy_range_t");
}
{
    openxml_cmd_sheet_move_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source = string_value("A1");
    q.destination = string_value("B1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_MOVE_RANGE, openxml_cmd_sheet_move_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_MOVE_RANGE, openxml_cmd_sheet_move_range_t, bad.source = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_MOVE_RANGE, openxml_cmd_sheet_move_range_t, bad.destination = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_CELLS_MOVE_RANGE, 1, 0,
             "sheet.cells.move_range", "sheet.op:move_range", "openxml_cmd_sheet_move_range_t");
}
{
    openxml_cmd_sheet_set_hyperlink_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.cell = string_value("A1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.url = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.target_sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.target_ref = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.display_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, openxml_cmd_sheet_set_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.tooltip = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, 1, 0,
             "sheet.cells.set_hyperlink", "sheet.op:set_hyperlink", "openxml_cmd_sheet_set_hyperlink_t");
}
{
    openxml_cmd_sheet_read_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.resolve = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.calculated = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.include_style_id = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_READ_RANGE, openxml_cmd_sheet_read_range_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.include_styles = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_READ_RANGE, 0, 0,
             "sheet.cells.read_range", "sheet.op:read_range", "openxml_cmd_sheet_read_range_t");
}
{
    openxml_cmd_sheet_fill_template_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.data = &object_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE, openxml_cmd_sheet_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE, openxml_cmd_sheet_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE, openxml_cmd_sheet_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.tables = NULL);
    EXERCISE(OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE, 1, 0,
             "sheet.cells.fill_template", "sheet.op:fill_template", "openxml_cmd_sheet_fill_template_t");
}
{
    openxml_cmd_sheet_replace_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.old = string_value("x");
    q.replacement = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.old = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.replacement = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, openxml_cmd_sheet_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.match_entire_cell = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, 1, 0,
             "sheet.cells.replace_text", "sheet.op:replace_text", "openxml_cmd_sheet_replace_text_t");
}
{
    openxml_cmd_sheet_stream_write_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.path = string_value("x");
    q.sheets = &array_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, openxml_cmd_sheet_stream_write_t, bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, openxml_cmd_sheet_stream_write_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.string_storage = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, openxml_cmd_sheet_stream_write_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.styles = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, openxml_cmd_sheet_stream_write_t, bad.sheets = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, openxml_cmd_sheet_stream_write_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.overwrite = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_STREAM_WRITE, 1, 0,
             "sheet.cells.stream_write", "sheet.op:stream_write", "openxml_cmd_sheet_stream_write_t");
}
{
    openxml_cmd_sheet_stream_read_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.path = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_READ, openxml_cmd_sheet_stream_read_t, bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_READ, openxml_cmd_sheet_stream_read_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_READ, openxml_cmd_sheet_stream_read_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.start_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_READ, openxml_cmd_sheet_stream_read_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_CELLS_STREAM_READ, openxml_cmd_sheet_stream_read_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.include_empty = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_CELLS_STREAM_READ, 0, 0,
             "sheet.cells.stream_read", "sheet.op:stream_read", "openxml_cmd_sheet_stream_read_t");
}
{
    openxml_cmd_sheet_add_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, openxml_cmd_sheet_add_sheet_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, openxml_cmd_sheet_add_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.position = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, 1, 0,
             "sheet.workbook.add_sheet", "sheet.op:add_sheet", "openxml_cmd_sheet_add_sheet_t");
}
{
    openxml_cmd_sheet_rename_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.sheet_locator = string_value("sheet:0");
    q.new_name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, openxml_cmd_sheet_rename_sheet_t, bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, openxml_cmd_sheet_rename_sheet_t, bad.new_name = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, 1, 0,
             "sheet.workbook.rename_sheet", "sheet.op:rename_sheet", "openxml_cmd_sheet_rename_sheet_t");
}
{
    openxml_cmd_sheet_delete_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.sheet_locator = string_value("sheet:0");
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, openxml_cmd_sheet_delete_sheet_t, bad.sheet_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, 1, 0,
             "sheet.workbook.delete_sheet", "sheet.op:delete_sheet", "openxml_cmd_sheet_delete_sheet_t");
}
{
    openxml_cmd_sheet_set_sheet_properties_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES, openxml_cmd_sheet_set_sheet_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES, openxml_cmd_sheet_set_sheet_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.visibility = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES, 1, 1,
             "sheet.workbook.set_sheet_properties", "sheet.op:set_sheet_properties", "openxml_cmd_sheet_set_sheet_properties_t");
}
{
    openxml_cmd_sheet_set_workbook_view_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW, openxml_cmd_sheet_set_workbook_view_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.active_sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW, openxml_cmd_sheet_set_workbook_view_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.calc_mode = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW, openxml_cmd_sheet_set_workbook_view_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.full_calc_on_load = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW, 1, 1,
             "sheet.workbook.set_workbook_view", "sheet.op:set_workbook_view", "openxml_cmd_sheet_set_workbook_view_t");
}
{
    openxml_cmd_sheet_move_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.from_index = 1;
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.to_index = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, openxml_cmd_sheet_move_sheet_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, openxml_cmd_sheet_move_sheet_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, 1, 0,
             "sheet.workbook.move_sheet", "sheet.op:move_sheet", "openxml_cmd_sheet_move_sheet_t");
}
{
    openxml_cmd_sheet_copy_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.new_name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, openxml_cmd_sheet_copy_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.source_sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, openxml_cmd_sheet_copy_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, openxml_cmd_sheet_copy_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.source_data.len = 1; bad.source_data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, openxml_cmd_sheet_copy_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.source_path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, openxml_cmd_sheet_copy_sheet_t, bad.new_name = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, 1, 0,
             "sheet.workbook.copy_sheet", "sheet.op:copy_sheet", "openxml_cmd_sheet_copy_sheet_t");
}
{
    openxml_cmd_sheet_set_formula_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.formula = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.formula = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.cached_value = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.formula_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.spill_range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.cached_values = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.array = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, openxml_cmd_sheet_set_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.dynamic_array = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, 1, 0,
             "sheet.formulas.set_formula", "sheet.op:set_formula", "openxml_cmd_sheet_set_formula_t");
}
{
    openxml_cmd_sheet_fill_formula_down_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, openxml_cmd_sheet_fill_formula_down_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, openxml_cmd_sheet_fill_formula_down_t, bad.source = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, openxml_cmd_sheet_fill_formula_down_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.count = 0);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, openxml_cmd_sheet_fill_formula_down_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.until_row0 = 1048576);
    EXERCISE(OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, 1, 0,
             "sheet.formulas.fill_formula_down", "sheet.op:fill_formula_down", "openxml_cmd_sheet_fill_formula_down_t");
}
{
    openxml_cmd_sheet_calculate_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_CALCULATE, openxml_cmd_sheet_calculate_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_CALCULATE, openxml_cmd_sheet_calculate_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.cells = NULL);
    EXERCISE(OPENXML_OP_SHEET_FORMULAS_CALCULATE, 1, 1,
             "sheet.formulas.calculate", "sheet.op:calculate", "openxml_cmd_sheet_calculate_t");
}
{
    openxml_cmd_sheet_manage_defined_names_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, openxml_cmd_sheet_manage_defined_names_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, openxml_cmd_sheet_manage_defined_names_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.formula = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, openxml_cmd_sheet_manage_defined_names_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.sheet_scope = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, openxml_cmd_sheet_manage_defined_names_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, openxml_cmd_sheet_manage_defined_names_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.hidden = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, 1, 0,
             "sheet.formulas.manage_defined_names", "sheet.op:manage_defined_names", "openxml_cmd_sheet_manage_defined_names_t");
}
{
    openxml_cmd_sheet_inspect_formula_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.cell = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, openxml_cmd_sheet_inspect_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, openxml_cmd_sheet_inspect_formula_t, bad.cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, openxml_cmd_sheet_inspect_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.formula = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, openxml_cmd_sheet_inspect_formula_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, 0, 0,
             "sheet.formulas.inspect_formula", "sheet.op:inspect_formula", "openxml_cmd_sheet_inspect_formula_t");
}
{
    openxml_cmd_sheet_insert_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.index_row0 = 1;
    q.count = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, openxml_cmd_sheet_insert_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, openxml_cmd_sheet_insert_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.copy_format_from = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, openxml_cmd_sheet_insert_rows_t, bad.present_bits[0] &= ~(UINT64_C(1) << 2));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, openxml_cmd_sheet_insert_rows_t, bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, openxml_cmd_sheet_insert_rows_t, bad.count = 0);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, 1, 0,
             "sheet.structure.insert_rows", "sheet.op:insert_rows", "openxml_cmd_sheet_insert_rows_t");
}
{
    openxml_cmd_sheet_delete_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.index_row0 = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, openxml_cmd_sheet_delete_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, openxml_cmd_sheet_delete_rows_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, openxml_cmd_sheet_delete_rows_t, bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, openxml_cmd_sheet_delete_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.count = 0);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, 1, 0,
             "sheet.structure.delete_rows", "sheet.op:delete_rows", "openxml_cmd_sheet_delete_rows_t");
}
{
    openxml_cmd_sheet_set_row_col_state_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.axis = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.start = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.axis = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.hidden = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.collapsed = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.summary_below = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, openxml_cmd_sheet_set_row_col_state_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.summary_right = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, 1, 0,
             "sheet.structure.set_row_col_state", "sheet.op:set_row_col_state", "openxml_cmd_sheet_set_row_col_state_t");
}
{
    openxml_cmd_sheet_insert_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.index_col0 = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, openxml_cmd_sheet_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, openxml_cmd_sheet_insert_columns_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, openxml_cmd_sheet_insert_columns_t, bad.index_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, openxml_cmd_sheet_insert_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.count = 0);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, 1, 0,
             "sheet.structure.insert_columns", "sheet.op:insert_columns", "openxml_cmd_sheet_insert_columns_t");
}
{
    openxml_cmd_sheet_delete_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.index_col0 = 1;
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, openxml_cmd_sheet_delete_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, openxml_cmd_sheet_delete_columns_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, openxml_cmd_sheet_delete_columns_t, bad.index_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, openxml_cmd_sheet_delete_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.count = 0);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, 1, 0,
             "sheet.structure.delete_columns", "sheet.op:delete_columns", "openxml_cmd_sheet_delete_columns_t");
}
{
    openxml_cmd_sheet_set_dimensions_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, openxml_cmd_sheet_set_dimensions_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, openxml_cmd_sheet_set_dimensions_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.row_heights_emu.len = 1; bad.row_heights_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, openxml_cmd_sheet_set_dimensions_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.column_widths_emu.len = 1; bad.column_widths_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, openxml_cmd_sheet_set_dimensions_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.auto_fit_columns = NULL);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, 1, 1,
             "sheet.structure.set_dimensions", "sheet.op:set_dimensions", "openxml_cmd_sheet_set_dimensions_t");
}
{
    openxml_cmd_sheet_freeze_panes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES, openxml_cmd_sheet_freeze_panes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES, 1, 1,
             "sheet.structure.freeze_panes", "sheet.op:freeze_panes", "openxml_cmd_sheet_freeze_panes_t");
}
{
    openxml_cmd_sheet_inspect_layout_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, openxml_cmd_sheet_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, openxml_cmd_sheet_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.row_range.len = 1; bad.row_range.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, openxml_cmd_sheet_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.col_range.len = 1; bad.col_range.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, openxml_cmd_sheet_inspect_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.include_print = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, 0, 1,
             "sheet.structure.inspect_layout", "sheet.op:inspect_layout", "openxml_cmd_sheet_inspect_layout_t");
}
{
    openxml_cmd_sheet_add_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("x");
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.totals_row = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.has_header = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.show_row_stripes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.show_column_stripes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.show_first_column = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_ADD_TABLE, openxml_cmd_sheet_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.show_last_column = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_TABLES_ADD_TABLE, 1, 0,
             "sheet.tables.add_table", "sheet.op:add_table", "openxml_cmd_sheet_add_table_t");
}
{
    openxml_cmd_sheet_resize_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    q.range = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, openxml_cmd_sheet_resize_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, openxml_cmd_sheet_resize_table_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, openxml_cmd_sheet_resize_table_t, bad.range = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, 1, 0,
             "sheet.tables.resize_table", "sheet.op:resize_table", "openxml_cmd_sheet_resize_table_t");
}
{
    openxml_cmd_sheet_rename_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    q.new_name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RENAME_TABLE, openxml_cmd_sheet_rename_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RENAME_TABLE, openxml_cmd_sheet_rename_table_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RENAME_TABLE, openxml_cmd_sheet_rename_table_t, bad.new_name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_RENAME_TABLE, openxml_cmd_sheet_rename_table_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.new_display_name = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_TABLES_RENAME_TABLE, 1, 0,
             "sheet.tables.rename_table", "sheet.op:rename_table", "openxml_cmd_sheet_rename_table_t");
}
{
    openxml_cmd_sheet_bind_table_data_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    q.rows = &array_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, openxml_cmd_sheet_bind_table_data_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, openxml_cmd_sheet_bind_table_data_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, openxml_cmd_sheet_bind_table_data_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.headers.len = 1; bad.headers.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, openxml_cmd_sheet_bind_table_data_t, bad.rows = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, openxml_cmd_sheet_bind_table_data_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.auto_resize = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, 1, 0,
             "sheet.tables.bind_table_data", "sheet.op:bind_table_data", "openxml_cmd_sheet_bind_table_data_t");
}
{
    openxml_cmd_sheet_read_table_data_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA, openxml_cmd_sheet_read_table_data_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA, openxml_cmd_sheet_read_table_data_t, bad.name = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA, 0, 0,
             "sheet.tables.read_table_data", "sheet.op:read_table_data", "openxml_cmd_sheet_read_table_data_t");
}
{
    openxml_cmd_sheet_set_style_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1");
    q.style = &object_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_STYLE, openxml_cmd_sheet_set_style_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_STYLE, openxml_cmd_sheet_set_style_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_STYLE, openxml_cmd_sheet_set_style_t, bad.style = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_STYLE, openxml_cmd_sheet_set_style_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.clear_existing = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_FORMATTING_SET_STYLE, 1, 0,
             "sheet.formatting.set_style", "sheet.op:set_style", "openxml_cmd_sheet_set_style_t");
}
{
    openxml_cmd_sheet_set_number_format_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("A1");
    q.format_code = string_value("0.00");
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT, openxml_cmd_sheet_set_number_format_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT, openxml_cmd_sheet_set_number_format_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT, openxml_cmd_sheet_set_number_format_t, bad.format_code = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT, 1, 0,
             "sheet.formatting.set_number_format", "sheet.op:set_number_format", "openxml_cmd_sheet_set_number_format_t");
}
{
    openxml_cmd_sheet_inspect_styles_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.scope = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.resolve = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.used_only = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, openxml_cmd_sheet_inspect_styles_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.sparse = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, 0, 1,
             "sheet.formatting.inspect_styles", "sheet.op:inspect_styles", "openxml_cmd_sheet_inspect_styles_t");
}
{
    openxml_cmd_sheet_set_autofilter_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, openxml_cmd_sheet_set_autofilter_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, openxml_cmd_sheet_set_autofilter_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, openxml_cmd_sheet_set_autofilter_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.filter_values = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, openxml_cmd_sheet_set_autofilter_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.custom_rule = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, openxml_cmd_sheet_set_autofilter_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.clear = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, 1, 1,
             "sheet.analysis.set_autofilter", "sheet.op:set_autofilter", "openxml_cmd_sheet_set_autofilter_t");
}
{
    openxml_cmd_sheet_sort_range_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("x");
    q.keys = &array_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, openxml_cmd_sheet_sort_range_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, openxml_cmd_sheet_sort_range_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, openxml_cmd_sheet_sort_range_t, bad.keys = NULL);
    EXERCISE(OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, 1, 0,
             "sheet.analysis.sort_range", "sheet.op:sort_range", "openxml_cmd_sheet_sort_range_t");
}
{
    openxml_cmd_sheet_add_data_validation_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 12;
    q.audit = OPENXML_TRIBOOL_YES;
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.items = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.list_range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.formula1 = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.formula2 = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.comparison = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.input_title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.input_message = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.error_title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.error_message = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.kind = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.audit = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.allow_blank = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, openxml_cmd_sheet_add_data_validation_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.show_dropdown = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, 1, 0,
             "sheet.analysis.add_data_validation", "sheet.op:add_data_validation", "openxml_cmd_sheet_add_data_validation_t");
}
{
    openxml_cmd_sheet_add_conditional_format_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.range = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.comparison = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.formula1 = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.formula2 = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.fill = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.icon_set = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.show_value = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, openxml_cmd_sheet_add_conditional_format_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.reverse = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, 1, 0,
             "sheet.analysis.add_conditional_format", "sheet.op:add_conditional_format", "openxml_cmd_sheet_add_conditional_format_t");
}
{
    openxml_cmd_sheet_inspect_objects_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS, openxml_cmd_sheet_inspect_objects_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS, openxml_cmd_sheet_inspect_objects_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.categories.len = 1; bad.categories.ptr = NULL);
    EXERCISE(OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS, 0, 1,
             "sheet.analysis.inspect_objects", "sheet.op:inspect_objects", "openxml_cmd_sheet_inspect_objects_t");
}
{
    openxml_cmd_sheet_protect_sheet_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.password = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.scope = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.lock_structure = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.lock_windows = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.select_locked_cells = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.select_unlocked_cells = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.format_cells = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.sort = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, openxml_cmd_sheet_protect_sheet_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.autofilter = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, 1, 1,
             "sheet.print_protect.protect_sheet", "sheet.op:protect_sheet", "openxml_cmd_sheet_protect_sheet_t");
}
{
    openxml_cmd_sheet_configure_print_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.paper_size = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.orientation = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.print_area = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.print_title_rows = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.print_title_cols = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.header_footer = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.print_options = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.row_page_breaks = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.col_page_breaks = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.black_and_white = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.draft = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, openxml_cmd_sheet_configure_print_t, bad.present_bits[0] |= (UINT64_C(1) << 16); bad.clear_page_breaks = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, 1, 1,
             "sheet.print_protect.configure_print", "sheet.op:configure_print", "openxml_cmd_sheet_configure_print_t");
}
{
    openxml_cmd_sheet_manage_notes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, openxml_cmd_sheet_manage_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.visible = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, 1, 1,
             "sheet.review_media.manage_notes", "sheet.op:manage_notes", "openxml_cmd_sheet_manage_notes_t");
}
{
    openxml_cmd_sheet_manage_threaded_comments_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.parent_comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.timestamp_utc = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, openxml_cmd_sheet_manage_threaded_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.done = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, 1, 1,
             "sheet.review_media.manage_threaded_comments", "sheet.op:manage_threaded_comments", "openxml_cmd_sheet_manage_threaded_comments_t");
}
{
    openxml_cmd_sheet_add_chart_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.series = &array_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.secondary_chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.anchor = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.legend = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.series = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.secondary_series = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.data_labels = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.value_axis = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.category_axis = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, openxml_cmd_sheet_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.secondary_value_axis = NULL);
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, 1, 0,
             "sheet.review_media.add_chart", "sheet.op:add_chart", "openxml_cmd_sheet_add_chart_t");
}
{
    openxml_cmd_sheet_add_image_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source_resource = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.fallback_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.svg_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.anchor = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, openxml_cmd_sheet_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.alt_text = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, 1, 0,
             "sheet.review_media.add_image", "sheet.op:add_image", "openxml_cmd_sheet_add_image_t");
}
{
    openxml_cmd_sheet_extract_images_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES, openxml_cmd_sheet_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.image_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES, openxml_cmd_sheet_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES, 0, 1,
             "sheet.review_media.extract_images", "sheet.op:extract_images", "openxml_cmd_sheet_extract_images_t");
}
{
    openxml_cmd_sheet_inspect_chart_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, openxml_cmd_sheet_inspect_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, openxml_cmd_sheet_inspect_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.chart_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, 0, 1,
             "sheet.review_media.inspect_chart", "", "openxml_cmd_sheet_inspect_chart_t");
}
{
    openxml_cmd_sheet_update_chart_data_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.chart_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.chart_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.secondary_chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.legend = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.categories.len = 1; bad.categories.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.series = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.secondary_series = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.data_labels = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.value_axis = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.category_axis = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, openxml_cmd_sheet_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.secondary_value_axis = NULL);
    EXERCISE(OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, 1, 0,
             "sheet.review_media.update_chart_data", "", "openxml_cmd_sheet_update_chart_data_t");
}
{
    openxml_cmd_sheet_add_pivot_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.name = string_value("x");
    q.source_range = string_value("x");
    q.target_cell = string_value("x");
    q.values = &array_tree;
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.source_sheet = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.source_range = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.target_cell = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.rows.len = 1; bad.rows.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.columns.len = 1; bad.columns.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.values = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.filters.len = 1; bad.filters.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.show_row_grand_totals = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, openxml_cmd_sheet_add_pivot_table_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.show_col_grand_totals = UINT8_MAX);
    EXERCISE(OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE, 1, 0,
             "sheet.pivot.add_pivot_table", "", "openxml_cmd_sheet_add_pivot_table_t");
}
{
    openxml_cmd_sheet_inspect_pivot_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT, openxml_cmd_sheet_inspect_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT, openxml_cmd_sheet_inspect_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.name = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT, 0, 1,
             "sheet.pivot.inspect_pivot", "", "openxml_cmd_sheet_inspect_pivot_t");
}
{
    openxml_cmd_sheet_refresh_pivot_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, openxml_cmd_sheet_refresh_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.sheet_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, openxml_cmd_sheet_refresh_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, openxml_cmd_sheet_refresh_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.source_sheet = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, openxml_cmd_sheet_refresh_pivot_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.source_range = string_value("\x01"));
    EXERCISE(OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, 1, 1,
             "sheet.pivot.refresh_pivot", "", "openxml_cmd_sheet_refresh_pivot_t");
}
{
    openxml_cmd_deck_add_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_ADD_SLIDE, openxml_cmd_deck_add_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.layout = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_ADD_SLIDE, openxml_cmd_deck_add_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.position = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_ADD_SLIDE, openxml_cmd_deck_add_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.after = NULL);
    EXERCISE(OPENXML_OP_DECK_SLIDES_ADD_SLIDE, 1, 1,
             "deck.slides.add_slide", "deck.op:add_slide", "openxml_cmd_deck_add_slide_t");
}
{
    openxml_cmd_deck_duplicate_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, openxml_cmd_deck_duplicate_slide_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, openxml_cmd_deck_duplicate_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.position = NULL);
    EXERCISE(OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, 1, 0,
             "deck.slides.duplicate_slide", "deck.op:duplicate_slide", "openxml_cmd_deck_duplicate_slide_t");
}
{
    openxml_cmd_deck_delete_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, openxml_cmd_deck_delete_slide_t, bad.slide_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, 1, 0,
             "deck.slides.delete_slide", "deck.op:delete_slide", "openxml_cmd_deck_delete_slide_t");
}
{
    openxml_cmd_deck_move_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, openxml_cmd_deck_move_slide_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, openxml_cmd_deck_move_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.after = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, openxml_cmd_deck_move_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.before = NULL);
    EXERCISE(OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, 1, 0,
             "deck.slides.move_slide", "deck.op:move_slide", "openxml_cmd_deck_move_slide_t");
}
{
    openxml_cmd_deck_import_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.source_data = bytes;
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, openxml_cmd_deck_import_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.source_data.len = 1; bad.source_data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, openxml_cmd_deck_import_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.source_path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, openxml_cmd_deck_import_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.source_slides = NULL);
    EXERCISE(OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, 1, 0,
             "deck.slides.import_slide", "deck.op:import_slide", "openxml_cmd_deck_import_slide_t");
}
{
    openxml_cmd_deck_set_slide_size_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, openxml_cmd_deck_set_slide_size_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.preset = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, 1, 1,
             "deck.slides.set_slide_size", "deck.op:set_slide_size", "openxml_cmd_deck_set_slide_size_t");
}
{
    openxml_cmd_deck_set_slide_hidden_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.hidden = OPENXML_TRIBOOL_YES;
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, openxml_cmd_deck_set_slide_hidden_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, openxml_cmd_deck_set_slide_hidden_t, bad.hidden = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, 1, 0,
             "deck.slides.set_slide_hidden", "deck.op:set_slide_hidden", "openxml_cmd_deck_set_slide_hidden_t");
}
{
    openxml_cmd_deck_set_slide_background_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, openxml_cmd_deck_set_slide_background_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, openxml_cmd_deck_set_slide_background_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, openxml_cmd_deck_set_slide_background_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.start = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, openxml_cmd_deck_set_slide_background_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.end = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, openxml_cmd_deck_set_slide_background_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.alpha_pct100k = 100001);
    EXERCISE(OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, 1, 0,
             "deck.slides.set_slide_background", "deck.op:set_slide_background", "openxml_cmd_deck_set_slide_background_t");
}
{
    openxml_cmd_deck_list_layouts_t q = {0};
    q.hdr.struct_size = sizeof(q);
    EXERCISE(OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS, 0, 1,
             "deck.slides.list_layouts", "deck.op:list_layouts", "openxml_cmd_deck_list_layouts_t");
}
{
    openxml_cmd_deck_inspect_theme_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_THEME, openxml_cmd_deck_inspect_theme_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.include_placeholders = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_THEME, openxml_cmd_deck_inspect_theme_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.include_text_styles = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SLIDES_INSPECT_THEME, 0, 1,
             "deck.slides.inspect_theme", "deck.op:inspect_theme", "openxml_cmd_deck_inspect_theme_t");
}
{
    openxml_cmd_deck_inspect_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.shape_ids.len = 1; bad.shape_ids.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.include_background = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.include_shapes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.include_text_runs = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.include_notes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.include_comments = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.include_transition = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, openxml_cmd_deck_inspect_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.include_animations = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, 0, 0,
             "deck.slides.inspect_slide", "deck.op:inspect_slide", "openxml_cmd_deck_inspect_slide_t");
}
{
    openxml_cmd_deck_set_theme_colors_fonts_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.theme_name = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.master_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.theme_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.theme_name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.colors = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.major_latin_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.major_east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.major_complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.minor_latin_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.minor_east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, openxml_cmd_deck_set_theme_colors_fonts_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.minor_complex_script_font = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS, 1, 0,
             "deck.slides.set_theme_colors_fonts", "", "openxml_cmd_deck_set_theme_colors_fonts_t");
}
{
    openxml_cmd_deck_edit_master_layout_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.master_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.master_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.layout_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.background_kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.background_start = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.background_end = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.text_styles = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.background_alpha_pct100k = 100001);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.show_master_shapes = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, openxml_cmd_deck_edit_master_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.preserve = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT, 1, 0,
             "deck.slides.edit_master_layout", "", "openxml_cmd_deck_edit_master_layout_t");
}
{
    openxml_cmd_deck_clone_layout_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.source_layout_locator = string_value("x");
    q.name = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.source_layout_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.target_master_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.type_attr = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.preserve = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, openxml_cmd_deck_clone_layout_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.show_master_shapes = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT, 1, 0,
             "deck.slides.clone_layout", "", "openxml_cmd_deck_clone_layout_t");
}
{
    openxml_cmd_deck_set_placeholder_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.placeholder_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, openxml_cmd_deck_set_placeholder_text_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, openxml_cmd_deck_set_placeholder_text_t, bad.placeholder_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, openxml_cmd_deck_set_placeholder_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, openxml_cmd_deck_set_placeholder_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.paragraphs = NULL);
    EXERCISE(OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, 1, 0,
             "deck.text.set_placeholder_text", "deck.op:set_placeholder_text", "openxml_cmd_deck_set_placeholder_text_t");
}
{
    openxml_cmd_deck_set_shape_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.paragraphs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.underline = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.word_wrap = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.auto_fit = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.insets = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.bullet = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.text_body = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.body_pr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 16); bad.style = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 19); bad.append = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 20); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 21); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, openxml_cmd_deck_set_shape_text_t, bad.present_bits[0] |= (UINT64_C(1) << 22); bad.strike = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, 1, 0,
             "deck.text.set_shape_text", "deck.op:set_shape_text", "openxml_cmd_deck_set_shape_text_t");
}
{
    openxml_cmd_deck_read_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_READ_TEXT, openxml_cmd_deck_read_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_READ_TEXT, openxml_cmd_deck_read_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.query = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_READ_TEXT, openxml_cmd_deck_read_text_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_READ_TEXT, openxml_cmd_deck_read_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.include_tables = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_TEXT_READ_TEXT, 0, 1,
             "deck.text.read_text", "deck.op:read_text", "openxml_cmd_deck_read_text_t");
}
{
    openxml_cmd_deck_replace_text_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.old = string_value("x");
    q.replacement = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.old = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.replacement = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.match_case = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, openxml_cmd_deck_replace_text_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.whole_word = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_TEXT_REPLACE_TEXT, 1, 0,
             "deck.text.replace_text", "deck.op:replace_text", "openxml_cmd_deck_replace_text_t");
}
{
    openxml_cmd_deck_add_text_box_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.paragraphs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.underline = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.word_wrap = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.auto_fit = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.insets = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.bullet = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.shadow = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 16); bad.text_body = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 17); bad.body_pr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 18); bad.style = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 21); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 22); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, openxml_cmd_deck_add_text_box_t, bad.present_bits[0] |= (UINT64_C(1) << 23); bad.strike = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, 1, 0,
             "deck.text.add_text_box", "deck.op:add_text_box", "openxml_cmd_deck_add_text_box_t");
}
{
    openxml_cmd_deck_fill_template_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = &object_tree;
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_FILL_TEMPLATE, openxml_cmd_deck_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_FILL_TEMPLATE, openxml_cmd_deck_fill_template_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.slides = NULL);
    EXERCISE(OPENXML_OP_DECK_TEXT_FILL_TEMPLATE, 1, 0,
             "deck.text.fill_template", "deck.op:fill_template", "openxml_cmd_deck_fill_template_t");
}
{
    openxml_cmd_deck_bind_slide_data_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slides = &array_tree;
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA, openxml_cmd_deck_bind_slide_data_t, bad.slides = NULL);
    EXERCISE(OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA, 1, 0,
             "deck.text.bind_slide_data", "deck.op:bind_slide_data", "openxml_cmd_deck_bind_slide_data_t");
}
{
    openxml_cmd_deck_set_list_style_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.bullet = &object_tree;
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_LIST_STYLE, openxml_cmd_deck_set_list_style_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_LIST_STYLE, openxml_cmd_deck_set_list_style_t, bad.bullet = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TEXT_SET_LIST_STYLE, openxml_cmd_deck_set_list_style_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.paragraph_indices = NULL);
    EXERCISE(OPENXML_OP_DECK_TEXT_SET_LIST_STYLE, 1, 0,
             "deck.text.set_list_style", "deck.op:set_list_style", "openxml_cmd_deck_set_list_style_t");
}
{
    openxml_cmd_deck_add_shape_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.preset = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.fill = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.line = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.paragraphs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.runs = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 9); bad.east_asia_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.complex_script_font = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.underline = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.vertical_alignment = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.word_wrap = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 15); bad.auto_fit = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 16); bad.insets = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 17); bad.bullet = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 18); bad.shadow = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 19); bad.text_body = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 20); bad.body_pr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 21); bad.style = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 30); bad.adjustments = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 24); bad.bold = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 25); bad.italic = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, openxml_cmd_deck_add_shape_t, bad.present_bits[0] |= (UINT64_C(1) << 26); bad.strike = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, 1, 0,
             "deck.shapes_layout.add_shape", "deck.op:add_shape", "openxml_cmd_deck_add_shape_t");
}
{
    openxml_cmd_deck_set_shape_fill_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL, openxml_cmd_deck_set_shape_fill_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL, openxml_cmd_deck_set_shape_fill_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.fill = NULL);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL, 1, 0,
             "deck.shapes_layout.set_shape_fill", "deck.op:set_shape_fill", "openxml_cmd_deck_set_shape_fill_t");
}
{
    openxml_cmd_deck_set_shape_shadow_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.shadow = &object_tree;
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW, openxml_cmd_deck_set_shape_shadow_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW, openxml_cmd_deck_set_shape_shadow_t, bad.shadow = NULL);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW, 1, 0,
             "deck.shapes_layout.set_shape_shadow", "deck.op:set_shape_shadow", "openxml_cmd_deck_set_shape_shadow_t");
}
{
    openxml_cmd_deck_set_shape_geometry_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, openxml_cmd_deck_set_shape_geometry_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, openxml_cmd_deck_set_shape_geometry_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, openxml_cmd_deck_set_shape_geometry_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.flip_h = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, openxml_cmd_deck_set_shape_geometry_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.flip_v = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, 1, 0,
             "deck.shapes_layout.set_shape_geometry", "deck.op:set_shape_geometry", "openxml_cmd_deck_set_shape_geometry_t");
}
{
    openxml_cmd_deck_delete_shape_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, openxml_cmd_deck_delete_shape_t, bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, 1, 0,
             "deck.shapes_layout.delete_shape", "deck.op:delete_shape", "openxml_cmd_deck_delete_shape_t");
}
{
    openxml_cmd_deck_group_shapes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shapes = strings;
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES, openxml_cmd_deck_group_shapes_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES, openxml_cmd_deck_group_shapes_t, bad.shapes.len = 1; bad.shapes.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES, openxml_cmd_deck_group_shapes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.name = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES, 1, 0,
             "deck.shapes_layout.group_shapes", "deck.op:group_shapes", "openxml_cmd_deck_group_shapes_t");
}
{
    openxml_cmd_deck_ungroup_shape_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE, openxml_cmd_deck_ungroup_shape_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE, openxml_cmd_deck_ungroup_shape_t, bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE, 1, 0,
             "deck.shapes_layout.ungroup_shape", "deck.op:ungroup_shape", "openxml_cmd_deck_ungroup_shape_t");
}
{
    openxml_cmd_deck_add_connector_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.start = &object_tree;
    q.end = &object_tree;
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.preset = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.start = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.end = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.line = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.start_arrow = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, openxml_cmd_deck_add_connector_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.end_arrow = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR, 1, 0,
             "deck.shapes_layout.add_connector", "deck.op:add_connector", "openxml_cmd_deck_add_connector_t");
}
{
    openxml_cmd_deck_bind_connector_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.start = &object_tree;
    q.end = &object_tree;
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.connector_id = 1;
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR, openxml_cmd_deck_bind_connector_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR, openxml_cmd_deck_bind_connector_t, bad.start = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR, openxml_cmd_deck_bind_connector_t, bad.end = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR, openxml_cmd_deck_bind_connector_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR, 1, 0,
             "deck.shapes_layout.bind_connector", "deck.op:bind_connector", "openxml_cmd_deck_bind_connector_t");
}
{
    openxml_cmd_deck_align_shapes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shapes = strings;
    q.kind = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, openxml_cmd_deck_align_shapes_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, openxml_cmd_deck_align_shapes_t, bad.shapes.len = 1; bad.shapes.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, openxml_cmd_deck_align_shapes_t, bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, openxml_cmd_deck_align_shapes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.reference = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, 1, 0,
             "deck.shapes_layout.align_shapes", "deck.op:align_shapes", "openxml_cmd_deck_align_shapes_t");
}
{
    openxml_cmd_deck_set_shape_hyperlink_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.kind = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, openxml_cmd_deck_set_shape_hyperlink_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, openxml_cmd_deck_set_shape_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, openxml_cmd_deck_set_shape_hyperlink_t, bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, openxml_cmd_deck_set_shape_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.url = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, openxml_cmd_deck_set_shape_hyperlink_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.tooltip = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, 1, 0,
             "deck.shapes_layout.set_shape_hyperlink", "deck.op:set_shape_hyperlink", "openxml_cmd_deck_set_shape_hyperlink_t");
}
{
    openxml_cmd_deck_set_shape_zorder_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.action = 0;
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, openxml_cmd_deck_set_shape_zorder_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, openxml_cmd_deck_set_shape_zorder_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, openxml_cmd_deck_set_shape_zorder_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, openxml_cmd_deck_set_shape_zorder_t, bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, 1, 0,
             "deck.shapes_layout.set_shape_zorder", "deck.op:set_shape_zorder", "openxml_cmd_deck_set_shape_zorder_t");
}
{
    openxml_cmd_deck_set_shape_metadata_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, openxml_cmd_deck_set_shape_metadata_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, openxml_cmd_deck_set_shape_metadata_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, openxml_cmd_deck_set_shape_metadata_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.alt_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, openxml_cmd_deck_set_shape_metadata_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, openxml_cmd_deck_set_shape_metadata_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.hidden = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, 1, 0,
             "deck.shapes_layout.set_shape_metadata", "deck.op:set_shape_metadata", "openxml_cmd_deck_set_shape_metadata_t");
}
{
    openxml_cmd_deck_add_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.data = &array_tree;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_ADD_TABLE, openxml_cmd_deck_add_table_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_ADD_TABLE, openxml_cmd_deck_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_ADD_TABLE, openxml_cmd_deck_add_table_t, bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_ADD_TABLE, openxml_cmd_deck_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.style = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_ADD_TABLE, openxml_cmd_deck_add_table_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.header_row = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_TABLES_ADD_TABLE, 1, 0,
             "deck.tables.add_table", "deck.op:add_table", "openxml_cmd_deck_add_table_t");
}
{
    openxml_cmd_deck_update_table_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = &array_tree;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.col_widths_emu.len = 1; bad.col_widths_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.row_heights_emu.len = 1; bad.row_heights_emu.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.cell_styles = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.start_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, openxml_cmd_deck_update_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.start_col0 = 16384);
    EXERCISE(OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, 1, 0,
             "deck.tables.update_table_cells", "deck.op:update_table_cells", "openxml_cmd_deck_update_table_cells_t");
}
{
    openxml_cmd_deck_merge_table_cells_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.start_row0 = 1;
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.start_col0 = 1;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.start_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.start_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.end_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.end_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.row_span = 0);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, openxml_cmd_deck_merge_table_cells_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.col_span = 0);
    EXERCISE(OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, 1, 0,
             "deck.tables.merge_table_cells", "deck.op:merge_table_cells", "openxml_cmd_deck_merge_table_cells_t");
}
{
    openxml_cmd_deck_insert_table_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.rows = &array_tree;
    q.present_bits[0] |= UINT64_C(1) << 3;
    q.index_row0 = 1;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.rows = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.merge_policy = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.present_bits[0] &= ~(UINT64_C(1) << 3));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, openxml_cmd_deck_insert_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.copy_style_from_row0 = 1048576);
    EXERCISE(OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, 1, 0,
             "deck.tables.insert_table_rows", "deck.op:insert_table_rows", "openxml_cmd_deck_insert_table_rows_t");
}
{
    openxml_cmd_deck_delete_table_rows_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 2;
    q.index_row0 = 1;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.merge_policy = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.present_bits[0] &= ~(UINT64_C(1) << 2));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.index_row0 = 1048576);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, openxml_cmd_deck_delete_table_rows_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.count = 0);
    EXERCISE(OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, 1, 0,
             "deck.tables.delete_table_rows", "deck.op:delete_table_rows", "openxml_cmd_deck_delete_table_rows_t");
}
{
    openxml_cmd_deck_insert_table_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, openxml_cmd_deck_insert_table_columns_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, openxml_cmd_deck_insert_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, openxml_cmd_deck_insert_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.values = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, openxml_cmd_deck_insert_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.index_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, openxml_cmd_deck_insert_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.count = 0);
    EXERCISE(OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, 1, 0,
             "deck.tables.insert_table_columns", "deck.op:insert_table_columns", "openxml_cmd_deck_insert_table_columns_t");
}
{
    openxml_cmd_deck_delete_table_columns_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 1;
    q.index_col0 = 1;
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_deck_delete_table_columns_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_deck_delete_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_deck_delete_table_columns_t, bad.present_bits[0] &= ~(UINT64_C(1) << 1));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_deck_delete_table_columns_t, bad.index_col0 = 16384);
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, openxml_cmd_deck_delete_table_columns_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.count = 0);
    EXERCISE(OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, 1, 0,
             "deck.tables.delete_table_columns", "deck.op:delete_table_columns", "openxml_cmd_deck_delete_table_columns_t");
}
{
    openxml_cmd_deck_inspect_table_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSPECT_TABLE, openxml_cmd_deck_inspect_table_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_TABLES_INSPECT_TABLE, openxml_cmd_deck_inspect_table_t, bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_TABLES_INSPECT_TABLE, 0, 0,
             "deck.tables.inspect_table", "deck.op:inspect_table", "openxml_cmd_deck_inspect_table_t");
}
{
    openxml_cmd_deck_add_image_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.source_resource = string_value("x");
    q.bounds = &bounds;
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.fallback_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.svg_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, openxml_cmd_deck_add_image_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.alt_text = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, 1, 0,
             "deck.media_charts.add_image", "deck.op:add_image", "openxml_cmd_deck_add_image_t");
}
{
    openxml_cmd_deck_replace_image_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    q.source_resource = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE, openxml_cmd_deck_replace_image_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE, openxml_cmd_deck_replace_image_t, bad.source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE, openxml_cmd_deck_replace_image_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.fit = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE, 1, 0,
             "deck.media_charts.replace_image", "deck.op:replace_image", "openxml_cmd_deck_replace_image_t");
}
{
    openxml_cmd_deck_set_image_crop_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP, openxml_cmd_deck_set_image_crop_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP, openxml_cmd_deck_set_image_crop_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.slide_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP, 1, 0,
             "deck.media_charts.set_image_crop", "deck.op:set_image_crop", "openxml_cmd_deck_set_image_crop_t");
}
{
    openxml_cmd_deck_extract_images_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES, openxml_cmd_deck_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.image_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES, openxml_cmd_deck_extract_images_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES, 0, 1,
             "deck.media_charts.extract_images", "deck.op:extract_images", "openxml_cmd_deck_extract_images_t");
}
{
    openxml_cmd_deck_add_ole_object_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = bytes;
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data.len = 1; bad.data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.prog_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.extension = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.content_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.icon_source = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, openxml_cmd_deck_add_ole_object_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.show_as_icon = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT, 1, 0,
             "deck.media_charts.add_ole_object", "deck.op:add_ole_object", "openxml_cmd_deck_add_ole_object_t");
}
{
    openxml_cmd_deck_add_chart_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.bounds = &bounds;
    q.chart_type = string_value("x");
    q.categories = strings;
    q.series = &array_tree;
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.chart_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.categories.len = 1; bad.categories.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.series = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.legend = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.data_labels = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.value_axis = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.category_axis = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, openxml_cmd_deck_add_chart_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.title_overlay = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, 1, 0,
             "deck.media_charts.add_chart", "deck.op:add_chart", "openxml_cmd_deck_add_chart_t");
}
{
    openxml_cmd_deck_update_chart_data_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.categories.len = 1; bad.categories.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.series = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.legend = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.data_labels = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.value_axis = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.category_axis = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, openxml_cmd_deck_update_chart_data_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.title_overlay = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA, 1, 0,
             "deck.media_charts.update_chart_data", "deck.op:update_chart_data", "openxml_cmd_deck_update_chart_data_t");
}
{
    openxml_cmd_deck_inspect_chart_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART, openxml_cmd_deck_inspect_chart_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART, openxml_cmd_deck_inspect_chart_t, bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART, 0, 0,
             "deck.media_charts.inspect_chart", "deck.op:inspect_chart", "openxml_cmd_deck_inspect_chart_t");
}
{
    openxml_cmd_deck_inspect_smart_art_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART, openxml_cmd_deck_inspect_smart_art_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART, openxml_cmd_deck_inspect_smart_art_t, bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART, 0, 0,
             "deck.media_charts.inspect_smartart", "", "openxml_cmd_deck_inspect_smart_art_t");
}
{
    openxml_cmd_deck_edit_smart_art_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 10;
    q.action = 0;
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.node_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.parent_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.fill_hex = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.line_hex = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.text_hex = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.layout_kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] &= ~(UINT64_C(1) << 10));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.action = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, openxml_cmd_deck_edit_smart_art_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.delete_subtree = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART, 1, 0,
             "deck.media_charts.edit_smartart", "", "openxml_cmd_deck_edit_smart_art_t");
}
{
    openxml_cmd_deck_add_av_media_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = bytes;
    q.present_bits[0] |= UINT64_C(1) << 9;
    q.media_kind = 0;
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data.len = 1; bad.data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.poster_source_resource = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.extension = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.content_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.name = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.alt_text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 7); bad.bounds = NULL);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] &= ~(UINT64_C(1) << 9));
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.media_kind = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 10); bad.auto_play = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 11); bad.loop = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 12); bad.muted = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 13); bad.full_screen = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, openxml_cmd_deck_add_av_media_t, bad.present_bits[0] |= (UINT64_C(1) << 14); bad.show_when_stopped = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, 1, 0,
             "deck.media_charts.add_av_media", "", "openxml_cmd_deck_add_av_media_t");
}
{
    openxml_cmd_deck_manage_slide_notes_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES, openxml_cmd_deck_manage_slide_notes_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES, openxml_cmd_deck_manage_slide_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES, openxml_cmd_deck_manage_slide_notes_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES, 1, 0,
             "deck.review_delivery.manage_slide_notes", "deck.op:manage_slide_notes", "openxml_cmd_deck_manage_slide_notes_t");
}
{
    openxml_cmd_deck_set_transition_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.kind = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, openxml_cmd_deck_set_transition_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, openxml_cmd_deck_set_transition_t, bad.kind = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, openxml_cmd_deck_set_transition_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.speed = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, openxml_cmd_deck_set_transition_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.direction = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, 1, 0,
             "deck.review_delivery.set_transition", "deck.op:set_transition", "openxml_cmd_deck_set_transition_t");
}
{
    openxml_cmd_deck_add_animation_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, openxml_cmd_deck_add_animation_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, openxml_cmd_deck_add_animation_t, bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, openxml_cmd_deck_add_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.category = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, openxml_cmd_deck_add_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.effect = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, openxml_cmd_deck_add_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.trigger = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, 1, 0,
             "deck.review_delivery.add_animation", "deck.op:add_animation", "openxml_cmd_deck_add_animation_t");
}
{
    openxml_cmd_deck_manage_comments_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.text = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.author = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.initials = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.timestamp_utc = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.parent_comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.comment_id = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, openxml_cmd_deck_manage_comments_t, bad.present_bits[0] |= (UINT64_C(1) << 8); bad.action = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, 1, 0,
             "deck.review_delivery.manage_comments", "deck.op:manage_comments", "openxml_cmd_deck_manage_comments_t");
}
{
    openxml_cmd_deck_inspect_animations_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS, openxml_cmd_deck_inspect_animations_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS, openxml_cmd_deck_inspect_animations_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.shape_locator = string_value("\x01"));
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS, 0, 0,
             "deck.review_delivery.inspect_animations", "", "openxml_cmd_deck_inspect_animations_t");
}
{
    openxml_cmd_deck_remove_animation_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.slide_locator = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.shape_locator = string_value("x");
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, openxml_cmd_deck_remove_animation_t, bad.slide_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, openxml_cmd_deck_remove_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.shape_locator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, openxml_cmd_deck_remove_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.clear_all = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, openxml_cmd_deck_remove_animation_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.remove_transition = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, 1, 0,
             "deck.review_delivery.remove_animation", "", "openxml_cmd_deck_remove_animation_t");
}
{
    openxml_cmd_deck_read_slide_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.slide_index0 = 1;
    REJECT_FIELD(OPENXML_OP_DECK_READER_READ_SLIDE, openxml_cmd_deck_read_slide_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_DECK_READER_READ_SLIDE, openxml_cmd_deck_read_slide_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.include_notes = UINT8_MAX);
    EXERCISE(OPENXML_OP_DECK_READER_READ_SLIDE, 0, 0,
             "deck.reader.read_slide", "", "openxml_cmd_deck_read_slide_t");
}
{
    openxml_cmd_package_get_core_properties_t q = {0};
    q.hdr.struct_size = sizeof(q);
    EXERCISE(OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, 0, 1,
             "package.metadata.get_core_properties", "package.op:get_core_properties", "openxml_cmd_package_get_core_properties_t");
}
{
    openxml_cmd_package_set_core_properties_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.title = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.subject = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.creator = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.keywords = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 4); bad.description = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 5); bad.category = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, openxml_cmd_package_set_core_properties_t, bad.present_bits[0] |= (UINT64_C(1) << 6); bad.revision = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, 1, 1,
             "package.metadata.set_core_properties", "package.op:set_core_properties", "openxml_cmd_package_set_core_properties_t");
}
{
    openxml_cmd_package_remove_personal_info_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, openxml_cmd_package_remove_personal_info_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.anonymized_author = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, 1, 1,
             "package.metadata.remove_personal_info", "package.op:remove_personal_info", "openxml_cmd_package_remove_personal_info_t");
}
{
    openxml_cmd_package_remove_comments_t q = {0};
    q.hdr.struct_size = sizeof(q);
    EXERCISE(OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, 1, 1,
             "package.metadata.remove_comments", "package.op:remove_comments", "openxml_cmd_package_remove_comments_t");
}
{
    openxml_cmd_package_copy_package_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.path = string_value("x");
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE, openxml_cmd_package_copy_package_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE, openxml_cmd_package_copy_package_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.overwrite = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE, openxml_cmd_package_copy_package_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.output_memory = UINT8_MAX);
    EXERCISE(OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE, 0, 0,
             "package.metadata.copy_package", "package.op:copy_package", "openxml_cmd_package_copy_package_t");
}
{
    openxml_cmd_package_validate_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_VALIDATE, openxml_cmd_package_validate_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.scope = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_VALIDATE, openxml_cmd_package_validate_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.fail_on_error = UINT8_MAX);
    EXERCISE(OPENXML_OP_PACKAGE_INSPECT_VALIDATE, 0, 1,
             "package.inspect.validate", "package.op:validate", "openxml_cmd_package_validate_t");
}
{
    openxml_cmd_package_scan_placeholders_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, openxml_cmd_package_scan_placeholders_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.open_delimiter = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, openxml_cmd_package_scan_placeholders_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.close_delimiter = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, 0, 1,
             "package.inspect.scan_placeholders", "package.op:scan_placeholders", "openxml_cmd_package_scan_placeholders_t");
}
{
    openxml_cmd_package_list_parts_t q = {0};
    q.hdr.struct_size = sizeof(q);
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, openxml_cmd_package_list_parts_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.prefix = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, openxml_cmd_package_list_parts_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.content_type_contains = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS, 0, 1,
             "package.inspect.list_parts", "package.op:list_parts", "openxml_cmd_package_list_parts_t");
}
{
    openxml_cmd_package_read_part_xml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.part_uri = string_value("x");
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, openxml_cmd_package_read_part_xml_t, bad.part_uri = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, 0, 0,
             "package.inspect.read_part_xml", "package.op:read_part_xml", "openxml_cmd_package_read_part_xml_t");
}
{
    openxml_cmd_package_write_part_xml_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.part_uri = string_value("x");
    q.xml = string_value("x");
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, openxml_cmd_package_write_part_xml_t, bad.part_uri = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, openxml_cmd_package_write_part_xml_t, bad.xml = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, openxml_cmd_package_write_part_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.expected_sha256 = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, openxml_cmd_package_write_part_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.allow_opc_metadata = UINT8_MAX);
    REJECT_FIELD(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, openxml_cmd_package_write_part_xml_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.validate = UINT8_MAX);
    EXERCISE(OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, 1, 0,
             "package.inspect.write_part_xml", "package.op:write_part_xml", "openxml_cmd_package_write_part_xml_t");
}
{
    openxml_cmd_package_add_image_resource_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.data = bytes;
    REJECT_FIELD(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, openxml_cmd_package_add_image_resource_t, bad.present_bits[0] |= (UINT64_C(1) << 0); bad.data.len = 1; bad.data.ptr = NULL);
    REJECT_FIELD(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, openxml_cmd_package_add_image_resource_t, bad.present_bits[0] |= (UINT64_C(1) << 1); bad.path = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, openxml_cmd_package_add_image_resource_t, bad.present_bits[0] |= (UINT64_C(1) << 2); bad.mime_type = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, openxml_cmd_package_add_image_resource_t, bad.present_bits[0] |= (UINT64_C(1) << 3); bad.name = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, 1, 0,
             "package.resources.add_image_resource", "package.op:add_image_resource", "openxml_cmd_package_add_image_resource_t");
}
{
    openxml_cmd_package_open_flat_opc_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.xml = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.session = 0;
    REJECT_FIELD(OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC, openxml_cmd_package_open_flat_opc_t, bad.xml = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC, openxml_cmd_package_open_flat_opc_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC, openxml_cmd_package_open_flat_opc_t, bad.session = UINT8_MAX);
    EXERCISE(OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC, 1, 0,
             "package.flat.open_flat_opc", "", "openxml_cmd_package_open_flat_opc_t");
}
{
    openxml_cmd_package_save_flat_opc_t q = {0};
    q.hdr.struct_size = sizeof(q);
    EXERCISE(OPENXML_OP_PACKAGE_FLAT_SAVE_FLAT_OPC, 0, 1,
             "package.flat.save_flat_opc", "", "openxml_cmd_package_save_flat_opc_t");
}
{
    openxml_cmd_package_patch_intent_t q = {0};
    q.hdr.struct_size = sizeof(q);
    q.host_token = string_value("x");
    q.present_bits[0] |= UINT64_C(1) << 0;
    q.expected_revision = 1;
    q.selection_hash = string_value("x");
    REJECT_FIELD(OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT, openxml_cmd_package_patch_intent_t, bad.host_token = string_value("\x01"));
    REJECT_FIELD(OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT, openxml_cmd_package_patch_intent_t, bad.present_bits[0] &= ~(UINT64_C(1) << 0));
    REJECT_FIELD(OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT, openxml_cmd_package_patch_intent_t, bad.selection_hash = string_value("\x01"));
    EXERCISE(OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT, 0, 0,
             "package.live.patch_intent", "", "openxml_cmd_package_patch_intent_t");
}
