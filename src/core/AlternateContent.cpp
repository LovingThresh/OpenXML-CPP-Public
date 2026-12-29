// Manually written mc:AlternateContent / Choice / Fallback implementations.
// See the header for why these are handwritten (no schema data upstream either).

#include "openxml/core/AlternateContent.hpp"

#include <algorithm>

#include <pugixml.hpp>

#include "openxml/core/ElementFactory.hpp"

namespace openxml {

namespace {

constexpr openxml::metadata::TypedQName kValidChildren_AlternateContent[] = {
    {"CT_Choice", {"mc", "Choice", AlternateContent::kNamespaceUri}},
    {"CT_Fallback", {"mc", "Fallback", AlternateContent::kNamespaceUri}},
};

constexpr openxml::metadata::ElementMetadata kMetadata_AlternateContent = {
    .typeName = {"CT_AlternateContent", {"mc", "AlternateContent", AlternateContent::kNamespaceUri}},
    .category = openxml::metadata::ElementCategory::Composite,
    .minVersion = openxml::metadata::OfficeVersion::Office2007,
    .validChildren = kValidChildren_AlternateContent,
    .validAttributes = {},
    .description = "Markup Compatibility AlternateContent container.",
    .cppClassName = "AlternateContent",
    .strictChildOrder = false,
    .cppType = AlternateContent::kCppType,
};

constexpr openxml::metadata::AttributeMetadata kValidAttributes_Choice[] = {
    {{"", "Requires"}, openxml::metadata::AttributeValueType::String, true},
};

constexpr openxml::metadata::ElementMetadata kMetadata_AlternateContentChoice = {
    .typeName = {"CT_Choice", {"mc", "Choice", AlternateContentChoice::kNamespaceUri}},
    .category = openxml::metadata::ElementCategory::Composite,
    .minVersion = openxml::metadata::OfficeVersion::Office2007,
    .validChildren = {},
    .validAttributes = kValidAttributes_Choice,
    .description = "Markup Compatibility Choice branch.",
    .cppClassName = "AlternateContentChoice",
    .strictChildOrder = false,
    .cppType = AlternateContentChoice::kCppType,
};

constexpr openxml::metadata::ElementMetadata kMetadata_AlternateContentFallback = {
    .typeName = {"CT_Fallback", {"mc", "Fallback", AlternateContentFallback::kNamespaceUri}},
    .category = openxml::metadata::ElementCategory::Composite,
    .minVersion = openxml::metadata::OfficeVersion::Office2007,
    .validChildren = {},
    .validAttributes = {},
    .description = "Markup Compatibility Fallback branch.",
    .cppClassName = "AlternateContentFallback",
    .strictChildOrder = false,
    .cppType = AlternateContentFallback::kCppType,
};

}  // namespace

// ============================================================================
// AlternateContent
// ============================================================================

auto AlternateContent::GetMetadata() const -> const openxml::metadata::ElementMetadata& {
    return kMetadata_AlternateContent;
}

auto AlternateContent::Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> {
    auto clone = std::make_unique<AlternateContent>();
    for (const auto& child : GetChildren()) {
        if (child)
            clone->AppendChild(child->Clone());
    }
    CopyBaseMetadataTo(*clone);
    return clone;
}

auto AlternateContent::GetChoice() -> AlternateContentChoice* {
    return GetFirstChild<AlternateContentChoice>();
}

auto AlternateContent::GetChoice() const -> const AlternateContentChoice* {
    return GetFirstChild<AlternateContentChoice>();
}

auto AlternateContent::GetChoices() -> std::vector<AlternateContentChoice*> {
    std::vector<AlternateContentChoice*> choices;
    for (const auto& child : GetChildren()) {
        if (auto* choice = child.get()->As<AlternateContentChoice>())
            choices.push_back(choice);
    }
    return choices;
}

auto AlternateContent::GetChoices() const -> std::vector<const AlternateContentChoice*> {
    std::vector<const AlternateContentChoice*> choices;
    for (const auto& child : GetChildren()) {
        if (const auto* choice = child.get()->As<AlternateContentChoice>())
            choices.push_back(choice);
    }
    return choices;
}

auto AlternateContent::GetFallback() -> AlternateContentFallback* {
    return GetFirstChild<AlternateContentFallback>();
}

auto AlternateContent::GetFallback() const -> const AlternateContentFallback* {
    return GetFirstChild<AlternateContentFallback>();
}

auto AlternateContent::SelectBranch(std::span<const std::string_view> understoodNamespaces)
    -> openxml::core::OpenXmlCompositeElement* {
    return const_cast<openxml::core::OpenXmlCompositeElement*>(
        static_cast<const AlternateContent*>(this)->SelectBranch(understoodNamespaces));
}

auto AlternateContent::SelectBranch(std::span<const std::string_view> understoodNamespaces) const
    -> const openxml::core::OpenXmlCompositeElement* {
    return SelectBranch([understoodNamespaces](std::string_view uri) {
        return std::ranges::find(understoodNamespaces, uri) != understoodNamespaces.end();
    });
}

// ============================================================================
// AlternateContentChoice (carries the mc:Requires attribute)
// ============================================================================

auto AlternateContentChoice::GetMetadata() const -> const openxml::metadata::ElementMetadata& {
    return kMetadata_AlternateContentChoice;
}

void AlternateContentChoice::SetAttributeCore(std::string_view name, std::string_view value) {
    if (name == "Requires") {
        SetRequires(value);
        return;
    }
    OpenXmlCompositeElement::SetAttributeCore(name, value);
}

void AlternateContentChoice::RemoveAttribute(std::string_view name) {
    if (name == "Requires") {
        ClearRequires();
        return;
    }
    OpenXmlCompositeElement::RemoveAttribute(name);
}

void AlternateContentChoice::LoadFromXmlNode(const void* node) {
    if (!node)
        return;
    const auto* xmlNode = static_cast<const pugi::xml_node*>(node);
    if (auto attr = xmlNode->attribute("Requires")) {
        requires_ = attr.as_string();
    }
}

auto AlternateContentChoice::GetAttributeNames() const -> std::vector<std::string> {
    std::vector<std::string> names;
    if (requires_.has_value())
        names.push_back("Requires");
    return names;
}

auto AlternateContentChoice::GetAttribute(std::string_view name) const -> std::string_view {
    if (name == "Requires" && requires_.has_value()) {
        return *requires_;
    }
    return {};
}

auto AlternateContentChoice::Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> {
    auto clone = std::make_unique<AlternateContentChoice>();
    clone->requires_ = requires_;
    for (const auto& child : GetChildren()) {
        if (child)
            clone->AppendChild(child->Clone());
    }
    CopyBaseMetadataTo(*clone);
    return clone;
}

// ============================================================================
// AlternateContentFallback
// ============================================================================

auto AlternateContentFallback::GetMetadata() const -> const openxml::metadata::ElementMetadata& {
    return kMetadata_AlternateContentFallback;
}

auto AlternateContentFallback::Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> {
    auto clone = std::make_unique<AlternateContentFallback>();
    for (const auto& child : GetChildren()) {
        if (child)
            clone->AppendChild(child->Clone());
    }
    CopyBaseMetadataTo(*clone);
    return clone;
}

}  // namespace openxml

// ============================================================================
namespace openxml {
auto MakeSchemaAlternateContent() -> std::unique_ptr<core::OpenXmlElement> {
    return std::make_unique<AlternateContent>();
}
auto MakeSchemaAlternateContentChoice() -> std::unique_ptr<core::OpenXmlElement> {
    return std::make_unique<AlternateContentChoice>();
}
auto MakeSchemaAlternateContentFallback() -> std::unique_ptr<core::OpenXmlElement> {
    return std::make_unique<AlternateContentFallback>();
}
}  // namespace openxml
