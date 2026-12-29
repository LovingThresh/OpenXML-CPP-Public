#pragma once

#include "RowIndex.hpp"

namespace ox {
// Borrow only a completed relationship vector. A rejected optional allocation
// leaves the same first-match semantics as a small table.
template<class Rel>
class RelationshipIndex {
    const Vec<Rel>& rows_;
    RowIndex index_;
    bool indexed_{};

public:
    RelationshipIndex(EnvAllocator& memory, const Vec<Rel>& rows) noexcept
        : rows_(rows), index_(memory) {
        if (rows.size() > 8)
            indexed_ = index_.index_text(rows.size(), [&](uint32_t i) { return rows_[i].id; }).has_value();
    }

    auto find(Text id) const noexcept -> const Rel* {
        if (indexed_) {
            auto i = index_.find_text(id, [&](uint32_t j) { return rows_[j].id; });
            return i == UINT32_MAX ? nullptr : &rows_[i];
        }
        for (std::size_t i = 0; i < rows_.size(); ++i)
            if (rows_[i].id == id) return &rows_[i];
        return nullptr;
    }
};
} // namespace ox
