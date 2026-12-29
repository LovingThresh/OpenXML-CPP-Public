#pragma once
#include "ox/Package.hpp"

namespace ox::opc {
using Text = std::string_view;
inline constexpr Text package_ns = "http://schemas.microsoft.com/office/2006/xmlPackage";
inline constexpr Text types_ns = "http://schemas.openxmlformats.org/package/2006/content-types";
inline constexpr Text types_name = "[Content_Types].xml";
inline constexpr Text word_ns = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
inline constexpr Text sheet_ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
inline constexpr Text strict_word = "http://purl.oclc.org/ooxml/wordprocessingml/main";
inline constexpr Text strict_sheet = "http://purl.oclc.org/ooxml/spreadsheetml/main";
inline constexpr auto invalid_xml = std::unexpected(InternalError::InvalidXml);
inline constexpr auto exceeded = std::unexpected(InternalError::BudgetExceeded);
inline constexpr auto unsafe = std::unexpected(InternalError::SecurityLimit);
inline constexpr auto cancelled = std::unexpected(InternalError::Cancelled);
inline constexpr Text whitespace = " \r\n\t";

struct Output {
    String buf;
    bool good{true};
    explicit Output(EnvAllocator& a) noexcept : buf(a, Budget::staging) {}
    Output& operator<<(Text value) noexcept {
        if (good && !buf.append(std::span(value))) good = false;
        return *this;
    }
    Output& quoted(Text value) noexcept {
        for (char c : value) {
            if (!good) break;
            if (c == '&') *this << "&amp;";
            else if (c == '<') *this << "&lt;";
            else if (c == '"') *this << "&quot;";
            else if (c == '\n') *this << "&#10;";
            else if (c == '\r') *this << "&#13;";
            else if (c == '\t') *this << "&#9;";
            else *this << Text(&c, 1);
        }
        return *this;
    }
    Text text() const noexcept { return buf.size() ? Text(buf.data(), buf.size()) : Text{}; }
    Expected<Blob> freeze(BlobStore& store) const noexcept {
        if (!good) return exceeded;
        return store.copy(text());
    }
};

inline bool xml_type(Text t) noexcept {
    return t.ends_with("+xml") || t == "application/xml" || t == "text/xml";
}
inline bool binary_type(Text t) noexcept {
    return !xml_type(t) && !t.empty() && t.find('/') != Text::npos;
}
inline bool equal_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c+32 : int(c); };
    for (std::size_t i = 0; i < a.size(); ++i) if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

auto inspect_xml_baseline(BlobStore& store, Text uri, Text xml, Cancel cancel,
                          Blob& baseline_out, Blob* word_index_out = nullptr,
                          std::size_t word_index_cap = 0) noexcept -> Expected<void>;
auto unpack_compressed(EnvAllocator& alloc, const RawCompressed& c, Vec<std::byte>& scratch,
                       Cancel cancel) noexcept -> Expected<Bytes>;
auto original_baseline(const Part&, BlobStore&, Cancel) noexcept -> Expected<Blob>;
auto inspect_xml_clean(EnvAllocator&, Text uri, Text xml, Cancel, bool& clean_out) noexcept -> Expected<void>;

inline constexpr std::uint8_t kInspectHasAttrs = 1u << 0;
inline constexpr std::uint8_t kInspectHasReqAttr = 1u << 1;
inline constexpr std::uint8_t kInspectHasReqChild = 1u << 2;
inline constexpr std::uint8_t kInspectHasChildRules = 1u << 3;

struct InspectAncestor {
    const void* entry{};
    std::uint32_t name_off{};
    std::uint32_t name_len{};
    std::uint32_t ordinal{};
    std::uint32_t children{};
    std::uint8_t flags{};
    bool pooled{};
};

struct InspectCallbacks {
    void* ctx{};
    std::uint8_t (*classify)(void* ctx, Text expanded_name, const void** out_entry) noexcept {};
    Expected<void> (*on_start)(void* ctx, const Event& ev, const void* entry,
                               const InspectAncestor* stack, std::size_t depth,
                               const String& pool, const String& overflow_names,
                               Text (*lookup_ns)(void*, Text) noexcept, void* pull_ctx) noexcept {};
    Expected<void> (*on_end)(void* ctx, const Event& ev, const void* entry,
                             const InspectAncestor* stack, std::size_t depth,
                             const String& pool, const String& overflow_names) noexcept {};
};

auto inspect_xml_stream(EnvAllocator& alloc, Text xml, const Limits& limits,
                        bool always_notify, const InspectCallbacks& cb) noexcept -> Expected<void>;
} // namespace ox::opc
