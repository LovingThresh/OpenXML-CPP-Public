#include "DeflateSession.hpp"
#include "PartWorkers.hpp"
#include "XmlText.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <chrono>
#include <condition_variable>
#ifdef OPENXML_INFLATE_PROBES
#include "InflateProbe.hpp"
#endif
#include <thread>
#include <limits>
#include <zlib.h>
#ifndef OPENXML_STRICT_ZIP_OPEN
#define OPENXML_STRICT_ZIP_OPEN 0
#endif
#if !defined(__wasm__) && (defined(_M_X64) || defined(__x86_64__))
#define OX_HAS_X64_CRC 1
#include <smmintrin.h>
#include <wmmintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#endif

namespace ox::opc {
std::atomic<int> g_parallel_spawn_fail_after{-1};

void set_parallel_spawn_fail_after_for_test(int count) noexcept {
    g_parallel_spawn_fail_after.store(count, std::memory_order_relaxed);
}

namespace {
using Bytes = std::span<const std::byte>;
constexpr auto malformed = std::unexpected(InternalError::MalformedArchive);
constexpr auto denied = std::unexpected(InternalError::SecurityLimit);

#if defined(OX_HAS_X64_CRC)
// A lambda's call operator does not inherit the enclosing target on GCC.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((target("pclmul,sse4.1")))
#endif
inline auto fold(__m128i x, __m128i k, __m128i next) noexcept -> __m128i {
    const __m128i lo = _mm_clmulepi64_si128(x, k, 0x00);
    const __m128i hi = _mm_clmulepi64_si128(x, k, 0x11);
    return _mm_xor_si128(_mm_xor_si128(lo, hi), next);
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((target("pclmul,sse4.1")))
#endif
auto crc32_pclmul(const std::byte* data, std::size_t len) noexcept -> std::uint32_t {
    // Reflected IEEE 802.3 CRC-32 (0xEDB88320) constants for 4x16B folding and Barrett reduction.
    constexpr std::uint64_t k1 = 0x154442BD4ULL; // x^(512+32) mod P, reflected << 1
    constexpr std::uint64_t k2 = 0x1C6E41596ULL; // x^(512-32) mod P, reflected << 1
    constexpr std::uint64_t k3 = 0x1751997D0ULL; // x^(128+32) mod P, reflected << 1
    constexpr std::uint64_t k4 = 0x0CCAA009EULL; // x^(128-32) mod P, reflected << 1
    constexpr std::uint64_t k6 = 0x163CD6124ULL; // x^64 mod P, reflected << 1
    constexpr std::uint64_t kMu = 0x1F7011641ULL;
    constexpr std::uint64_t kPoly = 0x1DB710641ULL;

    const __m128i k1k2 = _mm_set_epi64x(static_cast<long long>(k2), static_cast<long long>(k1));
    const __m128i k3k4 = _mm_set_epi64x(static_cast<long long>(k4), static_cast<long long>(k3));
    const __m128i mask32 = _mm_set_epi32(0, 0, 0, static_cast<int>(0xFFFFFFFFu));

    const auto* p = reinterpret_cast<const __m128i*>(data);
    __m128i x0 = _mm_xor_si128(_mm_loadu_si128(p), mask32);
    __m128i x1 = _mm_loadu_si128(p + 1);
    __m128i x2 = _mm_loadu_si128(p + 2);
    __m128i x3 = _mm_loadu_si128(p + 3);
    p += 4;
    len -= 64;

    while (len >= 64) {
        x0 = fold(x0, k1k2, _mm_loadu_si128(p));
        x1 = fold(x1, k1k2, _mm_loadu_si128(p + 1));
        x2 = fold(x2, k1k2, _mm_loadu_si128(p + 2));
        x3 = fold(x3, k1k2, _mm_loadu_si128(p + 3));
        p += 4;
        len -= 64;
    }

    x1 = fold(x0, k3k4, x1);
    x2 = fold(x1, k3k4, x2);
    x3 = fold(x2, k3k4, x3);

    while (len >= 16) {
        x3 = fold(x3, k3k4, _mm_loadu_si128(p));
        ++p;
        len -= 16;
    }

    // Reduce 128 -> 64 -> 32 bits.
    x3 = _mm_xor_si128(_mm_srli_si128(x3, 8), _mm_clmulepi64_si128(x3, k3k4, 0x10));
    const __m128i k6_vec = _mm_set_epi64x(0, static_cast<long long>(k6));
    x3 = _mm_xor_si128(_mm_clmulepi64_si128(_mm_and_si128(x3, mask32), k6_vec, 0x00), _mm_srli_si128(x3, 4));
    const __m128i mu_vec = _mm_set_epi64x(0, static_cast<long long>(kMu));
    const __m128i p_vec = _mm_set_epi64x(0, static_cast<long long>(kPoly));
    __m128i t = _mm_and_si128(_mm_clmulepi64_si128(_mm_and_si128(x3, mask32), mu_vec, 0x00), mask32);
    t = _mm_clmulepi64_si128(t, p_vec, 0x00);
    const std::uint32_t crc = static_cast<std::uint32_t>(_mm_extract_epi32(_mm_xor_si128(x3, t), 1)) ^ 0xFFFFFFFFu;
    if (!len) return crc;
    return static_cast<std::uint32_t>(crc32(crc, reinterpret_cast<const Bytef*>(p), static_cast<uInt>(len)));
}

auto has_pclmul_sse41() noexcept -> bool {
    static const bool supported = []() noexcept -> bool {
#if defined(_MSC_VER)
        int info[4]{};
        __cpuid(info, 1);
        return ((info[2] & (1 << 1)) != 0) && ((info[2] & (1 << 19)) != 0);
#elif defined(__GNUC__) || defined(__clang__)
        return __builtin_cpu_supports("pclmul") && __builtin_cpu_supports("sse4.1");
#else
        return false;
#endif
    }();
    return supported;
}
#endif

auto u16(Bytes b, std::size_t i) noexcept -> unsigned {
    return unsigned(b[i]) | unsigned(b[i+1]) << 8;
}
auto u32(Bytes b, std::size_t i) noexcept -> unsigned { return u16(b, i) | u16(b, i+2) << 16; }
auto hex(char c) noexcept -> int {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    return -1;
}

} // namespace

auto canonical(std::string_view raw, char* dest) noexcept -> Expected<std::string_view> {
    std::size_t n = 0, segment = 0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        unsigned char c = raw[i];
        if (c == '%') {
            if (i+2 >= raw.size() || hex(raw[i+1]) < 0 || hex(raw[i+2]) < 0) return malformed;
            c = static_cast<unsigned char>(16 * hex(raw[i+1]) + hex(raw[i+2]));
            if (c == '/' || c == '%') return malformed;
            i += 2;
        }
        if (c < 32 || c == 127 || c == '\\' || c == ':' || c == '?' || c == '#') return malformed;
        if (c == '/') {
            if (segment == n || dest[n-1] == '.') return malformed;
            segment = n+1;
        }
        dest[n++] = static_cast<char>(c >= 'A' && c <= 'Z' ? c+32 : c);
    }
    if (!n || dest[n-1] == '.' || dest[n-1] == '/') return malformed;
    return std::string_view(dest, n);
}

namespace {
struct Entry {
    std::size_t begin, payload, end;
    unsigned plain, compressed, crc, method;
    std::string_view name, original;
};

// zlib uses a C allocator pair, so store the debit in an aligned prefix.
voidpf zalloc(voidpf opaque, uInt count, uInt width) noexcept {
    constexpr auto prefix = sizeof(std::max_align_t);
    if (!width || count > (SIZE_MAX-prefix)/width) return nullptr;
    auto size = prefix + std::size_t(count)*width;
    auto r = static_cast<EnvAllocator*>(opaque)->allocate(Budget::decompress, size);
    if (!r) return nullptr;
    std::memcpy(*r, &size, sizeof(size));
    return static_cast<std::byte*>(*r) + prefix;
}
void zfree(voidpf opaque, voidpf ptr) noexcept {
    if (!ptr) return;
    auto start = static_cast<std::byte*>(ptr) - sizeof(std::max_align_t);
    std::size_t size;
    std::memcpy(&size, start, sizeof(size));
    static_cast<EnvAllocator*>(opaque)->release(Budget::decompress, start, size);
}

voidpf zalloc_staging(voidpf opaque, uInt count, uInt width) noexcept {
    constexpr auto prefix = sizeof(std::max_align_t);
    if (!width || count > (SIZE_MAX-prefix)/width) return nullptr;
    auto size = prefix + std::size_t(count)*width;
    auto r = static_cast<EnvAllocator*>(opaque)->allocate(Budget::staging, size);
    if (!r) return nullptr;
    std::memcpy(*r, &size, sizeof(size));
    return static_cast<std::byte*>(*r) + prefix;
}
void zfree_staging(voidpf opaque, voidpf ptr) noexcept {
    if (!ptr) return;
    auto start = static_cast<std::byte*>(ptr) - sizeof(std::max_align_t);
    std::size_t size;
    std::memcpy(&size, start, sizeof(size));
    static_cast<EnvAllocator*>(opaque)->release(Budget::staging, start, size);
}

struct InflateSession {
    EnvAllocator& alloc;
    z_stream z{};
    bool ready = false;
    explicit InflateSession(EnvAllocator& a) noexcept : alloc(a) {}
    InflateSession(const InflateSession&) = delete;
    auto operator=(const InflateSession&) -> InflateSession& = delete;
    ~InflateSession() {
        if (ready) inflateEnd(&z);
    }
    auto inflate_raw(Bytes input, unsigned plain, Vec<std::byte>& scratch, Cancel cancel) noexcept -> Expected<void> {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto space = std::size_t(plain) + 1u;
        if (auto r = scratch.reserve(space); !r) return r;
        z.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(input.data()));
        z.avail_in = static_cast<uInt>(input.size());
        z.next_out = reinterpret_cast<Bytef*>(scratch.data());
        if (!ready) {
            z.zalloc = zalloc;
            z.zfree = zfree;
            z.opaque = &alloc;
            if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return std::unexpected(InternalError::BudgetExceeded);
            ready = true;
        } else if (inflateReset(&z) != Z_OK) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        int result;
        if (cancel.flag) {
            do {
                if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
                z.avail_out = static_cast<uInt>(std::min<std::size_t>(65536u, space - z.total_out));
                result = inflate(&z, Z_NO_FLUSH);
            } while (result == Z_OK && z.total_out < space);
        } else {
            z.avail_out = static_cast<uInt>(space);
            result = inflate(&z, Z_FINISH);
        }
        if (result == Z_MEM_ERROR) return std::unexpected(InternalError::BudgetExceeded);
        if (result != Z_STREAM_END || z.total_in != input.size() || z.total_out != plain) return malformed;
        return {};
    }
};

auto unpack(Bytes input, const Entry& e, Vec<std::byte>& scratch, InflateSession& inflater,
            Cancel cancel) noexcept -> Expected<Bytes> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    auto data = input.data();
    if (e.method == 8) {
        if (auto r = inflater.inflate_raw(input, e.plain, scratch, cancel); !r) return std::unexpected(r.error());
        data = scratch.data();
    } else if (e.method || e.plain != e.compressed) return malformed;
    if (crc32_ieee(data, e.plain) != e.crc) return malformed;
    return Bytes(data, e.plain);
}

auto verify(Bytes bytes, const Entry& e, const Limits& limits, Vec<std::byte>& scratch,
            InflateSession& inflater) noexcept -> Expected<void> {
    auto unpacked = unpack(bytes.subspan(e.payload, e.compressed), e, scratch, inflater, limits.cancel);
    if (!unpacked) return std::unexpected(unpacked.error());
    auto data = unpacked->data();
    if (e.name.ends_with(".xml") || e.name.ends_with(".rels") || e.name.ends_with(".vml")) {
        if (auto r = validate_xml(inflater.alloc, {reinterpret_cast<const char*>(data), e.plain}, limits); !r) return r;
    }
    return {};
}
} // namespace

auto crc32_ieee(const std::byte* data, std::size_t len) noexcept -> std::uint32_t {
    if (!len) return 0u;
#if defined(OX_HAS_X64_CRC)
    if (len >= 64u && has_pclmul_sse41()) {
        // zlib crc32 handles > UINT32_MAX only in chunks; keep tail within uInt safely.
        constexpr std::size_t kMaxChunk = 0x40000000u;
        if (len <= kMaxChunk) return crc32_pclmul(data, len);
    }
#endif
    std::uint32_t crc = 0u;
    while (len) {
        const std::size_t chunk = std::min<std::size_t>(len, 0x40000000u);
        crc = static_cast<std::uint32_t>(crc32(crc, reinterpret_cast<const Bytef*>(data), static_cast<uInt>(chunk)));
        data += chunk;
        len -= chunk;
    }
    return crc;
}

static auto scan(EnvAllocator& alloc, Bytes b, const Limits& limits, Parts* parts) noexcept -> Expected<void> {
    if (b.size() < 22 || b.size() > UINT32_MAX) return malformed;
    // Only one disk and 32-bit ZIP offsets are admitted. Reject unsupported
    // encodings instead of truncating or trusting ZIP64 sentinel fields.
    auto eocd = b.size()-22;
    while (u32(b, eocd) != 0x06054b50 || u16(b, eocd+20) != b.size()-22-eocd) {
        if (!eocd || b.size()-22-eocd >= 65535) return malformed;
        --eocd;
    }
    auto count = u16(b, eocd+10);
    if (count > limits.max_parts || count > 16384) return denied;
    if (!count || u32(b, eocd+4) || count != u16(b, eocd+8)) return malformed;
    std::size_t central = u32(b, eocd+16), size = u32(b, eocd+12);
    if (central > eocd || size != eocd-central || size < count * 46u) return malformed;
    Vec<Entry> entries(alloc, Budget::staging);
    if (auto r = entries.reserve(count); !r) return r;
    Arena paths(alloc, Budget::staging);
    if (auto r = paths.reserve(size); !r) return r;
    auto at = central;
    std::size_t total = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (limits.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (eocd-at < 46 || u32(b, at) != 0x02014b50 || u16(b, at+34)) return malformed;
        auto flags = u16(b, at+8), method = u16(b, at+10);
        auto crc = u32(b, at+16), compressed = u32(b, at+20), plain = u32(b, at+24);
        auto n = u16(b, at+28);
        std::size_t local = u32(b, at+42);
        auto step = 46u + n + u16(b, at+30) + u16(b, at+32);
        if (!n || step > eocd-at || local > central || central-local < 30) return malformed;
        if (flags & 0x41u) return std::unexpected(InternalError::Encrypted);
        if ((flags & ~0x80eu) || (method != 0 && method != 8)) return malformed;
        if (plain > std::uint64_t(compressed)*limits.max_ratio || plain > limits.max_part_bytes ||
            plain > limits.max_total_bytes-total || plain == UINT32_MAX) return denied;
        total += plain;
        if (u32(b, local) != 0x04034b50 || u16(b, local+6) != flags || u16(b, local+8) != method ||
            u16(b, local+26) != n) return malformed;
        std::size_t offset = 30u + n + u16(b, local+28);
        if (offset > central-local || compressed > central-local-offset ||
            std::memcmp(b.data()+local+30, b.data()+at+46, n)) return malformed;
        auto payload = local+offset;
        auto end = payload+compressed;
        auto meta = local+14;
        if (flags & 8) {
            if (central-end < 12) return malformed;
            meta = end + (u32(b, end) == 0x08074b50 ? 4 : 0);
            if (central-meta < 12) return malformed;
            end = meta+12;
        }
        if (u32(b, meta) != crc || u32(b, meta+4) != compressed || u32(b, meta+8) != plain) return malformed;
        auto dest = paths.take(n, 1);
        if (!dest) return std::unexpected(dest.error());
        std::string_view original{reinterpret_cast<const char*>(b.data()+at+46), n};
        auto name = canonical(original, static_cast<char*>(*dest));
        if (!name) return malformed;
        if (auto r = entries.push({local, payload, end, plain, compressed, crc, method, *name, original}); !r) return r;
        at += step;
    }
    if (at != eocd) return malformed;
    auto first = entries.data();
    std::sort(first, first+count, [](const Entry& a, const Entry& b) { return a.name < b.name; });
    for (unsigned i = 1; i < count; ++i) if (first[i-1].name == first[i].name) return malformed;
    std::sort(first, first+count, [](const Entry& a, const Entry& b) { return a.begin < b.begin; });
    for (unsigned i = 1; i < count; ++i) if (first[i-1].end > first[i].begin) return malformed;
    if (!parts) {
        // Schedule largest parts first (LPT) so worker pools avoid tail stragglers.
        std::sort(first, first+count, [](const Entry& a, const Entry& b) { return a.plain > b.plain; });
        unsigned max_plain = first[0].plain;
#if !defined(__wasm__)
        unsigned workers = 1;
        if (count >= 2 && total >= (256u << 10) && max_plain > 0) {
            const unsigned hw = std::thread::hardware_concurrency();
            const unsigned max_workers = std::clamp(hw ? hw : 4u, 1u, 8u);
            const std::size_t per_worker = std::size_t(max_plain) + 65536u;
            const std::size_t half_limit = alloc.limit(Budget::decompress) / 2u;
            if (per_worker <= half_limit) {
                const std::size_t fit = half_limit / per_worker;
                workers = static_cast<unsigned>(std::min<std::size_t>({count, max_workers, fit}));
                if (workers < 1) workers = 1;
            }
        }
        if (workers > 1) {
            std::atomic<unsigned> next_idx{0};
            std::atomic<int> first_err{0};
            auto run_worker = [&]() noexcept {
                Vec<std::byte> scratch(alloc, Budget::decompress);
                InflateSession inflater(alloc);
                for (;;) {
                    if (first_err.load(std::memory_order_relaxed)) break;
                    if (limits.cancel.requested()) {
                        int expected = 0;
                        first_err.compare_exchange_strong(expected, static_cast<int>(InternalError::Cancelled) + 1,
                                                          std::memory_order_relaxed);
                        break;
                    }
                    const unsigned idx = next_idx.fetch_add(1, std::memory_order_relaxed);
                    if (idx >= count) break;
                    if (auto r = verify(b, first[idx], limits, scratch, inflater); !r) {
                        int expected = 0;
                        first_err.compare_exchange_strong(expected, static_cast<int>(r.error()) + 1,
                                                          std::memory_order_relaxed);
                        break;
                    }
                }
            };
            run_parallel_workers(workers - 1, run_worker);
            if (const int e = first_err.load(std::memory_order_relaxed)) {
                return std::unexpected(static_cast<InternalError>(e - 1));
            }
            return {};
        }
#endif
        Vec<std::byte> scratch(alloc, Budget::decompress);
        InflateSession inflater(alloc);
        for (unsigned i = 0; i < count; ++i)
            if (auto r = verify(b, first[i], limits, scratch, inflater); !r) return r;
        return {};
    }
    if (auto r = parts->items.reserve(count); !r) return r;
    const std::size_t cache_cap = std::min<std::size_t>(8u << 20, alloc.limit(Budget::shared_baseline) / 8u);
    InflateCacheRef cache_ref;
    std::size_t max_eligible = 0;
    if (cache_cap > 0) {
        auto mem = alloc.allocate(Budget::shared_baseline, sizeof(InflateCache));
        if (!mem) return std::unexpected(mem.error());
        cache_ref = InflateCacheRef(std::construct_at(static_cast<InflateCache*>(*mem), alloc, cache_cap));
    }
    struct PreparedEntry {
        Blob frame, key, name;
    };
    Vec<PreparedEntry> prepared(alloc, Budget::staging);
    if (auto r = prepared.reserve(count); !r) return r;
    for (unsigned i = 0; i < count; ++i) {
        if (auto r = prepared.push({}); !r) return r;
        if (first[i].method == 8 && first[i].plain <= cache_cap && first[i].plain > max_eligible) {
            max_eligible = first[i].plain;
        }
    }
    auto intern_one = [&](unsigned i) noexcept -> Expected<void> {
        const auto& e = first[i];
        // A lazy open only reads XML; other frames are CRC-checked on access
        // and copied untouched on save.
        if (!e.name.ends_with(".xml") && !e.name.ends_with(".rels") && !e.name.ends_with(".vml") &&
            !e.method && e.plain != e.compressed) {
            return malformed;
        }
        auto frame = parts->store.intern(b.subspan(e.payload, e.compressed));
        if (!frame) return std::unexpected(frame.error());
        auto key = parts->store.copy(e.name);
        if (!key) return std::unexpected(key.error());
        auto name = parts->store.copy(e.original);
        if (!name) return std::unexpected(name.error());
        prepared[i] = {std::move(*frame), std::move(*key), std::move(*name)};
        return {};
    };
    const auto lanes = part_workers(alloc, Budget::shared_baseline, 0, count, total);
    if (auto r = run_part_jobs(count, lanes, limits.cancel, [&](auto next) noexcept -> Expected<void> {
        for (auto i = next(); i < count; i = next()) {
            if (auto ir = intern_one(static_cast<unsigned>(i)); !ir) return ir;
        }
        return {};
    }); !r) return r;
    for (unsigned i = 0; i < count; ++i) {
        const auto& e = first[i];
        RawCompressed rc{std::move(prepared[i].frame), e.plain, e.crc, e.method, cache_ref, i + 1u};
        if (auto r = parts->items.push({std::move(prepared[i].name), std::move(prepared[i].key), {}, std::move(rc)}); !r)
            return r;
    }
    parts->items.set_cache_reserve(max_eligible);
    return {};
}

static auto resolve_rel_target(std::string_view target, char* dest) noexcept -> Expected<std::string_view> {
    while (target.starts_with('/')) target.remove_prefix(1);
    while (target.starts_with("./")) target.remove_prefix(2);
    return canonical(target, dest);
}

static bool is_xml_candidate(const Part& part, bool capture_baselines) noexcept {
    const auto key = part.key.text();
    const bool is_xml_mime = capture_baselines && xml_type(part.type.text());
    const bool is_xml_ext = key.ends_with(".xml") || key.ends_with(".rels") || key.ends_with(".vml");
    return is_xml_mime || is_xml_ext;
}

static auto collect_main_targets(Parts& parts, std::size_t rels_idx, const Limits& limits,
                                 Vec<Blob>& targets) noexcept -> Expected<void> {
    auto& alloc = parts.store.memory;
    const auto* raw = std::get_if<RawCompressed>(&parts.items[rels_idx].content);
    if (!raw) return {};
    Vec<std::byte> scratch(alloc, Budget::decompress);
    InflateSession inflater(alloc);
    Entry e{0, 0, 0, raw->plain, static_cast<unsigned>(raw->frame.bytes().size()), raw->crc, raw->method, {}, {}};
    auto unpacked = unpack(raw->frame.bytes(), e, scratch, inflater, limits.cancel);
    if (!unpacked) return std::unexpected(unpacked.error());
    const Text xml{reinterpret_cast<const char*>(unpacked->data()), raw->plain};
    XmlPull pull;
    if (auto r = pull.open(alloc, xml, limits); !r) return r;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Event::Kind::Finished) break;
        if (ev->kind != Event::Kind::Start || ev->local() != "Relationship") continue;
        const auto rel_type = ev->attr("Type");
        const auto mode = ev->attr("TargetMode");
        if (mode == "External" || rel_type.find("/officeDocument") == Text::npos) continue;
        const auto target = ev->attr("Target");
        if (target.empty() || target.size() > 512) continue;
        char buf[512];
        if (auto key = resolve_rel_target(target, buf)) {
            auto saved = parts.store.copy(*key, Budget::staging);
            if (!saved) return std::unexpected(saved.error());
            if (auto r = targets.push(std::move(*saved)); !r) return r;
        }
    }
    return {};
}

static auto verify_and_baseline_open(Parts& parts, const Limits& limits, bool capture_baselines,
                                     bool strict) noexcept -> Expected<void> {
    auto& alloc = parts.store.memory;
    bool inspect_all = strict || !capture_baselines;
    Vec<Blob> main_targets(alloc, Budget::staging);
    if (!inspect_all) {
        auto rels_idx = parts.find("_rels/.rels");
        if (!rels_idx) {
            inspect_all = true;
        } else {
            if (auto r = collect_main_targets(parts, *rels_idx, limits, main_targets); !r) return r;
        }
    }
    auto is_entry_part = [&](std::size_t idx) noexcept -> bool {
        const auto key = parts.items[idx].key.text();
        if (key == "[content_types].xml" || key == "_rels/.rels") return true;
        if (key == "word/document.xml" || key == "xl/workbook.xml" || key == "ppt/presentation.xml") return true;
        for (std::size_t m = 0; m < main_targets.size(); ++m) {
            if (main_targets[m].text() == key) return true;
        }
        return false;
    };

    struct Job {
        std::size_t index;
        unsigned plain;
        bool need_baseline;
    };
    Vec<Job> jobs(alloc, Budget::staging);
    std::size_t total_xml = 0;
    std::size_t max_plain = 0;
    for (std::size_t i = 0; i < parts.items.size(); ++i) {
        const auto& part = parts.items[i];
        if (!is_xml_candidate(part, capture_baselines)) continue;
        const auto* raw = std::get_if<RawCompressed>(&part.content);
        if (!raw) continue;
        const bool is_xml_mime = capture_baselines && xml_type(part.type.text());
        if (!inspect_all && !is_entry_part(i)) {
            if (raw->plain == 0) return std::unexpected(InternalError::SecurityLimit);
            auto slot = parts.items.edit(i);
            if (!slot) return std::unexpected(slot.error());
            (*slot)->deferred = true;
            continue;
        }
        if (auto r = jobs.push({i, raw->plain, is_xml_mime}); !r) return r;
        total_xml += raw->plain;
        if (raw->plain > max_plain) max_plain = raw->plain;
    }
    const std::size_t job_count = jobs.size();
    if (!job_count) return {};
    std::sort(jobs.data(), jobs.data() + job_count,
              [](const Job& a, const Job& b) { return a.plain > b.plain; });
    Vec<Blob> baselines(alloc, Budget::staging);
    if (capture_baselines) {
        if (auto r = baselines.reserve(job_count); !r) return r;
        for (std::size_t i = 0; i < job_count; ++i) {
            if (auto r = baselines.push({}); !r) return r;
        }
    }

    auto process_job = [&](std::size_t j, Vec<std::byte>& scratch, InflateSession& inflater) noexcept -> Expected<void> {
        const auto job = jobs[j];
        const auto& part = parts.items[job.index];
        const auto& c = std::get<RawCompressed>(part.content);
        const auto input = c.frame.bytes();
        Entry e{0, 0, 0, c.plain, static_cast<unsigned>(input.size()), c.crc, c.method, {}, {}};
        auto unpacked = unpack(input, e, scratch, inflater, limits.cancel);
        if (!unpacked) return std::unexpected(unpacked.error());
        const Text xml{reinterpret_cast<const char*>(unpacked->data()), c.plain};
        if (job.need_baseline) {
            if (part.key.text() == "word/document.xml" && c.cache && c.plain >= 8192u &&
                c.plain <= c.cache.get()->max_bytes) {
                Blob wp_blob{};
                const std::size_t wp_cap = std::min<std::size_t>(c.cache.get()->max_bytes / 4u, 2u << 20);
                if (auto r = inspect_xml_baseline(parts.store, part.key.text(), xml, limits.cancel,
                                                  baselines[j], &wp_blob, wp_cap); !r) return r;
                if (wp_blob) {
                    Blob plain_blob{};
                    if (alloc.used(Budget::shared_baseline) + c.plain <= alloc.limit(Budget::shared_baseline) / 2u) {
                        if (auto pb = parts.store.intern(Bytes(unpacked->data(), c.plain))) {
                            plain_blob = std::move(*pb);
                        }
                    }
                    auto* slot = c.cache.get();
                    std::lock_guard lock(slot->gate);
                    if (plain_blob) {
                        slot->plain = std::move(plain_blob);
                        slot->ordinal = c.ordinal;
                    }
                    slot->word_index = std::move(wp_blob);
                    slot->word_index_ordinal = c.ordinal;
                }
                return {};
            }
            if (auto r = inspect_xml_baseline(parts.store, part.key.text(), xml, limits.cancel, baselines[j]); !r) return r;
            if (c.cache) {
                c.cache.get()->mark_verified(c.ordinal, 0);
                c.cache.get()->mark_verified(c.ordinal, 1);
            }
            return {};
        }
        if (auto r = validate_xml(alloc, xml, limits); !r) return r;
        if (c.cache) {
            c.cache.get()->mark_verified(c.ordinal, 0);
            c.cache.get()->mark_verified(c.ordinal, 1);
        }
        return {};
    };

    const auto lanes = part_workers(alloc, Budget::decompress, max_plain + 65536u, job_count, total_xml);
    if (auto r = run_part_jobs(job_count, lanes, limits.cancel, [&](auto next) noexcept -> Expected<void> {
        Vec<std::byte> scratch(alloc, Budget::decompress);
        InflateSession inflater(alloc);
        for (auto j = next(); j < job_count; j = next()) {
            if (auto pr = process_job(j, scratch, inflater); !pr) return pr;
        }
        return {};
    }); !r) return r;
    if (capture_baselines) {
        for (std::size_t j = 0; j < job_count; ++j) {
            if (!baselines[j]) continue;
            auto slot = parts.items.edit(jobs[j].index);
            if (!slot) return std::unexpected(slot.error());
            (*slot)->baseline = std::move(baselines[j]);
        }
    }
    return {};
}

auto unpack_compressed(EnvAllocator& alloc, const RawCompressed& c, Vec<std::byte>& scratch,
                       Cancel cancel) noexcept -> Expected<Bytes> {
    const auto input = c.frame.bytes();
    Entry e{0, 0, 0, c.plain, static_cast<unsigned>(input.size()), c.crc, c.method, {}, {}};
    InflateSession inflater(alloc);
    return unpack(input, e, scratch, inflater, cancel);
}

auto DeflateSession::compress(EnvAllocator& alloc, Bytes plain, Vec<std::byte>& out,
                              Cancel cancel, bool final) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    out.clear();
    if (plain.size() > static_cast<std::size_t>(std::numeric_limits<uLong>::max())) {
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (!ready) {
        z.zalloc = zalloc_staging;
        z.zfree = zfree_staging;
        z.opaque = &alloc;
        if (deflateInit2(&z, 2, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        ready = true;
    } else if (deflateReset(&z) != Z_OK) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    const auto bound = static_cast<std::size_t>(deflateBound(&z, static_cast<uLong>(plain.size()))) + 16u;
    if (auto r = out.reserve(bound); !r) return r;
    z.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(plain.data()));
    z.avail_in = static_cast<uInt>(plain.size());
    z.next_out = reinterpret_cast<Bytef*>(out.data());
    const int flush = final ? Z_FINISH : Z_SYNC_FLUSH;
    int rc = Z_OK;
    if (cancel.flag) {
        const std::size_t chunk = 65536u;
        do {
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            const auto rem = bound - static_cast<std::size_t>(z.total_out);
            z.avail_out = static_cast<uInt>(std::min(chunk, rem));
            rc = deflate(&z, flush);
        } while (final ? (rc == Z_OK && z.total_out < bound)
                       : (rc == Z_OK && z.avail_in > 0 && z.total_out < bound));
    } else {
        z.avail_out = static_cast<uInt>(bound);
        rc = deflate(&z, flush);
    }
    if (final ? (rc != Z_STREAM_END) : (rc != Z_OK || z.avail_in != 0)) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = out.append_uninitialized(static_cast<std::size_t>(z.total_out)); !r) {
        return std::unexpected(r.error());
    }
    return {};
}

auto validate_package(EnvAllocator& alloc, Bytes b, const Limits& limits) noexcept -> Expected<void> {
    return scan(alloc, b, limits, nullptr);
}
auto Parts::open_zip(Bytes bytes, Cancel cancel) noexcept -> Expected<void> {
    Parts next(store);
    const Limits limits{.cancel = cancel};
    if (auto r = scan(store.memory, bytes, limits, &next); !r) return r;
    if (auto r = verify_and_baseline_open(next, limits, false, true); !r) return r;
    items = std::move(next.items);
    return {};
}
auto Parts::open_zip_package(Bytes bytes, Cancel cancel) noexcept -> Expected<void> {
    return open_zip_package(bytes, cancel, OPENXML_STRICT_ZIP_OPEN ? ZipCheck::Strict : ZipCheck::Lazy);
}
auto Parts::open_zip_package(Bytes bytes, Cancel cancel, ZipCheck mode) noexcept -> Expected<void> {
    Parts next(store);
    const Limits limits{.cancel = cancel};
    if (auto r = scan(store.memory, bytes, limits, &next); !r) return r;
    if (auto r = next.bind_types(cancel); !r) return r;
    const bool strict = mode == ZipCheck::Strict || (mode == ZipCheck::Default && OPENXML_STRICT_ZIP_OPEN);
    if (auto r = verify_and_baseline_open(next, limits, true, strict); !r) return r;
    items = std::move(next.items);
    return {};
}

// A flight is owned by its producer's stack. Waiters have their own result
// slots, so eviction by a different ordinal cannot make them inflate again.
// All links, completion flags and result transfers are protected by cache.gate.
struct InflateCache::Flight {
    struct Waiter {
        Waiter* next;
        std::condition_variable ready;
        Expected<Blob> result{};
        bool done{};
        explicit Waiter(Waiter* head) noexcept : next(head) {}
    };
    uint32_t ordinal;
    Flight* next;
    Waiter* waiters{};
};

namespace {
template<class Node>
void unlink_node(Node*& head, Node* node) noexcept {
    auto** link = &head;
    while (*link != node) link = &(*link)->next;
    *link = node->next;
}

auto inflate_part(const Part& part, const RawCompressed& c, BlobStore& store, Cancel cancel,
                  bool unindexed) noexcept -> Expected<Blob> {
    Expected<Blob> result;
    {
        auto input = c.frame.bytes();
        Entry e{0, 0, 0, c.plain, static_cast<unsigned>(input.size()), c.crc, c.method, {}, {}};
        Vec<std::byte> scratch(store.memory, Budget::decompress);
        InflateSession inflater(store.memory);
        auto plain = unpack(input, e, scratch, inflater, cancel);
        if (!plain) return std::unexpected(plain.error());
        if (part.deferred && !(c.cache && c.cache.get()->is_verified(c.ordinal, 1))) {
            const Text xml{reinterpret_cast<const char*>(plain->data()), c.plain};
            if (auto r = validate_xml(store.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
            if (c.cache) c.cache.get()->mark_verified(c.ordinal, 1);
        }
        if (unindexed) return store.copy_unindexed(*plain, Budget::staging);
        if (c.cache && c.plain <= c.cache.get()->max_bytes) {
            // Release any prior cached payload before indexing the new one
            // so both never coexist in the same cache slot.
            auto* slot = c.cache.get();
            std::lock_guard lock(slot->gate);
            if (slot->ordinal == c.ordinal) return slot->plain;
            slot->plain = {};
            slot->ordinal = 0;
        }
        result = store.intern(*plain);
    }
    if (!result) return result;
    if (c.cache && c.plain <= c.cache.get()->max_bytes) {
        // Do not hold the cache gate while inflating or indexing a Blob.
        auto* slot = c.cache.get();
        std::lock_guard lock(slot->gate);
        slot->plain = *result;
        slot->ordinal = c.ordinal;
        if (slot->word_index_ordinal != c.ordinal &&
            slot->plain.bytes().size() + slot->word_index.bytes().size() > slot->max_bytes) {
            slot->word_index = {};
            slot->word_index_ordinal = 0;
        }
    }
    return result;
}

auto coalesced_read(const Part& part, const RawCompressed& c, BlobStore& store, Cancel cancel) noexcept
    -> Expected<Blob> {
    auto& cache = *c.cache.get();
    std::unique_lock lock(cache.gate);
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (cache.ordinal == c.ordinal) return cache.plain;
        auto* current = cache.flights;
        while (current && current->ordinal != c.ordinal) current = current->next;
        if (!current) break;

        InflateCache::Flight::Waiter me(current->waiters);
        current->waiters = &me;
#ifdef OPENXML_INFLATE_PROBES
        if (probe::joined) probe::joined->fetch_add(1);
#endif
        while (!me.done) {
            if (cancel.requested()) {
                unlink_node(current->waiters, &me);
                return std::unexpected(InternalError::Cancelled);
            }
            if (cancel.flag) me.ready.wait_for(lock, std::chrono::milliseconds(1));
            else me.ready.wait(lock);
        }
        // Only the producer used its cancellation token. Elect a new producer
        // among the remaining callers after its scratch has been refunded.
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (me.result || me.result.error() != InternalError::Cancelled) return std::move(me.result);
    }

    InflateCache::Flight flight{c.ordinal, cache.flights};
    cache.flights = &flight;
    lock.unlock();
#ifdef OPENXML_INFLATE_PROBES
    if (probe::after_claim) probe::after_claim(probe::context);
#endif
    auto result = inflate_part(part, c, store, cancel, false);
    lock.lock();
    unlink_node(cache.flights, &flight);
    for (auto* waiter = flight.waiters; waiter; waiter = waiter->next) {
        waiter->result = result;
        waiter->done = true;
        waiter->ready.notify_one();
    }
    return result;
}

auto materialize_part(const Part& part, BlobStore& store, Cancel cancel, bool unindexed) noexcept -> Expected<Blob> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (auto raw = std::get_if<RawBytes>(&part.content)) return raw->bytes;
    if (auto dom = std::get_if<L0CompactDom>(&part.content)) return dom->xml;
    if (auto ir = std::get_if<L1DirectIR>(&part.content)) return ir->xml;
    const auto& c = std::get<RawCompressed>(part.content);
    if (c.method == 0) {
        if (!(c.cache && c.cache.get()->is_verified(c.ordinal, 0))) {
            if (crc32_ieee(c.frame.bytes().data(), c.plain) != c.crc)
                return malformed;
            if (c.cache) c.cache.get()->mark_verified(c.ordinal, 0);
        }
        if (part.deferred && !(c.cache && c.cache.get()->is_verified(c.ordinal, 1))) {
            const Text xml{reinterpret_cast<const char*>(c.frame.bytes().data()), c.plain};
            if (auto r = validate_xml(store.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
            if (c.cache) c.cache.get()->mark_verified(c.ordinal, 1);
        }
        return c.frame;
    }
    if (!unindexed && c.cache && c.plain <= c.cache.get()->max_bytes)
        return coalesced_read(part, c, store, cancel);
    return inflate_part(part, c, store, cancel, unindexed);
}
} // namespace

auto Part::materialize(BlobStore& store, Cancel cancel) const noexcept -> Expected<Blob> {
    return materialize_part(*this, store, cancel, false);
}

auto Part::materialize_unindexed(BlobStore& store, Cancel cancel) const noexcept -> Expected<Blob> {
    return materialize_part(*this, store, cancel, true);
}
} // namespace ox::opc
