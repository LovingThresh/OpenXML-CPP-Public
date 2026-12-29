#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_JSON_HAS_SSE2 1
#endif

namespace openxml::protocol::utf8 {

inline auto ValidateUtf8(std::string_view sv, std::size_t& errOffset) -> bool {
    const auto* s = reinterpret_cast<const unsigned char*>(sv.data());
    const std::size_t n = sv.size();
    std::size_t i = 0;
    while (i < n) {
#if defined(OX_JSON_HAS_SSE2)
        if (s[i] <= 0x7Fu) {
            while (i + 64 <= n) {
                const __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i));
                const __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i + 16));
                const __m128i v2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i + 32));
                const __m128i v3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i + 48));
                if (_mm_movemask_epi8(_mm_or_si128(_mm_or_si128(v0, v1), _mm_or_si128(v2, v3))) == 0) {
                    i += 64;
                    continue;
                }
                break;
            }
            while (i + 32 <= n) {
                const __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i));
                const __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i + 16));
                if (_mm_movemask_epi8(_mm_or_si128(v0, v1)) == 0) {
                    i += 32;
                    continue;
                }
                break;
            }
            if (i + 16 <= n) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + i));
                if (_mm_movemask_epi8(v) == 0) {
                    i += 16;
                    continue;
                }
            }
            if (i >= n) break;
        }
#endif
        const unsigned char c = s[i];
        if (c <= 0x7F) {
            ++i;
            continue;
        }
        // Tight fast path for 3-byte BMP UTF-8 sequences (CJK/Hangul/Kana, excluding E0/ED/EF).
        if ((c >= 0xE1u && c <= 0xECu) || c == 0xEEu) {
            if (i + 3u > n || (s[i + 1] & 0xC0u) != 0x80u || (s[i + 2] & 0xC0u) != 0x80u) {
                errOffset = i;
                return false;
            }
            i += 3u;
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

}  // namespace openxml::protocol::utf8
