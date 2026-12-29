#include "ox/Package.hpp"
#ifdef OPENXML_STREAM_PROBES
#include "StreamZipProbe.hpp"
#endif

#include <atomic>
#include <bit>
#include <cstdio>
#include <cstring>
#include <limits>
#include <zlib.h>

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
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ox::opc {
namespace {

constexpr std::size_t kIoBufBytes = 64u * 1024u;
constexpr std::uint64_t kDefaultMaxZipBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kDefaultMaxPartBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t kSigLocal = 0x04034b50u;
constexpr std::uint32_t kSigCentral = 0x02014b50u;
constexpr std::uint32_t kSigEocd = 0x06054b50u;

std::atomic<std::uint64_t> g_temp_seq{1};

inline std::string_view as_view(const String& s) noexcept {
    return s.size() ? std::string_view(s.data(), s.size()) : std::string_view{};
}

inline bool str_append(String& s, std::string_view v) noexcept {
    return static_cast<bool>(s.append(v.data(), v.size()));
}

template<class T>
inline bool vec_resize(Vec<T>& v, std::size_t n) noexcept {
    v.clear();
    if (!n) return true;
    auto ptr = v.append_uninitialized(n);
    if (!ptr) return false;
    std::memset(*ptr, 0, n * sizeof(T));
    return true;
}

void put16(unsigned char* p, std::uint16_t v) noexcept {
    p[0] = static_cast<unsigned char>(v & 0xFFu);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xFFu);
}

void put32(unsigned char* p, std::uint32_t v) noexcept {
    p[0] = static_cast<unsigned char>(v & 0xFFu);
    p[1] = static_cast<unsigned char>((v >> 8) & 0xFFu);
    p[2] = static_cast<unsigned char>((v >> 16) & 0xFFu);
    p[3] = static_cast<unsigned char>((v >> 24) & 0xFFu);
}

std::uint16_t get16(const unsigned char* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) | (static_cast<std::uint16_t>(p[1]) << 8);
}

std::uint32_t get32(const unsigned char* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

bool valid_entry_name(std::string_view name) noexcept {
    if (name.empty() || name.size() > 65535u) return false;
    if (name.front() == '/' || name.front() == '\\') return false;
    std::size_t pos = 0;
    while (pos < name.size()) {
        std::size_t slash = name.find_first_of("/\\", pos);
        const std::size_t end = slash == std::string_view::npos ? name.size() : slash;
        const auto seg = name.substr(pos, end - pos);
        if (seg == "..") return false;
        if (slash == std::string_view::npos) break;
        pos = slash + 1;
    }
    return true;
}

#ifdef _WIN32
using NativePath = Vec<wchar_t>;

auto to_native_path(std::string_view utf8, NativePath& out) noexcept -> Expected<void> {
    out.clear();
    if (utf8.empty()) return std::unexpected(InternalError::InvalidArgument);
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                      static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return std::unexpected(InternalError::InvalidArgument);
    if (!vec_resize(out, static_cast<std::size_t>(n) + 1u)) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                            static_cast<int>(utf8.size()), out.data(), n);
    if (written != n) return std::unexpected(InternalError::InvalidArgument);
    out[static_cast<std::size_t>(n)] = L'\0';
    return {};
}

std::FILE* open_file_utf8(EnvAllocator& mem, std::string_view path, const wchar_t* mode) noexcept {
    NativePath wpath(mem, Budget::staging);
    if (!to_native_path(path, wpath)) return nullptr;
    std::FILE* f{};
    return _wfopen_s(&f, wpath.data(), mode) == 0 ? f : nullptr;
}

std::FILE* open_exclusive_native_path(const NativePath& native, bool& already_exists) noexcept {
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

std::uint64_t current_pid() noexcept {
    return static_cast<std::uint64_t>(GetCurrentProcessId());
}

std::uint64_t temp_nonce(const void* tag, std::uint64_t seq) noexcept {
    std::uint64_t x = static_cast<std::uint64_t>(GetTickCount64());
    x ^= reinterpret_cast<std::uintptr_t>(tag);
    x ^= seq * 0x9E3779B97F4A7C15ULL;
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    return x;
}

void remove_native_path(const NativePath& native) noexcept {
    if (native.size() > 1u) (void)_wremove(native.data());
}

bool path_exists_native(const NativePath& native) noexcept {
    if (native.size() <= 1u) return false;
    return GetFileAttributesW(native.data()) != INVALID_FILE_ATTRIBUTES;
}

bool rename_native_path(const NativePath& from, const NativePath& to, bool overwrite = true) noexcept {
    if (from.size() <= 1u || to.size() <= 1u) return false;
    const DWORD flags = MOVEFILE_WRITE_THROUGH | (overwrite ? MOVEFILE_REPLACE_EXISTING : 0u);
    return MoveFileExW(from.data(), to.data(), flags) != 0;
}

bool last_rename_was_conflict() noexcept {
    const DWORD e = GetLastError();
    return e == ERROR_FILE_EXISTS || e == ERROR_ALREADY_EXISTS;
}

bool seek64(std::FILE* f, std::uint64_t offset, int origin) noexcept {
    return _fseeki64(f, static_cast<__int64>(offset), origin) == 0;
}

std::int64_t tell64(std::FILE* f) noexcept {
    return static_cast<std::int64_t>(_ftelli64(f));
}
#else
using NativePath = String;

auto to_native_path(std::string_view utf8, NativePath& out) noexcept -> Expected<void> {
    out.clear();
    if (utf8.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (!str_append(out, utf8) || !out.push('\0')) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    return {};
}

std::FILE* open_file_utf8(EnvAllocator& mem, std::string_view path, const char* mode) noexcept {
    NativePath z(mem, Budget::staging);
    if (!to_native_path(path, z)) return nullptr;
    return std::fopen(z.data(), mode);
}

std::FILE* open_exclusive_native_path(const NativePath& native, bool& already_exists) noexcept {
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

std::uint64_t current_pid() noexcept {
    return static_cast<std::uint64_t>(::getpid());
}

std::uint64_t temp_nonce(const void* tag, std::uint64_t seq) noexcept {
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

void remove_native_path(const NativePath& native) noexcept {
    if (native.size() > 1u) (void)std::remove(native.data());
}

bool path_exists_native(const NativePath& native) noexcept {
    if (native.size() <= 1u) return false;
    struct stat st{};
    return ::lstat(native.data(), &st) == 0;
}

bool rename_native_path(const NativePath& from, const NativePath& to, bool overwrite = true) noexcept {
    if (from.size() <= 1u || to.size() <= 1u) return false;
    if (overwrite) return std::rename(from.data(), to.data()) == 0;
    if (::link(from.data(), to.data()) != 0) return false;
    (void)::unlink(from.data());
    return true;
}

bool last_rename_was_conflict() noexcept {
    return errno == EEXIST;
}

bool seek64(std::FILE* f, std::uint64_t offset, int origin) noexcept {
    return fseeko(f, static_cast<off_t>(offset), origin) == 0;
}

std::int64_t tell64(std::FILE* f) noexcept {
    return static_cast<std::int64_t>(ftello(f));
}
#endif

struct ZipEntryMeta {
    std::uint32_t name_offset{};
    std::uint32_t name_len{};
    std::uint32_t crc{};
    std::uint32_t comp_size{};
    std::uint32_t uncomp_size{};
    std::uint32_t local_offset{};
    std::uint16_t method{};
    std::uint16_t flags{};
};

} // namespace

struct StreamZipWriter::Impl {
    EnvAllocator& memory;
    std::FILE* file{};
    NativePath target_native;
    NativePath temp_native;
    String entry_names;
    Vec<ZipEntryMeta> entries;
    Vec<unsigned char> io_buf;

    int compression_level{6};
    std::uint64_t max_zip_bytes{kDefaultMaxZipBytes};
    std::uint64_t max_part_bytes{kDefaultMaxPartBytes};
    std::uint64_t total_zip_bytes{};
    std::uint64_t total_uncomp_bytes{};

    bool temp_created{};
    bool overwrite{true};
    bool entry_open{};
    bool z_active{};
    bool sealed{};
    bool finished{};
    z_stream zs{};
    std::uint16_t cur_method{};
    std::uint32_t cur_crc{};
    std::uint64_t cur_comp{};
    std::uint64_t cur_uncomp{};
    std::uint64_t cur_local_offset{};
    std::uint32_t cur_name_offset{};
    std::uint32_t cur_name_len{};

    explicit Impl(EnvAllocator& mem) noexcept
        : memory(mem),
          target_native(mem, Budget::staging),
          temp_native(mem, Budget::staging),
          entry_names(mem, Budget::staging),
          entries(mem, Budget::staging),
          io_buf(mem, Budget::staging) {}

    ~Impl() { abort_cleanup(); }

    void close_zlib() noexcept {
        if (z_active) {
            deflateEnd(&zs);
            z_active = false;
        }
    }

    void abort_cleanup() noexcept {
        close_zlib();
        entry_open = false;
        if (file) {
            std::fclose(file);
            file = nullptr;
        }
        if (!finished && temp_created) {
            remove_native_path(temp_native);
            temp_created = false;
        }
        temp_native.clear();
    }

    auto write_raw(const void* data, std::size_t n) noexcept -> Expected<void> {
        if (!n) return {};
        if (n > max_zip_bytes || total_zip_bytes > max_zip_bytes - n) {
            abort_cleanup();
            return std::unexpected(InternalError::SecurityLimit);
        }
        if (std::fwrite(data, 1, n, file) != n) {
            abort_cleanup();
            return std::unexpected(InternalError::MalformedArchive);
        }
        total_zip_bytes += n;
        return {};
    }
};

StreamZipWriter::~StreamZipWriter() {
    if (impl_ && memory_) {
        std::destroy_at(impl_);
        memory_->release(Budget::staging, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto StreamZipWriter::open(EnvAllocator& memory, std::string_view target_path, int compression_level,
                           std::uint64_t max_zip_bytes, std::uint64_t max_part_bytes,
                           Cancel cancel, bool overwrite) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (target_path.empty() || impl_) return std::unexpected(InternalError::InvalidArgument);
    if (compression_level < -1 || compression_level > 9) return std::unexpected(InternalError::InvalidArgument);

    auto raw = memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    struct ImplGuard {
        EnvAllocator& memory;
        Impl* ptr;
        ~ImplGuard() {
            if (ptr) {
                std::destroy_at(ptr);
                memory.release(Budget::staging, ptr, sizeof(Impl));
            }
        }
    };
    ImplGuard guard{memory, new (*raw) Impl(memory)};
    Impl* impl = guard.ptr;

    impl->compression_level = compression_level < 0 ? 1 : compression_level;
    impl->max_zip_bytes = max_zip_bytes ? max_zip_bytes : kDefaultMaxZipBytes;
    impl->max_part_bytes = max_part_bytes ? max_part_bytes : kDefaultMaxPartBytes;
    impl->overwrite = overwrite;

    if (!vec_resize(impl->io_buf, kIoBufBytes)) return std::unexpected(InternalError::BudgetExceeded);
    if (auto r = to_native_path(target_path, impl->target_native); !r) return r;
    if (!overwrite && path_exists_native(impl->target_native)) {
        return std::unexpected(InternalError::Conflict);
    }

    const std::uint64_t pid = current_pid();
    for (int attempt = 0; attempt < 64; ++attempt) {
        const std::uint64_t seq = g_temp_seq.fetch_add(1, std::memory_order_relaxed);
        const std::uint64_t nonce = temp_nonce(impl, seq);
        char suffix[96];
        const int sn = std::snprintf(suffix, sizeof(suffix), ".oxstream.%llu.%llx.%llu.tmp",
                                     static_cast<unsigned long long>(pid),
                                     static_cast<unsigned long long>(nonce),
                                     static_cast<unsigned long long>(seq));
        if (sn <= 0) return std::unexpected(InternalError::InvalidArgument);
        String candidate(memory, Budget::staging);
        if (!str_append(candidate, target_path) ||
            !str_append(candidate, std::string_view(suffix, static_cast<std::size_t>(sn)))) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        NativePath candidate_native(memory, Budget::staging);
        if (auto r = to_native_path(as_view(candidate), candidate_native); !r) return r;
        bool already_exists = false;
        std::FILE* f = open_exclusive_native_path(candidate_native, already_exists);
        if (f) {
            impl->temp_native = std::move(candidate_native);
            impl->file = f;
            impl->temp_created = true;
            memory_ = &memory;
            impl_ = guard.ptr;
            guard.ptr = nullptr;
            return {};
        }
        if (!already_exists) break;
    }
    return std::unexpected(InternalError::InvalidArgument);
}

auto StreamZipWriter::begin_entry(std::string_view name, Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file || impl_->finished) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::Cancelled);
    }
    if (impl_->entry_open || !valid_entry_name(name)) return std::unexpected(InternalError::InvalidArgument);
    if (impl_->total_zip_bytes > std::numeric_limits<std::uint32_t>::max() - 65536u) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::SecurityLimit);
    }

    impl_->cur_local_offset = impl_->total_zip_bytes;
    impl_->cur_name_offset = static_cast<std::uint32_t>(impl_->entry_names.size());
    impl_->cur_name_len = static_cast<std::uint32_t>(name.size());
    if (!str_append(impl_->entry_names, name)) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::BudgetExceeded);
    }

    impl_->cur_method = impl_->compression_level == 0 ? 0u : 8u;
    impl_->cur_crc = static_cast<std::uint32_t>(crc32(0L, Z_NULL, 0));
    impl_->cur_comp = 0;
    impl_->cur_uncomp = 0;

    unsigned char lfh[30]{};
    put32(lfh + 0, kSigLocal);
    put16(lfh + 4, 20u);
    put16(lfh + 6, 0x0800u);
    put16(lfh + 8, impl_->cur_method);
    put16(lfh + 26, static_cast<std::uint16_t>(name.size()));
    if (auto r = impl_->write_raw(lfh, sizeof(lfh)); !r) return r;
    if (auto r = impl_->write_raw(name.data(), name.size()); !r) return r;

    if (impl_->cur_method == 8u) {
        std::memset(&impl_->zs, 0, sizeof(impl_->zs));
        if (deflateInit2(&impl_->zs, impl_->compression_level, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
            impl_->abort_cleanup();
            return std::unexpected(InternalError::BudgetExceeded);
        }
        impl_->z_active = true;
    }
    impl_->entry_open = true;
    return {};
}

auto StreamZipWriter::write(std::string_view data, Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file || !impl_->entry_open) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::Cancelled);
    }
    if (data.empty()) return {};

    if (data.size() > impl_->max_part_bytes || impl_->cur_uncomp > impl_->max_part_bytes - data.size()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::SecurityLimit);
    }
    if (impl_->cur_uncomp + data.size() > std::numeric_limits<std::uint32_t>::max()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::SecurityLimit);
    }

    const auto* ptr = reinterpret_cast<const unsigned char*>(data.data());
    std::size_t rem = data.size();
    while (rem > 0) {
        const uInt chunk = static_cast<uInt>(std::min<std::size_t>(rem, 1u << 20));
        impl_->cur_crc = static_cast<std::uint32_t>(crc32(impl_->cur_crc, ptr, chunk));
        impl_->cur_uncomp += chunk;
        impl_->total_uncomp_bytes += chunk;

        if (impl_->cur_method == 0u) {
            if (auto r = impl_->write_raw(ptr, chunk); !r) return r;
            impl_->cur_comp += chunk;
        } else {
            impl_->zs.next_in = const_cast<Bytef*>(ptr);
            impl_->zs.avail_in = chunk;
            while (impl_->zs.avail_in > 0) {
                impl_->zs.next_out = impl_->io_buf.data();
                impl_->zs.avail_out = static_cast<uInt>(impl_->io_buf.size());
                const int zr = deflate(&impl_->zs, Z_NO_FLUSH);
                if (zr != Z_OK) {
                    impl_->abort_cleanup();
                    return std::unexpected(InternalError::MalformedArchive);
                }
                const std::size_t produced = impl_->io_buf.size() - impl_->zs.avail_out;
                if (produced > 0) {
                    if (auto r = impl_->write_raw(impl_->io_buf.data(), produced); !r) return r;
                    impl_->cur_comp += produced;
                }
            }
        }
        ptr += chunk;
        rem -= chunk;
    }
    return {};
}

auto StreamZipWriter::end_entry(Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file || !impl_->entry_open) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::Cancelled);
    }

    if (impl_->cur_method == 8u) {
        impl_->zs.next_in = nullptr;
        impl_->zs.avail_in = 0;
        int zr = Z_OK;
        while (zr != Z_STREAM_END) {
            impl_->zs.next_out = impl_->io_buf.data();
            impl_->zs.avail_out = static_cast<uInt>(impl_->io_buf.size());
            zr = deflate(&impl_->zs, Z_FINISH);
            if (zr != Z_OK && zr != Z_STREAM_END) {
                impl_->abort_cleanup();
                return std::unexpected(InternalError::MalformedArchive);
            }
            const std::size_t produced = impl_->io_buf.size() - impl_->zs.avail_out;
            if (produced > 0) {
                if (auto r = impl_->write_raw(impl_->io_buf.data(), produced); !r) return r;
                impl_->cur_comp += produced;
            }
        }
        impl_->close_zlib();
    }

    if (impl_->cur_comp > std::numeric_limits<std::uint32_t>::max()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::SecurityLimit);
    }

    unsigned char patch[12]{};
    put32(patch + 0, impl_->cur_crc);
    put32(patch + 4, static_cast<std::uint32_t>(impl_->cur_comp));
    put32(patch + 8, static_cast<std::uint32_t>(impl_->cur_uncomp));

    if (!seek64(impl_->file, impl_->cur_local_offset + 14u, SEEK_SET) ||
        std::fwrite(patch, 1, sizeof(patch), impl_->file) != sizeof(patch) ||
        !seek64(impl_->file, impl_->total_zip_bytes, SEEK_SET)) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::MalformedArchive);
    }

    ZipEntryMeta meta{};
    meta.name_offset = impl_->cur_name_offset;
    meta.name_len = impl_->cur_name_len;
    meta.crc = impl_->cur_crc;
    meta.comp_size = static_cast<std::uint32_t>(impl_->cur_comp);
    meta.uncomp_size = static_cast<std::uint32_t>(impl_->cur_uncomp);
    meta.local_offset = static_cast<std::uint32_t>(impl_->cur_local_offset);
    meta.method = impl_->cur_method;
    meta.flags = 0x0800u;
    if (!impl_->entries.push(meta)) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::BudgetExceeded);
    }

    impl_->entry_open = false;
    return {};
}

auto StreamZipWriter::finish(Cancel cancel) noexcept -> Expected<void> {
    if (auto r = seal(cancel); !r) return r;
    return commit(cancel);
}

auto StreamZipWriter::seal(Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file || impl_->finished || impl_->entry_open) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::Cancelled);
    }

    const std::uint64_t cd_offset = impl_->total_zip_bytes;
    if (cd_offset > std::numeric_limits<std::uint32_t>::max() || impl_->entries.size() > 65535u) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::SecurityLimit);
    }

    for (std::size_t i = 0; i < impl_->entries.size(); ++i) {
        if (cancel.requested()) {
            impl_->abort_cleanup();
            return std::unexpected(InternalError::Cancelled);
        }
        const auto& e = impl_->entries[i];
        unsigned char cdh[46]{};
        put32(cdh + 0, kSigCentral);
        put16(cdh + 4, 20u);
        put16(cdh + 6, 20u);
        put16(cdh + 8, e.flags);
        put16(cdh + 10, e.method);
        put32(cdh + 16, e.crc);
        put32(cdh + 20, e.comp_size);
        put32(cdh + 24, e.uncomp_size);
        put16(cdh + 28, static_cast<std::uint16_t>(e.name_len));
        put32(cdh + 42, e.local_offset);
        if (auto r = impl_->write_raw(cdh, sizeof(cdh)); !r) return r;
        const auto name = as_view(impl_->entry_names).substr(e.name_offset, e.name_len);
        if (auto r = impl_->write_raw(name.data(), name.size()); !r) return r;
    }

    const std::uint64_t cd_size = impl_->total_zip_bytes - cd_offset;
    unsigned char eocd[22]{};
    put32(eocd + 0, kSigEocd);
    put16(eocd + 8, static_cast<std::uint16_t>(impl_->entries.size()));
    put16(eocd + 10, static_cast<std::uint16_t>(impl_->entries.size()));
    put32(eocd + 12, static_cast<std::uint32_t>(cd_size));
    put32(eocd + 16, static_cast<std::uint32_t>(cd_offset));
    if (auto r = impl_->write_raw(eocd, sizeof(eocd)); !r) return r;

    if (std::fflush(impl_->file) != 0) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::MalformedArchive);
    }
    int close_result = std::fclose(impl_->file);
    impl_->file = nullptr;
#ifdef OPENXML_STREAM_PROBES
    if (probe::stream.fail_close) close_result = EOF;
    if (probe::stream.before_replace) probe::stream.before_replace(probe::stream.context);
#endif
    if (close_result != 0) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::MalformedArchive);
    }

    impl_->sealed = true;
    return {};
}

auto StreamZipWriter::commit(Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->sealed || !impl_->temp_created || impl_->finished)
        return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) {
        impl_->abort_cleanup();
        return std::unexpected(InternalError::Cancelled);
    }
    if (!rename_native_path(impl_->temp_native, impl_->target_native, impl_->overwrite)) {
        const bool conflict = !impl_->overwrite && last_rename_was_conflict();
        impl_->abort_cleanup();
        return std::unexpected(conflict ? InternalError::Conflict : InternalError::MalformedArchive);
    }
    impl_->temp_created = false;
    impl_->temp_native.clear();
    impl_->finished = true;
#ifdef OPENXML_STREAM_PROBES
    if (probe::stream.after_replace) probe::stream.after_replace(probe::stream.context);
#endif
    return {};
}

void StreamZipWriter::abort() noexcept {
    if (impl_) impl_->abort_cleanup();
}

auto StreamZipWriter::zip_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->total_zip_bytes : 0;
}

auto StreamZipWriter::uncompressed_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->total_uncomp_bytes : 0;
}

// ---------------------------------------------------------------------------
// StreamZipReader
// ---------------------------------------------------------------------------

struct StreamZipReader::Impl {
    EnvAllocator& memory;
    std::FILE* file{};
    const Impl* directory_owner{};
    std::uint64_t file_size{};
    std::uint64_t total_uncomp_read{};
    String entry_names;
    Vec<ZipEntryMeta> entries;
    Vec<std::uint32_t> name_buckets; // 1-based index into entries, 0 = empty
    Vec<unsigned char> in_buf;

    bool entry_open{};
    bool z_active{};
    bool eof_reached{};
    z_stream zs{};
    ZipEntryMeta cur{};
    std::uint64_t cur_comp_left{};
    std::uint64_t cur_uncomp_read{};
    std::uint64_t cur_uncomp_limit{};
    std::uint32_t cur_crc{};

    explicit Impl(EnvAllocator& mem) noexcept
        : memory(mem),
          entry_names(mem, Budget::decompress),
          entries(mem, Budget::decompress),
          name_buckets(mem, Budget::decompress),
          in_buf(mem, Budget::decompress) {}

    ~Impl() { close_all(); }

    static auto hash_name(std::string_view s) noexcept -> std::uint64_t {
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    void close_entry() noexcept {
        if (z_active) {
            inflateEnd(&zs);
            z_active = false;
        }
        entry_open = false;
        eof_reached = false;
    }

    void close_all() noexcept {
        close_entry();
        if (file) {
            if (!directory_owner) std::fclose(file);
            file = nullptr;
        }
    }

    auto find_entry(std::string_view name) const noexcept -> const ZipEntryMeta* {
        if (directory_owner) return directory_owner->find_entry(name);
        if (!name.empty() && name.front() == '/') name.remove_prefix(1);
        if (name_buckets.size() == 0) return nullptr;
        const auto names = as_view(entry_names);
        const std::size_t mask = name_buckets.size() - 1u;
        std::size_t slot = static_cast<std::size_t>(hash_name(name)) & mask;
        while (name_buckets[slot] != 0) {
            const auto& e = entries[name_buckets[slot] - 1u];
            if (names.substr(e.name_offset, e.name_len) == name) return &e;
            slot = (slot + 1u) & mask;
        }
        return nullptr;
    }
};

StreamZipReader::~StreamZipReader() {
    if (impl_ && memory_) {
        std::destroy_at(impl_);
        memory_->release(Budget::decompress, impl_, sizeof(Impl));
        impl_ = nullptr;
    }
}

auto StreamZipReader::open(EnvAllocator& memory, std::string_view path, std::uint64_t max_zip_bytes,
                           Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (path.empty() || impl_) return std::unexpected(InternalError::InvalidArgument);

    auto raw = memory.allocate(Budget::decompress, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    auto* impl = new (*raw) Impl(memory);
    struct ImplGuard {
        EnvAllocator& mem;
        Impl* ptr;
        ~ImplGuard() {
            if (!ptr) return;
            std::destroy_at(ptr);
            mem.release(Budget::decompress, ptr, sizeof(Impl));
        }
    } guard{memory, impl};

    if (!vec_resize(impl->in_buf, kIoBufBytes)) return std::unexpected(InternalError::BudgetExceeded);

#ifdef _WIN32
    impl->file = open_file_utf8(memory, path, L"rb");
#else
    impl->file = open_file_utf8(memory, path, "rb");
#endif
    if (!impl->file) return std::unexpected(InternalError::InvalidArgument);
#ifdef OPENXML_STREAM_PROBES
    ++probe::stream.opens;
#endif

    if (!seek64(impl->file, 0, SEEK_END)) return std::unexpected(InternalError::MalformedArchive);
    const std::int64_t sz = tell64(impl->file);
    if (sz < 0) return std::unexpected(InternalError::MalformedArchive);
    impl->file_size = static_cast<std::uint64_t>(sz);

    const std::uint64_t zip_cap = max_zip_bytes ? max_zip_bytes : kDefaultMaxZipBytes;
    if (impl->file_size > zip_cap) return std::unexpected(InternalError::SecurityLimit);
    if (impl->file_size < 22u) return std::unexpected(InternalError::MalformedArchive);

    const std::size_t tail_len = static_cast<std::size_t>(std::min<std::uint64_t>(impl->file_size, 65557u));
    Vec<unsigned char> tail(memory, Budget::decompress);
    if (!vec_resize(tail, tail_len)) return std::unexpected(InternalError::BudgetExceeded);
    if (!seek64(impl->file, impl->file_size - tail_len, SEEK_SET) ||
        std::fread(tail.data(), 1, tail_len, impl->file) != tail_len) {
        return std::unexpected(InternalError::MalformedArchive);
    }

    std::size_t eocd_pos = tail_len;
    for (std::size_t i = tail_len - 22u + 1u; i-- > 0;) {
        if (get32(tail.data() + i) == kSigEocd) {
            const std::uint16_t comment_len = get16(tail.data() + i + 20u);
            if (i + 22u + comment_len == tail_len) {
                eocd_pos = i;
                break;
            }
        }
    }
    if (eocd_pos == tail_len) return std::unexpected(InternalError::MalformedArchive);

    const std::uint16_t entry_count = get16(tail.data() + eocd_pos + 10u);
    const std::uint32_t cd_size = get32(tail.data() + eocd_pos + 12u);
    const std::uint32_t cd_offset = get32(tail.data() + eocd_pos + 16u);
    if (static_cast<std::uint64_t>(cd_offset) + cd_size > impl->file_size || cd_size > (32u << 20)) {
        return std::unexpected(InternalError::MalformedArchive);
    }

    Vec<unsigned char> cd(memory, Budget::decompress);
    if (!vec_resize(cd, cd_size)) return std::unexpected(InternalError::BudgetExceeded);
    if (!seek64(impl->file, cd_offset, SEEK_SET) ||
        (cd_size > 0 && std::fread(cd.data(), 1, cd_size, impl->file) != cd_size)) {
        return std::unexpected(InternalError::MalformedArchive);
    }

    if (entry_count > 0) {
        if (!impl->entries.reserve(entry_count)) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t fixed = static_cast<std::size_t>(entry_count) * 46u;
        const std::size_t cd_rem = cd_size > fixed ? cd_size - fixed : 0u;
        const std::size_t name_est = std::min<std::size_t>(cd_rem, static_cast<std::size_t>(entry_count) * 64u);
        if (name_est > 0 && !impl->entry_names.reserve(name_est)) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    std::size_t pos = 0;
    for (std::uint16_t idx = 0; idx < entry_count; ++idx) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (pos + 46u > cd_size || get32(cd.data() + pos) != kSigCentral) {
            return std::unexpected(InternalError::MalformedArchive);
        }
        const std::uint16_t flags = get16(cd.data() + pos + 8u);
        const std::uint16_t method = get16(cd.data() + pos + 10u);
        const std::uint32_t crc = get32(cd.data() + pos + 16u);
        const std::uint32_t comp_size = get32(cd.data() + pos + 20u);
        const std::uint32_t uncomp_size = get32(cd.data() + pos + 24u);
        const std::uint16_t name_len = get16(cd.data() + pos + 28u);
        const std::uint16_t extra_len = get16(cd.data() + pos + 30u);
        const std::uint16_t comment_len = get16(cd.data() + pos + 32u);
        const std::uint32_t local_offset = get32(cd.data() + pos + 42u);
        if (pos + 46u + name_len + extra_len + comment_len > cd_size) {
            return std::unexpected(InternalError::MalformedArchive);
        }
        if ((flags & 1u) != 0) return std::unexpected(InternalError::Encrypted);
        if (method != 0u && method != 8u) return std::unexpected(InternalError::MalformedArchive);

        const std::string_view name(reinterpret_cast<const char*>(cd.data() + pos + 46u), name_len);
        if (!valid_entry_name(name)) return std::unexpected(InternalError::MalformedArchive);

        ZipEntryMeta meta{};
        meta.name_offset = static_cast<std::uint32_t>(impl->entry_names.size());
        meta.name_len = name_len;
        meta.crc = crc;
        meta.comp_size = comp_size;
        meta.uncomp_size = uncomp_size;
        meta.local_offset = local_offset;
        meta.method = method;
        meta.flags = flags;
        if (!str_append(impl->entry_names, name) || !impl->entries.push(meta)) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        pos += 46u + name_len + extra_len + comment_len;
    }

    if (impl->entries.size() > 0) {
        const std::size_t bcap = std::bit_ceil(std::max<std::size_t>(16u, impl->entries.size() * 2u));
        if (!vec_resize(impl->name_buckets, bcap)) return std::unexpected(InternalError::BudgetExceeded);
        std::memset(impl->name_buckets.data(), 0, bcap * sizeof(std::uint32_t));
        const std::size_t mask = bcap - 1u;
        const auto names = as_view(impl->entry_names);
        for (std::size_t i = 0; i < impl->entries.size(); ++i) {
            const auto& e = impl->entries[i];
            const auto ename = names.substr(e.name_offset, e.name_len);
            std::size_t slot = static_cast<std::size_t>(Impl::hash_name(ename)) & mask;
            bool dup = false;
            while (impl->name_buckets[slot] != 0) {
                const auto& existing = impl->entries[impl->name_buckets[slot] - 1u];
                if (names.substr(existing.name_offset, existing.name_len) == ename) {
                    dup = true;
                    break;
                }
                slot = (slot + 1u) & mask;
            }
            if (!dup) impl->name_buckets[slot] = static_cast<std::uint32_t>(i + 1u);
        }
    }

    memory_ = &memory;
    impl_ = guard.ptr;
    guard.ptr = nullptr;
    return {};
}

auto StreamZipReader::has_entry(std::string_view name) const noexcept -> bool {
    return impl_ && impl_->find_entry(name) != nullptr;
}

auto StreamZipReader::entry_declared_bytes(std::string_view name, std::uint64_t& out) const noexcept -> bool {
    out = 0;
    if (!impl_) return false;
    const auto* e = impl_->find_entry(name);
    if (!e) return false;
    out = e->uncomp_size;
    return true;
}

auto StreamZipReader::with_related_cursor(void* context,
        Expected<void> (*read)(void*, StreamZipReader&) noexcept) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file || !read || impl_->directory_owner)
        return std::unexpected(InternalError::InvalidArgument);
#ifdef OPENXML_STREAM_PROBES
    if (probe::stream.before_related_entry) probe::stream.before_related_entry(probe::stream.context);
#endif
    const auto offset = tell64(impl_->file);
    if (offset < 0) return std::unexpected(InternalError::MalformedArchive);
    // Keep the outer inflater and any buffered input exactly where they were.
    Impl child(impl_->memory);
    if (!vec_resize(child.in_buf, kIoBufBytes)) return std::unexpected(InternalError::BudgetExceeded);
    child.directory_owner = impl_;
    child.file = impl_->file;
    child.file_size = impl_->file_size;
    StreamZipReader cursor;
    cursor.impl_ = &child; // No allocator ownership. child closes its own inflater.
    auto result = read(context, cursor);
    cursor.impl_ = nullptr;
    impl_->total_uncomp_read += child.total_uncomp_read;
    if (!seek64(impl_->file, static_cast<std::uint64_t>(offset), SEEK_SET))
        return std::unexpected(InternalError::MalformedArchive);
    return result;
}

auto StreamZipReader::open_entry(std::string_view name, std::uint64_t max_uncompressed_bytes,
                                 Cancel cancel) noexcept -> Expected<void> {
    if (!impl_ || !impl_->file) return std::unexpected(InternalError::InvalidArgument);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    impl_->close_entry();

    const auto* e = impl_->find_entry(name);
    if (!e) return std::unexpected(InternalError::MalformedArchive);

    const std::uint64_t part_cap = max_uncompressed_bytes ? max_uncompressed_bytes : kDefaultMaxPartBytes;
    if (e->uncomp_size > part_cap) return std::unexpected(InternalError::SecurityLimit);
    if (static_cast<std::uint64_t>(e->local_offset) + 30u > impl_->file_size) {
        return std::unexpected(InternalError::MalformedArchive);
    }

    unsigned char lfh[30]{};
    if (!seek64(impl_->file, e->local_offset, SEEK_SET) ||
        std::fread(lfh, 1, sizeof(lfh), impl_->file) != sizeof(lfh) ||
        get32(lfh) != kSigLocal) {
        return std::unexpected(InternalError::MalformedArchive);
    }
    const std::uint16_t lfh_name_len = get16(lfh + 26u);
    const std::uint16_t lfh_extra_len = get16(lfh + 28u);
    const std::uint64_t data_offset = static_cast<std::uint64_t>(e->local_offset) + 30u + lfh_name_len + lfh_extra_len;
    if (data_offset + e->comp_size > impl_->file_size || !seek64(impl_->file, data_offset, SEEK_SET)) {
        return std::unexpected(InternalError::MalformedArchive);
    }

    impl_->cur = *e;
    impl_->cur_comp_left = e->comp_size;
    impl_->cur_uncomp_read = 0;
    impl_->cur_uncomp_limit = part_cap;
    impl_->cur_crc = static_cast<std::uint32_t>(crc32(0L, Z_NULL, 0));
    impl_->eof_reached = false;

    if (e->method == 8u) {
        std::memset(&impl_->zs, 0, sizeof(impl_->zs));
        if (inflateInit2(&impl_->zs, -MAX_WBITS) != Z_OK) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        impl_->z_active = true;
    }
    impl_->entry_open = true;
    return {};
}

auto StreamZipReader::read_chunk(char* out, std::size_t capacity, std::size_t& out_len,
                                 Cancel cancel) noexcept -> Expected<bool> {
    out_len = 0;
    if (!impl_ || !impl_->file || !impl_->entry_open || !out || !capacity) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (impl_->eof_reached) return false;

    if (impl_->cur.method == 0u) {
        if (impl_->cur_comp_left == 0) {
            if (impl_->cur_crc != impl_->cur.crc) return std::unexpected(InternalError::MalformedArchive);
            impl_->eof_reached = true;
            return false;
        }
        const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(capacity, impl_->cur_comp_left));
        if (want > impl_->cur_uncomp_limit - impl_->cur_uncomp_read) {
            return std::unexpected(InternalError::SecurityLimit);
        }
        const std::size_t got = std::fread(out, 1, want, impl_->file);
        if (got != want) return std::unexpected(InternalError::MalformedArchive);
        impl_->cur_comp_left -= got;
        impl_->cur_uncomp_read += got;
        impl_->total_uncomp_read += got;
        impl_->cur_crc = static_cast<std::uint32_t>(
            crc32(impl_->cur_crc, reinterpret_cast<const Bytef*>(out), static_cast<uInt>(got)));
        out_len = got;
        return true;
    }

    impl_->zs.next_out = reinterpret_cast<Bytef*>(out);
    impl_->zs.avail_out = static_cast<uInt>(std::min<std::size_t>(capacity, 1u << 20));
    const uInt initial_out = impl_->zs.avail_out;

    while (impl_->zs.avail_out == initial_out) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (impl_->zs.avail_in == 0) {
            if (impl_->cur_comp_left == 0) {
                return std::unexpected(InternalError::MalformedArchive);
            }
            const std::size_t to_read = static_cast<std::size_t>(
                std::min<std::uint64_t>(impl_->in_buf.size(), impl_->cur_comp_left));
            const std::size_t got = std::fread(impl_->in_buf.data(), 1, to_read, impl_->file);
            if (got != to_read) return std::unexpected(InternalError::MalformedArchive);
            impl_->cur_comp_left -= got;
            impl_->zs.next_in = impl_->in_buf.data();
            impl_->zs.avail_in = static_cast<uInt>(got);
        }

        const int zr = inflate(&impl_->zs, Z_NO_FLUSH);
        if (zr != Z_OK && zr != Z_STREAM_END) {
            return std::unexpected(InternalError::MalformedArchive);
        }
        const std::size_t produced = initial_out - impl_->zs.avail_out;
        if (produced > 0) {
            if (produced > impl_->cur_uncomp_limit - impl_->cur_uncomp_read) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            impl_->cur_uncomp_read += produced;
            impl_->total_uncomp_read += produced;
            impl_->cur_crc = static_cast<std::uint32_t>(
                crc32(impl_->cur_crc, reinterpret_cast<const Bytef*>(out), static_cast<uInt>(produced)));
            out_len = produced;
        }
        if (zr == Z_STREAM_END) {
            if (impl_->cur_crc != impl_->cur.crc) {
                return std::unexpected(InternalError::MalformedArchive);
            }
            impl_->eof_reached = true;
            return out_len > 0;
        }
    }
    return true;
}

auto StreamZipReader::read_small_entry(std::string_view name, std::uint64_t max_bytes, String& out,
                                       Cancel cancel) noexcept -> Expected<void> {
    out.clear();
    if (auto r = open_entry(name, max_bytes, cancel); !r) return r;
    char buf[8192];
    for (;;) {
        std::size_t got = 0;
        auto more = read_chunk(buf, sizeof(buf), got, cancel);
        if (!more) {
            close_entry();
            return std::unexpected(more.error());
        }
        if (got > 0) {
            if (!str_append(out, std::string_view(buf, got))) {
                close_entry();
                return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        if (!*more) break;
    }
    close_entry();
    return {};
}

void StreamZipReader::close_entry() noexcept {
    if (impl_) impl_->close_entry();
}

void StreamZipReader::close() noexcept {
    if (impl_) impl_->close_all();
}

auto StreamZipReader::zip_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->file_size : 0;
}

auto StreamZipReader::uncompressed_bytes() const noexcept -> std::uint64_t {
    return impl_ ? impl_->total_uncomp_read : 0;
}

auto StreamZipReader::current_entry_declared_bytes() const noexcept -> std::uint64_t {
    return impl_ && impl_->entry_open ? impl_->cur.uncomp_size : 0;
}

auto StreamZipReader::current_entry_inflated_bytes() const noexcept -> std::uint64_t {
    return impl_ && impl_->entry_open ? impl_->cur_uncomp_read : 0;
}

} // namespace ox::opc
