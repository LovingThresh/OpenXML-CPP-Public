#ifndef OPENXML_CONCEPTS_ELEMENTTRAITS_HPP
#define OPENXML_CONCEPTS_ELEMENTTRAITS_HPP

/// @file ElementTraits.hpp
/// @brief Type traits for OpenXML element classification
///
/// This file provides compile-time type traits for classifying OpenXML elements
/// according to the ECMA-376 content model definitions:
/// - Block-level elements: Can be direct children of body, cell, etc.
/// - Inline-level elements: Must be nested within paragraph
/// - Run content elements: Can only appear within Run
///
/// These traits enable compile-time validation of document structure.
///
/// @see ECMA-376 Part 1, Section 17.2 (Document Body)
/// @see ECMA-376 Part 1, Section 17.3 (Paragraphs and Run Content)

#include <string_view>
#include <type_traits>

namespace openxml::concepts {

// Forward declarations for WordprocessingML element types
namespace wordprocessing {
class Paragraph;
class Table;
class SectionProperties;
class Run;
class Hyperlink;
class Text;
class Break;
class Tab;
class Drawing;
class BookmarkStart;
class BookmarkEnd;
class CommentRangeStart;
class CommentRangeEnd;
class StructuredDocumentTag;
class CustomXml;
class SimpleField;
class SmartTag;
class ProofError;
class PermStart;
class PermEnd;
class MoveFromRangeStart;
class MoveFromRangeEnd;
class MoveToRangeStart;
class MoveToRangeEnd;
}  // namespace wordprocessing

// ============================================================================
// Block-Level Element Type Traits
// ============================================================================

/// Primary template for detecting block-level elements
///
/// Block-level elements can be direct children of Body, TableCell, etc.
/// per ECMA-376 content model definitions.
template <typename T>
struct is_block_level_element : std::false_type {};

/// Paragraph is a block-level element
template <>
struct is_block_level_element<wordprocessing::Paragraph> : std::true_type {};

/// Table is a block-level element
template <>
struct is_block_level_element<wordprocessing::Table> : std::true_type {};

/// SectionProperties is a block-level element
template <>
struct is_block_level_element<wordprocessing::SectionProperties> : std::true_type {};

/// StructuredDocumentTag (Content Control) is a block-level element
template <>
struct is_block_level_element<wordprocessing::StructuredDocumentTag> : std::true_type {};

/// CustomXml is a block-level element
template <>
struct is_block_level_element<wordprocessing::CustomXml> : std::true_type {};

/// BookmarkStart is a block-level element (can also be inline, context-dependent)
template <>
struct is_block_level_element<wordprocessing::BookmarkStart> : std::true_type {};

/// BookmarkEnd is a block-level element (can also be inline, context-dependent)
template <>
struct is_block_level_element<wordprocessing::BookmarkEnd> : std::true_type {};

/// CommentRangeStart is a block-level element
template <>
struct is_block_level_element<wordprocessing::CommentRangeStart> : std::true_type {};

/// CommentRangeEnd is a block-level element
template <>
struct is_block_level_element<wordprocessing::CommentRangeEnd> : std::true_type {};

/// ProofError is a block-level element
template <>
struct is_block_level_element<wordprocessing::ProofError> : std::true_type {};

/// PermStart is a block-level element
template <>
struct is_block_level_element<wordprocessing::PermStart> : std::true_type {};

/// PermEnd is a block-level element
template <>
struct is_block_level_element<wordprocessing::PermEnd> : std::true_type {};

/// MoveFromRangeStart is a block-level element
template <>
struct is_block_level_element<wordprocessing::MoveFromRangeStart> : std::true_type {};

/// MoveFromRangeEnd is a block-level element
template <>
struct is_block_level_element<wordprocessing::MoveFromRangeEnd> : std::true_type {};

/// MoveToRangeStart is a block-level element
template <>
struct is_block_level_element<wordprocessing::MoveToRangeStart> : std::true_type {};

/// MoveToRangeEnd is a block-level element
template <>
struct is_block_level_element<wordprocessing::MoveToRangeEnd> : std::true_type {};

/// Helper variable template for block-level element detection
template <typename T>
inline constexpr bool is_block_level_element_v = is_block_level_element<T>::value;

// ============================================================================
// Inline-Level Element Type Traits
// ============================================================================

/// Primary template for detecting inline-level elements
///
/// Inline-level elements must be nested within Paragraph per ECMA-376.
/// They cannot be direct children of Body or TableCell.
template <typename T>
struct is_inline_level_element : std::false_type {};

/// Run is an inline element
template <>
struct is_inline_level_element<wordprocessing::Run> : std::true_type {};

/// Hyperlink is an inline element
template <>
struct is_inline_level_element<wordprocessing::Hyperlink> : std::true_type {};

/// SimpleField is an inline element
template <>
struct is_inline_level_element<wordprocessing::SimpleField> : std::true_type {};

/// SmartTag is an inline element
template <>
struct is_inline_level_element<wordprocessing::SmartTag> : std::true_type {};

/// Helper variable template for inline-level element detection
template <typename T>
inline constexpr bool is_inline_level_element_v = is_inline_level_element<T>::value;

// ============================================================================
// Run Content Element Type Traits
// ============================================================================

/// Primary template for detecting Run content elements
///
/// Run content elements can only appear within Run per ECMA-376.
template <typename T>
struct is_run_content_element : std::false_type {};

/// Text is a Run content element
template <>
struct is_run_content_element<wordprocessing::Text> : std::true_type {};

/// Break is a Run content element (line break, page break, column break)
template <>
struct is_run_content_element<wordprocessing::Break> : std::true_type {};

/// Tab is a Run content element
template <>
struct is_run_content_element<wordprocessing::Tab> : std::true_type {};

/// Drawing is a Run content element (images, shapes)
template <>
struct is_run_content_element<wordprocessing::Drawing> : std::true_type {};

/// Helper variable template for Run content element detection
template <typename T>
inline constexpr bool is_run_content_element_v = is_run_content_element<T>::value;

// ============================================================================
// Compile-Time Assertion Helper Functions
// ============================================================================

/// Compile-time assertion: T must be a block-level element
///
/// Use this to validate that an element type can be a direct child
/// of Body, TableCell, or other block-level containers.
template <typename T>
constexpr void assert_block_level_element() {
    static_assert(is_block_level_element_v<T>,
                  "Element type is not a block-level element. "
                  "Only block-level elements (Paragraph, Table, etc.) are allowed here. "
                  "See ECMA-376 Part 1, Section 17.2.2 for content model.");
}

/// Compile-time assertion: T must not be an inline element
///
/// Use this to validate that an element type is not an inline element,
/// which would require wrapping in a Paragraph.
template <typename T>
constexpr void assert_not_inline_level_element() {
    static_assert(!is_inline_level_element_v<T>,
                  "Element type is an inline element. "
                  "Inline elements (Run, Hyperlink, etc.) must be wrapped in a Paragraph. "
                  "See ECMA-376 Part 1, Section 17.3 for content model.");
}

/// Compile-time assertion: T must be an inline element or block-level element
///
/// Use this to validate that an element type can be a child of Paragraph.
template <typename T>
constexpr void assert_inline_level_element() {
    static_assert(is_inline_level_element_v<T> || is_block_level_element_v<T>,
                  "Element type cannot be added to Paragraph. "
                  "Paragraph can contain inline elements (Run, Hyperlink) or nested block elements.");
}

}  // namespace openxml::concepts

#endif  // OPENXML_CONCEPTS_ELEMENTTRAITS_HPP
