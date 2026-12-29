#pragma once

#include "ox/Package.hpp"
#include <array>
#include <charconv>

namespace ox::opc {

// The offsets and the reverse map belong to one immutable XML part. No
// mutable document cache can leak assignments across a savepoint or view.
class ParagraphIds {
public:
    static constexpr std::string_view ns = "http://schemas.microsoft.com/office/word/2010/wordml";
    static constexpr std::string_view identity_ns = "urn:openxml-cpp:word:paragraph-identity";
    struct Entry {
        std::size_t offset;
        uint32_t value;
        unsigned depth;
        bool native, ambiguous, retained{};
        std::array<char, 8> spelling{};
        uint32_t stable_uid() const noexcept { return ambiguous ? 0 : value; }
    };
private:
    Vec<Entry> entries_;
    HashMap<uint32_t, uint32_t> by_id_;
    HashMap<uint32_t, bool> retired_;
    mutable uint32_t next_{1};

    bool taken(uint32_t value) const noexcept { return by_id_.find(value) || retired_.find(value); }

public:
    explicit ParagraphIds(EnvAllocator& memory) noexcept
        : entries_(memory, Budget::staging), by_id_(memory, Budget::staging), retired_(memory, Budget::staging) {}

    static uint32_t parse(std::string_view text) noexcept {
        if (text.size() != 8) return 0;
        uint32_t value{};
        const auto end = text.data() + text.size();
        auto r = std::from_chars(text.data(), end, value, 16);
        return r.ec == std::errc{} && r.ptr == end ? value : 0;
    }

    static auto format(SlabArena& arena, uint32_t value, std::string_view prefix = {}) noexcept
        -> Expected<std::string_view> {
        if (!value) return std::string_view{};
        auto mem = arena.take(prefix.size() + 8, 1);
        if (!mem) return std::unexpected(mem.error());
        auto* out = static_cast<char*>(*mem);
        if (!prefix.empty()) std::memcpy(out, prefix.data(), prefix.size());
        for (unsigned i = 8; i; --i, value >>= 4)
            out[prefix.size() + i - 1] = "0123456789ABCDEF"[value & 15];
        return std::string_view(out, prefix.size() + 8);
    }

    // A physical deletion can leave a hole in the implicit sequence. The
    // ignorable body attribute keeps that hole reserved on a fresh open.
    auto read_retired(const Event& body) noexcept -> Expected<void> {
        for (auto [key, list] : body.attributes) {
            auto sep = key.rfind('\x1f');
            if (sep == key.npos || key.substr(0, sep) != identity_ns || key.substr(sep + 1) != "retired") continue;
            while (!list.empty()) {
                auto space = list.find_first_of(" \r\n\t");
                auto id = list.substr(0, space);
                if (!id.empty()) {
                    auto value = parse(id);
                    if (!value) return std::unexpected(InternalError::Conflict);
                    if (auto r = retired_.insert(value, true); !r) return std::unexpected(r.error());
                }
                if (space == list.npos) break;
                list.remove_prefix(space + 1);
            }
        }
        return {};
    }

    // Called for Word paragraph start events, including nested cells. Only
    // the expanded Word 2010 attribute is an identity. Preserve malformed
    // attributes verbatim instead of inserting a second copy.
    auto observe(const Event& event, std::size_t offset) noexcept -> Expected<void> {
        if (entries_.size() >= UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        Entry entry{offset, 0, event.depth, false, false};
        for (auto [name, text] : event.attributes) {
            const auto sep = name.rfind('\x1f');
            if (sep == name.npos || name.substr(0, sep) != ns || name.substr(sep + 1) != "paraId") continue;
            entry.native = true;
            entry.value = parse(text);
            if (entry.value) {
                std::memcpy(entry.spelling.data(), text.data(), entry.spelling.size());
                if (auto previous = by_id_.find(entry.value)) {
                    entries_[*previous].ambiguous = entry.ambiguous = true;
                } else if (auto r = by_id_.insert(entry.value, static_cast<uint32_t>(entries_.size())); !r) {
                    return std::unexpected(r.error());
                }
            }
            break;
        }
        return entries_.push(entry);
    }

    // Reserve missing identities only after seeing every native value. A
    // move or split materializes the reservation on that paragraph alone:
    // removing it from the unassigned sequence and reserving its value
    // leaves all the other assignments unchanged. New blocks grow upwards.
    auto finish() noexcept -> Expected<void> {
        uint32_t candidate = INT32_MAX;
        for (uint32_t i = 0; i < entries_.size(); ++i) {
            auto& entry = entries_[i];
            if (entry.native) continue;
            while (candidate && taken(candidate)) --candidate;
            if (!candidate) return std::unexpected(InternalError::Conflict);
            entry.value = candidate--;
            if (auto r = by_id_.insert(entry.value, i); !r) return std::unexpected(r.error());
        }
        return {};
    }

    auto allocate(SlabArena& arena) const noexcept -> Expected<std::string_view> {
        while (next_ <= INT32_MAX && taken(next_)) ++next_;
        if (next_ > INT32_MAX) return std::unexpected(InternalError::Conflict);
        return format(arena, next_++);
    }

    const Entry* find(uint32_t value) const noexcept {
        auto index = by_id_.find(value);
        return index ? &entries_[*index] : nullptr;
    }

    const Entry* first(std::size_t start, std::size_t end) const noexcept {
        auto begin = lower(start);
        return begin < entries_.size() && entries_[begin].offset < end ? &entries_[begin] : nullptr;
    }

    // Mark source paragraphs as the table writer carries their identity
    // forward. Content edits may remove lines, entire cells, or whole rows.
    std::span<Entry> range(std::size_t start, std::size_t end) noexcept {
        auto i = lower(start);
        return std::span<Entry>(entries_.data(), entries_.size()).subspan(i, lower(end) - i);
    }

private:
    std::size_t lower(std::size_t offset) const noexcept {
        if (!entries_.size()) return 0;
        auto base = entries_.data();
        return std::lower_bound(base, base + entries_.size(), offset,
            [](const Entry& e, std::size_t pos) { return e.offset < pos; }) - base;
    }
};

} // namespace ox::opc
