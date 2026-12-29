/// @file Pattern.hpp
/// @brief Linear-time Thompson NFA / PikeVM regular expression engine with step and cancellation bounds.

#pragma once

#include "ox/Memory.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ox {

struct PatternLimits {
    std::size_t max_pattern_bytes = 4096;
    std::uint32_t max_states = 4096;
    std::uint32_t max_repeat = 1000;
    std::uint32_t max_group_depth = 64;
    std::uint32_t max_captures = 16;
    std::uint64_t max_steps = 1000000;
    std::size_t max_memory_bytes = 4u << 20;
    Cancel cancel{};
};

struct PatternOptions {
    bool ignore_case = false;
    bool dot_all = false;
    bool multiline = false;
};

struct PatternSpan {
    static constexpr std::size_t kUnmatched = static_cast<std::size_t>(-1);
    std::size_t begin = kUnmatched;
    std::size_t end = kUnmatched;
    [[nodiscard]] constexpr bool matched() const noexcept {
        return begin != kUnmatched && end != kUnmatched;
    }
};

struct PatternMatch {
    static constexpr std::uint32_t kMaxGroups = 16;
    std::array<PatternSpan, kMaxGroups> groups{};
    std::uint32_t group_count = 0;
    std::uint64_t steps = 0;
    bool matched = false;

    [[nodiscard]] constexpr auto span() const noexcept -> PatternSpan { return groups[0]; }
    [[nodiscard]] constexpr auto begin() const noexcept -> std::size_t { return groups[0].begin; }
    [[nodiscard]] constexpr auto end() const noexcept -> std::size_t { return groups[0].end; }
    [[nodiscard]] constexpr auto length() const noexcept -> std::size_t {
        return matched ? (groups[0].end - groups[0].begin) : 0;
    }
};

class Pattern {
    struct Program;
    Program* prog_ = nullptr;
    EnvAllocator* alloc_ = nullptr;
    Budget budget_ = Budget::decompress;
    std::size_t bytes_ = 0;

    void reset() noexcept;

public:
    Pattern() = default;
    Pattern(const Pattern&) = delete;
    auto operator=(const Pattern&) -> Pattern& = delete;
    Pattern(Pattern&& other) noexcept;
    auto operator=(Pattern&& other) noexcept -> Pattern&;
    ~Pattern();

    explicit operator bool() const noexcept { return prog_ != nullptr; }
    [[nodiscard]] auto state_count() const noexcept -> std::uint32_t;
    [[nodiscard]] auto group_count() const noexcept -> std::uint32_t;

    // Compile with optional EnvAllocator (nullptr uses standalone bounded malloc/free).
    static auto compile(std::string_view expr,
                        PatternOptions options = {},
                        const PatternLimits& limits = {},
                        EnvAllocator* alloc = nullptr,
                        Budget budget = Budget::decompress) noexcept -> Expected<Pattern>;

    // Full-string match using a capture-free Thompson NFA pass.
    auto full_match(std::string_view text,
                    const PatternLimits& limits = {},
                    EnvAllocator* alloc = nullptr,
                    Budget budget = Budget::decompress,
                    std::uint64_t* steps_out = nullptr) const noexcept -> Expected<bool>;

    // Leftmost-first search starting at or after `from` (UTF-8 byte offset).
    auto search(std::string_view text,
                std::size_t from = 0,
                const PatternLimits& limits = {},
                EnvAllocator* alloc = nullptr,
                Budget budget = Budget::decompress) const noexcept -> Expected<PatternMatch>;

    using MatchCallback = bool (*)(void* ctx, const PatternMatch& match) noexcept;

    // Linear-time non-overlapping match iteration with dead-state pruning across matches.
    auto find_all(std::string_view text,
                  void* ctx,
                  MatchCallback cb,
                  const PatternLimits& limits = {},
                  EnvAllocator* alloc = nullptr,
                  Budget budget = Budget::decompress,
                  std::uint64_t* total_steps_out = nullptr) const noexcept -> Expected<std::size_t>;
};

} // namespace ox
