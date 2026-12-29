#pragma once

#include "ox/Engine.hpp"
#include <algorithm>
#include <functional>

namespace ox {

// Keys live in an append-only domain vector. Slots store indices so vector
// growth never invalidates the index. Rebuild in source order to preserve
// the first match, including when the input contains duplicate keys.
class RowIndex {
    EnvAllocator& memory_;
    Budget budget_;
    Vec<uint32_t> slots_;
    std::size_t indexed_{};

    // Numeric IDs can have all their variation in the upper bits.
    static std::size_t mix(std::size_t value) noexcept {
        uint64_t x = value;
        x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
        x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
        return static_cast<std::size_t>(x ^ (x >> 31));
    }

public:
    explicit RowIndex(EnvAllocator& memory, Budget budget = Budget::staging) noexcept
        : memory_(memory), budget_(budget), slots_(memory, budget) {}

    void clear() noexcept {
        if (indexed_) std::fill_n(slots_.data(), slots_.size(), UINT32_MAX);
        indexed_ = 0;
    }

    template<class Hash, class Equal>
    auto sync(std::size_t count, Hash hash, Equal equal) noexcept -> Expected<void> {
        if (count == indexed_) return {};
        if (count > UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        if (count > slots_.size() / 2) {
            std::size_t cap = 16;
            while (cap / 2 < count) {
                if (cap > SIZE_MAX / 2) return std::unexpected(InternalError::BudgetExceeded);
                cap *= 2;
            }
            Vec<uint32_t> fresh(memory_, budget_);
            auto p = fresh.append_uninitialized(cap);
            if (!p) return std::unexpected(p.error());
            std::fill_n(*p, cap, UINT32_MAX);
            slots_ = std::move(fresh);
            indexed_ = 0;
        }
        const auto mask = slots_.size() - 1;
        for (; indexed_ < count; ++indexed_) {
            const auto row = static_cast<uint32_t>(indexed_);
            std::size_t slot = mix(hash(row)) & mask;
            while (slots_[slot] != UINT32_MAX && !equal(slots_[slot], row))
                slot = (slot + 1) & mask;
            if (slots_[slot] == UINT32_MAX) slots_[slot] = row;
        }
        return {};
    }

    template<class Match>
    auto find(std::size_t hash, Match match) const noexcept -> uint32_t {
        if (!indexed_) return UINT32_MAX;
        const auto mask = slots_.size() - 1;
        for (auto i = mix(hash) & mask; slots_[i] != UINT32_MAX; i = (i + 1) & mask)
            if (match(slots_[i])) return slots_[i];
        return UINT32_MAX;
    }

    // Optional indexes may lag an append when the staging budget is exhausted.
    // A miss is authoritative only if every row has been indexed.
    template<class Match>
    auto find_or_scan(std::size_t count, std::size_t hash, Match match) const noexcept -> std::size_t {
        if (indexed_ == count) {
            const auto i = find(hash, match);
            return i == UINT32_MAX ? count : i;
        }
        for (std::size_t i = 0; i < count; ++i)
            if (match(i)) return i;
        return count;
    }

    template<class Key>
    auto index_text(std::size_t count, Key key) noexcept -> Expected<void> {
        return sync(count, [&](uint32_t i) { return std::hash<Text>{}(key(i)); },
                    [&](uint32_t a, uint32_t b) { return key(a) == key(b); });
    }

    template<class Key>
    auto find_text(Text value, Key key) const noexcept -> uint32_t {
        return find(std::hash<Text>{}(value), [&](uint32_t i) { return key(i) == value; });
    }
};

} // namespace ox
