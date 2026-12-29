/// @file Word.hpp
/// @brief WordprocessingML fluent facade and WordStoryReader RAII wrapper for OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>
#include <openxml/c/openxml_stream.h>
#include <openxml/fluent/Document.hpp>
#include <openxml/fluent/Omml.hpp>
#include <openxml/fluent/Session.hpp>

#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace openxml::fluent {

/// @brief Conflict policy when inserting columns across merged Word table cells.
enum class MergeConflictPolicy : uint8_t {
    Reject = OPENXML_MERGE_CONFLICT_POLICY_REJECT,
    Expand = OPENXML_MERGE_CONFLICT_POLICY_EXPAND,
    Split = OPENXML_MERGE_CONFLICT_POLICY_SPLIT,
};

/// @brief Inline formatted run descriptor for rich Word paragraphs.
struct WordRun {
    std::string_view text{};
    std::optional<bool> bold{};
    std::optional<bool> italic{};
    std::optional<bool> strike{};
    std::string_view underline{};
    std::string_view font{};
    std::string_view east_asia_font{};
    std::optional<double> size_pt{};
    std::string_view color{};
    std::string_view highlight{};
};

/// @brief Formatting options for WordFacade::format_text_range / format_text_occurrence.
/// Note: color_rgba8 must have opaque alpha (0xRRGGBBFF); use rgb(0x1F4E79).
struct WordTextFormat {
    std::optional<bool> bold{};
    std::optional<bool> italic{};
    std::optional<bool> strike{};
    std::optional<bool> hidden{};
    std::string_view underline{};
    std::string_view font{};
    std::string_view east_asia_font{};
    std::string_view highlight{};
    std::string_view vertical_alignment{};
    std::optional<double> size_pt{};
    std::optional<uint32_t> color_rgba8{};
};

/// @brief Named options for WordFacade::format_paragraph.
struct WordParagraphFormat {
    std::string_view alignment{};
    std::optional<bool> keep_next{};
    std::optional<bool> keep_lines{};
    std::optional<bool> widow_control{};
    std::optional<bool> page_break_before{};
    std::string_view borders{};
    std::optional<double> space_before_pt{};
    std::optional<double> space_after_pt{};
    std::optional<double> indent_left_pt{};
    std::optional<double> indent_right_pt{};
    std::optional<double> first_line_pt{};
    std::optional<double> hanging_pt{};
    std::optional<double> line_spacing{};
};

/// @brief Named options for WordFacade::define_style.
struct WordStyleOptions {
    std::string_view name{};
    std::string_view based_on{};
    std::string_view font{};
    std::optional<double> size_pt{};
    std::optional<uint32_t> color_rgba8{};
    std::optional<bool> bold{};
    std::optional<bool> italic{};
};

/// @brief Named options for WordFacade::set_header_footer.
struct WordHeaderFooterOptions {
    std::string_view kind = "default";
    std::string_view header_text{};
    std::string_view footer_text{};
    bool footer_page_number = false;
    bool footer_total_pages = false;
    std::optional<uint32_t> section_index{};
    std::optional<bool> different_first_page{};
    std::optional<bool> clear_existing{};
};

/// @brief Named options for WordFacade::configure_section.
struct WordSectionOptions {
    std::string_view page_size{};
    std::string_view orientation{};
    std::string_view break_type{};
    std::optional<double> margin_top_pt{};
    std::optional<double> margin_right_pt{};
    std::optional<double> margin_bottom_pt{};
    std::optional<double> margin_left_pt{};
    std::optional<uint32_t> columns{};
    uint8_t action = OPENXML_WORD_ACTION_CONFIGURE_SECTION_SET_FINAL;
};

/// @brief Named options for WordFacade::add_watermark.
struct WordWatermarkOptions {
    std::string_view text{};
    std::string_view font{};
    std::optional<uint32_t> color_rgba8{};
    std::optional<double> opacity{};
    bool diagonal = true;
};

/// @brief Named options for WordFacade::set_paragraph_numbering.
struct WordParagraphNumberingOptions {
    std::optional<uint32_t> num_id{};
    std::optional<uint32_t> ilvl{};
    std::optional<uint32_t> restart_at{};
    std::optional<bool> suppress_numbering{};
    std::string_view expected_content_hash{};
};

/// @brief Series descriptor for WordFacade::add_chart.
struct WordChartSeries {
    std::string name{};
    std::vector<double> values{};
    std::string color{};
};

/// @brief Named options for WordFacade::add_chart.
struct WordChartOptions {
    std::string_view chart_type = "column";
    std::string_view title{};
    std::vector<std::string> categories{};
    std::vector<WordChartSeries> series{};
};

/// @brief Facade for WordprocessingML commands executed directly over the C ABI.
class WordFacade {
public:
    /// Eager edits, stopping at the first error. Include Batch.hpp or fluent.hpp.
    [[nodiscard]] auto batch() const -> WordBatch;

    explicit WordFacade(openxml_doc_t* doc, openxml_tx_t* tx = nullptr) noexcept
        : target_(detail::ExecTarget::for_doc(doc, tx)) {}
    explicit WordFacade(detail::ExecTarget target) noexcept : target_(std::move(target)) {}

    [[nodiscard]] auto raw_doc() const noexcept -> openxml_doc_t* { return target_.doc; }
    [[nodiscard]] auto raw_tx() const noexcept -> openxml_tx_t* { return target_.tx; }
    [[nodiscard]] auto raw_session() const noexcept -> openxml_session_t* { return target_.session; }

    /// @brief Low-level escape hatch for invoking any C ABI command against this target.
    template <detail::EditRequest Req>
    [[nodiscard]] auto exec(const Req& req, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return exec(detail::operation<Req>::id, req, cancel);
    }

    template <typename Req>
    [[nodiscard]] auto exec(uint32_t op_id, const Req& req, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        return detail::exec_edit(target_, op_id, req, cancel);
    }

    [[nodiscard]] auto add_paragraph(std::string_view text, std::string_view style = {},
                                     std::string_view anchor = {}, std::string_view position = {},
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_paragraph_t>();
        req.text = to_str(text);
        set_present(req.present_bits, 2);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 0); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 1); }
        if (!style.empty()) { req.style = to_str(style); set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, req, cancel);
    }

    [[nodiscard]] auto add_paragraph(std::span<const WordRun> runs, std::string_view style = {},
                                     std::string_view anchor = {}, std::string_view position = {},
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder pool;
        const auto root = pool.add_array();
        for (const auto& r : runs) {
            if (r.size_pt && !(*r.size_pt >= 1.0 && *r.size_pt <= 1638.0))
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            const auto obj = pool.add_object(root);
            (void)pool.add_text(obj, r.text, "text");
            if (r.bold) (void)pool.add_bool(obj, *r.bold, "bold");
            if (r.italic) (void)pool.add_bool(obj, *r.italic, "italic");
            if (r.strike) (void)pool.add_bool(obj, *r.strike, "strike");
            if (!r.underline.empty()) (void)pool.add_text(obj, r.underline, "underline");
            if (!r.font.empty()) (void)pool.add_text(obj, r.font, "font");
            if (!r.east_asia_font.empty()) (void)pool.add_text(obj, r.east_asia_font, "east_asia_font");
            if (r.size_pt) (void)pool.add_number(obj, *r.size_pt, "size_pt");
            if (!r.color.empty()) (void)pool.add_text(obj, r.color, "color");
            if (!r.highlight.empty()) (void)pool.add_text(obj, r.highlight, "highlight");
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_add_paragraph_t>();
        req.runs = &tree;
        set_present(req.present_bits, 3);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 0); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 1); }
        if (!style.empty()) { req.style = to_str(style); set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH, req, cancel);
    }

    [[nodiscard]] auto add_paragraph(std::initializer_list<WordRun> runs, std::string_view style = {},
                                     std::string_view anchor = {}, std::string_view position = {},
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return add_paragraph(std::span<const WordRun>(runs.begin(), runs.size()), style, anchor, position, cancel);
    }

    [[nodiscard]] auto add_heading(uint32_t level, std::string_view text, std::string_view anchor = {},
                                   std::string_view position = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_heading_t>();
        req.level = level;
        set_present(req.present_bits, 4);
        req.text = to_str(text);
        set_present(req.present_bits, 0);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 2); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_ADD_HEADING, req, cancel);
    }

    [[nodiscard]] auto set_text(std::string_view block_id, std::string_view text,
                                std::string_view expected_content_hash = {},
                                const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_set_text_t>();
        req.block_id = to_str(block_id);
        req.text = to_str(text);
        set_present(req.present_bits, 1);
        if (!expected_content_hash.empty()) {
            req.expected_content_hash = to_str(expected_content_hash);
            set_present(req.present_bits, 0);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_SET_TEXT, req, cancel);
    }

    [[nodiscard]] auto replace_text(std::string_view old_text, std::string_view replacement,
                                    std::string_view block_id = {}, bool match_case = true,
                                    std::optional<uint32_t> expected_count = std::nullopt, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_replace_text_t>();
        req.old = to_str(old_text);
        set_present(req.present_bits, 3);
        req.replacement = to_str(replacement);
        if (!block_id.empty()) { req.block_id = to_str(block_id); set_present(req.present_bits, 1); }
        if (expected_count) { req.expected_count = *expected_count; set_present(req.present_bits, 5); }
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 7);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_REPLACE_TEXT, req, cancel);
    }

    [[nodiscard]] auto format_text_range(std::string_view block_id, const WordTextFormat& fmt,
                                         std::string_view expected_content_hash = {},
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder empty_fmt;
        (void)empty_fmt.add_object();
        const auto fmt_tree = empty_fmt.view();
        auto req = init_request<openxml_cmd_word_format_text_range_t>();
        req.block_id = to_str(block_id);
        set_present(req.present_bits, 1);
        if (!expected_content_hash.empty()) {
            req.expected_content_hash = to_str(expected_content_hash);
            set_present(req.present_bits, 2);
        }
        req.format = &fmt_tree;
        if (fmt.size_pt && !(*fmt.size_pt >= 1.0 && *fmt.size_pt <= 1638.0))
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        apply_text_format(req, fmt);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, req, cancel);
    }

    [[nodiscard]] auto format_paragraph(std::string_view block_id, const WordParagraphFormat& pfmt,
                                        std::string_view expected_content_hash = {},
                                        const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder empty_fmt;
        (void)empty_fmt.add_object();
        const auto fmt_tree = empty_fmt.view();

        NodePoolBuilder p_pool;
        const auto root = p_pool.add_object();
        auto add_pt = [&](std::string_view key, const std::optional<double>& value) -> bool {
            if (!value) return true;
            if (!(*value >= 0.0 && *value <= 1584.0)) return false;
            p_pool.add_number(root, *value, key);
            return true;
        };
        if (!pfmt.alignment.empty()) (void)p_pool.add_text(root, pfmt.alignment, "alignment");
        if (pfmt.keep_next) (void)p_pool.add_bool(root, *pfmt.keep_next, "keep_next");
        if (pfmt.keep_lines) (void)p_pool.add_bool(root, *pfmt.keep_lines, "keep_lines");
        if (pfmt.widow_control) (void)p_pool.add_bool(root, *pfmt.widow_control, "widow_control");
        if (pfmt.page_break_before) (void)p_pool.add_bool(root, *pfmt.page_break_before, "page_break_before");
        if (!pfmt.borders.empty()) (void)p_pool.add_text(root, pfmt.borders, "borders");
        if (!add_pt("space_before_pt", pfmt.space_before_pt) ||
            !add_pt("space_after_pt", pfmt.space_after_pt) ||
            !add_pt("indent_left_pt", pfmt.indent_left_pt) ||
            !add_pt("indent_right_pt", pfmt.indent_right_pt) ||
            !add_pt("first_line_pt", pfmt.first_line_pt) ||
            !add_pt("hanging_pt", pfmt.hanging_pt)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        if (pfmt.line_spacing) {
            if (!(*pfmt.line_spacing >= 0.01 && *pfmt.line_spacing <= 100.0)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            p_pool.add_number(root, *pfmt.line_spacing, "line_spacing");
        }
        const auto pfmt_tree = p_pool.view();

        auto req = init_request<openxml_cmd_word_format_text_range_t>();
        req.block_id = to_str(block_id);
        set_present(req.present_bits, 1);
        if (!expected_content_hash.empty()) {
            req.expected_content_hash = to_str(expected_content_hash);
            set_present(req.present_bits, 2);
        }
        req.format = &fmt_tree;
        req.paragraph_format = &pfmt_tree;
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, req, cancel);
    }

    [[nodiscard]] auto format_text_occurrence(std::string_view match_text, const WordTextFormat& fmt,
                                              uint32_t occurrence = 0, bool match_case = true,
                                              const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder sel;
        const auto sroot = sel.add_object();
        (void)sel.add_text(sroot, match_text, "text");
        if (occurrence > 0) (void)sel.add_integer(sroot, occurrence, "occurrence");
        const auto sel_tree = sel.view();

        NodePoolBuilder empty_fmt;
        (void)empty_fmt.add_object();
        const auto fmt_tree = empty_fmt.view();

        auto req = init_request<openxml_cmd_word_format_text_range_t>();
        req.text_occurrence = &sel_tree;
        set_present(req.present_bits, 0);
        req.format = &fmt_tree;
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 16);
        if (fmt.size_pt && !(*fmt.size_pt >= 1.0 && *fmt.size_pt <= 1638.0))
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        apply_text_format(req, fmt);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE, req, cancel);
    }

    [[nodiscard]] auto replace_textbox_text(std::string_view shape_locator, std::string_view old_text,
                                            std::string_view replacement, bool match_case = true,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_replace_textbox_text_t>();
        req.shape_locator = to_str(shape_locator);
        req.old = to_str(old_text);
        req.replacement = to_str(replacement);
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 0);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT, req, cancel);
    }

    [[nodiscard]] auto apply_style(std::string_view block_id, std::string_view style,
                                   bool clear_direct_formatting = false, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_apply_style_t>();
        req.block_id = to_str(block_id);
        set_present(req.present_bits, 0);
        req.style = to_str(style);
        req.clear_direct_formatting = tribool_u8(clear_direct_formatting);
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_APPLY_STYLE, req, cancel);
    }

    [[nodiscard]] auto add_list(std::span<const std::string_view> items, std::string_view kind = "bullet",
                                uint32_t start = 1, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_strings(items);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_add_list_t>();
        req.items = &tree;
        if (!kind.empty()) { req.kind = to_str(kind); set_present(req.present_bits, 0); }
        req.start = start;
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_ADD_LIST, req, cancel);
    }

    [[nodiscard]] auto add_list(std::initializer_list<std::string_view> items, std::string_view kind = "bullet",
                                uint32_t start = 1, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return add_list(std::span<const std::string_view>(items.begin(), items.size()), kind, start, cancel);
    }

    [[nodiscard]] auto add_markdown(std::string_view markdown, std::string_view anchor = {},
                                    std::string_view position = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_markdown_t>();
        req.markdown = to_str(markdown);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 1); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_ADD_MARKDOWN, req, cancel);
    }

    [[nodiscard]] auto add_hyperlink(std::string_view block_id, std::string_view url, std::string_view text = {},
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_manage_hyperlinks_t>();
        if (!block_id.empty()) { req.block_id = to_str(block_id); set_present(req.present_bits, 0); }
        req.url = to_str(url);
        set_present(req.present_bits, 1);
        const std::string_view label = text.empty() ? url : text;
        req.text = to_str(label);
        set_present(req.present_bits, 3);
        req.action = OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_ADD_EXTERNAL;
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, req, cancel);
    }

    [[nodiscard]] auto inspect_text(const ReadView& view, std::string_view block_id = {},
                                    uint8_t action = OPENXML_WORD_ACTION_INSPECT_TEXT_STORIES) const
        -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_word_inspect_text_t>();
        if (!block_id.empty()) { req.block_id = to_str(block_id); set_present(req.present_bits, 0); }
        req.action = action;
        set_present(req.present_bits, 4);
        return view.exec(OPENXML_OP_WORD_TEXT_INSPECT_TEXT, req);
    }

    [[nodiscard]] auto add_table(const std::vector<std::vector<std::string>>& rows, bool header_row = true,
                                 std::string_view style = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_table(rows);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_add_table_t>();
        req.data = &tree;
        set_present(req.present_bits, 0);
        if (!style.empty()) { req.style = to_str(style); set_present(req.present_bits, 1); }
        req.header_row = tribool_u8(header_row);
        set_present(req.present_bits, 14);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_ADD_TABLE, req, cancel);
    }

    [[nodiscard]] auto update_table_cells(std::string_view table_id, const std::vector<std::vector<std::string>>& cells,
                                          std::span<const int64_t> row_heights_emu = {}, std::string_view row_height_rule = {},
                                          const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        // Word updates use zero-based cell coordinates. Ragged rows leave trailing cells intact.
        NodePoolBuilder pool;
        const auto root = pool.add_array();
        for (std::size_t row = 0; row < cells.size(); ++row) {
            for (std::size_t col = 0; col < cells[row].size(); ++col) {
                const auto cell = pool.add_object(root);
                pool.add_integer(cell, static_cast<int64_t>(row), "row");
                pool.add_integer(cell, static_cast<int64_t>(col), "column");
                pool.add_text(cell, cells[row][col], "text");
            }
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_update_table_cells_t>();
        req.table_id = to_str(table_id);
        req.cells = &tree;
        if (!row_heights_emu.empty()) {
            req.row_heights_emu = make_slice(row_heights_emu.data(), row_heights_emu.size());
            set_present(req.present_bits, 0);
        }
        if (!row_height_rule.empty()) {
            req.row_height_rule = to_str(row_height_rule);
            set_present(req.present_bits, 1);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, req, cancel);
    }

    [[nodiscard]] auto insert_table_columns(std::string_view table_locator, uint32_t insert_at_col0, uint32_t col_count,
                                            MergeConflictPolicy policy = MergeConflictPolicy::Reject,
                                            std::span<const openxml_str_t> initial_texts = {},
                                            bool copy_adjacent_style = true, bool adjust_table_grid = true,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_insert_columns_t>();
        req.table_locator = to_str(table_locator);
        req.insert_at_col0 = insert_at_col0;
        req.col_count = col_count;
        if (!initial_texts.empty()) {
            req.initial_cell_texts = make_slice(initial_texts.data(), initial_texts.size());
            set_present(req.present_bits, 1);
        }
        req.copy_adjacent_style = tribool_u8(copy_adjacent_style);
        set_present(req.present_bits, 3);
        req.adjust_table_grid = tribool_u8(adjust_table_grid);
        set_present(req.present_bits, 4);
        req.merge_conflict_policy = static_cast<uint8_t>(policy);
        set_present(req.present_bits, 5);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto insert_table_columns(std::string_view table_locator, uint32_t insert_at_col0, uint32_t col_count,
                                            MergeConflictPolicy policy, std::span<const std::string_view> initial_texts,
                                            bool copy_adjacent_style = true, bool adjust_table_grid = true,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        std::vector<openxml_str_t> raw_texts;
        raw_texts.reserve(initial_texts.size());
        for (const auto sv : initial_texts) {
            raw_texts.push_back(to_str(sv));
        }
        return insert_table_columns(table_locator, insert_at_col0, col_count, policy, raw_texts,
                                    copy_adjacent_style, adjust_table_grid, cancel);
    }

    [[nodiscard]] auto insert_table_rows(std::string_view table_id, uint32_t index_row0, uint32_t count = 1,
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_insert_table_rows_t>();
        req.table_id = to_str(table_id);
        req.index_row0 = index_row0;
        set_present(req.present_bits, 2);
        req.count = count;
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS, req, cancel);
    }

    [[nodiscard]] auto delete_table_rows(std::string_view table_id, uint32_t index_row0,
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_delete_table_rows_t>();
        req.table_id = to_str(table_id);
        req.index_row0 = index_row0;
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS, req, cancel);
    }

    [[nodiscard]] auto delete_table_columns(std::string_view table_id, uint32_t index_col0,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_delete_table_columns_t>();
        req.table_id = to_str(table_id);
        req.index_col0 = index_col0;
        set_present(req.present_bits, 0);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto merge_table_cells(std::string_view table_id, uint32_t r0, uint32_t c0, uint32_t r1, uint32_t c1,
                                         bool discard_content = false, Tribool allow_overwrite = Tribool::Unset,
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_merge_table_cells_t>();
        req.table_id = to_str(table_id);
        req.start_row0 = r0;
        req.start_col0 = c0;
        req.end_row0 = r1;
        req.end_col0 = c1;
        req.present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        req.discard_content = tribool_u8(discard_content);
        set_present(req.present_bits, 4);
        if (allow_overwrite != Tribool::Unset) {
            req.allow_overwrite_existing_merge = static_cast<uint8_t>(allow_overwrite);
            set_present(req.present_bits, 5);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS, req, cancel);
    }

    [[nodiscard]] auto split_table_cell(std::string_view table_id, uint32_t row0, uint32_t col0,
                                        uint32_t target_rows = 1, uint32_t target_cols = 2,
                                        bool distribute_content = false, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_split_table_cell_t>();
        req.table_id = to_str(table_id);
        req.index_row0 = row0;
        req.index_col0 = col0;
        req.target_rows = target_rows;
        req.target_cols = target_cols;
        req.present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        req.distribute_content = tribool_u8(distribute_content);
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL, req, cancel);
    }

    [[nodiscard]] auto inspect_table(const ReadView& view, std::string_view table_id = {}) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_word_inspect_table_t>();
        if (!table_id.empty()) { req.table_id = to_str(table_id); set_present(req.present_bits, 0); }
        return view.exec(OPENXML_OP_WORD_TABLES_INSPECT_TABLE, req);
    }

    [[nodiscard]] auto define_style(std::string_view style_id, const WordStyleOptions& opts,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (opts.size_pt && !(*opts.size_pt >= 1.0 && *opts.size_pt <= 1638.0))
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        return define_style(
            style_id,
            opts.name,
            opts.based_on,
            opts.font,
            opts.size_pt ? pt_to_pt100(*opts.size_pt) : 0,
            opts.color_rgba8.value_or(0u),
            opts.color_rgba8.has_value(),
            opts.bold ? to_tribool(*opts.bold) : Tribool::Unset,
            opts.italic ? to_tribool(*opts.italic) : Tribool::Unset,
            cancel);
    }

    [[nodiscard]] auto define_style(std::string_view style_id, std::string_view name = {},
                                    std::string_view based_on = {}, std::string_view font = {},
                                    int32_t size_pt100 = 0, uint32_t color_rgba8 = 0, bool has_color = false,
                                    Tribool bold = Tribool::Unset, Tribool italic = Tribool::Unset,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (size_pt100 < 0 || size_pt100 > 163800)
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        auto req = init_request<openxml_cmd_word_define_style_t>();
        req.style_id = to_str(style_id);
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 1); }
        if (!based_on.empty()) { req.based_on = to_str(based_on); set_present(req.present_bits, 2); }
        if (!font.empty()) { req.font = to_str(font); set_present(req.present_bits, 4); }
        if (size_pt100 > 0) { req.size_pt100 = size_pt100; set_present(req.present_bits, 15); }
        if (has_color) { req.color_rgba8 = color_rgba8; set_present(req.present_bits, 16); }
        if (bold != Tribool::Unset) { req.bold = tribool_u8(bold); set_present(req.present_bits, 26); }
        if (italic != Tribool::Unset) { req.italic = tribool_u8(italic); set_present(req.present_bits, 27); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, req, cancel);
    }

    [[nodiscard]] auto inspect_style(const ReadView& view, std::string_view target_locator,
                                     bool include_chain = true, bool resolve_theme_rgba = true) const
        -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_word_inspect_style_t>();
        req.target_locator = to_str(target_locator);
        req.include_chain = tribool_u8(include_chain);
        set_present(req.present_bits, 0);
        req.resolve_theme_rgba = tribool_u8(resolve_theme_rgba);
        set_present(req.present_bits, 1);
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_view_inspect_word_style(view.get(), &req, &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, view.env_anchor());
    }

    [[nodiscard]] auto set_header_footer(const WordHeaderFooterOptions& opts, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_set_header_footer_t>();
        if (!opts.kind.empty()) {
            req.kind = to_str(opts.kind);
            set_present(req.present_bits, 0);
        }
        NodePoolBuilder hdr_pool;
        openxml_value_tree_t hdr_tree{};
        if (!opts.header_text.empty()) {
            const auto r = hdr_pool.add_object();
            (void)hdr_pool.add_text(r, opts.header_text, "text");
            hdr_tree = hdr_pool.view();
            req.header = &hdr_tree;
            set_present(req.present_bits, 1);
        }
        NodePoolBuilder ftr_pool;
        openxml_value_tree_t ftr_tree{};
        if (!opts.footer_text.empty() || opts.footer_page_number || opts.footer_total_pages) {
            const auto r = ftr_pool.add_object();
            if (!opts.footer_text.empty()) (void)ftr_pool.add_text(r, opts.footer_text, "text");
            if (opts.footer_page_number) (void)ftr_pool.add_bool(r, true, "page_number");
            if (opts.footer_total_pages) (void)ftr_pool.add_bool(r, true, "total_pages");
            ftr_tree = ftr_pool.view();
            req.footer = &ftr_tree;
            set_present(req.present_bits, 2);
        }
        if (opts.section_index) {
            req.section_index = *opts.section_index;
            set_present(req.present_bits, 3);
        }
        if (opts.different_first_page) {
            req.different_first_page = tribool_u8(*opts.different_first_page);
            set_present(req.present_bits, 4);
        }
        if (opts.clear_existing) {
            req.clear_existing = tribool_u8(*opts.clear_existing);
            set_present(req.present_bits, 5);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER, req, cancel);
    }

    [[nodiscard]] auto configure_section(const WordSectionOptions& opts, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_configure_section_t>();
        if (!opts.break_type.empty()) { req.break_type = to_str(opts.break_type); set_present(req.present_bits, 0); }
        if (!opts.page_size.empty()) { req.page_size = to_str(opts.page_size); set_present(req.present_bits, 1); }
        if (!opts.orientation.empty()) { req.orientation = to_str(opts.orientation); set_present(req.present_bits, 2); }
        NodePoolBuilder margins_pool;
        openxml_value_tree_t margins_tree{};
        if (opts.margin_top_pt || opts.margin_right_pt || opts.margin_bottom_pt || opts.margin_left_pt) {
            const auto r = margins_pool.add_object();
            if (opts.margin_top_pt) (void)margins_pool.add_number(r, *opts.margin_top_pt, "top_pt");
            if (opts.margin_right_pt) (void)margins_pool.add_number(r, *opts.margin_right_pt, "right_pt");
            if (opts.margin_bottom_pt) (void)margins_pool.add_number(r, *opts.margin_bottom_pt, "bottom_pt");
            if (opts.margin_left_pt) (void)margins_pool.add_number(r, *opts.margin_left_pt, "left_pt");
            margins_tree = margins_pool.view();
            req.margins = &margins_tree;
            set_present(req.present_bits, 3);
        }
        if (opts.columns) { req.columns = *opts.columns; set_present(req.present_bits, 7); }
        req.action = opts.action;
        set_present(req.present_bits, 9);
        return detail::exec_edit(target_, OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION, req, cancel);
    }

    [[nodiscard]] auto add_page_break(std::string_view kind = "page", std::string_view anchor = {},
                                      std::string_view position = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_page_break_t>();
        if (!kind.empty()) { req.kind = to_str(kind); set_present(req.present_bits, 0); }
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 1); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK, req, cancel);
    }

    [[nodiscard]] auto add_watermark(const WordWatermarkOptions& opts, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_watermark_t>();
        if (!opts.text.empty()) { req.text = to_str(opts.text); set_present(req.present_bits, 0); }
        if (!opts.font.empty()) { req.font = to_str(opts.font); set_present(req.present_bits, 1); }
        if (opts.color_rgba8) { req.color_rgba8 = *opts.color_rgba8; set_present(req.present_bits, 4); }
        if (opts.opacity) {
            if (!(*opts.opacity >= 0.0 && *opts.opacity <= 1.0))
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            req.opacity_pct100k = detail::scaled_unit<int32_t>(*opts.opacity, 100000.0);
            set_present(req.present_bits, 5);
        }
        req.diagonal = tribool_u8(opts.diagonal);
        set_present(req.present_bits, 8);
        return detail::exec_edit(target_, OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK, req, cancel);
    }

    [[nodiscard]] auto add_watermark(std::string_view text, double opacity = 0.25, bool diagonal = true,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return add_watermark(WordWatermarkOptions{.text = text, .opacity = opacity, .diagonal = diagonal}, cancel);
    }

    [[nodiscard]] auto list_bookmarks(const ReadView& view, std::string_view scope = {}) const
        -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_word_list_bookmarks_t>();
        if (!scope.empty()) { req.scope = to_str(scope); set_present(req.present_bits, 0); }
        return view.exec(OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS, req);
    }

    [[nodiscard]] auto replace_bookmark_text(std::string_view name, std::string_view text,
                                             bool preserve_formatting = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_replace_bookmark_text_t>();
        req.name = to_str(name);
        req.text = to_str(text);
        req.preserve_first_run_formatting = tribool_u8(preserve_formatting);
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::span<const std::pair<std::string_view, std::string_view>> values,
                                     std::string_view open_delim = {}, std::string_view close_delim = {},
                                     std::optional<uint32_t> expected_count = std::nullopt, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_kv(values);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_fill_template_t>();
        req.data = &tree;
        set_present(req.present_bits, 0);
        if (!open_delim.empty()) { req.open_delimiter = to_str(open_delim); set_present(req.present_bits, 2); }
        if (!close_delim.empty()) { req.close_delimiter = to_str(close_delim); set_present(req.present_bits, 3); }
        if (expected_count) { req.expected_count = *expected_count; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::initializer_list<std::pair<std::string_view, std::string_view>> values,
                                     std::string_view open_delim = {}, std::string_view close_delim = {},
                                     std::optional<uint32_t> expected_count = std::nullopt, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        return fill_template(
            std::span<const std::pair<std::string_view, std::string_view>>(values.begin(), values.size()),
            open_delim, close_delim, expected_count, cancel);
    }

    [[nodiscard]] auto add_toc(std::string_view title_text = "Table of Contents", uint32_t min_level = 1,
                               uint32_t max_level = 3, bool hyperlinks = true, bool show_page_numbers = true,
                               bool update_fields_on_open = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_toc_t>();
        if (!title_text.empty()) { req.title_text = to_str(title_text); set_present(req.present_bits, 0); }
        req.min_level = min_level;
        set_present(req.present_bits, 6);
        req.max_level = max_level;
        set_present(req.present_bits, 7);
        req.hyperlinks = tribool_u8(hyperlinks);
        set_present(req.present_bits, 8);
        req.show_page_numbers = tribool_u8(show_page_numbers);
        set_present(req.present_bits, 9);
        req.update_fields_on_open = tribool_u8(update_fields_on_open);
        set_present(req.present_bits, 10);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STYLES_ADD_TOC, req, cancel);
    }

    [[nodiscard]] auto protect_document(std::string_view kind = "readOnly", bool enforce = true,
                                        bool allow_formatting = false, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_protect_document_t>();
        if (!kind.empty()) { req.kind = to_str(kind); set_present(req.present_bits, 0); }
        req.enforce = tribool_u8(enforce);
        set_present(req.present_bits, 1);
        req.allow_formatting = tribool_u8(allow_formatting);
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT, req, cancel);
    }

    [[nodiscard]] auto add_comment(std::string_view block_id, std::string_view text, std::string_view author = {},
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_comment_t>();
        req.block_id = to_str(block_id);
        req.text = to_str(text);
        if (!author.empty()) { req.author = to_str(author); set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_REVIEW_ADD_COMMENT, req, cancel);
    }

    [[nodiscard]] auto set_track_revisions(bool enabled, const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_set_track_revisions_t>();
        req.enabled = tribool_u8(enabled);
        return detail::exec_edit(target_, OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS, req, cancel);
    }

    [[nodiscard]] auto manage_revisions(uint8_t action, std::string_view revision_id = {},
                                        const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_manage_revisions_t>();
        req.action = action;
        set_present(req.present_bits, 2);
        if (!revision_id.empty()) {
            req.revision_id = to_str(revision_id);
            set_present(req.present_bits, 0);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS, req, cancel);
    }

    [[nodiscard]] auto split_paragraph(std::string_view block_id, uint32_t break_index = 0,
                                       std::string_view second_style = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_split_paragraph_t>();
        req.block_id = to_str(block_id);
        if (!second_style.empty()) {
            req.second_style = to_str(second_style);
            set_present(req.present_bits, 1);
        }
        if (break_index) {
            req.break_index = break_index;
            set_present(req.present_bits, 5);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH, req, cancel);
    }

    [[nodiscard]] auto delete_block(std::string_view block_id, bool track_revisions = false,
                                    std::string_view author = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_delete_block_t>();
        req.block_id = to_str(block_id);
        set_present(req.present_bits, 0);
        if (!author.empty()) { req.author = to_str(author); set_present(req.present_bits, 3); }
        req.track_revisions = tribool_u8(track_revisions);
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK, req, cancel);
    }

    [[nodiscard]] auto add_footnote(std::string_view body_text, std::string_view note_text,
                                    std::string_view kind = "footnote", const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_add_footnote_t>();
        if (!kind.empty()) { req.kind = to_str(kind); set_present(req.present_bits, 0); }
        req.body_text = to_str(body_text);
        req.text = to_str(note_text);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, req, cancel);
    }

    [[nodiscard]] auto insert_omml(std::string_view anchor_locator, const OmmlBuilder& builder,
                                   uint32_t insert_position = OPENXML_INSERT_POS_AFTER,
                                   uint32_t char_offset_utf8 = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        const auto tree = builder.tree();
        auto req = init_request<openxml_cmd_word_insert_omml_t>();
        req.anchor_locator = to_str(anchor_locator);
        req.tree = &tree;
        req.insert_position = insert_position;
        if (insert_position == OPENXML_INSERT_POS_AT_OFFSET) {
            req.char_offset_utf8 = char_offset_utf8;
            set_present(req.present_bits, 0);
        }
        return detail::exec_edit(target_, OPENXML_OP_WORD_MATH_INSERT_OMML, req, cancel);
    }

    [[nodiscard]] auto add_image(std::string_view source_resource, std::string_view alt_text = {},
                                 int32_t width_pt100 = 0, int32_t height_pt100 = 0, bool floating = false,
                                 const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (width_pt100 < 0 || height_pt100 < 0) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        auto req = init_request<openxml_cmd_word_add_image_t>();
        req.source_resource = to_str(source_resource);
        if (!alt_text.empty()) { req.alt_text = to_str(alt_text); set_present(req.present_bits, 2); }
        if (width_pt100 > 0) { req.width_pt100 = width_pt100; set_present(req.present_bits, 7); }
        if (height_pt100 > 0) { req.height_pt100 = height_pt100; set_present(req.present_bits, 8); }
        req.floating = tribool_u8(floating);
        set_present(req.present_bits, 9);
        return detail::exec_edit(target_, OPENXML_OP_WORD_MEDIA_ADD_IMAGE, req, cancel);
    }

    [[nodiscard]] auto format_drawing(std::string_view shape_locator, std::string_view dash = {},
                                      std::string_view line_cap = {}, int32_t opacity_pct100k = -1,
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_format_drawing_t>();
        req.shape_locator = to_str(shape_locator);
        if (!dash.empty()) { req.dash = to_str(dash); set_present(req.present_bits, 0); }
        if (!line_cap.empty()) { req.line_cap = to_str(line_cap); set_present(req.present_bits, 1); }
        if (opacity_pct100k >= 0) { req.opacity_pct100k = opacity_pct100k; set_present(req.present_bits, 5); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING, req, cancel);
    }

    [[nodiscard]] auto set_paragraph_numbering(std::string_view block_id, const WordParagraphNumberingOptions& opts,
                                               const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_set_paragraph_numbering_t>();
        if (!block_id.empty()) { req.block_id = to_str(block_id); set_present(req.present_bits, 0); }
        apply_paragraph_numbering_options(req, opts);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, req, cancel);
    }

    [[nodiscard]] auto set_paragraph_numbering(std::span<const std::string_view> block_ids,
                                               const WordParagraphNumberingOptions& opts,
                                               const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        std::vector<openxml_str_t> raw_ids;
        raw_ids.reserve(block_ids.size());
        for (const auto id : block_ids) {
            raw_ids.push_back(to_str(id));
        }
        auto slice = try_make_slice(raw_ids.data(), raw_ids.size());
        if (!slice) return std::unexpected(slice.error());
        auto req = init_request<openxml_cmd_word_set_paragraph_numbering_t>();
        req.block_ids = *slice;
        set_present(req.present_bits, 1);
        apply_paragraph_numbering_options(req, opts);
        return detail::exec_edit(target_, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, req, cancel);
    }

    [[nodiscard]] auto merge_documents(std::string_view source_path, bool insert_page_break = false,
                                       std::string_view anchor = {}, std::string_view position = {},
                                       const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_word_merge_documents_t>();
        req.source_path = to_str(source_path);
        set_present(req.present_bits, 1);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 2); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 3); }
        if (insert_page_break) { req.insert_page_break = OPENXML_TRIBOOL_YES; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, req, cancel);
    }

    [[nodiscard]] auto merge_documents(std::span<const std::byte> source_data, bool insert_page_break = false,
                                       std::string_view anchor = {}, std::string_view position = {},
                                       const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto slice = try_make_slice(reinterpret_cast<const uint8_t*>(source_data.data()), source_data.size());
        if (!slice) return std::unexpected(slice.error());
        auto req = init_request<openxml_cmd_word_merge_documents_t>();
        req.source_data = *slice;
        set_present(req.present_bits, 0);
        if (!anchor.empty()) { req.anchor = to_str(anchor); set_present(req.present_bits, 2); }
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 3); }
        if (insert_page_break) { req.insert_page_break = OPENXML_TRIBOOL_YES; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS, req, cancel);
    }

    [[nodiscard]] auto fill_content_control(std::string_view tag, std::string_view value,
                                            std::string_view alias = {},
                                            std::optional<uint32_t> expected_count = std::nullopt,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder pool;
        (void)pool.add_text(NodePoolBuilder::kNoParent, value);
        if (!pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_word_fill_content_control_t>();
        if (!tag.empty()) { req.tag = to_str(tag); set_present(req.present_bits, 0); }
        if (!alias.empty()) { req.alias = to_str(alias); set_present(req.present_bits, 1); }
        req.value = &tree;
        if (expected_count) { req.expected_count = *expected_count; set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL, req, cancel);
    }

    [[nodiscard]] auto add_chart(const WordChartOptions& opts, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        if (opts.categories.empty() || opts.series.empty()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        std::vector<openxml_str_t> cats;
        cats.reserve(opts.categories.size());
        for (const auto& c : opts.categories) {
            cats.push_back(to_str(c));
        }
        auto cat_slice = try_make_slice(cats.data(), cats.size());
        if (!cat_slice) return std::unexpected(cat_slice.error());
        NodePoolBuilder series_pool;
        const auto root = series_pool.add_array();
        for (const auto& s : opts.series) {
            const auto obj = series_pool.add_object(root);
            (void)series_pool.add_text(obj, s.name, "name");
            if (!s.color.empty()) (void)series_pool.add_text(obj, s.color, "color");
            const auto vals = series_pool.add_array(obj, "values");
            for (const double v : s.values) {
                if (!std::isfinite(v)) {
                    return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
                }
                (void)series_pool.add_number(vals, v);
            }
        }
        if (!series_pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto series_tree = series_pool.view();
        auto req = init_request<openxml_cmd_word_add_chart_t>();
        if (!opts.chart_type.empty()) { req.chart_type = to_str(opts.chart_type); set_present(req.present_bits, 0); }
        if (!opts.title.empty()) { req.title = to_str(opts.title); set_present(req.present_bits, 1); }
        req.categories = *cat_slice;
        req.series = &series_tree;
        return detail::exec_edit(target_, OPENXML_OP_WORD_MEDIA_ADD_CHART, req, cancel);
    }

private:
    static void apply_paragraph_numbering_options(openxml_cmd_word_set_paragraph_numbering_t& req,
                                                  const WordParagraphNumberingOptions& opts) noexcept {
        if (!opts.expected_content_hash.empty()) {
            req.expected_content_hash = to_str(opts.expected_content_hash);
            set_present(req.present_bits, 2);
        }
        if (opts.num_id) { req.num_id = *opts.num_id; set_present(req.present_bits, 3); }
        if (opts.ilvl) { req.ilvl = *opts.ilvl; set_present(req.present_bits, 4); }
        if (opts.restart_at) { req.restart_at = *opts.restart_at; set_present(req.present_bits, 5); }
        if (opts.suppress_numbering) {
            req.suppress_numbering = tribool_u8(*opts.suppress_numbering);
            set_present(req.present_bits, 6);
        }
    }
    static void apply_text_format(openxml_cmd_word_format_text_range_t& req, const WordTextFormat& fmt) noexcept {
        if (!fmt.underline.empty()) { req.underline = to_str(fmt.underline); set_present(req.present_bits, 4); }
        if (!fmt.font.empty()) { req.font = to_str(fmt.font); set_present(req.present_bits, 5); }
        if (!fmt.east_asia_font.empty()) {
            req.east_asia_font = to_str(fmt.east_asia_font);
            set_present(req.present_bits, 6);
        }
        if (!fmt.highlight.empty()) { req.highlight = to_str(fmt.highlight); set_present(req.present_bits, 8); }
        if (!fmt.vertical_alignment.empty()) {
            req.vertical_alignment = to_str(fmt.vertical_alignment);
            set_present(req.present_bits, 9);
        }
        if (fmt.color_rgba8) { req.color_rgba8 = *fmt.color_rgba8; set_present(req.present_bits, 11); }
        if (fmt.size_pt) { req.size_pt100 = pt_to_pt100(*fmt.size_pt); set_present(req.present_bits, 12); }
        if (fmt.bold) { req.bold = tribool_u8(*fmt.bold); set_present(req.present_bits, 17); }
        if (fmt.italic) { req.italic = tribool_u8(*fmt.italic); set_present(req.present_bits, 18); }
        if (fmt.strike) { req.strike = tribool_u8(*fmt.strike); set_present(req.present_bits, 19); }
        if (fmt.hidden) { req.hidden = tribool_u8(*fmt.hidden); set_present(req.present_bits, 20); }
    }

    detail::ExecTarget target_;
};

/// @brief Streaming outcome distinguishing paragraph data, window end, and EOF.
enum class WordReadStatus : uint8_t {
    Paragraph,
    WindowEnd,
    Eof,
};

/// @brief Outcome returned by WordStoryReader::read_next_step().
struct WordStoryStep {
    WordReadStatus status = WordReadStatus::Eof;
    openxml_word_story_paragraph_t paragraph{};
};

/// @brief Bounded-memory O(1) streaming reader over Word document stories.
class WordStoryReader {
public:
    WordStoryReader() noexcept = default;
    explicit WordStoryReader(openxml_word_story_reader_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    WordStoryReader(const WordStoryReader&) = delete;
    auto operator=(const WordStoryReader&) -> WordStoryReader& = delete;

    WordStoryReader(WordStoryReader&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(WordStoryReader&& other) noexcept -> WordStoryReader& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~WordStoryReader() { reset(); }

    void reset(openxml_word_story_reader_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_word_story_reader_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] static auto open(const Env& env, std::string_view utf8_path,
                                   const openxml_word_story_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<WordStoryReader> {
        const auto p = to_str(utf8_path);
        openxml_word_story_reader_t* raw = nullptr;
        const auto rc = openxml_word_story_reader_open(env.get(), &p, options,
                                                       cancel ? cancel->get() : nullptr, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return WordStoryReader(raw, env.anchor());
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] static auto open(const Env& env, const Path& path,
                                   const openxml_word_story_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<WordStoryReader> {
        return open(env, std::string_view(detail::path_to_utf8(path)), options, cancel);
    }

    [[nodiscard]] auto next(const CancelToken* cancel = nullptr) -> Result<std::pair<uint32_t, openxml_word_story_paragraph_t>> {
        uint32_t step = 0;
        auto para = init_request<openxml_word_story_paragraph_t>();
        const auto rc = openxml_word_story_reader_next(ptr_, &step, &para, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return std::make_pair(step, para);
    }

    /// @brief Streaming step preserving the distinction between WindowEnd and Eof.
    /// Paragraph string and slice data are borrowed until the next read or reader release.
    [[nodiscard]] auto read_next_step(const CancelToken* cancel = nullptr) -> Result<WordStoryStep> {
        auto step = next(cancel);
        if (!step) return std::unexpected(step.error());
        if (openxml_stream_is_story_eof(OPENXML_OK, step->first)) {
            return WordStoryStep{WordReadStatus::Eof, {}};
        }
        if (openxml_stream_is_story_window_end(OPENXML_OK, step->first)) {
            return WordStoryStep{WordReadStatus::WindowEnd, {}};
        }
        return WordStoryStep{WordReadStatus::Paragraph, step->second};
    }

    /// @brief Convenience streaming step returning std::nullopt on EOF or window end.
    /// String and slice data are borrowed until the next read or reader release.
    [[nodiscard]] auto read_next(const CancelToken* cancel = nullptr)
        -> Result<std::optional<openxml_word_story_paragraph_t>> {
        auto step = next(cancel);
        if (!step) return std::unexpected(step.error());
        if (openxml_stream_is_story_eof(OPENXML_OK, step->first) ||
            openxml_stream_is_story_window_end(OPENXML_OK, step->first)) {
            return std::optional<openxml_word_story_paragraph_t>{std::nullopt};
        }
        return std::optional<openxml_word_story_paragraph_t>{step->second};
    }

    [[nodiscard]] auto skip(uint64_t count, const CancelToken* cancel = nullptr) -> Result<uint64_t> {
        uint64_t skipped = 0;
        const auto rc = openxml_word_story_reader_skip(ptr_, count, &skipped, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return skipped;
    }

    [[nodiscard]] auto stats() const -> Result<openxml_word_story_reader_stats_t> {
        auto out = init_request<openxml_word_story_reader_stats_t>();
        const auto rc = openxml_word_story_reader_stats(ptr_, &out);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return out;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_word_story_reader_t* ptr_ = nullptr;
};

inline auto Document::word(Transaction* tx) -> WordFacade {
    return WordFacade(ptr_, tx ? tx->get() : nullptr);
}

inline auto Transaction::word() -> WordFacade {
    return WordFacade(doc_, tx_);
}

inline auto LiveSession::word(const HostFence& fence) -> WordFacade {
    return WordFacade(detail::ExecTarget::for_session(ptr_, fence));
}

} // namespace openxml::fluent
