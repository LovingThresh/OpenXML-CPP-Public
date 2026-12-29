#ifndef OPENXML_METADATA_ELEMENTCATEGORY_HPP
#define OPENXML_METADATA_ELEMENTCATEGORY_HPP

#include <cstdint>
#include <string_view>

namespace openxml::metadata {

/// Element category enumeration
///
/// Represents the category of an OpenXML element, used to determine element behavior and constraints.
enum class ElementCategory : uint8_t {
    /// Composite element - can contain child elements
    /// Examples: Document, Body, Paragraph, Run
    Composite = 0,

    /// Leaf element - cannot contain child elements, only text
    /// Examples: Text, Tab, Break
    Leaf = 1,

    /// Part root element - root element of a Part
    /// Examples: Document (MainDocumentPart), Styles (StylesPart)
    PartRoot = 2,

    /// Unknown category
    Unknown = 255,
};

/// Get category name
///
/// @param category Element category
/// @return Category name string
constexpr std::string_view GetCategoryName(ElementCategory category) {
    switch (category) {
    case ElementCategory::Composite:
        return "Composite";
    case ElementCategory::Leaf:
        return "Leaf";
    case ElementCategory::PartRoot:
        return "PartRoot";
    default:
        return "Unknown";
    }
}

/// Check if category can contain child elements
///
/// @param category Element category
/// @return Returns true if can contain child elements
constexpr bool CanHaveChildren(ElementCategory category) {
    return category == ElementCategory::Composite || category == ElementCategory::PartRoot;
}

}  // namespace openxml::metadata

#endif  // OPENXML_METADATA_ELEMENTCATEGORY_HPP
