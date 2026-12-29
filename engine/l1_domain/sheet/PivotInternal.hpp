#pragma once

/**
 * @file PivotInternal.hpp
 * @brief Private pivot source, cache, report layout and parsed field contracts.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../tx/SheetPools.hpp"
#include "../XmlWriter.hpp"

namespace ox::sheet::pivot {

using Kind = opc::Event::Kind;

inline constexpr Text kMainNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
inline constexpr Text kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
inline constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";
inline constexpr Text kPivotTableRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotTable";
inline constexpr Text kPivotCacheDefRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotCacheDefinition";
inline constexpr Text kPivotCacheRecRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotCacheRecords";
inline constexpr Text kTableRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/table";
inline constexpr Text kWorksheetRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet";
inline constexpr Text kPivotTableCT = "application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml";
inline constexpr Text kPivotCacheDefCT = "application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml";
inline constexpr Text kPivotCacheRecCT = "application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml";
inline constexpr Text kRelsCT = "application/vnd.openxmlformats-package.relationships+xml";

inline constexpr unsigned kCellBlank = 0;
inline constexpr unsigned kCellNumber = 1;
inline constexpr unsigned kCellText = 2;
inline constexpr unsigned kCellBool = 3;
inline constexpr unsigned kCellError = 5;

enum class AggFn : uint8_t {
    Sum = 0,
    Count,
    Average,
    Min,
    Max,
    Product,
    CountNums,
    StdDev,
    StdDevp,
    Var,
    Varp,
};

bool eq_ascii_ci(Text a, Text b) noexcept;
bool parse_agg_fn(Text s, AggFn& out) noexcept;

// Keys borrow stable arena storage. A hash match is only a candidate: distinct
// strings with the same hash must retain distinct indices.
class TextIndex {
public:
    struct Entry { Text key; uint32_t index; };
private:
    HashMap<uint64_t, Entry> entries;
    const bool fold;

    auto locate(Text key, uint64_t& hash) const noexcept -> const Entry* {
        if (fold) {
            hash = 14695981039346656037ULL;
            for (unsigned char c : key) {
                if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
                hash = (hash ^ c) * 1099511628211ULL;
            }
        } else {
            hash = fast_hash_text(key);
        }
        while (const auto* entry = entries.find(hash)) {
            if (fold ? eq_ascii_ci(entry->key, key) : entry->key == key) return entry;
            ++hash;
        }
        return nullptr;
    }
public:
    explicit TextIndex(Environment& env, bool case_insensitive = false) noexcept
        : entries(env.memory, Budget::staging), fold(case_insensitive) {}

    bool find(Text key, uint32_t& index) const noexcept {
        uint64_t hash;
        const auto* entry = locate(key, hash);
        if (!entry) return false;
        index = entry->index;
        return true;
    }

    auto intern(Text key, uint32_t index, SlabArena* copy_on_miss = nullptr) noexcept -> Expected<Entry> {
        uint64_t hash;
        if (const auto* entry = locate(key, hash)) return *entry;
        if (copy_on_miss) {
            auto saved = keep(*copy_on_miss, key);
            if (!saved) return std::unexpected(saved.error());
            key = *saved;
        }
        if (auto r = entries.insert(hash, {key, index}); !r) return std::unexpected(r.error());
        return Entry{key, index};
    }
};

struct SheetEntry {
    Text name;
    Text rid;
    Text uri;
};

struct SharedItem {
    unsigned kind{kCellBlank};
    double number{};
    bool boolean{};
    Text text;
};

struct CacheFieldBuild {
    Text name;
    bool use_shared_items{};
    bool has_number{};
    bool has_string{};
    bool has_blank{};
    bool has_bool{};
    bool has_error{};
    bool all_integer{true};
    double min_num{};
    double max_num{};
    bool min_max_init{};
    Vec<SharedItem> shared_items;
    Vec<uint32_t> record_indices; // Index into shared_items when use_shared_items is true.

    CacheFieldBuild(Environment& env, Text n) noexcept
        : name(n), shared_items(env.memory, Budget::staging),
          record_indices(env.memory, Budget::staging) {}
};

struct PivotValueDef {
    uint32_t field_idx{};
    AggFn fn{AggFn::Sum};
    Text name;
};

struct PivotPlan {
    Text name;
    Text dest_sheet_name;
    Text dest_sheet_uri;
    Text source_sheet_name;
    Text source_sheet_uri;
    CellRange source_range{};
    CellRange target_cell{};
    CellRange location{};
    Text style;
    bool row_grand_totals{true};
    bool col_grand_totals{true};
    uint32_t record_count{};
    uint32_t header_rows{1};
    uint32_t grid_rows{};
    uint32_t grid_cols{};
    SlabArena strings;
    Vec<Text> headers;
    TextIndex header_ids;
    Vec<uint32_t> row_fields;
    Vec<uint32_t> col_fields;
    Vec<uint32_t> page_fields;
    Vec<PivotValueDef> values;
    Vec<CacheFieldBuild> cache_fields;
    std::span<const Cell> source_records; // record_count * headers.size()
    Vec<uint32_t> row_key_tuples; // row_key_count * row_fields.size() (sharedItem indices)
    uint32_t row_key_count{};
    Vec<uint32_t> col_key_tuples; // col_key_count * col_fields.size() (sharedItem indices)
    uint32_t col_key_count{};
    Vec<Cell> grid; // grid_rows * grid_cols

    explicit PivotPlan(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          headers(env.memory, Budget::staging), header_ids(env, true),
          row_fields(env.memory, Budget::staging),
          col_fields(env.memory, Budget::staging),
          page_fields(env.memory, Budget::staging),
          values(env.memory, Budget::staging),
          cache_fields(env.memory, Budget::staging),
          row_key_tuples(env.memory, Budget::staging),
          col_key_tuples(env.memory, Budget::staging),
          grid(env.memory, Budget::staging) {}
};

struct ParsedPivotDef {
    Blob table_xml, cache_xml;
    Text records_rid;
    Text uri;
    Text cache_def_uri;
    Text cache_rec_uri;
    Text name;
    uint32_t cache_id{};
    Text location;
    CellRange location_range{};
    uint32_t first_header_row{1};
    uint32_t first_data_row{1};
    uint32_t first_data_col{1};
    Text style;
    bool row_grand_totals{true};
    bool col_grand_totals{true};
    Text source_type;
    Text source_sheet;
    Text source_range;
    uint32_t record_count{};
    SlabArena& strings;
    Vec<int32_t> row_field_idxs;
    Vec<int32_t> col_field_idxs;
    Vec<int32_t> page_field_idxs;
    Vec<SheetPivotValueInfo> data_fields;
    Vec<SheetPivotCacheFieldInfo> cache_fields;

    ParsedPivotDef(Environment& env, SlabArena& storage) noexcept
        : strings(storage),
          row_field_idxs(env.memory, Budget::staging),
          col_field_idxs(env.memory, Budget::staging),
          page_field_idxs(env.memory, Budget::staging),
          data_fields(env.memory, Budget::staging),
          cache_fields(env.memory, Budget::staging) {}

    auto parse_table(const Document& doc, Text pt_uri, Text filter, Cancel cancel) noexcept -> Expected<void>;

    auto parse_cache_def(const Document& doc, Cancel cancel) noexcept -> Expected<void>;
};

void write_range_ref(Writer& w, const CellRange& r) noexcept;
void write_double(Writer& w, double v) noexcept;
auto rels_uri_for(Environment& env, SlabArena& strings, Text part_uri) noexcept -> Expected<Text>;
auto resolve_rel_target(Environment& env, SlabArena& strings, Text base_uri, Text target) noexcept -> Expected<Text>;
auto replace_or_add_part(Document& doc, PackageRoot* parts, Text uri, Text mime_type, Text xml) noexcept -> Expected<void>;
auto list_workbook_sheets(const Document& doc, SlabArena& strings, Vec<SheetEntry>& out,
                          Cancel cancel, Text* sst_uri = nullptr) noexcept -> Expected<void>;
auto select_sheet(std::span<const SheetEntry> sheets, Text locator, SheetEntry& out) noexcept -> Expected<void>;
auto parse_cell_value_text(Environment& env, SlabArena& strings, const Cell& c) noexcept -> Expected<Text>;
bool contains_u32(const Vec<uint32_t>& v, uint32_t x) noexcept;
auto build_pivot_cache(const Document& doc, PivotPlan& plan, const RangeData& src_data,
                       std::span<const uint8_t> shared = {}) noexcept -> Expected<void>;
auto build_pivot_grid(const Document& doc, PivotPlan& plan) noexcept -> Expected<void>;
auto serialize_cache_records(Environment& env, const PivotPlan& plan, String& out) noexcept -> Expected<void>;
auto serialize_cache_definition(Environment& env, const PivotPlan& plan, Text rec_rid,
                                String& out) noexcept -> Expected<void>;
auto serialize_pivot_table_def(Environment& env, const PivotPlan& plan, uint32_t cache_id,
                               String& out) noexcept -> Expected<void>;
auto load_source_headers_and_data(const Document& doc, PivotPlan& plan, Text src_sheet_opt,
                                  Text src_range_input, RangeData& out_data,
                                  std::span<const SheetEntry> sheets = {}, const Vec<Text>* batch_shared = nullptr) noexcept -> Expected<void>;

} // namespace ox::sheet::pivot
