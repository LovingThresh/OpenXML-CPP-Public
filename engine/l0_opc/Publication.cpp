#include "ox/Package.hpp"
#include "openxml/internal/Sha256.hpp"

#include <cstdio>
#include <cwchar>
#if !defined(_WIN32) && !defined(__wasm__)
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ox::opc {
namespace {
using Text = std::string_view;
using openxml::internal::Sha256Hasher;
Sha256Hex hex(Sha256Hasher& h) noexcept {
    constexpr char digits[] = "0123456789abcdef";
    Sha256Hex out{};
    unsigned i = 0;
    for (auto word : h.Finalize())
        for (int shift = 28; shift >= 0; shift -= 4) out[i++] = digits[(word >> shift) & 15];
    return out;
}

#if !defined(__wasm__)
std::atomic_ulong sequence{};
enum class Read { Missing, Complete, Error };
#ifdef _WIN32
using Path = std::array<wchar_t, 32768>;
bool native(Text s, Path& path) noexcept {
    return !s.empty() && s.size() <= INT_MAX && s.find('\0') == Text::npos &&
           MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()),
                               path.data(), static_cast<int>(path.size()-1)) > 0;
}
struct File {
    HANDLE fd{INVALID_HANDLE_VALUE};
    ~File() { if (fd != INVALID_HANDLE_VALUE) CloseHandle(fd); }
};
struct Lock {
    HANDLE handle{};
    bool owned{};
    ~Lock() {
        if (owned) ReleaseMutex(handle);
        if (handle) CloseHandle(handle);
    }
    bool acquire(const wchar_t* directory) noexcept {
        File dir{CreateFileW(directory, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr)};
        BY_HANDLE_FILE_INFORMATION id{};
        if (dir.fd == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(dir.fd, &id)) return false;
        wchar_t key[120];
        std::swprintf(key, std::size(key), L"Global\\OpenXML.PackageCommit.%lu.%lu.%lu",
                      id.dwVolumeSerialNumber, id.nFileIndexHigh, id.nFileIndexLow);
        handle = CreateMutexW(nullptr, FALSE, key);
        if (!handle) return false;
        auto status = WaitForSingleObject(handle, 250);
        owned = status == WAIT_OBJECT_0 || status == WAIT_ABANDONED;
        return owned;
    }
};
struct Temporary {
    Path name{};
    bool created{};
    ~Temporary() { if (created) DeleteFileW(name.data()); }
};
#else
using Path = std::array<char, 4096>;
bool native(Text s, Path& path) noexcept {
    if (s.empty() || s.size() >= path.size() || s.find('\0') != Text::npos) return false;
    std::memcpy(path.data(), s.data(), s.size());
    return true;
}
struct File {
    int fd{-1};
    ~File() { if (fd >= 0) ::close(fd); }
};
struct Temporary {
    Path name{};
    bool created{};
    ~Temporary() { if (created) ::unlink(name.data()); }
};
#endif

Read fingerprint(const Path& name, Sha256Hex& result, bool hash = true) noexcept {
    Sha256Hasher h;
    std::byte buffer[16384];
#ifdef _WIN32
    File file{CreateFileW(name.data(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    if (file.fd == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND ? Read::Missing : Read::Error;
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file.fd, &info) ||
        info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) return Read::Error;
    if (!hash) return Read::Complete;
    for (;;) {
        DWORD n{};
        if (!ReadFile(file.fd, buffer, sizeof(buffer), &n, nullptr)) return Read::Error;
        if (!n) break;
        h.Update(buffer, n);
    }
#else
    File file{::open(name.data(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK)};
    if (file.fd < 0) return errno == ENOENT ? Read::Missing : Read::Error;
    struct stat st{};
    if (::fstat(file.fd, &st) || !S_ISREG(st.st_mode)) return Read::Error;
    if (!hash) return Read::Complete;
    for (;;) {
        auto n = ::read(file.fd, buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return Read::Error;
        if (!n) break;
        h.Update(buffer, static_cast<std::size_t>(n));
    }
#endif
    result = hex(h);
    return Read::Complete;
}

bool matches(Read state, const Sha256Hex& actual, Text expected) noexcept {
    if (expected.empty()) return state == Read::Missing;
    return state == Read::Complete && Text(actual.data(), actual.size()) == expected;
}
#endif
} // namespace

auto digest(Bytes bytes) noexcept -> Sha256Hex {
    Sha256Hasher h;
    h.Update(bytes);
    return hex(h);
}

auto ZipPlan::digest(Cancel cancel) const noexcept -> Expected<Sha256Hex> {
    Sha256Hasher hasher;
    auto add = [](void* ctx, Bytes bytes) noexcept {
        static_cast<Sha256Hasher*>(ctx)->Update(bytes);
        return true;
    };
    if (auto r = emit(&hasher, add, cancel); !r) return std::unexpected(r.error());
    return hex(hasher);
}

#if defined(__wasm__)
auto write_file(Text, bool, const ZipPlan&, const Sha256Hex&, Cancel) noexcept -> FileOutcome { return FileOutcome::Unsupported; }
auto write_file(Text, bool, const ZipPlan&, Sha256Hex&, Cancel) noexcept -> FileOutcome { return FileOutcome::Unsupported; }
auto reconcile_file(Text, Text, const Sha256Hex&) noexcept -> FileOutcome { return FileOutcome::Unsupported; }
auto replace_file(Text, Text, Bytes, const Sha256Hex&) noexcept -> FileOutcome { return FileOutcome::Unsupported; }
auto write_file(Text, bool, Bytes, const Sha256Hex&) noexcept -> FileOutcome { return FileOutcome::Unsupported; }
#else
// Never retry a possibly completed replacement. A third version or a
// failed read is inconclusive and must not authorize another write.
auto reconcile_file(Text path, Text expected, const Sha256Hex& wanted) noexcept -> FileOutcome {
    Path name{};
    if (!native(path, name)) return FileOutcome::Uncertain;
    Sha256Hex actual{};
    auto state = fingerprint(name, actual);
    if (state == Read::Complete && actual == wanted) return FileOutcome::Published;
    return matches(state, actual, expected) ? FileOutcome::Failed : FileOutcome::Uncertain;
}

namespace {
struct FileSink {
    File& file;
    Cancel cancel;
    Sha256Hasher* hasher{};
    std::byte buffer[65536];
    std::size_t used{};

    bool send(Bytes data) noexcept {
        while (!data.empty()) {
            if (cancel.requested()) return false;
            const auto chunk = std::min<std::size_t>(data.size(), 1u << 20);
#ifdef _WIN32
            DWORD n{};
            if (!WriteFile(file.fd, data.data(), static_cast<DWORD>(chunk), &n, nullptr) || !n) return false;
#else
            auto n = ::write(file.fd, data.data(), chunk);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
#endif
            data = data.subspan(static_cast<std::size_t>(n));
        }
        return true;
    }
    bool flush() noexcept {
        return send({buffer, std::exchange(used, 0)});
    }
    static bool append(void* ctx, Bytes data) noexcept {
        auto& sink = *static_cast<FileSink*>(ctx);
        if (sink.hasher && !data.empty()) sink.hasher->Update(data);
        if (data.size() > sizeof(buffer) - sink.used && !sink.flush()) return false;
        if (data.size() >= sizeof(buffer)) return sink.send(data);
        std::memcpy(sink.buffer + sink.used, data.data(), data.size());
        sink.used += data.size();
        return true;
    }
    bool write(Bytes data, const ZipPlan* plan) noexcept {
        if (!plan) return send(data);
        return plan->emit(this, append, cancel) && flush();
    }
};

auto commit_file(Text path, Text expected, bool allow_overwrite, Bytes content, const Sha256Hex& wanted,
                 const ZipPlan* plan = nullptr, Cancel cancel = {}, Sha256Hex* out_digest = nullptr) noexcept -> FileOutcome {
    using enum FileOutcome;
    Path target{}, directory{};
    Temporary temp;
    if (!native(path, target)) return Failed;
#ifdef _WIN32
    auto pos = path.find_last_of("/\\");
    if (pos == Text::npos && path.find(':') != Text::npos) return Failed;
#else
    auto pos = path.rfind('/');
#endif
    auto folder = pos == Text::npos ? Text(".") : path.substr(0, pos+1);
    auto leaf = pos == Text::npos ? path : path.substr(pos+1);
    if (leaf.empty() || leaf == "." || leaf == ".." || !native(folder, directory)) return Failed;
    auto precondition = [&] {
        Sha256Hex actual{};
        if (cancel.requested()) return Failed;
        auto state = fingerprint(target, actual, !allow_overwrite && !expected.empty());
        if (state == Read::Error) return Failed;
        if (allow_overwrite) return Published;
        return matches(state, actual, expected) ? Published : Conflict;
    };
    if (!allow_overwrite) {
        if (auto check = precondition(); check != Published) return check;
    }
    Sha256Hex computed_wanted = wanted;
    Sha256Hasher stream_hasher;
    const bool compute_digest = (plan != nullptr && out_digest != nullptr);
#ifdef _WIN32
    if (leaf.find(':') != Text::npos || std::wcslen(directory.data()) + 64 >= temp.name.size()) return Failed;
    {
        File file;
        for (int i = 0; i < 16; ++i) {
            wchar_t suffix[64];
            std::swprintf(suffix, std::size(suffix), L".openxml-%lu-%lu.tmp", GetCurrentProcessId(), ++sequence);
            const auto* filename = target.data() + (pos == Text::npos ? 0 : std::wcslen(directory.data()));
            if (::_wcsicmp(filename, suffix) == 0) continue;
            std::swprintf(temp.name.data(), temp.name.size(), L"%ls%ls%ls", directory.data(),
                          pos == Text::npos ? L"\\" : L"", suffix);
            file.fd = CreateFileW(temp.name.data(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file.fd != INVALID_HANDLE_VALUE) break;
            if (GetLastError() != ERROR_FILE_EXISTS) return Failed;
        }
        if (file.fd == INVALID_HANDLE_VALUE) return Failed;
        temp.created = true;
        FileSink sink{file, cancel, compute_digest ? &stream_hasher : nullptr};
        if (!sink.write(content, plan)) return Failed;
        if (compute_digest) {
            computed_wanted = hex(stream_hasher);
            *out_digest = computed_wanted;
        }
        if (!FlushFileBuffers(file.fd)) return Failed;
    }
    Lock lock;
    if (!lock.acquire(directory.data())) return Failed;
    const DWORD move_flags = MOVEFILE_WRITE_THROUGH |
                             ((allow_overwrite || !expected.empty()) ? MOVEFILE_REPLACE_EXISTING : 0);
    for (unsigned attempt = 0;; ++attempt) {
        if (auto check = precondition(); check != Published) return check;
        if (MoveFileExW(temp.name.data(), target.data(), move_flags)) {
            temp.created = false;
            return Published;
        }
        auto code = GetLastError();
        if (!allow_overwrite && (code == ERROR_FILE_EXISTS || code == ERROR_ALREADY_EXISTS)) return Conflict;
        if (code != ERROR_SHARING_VIOLATION && code != ERROR_LOCK_VIOLATION && code != ERROR_ACCESS_DENIED)
            return allow_overwrite ? Failed : reconcile_file(path, expected, computed_wanted);
        if (attempt == 4) return Failed;
        Sleep(10u << attempt);
    }
#else
    {
        File file;
        for (int i = 0; i < 16; ++i) {
            char suffix[64];
            std::snprintf(suffix, sizeof(suffix), ".openxml-%ld-%lu.tmp", static_cast<long>(::getpid()), ++sequence);
            if (leaf == suffix) continue;
            auto len = std::snprintf(temp.name.data(), temp.name.size(), "%s%s%s",
                                     directory.data(), pos == Text::npos ? "/" : "", suffix);
            if (len < 0 || static_cast<std::size_t>(len) >= temp.name.size()) return Failed;
            file.fd = ::open(temp.name.data(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
            if (file.fd >= 0) break;
            if (errno != EEXIST) return Failed;
        }
        if (file.fd < 0) return Failed;
        temp.created = true;
        FileSink sink{file, cancel, compute_digest ? &stream_hasher : nullptr};
        if (!sink.write(content, plan)) return Failed;
        if (compute_digest) {
            computed_wanted = hex(stream_hasher);
            *out_digest = computed_wanted;
        }
        if (::fsync(file.fd) || ::close(std::exchange(file.fd, -1))) return Failed;
    }
    File lock{::open(directory.data(), O_RDONLY | O_DIRECTORY | O_CLOEXEC)};
    if (lock.fd < 0) return Failed;
    for (unsigned i = 0; ::flock(lock.fd, LOCK_EX | LOCK_NB); ++i) {
        if ((errno != EWOULDBLOCK && errno != EINTR) || i == 25) return Failed;
        ::usleep(10000);
    }
    if (auto check = precondition(); check != Published) return check;
    if (!allow_overwrite && expected.empty()) {
        if (!::link(temp.name.data(), target.data())) return Published;
        if (errno == EEXIST) return Conflict;
    } else if (!::rename(temp.name.data(), target.data())) {
        temp.created = false;
        return Published;
    }
    return allow_overwrite ? Failed : reconcile_file(path, expected, computed_wanted);
#endif
}
} // namespace

auto replace_file(Text path, Text expected, Bytes content, const Sha256Hex& wanted) noexcept -> FileOutcome {
    return commit_file(path, expected, false, content, wanted);
}

auto write_file(Text path, bool overwrite, const ZipPlan& plan, const Sha256Hex& wanted, Cancel cancel) noexcept -> FileOutcome {
    return commit_file(path, Text{}, overwrite, {}, wanted, &plan, cancel);
}

auto write_file(Text path, bool overwrite, const ZipPlan& plan, Sha256Hex& out_digest, Cancel cancel) noexcept -> FileOutcome {
    return commit_file(path, Text{}, overwrite, {}, {}, &plan, cancel, &out_digest);
}

auto write_file(Text path, bool overwrite, Bytes content, const Sha256Hex& wanted) noexcept -> FileOutcome {
    return commit_file(path, Text{}, overwrite, content, wanted);
}
#endif
} // namespace ox::opc
