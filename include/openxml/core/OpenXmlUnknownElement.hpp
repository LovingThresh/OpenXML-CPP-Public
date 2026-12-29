#ifndef OPENXML_CORE_OPENXMLUNKNOWNELEMENT_HPP
#define OPENXML_CORE_OPENXMLUNKNOWNELEMENT_HPP

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "openxml/core/OpenXmlCompositeElement.hpp"

namespace openxml::core {

/// Represents an XML element whose type is not registered in the ElementFactory.
///
/// When the XmlReader or OpenXmlPartReader encounters an element with an unknown
/// namespace or local name (not registered), it creates an OpenXmlUnknownElement
/// to preserve the element in the tree rather than discarding it or reporting an error.
///
/// This enables round-trip fidelity: documents with custom/extension XML namespaces
/// can be opened and saved without losing those elements.
///
/// Corresponds to C# SDK's OpenXmlUnknownElement class.
///
/// @example
/// ```cpp
/// // After loading a document with unknown elements:
/// auto* body = mainPart->GetDocument()->GetBody();
/// auto* unknown = body->GetFirstChild<OpenXmlUnknownElement>();
/// if (unknown) {
///     std::cout << "Unknown element: " << unknown->GetPrefix()
///               << ":" << unknown->GetLocalName() << "\n";
///     std::cout << "Namespace: " << unknown->GetNamespaceUri() << "\n";
/// }
/// ```
class OPENXML_API OpenXmlUnknownElement final : public OpenXmlCompositeElement {
   public:
#ifdef OPENXML_PRIVATE_KERNEL
    [[nodiscard]] auto HasBase(features::FeatureType key) const noexcept -> bool override {
        return key == features::TypeOf<OpenXmlUnknownElement>() || OpenXmlCompositeElement::HasBase(key);
    }
#endif
    /// Create an unknown element with the given identity information.
    ///
    /// @param prefix    XML namespace prefix (e.g., "custom")
    /// @param localName Element local name (e.g., "myElement")
    /// @param namespaceUri Namespace URI (e.g., "http://custom.example.com/ns")
    /// @return Newly created unknown element
    [[nodiscard]] static auto Create(std::string_view prefix, std::string_view localName, std::string_view namespaceUri)
        -> std::unique_ptr<OpenXmlUnknownElement>;

    [[nodiscard]] auto GetLocalName() const -> std::string_view override;
    [[nodiscard]] auto GetNamespaceUri() const -> std::string_view override;
    [[nodiscard]] auto GetPrefix() const -> std::string_view override;

    [[nodiscard]] auto GetMetadata() const -> const metadata::ElementMetadata& override;

    [[nodiscard]] auto Clone() const -> std::unique_ptr<OpenXmlElement> override;

    // Attribute support — store in extendedAttributes_ so they round-trip correctly.
    using OpenXmlElement::GetAttribute;
    void SetAttributeCore(std::string_view name, std::string_view value) override;
    [[nodiscard]] auto GetAttribute(std::string_view name) const -> std::string_view override;
    void RemoveAttribute(std::string_view name) override;
    [[nodiscard]] auto GetAttributeNames() const -> std::vector<std::string> override;

    /// Called by XmlReader after creation to populate attributes from the parsed XML.
    /// Splits xmlns:xxx declarations into AddNamespaceDeclaration() calls and stores
    /// regular attributes via SetExtendedAttribute().
    void LoadAttributes(const std::map<std::string, std::string>& attributes) override;

    /// Set direct text content for this element (used when the element contains only
    /// a PCDATA text node, e.g., <dcterms:created>2026-01-01T00:00:00Z</dcterms:created>).
    void SetTextContent(std::string_view text);

    /// Returns the direct text content set via SetTextContent().
    [[nodiscard]] auto GetTextContent() const -> std::string override;

    /// Returns only this node's direct PCDATA, excluding descendant text.
    [[nodiscard]] auto GetDirectTextContent() const noexcept -> std::string_view { return textContent_; }

    // Serialization overrides to include text content.
    [[nodiscard]] auto HasInnerContent() const -> bool override;
    void SerializeInnerXmlTo(std::ostream& os) const override;
    void SerializeInnerXmlTo(std::string& out) const override;

   private:
    OpenXmlUnknownElement(std::string prefix, std::string localName, std::string namespaceUri);

    std::string prefix_;
    std::string localName_;
    std::string namespaceUri_;
    std::string textContent_;  ///< Direct PCDATA text content (empty if element has child elements)
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLUNKNOWNELEMENT_HPP
