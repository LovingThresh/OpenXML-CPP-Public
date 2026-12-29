#ifndef OPENXML_METADATA_ATTRIBUTEMETADATA_HPP
#define OPENXML_METADATA_ATTRIBUTEMETADATA_HPP

#include <string_view>
#include <typeinfo>

#include "OfficeVersion.hpp"
#include "QName.hpp"

namespace openxml::metadata {

/// Attribute value type enumeration
///
/// Represents the basic type of attribute values
enum class AttributeValueType : uint8_t {
    String,     ///< String type
    Integer,    ///< Integer type
    Long,       ///< Long integer type
    UInteger,   ///< Unsigned integer type
    Boolean,    ///< Boolean type
    Enum,       ///< Enum type
    HexBinary,  ///< Hexadecimal binary
    Base64,     ///< Base64 encoding
    DateTime,   ///< Date time
    Double,     ///< Floating point number
    List,       ///< List type
};

/// Attribute metadata
///
/// Describes metadata information for an OpenXML element attribute.
/// Used for validation, serialization, and documentation generation.
struct AttributeMetadata {
    /// Attribute name
    QName name_;

    /// Attribute value type
    AttributeValueType valueType_ = AttributeValueType::String;

    /// Whether required
    bool required_ = false;

    /// Default value (if any)
    std::string_view defaultValue_;

    /// Minimum supported version
    OfficeVersion minVersion_ = OfficeVersion::Office2007;

    /// Attribute description (for documentation generation)
    std::string_view description_;

    /// Fixed value required by schema (if any)
    std::string_view fixedValue_;

    /// Simple type identifier (if any)
    std::string_view simpleTypeId_;

    /// Default constructor
    constexpr AttributeMetadata() = default;

    /// Constructor
    constexpr AttributeMetadata(const QName& name, AttributeValueType valueType, bool required = false,
                                std::string_view defaultValue = "",
                                OfficeVersion minVersion = OfficeVersion::Office2007, std::string_view description = "",
                                std::string_view fixedValue = "", std::string_view simpleTypeId = "")
        : name_(name),
          valueType_(valueType),
          required_(required),
          defaultValue_(defaultValue),
          minVersion_(minVersion),
          description_(description),
          fixedValue_(fixedValue),
          simpleTypeId_(simpleTypeId) {}

    /// Simplified constructor
    constexpr AttributeMetadata(std::string_view prefix, std::string_view localName, AttributeValueType valueType,
                                bool required = false)
        : name_(prefix, localName), valueType_(valueType), required_(required) {}

    /// Equality comparison
    constexpr bool operator==(const AttributeMetadata& other) const { return name_ == other.name_; }
};

/// Get attribute value type name
constexpr std::string_view GetValueTypeName(AttributeValueType type) {
    switch (type) {
    case AttributeValueType::String:
        return "String";
    case AttributeValueType::Integer:
        return "Integer";
    case AttributeValueType::Long:
        return "Long";
    case AttributeValueType::UInteger:
        return "UInteger";
    case AttributeValueType::Boolean:
        return "Boolean";
    case AttributeValueType::Enum:
        return "Enum";
    case AttributeValueType::HexBinary:
        return "HexBinary";
    case AttributeValueType::Base64:
        return "Base64";
    case AttributeValueType::DateTime:
        return "DateTime";
    case AttributeValueType::Double:
        return "Double";
    case AttributeValueType::List:
        return "List";
    default:
        return "Unknown";
    }
}

/// High-level value projection of AttributeMetadata for reflection and diagnostics.
struct AttributeInfo {
    QName QualifiedName{};
    AttributeValueType ValueType{AttributeValueType::String};
    bool IsRequired{false};
    std::string_view DefaultValue{};
    std::string_view FixedValue{};
    std::string_view SimpleTypeId{};
    OfficeVersion MinVersion{OfficeVersion::Office2007};
    FileFormatVersions AvailableIn{FileFormatVersions::All};
    std::string_view Description{};

    constexpr AttributeInfo() = default;

    constexpr AttributeInfo(const AttributeMetadata& meta) noexcept
        : QualifiedName(meta.name_),
          ValueType(meta.valueType_),
          IsRequired(meta.required_),
          DefaultValue(meta.defaultValue_),
          FixedValue(meta.fixedValue_),
          SimpleTypeId(meta.simpleTypeId_.empty() ? GetValueTypeName(meta.valueType_) : meta.simpleTypeId_),
          MinVersion(meta.minVersion_),
          AvailableIn(AndLater(meta.minVersion_)),
          Description(meta.description_) {}

    constexpr bool operator==(const AttributeInfo&) const noexcept = default;
};

}  // namespace openxml::metadata

namespace openxml::core {
using openxml::metadata::AttributeInfo;
using openxml::metadata::AttributeMetadata;
using openxml::metadata::AttributeValueType;
}  // namespace openxml::core

#endif  // OPENXML_METADATA_ATTRIBUTEMETADATA_HPP
