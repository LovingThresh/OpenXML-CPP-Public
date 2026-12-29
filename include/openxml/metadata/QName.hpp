#ifndef OPENXML_METADATA_QNAME_HPP
#define OPENXML_METADATA_QNAME_HPP

#include <functional>
#include <string>
#include <string_view>

namespace openxml::metadata {

/// XML qualified name (QName)
///
/// Represents a qualified name for an XML element or attribute, including namespace prefix and local name.
/// Example: In "w:p", "w" is the prefix and "p" is the local name.
struct QName {
    /// Namespace prefix (e.g., "w", "r", "a")
    std::string_view prefix_;

    /// Local name (e.g., "p", "r", "t")
    std::string_view localName_;

    /// Namespace URI (e.g., "http://schemas.openxmlformats.org/wordprocessingml/2006/main")
    std::string_view namespaceUri_;

    /// Default constructor
    constexpr QName() = default;

    /// Constructor
    constexpr QName(std::string_view prefix, std::string_view localName, std::string_view namespaceUri = "")
        : prefix_(prefix), localName_(localName), namespaceUri_(namespaceUri) {}

    /// Get qualified name (prefix:localName)
    [[nodiscard]] std::string GetQualifiedName() const {
        if (prefix_.empty()) {
            return std::string(localName_);
        }
        return std::string(prefix_) + ":" + std::string(localName_);
    }

    /// Equality comparison
    constexpr bool operator==(const QName& other) const {
        return prefix_ == other.prefix_ && localName_ == other.localName_;
    }

    /// Inequality comparison
    constexpr bool operator!=(const QName& other) const { return !(*this == other); }

    /// Check if empty
    [[nodiscard]] constexpr bool IsEmpty() const { return localName_.empty(); }
};

/// Typed qualified name (TypedQName)
///
/// Represents a complete identifier for an OpenXML type, including Schema type name and XML element name.
/// Example: Type "CT_P" corresponds to element "w:p"
struct TypedQName {
    /// Schema type name (e.g., "CT_P", "CT_R", "CT_Text")
    std::string_view typeName_;

    /// XML element name
    QName elementName_;

    /// Default constructor
    constexpr TypedQName() = default;

    /// Constructor
    constexpr TypedQName(std::string_view typeName, const QName& elementName)
        : typeName_(typeName), elementName_(elementName) {}

    /// Constructor (simplified version)
    constexpr TypedQName(std::string_view typeName, std::string_view prefix, std::string_view localName,
                         std::string_view namespaceUri = "")
        : typeName_(typeName), elementName_(prefix, localName, namespaceUri) {}

    /// Equality comparison
    constexpr bool operator==(const TypedQName& other) const {
        return typeName_ == other.typeName_ && elementName_ == other.elementName_;
    }

    /// Inequality comparison
    constexpr bool operator!=(const TypedQName& other) const { return !(*this == other); }

    /// Check if empty
    [[nodiscard]] constexpr bool IsEmpty() const { return typeName_.empty(); }
};

}  // namespace openxml::metadata

// std::hash specialization to support use in unordered_map
namespace std {

template <>
struct hash<openxml::metadata::QName> {
    size_t operator()(const openxml::metadata::QName& qname) const {
        size_t h1 = hash<string_view>{}(qname.prefix_);
        size_t h2 = hash<string_view>{}(qname.localName_);
        return h1 ^ (h2 << 1);
    }
};

template <>
struct hash<openxml::metadata::TypedQName> {
    size_t operator()(const openxml::metadata::TypedQName& tqname) const {
        size_t h1 = hash<string_view>{}(tqname.typeName_);
        size_t h2 = hash<openxml::metadata::QName>{}(tqname.elementName_);
        return h1 ^ (h2 << 1);
    }
};

}  // namespace std

#endif  // OPENXML_METADATA_QNAME_HPP
