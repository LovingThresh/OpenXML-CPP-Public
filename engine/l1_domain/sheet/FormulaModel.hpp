#pragma once

/**
 * @file FormulaModel.hpp
 * @brief Workbook index, editable sheet model and formula dependency context.
 */

#include "FormulaSyntax.hpp"
#include "../RowIndex.hpp"

namespace ox::sheet::formula {

using Event = opc::Event;
using Kind = Event::Kind;

inline bool spreadsheet_ns(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

inline Text xml_tag_prefix(Text tag) noexcept {
    if (tag.size() < 2 || tag[0] != '<') return {};
    std::size_t i = 1;
    while (i < tag.size() && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '\r' &&
           tag[i] != '\n' && tag[i] != '>' && tag[i] != '/') {
        if (tag[i] == ':') return tag.substr(1, i);
        ++i;
    }
    return {};
}

inline void write_xml_escaped(Writer& w, Text s) noexcept {
    for (char c : s) {
        switch (c) {
        case '&': w << "&amp;"; break;
        case '<': w << "&lt;"; break;
        case '>': w << "&gt;"; break;
        case '"': w << "&quot;"; break;
        default: w << Text(&c, 1); break;
        }
    }
}

inline bool needs_xml_space_preserve(Text s) noexcept {
    if (s.empty()) return false;
    if (s.front() == ' ' || s.back() == ' ') return true;
    for (char c : s) {
        if (c == '\t' || c == '\r' || c == '\n') return true;
    }
    return false;
}

struct WorkbookSheetRef {
    Text name;
    Text rid;
    Text uri;
};

struct WorkbookIndex {
    SlabArena strings;
    Vec<WorkbookSheetRef> sheets;
    Vec<DefinedNameEntry> defined_names;
    Text shared_strings_uri{};
    bool has_shared_strings_rel{};
    bool date1904{};

    explicit WorkbookIndex(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          sheets(env.memory, Budget::staging),
          defined_names(env.memory, Budget::staging) {}

    auto load(const Document& doc, Cancel cancel) noexcept -> Expected<void>;

    auto find_sheet_idx(Text locator) const noexcept -> std::size_t {
        if (locator.empty()) return sheets.size() ? 0 : Text::npos;
        unsigned idx = 0;
        if (locator.starts_with("sheet:") && number(locator.substr(6), idx)) {
            return idx < sheets.size() ? idx : Text::npos;
        }
        for (std::size_t i = 0; i < sheets.size(); ++i) {
            if (eq_ascii(sheets[i].name, locator)) return i;
        }
        return Text::npos;
    }
};

auto load_shared_strings(const Document& doc, Text sst_uri, bool required_rel,
                         SlabArena& arena, Vec<Text>& out, Cancel cancel) noexcept -> Expected<void>;

struct ParsedCell {
    uint32_t row0{};
    uint32_t col0{};
    uint32_t style{};
    uint32_t cm{};
    Text type;
    Text formula;
    Text formula_type;
    Text formula_ref;
    Text formula_si;
    Text value;
    bool has_formula{};
    bool has_value{};
    bool modified{};
    bool remove{};

    bool inside(CellRange area) const noexcept {
        return row0 >= area.row && row0 - area.row < area.rows &&
               col0 >= area.col && col0 - area.col < area.cols;
    }

    void clear_spill_value() noexcept {
        has_value = false;
        value = {};
        type = {};
        modified = true;
        remove = (style == 0);
    }
};

struct SheetModel {
    SlabArena strings;
    Text name;
    Text uri;
    Text prefix;
    Blob xml_blob;
    Text xml;
    Vec<ParsedCell> cells;
    RowIndex cell_index;
    bool dirty{};

    explicit SheetModel(Environment& env) noexcept
        : strings(env.memory, Budget::staging),
          cells(env.memory, Budget::staging),
          cell_index(env.memory) {}

    static uint64_t cell_key(uint32_t row0, uint32_t col0) noexcept {
        return (uint64_t(row0) << 20) | uint64_t(col0);
    }
    static uint64_t mix64(uint64_t x) noexcept {
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        x ^= x >> 31;
        return x;
    }
    void sync_index() noexcept {
        // Always size from the entire model, including after a failed initial build.
        // Allocation is optional. find_or_scan covers any unindexed suffix.
        (void)cell_index.sync(cells.size(),
            [&](uint32_t i) { return std::hash<uint64_t>{}(cell_key(cells[i].row0, cells[i].col0)); },
            [&](uint32_t i, uint32_t j) {
                return cells[i].row0 == cells[j].row0 && cells[i].col0 == cells[j].col0;
            });
    }

    auto load(const Document& doc, Text sheet_name, Text sheet_uri, Cancel cancel,
              const Vec<Text>* shared_sst = nullptr,
              Text sst_uri = {}, bool required_sst_rel = false) noexcept -> Expected<void>;

    // The model already decoded the formula attributes. Use the same group rules
    // as matrix edits without starting a second XML parser.
    auto check_formula_groups(std::span<const CellRange> edits, Cancel cancel,
                              const ParsedCell* replacing = nullptr) const noexcept -> Expected<void> {
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if ((i & 255u) == 0 && cancel.requested()) return cancelled;
            const auto& c = cells[i];
            if (!c.has_formula || &c == replacing) continue;
            if (auto r = check_formula_group(c.formula_type, c.formula_ref, edits); !r) return r;
        }
        return {};
    }

    auto find_cell(uint32_t row0, uint32_t col0) const noexcept -> const ParsedCell* {
        const auto i = cell_index.find_or_scan(cells.size(), std::hash<uint64_t>{}(cell_key(row0, col0)),
            [&](std::size_t n) { return cells[n].row0 == row0 && cells[n].col0 == col0; });
        return i == cells.size() ? nullptr : &cells[i];
    }

    auto find_cell(uint32_t row0, uint32_t col0) noexcept -> ParsedCell* {
        return const_cast<ParsedCell*>(std::as_const(*this).find_cell(row0, col0));
    }

    auto upsert_cell(uint32_t row0, uint32_t col0) noexcept -> Expected<ParsedCell*> {
        if (auto* p = find_cell(row0, col0)) return p;
        ParsedCell c{};
        c.row0 = row0;
        c.col0 = col0;
        if (auto r = cells.push(c); !r) return std::unexpected(r.error());
        sync_index();
        return &cells[cells.size() - 1];
    }

    static void write_cell_xml(Writer& w, Text pfx, const ParsedCell& c) noexcept {
        w << "<" << pfx << "c r=\"";
        write_cell_ref(w, c.row0, c.col0);
        w << "\"";
        if (c.style > 0) w << " s=\"" << c.style << "\"";
        if (c.cm > 0) w << " cm=\"" << c.cm << "\"";
        if (!c.type.empty()) w << " t=\"" << c.type << "\"";
        if (!c.has_formula && !c.has_value) {
            w << "/>";
            return;
        }
        w << ">";
        if (c.has_formula) {
            w << "<" << pfx << "f";
            if (!c.formula_type.empty()) w << " t=\"" << c.formula_type << "\"";
            if (!c.formula_ref.empty()) w << " ref=\"" << c.formula_ref << "\"";
            if (!c.formula_si.empty()) w << " si=\"" << c.formula_si << "\"";
            if (c.formula.empty()) {
                w << "/>";
            } else {
                w << ">";
                write_xml_escaped(w, c.formula);
                w << "</" << pfx << "f>";
            }
        }
        if (c.has_value) {
            if (c.type == "inlineStr") {
                w << "<" << pfx << "is><" << pfx << "t";
                if (needs_xml_space_preserve(c.value)) w << " xml:space=\"preserve\"";
                w << ">";
                write_xml_escaped(w, c.value);
                w << "</" << pfx << "t></" << pfx << "is>";
            } else {
                w << "<" << pfx << "v>";
                write_xml_escaped(w, c.value);
                w << "</" << pfx << "v>";
            }
        }
        w << "</" << pfx << "c>";
    }

    auto serialize_xml(Environment& env, String& out_xml) const noexcept -> Expected<void>;
};

auto apply_cell_value(Environment& env, SlabArena& strings, ParsedCell& dst, const Cell& val,
                      bool is_formula_cache) noexcept -> Expected<void>;
auto apply_formula_value(Environment& env, SlabArena& strings, ParsedCell& dst,
                         const FormulaValue& val, bool is_formula_cache) noexcept -> Expected<void>;
FormulaValue parsed_cell_to_formula_value(const ParsedCell& cell) noexcept;

struct SheetModelPool {
    SlabArena storage;
    Vec<SheetModel*> items;
    explicit SheetModelPool(Environment& env) noexcept
        : storage(env.memory, Budget::staging), items(env.memory, Budget::staging) {}
    ~SheetModelPool() noexcept {
        for (std::size_t i = items.size(); i > 0; --i) {
            if (items[i - 1]) std::destroy_at(items[i - 1]);
        }
    }
    auto init(std::size_t n) noexcept -> Expected<void> {
        if (!items.reserve(n)) return budget;
        for (std::size_t i = 0; i < n; ++i) {
            if (!items.push(nullptr)) return budget;
        }
        return {};
    }
    auto ensure_loaded(std::size_t sidx, const Document& doc, const WorkbookIndex& wb_idx,
                       const Vec<Text>& shared_sst, Cancel cancel) noexcept -> Expected<SheetModel*> {
        if (sidx >= items.size()) return std::unexpected(InternalError::Stale);
        if (items[sidx]) return items[sidx];
        auto mem = storage.take(sizeof(SheetModel), alignof(SheetModel));
        if (!mem) return std::unexpected(mem.error());
        auto* sm = std::construct_at(static_cast<SheetModel*>(*mem), doc.env);
        if (auto r = sm->load(doc, wb_idx.sheets[sidx].name, wb_idx.sheets[sidx].uri, cancel, &shared_sst); !r) {
            std::destroy_at(sm);
            return std::unexpected(r.error());
        }
        items[sidx] = sm;
        return sm;
    }
    auto get_if_loaded(std::size_t sidx) noexcept -> SheetModel* {
        return sidx < items.size() ? items[sidx] : nullptr;
    }
    auto size() const noexcept -> std::size_t { return items.size(); }
};

struct WorkbookEvalContext final : FormulaContext {
    Environment& env;
    const Document& doc;
    SlabArena& strings;
    WorkbookIndex& wb_idx;
    const Vec<Text>& shared_sst;
    Cancel cancel;
    SheetModelPool& sheets;
    IFormulaEngine& engine;
    FormulaEvalLimits& limits;
    uint32_t max_formulas{UINT32_MAX};
    uint32_t formulas_evaluated{};
    bool hit_limit{};

    struct VisitKey { std::size_t sheet_idx; uint32_t row0, col0; };
    struct NameVisitKey { int32_t local_sheet_id; Text name; };
    static constexpr uint32_t kVisitTombstone = UINT32_MAX;
    Vec<VisitKey> visiting;
    Vec<uint32_t> visiting_buckets; // 0 = empty, kVisitTombstone = deleted, else idx + 1
    std::size_t visiting_used{};
    Vec<NameVisitKey> visiting_names;
    struct CacheEntry { std::size_t sheet_idx; uint32_t row0, col0; FormulaValue value; bool unknown_fn{}; };
    Vec<CacheEntry> cache;
    Vec<uint32_t> cache_buckets; // open-addressing hash table: 0 = empty, else idx + 1
    uint32_t active_row0{};

    bool is_visiting(std::size_t sidx, uint32_t r0, uint32_t c0) const noexcept {
        if (visiting_buckets.size() > 0) {
            const std::size_t mask = visiting_buckets.size() - 1;
            std::size_t pos = static_cast<std::size_t>(cache_hash(sidx, r0, c0)) & mask;
            for (std::size_t probe = 0; probe <= mask; ++probe) {
                const uint32_t slot = visiting_buckets[pos];
                if (slot == 0) return false;
                if (slot != kVisitTombstone) {
                    const auto& vk = visiting[slot - 1];
                    if (vk.sheet_idx == sidx && vk.row0 == r0 && vk.col0 == c0) return true;
                }
                pos = (pos + 1) & mask;
            }
            return false;
        }
        for (std::size_t i = 0; i < visiting.size(); ++i) {
            if (visiting[i].sheet_idx == sidx && visiting[i].row0 == r0 && visiting[i].col0 == c0) return true;
        }
        return false;
    }

    auto rehash_visiting(std::size_t new_cap) noexcept -> Expected<void> {
        Vec<uint32_t> next(env.memory, Budget::staging);
        if (!next.reserve(new_cap)) return budget;
        auto ptr = next.append_uninitialized(new_cap);
        if (!ptr) return budget;
        std::memset(*ptr, 0, new_cap * sizeof(uint32_t));
        const std::size_t mask = new_cap - 1;
        for (uint32_t i = 0; i < static_cast<uint32_t>(visiting.size()); ++i) {
            const auto& vk = visiting[i];
            std::size_t pos = static_cast<std::size_t>(cache_hash(vk.sheet_idx, vk.row0, vk.col0)) & mask;
            while (next[pos]) pos = (pos + 1) & mask;
            next[pos] = i + 1;
        }
        visiting_buckets = std::move(next);
        visiting_used = visiting.size();
        return {};
    }

    auto push_visiting(VisitKey vk) noexcept -> Expected<void> {
        if (visiting_buckets.size() == 0 || (visiting_used + 1) * 10 >= visiting_buckets.size() * 7) {
            const std::size_t cap = visiting_buckets.size() == 0
                ? 64u
                : (visiting.size() * 2 >= visiting_buckets.size() ? visiting_buckets.size() * 2 : visiting_buckets.size());
            if (auto r = rehash_visiting(cap); !r) return r;
        }
        if (auto r = visiting.push(vk); !r) return r;
        const std::size_t mask = visiting_buckets.size() - 1;
        std::size_t pos = static_cast<std::size_t>(cache_hash(vk.sheet_idx, vk.row0, vk.col0)) & mask;
        std::size_t first_tomb = Text::npos;
        for (std::size_t probe = 0; probe <= mask; ++probe) {
            const uint32_t slot = visiting_buckets[pos];
            if (slot == 0) {
                if (first_tomb != Text::npos) pos = first_tomb;
                else ++visiting_used;
                visiting_buckets[pos] = static_cast<uint32_t>(visiting.size());
                break;
            }
            if (slot == kVisitTombstone && first_tomb == Text::npos) first_tomb = pos;
            pos = (pos + 1) & mask;
        }
        return {};
    }

    void pop_visiting() noexcept {
        if (visiting.size() == 0) return;
        const auto vk = visiting[visiting.size() - 1];
        const uint32_t target = static_cast<uint32_t>(visiting.size());
        visiting.truncate(visiting.size() - 1);
        if (visiting.size() == 0) {
            visiting_buckets.clear();
            visiting_used = 0;
            return;
        }
        if (visiting_buckets.size() == 0) return;
        const std::size_t mask = visiting_buckets.size() - 1;
        std::size_t pos = static_cast<std::size_t>(cache_hash(vk.sheet_idx, vk.row0, vk.col0)) & mask;
        for (std::size_t probe = 0; probe <= mask; ++probe) {
            const uint32_t slot = visiting_buckets[pos];
            if (slot == 0) break;
            if (slot == target) {
                visiting_buckets[pos] = kVisitTombstone;
                break;
            }
            pos = (pos + 1) & mask;
        }
    }

    static uint64_t cache_hash(std::size_t sidx, uint32_t r0, uint32_t c0) noexcept {
        uint64_t h = SheetModel::mix64(uint64_t(sidx) ^ (SheetModel::cell_key(r0, c0) * 0x9e3779b97f4a7c15ULL));
        return h;
    }
    const CacheEntry* find_cache(std::size_t sidx, uint32_t r0, uint32_t c0) const noexcept {
        if (cache_buckets.size() > 0) {
            const std::size_t mask = cache_buckets.size() - 1;
            std::size_t pos = static_cast<std::size_t>(cache_hash(sidx, r0, c0)) & mask;
            for (std::size_t probe = 0; probe <= mask; ++probe) {
                const uint32_t slot = cache_buckets[pos];
                if (slot == 0) return nullptr;
                const auto& ce = cache[slot - 1];
                if (ce.sheet_idx == sidx && ce.row0 == r0 && ce.col0 == c0) return &ce;
                pos = (pos + 1) & mask;
            }
            return nullptr;
        }
        for (std::size_t i = 0; i < cache.size(); ++i) {
            if (cache[i].sheet_idx == sidx && cache[i].row0 == r0 && cache[i].col0 == c0) return &cache[i];
        }
        return nullptr;
    }
    void index_cache(uint32_t idx) noexcept {
        if (cache_buckets.size() == 0) return;
        const std::size_t mask = cache_buckets.size() - 1;
        const auto& e = cache[idx];
        std::size_t pos = static_cast<std::size_t>(cache_hash(e.sheet_idx, e.row0, e.col0)) & mask;
        for (std::size_t probe = 0; probe <= mask; ++probe) {
            const uint32_t slot = cache_buckets[pos];
            if (slot == 0) { cache_buckets[pos] = idx + 1; return; }
            const auto& ec = cache[slot - 1];
            if (ec.sheet_idx == e.sheet_idx && ec.row0 == e.row0 && ec.col0 == e.col0) {
                cache_buckets[pos] = idx + 1;
                return;
            }
            pos = (pos + 1) & mask;
        }
    }
    auto push_cache(CacheEntry entry) noexcept -> Expected<void> {
        if (auto r = cache.push(std::move(entry)); !r) return r;
        if (cache.size() > (cache_buckets.size() * 2) / 3) {
            std::size_t cap = cache_buckets.size() ? cache_buckets.size() * 2 : 64;
            cache_buckets.clear();
            if (cache_buckets.reserve(cap)) {
                bool ok = true;
                for (std::size_t i = 0; i < cap && ok; ++i) ok = static_cast<bool>(cache_buckets.push(0u));
                if (ok) {
                    for (uint32_t i = 0; i < static_cast<uint32_t>(cache.size()); ++i) index_cache(i);
                } else {
                    cache_buckets.clear();
                }
            }
        } else {
            index_cache(static_cast<uint32_t>(cache.size() - 1));
        }
        return {};
    }

    WorkbookEvalContext(Environment& e, const Document& d, SlabArena& s, WorkbookIndex& wi,
                        const Vec<Text>& sst, Cancel c, SheetModelPool& sh,
                        IFormulaEngine& eng, FormulaEvalLimits& lim, uint32_t max_f) noexcept
        : env(e), doc(d), strings(s), wb_idx(wi), shared_sst(sst), cancel(c), sheets(sh),
          engine(eng), limits(lim), max_formulas(max_f), visiting(e.memory, Budget::staging),
          visiting_buckets(e.memory, Budget::staging),
          visiting_names(e.memory, Budget::staging),
          cache(e.memory, Budget::staging), cache_buckets(e.memory, Budget::staging) {}

    auto is_date1904() const noexcept -> bool override { return wb_idx.date1904; }
    auto current_row0() const noexcept -> uint32_t override {
        return visiting.size() ? visiting[visiting.size() - 1].row0 : active_row0;
    }
    auto current_col0() const noexcept -> uint32_t override {
        return visiting.size() ? visiting[visiting.size() - 1].col0 : 0u;
    }

    const DefinedNameEntry* find_defined_name(Text sheet, Text name) const noexcept {
        const std::size_t sidx = wb_idx.find_sheet_idx(sheet);
        // Prefer sheet-scoped match first.
        for (std::size_t i = 0; i < wb_idx.defined_names.size(); ++i) {
            const auto& dn = wb_idx.defined_names[i];
            if (eq_ascii(dn.name, name) && dn.local_sheet_id >= 0 &&
                static_cast<std::size_t>(dn.local_sheet_id) == sidx) {
                return &dn;
            }
        }
        // Fallback to workbook-scoped match.
        for (std::size_t i = 0; i < wb_idx.defined_names.size(); ++i) {
            const auto& dn = wb_idx.defined_names[i];
            if (eq_ascii(dn.name, name) && dn.local_sheet_id < 0) {
                return &dn;
            }
        }
        return nullptr;
    }

    auto resolve_defined_name(Text sheet, Text name, Text& out_formula) const noexcept -> bool override {
        if (const auto* dn = find_defined_name(sheet, name)) {
            out_formula = dn->formula;
            return true;
        }
        return false;
    }

    auto enter_defined_name(Text sheet, Text name, Text& out_formula,
                            bool& is_cycle) noexcept -> Expected<bool> override {
        is_cycle = false;
        const auto* dn = find_defined_name(sheet, name);
        if (!dn) return false;
        for (std::size_t i = 0; i < visiting_names.size(); ++i) {
            if (visiting_names[i].local_sheet_id == dn->local_sheet_id &&
                eq_ascii(visiting_names[i].name, dn->name)) {
                is_cycle = true;
                return true;
            }
        }
        if (auto r = visiting_names.push(NameVisitKey{dn->local_sheet_id, dn->name}); !r) {
            return std::unexpected(r.error());
        }
        out_formula = dn->formula;
        return true;
    }

    void leave_defined_name() noexcept override {
        if (visiting_names.size() > 0) visiting_names.truncate(visiting_names.size() - 1);
    }

    auto resolve_cell(Text sheet, uint32_t row0, uint32_t col0, FormulaValue& out) noexcept -> Expected<void> override;
};

} // namespace ox::sheet::formula
