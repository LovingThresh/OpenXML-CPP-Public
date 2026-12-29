#pragma once

/**
 * @file WordTypes.hpp
 * @brief Math values, document commands and story reading.
 */

#include "ox/PackageTypes.hpp"

namespace ox {

struct Column { std::int64_t width; Text text; };
struct MathNode {
    unsigned kind, role, parent, child, sibling;
    Text text;
    unsigned fraction;
    bool hide_degree;
};
struct OmmlProps {
    uint32_t begin_char_utf32{};
    uint32_t end_char_utf32{};
    uint16_t matrix_rows{};
    uint16_t matrix_cols{};
    uint8_t frac_type{};
    uint8_t delim_grow{};
    uint8_t rad_hide_deg{};
    uint8_t script_style{};
    bool has_begin_char{};
    bool has_end_char{};
    bool has_matrix_rows{};
    bool has_matrix_cols{};
    bool has_frac_type{};
    bool has_delim_grow{};
    bool has_rad_hide_deg{};
    bool has_script_style{};
};
struct OmmlNode {
    uint16_t kind{};
    uint16_t role{};
    uint32_t parent_idx{UINT32_MAX};
    uint32_t first_child_idx{UINT32_MAX};
    uint32_t next_sibling_idx{UINT32_MAX};
    uint32_t text_offset{};
    uint32_t text_len{};
    uint32_t props_idx{UINT32_MAX};
    uint32_t flags{};
};
struct OmmlTreeInput {
    std::span<const OmmlNode> nodes{};
    Text utf8_pool{};
    std::span<const OmmlProps> props_pool{};
    uint32_t max_depth_limit{64};
    uint8_t display_mode{};
};
struct WordOmmlInsert {
    Text anchor_locator{};
    uint32_t insert_position{};
    bool has_offset{};
    uint32_t char_offset_utf8{};
    OmmlTreeInput tree{};
};
struct WordOmmlEquation {
    Text block_id{};
    uint8_t display_mode{};
    Text utf8_pool{};
    Text raw_xml{};
    std::span<const OmmlNode> nodes{};
    std::span<const OmmlProps> props_pool{};
};
struct WordOmmlInspection {
    SlabArena arena;
    Vec<WordOmmlEquation> equations;
    explicit WordOmmlInspection(Environment& env) noexcept
        : arena(env.memory, Budget::staging), equations(env.memory, Budget::staging) {}
};

#if OPENXML_ENABLE_WORD
struct WordTableCellInit {
    Text text{};
    Text shading{};
    Text v_align{};
    bool has_shading{};
    bool has_v_align{};
};

struct WordTableAddOptions {
    std::span<const WordTableCellInit> cells{};
    std::span<const uint32_t> row_offsets{};
    std::span<const int64_t> col_widths_emu{};
    std::span<const int64_t> row_heights_emu{};
    Text style{};
    Text row_height_rule{};
    Text alignment{};
    Text borders{};
    Text vertical_alignment{};
    Text anchor{};
    Text position{};
    uint32_t rows{};
    uint32_t columns{};
    int32_t table_width_pt100{};
    int32_t row_height_pt100{};
    bool has_data{};
    bool has_rows{};
    bool has_columns{};
    bool has_table_width{};
    bool has_row_height{};
    bool has_header_row{};
    bool header_row{true};
    bool has_repeat_header{};
    bool repeat_header{};
};

struct WordTableCellUpdate {
    uint32_t row{};
    uint32_t col{};
    Text text{};
    Text shading{};
    Text v_align{};
    Text row_height_rule{};
    int32_t row_height_pt100{};
    bool has_text{};
    bool has_shading{};
    bool has_v_align{};
    bool has_row_height{};
};

struct WordTableInsertColumnsOptions {
    Text table_locator{};
    std::span<const int64_t> col_widths_emu{};
    std::span<const Text> initial_cell_texts{};
    int64_t default_width_emu{914400};
    uint32_t insert_at_col0{};
    uint32_t col_count{};
    uint8_t merge_conflict_policy{};
    bool has_default_width{};
    bool copy_adjacent_style{true};
    bool adjust_table_grid{true};
};

struct WordTableInsertRowsOptions {
    Text table_id{};
    std::span<const Text> values{};
    std::span<const uint32_t> row_offsets{};
    Text row_height_rule{};
    uint32_t index_row0{};
    uint32_t count{1};
    int32_t row_height_pt100{};
    bool has_index{};
    bool has_values_2d{};
    bool has_row_height{};
};

struct WordTableMergeOptions {
    Text table_id{};
    uint32_t start_row0{};
    uint32_t start_col0{};
    uint32_t end_row0{};
    uint32_t end_col0{};
    bool discard_content{};
    bool allow_overwrite_existing_merge{};
};

struct WordTableSplitOptions {
    Text table_id{};
    uint32_t row0{};
    uint32_t col0{};
    bool has_target_rows{};
    uint32_t target_rows{};
    bool has_target_cols{};
    uint32_t target_cols{};
    bool distribute_content{};
};

struct WordTableSummary {
    uint32_t table_index{};
    Text block_id{}, stable_uid{};
    Text tbl_style{};
    uint32_t row_count{};
    uint32_t col_count{};
};

struct WordTableInspectCell {
    uint32_t row{};
    uint32_t col{};
    uint32_t grid_span{1};
    uint32_t width_dxa{};
    uint8_t v_merge{}; // 0=none, 1=restart, 2=continue
    Text text{};
    Text v_align{};
    Text shading{};
};

struct WordTableInspectRow {
    uint32_t row{};
    uint32_t first_cell{};
    uint32_t cell_count{};
    uint32_t height_dxa{};
    Text height_rule{};
    bool is_header{};
};

struct WordTableInspectResult {
    SlabArena arena;
    Vec<WordTableSummary> summaries;
    Vec<uint32_t> grid_cols_dxa;
    Vec<WordTableInspectRow> rows;
    Vec<WordTableInspectCell> cells;
    bool is_detail{};
    uint32_t table_index{};
    Text block_id{}, stable_uid{};
    Text tbl_style{};
    Text alignment{};
    uint32_t table_width_dxa{};
    uint32_t row_count{};
    uint32_t col_count{};
    explicit WordTableInspectResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          summaries(env.memory, Budget::staging),
          grid_cols_dxa(env.memory, Budget::staging),
          rows(env.memory, Budget::staging),
          cells(env.memory, Budget::staging) {}
};

struct WordStyleInspectResult {
    SlabArena arena;
    Text style_id{};
    Text font_family{};
    Text source_style_id{};
    int32_t font_size_pt100{1100};
    uint32_t foreground_rgba8{0x000000ffu};
    uint32_t source_layer{}; // 0=app_default,1=doc_default,2=table,3=numbering,4=para_style,5=char_style,6=direct
    uint8_t bold{1};         // OPENXML_TRIBOOL_NO=1, YES=2
    uint8_t italic{1};
    bool has_foreground{};
    bool cycle_detected{};
    bool chain_truncated{};
    explicit WordStyleInspectResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging) {}
};

struct WordTabStopSpec {
    int32_t position_pt100{};
    Text alignment{};
    Text leader{};
};

struct WordDefineStyleOptions {
    Text kind{};
    Text style_id{};
    Text name{};
    Text based_on{};
    Text next_style{};
    Text font{};
    Text east_asia_font{};
    Text complex_script_font{};
    Text alignment{};
    double line_spacing{};
    Text line_spacing_rule{};
    std::span<const WordTabStopSpec> tab_stops{};
    Text borders{};
    Text fill{};
    Text vertical_alignment{};
    int32_t size_pt100{};
    uint32_t color_rgba8{};
    int32_t character_spacing_pt100{};
    int32_t space_before_pt100{};
    int32_t space_after_pt100{};
    int32_t indent_left_pt100{};
    int32_t indent_right_pt100{};
    int32_t first_line_pt100{};
    int32_t hanging_pt100{};
    uint32_t num_id{};
    uint32_t ilvl{};
    uint8_t bold{};
    uint8_t italic{};
    uint8_t keep_next{};
    uint8_t keep_lines{};
    uint8_t widow_control{};
    uint8_t page_break_before{};
    uint8_t suppress_numbering{};
    bool has_line_spacing{};
    bool has_size{};
    bool has_color{};
    bool has_char_spacing{};
    bool has_space_before{};
    bool has_space_after{};
    bool has_indent_left{};
    bool has_indent_right{};
    bool has_first_line{};
    bool has_hanging{};
    bool has_num_id{};
    bool has_ilvl{};
};

struct WordRunFormat {
    Text style{}, font{}, east_asia{}, complex{}, underline{}, highlight{}, vertical{};
    uint32_t color{};
    int32_t size{}, spacing{};
    uint8_t bold{}, italic{}, strike{}, hidden{};
    bool has_color{}, has_spacing{};
};
struct WordParagraphFormat {
    Text style{}, alignment{}, borders{};
    uint8_t page_break{}, keep_next{}, keep_lines{}, widow_control{};
    int32_t before{-1}, after{-1}, line{-1}, left{-1}, right{-1}, first_line{-1}, hanging{-1};
    uint32_t num_id{}, level{};
    bool numbered{}, has_level{}, suppress{};
    std::span<const WordTabStopSpec> tabs{};
};
struct WordRun { Text text; WordRunFormat format{}; };
struct WordListItem { Text text{}; uint32_t level{}, first{}, count{}; };
struct WordStyleMapping { Text key, style; };
struct WordTextEdit {
    enum class Kind { Add, Heading, List, Markdown, Set, Replace, Format, Style, Split, Textbox, Hyperlink };
    Kind kind;
    Text block{}, anchor{}, position{}, hash{}, old{}, replacement{}, author{}, shape{};
    Text list_kind{}, number_format{}, markdown{}, url{}, link_anchor{}, new_link_anchor{}, label{};
    std::span<const Text> ids{};
    std::span<const WordListItem> items{};
    std::span<const WordRun> runs{}, prepend{}, append{};
    std::span<const WordStyleMapping> styles{};
    WordRunFormat format{};
    WordParagraphFormat paragraph{};
    uint32_t level{}, start{1}, occurrence{}, expected{}, cap{}, break_index{};
    bool single{}, has_expected{}, match_case{true}, escapes{}, track{}, clear{}, clamp{}, list_links{}, update_link_anchor{};
};
struct WordTextQuery {
    Text block{}, story{};
    uint32_t offset{}, limit{UINT32_MAX};
    bool runs{}, tokens{};
};
struct WordTextLine {
    Text block{}, text{}, story{}, part{}, style{}, hash{}, stable_uid{};
    uint32_t first{}, count{};
};
struct WordTextRun {
    Text text{}, color{}, font{}, style{}, underline{}, east_asia{}, highlight{}, relationship{}, anchor{}, url{};
    uint32_t first{}, count{}, half_points{};
    bool bold{}, italic{}, strike{}, hidden{};
};
struct WordInlineToken { Text kind{}, text{}; };
struct WordTextResult {
    SlabArena arena;
    Vec<WordTextLine> lines;
    Vec<WordTextRun> runs;
    Vec<WordInlineToken> tokens;
    uint32_t total{};
    explicit WordTextResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging), lines(env.memory, Budget::staging),
          runs(env.memory, Budget::staging), tokens(env.memory, Budget::staging) {}
};

struct WordBlockEdit {
    enum class Kind { Delete, Move, Merge, Break } kind;
    std::span<const Text> blocks{};
    Text first{}, last{}, anchor{}, position{}, author{}, path{}, break_type{};
    Bytes data{};
    bool track{}, page_break{};
};
struct WordBookmark {
    Text name{}, id{}, scope{}, start_block{}, end_block{}, text{}, blocked_by{};
    uint32_t start_offset{}, end_offset{};
    bool spans_blocks{}, spans_cells{}, inside_field{}, column{}, hidden{}, balanced{};
};
struct WordBookmarks {
    SlabArena arena;
    Vec<WordBookmark> items;
    explicit WordBookmarks(Environment& env) noexcept
        : arena(env.memory, Budget::staging), items(env.memory, Budget::staging) {}
};
struct WordBookmarkEdit {
    Text name, text;
    bool match_case{}, keep_format{true}, internal{}, inside_field{}, column{}, duplicate{};
    Text new_name{};
    bool keep_text{}, update_references{};
};
struct WordBinding { Text key, value; };
using WordRecord = std::span<const WordBinding>;
struct WordTemplateTable {
    Text name;
    std::span<const WordRecord> rows;
};
struct WordTemplateFill {
    WordRecord data{};
    std::span<const WordTemplateTable> tables{};
    Text opening{"{{"}, closing{"}}"};
    bool strict{};
    uint32_t expected{};
};
struct WordMergeRegion {
    Text name, start, end, repeat;
};
struct WordMailMerge {
    std::span<const WordRecord> records{};
    std::span<const WordMergeRegion> regions{};
    uint32_t max_records{10000}, max_blocks{50000};
    bool preview{}, keep_empty{};
    Text unmatched{"keep"};
};
struct WordControl {
    Text tag, alias, kind, value;
    std::span<const WordBinding> items{};
    bool strict{};
    uint32_t expected{};
};
struct WordHeaderContent {
    Text text{};
    bool present{}, page{}, total{};
};
struct WordHeaderEdit {
    WordHeaderContent header{}, footer{};
    Text kind{};
    uint32_t section{};
    bool has_section{}, append{};
    uint8_t first_page{};
};
struct WordWatermark {
    Text text{}, font{}, source{}, title{};
    uint32_t color{0xc0c0c0ff};
    int32_t opacity{50000}, width{46800}, height{11700};
    bool diagonal{true}, washout{true};
};
struct WordSectionEdit {
    Text type{}, paper{}, orientation{}, border_color{};
    int32_t width{}, height{}, border_size{};
    std::array<int32_t, 7> margins{-1,-1,-1,-1,-1,-1,-1};
    uint32_t columns{}, start{};
    bool get{}, add{}, has_start{}, has_margins{}, has_borders{};
};
struct WordHeaderInfo {
    Text id{}, uri{}, text{};
    bool page{}, total{}, inherited{};
};
struct WordSectionInfo {
    Text type{}, orientation{}, border_color{}, grid{}, line_restart{};
    std::array<int32_t, 7> margins{};
    uint32_t index{}, width{}, height{}, columns{1}, start{}, border_size{}, line_count{}, grid_pitch{};
    bool first_page{}, has_start{}, has_margins{};
    std::array<WordHeaderInfo, 6> stories{};
};
struct WordLayout {
    SlabArena arena;
    Vec<WordSectionInfo> sections;
    Text theme{};
    uint32_t count{}, paragraphs{}, tables{}, tab_stop{}, zoom{};
    bool even_odd{}, track{};
    explicit WordLayout(Environment& env) noexcept
        : arena(env.memory, Budget::staging), sections(env.memory, Budget::staging) {}
};

struct WordNumberingLevelInfo {
    uint32_t ilvl{};
    uint32_t start{1};
    Text format{};
    Text text{};
};

struct WordNumberingDefInfo {
    uint32_t num_id{};
    uint32_t abstract_num_id{};
    uint32_t first_level{};
    uint32_t level_count{};
};

struct WordNumberingParaInfo {
    uint32_t para_index{};
    Text block_id{};
    bool numbered{};
    bool suppressed{};
    uint32_t num_id{};
    uint32_t ilvl{};
    Text style_id{};
    Text text{};
};

struct WordInspectNumberingResult {
    SlabArena arena;
    Vec<WordNumberingLevelInfo> levels;
    Vec<WordNumberingDefInfo> definitions;
    Vec<WordNumberingParaInfo> paragraphs;
    uint32_t total_numbered{};
    explicit WordInspectNumberingResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          levels(env.memory, Budget::staging),
          definitions(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging) {}
};

struct WordSetParagraphNumberingOptions {
    Text block_id{};
    std::span<const Text> block_ids{};
    Text expected_content_hash{};
    uint32_t num_id{};
    uint32_t ilvl{};
    uint32_t restart_at{};
    uint8_t suppress_numbering{};
    bool has_num_id{};
    bool has_ilvl{};
    bool has_restart_at{};
};

struct WordFieldInfo {
    Text field_id{};
    Text block_id{};
    Text field_type{};
    Text instruction{};
    Text cached_text{};
    bool is_complex{};
};

struct WordListFieldsResult {
    SlabArena arena;
    Vec<WordFieldInfo> fields;
    explicit WordListFieldsResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging), fields(env.memory, Budget::staging) {}
};

struct WordMoveFieldOptions {
    Text field_id{};
    Text block_id{};
    Text position{};
    Text anchor_text{};
    uint32_t occurrence{1};
    bool has_occurrence{};
};

struct WordUpdateFieldOptions {
    Text field_id{};
    Text target_bookmark{};
    std::span<const Text> switches{};
    Text instruction{};
    Text cached_text{};
    Text extract_trailing_text{};
    bool has_instruction{};
    bool has_cached_text{};
    bool has_extract_trailing{};
    bool evaluate{};
};

struct WordReferenceIssue {
    Text field_id{};
    Text kind{};
    Text target{};
    Text message{};
};

struct WordValidateReferencesResult {
    SlabArena arena;
    Vec<WordReferenceIssue> issues;
    uint32_t broken_count{};
    uint32_t stale_count{}, total_fields{}, empty_count{};
    bool valid{true};
    explicit WordValidateReferencesResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging), issues(env.memory, Budget::staging) {}
};

struct WordAddTocOptions {
    Text title_text{};
    Text title_style{};
    Text position{};
    Text anchor{};
    Text before{};
    Text after{};
    uint32_t min_level{1};
    uint32_t max_level{3};
    bool has_title_text{};
    bool hyperlinks{true};
    bool show_page_numbers{true};
    bool update_fields_on_open{true};
};

struct WordAddFootnoteOptions {
    Text kind{};
    Text body_text{};
    Text text{};
};

struct WordInspectNotesOptions {
    Text kind{};
    bool has_note_id{};
    int32_t note_id{};
    bool include_separators{};
};

struct WordNoteAnchor {
    Text block_id{};
    Text para_uid{};
};

struct WordNoteInfo {
    Text kind{};
    int32_t id{};
    Text type{};
    bool is_separator{};
    Text text{};
    uint32_t paragraph_count{};
    uint32_t reference_count{};
    uint32_t first_anchor{};
    uint32_t anchor_count{};
};

struct WordOrphanNoteRef {
    Text kind{};
    int32_t id{};
    Text block_id{};
    Text para_uid{};
    Text reason{};
};

struct WordNotesInspectResult {
    SlabArena arena;
    Text kind{};
    uint32_t footnote_count{};
    uint32_t endnote_count{};
    uint32_t separator_count{};
    Vec<int32_t> footnote_separator_ids;
    Vec<int32_t> endnote_separator_ids;
    Vec<WordNoteInfo> notes;
    Vec<WordNoteAnchor> anchors;
    Vec<WordOrphanNoteRef> orphan_references;
    explicit WordNotesInspectResult(Environment& env) noexcept
        : arena(env.memory, Budget::staging),
          footnote_separator_ids(env.memory, Budget::staging),
          endnote_separator_ids(env.memory, Budget::staging),
          notes(env.memory, Budget::staging),
          anchors(env.memory, Budget::staging),
          orphan_references(env.memory, Budget::staging) {}
};

struct WordManageNotesOptions {
    Text kind{};
    uint8_t action{};
    bool has_note_id{};
    int32_t note_id{};
    bool has_text{};
    Text text{};
    Text body_text{};
    Text block_id{};
};

struct WordAddCaptionOptions {
    Text kind{};
    Text description{};
    Text cross_ref_target{};
    Text cross_ref_prefix{};
    uint32_t chapter_number{};
    bool has_chapter_number{};
    bool chapter_numbered{};
};

struct WordCommentAdd {
    Text block_id{};
    Text quote{};
    Text expected_hash{};
    Text text{};
    Text author{};
    Text initials{};
    Text timestamp_utc{};
    uint32_t start_offset{};
    uint32_t end_offset{};
    bool has_start{};
    bool has_end{};
    bool allow_overlap{};
};

struct WordCommentManage {
    uint8_t action{};
    Text comment_id{};
    Text text{};
    Text author{};
    Text initials{};
    Text timestamp_utc{};
    bool has_done{};
    bool done{true};
};

struct WordRevisionManage {
    uint8_t action{};
    Text revision_id{};
    std::span<const Text> revision_ids{};
};

struct WordDocumentProtect {
    Text kind{};
    bool enforce{true};
    bool allow_formatting{};
};

struct WordDocumentTaskAdd {
    Text comment_id{};
    Text assignee{};
    Text due_utc{};
};

struct WordDocumentTaskUpdate {
    Text task_id{};
    Text assignee{};
    bool done{};
};

struct WordRenderQuerySpec;
struct WordRenderThemeColorData;
struct WordRenderStyleEntryData;
struct WordRenderStylesData;
struct WordRenderNumberingLevelData;
struct WordRenderNumberingDefData;
struct WordRenderNumberingItemData;
struct WordRenderNumberingData;
struct WordRenderHeaderFooterRefData;
struct WordRenderSectionData;
struct WordRenderLayoutData;
struct WordRenderTableData;
struct WordRenderTableRowData;
struct WordRenderTableCellData;
struct WordRenderTablesData;
struct WordRenderParagraphData;
struct WordRenderRunData;
struct WordRenderTextData;
struct WordRenderFieldData;
struct WordRenderFieldsData;
struct WordRenderBookmarkData;
struct WordRenderBookmarksData;
struct WordRenderMediaItemData;
struct WordRenderMediaData;

struct WordStoryReaderConfig {
    uint32_t scope{};
    uint32_t part_index{};
    Text part_uri{};
    uint64_t offset{};
    uint32_t limit{};
    uint64_t max_zip_bytes{};
    uint64_t max_relationship_bytes{};
    uint64_t max_part_bytes{};
    uint64_t max_paragraph_group_bytes{};
};

struct WordStoryParagraphData {
    uint64_t ordinal{};
    uint32_t table_depth{};
    uint32_t textbox_depth{};
    uint32_t scope{};
    Text part_uri{};
    Text paragraph_id{};
    Text record_id{};
    Text text{};
};

struct WordStoryReaderStatsData {
    uint64_t paragraphs_read{};
    uint64_t paragraphs_scanned{};
    uint64_t zip_bytes{};
    uint64_t declared_bytes{};
    uint64_t inflated_bytes{};
    uint64_t peak_parser_bytes{};
    Text part_uri{};
    uint32_t scope{};
};

struct WordStoryReadResult {
    SlabArena strings;
    Text story{};
    Text part_uri{};
    uint32_t scope{};
    bool window_end{};
    bool has_more{};
    Vec<WordStoryParagraphData> paragraphs;
    explicit WordStoryReadResult(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          paragraphs(env.memory, Budget::staging) {}
};

class WordStoryReaderCursor {
    struct Impl;
    Environment* env_{};
    Impl* impl_{};
public:
    WordStoryReaderCursor() = default;
    WordStoryReaderCursor(const WordStoryReaderCursor&) = delete;
    auto operator=(const WordStoryReaderCursor&) -> WordStoryReaderCursor& = delete;
    ~WordStoryReaderCursor();

    auto open(Environment& env, Text path, const WordStoryReaderConfig& cfg, Cancel cancel = {}) noexcept -> Expected<void>;
    auto next(uint32_t& out_step, WordStoryParagraphData& out_paragraph, Cancel cancel = {}) noexcept -> Expected<void>;
    auto skip(uint64_t count, uint64_t& out_skipped, Cancel cancel = {}) noexcept -> Expected<void>;
    auto stats() const noexcept -> WordStoryReaderStatsData;
    void close() noexcept;
};
#endif

} // namespace ox
