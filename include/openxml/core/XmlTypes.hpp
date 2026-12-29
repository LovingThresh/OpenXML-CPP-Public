#ifndef OPENXML_CORE_XMLTYPES_HPP
#define OPENXML_CORE_XMLTYPES_HPP

#include <string>
#include <string_view>

namespace openxml::core {

/// Owning XML qualified name value type (prefix, localName, namespaceUri).
struct XmlQualifiedName {
    std::string prefix;
    std::string localName;
    std::string namespaceUri;

    XmlQualifiedName() = default;

    XmlQualifiedName(std::string_view prefixValue, std::string_view localNameValue,
                     std::string_view namespaceUriValue = {})
        : prefix(prefixValue), localName(localNameValue), namespaceUri(namespaceUriValue) {}

    [[nodiscard]] auto Prefix() const noexcept -> std::string_view { return prefix; }
    [[nodiscard]] auto LocalName() const noexcept -> std::string_view { return localName; }
    [[nodiscard]] auto NamespaceUri() const noexcept -> std::string_view { return namespaceUri; }
    [[nodiscard]] auto IsEmpty() const noexcept -> bool { return localName.empty(); }

    [[nodiscard]] auto ToString() const -> std::string {
        if (prefix.empty()) {
            return localName;
        }
        std::string result;
        result.reserve(prefix.size() + 1 + localName.size());
        result.append(prefix);
        result.push_back(':');
        result.append(localName);
        return result;
    }

    friend auto operator==(const XmlQualifiedName&, const XmlQualifiedName&) -> bool = default;
};

/// Represents an OpenXML attribute with full namespace information.
///
/// Header-only value type corresponding to OpenXmlAttribute in C# SDK.
struct OpenXmlAttribute {
    /// Namespace prefix (e.g., "w", "a", "r")
    std::string prefix;

    /// Local name without prefix (e.g., "val", "id")
    std::string localName;

    /// Full namespace URI
    std::string namespaceUri;

    /// Attribute value
    std::string value;

    OpenXmlAttribute() = default;

    OpenXmlAttribute(std::string_view prefixValue, std::string_view localNameValue, std::string_view namespaceUriValue,
                     std::string_view attributeValue)
        : prefix(prefixValue), localName(localNameValue), namespaceUri(namespaceUriValue), value(attributeValue) {}

    OpenXmlAttribute(std::string_view localNameValue, std::string_view attributeValue)
        : localName(localNameValue), value(attributeValue) {}

    [[nodiscard]] auto Prefix() const noexcept -> std::string_view { return prefix; }
    [[nodiscard]] auto LocalName() const noexcept -> std::string_view { return localName; }
    [[nodiscard]] auto NamespaceUri() const noexcept -> std::string_view { return namespaceUri; }
    [[nodiscard]] auto Value() const noexcept -> std::string_view { return value; }
    [[nodiscard]] auto QualifiedName() const -> XmlQualifiedName {
        return XmlQualifiedName(prefix, localName, namespaceUri);
    }

    friend auto operator==(const OpenXmlAttribute&, const OpenXmlAttribute&) -> bool = default;
};

/// Markup Compatibility (ECMA-376 Part 3) attributes value type.
struct MarkupCompatibilityAttributes {
    std::string Ignorable;
    std::string ProcessContent;
    std::string MustUnderstand;
    std::string PreserveElements;
    std::string PreserveAttributes;

    [[nodiscard]] auto IsEmpty() const noexcept -> bool {
        return Ignorable.empty() && ProcessContent.empty() && MustUnderstand.empty() && PreserveElements.empty() &&
               PreserveAttributes.empty();
    }

    friend auto operator==(const MarkupCompatibilityAttributes&, const MarkupCompatibilityAttributes&)
        -> bool = default;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_XMLTYPES_HPP
