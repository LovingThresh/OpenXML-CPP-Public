#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace openxml::internal {

inline auto ValidateUtf8(std::string_view sv, std::size_t& errOffset) -> bool {
    const auto* s = reinterpret_cast<const unsigned char*>(sv.data());
    const std::size_t n = sv.size();
    std::size_t i = 0;
    while (i < n) {
        const unsigned char c = s[i];
        if (c <= 0x7F) {
            ++i;
            continue;
        }
        std::size_t len = 0;
        uint32_t cp = 0;
        uint32_t minCp = 0;
        if ((c & 0xE0) == 0xC0) {
            len = 2;
            cp = c & 0x1F;
            minCp = 0x80;
        } else if ((c & 0xF0) == 0xE0) {
            len = 3;
            cp = c & 0x0F;
            minCp = 0x800;
        } else if ((c & 0xF8) == 0xF0) {
            len = 4;
            cp = c & 0x07;
            minCp = 0x10000;
        } else {
            errOffset = i;
            return false;
        }
        if (i + len > n) {
            errOffset = i;
            return false;
        }
        for (std::size_t j = 1; j < len; ++j) {
            const unsigned char cc = s[i + j];
            if ((cc & 0xC0) != 0x80) {
                errOffset = i;
                return false;
            }
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (cp < minCp || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            errOffset = i;
            return false;
        }
        i += len;
    }
    return true;
}

}  // namespace openxml::internal
