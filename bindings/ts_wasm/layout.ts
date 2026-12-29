// Generated from abi_layout_wasm32.json and IDL presence bits.
export const pointerSize = 4;
export const hdr = {
  size: 8,
  offset: { struct_size: 0, abi_minor: 4, flags: 6 },
} as const;
export const str = {
  size: 16,
  offset: { ptr: 0, byte_len: 8, reserved: 12 },
} as const;
export const slice = {
  size: 16,
  offset: { ptr: 0, len: 8, elem_stride: 12 },
} as const;
export const OperationInfo = {
  size: 96,
  offset: { op_key: 0, partition: 16, legacy_name: 32, wire_name: 48, request_type: 64, op_id: 80, request_size: 84, payload_class: 88, mutates: 89, available: 90, min_abi_minor: 91, request_min_size: 92 },
} as const;
export const ValidationReport = {
  size: 32,
  offset: { historical: 0, current: 8, introduced: 16, reported: 24, truncated: 28 },
} as const;
export const EditReceipt = {
  size: 16,
  offset: { revision: 0, changed: 8, reserved: 12 },
} as const;
export const MatrixWriteReceipt = {
  size: 56,
  minSize: 56,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, revision: 24, processed: 32, failed_index0: 40, status: 48, reserved: 52 },
} as const;
export const CellValue = {
  size: 32,
  offset: { number_val: 0, text_or_formula: 8, style_xf_id: 24, kind: 28, bool_val: 29, error_code: 30, apply_style_xf: 31 },
} as const;
export const Bounds = {
  size: 56,
  minSize: 56,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, left_emu: 24, top_emu: 32, width_emu: 40, height_emu: 48 },
  mask: { left_emu: 1n << 0n, top_emu: 1n << 1n, width_emu: 1n << 2n, height_emu: 1n << 3n },
} as const;
export const ValueNode = {
  size: 40,
  offset: { integer_value: 0, number_value: 8, parent_idx: 16, key_offset: 20, key_len: 24, text_offset: 28, text_len: 32, kind: 36, reserved: 37, flags: 38 },
} as const;
export const ValueTree = {
  size: 56,
  minSize: 56,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, nodes: 24, utf8_pool: 40 },
} as const;
export const CmdWordReplaceText = {
  size: 128,
  minSize: 128,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, text_occurrence: 24, block_id: 32, expected_content_hash: 48, old: 64, replacement: 80, author: 96, expected_count: 112, max_replacements: 116, match_case: 120, interpret_escapes: 121, track_revisions: 122 },
  mask: { text_occurrence: 1n << 0n, block_id: 1n << 1n, expected_content_hash: 1n << 2n, old: 1n << 3n, author: 1n << 4n, expected_count: 1n << 5n, max_replacements: 1n << 6n, match_case: 1n << 7n, interpret_escapes: 1n << 8n, track_revisions: 1n << 9n },
} as const;
export const CmdWordAddParagraph = {
  size: 128,
  minSize: 128,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, anchor: 24, position: 40, text: 56, runs: 72, style: 80, paragraph_format: 96, author: 104, track_revisions: 120 },
  mask: { anchor: 1n << 0n, position: 1n << 1n, text: 1n << 2n, runs: 1n << 3n, style: 1n << 4n, paragraph_format: 1n << 5n, author: 1n << 6n, track_revisions: 1n << 7n },
} as const;
export const OmmlNode = {
  size: 32,
  offset: { kind: 0, role: 2, parent_idx: 4, first_child_idx: 8, next_sibling_idx: 12, text_offset: 16, text_len: 20, props_idx: 24, flags: 28 },
} as const;
export const OmmlProps = {
  size: 40,
  minSize: 40,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, begin_char_utf32: 24, end_char_utf32: 28, matrix_rows: 32, matrix_cols: 34, frac_type: 36, delim_grow: 37, rad_hide_deg: 38, script_style: 39 },
  mask: { begin_char_utf32: 1n << 0n, end_char_utf32: 1n << 1n, matrix_rows: 1n << 2n, matrix_cols: 1n << 3n, frac_type: 1n << 4n, delim_grow: 1n << 5n, rad_hide_deg: 1n << 6n, script_style: 1n << 7n },
} as const;
export const OmmlTree = {
  size: 80,
  minSize: 80,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, nodes: 24, utf8_pool: 40, props_pool: 56, max_depth_limit: 72, display_mode: 76 },
  mask: { props_pool: 1n << 0n, max_depth_limit: 1n << 1n, display_mode: 1n << 2n },
} as const;
export const CmdWordInsertOmml = {
  size: 56,
  minSize: 56,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, anchor_locator: 24, tree: 40, insert_position: 48, char_offset_utf8: 52 },
  mask: { char_offset_utf8: 1n << 0n },
} as const;
export const WordRenderQuery = {
  size: 64,
  minSize: 24,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, part_uri: 24, start_block0: 40, max_blocks: 44, section_index0: 48, story_scope: 52, include_headers_footers: 56, include_theme: 57, resolve_theme_rgba: 58, include_table_paragraphs: 59, reserved_tail: 60 },
  mask: { part_uri: 1n << 0n, start_block0: 1n << 1n, max_blocks: 1n << 2n, section_index0: 1n << 3n, story_scope: 1n << 4n, include_headers_footers: 1n << 5n, include_theme: 1n << 6n, resolve_theme_rgba: 1n << 7n, include_table_paragraphs: 1n << 8n },
} as const;
export const WordRenderTextView = {
  size: 96,
  minSize: 96,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, part_uri: 24, paragraphs: 40, runs: 56, revision: 72, story_scope: 80, total_paragraphs: 84, start_block0: 88, truncated: 92, reserved_pad0: 93, reserved_pad1: 94 },
} as const;
export const WordRenderParagraph = {
  size: 176,
  offset: { part_uri: 0, block_id: 16, style_id: 32, rendered_list_label: 48, plain_text: 64, para_index: 80, section_index: 84, story_scope: 88, table_index: 92, table_row0: 96, table_col0: 100, alignment: 104, outline_level: 108, space_before_pt100: 112, space_after_pt100: 116, line_spacing_pt100: 120, indent_left_pt100: 124, indent_right_pt100: 128, first_line_pt100: 132, hanging_pt100: 136, num_id: 140, ilvl: 144, first_run: 148, run_count: 152, table_depth: 156, textbox_depth: 160, keep_next: 164, keep_lines: 165, page_break_before: 166, widow_control: 167, bidi: 168, numbered: 169, reserved_pad0: 170, reserved_tail: 172 },
} as const;
export const WordRenderRun = {
  size: 192,
  offset: { text: 0, r_style_id: 16, source_style_id: 32, font_family: 48, east_asia_font: 64, underline: 80, highlight: 96, hyperlink_url: 112, hyperlink_anchor: 128, para_index: 144, run_index: 148, source_byte_offset: 152, source_byte_len: 156, font_size_pt100: 160, foreground_rgba8: 164, shading_rgba8: 168, source_layer: 172, resource_index: 176, bold: 180, italic: 181, strike: 182, caps: 183, small_caps: 184, vanish: 185, has_foreground: 186, has_shading: 187, is_tab: 188, is_break: 189, cycle_detected: 190, chain_truncated: 191 },
} as const;
export const SheetMatrixWriteReq = {
  size: 80,
  minSize: 80,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, sheet_locator: 24, cells: 40, start_row0: 56, start_col0: 60, row_count: 64, col_count: 68, exec_mode: 72, calc_trigger: 73, preserve_existing_style: 74, clear_spill_blockers: 75 },
  mask: { calc_trigger: 1n << 0n, preserve_existing_style: 1n << 1n, clear_spill_blockers: 1n << 2n },
} as const;
export const SheetRenderQuery = {
  size: 64,
  minSize: 24,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, sheet_locator: 24, start_row0: 40, max_rows: 44, start_col0: 48, max_cols: 52, include_print: 56, include_resources: 57, reserved_pad: 58, reserved_tail: 60 },
  mask: { sheet_locator: 1n << 0n, start_row0: 1n << 1n, max_rows: 1n << 2n, start_col0: 1n << 3n, max_cols: 1n << 4n, include_print: 1n << 5n, include_resources: 1n << 6n },
} as const;
export const SheetRenderValuesView = {
  size: 112,
  minSize: 112,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, sheet_name: 24, sheet_uri: 40, cells: 56, resources: 72, revision: 88, window_start_row0: 96, window_start_col0: 100, total_cells_in_sheet: 104, truncated: 108, reserved_pad0: 109, reserved_pad1: 110 },
} as const;
export const SheetRenderCell = {
  size: 56,
  offset: { text: 0, formula: 16, number_value: 32, cell_row0: 40, cell_col0: 44, style_xf_id: 48, kind: 52, bool_value: 53, error_code: 54, reserved: 55 },
} as const;
export const CmdDeckAddSlide = {
  size: 56,
  minSize: 56,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, layout: 24, position: 40, after: 48 },
  mask: { layout: 1n << 0n, position: 1n << 1n, after: 1n << 2n },
} as const;
export const CmdDeckAddTextBox = {
  size: 296,
  minSize: 296,
  bitmapWords: 3,
  offset: { hdr: 0, present_bits: 8, slide_locator: 32, bounds: 48, name: 56, text: 72, paragraphs: 88, runs: 96, font: 104, east_asia_font: 120, complex_script_font: 136, underline: 152, alignment: 168, vertical_alignment: 184, word_wrap: 200, auto_fit: 216, insets: 232, bullet: 240, shadow: 248, text_body: 256, body_pr: 264, style: 272, size_pt100: 280, color_rgba8: 284, bold: 288, italic: 289, strike: 290 },
  mask: { bounds: 1n << 0n, name: 1n << 1n, text: 1n << 2n, paragraphs: 1n << 3n, runs: 1n << 4n, font: 1n << 5n, east_asia_font: 1n << 6n, complex_script_font: 1n << 7n, underline: 1n << 8n, alignment: 1n << 9n, vertical_alignment: 1n << 10n, word_wrap: 1n << 11n, auto_fit: 1n << 12n, insets: 1n << 13n, bullet: 1n << 14n, shadow: 1n << 15n, text_body: 1n << 16n, body_pr: 1n << 17n, style: 1n << 18n, size_pt100: 1n << 19n, color_rgba8: 1n << 20n, bold: 1n << 21n, italic: 1n << 22n, strike: 1n << 23n },
} as const;
export const CmdDeckReplaceText = {
  size: 96,
  minSize: 96,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, old: 24, replacement: 40, shape_locator: 56, slide_locator: 72, expected_count: 88, match_case: 92, whole_word: 93 },
  mask: { shape_locator: 1n << 0n, slide_locator: 1n << 1n, expected_count: 1n << 2n, match_case: 1n << 3n, whole_word: 1n << 4n },
} as const;
export const DeckRenderPresentationView = {
  size: 144,
  minSize: 144,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, themes: 24, theme_colors: 40, masters: 56, layouts: 72, slides: 88, revision: 104, slide_width_emu: 112, slide_height_emu: 120, slide_count: 128, master_count: 132, layout_count: 136, theme_count: 140 },
} as const;
export const DeckRenderSlideSummary = {
  size: 104,
  offset: { slide_uri: 0, layout_uri: 16, master_uri: 32, theme_uri: 48, name: 64, slide_index0: 80, slide_id: 84, layout_index: 88, master_index: 92, theme_index: 96, hidden: 100, has_notes: 101, reserved_pad: 102 },
} as const;
export const DeckRenderQuery = {
  size: 56,
  minSize: 24,
  bitmapWords: 2,
  offset: { hdr: 0, present_bits: 8, slide_locator: 24, slide_index0: 40, include_tables: 44, include_charts: 45, include_resources: 46, include_notes: 47, reserved_tail: 48 },
  mask: { slide_locator: 1n << 0n, slide_index0: 1n << 1n, include_tables: 1n << 2n, include_charts: 1n << 3n, include_resources: 1n << 4n, include_notes: 1n << 5n },
} as const;
export const DeckRenderSlideView = {
  size: 352,
  minSize: 352,
  bitmapWords: 3,
  offset: { hdr: 0, present_bits: 8, slide_uri: 32, layout_uri: 48, master_uri: 64, theme_uri: 80, name: 96, notes: 112, bg_image_uri: 128, shapes: 144, paragraphs: 160, runs: 176, tables: 192, table_cells: 208, charts: 224, chart_series: 240, chart_categories: 256, chart_values: 272, resources: 288, revision: 304, slide_width_emu: 312, slide_height_emu: 320, slide_index0: 328, slide_id: 332, bg_rgba8: 336, bg_source_layer: 340, hidden: 344, has_bg_fill: 345, reserved_pad: 346, reserved_tail: 348 },
} as const;
export const DeckRenderShape = {
  size: 168,
  offset: { name: 0, preset_geom: 16, placeholder_type: 32, x_emu: 48, y_emu: 56, cx_emu: 64, cy_emu: 72, line_width_emu: 80, id: 88, parent_shape_id: 92, kind: 96, group_depth: 100, placeholder_idx: 104, rotation_60k: 108, fill_rgba8: 112, fill_source_layer: 116, line_rgba8: 120, first_paragraph: 124, paragraph_count: 128, table_index: 132, chart_index: 136, resource_index: 140, crop_l_pct100k: 144, crop_t_pct100k: 148, crop_r_pct100k: 152, crop_b_pct100k: 156, has_fill: 160, has_line: 161, flip_h: 162, flip_v: 163, hidden: 164, reserved_pad0: 165, reserved_pad1: 166 },
} as const;
export const DeckRenderParagraph = {
  size: 48,
  offset: { bullet_char: 0, align: 16, level: 32, first_run: 36, run_count: 40, reserved: 44 },
} as const;
export const DeckRenderRun = {
  size: 48,
  offset: { text: 0, font_name: 16, font_size_pt100: 32, color_rgba8: 36, color_source_layer: 40, bold: 44, italic: 45, underline: 46, strike: 47 },
} as const;
