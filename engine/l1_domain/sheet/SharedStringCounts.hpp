#pragma once

#include <charconv>
#include <cstdint>
#include <string_view>

namespace ox::sheet {
// SpreadsheetML count is the total number of t="s" cells across all sheets.
// The distinct count comes from the index that assigned the cell ids.
struct SharedStringCounts {
    std::uint32_t references{};

    [[nodiscard]] bool reference() noexcept {
        if (references == UINT32_MAX) return false;
        ++references;
        return true;
    }

    auto header(std::uint32_t distinct, char (&buffer)[192]) const noexcept -> std::string_view {
        constexpr std::string_view prefix =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count=")";
        constexpr std::string_view middle = R"(" uniqueCount=")";
        static_assert(prefix.size() + middle.size() + 2 * 10 + 2 <= 192);
        auto* p = buffer;
        for (char c : prefix) *p++ = c;
        p = std::to_chars(p, buffer + 192, references).ptr;
        for (char c : middle) *p++ = c;
        p = std::to_chars(p, buffer + 192, distinct).ptr;
        *p++ = '"';
        *p++ = '>';
        return {buffer, static_cast<std::size_t>(p - buffer)};
    }
};
} // namespace ox::sheet
