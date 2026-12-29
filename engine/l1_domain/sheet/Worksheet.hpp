#pragma once

#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include <algorithm>
#include <charconv>

namespace ox {
struct PackageRoot;
class Writer;
}
namespace ox::sheet {
constexpr unsigned max_rows = 1048576, max_cols = 16384;
constexpr auto invalid = std::unexpected(InternalError::InvalidArgument);
constexpr auto malformed = std::unexpected(InternalError::InvalidXml);
constexpr auto budget = std::unexpected(InternalError::BudgetExceeded);
constexpr auto stale = std::unexpected(InternalError::Stale);
constexpr auto cancelled = std::unexpected(InternalError::Cancelled);
constexpr Text errors[] = {"", "#NULL!", "#DIV/0!", "#VALUE!", "#REF!", "#NAME?", "#NUM!", "#N/A"};

// Keep sorting interruptible without allocating an untracked scratch buffer.
template<class T, class Less>
auto sort_index(Vec<T>& values, Less less, Cancel cancel) noexcept -> Expected<void> {
    std::size_t sorted = 1;
    while (sorted < values.size() && !less(values[sorted], values[sorted - 1])) {
        if (cancel.requested()) return cancelled;
        ++sorted;
    }
    if (sorted >= values.size()) return {};
    for (std::size_t n = 2; n <= values.size(); ++n) {
        if (cancel.requested()) return cancelled;
        std::push_heap(values.data(), values.data() + n, less);
    }
    for (std::size_t n = values.size(); n > 1; --n) {
        if (cancel.requested()) return cancelled;
        std::pop_heap(values.data(), values.data() + n, less);
    }
    return {};
}

inline bool fits(CellRange b) noexcept {
    return b.rows && b.cols && b.rows <= max_rows && b.cols <= max_cols &&
           b.row <= max_rows - b.rows && b.col <= max_cols - b.cols;
}
inline bool number(Text t, unsigned& value) noexcept {
    if (t.empty()) return false;
    auto [p, ec] = std::from_chars(t.data(), t.data() + t.size(), value);
    return ec == std::errc{} && p == t.data() + t.size();
}
bool address(Text, unsigned& row, unsigned& col) noexcept;
bool parse_range(Text, CellRange&) noexcept;
auto check_formula_group(Text type, Text ref, std::span<const CellRange> targets) noexcept -> Expected<void>;
auto keep(SlabArena&, Text) noexcept -> Expected<Text>;
auto read_sheet_string(opc::XmlPull&, unsigned depth, String&) noexcept -> Expected<void>;

// All offsets refer to the unmodified XML. Only rows and cells intersecting
// the request are indexed, even for a sparse range ending at XFD1048576.
struct Slot {
    unsigned col, style;
    Text xml;
};
struct SlotAttributes {
    bool styled, shared;
};
struct Row {
    unsigned index;
    Text start;
    std::size_t first, count, insert;
};
struct RequestedCell {
    unsigned row, col;
    uint32_t slot;
};
struct Worksheet {
    const Document& doc;
    String snapshot;
    SlabArena arena;
    Blob part;
    Text xml, uri, name, sst_uri, styles_uri, data, prefix, dimension;
    Text numeric_value{}; // existing, simple <c><v>number</v></c> in a 1x1 write
    CellRange extent{};
    Vec<Row> rows;
    Vec<Slot> slots;
    Vec<Text> shared;
    // A batch reader can supply a decoded table that outlives all its range data.
    const Vec<Text>* batch_shared{};
    std::size_t insert{};
    unsigned next_row{};
    bool cached_values{};
    bool require_cached_formula_values{};
    explicit Worksheet(const Document& d) noexcept
        : doc(d), snapshot(d.env.memory, Budget::staging), arena(d.env.memory, Budget::staging),
          rows(d.env.memory, Budget::staging), slots(d.env.memory, Budget::staging),
          shared(d.env.memory, Budget::staging) {}
    auto open(Text locator) noexcept -> Expected<void>;
    auto scan(CellRange, RangeData* = nullptr, Vec<SlotAttributes>* attributes = nullptr,
              std::span<const RequestedCell> requested = {}) noexcept -> Expected<void>;
    auto check_formula_groups(CellRange) const noexcept -> Expected<void>;
    auto check_formula_groups(std::span<const CellRange>) const noexcept -> Expected<void>;
    auto load_merges(Vec<CellRange>& out, CellRange window = {0, 0, max_rows, max_cols}) const noexcept -> Expected<void>;
    static bool is_merged_slave(std::span<const CellRange> merges, unsigned row, unsigned col) noexcept;
    auto check_merged_cell(unsigned row, unsigned col) const noexcept -> Expected<void>;
    auto formats() const noexcept -> Expected<unsigned>;
    auto offset(Text tag) const noexcept -> std::size_t { return tag.data() - xml.data(); }
private:
    auto load_shared(SlabArena&) noexcept -> Expected<void>;
    auto read_cell(opc::XmlPull&, const opc::Event&, RangeData&, Cell&) noexcept -> Expected<void>;
};

struct GridReplacement {
    CellRange previous, current;
    std::span<const Cell> cells;
    std::span<const uint32_t> shared_ids;
};
struct SheetEdit {
    Text uri, name, xml;
    std::span<const CellRange> ranges;
};
auto replace_grids(Worksheet&, std::span<const GridReplacement>, Vec<CellRange>& edited,
                   Writer& out, uint64_t& removed_shared) noexcept -> Expected<void>;
auto write_worksheet_batch(Document&, std::span<const SheetEdit>, Cancel) noexcept -> Expected<void>;

auto build_standalone_styles_xml(Environment& env, std::span<const SheetStyleSpec> styles,
                                 Vec<uint32_t>& out_xf_ids, String& out_xml) noexcept -> Expected<void>;
auto build_merged_styles_xml(Environment& env, Text dst_styles_xml, Text src_styles_xml,
                             Vec<uint32_t>& out_xf_map, bool& dst_changed,
                             String& out_styles_xml, Cancel cancel) noexcept -> Expected<void>;
auto install_styles_xml(Document& doc, PackageRoot* parts, HybridTxEngine* writer, Text styles_uri,
                        Text styles_xml, Cancel cancel) noexcept -> Expected<void>;
auto resolve_sheet_name_by_uri(const Document& doc, Text ws_uri, String& out_name,
                               uint32_t& out_index, Cancel cancel) noexcept -> Expected<bool>;
auto invalidate_workbook_formula_caches(Document& doc, HybridTxEngine* writer, Text edited_uri,
                                        Text edited_sheet, std::span<const CellRange> edited_ranges,
                                        Cancel cancel, Text pending = {}, Writer* result = nullptr) noexcept
    -> Expected<void>;
auto invalidate_replaced_sheet(Document&, Text uri, Text previous, Text pending, Writer& result, Cancel) noexcept
    -> Expected<void>;
auto invalidate_all_formula_caches(Document&, Cancel) noexcept -> Expected<void>;
auto invalidate_shared_string_caches(Document&, Cancel) noexcept -> Expected<void>;
} // namespace ox::sheet
