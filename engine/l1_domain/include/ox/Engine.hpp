#pragma once

/**
 * @file Engine.hpp
 * @brief Private document, immutable snapshot and transaction interfaces.
 */

#include "ox/PackageTypes.hpp"
#include "ox/SheetTypes.hpp"
#include "ox/WordTypes.hpp"
#include "ox/DeckContract.hpp"

namespace ox {

class HybridTxEngine;
struct SheetPools;

namespace sheet { struct WorkbookDirectory; }

class Document {
    friend class HybridTxEngine;
    friend struct sheet::WorkbookDirectory;
    Blob grid_, math_, sheet_, core_props_;
#if OPENXML_ENABLE_SHEET
    SheetPools* pools_{};
    uint32_t max_retired_sheet_id_{};
    auto install_sheet(HybridTxEngine*, Text uri, Text xml, const Blob* original_plain = nullptr) noexcept -> Expected<void>;
    auto prepare_pools(Cancel) noexcept -> Expected<void>;
#endif
    unsigned columns_{};
#if OPENXML_ENABLE_DECK
    struct DeckCache;
    DeckCache* deck_cache_{};
    uint32_t max_retired_slide_id_{};
    uint32_t max_retired_shape_id_{};
    void clear_deck_cache() noexcept;
#endif
    friend class ImmutableRenderSnapshot;
    PackageRoot* parts_{};
    auto writable_xml(Text uri) const noexcept -> Expected<std::size_t>;
    enum class XmlChange { General, ParagraphAppend, NumericText, WordTextOnly };
    auto install_xml(HybridTxEngine*, Text uri, Text xml, Cancel, XmlChange, uint64_t edits = 1,
                     const Blob* original_plain = nullptr) noexcept -> Expected<void>;
    auto install_xml_at(HybridTxEngine*, std::size_t index, Text xml, Cancel, XmlChange,
                        uint64_t edits = 1, const Blob* original_plain = nullptr) noexcept -> Expected<void>;
    auto replace_external_xml(HybridTxEngine*, std::size_t index, Text xml, bool validate, Cancel) noexcept
        -> Expected<void>;
    auto install_xml_blob(HybridTxEngine*, Text uri, Blob xml_blob, Cancel, XmlChange, uint64_t edits = 1,
                          const Blob* original_plain = nullptr, Blob word_index = {}) noexcept -> Expected<void>;
    void share_values(const Document&) noexcept;
    auto prepare_changes(const Document& base, Cancel, bool track_history) noexcept -> Expected<void>;
    uint64_t retained_bytes() const noexcept;
    auto replace(Blob&, Text) noexcept -> Expected<void>;
#if OPENXML_ENABLE_WORD
    auto publish_word_parts(HybridTxEngine*, Document& candidate) noexcept -> Expected<uint32_t>;
#endif
public:
    Environment& env;
    std::uint64_t revision{};
    Style style{};
    Cancel cancel{};
    bool packaged() const noexcept { return parts_ != nullptr; }
    uint32_t part_count() const noexcept;
    auto part_uri_at(uint32_t index) const noexcept -> Text;
    bool has_digital_signatures() const noexcept;
    auto validate(ValidationReport&, Cancel = {}) const noexcept -> Expected<void>;
    auto write_xml(HybridTxEngine* writer, Text uri, Text xml, Cancel = {}) noexcept -> Expected<void>;
    auto write_raw_xml(HybridTxEngine*, Text uri, Text xml, Cancel = {}) noexcept -> Expected<void>;
    auto clone(const Document&) noexcept -> Expected<void>;
    void exchange(Document&) noexcept;
    auto copy_parts(const Document&) noexcept -> Expected<void>;
    bool fragment{};
    auto canonical_range_sha256(Text target_part_uri = {}, Cancel = {}) const noexcept -> Expected<Sha256Hex>;
    auto base_canonical_sha256(uint64_t base_revision, Sha256Hex& out, Cancel) const noexcept -> Expected<bool>;
    auto open_package(Bytes, bool flat, bool selection, Cancel) noexcept -> Expected<void>;
    auto part(Text, Cancel) const noexcept -> Expected<Blob>;
    auto save_flat(Cancel) const noexcept -> Expected<Blob>;
    auto save_zip(Cancel) const noexcept -> Expected<Blob>;
    explicit Document(Environment& e) noexcept : env(e) {}
    Document(const Document&) = delete;
    ~Document();
    auto snapshot(char* dest, std::size_t capacity, std::uint64_t& required) const noexcept -> Expected<void>;
    auto insert(unsigned at, std::span<const Column> columns) noexcept -> Expected<void>;
    auto equation(std::span<const MathNode> nodes, unsigned depth, bool display) noexcept -> Expected<void>;
    auto matrix(const Matrix&, Receipt&) noexcept -> Expected<void>;
    auto get_core_properties(CoreProperties& out, Cancel = {}) const noexcept -> Expected<void>;
    auto set_core_properties(HybridTxEngine* writer, const CorePropertiesPatch& patch, Cancel = {}) noexcept -> Expected<uint64_t>;
    auto remove_personal_info(HybridTxEngine* writer, Text anonymized_author, bool has_author, CleanupSummary& out, Cancel = {}) noexcept -> Expected<void>;
    auto remove_comments(HybridTxEngine* writer, CleanupSummary& out, Cancel = {}) noexcept -> Expected<void>;
    auto scan_placeholders(Text open_delim, Text close_delim, Vec<PlaceholderMatch>& out, Cancel = {}) const noexcept -> Expected<void>;
    auto list_parts(Text prefix, Text content_type_contains, Vec<PartInfo>& out, Cancel = {}) const noexcept -> Expected<void>;
    auto read_part_xml(Text uri, uint64_t max_bytes, PartXmlContent& out, Cancel = {}) const noexcept -> Expected<void>;
    auto write_part_xml(HybridTxEngine* writer, Text uri, Text xml, const WritePartXmlOptions& opts, Cancel = {}) noexcept -> Expected<void>;
    auto prepare_copy_package(Text path, bool has_path, bool output_memory, CopyPackageResult& out, PreparedCopy&, Cancel = {}) const noexcept -> Expected<void>;
    auto publish_copy_file(Text path, bool overwrite, const PreparedCopy&, Sha256Hex&, Cancel = {}) const noexcept -> Expected<void>;
    auto copy_package(Text path, bool has_path, bool overwrite, bool output_memory, CopyPackageResult& out, Cancel = {}) const noexcept -> Expected<void>;
    auto add_image_resource(HybridTxEngine* writer, const AddImageOptions& opts, AddImageResult& out, Cancel = {}) noexcept -> Expected<void>;
#if OPENXML_ENABLE_SHEET
    auto sheet_snapshot(String&) const noexcept -> Expected<Text>;
    auto write_matrix(HybridTxEngine*, Text, Matrix, Receipt&, bool preserve, bool append = false) noexcept -> Expected<void>;
    auto read_range(Text sheet, Text range, RangeData&, bool cached = false) const noexcept -> Expected<void>;
    auto clear_range(HybridTxEngine*, Text sheet, Text range, Text scope) noexcept -> Expected<uint32_t>;
    auto copy_range(HybridTxEngine*, Text sheet, Text from, Text to, CopyOptions) noexcept -> Expected<uint32_t>;
    auto merge_cells(HybridTxEngine*, Text sheet, Text range) noexcept -> Expected<uint32_t>;
    auto unmerge_cells(HybridTxEngine*, Text sheet, Text range, Text kind) noexcept -> Expected<uint32_t>;
    auto move_range(HybridTxEngine*, Text sheet, Text from, Text to) noexcept -> Expected<uint32_t>;
    auto set_hyperlink(HybridTxEngine*, Text sheet, const SheetHyperlinkSpec&) noexcept -> Expected<uint32_t>;
    auto fill_sheet_template(HybridTxEngine*, Text sheet, std::span<const SheetTemplateBinding>, std::span<const SheetTemplateTable>) noexcept -> Expected<uint32_t>;
    auto replace_sheet_text(HybridTxEngine*, Text sheet, const SheetReplaceTextOptions&) noexcept -> Expected<uint32_t>;
    auto set_sheet_style(HybridTxEngine*, Text sheet, Text range, const SheetStyleSpec&) noexcept -> Expected<uint32_t>;
    auto set_sheet_number_format(HybridTxEngine*, Text sheet, Text range, Text format_code) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_styles(Text scope, Text sheet, Text range, bool effective, bool used_only, bool sparse, SheetStyleInspectResult&) const noexcept -> Expected<void>;
    auto stream_write_sheet(SheetExport&, Text path, Text string_storage, bool overwrite, std::span<const SheetStyleSpec> styles, std::span<const SheetStreamWriteSheet> sheets) noexcept -> Expected<uint32_t>;
    auto stream_read_sheet(const SheetStreamReadOptions&, SheetStreamReadResult&) const noexcept -> Expected<void>;
    auto add_sheet(HybridTxEngine*, Text name, Text position) noexcept -> Expected<uint32_t>;
    auto rename_sheet(HybridTxEngine*, Text locator, Text new_name) noexcept -> Expected<uint32_t>;
    auto delete_sheet(HybridTxEngine*, Text locator) noexcept -> Expected<uint32_t>;
    auto set_sheet_properties(HybridTxEngine*, Text locator, bool has_visibility, Text visibility, bool has_tab_color, uint32_t tab_color_rgba8) noexcept -> Expected<uint32_t>;
    auto set_workbook_view(HybridTxEngine*, bool has_active, Text active_locator, bool has_calc_mode, Text calc_mode, bool has_full_calc, bool full_calc_on_load) noexcept -> Expected<uint32_t>;
    auto move_sheet(HybridTxEngine*, uint32_t from_index, uint32_t to_index) noexcept -> Expected<uint32_t>;
    auto copy_sheet(HybridTxEngine*, Text source_locator, Bytes source_data, Text source_path, Text new_name, bool has_insert_index, uint32_t insert_index, Blob* captured_source_data = nullptr) noexcept -> Expected<uint32_t>;
    auto insert_sheet_rows(HybridTxEngine*, Text locator, uint32_t index_row0, uint32_t count, Text copy_format_from) noexcept -> Expected<uint32_t>;
    auto delete_sheet_rows(HybridTxEngine*, Text locator, uint32_t index_row0, uint32_t count) noexcept -> Expected<uint32_t>;
    auto set_sheet_row_col_state(HybridTxEngine*, Text locator, const SheetRowColStateOptions&) noexcept -> Expected<uint32_t>;
    auto insert_sheet_columns(HybridTxEngine*, Text locator, uint32_t index_col0, uint32_t count) noexcept -> Expected<uint32_t>;
    auto delete_sheet_columns(HybridTxEngine*, Text locator, uint32_t index_col0, uint32_t count) noexcept -> Expected<uint32_t>;
    auto set_sheet_dimensions(HybridTxEngine*, Text locator, std::span<const int64_t> row_heights_emu, std::span<const int64_t> column_widths_emu, const SheetAutoFitOptions&) noexcept -> Expected<uint32_t>;
    auto freeze_sheet_panes(HybridTxEngine*, Text locator, uint32_t rows, uint32_t columns) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_layout(Text locator, std::span<const uint32_t> row_range, std::span<const uint32_t> col_range, bool include_print, SheetLayoutInspectResult&) const noexcept -> Expected<void>;
    auto set_sheet_formula(HybridTxEngine*, Text locator, const SheetSetFormulaOptions&) noexcept -> Expected<uint32_t>;
    auto fill_sheet_formula_down(HybridTxEngine*, Text locator, Text source, bool has_count, uint32_t count, bool has_until_row0, uint32_t until_row0) noexcept -> Expected<uint32_t>;
    auto calculate_sheet(HybridTxEngine*, const SheetCalculateOptions&) noexcept -> Expected<uint32_t>;
    auto manage_defined_names(HybridTxEngine*, const SheetDefinedNameOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_formula(Text locator, Text cell, bool has_formula, Text formula, uint8_t action, SheetFormulaInspectResult&) const noexcept -> Expected<void>;
    auto add_sheet_table(HybridTxEngine*, Text locator, const SheetAddTableOptions&) noexcept -> Expected<uint32_t>;
    auto resize_sheet_table(HybridTxEngine*, Text locator, Text name, Text range) noexcept -> Expected<uint32_t>;
    auto rename_sheet_table(HybridTxEngine*, Text locator, Text name, Text new_name, bool has_display, Text new_display) noexcept -> Expected<uint32_t>;
    auto bind_sheet_table_data(HybridTxEngine*, Text locator, const SheetBindTableDataOptions&) noexcept -> Expected<uint32_t>;
    auto read_sheet_table_data(Text locator, Text name, SheetTableReadResult&) const noexcept -> Expected<void>;
    auto add_sheet_pivot_table(HybridTxEngine*, Text locator, const SheetAddPivotTableOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_pivot(Text locator, Text name, SheetPivotInspectResult&) const noexcept -> Expected<void>;
    auto refresh_sheet_pivot(HybridTxEngine*, Text locator, const SheetRefreshPivotOptions&) noexcept -> Expected<uint32_t>;
    auto set_sheet_autofilter(HybridTxEngine*, Text locator, const SheetAutofilterOptions&) noexcept -> Expected<uint32_t>;
    auto sort_sheet_range(HybridTxEngine*, Text locator, Text range, std::span<const SheetSortKey>) noexcept -> Expected<uint32_t>;
    auto add_sheet_data_validation(HybridTxEngine*, Text locator, const SheetDataValidationOptions&) noexcept -> Expected<uint32_t>;
    auto add_sheet_conditional_format(HybridTxEngine*, Text locator, const SheetConditionalFormatOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_objects(Text locator, std::span<const Text> categories, SheetInspectObjectsResult&) const noexcept -> Expected<void>;
    auto protect_sheet(HybridTxEngine*, Text locator, const SheetProtectOptions&) noexcept -> Expected<uint32_t>;
    auto configure_sheet_print(HybridTxEngine*, Text locator, const SheetPrintOptions&) noexcept -> Expected<uint32_t>;
    auto manage_sheet_notes(HybridTxEngine*, Text locator, const SheetManageNotesOptions&) noexcept -> Expected<uint32_t>;
    auto manage_sheet_threaded_comments(HybridTxEngine*, Text locator, const SheetManageThreadedCommentsOptions&) noexcept -> Expected<uint32_t>;
    auto add_sheet_chart(HybridTxEngine*, Text locator, const SheetAddChartOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_sheet_chart(Text sheet_locator, Text chart_locator, SheetInspectChartResult&) const noexcept -> Expected<void>;
    auto update_sheet_chart_data(HybridTxEngine*, Text sheet_locator, Text chart_locator, const SheetUpdateChartOptions&) noexcept -> Expected<uint32_t>;
    auto add_sheet_image(HybridTxEngine*, Text locator, const SheetAddImageOptions&) noexcept -> Expected<uint32_t>;
    auto extract_sheet_images(Text image_id, uint8_t action, SheetExtractImagesResult&) const noexcept -> Expected<void>;
    auto project_sheet_layout(const SheetRenderQuerySpec&, SheetRenderLayoutData&) const noexcept -> Expected<void>;
    auto project_sheet_styles(const SheetRenderQuerySpec&, SheetRenderStylesData&) const noexcept -> Expected<void>;
    auto project_sheet_values(const SheetRenderQuerySpec&, SheetRenderValuesData&) const noexcept -> Expected<void>;
    auto shared_strings() const noexcept -> uint32_t;
    auto referenced_formats() const noexcept -> uint32_t;
#endif
#if OPENXML_ENABLE_WORD
    auto edit_word_media(HybridTxEngine*, const struct WordMediaEdit&, Blob* captured) noexcept -> Expected<uint32_t>;
    auto edit_word_blocks(HybridTxEngine*, const WordBlockEdit&, Blob* captured) noexcept -> Expected<uint32_t>;
    auto list_word_bookmarks(Text scope, WordBookmarks&) const noexcept -> Expected<void>;
    auto replace_word_bookmark(HybridTxEngine*, const WordBookmarkEdit&) noexcept -> Expected<uint32_t>;
    auto add_word_control(HybridTxEngine*, const WordControl&) noexcept -> Expected<uint32_t>;
    auto fill_word_control(HybridTxEngine*, const WordControl&) noexcept -> Expected<uint32_t>;
    auto fill_word_template(HybridTxEngine*, const WordTemplateFill&) noexcept -> Expected<uint32_t>;
    auto merge_word_records(HybridTxEngine*, const WordMailMerge&) noexcept -> Expected<uint32_t>;
    auto word_custom_xml(HybridTxEngine*, Text xml) noexcept -> Expected<uint32_t>;
    auto word_property(HybridTxEngine*, Text name, Text type, Text value) noexcept -> Expected<uint32_t>;
    auto configure_word_section(HybridTxEngine*, const WordSectionEdit&) noexcept -> Expected<uint32_t>;
    auto edit_word_headers(HybridTxEngine*, const WordHeaderEdit&, const WordWatermark*) noexcept -> Expected<uint32_t>;
    auto inspect_word_layout(bool filtered, uint32_t section, bool headers, bool theme, WordLayout&) const noexcept -> Expected<void>;
    auto edit_word_text(HybridTxEngine*, const WordTextEdit&) noexcept -> Expected<uint32_t>;
    auto inspect_word_text(const WordTextQuery&, WordTextResult&) const noexcept -> Expected<void>;
    auto add_word_table(HybridTxEngine*, const WordTableAddOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_word_table(bool has_table_id, Text table_id, WordTableInspectResult&) const noexcept -> Expected<void>;
    auto update_word_table_cells(HybridTxEngine*, Text table_id, std::span<const WordTableCellUpdate>, std::span<const int64_t> row_heights_emu, Text row_height_rule) noexcept -> Expected<uint32_t>;
    auto insert_word_table_columns(HybridTxEngine*, const WordTableInsertColumnsOptions&) noexcept -> Expected<uint32_t>;
    auto insert_word_table_rows(HybridTxEngine*, const WordTableInsertRowsOptions&) noexcept -> Expected<uint32_t>;
    auto delete_word_table_rows(HybridTxEngine*, Text table_id, std::span<const uint32_t> rows) noexcept -> Expected<uint32_t>;
    auto delete_word_table_columns(HybridTxEngine*, Text table_id, uint32_t index_col0) noexcept -> Expected<uint32_t>;
    auto merge_word_table_cells(HybridTxEngine*, const WordTableMergeOptions&) noexcept -> Expected<uint32_t>;
    auto split_word_table_cell(HybridTxEngine*, const WordTableSplitOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_word_style(Text target_locator, bool include_chain, bool resolve_theme_rgba, WordStyleInspectResult&) const noexcept -> Expected<void>;
    auto define_word_style(HybridTxEngine*, const WordDefineStyleOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_word_numbering(Text block_id, bool has_offset, uint32_t offset, bool has_limit, uint32_t limit, bool include_definitions, bool include_paragraphs, WordInspectNumberingResult&) const noexcept -> Expected<void>;
    auto set_word_paragraph_numbering(HybridTxEngine*, const WordSetParagraphNumberingOptions&) noexcept -> Expected<uint32_t>;
    auto list_word_fields(Text block_id, Text field_type, WordListFieldsResult&) const noexcept -> Expected<void>;
    auto move_word_field(HybridTxEngine*, const WordMoveFieldOptions&) noexcept -> Expected<uint32_t>;
    auto update_word_field(HybridTxEngine*, const WordUpdateFieldOptions&) noexcept -> Expected<uint32_t>;
    auto validate_word_references(bool check_stale_labels, WordValidateReferencesResult&) const noexcept -> Expected<void>;
    auto add_word_toc(HybridTxEngine*, const WordAddTocOptions&) noexcept -> Expected<uint32_t>;
    auto add_word_footnote(HybridTxEngine*, const WordAddFootnoteOptions&) noexcept -> Expected<uint32_t>;
    auto add_word_caption(HybridTxEngine*, const WordAddCaptionOptions&) noexcept -> Expected<uint32_t>;
    auto inspect_word_notes(const WordInspectNotesOptions&, WordNotesInspectResult&) const noexcept -> Expected<void>;
    auto manage_word_notes(HybridTxEngine*, const WordManageNotesOptions&) noexcept -> Expected<uint32_t>;
    auto add_word_comment(HybridTxEngine*, const WordCommentAdd&) noexcept -> Expected<uint32_t>;
    auto manage_word_comments(HybridTxEngine*, const WordCommentManage&) noexcept -> Expected<uint32_t>;
    auto set_word_track_revisions(HybridTxEngine*, bool enabled) noexcept -> Expected<uint32_t>;
    auto manage_word_revisions(HybridTxEngine*, const WordRevisionManage&) noexcept -> Expected<uint32_t>;
    auto protect_word_document(HybridTxEngine*, const WordDocumentProtect&) noexcept -> Expected<uint32_t>;
    auto add_word_document_task(HybridTxEngine*, const WordDocumentTaskAdd&) noexcept -> Expected<uint32_t>;
    auto update_word_document_task(HybridTxEngine*, const WordDocumentTaskUpdate&) noexcept -> Expected<uint32_t>;
    auto insert_word_omml(HybridTxEngine*, const WordOmmlInsert&) noexcept -> Expected<uint32_t>;
    auto inspect_word_omml(Text anchor_locator, WordOmmlInspection&) const noexcept -> Expected<void>;
    auto set_fragment_math(const OmmlTreeInput&) noexcept -> Expected<void>;
    auto read_word_story(Text story, Text part_uri, uint64_t offset, uint32_t limit,
                         struct WordStoryReadResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_styles(const WordRenderQuerySpec&, WordRenderStylesData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_numbering(const WordRenderQuerySpec&, WordRenderNumberingData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_layout(const WordRenderQuerySpec&, WordRenderLayoutData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_tables(const WordRenderQuerySpec&, WordRenderTablesData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_text(const WordRenderQuerySpec&, WordRenderTextData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_fields(const WordRenderQuerySpec&, WordRenderFieldsData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_bookmarks(const WordRenderQuerySpec&, WordRenderBookmarksData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_word_media(const WordRenderQuerySpec&, WordRenderMediaData&, Cancel = {}) const noexcept -> Expected<void>;
#endif
#if OPENXML_ENABLE_DECK
    auto add_deck_slides(HybridTxEngine*, const DeckAddSlideSpec&, uint32_t count, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto duplicate_deck_slide(HybridTxEngine*, const DeckDuplicateSlideSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto delete_deck_slide(HybridTxEngine*, Text slide_locator, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto move_deck_slide(HybridTxEngine*, const DeckMoveSlideSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto import_deck_slide(HybridTxEngine*, const DeckImportSlideSpec&, Cancel = {}, Blob* captured_source = nullptr) noexcept -> Expected<uint32_t>;
    auto set_deck_slide_size(HybridTxEngine*, const DeckSlideSizeSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_slide_hidden(HybridTxEngine*, Text slide_locator, bool hidden, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_slide_background(HybridTxEngine*, const DeckSlideBackgroundSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto list_deck_layouts(DeckLayoutsResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto inspect_deck_theme(bool include_placeholders, bool include_text_styles, DeckThemeInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto inspect_deck_slide(const DeckInspectSlideSpec&, DeckSlideInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto set_deck_theme_colors_fonts(HybridTxEngine*, const DeckSetThemeColorsFontsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto edit_deck_master_layout(HybridTxEngine*, const DeckEditMasterLayoutSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto clone_deck_layout(HybridTxEngine*, const DeckCloneLayoutSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_placeholder_text(HybridTxEngine*, const DeckPlaceholderTextSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_text(HybridTxEngine*, const DeckSetShapeTextSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto read_deck_text(const DeckReadTextSpec&, DeckReadTextResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto replace_deck_text(HybridTxEngine*, const DeckReplaceTextSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto add_deck_text_box(HybridTxEngine*, const DeckAddTextBoxSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto fill_deck_template(HybridTxEngine*, const DeckFillTemplateSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto bind_deck_slide_data(HybridTxEngine*, const DeckBindSlideDataSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_list_style(HybridTxEngine*, const DeckSetListStyleSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto add_deck_shape(HybridTxEngine*, const DeckAddShapeSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_fill(HybridTxEngine*, const DeckSetShapeFillSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_shadow(HybridTxEngine*, const DeckSetShapeShadowSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_geometry(HybridTxEngine*, const DeckSetShapeGeometrySpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto delete_deck_shape(HybridTxEngine*, Text shape_locator, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto group_deck_shapes(HybridTxEngine*, const DeckGroupShapesSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto ungroup_deck_shape(HybridTxEngine*, Text slide_locator, Text shape_locator, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto add_deck_connector(HybridTxEngine*, const DeckAddConnectorSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto bind_deck_connector(HybridTxEngine*, const DeckBindConnectorSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto align_deck_shapes(HybridTxEngine*, const DeckAlignShapesSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_hyperlink(HybridTxEngine*, const DeckSetShapeHyperlinkSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_zorder(HybridTxEngine*, Text shape_locator, Text slide_locator, uint8_t action, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_shape_metadata(HybridTxEngine*, const DeckSetShapeMetadataSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto add_deck_table(HybridTxEngine*, const DeckAddTableSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto update_deck_table_cells(HybridTxEngine*, const DeckUpdateTableCellsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto merge_deck_table_cells(HybridTxEngine*, const DeckMergeTableCellsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto insert_deck_table_rows(HybridTxEngine*, const DeckInsertTableRowsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto delete_deck_table_rows(HybridTxEngine*, const DeckDeleteTableRowsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto insert_deck_table_columns(HybridTxEngine*, const DeckInsertTableColumnsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto delete_deck_table_columns(HybridTxEngine*, const DeckDeleteTableColumnsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto inspect_deck_table(Text slide_locator, Text shape_locator, DeckTableInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto add_deck_image(HybridTxEngine*, const DeckAddImageSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto replace_deck_image(HybridTxEngine*, const DeckReplaceImageSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_image_crop(HybridTxEngine*, const DeckSetImageCropSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto extract_deck_images(Text image_id, uint8_t action, DeckExtractImagesResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto add_deck_ole_object(HybridTxEngine*, const DeckAddOleObjectSpec&, Cancel = {}, Blob* captured_source = nullptr) noexcept -> Expected<uint32_t>;
    auto add_deck_av_media(HybridTxEngine*, const DeckAddAvMediaSpec&, Cancel = {}, Blob* captured_source = nullptr) noexcept -> Expected<uint32_t>;
    auto add_deck_chart(HybridTxEngine*, const DeckAddChartSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto update_deck_chart_data(HybridTxEngine*, const DeckUpdateChartDataSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto inspect_deck_chart(Text slide_locator, Text shape_locator, DeckChartInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto inspect_deck_smartart(Text slide_locator, Text shape_locator, DeckSmartArtInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto edit_deck_smartart(HybridTxEngine*, const DeckEditSmartArtSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto manage_deck_slide_notes(HybridTxEngine*, Text slide_locator, uint8_t action, bool has_text, Text text, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto set_deck_transition(HybridTxEngine*, const DeckSetTransitionSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto add_deck_animation(HybridTxEngine*, const DeckAddAnimationSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto inspect_deck_animations(Text slide_locator, Text shape_locator, DeckAnimationsInspectResult&, Cancel = {}) const noexcept -> Expected<void>;
    auto remove_deck_animation(HybridTxEngine*, const DeckRemoveAnimationSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto manage_deck_comments(HybridTxEngine*, const DeckManageCommentsSpec&, Cancel = {}) noexcept -> Expected<uint32_t>;
    auto read_deck_slide(uint32_t slide_index0, bool include_notes, struct SlideReaderPageData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_deck_presentation(struct DeckRenderPresentationData&, Cancel = {}) const noexcept -> Expected<void>;
    auto project_deck_slide(const struct DeckRenderQuerySpec&, struct DeckRenderSlideData&, Cancel = {}) const noexcept -> Expected<void>;
#endif
};

// Published roots have no back pointer into the live document. Only the
// registry links below can change, under the environment's diagnostic lock.
class ImmutableRenderSnapshot {
    friend struct EnvControlBlock;
    Document image_;
    std::size_t debit_{};
    uint64_t root_{}, id_{};
    ImmutableRenderSnapshot* next_{};
    ImmutableRenderSnapshot** link_{};
public:
    explicit ImmutableRenderSnapshot(Environment& env) noexcept : image_(env) {}
    ~ImmutableRenderSnapshot();
    auto pin(const Document&, uint64_t root) noexcept -> Expected<void>;
    void track(uint64_t id) noexcept;
    const Document& image() const noexcept { return image_; }
    uint64_t root() const noexcept { return root_; }
    auto changes(uint64_t base) const noexcept -> ChangeSet;
};

enum class WriteState : unsigned { Ready, Editing, Pending, Publishing, Restoring, Quarantined };

// All transitions run under the document's exclusive gate. The published
// root is never a write target until the no-fail exchange in publish().
class HybridTxEngine {
    friend class Document;
#if OPENXML_ENABLE_WORD
    struct ParagraphBatch;
    ParagraphBatch* paragraphs_{};
    auto append_paragraph(Document&, const WordTextEdit&) noexcept -> Expected<uint32_t>;
    void discard_paragraphs() noexcept;
#endif
    struct Checkpoint;
    auto before_replace(const Document&, std::size_t index, Cancel) noexcept -> Expected<void>;
    auto before_structural(const Document&, Cancel) noexcept -> Expected<void>;
    Checkpoint* saved_{};
    uint64_t base_{}, prepared_{}, owner_{}, next_mark_{1};
    WriteState state_{WriteState::Ready};
    bool writable_{true};
    void pop() noexcept;
public:
    HybridTxEngine() = default;
    HybridTxEngine(const HybridTxEngine&) = delete;
    HybridTxEngine& operator=(const HybridTxEngine&) = delete;
    ~HybridTxEngine();
    WriteState state() const noexcept { return state_; }
    bool owns(uint64_t id) const noexcept {
        return (state_ == WriteState::Editing || state_ == WriteState::Pending ||
                state_ == WriteState::Publishing) && owner_ == id;
    }
    bool readable() const noexcept { return state_ != WriteState::Quarantined; }
    bool writable() const noexcept { return writable_; }
    void restrict_writes() noexcept { writable_ = false; }
    // External publication reserves the writer without cloning or exchanging the root.
    auto reserve_export() noexcept -> Expected<void> {
        if (!writable_) return std::unexpected(InternalError::ReadOnly);
        if (state_ != WriteState::Ready) return std::unexpected(InternalError::Conflict);
        state_ = WriteState::Publishing;
        owner_ = 0;
        return {};
    }
    void release_export() noexcept { state_ = WriteState::Ready; }
    auto begin(Document& root, Document& draft, uint64_t owner) noexcept -> Expected<void>;
#if OPENXML_ENABLE_WORD
    auto flush_paragraphs(Document&, Cancel = {}) noexcept -> Expected<void>;
#endif
    auto savepoint(Document& draft, std::size_t recorded) noexcept -> Expected<uint64_t>;
    auto rewind(Document& draft, uint64_t mark) noexcept -> Expected<std::size_t>;
    auto prepare(Document& root, Document& draft, Cancel = {}, bool track_history = false) noexcept -> Expected<void>;
    auto start_publish(Document& root, Document& draft, uint64_t candidate) noexcept -> Expected<void>;
    void finish_publish(Document& root, Document& draft) noexcept;
    auto publish(Document& root, Document& draft, uint64_t candidate) noexcept -> Expected<void>;
    auto restore(Document& root) noexcept -> Expected<void>;
};

} // namespace ox
