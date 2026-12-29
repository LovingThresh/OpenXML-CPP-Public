# OpenXML-CPP 0.4.2 Operation Index (173 L3 Ops / 26 Partitions + 28 Additional L2 Ops = 201 Total)

Inspect exact schema & examples at runtime before calling `Document.apply()` / `Workbook.apply()` / `Deck.apply()`. All ops enforce `additionalProperties: false`.

```bash
python scripts/describe_op.py --tree
python scripts/describe_op.py --search chart
python scripts/describe_op.py --partition sheet.tables
python scripts/describe_op.py sheet.op:add_chart
```

In Python code, use `openxml.list_kinds("word" | "sheet" | "deck" | "package")` and `openxml.describe("sheet.op:add_chart")`.

## `package` (11 ops / 3 partitions)

- `package.metadata` (5 ops): `package.op:get_core_properties`, `package.op:set_core_properties`, `package.op:remove_personal_info`, `package.op:remove_comments`, `package.op:copy_package`
- `package.inspect` (5 ops): `package.op:list_parts`, `package.op:read_part_xml`, `package.op:write_part_xml`, `package.op:scan_placeholders`, `package.op:validate`
- `package.resources` (1 op): `package.op:add_image_resource`

## `word` (57 ops / 8 partitions)

- `word.text` (10 ops): `word.op:add_paragraph`, `word.op:add_heading`, `word.op:set_text`, `word.op:replace_text`, `word.op:format_text_range`, `word.op:apply_style`, `word.op:add_list`, `word.op:add_markdown`, `word.op:inspect_text`, `word.op:manage_hyperlinks`
- `word.structure` (7 ops): `word.op:delete_block`, `word.op:move_block`, `word.op:list_bookmarks`, `word.op:replace_bookmark_text`, `word.op:set_custom_property`, `word.op:merge_documents`, `word.op:split_paragraph`
- `word.layout` (5 ops): `word.op:set_header_footer`, `word.op:configure_section`, `word.op:add_page_break`, `word.op:add_watermark`, `word.op:inspect_layout`
- `word.styles` (11 ops): `word.op:define_style`, `word.op:inspect_styles`, `word.op:inspect_numbering`, `word.op:set_paragraph_numbering`, `word.op:add_toc`, `word.op:add_footnote`, `word.op:add_caption`, `word.op:list_fields`, `word.op:move_field`, `word.op:update_field`, `word.op:validate_references`
- `word.tables` (8 ops): `word.op:add_table`, `word.op:inspect_table`, `word.op:update_table_cells`, `word.op:insert_table_rows`, `word.op:delete_table_rows`, `word.op:insert_table_columns`, `word.op:delete_table_columns`, `word.op:merge_table_cells`
- `word.review` (5 ops): `word.op:add_comment`, `word.op:manage_comments`, `word.op:set_track_revisions`, `word.op:manage_revisions`, `word.op:protect_document`
- `word.templates` (5 ops): `word.op:fill_content_control`, `word.op:add_content_control`, `word.op:manage_custom_xml`, `word.op:fill_template`, `word.op:mail_merge`
- `word.media` (6 ops): `word.op:add_image`, `word.op:extract_images`, `word.op:add_drawing`, `word.op:add_chart`, `word.op:add_equation`, `word.op:add_ole_object`

## `sheet` (53 ops / 9 partitions)

- `sheet.workbook` (7 ops): `sheet.op:add_sheet`, `sheet.op:rename_sheet`, `sheet.op:delete_sheet`, `sheet.op:set_sheet_properties`, `sheet.op:set_workbook_view`, `sheet.op:move_sheet`, `sheet.op:copy_sheet`
- `sheet.cells` (13 ops): `sheet.op:set_cells`, `sheet.op:append_rows`, `sheet.op:clear_range`, `sheet.op:unmerge_cells`, `sheet.op:merge_cells`, `sheet.op:copy_range`, `sheet.op:move_range`, `sheet.op:set_hyperlink`, `sheet.op:read_range`, `sheet.op:replace_text`, `sheet.op:fill_template`, `sheet.op:stream_read`, `sheet.op:stream_write`
- `sheet.formulas` (5 ops): `sheet.op:set_formula`, `sheet.op:fill_formula_down`, `sheet.op:calculate`, `sheet.op:manage_defined_names`, `sheet.op:inspect_formula`
- `sheet.structure` (8 ops): `sheet.op:insert_rows`, `sheet.op:delete_rows`, `sheet.op:set_row_col_state`, `sheet.op:insert_columns`, `sheet.op:delete_columns`, `sheet.op:set_dimensions`, `sheet.op:freeze_panes`, `sheet.op:inspect_layout`
- `sheet.tables` (5 ops): `sheet.op:add_table`, `sheet.op:resize_table`, `sheet.op:rename_table`, `sheet.op:bind_table_data`, `sheet.op:read_table_data`
- `sheet.formatting` (3 ops): `sheet.op:set_style`, `sheet.op:set_number_format`, `sheet.op:inspect_styles`
- `sheet.analysis` (5 ops): `sheet.op:set_autofilter`, `sheet.op:sort_range`, `sheet.op:add_data_validation`, `sheet.op:add_conditional_format`, `sheet.op:inspect_objects`
- `sheet.print_protect` (2 ops): `sheet.op:protect_sheet`, `sheet.op:configure_print`
- `sheet.review_media` (5 ops): `sheet.op:manage_notes`, `sheet.op:manage_threaded_comments`, `sheet.op:add_chart`, `sheet.op:add_image`, `sheet.op:extract_images`

## `deck` (52 ops / 6 partitions)

- `deck.slides` (11 ops): `deck.op:add_slide`, `deck.op:duplicate_slide`, `deck.op:delete_slide`, `deck.op:move_slide`, `deck.op:import_slide`, `deck.op:set_slide_size`, `deck.op:set_slide_hidden`, `deck.op:set_slide_background`, `deck.op:list_layouts`, `deck.op:inspect_slide`, `deck.op:inspect_theme`
- `deck.text` (8 ops): `deck.op:set_placeholder_text`, `deck.op:set_shape_text`, `deck.op:read_text`, `deck.op:replace_text`, `deck.op:add_text_box`, `deck.op:fill_template`, `deck.op:set_list_style`, `deck.op:bind_slide_data`
- `deck.shapes_layout` (13 ops): `deck.op:add_shape`, `deck.op:set_shape_fill`, `deck.op:set_shape_geometry`, `deck.op:set_shape_shadow`, `deck.op:delete_shape`, `deck.op:group_shapes`, `deck.op:ungroup_shape`, `deck.op:add_connector`, `deck.op:bind_connector`, `deck.op:align_shapes`, `deck.op:set_shape_hyperlink`, `deck.op:set_shape_zorder`, `deck.op:set_shape_metadata`
- `deck.tables` (8 ops): `deck.op:add_table`, `deck.op:update_table_cells`, `deck.op:merge_table_cells`, `deck.op:insert_table_rows`, `deck.op:delete_table_rows`, `deck.op:insert_table_columns`, `deck.op:delete_table_columns`, `deck.op:inspect_table`
- `deck.media_charts` (8 ops): `deck.op:add_image`, `deck.op:replace_image`, `deck.op:set_image_crop`, `deck.op:extract_images`, `deck.op:add_ole_object`, `deck.op:add_chart`, `deck.op:update_chart_data`, `deck.op:inspect_chart`
- `deck.review_delivery` (4 ops): `deck.op:manage_slide_notes`, `deck.op:set_transition`, `deck.op:add_animation`, `deck.op:manage_comments`

## 0.4.2 Native L2 Extensions (28 ops beyond the 173 L3 catalog, plus 3 dual-mapped ops)

The single-boundary engine (`C ABI 0x00040000`) defines **201** strongly typed L2 operations: **173** map directly to the L3 `apply()` catalog, **28** have no legacy L3 alias, and **3** (`word.table.insert_columns`, `sheet.cells.write_matrix`, `word.styles.inspect`) share dual mappings. Invoke them directly via `NativeDocument.exec(op, args)` / `ReadView.query(op, args)` (or `openxml.protocol.execute_encoded` when the optional protocol library is present):

- **`package` (3 ops)**:
  - `package.flat.open_flat_opc`, `package.flat.save_flat_opc`
  - `package.live.patch_intent`
- **`sheet` (6 ops)**:
  - `sheet.cells.write_matrix` (`FAST_PATH_MATRIX` bulk atomic writer)
  - `sheet.pivot.add_pivot_table`, `sheet.pivot.inspect_pivot`, `sheet.pivot.refresh_pivot`
  - `sheet.review_media.inspect_chart`, `sheet.review_media.update_chart_data`
- **`word` (13 ops)**:
  - `word.math.insert_omml`, `word.math.inspect_omml`
  - `word.media.format_drawing`, `word.media.insert_drawing_tree`
  - `word.review.add_document_task`, `word.review.update_document_task`
  - `word.stories.read_story`
  - `word.styles.inspect`, `word.styles.inspect_notes`, `word.styles.manage_notes`
  - `word.table.insert_columns`, `word.tables.split_table_cell`
  - `word.text.replace_textbox_text`
- **`deck` (9 ops)**:
  - `deck.media_charts.add_av_media`, `deck.media_charts.edit_smartart`, `deck.media_charts.inspect_smartart`
  - `deck.reader.read_slide`
  - `deck.review_delivery.inspect_animations`, `deck.review_delivery.remove_animation`
  - `deck.slides.clone_layout`, `deck.slides.edit_master_layout`, `deck.slides.set_theme_colors_fonts`
