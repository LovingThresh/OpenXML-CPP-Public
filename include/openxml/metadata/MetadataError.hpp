#ifndef OPENXML_METADATA_METADATAERROR_HPP
#define OPENXML_METADATA_METADATAERROR_HPP

#include <cstdint>
#include <string>
#include <string_view>

namespace openxml::metadata {

/// Error codes for metadata and registry queries.
enum class MetadataErrorCode : std::uint8_t {
    UnknownElement = 0,
    UnknownAttribute = 1,
    UnknownEnumLiteral = 2,
    UnknownPartType = 3,
    VersionMismatch = 4,
    InvalidOperation = 5,
};

/// Convert MetadataErrorCode to a stable string name.
[[nodiscard]] constexpr auto ToString(MetadataErrorCode code) noexcept -> std::string_view {
    switch (code) {
    case MetadataErrorCode::UnknownElement:
        return "UnknownElement";
    case MetadataErrorCode::UnknownAttribute:
        return "UnknownAttribute";
    case MetadataErrorCode::UnknownEnumLiteral:
        return "UnknownEnumLiteral";
    case MetadataErrorCode::UnknownPartType:
        return "UnknownPartType";
    case MetadataErrorCode::VersionMismatch:
        return "VersionMismatch";
    case MetadataErrorCode::InvalidOperation:
        return "InvalidOperation";
    default:
        return "Unknown";
    }
}

/// Owning error value returned by metadata, registry, and enum-parsing APIs.
struct MetadataError {
    MetadataErrorCode code{MetadataErrorCode::UnknownElement};
    std::string message;
    std::string input;

    friend auto operator==(const MetadataError&, const MetadataError&) -> bool = default;
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::MetadataError;
using openxml::metadata::MetadataErrorCode;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_METADATAERROR_HPP
