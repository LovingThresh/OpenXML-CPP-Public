#ifndef OPENXML_CORE_DOMERROR_HPP
#define OPENXML_CORE_DOMERROR_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace openxml::core {

/// Error codes for non-throwing L0 DOM and streaming operations.
enum class DomErrorCode {
    AlreadyHasParent,
    WouldCreateCycle,
    ReferenceNotChild,
    LeafCannotHaveChildren,
    IndexOutOfRange,
    InvalidXml,
    NoParent,
    NamespaceConflict,
    InvalidUtf8,
    InvalidXmlChar,
    InvalidState,
    IoError,
    ResourceLimitExceeded,
    Cancelled,
};

[[nodiscard]] inline auto ToString(DomErrorCode code) noexcept -> std::string_view {
    switch (code) {
    case DomErrorCode::AlreadyHasParent:
        return "AlreadyHasParent";
    case DomErrorCode::WouldCreateCycle:
        return "WouldCreateCycle";
    case DomErrorCode::ReferenceNotChild:
        return "ReferenceNotChild";
    case DomErrorCode::LeafCannotHaveChildren:
        return "LeafCannotHaveChildren";
    case DomErrorCode::IndexOutOfRange:
        return "IndexOutOfRange";
    case DomErrorCode::InvalidXml:
        return "InvalidXml";
    case DomErrorCode::NoParent:
        return "NoParent";
    case DomErrorCode::NamespaceConflict:
        return "NamespaceConflict";
    case DomErrorCode::InvalidUtf8:
        return "InvalidUtf8";
    case DomErrorCode::InvalidXmlChar:
        return "InvalidXmlChar";
    case DomErrorCode::InvalidState:
        return "InvalidState";
    case DomErrorCode::IoError:
        return "IoError";
    case DomErrorCode::ResourceLimitExceeded:
        return "ResourceLimitExceeded";
    case DomErrorCode::Cancelled:
        return "Cancelled";
    }
    return "Unknown";
}

/// Header-only error value type for DOM and streaming I/O operations.
struct DomError {
    DomErrorCode code{DomErrorCode::InvalidXml};
    std::string message;

    DomError() = default;

    DomError(DomErrorCode errorCode, std::string errorMessage = {})
        : code(errorCode), message(std::move(errorMessage)) {}

    constexpr operator DomErrorCode() const noexcept { return code; }

    friend auto operator==(const DomError& lhs, const DomError& rhs) -> bool {
        return lhs.code == rhs.code && lhs.message == rhs.message;
    }

    friend constexpr auto operator==(const DomError& lhs, DomErrorCode rhs) noexcept -> bool { return lhs.code == rhs; }

    friend constexpr auto operator==(DomErrorCode lhs, const DomError& rhs) noexcept -> bool { return lhs == rhs.code; }

    static constexpr DomErrorCode AlreadyHasParent = DomErrorCode::AlreadyHasParent;
    static constexpr DomErrorCode WouldCreateCycle = DomErrorCode::WouldCreateCycle;
    static constexpr DomErrorCode ReferenceNotChild = DomErrorCode::ReferenceNotChild;
    static constexpr DomErrorCode LeafCannotHaveChildren = DomErrorCode::LeafCannotHaveChildren;
    static constexpr DomErrorCode IndexOutOfRange = DomErrorCode::IndexOutOfRange;
    static constexpr DomErrorCode InvalidXml = DomErrorCode::InvalidXml;
    static constexpr DomErrorCode NoParent = DomErrorCode::NoParent;
    static constexpr DomErrorCode NamespaceConflict = DomErrorCode::NamespaceConflict;
    static constexpr DomErrorCode InvalidUtf8 = DomErrorCode::InvalidUtf8;
    static constexpr DomErrorCode InvalidXmlChar = DomErrorCode::InvalidXmlChar;
    static constexpr DomErrorCode InvalidState = DomErrorCode::InvalidState;
    static constexpr DomErrorCode IoError = DomErrorCode::IoError;
    static constexpr DomErrorCode ResourceLimitExceeded = DomErrorCode::ResourceLimitExceeded;
    static constexpr DomErrorCode Cancelled = DomErrorCode::Cancelled;
};

namespace detail {

[[nodiscard]] inline auto ValidateXmlText(std::string_view text) -> std::optional<DomError> {
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
    const std::size_t len = text.size();
    std::size_t i = 0;

    while (i < len) {
        std::uint32_t cp = 0;
        const std::uint8_t b0 = bytes[i];
        if (b0 < 0x80) {
            cp = b0;
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= len) {
                return DomError{DomErrorCode::InvalidUtf8, "Truncated 2-byte UTF-8 sequence"};
            }
            const std::uint8_t b1 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) {
                return DomError{DomErrorCode::InvalidUtf8, "Invalid UTF-8 continuation byte"};
            }
            cp = (static_cast<std::uint32_t>(b0 & 0x1F) << 6) | static_cast<std::uint32_t>(b1 & 0x3F);
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= len) {
                return DomError{DomErrorCode::InvalidUtf8, "Truncated 3-byte UTF-8 sequence"};
            }
            const std::uint8_t b1 = bytes[i + 1];
            const std::uint8_t b2 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) {
                return DomError{DomErrorCode::InvalidUtf8, "Invalid UTF-8 continuation byte"};
            }
            if (b0 == 0xE0 && b1 < 0xA0) {
                return DomError{DomErrorCode::InvalidUtf8, "Overlong 3-byte UTF-8 sequence"};
            }
            if (b0 == 0xED && b1 >= 0xA0) {
                return DomError{DomErrorCode::InvalidUtf8, "UTF-16 surrogate code point in UTF-8"};
            }
            cp = (static_cast<std::uint32_t>(b0 & 0x0F) << 12) | (static_cast<std::uint32_t>(b1 & 0x3F) << 6) |
                 static_cast<std::uint32_t>(b2 & 0x3F);
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= len) {
                return DomError{DomErrorCode::InvalidUtf8, "Truncated 4-byte UTF-8 sequence"};
            }
            const std::uint8_t b1 = bytes[i + 1];
            const std::uint8_t b2 = bytes[i + 2];
            const std::uint8_t b3 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
                return DomError{DomErrorCode::InvalidUtf8, "Invalid UTF-8 continuation byte"};
            }
            if (b0 == 0xF0 && b1 < 0x90) {
                return DomError{DomErrorCode::InvalidUtf8, "Overlong 4-byte UTF-8 sequence"};
            }
            if (b0 == 0xF4 && b1 > 0x8F) {
                return DomError{DomErrorCode::InvalidUtf8, "UTF-8 code point exceeds U+10FFFF"};
            }
            cp = (static_cast<std::uint32_t>(b0 & 0x07) << 18) | (static_cast<std::uint32_t>(b1 & 0x3F) << 12) |
                 (static_cast<std::uint32_t>(b2 & 0x3F) << 6) | static_cast<std::uint32_t>(b3 & 0x3F);
            i += 4;
        } else {
            return DomError{DomErrorCode::InvalidUtf8, "Invalid UTF-8 leading byte"};
        }

        const bool validXmlChar = (cp == 0x09U) || (cp == 0x0AU) || (cp == 0x0DU) || (cp >= 0x20U && cp <= 0xD7FFU) ||
                                  (cp >= 0xE000U && cp <= 0xFFFDU) || (cp >= 0x10000U && cp <= 0x10FFFFU);
        if (!validXmlChar) {
            return DomError{DomErrorCode::InvalidXmlChar, "Text contains forbidden XML 1.0 character"};
        }
    }

    return std::nullopt;
}

[[nodiscard]] inline auto IsValidXmlNcName(std::string_view name) noexcept -> bool {
    if (name.empty()) {
        return false;
    }
    const auto first = static_cast<unsigned char>(name.front());
    if (first < 0x80) {
        const bool okFirst = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') || first == '_';
        if (!okFirst) {
            return false;
        }
    }
    for (std::size_t i = 1; i < name.size(); ++i) {
        const auto ch = static_cast<unsigned char>(name[i]);
        if (ch < 0x80) {
            const bool ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                            ch == '_' || ch == '-' || ch == '.';
            if (!ok) {
                return false;
            }
        }
    }
    return !ValidateXmlText(name).has_value();
}

}  // namespace detail

}  // namespace openxml::core

#endif  // OPENXML_CORE_DOMERROR_HPP
