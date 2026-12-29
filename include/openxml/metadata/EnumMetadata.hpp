#ifndef OPENXML_METADATA_ENUMMETADATA_HPP
#define OPENXML_METADATA_ENUMMETADATA_HPP

#include <concepts>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "MetadataError.hpp"
#include "OfficeVersion.hpp"

namespace openxml::metadata {

/// Metadata describing a single enumerator value and its XML literal.
template <typename E>
struct EnumValueInfo {
    E Value{};
    std::string_view XmlName;
    FileFormatVersions AvailableIn{FileFormatVersions::All};

    friend constexpr auto operator==(const EnumValueInfo&, const EnumValueInfo&) noexcept -> bool = default;
};

/// Customization point for enum metadata.
///
/// Users or generated headers may specialize `EnumTraits<E>` with:
/// - `static auto Values() -> std::span<const EnumValueInfo<E>>` (or `GetValues()`)
/// - optionally `static auto TryParse(std::string_view) -> std::optional<E>` or `std::expected<E, MetadataError>`
template <typename E, typename Enable = void>
struct EnumTraits {};

namespace detail {

template <typename E>
concept HasEnumTraitsGetValues = requires {
    { EnumTraits<E>::GetValues() } -> std::convertible_to<std::span<const EnumValueInfo<E>>>;
};

template <typename E>
concept HasEnumTraitsValues = requires {
    { EnumTraits<E>::Values() } -> std::convertible_to<std::span<const EnumValueInfo<E>>>;
};

template <typename E>
concept HasAdlOpenXmlEnumValues = requires {
    { OpenXmlEnumValues(std::type_identity<E>{}) } -> std::convertible_to<std::span<const EnumValueInfo<E>>>;
};

template <typename E>
concept HasAdlToString = requires(E value) {
    { ToString(value) } -> std::convertible_to<std::string_view>;
};

template <typename E>
concept HasEnumTraitsTryParse = requires(std::string_view str) { EnumTraits<E>::TryParse(str); };

}  // namespace detail

/// Header-only reflection and parsing facade for OpenXML enum types.
struct EnumMetadata {
    /// Return all known enumerator values and XML literals for enum `E`.
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] static auto GetValues() -> std::span<const EnumValueInfo<E>> {
        if constexpr (detail::HasEnumTraitsGetValues<E>) {
            return EnumTraits<E>::GetValues();
        } else if constexpr (detail::HasEnumTraitsValues<E>) {
            return EnumTraits<E>::Values();
        } else if constexpr (detail::HasAdlOpenXmlEnumValues<E>) {
            return OpenXmlEnumValues(std::type_identity<E>{});
        } else if constexpr (detail::HasAdlToString<E>) {
            static const std::vector<EnumValueInfo<E>> values = []() {
                std::vector<EnumValueInfo<E>> list;
                constexpr int kMaxProbe = 4096;
                for (int i = 0; i < kMaxProbe; ++i) {
                    const auto candidate = static_cast<E>(i);
                    const std::string_view xmlName = ToString(candidate);
                    if (xmlName.empty()) {
                        break;
                    }
                    list.push_back(EnumValueInfo<E>{
                        .Value = candidate,
                        .XmlName = xmlName,
                        .AvailableIn = FileFormatVersions::All,
                    });
                }
                return list;
            }();
            return values;
        } else {
            return {};
        }
    }

    /// Parse an XML literal string into strongly-typed enum `E`.
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] static auto TryParse(std::string_view xmlLiteral) -> std::expected<E, MetadataError> {
        if constexpr (detail::HasEnumTraitsTryParse<E>) {
            auto parsed = EnumTraits<E>::TryParse(xmlLiteral);
            if constexpr (std::is_same_v<decltype(parsed), std::expected<E, MetadataError>>) {
                return parsed;
            } else {
                if (parsed.has_value()) {
                    return *parsed;
                }
                return std::unexpected(MetadataError{
                    .code = MetadataErrorCode::UnknownEnumLiteral,
                    .message = "Unknown enum literal: '" + std::string(xmlLiteral) + "'",
                    .input = std::string(xmlLiteral),
                });
            }
        } else {
            for (const auto& entry : GetValues<E>()) {
                if (entry.XmlName == xmlLiteral) {
                    return entry.Value;
                }
            }
            return std::unexpected(MetadataError{
                .code = MetadataErrorCode::UnknownEnumLiteral,
                .message = "Unknown enum literal: '" + std::string(xmlLiteral) + "'",
                .input = std::string(xmlLiteral),
            });
        }
    }

    /// Convert strongly-typed enum `E` to its XML literal, or empty string_view if unknown.
    template <typename E>
        requires std::is_enum_v<E>
    [[nodiscard]] static auto ToXmlString(E value) -> std::string_view {
        for (const auto& entry : GetValues<E>()) {
            if (entry.Value == value) {
                return entry.XmlName;
            }
        }
        if constexpr (detail::HasAdlToString<E>) {
            return ToString(value);
        } else {
            return {};
        }
    }
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::EnumMetadata;
using openxml::metadata::EnumTraits;
using openxml::metadata::EnumValueInfo;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_ENUMMETADATA_HPP
