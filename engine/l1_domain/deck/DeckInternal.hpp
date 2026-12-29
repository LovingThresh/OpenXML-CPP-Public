/**
 * @file DeckInternal.hpp
 * @brief Shared PresentationML package, relationship, staging, and flat shape-tree helpers.
 */
#pragma once

#include "ox/Engine.hpp"
#include "ox/DeckTypes.hpp"
#include "ox/Package.hpp"
#include "../XmlWriter.hpp"
#include "../RowIndex.hpp"
#include "../tx/PackageRoot.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#if !defined(__wasm__)
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#endif

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {

inline constexpr Text kPresNs = "http://schemas.openxmlformats.org/presentationml/2006/main";
inline constexpr Text kPresStrictNs = "http://purl.oclc.org/ooxml/presentationml/main";
inline constexpr Text kDrawNs = "http://schemas.openxmlformats.org/drawingml/2006/main";
inline constexpr Text kDrawStrictNs = "http://purl.oclc.org/ooxml/drawingml/main";
inline constexpr Text kChartNs = "http://schemas.openxmlformats.org/drawingml/2006/chart";
inline constexpr Text kChartStrictNs = "http://purl.oclc.org/ooxml/drawingml/chart";
inline constexpr Text kDgmNs = "http://schemas.openxmlformats.org/drawingml/2006/diagram";
inline constexpr Text kDgmStrictNs = "http://purl.oclc.org/ooxml/drawingml/diagram";
inline constexpr Text kDspNs = "http://schemas.microsoft.com/office/drawing/2008/diagram";
inline constexpr Text kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
inline constexpr Text kRelStrictNs = "http://purl.oclc.org/ooxml/officeDocument/relationships";
inline constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";
inline constexpr Text kCtNs = "http://schemas.openxmlformats.org/package/2006/content-types";
inline constexpr Text kSvgNs = "http://schemas.microsoft.com/office/drawing/2016/SVG/main";
inline constexpr Text kP14Ns = "http://schemas.microsoft.com/office/powerpoint/2010/main";
inline constexpr Text kP15Ns = "http://schemas.microsoft.com/office/powerpoint/2012/main";
inline constexpr Text kMcNs = "http://schemas.openxmlformats.org/markup-compatibility/2006";
inline constexpr Text kP14MediaExtUri = "{DAA4B4D4-6D71-4841-9C94-3DE7FCFB9230}";

inline constexpr Text kOfficeDocRelSuffix = "/officeDocument";
inline constexpr Text kSlideRelSuffix = "/slide";
inline constexpr Text kSlideMasterRelSuffix = "/slideMaster";
inline constexpr Text kSlideLayoutRelSuffix = "/slideLayout";
inline constexpr Text kThemeRelSuffix = "/theme";
inline constexpr Text kThemeOverrideRelSuffix = "/themeOverride";
inline constexpr Text kNotesSlideRelSuffix = "/notesSlide";
inline constexpr Text kNotesMasterRelSuffix = "/notesMaster";
inline constexpr Text kCommentsRelSuffix = "/comments";
inline constexpr Text kCommentAuthorsRelSuffix = "/commentAuthors";
inline constexpr Text kChartRelSuffix = "/chart";
inline constexpr Text kDiagramDataRelSuffix = "/diagramData";
inline constexpr Text kDiagramLayoutRelSuffix = "/diagramLayout";
inline constexpr Text kDiagramQuickStyleRelSuffix = "/diagramQuickStyle";
inline constexpr Text kDiagramColorsRelSuffix = "/diagramColors";
inline constexpr Text kDiagramDrawingRelSuffix = "/diagramDrawing";
inline constexpr Text kImageRelSuffix = "/image";
inline constexpr Text kAudioRelSuffix = "/audio";
inline constexpr Text kVideoRelSuffix = "/video";
inline constexpr Text kMediaRelSuffix = "/media";
inline constexpr Text kHyperlinkRelSuffix = "/hyperlink";
inline constexpr Text kOleRelSuffix = "/oleObject";
inline constexpr Text kPackageRelSuffix = "/package";

inline constexpr Text kSlideRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide";
inline constexpr Text kSlideMasterRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster";
inline constexpr Text kSlideMasterStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/slideMaster";
inline constexpr Text kSlideLayoutRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout";
inline constexpr Text kSlideLayoutStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/slideLayout";
inline constexpr Text kNotesSlideRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesSlide";
inline constexpr Text kCommentsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments";
inline constexpr Text kCommentAuthorsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/commentAuthors";
inline constexpr Text kChartRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart";
inline constexpr Text kDiagramDataRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramData";
inline constexpr Text kDiagramLayoutRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramLayout";
inline constexpr Text kDiagramQuickStyleRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramQuickStyle";
inline constexpr Text kDiagramColorsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramColors";
inline constexpr Text kDiagramDrawingRelType = "http://schemas.microsoft.com/office/2007/relationships/diagramDrawing";
inline constexpr Text kImageRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image";
inline constexpr Text kImageStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/image";
inline constexpr Text kAudioRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/audio";
inline constexpr Text kAudioStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/audio";
inline constexpr Text kVideoRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/video";
inline constexpr Text kVideoStrictRelType = "http://purl.oclc.org/ooxml/officeDocument/relationships/video";
inline constexpr Text kMediaRelType = "http://schemas.microsoft.com/office/2007/relationships/media";
inline constexpr Text kHyperlinkRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink";
inline constexpr Text kOleRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/oleObject";
inline constexpr Text kPackageRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/package";

inline constexpr Text kRelsContentType = "application/vnd.openxmlformats-package.relationships+xml";
inline constexpr Text kSlideContentType = "application/vnd.openxmlformats-officedocument.presentationml.slide+xml";
inline constexpr Text kSlideLayoutContentType = "application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml";
inline constexpr Text kNotesSlideContentType = "application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml";
inline constexpr Text kCommentsContentType = "application/vnd.openxmlformats-officedocument.presentationml.comments+xml";
inline constexpr Text kCommentAuthorsContentType = "application/vnd.openxmlformats-officedocument.presentationml.commentAuthors+xml";
inline constexpr Text kChartContentType = "application/vnd.openxmlformats-officedocument.drawingml.chart+xml";
inline constexpr Text kDiagramDataContentType = "application/vnd.openxmlformats-officedocument.drawingml.diagramData+xml";
inline constexpr Text kDiagramLayoutContentType = "application/vnd.openxmlformats-officedocument.drawingml.diagramLayout+xml";
inline constexpr Text kDiagramQuickStyleContentType = "application/vnd.openxmlformats-officedocument.drawingml.diagramStyle+xml";
inline constexpr Text kDiagramColorsContentType = "application/vnd.openxmlformats-officedocument.drawingml.diagramColors+xml";
inline constexpr Text kDiagramDrawingContentType = "application/vnd.ms-office.drawingml.diagramDrawing+xml";
inline constexpr Text kOleContentType = "application/vnd.openxmlformats-officedocument.oleObject";
inline constexpr Text kBinContentType = "application/octet-stream";

inline constexpr std::size_t kMaxImportBytes = 128u << 20;

inline bool is_pres_ns(Text ns) noexcept { return ns == kPresNs || ns == kPresStrictNs; }
inline bool is_draw_ns(Text ns) noexcept { return ns == kDrawNs || ns == kDrawStrictNs; }
inline bool is_chart_ns(Text ns) noexcept { return ns == kChartNs || ns == kChartStrictNs; }
inline bool is_dgm_ns(Text ns) noexcept { return ns == kDgmNs || ns == kDgmStrictNs; }
inline bool is_dsp_ns(Text ns) noexcept { return ns == kDspNs; }
inline bool is_rel_ns(Text ns) noexcept { return ns == kRelNs || ns == kRelStrictNs; }

inline char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    return true;
}

inline bool ends_with_ascii(Text s, Text suffix) noexcept {
    return s.size() >= suffix.size() && eq_ascii(s.substr(s.size() - suffix.size()), suffix);
}

inline bool starts_with_ascii(Text s, Text prefix) noexcept {
    return s.size() >= prefix.size() && eq_ascii(s.substr(0, prefix.size()), prefix);
}

inline bool contains_ascii(Text haystack, Text needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        if (eq_ascii(haystack.substr(i, needle.size()), needle)) return true;
    }
    return false;
}

inline Text trim_ws(Text s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
        s.remove_suffix(1);
    return s;
}

inline bool parse_u32(Text s, uint32_t& out) noexcept {
    if (s.empty()) return false;
    uint32_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i64(Text s, int64_t& out) noexcept {
    if (s.empty()) return false;
    int64_t v = 0;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || p != s.data() + s.size()) return false;
    out = v;
    return true;
}

inline bool parse_i32(Text s, int32_t& out) noexcept {
    int64_t v = 0;
    if (!parse_i64(s, v) || v < std::numeric_limits<int32_t>::min() || v > std::numeric_limits<int32_t>::max())
        return false;
    out = static_cast<int32_t>(v);
    return true;
}

inline bool parse_hex_color(Text raw, Text& out_norm) noexcept {
    Text s = trim_ws(raw);
    if (s.starts_with('#')) s.remove_prefix(1);
    if (s.size() != 6 && s.size() != 8) return false;
    for (char c : s) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    out_norm = s.substr(0, 6);
    return true;
}

inline bool parse_hex_color_with_alpha(Text raw, Text& out_rgb6, bool& has_alpha, int32_t& alpha_pct100k) noexcept {
    Text s = trim_ws(raw);
    if (s.starts_with('#')) s.remove_prefix(1);
    if (s.size() != 6 && s.size() != 8) return false;
    for (char c : s) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!ok) return false;
    }
    out_rgb6 = s.substr(0, 6);
    has_alpha = false;
    alpha_pct100k = 100000;
    if (s.size() == 8) {
        uint32_t a = 255;
        auto [p, ec] = std::from_chars(s.data() + 6, s.data() + 8, a, 16);
        if (ec != std::errc{} || p != s.data() + 8) return false;
        if (a < 255) {
            has_alpha = true;
            alpha_pct100k = static_cast<int32_t>((a * 100000u + 127u) / 255u);
        }
    }
    return true;
}

inline auto copy_text(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    return Text{reinterpret_cast<const char*>(*mem), s.size()};
}

inline auto copy_upper_hex6(SlabArena& arena, Text hex) noexcept -> Expected<Text> {
    auto mem = arena.take(6, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    for (std::size_t i = 0; i < 6; ++i) {
        char c = hex[i];
        p[i] = (c >= 'a' && c <= 'f') ? static_cast<char>(c - 32) : c;
    }
    return Text{p, 6};
}

inline void format_rgba_hex6(uint32_t rgba8, char out[7]) noexcept {
    static constexpr char hex[] = "0123456789ABCDEF";
    const uint32_t r = (rgba8 >> 24) & 0xFFu;
    const uint32_t g = (rgba8 >> 16) & 0xFFu;
    const uint32_t b = (rgba8 >> 8) & 0xFFu;
    out[0] = hex[(r >> 4) & 0xFu];
    out[1] = hex[r & 0xFu];
    out[2] = hex[(g >> 4) & 0xFu];
    out[3] = hex[g & 0xFu];
    out[4] = hex[(b >> 4) & 0xFu];
    out[5] = hex[b & 0xFu];
    out[6] = '\0';
}

inline auto join_text(SlabArena& arena, Text a, Text b) noexcept -> Expected<Text> {
    auto mem = arena.take(a.size() + b.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    if (!a.empty()) std::memcpy(p, a.data(), a.size());
    if (!b.empty()) std::memcpy(p + a.size(), b.data(), b.size());
    return Text{p, a.size() + b.size()};
}

inline auto join_text3(SlabArena& arena, Text a, Text b, Text c) noexcept -> Expected<Text> {
    auto mem = arena.take(a.size() + b.size() + c.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    std::size_t off = 0;
    if (!a.empty()) { std::memcpy(p + off, a.data(), a.size()); off += a.size(); }
    if (!b.empty()) { std::memcpy(p + off, b.data(), b.size()); off += b.size(); }
    if (!c.empty()) { std::memcpy(p + off, c.data(), c.size()); off += c.size(); }
    return Text{p, off};
}

inline Text part_dir(Text uri) noexcept {
    auto slash = uri.rfind('/');
    return slash == Text::npos ? Text{} : uri.substr(0, slash + 1);
}

inline Text part_basename(Text uri) noexcept {
    auto slash = uri.rfind('/');
    return slash == Text::npos ? uri : uri.substr(slash + 1);
}

inline Text part_extension(Text uri) noexcept {
    Text base = part_basename(uri);
    auto dot = base.rfind('.');
    if (dot == Text::npos || dot + 1 >= base.size()) return {};
    return base.substr(dot + 1);
}

inline auto rels_uri_for(SlabArena& arena, Text part_uri) noexcept -> Expected<Text> {
    if (part_uri.empty()) return Text{"_rels/.rels"};
    auto base = join_text(arena, part_basename(part_uri), ".rels");
    if (!base) return std::unexpected(base.error());
    return join_text3(arena, part_dir(part_uri), "_rels/", *base);
}

auto resolve_rel_target_exact(SlabArena& arena, Text source_uri, Text raw_target) noexcept -> Expected<Text>;

inline auto make_relative_target(SlabArena& arena, Text source_uri, Text target_uri) noexcept -> Expected<Text> {
    Text sdir = part_dir(source_uri);
    std::array<Text, 32> s_segs{}, t_segs{};
    std::size_t sc = 0, tc = 0;
    auto split = [](Text p, std::array<Text, 32>& out, std::size_t& cnt) {
        while (!p.empty()) {
            auto sl = p.find('/');
            Text seg = sl == Text::npos ? p : p.substr(0, sl);
            p = sl == Text::npos ? Text{} : p.substr(sl + 1);
            if (!seg.empty() && cnt < out.size()) out[cnt++] = seg;
        }
    };
    split(sdir, s_segs, sc);
    split(target_uri, t_segs, tc);
    std::size_t common = 0;
    while (common < sc && common < tc && eq_ascii(s_segs[common], t_segs[common])) ++common;
    std::size_t len = (sc - common) * 3;
    for (std::size_t i = common; i < tc; ++i) len += t_segs[i].size() + (i > common ? 1 : 0);
    auto mem = arena.take(len, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    std::size_t pos = 0;
    for (std::size_t i = common; i < sc; ++i) {
        std::memcpy(p + pos, "../", 3);
        pos += 3;
    }
    for (std::size_t i = common; i < tc; ++i) {
        if (i > common) p[pos++] = '/';
        std::memcpy(p + pos, t_segs[i].data(), t_segs[i].size());
        pos += t_segs[i].size();
    }
    return Text{p, pos};
}

inline Text raw_tag_prefix(Text bytes) noexcept {
    if (bytes.size() < 2 || bytes[0] != '<') return {};
    Text s = bytes.substr(1);
    if (s.starts_with('/')) s.remove_prefix(1);
    std::size_t i = 0;
    while (i < s.size() && s[i] != ' ' && s[i] != '\t' && s[i] != '\r' && s[i] != '\n' &&
           s[i] != '>' && s[i] != '/') {
        if (s[i] == ':') return s.substr(0, i);
        ++i;
    }
    return {};
}

inline bool find_start_tag_end(Text xml, std::size_t start_off, std::size_t& after_gt, bool& self_closing) noexcept {
    char quote = 0;
    for (std::size_t i = start_off; i < xml.size(); ++i) {
        char c = xml[i];
        if (quote) {
            if (c == quote) quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '>') {
            self_closing = (i > start_off && xml[i - 1] == '/');
            after_gt = i + 1;
            return true;
        }
    }
    return false;
}

inline void write_qname(Writer& w, Text prefix, Text local) noexcept {
    if (!prefix.empty()) w << prefix << ":";
    w << local;
}

inline void write_xml_text_escaped(Writer& w, Text s) noexcept {
    w.escape(s);
}

inline void write_xml_attr_escaped(Writer& w, Text s) noexcept {
    w.escape(s);
}

inline auto read_file_utf8(Environment& env, Text path, Cancel token) noexcept -> Expected<Blob> {
#if defined(__wasm__)
    (void)env; (void)path; (void)token;
    return std::unexpected(InternalError::InvalidArgument);
#elif defined(_WIN32)
    if (path.empty() || path.size() > 32767 || path.find('\0') != Text::npos)
        return std::unexpected(InternalError::InvalidArgument);
    std::array<wchar_t, 4096> wide{};
    if (path.size() >= wide.size()) return std::unexpected(InternalError::InvalidArgument);
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()),
                            wide.data(), static_cast<int>(wide.size() - 1)) <= 0)
        return std::unexpected(InternalError::InvalidArgument);
    HANDLE fd = CreateFileW(wide.data(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (fd == INVALID_HANDLE_VALUE) return std::unexpected(InternalError::Stale);
    struct Guard {
        HANDLE h;
        ~Guard() { CloseHandle(h); }
    } guard{fd};
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(fd, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return std::unexpected(InternalError::InvalidArgument);
    const uint64_t total = (uint64_t(info.nFileSizeHigh) << 32) | uint64_t(info.nFileSizeLow);
    if (total == 0 || total > kMaxImportBytes) return std::unexpected(InternalError::InvalidArgument);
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
    if (fd < 0) return std::unexpected(InternalError::Stale);
    struct Guard {
        int f;
        ~Guard() { ::close(f); }
    } guard{fd};
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
        static_cast<uint64_t>(st.st_size) > kMaxImportBytes)
        return std::unexpected(InternalError::InvalidArgument);
    const std::size_t total = static_cast<std::size_t>(st.st_size);
    return env.blobs.assemble(total, [&](std::byte* dst) -> Expected<void> {
        std::size_t done = 0;
        while (done < total) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const ssize_t got = ::read(fd, dst + done, std::min<std::size_t>(total - done, 1u << 20));
            if (got <= 0) return std::unexpected(InternalError::InvalidArgument);
            done += static_cast<std::size_t>(got);
        }
        return {};
    });
#endif
}

struct RelEntry {
    Text id{};
    Text type{};
    Text target{};
    Text resolved{};
    bool external{};
};

inline auto copy_rels(const Vec<RelEntry>& src, Vec<RelEntry>& dst) noexcept -> Expected<void> {
    if (auto r = dst.reserve(src.size()); !r) return r;
    for (std::size_t i = 0; i < src.size(); ++i) {
        if (auto p = dst.push(src[i]); !p) return p;
    }
    return {};
}

auto parse_rels(Environment& env, SlabArena& arena, const PackageRoot* parts, Text source_uri,
                       Vec<RelEntry>& out, Cancel cancel) noexcept -> Expected<void>;

inline auto serialize_rels(Environment& env, const Vec<RelEntry>& rels, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<Relationships xmlns=")" << kPkgRelNs << R"(">)";
    for (std::size_t i = 0; i < rels.size(); ++i) {
        const auto& e = rels[i];
        w << R"(<Relationship Id=")";
        w.escape_attr(e.id);
        w << R"(" Type=")";
        w.escape_attr(e.type);
        w << R"(" Target=")";
        w.escape_attr(e.target);
        w << "\"";
        if (e.external) w << R"( TargetMode="External")";
        w << "/>";
    }
    w << "</Relationships>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

inline uint32_t next_rid_num(const Vec<RelEntry>& rels) noexcept {
    uint32_t mx = 0;
    for (std::size_t i = 0; i < rels.size(); ++i) {
        Text id = rels[i].id;
        if (starts_with_ascii(id, "rId")) {
            uint32_t n = 0;
            if (parse_u32(id.substr(3), n) && n > mx) mx = n;
        }
    }
    return mx + 1;
}

inline auto format_rid(SlabArena& arena, uint32_t n) noexcept -> Expected<Text> {
    char buf[24] = "rId";
    auto [end, ec] = std::to_chars(buf + 3, buf + sizeof(buf), n);
    if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
    return copy_text(arena, Text{buf, static_cast<std::size_t>(end - buf)});
}

inline auto ensure_rel(SlabArena& arena, Vec<RelEntry>& rels, Text type, Text target,
                       Text resolved, bool external, Text& out_rid, bool& changed) noexcept -> Expected<void> {
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (rels[i].type == type && rels[i].external == external &&
            ((external && rels[i].target == target) || (!external && eq_ascii(rels[i].resolved, resolved)))) {
            out_rid = rels[i].id;
            return {};
        }
    }
    auto rid = format_rid(arena, next_rid_num(rels));
    auto tyc = copy_text(arena, type);
    auto tgc = copy_text(arena, target);
    auto rsc = copy_text(arena, resolved);
    if (!rid || !tyc || !tgc || !rsc) return std::unexpected(InternalError::BudgetExceeded);
    if (auto p = rels.push({*rid, *tyc, *tgc, *rsc, external}); !p) return std::unexpected(p.error());
    out_rid = *rid;
    changed = true;
    return {};
}

inline bool remove_rel_by_id(Vec<RelEntry>& rels, Text rid) noexcept {
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (rels[i].id == rid) {
            for (std::size_t j = i + 1; j < rels.size(); ++j) rels[j - 1] = rels[j];
            rels.truncate(rels.size() - 1);
            return true;
        }
    }
    return false;
}

inline Text find_rel_target_by_id(const Vec<RelEntry>& rels, Text rid) noexcept {
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (rels[i].id == rid && !rels[i].external) return rels[i].resolved;
    }
    return {};
}

inline Text find_rel_target_by_suffix(const Vec<RelEntry>& rels, Text suffix) noexcept {
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (!rels[i].external && ends_with_ascii(rels[i].type, suffix)) return rels[i].resolved;
    }
    return {};
}

inline std::size_t uri_hash(Text value) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (char c : value) hash = (hash ^ static_cast<unsigned char>(ascii_lower(c))) * 1099511628211ULL;
    return static_cast<std::size_t>(hash);
}

struct UriSet {
    Vec<Text> values;
    RowIndex index;
    explicit UriSet(EnvAllocator& memory) noexcept : values(memory, Budget::staging), index(memory) {}
    bool contains(Text uri) const noexcept {
        return index.find(uri_hash(uri), [&](auto i) { return eq_ascii(values[i], uri); }) != UINT32_MAX;
    }
    auto push(Text uri) noexcept -> Expected<void> {
        if (contains(uri)) return {};
        if (auto r = values.push(uri); !r) return r;
        return index.sync(values.size(), [&](auto i) { return uri_hash(values[i]); },
            [&](auto a, auto b) { return eq_ascii(values[a], values[b]); });
    }
};

struct ContentTypes {
    struct Def { Text ext, type; };
    struct Ov { Text part_name, type; };
    Vec<Def> defaults;
    Vec<Ov> overrides;
    mutable Vec<uint32_t> default_buckets;   // 1-based index into defaults, 0 = empty
    mutable Vec<uint32_t> override_buckets;  // 1-based index into overrides, 0 = empty
    mutable bool default_dirty{true};
    mutable bool override_dirty{true};

    explicit ContentTypes(Environment& env) noexcept
        : defaults(env.memory, Budget::staging),
          overrides(env.memory, Budget::staging),
          default_buckets(env.memory, Budget::staging),
          override_buckets(env.memory, Budget::staging) {}

    static Text strip_leading_slash(Text pn) noexcept {
        if (pn.starts_with('/')) pn.remove_prefix(1);
        return pn;
    }

    static uint64_t hash_ascii_ci(Text s) noexcept {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    bool ensure_default_index() const noexcept {
        if (!default_dirty && (defaults.size() == 0 || default_buckets.size() >= defaults.size() * 2u)) {
            return defaults.size() == 0 || default_buckets.size() > 0;
        }
        if (defaults.size() == 0) {
            default_dirty = false;
            return false;
        }
        std::size_t cap = 32u;
        while (cap < defaults.size() * 2u) cap <<= 1;
        default_buckets.clear();
        if (!default_buckets.append_uninitialized(cap)) {
            default_dirty = true;
            return false;
        }
        std::memset(default_buckets.data(), 0, cap * sizeof(uint32_t));
        const std::size_t mask = cap - 1u;
        for (std::size_t i = 0; i < defaults.size(); ++i) {
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(defaults[i].ext)) & mask;
            while (default_buckets[slot] != 0) slot = (slot + 1u) & mask;
            default_buckets[slot] = static_cast<uint32_t>(i + 1u);
        }
        default_dirty = false;
        return true;
    }

    bool ensure_override_index() const noexcept {
        if (!override_dirty && (overrides.size() == 0 || override_buckets.size() >= overrides.size() * 2u)) {
            return overrides.size() == 0 || override_buckets.size() > 0;
        }
        if (overrides.size() == 0) {
            override_dirty = false;
            return false;
        }
        std::size_t cap = 64u;
        while (cap < overrides.size() * 2u) cap <<= 1;
        override_buckets.clear();
        if (!override_buckets.append_uninitialized(cap)) {
            override_dirty = true;
            return false;
        }
        std::memset(override_buckets.data(), 0, cap * sizeof(uint32_t));
        const std::size_t mask = cap - 1u;
        for (std::size_t i = 0; i < overrides.size(); ++i) {
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(strip_leading_slash(overrides[i].part_name))) & mask;
            while (override_buckets[slot] != 0) slot = (slot + 1u) & mask;
            override_buckets[slot] = static_cast<uint32_t>(i + 1u);
        }
        override_dirty = false;
        return true;
    }

    std::size_t find_override_idx(Text uri) const noexcept {
        const Text key = strip_leading_slash(uri);
        if (overrides.size() == 0) return overrides.size();
        if (ensure_override_index()) {
            const std::size_t mask = override_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(key)) & mask;
            while (override_buckets[slot] != 0) {
                const std::size_t idx = override_buckets[slot] - 1u;
                if (eq_ascii(strip_leading_slash(overrides[idx].part_name), key)) return idx;
                slot = (slot + 1u) & mask;
            }
            return overrides.size();
        }
        for (std::size_t i = 0; i < overrides.size(); ++i) {
            if (eq_ascii(strip_leading_slash(overrides[i].part_name), key)) return i;
        }
        return overrides.size();
    }

    std::size_t find_default_idx(Text ext) const noexcept {
        if (defaults.size() == 0) return defaults.size();
        if (ensure_default_index()) {
            const std::size_t mask = default_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(ext)) & mask;
            while (default_buckets[slot] != 0) {
                const std::size_t idx = default_buckets[slot] - 1u;
                if (eq_ascii(defaults[idx].ext, ext)) return idx;
                slot = (slot + 1u) & mask;
            }
            return defaults.size();
        }
        for (std::size_t i = 0; i < defaults.size(); ++i) {
            if (eq_ascii(defaults[i].ext, ext)) return i;
        }
        return defaults.size();
    }

    Text find_override(Text uri) const noexcept {
        const std::size_t idx = find_override_idx(uri);
        return idx < overrides.size() ? overrides[idx].type : Text{};
    }
    Text find_default(Text ext) const noexcept {
        const std::size_t idx = find_default_idx(ext);
        return idx < defaults.size() ? defaults[idx].type : Text{};
    }
    Text type_for_uri(Text uri) const noexcept {
        if (auto o = find_override(uri); !o.empty()) return o;
        return find_default(part_extension(uri));
    }
    auto set_override(SlabArena& arena, Text uri, Text type) noexcept -> Expected<bool> {
        uri = strip_leading_slash(uri);
        const std::size_t idx = find_override_idx(uri);
        if (idx < overrides.size()) {
            if (overrides[idx].type == type) return false;
            auto tc = copy_text(arena, type);
            if (!tc) return std::unexpected(tc.error());
            overrides[idx].type = *tc;
            return true;
        }
        auto pn = join_text(arena, "/", uri);
        auto tc = copy_text(arena, type);
        if (!pn || !tc) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = overrides.push({*pn, *tc}); !r) return std::unexpected(r.error());
        if (!override_dirty && override_buckets.size() >= overrides.size() * 2u) {
            const std::size_t mask = override_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(strip_leading_slash(*pn))) & mask;
            while (override_buckets[slot] != 0) slot = (slot + 1u) & mask;
            override_buckets[slot] = static_cast<uint32_t>(overrides.size());
        } else {
            override_dirty = true;
        }
        return true;
    }
    bool remove_override(Text uri) noexcept {
        const Text key = strip_leading_slash(uri);
        bool removed = false;
        for (std::size_t i = 0; i < overrides.size();) {
            if (eq_ascii(strip_leading_slash(overrides[i].part_name), key)) {
                for (std::size_t j = i + 1; j < overrides.size(); ++j) overrides[j - 1] = overrides[j];
                overrides.truncate(overrides.size() - 1);
                removed = true;
            } else {
                ++i;
            }
        }
        if (removed) override_dirty = true;
        return removed;
    }
    auto ensure_default(SlabArena& arena, Text ext, Text type) noexcept -> Expected<bool> {
        if (ext.empty() || type.empty()) return false;
        if (find_default_idx(ext) < defaults.size()) return false;
        auto ec = copy_text(arena, ext);
        auto tc = copy_text(arena, type);
        if (!ec || !tc) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = defaults.push({*ec, *tc}); !r) return std::unexpected(r.error());
        if (!default_dirty && default_buckets.size() >= defaults.size() * 2u) {
            const std::size_t mask = default_buckets.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(hash_ascii_ci(*ec)) & mask;
            while (default_buckets[slot] != 0) slot = (slot + 1u) & mask;
            default_buckets[slot] = static_cast<uint32_t>(defaults.size());
        } else {
            default_dirty = true;
        }
        return true;
    }
};

auto parse_content_types(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                ContentTypes& out, Cancel cancel) noexcept -> Expected<void>;

inline auto serialize_content_types(Environment& env, const ContentTypes& ct, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<Types xmlns=")" << kCtNs << R"(">)";
    for (std::size_t i = 0; i < ct.defaults.size(); ++i) {
        w << R"(<Default Extension=")";
        w.escape_attr(ct.defaults[i].ext);
        w << R"(" ContentType=")";
        w.escape_attr(ct.defaults[i].type);
        w << R"("/>)";
    }
    for (std::size_t i = 0; i < ct.overrides.size(); ++i) {
        w << R"(<Override PartName=")";
        w.escape_attr(ct.overrides[i].part_name);
        w << R"(" ContentType=")";
        w.escape_attr(ct.overrides[i].type);
        w << R"("/>)";
    }
    w << "</Types>";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

// Staged package mutation bundle: ALL allocations/validation finish BEFORE commit().
struct StagedOp {
    struct Entry {
        enum Kind { Replace, Add, Remove } kind;
        Text uri;
        Blob mime;
        opc::Content content;
        bool is_new_mime{};
    };
    Environment& env;
    SlabArena arena;
    Vec<Entry> entries;
    explicit StagedOp(Environment& e) noexcept
        : env(e), arena(e.memory, Budget::staging), entries(e.memory, Budget::staging) {}

    auto stage_replace_xml(Text uri, Text xml, Cancel cancel) noexcept -> Expected<void> {
        if (auto v = opc::validate_xml(env.memory, xml, {.cancel = cancel}); !v) return std::unexpected(v.error());
        auto b = env.blobs.copy(xml, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Replace, *uc, {}, opc::RawBytes{std::move(*b)}, false});
    }
    auto stage_replace_blob(Text uri, Blob blob) noexcept -> Expected<void> {
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Replace, *uc, {}, opc::RawBytes{std::move(blob)}, false});
    }
    auto stage_add_xml(Text uri, Text mime_type, Text xml, Cancel cancel) noexcept -> Expected<void> {
        if (auto v = opc::validate_xml(env.memory, xml, {.cancel = cancel}); !v) return std::unexpected(v.error());
        auto m = env.blobs.copy(mime_type, Budget::shared_baseline);
        auto b = env.blobs.copy(xml, Budget::private_chunks);
        if (!m || !b) return std::unexpected(InternalError::BudgetExceeded);
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Add, *uc, std::move(*m), opc::RawBytes{std::move(*b)}, true});
    }
    auto stage_add_blob(Text uri, Text mime_type, Blob blob) noexcept -> Expected<void> {
        auto m = env.blobs.copy(mime_type, Budget::shared_baseline);
        if (!m) return std::unexpected(InternalError::BudgetExceeded);
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Add, *uc, std::move(*m), opc::RawBytes{std::move(blob)}, true});
    }
    auto stage_add_content(Text uri, Blob mime_blob, opc::Content content) noexcept -> Expected<void> {
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Add, *uc, std::move(mime_blob), std::move(content), true});
    }
    auto stage_remove(Text uri) noexcept -> Expected<void> {
        auto uc = copy_text(arena, uri);
        if (!uc) return std::unexpected(uc.error());
        return entries.push({Entry::Remove, *uc, {}, opc::RawBytes{}, false});
    }
    auto stage_upsert_rels(Text owner_uri, const Vec<RelEntry>& rels, Cancel cancel) noexcept -> Expected<void> {
        auto ruri = rels_uri_for(arena, owner_uri);
        if (!ruri) return std::unexpected(ruri.error());
        Blob rblob;
        if (auto r = serialize_rels(env, rels, rblob, cancel); !r) return std::unexpected(r.error());
        return stage_add_blob(*ruri, kRelsContentType, std::move(rblob));
    }
    auto commit(PackageRoot* parts) noexcept -> Expected<void> {
        if (!parts) return std::unexpected(InternalError::InvalidArgument);
        if (parts->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
        std::size_t add_count = 0;
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].kind == Entry::Add) ++add_count;
        if (auto r = parts->items.reserve(parts->items.size() + add_count); !r) return r;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& e = entries[i];
            if (auto idx = parts->find(e.uri)) {
                if (auto ed = parts->items.edit(*idx); !ed) return std::unexpected(ed.error());
            }
        }
        for (std::size_t i = 0; i < entries.size(); ++i) {
            auto& e = entries[i];
            if (e.kind == Entry::Replace) {
                auto idx = parts->find(e.uri);
                if (!idx) return std::unexpected(idx.error());
                const uint64_t prev = parts->items[*idx].retained_bytes();
                if (auto r = parts->replace(*idx, std::move(e.content)); !r) return r;
                parts->payload_bytes = parts->payload_bytes - prev + parts->items[*idx].retained_bytes();
            } else if (e.kind == Entry::Add) {
                if (auto existing = parts->find(e.uri)) {
                    const uint64_t prev = parts->items[*existing].retained_bytes();
                    if (auto r = parts->replace(*existing, std::move(e.content)); !r) return r;
                    parts->payload_bytes = parts->payload_bytes - prev + parts->items[*existing].retained_bytes();
                } else {
                    if (auto r = parts->add(e.uri, std::move(e.mime), std::move(e.content)); !r) return r;
                    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();
                }
            } else if (e.kind == Entry::Remove) {
                if (auto idx = parts->find(e.uri)) {
                    const uint64_t prev = parts->items[*idx].retained_bytes();
                    if (auto r = parts->remove(*idx); !r) return r;
                    parts->uri_hints = {};
                    parts->payload_bytes -= prev;
                }
            }
        }
        return {};
    }
};

struct SlideIdEntry {
    uint32_t id{};
    Text rid{};
    std::size_t start_off{};
    std::size_t end_off{};
    Text raw{};
};

struct PresentationInfo {
    Text uri{};
    Text xml{};
    Text pres_prefix{};
    bool strict{};
    bool has_sld_id_lst{};
    bool sld_id_lst_self_closing{};
    std::size_t sld_id_lst_start{};
    std::size_t sld_id_lst_inner_start{};
    std::size_t sld_id_lst_inner_end{};
    std::size_t sld_id_lst_end{};
    std::size_t pres_close_start{};
    bool has_sld_sz{};
    std::size_t sld_sz_start{};
    std::size_t sld_sz_end{};
    int64_t width_emu{12192000};
    int64_t height_emu{6858000};
    Vec<SlideIdEntry> slides;
    Vec<RelEntry> rels;
    HashMap<uint32_t, uint32_t> slide_ids;
    Vec<uint32_t> rel_id_buckets; // open-addressing hash table: 0 = empty, else idx + 1
    explicit PresentationInfo(Environment& env) noexcept
        : slides(env.memory, Budget::staging), rels(env.memory, Budget::staging),
          slide_ids(env.memory, Budget::staging), rel_id_buckets(env.memory, Budget::staging) {}

    static uint64_t hash_rel_id(Text s) noexcept {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    void build_rel_index() noexcept {
        rel_id_buckets.clear();
        if (rels.size() == 0) return;
        std::size_t cap = 16;
        while (cap < rels.size() * 2) cap <<= 1;
        if (!rel_id_buckets.reserve(cap)) return;
        for (std::size_t i = 0; i < cap; ++i) {
            if (!rel_id_buckets.push(0u)) {
                rel_id_buckets.clear();
                return;
            }
        }
        const std::size_t mask = cap - 1;
        for (std::size_t i = 0; i < rels.size(); ++i) {
            if (rels[i].id.empty()) continue;
            std::size_t pos = static_cast<std::size_t>(hash_rel_id(rels[i].id)) & mask;
            while (rel_id_buckets[pos] != 0) pos = (pos + 1) & mask;
            rel_id_buckets[pos] = static_cast<uint32_t>(i + 1);
        }
    }

    Text resolve_slide_uri(uint32_t idx) const noexcept {
        if (idx >= slides.size()) return {};
        Text rid = slides[idx].rid;
        if (rel_id_buckets.size() > 0) {
            const std::size_t mask = rel_id_buckets.size() - 1;
            std::size_t pos = static_cast<std::size_t>(hash_rel_id(rid)) & mask;
            for (std::size_t probe = 0; probe <= mask; ++probe) {
                const uint32_t slot = rel_id_buckets[pos];
                if (slot == 0) return {};
                const auto& r = rels[slot - 1];
                if (r.id == rid) return r.resolved;
                pos = (pos + 1) & mask;
            }
            return {};
        }
        for (std::size_t i = 0; i < rels.size(); ++i)
            if (rels[i].id == rid) return rels[i].resolved;
        return {};
    }
};

inline auto find_presentation_uri(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                  Cancel cancel) noexcept -> Expected<Text> {
    Vec<RelEntry> root_rels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts, {}, root_rels, cancel); !r) return std::unexpected(r.error());
    for (std::size_t i = 0; i < root_rels.size(); ++i) {
        if (ends_with_ascii(root_rels[i].type, kOfficeDocRelSuffix) && !root_rels[i].external) {
            if (parts->find(root_rels[i].resolved)) return root_rels[i].resolved;
        }
    }
    if (parts->find("ppt/presentation.xml")) return Text{"ppt/presentation.xml"};
    return std::unexpected(InternalError::Stale);
}

auto parse_presentation(Environment& env, SlabArena& arena, const PackageRoot* parts,
                               PresentationInfo& info, Blob& xml_holder, Cancel cancel) noexcept -> Expected<void>;

auto resolve_slide_locator(const PresentationInfo& info, Text loc, uint32_t& out_idx) noexcept -> Expected<void>;

struct UriReservations {
    struct Series { Text prefix, suffix; uint32_t next; };
    Vec<Series> series;
    RowIndex index;
    UriSet taken;
    explicit UriReservations(EnvAllocator& memory) noexcept
        : series(memory, Budget::staging), index(memory), taken(memory) {}
    auto cursor(Text prefix, Text suffix) noexcept -> Expected<uint32_t*> {
        auto hash = [](Text a, Text b) { return uri_hash(a) ^ (uri_hash(b) << 1); };
        auto pos = index.find(hash(prefix, suffix), [&](auto i) {
            return eq_ascii(series[i].prefix, prefix) && eq_ascii(series[i].suffix, suffix);
        });
        if (pos != UINT32_MAX) return &series[pos].next;
        if (!series.push({prefix, suffix, 1}) ||
            !index.sync(series.size(), [&](auto i) { return hash(series[i].prefix, series[i].suffix); },
                [&](auto a, auto b) { return eq_ascii(series[a].prefix, series[b].prefix) &&
                                             eq_ascii(series[a].suffix, series[b].suffix); }))
            return std::unexpected(InternalError::BudgetExceeded);
        return &series[series.size() - 1].next;
    }
};

inline auto allocate_unique_uri(SlabArena& arena, PackageRoot* parts, Text prefix, Text suffix,
                                UriReservations* reserved = nullptr) noexcept -> Expected<Text> {
    char local[512];
    char* buf = local;
    if (prefix.size() > UINT32_MAX / 2 || suffix.size() > UINT32_MAX / 2 - 16)
        return std::unexpected(InternalError::SecurityLimit);
    if (prefix.size() + suffix.size() + 16 > sizeof(local)) {
        auto mem = arena.take(prefix.size() + suffix.size() + 16, 1);
        if (!mem) return std::unexpected(mem.error());
        buf = static_cast<char*>(*mem);
    }
    if (!prefix.empty()) std::memcpy(buf, prefix.data(), prefix.size());
    auto candidate = [&](uint32_t n) {
        char* start = buf + prefix.size();
        auto end = std::to_chars(start, start + 16, n).ptr;
        if (!suffix.empty()) std::memcpy(end, suffix.data(), suffix.size());
        return Text(buf, static_cast<std::size_t>(end - buf) + suffix.size());
    };
    auto& hint = parts->uri_hints[(uri_hash(prefix) ^ uri_hash(suffix)) % parts->uri_hints.size()];
    uint32_t first = 1;
    if (hint.number && hint.index < parts->items.size() &&
        eq_ascii(parts->items[hint.index].name.text(), candidate(hint.number))) first = hint.number + 1;
    uint32_t* next = nullptr;
    if (reserved) {
        auto cursor = reserved->cursor(prefix, suffix);
        if (!cursor) return std::unexpected(cursor.error());
        next = *cursor;
    }
    bool contiguous = !next || *next <= first;
    for (uint32_t n = next ? std::max(first, *next) : first; n < 100000; ++n) {
        const Text uri = candidate(n);
        auto existing = parts->find(uri);
        if (existing) {
            if (contiguous) hint = {n, static_cast<uint32_t>(*existing)};
            continue;
        }
        if (existing.error() != InternalError::Stale) return std::unexpected(existing.error());
        if (reserved && reserved->taken.contains(uri)) { contiguous = false; continue; }
        auto saved = copy_text(arena, uri);
        if (!saved) return std::unexpected(saved.error());
        if (reserved) {
            if (auto r = reserved->taken.push(*saved); !r) return std::unexpected(r.error());
            *next = n + 1;
        }
        return *saved;
    }
    return std::unexpected(InternalError::BudgetExceeded);
}

// Scan the remaining relationships once per deletion. Include staged links
// from replaced relationship parts, which may still reference shared media.
auto collect_references(Environment& env, const PackageRoot* parts, const UriSet& excluded,
                               const Vec<RelEntry>& staged, UriSet& targets, SlabArena& arena,
                               Cancel cancel) noexcept -> Expected<void>;

// ---------- Shape & Placeholder Locator Parsers (no JSON library dependency) ----------

struct ShapeLocatorSpec {
    bool has_slide_index{};
    uint32_t slide_index{};
    bool has_slide_id{};
    uint32_t slide_id{};
    bool has_shape_id{};
    uint32_t shape_id{};
    bool has_name{};
    Text name{};
};

inline Text unquote_token(Text s) noexcept {
    s = trim_ws(s);
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        s.remove_prefix(1);
        s.remove_suffix(1);
    }
    return s;
}

inline bool parse_kv_pairs(Text body, auto&& on_pair) noexcept {
    std::size_t i = 0;
    while (i < body.size()) {
        while (i < body.size() && (body[i] == ' ' || body[i] == '\t' || body[i] == ',' || body[i] == ';' ||
                                   body[i] == '/' || body[i] == '\r' || body[i] == '\n'))
            ++i;
        if (i >= body.size()) break;
        Text key{};
        if (body[i] == '"' || body[i] == '\'') {
            char q = body[i++];
            std::size_t ks = i;
            while (i < body.size() && body[i] != q) ++i;
            if (i >= body.size()) return false;
            key = body.substr(ks, i - ks);
            ++i;
        } else {
            std::size_t ks = i;
            while (i < body.size() && body[i] != ':' && body[i] != '=' && body[i] != ' ' && body[i] != ',') ++i;
            key = body.substr(ks, i - ks);
        }
        while (i < body.size() && (body[i] == ' ' || body[i] == '\t')) ++i;
        if (i >= body.size() || (body[i] != ':' && body[i] != '=')) return false;
        ++i;
        while (i < body.size() && (body[i] == ' ' || body[i] == '\t')) ++i;
        if (i >= body.size()) return false;
        Text val{};
        if (body[i] == '"' || body[i] == '\'') {
            char q = body[i++];
            std::size_t vs = i;
            while (i < body.size() && body[i] != q) ++i;
            if (i >= body.size()) return false;
            val = body.substr(vs, i - vs);
            ++i;
        } else {
            std::size_t vs = i;
            while (i < body.size() && body[i] != ',' && body[i] != ';' && body[i] != '/' &&
                   body[i] != '}' && body[i] != '\r' && body[i] != '\n')
                ++i;
            val = trim_ws(body.substr(vs, i - vs));
        }
        if (!on_pair(key, val)) return false;
    }
    return true;
}

bool parse_shape_locator(Text raw, ShapeLocatorSpec& out) noexcept;

struct PlaceholderLocatorSpec {
    bool has_type{};
    Text type{};
    bool has_idx{};
    uint32_t idx{};
};

bool parse_placeholder_locator(Text raw, PlaceholderLocatorSpec& out) noexcept;

inline bool placeholder_role_matches(Text candidate_role, Text query_role) noexcept {
    if (eq_ascii(candidate_role, query_role)) return true;
    if (eq_ascii(query_role, "title") && eq_ascii(candidate_role, "ctrTitle")) return true;
    if (eq_ascii(query_role, "subtitle") && eq_ascii(candidate_role, "subTitle")) return true;
    if (eq_ascii(query_role, "body") && candidate_role.empty()) return true;
    return false;
}

// ---------- Flat Class B Slide Shape Tree ----------

struct ShapeXfrm {
    bool present{};
    bool has_off{};
    int64_t x{}, y{};
    bool has_ext{};
    int64_t cx{}, cy{};
    bool has_ch_off{};
    int64_t ch_x{}, ch_y{};
    bool has_ch_ext{};
    int64_t ch_cx{}, ch_cy{};
    bool has_rot{};
    int64_t rot{}; // 60000ths of a degree
    bool has_flip_h{};
    bool flip_h{};
    bool has_flip_v{};
    bool flip_v{};
};

struct DeckShapeNode {
    int32_t parent_idx{-1};
    uint32_t depth{};
    Text local_tag{}; // "sp", "pic", "graphicFrame", "cxnSp", "grpSp"
    uint32_t shape_id{};
    Text name{};
    Text descr{};
    Text title{};
    bool hidden{};
    bool has_ph{};
    Text ph_type{};
    bool has_ph_idx{};
    uint32_t ph_idx{};
    bool is_table{};
    bool is_chart{};
    bool is_smartart{};
    bool is_ole{};
    bool is_tx_box{};
    ShapeXfrm xfrm{};
    // World coordinates computed from ancestor p:grpSp frames.
    int64_t world_x{}, world_y{}, world_cx{}, world_cy{};
    // Connector bindings (for cxnSp).
    bool has_st_cxn{};
    uint32_t st_cxn_id{}, st_cxn_idx{};
    bool has_end_cxn{};
    uint32_t end_cxn_id{}, end_cxn_idx{};
    // Byte spans inside the slide XML.
    std::size_t start_off{};
    std::size_t inner_start{};
    std::size_t inner_end{};
    std::size_t end_off{};
    // Byte span of p:spPr / p:grpSpPr / p:xfrm if present.
    bool has_xfrm_span{};
    std::size_t xfrm_start{};
    std::size_t xfrm_end{};
    bool has_sppr_span{};
    std::size_t sppr_start{};
    std::size_t sppr_end{};
    // Byte span of p:cNvPr start tag.
    bool has_cnvpr_span{};
    std::size_t cnvpr_start{};
    std::size_t cnvpr_end{};
    // Byte span of p:txBody if present.
    bool has_txbody_span{};
    std::size_t txbody_start{};
    std::size_t txbody_end{};
};

struct SlideShapeTree {
    Text xml{};
    Text pres_prefix{};
    Text draw_prefix{"a"};
    bool strict{};
    bool has_sp_tree{};
    bool sp_tree_self_closing{};
    std::size_t sp_tree_start{};
    std::size_t sp_tree_inner_start{};
    std::size_t sp_tree_inner_end{};
    std::size_t sp_tree_end{};
    uint32_t sp_tree_id{};
    bool has_sp_tree_id{};
    bool sp_tree_id_invalid{};
    bool has_corrupt_shape_id{};
    bool has_duplicate_shape_id{};
    uint32_t max_shape_id{};
    Vec<DeckShapeNode> nodes;
    RowIndex ids, names;
    SlabArena search_arena;
    explicit SlideShapeTree(Environment& env) noexcept
        : nodes(env.memory, Budget::staging), ids(env.memory), names(env.memory),
          search_arena(env.memory, Budget::staging) {}

    int32_t find_by_id(uint32_t id) const noexcept {
        auto i = ids.find(id, [&](auto k) { return nodes[k].shape_id == id; });
        return i == UINT32_MAX ? -1 : static_cast<int32_t>(i);
    }
    int32_t find_by_name(Text nm) const noexcept {
        auto i = names.find_text(nm, [&](auto k) { return nodes[k].name; });
        return i == UINT32_MAX ? -1 : static_cast<int32_t>(i);
    }
    uint32_t next_shape_id(uint32_t retired = 0) const noexcept {
        uint32_t mx = std::max(max_shape_id, retired);
        if (has_sp_tree_id && sp_tree_id > mx) mx = sp_tree_id;
        return mx + 1u;
    }
    auto check_integrity() const noexcept -> Expected<void> {
        if (!has_sp_tree) return std::unexpected(InternalError::InvalidXml);
        if (!has_sp_tree_id || sp_tree_id_invalid || has_corrupt_shape_id)
            return std::unexpected(InternalError::InvalidXml);
        if (has_duplicate_shape_id)
            return std::unexpected(InternalError::Conflict);
        return {};
    }
    auto reject_if_sp_tree_id(uint32_t id) const noexcept -> Expected<void> {
        if (id == 0) return std::unexpected(InternalError::InvalidArgument);
        if (has_sp_tree_id && id == sp_tree_id) return std::unexpected(InternalError::Conflict);
        return {};
    }
    bool is_descendant_of(int32_t node_idx, int32_t ancestor_idx) const noexcept {
        int32_t p = node_idx;
        while (p >= 0) {
            if (p == ancestor_idx) return true;
            p = nodes[static_cast<std::size_t>(p)].parent_idx;
        }
        return false;
    }
};

inline bool is_shape_element_tag(Text local) noexcept {
    return local == "sp" || local == "pic" || local == "graphicFrame" || local == "cxnSp" || local == "grpSp";
}

void compute_world_transforms(SlideShapeTree& tree) noexcept;

auto parse_slide_shape_tree(Environment& env, SlabArena& arena, Text xml,
                                   SlideShapeTree& tree, Cancel cancel) noexcept -> Expected<void>;

// Compute connection point coordinates in world space for a shape.
// Standard ECMA-376 preset rectangle/ellipse sites: 0=top, 1=left, 2=bottom, 3=right.
inline bool parse_connection_site(Text s, uint32_t& out_idx) noexcept {
    if (s.empty() || eq_ascii(s, "auto")) return false;
    if (eq_ascii(s, "top") || eq_ascii(s, "n") || eq_ascii(s, "north")) { out_idx = 0; return true; }
    if (eq_ascii(s, "left") || eq_ascii(s, "w") || eq_ascii(s, "west")) { out_idx = 1; return true; }
    if (eq_ascii(s, "bottom") || eq_ascii(s, "s") || eq_ascii(s, "south")) { out_idx = 2; return true; }
    if (eq_ascii(s, "right") || eq_ascii(s, "e") || eq_ascii(s, "east")) { out_idx = 3; return true; }
    uint32_t idx = 0;
    if (parse_u32(s, idx) && idx < 4) { out_idx = idx; return true; }
    return false;
}

inline void connection_site_point(const DeckShapeNode& n, uint32_t site_idx, int64_t& px, int64_t& py) noexcept {
    const int64_t cx = n.world_x + n.world_cx / 2;
    const int64_t cy = n.world_y + n.world_cy / 2;
    switch (site_idx & 3u) {
    case 0: px = cx; py = n.world_y; break;                 // top
    case 1: px = n.world_x; py = cy; break;                 // left
    case 2: px = cx; py = n.world_y + n.world_cy; break;    // bottom
    default: px = n.world_x + n.world_cx; py = cy; break;   // right
    }
}

inline void pick_best_connection_sites(const DeckShapeNode& src, const DeckShapeNode& dst,
                                       bool has_s_site, uint32_t& s_site,
                                       bool has_e_site, uint32_t& e_site,
                                       int64_t& sx, int64_t& sy, int64_t& ex, int64_t& ey) noexcept {
    double best_d2 = 1e60;
    uint32_t bs = has_s_site ? (s_site & 3u) : 0u;
    uint32_t be = has_e_site ? (e_site & 3u) : 0u;
    const uint32_t s_lo = has_s_site ? (s_site & 3u) : 0u;
    const uint32_t s_hi = has_s_site ? (s_site & 3u) : 3u;
    const uint32_t e_lo = has_e_site ? (e_site & 3u) : 0u;
    const uint32_t e_hi = has_e_site ? (e_site & 3u) : 3u;
    for (uint32_t s = s_lo; s <= s_hi; ++s) {
        int64_t px = 0, py = 0;
        connection_site_point(src, s, px, py);
        for (uint32_t e = e_lo; e <= e_hi; ++e) {
            int64_t qx = 0, qy = 0;
            connection_site_point(dst, e, qx, qy);
            const double dx = static_cast<double>(qx - px);
            const double dy = static_cast<double>(qy - py);
            const double d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                bs = s;
                be = e;
                sx = px;
                sy = py;
                ex = qx;
                ey = qy;
            }
        }
    }
    s_site = bs;
    e_site = be;
}

inline void write_xfrm_xml(Writer& w, Text tag_qname, const ShapeXfrm& x) noexcept {
    w << "<" << tag_qname;
    if (x.has_rot && x.rot != 0) w << " rot=\"" << x.rot << "\"";
    if (x.has_flip_h && x.flip_h) w << " flipH=\"1\"";
    if (x.has_flip_v && x.flip_v) w << " flipV=\"1\"";
    w << ">";
    w << "<a:off x=\"" << x.x << "\" y=\"" << x.y << "\"/>";
    w << "<a:ext cx=\"" << std::max<int64_t>(0, x.cx) << "\" cy=\"" << std::max<int64_t>(0, x.cy) << "\"/>";
    if (x.has_ch_off) w << "<a:chOff x=\"" << x.ch_x << "\" y=\"" << x.ch_y << "\"/>";
    if (x.has_ch_ext) w << "<a:chExt cx=\"" << std::max<int64_t>(1, x.ch_cx) << "\" cy=\"" << std::max<int64_t>(1, x.ch_cy) << "\"/>";
    w << "</" << tag_qname << ">";
}

// ---------- DrawingML Fill / Line / Shadow / Bullet / TextBody Emitters ----------

inline void write_fill_xml(Writer& w, const DeckFillSpec& fill) noexcept {
    if (!fill.present) return;
    if (eq_ascii(fill.kind, "none")) {
        w << "<a:noFill/>";
        return;
    }
    if (eq_ascii(fill.kind, "gradient")) {
        Text start = fill.start_color.empty() ? Text{"FFFFFF"} : fill.start_color;
        Text end = fill.end_color.empty() ? Text{"000000"} : fill.end_color;
        Text s_norm{}, e_norm{};
        if (!parse_hex_color(start, s_norm)) s_norm = "FFFFFF";
        if (!parse_hex_color(end, e_norm)) e_norm = "000000";
        char su[7]{}, eu[7]{};
        for (int i = 0; i < 6; ++i) {
            su[i] = (s_norm[i] >= 'a' && s_norm[i] <= 'f') ? static_cast<char>(s_norm[i] - 32) : s_norm[i];
            eu[i] = (e_norm[i] >= 'a' && e_norm[i] <= 'f') ? static_cast<char>(e_norm[i] - 32) : e_norm[i];
        }
        const int64_t ang = static_cast<int64_t>(std::llround(fill.angle_deg * 60000.0));
        w << "<a:gradFill><a:gsLst>"
          << "<a:gs pos=\"0\"><a:srgbClr val=\"" << Text{su, 6} << "\"/></a:gs>"
          << "<a:gs pos=\"100000\"><a:srgbClr val=\"" << Text{eu, 6} << "\"/></a:gs>"
          << "</a:gsLst><a:lin ang=\"" << ang << "\" scaled=\"1\"/></a:gradFill>";
        return;
    }
    Text hex{};
    bool has_a = fill.has_alpha_pct100k;
    int32_t alpha = fill.alpha_pct100k;
    if (!fill.color.empty() && parse_hex_color_with_alpha(fill.color, hex, has_a, alpha)) {
        if (fill.has_alpha_pct100k) { has_a = true; alpha = fill.alpha_pct100k; }
    } else if (fill.has_color_rgba8) {
        char buf[7]{};
        format_rgba_hex6(fill.color_rgba8, buf);
        w << "<a:solidFill><a:srgbClr val=\"" << Text{buf, 6} << "\">";
        const uint32_t a8 = fill.color_rgba8 & 0xFFu;
        if (fill.has_alpha_pct100k) {
            w << "<a:alpha val=\"" << std::clamp<int32_t>(fill.alpha_pct100k, 0, 100000) << "\"/>";
        } else if (a8 < 255) {
            w << "<a:alpha val=\"" << ((a8 * 100000u + 127u) / 255u) << "\"/>";
        }
        w << "</a:srgbClr></a:solidFill>";
        return;
    } else {
        return;
    }
    char hu[7]{};
    for (int i = 0; i < 6; ++i)
        hu[i] = (hex[i] >= 'a' && hex[i] <= 'f') ? static_cast<char>(hex[i] - 32) : hex[i];
    w << "<a:solidFill><a:srgbClr val=\"" << Text{hu, 6} << "\">";
    if (has_a && alpha >= 0 && alpha < 100000) w << "<a:alpha val=\"" << alpha << "\"/>";
    w << "</a:srgbClr></a:solidFill>";
}

inline void write_line_xml(Writer& w, const DeckLineSpec& line,
                           Text head_arrow = {}, Text tail_arrow = {}) noexcept {
    if (!line.present && head_arrow.empty() && tail_arrow.empty()) return;
    w << "<a:ln";
    if (line.has_width_emu && line.width_emu >= 0) w << " w=\"" << line.width_emu << "\"";
    if (!line.cap.empty()) { w << " cap=\""; w.escape(line.cap); w << "\""; }
    w << ">";
    if (eq_ascii(line.kind, "none")) {
        w << "<a:noFill/>";
    } else if (!line.color.empty() || line.has_color_rgba8) {
        DeckFillSpec f{};
        f.present = true;
        f.kind = "solid";
        f.color = line.color;
        f.has_color_rgba8 = line.has_color_rgba8;
        f.color_rgba8 = line.color_rgba8;
        f.has_alpha_pct100k = line.has_alpha_pct100k;
        f.alpha_pct100k = line.alpha_pct100k;
        write_fill_xml(w, f);
    }
    if (!line.dash.empty()) {
        w << "<a:prstDash val=\"";
        w.escape(line.dash);
        w << "\"/>";
    }
    if (!head_arrow.empty() && !eq_ascii(head_arrow, "none")) {
        w << "<a:headEnd type=\"";
        w.escape(head_arrow);
        w << "\" w=\"med\" len=\"med\"/>";
    }
    if (!tail_arrow.empty() && !eq_ascii(tail_arrow, "none")) {
        w << "<a:tailEnd type=\"";
        w.escape(tail_arrow);
        w << "\" w=\"med\" len=\"med\"/>";
    }
    w << "</a:ln>";
}

inline void write_shadow_xml(Writer& w, const DeckShadowSpec& sh) noexcept {
    if (!sh.present) return;
    if (!sh.enabled || eq_ascii(sh.kind, "none")) {
        w << "<a:effectLst/>";
        return;
    }
    Text hex = "000000";
    Text parsed{};
    bool has_a = sh.has_alpha_pct100k;
    int32_t alpha = sh.has_alpha_pct100k ? sh.alpha_pct100k : 40000;
    if (!sh.color.empty() && parse_hex_color_with_alpha(sh.color, parsed, has_a, alpha)) {
        hex = parsed;
        if (sh.has_alpha_pct100k) alpha = sh.alpha_pct100k;
    }
    char hu[7]{};
    for (int i = 0; i < 6; ++i)
        hu[i] = (hex[i] >= 'a' && hex[i] <= 'f') ? static_cast<char>(hex[i] - 32) : hex[i];
    const int64_t blur = sh.has_blur_emu ? std::max<int64_t>(0, sh.blur_emu) : 50800;
    const int64_t dist = sh.has_dist_emu ? std::max<int64_t>(0, sh.dist_emu) : 38100;
    const int64_t dir = sh.has_dir_deg ? static_cast<int64_t>(std::llround(sh.dir_deg * 60000.0)) : 2700000;
    w << "<a:effectLst><a:outerShdw blurRad=\"" << blur << "\" dist=\"" << dist
      << "\" dir=\"" << dir << "\" algn=\"tl\" rotWithShape=\"0\">"
      << "<a:srgbClr val=\"" << Text{hu, 6} << "\"><a:alpha val=\""
      << std::clamp<int32_t>(alpha, 0, 100000) << "\"/></a:srgbClr></a:outerShdw></a:effectLst>";
}

inline void write_bullet_xml(Writer& w, const DeckBulletSpec& b) noexcept {
    if (!b.present) return;
    if (eq_ascii(b.kind, "none")) {
        w << "<a:buNone/>";
        return;
    }
    if (!b.color.empty()) {
        Text h{};
        if (parse_hex_color(b.color, h)) {
            char hu[7]{};
            for (int i = 0; i < 6; ++i)
                hu[i] = (h[i] >= 'a' && h[i] <= 'f') ? static_cast<char>(h[i] - 32) : h[i];
            w << "<a:buClr><a:srgbClr val=\"" << Text{hu, 6} << "\"/></a:buClr>";
        }
    }
    if (b.has_size_pct) {
        w << "<a:buSzPct val=\"" << std::clamp<int32_t>(b.size_pct, 25000, 400000) << "\"/>";
    }
    if (!b.font.empty()) {
        w << "<a:buFont typeface=\"";
        w.escape(b.font);
        w << "\"/>";
    }
    if (eq_ascii(b.kind, "number") || eq_ascii(b.kind, "numbered") || eq_ascii(b.kind, "auto")) {
        Text scheme = b.scheme.empty() ? Text{"arabicPeriod"} : b.scheme;
        w << "<a:buAutoNum type=\"";
        w.escape(scheme);
        w << "\"";
        if (b.has_start_at && b.start_at > 0) w << " startAt=\"" << b.start_at << "\"";
        w << "/>";
    } else {
        Text ch = b.char_str.empty() ? Text{"\xE2\x80\xA2"} : b.char_str;
        w << "<a:buChar char=\"";
        w.escape(ch);
        w << "\"/>";
    }
}

inline Text normalize_alignment_attr(Text a) noexcept {
    if (eq_ascii(a, "left") || eq_ascii(a, "l")) return "l";
    if (eq_ascii(a, "center") || eq_ascii(a, "ctr")) return "ctr";
    if (eq_ascii(a, "right") || eq_ascii(a, "r")) return "r";
    if (eq_ascii(a, "justify") || eq_ascii(a, "just")) return "just";
    if (eq_ascii(a, "distributed") || eq_ascii(a, "dist")) return "dist";
    return {};
}

inline Text normalize_anchor_attr(Text a) noexcept {
    if (eq_ascii(a, "top") || eq_ascii(a, "t")) return "t";
    if (eq_ascii(a, "middle") || eq_ascii(a, "center") || eq_ascii(a, "ctr")) return "ctr";
    if (eq_ascii(a, "bottom") || eq_ascii(a, "b")) return "b";
    return {};
}

inline Text normalize_underline_attr(Text u) noexcept {
    if (eq_ascii(u, "none") || eq_ascii(u, "false") || eq_ascii(u, "0")) return "none";
    if (eq_ascii(u, "single") || eq_ascii(u, "sng") || eq_ascii(u, "true") || eq_ascii(u, "1")) return "sng";
    if (eq_ascii(u, "double") || eq_ascii(u, "dbl")) return "dbl";
    if (eq_ascii(u, "heavy")) return "heavy";
    if (eq_ascii(u, "dotted")) return "dotted";
    if (eq_ascii(u, "dash")) return "dash";
    if (eq_ascii(u, "wavy")) return "wavy";
    return {};
}

inline void write_rpr_xml(Writer& w, const DeckRunSpec& r) noexcept {
    w << "<a:rPr lang=\"en-US\"";
    if (r.has_size_pt100 && r.size_pt100 > 0) w << " sz=\"" << r.size_pt100 << "\"";
    if (r.has_bold) w << " b=\"" << (r.bold ? "1" : "0") << "\"";
    if (r.has_italic) w << " i=\"" << (r.italic ? "1" : "0") << "\"";
    if (r.has_strike) w << " strike=\"" << (r.strike ? "sngStrike" : "noStrike") << "\"";
    if (!r.underline.empty()) {
        Text u = normalize_underline_attr(r.underline);
        if (!u.empty()) w << " u=\"" << u << "\"";
    }
    w << " dirty=\"0\">";
    if (r.has_color_rgba8) {
        char buf[7]{};
        format_rgba_hex6(r.color_rgba8, buf);
        w << "<a:solidFill><a:srgbClr val=\"" << Text{buf, 6} << "\"/></a:solidFill>";
    } else if (!r.color.empty()) {
        Text h{};
        if (parse_hex_color(r.color, h)) {
            char hu[7]{};
            for (int i = 0; i < 6; ++i)
                hu[i] = (h[i] >= 'a' && h[i] <= 'f') ? static_cast<char>(h[i] - 32) : h[i];
            w << "<a:solidFill><a:srgbClr val=\"" << Text{hu, 6} << "\"/></a:solidFill>";
        }
    }
    if (!r.font.empty()) { w << "<a:latin typeface=\""; w.escape(r.font); w << "\"/>"; }
    if (!r.east_asia_font.empty()) { w << "<a:ea typeface=\""; w.escape(r.east_asia_font); w << "\"/>"; }
    if (!r.complex_script_font.empty()) { w << "<a:cs typeface=\""; w.escape(r.complex_script_font); w << "\"/>"; }
    w << "</a:rPr>";
}

inline void write_body_pr_xml(Writer& w, const DeckTextBodySpec& tb) noexcept {
    w << "<a:bodyPr";
    if (!tb.word_wrap.empty()) {
        if (eq_ascii(tb.word_wrap, "none") || eq_ascii(tb.word_wrap, "false") || eq_ascii(tb.word_wrap, "0"))
            w << " wrap=\"none\"";
        else
            w << " wrap=\"square\"";
    }
    if (tb.has_insets) {
        w << " lIns=\"" << tb.ins_left_emu << "\" tIns=\"" << tb.ins_top_emu
          << "\" rIns=\"" << tb.ins_right_emu << "\" bIns=\"" << tb.ins_bottom_emu << "\"";
    }
    if (!tb.vertical_alignment.empty()) {
        Text a = normalize_anchor_attr(tb.vertical_alignment);
        if (!a.empty()) w << " anchor=\"" << a << "\"";
    }
    if (eq_ascii(tb.auto_fit, "none") || eq_ascii(tb.auto_fit, "noAutofit")) {
        w << "><a:noAutofit/></a:bodyPr>";
    } else if (eq_ascii(tb.auto_fit, "shape") || eq_ascii(tb.auto_fit, "spAutoFit") || eq_ascii(tb.auto_fit, "true")) {
        w << "><a:spAutoFit/></a:bodyPr>";
    } else if (eq_ascii(tb.auto_fit, "normal") || eq_ascii(tb.auto_fit, "normAutofit")) {
        w << "><a:normAutofit/></a:bodyPr>";
    } else {
        w << "/>";
    }
}

inline void write_paragraph_xml(Writer& w, const DeckParagraphSpec& p, const DeckRunSpec& def_run) noexcept {
    w << "<a:p>";
    const bool need_ppr = !p.alignment.empty() || p.has_level || p.has_margin_left_emu ||
                          p.has_first_line_indent_emu || p.bullet.present;
    if (need_ppr) {
        w << "<a:pPr";
        if (p.has_margin_left_emu) w << " marL=\"" << p.margin_left_emu << "\"";
        if (p.has_level) w << " lvl=\"" << p.level << "\"";
        if (p.has_first_line_indent_emu) w << " indent=\"" << p.first_line_indent_emu << "\"";
        if (!p.alignment.empty()) {
            Text a = normalize_alignment_attr(p.alignment);
            if (!a.empty()) w << " algn=\"" << a << "\"";
        }
        if (p.bullet.present) {
            w << ">";
            write_bullet_xml(w, p.bullet);
            w << "</a:pPr>";
        } else {
            w << "/>";
        }
    }
    if (!p.runs.empty()) {
        for (const auto& r : p.runs) {
            DeckRunSpec merged = def_run;
            if (!r.font.empty()) merged.font = r.font;
            if (!r.east_asia_font.empty()) merged.east_asia_font = r.east_asia_font;
            if (!r.complex_script_font.empty()) merged.complex_script_font = r.complex_script_font;
            if (!r.underline.empty()) merged.underline = r.underline;
            if (!r.color.empty()) { merged.color = r.color; merged.has_color_rgba8 = false; }
            if (r.has_color_rgba8) { merged.has_color_rgba8 = true; merged.color_rgba8 = r.color_rgba8; merged.color = {}; }
            if (r.has_size_pt100) { merged.has_size_pt100 = true; merged.size_pt100 = r.size_pt100; }
            if (r.has_bold) { merged.has_bold = true; merged.bold = r.bold; }
            if (r.has_italic) { merged.has_italic = true; merged.italic = r.italic; }
            if (r.has_strike) { merged.has_strike = true; merged.strike = r.strike; }
            w << "<a:r>";
            write_rpr_xml(w, merged);
            w << "<a:t>";
            w.escape(r.text);
            w << "</a:t></a:r>";
        }
    } else if (!p.text.empty()) {
        w << "<a:r>";
        write_rpr_xml(w, def_run);
        w << "<a:t>";
        w.escape(p.text);
        w << "</a:t></a:r>";
    }
    w << "<a:endParaRPr lang=\"en-US\"";
    if (def_run.has_size_pt100 && def_run.size_pt100 > 0) w << " sz=\"" << def_run.size_pt100 << "\"";
    w << "/></a:p>";
}

inline void write_txbody_xml(Writer& w, const DeckTextBodySpec& tb, bool as_drawing_txbody = false) noexcept {
    Text tag = as_drawing_txbody ? Text{"a:txBody"} : Text{"p:txBody"};
    w << "<" << tag << ">";
    write_body_pr_xml(w, tb);
    w << "<a:lstStyle/>";
    if (!tb.paragraphs.empty()) {
        for (const auto& p : tb.paragraphs) write_paragraph_xml(w, p, tb.default_run);
    } else if (!tb.runs.empty()) {
        DeckParagraphSpec p{};
        p.alignment = tb.alignment;
        p.bullet = tb.bullet;
        p.runs = tb.runs;
        write_paragraph_xml(w, p, tb.default_run);
    } else if (!tb.text.empty()) {
        Text rem = tb.text;
        for (;;) {
            auto nl = rem.find('\n');
            Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            DeckParagraphSpec p{};
            p.alignment = tb.alignment;
            p.bullet = tb.bullet;
            p.text = line;
            write_paragraph_xml(w, p, tb.default_run);
            if (nl == Text::npos) break;
            rem = rem.substr(nl + 1);
        }
    } else {
        DeckParagraphSpec p{};
        p.alignment = tb.alignment;
        p.bullet = tb.bullet;
        write_paragraph_xml(w, p, tb.default_run);
    }
    w << "</" << tag << ">";
}

// Helper: replace a single byte span in XML.
inline auto splice_xml(Environment& env, Text xml, std::size_t start, std::size_t end,
                       Text replacement, Blob& out_blob, Cancel cancel, bool skip_validate = false) noexcept -> Expected<void> {
    if (start > end || end > xml.size()) return std::unexpected(InternalError::InvalidXml);
    const auto retained = xml.size() - (end - start);
    const auto limit = opc::Limits{}.max_part_bytes;
    if (retained > limit || replacement.size() > limit - retained) return std::unexpected(InternalError::SecurityLimit);
    const auto size = retained + replacement.size();
    auto b = env.blobs.assemble_unindexed(size, [&](std::byte* dst) -> Expected<void> {
        if (start) std::memcpy(dst, xml.data(), start);
        if (!replacement.empty()) std::memcpy(dst + start, replacement.data(), replacement.size());
        if (end < xml.size()) std::memcpy(dst + start + replacement.size(), xml.data() + end, xml.size() - end);
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (skip_validate) return {};
        return opc::validate_xml(env.memory, Text(reinterpret_cast<const char*>(dst), size), {.cancel = cancel});
    }, Budget::private_chunks);
    if (!b) return std::unexpected(b.error());
    out_blob = std::move(*b);
    return {};
}

// Fast UTF-8 + XML 1.0 character legality check (no full Expat re-parse).
inline bool is_valid_xml_utf8_text(Text s) noexcept {
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char b0 = static_cast<unsigned char>(s[i]);
        if (b0 < 0x20u) {
            if (b0 != '\t' && b0 != '\r' && b0 != '\n') return false;
            ++i;
            continue;
        }
        if (b0 < 0x80u) { ++i; continue; }
        uint32_t cp = 0;
        std::size_t len = 0;
        if ((b0 & 0xE0u) == 0xC0u) {
            if (i + 1 >= s.size() || b0 < 0xC2u) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            if ((b1 & 0xC0u) != 0x80u) return false;
            cp = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            len = 2;
        } else if ((b0 & 0xF0u) == 0xE0u) {
            if (i + 2 >= s.size()) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false;
            cp = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            len = 3;
        } else if ((b0 & 0xF8u) == 0xF0u) {
            if (i + 3 >= s.size() || b0 > 0xF4u) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
            const unsigned char b3 = static_cast<unsigned char>(s[i + 3]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            cp = ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
            len = 4;
        } else {
            return false;
        }
        if (cp == 0xFFFEu || cp == 0xFFFFu) return false;
        i += len;
    }
    return true;
}

// Helper: insert XML fragment inside <p:spTree> before </p:spTree>.
inline auto append_to_sp_tree(Environment& env, const SlideShapeTree& tree, Text fragment,
                              Blob& out_blob, Cancel cancel, bool skip_validate = false) noexcept -> Expected<void> {
    if (!tree.has_sp_tree) return std::unexpected(InternalError::InvalidXml);
    if (!tree.sp_tree_self_closing)
        return splice_xml(env, tree.xml, tree.sp_tree_inner_end, tree.sp_tree_inner_end,
                          fragment, out_blob, cancel, skip_validate);
    if (tree.sp_tree_end < 2 || tree.xml[tree.sp_tree_end - 2] != '/')
        return std::unexpected(InternalError::InvalidXml);
    Writer w(env);
    w << ">" << fragment << "</";
    write_qname(w, tree.pres_prefix, "spTree");
    w << ">";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    return splice_xml(env, tree.xml, tree.sp_tree_end - 2, tree.sp_tree_end,
                      w.text(), out_blob, cancel, skip_validate);
}

// Resolve a shape locator against a slide (with optional slide_locator override).
auto resolve_slide_and_shape(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                    const PresentationInfo& info, Text opt_slide_loc, Text shape_loc,
                                    uint32_t& out_slide_idx, Text& out_slide_uri, Blob& out_slide_blob,
                                    SlideShapeTree& out_tree, int32_t& out_node_idx,
                                    Cancel cancel) noexcept -> Expected<void>;

struct EnumeratedLayout {
    uint32_t master_index{};
    uint32_t layout_index{};
    bool has_layout_id{};
    uint32_t layout_id{};
    Text uri{};
    Text name{};
    Text type_attr{};
    Text kind{};
};

struct MasterMeta {
    uint32_t master_index{};
    bool has_master_id{};
    uint32_t master_id{};
    Text uri{};
    Text name{};
    Text theme_uri{};
};

// Implemented in Slides.cpp and shared with master/layout/theme write operations.
auto enumerate_masters_and_layouts(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                   const PresentationInfo& info, Vec<MasterMeta>& masters,
                                   Vec<EnumeratedLayout>& layouts, Cancel cancel) noexcept -> Expected<void>;

// Recompute <p:cxnSp> xfrm for any connectors bound to shapes in the given set.
// Implemented in ShapesLayout.cpp and reusable by alignment/grouping/geometry operations.
auto refresh_bound_connectors_xml(Environment& env, Text slide_xml, Cancel cancel) noexcept -> Expected<Blob>;

// Shared text replacement on a single XML string (returns replaced count and updated XML blob).
auto replace_text_in_xml(Environment& env, Text xml, Text old_text, Text new_text,
                         bool match_case, bool whole_word, bool restrict_range,
                         std::size_t range_start, std::size_t range_end,
                         uint32_t& out_count, Blob& out_blob, bool apply_edits,
                         Cancel cancel) noexcept -> Expected<void>;

// Shared image resolver (accepts registered media URI or local UTF-8 path).
auto resolve_deck_image_media(Document& doc, HybridTxEngine* writer, StagedOp& staged,
                              SlabArena& arena, ContentTypes& ct, bool& ct_dirty,
                              Vec<RelEntry>& slide_rels, bool& rels_dirty,
                              Text slide_uri, Text source_resource,
                              Text& out_rid, Text& out_media_uri,
                              uint32_t& out_px_w, uint32_t& out_px_h,
                              Cancel cancel) noexcept -> Expected<void>;

// Shared PresentationML timing-tree helpers implemented in ReviewDelivery.cpp.
struct DeckMediaTimingOptions {
    uint32_t shape_id{};
    bool is_video{};
    int32_t volume_pct100k{80000};
    bool auto_play{};
    bool loop{};
    bool muted{};
    bool full_screen{};
    bool show_when_stopped{true};
};

auto insert_slide_media_timing_node(Environment& env, Text slide_xml,
                                    const DeckMediaTimingOptions& opt,
                                    Blob& out_xml, Cancel cancel) noexcept -> Expected<void>;

auto prune_slide_timing_for_shapes(Environment& env, Text slide_xml,
                                   std::span<const uint32_t> removed_ids,
                                   Blob& out_xml, uint32_t& out_removed_count,
                                   Cancel cancel) noexcept -> Expected<bool>;

} // namespace ox::deck_detail

namespace ox {
// Self-invalidating per-Document presentation cache for O(1) slide append and
// slide URI lookup. Keyed by PackageRoot*, part count, and exact part generations.
struct Document::DeckCache {
    struct SlideEntry {
        uint32_t id{};
        Text uri{};
    };
    Environment& env;
    SlabArena arena;
    const PackageRoot* parts_ptr{};
    std::size_t part_count{};
    bool has_root_rels{};
    std::size_t root_rels_idx{};
    uint64_t root_rels_gen{};
    std::size_t pres_idx{};
    uint64_t pres_gen{};
    std::size_t prels_idx{};
    uint64_t prels_gen{};
    std::size_t ct_idx{};
    uint64_t ct_gen{};
    bool strict{};
    bool has_sld_id_lst{};
    bool sld_id_lst_self_closing{};
    Text pres_uri{};
    Text pres_prefix{};
    Text prels_uri{};
    Text default_layout_uri{};
    uint32_t max_slide_id{255};
    uint32_t max_rid_num{};
    uint32_t next_slide_num{1};
    Vec<SlideEntry> slides;
    RowIndex ids{env.memory};

    explicit DeckCache(Environment& e) noexcept
        : env(e), arena(e.memory, Budget::staging), slides(e.memory, Budget::staging) {}

    bool valid_for(const PackageRoot* parts) const noexcept {
        if (!parts || parts != parts_ptr || parts->items.size() != part_count) return false;
        if (has_root_rels) {
            if (root_rels_idx >= part_count || parts->items[root_rels_idx].generation != root_rels_gen ||
                !deck_detail::eq_ascii(parts->items[root_rels_idx].key.text(), "_rels/.rels"))
                return false;
        } else if (parts->find("_rels/.rels")) {
            return false;
        }
        if (pres_idx >= part_count || parts->items[pres_idx].generation != pres_gen ||
            !deck_detail::eq_ascii(parts->items[pres_idx].key.text(), pres_uri))
            return false;
        if (prels_idx >= part_count || parts->items[prels_idx].generation != prels_gen ||
            !deck_detail::eq_ascii(parts->items[prels_idx].key.text(), prels_uri))
            return false;
        if (ct_idx >= part_count || parts->items[ct_idx].generation != ct_gen ||
            !deck_detail::eq_ascii(parts->items[ct_idx].key.text(), "[Content_Types].xml"))
            return false;
        if (!default_layout_uri.empty() && !parts->find(default_layout_uri)) return false;
        return true;
    }

    auto resolve_slide_locator(Text loc, uint32_t& out_idx) noexcept -> Expected<void> {
        if (loc.empty()) return std::unexpected(InternalError::InvalidArgument);
        auto by_id = [&](uint32_t target_id) -> Expected<void> {
            if (auto r = ids.sync(slides.size(), [&](auto i) { return slides[i].id; },
                    [&](auto a, auto b) { return slides[a].id == slides[b].id; }); !r) return r;
            out_idx = ids.find(target_id, [&](auto i) { return slides[i].id == target_id; });
            if (out_idx == UINT32_MAX) return std::unexpected(InternalError::Stale);
            return {};
        };
        auto by_idx = [&](uint32_t idx) -> Expected<void> {
            if (idx >= slides.size()) return std::unexpected(InternalError::Stale);
            out_idx = idx;
            return {};
        };
        if (deck_detail::starts_with_ascii(loc, "slide:")) {
            uint32_t idx = 0;
            if (!deck_detail::parse_u32(loc.substr(6), idx)) return std::unexpected(InternalError::InvalidArgument);
            return by_idx(idx);
        }
        if (deck_detail::starts_with_ascii(loc, "slide_id:")) {
            uint32_t id = 0;
            if (!deck_detail::parse_u32(loc.substr(9), id)) return std::unexpected(InternalError::InvalidArgument);
            return by_id(id);
        }
        if (deck_detail::starts_with_ascii(loc, "id:")) {
            uint32_t id = 0;
            if (!deck_detail::parse_u32(loc.substr(3), id)) return std::unexpected(InternalError::InvalidArgument);
            return by_id(id);
        }
        if ((loc[0] == 'S' || loc[0] == 's') && loc.size() >= 2 && loc[1] >= '0' && loc[1] <= '9') {
            uint32_t ord = 0;
            if (!deck_detail::parse_u32(loc.substr(1), ord) || ord == 0)
                return std::unexpected(InternalError::InvalidArgument);
            return by_idx(ord - 1);
        }
        uint32_t idx = 0;
        if (!deck_detail::parse_u32(loc, idx)) return std::unexpected(InternalError::InvalidArgument);
        return by_idx(idx);
    }
};
} // namespace ox
#endif // OPENXML_ENABLE_DECK
