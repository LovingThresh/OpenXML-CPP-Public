#ifndef OPENXML_CORE_OPENXMLLEAFELEMENT_HPP
#define OPENXML_CORE_OPENXMLLEAFELEMENT_HPP

#include <expected>
#include <stdexcept>
#include <string>
#include <string_view>

#include "openxml/core/OpenXmlElement.hpp"

namespace openxml::core {

/// OpenXML leaf element base class
///
/// Leaf elements are elements that cannot contain child elements.
/// Examples: Text, Tab, Break, Symbol, NoBreakHyphen, etc.
///
/// Leaf element characteristics:
/// - Cannot add child elements (AppendChild and similar methods throw exceptions)
/// - Usually contain text content or represent special symbols
/// - Are leaf nodes in the XML tree
///
/// Leaf element types:
/// 1. **Text elements** (OpenXmlLeafTextElement): Contain text content
///    - Text: Regular text
///    - CommentText: Comment text
///    - DeletedText: Deleted text
///
/// 2. **Empty elements**: Contain no content, only represent a marker
///    - Tab: Tab character
///    - Break: Line break
///    - LastRenderedPageBreak: Last rendered page break
///
/// @example
/// ```cpp
/// // Text element
/// auto text = std::make_unique<Text>();
/// text->SetText("Hello, World!");
///
/// // Empty element
/// auto tab = std::make_unique<Tab>();
/// auto lineBreak = std::make_unique<Break>();
/// ```
class OPENXML_API OpenXmlLeafElement : public OpenXmlElement {
   public:
    using OpenXmlElement::GetAttribute;

    ~OpenXmlLeafElement() override = default;

    // ===== Disable Child Element Operations =====

    /// Leaf elements cannot have child elements
    ///
    /// @throws std::logic_error Always throws exception
#ifndef OPENXML_PRIVATE_KERNEL
    [[deprecated("Leaf elements cannot have children")]]
    void AppendChild(std::unique_ptr<OpenXmlElement> /*child*/) {
        throw std::logic_error("Cannot append child to a leaf element");
    }

#endif
    /// Leaf elements never have child elements
    ///
    /// @return Always returns false
    [[nodiscard]] virtual auto HasChildren() const -> bool final { return false; }

    /// Leaf element child count is always 0
    ///
    /// @return Always returns 0
    [[nodiscard]] virtual auto GetChildCount() const -> size_t final { return 0; }

   protected:
    OpenXmlLeafElement() = default;

    // Prevent copy, allow move
    OpenXmlLeafElement(const OpenXmlLeafElement&) = delete;
    OpenXmlLeafElement& operator=(const OpenXmlLeafElement&) = delete;
    OpenXmlLeafElement(OpenXmlLeafElement&&) = default;
    OpenXmlLeafElement& operator=(OpenXmlLeafElement&&) = default;
};

/// OpenXML leaf text element base class
///
/// Leaf elements that contain text content.
///
/// Examples:
/// - `<w:t>Hello</w:t>` - Text element
/// - `<w:delText>Deleted</w:delText>` - DeletedText element
///
/// @example
/// ```cpp
/// auto text = std::make_unique<Text>();
/// text->SetText("Hello, World!");
/// std::cout << text->GetText() << std::endl;  // "Hello, World!"
/// ```
class OPENXML_API OpenXmlLeafTextElement : public OpenXmlLeafElement {
   public:
#ifdef OPENXML_PRIVATE_KERNEL
    [[nodiscard]] auto HasBase(features::FeatureType key) const noexcept -> bool override {
        return key == features::TypeOf<OpenXmlLeafTextElement>();
    }
#endif
    ~OpenXmlLeafTextElement() override = default;

    // ===== Text Content Access =====

    /// Get text content
    ///
    /// @return Text content
    [[nodiscard]] virtual auto GetText() const -> std::string_view { return text_; }

    /// Convenience alias for GetText().
    [[nodiscard]] auto Text() const -> std::string_view { return GetText(); }

    /// Set text content (auto-sets xml:space="preserve" when leading/trailing whitespace is present).
    virtual void SetText(std::string_view text);

    /// Checked non-throwing SetText with UTF-8 and XML 1.0 character validation.
    [[nodiscard]] auto TrySetText(std::string_view text) -> std::expected<void, DomError>;

    /// Clear text content
    virtual void ClearText() {
        text_.clear();
        MarkPartDirty();
    }

    /// Check if text is empty
    ///
    /// @return true when text is empty
    [[nodiscard]] virtual auto IsEmpty() const -> bool { return text_.empty(); }

    /// Get text length
    ///
    /// @return Text length (number of characters)
    [[nodiscard]] virtual auto GetTextLength() const -> size_t { return text_.size(); }

    /// Get text content (override base class method)
    ///
    /// @return Text content
    [[nodiscard]] auto GetTextContent() const -> std::string override { return text_; }

    // ===== Text Manipulation =====

    /// Append text
    ///
    /// @param text Text to append
    virtual void AppendText(std::string_view text) { text_ += text; }

    /// Insert text at the beginning
    ///
    /// @param text Text to insert
    virtual void PrependText(std::string_view text) { text_ = std::string(text) + text_; }

    /// Insert text at specified position
    ///
    /// @param pos Insert position
    /// @param text Text to insert
    virtual void InsertText(size_t pos, std::string_view text) {
        if (pos <= text_.size()) {
            text_.insert(pos, text);
        }
    }

    /// Erase text in specified range
    ///
    /// @param pos Start position
    /// @param count Number of characters to erase
    virtual void EraseText(size_t pos, size_t count = std::string::npos) {
        if (pos < text_.size()) {
            text_.erase(pos, count);
        }
    }

    /// Replace text
    ///
    /// @param pos Start position
    /// @param count Number of characters to replace
    /// @param text New text
    virtual void ReplaceText(size_t pos, size_t count, std::string_view text) {
        if (pos < text_.size()) {
            text_.replace(pos, count, text);
        }
    }

    // ===== Text Query =====

    /// Find substring
    ///
    /// @param str String to find
    /// @param pos Start position
    /// @return Found position, or std::string::npos if not found
    [[nodiscard]] virtual auto Find(std::string_view str, size_t pos = 0) const -> size_t {
        return text_.find(str, pos);
    }

    /// Check if contains substring
    ///
    /// @param str String to find
    /// @return true if contains
    [[nodiscard]] virtual auto Contains(std::string_view str) const -> bool {
        return text_.find(str) != std::string::npos;
    }

    /// Check if starts with specified string
    ///
    /// @param prefix Prefix string
    /// @return true if matches
    [[nodiscard]] virtual auto StartsWith(std::string_view prefix) const -> bool { return text_.starts_with(prefix); }

    /// Check if ends with specified string
    ///
    /// @param suffix Suffix string
    /// @return true if matches
    [[nodiscard]] virtual auto EndsWith(std::string_view suffix) const -> bool { return text_.ends_with(suffix); }

    // ===== XML Serialization Override =====

    /// Get inner XML (text content needs escaping)
    ///
    /// @return Escaped text content
    [[nodiscard]] auto GetInnerXml() const -> std::string override;

    /// Serialize inner XML directly to output stream
    void SerializeInnerXmlTo(std::ostream& os) const override;
    void SerializeInnerXmlTo(std::string& out) const override;

    /// Check if element has inner content (text)
    [[nodiscard]] auto HasInnerContent() const -> bool override { return !text_.empty(); }

   protected:
    OpenXmlLeafTextElement() = default;

    // Construct with provided text
    explicit OpenXmlLeafTextElement(std::string_view text) : text_(text) {}

    // Prevent copy, allow move
    OpenXmlLeafTextElement(const OpenXmlLeafTextElement&) = delete;
    OpenXmlLeafTextElement& operator=(const OpenXmlLeafTextElement&) = delete;
    OpenXmlLeafTextElement(OpenXmlLeafTextElement&&) = default;
    OpenXmlLeafTextElement& operator=(OpenXmlLeafTextElement&&) = default;

    /// Text content
    std::string text_;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLLEAFELEMENT_HPP
