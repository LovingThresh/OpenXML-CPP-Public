#pragma once

#include <openxml/compat/Charconv.hpp>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include "openxml/core/OpenXmlElement.hpp"

namespace openxml::core::detail {

inline constexpr std::string_view strictPresentation = "http://purl.oclc.org/ooxml/presentationml/main";
inline constexpr std::string_view strictSpreadsheet = "http://purl.oclc.org/ooxml/spreadsheetml/main";
inline constexpr std::string_view strictSpreadsheetDrawing =
    "http://purl.oclc.org/ooxml/drawingml/spreadsheetDrawing";
inline constexpr std::string_view strictChart = "http://purl.oclc.org/ooxml/drawingml/chart";
inline constexpr std::string_view strictDrawing = "http://purl.oclc.org/ooxml/drawingml/main";
inline constexpr std::string_view strictRelationships = "http://purl.oclc.org/ooxml/officeDocument/relationships";

inline auto IsPercentage(const OpenXmlElement& element) -> bool {
    const auto type = element.GetMetadata().typeName.typeName_;
    return type == "CT_Percentage" || type == "CT_FixedPercentage" || type == "CT_PositivePercentage" ||
           type == "CT_PositiveFixedPercentage";
}

// The generated DrawingML DOM uses thousandths of a percent.
inline auto ParsePercentage(std::string_view text) -> std::optional<std::int32_t> {
    text.remove_suffix(1);
    if (text.starts_with('+'))
        text.remove_prefix(1);
    double percent{};
    const auto end = text.data() + text.size();
    const auto result = openxml::numeric::from_chars(text.data(), end, percent, std::chars_format::fixed);
    const auto scaled = std::round(percent * 1000);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(scaled) ||
        scaled < std::numeric_limits<std::int32_t>::min() || scaled > std::numeric_limits<std::int32_t>::max())
        return std::nullopt;
    return static_cast<std::int32_t>(scaled);
}

inline auto StrictPercentage(const OpenXmlElement& element) -> std::optional<std::string> {
    if (element.GetPrefix() != "a" || !IsPercentage(element) || element.LookupNamespace("a") != strictDrawing)
        return std::nullopt;
    const auto value = element.GetAttribute("val");
    if (value.empty())
        return std::nullopt;
    std::string digits(value);
    const auto sign = digits.starts_with('-') ? 1u : 0u;
    if (digits.size() < sign + 4)
        digits.insert(sign, sign + 4 - digits.size(), '0');
    digits.insert(digits.size() - 3, 1, '.');
    while (digits.back() == '0')
        digits.pop_back();
    if (digits.back() == '.')
        digits.pop_back();
    return digits + '%';
}

}  // namespace openxml::core::detail
