#ifndef OPENXML_CORE_OPENXMLCOMPOSITEELEMENT_HPP
#define OPENXML_CORE_OPENXMLCOMPOSITEELEMENT_HPP

#include <algorithm>
#include <iterator>
#include <memory>
#include <ranges>
#include <span>
#include <vector>

#include "openxml/core/OpenXmlElement.hpp"

namespace openxml::core {

// ===== STL Iterator Definitions =====

/// Child element iterator (non-owning, iterates over child element references)
///
/// Supports random access, can be used in range-for loops and STL algorithms.
class ChildElementIterator {
   public:
    // STL iterator traits
    using iterator_category = std::random_access_iterator_tag;
    using value_type = OpenXmlElement;
    using difference_type = std::ptrdiff_t;
    using pointer = OpenXmlElement*;
    using reference = OpenXmlElement&;
    using container_iterator = std::vector<std::unique_ptr<OpenXmlElement>>::iterator;

    // Construction
    ChildElementIterator() = default;
    explicit ChildElementIterator(container_iterator it) : it_(it) {}

    // Dereference
    reference operator*() const { return **it_; }
    pointer operator->() const { return it_->get(); }

    // Increment/Decrement
    ChildElementIterator& operator++() {
        ++it_;
        return *this;
    }
    ChildElementIterator operator++(int) {
        auto tmp = *this;
        ++it_;
        return tmp;
    }
    ChildElementIterator& operator--() {
        --it_;
        return *this;
    }
    ChildElementIterator operator--(int) {
        auto tmp = *this;
        --it_;
        return tmp;
    }

    // Random access
    ChildElementIterator& operator+=(difference_type n) {
        it_ += n;
        return *this;
    }
    ChildElementIterator& operator-=(difference_type n) {
        it_ -= n;
        return *this;
    }
    ChildElementIterator operator+(difference_type n) const { return ChildElementIterator(it_ + n); }
    ChildElementIterator operator-(difference_type n) const { return ChildElementIterator(it_ - n); }
    difference_type operator-(const ChildElementIterator& other) const { return it_ - other.it_; }
    reference operator[](difference_type n) const { return **(it_ + n); }

    // Comparison
    bool operator==(const ChildElementIterator& other) const { return it_ == other.it_; }
    bool operator!=(const ChildElementIterator& other) const { return it_ != other.it_; }
    bool operator<(const ChildElementIterator& other) const { return it_ < other.it_; }
    bool operator>(const ChildElementIterator& other) const { return it_ > other.it_; }
    bool operator<=(const ChildElementIterator& other) const { return it_ <= other.it_; }
    bool operator>=(const ChildElementIterator& other) const { return it_ >= other.it_; }

   private:
    container_iterator it_;
};

/// Const child element iterator
class ConstChildElementIterator {
   public:
    using iterator_category = std::random_access_iterator_tag;
    using value_type = const OpenXmlElement;
    using difference_type = std::ptrdiff_t;
    using pointer = const OpenXmlElement*;
    using reference = const OpenXmlElement&;
    using container_iterator = std::vector<std::unique_ptr<OpenXmlElement>>::const_iterator;

    ConstChildElementIterator() = default;
    explicit ConstChildElementIterator(container_iterator it) : it_(it) {}

    reference operator*() const { return **it_; }
    pointer operator->() const { return it_->get(); }

    ConstChildElementIterator& operator++() {
        ++it_;
        return *this;
    }
    ConstChildElementIterator operator++(int) {
        auto tmp = *this;
        ++it_;
        return tmp;
    }
    ConstChildElementIterator& operator--() {
        --it_;
        return *this;
    }
    ConstChildElementIterator operator--(int) {
        auto tmp = *this;
        --it_;
        return tmp;
    }

    ConstChildElementIterator& operator+=(difference_type n) {
        it_ += n;
        return *this;
    }
    ConstChildElementIterator& operator-=(difference_type n) {
        it_ -= n;
        return *this;
    }
    ConstChildElementIterator operator+(difference_type n) const { return ConstChildElementIterator(it_ + n); }
    ConstChildElementIterator operator-(difference_type n) const { return ConstChildElementIterator(it_ - n); }
    difference_type operator-(const ConstChildElementIterator& other) const { return it_ - other.it_; }
    reference operator[](difference_type n) const { return **(it_ + n); }

    bool operator==(const ConstChildElementIterator& other) const { return it_ == other.it_; }
    bool operator!=(const ConstChildElementIterator& other) const { return it_ != other.it_; }
    bool operator<(const ConstChildElementIterator& other) const { return it_ < other.it_; }
    bool operator>(const ConstChildElementIterator& other) const { return it_ > other.it_; }
    bool operator<=(const ConstChildElementIterator& other) const { return it_ <= other.it_; }
    bool operator>=(const ConstChildElementIterator& other) const { return it_ >= other.it_; }

   private:
    container_iterator it_;
};

// Support n + iterator operation
inline ChildElementIterator operator+(ChildElementIterator::difference_type n, const ChildElementIterator& it) {
    return it + n;
}

inline ConstChildElementIterator operator+(ConstChildElementIterator::difference_type n,
                                           const ConstChildElementIterator& it) {
    return it + n;
}

// ===== OpenXmlCompositeElement =====

/// OpenXML composite element base class
///
/// Composite elements are elements that can contain child elements.
/// Examples: Document, Body, Paragraph, Run, Table, etc.
///
/// Child element management:
/// - Uses std::vector<std::unique_ptr<OpenXmlElement>> to store child elements
/// - unique_ptr ensures clear ownership semantics
/// - Provides AppendChild, PrependChild, InsertBefore, InsertAfter and other methods
///
/// Example hierarchy:
/// ```
/// Document (Composite)
///   └── Body (Composite)
///       ├── Paragraph (Composite)
///       │   └── Run (Composite)
///       │       └── Text (Leaf)
///       └── Table (Composite)
///           └── TableRow (Composite)
///               └── TableCell (Composite)
/// ```
///
/// @example
/// ```cpp
/// // Create composite element
/// auto body = std::make_unique<Body>();
///
/// // Add child elements
/// auto& para = body->AppendChild(std::make_unique<Paragraph>());
/// auto& run = para.AppendChild(std::make_unique<Run>());
/// run.AppendChild(std::make_unique<Text>("Hello"));
///
/// // Access child elements
/// for (auto* child : body->GetChildren()) {
///     std::cout << child->GetLocalName() << std::endl;
/// }
///
/// // Query specific type of child elements
/// auto paragraphs = body->GetChildElements<Paragraph>();
/// ```
class OPENXML_API OpenXmlCompositeElement : public OpenXmlElement {
   public:
#ifdef OPENXML_PRIVATE_KERNEL
    [[nodiscard]] auto HasBase(features::FeatureType key) const noexcept -> bool override {
        return key == features::TypeOf<OpenXmlCompositeElement>();
    }
#endif
    using OpenXmlElement::GetAttribute;

    ~OpenXmlCompositeElement() override = default;

    // ===== STL Iterator Types =====

    using iterator = ChildElementIterator;
    using const_iterator = ConstChildElementIterator;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    using size_type = std::size_t;

    // ===== STL Iterator Methods =====

    /// Get iterator pointing to first child element
    [[nodiscard]] iterator begin() {
        return iterator(children_.begin());
    }

    /// Get iterator pointing to end
    [[nodiscard]] iterator end() {
        return iterator(children_.end());
    }

    /// Get const iterator pointing to first child element
    [[nodiscard]] const_iterator begin() const {
        return const_iterator(children_.begin());
    }

    /// Get const iterator pointing to end
    [[nodiscard]] const_iterator end() const {
        return const_iterator(children_.end());
    }

    /// Get const iterator (explicit)
    [[nodiscard]] const_iterator cbegin() const { return begin(); }
    [[nodiscard]] const_iterator cend() const { return end(); }

    /// Get reverse iterator
    [[nodiscard]] reverse_iterator rbegin() { return reverse_iterator(end()); }
    [[nodiscard]] reverse_iterator rend() { return reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
    [[nodiscard]] const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator crbegin() const { return rbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const { return rend(); }

    // ===== STL Container Compatibility Methods =====

    /// Check if empty (STL style)
    [[nodiscard]] bool empty() const {
        return children_.empty();
    }

    /// Get child element count (STL style)
    [[nodiscard]] size_type size() const {
        return children_.size();
    }

    /// Get first child element reference
    [[nodiscard]] OpenXmlElement& front() {
        return *children_.front();
    }

    /// Get first child element reference (const)
    [[nodiscard]] const OpenXmlElement& front() const {
        return *children_.front();
    }

    /// Get last child element reference
    [[nodiscard]] OpenXmlElement& back() {
        return *children_.back();
    }

    /// Get last child element reference (const)
    [[nodiscard]] const OpenXmlElement& back() const {
        return *children_.back();
    }

    // ===== Child Element Access =====

    /// Get all child elements
    ///
    /// @return Span of child element pointers (read-only)
    [[nodiscard]] virtual auto GetChildren() const -> std::span<const std::unique_ptr<OpenXmlElement>>;

    /// Get all child elements (modifiable)
    ///
    /// @return Span of child element pointers
    [[nodiscard]] virtual auto GetChildren() -> std::span<std::unique_ptr<OpenXmlElement>>;

    /// Get child element count
    ///
    /// @return Child element count
    [[nodiscard]] virtual auto GetChildCount() const -> size_t;

    /// Check if has child elements
    ///
    /// @return Returns true when has child elements
    [[nodiscard]] virtual auto HasChildren() const -> bool;

    /// Get first child element
    ///
    /// @return First child element pointer, returns nullptr when no child elements
    [[nodiscard]] virtual auto GetFirstChild() const -> OpenXmlElement*;

    /// Get last child element
    ///
    /// @return Last child element pointer, returns nullptr when no child elements
    [[nodiscard]] virtual auto GetLastChild() const -> OpenXmlElement*;

    /// Get child element at specified index
    ///
    /// @param index Child element index (starting from 0)
    /// @return Child element pointer, returns nullptr when index out of bounds
    [[nodiscard]] virtual auto GetChildAt(size_t index) const -> OpenXmlElement*;

    // ===== Typed Child Element Access =====

    /// Get first child element of specified type
    ///
    /// @tparam T Child element type
    /// @return Found child element pointer, returns nullptr when not found
    ///
    /// @example
    /// ```cpp
    /// auto* body = document.GetFirstChild<Body>();
    /// ```
    template <typename T>
    [[nodiscard]] auto GetFirstChild() const -> T* {
        for (const auto& child : children_) {
            if (auto* typed = child->As<T>()) {
                return typed;
            }
        }
        return nullptr;
    }

    /// Get all child elements of specified type
    ///
    /// @tparam T Child element type
    /// @return Vector of child element pointers
    ///
    /// @example
    /// ```cpp
    /// auto paragraphs = body.GetChildElements<Paragraph>();
    /// for (auto* para : paragraphs) {
    ///     // Process paragraph
    /// }
    /// ```
    template <typename T>
    [[nodiscard]] auto GetChildElements() const -> std::vector<T*> {
        std::vector<T*> result;
        for (const auto& child : children_) {
            if (auto* typed = child->As<T>()) {
                result.push_back(typed);
            }
        }
        return result;
    }

    /// Get all child elements of specified type (using ranges view)
    ///
    /// @tparam T Child element type
    /// @return Ranges view of child elements
    ///
    /// @example
    /// ```cpp
    /// for (auto* para : body.GetChildElementsView<Paragraph>()) {
    ///     // Process paragraph
    /// }
    /// ```
    template <typename T>
    [[nodiscard]] auto GetChildElementsView() const {
        return children_ | std::views::transform([](const auto& ptr) { return ptr.get(); }) |
               std::views::filter([](auto* elem) { return elem->template As<T>() != nullptr; }) |
               std::views::transform([](auto* elem) { return static_cast<T*>(elem); });
    }

    // ===== Child Element Addition =====

    /// Append child element at end
    ///
    /// @param child unique_ptr of child element (transfers ownership)
    /// @return Reference to added child element
    ///
    /// @example
    /// ```cpp
    /// auto& para = body.AppendChild(std::make_unique<Paragraph>());
    /// ```
    virtual auto AppendChild(std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement&;

    /// Prepend child element at beginning
    ///
    /// @param child unique_ptr of child element (transfers ownership)
    /// @return Reference to added child element
    virtual auto PrependChild(std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement&;

    /// Insert before specified child element
    ///
    /// @param child Child element to insert
    /// @param refChild Reference child element (insert before it)
    /// @return Reference to added child element
    virtual auto InsertBefore(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild) -> OpenXmlElement&;

    /// Insert after specified child element
    ///
    /// @param child Child element to insert
    /// @param refChild Reference child element (insert after it)
    /// @return Reference to added child element
    virtual auto InsertAfter(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild) -> OpenXmlElement&;

    /// Insert child element at specified index
    ///
    /// @param index Insert position (starting from 0)
    /// @param child Child element to insert
    /// @return Reference to added child element
    virtual auto InsertAt(size_t index, std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement&;

    // ===== Child Element Removal =====

    /// Remove specified child element
    ///
    /// @param child Child element pointer to remove
    /// @return unique_ptr of removed child element (transfers ownership), returns nullptr when not found
    virtual auto RemoveChild(OpenXmlElement* child) -> std::unique_ptr<OpenXmlElement>;

    /// Remove child element at specified index
    ///
    /// @param index Child element index
    /// @return unique_ptr of removed child element, returns nullptr when index out of bounds
    virtual auto RemoveChildAt(size_t index) -> std::unique_ptr<OpenXmlElement>;

    /// Remove all child elements
    virtual void RemoveAllChildren();

    // ===== Child Element Replacement =====

    /// Replace child element
    ///
    /// @param oldChild Child element to replace
    /// @param newChild New child element
    /// @return unique_ptr of replaced child element, returns nullptr when not found
    virtual auto ReplaceChild(OpenXmlElement* oldChild, std::unique_ptr<OpenXmlElement> newChild)
        -> std::unique_ptr<OpenXmlElement>;

    // ===== Child Element Query =====

    /// Check if contains specified child element
    ///
    /// @param child Child element pointer
    /// @return Returns true when contains
    [[nodiscard]] virtual auto Contains(const OpenXmlElement* child) const -> bool;

    /// Get index of child element
    ///
    /// @param child Child element pointer
    /// @return Child element index, returns -1 when not found
    [[nodiscard]] virtual auto IndexOf(const OpenXmlElement* child) const -> int;

    // ===== Descendant Element Access =====

    /// Get all descendant elements (recursive)
    ///
    /// @return Vector of all descendant elements
    [[nodiscard]] virtual auto GetDescendants() const -> std::vector<OpenXmlElement*>;

    /// Get all descendant elements of specified type (recursive)
    ///
    /// @tparam T Element type
    /// @return Vector of descendant elements
    template <typename T>
    [[nodiscard]] auto GetDescendants() const -> std::vector<T*> {
        std::vector<T*> result;
        CollectDescendants<T>(result);
        return result;
    }

    // ===== XML Serialization Override =====

    /// Get inner XML (contains only child elements)
    ///
    /// @return Inner XML string
    [[nodiscard]] auto GetInnerXml() const -> std::string override;

    /// Serialize inner XML directly to output stream (zero-copy optimization)
    ///
    /// @param os Output stream to write to
    void SerializeInnerXmlTo(std::ostream& os) const override;
    void SerializeInnerXmlTo(std::string& out) const override;

    /// Check if element has inner content (children)
    [[nodiscard]] auto HasInnerContent() const -> bool override;

    /// Get text content
    ///
    /// Recursively get text content from all descendant Text elements.
    ///
    /// @return Text content
    [[nodiscard]] auto GetTextContent() const -> std::string override;

   protected:
    OpenXmlCompositeElement() = default;

    // Disallow copying, allow moving
    OpenXmlCompositeElement(const OpenXmlCompositeElement&) = delete;
    OpenXmlCompositeElement& operator=(const OpenXmlCompositeElement&) = delete;
    OpenXmlCompositeElement(OpenXmlCompositeElement&&) = default;
    OpenXmlCompositeElement& operator=(OpenXmlCompositeElement&&) = default;

    /// Recursively collect descendant elements
    template <typename T>
    void CollectDescendants(std::vector<T*>& result) const {
        for (const auto& child : children_) {
            if (auto* typed = child->As<T>()) {
                result.push_back(typed);
            }
            if (auto* composite = child->As<OpenXmlCompositeElement>()) {
                composite->CollectDescendants(result);
            }
        }
    }

    /// Child element container
    std::vector<std::unique_ptr<OpenXmlElement>> children_;

   private:
    friend class OpenXmlElement;
    void ReindexFrom(std::size_t first);
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLCOMPOSITEELEMENT_HPP
