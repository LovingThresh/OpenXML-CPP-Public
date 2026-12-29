// Manually written base class for Custom XML elements.
// Mirrors C# SDK: DocumentFormat.OpenXml.Wordprocessing.CustomXmlElement
// DO NOT remove — generated classes (CustomXmlBlock, CustomXmlRun, etc.) inherit from this.

#pragma once

#include "openxml/core/OpenXmlCompositeElement.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <pugixml.hpp>

namespace openxml::wordprocessing {

/**
 * Abstract base class for the five custom XML element variants:
 *   CustomXmlBlock, CustomXmlCell, CustomXmlRow, CustomXmlRun, CustomXmlRuby.
 *
 * Provides the two attributes defined on CT_CustomXmlElement in ECMA-376:
 *   - w:uri     (optional) - XML namespace URI of the custom element
 *   - w:element (required) - local name of the custom XML element (NCName)
 */
class OPENXML_GENERATED_API CustomXmlElement : public openxml::core::OpenXmlCompositeElement {
public:
    CustomXmlElement() = default;
    ~CustomXmlElement() override = default;

    CustomXmlElement(const CustomXmlElement&) = delete;
    CustomXmlElement& operator=(const CustomXmlElement&) = delete;
    CustomXmlElement(CustomXmlElement&&) = default;
    CustomXmlElement& operator=(CustomXmlElement&&) = default;

    // -------------------------------------------------------------------------
    // w:uri — custom XML markup namespace (optional)
    // -------------------------------------------------------------------------

    [[nodiscard]] auto GetUri() const -> std::optional<std::string> { return uri_; }
    void SetUri(std::string_view value) { uri_ = std::string(value); }
    void ClearUri() { uri_.reset(); }

    // -------------------------------------------------------------------------
    // w:element — local name of the mapped custom XML element (required)
    // -------------------------------------------------------------------------

    [[nodiscard]] auto GetElement() const -> std::optional<std::string> { return element_; }
    void SetElement(std::string_view value) { element_ = std::string(value); }

    // -------------------------------------------------------------------------
    // Attribute accessors (used by serialization / validation layers)
    // -------------------------------------------------------------------------

    [[nodiscard]] auto GetAttributeNames() const -> std::vector<std::string> override {
        std::vector<std::string> names;
        if (uri_.has_value())     names.push_back("w:uri");
        if (element_.has_value()) names.push_back("w:element");
        return names;
    }

    [[nodiscard]] auto GetAttribute(std::string_view name) const -> std::string_view override {
        if (name == "w:uri" && uri_.has_value()) {
            return *uri_;
        }
        if (name == "w:element" && element_.has_value()) {
            return *element_;
        }
        return {};
    }

protected:
    /// Loads w:uri and w:element from the XML node.
    /// Child elements are loaded by XmlReader, not here.
    void LoadFromXmlNode(const void* node) override {
        if (!node) return;
        auto* xmlNode = static_cast<const pugi::xml_node*>(node);
        if (auto attr = xmlNode->attribute("uri"))     { uri_     = attr.as_string(); }
        if (auto attr = xmlNode->attribute("element")) { element_ = attr.as_string(); }
    }

    /// Copy this handwritten base's own attributes (w:uri, w:element) to another
    /// instance. Generated subclasses (CustomXmlBlock, CustomXmlRun, ...) invoke
    /// this from their generated CopyAttributesTo() chain during Clone(), so
    /// these inherited attributes survive a clone (Phase 5 B-Clone fix).
    void CopyAttributesTo(CustomXmlElement& other) const {
        other.uri_ = uri_;
        other.element_ = element_;
    }

private:
    std::optional<std::string> uri_;
    std::optional<std::string> element_;
};

}  // namespace openxml::wordprocessing
