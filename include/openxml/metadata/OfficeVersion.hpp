#ifndef OPENXML_METADATA_OFFICEVERSION_HPP
#define OPENXML_METADATA_OFFICEVERSION_HPP

#include <cstdint>
#include <string_view>

namespace openxml::metadata {

/// Office version enumeration
///
/// Represents the Office version where an OpenXML element was first supported.
/// Used for version compatibility checking and validation.
enum class OfficeVersion : uint8_t {
    /// Office 2007 (OpenXML 1.0)
    Office2007 = 0,

    /// Office 2010 (OpenXML 2.0)
    Office2010 = 1,

    /// Office 2013 (OpenXML 2.5)
    Office2013 = 2,

    /// Office 2016 (OpenXML 3.0)
    Office2016 = 3,

    /// Office 2019
    Office2019 = 4,

    /// Office 2021
    Office2021 = 5,

    /// Microsoft 365 (continuous updates)
    Microsoft365 = 6,
};

/// Get version name
///
/// @param version Office version
/// @return Version name string
constexpr std::string_view GetVersionName(OfficeVersion version) {
    switch (version) {
    case OfficeVersion::Office2007:
        return "Office 2007";
    case OfficeVersion::Office2010:
        return "Office 2010";
    case OfficeVersion::Office2013:
        return "Office 2013";
    case OfficeVersion::Office2016:
        return "Office 2016";
    case OfficeVersion::Office2019:
        return "Office 2019";
    case OfficeVersion::Office2021:
        return "Office 2021";
    case OfficeVersion::Microsoft365:
        return "Microsoft 365";
    default:
        return "Unknown";
    }
}

/// EnumMetadata-compatible XML/version literal converter (returns empty for out-of-range ordinals).
[[nodiscard]] constexpr std::string_view ToString(OfficeVersion version) noexcept {
    switch (version) {
    case OfficeVersion::Office2007:
        return "Office2007";
    case OfficeVersion::Office2010:
        return "Office2010";
    case OfficeVersion::Office2013:
        return "Office2013";
    case OfficeVersion::Office2016:
        return "Office2016";
    case OfficeVersion::Office2019:
        return "Office2019";
    case OfficeVersion::Office2021:
        return "Office2021";
    case OfficeVersion::Microsoft365:
        return "Microsoft365";
    default:
        return {};
    }
}

/// Check if version is compatible
///
/// @param required Minimum version required by element
/// @param target Target Office version
/// @return Returns true if target version >= required version
constexpr bool IsVersionCompatible(OfficeVersion required, OfficeVersion target) {
    return static_cast<uint8_t>(target) >= static_cast<uint8_t>(required);
}

/// Office file format version bitflags (mirrors C# OpenXML SDK FileFormatVersions).
enum class FileFormatVersions : uint32_t {
    None = 0,
    Office2007 = 1u << 0,
    Office2010 = 1u << 1,
    Office2013 = 1u << 2,
    Office2016 = 1u << 3,
    Office2019 = 1u << 4,
    Office2021 = 1u << 5,
    Microsoft365 = 1u << 6,
    All = Office2007 | Office2010 | Office2013 | Office2016 | Office2019 | Office2021 | Microsoft365,
};

[[nodiscard]] constexpr auto operator|(FileFormatVersions lhs, FileFormatVersions rhs) noexcept -> FileFormatVersions {
    return static_cast<FileFormatVersions>(static_cast<uint32_t>(lhs) | static_cast<uint32_t>(rhs));
}

[[nodiscard]] constexpr auto operator&(FileFormatVersions lhs, FileFormatVersions rhs) noexcept -> FileFormatVersions {
    return static_cast<FileFormatVersions>(static_cast<uint32_t>(lhs) & static_cast<uint32_t>(rhs));
}

[[nodiscard]] constexpr auto operator^(FileFormatVersions lhs, FileFormatVersions rhs) noexcept -> FileFormatVersions {
    return static_cast<FileFormatVersions>(static_cast<uint32_t>(lhs) ^ static_cast<uint32_t>(rhs));
}

[[nodiscard]] constexpr auto operator~(FileFormatVersions value) noexcept -> FileFormatVersions {
    return static_cast<FileFormatVersions>(~static_cast<uint32_t>(value)) & FileFormatVersions::All;
}

constexpr auto operator|=(FileFormatVersions& lhs, FileFormatVersions rhs) noexcept -> FileFormatVersions& {
    lhs = lhs | rhs;
    return lhs;
}

constexpr auto operator&=(FileFormatVersions& lhs, FileFormatVersions rhs) noexcept -> FileFormatVersions& {
    lhs = lhs & rhs;
    return lhs;
}

/// Return true when all bits of `flag` are present in `value` (and `flag != None`).
[[nodiscard]] constexpr auto HasFlag(FileFormatVersions value, FileFormatVersions flag) noexcept -> bool {
    const auto flagBits = static_cast<uint32_t>(flag);
    return flagBits != 0 && (static_cast<uint32_t>(value) & flagBits) == flagBits;
}

/// Alias for HasFlag (mirrors .NET FileFormatVersions.Includes).
[[nodiscard]] constexpr auto Includes(FileFormatVersions value, FileFormatVersions flag) noexcept -> bool {
    return HasFlag(value, flag);
}

/// Convert single OfficeVersion ordinal to its corresponding FileFormatVersions bitflag.
[[nodiscard]] constexpr auto ToFileFormatVersion(OfficeVersion version) noexcept -> FileFormatVersions {
    const auto ordinal = static_cast<uint8_t>(version);
    if (ordinal > static_cast<uint8_t>(OfficeVersion::Microsoft365)) {
        return FileFormatVersions::None;
    }
    return static_cast<FileFormatVersions>(1u << ordinal);
}

/// Return bitflags containing `minVersion` and every subsequent Office version.
[[nodiscard]] constexpr auto AndLater(OfficeVersion minVersion) noexcept -> FileFormatVersions {
    const auto ordinal = static_cast<uint8_t>(minVersion);
    if (ordinal > static_cast<uint8_t>(OfficeVersion::Microsoft365)) {
        return FileFormatVersions::None;
    }
    const uint32_t mask = static_cast<uint32_t>(FileFormatVersions::All) & ~((1u << ordinal) - 1u);
    return static_cast<FileFormatVersions>(mask);
}

/// Return bitflags containing `minVersion` and every subsequent Office version.
[[nodiscard]] constexpr auto AndLater(FileFormatVersions minVersion) noexcept -> FileFormatVersions {
    const auto bits = static_cast<uint32_t>(minVersion) & static_cast<uint32_t>(FileFormatVersions::All);
    if (bits == 0) {
        return FileFormatVersions::None;
    }
    for (uint32_t i = 0; i <= static_cast<uint32_t>(OfficeVersion::Microsoft365); ++i) {
        if ((bits & (1u << i)) != 0) {
            return static_cast<FileFormatVersions>(static_cast<uint32_t>(FileFormatVersions::All) & ~((1u << i) - 1u));
        }
    }
    return FileFormatVersions::None;
}

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::AndLater;
using openxml::metadata::FileFormatVersions;
using openxml::metadata::HasFlag;
using openxml::metadata::Includes;
using openxml::metadata::OfficeVersion;
using openxml::metadata::ToFileFormatVersion;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_OFFICEVERSION_HPP
