/**
 * @file PackageResources.cpp
 * @brief Binary media resource registration with content-addressed deduplication.
 */

#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include "tx/PackageRoot.hpp"

#include <charconv>
#include <cstring>
#if !defined(__wasm__)
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#endif

namespace ox {
namespace {

constexpr std::size_t kMaxImageBytes = 64u << 20;

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

bool contains_ascii(Text haystack, Text needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        if (eq_ascii(haystack.substr(i, needle.size()), needle)) return true;
    }
    return false;
}

Text strip_leading_ws(Text s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
        s.remove_prefix(1);
    return s;
}

struct ImageFormat {
    Text mime;
    Text ext;
};

bool sniff_image_format(Bytes bytes, ImageFormat& out) noexcept {
    if (bytes.size() < 4) return false;
    const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
    const std::size_t n = bytes.size();
    // PNG: 89 50 4E 47 0D 0A 1A 0A
    if (n >= 8 && p[0] == 0x89 && p[1] == 0x50 && p[2] == 0x4E && p[3] == 0x47 &&
        p[4] == 0x0D && p[5] == 0x0A && p[6] == 0x1A && p[7] == 0x0A) {
        out = {"image/png", "png"};
        return true;
    }
    // JPEG: FF D8 FF
    if (n >= 3 && p[0] == 0xFF && p[1] == 0xD8 && p[2] == 0xFF) {
        out = {"image/jpeg", "jpeg"};
        return true;
    }
    // GIF: GIF87a / GIF89a
    if (n >= 6 && p[0] == 'G' && p[1] == 'I' && p[2] == 'F' && p[3] == '8' &&
        (p[4] == '7' || p[4] == '9') && p[5] == 'a') {
        out = {"image/gif", "gif"};
        return true;
    }
    // BMP: BM
    if (n >= 2 && p[0] == 'B' && p[1] == 'M') {
        out = {"image/bmp", "bmp"};
        return true;
    }
    // WEBP: RIFF....WEBP
    if (n >= 12 && std::memcmp(p, "RIFF", 4) == 0 && std::memcmp(p + 8, "WEBP", 4) == 0) {
        out = {"image/webp", "webp"};
        return true;
    }
    // TIFF: II*\0 or MM\0*
    if (n >= 4 && ((p[0] == 'I' && p[1] == 'I' && p[2] == 0x2A && p[3] == 0x00) ||
                   (p[0] == 'M' && p[1] == 'M' && p[2] == 0x00 && p[3] == 0x2A))) {
        out = {"image/tiff", "tiff"};
        return true;
    }
    // EMF: record type 1 at offset 0, signature " EMF" (0x464D4520) at offset 40
    if (n >= 44 && p[0] == 0x01 && p[1] == 0x00 && p[2] == 0x00 && p[3] == 0x00 &&
        p[40] == ' ' && p[41] == 'E' && p[42] == 'M' && p[43] == 'F') {
        out = {"image/x-emf", "emf"};
        return true;
    }
    // SVG: XML or <svg
    Text text{reinterpret_cast<const char*>(p), std::min<std::size_t>(n, 512)};
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.remove_prefix(3);
    }
    text = strip_leading_ws(text);
    if ((text.starts_with("<?xml") || text.starts_with("<svg") || text.starts_with("<!DOCTYPE")) &&
        contains_ascii(text, "<svg")) {
        out = {"image/svg+xml", "svg"};
        return true;
    }
    return false;
}

bool valid_image_name(Text name) noexcept {
    if (name.empty() || name.size() > 128) return false;
    if (name == "." || name == "..") return false;
    for (char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!ok) return false;
    }
    if (name.find("..") != Text::npos) return false;
    return true;
}

Text detect_media_dir(const PackageRoot& root) noexcept {
    for (std::size_t i = 0; i < root.items.size(); ++i) {
        const Text key = root.items[i].key.text();
        if (eq_ascii(key, "xl/workbook.xml")) return "xl/media/";
        if (eq_ascii(key, "ppt/presentation.xml")) return "ppt/media/";
        if (eq_ascii(key, "word/document.xml")) return "word/media/";
    }
    return "word/media/";
}

} // namespace

auto read_binary_file(Environment& env, Text path, Cancel token, std::size_t limit) noexcept -> Expected<Blob> {
#if defined(__wasm__)
    (void)env;
    (void)path;
    (void)limit;
    (void)token;
    return std::unexpected(InternalError::InvalidArgument);
#elif defined(_WIN32)
    if (path.empty() || path.size() > INT_MAX || path.find('\0') != Text::npos)
        return std::unexpected(InternalError::InvalidArgument);
    std::array<wchar_t, 32768> wide{};
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()),
                            wide.data(), static_cast<int>(wide.size() - 1)) <= 0)
        return std::unexpected(InternalError::InvalidArgument);
    HANDLE fd = CreateFileW(wide.data(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (fd == INVALID_HANDLE_VALUE) return std::unexpected(InternalError::InvalidArgument);
    struct Guard {
        HANDLE h;
        ~Guard() { CloseHandle(h); }
    } guard{fd};
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(fd, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return std::unexpected(InternalError::InvalidArgument);
    const uint64_t total = (uint64_t(info.nFileSizeHigh) << 32) | uint64_t(info.nFileSizeLow);
    if (total == 0 || total > limit)
        return std::unexpected(InternalError::InvalidArgument);
    return env.blobs.assemble(static_cast<std::size_t>(total), [&](std::byte* dst) -> Expected<void> {
        std::size_t done = 0;
        while (done < total) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const DWORD want = static_cast<DWORD>(std::min<uint64_t>(total - done, 1u << 20));
            DWORD got = 0;
            if (!ReadFile(fd, dst + done, want, &got, nullptr) || got == 0)
                return std::unexpected(InternalError::InvalidArgument);
            done += got;
        }
        return {};
    });
#else
    if (path.empty() || path.size() >= 4096 || path.find('\0') != Text::npos)
        return std::unexpected(InternalError::InvalidArgument);
    std::array<char, 4096> zpath{};
    std::memcpy(zpath.data(), path.data(), path.size());
    int fd = ::open(zpath.data(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return std::unexpected(InternalError::InvalidArgument);
    struct Guard {
        int h;
        ~Guard() { ::close(h); }
    } guard{fd};
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
        static_cast<uint64_t>(st.st_size) > limit)
        return std::unexpected(InternalError::InvalidArgument);
    const std::size_t total = static_cast<std::size_t>(st.st_size);
    return env.blobs.assemble(total, [&](std::byte* dst) -> Expected<void> {
        std::size_t done = 0;
        while (done < total) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const auto got = ::read(fd, dst + done, std::min<std::size_t>(total - done, 1u << 20));
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) return std::unexpected(InternalError::InvalidArgument);
            done += static_cast<std::size_t>(got);
        }
        return {};
    });
#endif
}

namespace {
bool ext_matches_mime(Text ext, Text mime) noexcept {
    if (eq_ascii(mime, "image/png")) return eq_ascii(ext, "png");
    if (eq_ascii(mime, "image/jpeg")) return eq_ascii(ext, "jpg") || eq_ascii(ext, "jpeg");
    if (eq_ascii(mime, "image/gif")) return eq_ascii(ext, "gif");
    if (eq_ascii(mime, "image/bmp")) return eq_ascii(ext, "bmp");
    if (eq_ascii(mime, "image/webp")) return eq_ascii(ext, "webp");
    if (eq_ascii(mime, "image/tiff")) return eq_ascii(ext, "tif") || eq_ascii(ext, "tiff");
    if (eq_ascii(mime, "image/x-emf")) return eq_ascii(ext, "emf");
    if (eq_ascii(mime, "image/svg+xml")) return eq_ascii(ext, "svg");
    return false;
}

auto check_content_type_default(const PackageRoot& root, Environment& env, Text ext, Text content_type,
                                bool& already_present, Cancel token) noexcept -> Expected<void> {
    already_present = false;
    auto ct_idx = root.find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = root.items[*ct_idx].materialize(env.blobs, token);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ct_blob->text(), {.cancel = token}); !r)
        return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && ev->local() == "Default") {
            const Text e = ev->attr("Extension");
            if (eq_ascii(e, ext)) {
                const Text ct = ev->attr("ContentType");
                if (!eq_ascii(ct, content_type)) return std::unexpected(InternalError::InvalidArgument);
                already_present = true;
                return {};
            }
        }
    }
    return {};
}

auto ensure_content_type_default(PackageRoot& root, Environment& env, Text ext, Text content_type,
                                 Cancel token) noexcept -> Expected<void> {
    bool present = false;
    if (auto r = check_content_type_default(root, env, ext, content_type, present, token); !r) return r;
    if (present) return {};
    auto ct_idx = root.find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = root.items[*ct_idx].materialize(env.blobs, token);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    Text xml = ct_blob->text();

    const auto close_pos = xml.rfind("</Types>");
    if (close_pos == Text::npos) return std::unexpected(InternalError::InvalidXml);

    String out(env.memory, Budget::staging);
    auto append = [&](Text s) noexcept {
        return s.empty() || out.append(s.data(), s.size());
    };
    if (!append(xml.substr(0, close_pos)) ||
        !append(R"(<Default Extension=")") ||
        !append(ext) ||
        !append(R"(" ContentType=")") ||
        !append(content_type) ||
        !append(R"("/>)") ||
        !append(xml.substr(close_pos))) {
        return std::unexpected(InternalError::BudgetExceeded);
    }
    auto copy = env.blobs.copy(Text(out.data(), out.size()), Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    const auto prev = root.items[*ct_idx].retained_bytes();
    if (auto r = root.replace(*ct_idx, opc::RawBytes{std::move(*copy)}); !r) return r;
    root.payload_bytes = root.payload_bytes - prev + root.items[*ct_idx].retained_bytes();
    return {};
}

} // namespace

auto Document::add_image_resource(HybridTxEngine* writer, const AddImageOptions& opts,
                                  AddImageResult& out, Cancel token) noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!parts_) return std::unexpected(InternalError::Stale);
    if (parts_->refs.load(std::memory_order_acquire) != 1)
        return std::unexpected(InternalError::Conflict);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (opts.has_data == opts.has_path)
        return std::unexpected(InternalError::InvalidArgument);
    if (opts.has_name && !valid_image_name(opts.name))
        return std::unexpected(InternalError::InvalidArgument);

    Blob file_blob;
    Bytes raw_bytes{};
    if (opts.has_path) {
        auto read = read_binary_file(env, opts.path, token, kMaxImageBytes);
        if (!read) return std::unexpected(read.error());
        file_blob = std::move(*read);
        raw_bytes = file_blob.bytes();
    } else {
        raw_bytes = opts.data;
    }
    if (raw_bytes.empty() || raw_bytes.size() > kMaxImageBytes)
        return std::unexpected(InternalError::InvalidArgument);

    ImageFormat fmt{};
    if (!sniff_image_format(raw_bytes, fmt))
        return std::unexpected(InternalError::InvalidArgument);
    if (opts.has_mime_type && !opts.mime_type.empty() && !eq_ascii(opts.mime_type, fmt.mime))
        return std::unexpected(InternalError::InvalidArgument);

    if (token.requested()) return std::unexpected(InternalError::Cancelled);

    // Content-addressed interning keeps a single physical copy across the environment.
    auto stored = env.blobs.intern(raw_bytes, Budget::shared_baseline);
    if (!stored) return std::unexpected(stored.error());
    const Sha256Hex sha = opc::digest(stored->bytes());

    // Deduplicate against existing media parts by exact content & MIME type.
    const std::size_t existing_count = parts_->items.size();
    for (std::size_t i = 0; i < existing_count; ++i) {
        if ((i & 0xFFu) == 0 && token.requested())
            return std::unexpected(InternalError::Cancelled);
        const auto& part = parts_->items[i];
        if (!eq_ascii(part.type.text(), fmt.mime)) continue;
        auto existing = part.materialize_unindexed(env.blobs, token);
        if (!existing) continue;
        if (existing->bytes().size() == stored->bytes().size() &&
            std::memcmp(existing->bytes().data(), stored->bytes().data(), stored->bytes().size()) == 0) {
            out.uri = part.name;
            out.mime_type = part.type;
            out.captured_bytes = *stored;
            out.sha256 = sha;
            out.size_bytes = stored->bytes().size();
            out.deduplicated = true;
            return {};
        }
    }

    const Text media_dir = detect_media_dir(*parts_);
    char ext_buf[16]{};
    Text used_ext = fmt.ext;
    String target_uri(env.memory, Budget::staging);
    if (opts.has_name && !opts.name.empty()) {
        const auto dot = opts.name.rfind('.');
        if (dot != Text::npos) {
            const Text custom_ext = opts.name.substr(dot + 1);
            if (custom_ext.empty() || custom_ext.size() > sizeof(ext_buf) || !ext_matches_mime(custom_ext, fmt.mime))
                return std::unexpected(InternalError::InvalidArgument);
            for (std::size_t i = 0; i < custom_ext.size(); ++i) ext_buf[i] = ascii_lower(custom_ext[i]);
            used_ext = Text(ext_buf, custom_ext.size());
        }
        bool ct_present = false;
        if (auto r = check_content_type_default(*parts_, env, used_ext, fmt.mime, ct_present, token); !r)
            return r;
        if (!target_uri.append(media_dir.data(), media_dir.size()) ||
            !target_uri.append(opts.name.data(), opts.name.size()))
            return std::unexpected(InternalError::BudgetExceeded);
        if (dot == Text::npos) {
            if (!target_uri.append(".", 1) || !target_uri.append(used_ext.data(), used_ext.size()))
                return std::unexpected(InternalError::BudgetExceeded);
        }
        if (parts_->find(Text(target_uri.data(), target_uri.size())))
            return std::unexpected(InternalError::Conflict);
    } else {
        bool ct_present = false;
        if (auto r = check_content_type_default(*parts_, env, used_ext, fmt.mime, ct_present, token); !r)
            return r;
        bool found_slot = false;
        for (uint32_t seq = 1; seq <= 1000000u; ++seq) {
            target_uri = String(env.memory, Budget::staging);
            char num[16];
            auto [end, ec] = std::to_chars(num, num + sizeof(num), seq);
            if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
            if (!target_uri.append(media_dir.data(), media_dir.size()) ||
                !target_uri.append("image", 5) ||
                !target_uri.append(num, static_cast<std::size_t>(end - num)) ||
                !target_uri.append(".", 1) ||
                !target_uri.append(used_ext.data(), used_ext.size()))
                return std::unexpected(InternalError::BudgetExceeded);
            if (!parts_->find(Text(target_uri.data(), target_uri.size()))) {
                found_slot = true;
                break;
            }
        }
        if (!found_slot) return std::unexpected(InternalError::BudgetExceeded);
    }

    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return r;
    }

    const Text uri_text(target_uri.data(), target_uri.size());
    auto mime_blob = env.blobs.intern(
        Bytes{reinterpret_cast<const std::byte*>(fmt.mime.data()), fmt.mime.size()},
        Budget::shared_baseline);
    if (!mime_blob) return std::unexpected(mime_blob.error());
    auto uri_blob = env.blobs.copy(uri_text, Budget::shared_baseline);
    if (!uri_blob) return std::unexpected(uri_blob.error());

    if (auto r = parts_->add(uri_text, *mime_blob, opc::RawBytes{*stored}); !r) return r;
    parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();
    if (auto r = ensure_content_type_default(*parts_, env, used_ext, fmt.mime, token); !r) return r;

    out.uri = std::move(*uri_blob);
    out.mime_type = std::move(*mime_blob);
    out.captured_bytes = std::move(*stored);
    out.sha256 = sha;
    out.size_bytes = out.captured_bytes.bytes().size();
    out.deduplicated = false;
    ++revision;
    return {};
}

} // namespace ox
