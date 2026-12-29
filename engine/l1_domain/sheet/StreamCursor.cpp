#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "SharedStringCounts.hpp"

#include <openxml/compat/Charconv.hpp>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ox {
namespace {

constexpr std::size_t kFlushThreshold = 64u * 1024u;
constexpr std::uint64_t kDefaultMaxRowBytes = 16ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kDefaultMaxSstBytes = 16ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kDefaultSpillCacheBytes = 4ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kDefaultMaxSstCount = 2000000ULL;
constexpr std::uint64_t kDefaultMaxTempBytes = 256ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t kDefaultMaxCellsPerRow = 16384u;

std::atomic<std::uint64_t> g_spill_seq{1};

constexpr uint32_t kModeInline = 0;
constexpr uint32_t kModeSharedBounded = 1;
constexpr uint32_t kModeSharedSingleColumn = 2;
constexpr uint32_t kModeSharedSpill = 3;

constexpr uint8_t kCellBlank = 0;
constexpr uint8_t kCellNumber = 1;
constexpr uint8_t kCellText = 2;
constexpr uint8_t kCellBool = 3;
constexpr uint8_t kCellFormula = 4;
constexpr uint8_t kCellError = 5;

inline Text as_view(const String& s) noexcept {
    return s.size() ? Text(s.data(), s.size()) : Text{};
}

inline bool str_append(String& s, Text v) noexcept {
    return static_cast<bool>(s.append(v.data(), v.size()));
}

template<class T>
inline bool vec_resize_zero(Vec<T>& v, std::size_t n) noexcept {
    v.clear();
    if (!n) return true;
    auto ptr = v.append_uninitialized(n);
    if (!ptr) return false;
    std::memset(*ptr, 0, n * sizeof(T));
    return true;
}

#ifdef _WIN32
using NativeSpillPath = Vec<wchar_t>;

auto to_native_spill_path(Text utf8, NativeSpillPath& out) noexcept -> Expected<void> {
    out.clear();
    if (utf8.empty()) return std::unexpected(InternalError::InvalidArgument);
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                      static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return std::unexpected(InternalError::InvalidArgument);
    if (!vec_resize_zero(out, static_cast<std::size_t>(n) + 1u)) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    const int w = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                      static_cast<int>(utf8.size()), out.data(), n);
    if (w != n) return std::unexpected(InternalError::InvalidArgument);
    out[static_cast<std::size_t>(n)] = L'\0';
    return {};
}

std::FILE* open_exclusive_native_spill_file(const NativeSpillPath& native, bool& already_exists) noexcept {
    already_exists = false;
    if (native.size() <= 1u) return nullptr;
    HANDLE h = CreateFileW(native.data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        already_exists = (GetLastError() == ERROR_FILE_EXISTS);
        return nullptr;
    }
    const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(h), _O_RDWR | _O_BINARY);
    if (fd == -1) {
        CloseHandle(h);
        (void)_wremove(native.data());
        return nullptr;
    }
    std::FILE* f = _fdopen(fd, "w+b");
    if (!f) {
        _close(fd);
        (void)_wremove(native.data());
        return nullptr;
    }
    return f;
}

std::uint64_t current_spill_pid() noexcept {
    return static_cast<std::uint64_t>(GetCurrentProcessId());
}

std::uint64_t spill_nonce(const void* tag, std::uint64_t seq) noexcept {
    std::uint64_t x = static_cast<std::uint64_t>(GetTickCount64());
    x ^= reinterpret_cast<std::uintptr_t>(tag);
    x ^= seq * 0x9E3779B97F4A7C15ULL;
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    return x;
}

void remove_native_spill_path(const NativeSpillPath& native) noexcept {
    if (native.size() > 1u) (void)_wremove(native.data());
}
#else
using NativeSpillPath = String;

auto to_native_spill_path(Text utf8, NativeSpillPath& out) noexcept -> Expected<void> {
    out.clear();
    if (utf8.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!str_append(out, utf8) || !out.push('\0')) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    return {};
}

std::FILE* open_exclusive_native_spill_file(const NativeSpillPath& native, bool& already_exists) noexcept {
    already_exists = false;
    if (native.size() <= 1u) return nullptr;
    const int fd = ::open(native.data(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) {
        already_exists = (errno == EEXIST);
        return nullptr;
    }
    std::FILE* f = ::fdopen(fd, "w+b");
    if (!f) {
        ::close(fd);
        (void)std::remove(native.data());
        return nullptr;
    }
    return f;
}

std::uint64_t current_spill_pid() noexcept {
    return static_cast<std::uint64_t>(::getpid());
}

std::uint64_t spill_nonce(const void* tag, std::uint64_t seq) noexcept {
    struct timespec ts{};
    std::uint64_t x = 0;
#ifdef CLOCK_MONOTONIC
    if (::clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        x = static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ULL + static_cast<std::uint64_t>(ts.tv_nsec);
    }
#endif
    x ^= reinterpret_cast<std::uintptr_t>(tag);
    x ^= seq * 0x9E3779B97F4A7C15ULL;
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    return x;
}

void remove_native_spill_path(const NativeSpillPath& native) noexcept {
    if (native.size() > 1u) (void)std::remove(native.data());
}
#endif

bool valid_utf8(Text s) noexcept {
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80u) {
            if (c < 0x20u && c != '\t' && c != '\n' && c != '\r') return false;
            ++i;
            continue;
        }
        std::size_t len = 0;
        std::uint32_t cp = 0;
        if ((c & 0xE0u) == 0xC0u) { len = 2; cp = c & 0x1Fu; }
        else if ((c & 0xF0u) == 0xE0u) { len = 3; cp = c & 0x0Fu; }
        else if ((c & 0xF8u) == 0xF0u) { len = 4; cp = c & 0x07u; }
        else return false;
        if (i + len > s.size()) return false;
        for (std::size_t k = 1; k < len; ++k) {
            const unsigned char b = static_cast<unsigned char>(s[i + k]);
            if ((b & 0xC0u) != 0x80u) return false;
            cp = (cp << 6) | (b & 0x3Fu);
        }
        if ((len == 2 && cp < 0x80u) || (len == 3 && cp < 0x800u) || (len == 4 && cp < 0x10000u)) return false;
        if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) return false;
        i += len;
    }
    return true;
}

bool append_xml_escaped(String& dst, Text s) noexcept {
    std::size_t run = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        Text rep;
        switch (s[i]) {
        case '&': rep = "&amp;"; break;
        case '<': rep = "&lt;"; break;
        case '>': rep = "&gt;"; break;
        case '"': rep = "&quot;"; break;
        case '\r': rep = "&#13;"; break;
        default: continue;
        }
        if (i > run && !str_append(dst, s.substr(run, i - run))) return false;
        if (!str_append(dst, rep)) return false;
        run = i + 1;
    }
    if (run < s.size() && !str_append(dst, s.substr(run))) return false;
    return true;
}

bool append_u32(String& dst, std::uint32_t v) noexcept {
    char buf[16];
    auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), v);
    if (ec != std::errc{}) return false;
    return str_append(dst, Text(buf, static_cast<std::size_t>(end - buf)));
}



bool append_f64(String& dst, double v) noexcept {
    char buf[48];
    auto [end, ec] = std::to_chars(buf, buf + sizeof(buf), v);
    if (ec != std::errc{}) return false;
    return str_append(dst, Text(buf, static_cast<std::size_t>(end - buf)));
}

bool append_cell_ref(String& dst, std::uint32_t row0, std::uint32_t col0) noexcept {
    char rev[10];
    std::uint32_t n = 0;
    for (std::uint32_t c = col0 + 1u; c > 0; c /= 26u) {
        rev[n++] = static_cast<char>('A' + (--c % 26u));
    }
    while (n > 0) {
        if (!dst.push(rev[--n])) return false;
    }
    return append_u32(dst, row0 + 1u);
}

bool needs_xml_space_preserve(Text s) noexcept {
    if (s.empty()) return false;
    const char f = s.front();
    const char b = s.back();
    if (f == ' ' || f == '\t' || f == '\n' || f == '\r' ||
        b == ' ' || b == '\t' || b == '\n' || b == '\r') return true;
    return s.find('\n') != Text::npos || s.find('\t') != Text::npos || s.find('\r') != Text::npos;
}

Text error_code_text(uint8_t code) noexcept {
    switch (code) {
    case 1: return "#NULL!";
    case 2: return "#DIV/0!";
    case 3: return "#VALUE!";
    case 4: return "#REF!";
    case 5: return "#NAME?";
    case 6: return "#NUM!";
    case 7: return "#N/A";
    default: return "#VALUE!";
    }
}

uint8_t parse_error_code(Text s) noexcept {
    if (s == "#NULL!") return 1;
    if (s == "#DIV/0!") return 2;
    if (s == "#VALUE!") return 3;
    if (s == "#REF!") return 4;
    if (s == "#NAME?") return 5;
    if (s == "#NUM!") return 6;
    if (s == "#N/A") return 7;
    return 0;
}

std::uint64_t fnv1a64(Text s) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

bool eq_sheet_name(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca + 32u);
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb + 32u);
        if (ca != cb) return false;
    }
    return true;
}

bool valid_sheet_name(Text name) noexcept {
    if (name.empty()) return false;
    if (name.front() == '\'' || name.back() == '\'') return false;
    if (!valid_utf8(name)) return false;
    std::size_t codepoints = 0;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if ((c & 0xC0u) != 0x80u) ++codepoints;
        if (c < 0x20u) return false;
        if (c == '\\' || c == '/' || c == '?' || c == '*' || c == '[' || c == ']' || c == ':') return false;
    }
    return codepoints > 0 && codepoints <= 31u;
}

struct SstSlot {
    std::uint64_t hash{};
    std::uint64_t offset{};
    std::uint32_t index1{}; // zero marks a free slot
    std::uint32_t len{};
};

} // namespace

struct SheetStreamWriterCursor::Impl {
    Environment& env;
    SheetStreamWriterConfig cfg;
    opc::StreamZipWriter zip;
    String target_path;
    String temp_dir;
    NativeSpillPath spill_native;
    std::FILE* spill_file{};
    bool spill_created{};

    String write_buf;
    String row_buf;
    String sheet_names;
    Vec<std::uint32_t> sheet_name_offsets;
    Vec<std::uint32_t> sheet_name_lens;

    String sst_pool;
    Vec<std::uint32_t> sst_offsets;
    Vec<std::uint32_t> sst_lens;
    Vec<SstSlot> sst_table;

    std::uint64_t rows_processed{};
    std::uint64_t cells_processed{};
    std::uint64_t sst_unique_count{};
    sheet::SharedStringCounts sst_counts;
    std::uint64_t sst_total_bytes{};
    std::uint64_t temp_spill_bytes{};
    std::uint32_t cur_sheet_row0{};
    std::uint32_t sheet_count{};
    bool sheet_open{};
    // Slots retain logical byte offsets even when a hot entry displaces
    // the end of the prefix. No extra payload buffer is allocated.
    struct HotEntry { std::uint32_t index1{}; std::size_t start{}; };
    std::array<HotEntry, 8> hot{};
    std::size_t prefix_bytes{};
    std::size_t hot_count{};
    bool finished{};
    bool aborted{};

    explicit Impl(Environment& e, const SheetStreamWriterConfig& c) noexcept
        : env(e),
          cfg(c),
          target_path(e.memory, Budget::staging),
          temp_dir(e.memory, Budget::staging),
          spill_native(e.memory, Budget::staging),
          write_buf(e.memory, Budget::staging),
          row_buf(e.memory, Budget::staging),
          sheet_names(e.memory, Budget::staging),
          sheet_name_offsets(e.memory, Budget::staging),
          sheet_name_lens(e.memory, Budget::staging),
          sst_pool(e.memory, Budget::staging),
          sst_offsets(e.memory, Budget::staging),
          sst_lens(e.memory, Budget::staging),
          sst_table(e.memory, Budget::staging) {}

    ~Impl() { abort_all(); }

    void close_spill(bool remove_file) noexcept {
        if (spill_file) {
            std::fclose(spill_file);
            spill_file = nullptr;
        }
        if (remove_file && spill_created) {
            remove_native_spill_path(spill_native);
            spill_created = false;
        }
        if (remove_file) spill_native.clear();
    }

    void abort_all() noexcept {
        aborted = true;
        sheet_open = false;
        close_spill(true);
        zip.abort();
    }

    auto flush_write_buf(Cancel cancel) noexcept -> Expected<void> {
        if (write_buf.size() == 0) return {};
        auto r = zip.write(as_view(write_buf), cancel);
        write_buf.clear();
        if (!r) abort_all();
        return r;
    }

    auto ensure_spill_file() noexcept -> Expected<void> {
        if (spill_file) return {};
        const std::uint64_t pid = current_spill_pid();
        for (int attempt = 0; attempt < 64; ++attempt) {
            const std::uint64_t seq = g_spill_seq.fetch_add(1, std::memory_order_relaxed);
            const std::uint64_t nonce = spill_nonce(this, seq);
            char name[96];
            const int n = std::snprintf(name, sizeof(name), "oxsst_%llu_%llx_%llu.tmp",
                                        static_cast<unsigned long long>(pid),
                                        static_cast<unsigned long long>(nonce),
                                        static_cast<unsigned long long>(seq));
            if (n <= 0) return std::unexpected(InternalError::InvalidArgument);
            String candidate(env.memory, Budget::staging);
            const Text spill_dir = as_view(temp_dir);
            if (!spill_dir.empty()) {
                if (!str_append(candidate, spill_dir)) return std::unexpected(InternalError::BudgetExceeded);
                const char last = spill_dir.back();
                if (last != '/' && last != '\\') {
                    if (!candidate.push('/')) return std::unexpected(InternalError::BudgetExceeded);
                }
                if (!str_append(candidate, Text(name, static_cast<std::size_t>(n)))) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            } else {
                if (!str_append(candidate, as_view(target_path)) || !candidate.push('.') ||
                    !str_append(candidate, Text(name, static_cast<std::size_t>(n)))) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            }
            NativeSpillPath candidate_native(env.memory, Budget::staging);
            if (auto r = to_native_spill_path(as_view(candidate), candidate_native); !r) return r;
            bool already_exists = false;
            std::FILE* f = open_exclusive_native_spill_file(candidate_native, already_exists);
            if (f) {
                spill_native = std::move(candidate_native);
                spill_file = f;
                spill_created = true;
                return {};
            }
            if (!already_exists) break;
        }
        return std::unexpected(InternalError::InvalidArgument);
    }

    auto append_spill_record(Text s) noexcept -> Expected<void> {
        const std::uint64_t rec_bytes = 4ULL + s.size();
        const std::uint64_t cap = cfg.max_temp_bytes ? cfg.max_temp_bytes : kDefaultMaxTempBytes;
        if (rec_bytes > cap || temp_spill_bytes > cap - rec_bytes) {
            abort_all();
            return std::unexpected(InternalError::SecurityLimit);
        }
        if (auto r = ensure_spill_file(); !r) {
            abort_all();
            return r;
        }
        const std::uint32_t len32 = static_cast<std::uint32_t>(s.size());
        unsigned char hdr[4] = {
            static_cast<unsigned char>(len32 & 0xFFu),
            static_cast<unsigned char>((len32 >> 8) & 0xFFu),
            static_cast<unsigned char>((len32 >> 16) & 0xFFu),
            static_cast<unsigned char>((len32 >> 24) & 0xFFu),
        };
        if (std::fwrite(hdr, 1, 4, spill_file) != 4 ||
            (!s.empty() && std::fwrite(s.data(), 1, s.size(), spill_file) != s.size())) {
            abort_all();
            return std::unexpected(InternalError::MalformedArchive);
        }
        temp_spill_bytes += rec_bytes;
        return {};
    }

    auto grow_sst_table() noexcept -> Expected<void> {
        // A one-cell spill must also work under a small staging budget.
        if (sst_table.size() > SIZE_MAX / 2u) return std::unexpected(InternalError::SecurityLimit);
        const std::size_t new_cap = sst_table.size() == 0 ? 64u : sst_table.size() * 2u;
        Vec<SstSlot> next(env.memory, Budget::staging);
        if (!vec_resize_zero(next, new_cap)) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t mask = new_cap - 1u;
        for (std::size_t i = 0; i < sst_table.size(); ++i) {
            if (!sst_table[i].index1) continue;
            std::size_t pos = static_cast<std::size_t>(sst_table[i].hash) & mask;
            while (next[pos].index1) pos = (pos + 1u) & mask;
            next[pos] = sst_table[i];
        }
        sst_table = std::move(next);
        return {};
    }

    auto cache_limit() const noexcept -> std::size_t {
        const auto cap = cfg.max_shared_string_bytes ? cfg.max_shared_string_bytes : kDefaultSpillCacheBytes;
        return static_cast<std::size_t>((std::min<std::uint64_t>)(cap, SIZE_MAX));
    }

    auto cache_append(Text s) noexcept -> bool {
        const auto cap = cache_limit();
        if (s.size() > cap - sst_pool.size()) return false;
        const auto needed = sst_pool.size() + s.size();
        if (needed > sst_pool.capacity()) {
            const auto grow = sst_pool.capacity() > cap / 2 ? cap : 2 * sst_pool.capacity();
            if (!sst_pool.reserve((std::max)(needed, grow))) return false;
        }
        return str_append(sst_pool, s);
    }

    void promote(std::uint32_t index1, Text s) noexcept {
        const auto cap = cache_limit();
        if (s.size() > cap) return;
        if (hot_count == hot.size() || s.size() > cap - sst_pool.size()) {
            // Reclaim space only on verified reuse. A prefix string spanning
            // the new boundary will be checked against its complete record.
            const auto room = (std::max)(s.size(), (std::min<std::size_t>)(cap / 4, 65536));
            prefix_bytes = (std::min)(prefix_bytes, cap - room);
            sst_pool.truncate(prefix_bytes);
            hot_count = 0;
        }
        const auto start = sst_pool.size();
        if (cache_append(s)) hot[hot_count++] = {index1, start};
    }

    // The string cache may omit payloads, never identities. Only a matching
    // hash and length require a disk read. Always restore append position.
    auto spill_equals(std::uint64_t offset, Text s) noexcept -> Expected<bool> {
#ifdef _WIN32
        if (offset > INT64_MAX || _fseeki64(spill_file, static_cast<int64_t>(offset), SEEK_SET) != 0)
#else
        if (offset > static_cast<uint64_t>(std::numeric_limits<off_t>::max()) ||
            ::fseeko(spill_file, static_cast<off_t>(offset), SEEK_SET) != 0)
#endif
            return std::unexpected(InternalError::MalformedArchive);
        bool equal = true;
        while (equal && !s.empty()) {
            char chunk[4096];
            const auto n = (std::min)(sizeof(chunk), s.size());
            if (std::fread(chunk, 1, n, spill_file) != n) return std::unexpected(InternalError::MalformedArchive);
            equal = std::memcmp(chunk, s.data(), n) == 0;
            s.remove_prefix(n);
        }
        if (std::fseek(spill_file, 0, SEEK_END) != 0) return std::unexpected(InternalError::MalformedArchive);
        return equal;
    }

    auto intern_shared_string(Text s) noexcept -> Expected<std::uint32_t> {
        if (s.size() > UINT32_MAX || !sst_counts.reference()) {
            abort_all();
            return std::unexpected(InternalError::SecurityLimit);
        }
        const std::uint64_t hash = fnv1a64(s);
        if (sst_table.size() > 0) {
            const std::size_t mask = sst_table.size() - 1u;
            std::size_t pos = static_cast<std::size_t>(hash) & mask;
            const Text pool_v = as_view(sst_pool);
            while (sst_table[pos].index1) {
                const auto& slot = sst_table[pos];
                if (slot.hash == hash && slot.len == s.size()) {
                    const auto index = slot.index1 - 1u;
                    if (s.empty()) return index;
                    if (cfg.string_mode != kModeSharedSpill || slot.offset + slot.len <= prefix_bytes) {
                        if (pool_v.substr(static_cast<std::size_t>(slot.offset), slot.len) == s) return index;
                    } else {
                        std::size_t h = 0;
                        while (h < hot_count && hot[h].index1 != slot.index1) ++h;
                        if (h < hot_count) {
                            if (pool_v.substr(hot[h].start, slot.len) == s) return index;
                        } else {
                            // Each record has a four-byte length before its payload.
                            auto equal = spill_equals(slot.offset + 4ULL * slot.index1, s);
                            if (!equal) { abort_all(); return std::unexpected(equal.error()); }
                            if (*equal) {
                                promote(slot.index1, s);
                                return index;
                            }
                        }
                    }
                }
                pos = (pos + 1u) & mask;
            }
        }

        const std::uint64_t count_cap = cfg.max_shared_string_count ? cfg.max_shared_string_count : kDefaultMaxSstCount;
        if (sst_unique_count >= count_cap || sst_unique_count >= std::numeric_limits<std::uint32_t>::max()) {
            abort_all();
            return std::unexpected(InternalError::SecurityLimit);
        }

        const std::uint64_t mem_cap = cfg.max_shared_string_bytes
            ? cfg.max_shared_string_bytes
            : (cfg.string_mode == kModeSharedSpill ? kDefaultSpillCacheBytes : kDefaultMaxSstBytes);

        const bool spill = cfg.string_mode == kModeSharedSpill;
        if (!spill && (s.size() > mem_cap || sst_total_bytes > mem_cap - s.size() ||
                       sst_total_bytes > UINT32_MAX - s.size())) {
            abort_all();
            return std::unexpected(InternalError::SecurityLimit);
        }
        if ((sst_unique_count + 1ULL) * 10 >= sst_table.size() * 7ULL) {
            if (auto gr = grow_sst_table(); !gr) {
                abort_all();
                return std::unexpected(gr.error());
            }
        }
        const std::uint64_t off = sst_total_bytes;
        if (spill) {
            if (auto r = append_spill_record(s); !r) return std::unexpected(r.error());
            if (off == prefix_bytes && cache_append(s)) prefix_bytes = sst_pool.size();
        } else if (!str_append(sst_pool, s) || !sst_offsets.push(static_cast<uint32_t>(off)) ||
                   !sst_lens.push(static_cast<std::uint32_t>(s.size()))) {
            abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
        const auto idx = static_cast<std::uint32_t>(sst_unique_count++);
        sst_total_bytes += s.size();
        const std::size_t mask = sst_table.size() - 1u;
        std::size_t pos = static_cast<std::size_t>(hash) & mask;
        while (sst_table[pos].index1) pos = (pos + 1u) & mask;
        sst_table[pos] = SstSlot{hash, off, idx + 1u, static_cast<std::uint32_t>(s.size())};
        return idx;
    }

    auto write_shared_strings_part(Cancel cancel) noexcept -> Expected<void> {
        if (sst_unique_count == 0) return {};
        if (auto r = zip.begin_entry("xl/sharedStrings.xml", cancel); !r) return r;
        write_buf.clear();
        char header[192];
        if (!str_append(write_buf, sst_counts.header(static_cast<uint32_t>(sst_unique_count), header))) {
            return std::unexpected(InternalError::BudgetExceeded);
        }

        if (cfg.string_mode == kModeSharedSpill && spill_file) {
            if (std::fflush(spill_file) != 0) return std::unexpected(InternalError::MalformedArchive);
            std::rewind(spill_file);
            String tmp(env.memory, Budget::staging);
            for (std::uint64_t i = 0; i < sst_unique_count; ++i) {
                if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
                unsigned char hdr[4]{};
                if (std::fread(hdr, 1, 4, spill_file) != 4) return std::unexpected(InternalError::MalformedArchive);
                const std::uint32_t len = static_cast<std::uint32_t>(hdr[0]) |
                                          (static_cast<std::uint32_t>(hdr[1]) << 8) |
                                          (static_cast<std::uint32_t>(hdr[2]) << 16) |
                                          (static_cast<std::uint32_t>(hdr[3]) << 24);
                tmp.clear();
                if (len > 0) {
                    if (!tmp.reserve(len)) return std::unexpected(InternalError::BudgetExceeded);
                    char chunk[4096];
                    std::uint32_t rem = len;
                    while (rem > 0) {
                        const std::size_t want = std::min<std::size_t>(rem, sizeof(chunk));
                        if (std::fread(chunk, 1, want, spill_file) != want) {
                            return std::unexpected(InternalError::MalformedArchive);
                        }
                        if (!str_append(tmp, Text(chunk, want))) return std::unexpected(InternalError::BudgetExceeded);
                        rem -= static_cast<std::uint32_t>(want);
                    }
                }
                const Text sv = as_view(tmp);
                if (!str_append(write_buf, needs_xml_space_preserve(sv) ? "<si><t xml:space=\"preserve\">" : "<si><t>") ||
                    !append_xml_escaped(write_buf, sv) ||
                    !str_append(write_buf, "</t></si>")) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
                if (write_buf.size() >= kFlushThreshold) {
                    if (auto r = flush_write_buf(cancel); !r) return r;
                }
            }
        } else {
            const Text pool_v = as_view(sst_pool);
            for (std::size_t i = 0; i < sst_offsets.size(); ++i) {
                if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
                const Text sv = pool_v.substr(sst_offsets[i], sst_lens[i]);
                if (!str_append(write_buf, needs_xml_space_preserve(sv) ? "<si><t xml:space=\"preserve\">" : "<si><t>") ||
                    !append_xml_escaped(write_buf, sv) ||
                    !str_append(write_buf, "</t></si>")) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
                if (write_buf.size() >= kFlushThreshold) {
                    if (auto r = flush_write_buf(cancel); !r) return r;
                }
            }
        }

        if (!str_append(write_buf, "</sst>")) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = flush_write_buf(cancel); !r) return r;
        return zip.end_entry(cancel);
    }
};

SheetStreamWriterCursor::~SheetStreamWriterCursor() {
    if (impl_ && env_) {
        std::destroy_at(impl_);
        env_->memory.release(Budget::staging, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto SheetStreamWriterCursor::open(Environment& env, Text path, const SheetStreamWriterConfig& cfg,
                                   Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (path.empty() || impl_ || cfg.string_mode > kModeSharedSpill) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    auto raw = env.memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    struct ImplGuard {
        Environment& env;
        Impl* ptr;
        ~ImplGuard() {
            if (ptr) {
                ptr->abort_all();
                std::destroy_at(ptr);
                env.memory.release(Budget::staging, ptr, sizeof(Impl));
            }
        }
    };
    ImplGuard guard{env, new (*raw) Impl(env, cfg)};
    Impl* impl = guard.ptr;

    if (!cfg.temp_dir.empty() && !str_append(impl->temp_dir, cfg.temp_dir)) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    impl->cfg.temp_dir = {};
    if (!str_append(impl->target_path, path) || !impl->write_buf.reserve(kFlushThreshold + 4096u)) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = impl->zip.open(env.memory, path, cfg.compression_level, cfg.max_zip_bytes, cfg.max_part_bytes, cancel); !r) {
        return r;
    }
    env_ = &env;
    impl_ = guard.ptr;
    guard.ptr = nullptr;
    return {};
}

auto SheetStreamWriterCursor::begin_sheet(Text name, Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || impl_->finished || impl_->aborted || impl_->sheet_open) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) {
        impl_->abort_all();
        return std::unexpected(InternalError::Cancelled);
    }
    if (!valid_sheet_name(name)) return std::unexpected(InternalError::InvalidArgument);
    const Text all_names = as_view(impl_->sheet_names);
    for (std::size_t i = 0; i < impl_->sheet_name_offsets.size(); ++i) {
        const Text existing = all_names.substr(impl_->sheet_name_offsets[i], impl_->sheet_name_lens[i]);
        if (eq_sheet_name(existing, name)) {
            return std::unexpected(InternalError::Conflict);
        }
    }

    const std::uint32_t next_id = impl_->sheet_count + 1u;
    const std::uint32_t off = static_cast<std::uint32_t>(impl_->sheet_names.size());
    if (!str_append(impl_->sheet_names, name) || !impl_->sheet_name_offsets.push(off) ||
        !impl_->sheet_name_lens.push(static_cast<std::uint32_t>(name.size()))) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }

    char entry[64];
    const int n = std::snprintf(entry, sizeof(entry), "xl/worksheets/sheet%u.xml", next_id);
    if (n <= 0) {
        impl_->abort_all();
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (auto r = impl_->zip.begin_entry(Text(entry, static_cast<std::size_t>(n)), cancel); !r) {
        impl_->abort_all();
        return r;
    }

    impl_->write_buf.clear();
    if (!str_append(impl_->write_buf,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                    "<sheetData>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    impl_->sheet_count = next_id;
    impl_->cur_sheet_row0 = 0;
    impl_->sheet_open = true;
    return {};
}

auto SheetStreamWriterCursor::write_row(std::span<const Cell> cells, Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || impl_->finished || impl_->aborted || !impl_->sheet_open) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) {
        impl_->abort_all();
        return std::unexpected(InternalError::Cancelled);
    }

    const std::uint32_t cell_cap = impl_->cfg.max_cells_per_row ? impl_->cfg.max_cells_per_row : kDefaultMaxCellsPerRow;
    if (cells.size() > cell_cap || cells.size() > 16384u) {
        impl_->abort_all();
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (impl_->cur_sheet_row0 >= 1048576u) {
        impl_->abort_all();
        return std::unexpected(InternalError::SecurityLimit);
    }

    impl_->row_buf.clear();
    const std::uint32_t row0 = impl_->cur_sheet_row0;
    if (!str_append(impl_->row_buf, "<row r=\"") || !append_u32(impl_->row_buf, row0 + 1u) ||
        !str_append(impl_->row_buf, "\">")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }

    const std::uint64_t row_cap = impl_->cfg.max_row_bytes ? impl_->cfg.max_row_bytes : kDefaultMaxRowBytes;
    std::uint64_t written_cells = 0;

    for (std::uint32_t col0 = 0; col0 < static_cast<std::uint32_t>(cells.size()); ++col0) {
        const auto& cell = cells[col0];
        if (cell.kind == kCellBlank) continue;
        ++written_cells;

        if (!str_append(impl_->row_buf, "<c r=\"") || !append_cell_ref(impl_->row_buf, row0, col0)) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }

        switch (cell.kind) {
        case kCellNumber: {
            if (!std::isfinite(cell.number)) {
                impl_->abort_all();
                return std::unexpected(InternalError::InvalidArgument);
            }
            if (!str_append(impl_->row_buf, "\"><v>") || !append_f64(impl_->row_buf, cell.number) ||
                !str_append(impl_->row_buf, "</v></c>")) {
                impl_->abort_all();
                return std::unexpected(InternalError::BudgetExceeded);
            }
            break;
        }
        case kCellText: {
            if (!valid_utf8(cell.text)) {
                impl_->abort_all();
                return std::unexpected(InternalError::InvalidXml);
            }
            const bool use_shared =
                (impl_->cfg.string_mode == kModeSharedBounded) ||
                (impl_->cfg.string_mode == kModeSharedSpill) ||
                (impl_->cfg.string_mode == kModeSharedSingleColumn && col0 == impl_->cfg.shared_column_col0);
            if (use_shared) {
                auto idx = impl_->intern_shared_string(cell.text);
                if (!idx) return std::unexpected(idx.error());
                if (!str_append(impl_->row_buf, "\" t=\"s\"><v>") || !append_u32(impl_->row_buf, *idx) ||
                    !str_append(impl_->row_buf, "</v></c>")) {
                    impl_->abort_all();
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            } else {
                const bool preserve = needs_xml_space_preserve(cell.text);
                if (!str_append(impl_->row_buf, preserve ? "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">"
                                                         : "\" t=\"inlineStr\"><is><t>") ||
                    !append_xml_escaped(impl_->row_buf, cell.text) ||
                    !str_append(impl_->row_buf, "</t></is></c>")) {
                    impl_->abort_all();
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            }
            break;
        }
        case kCellBool: {
            if (!str_append(impl_->row_buf, "\" t=\"b\"><v>") || !impl_->row_buf.push(cell.boolean ? '1' : '0') ||
                !str_append(impl_->row_buf, "</v></c>")) {
                impl_->abort_all();
                return std::unexpected(InternalError::BudgetExceeded);
            }
            break;
        }
        case kCellFormula: {
            if (!valid_utf8(cell.text)) {
                impl_->abort_all();
                return std::unexpected(InternalError::InvalidXml);
            }
            Text f = cell.text;
            if (!f.empty() && f.front() == '=') f.remove_prefix(1);
            if (!str_append(impl_->row_buf, "\"><f>") || !append_xml_escaped(impl_->row_buf, f) ||
                !str_append(impl_->row_buf, "</f></c>")) {
                impl_->abort_all();
                return std::unexpected(InternalError::BudgetExceeded);
            }
            break;
        }
        case kCellError: {
            if (!str_append(impl_->row_buf, "\" t=\"e\"><v>") ||
                !str_append(impl_->row_buf, error_code_text(static_cast<uint8_t>(cell.error))) ||
                !str_append(impl_->row_buf, "</v></c>")) {
                impl_->abort_all();
                return std::unexpected(InternalError::BudgetExceeded);
            }
            break;
        }
        default:
            impl_->abort_all();
            return std::unexpected(InternalError::InvalidArgument);
        }

        if (impl_->row_buf.size() > row_cap) {
            impl_->abort_all();
            return std::unexpected(InternalError::SecurityLimit);
        }
    }

    if (!str_append(impl_->row_buf, "</row>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (impl_->row_buf.size() > row_cap) {
        impl_->abort_all();
        return std::unexpected(InternalError::SecurityLimit);
    }

    if (!str_append(impl_->write_buf, as_view(impl_->row_buf))) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (impl_->write_buf.size() >= kFlushThreshold) {
        if (auto r = impl_->flush_write_buf(cancel); !r) return r;
    }

    ++impl_->cur_sheet_row0;
    ++impl_->rows_processed;
    impl_->cells_processed += written_cells;
    return {};
}

auto SheetStreamWriterCursor::end_sheet(Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || impl_->finished || impl_->aborted || !impl_->sheet_open) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) {
        impl_->abort_all();
        return std::unexpected(InternalError::Cancelled);
    }
    if (!str_append(impl_->write_buf, "</sheetData></worksheet>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = impl_->flush_write_buf(cancel); !r) return r;
    if (auto r = impl_->zip.end_entry(cancel); !r) {
        impl_->abort_all();
        return r;
    }
    impl_->sheet_open = false;
    return {};
}

auto SheetStreamWriterCursor::finish(SheetStreamCursorStats* stats, Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || impl_->finished || impl_->aborted || impl_->sheet_open || impl_->sheet_count == 0) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) {
        impl_->abort_all();
        return std::unexpected(InternalError::Cancelled);
    }

    auto write_small = [&](Text entry_name, Text body) noexcept -> Expected<void> {
        if (auto r = impl_->zip.begin_entry(entry_name, cancel); !r) return r;
        if (auto r = impl_->zip.write(body, cancel); !r) return r;
        return impl_->zip.end_entry(cancel);
    };

    if (impl_->sst_unique_count > 0) {
        if (auto r = impl_->write_shared_strings_part(cancel); !r) {
            impl_->abort_all();
            return r;
        }
    }

    const Text styles_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
        "</styleSheet>";
    if (auto r = write_small("xl/styles.xml", styles_xml); !r) {
        impl_->abort_all();
        return r;
    }

    impl_->write_buf.clear();
    if (!str_append(impl_->write_buf,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                    "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    const Text all_names = as_view(impl_->sheet_names);
    for (std::uint32_t i = 0; i < impl_->sheet_count; ++i) {
        const Text sname = all_names.substr(impl_->sheet_name_offsets[i], impl_->sheet_name_lens[i]);
        if (!str_append(impl_->write_buf, "<sheet name=\"") || !append_xml_escaped(impl_->write_buf, sname) ||
            !str_append(impl_->write_buf, "\" sheetId=\"") || !append_u32(impl_->write_buf, i + 1u) ||
            !str_append(impl_->write_buf, "\" r:id=\"rId") || !append_u32(impl_->write_buf, i + 1u) ||
            !str_append(impl_->write_buf, "\"/>")) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    if (!str_append(impl_->write_buf, "</sheets></workbook>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = write_small("xl/workbook.xml", as_view(impl_->write_buf)); !r) {
        impl_->abort_all();
        return r;
    }

    impl_->write_buf.clear();
    if (!str_append(impl_->write_buf,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    for (std::uint32_t i = 0; i < impl_->sheet_count; ++i) {
        if (!str_append(impl_->write_buf, "<Relationship Id=\"rId") || !append_u32(impl_->write_buf, i + 1u) ||
            !str_append(impl_->write_buf, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet") ||
            !append_u32(impl_->write_buf, i + 1u) || !str_append(impl_->write_buf, ".xml\"/>")) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    std::uint32_t next_rid = impl_->sheet_count + 1u;
    if (!str_append(impl_->write_buf, "<Relationship Id=\"rId") || !append_u32(impl_->write_buf, next_rid++) ||
        !str_append(impl_->write_buf, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (impl_->sst_unique_count > 0) {
        if (!str_append(impl_->write_buf, "<Relationship Id=\"rId") || !append_u32(impl_->write_buf, next_rid++) ||
            !str_append(impl_->write_buf, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"sharedStrings.xml\"/>")) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    if (!str_append(impl_->write_buf, "</Relationships>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = write_small("xl/_rels/workbook.xml.rels", as_view(impl_->write_buf)); !r) {
        impl_->abort_all();
        return r;
    }

    const Text root_rels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>";
    if (auto r = write_small("_rels/.rels", root_rels); !r) {
        impl_->abort_all();
        return r;
    }

    impl_->write_buf.clear();
    if (!str_append(impl_->write_buf,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    for (std::uint32_t i = 0; i < impl_->sheet_count; ++i) {
        if (!str_append(impl_->write_buf, "<Override PartName=\"/xl/worksheets/sheet") ||
            !append_u32(impl_->write_buf, i + 1u) ||
            !str_append(impl_->write_buf, ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>")) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    if (impl_->sst_unique_count > 0) {
        if (!str_append(impl_->write_buf,
                        "<Override PartName=\"/xl/sharedStrings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>")) {
            impl_->abort_all();
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    if (!str_append(impl_->write_buf, "</Types>")) {
        impl_->abort_all();
        return std::unexpected(InternalError::BudgetExceeded);
    }
    if (auto r = write_small("[Content_Types].xml", as_view(impl_->write_buf)); !r) {
        impl_->abort_all();
        return r;
    }

    if (auto r = impl_->zip.finish(cancel); !r) {
        impl_->abort_all();
        return r;
    }

    impl_->close_spill(true);
    impl_->finished = true;

    if (stats) {
        stats->rows_processed = impl_->rows_processed;
        stats->cells_processed = impl_->cells_processed;
        stats->zip_bytes = impl_->zip.zip_bytes();
        stats->uncompressed_bytes = impl_->zip.uncompressed_bytes();
        stats->shared_string_count = impl_->sst_unique_count;
        stats->shared_string_bytes = impl_->sst_total_bytes;
        stats->temp_spill_bytes = impl_->temp_spill_bytes;
        stats->sheet_count = impl_->sheet_count;
        stats->spilled_to_disk = impl_->cfg.string_mode == kModeSharedSpill && impl_->prefix_bytes < impl_->sst_total_bytes;
    }
    return {};
}

void SheetStreamWriterCursor::abort() noexcept {
    if (impl_) impl_->abort_all();
}

// ---------------------------------------------------------------------------
// SheetStreamReaderCursor (O(1) Chunked XML Streaming Pull Parser)
// ---------------------------------------------------------------------------

namespace {

constexpr Text kSsNsTrans = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr Text kSsNsStrict = "http://purl.oclc.org/ooxml/spreadsheetml/main";
constexpr Text kRelPkgNs = "http://schemas.openxmlformats.org/package/2006/relationships";

bool is_ss_ns(Text ns) noexcept {
    return ns == kSsNsTrans || ns == kSsNsStrict;
}

bool find_expat_attr(const char* const* atts, Text expected_ns, Text expected_local, Text& out) noexcept {
    out = {};
    if (!atts) return false;
    for (std::size_t i = 0; atts[i] && atts[i + 1]; i += 2) {
        const Text raw_k(atts[i]);
        const std::size_t sep = raw_k.find('\x1f');
        Text ns, local;
        if (sep == Text::npos) {
            local = raw_k;
        } else {
            ns = raw_k.substr(0, sep);
            local = raw_k.substr(sep + 1u);
        }
        if (ns == expected_ns && local == expected_local) {
            out = Text(atts[i + 1]);
            return true;
        }
    }
    return false;
}

bool parse_cell_a1(Text ref, std::uint32_t& out_row0, std::uint32_t& out_col0) noexcept {
    if (ref.empty()) return false;
    std::uint32_t col = 0;
    std::size_t i = 0;
    while (i < ref.size()) {
        char c = ref[i];
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - ('a' - 'A'));
        if (c < 'A' || c > 'Z') break;
        col = col * 26u + static_cast<std::uint32_t>(c - 'A' + 1);
        if (col > 16384u) return false;
        ++i;
    }
    if (!col || i >= ref.size() || ref[i] == '0') return false;
    std::uint32_t row1 = 0;
    auto [end, ec] = std::from_chars(ref.data() + i, ref.data() + ref.size(), row1);
    if (ec != std::errc{} || end != ref.data() + ref.size() || row1 == 0 || row1 > 1048576u) {
        return false;
    }
    out_row0 = row1 - 1u;
    out_col0 = col - 1u;
    return true;
}

bool resolve_xl_target(Text target, String& out_entry) noexcept {
    if (target.empty()) return false;
    out_entry.clear();
    if (target.front() == '/') {
        target.remove_prefix(1);
        return str_append(out_entry, target);
    }
    if (target.starts_with("./")) target.remove_prefix(2);
    if (target.starts_with("../")) {
        target.remove_prefix(3);
        return !target.empty() && str_append(out_entry, target);
    }
    if (target.starts_with("xl/")) return str_append(out_entry, target);
    return str_append(out_entry, "xl/") && str_append(out_entry, target);
}

struct PendingCell {
    std::uint32_t col0{};
    std::uint32_t text_offset{};
    std::uint32_t text_len{};
    double number_value{};
    uint8_t kind{};
    uint8_t bool_value{};
    uint8_t error_code{};
    bool from_sst{};
    std::uint32_t sst_index{};
};

std::uint64_t stream_parser_cap(std::uint64_t payload) noexcept {
    constexpr std::uint64_t overhead = 16ULL << 20;
    return (std::min)(payload, UINT64_MAX - overhead) + overhead;
}

} // namespace

struct SheetStreamReaderCursor::Impl {
    enum class CellType : uint8_t { Number, Shared, InlineStr, Str, Bool, Error, Date };

    Environment& env;
    SheetStreamReaderConfig cfg;
    opc::StreamZipReader zip;
    opc::StreamXmlReader xml;
    String sst_uri;
    String sst_pool;
    Vec<std::uint32_t> sst_offsets;
    Vec<std::uint32_t> sst_lens;

    String row_text_pool;
    String cur_v;
    String cur_f;
    String cur_t;
    Vec<PendingCell> pending_cells;
    bool row_ready{};
    bool row_needs_sst{};
    bool sst_loaded{};
    std::optional<InternalError> sst_error;

    std::uint64_t rows_processed{};
    std::uint64_t cells_processed{};
    std::uint64_t rows_emitted{};
    std::uint32_t next_implicit_row0{};
    std::uint32_t sheet_count{};

    std::uint64_t row_cap{kDefaultMaxRowBytes};
    std::uint32_t cell_cap{kDefaultMaxCellsPerRow};
    std::uint64_t row_bytes{};
    std::uint32_t cur_row0{};
    std::uint32_t next_col0{};
    std::uint32_t cur_col0{};
    CellType cur_ctype{CellType::Number};
    bool in_sheet_data{};
    bool in_row{};
    bool in_cell{};
    bool in_v{};
    bool in_f{};
    bool in_is{};
    bool in_is_r{};
    bool in_t{};
    unsigned rph_depth{};
    bool cell_has_v{};
    bool cell_has_f{};
    bool saw_worksheet{};
    bool saw_worksheet_end{};
    bool finished{};

    explicit Impl(Environment& e, const SheetStreamReaderConfig& c) noexcept
        : env(e),
          cfg(c),
          sst_uri(e.memory, Budget::staging),
          sst_pool(e.memory, Budget::staging),
          sst_offsets(e.memory, Budget::staging),
          sst_lens(e.memory, Budget::staging),
          row_text_pool(e.memory, Budget::staging),
          cur_v(e.memory, Budget::staging),
          cur_f(e.memory, Budget::staging),
          cur_t(e.memory, Budget::staging),
          pending_cells(e.memory, Budget::staging) {}

    auto commit_cell() noexcept -> Expected<void> {
        if (pending_cells.size() >= cell_cap) {
            return std::unexpected(InternalError::SecurityLimit);
        }
        PendingCell pc{};
        pc.col0 = cur_col0;

        if (cell_has_f) {
            pc.kind = kCellFormula;
            pc.text_offset = static_cast<std::uint32_t>(row_text_pool.size());
            pc.text_len = static_cast<std::uint32_t>(cur_f.size());
            if (!str_append(row_text_pool, as_view(cur_f))) return std::unexpected(InternalError::BudgetExceeded);
            if (cell_has_v && cur_v.size() > 0) {
                const Text sv = as_view(cur_v);
                if (cur_ctype == CellType::Bool) {
                    pc.bool_value = (sv == "1" || sv == "true" || sv == "TRUE") ? 1u : 0u;
                } else if (cur_ctype == CellType::Error) {
                    pc.error_code = parse_error_code(sv);
                } else if (cur_ctype == CellType::Number) {
                    double num = 0.0;
                    auto [end, ec] = openxml::numeric::from_chars(sv.data(), sv.data() + sv.size(), num);
                    if (ec == std::errc{} && end == sv.data() + sv.size() && std::isfinite(num)) {
                        pc.number_value = num;
                    }
                }
            }
        } else if (cur_ctype == CellType::Shared) {
            if (!cell_has_v || cur_v.size() == 0) {
                pc.kind = kCellBlank;
            } else {
                std::uint32_t sidx = 0;
                const Text sv = as_view(cur_v);
                auto [end, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), sidx);
                if (ec != std::errc{} || end != sv.data() + sv.size()) {
                    return std::unexpected(InternalError::InvalidXml);
                }
                pc.kind = kCellText;
                row_needs_sst = true;
                pc.from_sst = true;
                pc.sst_index = sidx;
            }
        } else if (cur_ctype == CellType::InlineStr) {
            pc.kind = kCellText;
            pc.text_offset = static_cast<std::uint32_t>(row_text_pool.size());
            pc.text_len = static_cast<std::uint32_t>(cur_t.size());
            if (!str_append(row_text_pool, as_view(cur_t))) return std::unexpected(InternalError::BudgetExceeded);
        } else if (cur_ctype == CellType::Str || cur_ctype == CellType::Date) {
            if (cell_has_v && cur_v.size() > 0) {
                pc.kind = kCellText;
                const Text src = as_view(cur_v);
                pc.text_offset = static_cast<std::uint32_t>(row_text_pool.size());
                pc.text_len = static_cast<std::uint32_t>(src.size());
                if (!str_append(row_text_pool, src)) return std::unexpected(InternalError::BudgetExceeded);
            } else {
                pc.kind = kCellBlank;
            }
        } else if (cur_ctype == CellType::Bool) {
            pc.kind = kCellBool;
            const Text bv = as_view(cur_v);
            pc.bool_value = (bv == "1" || bv == "true" || bv == "TRUE") ? 1u : 0u;
        } else if (cur_ctype == CellType::Error) {
            pc.kind = kCellError;
            pc.error_code = parse_error_code(as_view(cur_v));
        } else if (cell_has_v && cur_v.size() > 0) {
            double num = 0.0;
            const Text sv = as_view(cur_v);
            auto [end, ec] = openxml::numeric::from_chars(sv.data(), sv.data() + sv.size(), num);
            if (ec != std::errc{} || end != sv.data() + sv.size() || !std::isfinite(num)) {
                return std::unexpected(InternalError::InvalidXml);
            }
            pc.kind = kCellNumber;
            pc.number_value = num;
        } else {
            pc.kind = kCellBlank;
        }

        if (pc.kind != kCellBlank) {
            if (!pending_cells.push(pc)) return std::unexpected(InternalError::BudgetExceeded);
        }
        return {};
    }

    static void on_ws_start(void* raw, std::string_view ns, std::string_view local,
                            unsigned depth, const char* const* atts) noexcept {
        auto& self = *static_cast<Impl*>(raw);
        if (self.in_row) {
            self.row_bytes += local.size() + 4u;
            for (std::size_t i = 0; atts && atts[i] && atts[i + 1]; i += 2) {
                self.row_bytes += std::strlen(atts[i]) + std::strlen(atts[i + 1]) + 4u;
            }
            if (self.row_bytes > self.row_cap) {
                self.xml.abort(InternalError::SecurityLimit);
                return;
            }
        }
        if (self.rph_depth) return;
        if (!is_ss_ns(ns)) return;

        if (depth == 0 && local == "worksheet") {
            self.saw_worksheet = true;
        } else if (depth == 1 && self.saw_worksheet && local == "sheetData") {
            self.in_sheet_data = true;
        } else if (depth == 2 && self.in_sheet_data && local == "row") {
            self.in_row = true;
            self.row_bytes = 8u;
            if (self.row_bytes > self.row_cap) {
                self.xml.abort(InternalError::SecurityLimit);
                return;
            }
            self.row_text_pool.clear();
            self.pending_cells.clear();
            self.row_needs_sst = false;
            self.cur_row0 = self.next_implicit_row0;
            Text r_attr;
            if (find_expat_attr(atts, {}, "r", r_attr) && !r_attr.empty()) {
                std::uint32_t r1 = 0;
                auto [end, ec] = std::from_chars(r_attr.data(), r_attr.data() + r_attr.size(), r1);
                if (ec != std::errc{} || end != r_attr.data() + r_attr.size() || r1 == 0 || r1 > 1048576u) {
                    self.xml.abort(InternalError::InvalidXml);
                    return;
                }
                self.cur_row0 = r1 - 1u;
            }
            self.next_implicit_row0 = self.cur_row0 + 1u;
            self.next_col0 = 0;
        } else if (depth == 3 && self.in_row && local == "c") {
            self.in_cell = true;
            self.cur_col0 = self.next_col0;
            Text ref_attr;
            if (find_expat_attr(atts, {}, "r", ref_attr) && !ref_attr.empty()) {
                std::uint32_t ar = 0, ac = 0;
                if (!parse_cell_a1(ref_attr, ar, ac) || ar != self.cur_row0) {
                    self.xml.abort(InternalError::InvalidXml);
                    return;
                }
                self.cur_col0 = ac;
            }
            self.next_col0 = self.cur_col0 + 1u;
            self.cur_ctype = CellType::Number;
            Text t_attr;
            if (find_expat_attr(atts, {}, "t", t_attr)) {
                if (t_attr == "s") self.cur_ctype = CellType::Shared;
                else if (t_attr == "inlineStr") self.cur_ctype = CellType::InlineStr;
                else if (t_attr == "str") self.cur_ctype = CellType::Str;
                else if (t_attr == "b") self.cur_ctype = CellType::Bool;
                else if (t_attr == "e") self.cur_ctype = CellType::Error;
                else if (t_attr == "d") self.cur_ctype = CellType::Date;
                else if (t_attr == "n") self.cur_ctype = CellType::Number;
            }
            self.cur_v.clear();
            self.cur_f.clear();
            self.cur_t.clear();
            self.cell_has_v = false;
            self.cell_has_f = false;
            self.in_v = self.in_f = self.in_is = self.in_is_r = self.in_t = false;
        } else if (depth == 4 && self.in_cell) {
            if (local == "v") { self.in_v = true; self.cell_has_v = true; }
            else if (local == "f") { self.in_f = true; self.cell_has_f = true; }
            else if (local == "is") { self.in_is = true; }
        } else if (self.in_is && depth == 5) {
            if (local == "t") self.in_t = true;
            else if (local == "r") self.in_is_r = true;
            else if (local == "rPh") self.rph_depth = depth + 1u;
        } else if (self.in_is_r && depth == 6 && local == "t") {
            self.in_t = true;
        }
    }

    static void on_ws_end(void* raw, std::string_view ns, std::string_view local,
                          unsigned depth) noexcept {
        auto& self = *static_cast<Impl*>(raw);
        if (self.rph_depth) {
            if (depth + 1u == self.rph_depth) self.rph_depth = 0;
            return;
        }
        if (!is_ss_ns(ns)) return;

        if (depth == 6 && self.in_is_r && local == "t") {
            self.in_t = false;
        } else if (depth == 5 && self.in_is) {
            if (local == "t") self.in_t = false;
            else if (local == "r") self.in_is_r = false;
        } else if (depth == 4 && self.in_cell) {
            if (local == "v") self.in_v = false;
            else if (local == "f") self.in_f = false;
            else if (local == "is") self.in_is = false;
        } else if (depth == 3 && self.in_cell && local == "c") {
            if (auto r = self.commit_cell(); !r) {
                self.xml.abort(r.error());
                return;
            }
            self.in_cell = false;
            self.in_v = self.in_f = self.in_is = self.in_is_r = self.in_t = false;
        } else if (depth == 2 && self.in_row && local == "row") {
            self.in_row = false;
            self.xml.suspend();
        } else if (depth == 1 && self.in_sheet_data && local == "sheetData") {
            self.in_sheet_data = false;
        } else if (depth == 0 && self.saw_worksheet && local == "worksheet") {
            self.saw_worksheet_end = true;
        }
    }

    static void on_ws_text(void* raw, std::string_view utf8, unsigned depth) noexcept {
        auto& self = *static_cast<Impl*>(raw);
        if (self.rph_depth) return;
        if (self.in_row) {
            self.row_bytes += utf8.size();
            if (self.row_bytes > self.row_cap) {
                self.xml.abort(InternalError::SecurityLimit);
                return;
            }
        }
        if (!self.in_cell) return;
        if (self.in_v && depth == 5) {
            if (!str_append(self.cur_v, utf8)) self.xml.abort(InternalError::BudgetExceeded);
        } else if (self.in_f && depth == 5) {
            if (!str_append(self.cur_f, utf8)) self.xml.abort(InternalError::BudgetExceeded);
        } else if (self.in_t && depth == (self.in_is_r ? 7u : 6u)) {
            if (!str_append(self.cur_t, utf8)) self.xml.abort(InternalError::BudgetExceeded);
        }
    }

    // The worksheet parser is paused. Use the same open file, preserving its
    // inflater and physical position even when the archive path was replaced.
    auto ensure_shared_strings(Cancel cancel) noexcept -> Expected<void> {
        if (sst_loaded) return {};
        if (sst_error) return std::unexpected(*sst_error);
        struct Load { Impl& self; Cancel token; } load{*this, cancel};
        auto result = zip.with_related_cursor(&load, [](void* raw, opc::StreamZipReader& related) noexcept {
            auto& request = *static_cast<Load*>(raw);
            return request.self.load_shared_strings(related, request.token);
        });
        if (!result) {
            // A partial table is never visible and must not be appended to on retry.
            sst_error = result.error();
            sst_pool.clear();
            sst_offsets.clear();
            sst_lens.clear();
            return result;
        }
        sst_loaded = true;
        return {};
    }

    auto load_shared_strings(opc::StreamZipReader& related, Cancel cancel) noexcept -> Expected<void> {
        const Text uri = sst_uri.size() ? as_view(sst_uri) : Text("xl/sharedStrings.xml");
        if (!related.has_entry(uri)) return {};
        const std::uint64_t part_cap = cfg.max_part_bytes ? cfg.max_part_bytes : (2ULL << 30);
        if (auto r = related.open_entry(uri, part_cap, cancel); !r) return r;

        const std::uint64_t bytes_cap = cfg.max_shared_string_bytes ? cfg.max_shared_string_bytes : (64ULL << 20);
        const std::uint64_t count_cap = cfg.max_shared_string_count ? cfg.max_shared_string_count : kDefaultMaxSstCount;

        struct SstCtx {
            Impl& self;
            opc::StreamXmlReader* reader{};
            std::uint64_t bytes_cap{};
            std::uint64_t count_cap{};
            String cur_si;
            bool saw_sst{};
            bool saw_sst_end{};
            bool in_si{};
            bool in_r{};
            bool in_t{};
            unsigned rph_depth{};
        };
        opc::StreamXmlReader sxml;
        SstCtx sctx{*this, &sxml, bytes_cap, count_cap, String(env.memory, Budget::staging)};

        opc::StreamXmlCallbacks cbs{};
        cbs.ctx = &sctx;
        cbs.on_start = [](void* raw, std::string_view ns, std::string_view local,
                          unsigned depth, const char* const*) noexcept {
            auto& c = *static_cast<SstCtx*>(raw);
            if (c.rph_depth || !is_ss_ns(ns)) return;
            if (depth == 0 && local == "sst") {
                c.saw_sst = true;
            } else if (depth == 1 && c.saw_sst && local == "si") {
                c.in_si = true;
                c.in_r = false;
                c.in_t = false;
                c.cur_si.clear();
            } else if (depth == 2 && c.in_si) {
                if (local == "t") c.in_t = true;
                else if (local == "r") c.in_r = true;
                else if (local == "rPh") c.rph_depth = depth + 1u;
            } else if (depth == 3 && c.in_r && local == "t") {
                c.in_t = true;
            }
        };
        cbs.on_end = [](void* raw, std::string_view ns, std::string_view local, unsigned depth) noexcept {
            auto& c = *static_cast<SstCtx*>(raw);
            if (c.rph_depth) {
                if (depth + 1u == c.rph_depth) c.rph_depth = 0;
                return;
            }
            if (!is_ss_ns(ns)) return;
            if (depth == 3 && c.in_r && local == "t") {
                c.in_t = false;
            } else if (depth == 2 && c.in_si) {
                if (local == "t") c.in_t = false;
                else if (local == "r") c.in_r = false;
            } else if (depth == 1 && c.in_si && local == "si") {
                if (c.self.sst_offsets.size() >= c.count_cap) {
                    c.reader->abort(InternalError::SecurityLimit);
                    return;
                }
                if (c.cur_si.size() > UINT32_MAX || c.self.sst_pool.size() > UINT32_MAX - c.cur_si.size()) {
                    c.reader->abort(InternalError::SecurityLimit);
                    return;
                }
                const std::uint32_t off = static_cast<std::uint32_t>(c.self.sst_pool.size());
                if (!str_append(c.self.sst_pool, as_view(c.cur_si)) ||
                    !c.self.sst_offsets.push(off) ||
                    !c.self.sst_lens.push(static_cast<std::uint32_t>(c.cur_si.size()))) {
                    c.reader->abort(InternalError::BudgetExceeded);
                    return;
                }
                c.in_si = false;
            } else if (depth == 0 && c.saw_sst && local == "sst") {
                c.saw_sst_end = true;
            }
        };
        cbs.on_text = [](void* raw, std::string_view utf8, unsigned depth) noexcept {
            auto& c = *static_cast<SstCtx*>(raw);
            if (c.rph_depth || !c.in_t || depth != (c.in_r ? 4u : 3u)) return;
            if (utf8.size() > c.bytes_cap || c.cur_si.size() > c.bytes_cap - utf8.size() ||
                c.self.sst_pool.size() > c.bytes_cap - c.cur_si.size() - utf8.size()) {
                c.reader->abort(InternalError::SecurityLimit);
                return;
            }
            if (!str_append(c.cur_si, utf8)) {
                c.reader->abort(InternalError::BudgetExceeded);
            }
        };

        auto opened = sxml.open(env.memory, cbs, stream_parser_cap(bytes_cap), 64u);
        if (!opened) { related.close_entry(); return opened; }
        auto parsed = sxml.parse_entry(related, cancel);
        related.close_entry();
        if (!parsed) return std::unexpected(parsed.error());
        if (!sctx.saw_sst || !sctx.saw_sst_end || sctx.in_si || sctx.in_t) {
            return std::unexpected(InternalError::InvalidXml);
        }
        return {};
    }

    auto resolve_sheet_entry(String& out_entry, Cancel cancel) noexcept -> Expected<void> {
        String wb_xml(env.memory, Budget::staging);
        if (auto r = zip.read_small_entry("xl/workbook.xml", 8u << 20, wb_xml, cancel); !r) return r;
        String rels_xml(env.memory, Budget::staging);
        if (auto r = zip.read_small_entry("xl/_rels/workbook.xml.rels", 8u << 20, rels_xml, cancel); !r) return r;

        String target_rid(env.memory, Budget::staging);
        std::uint32_t target_idx1 = 0;
        bool locator_is_idx = false;
        if (!cfg.sheet_locator.empty()) {
            std::uint32_t parsed = 0;
            auto [end, ec] = std::from_chars(cfg.sheet_locator.data(),
                                             cfg.sheet_locator.data() + cfg.sheet_locator.size(), parsed);
            if (ec == std::errc{} && end == cfg.sheet_locator.data() + cfg.sheet_locator.size() && parsed >= 1u) {
                locator_is_idx = true;
                target_idx1 = parsed;
            }
        }

        opc::XmlPull wb_pull;
        if (auto r = wb_pull.open(env.memory, as_view(wb_xml), {.cancel = cancel}); !r) return r;
        bool in_sheets = false;
        std::uint32_t idx1 = 0;
        for (;;) {
            auto e = wb_pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == opc::Event::Kind::Finished) break;
            if (e->kind == opc::Event::Kind::End && e->depth == 2 && is_ss_ns(e->ns()) && e->local() == "sheets") {
                in_sheets = false;
                continue;
            }
            if (e->kind != opc::Event::Kind::Start || !is_ss_ns(e->ns())) continue;
            if (e->depth == 2 && e->local() == "sheets") { in_sheets = true; continue; }
            if (!in_sheets || e->depth != 3 || e->local() != "sheet") continue;
            ++idx1;
            const Text sname = e->attr("name");
            Text rid = e->attr("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id");
            if (rid.empty()) rid = e->attr("http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id");
            if (rid.empty()) continue;
            const bool match =
                (cfg.sheet_locator.empty() && idx1 == 1u) ||
                (sname == cfg.sheet_locator) ||
                (locator_is_idx && idx1 == target_idx1);
            if (match && target_rid.size() == 0) {
                if (!str_append(target_rid, rid)) return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        sheet_count = idx1;
        if (target_rid.size() == 0) return std::unexpected(InternalError::InvalidArgument);

        opc::XmlPull rel_pull;
        if (auto r = rel_pull.open(env.memory, as_view(rels_xml), {.cancel = cancel}); !r) return r;
        const Text rid_v = as_view(target_rid);
        out_entry.clear();
        sst_uri.clear();
        for (;;) {
            auto e = rel_pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == opc::Event::Kind::Finished) break;
            if (e->kind != opc::Event::Kind::Start || e->depth != 2 ||
                e->ns() != kRelPkgNs || e->local() != "Relationship") continue;
            if (e->attr("TargetMode") == "External") continue;
            const Text id = e->attr("Id");
            const Text type = e->attr("Type");
            const Text target = e->attr("Target");
            if (id == rid_v && out_entry.size() == 0) {
                if (!resolve_xl_target(target, out_entry)) return std::unexpected(InternalError::BudgetExceeded);
            }
            if (type.ends_with("/sharedStrings") && sst_uri.size() == 0) {
                if (!resolve_xl_target(target, sst_uri)) return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        if (out_entry.size() == 0) return std::unexpected(InternalError::MalformedArchive);
        return {};
    }
};

SheetStreamReaderCursor::~SheetStreamReaderCursor() {
    if (impl_ && env_) {
        std::destroy_at(impl_);
        env_->memory.release(Budget::staging, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto SheetStreamReaderCursor::open(Environment& env, Text path, const SheetStreamReaderConfig& cfg,
                                   Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (path.empty() || impl_) return std::unexpected(InternalError::InvalidArgument);

    auto raw = env.memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    auto* impl = new (*raw) Impl(env, cfg);
    env_ = &env;
    impl_ = impl;

    impl->row_cap = cfg.max_row_bytes ? cfg.max_row_bytes : kDefaultMaxRowBytes;
    impl->cell_cap = cfg.max_cells_per_row ? cfg.max_cells_per_row : kDefaultMaxCellsPerRow;

    if (auto r = impl->zip.open(env.memory, path, cfg.max_zip_bytes, cancel); !r) return r;

    String sheet_entry(env.memory, Budget::staging);
    if (auto r = impl->resolve_sheet_entry(sheet_entry, cancel); !r) return r;

    const std::uint64_t part_cap = cfg.max_part_bytes ? cfg.max_part_bytes : (2ULL << 30);
    if (auto r = impl->zip.open_entry(as_view(sheet_entry), part_cap, cancel); !r) return r;

    opc::StreamXmlCallbacks cbs{};
    cbs.ctx = impl;
    cbs.on_start = Impl::on_ws_start;
    cbs.on_end = Impl::on_ws_end;
    cbs.on_text = Impl::on_ws_text;
    const auto cap = (std::max<std::uint64_t>)(stream_parser_cap(impl->row_cap), 32ULL << 20);
    return impl->xml.open(env.memory, cbs, cap, 128u);
}

auto SheetStreamReaderCursor::next_row(bool& has_row, SheetStreamCursorRow& out_row,
                                       Cancel cancel) noexcept -> Expected<void> {
    has_row = false;
    if (!impl_ || !out_row.reserve || !out_row.put) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (impl_->finished) return {};
    if (impl_->cfg.max_rows > 0 && impl_->rows_emitted >= impl_->cfg.max_rows) {
        impl_->finished = true;
        return {};
    }

    // Do not resume Expat while a prepared row is waiting for sink capacity.
    while (!impl_->row_ready) {
        auto paused = impl_->xml.parse_entry(impl_->zip, cancel);
        if (!paused) return std::unexpected(paused.error());
        if (!*paused) {
            if (impl_->in_row || impl_->in_cell || !impl_->saw_worksheet || !impl_->saw_worksheet_end)
                return std::unexpected(InternalError::InvalidXml);
            impl_->finished = true;
            return {};
        }
        impl_->row_ready = impl_->cur_row0 >= impl_->cfg.start_row0;
    }

    const auto count = impl_->pending_cells.size();
    if (impl_->row_needs_sst) {
        if (auto r = impl_->ensure_shared_strings(cancel); !r) return r;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& cell = impl_->pending_cells[i];
            if (cell.from_sst && cell.sst_index >= impl_->sst_offsets.size())
                return std::unexpected(InternalError::InvalidXml);
        }
    }
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (!out_row.reserve(out_row.context, count)) return std::unexpected(InternalError::BudgetExceeded);
    const Text rpool = as_view(impl_->row_text_pool);
    const Text spool = as_view(impl_->sst_pool);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& pc = impl_->pending_cells[i];
        SheetStreamCursorCell c{};
        c.cell_col0 = pc.col0;
        c.kind = pc.kind;
        c.number_value = pc.number_value;
        c.bool_value = pc.bool_value;
        c.error_code = pc.error_code;
        if (pc.from_sst) {
            c.text = spool.substr(impl_->sst_offsets[pc.sst_index], impl_->sst_lens[pc.sst_index]);
        } else if (pc.text_len) {
            c.text = rpool.substr(pc.text_offset, pc.text_len);
        }
        out_row.put(out_row.context, i, c);
    }
    out_row.index_row0 = impl_->cur_row0;
    ++impl_->rows_processed;
    ++impl_->rows_emitted;
    impl_->cells_processed += count;
    impl_->row_ready = false;
    has_row = true;
    return {};
}

auto SheetStreamReaderCursor::stats() const noexcept -> SheetStreamCursorStats {
    SheetStreamCursorStats s{};
    if (!impl_) return s;
    s.rows_processed = impl_->rows_processed;
    s.cells_processed = impl_->cells_processed;
    s.zip_bytes = impl_->zip.zip_bytes();
    s.uncompressed_bytes = impl_->zip.uncompressed_bytes();
    s.shared_string_count = impl_->sst_offsets.size();
    s.shared_string_bytes = impl_->sst_pool.size();
    s.sheet_count = impl_->sheet_count;
    return s;
}

void SheetStreamReaderCursor::close() noexcept {
    if (impl_) {
        impl_->zip.close();
        impl_->finished = true;
    }
}

} // namespace ox
