#pragma once

#include "ox/Engine.hpp"
#include <bit>
#include <charconv>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#endif

namespace ox {
inline bool preserve_space(Text s) noexcept {
    constexpr Text spaces = " \t\r\n";
    return !s.empty() && (spaces.contains(s.front()) || spaces.contains(s.back()));
}

class Writer {
    String bytes_;
    bool ok_ = true;
public:
    explicit Writer(Environment& env) : bytes_(env.memory, Budget::staging) {}
    void reserve(std::size_t bytes) noexcept {
        if (ok_ && !bytes_.reserve(bytes)) ok_ = false;
    }
    auto operator<<(Text t) noexcept -> Writer& {
        if (ok_ && !t.empty() && !bytes_.append(t.data(), t.size())) ok_ = false;
        return *this;
    }
    template<class T> requires std::is_arithmetic_v<T>
    auto operator<<(T n) noexcept -> Writer& {
        if (!ok_) return *this;
        char buffer[64];
        auto [end, ec] = std::to_chars(buffer, buffer+sizeof(buffer), n);
        if (ec != std::errc{}) { ok_ = false; return *this; }
        if (!bytes_.append(buffer, static_cast<std::size_t>(end - buffer))) ok_ = false;
        return *this;
    }
    void escape(Text s) noexcept {
        if (s.empty()) return;
        const char* p = s.data();
        const char* end = p + s.size();
        const char* span_start = p;
        auto emit_special = [&](const char* at) noexcept {
            if (at > span_start && !bytes_.append(span_start, static_cast<std::size_t>(at - span_start))) {
                ok_ = false;
                return;
            }
            const char ch = *at;
            if (ch == '&') *this << "&amp;";
            else if (ch == '<') *this << "&lt;";
            else *this << "&gt;";
            span_start = at + 1;
        };
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
        const __m128i amp = _mm_set1_epi8('&');
        const __m128i lt = _mm_set1_epi8('<');
        const __m128i gt = _mm_set1_epi8('>');
        while (ok_ && static_cast<std::size_t>(end - p) >= 16) {
            const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
            const __m128i m = _mm_or_si128(
                _mm_or_si128(_mm_cmpeq_epi8(v, amp), _mm_cmpeq_epi8(v, lt)),
                _mm_cmpeq_epi8(v, gt));
            unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(m));
            if (!mask) {
                p += 16;
                continue;
            }
            const unsigned offset = static_cast<unsigned>(std::countr_zero(mask));
            emit_special(p + offset);
            p += offset + 1;
        }
#endif
        while (ok_ && p < end) {
            const char ch = *p;
            if (ch == '&' || ch == '<' || ch == '>') emit_special(p);
            ++p;
        }
        if (ok_ && end > span_start && !bytes_.append(span_start, static_cast<std::size_t>(end - span_start))) {
            ok_ = false;
        }
    }
    void escape_attr(Text value) noexcept {
        if (value.empty()) return;
        const char* p = value.data();
        const char* end = p + value.size();
        const char* span_start = p;
        for (; p < end && ok_; ++p) {
            const char ch = *p;
            Text rep;
            switch (ch) {
            case '&': rep = "&amp;"; break;
            case '<': rep = "&lt;"; break;
            case '>': rep = "&gt;"; break;
            case '"': rep = "&quot;"; break;
            case '\r': rep = "&#13;"; break;
            case '\n': rep = "&#10;"; break;
            case '\t': rep = "&#9;"; break;
            default: continue;
            }
            if (p > span_start && !bytes_.append(span_start, static_cast<std::size_t>(p - span_start))) {
                ok_ = false;
                return;
            }
            *this << rep;
            span_start = p + 1;
        }
        if (ok_ && end > span_start && !bytes_.append(span_start, static_cast<std::size_t>(end - span_start))) {
            ok_ = false;
        }
    }
    void escape_cell(Text value) noexcept {
        // Excel cell text must round-trip CR and CRLF through XML end-of-line normalization.
        for (;;) {
            const auto cr = value.find('\r');
            escape(value.substr(0, cr));
            if (cr == Text::npos || !ok_) return;
            *this << "&#13;";
            value.remove_prefix(cr + 1);
        }
    }
    auto good() const noexcept -> bool { return ok_; }
    auto size() const noexcept -> std::size_t { return bytes_.size(); }
    void clear() noexcept { bytes_.clear(); ok_ = true; }
    auto text() const noexcept -> Text { return bytes_.size() ? Text{bytes_.data(), bytes_.size()} : Text{}; }
};
} // namespace ox
