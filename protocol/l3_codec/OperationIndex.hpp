#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <string_view>

namespace openxml::protocol::detail {

// Keep at least half the table empty. Zero marks a miss, so every one-based
// descriptor ID (including the last) must fit in a slot.
template<std::size_t Count>
class OperationIndex {
    static_assert(Count <= UINT16_MAX);
public:
    static constexpr std::size_t kSlots = std::bit_ceil(2 * Count);
    static_assert(Count < kSlots);

    explicit OperationIndex(const auto& descriptors) noexcept {
        for (std::size_t i = 0; i < Count; ++i) {
            auto slot = bucket(descriptors[i].name);
            while (table_[slot]) slot = (slot + 1) & (kSlots - 1);
            table_[slot] = static_cast<uint16_t>(i + 1);
        }
    }

    auto find(const auto& descriptors, std::string_view name) const noexcept -> uint32_t {
        auto slot = bucket(name);
        for (std::size_t probes = 0; probes < kSlots; ++probes) {
            const auto id = table_[slot];
            if (!id) break;
            if (descriptors[id - 1].name == name) return id - 1u;
            slot = (slot + 1) & (kSlots - 1);
        }
        return UINT32_MAX;
    }

private:
    static auto bucket(std::string_view name) noexcept -> std::size_t {
        uint64_t h = 0xcbf29ce484222325ULL;
        for (unsigned char c : name) {
            h ^= c;
            h *= 0x100000001b3ULL;
        }
        return static_cast<std::size_t>(h) & (kSlots - 1);
    }
    std::array<uint16_t, kSlots> table_{};
};

} // namespace openxml::protocol::detail
