/**
 * @file PivotGrid.cpp
 * @brief Build pivot caches, aggregate cells and serialize report definitions.
 */

#include "PivotInternal.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox::sheet::pivot {

Text agg_xml_name(AggFn fn) noexcept {
    switch (fn) {
    case AggFn::Sum: return "sum";
    case AggFn::Count: return "count";
    case AggFn::Average: return "average";
    case AggFn::Min: return "min";
    case AggFn::Max: return "max";
    case AggFn::Product: return "product";
    case AggFn::CountNums: return "countNums";
    case AggFn::StdDev: return "stdDev";
    case AggFn::StdDevp: return "stdDevp";
    case AggFn::Var: return "var";
    case AggFn::Varp: return "varp";
    }
    return "sum";
}

bool ranges_overlap(const CellRange& a, const CellRange& b) noexcept {
    return a.row < b.row + b.rows && b.row < a.row + a.rows &&
           a.col < b.col + b.cols && b.col < a.col + a.cols;
}

void write_col_letters(Writer& w, uint32_t col0) noexcept {
    char buf[8];
    int n = 0;
    uint32_t c = col0 + 1;
    while (c > 0 && n < 8) {
        --c;
        buf[n++] = static_cast<char>('A' + (c % 26));
        c /= 26;
    }
    for (int i = n - 1; i >= 0; --i) w << Text(&buf[i], 1);
}

void write_cell_ref(Writer& w, uint32_t row0, uint32_t col0) noexcept {
    write_col_letters(w, col0);
    w << (row0 + 1);
}

void write_range_ref(Writer& w, const CellRange& r) noexcept {
    write_cell_ref(w, r.row, r.col);
    if (r.rows > 1 || r.cols > 1) {
        w << ":";
        write_cell_ref(w, r.row + r.rows - 1, r.col + r.cols - 1);
    }
}

void write_double(Writer& w, double v) noexcept {
    if (!std::isfinite(v)) {
        w << "0";
        return;
    }
    if (v == 0.0) {
        w << "0";
        return;
    }
    char buf[64];
    int n = std::snprintf(buf, sizeof(buf), "%.15g", v);
    if (n > 0 && static_cast<std::size_t>(n) < sizeof(buf)) {
        w << Text(buf, static_cast<std::size_t>(n));
    } else {
        w << "0";
    }
}

auto parse_cell_value_text(Environment& env, SlabArena& strings, const Cell& c) noexcept -> Expected<Text> {
    if (c.kind == kCellText || c.kind == kCellError) return keep(strings, c.text);
    if (c.kind == kCellBool) return keep(strings, c.boolean ? "TRUE" : "FALSE");
    if (c.kind == kCellNumber) {
        Writer w(env);
        write_double(w, c.number);
        if (!w.good()) return budget;
        return keep(strings, w.text());
    }
    return Text{};
}

bool shared_item_equal(const SharedItem& a, const Cell& c) noexcept {
    if (a.kind != c.kind) return false;
    switch (a.kind) {
    case kCellBlank: return true;
    case kCellNumber: return a.number == c.number;
    case kCellBool: return a.boolean == (c.boolean != 0);
    case kCellText:
    case kCellError: return a.text == c.text;
    default: return false;
    }
}

struct AggState {
    uint64_t count_all{};
    uint64_t count_num{};
    double sum{};
    double sum_sq{};
    double product{1.0};
    double min_val{};
    double max_val{};
    bool has_minmax{};

    void add(const Cell& c) noexcept {
        if (c.kind == kCellBlank) return;
        ++count_all;
        if (c.kind == kCellNumber && std::isfinite(c.number)) {
            const double v = c.number;
            ++count_num;
            sum += v;
            sum_sq += v * v;
            product *= v;
            if (!has_minmax) {
                min_val = max_val = v;
                has_minmax = true;
            } else {
                if (v < min_val) min_val = v;
                if (v > max_val) max_val = v;
            }
        }
    }

    Cell result(AggFn fn) const noexcept {
        Cell out{};
        switch (fn) {
        case AggFn::Sum:
            if (count_num == 0) { out.kind = kCellBlank; return out; }
            out.kind = kCellNumber; out.number = sum; return out;
        case AggFn::Count:
            out.kind = kCellNumber; out.number = static_cast<double>(count_all); return out;
        case AggFn::CountNums:
            out.kind = kCellNumber; out.number = static_cast<double>(count_num); return out;
        case AggFn::Average:
            if (count_num == 0) { out.kind = kCellBlank; return out; }
            out.kind = kCellNumber; out.number = sum / static_cast<double>(count_num); return out;
        case AggFn::Min:
            if (!has_minmax) { out.kind = kCellBlank; return out; }
            out.kind = kCellNumber; out.number = min_val; return out;
        case AggFn::Max:
            if (!has_minmax) { out.kind = kCellBlank; return out; }
            out.kind = kCellNumber; out.number = max_val; return out;
        case AggFn::Product:
            if (count_num == 0) { out.kind = kCellBlank; return out; }
            out.kind = kCellNumber; out.number = product; return out;
        case AggFn::Var:
            if (count_num < 2) { out.kind = kCellBlank; return out; }
            {
                const double mean = sum / static_cast<double>(count_num);
                const double var = std::max(0.0, (sum_sq - static_cast<double>(count_num) * mean * mean) /
                                                 static_cast<double>(count_num - 1));
                out.kind = kCellNumber; out.number = var; return out;
            }
        case AggFn::Varp:
            if (count_num == 0) { out.kind = kCellBlank; return out; }
            {
                const double mean = sum / static_cast<double>(count_num);
                const double var = std::max(0.0, (sum_sq / static_cast<double>(count_num)) - mean * mean);
                out.kind = kCellNumber; out.number = var; return out;
            }
        case AggFn::StdDev:
            if (count_num < 2) { out.kind = kCellBlank; return out; }
            {
                const double mean = sum / static_cast<double>(count_num);
                const double var = std::max(0.0, (sum_sq - static_cast<double>(count_num) * mean * mean) /
                                                 static_cast<double>(count_num - 1));
                out.kind = kCellNumber; out.number = std::sqrt(var); return out;
            }
        case AggFn::StdDevp:
            if (count_num == 0) { out.kind = kCellBlank; return out; }
            {
                const double mean = sum / static_cast<double>(count_num);
                const double var = std::max(0.0, (sum_sq / static_cast<double>(count_num)) - mean * mean);
                out.kind = kCellNumber; out.number = std::sqrt(var); return out;
            }
        }
        out.kind = kCellBlank;
        return out;
    }
};

bool contains_u32(const Vec<uint32_t>& v, uint32_t x) noexcept {
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i] == x) return true;
    }
    return false;
}

int compare_tuple(const Vec<CacheFieldBuild>& fields, const Vec<uint32_t>& field_idxs,
                  const uint32_t* a, const uint32_t* b, Environment& env, SlabArena& tmp) noexcept {
    for (std::size_t k = 0; k < field_idxs.size(); ++k) {
        if (a[k] == b[k]) continue;
        const auto& si = fields[field_idxs[k]].shared_items;
        const auto& ia = si[a[k]];
        const auto& ib = si[b[k]];
        if (ia.kind == kCellBlank && ib.kind != kCellBlank) return 1;
        if (ib.kind == kCellBlank && ia.kind != kCellBlank) return -1;
        if (ia.kind == kCellText && ib.kind == kCellText) {
            if (ia.text != ib.text) return ia.text < ib.text ? -1 : 1;
            continue;
        }
        if (ia.kind == kCellNumber && ib.kind == kCellNumber) {
            return ia.number < ib.number ? -1 : 1;
        }
        Cell ca{}; ca.kind = ia.kind; ca.number = ia.number; ca.boolean = ia.boolean ? 1 : 0; ca.text = ia.text;
        Cell cb{}; cb.kind = ib.kind; cb.number = ib.number; cb.boolean = ib.boolean ? 1 : 0; cb.text = ib.text;
        auto ta = parse_cell_value_text(env, tmp, ca);
        auto tb = parse_cell_value_text(env, tmp, cb);
        if (!ta || !tb) return a[k] < b[k] ? -1 : 1;
        if (*ta < *tb) return -1;
        if (*ta > *tb) return 1;
    }
    return 0;
}

auto item_display_text(Environment& env, SlabArena& strings, const SharedItem& si) noexcept -> Expected<Text> {
    if (si.kind == kCellBlank) return keep(strings, "(blank)");
    Cell c{};
    c.kind = si.kind;
    c.number = si.number;
    c.boolean = si.boolean ? 1 : 0;
    c.text = si.text;
    return parse_cell_value_text(env, strings, c);
}

// One cache is shared by all its reports. Each field needs just one temporary
// index, and records can borrow the read-only source matrix until serialization.
auto build_pivot_cache(const Document& doc, PivotPlan& plan, const RangeData& src_data,
                       std::span<const uint8_t> shared) noexcept -> Expected<void> {
    const uint32_t ncols = plan.source_range.cols;
    const uint32_t nrows = plan.source_range.rows - 1;
    if (src_data.cells.size() != uint64_t(nrows + 1) * ncols) return malformed;
    plan.record_count = nrows;
    plan.source_records = {src_data.cells.data() + ncols, src_data.cells.size() - ncols};
    if (!plan.cache_fields.reserve(ncols)) return budget;
    for (uint32_t c = 0; c < ncols; ++c) {
        CacheFieldBuild fb(doc.env, plan.headers[c]);
        fb.use_shared_items = shared.empty() ? (contains_u32(plan.row_fields, c) ||
            contains_u32(plan.col_fields, c) || contains_u32(plan.page_fields, c)) : shared[c] != 0;
        HashMap<uint64_t, uint32_t> ids(doc.env.memory, Budget::staging);
        if (fb.use_shared_items && !fb.record_indices.reserve(nrows)) return budget;
        for (uint32_t r = 0; r < nrows; ++r) {
            if ((r & 255u) == 0 && doc.cancel.requested()) return cancelled;
            const Cell& cell = plan.source_records[std::size_t(r) * ncols + c];
            if (cell.kind == kCellBlank) fb.has_blank = true;
            else if (cell.kind == kCellNumber) {
                fb.has_number = true;
                if (std::floor(cell.number) != cell.number) fb.all_integer = false;
                if (!fb.min_max_init) { fb.min_num = fb.max_num = cell.number; fb.min_max_init = true; }
                else {
                    if (cell.number < fb.min_num) fb.min_num = cell.number;
                    if (cell.number > fb.max_num) fb.max_num = cell.number;
                }
            } else if (cell.kind == kCellBool) fb.has_bool = true;
            else if (cell.kind == kCellError) fb.has_error = true;
            else fb.has_string = true;

            if (!fb.use_shared_items) continue;
            uint64_t hash = uint64_t(cell.kind) << 60;
            if (cell.kind == kCellNumber && cell.number != 0) hash ^= std::bit_cast<uint64_t>(cell.number);
            else if (cell.kind == kCellBool) hash ^= cell.boolean;
            else if (!cell.text.empty()) hash ^= fast_hash_text(cell.text);
            const uint32_t* found = nullptr;
            while ((found = ids.find(hash)) && !shared_item_equal(fb.shared_items[*found], cell)) ++hash;
            const auto id = found ? *found : static_cast<uint32_t>(fb.shared_items.size());
            if (!found) {
                if (!fb.shared_items.push({cell.kind, cell.number, cell.boolean != 0, cell.text})) return budget;
                if (auto r = ids.insert(hash, id); !r) return std::unexpected(r.error());
            }
            if (!fb.record_indices.push(id)) return budget;
        }
        if (!plan.cache_fields.push(std::move(fb))) return budget;
    }
    return {};
}

auto build_pivot_grid(const Document& doc, PivotPlan& plan) noexcept -> Expected<void> {
    const uint32_t ncols = plan.source_range.cols;
    const uint32_t nrows = plan.record_count;
    if (plan.row_fields.size() > max_cols || plan.col_fields.size() > max_cols ||
        !plan.values.size() || plan.values.size() > max_cols) return invalid;
    // Record bucket IDs while interning tuples, then remap once after sorting.
    auto collect_unique_tuples = [&](const Vec<uint32_t>& fields, Vec<uint32_t>& tuples,
                                     uint32_t& count, Vec<uint32_t>& buckets) noexcept -> Expected<void> {
        tuples.clear();
        count = 0;
        const std::size_t d = fields.size();
        auto dest = buckets.append_uninitialized(nrows);
        if (!dest) return std::unexpected(dest.error());
        if (!d) {
            std::fill_n(*dest, nrows, 0u);
            return {};
        }
        HashMap<uint64_t, uint32_t> index(doc.env.memory, Budget::staging);
        Vec<uint32_t> order(doc.env.memory, Budget::staging);
        Vec<uint32_t> key(doc.env.memory, Budget::staging);
        if (!key.reserve(d)) return budget;
        for (uint32_t r = 0; r < nrows; ++r) {
            if (doc.cancel.requested()) return cancelled;
            key.clear();
            uint64_t hash = 14695981039346656037ULL;
            for (std::size_t k = 0; k < d; ++k) {
                const auto id = plan.cache_fields[fields[k]].record_indices[r];
                if (!key.push(id)) return budget;
                hash = (hash ^ id) * 1099511628211ULL;
            }
            const uint32_t* found = nullptr;
            while ((found = index.find(hash)) &&
                   std::memcmp(tuples.data() + std::size_t(*found) * d, key.data(), d * sizeof(uint32_t))) ++hash;
            buckets[r] = found ? *found : count;
            if (!found) {
                if (!tuples.append(key.data(), d) || !order.push(count)) return budget;
                if (auto v = index.insert(hash, count); !v) return std::unexpected(v.error());
                ++count;
            }
        }
        SlabArena cmp_arena(doc.env.memory, Budget::staging);
        std::sort(order.data(), order.data() + order.size(), [&](uint32_t a, uint32_t b) {
            return compare_tuple(plan.cache_fields, fields, tuples.data() + std::size_t(a) * d,
                                 tuples.data() + std::size_t(b) * d, doc.env, cmp_arena) < 0;
        });
        Vec<uint32_t> sorted(doc.env.memory, Budget::staging);
        Vec<uint32_t> ranks(doc.env.memory, Budget::staging);
        if (!sorted.reserve(tuples.size()) || !ranks.append_uninitialized(count)) return budget;
        for (uint32_t i = 0; i < count; ++i) {
            if (!sorted.append(tuples.data() + std::size_t(order[i]) * d, d)) return budget;
            ranks[order[i]] = i;
        }
        for (uint32_t r = 0; r < nrows; ++r) buckets[r] = ranks[buckets[r]];
        tuples = std::move(sorted);
        return {};
    };

    Vec<uint32_t> rec_row_bucket(doc.env.memory, Budget::staging);
    Vec<uint32_t> rec_col_bucket(doc.env.memory, Budget::staging);
    if (auto r = collect_unique_tuples(plan.row_fields, plan.row_key_tuples, plan.row_key_count, rec_row_bucket); !r) return r;
    if (auto r = collect_unique_tuples(plan.col_fields, plan.col_key_tuples, plan.col_key_count, rec_col_bucket); !r) return r;

    const uint32_t rdim = static_cast<uint32_t>(plan.row_fields.size());
    const uint32_t cdim = static_cast<uint32_t>(plan.col_fields.size());
    const uint32_t vdim = static_cast<uint32_t>(plan.values.size());
    const uint32_t eff_row_buckets = rdim > 0 ? std::max(1u, plan.row_key_count) : 1u;
    const uint32_t eff_col_buckets = cdim > 0 ? std::max(1u, plan.col_key_count) : 1u;

    // Reject an oversized cross product before allocating any aggregate arrays.
    const bool show_rgt = plan.row_grand_totals && (cdim > 0);
    const bool show_cgt = plan.col_grand_totals && (rdim > 0);
    const uint32_t label_cols = rdim;
    const uint32_t data_col_groups = eff_col_buckets + (show_rgt ? 1u : 0u);
    if (data_col_groups > (max_cols - label_cols) / vdim) return invalid;
    const uint32_t g_cols = label_cols + data_col_groups * vdim;
    const uint32_t header_rows = (plan.header_rows >= 2 && cdim > 0) ? 2u : 1u;
    const uint32_t g_rows = header_rows + eff_row_buckets + (show_cgt ? 1u : 0u);
    CellRange loc{plan.target_cell.row, plan.target_cell.col, g_rows, g_cols};
    if (!fits(loc)) return invalid;
    if (uint64_t(g_rows) * g_cols > SIZE_MAX / sizeof(Cell)) return budget;
    if (plan.dest_sheet_uri == plan.source_sheet_uri && ranges_overlap(loc, plan.source_range))
        return std::unexpected(InternalError::Conflict);
    plan.location = loc;
    plan.grid_rows = g_rows;
    plan.grid_cols = g_cols;

    // Aggregate states:
    // - cells[rb][cb][v]
    // - row_totals[rb][v]
    // - col_totals[cb][v]
    // - grand_totals[v]
    const std::size_t n_cells = static_cast<std::size_t>(eff_row_buckets) * eff_col_buckets * vdim;
    const std::size_t n_rtot = static_cast<std::size_t>(eff_row_buckets) * vdim;
    const std::size_t n_ctot = static_cast<std::size_t>(eff_col_buckets) * vdim;
    Vec<AggState> agg(doc.env.memory, Budget::staging);
    Vec<AggState> rtot(doc.env.memory, Budget::staging);
    Vec<AggState> ctot(doc.env.memory, Budget::staging);
    Vec<AggState> gtot(doc.env.memory, Budget::staging);
    if (!agg.reserve(n_cells) || !rtot.reserve(n_rtot) || !ctot.reserve(n_ctot) || !gtot.reserve(vdim)) return budget;
    for (std::size_t i = 0; i < n_cells; ++i) { if (!agg.push(AggState{})) return budget; }
    for (std::size_t i = 0; i < n_rtot; ++i) { if (!rtot.push(AggState{})) return budget; }
    for (std::size_t i = 0; i < n_ctot; ++i) { if (!ctot.push(AggState{})) return budget; }
    for (std::size_t i = 0; i < vdim; ++i) { if (!gtot.push(AggState{})) return budget; }

    for (uint32_t r = 0; r < nrows; ++r) {
        const uint32_t rb = rec_row_bucket[r];
        const uint32_t cb = rec_col_bucket[r];
        for (uint32_t v = 0; v < vdim; ++v) {
            const uint32_t fidx = plan.values[v].field_idx;
            const Cell& cell = plan.source_records[static_cast<std::size_t>(r) * ncols + fidx];
            agg[(static_cast<std::size_t>(rb) * eff_col_buckets + cb) * vdim + v].add(cell);
            rtot[static_cast<std::size_t>(rb) * vdim + v].add(cell);
            ctot[static_cast<std::size_t>(cb) * vdim + v].add(cell);
            gtot[v].add(cell);
        }
    }

    // Build materialized summary grid.
    plan.grid.clear();
    if (!plan.grid.reserve(static_cast<std::size_t>(g_rows) * g_cols)) return budget;

    auto make_text = [&](Text t) noexcept -> Expected<Cell> {
        auto k = keep(plan.strings, t);
        if (!k) return std::unexpected(k.error());
        Cell c{};
        c.kind = kCellText;
        c.text = *k;
        return c;
    };

    // Optional 2-row banner header (standard Excel tabular/outline pivot layout).
    if (header_rows == 2 && cdim > 0) {
        for (uint32_t col = 0; col < g_cols; ++col) {
            if (col == 0) {
                Text top_left = (vdim == 1) ? plan.values[0].name : Text("Values");
                auto c = make_text(top_left);
                if (!c || !plan.grid.push(*c)) return budget;
            } else if (col == label_cols) {
                auto c = make_text(plan.headers[plan.col_fields[0]]);
                if (!c || !plan.grid.push(*c)) return budget;
            } else {
                if (!plan.grid.push(Cell{})) return budget;
            }
        }
    }

    // Header row.
    for (uint32_t k = 0; k < rdim; ++k) {
        auto c = make_text(plan.headers[plan.row_fields[k]]);
        if (!c || !plan.grid.push(*c)) return budget;
    }
    auto format_col_tuple = [&](uint32_t ci) noexcept -> Expected<Text> {
        Writer w(doc.env);
        for (uint32_t k = 0; k < cdim; ++k) {
            if (k) w << " / ";
            const uint32_t sidx = plan.col_key_tuples[static_cast<std::size_t>(ci) * cdim + k];
            auto dt = item_display_text(doc.env, plan.strings, plan.cache_fields[plan.col_fields[k]].shared_items[sidx]);
            if (!dt) return std::unexpected(dt.error());
            w << *dt;
        }
        if (!w.good()) return budget;
        return keep(plan.strings, w.text());
    };
    if (cdim > 0) {
        for (uint32_t ci = 0; ci < plan.col_key_count; ++ci) {
            auto ck = format_col_tuple(ci);
            if (!ck) return std::unexpected(ck.error());
            for (uint32_t v = 0; v < vdim; ++v) {
                if (vdim == 1) {
                    auto c = make_text(*ck);
                    if (!c || !plan.grid.push(*c)) return budget;
                } else {
                    Writer w(doc.env);
                    w << *ck << " - " << plan.values[v].name;
                    if (!w.good()) return budget;
                    auto c = make_text(w.text());
                    if (!c || !plan.grid.push(*c)) return budget;
                }
            }
        }
        if (show_rgt) {
            for (uint32_t v = 0; v < vdim; ++v) {
                if (vdim == 1) {
                    auto c = make_text("Grand Total");
                    if (!c || !plan.grid.push(*c)) return budget;
                } else {
                    Writer w(doc.env);
                    w << "Grand Total - " << plan.values[v].name;
                    if (!w.good()) return budget;
                    auto c = make_text(w.text());
                    if (!c || !plan.grid.push(*c)) return budget;
                }
            }
        }
    } else {
        for (uint32_t v = 0; v < vdim; ++v) {
            auto c = make_text(plan.values[v].name);
            if (!c || !plan.grid.push(*c)) return budget;
        }
    }

    // Body rows.
    const uint32_t body_rows = rdim > 0 ? plan.row_key_count : 1u;
    for (uint32_t ri = 0; ri < body_rows; ++ri) {
        for (uint32_t k = 0; k < rdim; ++k) {
            const uint32_t sidx = plan.row_key_tuples[static_cast<std::size_t>(ri) * rdim + k];
            const auto& si = plan.cache_fields[plan.row_fields[k]].shared_items[sidx];
            Cell c{};
            if (si.kind == kCellBlank) {
                auto tk = keep(plan.strings, "(blank)");
                if (!tk) return std::unexpected(tk.error());
                c.kind = kCellText;
                c.text = *tk;
            } else {
                c.kind = si.kind;
                c.number = si.number;
                c.boolean = si.boolean ? 1 : 0;
                c.text = si.text;
            }
            if (!plan.grid.push(c)) return budget;
        }
        if (cdim > 0) {
            for (uint32_t ci = 0; ci < plan.col_key_count; ++ci) {
                for (uint32_t v = 0; v < vdim; ++v) {
                    Cell c = agg[(static_cast<std::size_t>(ri) * eff_col_buckets + ci) * vdim + v].result(plan.values[v].fn);
                    if (!plan.grid.push(c)) return budget;
                }
            }
            if (show_rgt) {
                for (uint32_t v = 0; v < vdim; ++v) {
                    Cell c = rtot[static_cast<std::size_t>(ri) * vdim + v].result(plan.values[v].fn);
                    if (!plan.grid.push(c)) return budget;
                }
            }
        } else {
            for (uint32_t v = 0; v < vdim; ++v) {
                Cell c = rtot[static_cast<std::size_t>(ri) * vdim + v].result(plan.values[v].fn);
                if (!plan.grid.push(c)) return budget;
            }
        }
    }

    // Grand Total bottom row.
    if (show_cgt) {
        auto gt_label = make_text("Grand Total");
        if (!gt_label || !plan.grid.push(*gt_label)) return budget;
        for (uint32_t k = 1; k < label_cols; ++k) {
            if (!plan.grid.push(Cell{})) return budget;
        }
        if (cdim > 0) {
            for (uint32_t ci = 0; ci < plan.col_key_count; ++ci) {
                for (uint32_t v = 0; v < vdim; ++v) {
                    Cell c = ctot[static_cast<std::size_t>(ci) * vdim + v].result(plan.values[v].fn);
                    if (!plan.grid.push(c)) return budget;
                }
            }
            if (show_rgt) {
                for (uint32_t v = 0; v < vdim; ++v) {
                    Cell c = gtot[v].result(plan.values[v].fn);
                    if (!plan.grid.push(c)) return budget;
                }
            }
        } else {
            for (uint32_t v = 0; v < vdim; ++v) {
                Cell c = gtot[v].result(plan.values[v].fn);
                if (!plan.grid.push(c)) return budget;
            }
        }
    }
    return {};
}

auto serialize_cache_records(Environment& env, const PivotPlan& plan, String& out) noexcept -> Expected<void> {
    out.clear();
    Writer w(env);
    w << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
      << "<pivotCacheRecords xmlns=\"" << kMainNs << "\" xmlns:r=\"" << kRelNs
      << "\" count=\"" << plan.record_count << "\">";
    const std::size_t ncols = plan.headers.size();
    for (uint32_t r = 0; r < plan.record_count; ++r) {
        w << "<r>";
        for (std::size_t c = 0; c < ncols; ++c) {
            const auto& fb = plan.cache_fields[c];
            if (fb.use_shared_items) {
                w << "<x v=\"" << fb.record_indices[r] << "\"/>";
            } else {
                const Cell& cell = plan.source_records[static_cast<std::size_t>(r) * ncols + c];
                switch (cell.kind) {
                case kCellNumber:
                    w << "<n v=\""; write_double(w, cell.number); w << "\"/>";
                    break;
                case kCellBool:
                    w << "<b v=\"" << (cell.boolean ? "1" : "0") << "\"/>";
                    break;
                case kCellText:
                    w << "<s v=\""; w.escape_attr(cell.text); w << "\"/>";
                    break;
                case kCellError:
                    w << "<e v=\""; w.escape_attr(cell.text); w << "\"/>";
                    break;
                default:
                    w << "<m/>";
                    break;
                }
            }
        }
        w << "</r>";
    }
    w << "</pivotCacheRecords>";
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto serialize_cache_definition(Environment& env, const PivotPlan& plan, Text rec_rid,
                                String& out) noexcept -> Expected<void> {
    out.clear();
    Writer w(env);
    w << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
      << "<pivotCacheDefinition xmlns=\"" << kMainNs << "\" xmlns:r=\"" << kRelNs
      << "\" r:id=\"" << rec_rid << "\" saveData=\"1\" refreshOnLoad=\"1\" refreshedVersion=\"3\""
      << " createdVersion=\"3\" minRefreshableVersion=\"3\" recordCount=\"" << plan.record_count << "\">"
      << "<cacheSource type=\"worksheet\"><worksheetSource ref=\"";
    write_range_ref(w, plan.source_range);
    w << "\" sheet=\"";
    w.escape_attr(plan.source_sheet_name);
    w << "\"/></cacheSource>"
      << "<cacheFields count=\"" << plan.cache_fields.size() << "\">";
    for (std::size_t c = 0; c < plan.cache_fields.size(); ++c) {
        const auto& fb = plan.cache_fields[c];
        w << "<cacheField name=\"";
        w.escape_attr(fb.name);
        w << "\" numFmtId=\"0\"><sharedItems";
        const int types = (fb.has_number ? 1 : 0) + (fb.has_string ? 1 : 0) +
                          (fb.has_bool ? 1 : 0) + (fb.has_error ? 1 : 0);
        if (!fb.has_string && fb.has_number && !fb.has_bool && !fb.has_error) {
            w << " containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\"";
        } else if (types > 1) {
            w << " containsMixedTypes=\"1\"";
            if (fb.has_number) w << " containsNumber=\"1\"";
            if (!fb.has_string) w << " containsString=\"0\"";
        } else if (!fb.has_string && fb.has_blank && !fb.has_number && !fb.has_bool && !fb.has_error) {
            w << " containsString=\"0\"";
        }
        if (fb.has_blank) w << " containsBlank=\"1\"";
        if (fb.has_number && fb.min_max_init && std::isfinite(fb.min_num) && std::isfinite(fb.max_num)) {
            w << " minValue=\""; write_double(w, fb.min_num);
            w << "\" maxValue=\""; write_double(w, fb.max_num);
            w << "\"";
        }
        if (fb.use_shared_items) {
            w << " count=\"" << fb.shared_items.size() << "\">";
            for (std::size_t s = 0; s < fb.shared_items.size(); ++s) {
                const auto& si = fb.shared_items[s];
                switch (si.kind) {
                case kCellNumber:
                    w << "<n v=\""; write_double(w, si.number); w << "\"/>";
                    break;
                case kCellBool:
                    w << "<b v=\"" << (si.boolean ? "1" : "0") << "\"/>";
                    break;
                case kCellText:
                    w << "<s v=\""; w.escape_attr(si.text); w << "\"/>";
                    break;
                case kCellError:
                    w << "<e v=\""; w.escape_attr(si.text); w << "\"/>";
                    break;
                default:
                    w << "<m/>";
                    break;
                }
            }
            w << "</sharedItems>";
        } else {
            w << "/>";
        }
        w << "</cacheField>";
    }
    w << "</cacheFields></pivotCacheDefinition>";
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto serialize_pivot_table_def(Environment& env, const PivotPlan& plan, uint32_t cache_id,
                               String& out) noexcept -> Expected<void> {
    out.clear();
    Writer w(env);
    w << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
      << "<pivotTableDefinition xmlns=\"" << kMainNs << "\" name=\"";
    w.escape_attr(plan.name);
    w << "\" cacheId=\"" << cache_id
      << "\" applyNumberFormats=\"0\" applyBorderFormats=\"0\" applyFontFormats=\"0\""
      << " applyPatternFormats=\"0\" applyAlignmentFormats=\"0\" applyWidthHeightFormats=\"1\""
      << " dataCaption=\"Values\" updatedVersion=\"3\" minRefreshableVersion=\"3\""
      << " showCalcMbrs=\"0\" useAutoFormatting=\"1\" itemPrintTitles=\"1\" createdVersion=\"3\""
      << " indent=\"0\" outline=\"1\" outlineData=\"1\" multipleFieldFilters=\"0\""
      << " compact=\"0\" compactData=\"0\""
      << " rowGrandTotals=\"" << (plan.row_grand_totals ? "1" : "0")
      << "\" colGrandTotals=\"" << (plan.col_grand_totals ? "1" : "0") << "\">";

    const uint32_t first_data_row = plan.header_rows >= 2 ? 2u : 1u;
    const uint32_t first_data_col = static_cast<uint32_t>(plan.row_fields.size());
    w << "<location ref=\"";
    write_range_ref(w, plan.location);
    w << "\" firstHeaderRow=\"1\" firstDataRow=\"" << first_data_row
      << "\" firstDataCol=\"" << first_data_col << "\"/>";

    // pivotFields
    w << "<pivotFields count=\"" << plan.cache_fields.size() << "\">";
    for (uint32_t c = 0; c < static_cast<uint32_t>(plan.cache_fields.size()); ++c) {
        const bool is_row = contains_u32(plan.row_fields, c);
        const bool is_col = contains_u32(plan.col_fields, c);
        const bool is_page = contains_u32(plan.page_fields, c);
        bool is_data = false;
        for (std::size_t v = 0; v < plan.values.size(); ++v) {
            if (plan.values[v].field_idx == c) { is_data = true; break; }
        }
        w << "<pivotField";
        if (is_row) w << " axis=\"axisRow\"";
        else if (is_col) w << " axis=\"axisCol\"";
        else if (is_page) w << " axis=\"axisPage\"";
        if (is_data) w << " dataField=\"1\"";
        w << " compact=\"0\" outline=\"0\" showAll=\"0\"";
        const auto& fb = plan.cache_fields[c];
        if (fb.use_shared_items) {
            const std::size_t icnt = fb.shared_items.size() + 1;
            w << "><items count=\"" << icnt << "\">";
            for (std::size_t s = 0; s < fb.shared_items.size(); ++s) {
                w << "<item x=\"" << s << "\"/>";
            }
            w << "<item t=\"default\"/></items></pivotField>";
        } else {
            w << "/>";
        }
    }
    w << "</pivotFields>";

    // rowFields / rowItems
    if (plan.row_fields.size() > 0) {
        w << "<rowFields count=\"" << plan.row_fields.size() << "\">";
        for (std::size_t k = 0; k < plan.row_fields.size(); ++k) {
            w << "<field x=\"" << plan.row_fields[k] << "\"/>";
        }
        w << "</rowFields>";
        const uint32_t rdim = static_cast<uint32_t>(plan.row_fields.size());
        const uint32_t ritems = plan.row_key_count + (plan.col_grand_totals ? 1u : 0u);
        w << "<rowItems count=\"" << ritems << "\">";
        for (uint32_t ri = 0; ri < plan.row_key_count; ++ri) {
            w << "<i>";
            for (uint32_t k = 0; k < rdim; ++k) {
                w << "<x v=\"" << plan.row_key_tuples[static_cast<std::size_t>(ri) * rdim + k] << "\"/>";
            }
            w << "</i>";
        }
        if (plan.col_grand_totals) {
            w << "<i t=\"grand\"><x/></i>";
        }
        w << "</rowItems>";
    }

    // colFields / colItems
    const bool need_values_on_col = (plan.values.size() > 1);
    const std::size_t col_field_count = plan.col_fields.size() + (need_values_on_col ? 1u : 0u);
    if (col_field_count > 0) {
        w << "<colFields count=\"" << col_field_count << "\">";
        for (std::size_t k = 0; k < plan.col_fields.size(); ++k) {
            w << "<field x=\"" << plan.col_fields[k] << "\"/>";
        }
        if (need_values_on_col) {
            w << "<field x=\"-2\"/>";
        }
        w << "</colFields>";
        const uint32_t cdim = static_cast<uint32_t>(plan.col_fields.size());
        const uint32_t cgroups = cdim > 0 ? plan.col_key_count : 1u;
        const bool emit_cgrand = plan.row_grand_totals && cdim > 0;
        const uint32_t vdim = need_values_on_col ? static_cast<uint32_t>(plan.values.size()) : 1u;
        const uint32_t citems = (cgroups + (emit_cgrand ? 1u : 0u)) * vdim;
        w << "<colItems count=\"" << citems << "\">";
        for (uint32_t ci = 0; ci < cgroups; ++ci) {
            for (uint32_t v = 0; v < vdim; ++v) {
                w << "<i>";
                for (uint32_t k = 0; k < cdim; ++k) {
                    w << "<x v=\"" << plan.col_key_tuples[static_cast<std::size_t>(ci) * cdim + k] << "\"/>";
                }
                if (need_values_on_col) w << "<x v=\"" << v << "\"/>";
                w << "</i>";
            }
        }
        if (emit_cgrand) {
            for (uint32_t v = 0; v < vdim; ++v) {
                w << "<i t=\"grand\">";
                if (need_values_on_col) w << "<x v=\"" << v << "\"/>";
                else w << "<x/>";
                w << "</i>";
            }
        }
        w << "</colItems>";
    }

    // pageFields
    if (plan.page_fields.size() > 0) {
        w << "<pageFields count=\"" << plan.page_fields.size() << "\">";
        for (std::size_t k = 0; k < plan.page_fields.size(); ++k) {
            w << "<pageField fld=\"" << plan.page_fields[k] << "\" hier=\"-1\"/>";
        }
        w << "</pageFields>";
    }

    // dataFields
    w << "<dataFields count=\"" << plan.values.size() << "\">";
    for (std::size_t v = 0; v < plan.values.size(); ++v) {
        w << "<dataField name=\"";
        w.escape_attr(plan.values[v].name);
        w << "\" fld=\"" << plan.values[v].field_idx
          << "\" subtotal=\"" << agg_xml_name(plan.values[v].fn)
          << "\" baseField=\"0\" baseItem=\"0\"/>";
    }
    w << "</dataFields>";

    // pivotTableStyleInfo
    w << "<pivotTableStyleInfo name=\"";
    w.escape_attr(plan.style.empty() ? Text("PivotStyleLight16") : plan.style);
    w << "\" showRowHeaders=\"1\" showColHeaders=\"1\" showRowStripes=\"0\" showColStripes=\"0\" showLastColumn=\"1\"/>";
    w << "</pivotTableDefinition>";
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

} // namespace ox::sheet::pivot
