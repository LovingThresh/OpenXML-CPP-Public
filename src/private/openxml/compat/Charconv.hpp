#pragma once

#include <charconv>
#include <concepts>
#if defined(__EMSCRIPTEN__)
#include <fast_float/fast_float.h>
#endif

namespace openxml::numeric {
#if !defined(__EMSCRIPTEN__)
using std::from_chars;
#else
// Emscripten 3.1.74's libc++ only implements integer from_chars. Keep the
// bounded, locale-independent parse and exact rounding for subnormal values.
template<std::integral Int>
    requires (!std::same_as<Int, bool>)
inline auto from_chars(const char* first, const char* last, Int& out, int base = 10) noexcept
    -> std::from_chars_result {
    return std::from_chars(first, last, out, base);
}

template<std::floating_point Float>
inline auto from_chars(const char* first, const char* last, Float& out,
                       std::chars_format format = std::chars_format::general) noexcept
    -> std::from_chars_result {
    Float parsed{};
    const auto result = fast_float::from_chars(first, last, parsed,
        format == std::chars_format::fixed ? fast_float::chars_format::fixed : fast_float::chars_format::general);
    if (result.ec == std::errc{}) out = parsed;
    return {result.ptr, result.ec};
}
#endif
} // namespace openxml::numeric
