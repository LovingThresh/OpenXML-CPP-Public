/// @file Sheet.hpp
/// @brief SpreadsheetML fluent facade, matrix builder, and streaming reader/writer for OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>
#include <openxml/c/openxml_sheet_fast.h>
#include <openxml/c/openxml_stream.h>
#include <openxml/fluent/Document.hpp>
#include <openxml/fluent/Session.hpp>

#include <algorithm>
#include <cmath>
#include <concepts>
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

/// @brief Factory helpers for openxml_cell_value_t POD values.
/// text() and formula() borrow the input until copied by cells() or consumed by the writer.
struct CellValue {
    [[nodiscard]] static auto blank() noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_BLANK;
        return c;
    }
    [[nodiscard]] static auto number(double v) noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        c.number_val = v;
        return c;
    }
    [[nodiscard]] static auto text(std::string_view v) noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
        c.text_or_formula = to_str(v);
        return c;
    }
    [[nodiscard]] static auto boolean(bool v) noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_BOOL;
        c.bool_val = v ? 1u : 0u;
        return c;
    }
    [[nodiscard]] static auto formula(std::string_view v) noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_FORMULA;
        c.text_or_formula = to_str(v);
        return c;
    }
    [[nodiscard]] static auto error(uint8_t error_code) noexcept -> openxml_cell_value_t {
        openxml_cell_value_t c{};
        c.kind = OPENXML_CELL_VALUE_KIND_ERROR;
        c.error_code = error_code;
        return c;
    }
};

/// Owned single-cell projection. For formulas, text carries the stored cache
/// when exposed by the renderer (empty for missing, boolean or error caches).
/// Reading does not trigger calculation. number_value alone cannot prove that
/// a numeric cache is present.
struct SheetCell {
    uint8_t kind = OPENXML_CELL_VALUE_KIND_BLANK;
    std::string text;
    std::string formula;
    double number_value{};
    bool bool_value{};
    uint8_t error_code{};
    uint32_t style_xf_id{};
};

/// @brief Named style options for SheetFacade::set_style.
struct SheetStyleOptions {
    std::string_view font_name{};
    std::optional<double> font_size{};
    std::optional<bool> bold{};
    std::optional<bool> italic{};
    std::optional<bool> underline{};
    std::optional<bool> strike{};
    std::string_view font_color{};
    std::string_view fill_color{};
    std::string_view fill_pattern{};
    std::string_view border_style{};
    std::string_view border_color{};
    std::string_view align_horizontal{};
    std::string_view align_vertical{};
    std::optional<bool> wrap_text{};
    std::string_view number_format{};
    bool clear_existing = false;
};

/// @brief Sort key descriptor for SheetFacade::sort_range.
struct SheetSortKey {
    std::string_view column{};
    bool descending = false;
    bool case_sensitive = false;
};

/// @brief Named options for SheetFacade::add_data_validation.
struct SheetDataValidationOptions {
    uint8_t kind = OPENXML_SHEET_VALIDATION_KIND_LIST;
    std::vector<std::string> items{};
    std::string_view list_range{};
    std::string_view formula1{};
    std::string_view formula2{};
    std::string_view comparison{};
    std::string_view input_title{};
    std::string_view input_message{};
    std::string_view error_title{};
    std::string_view error_message{};
    std::optional<bool> allow_blank{};
    std::optional<bool> show_dropdown{};
    std::optional<bool> audit{};
};

/// @brief Named options for SheetFacade::add_conditional_format.
struct SheetConditionalFormatOptions {
    std::string_view kind{};
    std::string_view comparison{};
    std::string_view formula1{};
    std::string_view formula2{};
    std::string_view fill{};
    std::string_view icon_set{};
    std::optional<uint32_t> color_rgba8{};
    std::optional<uint32_t> min_color_rgba8{};
    std::optional<uint32_t> mid_color_rgba8{};
    std::optional<uint32_t> max_color_rgba8{};
    std::optional<uint32_t> bar_color_rgba8{};
    std::optional<bool> bold{};
    std::optional<bool> italic{};
    std::optional<bool> show_value{};
    std::optional<bool> reverse{};
};

/// @brief Named options for SheetFacade::set_row_col_state.
struct SheetRowColStateOptions {
    std::optional<uint32_t> outline_level{};
    std::optional<bool> hidden{};
    std::optional<bool> collapsed{};
    std::optional<bool> summary_below{};
    std::optional<bool> summary_right{};
};

/// @brief Two-cell drawing anchor for SheetFacade::add_chart and add_image.
struct SheetDrawingAnchor {
    std::string_view from{};
    std::string_view to{};
    std::optional<uint32_t> from_col{};
    std::optional<uint32_t> from_row{};
    std::optional<uint32_t> to_col{};
    std::optional<uint32_t> to_row{};
};

/// @brief Series descriptor for SheetFacade::add_chart (range or literal values).
struct SheetChartSeries {
    std::string name{};
    std::string categories_range{};
    std::string values_range{};
    std::vector<std::string> categories{};
    std::vector<double> values{};
};

/// @brief Axis options for SheetFacade::add_chart.
struct SheetChartAxisOptions {
    std::string_view title{};
    std::optional<double> min{};
    std::optional<double> max{};
};

/// @brief Data label flags for SheetFacade::add_chart.
struct SheetChartDataLabels {
    bool show_value = false;
    bool show_category = false;
    bool show_series = false;
    bool show_percent = false;
};

/// @brief Named options for SheetFacade::add_chart.
struct SheetChartOptions {
    std::string_view chart_type = "column";
    std::string_view secondary_chart_type{};
    SheetDrawingAnchor anchor{};
    std::string_view title{};
    std::string_view legend{};
    std::vector<SheetChartSeries> series{};
    std::vector<SheetChartSeries> secondary_series{};
    std::optional<SheetChartDataLabels> data_labels{};
    std::optional<SheetChartAxisOptions> value_axis{};
    std::optional<SheetChartAxisOptions> category_axis{};
    std::optional<SheetChartAxisOptions> secondary_value_axis{};
};

namespace detail {
inline auto build_sheet_anchor(const SheetDrawingAnchor& anchor, NodePoolBuilder& pool) -> bool {
    const bool has_any = !anchor.from.empty() || !anchor.to.empty() || anchor.from_col || anchor.from_row ||
                         anchor.to_col || anchor.to_row;
    if (!has_any) return false;
    const auto root = pool.add_object();
    if (!anchor.from.empty()) (void)pool.add_text(root, anchor.from, "from");
    if (!anchor.to.empty()) (void)pool.add_text(root, anchor.to, "to");
    if (anchor.from_col) (void)pool.add_integer(root, *anchor.from_col, "from_col");
    if (anchor.from_row) (void)pool.add_integer(root, *anchor.from_row, "from_row");
    if (anchor.to_col) (void)pool.add_integer(root, *anchor.to_col, "to_col");
    if (anchor.to_row) (void)pool.add_integer(root, *anchor.to_row, "to_row");
    return pool.ok();
}

inline auto build_sheet_chart_series(std::span<const SheetChartSeries> list, NodePoolBuilder& pool) -> bool {
    const auto root = pool.add_array();
    for (const auto& s : list) {
        if (!s.categories_range.empty() && !s.categories.empty()) return false;
        if (!s.values_range.empty() && !s.values.empty()) return false;
        const auto obj = pool.add_object(root);
        if (!s.name.empty()) (void)pool.add_text(obj, s.name, "name");
        if (!s.categories_range.empty()) {
            (void)pool.add_text(obj, s.categories_range, "categories");
        } else if (!s.categories.empty()) {
            const auto cats = pool.add_array(obj, "categories");
            for (const auto& c : s.categories) {
                (void)pool.add_text(cats, c);
            }
        }
        if (!s.values_range.empty()) {
            (void)pool.add_text(obj, s.values_range, "values");
        } else if (!s.values.empty()) {
            const auto vals = pool.add_array(obj, "values");
            for (const double v : s.values) {
                if (!std::isfinite(v)) return false;
                (void)pool.add_number(vals, v);
            }
        }
    }
    return pool.ok();
}

inline auto build_sheet_chart_axis(const SheetChartAxisOptions& ax, NodePoolBuilder& pool) -> bool {
    if (ax.min && !std::isfinite(*ax.min)) return false;
    if (ax.max && !std::isfinite(*ax.max)) return false;
    const auto root = pool.add_object();
    if (!ax.title.empty()) (void)pool.add_text(root, ax.title, "title");
    if (ax.min) (void)pool.add_number(root, *ax.min, "min");
    if (ax.max) (void)pool.add_number(root, *ax.max, "max");
    return pool.ok();
}
} // namespace detail

/// @brief Outcome of MatrixWriteBuilder::exec_detailed preserving committed prefix receipts.
struct MatrixWriteOutcome {
    Error error{};
    openxml_matrix_write_receipt_t receipt{};
    bool has_receipt = false;

    [[nodiscard]] constexpr auto ok() const noexcept -> bool { return error.ok(); }
    [[nodiscard]] constexpr auto partial_commit() const noexcept -> bool {
        return !error.ok() && has_receipt && receipt.processed > 0;
    }
};

/// @brief Fluent builder for atomic/incremental/dry-run matrix writes.
class MatrixWriteBuilder {
public:
    MatrixWriteBuilder(openxml_doc_t* doc, openxml_tx_t* tx, std::string_view sheet)
        : target_(detail::ExecTarget::for_doc(doc, tx)),
          sheet_(sheet),
          req_(init_request<openxml_sheet_matrix_write_req_t>()) {
        req_.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    }

    MatrixWriteBuilder(detail::ExecTarget target, std::string_view sheet)
        : target_(std::move(target)),
          sheet_(sheet),
          req_(init_request<openxml_sheet_matrix_write_req_t>()) {
        req_.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    }

    auto anchor(std::string_view a1) -> MatrixWriteBuilder& {
        anchor_error_ = openxml_sheet_matrix_anchor(&req_, to_str(a1));
        return *this;
    }

    auto start(uint32_t row0, uint32_t col0) noexcept -> MatrixWriteBuilder& {
        req_.start_row0 = row0;
        req_.start_col0 = col0;
        anchor_error_ = OPENXML_OK;
        return *this;
    }

    auto mode(uint8_t exec_mode) noexcept -> MatrixWriteBuilder& {
        req_.exec_mode = exec_mode;
        return *this;
    }

    auto preserve_style(bool value) noexcept -> MatrixWriteBuilder& {
        req_.preserve_existing_style = tribool_u8(value);
        set_present(req_.present_bits, 1);
        return *this;
    }

    auto calc_trigger(uint8_t trigger) noexcept -> MatrixWriteBuilder& {
        req_.calc_trigger = trigger;
        set_present(req_.present_bits, 0);
        return *this;
    }

    /// @brief Snapshot descriptors and string bytes for deferred, repeated or copied writes.
    auto cells(uint32_t row_count, uint32_t col_count, std::span<const openxml_cell_value_t> values)
        -> MatrixWriteBuilder& {
        owned_.assign(values.begin(), values.end());
        text_.clear();
        offsets_.clear();
        for (std::size_t i = 0; i < owned_.size(); ++i) {
            auto& cell = owned_[i];
            if (cell.kind != OPENXML_CELL_VALUE_KIND_TEXT && cell.kind != OPENXML_CELL_VALUE_KIND_FORMULA) continue;
            auto& str = cell.text_or_formula;
            if (!str.ptr) continue; // Preserve invalid null/nonzero lengths for ABI validation.
            offsets_.push_back({i, text_.size()});
            text_.append(str.ptr, str.byte_len);
            str.ptr = nullptr;
        }
        req_.row_count = row_count;
        req_.col_count = col_count;
        req_.cells = {};
        owns_cells_ = true;
        return *this;
    }

    auto cells(uint32_t row_count, uint32_t col_count, std::initializer_list<openxml_cell_value_t> values)
        -> MatrixWriteBuilder& {
        return cells(row_count, col_count, std::span<const openxml_cell_value_t>(values.begin(), values.size()));
    }

    /// @brief Zero-copy path. Keep the span and all referenced bytes alive through every execution.
    auto borrowed_cells(uint32_t row_count, uint32_t col_count, std::span<const openxml_cell_value_t> values)
        -> MatrixWriteBuilder& {
        owned_.clear();
        text_.clear();
        offsets_.clear();
        owns_cells_ = false;
        req_.row_count = row_count;
        req_.col_count = col_count;
        req_.cells = make_slice(values.data(), values.size());
        return *this;
    }

    [[nodiscard]] auto exec_detailed(const CancelToken* cancel = nullptr) -> MatrixWriteOutcome {
        if (anchor_error_ != OPENXML_OK) {
            return {Error::from_code(anchor_error_), {}, false};
        }
        bind_inputs();
        // Leave hdr.struct_size zeroed so preflight refusal leaves it untouched.
        openxml_matrix_write_receipt_t receipt{};
        ErrorHandle err;
        const auto rc = target_.session
            ? openxml_session_cmd_exec(target_.session, target_.fence.get(), OPENXML_OP_SHEET_CELLS_WRITE_MATRIX,
                                       &req_, &receipt, err.out(), cancel ? cancel->get() : nullptr)
            : openxml_sheet_write_matrix(target_.doc, target_.tx, &req_, &receipt, err.out(),
                                         cancel ? cancel->get() : nullptr);
        const bool has_receipt = (rc == OPENXML_OK) ||
                                 (receipt.hdr.struct_size != 0 && receipt.status == rc);
        return {rc == OPENXML_OK ? Error{} : Error::from_handle(rc, err), receipt, has_receipt};
    }

    [[nodiscard]] auto exec(const CancelToken* cancel = nullptr) -> Result<openxml_matrix_write_receipt_t> {
        if (anchor_error_ != OPENXML_OK) {
            return std::unexpected(Error::from_code(anchor_error_));
        }
        bind_inputs();
        return detail::exec_matrix(target_, req_, cancel);
    }

private:
    void bind_inputs() noexcept {
        req_.sheet_locator = to_str(sheet_);
        if (!owns_cells_) return;
        for (const auto& [cell, offset] : offsets_) {
            owned_[cell].text_or_formula.ptr = text_.data() + offset;
        }
        req_.cells = make_slice(owned_.data(), owned_.size());
    }

    bool owns_cells_{};
    std::vector<openxml_cell_value_t> owned_;
    std::string text_;
    std::vector<std::pair<std::size_t, std::size_t>> offsets_;
    detail::ExecTarget target_;
    std::string sheet_;
    openxml_sheet_matrix_write_req_t req_{};
    int32_t anchor_error_ = OPENXML_OK;
};

/// @brief Facade for SpreadsheetML commands executed directly over the C ABI.
class SheetFacade {
public:
    /// Eager edits, stopping at the first error. Include Batch.hpp or fluent.hpp.
    [[nodiscard]] auto batch(std::string_view sheet_locator) const -> SheetBatch;

    explicit SheetFacade(openxml_doc_t* doc, openxml_tx_t* tx = nullptr) noexcept
        : target_(detail::ExecTarget::for_doc(doc, tx)) {}
    explicit SheetFacade(detail::ExecTarget target) noexcept : target_(std::move(target)) {}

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

    [[nodiscard]] auto exec(const openxml_sheet_matrix_write_req_t& req, const CancelToken* cancel = nullptr)
        -> Result<openxml_matrix_write_receipt_t> {
        return detail::exec_matrix(target_, req, cancel);
    }

    [[nodiscard]] auto matrix(std::string_view sheet_locator) -> MatrixWriteBuilder {
        return MatrixWriteBuilder(target_, sheet_locator);
    }

    [[nodiscard]] auto set_cell(std::string_view sheet_locator, std::string_view address,
                                openxml_cell_value_t value, const CancelToken* cancel = nullptr)
        -> Result<openxml_matrix_write_receipt_t> {
        const openxml_cell_value_t cells[1] = {value};
        return matrix(sheet_locator).anchor(address).borrowed_cells(1, 1, cells).exec(cancel);
    }

    [[nodiscard]] auto write_matrix(std::string_view sheet_locator, uint32_t row0, uint32_t col0,
                                    uint32_t row_count, uint32_t col_count,
                                    std::span<const openxml_cell_value_t> values,
                                    uint8_t exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_matrix_write_receipt_t> {
        return matrix(sheet_locator).start(row0, col0).mode(exec_mode)
            .borrowed_cells(row_count, col_count, values).exec(cancel);
    }

    /// Project one A1 address from the same immutable revision as read_matrix().
    [[nodiscard]] auto read_cell(const ReadView& view, std::string_view sheet_locator,
                                 std::string_view address) const -> Result<SheetCell> {
        auto pos = init_request<openxml_sheet_matrix_write_req_t>();
        const auto rc = openxml_sheet_matrix_anchor(&pos, to_str(address));
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));

        auto query = init_request<openxml_sheet_render_query_t>();
        if (!sheet_locator.empty()) openxml_sheet_render_query_set_sheet(&query, to_str(sheet_locator));
        openxml_sheet_render_query_set_window(&query, pos.start_row0, 1, pos.start_col0, 1);
        openxml_sheet_render_query_set_flags(&query, 0, 0);
        auto projected = view.project_sheet_values(query);
        if (!projected) return std::unexpected(std::move(projected.error()));
        const auto* values = projected->as_sheet_values();
        if (!values) return std::unexpected(Error::from_code(OPENXML_ERR_ABI_STRUCT_MISMATCH));
        if (!values->cells.len) return SheetCell{};
        const auto* cell = openxml_sheet_values_cell_at(values, 0);
        if (!cell || cell->cell_row0 != pos.start_row0 || cell->cell_col0 != pos.start_col0)
            return std::unexpected(Error::from_code(OPENXML_ERR_ABI_STRUCT_MISMATCH));
        return SheetCell{cell->kind, std::string(to_sv(cell->text)), std::string(to_sv(cell->formula)),
                         cell->number_value, cell->bool_value != 0, cell->error_code, cell->style_xf_id};
    }

    /// Stored formulas are text in this matrix. Use read_cell for the cache.
    [[nodiscard]] auto read_matrix(const ReadView& view, std::string_view sheet_locator,
                                   uint32_t row0, uint32_t col0, uint32_t rows, uint32_t cols) const
        -> Result<ValueTree> {
        openxml_result_t* raw = nullptr;
        ErrorHandle err;
        const auto rc = openxml_sheet_read_matrix(view.get(), to_str(sheet_locator), row0, col0, rows, cols,
                                                  &raw, err.out());
        if (rc != OPENXML_OK) return std::unexpected(Error::from_handle(rc, err));
        return ValueTree(raw, view.env_anchor());
    }

    [[nodiscard]] auto add_sheet(std::string_view name, std::string_view position = {},
                                 const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_add_sheet_t>();
        req.name = to_str(name);
        if (!position.empty()) { req.position = to_str(position); set_present(req.present_bits, 0); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, req, cancel);
    }

    [[nodiscard]] auto rename_sheet(std::string_view sheet_locator, std::string_view new_name,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_rename_sheet_t>();
        req.sheet_locator = to_str(sheet_locator);
        req.new_name = to_str(new_name);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, req, cancel);
    }

    [[nodiscard]] auto copy_sheet(std::string_view source_sheet_locator, std::string_view new_name,
                                  std::optional<uint32_t> insert_index = std::nullopt,
                                  const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_copy_sheet_t>();
        if (!source_sheet_locator.empty()) {
            req.source_sheet_locator = to_str(source_sheet_locator);
            set_present(req.present_bits, 0);
        }
        req.new_name = to_str(new_name);
        if (insert_index) { req.insert_index = *insert_index; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, req, cancel);
    }

    [[nodiscard]] auto delete_sheet(std::string_view sheet_locator, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_delete_sheet_t>();
        req.sheet_locator = to_str(sheet_locator);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, req, cancel);
    }

    [[nodiscard]] auto move_sheet(uint32_t from_index, uint32_t to_index, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_move_sheet_t>();
        req.from_index = from_index;
        req.to_index = to_index;
        req.present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, req, cancel);
    }

    [[nodiscard]] auto append_rows(std::string_view sheet_locator, const std::vector<std::vector<std::string>>& rows,
                                   uint32_t start_col0 = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_table(rows);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_sheet_append_rows_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.values = &tree;
        if (start_col0 > 0) { req.start_col0 = start_col0; set_present(req.present_bits, 1); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_APPEND_ROWS, req, cancel);
    }

    /// @brief Copy a range to the top-left destination cell address (e.g. "D1").
    [[nodiscard]] auto copy_range(std::string_view sheet_locator, std::string_view source, std::string_view destination,
                                  bool copy_values = true, bool copy_formulas = true, bool copy_formats = true,
                                  bool adjust_formulas = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_copy_range_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.source = to_str(source);
        req.destination = to_str(destination);
        req.copy_values = tribool_u8(copy_values);
        set_present(req.present_bits, 1);
        req.copy_formulas = tribool_u8(copy_formulas);
        set_present(req.present_bits, 2);
        req.copy_formats = tribool_u8(copy_formats);
        set_present(req.present_bits, 3);
        req.adjust_formulas = tribool_u8(adjust_formulas);
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_COPY_RANGE, req, cancel);
    }

    [[nodiscard]] auto set_hyperlink(std::string_view sheet_locator, std::string_view cell, std::string_view url,
                                     std::string_view display_text = {}, std::string_view tooltip = {},
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_set_hyperlink_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.cell = to_str(cell);
        req.url = to_str(url);
        set_present(req.present_bits, 1);
        if (!display_text.empty()) { req.display_text = to_str(display_text); set_present(req.present_bits, 4); }
        if (!tooltip.empty()) { req.tooltip = to_str(tooltip); set_present(req.present_bits, 5); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_SET_HYPERLINK, req, cancel);
    }

    [[nodiscard]] auto replace_text(std::string_view old_text, std::string_view replacement,
                                    std::string_view sheet_locator = {}, std::string_view range = {},
                                    bool match_case = true, bool match_entire_cell = false,
                                    uint32_t max_replacements = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_replace_text_t>();
        req.old = to_str(old_text);
        req.replacement = to_str(replacement);
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!range.empty()) { req.range = to_str(range); set_present(req.present_bits, 1); }
        if (max_replacements > 0) { req.max_replacements = max_replacements; set_present(req.present_bits, 2); }
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 3);
        req.match_entire_cell = tribool_u8(match_entire_cell);
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_REPLACE_TEXT, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::string_view sheet_locator,
                                     std::span<const std::pair<std::string_view, std::string_view>> values,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_kv(values);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_sheet_fill_template_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.data = &tree;
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::string_view sheet_locator,
                                     std::initializer_list<std::pair<std::string_view, std::string_view>> values,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return fill_template(
            sheet_locator,
            std::span<const std::pair<std::string_view, std::string_view>>(values.begin(), values.size()),
            cancel);
    }

    [[nodiscard]] auto merge_cells(std::string_view sheet_locator, std::string_view range,
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_merge_cells_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_MERGE_CELLS, req, cancel);
    }

    [[nodiscard]] auto unmerge_cells(std::string_view sheet_locator, std::string_view range,
                                     std::string_view kind = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_unmerge_cells_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        if (!kind.empty()) { req.kind = to_str(kind); set_present(req.present_bits, 1); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS, req, cancel);
    }

    [[nodiscard]] auto clear_range(std::string_view sheet_locator, std::string_view range,
                                   std::string_view scope = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_clear_range_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        if (!scope.empty()) { req.scope = to_str(scope); set_present(req.present_bits, 1); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, req, cancel);
    }

    [[nodiscard]] auto insert_rows(std::string_view sheet_locator, uint32_t row0, uint32_t count = 1,
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_insert_rows_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.index_row0 = row0;
        set_present(req.present_bits, 2);
        req.count = count;
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, req, cancel);
    }

    [[nodiscard]] auto delete_rows(std::string_view sheet_locator, uint32_t row0, uint32_t count = 1,
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_delete_rows_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.index_row0 = row0;
        set_present(req.present_bits, 1);
        req.count = count;
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, req, cancel);
    }

    [[nodiscard]] auto insert_columns(std::string_view sheet_locator, uint32_t col0, uint32_t count = 1,
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_insert_columns_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.index_col0 = col0;
        set_present(req.present_bits, 1);
        req.count = count;
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto delete_columns(std::string_view sheet_locator, uint32_t col0, uint32_t count = 1,
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_delete_columns_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.index_col0 = col0;
        set_present(req.present_bits, 1);
        req.count = count;
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto set_dimensions(std::string_view sheet_locator,
                                      std::span<const int64_t> row_heights_emu = {},
                                      std::span<const int64_t> col_widths_emu = {},
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (std::ranges::find(row_heights_emu, INT64_MIN) != row_heights_emu.end() ||
            std::ranges::find(col_widths_emu, INT64_MIN) != col_widths_emu.end()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        auto req = init_request<openxml_cmd_sheet_set_dimensions_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!row_heights_emu.empty()) {
            req.row_heights_emu = make_slice(row_heights_emu.data(), row_heights_emu.size());
            set_present(req.present_bits, 1);
        }
        if (!col_widths_emu.empty()) {
            req.column_widths_emu = make_slice(col_widths_emu.data(), col_widths_emu.size());
            set_present(req.present_bits, 2);
        }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, req, cancel);
    }

    [[nodiscard]] auto freeze_panes(std::string_view sheet_locator, uint32_t rows, uint32_t columns,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_freeze_panes_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.rows = rows;
        req.columns = columns;
        req.present_bits[0] |= (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES, req, cancel);
    }

    [[nodiscard]] auto set_formula(std::string_view sheet_locator, std::string_view cell, std::string_view formula,
                                   bool dynamic_array = false, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_set_formula_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.cell = to_str(cell);
        set_present(req.present_bits, 2);
        req.formula = to_str(formula);
        if (dynamic_array) {
            req.dynamic_array = OPENXML_TRIBOOL_YES;
            set_present(req.present_bits, 8);
        }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, req, cancel);
    }

    [[nodiscard]] auto calculate(std::string_view sheet_locator = {}, uint32_t max_formulas = 0,
                                 uint32_t max_steps = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_calculate_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (max_formulas) { req.max_formula_count = max_formulas; set_present(req.present_bits, 2); }
        if (max_steps) { req.max_evaluation_steps = max_steps; set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_FORMULAS_CALCULATE, req, cancel);
    }

    [[nodiscard]] auto set_style(std::string_view sheet_locator, std::string_view range,
                                 const SheetStyleOptions& style, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder pool;
        const auto root = pool.add_object();
        if (!style.font_name.empty() || style.font_size || style.bold || style.italic ||
            style.underline || style.strike || !style.font_color.empty()) {
            const auto f = pool.add_object(root, "font");
            if (!style.font_name.empty()) (void)pool.add_text(f, style.font_name, "name");
            if (style.font_size) (void)pool.add_number(f, *style.font_size, "size");
            if (style.bold) (void)pool.add_bool(f, *style.bold, "bold");
            if (style.italic) (void)pool.add_bool(f, *style.italic, "italic");
            if (style.underline) (void)pool.add_bool(f, *style.underline, "underline");
            if (style.strike) (void)pool.add_bool(f, *style.strike, "strike");
            if (!style.font_color.empty()) (void)pool.add_text(f, style.font_color, "color");
        }
        if (!style.fill_color.empty() || !style.fill_pattern.empty()) {
            const auto fl = pool.add_object(root, "fill");
            if (!style.fill_color.empty()) pool.add_text(fl, style.fill_color, "color");
            if (!style.fill_pattern.empty()) (void)pool.add_text(fl, style.fill_pattern, "pattern");
        }
        if (!style.border_style.empty() || !style.border_color.empty()) {
            const auto bd = pool.add_object(root, "border");
            if (!style.border_style.empty()) (void)pool.add_text(bd, style.border_style, "style");
            if (!style.border_color.empty()) (void)pool.add_text(bd, style.border_color, "color");
        }
        if (!style.align_horizontal.empty() || !style.align_vertical.empty() || style.wrap_text) {
            const auto al = pool.add_object(root, "alignment");
            if (!style.align_horizontal.empty()) (void)pool.add_text(al, style.align_horizontal, "horizontal");
            if (!style.align_vertical.empty()) (void)pool.add_text(al, style.align_vertical, "vertical");
            if (style.wrap_text) (void)pool.add_bool(al, *style.wrap_text, "wrap_text");
        }
        if (!style.number_format.empty()) {
            (void)pool.add_text(root, style.number_format, "number_format");
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_sheet_set_style_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        req.style = &tree;
        if (style.clear_existing) {
            req.clear_existing = OPENXML_TRIBOOL_YES;
            set_present(req.present_bits, 1);
        }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_FORMATTING_SET_STYLE, req, cancel);
    }

    [[nodiscard]] auto set_number_format(std::string_view sheet_locator, std::string_view range,
                                         std::string_view format_code, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_set_number_format_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        req.format_code = to_str(format_code);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT, req, cancel);
    }

    [[nodiscard]] auto read_range(const ReadView& view, std::string_view sheet_locator,
                                  std::string_view range, bool calculated = false) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_sheet_read_range_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        req.calculated = tribool_u8(calculated);
        set_present(req.present_bits, 2);
        return view.exec(OPENXML_OP_SHEET_CELLS_READ_RANGE, req);
    }

    [[nodiscard]] auto add_table(std::string_view sheet_locator, std::string_view range, std::string_view name,
                                 bool has_header = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_add_table_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        req.name = to_str(name);
        req.has_header = tribool_u8(has_header);
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_TABLES_ADD_TABLE, req, cancel);
    }

    [[nodiscard]] auto set_autofilter(std::string_view sheet_locator, std::string_view range, bool clear = false,
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_set_autofilter_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!range.empty()) { req.range = to_str(range); set_present(req.present_bits, 1); }
        if (clear) { req.clear = OPENXML_TRIBOOL_YES; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, req, cancel);
    }

    [[nodiscard]] auto protect_sheet(std::string_view sheet_locator, std::string_view password = {},
                                     bool protect = true, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_protect_sheet_t>();
        req.scope = OPENXML_SHEET_PROTECTION_SCOPE_SHEET;
        set_present(req.present_bits, 0);
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 1); }
        if (!password.empty()) { req.password = to_str(password); set_present(req.present_bits, 2); }
        req.action = protect ? OPENXML_SHEET_ACTION_PROTECT_SHEET_PROTECT
                             : OPENXML_SHEET_ACTION_PROTECT_SHEET_UNPROTECT;
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, req, cancel);
    }

    [[nodiscard]] auto configure_print(std::string_view sheet_locator, std::string_view paper_size = {},
                                       std::string_view orientation = {}, uint32_t fit_to_width = 0,
                                       uint32_t fit_to_height = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_configure_print_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!paper_size.empty()) { req.paper_size = to_str(paper_size); set_present(req.present_bits, 1); }
        if (!orientation.empty()) { req.orientation = to_str(orientation); set_present(req.present_bits, 2); }
        if (fit_to_width > 0) { req.fit_to_width_pages = fit_to_width; set_present(req.present_bits, 11); }
        if (fit_to_height > 0) { req.fit_to_height_pages = fit_to_height; set_present(req.present_bits, 12); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, req, cancel);
    }

    [[nodiscard]] auto sort_range(std::string_view sheet_locator, std::string_view range,
                                  std::span<const SheetSortKey> keys, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        if (keys.empty()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        NodePoolBuilder pool;
        const auto root = pool.add_array();
        for (const auto& k : keys) {
            const auto obj = pool.add_object(root);
            (void)pool.add_text(obj, k.column, "column");
            (void)pool.add_bool(obj, k.descending, "descending");
            if (k.case_sensitive) (void)pool.add_bool(obj, true, "case_sensitive");
        }
        if (!pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_sheet_sort_range_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        req.keys = &tree;
        return detail::exec_edit(target_, OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, req, cancel);
    }

    [[nodiscard]] auto sort_range(std::string_view sheet_locator, std::string_view range,
                                  std::initializer_list<SheetSortKey> keys, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        return sort_range(sheet_locator, range, std::span<const SheetSortKey>(keys.begin(), keys.size()), cancel);
    }

    [[nodiscard]] auto add_data_validation(std::string_view sheet_locator, std::string_view range,
                                           const SheetDataValidationOptions& opts,
                                           const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_add_data_validation_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!range.empty()) { req.range = to_str(range); set_present(req.present_bits, 1); }
        req.kind = opts.kind;
        set_present(req.present_bits, 2);
        NodePoolBuilder items_pool;
        openxml_value_tree_t items_tree{};
        if (!opts.items.empty()) {
            const auto root = items_pool.add_array();
            for (const auto& item : opts.items) {
                (void)items_pool.add_text(root, item);
            }
            if (!items_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            items_tree = items_pool.view();
            req.items = &items_tree;
            set_present(req.present_bits, 3);
        }
        if (!opts.list_range.empty()) { req.list_range = to_str(opts.list_range); set_present(req.present_bits, 4); }
        if (!opts.formula1.empty()) { req.formula1 = to_str(opts.formula1); set_present(req.present_bits, 5); }
        if (!opts.formula2.empty()) { req.formula2 = to_str(opts.formula2); set_present(req.present_bits, 6); }
        if (!opts.comparison.empty()) { req.comparison = to_str(opts.comparison); set_present(req.present_bits, 7); }
        if (!opts.input_title.empty()) { req.input_title = to_str(opts.input_title); set_present(req.present_bits, 8); }
        if (!opts.input_message.empty()) { req.input_message = to_str(opts.input_message); set_present(req.present_bits, 9); }
        if (!opts.error_title.empty()) { req.error_title = to_str(opts.error_title); set_present(req.present_bits, 10); }
        if (!opts.error_message.empty()) { req.error_message = to_str(opts.error_message); set_present(req.present_bits, 11); }
        if (opts.audit) { req.audit = tribool_u8(*opts.audit); set_present(req.present_bits, 12); }
        if (opts.allow_blank) { req.allow_blank = tribool_u8(*opts.allow_blank); set_present(req.present_bits, 13); }
        if (opts.show_dropdown) { req.show_dropdown = tribool_u8(*opts.show_dropdown); set_present(req.present_bits, 14); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, req, cancel);
    }

    [[nodiscard]] auto add_conditional_format(std::string_view sheet_locator, std::string_view range,
                                              const SheetConditionalFormatOptions& opts,
                                              const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_add_conditional_format_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.range = to_str(range);
        if (!opts.kind.empty()) { req.kind = to_str(opts.kind); set_present(req.present_bits, 1); }
        if (!opts.comparison.empty()) { req.comparison = to_str(opts.comparison); set_present(req.present_bits, 2); }
        if (!opts.formula1.empty()) { req.formula1 = to_str(opts.formula1); set_present(req.present_bits, 3); }
        if (!opts.formula2.empty()) { req.formula2 = to_str(opts.formula2); set_present(req.present_bits, 4); }
        if (!opts.fill.empty()) { req.fill = to_str(opts.fill); set_present(req.present_bits, 5); }
        if (!opts.icon_set.empty()) { req.icon_set = to_str(opts.icon_set); set_present(req.present_bits, 6); }
        if (opts.color_rgba8) { req.color_rgba8 = *opts.color_rgba8; set_present(req.present_bits, 7); }
        if (opts.min_color_rgba8) { req.min_color_rgba8 = *opts.min_color_rgba8; set_present(req.present_bits, 8); }
        if (opts.mid_color_rgba8) { req.mid_color_rgba8 = *opts.mid_color_rgba8; set_present(req.present_bits, 9); }
        if (opts.max_color_rgba8) { req.max_color_rgba8 = *opts.max_color_rgba8; set_present(req.present_bits, 10); }
        if (opts.bar_color_rgba8) { req.bar_color_rgba8 = *opts.bar_color_rgba8; set_present(req.present_bits, 11); }
        if (opts.bold) { req.bold = tribool_u8(*opts.bold); set_present(req.present_bits, 12); }
        if (opts.italic) { req.italic = tribool_u8(*opts.italic); set_present(req.present_bits, 13); }
        if (opts.show_value) { req.show_value = tribool_u8(*opts.show_value); set_present(req.present_bits, 14); }
        if (opts.reverse) { req.reverse = tribool_u8(*opts.reverse); set_present(req.present_bits, 15); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, req, cancel);
    }

    /// @brief Set row/column visibility and outline state using 1-based row/column indices.
    [[nodiscard]] auto set_row_col_state(std::string_view sheet_locator, std::string_view axis, uint32_t start1,
                                         std::optional<uint32_t> end1 = std::nullopt,
                                         const SheetRowColStateOptions& opts = {},
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_set_row_col_state_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.axis = to_str(axis);
        req.start = start1;
        set_present(req.present_bits, 1);
        if (end1) { req.end = *end1; set_present(req.present_bits, 2); }
        if (opts.outline_level) { req.outline_level = *opts.outline_level; set_present(req.present_bits, 3); }
        if (opts.hidden) { req.hidden = tribool_u8(*opts.hidden); set_present(req.present_bits, 4); }
        if (opts.collapsed) { req.collapsed = tribool_u8(*opts.collapsed); set_present(req.present_bits, 5); }
        if (opts.summary_below) { req.summary_below = tribool_u8(*opts.summary_below); set_present(req.present_bits, 6); }
        if (opts.summary_right) { req.summary_right = tribool_u8(*opts.summary_right); set_present(req.present_bits, 7); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, req, cancel);
    }

    [[nodiscard]] auto define_name(std::string_view name, std::string_view formula,
                                   std::string_view sheet_scope = {}, bool hidden = false,
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_manage_defined_names_t>();
        req.name = to_str(name);
        if (!formula.empty()) { req.formula = to_str(formula); set_present(req.present_bits, 0); }
        if (!sheet_scope.empty()) { req.sheet_scope = to_str(sheet_scope); set_present(req.present_bits, 1); }
        req.action = OPENXML_SHEET_ACTION_MANAGE_DEFINED_NAMES_DEFINE;
        set_present(req.present_bits, 2);
        if (hidden) { req.hidden = OPENXML_TRIBOOL_YES; set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, req, cancel);
    }

    [[nodiscard]] auto add_chart(std::string_view sheet_locator, const SheetChartOptions& opts,
                                 const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (opts.series.empty()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        NodePoolBuilder series_pool;
        if (!detail::build_sheet_chart_series(opts.series, series_pool)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto series_tree = series_pool.view();

        auto req = init_request<openxml_cmd_sheet_add_chart_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        if (!opts.chart_type.empty()) { req.chart_type = to_str(opts.chart_type); set_present(req.present_bits, 1); }
        if (!opts.secondary_chart_type.empty()) {
            req.secondary_chart_type = to_str(opts.secondary_chart_type);
            set_present(req.present_bits, 2);
        }
        NodePoolBuilder anchor_pool;
        openxml_value_tree_t anchor_tree{};
        if (detail::build_sheet_anchor(opts.anchor, anchor_pool)) {
            anchor_tree = anchor_pool.view();
            req.anchor = &anchor_tree;
            set_present(req.present_bits, 3);
        } else if (!anchor_pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        if (!opts.title.empty()) { req.title = to_str(opts.title); set_present(req.present_bits, 4); }
        if (!opts.legend.empty()) { req.legend = to_str(opts.legend); set_present(req.present_bits, 5); }
        req.series = &series_tree;

        NodePoolBuilder sec_series_pool;
        openxml_value_tree_t sec_series_tree{};
        if (!opts.secondary_series.empty()) {
            if (!detail::build_sheet_chart_series(opts.secondary_series, sec_series_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            sec_series_tree = sec_series_pool.view();
            req.secondary_series = &sec_series_tree;
            set_present(req.present_bits, 6);
        }
        NodePoolBuilder dl_pool;
        openxml_value_tree_t dl_tree{};
        if (opts.data_labels) {
            const auto dl_root = dl_pool.add_object();
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_value, "show_val");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_category, "show_cat");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_series, "show_ser");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_percent, "show_pct");
            if (!dl_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            dl_tree = dl_pool.view();
            req.data_labels = &dl_tree;
            set_present(req.present_bits, 7);
        }
        NodePoolBuilder val_ax_pool;
        openxml_value_tree_t val_ax_tree{};
        if (opts.value_axis) {
            if (!detail::build_sheet_chart_axis(*opts.value_axis, val_ax_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            val_ax_tree = val_ax_pool.view();
            req.value_axis = &val_ax_tree;
            set_present(req.present_bits, 8);
        }
        NodePoolBuilder cat_ax_pool;
        openxml_value_tree_t cat_ax_tree{};
        if (opts.category_axis) {
            if (!detail::build_sheet_chart_axis(*opts.category_axis, cat_ax_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            cat_ax_tree = cat_ax_pool.view();
            req.category_axis = &cat_ax_tree;
            set_present(req.present_bits, 9);
        }
        NodePoolBuilder sec_ax_pool;
        openxml_value_tree_t sec_ax_tree{};
        if (opts.secondary_value_axis) {
            if (!detail::build_sheet_chart_axis(*opts.secondary_value_axis, sec_ax_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            sec_ax_tree = sec_ax_pool.view();
            req.secondary_value_axis = &sec_ax_tree;
            set_present(req.present_bits, 10);
        }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, req, cancel);
    }

    /// @brief Place an image resource (registered via PackageFacade::add_image_resource) on a sheet.
    [[nodiscard]] auto add_image(std::string_view sheet_locator, std::string_view source_resource,
                                 const SheetDrawingAnchor& anchor = {}, std::string_view name = {},
                                 std::string_view alt_text = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_sheet_add_image_t>();
        if (!sheet_locator.empty()) { req.sheet_locator = to_str(sheet_locator); set_present(req.present_bits, 0); }
        req.source_resource = to_str(source_resource);
        NodePoolBuilder anchor_pool;
        openxml_value_tree_t anchor_tree{};
        if (detail::build_sheet_anchor(anchor, anchor_pool)) {
            anchor_tree = anchor_pool.view();
            req.anchor = &anchor_tree;
            set_present(req.present_bits, 3);
        } else if (!anchor_pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 4); }
        if (!alt_text.empty()) { req.alt_text = to_str(alt_text); set_present(req.present_bits, 5); }
        return detail::exec_edit(target_, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, req, cancel);
    }

private:
    detail::ExecTarget target_;
};

/// @brief Bounded-memory O(1) streaming Excel (.xlsx) writer.
class SheetStreamWriter {
public:
    SheetStreamWriter() noexcept = default;
    explicit SheetStreamWriter(openxml_sheet_stream_writer_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    SheetStreamWriter(const SheetStreamWriter&) = delete;
    auto operator=(const SheetStreamWriter&) -> SheetStreamWriter& = delete;

    SheetStreamWriter(SheetStreamWriter&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(SheetStreamWriter&& other) noexcept -> SheetStreamWriter& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~SheetStreamWriter() { reset(); }

    void reset(openxml_sheet_stream_writer_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_sheet_stream_writer_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] static auto create(const Env& env, std::string_view utf8_path,
                                     const openxml_sheet_stream_writer_options_t* options = nullptr,
                                     const CancelToken* cancel = nullptr) -> Result<SheetStreamWriter> {
        const auto p = to_str(utf8_path);
        openxml_sheet_stream_writer_t* raw = nullptr;
        const auto rc = openxml_sheet_stream_writer_create(env.get(), &p, options,
                                                           cancel ? cancel->get() : nullptr, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return SheetStreamWriter(raw, env.anchor());
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] static auto create(const Env& env, const Path& path,
                                     const openxml_sheet_stream_writer_options_t* options = nullptr,
                                     const CancelToken* cancel = nullptr) -> Result<SheetStreamWriter> {
        return create(env, std::string_view(detail::path_to_utf8(path)), options, cancel);
    }

    [[nodiscard]] auto begin_sheet(std::string_view name, const CancelToken* cancel = nullptr) -> Status {
        const auto n = to_str(name);
        const auto rc = openxml_sheet_stream_writer_begin_sheet(ptr_, &n, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto write_row(std::span<const openxml_cell_value_t> cells, const CancelToken* cancel = nullptr) -> Status {
        const auto rc = openxml_sheet_stream_writer_write_row(
            ptr_, cells.data(), static_cast<uint32_t>(cells.size()), cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto write_row(std::initializer_list<openxml_cell_value_t> cells, const CancelToken* cancel = nullptr) -> Status {
        return write_row(std::span<const openxml_cell_value_t>(cells.begin(), cells.size()), cancel);
    }

    [[nodiscard]] auto end_sheet(const CancelToken* cancel = nullptr) -> Status {
        const auto rc = openxml_sheet_stream_writer_end_sheet(ptr_, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

    [[nodiscard]] auto finish(const CancelToken* cancel = nullptr) -> Result<openxml_sheet_stream_stats_t> {
        openxml_sheet_stream_stats_t stats{};
        openxml_sheet_stream_stats_init(&stats);
        const auto rc = openxml_sheet_stream_writer_finish(ptr_, &stats, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return stats;
    }

    [[nodiscard]] auto abort() noexcept -> Status {
        if (!ptr_) return {};
        const auto rc = openxml_sheet_stream_writer_abort(ptr_);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return {};
    }

private:
    detail::EnvRef env_anchor_;
    openxml_sheet_stream_writer_t* ptr_ = nullptr;
};

/// @brief Bounded-memory O(1) streaming Excel (.xlsx) reader.
class SheetStreamReader {
public:
    SheetStreamReader() noexcept = default;
    explicit SheetStreamReader(openxml_sheet_stream_reader_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    SheetStreamReader(const SheetStreamReader&) = delete;
    auto operator=(const SheetStreamReader&) -> SheetStreamReader& = delete;

    SheetStreamReader(SheetStreamReader&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(SheetStreamReader&& other) noexcept -> SheetStreamReader& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~SheetStreamReader() { reset(); }

    void reset(openxml_sheet_stream_reader_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_sheet_stream_reader_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] static auto open(const Env& env, std::string_view utf8_path,
                                   const openxml_sheet_stream_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<SheetStreamReader> {
        const auto p = to_str(utf8_path);
        openxml_sheet_stream_reader_t* raw = nullptr;
        const auto rc = openxml_sheet_stream_reader_open(env.get(), &p, options,
                                                         cancel ? cancel->get() : nullptr, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return SheetStreamReader(raw, env.anchor());
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] static auto open(const Env& env, const Path& path,
                                   const openxml_sheet_stream_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<SheetStreamReader> {
        return open(env, std::string_view(detail::path_to_utf8(path)), options, cancel);
    }

    [[nodiscard]] auto next_row(const CancelToken* cancel = nullptr) -> Result<std::pair<uint32_t, openxml_sheet_stream_row_t>> {
        uint32_t step = 0;
        openxml_sheet_stream_row_t row{};
        openxml_sheet_stream_row_init(&row);
        const auto rc = openxml_sheet_stream_reader_next_row(ptr_, &step, &row, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return std::make_pair(step, row);
    }

    /// @brief Convenience streaming step returning std::nullopt on EOF.
    /// Cell data is borrowed until the next read or reader release.
    [[nodiscard]] auto read_next(const CancelToken* cancel = nullptr)
        -> Result<std::optional<openxml_sheet_stream_row_t>> {
        auto step = next_row(cancel);
        if (!step) return std::unexpected(step.error());
        if (openxml_stream_is_eof(OPENXML_OK, step->first)) {
            return std::optional<openxml_sheet_stream_row_t>{std::nullopt};
        }
        return std::optional<openxml_sheet_stream_row_t>{step->second};
    }

    /// Borrow a stream cell until the next read or reader release.
    [[nodiscard]] static auto cell_at(const openxml_sheet_stream_row_t& row, uint32_t index) noexcept
        -> const openxml_sheet_stream_cell_t* {
        if (!row.cells.ptr || index >= row.cells.len ||
            row.cells.elem_stride < sizeof(openxml_sheet_stream_cell_t) ||
            row.cells.elem_stride % alignof(openxml_sheet_stream_cell_t) != 0 ||
            reinterpret_cast<std::uintptr_t>(row.cells.ptr) % alignof(openxml_sheet_stream_cell_t) != 0 ||
            row.cells.len > SIZE_MAX / row.cells.elem_stride) return nullptr;
        const auto* data = static_cast<const uint8_t*>(row.cells.ptr);
        return reinterpret_cast<const openxml_sheet_stream_cell_t*>(
            data + static_cast<std::size_t>(index) * row.cells.elem_stride);
    }

    [[nodiscard]] auto stats() const -> Result<openxml_sheet_stream_stats_t> {
        openxml_sheet_stream_stats_t stats{};
        openxml_sheet_stream_stats_init(&stats);
        const auto rc = openxml_sheet_stream_reader_stats(ptr_, &stats);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return stats;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_sheet_stream_reader_t* ptr_ = nullptr;
};

inline auto Document::sheet(Transaction* tx) -> SheetFacade {
    return SheetFacade(ptr_, tx ? tx->get() : nullptr);
}

inline auto Transaction::sheet() -> SheetFacade {
    return SheetFacade(doc_, tx_);
}

inline auto LiveSession::sheet(const HostFence& fence) -> SheetFacade {
    return SheetFacade(detail::ExecTarget::for_session(ptr_, fence));
}

} // namespace openxml::fluent
