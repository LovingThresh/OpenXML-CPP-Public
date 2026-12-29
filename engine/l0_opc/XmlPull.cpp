#include "XmlText.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <climits>
#include <cstdint>
#include <cstring>
#include <optional>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_HAS_SSE2 1
#endif
#if defined(_MSC_VER)
#define OX_FORCEINLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define OX_FORCEINLINE __attribute__((always_inline)) inline
#else
#define OX_FORCEINLINE inline
#endif

namespace ox::opc {
namespace {

constexpr std::uint8_t kWs = 1;
constexpr std::uint8_t kNameStart = 2;
constexpr std::uint8_t kNameChar = 4;

constexpr auto make_char_class() noexcept -> std::array<std::uint8_t, 256> {
    std::array<std::uint8_t, 256> t{};
    t[' '] |= kWs;
    t['\t'] |= kWs;
    t['\r'] |= kWs;
    t['\n'] |= kWs;
    for (unsigned c = 'A'; c <= 'Z'; ++c) t[c] |= kNameStart | kNameChar;
    for (unsigned c = 'a'; c <= 'z'; ++c) t[c] |= kNameStart | kNameChar;
    t['_'] |= kNameStart | kNameChar;
    t[':'] |= kNameStart | kNameChar;
    for (unsigned c = '0'; c <= '9'; ++c) t[c] |= kNameChar;
    t['-'] |= kNameChar;
    t['.'] |= kNameChar;
    for (unsigned c = 0x80u; c < 256u; ++c) t[c] |= kNameStart | kNameChar;
    return t;
}

constexpr std::array<std::uint8_t, 256> kCharClass = make_char_class();

constexpr auto is_xml_ws(unsigned char c) noexcept -> bool {
    return (kCharClass[c] & kWs) != 0;
}

constexpr auto is_valid_xml_char(std::uint32_t cp) noexcept -> bool {
    return cp == 0x09u || cp == 0x0Au || cp == 0x0Du ||
           (cp >= 0x20u && cp <= 0xD7FFu) ||
           (cp >= 0xE000u && cp <= 0xFFFDu) ||
           (cp >= 0x10000u && cp <= 0x10FFFFu);
}

constexpr auto is_name_start(unsigned char c) noexcept -> bool {
    return (kCharClass[c] & kNameStart) != 0;
}

constexpr auto is_name_char(unsigned char c) noexcept -> bool {
    return (kCharClass[c] & kNameChar) != 0;
}

constexpr Text kXmlNsUri = "http://www.w3.org/XML/1998/namespace";
constexpr Text kXmlnsNsUri = "http://www.w3.org/2000/xmlns/";
constexpr Text kMcNsUri = "http://schemas.openxmlformats.org/markup-compatibility/2006";

bool positive(Text s, unsigned limit, bool zero = false) noexcept {
    unsigned v{};
    if (s.empty()) return false;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    return ec == std::errc{} && end == s.data() + s.size() && v <= limit && (zero || v);
}

bool address(Text s) noexcept {
    if (s.starts_with('$')) s.remove_prefix(1);
    unsigned col{};
    while (!s.empty()) {
        auto c = s.front();
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z') break;
        col = 26u * col + unsigned(c - 'A' + 1);
        if (col > 16384u) return false;
        s.remove_prefix(1);
    }
    if (s.starts_with('$')) s.remove_prefix(1);
    return col && !s.empty() && positive(s, 1048576u);
}

inline auto local_of(Text qname) noexcept -> Text {
    const auto colon = qname.find(':');
    return colon == Text::npos ? qname : qname.substr(colon + 1);
}

inline auto is_hint_local(Text local) noexcept -> bool {
    if (local.size() == 9u) return local == "dimension";
    if (local.size() == 7u) return local == "tblGrid" || local == "gridCol";
    return false;
}

bool safe_hint_attrs(Text ns, Text name, std::span<const Attribute> attrs, unsigned depth, unsigned* columns) noexcept {
    if ((ns == sheet_ns || ns == strict_sheet) && name == "dimension") {
        for (auto [k, v] : attrs) {
            if (k == "ref") {
                const auto colon = v.find(':');
                if (!v.empty() && (!address(v.substr(0, colon)) ||
                    (colon != Text::npos && !address(v.substr(colon + 1))))) {
                    return false;
                }
                break;
            }
        }
    }
    if ((ns == word_ns || ns == strict_word) && (name == "tblGrid" || name == "gridCol")) {
        if (name == "tblGrid") columns[depth] = 0;
        else if (++columns[depth - 1] > 16384u) return false;
        for (auto [k, v] : attrs) {
            const auto pos = k.rfind('\x1f');
            const auto local = pos == Text::npos ? k : k.substr(pos + 1);
            if ((local == "count" || local == "cols") && !positive(v, 16384u, true)) return false;
            if (local == "w" && !v.empty() && !positive(v, INT32_MAX, true)) {
                if (v.size() <= 2u || v.size() > 24u) return false;
                const auto unit = v.substr(v.size() - 2u);
                if (unit != "pt" && unit != "pc" && unit != "pi" && unit != "in" && unit != "mm" && unit != "cm") {
                    return false;
                }
                const auto digits = v.substr(0, v.size() - 2u);
                bool dot = false, any = false;
                unsigned whole = 0;
                for (char c : digits) {
                    if (c == '.' && !dot) { dot = true; continue; }
                    if (c < '0' || c > '9') return false;
                    any = true;
                    if (!dot) {
                        whole = whole * 10u + unsigned(c - '0');
                        if (whole > 1000000u) return false;
                    }
                }
                if (!any) return false;
            }
        }
    }
    return true;
}

auto validate_utf8_and_xml(std::string_view s) noexcept -> bool {
    const auto* bytes = reinterpret_cast<const unsigned char*>(s.data());
    const std::size_t len = s.size();
    std::size_t i = 0;
#if defined(OX_HAS_SSE2)
    const __m128i low_bound = _mm_set1_epi8(0x1F);
#endif
    while (i < len) {
#if defined(OX_HAS_SSE2)
        if (bytes[i] >= 0x20u && bytes[i] < 0x80u) {
            while (i + 64 <= len) {
                const __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i));
                const __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i + 16));
                const __m128i v2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i + 32));
                const __m128i v3 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i + 48));
                const __m128i ok01 = _mm_and_si128(_mm_cmpgt_epi8(v0, low_bound), _mm_cmpgt_epi8(v1, low_bound));
                const __m128i ok23 = _mm_and_si128(_mm_cmpgt_epi8(v2, low_bound), _mm_cmpgt_epi8(v3, low_bound));
                if (_mm_movemask_epi8(_mm_and_si128(ok01, ok23)) == 0xFFFF) {
                    i += 64;
                    continue;
                }
                break;
            }
            while (i + 16 <= len) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bytes + i));
                if (_mm_movemask_epi8(_mm_cmpgt_epi8(v, low_bound)) == 0xFFFF) {
                    i += 16;
                    continue;
                }
                break;
            }
            if (i >= len) break;
        }
#endif
        const unsigned char c = bytes[i++];
        if (c < 0x80u) {
            if (c < 0x20u && c != 0x09u && c != 0x0Au && c != 0x0Du) return false;
            continue;
        }
        // Fast path for 3-byte BMP sequences (CJK/Hangul/Kana/etc., excluding E0/ED/EF).
        if ((c >= 0xE1u && c <= 0xECu) || c == 0xEEu) {
            if (len - i < 2u) return false;
            const unsigned char b1 = bytes[i];
            const unsigned char b2 = bytes[i + 1];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            i += 2u;
            continue;
        }
        if (c < 0xC2u || c > 0xF4u) return false;
        const std::size_t extra = c < 0xE0u ? 1u : (c < 0xF0u ? 2u : 3u);
        if (extra > len - i) return false;
        std::uint32_t cp = c & (0x3Fu >> extra);
        for (std::size_t j = 0; j < extra; ++j) {
            const unsigned char b = bytes[i++];
            if ((b & 0xC0u) != 0x80u) return false;
            cp = (cp << 6) | (b & 0x3Fu);
        }
        if ((extra == 2u && cp < 0x800u) || (extra == 3u && cp < 0x10000u) || !is_valid_xml_char(cp)) {
            return false;
        }
    }
    return true;
}

#if defined(OX_HAS_SSE2)
inline auto bitmask_text16(const char* p) noexcept -> unsigned {
    const __m128i c_lt = _mm_set1_epi8('<');
    const __m128i c_amp = _mm_set1_epi8('&');
    const __m128i c_rb = _mm_set1_epi8(']');
    const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
    const __m128i m = _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(v, c_lt), _mm_cmpeq_epi8(v, c_amp)),
                                   _mm_cmpeq_epi8(v, c_rb));
    return static_cast<unsigned>(_mm_movemask_epi8(m));
}

inline auto bitmask_text64(const char* p) noexcept -> std::uint64_t {
    const __m128i c_lt = _mm_set1_epi8('<');
    const __m128i c_amp = _mm_set1_epi8('&');
    const __m128i c_rb = _mm_set1_epi8(']');
    auto lane = [&](const char* q) noexcept -> std::uint64_t {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
        const __m128i m = _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(v, c_lt), _mm_cmpeq_epi8(v, c_amp)),
                                       _mm_cmpeq_epi8(v, c_rb));
        return static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm_movemask_epi8(m)));
    };
    return lane(p) | (lane(p + 16) << 16) | (lane(p + 32) << 32) | (lane(p + 48) << 48);
}

inline auto bitmask_attr16(const char* p, char quote) noexcept -> unsigned {
    const __m128i c_q = _mm_set1_epi8(quote);
    const __m128i c_lt = _mm_set1_epi8('<');
    const __m128i c_amp = _mm_set1_epi8('&');
    const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
    const __m128i m = _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(v, c_q), _mm_cmpeq_epi8(v, c_lt)),
                                   _mm_cmpeq_epi8(v, c_amp));
    return static_cast<unsigned>(_mm_movemask_epi8(m));
}

inline auto bitmask_attr64(const char* p, char quote) noexcept -> std::uint64_t {
    const __m128i c_q = _mm_set1_epi8(quote);
    const __m128i c_lt = _mm_set1_epi8('<');
    const __m128i c_amp = _mm_set1_epi8('&');
    auto lane = [&](const char* q) noexcept -> std::uint64_t {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
        const __m128i m = _mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(v, c_q), _mm_cmpeq_epi8(v, c_lt)),
                                       _mm_cmpeq_epi8(v, c_amp));
        return static_cast<std::uint64_t>(static_cast<std::uint32_t>(_mm_movemask_epi8(m)));
    };
    return lane(p) | (lane(p + 16) << 16) | (lane(p + 32) << 32) | (lane(p + 48) << 48);
}
#endif

auto append_utf8(std::uint32_t cp, char (&buf)[4]) noexcept -> std::size_t {
    if (cp <= 0x7Fu) {
        buf[0] = static_cast<char>(cp);
        return 1u;
    }
    if (cp <= 0x7FFu) {
        buf[0] = static_cast<char>(0xC0u | (cp >> 6));
        buf[1] = static_cast<char>(0x80u | (cp & 0x3Fu));
        return 2u;
    }
    if (cp <= 0xFFFFu) {
        buf[0] = static_cast<char>(0xE0u | (cp >> 12));
        buf[1] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        buf[2] = static_cast<char>(0x80u | (cp & 0x3Fu));
        return 3u;
    }
    buf[0] = static_cast<char>(0xF0u | (cp >> 18));
    buf[1] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
    buf[2] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
    buf[3] = static_cast<char>(0x80u | (cp & 0x3Fu));
    return 4u;
}

auto parse_entity(const char* data, std::size_t len, std::size_t& pos, std::uint32_t* out_cp) noexcept -> bool {
    // data[pos] == '&'
    ++pos;
    if (pos >= len) return false;
    if (data[pos] == '#') {
        ++pos;
        if (pos >= len) return false;
        std::uint32_t cp = 0;
        if (data[pos] == 'x') {
            ++pos;
            const std::size_t digits = pos;
            while (pos < len && data[pos] != ';') {
                const unsigned char c = static_cast<unsigned char>(data[pos++]);
                unsigned d = 0;
                if (c >= '0' && c <= '9') d = c - '0';
                else if (c >= 'a' && c <= 'f') d = 10u + (c - 'a');
                else if (c >= 'A' && c <= 'F') d = 10u + (c - 'A');
                else return false;
                if (cp > 0x10FFFFu) return false;
                cp = (cp << 4) | d;
            }
            if (pos == digits || pos >= len || data[pos] != ';') return false;
        } else {
            const std::size_t digits = pos;
            while (pos < len && data[pos] != ';') {
                const unsigned char c = static_cast<unsigned char>(data[pos++]);
                if (c < '0' || c > '9') return false;
                if (cp > 0x10FFFFu) return false;
                cp = cp * 10u + (c - '0');
            }
            if (pos == digits || pos >= len || data[pos] != ';') return false;
        }
        ++pos;
        if (!is_valid_xml_char(cp)) return false;
        if (out_cp) *out_cp = cp;
        return true;
    }
    const std::size_t start = pos;
    while (pos < len && data[pos] != ';') ++pos;
    if (pos >= len || data[pos] != ';') return false;
    const std::string_view ref(data + start, pos - start);
    ++pos;
    if (ref == "amp") { if (out_cp) *out_cp = '&'; return true; }
    if (ref == "lt") { if (out_cp) *out_cp = '<'; return true; }
    if (ref == "gt") { if (out_cp) *out_cp = '>'; return true; }
    if (ref == "quot") { if (out_cp) *out_cp = '"'; return true; }
    if (ref == "apos") { if (out_cp) *out_cp = '\''; return true; }
    return false;
}

auto validate_entity(const char* data, std::size_t len, std::size_t& pos) noexcept -> bool {
    return parse_entity(data, len, pos, nullptr);
}

struct NsBinding {
    std::string_view prefix;
    std::string_view uri;
    unsigned depth;
    std::size_t uri_off = 0;
    std::size_t uri_len = 0;
    bool owned_uri = false;
};

constexpr unsigned max_attributes = 4096;
constexpr unsigned inline_attributes_count = 32;

struct QName {
    Text uri, local;
};

inline auto fnv1a_sv(std::string_view s, std::uint64_t seed = 14695981039346656037ULL) noexcept -> std::uint64_t {
    std::uint64_t h = seed;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

inline auto hash_qname(const QName& q) noexcept -> std::uint64_t {
    std::uint64_t h = fnv1a_sv(q.uri);
    h ^= 0x1Fu;
    h *= 1099511628211ULL;
    return fnv1a_sv(q.local, h);
}

struct CachedName {
    Text raw, expanded;
    QName qname;
    std::uint64_t generation{};
    const void* hook_entry{};
    std::uint32_t pool_off{};
    std::uint32_t pool_len{};
    std::uint8_t hook_flags{};
    bool is_hint{};
    bool hook_ready{};
    bool hook_pooled{};
    char storage[128];
};

struct EventStorage {
    CachedName names[32];
    Attribute attrs[inline_attributes_count];
    char storage[512];
};

struct StrRef {
    std::size_t off = 0;
    std::size_t len = 0;
    const char* direct = nullptr;
    auto resolve(const char* base) const noexcept -> std::string_view {
        return direct ? std::string_view(direct, len) : std::string_view(base + off, len);
    }
};

struct AttrRef {
    StrRef name{};
    StrRef value{};
};

}  // namespace

struct XmlPullState {
    EnvAllocator* alloc = nullptr;
    std::string_view input;
    std::size_t pos = 0;
    unsigned depth = 0;
    unsigned limit = 256;
    // opaque() needs only the previous start's byte range. Self-closing
    // elements keep their expanded name until the synthetic end is consumed.
    Text last_start, pending_end;
    std::string_view stack[256]{};
    NsBinding ns_stack[64]{};
    unsigned ns_count = 0;
    std::uint64_t ns_generation = 0;
    Attribute attr_cache[inline_attributes_count];
    Vec<Attribute>* overflow_attrs = nullptr;
    EventStorage* fast = nullptr;
    unsigned columns[257]{};
    Cancel cancel{};
    bool root_seen = false;
    bool root_closed = false;
    bool done = false;
    bool rejected = false;
    bool excessive = false;
    bool oom = false;
    bool check_hints = true;
    bool saw_mc_ns = false;
    bool skip_text = false;

    // Only the event-emitting parser needs the owned output buffers.
    Vec<Attribute>* attrs_out = nullptr;
    String* storage_out = nullptr;
    Vec<NsBinding>* ns_overflow = nullptr;
    String* ns_uri_storage = nullptr;
    Vec<AttrRef>* attr_refs = nullptr;

    auto binding_uri(const NsBinding& b) const noexcept -> std::string_view {
        return b.owned_uri ? std::string_view(ns_uri_storage->data() + b.uri_off, b.uri_len) : b.uri;
    }

    auto fail_err(InternalError err) noexcept -> InternalError {
        rejected = true;
        if (err == InternalError::SecurityLimit) excessive = true;
        if (err == InternalError::BudgetExceeded) oom = true;
        return err;
    }

    auto fail_bool(bool limit_hit = false) noexcept -> InternalError {
        return fail_err(limit_hit ? InternalError::SecurityLimit : InternalError::InvalidXml);
    }

    auto error_code() const noexcept -> InternalError {
        if (oom) return InternalError::BudgetExceeded;
        return excessive ? InternalError::SecurityLimit : InternalError::InvalidXml;
    }

    auto lookup_ns(std::string_view prefix) const noexcept -> std::string_view {
        if (prefix == "xml") return kXmlNsUri;
        if (prefix == "xmlns") return kXmlnsNsUri;
        if (ns_overflow) {
            for (std::size_t i = ns_overflow->size(); i > 0; --i) {
                const auto& b = (*ns_overflow)[i - 1];
                if (b.prefix == prefix) return binding_uri(b);
            }
        }
        for (unsigned i = ns_count; i > 0; --i) {
            const auto& b = ns_stack[i - 1];
            if (b.prefix == prefix) return binding_uri(b);
        }
        return {};
    }

    auto push_ns(std::string_view prefix, std::string_view uri, unsigned d,
                 std::size_t uri_off = 0, std::size_t uri_len = 0, bool owned_uri = false) noexcept -> bool {
        const std::string_view actual = owned_uri
            ? std::string_view(ns_uri_storage->data() + uri_off, uri_len)
            : uri;
        if (actual == kMcNsUri) saw_mc_ns = true;
        ++ns_generation;
        if (ns_count < std::size(ns_stack)) {
            ns_stack[ns_count++] = NsBinding{prefix, uri, d, uri_off, uri_len, owned_uri};
            return true;
        }
        if (ns_overflow && ns_overflow->push(NsBinding{prefix, uri, d, uri_off, uri_len, owned_uri})) return true;
        oom = ns_overflow != nullptr;
        if (!ns_overflow) excessive = true;
        return false;
    }

    void pop_ns(unsigned d) noexcept {
        if ((!ns_count || ns_stack[ns_count - 1].depth != d) &&
            (!ns_overflow || !ns_overflow->size())) return;
        const auto old_count = ns_count + (ns_overflow ? ns_overflow->size() : 0);
        std::size_t min_uri_off = static_cast<std::size_t>(-1);
        if (ns_overflow) {
            while (ns_overflow->size() && (*ns_overflow)[ns_overflow->size() - 1].depth == d) {
                const auto& b = (*ns_overflow)[ns_overflow->size() - 1];
                if (b.owned_uri && b.uri_off < min_uri_off) min_uri_off = b.uri_off;
                ns_overflow->truncate(ns_overflow->size() - 1);
            }
        }
        while (ns_count && ns_stack[ns_count - 1].depth == d) {
            const auto& b = ns_stack[ns_count - 1];
            if (b.owned_uri && b.uri_off < min_uri_off) min_uri_off = b.uri_off;
            --ns_count;
        }
        if (ns_uri_storage && min_uri_off != static_cast<std::size_t>(-1)) {
            ns_uri_storage->truncate(min_uri_off);
        }
        if (old_count != ns_count + (ns_overflow ? ns_overflow->size() : 0)) ++ns_generation;
    }

    auto append_decoded_attr(std::string_view raw, String& out, std::size_t& out_off, std::size_t& out_len) noexcept -> bool {
        out_off = out.size();
        const char* p = raw.data();
        const std::size_t n = raw.size();
        std::size_t i = 0;
        std::size_t span = 0;
        while (i < n) {
            const char c = p[i];
            if (c == '&' || c == '\r' || c == '\n' || c == '\t') {
                if (i > span && !out.append(p + span, i - span)) return false;
                if (c == '&') {
                    std::uint32_t cp = 0;
                    if (!parse_entity(p, n, i, &cp)) return false;
                    char u8[4];
                    const std::size_t ulen = append_utf8(cp, u8);
                    if (!out.append(u8, ulen)) return false;
                } else {
                    if (c == '\r' && i + 1 < n && p[i + 1] == '\n') ++i;
                    ++i;
                    const char sp = ' ';
                    if (!out.append(&sp, 1)) return false;
                }
                span = i;
                continue;
            }
            ++i;
        }
        if (n > span && !out.append(p + span, n - span)) return false;
        out_len = out.size() - out_off;
        return true;
    }

    static auto needs_normalization(Text s) noexcept -> bool {
        for (unsigned char c : s) if (c == '&' || c < ' ') return true;
        return false;
    }

    auto decode_attr_to_buf(std::string_view raw, char* buf, std::size_t cap, std::size_t& used,
                            std::string_view& out) noexcept -> bool {
        const bool needs_decode = raw.find_first_of("&\r\n\t") != std::string_view::npos;
        if (!needs_decode) {
            out = raw;
            return true;
        }
        const std::size_t start = used;
        const char* p = raw.data();
        const std::size_t n = raw.size();
        std::size_t i = 0;
        while (i < n) {
            const char c = p[i];
            if (c == '&') {
                std::uint32_t cp = 0;
                if (!parse_entity(p, n, i, &cp)) return false;
                char u8[4];
                const std::size_t ulen = append_utf8(cp, u8);
                if (used + ulen > cap) return false;
                std::memcpy(buf + used, u8, ulen);
                used += ulen;
            } else if (c == '\r' || c == '\n' || c == '\t') {
                if (c == '\r' && i + 1 < n && p[i + 1] == '\n') ++i;
                ++i;
                if (used >= cap) return false;
                buf[used++] = ' ';
            } else {
                if (used >= cap) return false;
                buf[used++] = c;
                ++i;
            }
        }
        out = std::string_view(buf + start, used - start);
        return true;
    }

    auto skip_ws() noexcept -> bool {
        const char* p = input.data();
        const std::size_t n = input.size();
        const std::size_t start = pos;
        while (pos < n && is_xml_ws(static_cast<unsigned char>(p[pos]))) ++pos;
        return pos > start;
    }

    auto scan_name() noexcept -> std::string_view {
        const char* p = input.data();
        const std::size_t n = input.size();
        if (pos >= n || !is_name_start(static_cast<unsigned char>(p[pos]))) return {};
        const std::size_t start = pos++;
        while (pos < n && is_name_char(static_cast<unsigned char>(p[pos]))) ++pos;
        return std::string_view(p + start, pos - start);
    }

    auto scan_attr_value(char quote) noexcept -> bool {
        const char* p = input.data();
        const std::size_t n = input.size();
#if defined(OX_HAS_SSE2)
        // Probe 16 bytes first so short attribute values pay only one XMM load.
        if (pos + 16 <= n) {
            unsigned m16 = bitmask_attr16(p + pos, quote);
            if (m16) {
                const std::size_t base = pos;
                while (m16) {
                    const unsigned bit = static_cast<unsigned>(std::countr_zero(m16));
                    const std::size_t at = base + bit;
                    if (at < pos) {
                        m16 &= m16 - 1;
                        continue;
                    }
                    const char c = p[at];
                    if (c == quote) {
                        pos = at + 1;
                        return true;
                    }
                    if (c == '<') return false;
                    pos = at;
                    if (!validate_entity(p, n, pos)) return false;
                    if (pos >= base + 16) break;
                    m16 &= m16 - 1;
                }
                if (pos == base) pos = base + 16;
            } else {
                pos += 16;
            }
        }
        while (pos + 64 <= n) {
            std::uint64_t mask = bitmask_attr64(p + pos, quote);
            if (!mask) {
                pos += 64;
                continue;
            }
            const std::size_t base = pos;
            while (mask) {
                const unsigned bit = static_cast<unsigned>(std::countr_zero(mask));
                const std::size_t at = base + bit;
                if (at < pos) {
                    mask &= mask - 1;
                    continue;
                }
                const char c = p[at];
                if (c == quote) {
                    pos = at + 1;
                    return true;
                }
                if (c == '<') return false;
                // c == '&'
                pos = at;
                if (!validate_entity(p, n, pos)) return false;
                if (pos >= base + 64) break;
                mask &= mask - 1;
            }
            if (pos == base) pos = base + 64;
        }
#endif
        while (pos < n) {
            const char c = p[pos];
            if (c == quote) {
                ++pos;
                return true;
            }
            if (c == '<') return false;
            if (c == '&') {
                if (!validate_entity(p, n, pos)) return false;
                continue;
            }
            ++pos;
        }
        return false;
    }

    auto qualify(Text raw, bool attribute, QName& out) const noexcept -> bool {
        const auto colon = raw.find(':');
        if (colon == Text::npos) {
            out = {attribute ? Text{} : lookup_ns({}), raw};
            return true;
        }
        const auto local = raw.substr(colon + 1);
        if (!colon || local.empty() || local.find(':') != Text::npos) return false;
        out = {lookup_ns(raw.substr(0, colon)), local};
        return !out.uri.empty();
    }

    static auto expand(QName q, char* space, std::size_t capacity) noexcept -> Text {
        if (q.uri.empty()) return q.local;
        const auto n = q.uri.size() + 1 + q.local.size();
        if (n > capacity) return {};
        std::memcpy(space, q.uri.data(), q.uri.size());
        space[q.uri.size()] = '\x1f';
        std::memcpy(space + q.uri.size() + 1, q.local.data(), q.local.size());
        return {space, n};
    }

    // Each entry owns its expanded spelling. Raw names and namespace bindings
    // are views into immutable input. A scope change invalidates every hit.
    auto name_slot(Text raw) noexcept -> CachedName& {
        auto& cache = fast->names;
        const unsigned h = (static_cast<unsigned>(static_cast<unsigned char>(raw.back())) * 17u) ^
                           (static_cast<unsigned>(static_cast<unsigned char>(raw.front())) * 3u) ^
                           static_cast<unsigned>(raw.size());
        return cache[h & 31u];
    }

    static bool same_name(Text a, Text b) noexcept {
        if (a.size() != b.size()) return false;
        return a.size() == 1 ? a.front() == b.front() : a == b;
    }

    auto cached_name_mut(Text raw) noexcept -> CachedName* {
        auto& entry = name_slot(raw);
        return entry.generation == ns_generation && same_name(raw, entry.raw) ? &entry : nullptr;
    }

    auto cached_name(Text raw) noexcept -> const CachedName* {
        return cached_name_mut(raw);
    }

    auto element_name(Text raw) noexcept -> const CachedName* {
        if (const auto* hit = cached_name(raw)) return hit;
        auto& entry = name_slot(raw);
        QName q;
        if (!qualify(raw, false, q)) return nullptr;
        const auto name = expand(q, entry.storage, sizeof(entry.storage));
        if (name.empty()) return nullptr;
        entry.raw = raw;
        entry.expanded = name;
        const auto sep = name.rfind('\x1f');
        entry.qname = sep == Text::npos ? QName{{}, name} : QName{name.substr(0, sep), name.substr(sep + 1)};
        entry.generation = ns_generation;
        entry.hook_ready = false;
        entry.hook_pooled = false;
        entry.hook_entry = nullptr;
        entry.hook_flags = 0;
        entry.pool_off = 0;
        entry.pool_len = 0;
        entry.is_hint = is_hint_local(entry.qname.local);
        return &entry;
    }

    // Raw duplicate names were rejected while scanning the tag. Only
    // namespaced attributes can become aliases after prefix expansion.
    auto inline_attributes(std::span<const Attribute>& attrs) noexcept -> bool {
        std::size_t count = 0, used = 0;
        if (attrs.size() > std::size(fast->attrs)) return false;
        auto& buf = fast->storage;
        for (auto [name, value] : attrs) {
            if (name == "xmlns" || name.starts_with("xmlns:")) continue;
            if (name.find(':') != Text::npos) {
                QName q;
                if (!qualify(name, true, q)) return false;
                name = expand(q, buf + used, sizeof(buf) - used);
                if (name.empty()) return false;
                used += name.size();
                for (std::size_t i = 0; i < count; ++i)
                    if (fast->attrs[i].name == name) return false;
            }
            if (!decode_attr_to_buf(value, buf, sizeof(buf), used, value)) return false;
            fast->attrs[count++] = {name, value};
        }
        attrs = {fast->attrs, count};
        return true;
    }

    auto resolve_qname_to_strref(Text qname, bool is_attr, StrRef& out) noexcept -> InternalError {
        QName q;
        if (!qualify(qname, is_attr, q)) return InternalError::InvalidXml;
        auto [uri, local] = q;
        if (uri.empty()) {
            out = StrRef{0, local.size(), local.data()};
            return static_cast<InternalError>(-1);
        }
        const std::size_t off = storage_out->size();
        const char sep = '\x1f';
        if (!storage_out->append(uri.data(), uri.size()) || !storage_out->append(&sep, 1) ||
            !storage_out->append(local.data(), local.size())) {
            return InternalError::BudgetExceeded;
        }
        out = StrRef{off, uri.size() + 1u + local.size(), nullptr};
        return static_cast<InternalError>(-1);
    }

    auto finalize_start_event(std::string_view raw_name, std::string_view raw_bytes, unsigned emit_depth,
                              std::span<const Attribute> raw_attrs, bool emit_event, Event* out_event,
                              bool known_plain_attrs = false) noexcept -> InternalError {
        constexpr auto kOk = static_cast<InternalError>(-1);
        const bool need_attrs = emit_event && out_event && attrs_out && storage_out && attr_refs;
        if (!need_attrs) {
            // Always verify element/attribute prefix bindings and expanded duplicate
            // attributes even when callers do not consume emitted events.
            if (raw_name.find(':') != std::string_view::npos) {
                QName eq{};
                if (!qualify(raw_name, false, eq)) return InternalError::InvalidXml;
            }
            if (!known_plain_attrs && !raw_attrs.empty()) {
                QName seen_ns[inline_attributes_count];
                unsigned seen_count = 0;
                std::optional<Vec<QName>> seen_vec;
                std::optional<Vec<std::uint32_t>> seen_buckets;
                bool use_hash = false;
                for (std::size_t i = 0; i < raw_attrs.size(); ++i) {
                    const auto& ra = raw_attrs[i];
                    if (ra.name == "xmlns" || ra.name.starts_with("xmlns:")) continue;
                    if (ra.name.find(':') == std::string_view::npos) continue;
                    QName aq{};
                    if (!qualify(ra.name, true, aq)) return InternalError::InvalidXml;
                    if (!use_hash) {
                        for (unsigned j = 0; j < seen_count; ++j) {
                            if (seen_ns[j].uri == aq.uri && seen_ns[j].local == aq.local) {
                                return InternalError::InvalidXml;
                            }
                        }
                        if (seen_count < std::size(seen_ns)) {
                            seen_ns[seen_count++] = aq;
                            continue;
                        }
                        if (!alloc) return InternalError::BudgetExceeded;
                        seen_vec.emplace(*alloc, Budget::decompress);
                        seen_buckets.emplace(*alloc, Budget::decompress);
                        const std::size_t bcap = std::bit_ceil(std::max<std::size_t>(64u, raw_attrs.size() * 2u));
                        if (!seen_vec->reserve(raw_attrs.size()) || !seen_buckets->append_uninitialized(bcap)) {
                            return InternalError::BudgetExceeded;
                        }
                        std::memset(seen_buckets->data(), 0, bcap * sizeof(std::uint32_t));
                        const std::size_t mask = bcap - 1u;
                        for (unsigned j = 0; j < seen_count; ++j) {
                            std::size_t slot = static_cast<std::size_t>(hash_qname(seen_ns[j])) & mask;
                            while ((*seen_buckets)[slot] != 0) slot = (slot + 1u) & mask;
                            (*seen_buckets)[slot] = j + 1u;
                            (void)seen_vec->push(seen_ns[j]);
                        }
                        use_hash = true;
                    }
                    const std::size_t mask = seen_buckets->size() - 1u;
                    std::size_t slot = static_cast<std::size_t>(hash_qname(aq)) & mask;
                    while ((*seen_buckets)[slot] != 0) {
                        const auto& existing = (*seen_vec)[(*seen_buckets)[slot] - 1u];
                        if (existing.uri == aq.uri && existing.local == aq.local) {
                            return InternalError::InvalidXml;
                        }
                        slot = (slot + 1u) & mask;
                    }
                    (*seen_buckets)[slot] = static_cast<std::uint32_t>(seen_vec->size() + 1u);
                    if (!seen_vec->push(aq)) return InternalError::BudgetExceeded;
                }
            }
            const bool need_hint = check_hints && is_hint_local(local_of(raw_name));
            // Fast path for validate_xml() / opaque(): only check hint tags.
            if (need_hint) {
                const auto colon = raw_name.find(':');
                std::string_view ns_uri;
                std::string_view local = raw_name;
                if (colon != std::string_view::npos) {
                    const auto prefix = raw_name.substr(0, colon);
                    local = raw_name.substr(colon + 1);
                    ns_uri = lookup_ns(prefix);
                } else {
                    ns_uri = lookup_ns({});
                }
                char hint_buf[2048];
                std::size_t buf_used = 0;
                Attribute hint_attrs[inline_attributes_count];
                unsigned hcount = 0;
                for (const auto& ra : raw_attrs) {
                    if (ra.name == "xmlns" || ra.name.starts_with("xmlns:")) continue;
                    std::string_view decoded;
                    if (!decode_attr_to_buf(ra.value, hint_buf, sizeof(hint_buf), buf_used, decoded)) {
                        return InternalError::SecurityLimit;
                    }
                    const auto acol = ra.name.find(':');
                    const std::string_view alocal = acol == std::string_view::npos ? ra.name : ra.name.substr(acol + 1);
                    if (hcount == std::size(hint_attrs)) return InternalError::SecurityLimit;
                    hint_attrs[hcount++] = Attribute{alocal, decoded};
                }
                if (!safe_hint_attrs(ns_uri, local, {hint_attrs, hcount}, emit_depth, columns)) {
                    return InternalError::SecurityLimit;
                }
            }
            if (emit_event && out_event) {
                *out_event = Event{Event::Kind::Start, raw_name, raw_bytes, emit_depth, {}};
            }
            return kOk;
        }

        if (const auto* elem = element_name(raw_name)) {
            auto attrs = raw_attrs;
            // Plain attributes already point into the input and can be returned
            // directly. Keep declarations, escapes and aliases on the checked path.
            bool plain = known_plain_attrs;
            if (!plain) {
                plain = true;
                for (auto [name, value] : attrs) {
                    if (name == "xmlns" || name.find(':') != Text::npos || needs_normalization(value)) {
                        plain = false;
                        break;
                    }
                }
            }
            if (plain || inline_attributes(attrs)) {
                const auto& q = elem->qname;
                if (check_hints && elem->is_hint &&
                    !safe_hint_attrs(q.uri, q.local, attrs, emit_depth, columns)) {
                    return InternalError::SecurityLimit;
                }
                *out_event = {Event::Kind::Start, elem->expanded, raw_bytes, emit_depth, attrs};
                return kOk;
            }
        }

        storage_out->clear();
        attrs_out->clear();
        attr_refs->clear();

        StrRef elem_ref{};
        if (auto err = resolve_qname_to_strref(raw_name, false, elem_ref); err != kOk) return err;

        unsigned non_ns_count = 0;
        for (const auto& ra : raw_attrs) {
            if (ra.name == "xmlns" || ra.name.starts_with("xmlns:")) continue;
            ++non_ns_count;
        }
        if (!attrs_out->reserve(non_ns_count) || !attr_refs->reserve(non_ns_count)) {
            return InternalError::BudgetExceeded;
        }
        for (const auto& ra : raw_attrs) {
            if (ra.name == "xmlns" || ra.name.starts_with("xmlns:")) continue;
            StrRef name_ref{};
            if (auto err = resolve_qname_to_strref(ra.name, true, name_ref); err != kOk) return err;
            StrRef val_ref{};
            if (ra.value.find_first_of("&\r\n\t") == std::string_view::npos) {
                val_ref = StrRef{0, ra.value.size(), ra.value.data()};
            } else {
                std::size_t off = 0, len = 0;
                if (!append_decoded_attr(ra.value, *storage_out, off, len)) {
                    return InternalError::BudgetExceeded;
                }
                val_ref = StrRef{off, len, nullptr};
            }
            if (!attr_refs->push(AttrRef{name_ref, val_ref})) return InternalError::BudgetExceeded;
        }
        const char* base = storage_out->data();
        const std::string_view expanded_name = elem_ref.resolve(base);
        const bool hash_expanded = (attr_refs->size() > inline_attributes_count && alloc != nullptr);
        std::optional<Vec<std::uint32_t>> expanded_buckets;
        std::size_t expanded_mask = 0;
        if (hash_expanded) {
            expanded_buckets.emplace(*alloc, Budget::decompress);
            const std::size_t bcap = std::bit_ceil(attr_refs->size() * 2u);
            if (!expanded_buckets->append_uninitialized(bcap)) return InternalError::BudgetExceeded;
            std::memset(expanded_buckets->data(), 0, bcap * sizeof(std::uint32_t));
            expanded_mask = bcap - 1u;
        }
        for (std::size_t i = 0; i < attr_refs->size(); ++i) {
            const auto& ar = (*attr_refs)[i];
            const auto aname = ar.name.resolve(base);
            const auto aval = ar.value.resolve(base);
            // Reject duplicate expanded attribute names across distinct prefixes.
            if (hash_expanded) {
                std::size_t slot = static_cast<std::size_t>(fnv1a_sv(aname)) & expanded_mask;
                while ((*expanded_buckets)[slot] != 0) {
                    if ((*attrs_out)[(*expanded_buckets)[slot] - 1u].name == aname) {
                        return InternalError::InvalidXml;
                    }
                    slot = (slot + 1u) & expanded_mask;
                }
                (*expanded_buckets)[slot] = static_cast<std::uint32_t>(i + 1u);
            } else {
                for (std::size_t j = 0; j < i; ++j) {
                    if ((*attrs_out)[j].name == aname) return InternalError::InvalidXml;
                }
            }
            (void)attrs_out->push(Attribute{aname, aval});
        }
        Event ev{Event::Kind::Start, expanded_name, raw_bytes, emit_depth,
                 std::span<const Attribute>(attrs_out->data(), attrs_out->size())};
        if (check_hints && is_hint_local(ev.local())) {
            if (!safe_hint_attrs(ev.ns(), ev.local(), ev.attributes, ev.depth, columns)) {
                return InternalError::SecurityLimit;
            }
        }
        *out_event = ev;
        return kOk;
    }

    // Scan short unqualified attributes in one pass. No parser state except
    // scratch attributes changes on a miss. The full scanner handles namespace
    // declarations, normalized values, entity validation and large tags.
    OX_FORCEINLINE auto plain_attributes(const char* q, const char* end, unsigned& count, bool& self_close) noexcept -> const char* {
#if defined(OX_HAS_SSE2)
        const __m128i c_dquote = _mm_set1_epi8('"');
        const __m128i c_amp = _mm_set1_epi8('&');
        const __m128i c_lt = _mm_set1_epi8('<');
        const __m128i c_low = _mm_set1_epi8(0x1F);
        const __m128i zero = _mm_setzero_si128();
#endif
        while (q < end && *q == ' ') {
            ++q;
            if (q == end || count == std::size(attr_cache) ||
                !is_name_start(static_cast<unsigned char>(*q)) || *q == ':') {
                if (q < end && *q == '>') { self_close = false; return q + 1; }
                if (q + 1 < end && *q == '/' && q[1] == '>') { self_close = true; return q + 2; }
                return nullptr;
            }
            const char* start = q++;
            while (q < end && is_name_char(static_cast<unsigned char>(*q))) {
                if (*q == ':') return nullptr;
                ++q;
            }
            Text name(start, static_cast<std::size_t>(q - start));
            if (name == "xmlns" || end - q < 2 || *q != '=' || (q[1] != '"' && q[1] != '\'')) return nullptr;
            for (unsigned i = 0; i < count; ++i)
                if (same_name(name, attr_cache[i].name)) return nullptr;
            const char quote = q[1];
            q += 2;
            const char* value = q;
#if defined(OX_HAS_SSE2)
            if (end - q < 16) return nullptr;
            const __m128i c_quote = (quote == '"') ? c_dquote : _mm_set1_epi8(quote);
            {
                const auto v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
                const auto bad = _mm_or_si128(
                    _mm_cmpeq_epi8(_mm_subs_epu8(v, c_low), zero),
                    _mm_or_si128(_mm_cmpeq_epi8(v, c_amp), _mm_cmpeq_epi8(v, c_lt)));
                const auto mask = static_cast<unsigned>(_mm_movemask_epi8(
                    _mm_or_si128(bad, _mm_cmpeq_epi8(v, c_quote))));
                if (mask) {
                    q += std::countr_zero(mask);
                    if (*q != quote) return nullptr;
                } else {
                    q += 16;
                    for (;;) {
                        if (end - q < 16) return nullptr;
                        const auto v2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
                        const auto bad2 = _mm_or_si128(
                            _mm_cmpeq_epi8(_mm_subs_epu8(v2, c_low), zero),
                            _mm_or_si128(_mm_cmpeq_epi8(v2, c_amp), _mm_cmpeq_epi8(v2, c_lt)));
                        const auto mask2 = static_cast<unsigned>(_mm_movemask_epi8(
                            _mm_or_si128(bad2, _mm_cmpeq_epi8(v2, c_quote))));
                        if (!mask2) {
                            q += 16;
                            continue;
                        }
                        q += std::countr_zero(mask2);
                        if (*q != quote) return nullptr;
                        break;
                    }
                }
            }
#else
            while (q < end && *q != quote) {
                if (*q == '&' || *q == '<' || static_cast<unsigned char>(*q) < ' ') return nullptr;
                ++q;
            }
            if (q == end) return nullptr;
#endif
            attr_cache[count++] = {name, {value, static_cast<std::size_t>(q - value)}};
            ++q;
        }
        if (q < end && *q == '>') { self_close = false; return q + 1; }
        if (q + 1 < end && *q == '/' && q[1] == '>') { self_close = true; return q + 2; }
        return nullptr;
    }

    auto step(bool emit_event, Event* out_event) noexcept -> Expected<bool> {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (rejected) return std::unexpected(error_code());
        if (!pending_end.empty()) {
            pop_ns(depth + 1);
            if (emit_event && out_event)
                *out_event = Event{Event::Kind::End, pending_end, {input.data() + pos, 0}, depth + 1};
            pending_end = {};
            if (depth == 0 && root_seen) root_closed = true;
            return true;
        }

        const char* p = input.data();
        const std::size_t n = input.size();
        constexpr auto kOk = static_cast<InternalError>(-1);

        while (pos < n) {
            if (p[pos] == '<') {
                const std::size_t start = pos;
                if (pos + 1 >= n) return std::unexpected(fail_bool());
                const char next = p[pos + 1];

                // Comment <!-- ... -->
                if (next == '!') {
                    if (n - pos >= 4 && p[pos + 2] == '-' && p[pos + 3] == '-') {
                        pos += 4;
                        bool closed = false;
                        while (pos + 2 < n) {
                            if (p[pos] == '-' && p[pos + 1] == '-') {
                                if (p[pos + 2] != '>') return std::unexpected(fail_bool());
                                pos += 3;
                                closed = true;
                                break;
                            }
                            ++pos;
                        }
                        if (!closed) return std::unexpected(fail_bool());
                        continue;
                    }
                    // CDATA <![CDATA[ ... ]]>
                    if (n - pos >= 9 && std::memcmp(p + pos, "<![CDATA[", 9) == 0) {
                        if (depth == 0) return std::unexpected(fail_bool());
                        pos += 9;
                        const std::size_t cdata_start = pos;
                        bool closed = false;
                        while (pos + 2 < n) {
                            if (p[pos] == ']' && p[pos + 1] == ']' && p[pos + 2] == '>') {
                                pos += 3;
                                closed = true;
                                break;
                            }
                            ++pos;
                        }
                        if (!closed) return std::unexpected(fail_bool());
                        if (emit_event && out_event && !skip_text) {
                            *out_event = Event{Event::Kind::Text, {}, {p + cdata_start, pos - 3 - cdata_start}, depth};
                            return true;
                        }
                        continue;
                    }
                    // Reject DTD, ENTITY, ATTLIST, NOTATION, and any other <! declaration.
                    return std::unexpected(fail_bool());
                }

                // Processing instruction or XML declaration <? ... ?>
                if (next == '?') {
                    pos += 2;
                    bool closed = false;
                    while (pos + 1 < n) {
                        if (p[pos] == '?' && p[pos + 1] == '>') {
                            pos += 2;
                            closed = true;
                            break;
                        }
                        ++pos;
                    }
                    if (!closed) return std::unexpected(fail_bool());
                    continue;
                }

                // End tag </name>
                if (next == '/') {
                    if (depth == 0) return std::unexpected(fail_bool());
                    const std::string_view expected_name = stack[depth - 1];
                    const std::size_t elen = expected_name.size();
                    std::string_view matched_name;
                    if (pos + 2 + elen < n && p[pos + 2 + elen] == '>' &&
                        std::memcmp(p + pos + 2, expected_name.data(), elen) == 0) {
                        pos += elen + 3;
                        matched_name = expected_name;
                    } else {
                        pos += 2;
                        const std::string_view name = scan_name();
                        if (name.empty() || name != expected_name) return std::unexpected(fail_bool());
                        skip_ws();
                        if (pos >= n || p[pos] != '>') return std::unexpected(fail_bool());
                        ++pos;
                        matched_name = name;
                    }
                    const unsigned emit_depth = depth--;
                    if (emit_event && out_event) {
                        Text out_name;
                        if (const auto* elem = element_name(matched_name)) {
                            out_name = elem->expanded;
                        } else {
                            storage_out->clear();
                            StrRef ref{};
                            if (auto err = resolve_qname_to_strref(matched_name, false, ref); err != kOk) {
                                return std::unexpected(fail_err(err));
                            }
                            out_name = ref.resolve(storage_out->data());
                        }
                        *out_event = Event{Event::Kind::End, out_name, {p + start, pos - start}, emit_depth};
                    }
                    pop_ns(emit_depth);
                    if (depth == 0) root_closed = true;
                    return true;
                }

                // Start tag <name ...> or <name .../>
                if (depth == 0 && root_closed) return std::unexpected(fail_bool());
                if (depth >= limit) return std::unexpected(fail_bool(true));
                ++pos;
                const std::string_view name = scan_name();
                if (name.empty()) return std::unexpected(fail_bool());

                // Fast path for attribute-free start and self-closing tags.
                if (pos < n && p[pos] == '>') {
                    ++pos;
                    if (depth == 0) root_seen = true;
                    const unsigned emit_depth = depth + 1;
                    if (auto err = finalize_start_event(name, {p + start, pos - start}, emit_depth, {}, emit_event, out_event, true);
                        err != kOk) {
                        return std::unexpected(fail_err(err));
                    }
                    stack[depth++] = name;
                    return true;
                }
                if (pos + 1 < n && p[pos] == '/' && p[pos + 1] == '>') {
                    pos += 2;
                    if (depth == 0) root_seen = true;
                    const unsigned emit_depth = depth + 1;
                    if (auto err = finalize_start_event(name, {p + start, pos - start}, emit_depth, {}, emit_event, out_event, true);
                        err != kOk) {
                        return std::unexpected(fail_err(err));
                    }
                    if (emit_event && out_event) {
                        pending_end = out_event->name;
                    } else if (depth == 0) {
                        root_closed = true;
                    }
                    return true;
                }

                const unsigned emit_depth = depth + 1;
                auto* attrs = attr_cache;
                unsigned attr_count = 0;
                std::optional<Vec<std::uint32_t>> raw_buckets;
                bool raw_hashed = false;
                bool self_close = false;
                for (;;) {
                    const bool had_ws = skip_ws();
                    if (pos >= n) return std::unexpected(fail_bool());
                    if (p[pos] == '>') {
                        ++pos;
                        break;
                    }
                    if (p[pos] == '/' && pos + 1 < n && p[pos + 1] == '>') {
                        pos += 2;
                        self_close = true;
                        break;
                    }
                    if (!had_ws) return std::unexpected(fail_bool());
                    const std::string_view attr_name = scan_name();
                    if (attr_name.empty()) return std::unexpected(fail_bool());
                    if (attr_count == max_attributes) return std::unexpected(fail_bool(true));
                    if (!raw_hashed) {
                        for (unsigned k = 0; k < attr_count; ++k) {
                            if (attrs[k].name == attr_name) return std::unexpected(fail_bool());
                        }
                    } else {
                        if ((static_cast<std::size_t>(attr_count) + 1u) * 2u > raw_buckets->size()) {
                            const std::size_t new_cap = raw_buckets->size() * 2u;
                            Vec<std::uint32_t> next_buckets(*alloc, Budget::decompress);
                            if (!next_buckets.append_uninitialized(new_cap)) {
                                return std::unexpected(fail_err(InternalError::BudgetExceeded));
                            }
                            std::memset(next_buckets.data(), 0, new_cap * sizeof(std::uint32_t));
                            const std::size_t mask = new_cap - 1u;
                            for (unsigned k = 0; k < attr_count; ++k) {
                                std::size_t slot = static_cast<std::size_t>(fnv1a_sv(attrs[k].name)) & mask;
                                while (next_buckets[slot] != 0) slot = (slot + 1u) & mask;
                                next_buckets[slot] = k + 1u;
                            }
                            raw_buckets.emplace(std::move(next_buckets));
                        }
                        const std::size_t mask = raw_buckets->size() - 1u;
                        std::size_t slot = static_cast<std::size_t>(fnv1a_sv(attr_name)) & mask;
                        while ((*raw_buckets)[slot] != 0) {
                            if (attrs[(*raw_buckets)[slot] - 1u].name == attr_name) {
                                return std::unexpected(fail_bool());
                            }
                            slot = (slot + 1u) & mask;
                        }
                    }
                    if (pos < n && p[pos] != '=') skip_ws();
                    if (pos >= n || p[pos++] != '=') return std::unexpected(fail_bool());
                    if (pos < n && p[pos] != '"' && p[pos] != '\'') skip_ws();
                    if (pos >= n || (p[pos] != '"' && p[pos] != '\'')) return std::unexpected(fail_bool());
                    const char quote = p[pos++];
                    const std::size_t val_start = pos;
                    if (!scan_attr_value(quote)) return std::unexpected(fail_bool());
                    const std::string_view raw_val(p + val_start, pos - 1 - val_start);
                    if (attr_count < std::size(attr_cache)) {
                        attrs[attr_count] = {attr_name, raw_val};
                    } else {
                        // Continue the same scan after spilling. Re-scanning up
                        // to the current name can mistake it for a duplicate.
                        if (attr_count == std::size(attr_cache)) {
                            overflow_attrs->clear();
                            if (!overflow_attrs->append(attrs, attr_count))
                                return std::unexpected(fail_err(InternalError::BudgetExceeded));
                        }
                        if (!overflow_attrs->push({attr_name, raw_val}))
                            return std::unexpected(fail_err(InternalError::BudgetExceeded));
                        attrs = overflow_attrs->data();
                        if (!raw_hashed && alloc) {
                            raw_buckets.emplace(*alloc, Budget::decompress);
                            const std::size_t bcap = 128u;
                            if (!raw_buckets->append_uninitialized(bcap)) {
                                return std::unexpected(fail_err(InternalError::BudgetExceeded));
                            }
                            std::memset(raw_buckets->data(), 0, bcap * sizeof(std::uint32_t));
                            const std::size_t mask = bcap - 1u;
                            for (unsigned k = 0; k <= attr_count; ++k) {
                                std::size_t slot = static_cast<std::size_t>(fnv1a_sv(attrs[k].name)) & mask;
                                while ((*raw_buckets)[slot] != 0) slot = (slot + 1u) & mask;
                                (*raw_buckets)[slot] = k + 1u;
                            }
                            raw_hashed = true;
                        } else if (raw_hashed) {
                            const std::size_t mask = raw_buckets->size() - 1u;
                            std::size_t slot = static_cast<std::size_t>(fnv1a_sv(attr_name)) & mask;
                            while ((*raw_buckets)[slot] != 0) slot = (slot + 1u) & mask;
                            (*raw_buckets)[slot] = attr_count + 1u;
                        }
                    }
                    ++attr_count;
                    if (attr_name == "xmlns" || attr_name.starts_with("xmlns:")) {
                        const std::string_view prefix = attr_name == "xmlns" ? std::string_view{} : attr_name.substr(6);
                        if (prefix == "xmlns") return std::unexpected(fail_bool());
                        std::string_view decoded_uri = raw_val;
                        std::size_t uri_off = 0, uri_len = 0;
                        bool owned_uri = false;
                        if (needs_normalization(raw_val)) {
                            if (!ns_uri_storage) return std::unexpected(fail_err(InternalError::BudgetExceeded));
                            if (!append_decoded_attr(raw_val, *ns_uri_storage, uri_off, uri_len)) {
                                return std::unexpected(fail_err(InternalError::BudgetExceeded));
                            }
                            decoded_uri = std::string_view(ns_uri_storage->data() + uri_off, uri_len);
                            owned_uri = true;
                        }
                        if (prefix == "xml") {
                            if (decoded_uri != kXmlNsUri) return std::unexpected(fail_bool());
                            if (owned_uri) ns_uri_storage->truncate(uri_off);
                            continue;
                        }
                        if (decoded_uri == kXmlNsUri || decoded_uri == kXmlnsNsUri) {
                            return std::unexpected(fail_bool());
                        }
                        if (!prefix.empty() && decoded_uri.empty()) return std::unexpected(fail_bool());
                        if (!push_ns(prefix, owned_uri ? std::string_view{} : decoded_uri,
                                     emit_depth, uri_off, uri_len, owned_uri)) {
                            return std::unexpected(fail_err(oom ? InternalError::BudgetExceeded : InternalError::SecurityLimit));
                        }
                    }
                }

                if (auto err = finalize_start_event(name, {p + start, pos - start}, emit_depth,
                                                    {attrs, attr_count}, emit_event, out_event);
                    err != kOk) {
                    return std::unexpected(fail_err(err));
                }

                if (depth == 0) root_seen = true;
                if (self_close) {
                    if (emit_event && out_event) {
                        pending_end = out_event->name;
                    } else {
                        pop_ns(emit_depth);
                        if (depth == 0) root_closed = true;
                    }
                } else {
                    stack[depth++] = name;
                }
                return true;
            }

            // Text content (outside root: whitespace only).
            const std::size_t text_start = pos;
            if (depth == 0) {
                skip_ws();
                if (pos < n && p[pos] != '<') return std::unexpected(fail_bool());
                continue;
            }
#if defined(OX_HAS_SSE2)
            // Probe 16 bytes first so short Excel text tokens avoid 4 XMM loads.
            if (pos + 16 <= n) {
                unsigned m16 = bitmask_text16(p + pos);
                if (m16) {
                    const std::size_t base = pos;
                    bool hit_tag = false;
                    while (m16) {
                        const unsigned bit = static_cast<unsigned>(std::countr_zero(m16));
                        const std::size_t at = base + bit;
                        if (at < pos) {
                            m16 &= m16 - 1;
                            continue;
                        }
                        const char c = p[at];
                        if (c == '<') {
                            pos = at;
                            hit_tag = true;
                            break;
                        }
                        if (c == ']') {
                            if (at + 2 < n && p[at + 1] == ']' && p[at + 2] == '>') return std::unexpected(fail_bool());
                            pos = at + 1;
                            m16 &= m16 - 1;
                            continue;
                        }
                        pos = at;
                        if (!validate_entity(p, n, pos)) return std::unexpected(fail_bool());
                        if (pos >= base + 16) break;
                        m16 &= m16 - 1;
                    }
                    if (hit_tag) {
                        if (pos > text_start && emit_event && out_event && !skip_text) {
                            *out_event = Event{Event::Kind::Text, {}, {p + text_start, pos - text_start}, depth};
                            return true;
                        }
                        continue;
                    }
                    if (pos == base) pos = base + 16;
                } else {
                    pos += 16;
                }
            }
            while (pos + 64 <= n) {
                std::uint64_t mask = bitmask_text64(p + pos);
                if (!mask) {
                    pos += 64;
                    continue;
                }
                const std::size_t base = pos;
                bool hit_tag = false;
                while (mask) {
                    const unsigned bit = static_cast<unsigned>(std::countr_zero(mask));
                    const std::size_t at = base + bit;
                    if (at < pos) {
                        mask &= mask - 1;
                        continue;
                    }
                    const char c = p[at];
                    if (c == '<') {
                        pos = at;
                        hit_tag = true;
                        break;
                    }
                    if (c == ']') {
                        if (at + 2 < n && p[at + 1] == ']' && p[at + 2] == '>') return std::unexpected(fail_bool());
                        pos = at + 1;
                        mask &= mask - 1;
                        continue;
                    }
                    // c == '&'
                    pos = at;
                    if (!validate_entity(p, n, pos)) return std::unexpected(fail_bool());
                    if (pos >= base + 64) break;
                    mask &= mask - 1;
                }
                if (hit_tag) break;
                if (pos == base) pos = base + 64;
            }
#endif
            while (pos < n && p[pos] != '<') {
                const char c = p[pos];
                if (c == '&') {
                    if (!validate_entity(p, n, pos)) return std::unexpected(fail_bool());
                    continue;
                }
                if (c == ']' && pos + 2 < n && p[pos + 1] == ']' && p[pos + 2] == '>') {
                    return std::unexpected(fail_bool());
                }
                ++pos;
            }
            if (pos > text_start && emit_event && out_event && !skip_text) {
                *out_event = Event{Event::Kind::Text, {}, {p + text_start, pos - text_start}, depth};
                return true;
            }
        }

        if (depth != 0 || !root_seen) return std::unexpected(fail_bool());
        done = true;
        return false;
    }
};

struct XmlPull::Parser : XmlPullState {
    EventStorage inline_events;
    Vec<Attribute> owned_raw;
    Vec<Attribute> owned_attrs;
    String owned_storage;
    Vec<NsBinding> owned_ns;
    String owned_ns_storage;
    Vec<AttrRef> owned_refs;

    explicit Parser(EnvAllocator& a) noexcept
        : owned_raw(a, Budget::decompress),
          owned_attrs(a, Budget::decompress),
          owned_storage(a, Budget::decompress),
          owned_ns(a, Budget::decompress),
          owned_ns_storage(a, Budget::decompress),
          owned_refs(a, Budget::decompress) {
        alloc = &a;
        fast = &inline_events;
        overflow_attrs = &owned_raw;
        attrs_out = &owned_attrs;
        storage_out = &owned_storage;
        ns_overflow = &owned_ns;
        ns_uri_storage = &owned_ns_storage;
        attr_refs = &owned_refs;
    }
};

XmlPull::~XmlPull() {
    if (!parser_) return;
    auto* alloc = parser_->alloc;
    std::destroy_at(parser_);
    if (alloc) alloc->release(Budget::decompress, parser_, sizeof(Parser));
}

auto XmlPull::open(EnvAllocator& alloc, std::string_view bytes, const Limits& limits) noexcept -> Expected<void> {
    if (parser_) return std::unexpected(InternalError::InvalidArgument);
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (bytes.empty() || bytes.size() > limits.max_part_bytes || bytes.size() > INT_MAX) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEFu &&
        static_cast<unsigned char>(bytes[1]) == 0xBBu && static_cast<unsigned char>(bytes[2]) == 0xBFu) {
        bytes.remove_prefix(3);
        if (bytes.empty()) return std::unexpected(InternalError::InvalidXml);
    }
    if (!validate_utf8_and_xml(bytes)) return std::unexpected(InternalError::InvalidXml);
    auto mem = alloc.allocate(Budget::decompress, sizeof(Parser));
    if (!mem) return std::unexpected(mem.error());
    parser_ = std::construct_at(static_cast<Parser*>(*mem), alloc);
    parser_->input = bytes;
    parser_->cancel = limits.cancel;
    parser_->limit = std::min(limits.max_depth, 256u);
    return {};
}

auto validate_xml(std::string_view bytes, const Limits& limits) noexcept -> Expected<void> {
    // Only large tags need the spill buffers. Allow for previous capacities
    // during growth. Package readers use the caller's decompression account.
    ox::Limits budget{};
    budget[static_cast<unsigned>(Budget::decompress)] =
        2 * max_attributes * (sizeof(Attribute) + sizeof(NsBinding) + sizeof(QName) + sizeof(std::uint32_t)) + 65536u;
    EnvAllocator scratch(budget);
    return validate_xml(scratch, bytes, limits);
}

auto validate_xml(EnvAllocator& scratch, std::string_view bytes, const Limits& limits) noexcept -> Expected<void> {
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (bytes.empty() || bytes.size() > limits.max_part_bytes || bytes.size() > INT_MAX) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEFu &&
        static_cast<unsigned char>(bytes[1]) == 0xBBu && static_cast<unsigned char>(bytes[2]) == 0xBFu) {
        bytes.remove_prefix(3);
        if (bytes.empty()) return std::unexpected(InternalError::InvalidXml);
    }
    if (!validate_utf8_and_xml(bytes)) return std::unexpected(InternalError::InvalidXml);
    Vec<Attribute> overflow(scratch, Budget::decompress);
    Vec<NsBinding> ns_overflow(scratch, Budget::decompress);
    String ns_storage(scratch, Budget::decompress);
    XmlPullState parser{};
    parser.alloc = &scratch;
    parser.overflow_attrs = &overflow;
    parser.ns_overflow = &ns_overflow;
    parser.ns_uri_storage = &ns_storage;
    parser.input = bytes;
    parser.cancel = limits.cancel;
    parser.limit = std::min(limits.max_depth, 256u);
    for (;;) {
        auto r = parser.step(false, nullptr);
        if (!r) return std::unexpected(r.error());
        if (!*r) return {};
    }
}

auto XmlPull::next() noexcept -> Expected<Event> {
    if (!parser_) return std::unexpected(InternalError::InvalidArgument);
    auto& s = *parser_;
    if (s.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    s.last_start = {};
    if (s.done) return Event{Event::Kind::Finished, {}, {}, 0};
    // Commit a token only after a complete match. A cache hit proves that
    // this exact QName resolved in the current scope. All declarations and
    // security-sensitive hints must still pass through the full scanner.
    const auto left = s.input.size() - s.pos;
    if (s.depth && s.pending_end.empty() && !s.rejected && left >= 16) {
        const char* p = s.input.data() + s.pos;
        const char* const end = p + left;
        if (*p != '<') {
#if defined(OX_HAS_SSE2)
            const auto mask = bitmask_text16(p);
            const auto len = static_cast<std::size_t>(std::countr_zero(mask));
            if (mask && p[len] == '<') {
                s.pos += len;
                return Event{Event::Kind::Text, {}, {p, len}, s.depth};
            }
#endif
        } else if (p[1] == '/') {
            const auto raw = s.stack[s.depth - 1];
            const auto len = raw.size() + 3;
            if (const auto* hit = s.cached_name(raw); hit && len <= left && p[len - 1] == '>' &&
                XmlPullState::same_name(raw, {p + 2, raw.size()})) {
                const auto d = s.depth--;
                if (!s.depth) s.root_closed = true;
                s.pop_ns(d);
                s.pos += len;
                return Event{Event::Kind::End, hit->expanded, {p, len}, d};
            }
        } else if (s.depth < s.limit && is_name_start(static_cast<unsigned char>(p[1]))) {
            const char* q = p + 2;
            while (q < end && is_name_char(static_cast<unsigned char>(*q))) ++q;
            Text raw(p + 1, static_cast<std::size_t>(q - p - 1));
            if (const auto* hit = s.cached_name(raw); hit && !hit->is_hint) {
                unsigned count = 0;
                bool self_close = false;
                if (q < end && *q == '>') {
                    ++q;
                } else if (q + 1 < end && *q == '/' && q[1] == '>') {
                    q += 2;
                    self_close = true;
                } else {
                    q = s.plain_attributes(q, end, count, self_close);
                }
                if (q) {
                    const auto len = static_cast<std::size_t>(q - p);
                    const unsigned emit_depth = s.depth + 1;
                    s.pos += len;
                    s.last_start = {p, len};
                    if (self_close) {
                        s.pending_end = hit->expanded;
                    } else {
                        s.stack[s.depth++] = raw;
                    }
                    return Event{Event::Kind::Start, hit->expanded, s.last_start, emit_depth, {s.attr_cache, count}};
                }
            }
        }
    }
    Event event{};
    auto r = s.step(true, &event);
    if (!r) return std::unexpected(r.error());
    if (!*r) return Event{Event::Kind::Finished, {}, {}, 0};
    if (event.kind == Event::Kind::Start) s.last_start = event.bytes;
    return event;
}

auto inspect_xml_stream(EnvAllocator& alloc, Text xml, const Limits& limits,
                        bool always_notify, const InspectCallbacks& cb) noexcept -> Expected<void> {
    if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (xml.empty() || xml.size() > limits.max_part_bytes || xml.size() > INT_MAX) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (xml.size() >= 3 && static_cast<unsigned char>(xml[0]) == 0xEFu &&
        static_cast<unsigned char>(xml[1]) == 0xBBu && static_cast<unsigned char>(xml[2]) == 0xBFu) {
        xml.remove_prefix(3);
        if (xml.empty()) return std::unexpected(InternalError::InvalidXml);
    }
    if (!validate_utf8_and_xml(xml)) return std::unexpected(InternalError::InvalidXml);

    struct InspectParser : XmlPullState {
        EventStorage inline_events;
        Vec<Attribute> owned_raw;
        Vec<Attribute> owned_attrs;
        String owned_storage;
        Vec<NsBinding> owned_ns;
        String owned_ns_storage;
        Vec<AttrRef> owned_refs;

        explicit InspectParser(EnvAllocator& a) noexcept
            : owned_raw(a, Budget::decompress),
              owned_attrs(a, Budget::decompress),
              owned_storage(a, Budget::decompress),
              owned_ns(a, Budget::decompress),
              owned_ns_storage(a, Budget::decompress),
              owned_refs(a, Budget::decompress) {
            alloc = &a;
            fast = &inline_events;
            overflow_attrs = &owned_raw;
            attrs_out = &owned_attrs;
            storage_out = &owned_storage;
            ns_overflow = &owned_ns;
            ns_uri_storage = &owned_ns_storage;
            attr_refs = &owned_refs;
        }
    };

    auto mem = alloc.allocate(Budget::decompress, sizeof(InspectParser));
    if (!mem) return std::unexpected(mem.error());
    auto* parser = std::construct_at(static_cast<InspectParser*>(*mem), alloc);
    struct Guard {
        EnvAllocator& a;
        InspectParser* p;
        ~Guard() {
            if (!p) return;
            std::destroy_at(p);
            a.release(Budget::decompress, p, sizeof(InspectParser));
        }
    } guard{alloc, parser};

    auto& s = *parser;
    s.input = xml;
    s.cancel = limits.cancel;
    s.limit = std::min(limits.max_depth, 256u);
    s.skip_text = true;

    InspectAncestor ancestors[257]{};
    String name_pool(alloc, Budget::decompress);
    String name_stack(alloc, Budget::decompress);
    if (!name_pool.reserve(1024) || !name_stack.reserve(1024)) return exceeded;
    constexpr std::size_t kNamePoolCap = 65536u;

    auto lookup_ns_cb = [](void* ctx, Text prefix) noexcept -> Text {
        return static_cast<XmlPullState*>(ctx)->lookup_ns(prefix);
    };

    auto ensure_classified = [&](CachedName& hit) noexcept -> Expected<void> {
        if (hit.hook_ready) return {};
        const void* entry = nullptr;
        hit.hook_flags = cb.classify(cb.ctx, hit.expanded, &entry);
        hit.hook_entry = entry;
        if (!entry && name_pool.size() + hit.expanded.size() <= kNamePoolCap) {
            hit.pool_off = static_cast<std::uint32_t>(name_pool.size());
            hit.pool_len = static_cast<std::uint32_t>(hit.expanded.size());
            if (!name_pool.append(hit.expanded.data(), hit.expanded.size())) return exceeded;
            hit.hook_pooled = true;
        } else if (entry) {
            hit.hook_pooled = true;
            hit.pool_off = 0;
            hit.pool_len = 0;
        } else {
            hit.hook_pooled = false;
            hit.pool_off = 0;
            hit.pool_len = 0;
        }
        hit.hook_ready = true;
        return {};
    };

    Event ev{};
    for (;;) {
        if (s.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (s.done) return {};

        auto left = s.input.size() - s.pos;
        if (s.depth && s.pending_end.empty() && !s.rejected && left >= 16) {
            const char* p = s.input.data() + s.pos;
            const char* const end = p + left;
            if (*p != '<') {
#if defined(OX_HAS_SSE2)
                while (left >= 16 && *p != '<') {
                    const auto mask = bitmask_text16(p);
                    if (!mask) {
                        s.pos += 16;
                        p += 16;
                        left -= 16;
                        continue;
                    }
                    const auto len = static_cast<std::size_t>(std::countr_zero(mask));
                    if (p[len] == '<') {
                        s.pos += len;
                        p += len;
                        left -= len;
                    }
                    break;
                }
#endif
            }
            if (left >= 16 && *p == '<') {
                if (p[1] == '/') {
                    const auto raw = s.stack[s.depth - 1];
                    const auto len = raw.size() + 3;
                    if (const auto* hit = s.cached_name(raw); hit && len <= left && p[len - 1] == '>' &&
                        XmlPullState::same_name(raw, {p + 2, raw.size()})) {
                        const unsigned emit_depth = s.depth--;
                        const std::size_t top = s.depth;
                        if (!s.depth) s.root_closed = true;
                        s.pop_ns(emit_depth);
                        s.pos += len;
                        const auto& anc = ancestors[top];
                        if (always_notify || (anc.flags & kInspectHasReqChild)) {
                            const Event end_ev{Event::Kind::End, hit->expanded, {p, len}, emit_depth};
                            if (auto r = cb.on_end(cb.ctx, end_ev, anc.entry, ancestors, top + 1, name_pool, name_stack); !r) {
                                return r;
                            }
                        }
                        if (!anc.pooled) name_stack.truncate(anc.name_off);
                        continue;
                    }
                } else if (s.depth < s.limit && is_name_start(static_cast<unsigned char>(p[1]))) {
                    const char* q = p + 2;
                    while (q < end && is_name_char(static_cast<unsigned char>(*q))) ++q;
                    Text raw(p + 1, static_cast<std::size_t>(q - p - 1));
                    if (auto* hit = s.cached_name_mut(raw); hit && !hit->is_hint) {
                        unsigned count = 0;
                        bool self_close = false;
                        if (q < end && *q == '>') {
                            ++q;
                        } else if (q + 1 < end && *q == '/' && q[1] == '>') {
                            q += 2;
                            self_close = true;
                        } else {
                            q = s.plain_attributes(q, end, count, self_close);
                        }
                        if (q) {
                            const auto len = static_cast<std::size_t>(q - p);
                            s.pos += len;
                            if (!hit->hook_ready) {
                                if (auto r = ensure_classified(*hit); !r) return r;
                            }
                            const std::size_t cur_idx = s.depth;
                            const std::uint32_t ord = cur_idx ? ++ancestors[cur_idx - 1].children : 1u;
                            const bool need_start =
                                always_notify || s.saw_mc_ns || cur_idx == 0 ||
                                (ancestors[cur_idx - 1].flags & kInspectHasChildRules) != 0 ||
                                (hit->hook_flags & (kInspectHasChildRules | kInspectHasReqChild)) != 0 ||
                                ((hit->hook_flags & kInspectHasAttrs) != 0 &&
                                 (count > 0 || (hit->hook_flags & kInspectHasReqAttr) != 0));
                            if (self_close) {
                                const bool need_end = always_notify || (hit->hook_flags & kInspectHasReqChild) != 0;
                                if (!need_start && !need_end) continue;
                                std::uint32_t off = hit->pool_off;
                                std::uint32_t nlen = hit->pool_len;
                                if (!hit->hook_pooled) {
                                    off = static_cast<std::uint32_t>(name_stack.size());
                                    nlen = static_cast<std::uint32_t>(hit->expanded.size());
                                    if (!name_stack.append(hit->expanded.data(), hit->expanded.size())) return exceeded;
                                }
                                ancestors[cur_idx] = InspectAncestor{
                                    hit->hook_entry, off, nlen, ord, 0u, hit->hook_flags, hit->hook_pooled
                                };
                                const unsigned emit_depth = static_cast<unsigned>(cur_idx + 1);
                                if (need_start) {
                                    const Event start_ev{Event::Kind::Start, hit->expanded, {p, len}, emit_depth,
                                                         {s.attr_cache, count}};
                                    if (auto r = cb.on_start(cb.ctx, start_ev, hit->hook_entry, ancestors, cur_idx + 1,
                                                             name_pool, name_stack, lookup_ns_cb, &s); !r) {
                                        return r;
                                    }
                                }
                                if (need_end) {
                                    const Event end_ev{Event::Kind::End, hit->expanded, {p + len, 0}, emit_depth};
                                    if (auto r = cb.on_end(cb.ctx, end_ev, hit->hook_entry, ancestors, cur_idx + 1,
                                                           name_pool, name_stack); !r) {
                                        return r;
                                    }
                                }
                                if (!hit->hook_pooled) name_stack.truncate(off);
                                continue;
                            }
                            std::uint32_t off = hit->pool_off;
                            std::uint32_t nlen = hit->pool_len;
                            if (!hit->hook_pooled) {
                                off = static_cast<std::uint32_t>(name_stack.size());
                                nlen = static_cast<std::uint32_t>(hit->expanded.size());
                                if (!name_stack.append(hit->expanded.data(), hit->expanded.size())) return exceeded;
                            }
                            ancestors[cur_idx] = InspectAncestor{
                                hit->hook_entry, off, nlen, ord, 0u, hit->hook_flags, hit->hook_pooled
                            };
                            s.stack[s.depth++] = raw;
                            if (need_start) {
                                const Event start_ev{Event::Kind::Start, hit->expanded, {p, len},
                                                     static_cast<unsigned>(cur_idx + 1), {s.attr_cache, count}};
                                if (auto r = cb.on_start(cb.ctx, start_ev, hit->hook_entry, ancestors, cur_idx + 1,
                                                         name_pool, name_stack, lookup_ns_cb, &s); !r) {
                                    return r;
                                }
                            }
                            continue;
                        }
                    }
                }
            }
        }

        auto r = s.step(true, &ev);
        if (!r) return std::unexpected(r.error());
        if (!*r) return {};
        if (ev.kind == Event::Kind::Text) continue;
        if (ev.kind == Event::Kind::Start) {
            if (ev.depth == 0 || ev.depth > 256) return unsafe;
            const std::size_t cur_idx = ev.depth - 1;
            const std::uint32_t ord = cur_idx ? ++ancestors[cur_idx - 1].children : 1u;
            const void* entry = nullptr;
            const std::uint8_t flags = cb.classify(cb.ctx, ev.name, &entry);
            std::uint32_t off = 0;
            std::uint32_t nlen = 0;
            bool pooled = false;
            if (entry) {
                pooled = true;
            } else {
                off = static_cast<std::uint32_t>(name_stack.size());
                nlen = static_cast<std::uint32_t>(ev.name.size());
                if (!name_stack.append(ev.name.data(), ev.name.size())) return exceeded;
            }
            ancestors[cur_idx] = InspectAncestor{entry, off, nlen, ord, 0u, flags, pooled};
            if (auto sr = cb.on_start(cb.ctx, ev, entry, ancestors, cur_idx + 1,
                                      name_pool, name_stack, lookup_ns_cb, &s); !sr) {
                return sr;
            }
        } else if (ev.kind == Event::Kind::End) {
            if (ev.depth == 0 || ev.depth > 256) return unsafe;
            const std::size_t top = ev.depth - 1;
            const auto& anc = ancestors[top];
            if (auto er = cb.on_end(cb.ctx, ev, anc.entry, ancestors, top + 1, name_pool, name_stack); !er) {
                return er;
            }
            if (!anc.pooled) name_stack.truncate(anc.name_off);
        }
    }
}

// Character data keeps tabs and line feeds, unlike attribute normalization.
auto XmlPull::append_text(const Event& event, String& out) const noexcept -> Expected<void> {
    if (!parser_ || event.kind != Event::Kind::Text) return std::unexpected(InternalError::InvalidArgument);
    const auto raw = event.bytes;
    const auto input = parser_->input;
    const auto offset = static_cast<std::size_t>(raw.data() - input.data());
    const bool cdata = offset >= 9 && input.substr(offset - 9, 9) == "<![CDATA[";
    for (std::size_t pos = 0; pos < raw.size();) {
        auto end = raw.find_first_of(cdata ? "\r" : "&\r", pos);
        if (end == raw.npos) end = raw.size();
        if (auto r = out.append(raw.data() + pos, end - pos); !r) return r;
        if (end == raw.size()) break;
        pos = end;
        if (raw[pos] == '&') {
            uint32_t cp{};
            if (!parse_entity(raw.data(), raw.size(), pos, &cp)) return std::unexpected(InternalError::InvalidXml);
            char bytes[4];
            if (auto r = out.append(bytes, append_utf8(cp, bytes)); !r) return r;
        } else {
            ++pos;
            if (pos < raw.size() && raw[pos] == '\n') ++pos;
            if (auto r = out.push('\n'); !r) return r;
        }
    }
    return {};
}

auto XmlPull::opaque(const Event& start) noexcept -> Expected<OpaqueUnknownXmlElement> {
    if (!parser_ || start.kind != Event::Kind::Start) return std::unexpected(InternalError::InvalidArgument);
    auto& s = *parser_;
    const unsigned target_depth = s.pending_end.empty() ? s.depth : s.depth + 1;
    if (s.last_start.empty() || start.bytes.data() != s.last_start.data() ||
        start.bytes.size() != s.last_start.size() || start.depth != target_depth)
        return std::unexpected(InternalError::InvalidArgument);
    const char* begin = start.bytes.data();
    s.last_start = {};
    if (!s.pending_end.empty()) {
        s.pending_end = {};
        s.pop_ns(target_depth);
        if (s.depth == 0 && s.root_seen) s.root_closed = true;
        return OpaqueUnknownXmlElement{{begin, start.bytes.size()}};
    }
    while (s.depth >= target_depth) {
        auto r = s.step(false, nullptr);
        if (!r) return std::unexpected(r.error());
        if (!*r) return std::unexpected(InternalError::InvalidXml);
    }
    return OpaqueUnknownXmlElement{{begin, static_cast<std::size_t>(s.input.data() + s.pos - begin)}};
}

auto XmlPull::lookup_ns(std::string_view prefix) const noexcept -> std::string_view {
    return parser_ ? parser_->lookup_ns(prefix) : std::string_view{};
}

}  // namespace ox::opc
