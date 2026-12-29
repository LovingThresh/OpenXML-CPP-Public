#ifndef OPENXML_CONCEPTS_ELEMENTCONCEPTS_HPP
#define OPENXML_CONCEPTS_ELEMENTCONCEPTS_HPP

#include <concepts>
#include <memory>
#include <string_view>
#include <type_traits>

namespace openxml {
// Forward declarations - core classes
class OpenXmlElement;
class OpenXmlCompositeElement;
class OpenXmlLeafElement;
}  // namespace openxml

namespace openxml::concepts {

// Forward declarations needed for concepts
using openxml::OpenXmlCompositeElement;
using openxml::OpenXmlElement;
using openxml::OpenXmlLeafElement;

// Forward declare type trait templates (fully defined in ElementTraits.hpp)
template <typename T>
struct is_block_level_element;
template <typename T>
struct is_inline_level_element;
template <typename T>
struct is_run_content_element;

/// OpenXML element basic constraint
///
/// Defines the basic interface that all OpenXML elements must satisfy.
///
/// Requirements:
/// - Must be able to get element's local name (LocalName)
/// - Must be able to get element's namespace URI
/// - Must be able to clone itself (deep copy)
/// - Must be able to get parent element
///
/// @example
/// ```cpp
/// template<OpenXmlElementType T>
/// void ProcessElement(const T& elem) {
///     std::cout << elem.GetLocalName() << std::endl;
///     std::cout << elem.GetNamespaceUri() << std::endl;
/// }
/// ```
template <typename T>
concept OpenXmlElementType = requires(T elem, const T constElem) {
    // Must be able to get element name
    { constElem.GetLocalName() } -> std::convertible_to<std::string_view>;

    // Must be able to get namespace URI
    { constElem.GetNamespaceUri() } -> std::convertible_to<std::string_view>;

    // Must be able to clone (deep copy)
    { constElem.Clone() } -> std::convertible_to<std::unique_ptr<OpenXmlElement>>;

    // Must be able to get parent element
    { constElem.GetParent() } -> std::convertible_to<OpenXmlElement*>;
};

/// Composite element constraint
///
/// Composite elements are elements that can contain child elements.
/// Examples: Document, Body, Paragraph, Run, Table, etc.
///
/// Requirements:
/// - Satisfies all OpenXmlElementType requirements
/// - Must be able to add child elements
/// - Must be able to get child element list
///
/// @example
/// ```cpp
/// template<CompositeElementType T>
/// void AddParagraph(T& container) {
///     container.AppendChild(std::make_unique<Paragraph>());
/// }
/// ```
template <typename T>
concept CompositeElementType =
    OpenXmlElementType<T> && requires(T elem, const T constElem, std::unique_ptr<OpenXmlElement> child) {
        // Must be able to add child elements
        { elem.AppendChild(std::move(child)) } -> std::convertible_to<OpenXmlElement&>;

        // Must be able to get child element count
        { constElem.GetChildCount() } -> std::convertible_to<size_t>;

        // Must be able to check if has children
        { constElem.HasChildren() } -> std::convertible_to<bool>;
    };

/// Leaf element constraint
///
/// Leaf elements are elements that cannot contain child elements.
/// Examples: Text, Tab, Break, Symbol, etc.
///
/// Requirements:
/// - Satisfies all OpenXmlElementType requirements
/// - Cannot add child elements (compile-time check)
///
/// @example
/// ```cpp
/// template<LeafElementType T>
/// void SetTextContent(T& elem, std::string_view text) {
///     elem.SetText(text);
/// }
/// ```
template <typename T>
concept LeafElementType = OpenXmlElementType<T> && !CompositeElementType<T>;

/// Text element constraint
///
/// Text elements are leaf elements that contain text content.
/// Examples: Text, CommentText, etc.
///
/// Requirements:
/// - Satisfies all LeafElementType requirements
/// - Must be able to get and set text content
///
/// @example
/// ```cpp
/// template<TextElementType T>
/// std::string GetText(const T& elem) {
///     return std::string(elem.GetText());
/// }
/// ```
template <typename T>
concept TextElementType = LeafElementType<T> && requires(T elem, const T constElem, std::string_view text) {
    // Must be able to get text
    { constElem.GetText() } -> std::convertible_to<std::string_view>;

    // Must be able to set text
    { elem.SetText(text) } -> std::same_as<void>;
};

/// Attribute holder constraint
///
/// Some elements can hold attributes.
///
/// Requirements:
/// - Must be able to get attribute value
/// - Must be able to set attribute value
///
/// @example
/// ```cpp
/// template<AttributeHolderType T>
/// void SetStyle(T& elem, std::string_view style) {
///     elem.SetAttribute("style", style);
/// }
/// ```
template <typename T>
concept AttributeHolderType = requires(T elem, const T constElem, std::string_view name, std::string_view value) {
    // Must be able to get attribute
    { constElem.GetAttribute(name) } -> std::convertible_to<std::string_view>;

    // Must be able to set attribute
    { elem.SetAttribute(name, value) } -> std::same_as<void>;

    // Must be able to check if attribute exists
    { constElem.HasAttribute(name) } -> std::convertible_to<bool>;
};

/// Typed attribute constraint
///
/// Some elements have strongly-typed attributes (e.g., StringValue, IntegerValue).
///
/// @example
/// ```cpp
/// template<typename T>
/// concept TypedAttributeHolder = requires(T elem) {
///     { elem.GetVal() } -> std::convertible_to<std::string_view>;
///     elem.SetVal(std::string_view{});
/// };
/// ```
template <typename T, typename ValueType>
concept TypedAttributeType = requires(T attr, const T constAttr, ValueType value) {
    // Must be able to get value
    { constAttr.GetValue() } -> std::convertible_to<ValueType>;

    // Must be able to set value
    { attr.SetValue(value) } -> std::same_as<void>;

    // Must be able to check if has value
    { constAttr.HasValue() } -> std::convertible_to<bool>;
};

// ============================================================================
// WordprocessingML Hierarchy Constraints (solves troubleshooting.md #5, #12)
// ============================================================================
//
// NOTE: These concepts use type traits from ElementTraits.hpp which will be
// included by users of these concepts. The actual type checking is performed
// via template specializations in ElementTraits.hpp.
//
// The type trait templates (is_block_level_element, etc.) are forward declared
// at the top of this file.

/// Block-level element constraint
///
/// According to ECMA-376, block-level elements can be direct children of Body.
/// Includes: Paragraph (w:p), Table (w:tbl), SectionProperties (w:sectPr), etc.
///
/// This concept prevents adding inline elements directly to Body at compile time.
///
/// @see troubleshooting.md #12 - Body Cannot Contain Inline Elements Directly
/// @see ElementTraits.hpp for type trait specializations
///
/// @example
/// ```cpp
/// template<BlockLevelElement T>
/// auto Body::AppendChild(std::unique_ptr<T> child) -> T& {
///     return OpenXmlCompositeElement::AppendChild(std::move(child));
/// }
/// ```
template <typename T>
concept BlockLevelElement = OpenXmlElementType<T> && is_block_level_element<T>::value;

/// Inline-level element constraint (Run-Level Elements)
///
/// According to ECMA-376, inline elements must be nested within Paragraph.
/// Includes: Run (w:r), Hyperlink (w:hyperlink), SimpleField (w:fldSimple), etc.
///
/// This concept prevents adding inline elements directly to Body at compile time.
///
/// @see troubleshooting.md #5 - Run Elements Must Be Nested in Paragraph
/// @see troubleshooting.md #12 - Body Cannot Contain Inline Elements Directly
/// @see ElementTraits.hpp for type trait specializations
///
/// @example
/// ```cpp
/// template<InlineLevelElement T>
/// auto Paragraph::AppendChild(std::unique_ptr<T> child) -> T& {
///     return OpenXmlCompositeElement::AppendChild(std::move(child));
/// }
/// ```
template <typename T>
concept InlineLevelElement = OpenXmlElementType<T> && is_inline_level_element<T>::value;

/// Run content element constraint
///
/// According to ECMA-376, these elements can only appear within Run elements.
/// Includes: Text (w:t), Break (w:br), Tab (w:tab), Drawing (w:drawing), etc.
///
/// @example
/// ```cpp
/// template<RunContentElement T>
/// auto Run::AppendChild(std::unique_ptr<T> child) -> T& {
///     return OpenXmlCompositeElement::AppendChild(std::move(child));
/// }
/// ```
template <typename T>
concept RunContentElement = LeafElementType<T> && is_run_content_element<T>::value;

/// Table cell content constraint
///
/// According to ECMA-376, table cells (TableCell) can only contain block-level elements.
/// Specifically, if a cell ends with a nested table, there must be at least one
/// paragraph following the table.
///
/// @see troubleshooting.md #11 - Table Cell Cannot End with Nested Table
///
/// @example
/// ```cpp
/// template<TableCellContentElement T>
/// auto TableCell::AppendChild(std::unique_ptr<T> child) -> T& {
///     return OpenXmlCompositeElement::AppendChild(std::move(child));
/// }
/// ```
template <typename T>
concept TableCellContentElement = BlockLevelElement<T>;

}  // namespace openxml::concepts

#endif  // OPENXML_CONCEPTS_ELEMENTCONCEPTS_HPP
