#pragma once

#include "../RowIndex.hpp"
#include "ox/Package.hpp"

namespace ox::sheet {

struct WorkbookDirectory {
    struct Entry { Text name, rid, uri; bool malformed{}; };
    struct Link {
        Text uri;
        uint32_t sheet;
        mutable opc::InflateCacheRef formula_free_archive{};
        mutable uint32_t formula_free_ordinal{};
    };
    mutable std::mutex formula_gate;
    auto formula_source(const Document&, const Link&) const noexcept -> Expected<const opc::Part*>;
    void remember_formula_free(const Link&, const opc::Part&) const noexcept;
    SlabArena arena;
    Vec<Entry> sheets;
    Vec<Link> links;
    RowIndex names, uris;
    Text styles, strings;
    bool has_calc_chain{}, full_calc_on_load{};
    uint64_t book_generation{}, rels_generation{};
    Blob book_source, rels_source;

    explicit WorkbookDirectory(EnvAllocator& mem) noexcept
        : arena(mem, Budget::private_chunks, 4096), sheets(mem, Budget::private_chunks),
          links(mem, Budget::private_chunks), names(mem, Budget::private_chunks), uris(mem, Budget::private_chunks) {}
    static auto acquire(const Document&, Cancel) noexcept -> Expected<SharedPage<WorkbookDirectory>>;
    auto parse(EnvAllocator&, Text workbook, Text rels, Cancel) noexcept -> Expected<void>;
};

} // namespace ox::sheet
