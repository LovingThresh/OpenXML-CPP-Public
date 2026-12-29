#include "openxml/core/OpenXmlUnknownElement.hpp"

#include <map>
#include <string>
#include <vector>

#include "openxml/internal/XmlEscape.hpp"
#include "openxml/metadata/Metadata.hpp"

namespace openxml::core {

OpenXmlUnknownElement::OpenXmlUnknownElement(std::string prefix, std::string localName, std::string namespaceUri)
    : prefix_(std::move(prefix)), localName_(std::move(localName)), namespaceUri_(std::move(namespaceUri)) {}

auto OpenXmlUnknownElement::Create(std::string_view prefix, std::string_view localName, std::string_view namespaceUri)
    -> std::unique_ptr<OpenXmlUnknownElement> {
    return std::unique_ptr<OpenXmlUnknownElement>(
        new OpenXmlUnknownElement(std::string(prefix), std::string(localName), std::string(namespaceUri)));
}

auto OpenXmlUnknownElement::GetLocalName() const -> std::string_view {
    return localName_;
}

auto OpenXmlUnknownElement::GetNamespaceUri() const -> std::string_view {
    return namespaceUri_;
}

auto OpenXmlUnknownElement::GetPrefix() const -> std::string_view {
    return prefix_;
}

auto OpenXmlUnknownElement::GetMetadata() const -> const metadata::ElementMetadata& {
    return metadata::EmptyMetadata;
}

auto OpenXmlUnknownElement::Clone() const -> std::unique_ptr<OpenXmlElement> {
    auto cloned = Create(prefix_, localName_, namespaceUri_);
    // Copy text content
    if (!textContent_.empty()) {
        cloned->SetTextContent(textContent_);
    }
    CopyBaseMetadataTo(*cloned);
    // Deep-clone children
    for (const auto& child : children_) {
        cloned->AppendChild(child->Clone());
    }
    return cloned;
}

void OpenXmlUnknownElement::SetAttributeCore(std::string_view name, std::string_view value) {
    SetExtendedAttribute(name, value);
}

auto OpenXmlUnknownElement::GetAttribute(std::string_view name) const -> std::string_view {
    return FindExtendedAttribute(name);
}

void OpenXmlUnknownElement::RemoveAttribute(std::string_view name) {
    ClearExtendedAttribute(name);
}

auto OpenXmlUnknownElement::GetAttributeNames() const -> std::vector<std::string> {
    const auto ordered = GetExtendedAttributes();
    std::vector<std::string> names;
    names.reserve(ordered.size());
    for (const auto& [k, v] : ordered) {
        (void)v;
        names.push_back(k);
    }
    return names;
}

void OpenXmlUnknownElement::LoadAttributes(const std::map<std::string, std::string>& attributes) {
    // Use the shared core classifier so unknown and typed elements preserve
    // xmlns, standard mc:* fields, and foreign attributes identically.
    LoadPreservedAttributes(attributes);
}

void OpenXmlUnknownElement::SetTextContent(std::string_view text) {
    textContent_ = std::string(text);
    MarkPartDirty();
}

auto OpenXmlUnknownElement::GetTextContent() const -> std::string {
    // If there are child elements, delegate to base class aggregation
    if (!children_.empty()) {
        return OpenXmlCompositeElement::GetTextContent();
    }
    return textContent_;
}

auto OpenXmlUnknownElement::HasInnerContent() const -> bool {
    return !textContent_.empty() || !children_.empty();
}

void OpenXmlUnknownElement::SerializeInnerXmlTo(std::ostream& os) const {
    if (!textContent_.empty()) {
        openxml::internal::EscapeXmlTo(os, textContent_);
    }

    for (const auto& child : children_) {
        child->SerializeOuterXmlTo(os);
    }
}

void OpenXmlUnknownElement::SerializeInnerXmlTo(std::string& out) const {
    if (!textContent_.empty()) {
        openxml::internal::EscapeXmlTo(out, textContent_);
    }

    for (const auto& child : children_) {
        child->SerializeOuterXmlTo(out);
    }
}

}  // namespace openxml::core
