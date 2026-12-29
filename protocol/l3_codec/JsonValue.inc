/// @file JsonValue.inc
/// @brief RFC 8259 JSON parser, serializer, and UTF-8 validation for protocol adapters.

#include "JsonValue.hpp"
#include "Utf8Validation.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_JSON_HAS_SSE2 1
#endif

namespace openxml::protocol {

auto ValidateUtf8(std::string_view sv, std::size_t& errOffset) -> bool {
    return utf8::ValidateUtf8(sv, errOffset);
}

void AppendUtf8Codepoint(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

namespace {

class JsonParser {
   public:
    explicit JsonParser(std::string_view src) : src_(src) {}

    [[nodiscard]] auto Parse() -> std::expected<JsonValue, JsonParseError> {
        std::size_t utf8Err = 0;
        if (!ValidateUtf8(src_, utf8Err)) {
            return std::unexpected(MakeErrorAt(utf8Err, "Invalid UTF-8 byte sequence"));
        }
        SkipWs();
        if (pos_ >= src_.size()) {
            return std::unexpected(MakeError("Empty JSON input"));
        }
        auto val = ParseValue(0);
        if (!val) {
            return std::unexpected(val.error());
        }
        SkipWs();
        if (pos_ < src_.size()) {
            return std::unexpected(MakeError("Unexpected trailing characters after JSON value"));
        }
        return val;
    }

   private:
    std::string_view src_;
    std::size_t pos_{0};
    std::size_t count_{};

    [[nodiscard]] auto MakeError(std::string msg) const -> JsonParseError { return MakeErrorAt(pos_, std::move(msg)); }

    [[nodiscard]] auto MakeErrorAt(std::size_t offset, std::string msg) const -> JsonParseError {
        std::size_t line = 1;
        std::size_t col = 1;
        const std::size_t lim = std::min(offset, src_.size());
        for (std::size_t i = 0; i < lim; ++i) {
            if (src_[i] == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
        }
        return JsonParseError{lim, line, col, std::move(msg)};
    }

    void SkipWs() {
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    [[nodiscard]] auto ParseValue(std::size_t depth) -> std::expected<JsonValue, JsonParseError> {
        if (depth > max_depth || ++count_ > max_values) {
            return std::unexpected(MakeError("JSON nesting or value limit exceeded"));
        }
        SkipWs();
        if (pos_ >= src_.size()) {
            return std::unexpected(MakeError("Unexpected end of JSON input"));
        }
        const char c = src_[pos_];
        if (c == '{') {
            return ParseObject(depth + 1);
        }
        if (c == '[') {
            return ParseArray(depth + 1);
        }
        if (c == '"') {
            auto s = ParseString();
            if (!s) {
                return std::unexpected(s.error());
            }
            return JsonValue(std::move(*s));
        }
        if (c == 't') {
            return ConsumeLiteral("true", JsonValue(true));
        }
        if (c == 'f') {
            return ConsumeLiteral("false", JsonValue(false));
        }
        if (c == 'n') {
            return ConsumeLiteral("null", JsonValue(nullptr));
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return ParseNumber();
        }
        return std::unexpected(MakeError(std::string("Unexpected token '") + c + "'"));
    }

    [[nodiscard]] auto ConsumeLiteral(std::string_view lit, JsonValue val) -> std::expected<JsonValue, JsonParseError> {
        if (src_.substr(pos_, lit.size()) != lit) {
            return std::unexpected(
                MakeError(std::string("Invalid literal near '") + std::string(src_.substr(pos_, 8)) + "'"));
        }
        pos_ += lit.size();
        return val;
    }

    [[nodiscard]] auto ParseHex4(uint32_t& out) -> bool {
        if (pos_ + 4 > src_.size()) {
            return false;
        }
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = src_[pos_++];
            out <<= 4;
            if (c >= '0' && c <= '9') {
                out |= static_cast<uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                out |= static_cast<uint32_t>(10 + c - 'a');
            } else if (c >= 'A' && c <= 'F') {
                out |= static_cast<uint32_t>(10 + c - 'A');
            } else {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] auto ParseString() -> std::expected<std::string, JsonParseError> {
        if (pos_ >= src_.size() || src_[pos_] != '"') {
            return std::unexpected(MakeError("Expected opening '\"'"));
        }
        ++pos_;
        const std::size_t start = pos_;
        const char* data = src_.data();
        const std::size_t n = src_.size();
#if defined(OX_JSON_HAS_SSE2)
        const __m128i c_quote = _mm_set1_epi8('"');
        const __m128i c_bs = _mm_set1_epi8('\\');
        const __m128i c_ctrl = _mm_set1_epi8(0x20);
        while (pos_ + 16 <= n) {
            const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data + pos_));
            const __m128i m = _mm_or_si128(
                _mm_or_si128(_mm_cmpeq_epi8(v, c_quote), _mm_cmpeq_epi8(v, c_bs)),
                _mm_andnot_si128(_mm_cmpgt_epi8(v, _mm_set1_epi8(0x1F)), _mm_cmpgt_epi8(c_ctrl, v)));
            const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(m));
            if (!mask) {
                pos_ += 16;
                continue;
            }
            const unsigned off = static_cast<unsigned>(std::countr_zero(mask));
            const std::size_t at = pos_ + off;
            const char ch = data[at];
            if (ch == '"') {
                pos_ = at + 1;
                return std::string(data + start, at - start);
            }
            pos_ = at;
            break;
        }
#endif
        std::size_t clean_end = pos_;
        while (pos_ < n) {
            const char ch = data[pos_];
            if (ch == '"') {
                const std::size_t end = pos_++;
                return std::string(data + start, end - start);
            }
            if (static_cast<unsigned char>(ch) < 0x20) {
                return std::unexpected(MakeError("Unescaped control character in string"));
            }
            if (ch == '\\') {
                clean_end = pos_;
                break;
            }
            ++pos_;
        }
        if (pos_ >= n) {
            return std::unexpected(MakeError("Unterminated JSON string"));
        }
        std::string out(data + start, clean_end - start);
        std::size_t span_start = pos_;
        while (pos_ < n) {
            const char ch = data[pos_++];
            if (ch == '"') {
                if (pos_ - 1 > span_start) out.append(data + span_start, (pos_ - 1) - span_start);
                return out;
            }
            if (static_cast<unsigned char>(ch) < 0x20) {
                return std::unexpected(MakeError("Unescaped control character in string"));
            }
            if (ch != '\\') {
                continue;
            }
            if (pos_ - 1 > span_start) out.append(data + span_start, (pos_ - 1) - span_start);
            if (pos_ >= n) {
                return std::unexpected(MakeError("Unterminated escape"));
            }
            const char esc = data[pos_++];
            switch (esc) {
            case '"':
                out.push_back('"');
                break;
            case '\\':
                out.push_back('\\');
                break;
            case '/':
                out.push_back('/');
                break;
            case 'b':
                out.push_back('\b');
                break;
            case 'f':
                out.push_back('\f');
                break;
            case 'n':
                out.push_back('\n');
                break;
            case 'r':
                out.push_back('\r');
                break;
            case 't':
                out.push_back('\t');
                break;
            case 'u': {
                uint32_t u1 = 0;
                if (!ParseHex4(u1)) {
                    return std::unexpected(MakeError("Invalid \\uXXXX escape"));
                }
                if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                    if (pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        uint32_t u2 = 0;
                        if (!ParseHex4(u2) || u2 < 0xDC00 || u2 > 0xDFFF) {
                            return std::unexpected(MakeError("Invalid UTF-16 low surrogate"));
                        }
                        const uint32_t cp = 0x10000 + (((u1 - 0xD800) << 10) | (u2 - 0xDC00));
                        AppendUtf8Codepoint(out, cp);
                    } else {
                        return std::unexpected(MakeError("Unpaired high surrogate in JSON string"));
                    }
                } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
                    return std::unexpected(MakeError("Unpaired low surrogate in JSON string"));
                } else {
                    AppendUtf8Codepoint(out, u1);
                }
                break;
            }
            default:
                return std::unexpected(MakeError("Unknown escape character"));
            }
            span_start = pos_;
        }
        return std::unexpected(MakeError("Unterminated JSON string"));
    }

    [[nodiscard]] auto ParseNumber() -> std::expected<JsonValue, JsonParseError> {
        const std::size_t start = pos_;
        if (src_[pos_] == '-') {
            ++pos_;
        }
        if (pos_ >= src_.size()) {
            return std::unexpected(MakeError("Invalid number"));
        }
        if (src_[pos_] == '0') {
            ++pos_;
            if (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                return std::unexpected(MakeError("Leading zeros are not allowed in JSON numbers"));
            }
        } else if (src_[pos_] >= '1' && src_[pos_] <= '9') {
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                ++pos_;
            }
        } else {
            return std::unexpected(MakeError("Expected digit in JSON number"));
        }
        bool isFloat = false;
        if (pos_ < src_.size() && src_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                return std::unexpected(MakeError("Expected digit after '.'"));
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                ++pos_;
            }
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) {
                ++pos_;
            }
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                return std::unexpected(MakeError("Expected exponent digit"));
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                ++pos_;
            }
        }
        const std::string_view token = src_.substr(start, pos_ - start);
        if (!isFloat) {
            int64_t ival = 0;
            const auto res = std::from_chars(token.data(), token.data() + token.size(), ival);
            if (res.ec == std::errc{} && res.ptr == token.data() + token.size()) {
                return JsonValue(ival);
            }
            uint64_t uval{};
            if (std::from_chars(token.data(), token.data() + token.size(), uval).ec == std::errc{})
                return JsonValue(uval);
            return std::unexpected(MakeError("Integer out of range"));
        }
        double dval = 0.0;
        const auto dres = openxml::numeric::from_chars(token.data(), token.data() + token.size(), dval);
        if (dres.ec != std::errc{} || !std::isfinite(dval)) {
            return std::unexpected(MakeError("Number out of range"));
        }
        return JsonValue(dval);
    }

    [[nodiscard]] auto ParseArray(std::size_t depth) -> std::expected<JsonValue, JsonParseError> {
        ++pos_;
        JsonArray arr;
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            return JsonValue(std::move(arr));
        }
        for (;;) {
            auto elem = ParseValue(depth);
            if (!elem) {
                return std::unexpected(elem.error());
            }
            arr.push_back(std::move(*elem));
            SkipWs();
            if (pos_ >= src_.size()) {
                return std::unexpected(MakeError("Unterminated JSON array"));
            }
            if (src_[pos_] == ']') {
                ++pos_;
                return JsonValue(std::move(arr));
            }
            if (src_[pos_] != ',') {
                return std::unexpected(MakeError("Expected ',' or ']' in array"));
            }
            ++pos_;
        }
    }

    [[nodiscard]] static auto HashObjectKey(std::string_view s) noexcept -> std::uint64_t {
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    [[nodiscard]] auto ParseObject(std::size_t depth) -> std::expected<JsonValue, JsonParseError> {
        ++pos_;
        JsonValue obj = JsonValue::MakeObject();
        auto* ov = obj.AsObjectPtr();
        std::vector<std::uint32_t> buckets; // 1-based index into *ov, 0 = empty
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            return obj;
        }
        for (;;) {
            SkipWs();
            auto key = ParseString();
            if (!key) {
                return std::unexpected(key.error());
            }
            SkipWs();
            if (pos_ >= src_.size() || src_[pos_] != ':') {
                return std::unexpected(MakeError("Expected ':' after object key"));
            }
            ++pos_;
            auto val = ParseValue(depth);
            if (!val) {
                return std::unexpected(val.error());
            }
            if (buckets.empty() && ov->size() < 16) {
                for (const auto& kv : *ov) {
                    if (kv.first == *key) return std::unexpected(MakeError("Duplicate JSON object key"));
                }
            } else {
                if (buckets.empty() || (ov->size() + 1) * 2 > buckets.size()) {
                    const std::size_t next_cap = buckets.empty() ? 64u : buckets.size() * 2u;
                    buckets.assign(next_cap, 0u);
                    const std::size_t mask = next_cap - 1u;
                    for (std::size_t i = 0; i < ov->size(); ++i) {
                        std::size_t slot = static_cast<std::size_t>(HashObjectKey((*ov)[i].first)) & mask;
                        while (buckets[slot] != 0) slot = (slot + 1u) & mask;
                        buckets[slot] = static_cast<std::uint32_t>(i + 1u);
                    }
                }
                const std::size_t mask = buckets.size() - 1u;
                std::size_t slot = static_cast<std::size_t>(HashObjectKey(*key)) & mask;
                while (buckets[slot] != 0) {
                    if ((*ov)[buckets[slot] - 1u].first == *key) {
                        return std::unexpected(MakeError("Duplicate JSON object key"));
                    }
                    slot = (slot + 1u) & mask;
                }
                buckets[slot] = static_cast<std::uint32_t>(ov->size() + 1u);
            }
            ov->emplace_back(std::move(*key), std::move(*val));
            SkipWs();
            if (pos_ >= src_.size()) {
                return std::unexpected(MakeError("Unterminated JSON object"));
            }
            if (src_[pos_] == '}') {
                ++pos_;
                return obj;
            }
            if (src_[pos_] != ',') {
                return std::unexpected(MakeError("Expected ',' or '}' in object"));
            }
            ++pos_;
        }
    }
};

void AppendJsonString(std::string& out, std::string_view sv) {
    out.push_back('"');
    for (const char raw : sv) {
        const auto ch = static_cast<unsigned char>(raw);
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (ch < 0x20) {
                static constexpr char kHex[] = "0123456789abcdef";
                out += "\\u00";
                out.push_back(kHex[(ch >> 4) & 0x0F]);
                out.push_back(kHex[ch & 0x0F]);
            } else {
                out.push_back(static_cast<char>(ch));
            }
            break;
        }
    }
    out.push_back('"');
}

void DumpJsonImpl(const JsonValue& v, std::string& out, bool canonicalSortKeys) {
    if (v.IsNull()) {
        out += "null";
        return;
    }
    if (v.IsBool()) {
        out += v.AsBool() ? "true" : "false";
        return;
    }
    if (const auto* bytes = std::get_if<Bytes>(&v.value)) {
        static constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        out.push_back('"');
        unsigned bits = 0, count = 0;
        for (unsigned char c : bytes->data) {
            bits = bits << 8 | c;
            count += 8;
            while (count >= 6) {
                count -= 6;
                out.push_back(digits[(bits >> count) & 63]);
            }
        }
        if (count) {
            out.push_back(digits[(bits << (6 - count)) & 63]);
            out.append(3 - count / 2, '=');
        }
        out.push_back('"');
        return;
    }
    if (const auto* u = std::get_if<uint64_t>(&v.value)) {
        out += std::to_string(*u);
        return;
    }
    if (const auto* iv = std::get_if<int64_t>(&v.value)) {
        char buf[32]{};
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), *iv);
        out.append(buf, ptr);
        return;
    }
    if (const auto* dv = std::get_if<double>(&v.value)) {
        if (!std::isfinite(*dv)) {
            out += "null";
            return;
        }
        char buf[64]{};
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), *dv);
        out.append(buf, ptr);
        if (std::find_if(buf, ptr, [](char c) { return c == '.' || c == 'e' || c == 'E'; }) == ptr)
            out += ".0";
        return;
    }
    if (const auto* sv = std::get_if<std::string>(&v.value)) {
        AppendJsonString(out, *sv);
        return;
    }
    if (const auto* av = v.AsArrayPtr()) {
        out.push_back('[');
        for (std::size_t i = 0; i < av->size(); ++i) {
            if (i > 0) {
                out.push_back(',');
            }
            DumpJsonImpl((*av)[i], out, canonicalSortKeys);
        }
        out.push_back(']');
        return;
    }
    if (const auto* ov = v.AsObjectPtr()) {
        out.push_back('{');
        if (!canonicalSortKeys) {
            for (std::size_t i = 0; i < ov->size(); ++i) {
                if (i > 0) {
                    out.push_back(',');
                }
                AppendJsonString(out, (*ov)[i].first);
                out.push_back(':');
                DumpJsonImpl((*ov)[i].second, out, false);
            }
        } else {
            std::vector<const std::pair<std::string, JsonValue>*> items;
            items.reserve(ov->size());
            for (const auto& kv : *ov) {
                items.push_back(&kv);
            }
            std::sort(items.begin(), items.end(), [](const auto* a, const auto* b) { return a->first < b->first; });
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (i > 0) {
                    out.push_back(',');
                }
                AppendJsonString(out, items[i]->first);
                out.push_back(':');
                DumpJsonImpl(items[i]->second, out, true);
            }
        }
        out.push_back('}');
    }
}

}  // namespace

auto DumpJson(const JsonValue& v, bool canonicalSortKeys) -> std::string {
    std::string out;
    out.reserve(256);
    DumpJsonImpl(v, out, canonicalSortKeys);
    return out;
}

auto ParseJson(std::string_view src) -> std::expected<JsonValue, JsonParseError> {
    return JsonParser(src).Parse();
}

auto EscapeJsonPointerToken(std::string_view token) -> std::string {
    std::string out;
    out.reserve(token.size());
    for (char c : token) {
        if (c == '~') {
            out += "~0";
        } else if (c == '/') {
            out += "~1";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

}  // namespace openxml::protocol
