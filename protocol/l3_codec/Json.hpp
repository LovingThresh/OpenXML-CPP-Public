#pragma once
#include "Wire.hpp"
#include "Utf8Validation.hpp"

#include <openxml/compat/Charconv.hpp>
#include <openxml/c/openxml_abi.h>
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_JSON_CURSOR_HAS_SSE2 1
#endif

namespace openxml::protocol {
struct Storage {
    struct Owned {
        void* ptr{};
        void (*destroy)(void*) noexcept {};
    };
    std::vector<Owned> allocations;
    std::vector<std::unique_ptr<std::string>> strings;
    Storage() = default;
    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&& other) noexcept
        : allocations(std::move(other.allocations)), strings(std::move(other.strings)) {
        other.allocations.clear();
    }
    Storage& operator=(Storage&& other) noexcept {
        if (this != &other) {
            release();
            allocations = std::move(other.allocations);
            strings = std::move(other.strings);
            other.allocations.clear();
        }
        return *this;
    }
    ~Storage() { release(); }
    void release() noexcept {
        for (auto it = allocations.rbegin(); it != allocations.rend(); ++it) {
            if (it->ptr && it->destroy) it->destroy(it->ptr);
        }
        allocations.clear();
    }
    template<class T> T* make(size_t n) {
        auto* p = new T[n]();
        allocations.push_back({p, [](void* q) noexcept { delete[] static_cast<T*>(q); }});
        return p;
    }
    template<class T> auto make_vec(size_t reserve_hint = 0) -> std::vector<T>& {
        auto* p = new std::vector<T>();
        if (reserve_hint) p->reserve(reserve_hint);
        allocations.push_back({p, [](void* q) noexcept { delete static_cast<std::vector<T>*>(q); }});
        return *p;
    }
    auto intern_string(std::string&& s) -> std::string_view {
        strings.push_back(std::make_unique<std::string>(std::move(s)));
        return *strings.back();
    }
};

class JsonCursor {
    const char* data_;
    size_t len_;
    size_t pos_{0};
    size_t values_{1}; // The root is already counted.
    int depth_{0};
    bool ok_{true};

    struct DepthGuard {
        int& depth;
        explicit DepthGuard(int& d) noexcept : depth(d) { ++depth; }
        ~DepthGuard() { --depth; }
    };

    auto parse_hex4(uint32_t& out) noexcept -> bool {
        if (pos_ + 4 > len_) return false;
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = data_[pos_++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(10 + c - 'a');
            else if (c >= 'A' && c <= 'F') out |= static_cast<uint32_t>(10 + c - 'A');
            else return false;
        }
        return true;
    }

    auto consume_lit(std::string_view lit) noexcept -> bool {
        if (len_ - pos_ < lit.size() || std::char_traits<char>::compare(data_ + pos_, lit.data(), lit.size()) != 0) {
            return false;
        }
        pos_ += lit.size();
        return true;
    }

    auto scan_number_token(bool& is_float, std::string_view& token) noexcept -> bool {
        skip_ws();
        const size_t start = pos_;
        if (pos_ < len_ && data_[pos_] == '-') ++pos_;
        if (pos_ >= len_) return false;
        if (data_[pos_] == '0') {
            ++pos_;
            if (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') return false;
        } else if (data_[pos_] >= '1' && data_[pos_] <= '9') {
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        } else {
            return false;
        }
        is_float = false;
        if (pos_ < len_ && data_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (pos_ >= len_ || data_[pos_] < '0' || data_[pos_] > '9') return false;
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        }
        if (pos_ < len_ && (data_[pos_] == 'e' || data_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < len_ && (data_[pos_] == '+' || data_[pos_] == '-')) ++pos_;
            if (pos_ >= len_ || data_[pos_] < '0' || data_[pos_] > '9') return false;
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        }
        token = std::string_view(data_ + start, pos_ - start);
        return true;
    }

#if defined(_MSC_VER)
    __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
    __attribute__((noinline))
#endif
    auto read_string_escaped(size_t start, size_t clean_end, std::string_view& out, Storage& storage) -> bool {
        std::string buf(data_ + start, clean_end - start);
        size_t span_start = pos_;
        while (pos_ < len_) {
            const char ch = data_[pos_++];
            if (ch == '"') {
                if (pos_ - 1 > span_start) buf.append(data_ + span_start, (pos_ - 1) - span_start);
                out = storage.intern_string(std::move(buf));
                return true;
            }
            if (static_cast<unsigned char>(ch) < 0x20) return false;
            if (ch != '\\') continue;
            if (pos_ - 1 > span_start) buf.append(data_ + span_start, (pos_ - 1) - span_start);
            if (pos_ >= len_) return false;
            switch (data_[pos_++]) {
            case '"': buf.push_back('"'); break;
            case '\\': buf.push_back('\\'); break;
            case '/': buf.push_back('/'); break;
            case 'b': buf.push_back('\b'); break;
            case 'f': buf.push_back('\f'); break;
            case 'n': buf.push_back('\n'); break;
            case 'r': buf.push_back('\r'); break;
            case 't': buf.push_back('\t'); break;
            case 'u': {
                uint32_t u1 = 0;
                if (!parse_hex4(u1)) return false;
                if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                    if (pos_ + 2 <= len_ && data_[pos_] == '\\' && data_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        uint32_t u2 = 0;
                        if (!parse_hex4(u2) || u2 < 0xDC00 || u2 > 0xDFFF) return false;
                        const uint32_t cp = 0x10000 + (((u1 - 0xD800) << 10) | (u2 - 0xDC00));
                        AppendUtf8Codepoint(buf, cp);
                    } else {
                        return false;
                    }
                } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
                    return false;
                } else {
                    AppendUtf8Codepoint(buf, u1);
                }
                break;
            }
            default:
                return false;
            }
            span_start = pos_;
        }
        return false;
    }

    auto read_string_at_quote(std::string_view& out, Storage& storage) -> bool {
        ++pos_;
        const size_t start = pos_;
#if defined(OX_JSON_CURSOR_HAS_SSE2)
        if (pos_ + 16 <= len_) [[likely]] {
            const __m128i c_quote = _mm_set1_epi8('"');
            const __m128i c_bs = _mm_set1_epi8('\\');
            const __m128i c_low = _mm_set1_epi8(0x1F);
            const __m128i zero = _mm_setzero_si128();
            {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data_ + pos_));
                const __m128i m = _mm_or_si128(
                    _mm_or_si128(_mm_cmpeq_epi8(v, c_quote), _mm_cmpeq_epi8(v, c_bs)),
                    _mm_cmpeq_epi8(_mm_subs_epu8(v, c_low), zero));
                const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(m));
                if (mask) [[likely]] {
                    const size_t at = pos_ + static_cast<unsigned>(std::countr_zero(mask));
                    const char ch = data_[at];
                    if (ch == '"') [[likely]] {
                        out = std::string_view(data_ + start, at - start);
                        pos_ = at + 1;
                        return true;
                    }
                    if (ch != '\\') return false;
                    pos_ = at;
                    return read_string_escaped(start, at, out, storage);
                }
                pos_ += 16;
            }
            while (pos_ + 16 <= len_) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data_ + pos_));
                const __m128i m = _mm_or_si128(
                    _mm_or_si128(_mm_cmpeq_epi8(v, c_quote), _mm_cmpeq_epi8(v, c_bs)),
                    _mm_cmpeq_epi8(_mm_subs_epu8(v, c_low), zero));
                const unsigned mask = static_cast<unsigned>(_mm_movemask_epi8(m));
                if (!mask) {
                    pos_ += 16;
                    continue;
                }
                const size_t at = pos_ + static_cast<unsigned>(std::countr_zero(mask));
                const char ch = data_[at];
                if (ch == '"') {
                    out = std::string_view(data_ + start, at - start);
                    pos_ = at + 1;
                    return true;
                }
                if (ch != '\\') return false;
                pos_ = at;
                return read_string_escaped(start, at, out, storage);
            }
        }
#endif
        while (pos_ < len_) {
            const char ch = data_[pos_];
            if (ch == '"') {
                out = std::string_view(data_ + start, pos_ - start);
                ++pos_;
                return true;
            }
            if (static_cast<unsigned char>(ch) < 0x20) return false;
            if (ch == '\\') {
                return read_string_escaped(start, pos_, out, storage);
            }
            ++pos_;
        }
        return false;
    }

public:
    explicit JsonCursor(std::string_view src) noexcept : data_(src.data()), len_(src.size()) {
        size_t err = 0;
        ok_ = utf8::ValidateUtf8(src, err);
    }

    [[nodiscard]] auto ok() const noexcept -> bool { return ok_; }
    [[nodiscard]] auto remaining() const noexcept -> size_t { return len_ - pos_; }

    void skip_ws() noexcept {
        if (pos_ < len_ && static_cast<unsigned char>(data_[pos_]) > 0x20u) [[likely]] return;
        while (pos_ < len_) {
            const char c = data_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
            else break;
        }
    }

    auto expect_eof() noexcept -> bool {
        skip_ws();
        return ok_ && pos_ == len_;
    }

    auto read_string(std::string_view& out, Storage& storage) -> bool {
        skip_ws();
        if (pos_ >= len_ || data_[pos_] != '"') return false;
        return read_string_at_quote(out, storage);
    }

    auto read_str(openxml_str_t& out, Storage& storage) -> bool {
        std::string_view sv;
        if (!read_string(sv, storage) || sv.size() > UINT32_MAX) return false;
        out.ptr = sv.data();
        out.byte_len = static_cast<uint32_t>(sv.size());
        return true;
    }

    template<std::integral T>
    auto read_int(T& out) noexcept -> bool {
        skip_ws();
        size_t p = pos_;
        if (p < len_) {
            bool neg = false;
            if (data_[p] == '-') {
                neg = true;
                ++p;
            }
            if (p < len_) {
                const unsigned char first = static_cast<unsigned char>(data_[p]);
                if (first == '0') {
                    ++p;
                    const char next = (p < len_) ? data_[p] : '\0';
                    if (next != '.' && next != 'e' && next != 'E' && !(next >= '0' && next <= '9')) {
                        if (!std::in_range<T>(0)) return false;
                        pos_ = p;
                        out = static_cast<T>(0);
                        return true;
                    }
                } else if (first >= '1' && first <= '9') {
                    int64_t acc = static_cast<int64_t>(first - '0');
                    ++p;
                    size_t digits = 1;
                    while (p < len_ && digits < 18) {
                        const unsigned char c = static_cast<unsigned char>(data_[p]);
                        if (c < '0' || c > '9') break;
                        acc = acc * 10 + static_cast<int64_t>(c - '0');
                        ++digits;
                        ++p;
                    }
                    const char next = (p < len_) ? data_[p] : '\0';
                    if (next != '.' && next != 'e' && next != 'E' && !(next >= '0' && next <= '9')) {
                        const int64_t ival = neg ? -acc : acc;
                        if (!std::in_range<T>(ival)) return false;
                        pos_ = p;
                        out = static_cast<T>(ival);
                        return true;
                    }
                }
            }
        }
        bool is_float = false;
        std::string_view token;
        if (!scan_number_token(is_float, token) || is_float) return false;
        int64_t ival = 0;
        const auto res = std::from_chars(token.data(), token.data() + token.size(), ival);
        if (res.ec != std::errc{} || res.ptr != token.data() + token.size() || !std::in_range<T>(ival)) {
            return false;
        }
        out = static_cast<T>(ival);
        return true;
    }

    auto read_double(double& out) noexcept -> bool {
        skip_ws();
        const size_t start = pos_;
        size_t p = start;
        bool neg = false;
        if (p < len_ && data_[p] == '-') {
            neg = true;
            ++p;
        }
        if (p < len_) {
            const unsigned char first = static_cast<unsigned char>(data_[p]);
            if (first == '0') {
                ++p;
                const char next = (p < len_) ? data_[p] : '\0';
                if (next != '.' && next != 'e' && next != 'E' && !(next >= '0' && next <= '9')) {
                    pos_ = p;
                    out = neg ? -0.0 : 0.0;
                    return true;
                }
            } else if (first >= '1' && first <= '9') {
                uint64_t acc = static_cast<uint64_t>(first - '0');
                ++p;
                size_t digits = 1;
                while (p < len_ && digits < 15) {
                    const unsigned char c = static_cast<unsigned char>(data_[p]);
                    if (c < '0' || c > '9') break;
                    acc = acc * 10u + static_cast<uint64_t>(c - '0');
                    ++digits;
                    ++p;
                }
                const char next = (p < len_) ? data_[p] : '\0';
                if (next != '.' && next != 'e' && next != 'E' && !(next >= '0' && next <= '9')) {
                    pos_ = p;
                    out = neg ? -static_cast<double>(acc) : static_cast<double>(acc);
                    return true;
                }
            }
        }
        bool is_float = false;
        std::string_view token;
        if (!scan_number_token(is_float, token)) return false;
        double dval = 0.0;
        const auto res = openxml::numeric::from_chars(token.data(), token.data() + token.size(), dval);
        if (res.ec != std::errc{} || !std::isfinite(dval)) return false;
        out = dval;
        return true;
    }

    auto read_tribool(uint8_t& out) noexcept -> bool {
        skip_ws();
        if (consume_lit("true")) {
            out = OPENXML_TRIBOOL_YES;
            return true;
        }
        if (consume_lit("false")) {
            out = OPENXML_TRIBOOL_NO;
            return true;
        }
        return false;
    }

    template<class T>
    auto read_symbol(T& out, Storage& storage, std::initializer_list<std::string_view> names) -> bool {
        skip_ws();
        if (pos_ >= len_) return false;
        if (data_[pos_] == '"') {
            std::string_view sv;
            if (!read_string_at_quote(sv, storage)) return false;
            size_t i = 0;
            for (const std::string_view name : names) {
                if (name.size() == sv.size() && std::memcmp(name.data(), sv.data(), name.size()) == 0) {
                    out = static_cast<T>(i);
                    return true;
                }
                ++i;
            }
            return false;
        }
        if (data_[pos_] >= '0' && data_[pos_] <= '9') {
            int64_t v = 0;
            if (!read_int(v) || v < 0 || static_cast<uint64_t>(v) >= names.size()) return false;
            out = static_cast<T>(v);
            return true;
        }
        return false;
    }

    template<class T, class DecodeOne>
    auto read_array(openxml_slice_t& out, Storage& storage, DecodeOne&& fn, size_t reserve_hint = 16) -> bool {
        if (depth_ >= 128) return false;
        DepthGuard guard(depth_);
        skip_ws();
        if (pos_ >= len_ || data_[pos_] != '[') return false;
        ++pos_;
        auto& vec = storage.make_vec<T>(reserve_hint);
        skip_ws();
        if (pos_ < len_ && data_[pos_] == ']') {
            ++pos_;
            out.ptr = vec.data();
            out.len = 0;
            out.elem_stride = sizeof(T);
            return true;
        }
        for (;;) {
            if (++values_ > max_values) return false;
            if (vec.size() >= UINT32_MAX / sizeof(T)) return false;
            auto& elem = vec.emplace_back();
            if (!fn(*this, elem, storage)) return false;
            skip_ws();
            if (pos_ >= len_) return false;
            if (data_[pos_] == ']') {
                ++pos_;
                out.ptr = vec.data();
                out.len = static_cast<uint32_t>(vec.size());
                out.elem_stride = sizeof(T);
                return true;
            }
            if (data_[pos_] != ',') return false;
            ++pos_;
        }
    }

    template<class Fn>
    auto read_object(Storage& storage, Fn&& on_field) -> bool {
        if (depth_ >= 128) return false;
        DepthGuard guard(depth_);
        skip_ws();
        if (pos_ >= len_ || data_[pos_] != '{') return false;
        ++pos_;
        skip_ws();
        if (pos_ < len_ && data_[pos_] == '}') {
            ++pos_;
            return true;
        }
        for (;;) {
            std::string_view key;
            skip_ws();
            if (pos_ >= len_ || data_[pos_] != '"') return false;
            if (!read_string_at_quote(key, storage)) return false;
            skip_ws();
            if (pos_ >= len_ || data_[pos_] != ':') return false;
            ++pos_;
            if (++values_ > max_values || !on_field(key)) return false;
            skip_ws();
            if (pos_ >= len_) return false;
            if (data_[pos_] == '}') {
                ++pos_;
                return true;
            }
            if (data_[pos_] != ',') return false;
            ++pos_;
        }
    }
};

inline bool decode(const Value& x, openxml_str_t& out, Storage&) {
    if (!x.IsString()) return false;
    auto& str = std::get<std::string>(x.value);
    if (str.size() > UINT32_MAX) return false;
    out.ptr = str.data();
    out.byte_len = static_cast<uint32_t>(str.size());
    return true;
}
inline bool decode(const Value& x, double& out, Storage&) {
    if (!x.IsNumber()) return false;
    out = x.AsDouble();
    return std::isfinite(out);
}
template<std::integral T> bool decode(const Value& x, T& out, Storage&) {
    if (auto u = std::get_if<uint64_t>(&x.value)) {
        if (!std::in_range<T>(*u)) return false;
        out = static_cast<T>(*u);
        return true;
    }
    if (!x.IsInt() || !std::in_range<T>(x.AsInt())) return false;
    out = static_cast<T>(x.AsInt());
    return true;
}
inline bool tribool(const Value& x, uint8_t& out) {
    if (!x.IsBool()) return false;
    out = x.AsBool() ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
    return true;
}
template<class T>
bool symbol(const Value& x, T& out, std::initializer_list<std::string_view> names) {
    if (x.IsInt() && x.AsInt() >= 0 && uint64_t(x.AsInt()) < names.size()) {
        out = static_cast<T>(x.AsInt());
        return true;
    }
    if (!x.IsString()) return false;
    auto pos = std::find(names.begin(), names.end(), x.AsStringView());
    if (pos == names.end()) return false;
    out = static_cast<T>(pos - names.begin());
    return true;
}
template<class T, class Decode>
bool array(const Value& x, openxml_slice_t& out, Storage& storage, Decode decode_one) {
    const auto* values = x.AsArrayPtr();
    if (!values || values->size() > UINT32_MAX / sizeof(T)) return false;
    auto p = storage.make<T>(values->size());
    for (size_t i = 0; i < values->size(); ++i)
        if (!decode_one((*values)[i], p[i], storage)) return false;
    out.ptr = p;
    out.len = static_cast<uint32_t>(values->size());
    out.elem_stride = sizeof(T);
    return true;
}

bool decode(const Value&, openxml_value_tree_t&, Storage&);
bool decode_bytes(const Value&, openxml_slice_t&, Storage&);
bool decode_color(const Value&, uint32_t&, Storage&);
bool decode_index(const Value&, uint32_t&);
bool decode_locator(const Value&, openxml_str_t&, Storage&, std::string_view prefix);

template<std::signed_integral T>
bool scaled(const Value& x, T& out, int factor) {
    if (!x.IsNumber()) return false;
    const auto units = std::round(x.AsDouble() * factor);
    const auto bound = std::ldexp(1., std::numeric_limits<T>::digits);
    if (!std::isfinite(units) || units < -bound || units >= bound) return false;
    out = static_cast<T>(units);
    return true;
}

// Convert the optional nested spelling to the same pre-order index pool. No
// borrowed pointer is taken until storage and UTF-8 concatenation are final.
inline bool flatten_math(Value& obj) {
    auto* tree = obj.FindMut("tree");
    if (!tree || !tree->IsObject()) return false;
    auto root = tree->Find("root");
    if (!root) return true;
    if (tree->Find("nodes") || tree->Find("utf8_pool")) return false;
    struct Task { const Value* node; uint32_t parent; };
    std::vector<Task> stack{{root, UINT32_MAX}};
    std::vector<uint32_t> last;
    JsonArray nodes;
    std::string pool;
    while (!stack.empty()) {
        auto [node, parent] = stack.back();
        stack.pop_back();
        if (!node->IsObject() || nodes.size() >= UINT32_MAX) return false;
        auto i = static_cast<uint32_t>(nodes.size());
        Value out = Value::MakeObject();
        out.Set("parent_idx", int64_t(parent));
        out.Set("first_child_idx", int64_t(UINT32_MAX));
        out.Set("next_sibling_idx", int64_t(UINT32_MAX));
        for (auto& [k, v] : *node->AsObjectPtr()) {
            if (k == "kind" || k == "role" || k == "props_idx") out.Set(k, v);
            else if (k == "text") {
                if (!v.IsString()) return false;
                out.Set("text_offset", int64_t(pool.size()));
                out.Set("text_len", int64_t(v.AsString().size()));
                pool += v.AsString();
            } else if (k == "children") {
                auto children = v.AsArrayPtr();
                if (!children) return false;
                for (auto it = children->rbegin(); it != children->rend(); ++it) stack.push_back({&*it, i});
            } else return false;
        }
        if (parent != UINT32_MAX) {
            if (last[parent] == UINT32_MAX) nodes[parent].Set("first_child_idx", int64_t(i));
            else nodes[last[parent]].Set("next_sibling_idx", int64_t(i));
            last[parent] = i;
        }
        nodes.emplace_back(std::move(out));
        last.push_back(UINT32_MAX);
    }
    std::erase_if(*tree->AsObjectPtr(), [](const auto& p) { return p.first == "root"; });
    tree->Set("nodes", std::move(nodes));
    tree->Set("utf8_pool", std::move(pool));
    return true;
}
} // namespace openxml::protocol
