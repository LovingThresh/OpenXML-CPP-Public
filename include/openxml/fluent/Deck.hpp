/// @file Deck.hpp
/// @brief PresentationML fluent facade and SlideReader RAII wrapper for OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>
#include <openxml/c/openxml_stream.h>
#include <openxml/fluent/Document.hpp>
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

/// @brief Builds an openxml_bounds_t in EMU coordinates.
[[nodiscard]] inline auto make_bounds_emu(int64_t left_emu, int64_t top_emu,
                                          int64_t width_emu, int64_t height_emu) noexcept -> openxml_bounds_t {
    auto b = init_request<openxml_bounds_t>();
    b.left_emu = left_emu;
    b.top_emu = top_emu;
    b.width_emu = width_emu;
    b.height_emu = height_emu;
    b.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
    return b;
}

/// @brief Builds an openxml_bounds_t in typographic points (1 pt = 12700 EMU).
[[nodiscard]] inline auto make_bounds_pt(double left_pt, double top_pt,
                                         double width_pt, double height_pt) noexcept -> openxml_bounds_t {
    return make_bounds_emu(pt_to_emu(left_pt), pt_to_emu(top_pt), pt_to_emu(width_pt), pt_to_emu(height_pt));
}

/// @brief Builds an openxml_bounds_t in inches (1 in = 914400 EMU).
[[nodiscard]] inline auto make_bounds_in(double left_in, double top_in,
                                         double width_in, double height_in) noexcept -> openxml_bounds_t {
    return make_bounds_emu(in_to_emu(left_in), in_to_emu(top_in), in_to_emu(width_in), in_to_emu(height_in));
}

/// @brief Series descriptor for DeckFacade::add_chart.
struct DeckChartSeries {
    std::string name{};
    std::vector<double> values{};
    std::string color{};
};

/// @brief Axis options for DeckFacade::add_chart.
struct DeckChartAxisOptions {
    std::string_view title{};
    std::string_view number_format{};
    std::optional<double> min{};
    std::optional<double> max{};
};

/// @brief Data label flags for DeckFacade::add_chart.
struct DeckChartDataLabels {
    bool show_value = false;
    bool show_category_name = false;
    bool show_series_name = false;
    bool show_percent = false;
};

/// @brief Named options for DeckFacade::add_chart.
struct DeckChartOptions {
    std::string_view chart_type = "column";
    std::string_view title{};
    std::string_view legend{};
    std::vector<std::string> categories{};
    std::vector<DeckChartSeries> series{};
    std::optional<DeckChartDataLabels> data_labels{};
    std::optional<DeckChartAxisOptions> value_axis{};
    std::optional<DeckChartAxisOptions> category_axis{};
    std::optional<bool> title_overlay{};
};

/// @brief Named options for DeckFacade::set_list_style.
struct DeckListStyleOptions {
    std::string_view kind = "char";
    std::string_view bullet_char{};
    std::string_view scheme{};
    std::string_view font{};
    std::string_view color{};
    std::optional<uint32_t> start_at{};
    std::optional<double> size_pct{};
    std::vector<uint32_t> paragraph_indices{};
    std::optional<int64_t> margin_left_emu{};
    std::optional<int64_t> first_line_indent_emu{};
    std::optional<uint32_t> level{};
};

namespace detail {
inline auto build_deck_chart_axis(const DeckChartAxisOptions& ax, NodePoolBuilder& pool) -> bool {
    if (ax.min && !std::isfinite(*ax.min)) return false;
    if (ax.max && !std::isfinite(*ax.max)) return false;
    const auto root = pool.add_object();
    if (!ax.title.empty()) (void)pool.add_text(root, ax.title, "title");
    if (!ax.number_format.empty()) (void)pool.add_text(root, ax.number_format, "number_format");
    if (ax.min) (void)pool.add_number(root, *ax.min, "min");
    if (ax.max) (void)pool.add_number(root, *ax.max, "max");
    return pool.ok();
}
} // namespace detail

/// @brief Facade for PresentationML commands executed directly over the C ABI.
class DeckFacade {
public:
    /// Eager edits, stopping at the first error. Include Batch.hpp or fluent.hpp.
    [[nodiscard]] auto batch(std::string_view slide_locator) const -> DeckBatch;

    explicit DeckFacade(openxml_doc_t* doc, openxml_tx_t* tx = nullptr) noexcept
        : target_(detail::ExecTarget::for_doc(doc, tx)) {}
    explicit DeckFacade(detail::ExecTarget target) noexcept : target_(std::move(target)) {}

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

    [[nodiscard]] auto add_slide(std::string_view layout = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_add_slide_t>();
        if (!layout.empty()) { req.layout = to_str(layout); set_present(req.present_bits, 0); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, req, cancel);
    }

    /// @brief Append a contiguous group with one layout and a single edit receipt.
    [[nodiscard]] auto add_slides(uint32_t count, std::string_view layout = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder position;
        (void)position.add_integer(position.add_object(), count, "count");
        const auto tree = position.view();
        auto req = init_request<openxml_cmd_deck_add_slide_t>();
        req.position = &tree;
        set_present(req.present_bits, 1);
        if (!layout.empty()) { req.layout = to_str(layout); set_present(req.present_bits, 0); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, req, cancel);
    }

    [[nodiscard]] auto duplicate_slide(std::string_view slide_locator, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_duplicate_slide_t>();
        req.slide_locator = to_str(slide_locator);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, req, cancel);
    }

    [[nodiscard]] auto delete_slide(std::string_view slide_locator, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_delete_slide_t>();
        req.slide_locator = to_str(slide_locator);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, req, cancel);
    }

    [[nodiscard]] auto move_slide(std::string_view slide_locator, uint32_t to_index, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_move_slide_t>();
        req.slide_locator = to_str(slide_locator);
        req.to_index = to_index;
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, req, cancel);
    }

    [[nodiscard]] auto set_slide_size(int64_t width_emu, int64_t height_emu, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        if (width_emu <= 0 || height_emu <= 0 || width_emu > INT32_MAX || height_emu > INT32_MAX) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        auto req = init_request<openxml_cmd_deck_set_slide_size_t>();
        req.width_emu = width_emu;
        req.height_emu = height_emu;
        req.present_bits[0] |= (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, req, cancel);
    }

    [[nodiscard]] auto set_slide_hidden(std::string_view slide_locator, bool hidden, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_slide_hidden_t>();
        req.slide_locator = to_str(slide_locator);
        req.hidden = tribool_u8(hidden);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, req, cancel);
    }

    [[nodiscard]] auto set_slide_background_color(std::string_view slide_locator, uint32_t color_rgba8,
                                                  const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_slide_background_t>();
        req.slide_locator = to_str(slide_locator);
        req.kind = to_str("solid");
        set_present(req.present_bits, 0);
        req.color_rgba8 = color_rgba8;
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, req, cancel);
    }

    [[nodiscard]] auto set_placeholder_text(std::string_view slide_locator, std::string_view placeholder_locator,
                                            std::string_view text, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_placeholder_text_t>();
        req.slide_locator = to_str(slide_locator);
        req.placeholder_locator = to_str(placeholder_locator);
        req.text = to_str(text);
        set_present(req.present_bits, 0);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, req, cancel);
    }

    [[nodiscard]] auto set_shape_text(std::string_view shape_locator, std::string_view text,
                                      std::string_view slide_locator = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_shape_text_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.text = to_str(text);
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, req, cancel);
    }

    [[nodiscard]] auto add_text_box(std::string_view slide_locator, const openxml_bounds_t& bounds,
                                    std::string_view text, std::string_view name = {},
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_add_text_box_t>();
        req.slide_locator = to_str(slide_locator);
        if (!valid_units(bounds)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        req.bounds = &bounds;
        set_present(req.present_bits, 0);
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 1); }
        req.text = to_str(text);
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, req, cancel);
    }

    [[nodiscard]] auto replace_text(std::string_view old_text, std::string_view replacement,
                                    std::string_view slide_locator = {}, std::string_view shape_locator = {},
                                    bool match_case = true, std::optional<uint32_t> expected_count = std::nullopt,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_replace_text_t>();
        req.old = to_str(old_text);
        req.replacement = to_str(replacement);
        if (!shape_locator.empty()) { req.shape_locator = to_str(shape_locator); set_present(req.present_bits, 0); }
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 1); }
        if (expected_count) { req.expected_count = *expected_count; set_present(req.present_bits, 2); }
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_REPLACE_TEXT, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::span<const std::pair<std::string_view, std::string_view>> values,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_kv(values);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_deck_fill_template_t>();
        req.data = &tree;
        set_present(req.present_bits, 0);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_FILL_TEMPLATE, req, cancel);
    }

    [[nodiscard]] auto fill_template(std::initializer_list<std::pair<std::string_view, std::string_view>> values,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return fill_template(
            std::span<const std::pair<std::string_view, std::string_view>>(values.begin(), values.size()),
            cancel);
    }

    [[nodiscard]] auto read_text(const ReadView& view, std::string_view slide_locator = {},
                                 std::string_view query = {}, bool match_case = true,
                                 bool include_tables = true) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_deck_read_text_t>();
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        if (!query.empty()) { req.query = to_str(query); set_present(req.present_bits, 1); }
        req.match_case = tribool_u8(match_case);
        set_present(req.present_bits, 2);
        req.include_tables = tribool_u8(include_tables);
        set_present(req.present_bits, 3);
        return view.exec(OPENXML_OP_DECK_TEXT_READ_TEXT, req);
    }

    [[nodiscard]] auto add_shape(std::string_view slide_locator, std::string_view preset,
                                 const openxml_bounds_t& bounds, std::string_view name = {},
                                 std::string_view text = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_add_shape_t>();
        req.slide_locator = to_str(slide_locator);
        if (!preset.empty()) { req.preset = to_str(preset); set_present(req.present_bits, 0); }
        if (!valid_units(bounds)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        req.bounds = &bounds;
        set_present(req.present_bits, 1);
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 2); }
        if (!text.empty()) { req.text = to_str(text); set_present(req.present_bits, 5); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, req, cancel);
    }

    [[nodiscard]] auto set_shape_fill_solid(std::string_view shape_locator, std::string_view hex_color,
                                            std::optional<double> alpha_pct = std::nullopt,
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        NodePoolBuilder pool;
        const auto root = pool.add_object();
        (void)pool.add_text(root, "solid", "kind");
        (void)pool.add_text(root, hex_color, "color");
        if (alpha_pct) {
            if (!(*alpha_pct >= 0.0 && *alpha_pct <= 100.0))
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            pool.add_number(root, *alpha_pct, "alpha_pct");
        }
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_deck_set_shape_fill_t>();
        req.shape_locator = to_str(shape_locator);
        req.fill = &tree;
        set_present(req.present_bits, 0);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL, req, cancel);
    }

    [[nodiscard]] auto set_shape_fill_none(std::string_view shape_locator, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_shape_fill_t>();
        req.shape_locator = to_str(shape_locator);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL, req, cancel);
    }

    [[nodiscard]] auto set_shape_zorder(std::string_view shape_locator, uint8_t action,
                                        std::string_view slide_locator = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_shape_zorder_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.action = action;
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, req, cancel);
    }

    [[nodiscard]] auto set_shape_hyperlink(std::string_view shape_locator, std::string_view url,
                                           std::string_view tooltip = {}, std::string_view slide_locator = {},
                                           const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_shape_hyperlink_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.kind = to_str("url");
        req.url = to_str(url);
        set_present(req.present_bits, 1);
        if (!tooltip.empty()) { req.tooltip = to_str(tooltip); set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, req, cancel);
    }

    [[nodiscard]] auto align_shapes(std::string_view slide_locator, std::span<const std::string_view> shapes,
                                    std::string_view kind, std::string_view reference = {},
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        std::vector<openxml_str_t> raw_shapes;
        raw_shapes.reserve(shapes.size());
        for (const auto s : shapes) {
            raw_shapes.push_back(to_str(s));
        }
        auto req = init_request<openxml_cmd_deck_align_shapes_t>();
        req.slide_locator = to_str(slide_locator);
        req.shapes = make_slice(raw_shapes.data(), raw_shapes.size());
        req.kind = to_str(kind);
        if (!reference.empty()) { req.reference = to_str(reference); set_present(req.present_bits, 0); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, req, cancel);
    }

    [[nodiscard]] auto delete_shape(std::string_view shape_locator, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_delete_shape_t>();
        req.shape_locator = to_str(shape_locator);
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, req, cancel);
    }

    [[nodiscard]] auto set_shape_geometry(std::string_view shape_locator, const openxml_bounds_t& bounds,
                                          std::optional<double> rotation_deg,
                                          const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        return set_shape_geometry(shape_locator, bounds, rotation_deg.value_or(0.0),
                                  rotation_deg.has_value(), cancel);
    }

    [[nodiscard]] auto set_shape_geometry(std::string_view shape_locator, const openxml_bounds_t& bounds,
                                          double rotation_deg = 0.0, bool set_rotation = false,
                                          const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_shape_geometry_t>();
        req.shape_locator = to_str(shape_locator);
        if (!valid_units(bounds)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        req.bounds = &bounds;
        set_present(req.present_bits, 0);
        if (set_rotation) {
            if (!std::isfinite(rotation_deg)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            req.rotation = rotation_deg;
            set_present(req.present_bits, 1);
        }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, req, cancel);
    }

    [[nodiscard]] auto add_table(std::string_view slide_locator, const openxml_bounds_t& bounds,
                                 const std::vector<std::vector<std::string>>& rows, bool header_row = true,
                                 std::string_view style = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_table(rows);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_deck_add_table_t>();
        req.slide_locator = to_str(slide_locator);
        if (!valid_units(bounds)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        req.bounds = &bounds;
        set_present(req.present_bits, 0);
        req.data = &tree;
        if (!style.empty()) { req.style = to_str(style); set_present(req.present_bits, 1); }
        req.header_row = tribool_u8(header_row);
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_ADD_TABLE, req, cancel);
    }

    [[nodiscard]] auto update_table_cells(std::string_view shape_locator,
                                          const std::vector<std::vector<std::string>>& data,
                                          uint32_t start_row0 = 0, uint32_t start_col0 = 0,
                                          const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_table(data);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_deck_update_table_cells_t>();
        req.shape_locator = to_str(shape_locator);
        req.data = &tree;
        set_present(req.present_bits, 0);
        if (start_row0 > 0) { req.start_row0 = start_row0; set_present(req.present_bits, 4); }
        if (start_col0 > 0) { req.start_col0 = start_col0; set_present(req.present_bits, 5); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS, req, cancel);
    }

    [[nodiscard]] auto insert_table_rows(std::string_view shape_locator, uint32_t index_row0,
                                         const std::vector<std::vector<std::string>>& rows,
                                         std::string_view slide_locator = {},
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto pool = NodePoolBuilder::from_table(rows);
        const auto tree = pool.view();
        auto req = init_request<openxml_cmd_deck_insert_table_rows_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.rows = &tree;
        req.index_row0 = index_row0;
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS, req, cancel);
    }

    [[nodiscard]] auto delete_table_rows(std::string_view shape_locator, uint32_t index_row0, uint32_t count = 1,
                                         std::string_view slide_locator = {},
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_delete_table_rows_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.index_row0 = index_row0;
        set_present(req.present_bits, 2);
        req.count = count;
        set_present(req.present_bits, 3);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS, req, cancel);
    }

    [[nodiscard]] auto merge_table_cells(std::string_view shape_locator,
                                         uint32_t start_row0, uint32_t start_col0,
                                         uint32_t end_row0, uint32_t end_col0,
                                         const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_merge_table_cells_t>();
        req.shape_locator = to_str(shape_locator);
        req.start_row0 = start_row0;
        req.start_col0 = start_col0;
        req.end_row0 = end_row0;
        req.end_col0 = end_col0;
        req.present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS, req, cancel);
    }

    [[nodiscard]] auto add_image(std::string_view slide_locator, std::string_view source_resource,
                                 const openxml_bounds_t& bounds, std::string_view name = {},
                                 std::string_view alt_text = {}, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_add_image_t>();
        req.slide_locator = to_str(slide_locator);
        req.source_resource = to_str(source_resource);
        if (!valid_units(bounds)) return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        req.bounds = &bounds;
        if (!name.empty()) { req.name = to_str(name); set_present(req.present_bits, 2); }
        if (!alt_text.empty()) { req.alt_text = to_str(alt_text); set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE, req, cancel);
    }

    [[nodiscard]] auto set_slide_notes(std::string_view slide_locator, std::string_view text,
                                       const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_manage_slide_notes_t>();
        req.slide_locator = to_str(slide_locator);
        req.text = to_str(text);
        set_present(req.present_bits, 0);
        req.action = OPENXML_DECK_ACTION_MANAGE_SLIDE_NOTES_SET;
        set_present(req.present_bits, 1);
        return detail::exec_edit(target_, OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES, req, cancel);
    }

    [[nodiscard]] auto set_transition(std::string_view slide_locator, std::string_view kind,
                                      std::string_view speed = {}, std::string_view direction = {},
                                      uint32_t duration_ms = 0, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_set_transition_t>();
        req.slide_locator = to_str(slide_locator);
        req.kind = to_str(kind);
        if (!speed.empty()) { req.speed = to_str(speed); set_present(req.present_bits, 0); }
        if (!direction.empty()) { req.direction = to_str(direction); set_present(req.present_bits, 1); }
        if (duration_ms > 0) { req.duration_ms = duration_ms; set_present(req.present_bits, 2); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, req, cancel);
    }

    [[nodiscard]] auto add_comment(std::string_view slide_locator, std::string_view text, std::string_view author = {},
                                   const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_manage_comments_t>();
        req.slide_locator = to_str(slide_locator);
        req.text = to_str(text);
        set_present(req.present_bits, 0);
        if (!author.empty()) { req.author = to_str(author); set_present(req.present_bits, 1); }
        req.action = OPENXML_DECK_ACTION_MANAGE_COMMENTS_ADD;
        set_present(req.present_bits, 8);
        return detail::exec_edit(target_, OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS, req, cancel);
    }

    [[nodiscard]] auto inspect_slide(const ReadView& view, std::string_view slide_locator) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_deck_inspect_slide_t>();
        req.slide_locator = to_str(slide_locator);
        req.include_background = OPENXML_TRIBOOL_YES;
        req.include_shapes = OPENXML_TRIBOOL_YES;
        req.include_text_runs = OPENXML_TRIBOOL_YES;
        req.include_notes = OPENXML_TRIBOOL_YES;
        req.present_bits[0] |= (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3) | (UINT64_C(1) << 4);
        return view.exec(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, req);
    }

    [[nodiscard]] auto list_layouts(const ReadView& view) const -> Result<ValueTree> {
        const auto req = init_request<openxml_cmd_deck_list_layouts_t>();
        return view.exec(OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS, req);
    }

    [[nodiscard]] auto inspect_theme(const ReadView& view, bool include_placeholders = true,
                                     bool include_text_styles = true) const -> Result<ValueTree> {
        auto req = init_request<openxml_cmd_deck_inspect_theme_t>();
        req.include_placeholders = tribool_u8(include_placeholders);
        req.include_text_styles = tribool_u8(include_text_styles);
        req.present_bits[0] |= (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        return view.exec(OPENXML_OP_DECK_SLIDES_INSPECT_THEME, req);
    }

    [[nodiscard]] auto import_slide(std::string_view source_path, uint32_t source_slide_index = 0,
                                    std::optional<uint32_t> insert_index = std::nullopt,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_import_slide_t>();
        req.source_path = to_str(source_path);
        set_present(req.present_bits, 1);
        req.source_slide_index = source_slide_index;
        set_present(req.present_bits, 3);
        if (insert_index) { req.insert_index = *insert_index; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, req, cancel);
    }

    [[nodiscard]] auto import_slide(std::span<const std::byte> source_data, uint32_t source_slide_index = 0,
                                    std::optional<uint32_t> insert_index = std::nullopt,
                                    const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto slice = try_make_slice(reinterpret_cast<const uint8_t*>(source_data.data()), source_data.size());
        if (!slice) return std::unexpected(slice.error());
        auto req = init_request<openxml_cmd_deck_import_slide_t>();
        req.source_data = *slice;
        set_present(req.present_bits, 0);
        req.source_slide_index = source_slide_index;
        set_present(req.present_bits, 3);
        if (insert_index) { req.insert_index = *insert_index; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, req, cancel);
    }

    [[nodiscard]] auto import_slides(std::span<const std::byte> source_data,
                                     std::span<const uint32_t> source_slides,
                                     std::optional<uint32_t> insert_index = std::nullopt,
                                     const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (source_slides.empty()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        auto slice = try_make_slice(reinterpret_cast<const uint8_t*>(source_data.data()), source_data.size());
        if (!slice) return std::unexpected(slice.error());
        NodePoolBuilder pool;
        const auto root = pool.add_array();
        for (const uint32_t idx : source_slides) {
            (void)pool.add_integer(root, idx);
        }
        if (!pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto slides_tree = pool.view();
        auto req = init_request<openxml_cmd_deck_import_slide_t>();
        req.source_data = *slice;
        set_present(req.present_bits, 0);
        req.source_slides = &slides_tree;
        set_present(req.present_bits, 2);
        if (insert_index) { req.insert_index = *insert_index; set_present(req.present_bits, 4); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, req, cancel);
    }

    [[nodiscard]] auto add_chart(std::string_view slide_locator, const openxml_bounds_t& bounds,
                                 const DeckChartOptions& opts, const CancelToken* cancel = nullptr)
        -> Result<openxml_edit_receipt_t> {
        if (!valid_units(bounds) || opts.chart_type.empty() || opts.categories.empty() || opts.series.empty()) {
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

        auto req = init_request<openxml_cmd_deck_add_chart_t>();
        req.slide_locator = to_str(slide_locator);
        req.bounds = &bounds;
        req.chart_type = to_str(opts.chart_type);
        req.categories = *cat_slice;
        req.series = &series_tree;
        if (!opts.title.empty()) { req.title = to_str(opts.title); set_present(req.present_bits, 0); }

        NodePoolBuilder legend_pool;
        openxml_value_tree_t legend_tree{};
        if (!opts.legend.empty()) {
            (void)legend_pool.add_text(NodePoolBuilder::kNoParent, opts.legend);
            if (!legend_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            legend_tree = legend_pool.view();
            req.legend = &legend_tree;
            set_present(req.present_bits, 1);
        }
        NodePoolBuilder dl_pool;
        openxml_value_tree_t dl_tree{};
        if (opts.data_labels) {
            const auto dl_root = dl_pool.add_object();
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_value, "show_value");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_category_name, "show_category_name");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_series_name, "show_series_name");
            (void)dl_pool.add_bool(dl_root, opts.data_labels->show_percent, "show_percent");
            if (!dl_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            dl_tree = dl_pool.view();
            req.data_labels = &dl_tree;
            set_present(req.present_bits, 2);
        }
        NodePoolBuilder val_ax_pool;
        openxml_value_tree_t val_ax_tree{};
        if (opts.value_axis) {
            if (!detail::build_deck_chart_axis(*opts.value_axis, val_ax_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            val_ax_tree = val_ax_pool.view();
            req.value_axis = &val_ax_tree;
            set_present(req.present_bits, 3);
        }
        NodePoolBuilder cat_ax_pool;
        openxml_value_tree_t cat_ax_tree{};
        if (opts.category_axis) {
            if (!detail::build_deck_chart_axis(*opts.category_axis, cat_ax_pool)) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            cat_ax_tree = cat_ax_pool.view();
            req.category_axis = &cat_ax_tree;
            set_present(req.present_bits, 4);
        }
        if (opts.title_overlay) {
            req.title_overlay = tribool_u8(*opts.title_overlay);
            set_present(req.present_bits, 5);
        }
        return detail::exec_edit(target_, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART, req, cancel);
    }

    [[nodiscard]] auto insert_table_columns(std::string_view shape_locator, uint32_t index_col0, uint32_t count = 1,
                                            std::span<const std::string_view> values = {},
                                            std::optional<int64_t> width_emu = std::nullopt,
                                            std::string_view slide_locator = {},
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (width_emu && (*width_emu <= 0 || *width_emu > INT32_MAX)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        auto req = init_request<openxml_cmd_deck_insert_table_columns_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        if (width_emu) { req.width_emu = *width_emu; set_present(req.present_bits, 1); }
        NodePoolBuilder vals_pool;
        openxml_value_tree_t vals_tree{};
        if (!values.empty()) {
            vals_pool = NodePoolBuilder::from_strings(values);
            if (!vals_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            vals_tree = vals_pool.view();
            req.values = &vals_tree;
            set_present(req.present_bits, 2);
        }
        req.index_col0 = index_col0;
        set_present(req.present_bits, 3);
        req.count = count;
        set_present(req.present_bits, 4);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto delete_table_columns(std::string_view shape_locator, uint32_t index_col0, uint32_t count = 1,
                                            std::string_view slide_locator = {},
                                            const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        auto req = init_request<openxml_cmd_deck_delete_table_columns_t>();
        req.shape_locator = to_str(shape_locator);
        if (!slide_locator.empty()) { req.slide_locator = to_str(slide_locator); set_present(req.present_bits, 0); }
        req.index_col0 = index_col0;
        set_present(req.present_bits, 1);
        req.count = count;
        set_present(req.present_bits, 2);
        return detail::exec_edit(target_, OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS, req, cancel);
    }

    [[nodiscard]] auto set_list_style(std::string_view shape_locator, const DeckListStyleOptions& opts,
                                      const CancelToken* cancel = nullptr) -> Result<openxml_edit_receipt_t> {
        if (opts.size_pct && (!std::isfinite(*opts.size_pct) || *opts.size_pct <= 0.0)) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        NodePoolBuilder bullet_pool;
        const auto root = bullet_pool.add_object();
        if (!opts.kind.empty()) (void)bullet_pool.add_text(root, opts.kind, "kind");
        if (!opts.bullet_char.empty()) (void)bullet_pool.add_text(root, opts.bullet_char, "char");
        if (!opts.scheme.empty()) (void)bullet_pool.add_text(root, opts.scheme, "scheme");
        if (!opts.font.empty()) (void)bullet_pool.add_text(root, opts.font, "font");
        if (!opts.color.empty()) (void)bullet_pool.add_text(root, opts.color, "color");
        if (opts.start_at) (void)bullet_pool.add_integer(root, *opts.start_at, "start_at");
        if (opts.size_pct) (void)bullet_pool.add_number(root, *opts.size_pct, "size_pct");
        if (!bullet_pool.ok()) {
            return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
        }
        const auto bullet_tree = bullet_pool.view();

        auto req = init_request<openxml_cmd_deck_set_list_style_t>();
        req.shape_locator = to_str(shape_locator);
        req.bullet = &bullet_tree;
        NodePoolBuilder pidx_pool;
        openxml_value_tree_t pidx_tree{};
        if (!opts.paragraph_indices.empty()) {
            const auto arr = pidx_pool.add_array();
            for (const uint32_t idx : opts.paragraph_indices) {
                (void)pidx_pool.add_integer(arr, idx);
            }
            if (!pidx_pool.ok()) {
                return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
            }
            pidx_tree = pidx_pool.view();
            req.paragraph_indices = &pidx_tree;
            set_present(req.present_bits, 0);
        }
        if (opts.margin_left_emu) { req.margin_left_emu = *opts.margin_left_emu; set_present(req.present_bits, 1); }
        if (opts.first_line_indent_emu) {
            req.first_line_indent_emu = *opts.first_line_indent_emu;
            set_present(req.present_bits, 2);
        }
        if (opts.level) { req.level = *opts.level; set_present(req.present_bits, 3); }
        return detail::exec_edit(target_, OPENXML_OP_DECK_TEXT_SET_LIST_STYLE, req, cancel);
    }

private:
    static auto valid_units(const openxml_bounds_t& bounds) noexcept -> bool {
        return bounds.left_emu != INT64_MIN && bounds.top_emu != INT64_MIN &&
               bounds.width_emu != INT64_MIN && bounds.height_emu != INT64_MIN;
    }

    detail::ExecTarget target_;
};

/// @brief Bounded-memory O(1) streaming PresentationML (.pptx) slide reader.
class SlideReader {
public:
    SlideReader() noexcept = default;
    explicit SlideReader(openxml_slide_reader_t* raw, detail::EnvRef env_anchor = {}) noexcept
        : env_anchor_(std::move(env_anchor)), ptr_(raw) {}
    SlideReader(const SlideReader&) = delete;
    auto operator=(const SlideReader&) -> SlideReader& = delete;

    SlideReader(SlideReader&& other) noexcept
        : env_anchor_(std::move(other.env_anchor_)), ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(SlideReader&& other) noexcept -> SlideReader& {
        if (this != &other) {
            reset();
            env_anchor_ = std::move(other.env_anchor_);
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~SlideReader() { reset(); }

    void reset(openxml_slide_reader_t* raw = nullptr, detail::EnvRef env_anchor = {}) noexcept {
        if (ptr_) {
            openxml_slide_reader_release(ptr_);
        }
        ptr_ = raw;
        env_anchor_ = raw ? std::move(env_anchor) : detail::EnvRef{};
    }

    [[nodiscard]] static auto open(const Env& env, std::string_view utf8_path,
                                   const openxml_slide_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<SlideReader> {
        const auto p = to_str(utf8_path);
        openxml_slide_reader_t* raw = nullptr;
        const auto rc = openxml_slide_reader_open(env.get(), &p, options,
                                                  cancel ? cancel->get() : nullptr, &raw);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return SlideReader(raw, env.anchor());
    }

    template <typename Path>
        requires detail::PathArgument<Path>
    [[nodiscard]] static auto open(const Env& env, const Path& path,
                                   const openxml_slide_reader_options_t* options = nullptr,
                                   const CancelToken* cancel = nullptr) -> Result<SlideReader> {
        return open(env, std::string_view(detail::path_to_utf8(path)), options, cancel);
    }

    [[nodiscard]] auto next(const CancelToken* cancel = nullptr) -> Result<std::pair<uint32_t, openxml_slide_stream_page_t>> {
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        const auto rc = openxml_slide_reader_next(ptr_, &step, &page, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return std::make_pair(step, page);
    }

    /// @brief Convenience streaming step returning std::nullopt on EOF.
    /// String and slice data are borrowed until the next read or reader release.
    [[nodiscard]] auto read_next(const CancelToken* cancel = nullptr)
        -> Result<std::optional<openxml_slide_stream_page_t>> {
        auto step = next(cancel);
        if (!step) return std::unexpected(step.error());
        if (openxml_stream_is_slide_eof(OPENXML_OK, step->first)) {
            return std::optional<openxml_slide_stream_page_t>{std::nullopt};
        }
        return std::optional<openxml_slide_stream_page_t>{step->second};
    }

    [[nodiscard]] auto skip(uint32_t count, const CancelToken* cancel = nullptr) -> Result<uint32_t> {
        uint32_t skipped = 0;
        const auto rc = openxml_slide_reader_skip(ptr_, count, &skipped, cancel ? cancel->get() : nullptr);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return skipped;
    }

    [[nodiscard]] auto stats() const -> Result<openxml_slide_reader_stats_t> {
        openxml_slide_reader_stats_t stats{};
        openxml_slide_reader_stats_init(&stats);
        const auto rc = openxml_slide_reader_stats(ptr_, &stats);
        if (rc != OPENXML_OK) return std::unexpected(Error::from_code(rc));
        return stats;
    }

private:
    detail::EnvRef env_anchor_;
    openxml_slide_reader_t* ptr_ = nullptr;
};

inline auto Document::deck(Transaction* tx) -> DeckFacade {
    return DeckFacade(ptr_, tx ? tx->get() : nullptr);
}

inline auto Transaction::deck() -> DeckFacade {
    return DeckFacade(doc_, tx_);
}

inline auto LiveSession::deck(const HostFence& fence) -> DeckFacade {
    return DeckFacade(detail::ExecTarget::for_session(ptr_, fence));
}

} // namespace openxml::fluent
