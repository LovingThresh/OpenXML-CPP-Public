#pragma once

/// @file XmlEscape.hpp
/// @brief Shared XML character-escaping helpers used by the serializer.
///
/// Must be kept as a lightweight, header-only utility included by both
/// OpenXmlElement.cpp (attribute values) and OpenXmlLeafElement.cpp (text
/// content) without introducing circular dependencies.

#include <ostream>
#include <string>
#include <string_view>

namespace openxml::internal {

/// Write `text` to `os` with all XML special characters escaped.
///
/// Escapes:   &  →  &amp;
///            <  →  &lt;
///            >  →  &gt;
///            "  →  &quot;   (required inside double-quoted attribute values)
///            '  →  &apos;   (required inside single-quoted attribute values)
///
/// Both attribute values and element text content are safe to pass here.
///
/// Implementation notes: scans for special characters and bulk-copies the
/// runs between them (os.write) instead of emitting one ostream op per
/// character — the parse/save hot loop runs this for every text node.
inline void EscapeXmlTo(std::ostream& os, std::string_view text) {
    static constexpr std::string_view kSpecial = "&<>\"'";
    const std::size_t first = text.find_first_of(kSpecial);
    if (first == std::string_view::npos) {
        os.write(text.data(), static_cast<std::streamsize>(text.size()));
        return;
    }
    std::size_t runStart = 0;
    for (std::size_t i = first; i < text.size(); ++i) {
        const char c = text[i];
        const char* escape = nullptr;
        switch (c) {
        case '&':  escape = "&amp;";  break;
        case '<':  escape = "&lt;";   break;
        case '>':  escape = "&gt;";   break;
        case '"':  escape = "&quot;"; break;
        case '\'': escape = "&apos;"; break;
        default:   continue;
        }
        if (i > runStart) {
            os.write(text.data() + runStart, static_cast<std::streamsize>(i - runStart));
        }
        os << escape;
        runStart = i + 1;
    }
    if (runStart < text.size()) {
        os.write(text.data() + runStart, static_cast<std::streamsize>(text.size() - runStart));
    }
}

/// Convenience overload returning an escaped `std::string`.
inline auto EscapeXml(std::string_view text) -> std::string {
    std::string result;
    result.reserve(text.size() + text.size() / 4);  // rough upper bound
    for (const char c : text) {
        switch (c) {
        case '&':  result += "&amp;";  break;
        case '<':  result += "&lt;";   break;
        case '>':  result += "&gt;";   break;
        case '"':  result += "&quot;"; break;
        case '\'': result += "&apos;"; break;
        default:   result += c;        break;
        }
    }
    return result;
}

/// Bulk-copy escape into a std::string (the serializer fast path — string
/// append avoids ostream virtual dispatch entirely).
///
/// Large-plain-text fast path: scan once with find_first_of (memchr-backed) for
/// the first special char. For text with no escapes needed (the common case for
/// big text runs), the whole run is appended with a single memcpy instead of a
/// per-character loop. If a special char exists, escape from that point on —
/// behaviour is identical to the previous loop.
inline void EscapeXmlTo(std::string& out, std::string_view text) {
    static constexpr std::string_view kSpecial = "&<>\"'";
    const std::size_t first = text.find_first_of(kSpecial);
    if (first == std::string_view::npos) {
        out.append(text);
        return;
    }
    std::size_t runStart = 0;
    for (std::size_t i = first; i < text.size(); ++i) {
        const char c = text[i];
        const char* escape = nullptr;
        switch (c) {
        case '&':  escape = "&amp;";  break;
        case '<':  escape = "&lt;";   break;
        case '>':  escape = "&gt;";   break;
        case '"':  escape = "&quot;"; break;
        case '\'': escape = "&apos;"; break;
        default:   continue;
        }
        if (i > runStart) {
            out.append(text.data() + runStart, i - runStart);
        }
        out += escape;
        runStart = i + 1;
    }
    if (runStart < text.size()) {
        out.append(text.data() + runStart, text.size() - runStart);
    }
}

}  // namespace openxml::internal
