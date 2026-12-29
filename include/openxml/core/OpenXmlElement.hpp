#ifndef OPENXML_CORE_OPENXMLELEMENT_HPP
#define OPENXML_CORE_OPENXMLELEMENT_HPP

#include <algorithm>
#include <concepts>
#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <vector>

#include <openxml/features/Features.hpp>
#include <openxml/metadata/ElementTypeInfo.hpp>
#include <openxml/metadata/Metadata.hpp>

#include "openxml/core/DomError.hpp"
#include "openxml/core/PartDirtyListener.hpp"
#include "openxml/core/XmlTypes.hpp"
#include "openxml/export.hpp"

// Forward-declared at global scope so it resolves to the real
// openxml::packaging (a relative `namespace openxml::packaging {...}` here would
// nest inside openxml::core and shadow the ancestor openxml namespace).
namespace openxml::packaging {
namespace detail { struct PartContentAccess; }
class OpenXmlPart;
}

namespace openxml::core {

// Forward declarations
class OpenXmlWriter;
namespace detail { class NamespaceScope; }

/// RAII guard that suppresses part-dirty propagation while alive.
///
/// Constructing one on the stack tells `OpenXmlElement::MarkPartDirty()` to
/// become a no-op for the current thread. This is used around every XML parse
/// entry point (XmlReader::LoadFromXml) so that the
/// attribute/child mutations performed while *materializing* a freshly loaded
/// tree are not misreported as user edits (which would spuriously mark a
/// clean, passthrough-eligible Part dirty).
class OPENXML_API PartDirtySuppress {
   public:
    PartDirtySuppress();
    ~PartDirtySuppress();
    PartDirtySuppress(const PartDirtySuppress&) = delete;
    PartDirtySuppress& operator=(const PartDirtySuppress&) = delete;
};

/// OpenXML element base class
///
/// Abstract base class for all OpenXML elements.
/// Defines core element interfaces: naming, hierarchy, cloning, serialization, etc.
///
/// Element hierarchy:
/// ```
/// OpenXmlElement (abstract base class)
///     ├── OpenXmlCompositeElement (can contain child elements)
///     │       ├── Document
///     │       ├── Body
///     │       ├── Paragraph
///     │       ├── Run
///     │       └── ...
///     └── OpenXmlLeafElement (cannot contain child elements)
///             ├── Text
///             ├── Tab
///             ├── Break
///             └── ...
/// ```
///
/// Key concepts:
/// - **LocalName**: Element's local name (e.g., "document", "body", "p", "r", "t")
/// - **NamespaceUri**: Namespace URI (e.g., "http://schemas.openxmlformats.org/wordprocessingml/2006/main")
/// - **Parent**: Parent element (tree structure)
/// - **Clone**: Deep copy element and its subtree
///
/// @example
/// ```cpp
/// // Polymorphic usage
/// std::unique_ptr<OpenXmlElement> elem = std::make_unique<Paragraph>();
/// std::cout << elem->GetLocalName() << std::endl;  // "p"
///
/// // Clone
/// auto cloned = elem->Clone();
/// ```
class OPENXML_API OpenXmlElement {
   public:
    virtual ~OpenXmlElement() = default;

    // ===== Feature System =====

    /// Get Feature collection
    ///
    /// Feature collection stores extended functionality for elements, such as metadata, validation, etc.
    /// Features are inherited from parent elements, child elements can access parent's Features.
    ///
    /// @return Feature collection reference
    [[nodiscard]] features::IFeatureCollection& Features() {
        if (!rare_) {
            rare_ = std::make_unique<RareData>();
        }
        if (!rare_->features) {
            rare_->features = CreateFeatures();
        }
        return *rare_->features;
    }

    /// Get Feature collection (const version)
    [[nodiscard]] const features::IFeatureCollection& Features() const {
        if (!rare_) {
            rare_ = std::make_unique<RareData>();
        }
        if (!rare_->features) {
            rare_->features = CreateFeatures();
        }
        return *rare_->features;
    }

    // ===== Metadata System =====

    /// Get element metadata
    ///
    /// Metadata contains Schema type information for elements, allowed child elements and attributes, etc.
    /// Subclasses should override this method to return specific metadata.
    ///
    /// @return Element metadata reference
    [[nodiscard]] virtual const metadata::ElementMetadata& GetMetadata() const { return metadata::EmptyMetadata; }

    /// Get enriched element type reflection info.
    [[nodiscard]] auto GetTypeInfo() const -> const metadata::ElementTypeInfo& {
        return metadata::ElementTypeInfo::ForMetadata(GetMetadata());
    }

    /// Check if child element type is valid
    ///
    /// @param childType Child element type name
    /// @return true if valid child element type
    [[nodiscard]] bool IsChildValid(const metadata::TypedQName& childType) const {
        return GetMetadata().IsChildValid(childType);
    }

    /// Check if attribute is valid
    ///
    /// @param attrName Attribute name
    /// @return true if valid attribute
    [[nodiscard]] bool IsAttributeValid(const metadata::QName& attrName) const {
        return GetMetadata().IsAttributeValid(attrName);
    }

    // ===== Element Identification =====

    /// Get element's local name
    ///
    /// Local name is the element's tag name in XML (without namespace prefix).
    /// Examples: "document", "body", "p", "r", "t"
    ///
    /// @return Element's local name
    [[nodiscard]] virtual auto GetLocalName() const -> std::string_view = 0;

    /// Get element's namespace URI
    ///
    /// Namespace URI identifies the XML namespace the element belongs to.
    /// Examples: "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
    ///
    /// @return Namespace URI
    [[nodiscard]] virtual auto GetNamespaceUri() const -> std::string_view = 0;

    /// Get element's namespace prefix
    ///
    /// Examples: "w", "r", "a"
    ///
    /// @return Namespace prefix, or empty string if no prefix
    [[nodiscard]] virtual auto GetPrefix() const -> std::string_view;

    /// Get element's qualified name (namespace prefix + local name)
    ///
    /// Examples: "w:document", "w:p", "w:r"
    ///
    /// @return Qualified name
    [[nodiscard]] virtual auto GetQualifiedName() const -> std::string;

    /// Get structured XML qualified name value object.
    [[nodiscard]] auto QualifiedName() const -> XmlQualifiedName {
        return XmlQualifiedName(GetPrefix(), GetLocalName(), GetNamespaceUri());
    }

    // ===== Type Inspection & Casting =====
#ifdef OPENXML_PRIVATE_KERNEL
    // Only handwritten base classes implement this hook. Generated final classes
    // are distinguished by the fully qualified type recorded in their metadata.
    [[nodiscard]] virtual auto HasBase(features::FeatureType) const noexcept -> bool { return false; }
#endif

    /// Non-RTTI-first cast to target element type T (falls back safely for base/custom types).
    template <typename T>
    [[nodiscard]] auto As() -> T* {
        if constexpr (std::is_same_v<std::remove_cv_t<T>, OpenXmlElement>) {
            return this;
        } else if constexpr (requires {
                                 T::kLocalName;
                                 T::kNamespaceUri;
                             }) {
            if constexpr (!T::kLocalName.empty()) {
                if (GetLocalName() != T::kLocalName || GetNamespaceUri() != T::kNamespaceUri) {
                    return nullptr;
                }
            }
#if defined(__cpp_rtti) || defined(_CPPRTTI)
            return dynamic_cast<T*>(this);
#else
            if constexpr (requires { T::kCppType; }) {
                return GetMetadata().cppType == T::kCppType ? static_cast<T*>(this) : nullptr;
            }
            return nullptr;
#endif
        } else {
#if defined(__cpp_rtti) || defined(_CPPRTTI)
            return dynamic_cast<T*>(this);
#elif defined(OPENXML_PRIVATE_KERNEL)
            return HasBase(features::TypeOf<std::remove_cv_t<T>>()) ? static_cast<T*>(this) : nullptr;
#else
            return nullptr;
#endif
        }
    }

    template <typename T>
    [[nodiscard]] auto As() const -> const T* {
        return const_cast<OpenXmlElement*>(this)->As<std::remove_const_t<T>>();
    }

    template <typename T>
    [[nodiscard]] auto Is() const -> bool {
        return As<std::remove_const_t<T>>() != nullptr;
    }

    // ===== Hierarchy =====

    /// Get parent element
    ///
    /// @return Parent element pointer, or nullptr if root element
    [[nodiscard]] virtual auto GetParent() const -> OpenXmlElement* { return parent_; }

    /// Convenience alias for GetParent().
    [[nodiscard]] auto Parent() const -> OpenXmlElement* { return GetParent(); }

    /// Get first child element (nullptr for leaf elements or empty composites).
    [[nodiscard]] auto FirstChild() const -> OpenXmlElement*;

    /// Convenience aliases for sibling navigation.
    [[nodiscard]] auto NextSibling() const -> OpenXmlElement* { return GetNextSibling(); }
    [[nodiscard]] auto PreviousSibling() const -> OpenXmlElement* { return GetPreviousSibling(); }

    /// Non-owning span over direct children (empty for leaf elements).
    [[nodiscard]] auto GetChildSpan() const -> std::span<const std::unique_ptr<OpenXmlElement>>;

    /// Ranges-compatible view over direct child element pointers.
    [[nodiscard]] auto ChildElements() const {
        return GetChildSpan() |
               std::views::transform(
                   [](const std::unique_ptr<OpenXmlElement>& ptr) -> OpenXmlElement* { return ptr.get(); });
    }

    /// Direct child elements of type T.
    template <typename T = OpenXmlElement>
    [[nodiscard]] auto Elements() const -> std::vector<T*> {
        std::vector<T*> result;
        for (const auto& child : GetChildSpan()) {
            if (child) {
                if (auto* typed = child->As<T>()) {
                    result.push_back(typed);
                }
            }
        }
        return result;
    }

    /// First direct child element of type T.
    template <typename T>
    [[nodiscard]] auto GetFirstChild() const -> T* {
        for (const auto& child : GetChildSpan()) {
            if (child) {
                if (auto* typed = child->As<T>()) {
                    return typed;
                }
            }
        }
        return nullptr;
    }

    /// All descendant elements in document order.
    [[nodiscard]] auto Descendants() const -> std::vector<OpenXmlElement*>;

    /// All descendant elements of type T in document order.
    template <typename T>
    [[nodiscard]] auto Descendants() const -> std::vector<T*> {
        std::vector<T*> result;
        CollectTypedDescendants<T>(result);
        return result;
    }

    /// Set parent element
    ///
    /// @note Usually called automatically by AppendChild and similar methods, no need to call manually
    /// @param parent Parent element pointer
    virtual void SetParent(OpenXmlElement* parent) {
        // Descendants may already reference this collection. Rewire it in
        // place and leave elements that never requested features cold.
        if (rare_ && rare_->features) {
            rare_->features->SetParent(parent ? &parent->Features() : nullptr);
        }
        parent_ = parent;
    }

    /// Check if this is a root element
    ///
    /// @return true if has no parent element
    [[nodiscard]] virtual auto IsRoot() const -> bool { return GetParent() == nullptr; }

    /// Get element depth in tree
    ///
    /// Root element has depth 0, its children have depth 1, and so on.
    ///
    /// @return Element depth
    [[nodiscard]] virtual auto GetDepth() const -> size_t;

    // ===== Part Ownership / Dirty Propagation =====

    /// Notify the owning Part (if any) that this element was mutated.
    ///
    /// Walks up the parent chain to the root element; if the root has a
    /// registered Part owner, fires `OnPartDirty()` on it, which marks the
    /// Part (and transitively the Package) dirty so the next Save persists the
    /// change. No-op when:
    ///   - the tree is detached (no Part owner on the root), e.g. elements
    ///     being built before `SetRootElement`,
    ///   - a `PartDirtySuppress` guard is active on this thread (during parse).
    ///
    /// Every base mutator (SetText / AppendChild / SetAttribute / ...) and
    /// every generated typed setter calls this, so in-place edits on an opened
    /// document are never silently lost on Save.
    void MarkPartDirty();

    /// Get the Part-dirty listener attached to this element (set on root only).
    [[nodiscard]] auto GetPartOwner() const -> PartDirtyListener* {
        return rare_ ? rare_->partOwner : nullptr;
    }

   private:
    /// Register the owning Part on this element. Only meaningful on a root
    /// element. Called by `OpenXmlPart` when it adopts/releases a root.
    void SetPartOwner(PartDirtyListener* owner) {
        if (!rare_ && owner)
            rare_ = std::make_unique<RareData>();
        if (rare_)
            rare_->partOwner = owner;
    }

   public:
    // ===== Sibling Navigation =====

    /// Get next sibling element
    ///
    /// Returns the next sibling element in the parent's child collection.
    /// If this is the last child or has no parent, returns nullptr.
    ///
    /// @return Next sibling element pointer, or nullptr if none exists
    ///
    /// @example
    /// ```cpp
    /// auto* run = paragraph->GetFirstChild<Run>();
    /// auto* nextRun = run->GetNextSibling();
    /// if (nextRun) {
    ///     std::cout << "Found next sibling: " << nextRun->GetLocalName() << std::endl;
    /// }
    /// ```
    [[nodiscard]] auto GetNextSibling() const -> OpenXmlElement*;

    /// Get next sibling element of type T
    ///
    /// Searches forward through siblings until finding one of type T.
    /// Skips siblings that don't match the type.
    ///
    /// @tparam T Element type to search for
    /// @return Next sibling of type T, or nullptr if none found
    ///
    /// @example
    /// ```cpp
    /// auto* para = body->GetFirstChild<Paragraph>();
    /// auto* nextPara = para->GetNextSibling<Paragraph>();
    /// ```
    template <typename T>
    [[nodiscard]] auto GetNextSibling() const -> T* {
        auto* sibling = GetNextSibling();
        while (sibling) {
            if (auto* typed = sibling->As<T>()) {
                return typed;
            }
            sibling = sibling->GetNextSibling();
        }
        return nullptr;
    }

    /// Get previous sibling element
    ///
    /// Returns the previous sibling element in the parent's child collection.
    /// If this is the first child or has no parent, returns nullptr.
    ///
    /// @return Previous sibling element pointer, or nullptr if none exists
    ///
    /// @example
    /// ```cpp
    /// auto* run = paragraph->GetLastChild<Run>();
    /// auto* prevRun = run->GetPreviousSibling();
    /// ```
    [[nodiscard]] auto GetPreviousSibling() const -> OpenXmlElement*;

    /// Get previous sibling element of type T
    ///
    /// Searches backward through siblings until finding one of type T.
    /// Skips siblings that don't match the type.
    ///
    /// @tparam T Element type to search for
    /// @return Previous sibling of type T, or nullptr if none found
    ///
    /// @example
    /// ```cpp
    /// auto* para = body->GetLastChild<Paragraph>();
    /// auto* prevPara = para->GetPreviousSibling<Paragraph>();
    /// ```
    template <typename T>
    [[nodiscard]] auto GetPreviousSibling() const -> T* {
        auto* sibling = GetPreviousSibling();
        while (sibling) {
            if (auto* typed = sibling->As<T>()) {
                return typed;
            }
            sibling = sibling->GetPreviousSibling();
        }
        return nullptr;
    }

    // ===== Ancestor Navigation =====

    /// Get all ancestors from parent to root
    ///
    /// Returns a vector of ancestor elements starting from the immediate parent
    /// up to the root element. Does not include the current element.
    ///
    /// @return Vector of ancestors (Parent -> Grandparent -> ... -> Root)
    ///
    /// @example
    /// ```cpp
    /// auto* text = run->GetFirstChild<Text>();
    /// auto ancestors = text->GetAncestors();
    /// // ancestors[0] = Run, ancestors[1] = Paragraph, ancestors[2] = Body, ...
    /// ```
    [[nodiscard]] auto GetAncestors() const -> std::vector<OpenXmlElement*>;

    /// Get first ancestor of type T
    ///
    /// Searches up the element tree until finding an ancestor of type T.
    /// Skips ancestors that don't match the type.
    ///
    /// @tparam T Ancestor type to search for
    /// @return First ancestor of type T, or nullptr if none found
    ///
    /// @example
    /// ```cpp
    /// auto* text = run->GetFirstChild<Text>();
    /// auto* para = text->GetAncestor<Paragraph>();
    /// auto* body = text->GetAncestor<Body>();
    /// ```
    template <typename T>
    [[nodiscard]] auto GetAncestor() const -> T* {
        auto* current = GetParent();
        while (current) {
            if (auto* typed = current->As<T>()) {
                return typed;
            }
            current = current->GetParent();
        }
        return nullptr;
    }

    // ===== Self Operations =====

    /// Remove this element from its parent
    ///
    /// Removes the current element from its parent's child collection.
    /// After removal, the element's parent pointer is set to nullptr.
    ///
    /// @return true if successfully removed, false if has no parent
    ///
    /// @example
    /// ```cpp
    /// auto* para = body->GetFirstChild<Paragraph>();
    /// para->Remove();  // para is no longer a child of body
    /// ```
    auto Remove() -> bool;

    // ===== Checked Non-Throwing Mutation APIs =====

    [[nodiscard]] auto TryAppendChild(std::unique_ptr<OpenXmlElement> child)
        -> std::expected<OpenXmlElement*, DomError>;

    template <typename T>
        requires std::derived_from<T, OpenXmlElement> && (!std::same_as<std::remove_cv_t<T>, OpenXmlElement>)
    [[nodiscard]] auto TryAppendChild(std::unique_ptr<T> child) -> std::expected<T*, DomError> {
        auto res = TryAppendChild(std::unique_ptr<OpenXmlElement>(std::move(child)));
        if (!res) {
            return std::unexpected(res.error());
        }
        return static_cast<T*>(*res);
    }

    template <typename T, typename... Args>
        requires std::derived_from<T, OpenXmlElement> && std::constructible_from<T, Args...>
    [[nodiscard]] auto TryAppendChild(Args&&... args) -> std::expected<T*, DomError> {
        return TryAppendChild(std::make_unique<T>(std::forward<Args>(args)...));
    }

    [[nodiscard]] auto TryPrependChild(std::unique_ptr<OpenXmlElement> child)
        -> std::expected<OpenXmlElement*, DomError>;

    template <typename T>
        requires std::derived_from<T, OpenXmlElement> && (!std::same_as<std::remove_cv_t<T>, OpenXmlElement>)
    [[nodiscard]] auto TryPrependChild(std::unique_ptr<T> child) -> std::expected<T*, DomError> {
        auto res = TryPrependChild(std::unique_ptr<OpenXmlElement>(std::move(child)));
        if (!res) {
            return std::unexpected(res.error());
        }
        return static_cast<T*>(*res);
    }

    template <typename T, typename... Args>
        requires std::derived_from<T, OpenXmlElement> && std::constructible_from<T, Args...>
    [[nodiscard]] auto TryPrependChild(Args&&... args) -> std::expected<T*, DomError> {
        return TryPrependChild(std::make_unique<T>(std::forward<Args>(args)...));
    }

    [[nodiscard]] auto TryInsertBefore(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
        -> std::expected<OpenXmlElement*, DomError>;

    template <typename T>
        requires std::derived_from<T, OpenXmlElement> && (!std::same_as<std::remove_cv_t<T>, OpenXmlElement>)
    [[nodiscard]] auto TryInsertBefore(std::unique_ptr<T> child, OpenXmlElement* refChild)
        -> std::expected<T*, DomError> {
        auto res = TryInsertBefore(std::unique_ptr<OpenXmlElement>(std::move(child)), refChild);
        if (!res) {
            return std::unexpected(res.error());
        }
        return static_cast<T*>(*res);
    }

    [[nodiscard]] auto TryInsertAfter(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
        -> std::expected<OpenXmlElement*, DomError>;

    template <typename T>
        requires std::derived_from<T, OpenXmlElement> && (!std::same_as<std::remove_cv_t<T>, OpenXmlElement>)
    [[nodiscard]] auto TryInsertAfter(std::unique_ptr<T> child, OpenXmlElement* refChild)
        -> std::expected<T*, DomError> {
        auto res = TryInsertAfter(std::unique_ptr<OpenXmlElement>(std::move(child)), refChild);
        if (!res) {
            return std::unexpected(res.error());
        }
        return static_cast<T*>(*res);
    }

    [[nodiscard]] auto TryInsertAt(size_t index, std::unique_ptr<OpenXmlElement> child)
        -> std::expected<OpenXmlElement*, DomError>;

    template <typename T>
        requires std::derived_from<T, OpenXmlElement> && (!std::same_as<std::remove_cv_t<T>, OpenXmlElement>)
    [[nodiscard]] auto TryInsertAt(size_t index, std::unique_ptr<T> child) -> std::expected<T*, DomError> {
        auto res = TryInsertAt(index, std::unique_ptr<OpenXmlElement>(std::move(child)));
        if (!res) {
            return std::unexpected(res.error());
        }
        return static_cast<T*>(*res);
    }

    [[nodiscard]] auto TryRemoveChild(OpenXmlElement* child)
        -> std::expected<std::unique_ptr<OpenXmlElement>, DomError>;

    [[nodiscard]] auto TryRemove() -> std::expected<void, DomError>;

    [[nodiscard]] auto TryReplaceChild(OpenXmlElement* oldChild, std::unique_ptr<OpenXmlElement> newChild)
        -> std::expected<std::unique_ptr<OpenXmlElement>, DomError>;

    // ===== Sibling Range Queries =====

    /// Get all preceding sibling elements
    ///
    /// Returns all siblings that come before this element in document order.
    ///
    /// @return Vector of preceding siblings (first to this-1)
    ///
    /// @example
    /// ```cpp
    /// auto* thirdPara = body->GetChildAt(2);
    /// auto before = thirdPara->ElementsBefore();
    /// // before contains the first and second paragraphs
    /// ```
    [[nodiscard]] auto ElementsBefore() const -> std::vector<OpenXmlElement*>;

    /// Get all following sibling elements
    ///
    /// Returns all siblings that come after this element in document order.
    ///
    /// @return Vector of following siblings (this+1 to last)
    ///
    /// @example
    /// ```cpp
    /// auto* firstPara = body->GetFirstChild<Paragraph>();
    /// auto after = firstPara->ElementsAfter();
    /// // after contains all paragraphs after the first one
    /// ```
    [[nodiscard]] auto ElementsAfter() const -> std::vector<OpenXmlElement*>;

    // ===== Cloning =====

    /// Clone element (deep copy)
    ///
    /// Creates a deep copy of the current element and all its child elements.
    ///
    /// @return Cloned element
    [[nodiscard]] virtual auto Clone() const -> std::unique_ptr<OpenXmlElement> = 0;

    /// Clone element with controllable depth
    ///
    /// Creates a copy of the current element. When deep is true, also clones
    /// all child elements recursively. When deep is false, only clones the
    /// element itself with its attributes and namespace declarations.
    ///
    /// @param deep If true, performs deep copy including all children.
    ///             If false, performs shallow copy (element only).
    /// @return Cloned element
    ///
    /// @example
    /// ```cpp
    /// // Deep clone (same as Clone())
    /// auto deepCopy = element->CloneNode(true);
    ///
    /// // Shallow clone (element only, no children)
    /// auto shallowCopy = element->CloneNode(false);
    /// ```
    [[nodiscard]] virtual auto CloneNode(bool deep) const -> std::unique_ptr<OpenXmlElement>;

    // ===== Attribute Access =====

    /// Get attribute value
    ///
    /// The returned view is borrowed. Reading other attributes or elements
    /// does not invalidate it. Copy it before mutating, moving or destroying
    /// this element. Synchronize shared DOM access (formatted values are lazy).
    /// @param name Attribute name
    /// @return Attribute value, or empty string if not exists
    [[nodiscard]] virtual auto GetAttribute(std::string_view name) const -> std::string_view;

    /// Get attribute with namespace-aware (localName, namespaceUri) matching.
    [[nodiscard]] auto GetAttribute(std::string_view localName, std::string_view namespaceUri) const
        -> std::optional<OpenXmlAttribute>;

    /// Set attribute value
    ///
    /// Non-virtual entry point. Generated elements are dispatched through
    /// ElementMetadata::setAttribute; other elements through SetAttributeCore().
    /// Neither path adds a per-class DLL export.
    ///
    /// @param name Attribute name
    /// @param value Attribute value
    void SetAttribute(std::string_view name, std::string_view value);

    /// Set attribute with namespace-aware matching and UTF-8 / XML 1.0 validation.
    [[nodiscard]] auto SetAttribute(std::string_view localName, std::string_view namespaceUri, std::string_view value)
        -> std::expected<void, DomError>;

    /// Check if attribute exists
    ///
    /// @param name Attribute name
    /// @return true if exists
    [[nodiscard]] virtual auto HasAttribute(std::string_view name) const -> bool;

    /// Remove attribute
    ///
    /// @param name Attribute name
    virtual void RemoveAttribute(std::string_view name);

    /// Remove attribute by (localName, namespaceUri); returns true if removed.
    auto RemoveAttribute(std::string_view localName, std::string_view namespaceUri) -> bool;

    /// Get all attribute names
    ///
    /// @return List of attribute names
    [[nodiscard]] virtual auto GetAttributeNames() const -> std::vector<std::string>;

    /// Check if element has any attributes
    ///
    /// @return true if element has one or more attributes
    [[nodiscard]] virtual auto HasAttributes() const -> bool;

    /// Get all attributes as name-value pairs
    ///
    /// @return Vector of attribute name-value pairs
    [[nodiscard]] virtual auto GetAttributes() const -> std::vector<std::pair<std::string, std::string>>;

    /// Clear all attributes
    ///
    /// Removes all attributes from the element.
    virtual void ClearAllAttributes();

    /// Set multiple attributes at once
    ///
    /// Sets all attributes from the provided collection. This is more efficient
    /// than calling SetAttribute() multiple times when setting many attributes.
    ///
    /// @param attributes Vector of attribute name-value pairs to set
    ///
    /// @example
    /// ```cpp
    /// std::vector<std::pair<std::string, std::string>> attrs = {
    ///     {"id", "para1"},
    ///     {"class", "heading"},
    ///     {"style", "bold"}
    /// };
    /// element->SetAttributes(attrs);
    /// ```
    virtual void SetAttributes(const std::vector<std::pair<std::string, std::string>>& attributes);

    // ===== Extended Attributes =====

    /// Get extended attributes (attributes not defined in schema)
    ///
    /// Returns attributes that are not part of the element's schema definition.
    /// These are typically custom attributes or attributes from other namespaces.
    ///
    /// @return Vector of extended attribute name-value pairs
    ///
    /// @example
    /// ```cpp
    /// auto extAttrs = element->GetExtendedAttributes();
    /// for (const auto& [name, value] : extAttrs) {
    ///     std::cout << name << "=" << value << "\n";
    /// }
    /// ```
    [[nodiscard]] virtual auto GetExtendedAttributes() const -> std::vector<std::pair<std::string, std::string>>;

    /// Get extended attributes as order-preserving OpenXmlAttribute values.
    [[nodiscard]] auto ExtendedAttributes() const -> std::vector<OpenXmlAttribute>;

    /// Set an extended attribute
    ///
    /// Sets an attribute that is not part of the element's schema.
    /// This can be used to add custom attributes or attributes from other namespaces.
    ///
    /// @param name Attribute name (can include namespace prefix, e.g., "custom:attr")
    /// @param value Attribute value
    virtual void SetExtendedAttribute(std::string_view name, std::string_view value);

    /// Removes an extended attribute by name, if present.
    ///
    /// Used by generated enum/list attribute setters to clear a previously
    /// preserved raw value (E5) so a freshly set typed value is not shadowed by
    /// a stale raw string on subsequent serialization/inspection.
    virtual void ClearExtendedAttribute(std::string_view name);

    /// Check if element has any extended attributes
    ///
    /// @return true if element has extended attributes
    [[nodiscard]] virtual auto HasExtendedAttributes() const -> bool;

    // ===== Markup Compatibility Attributes =====

    /// MC (Markup Compatibility) attributes container
    ///
    /// Contains attributes from the Markup Compatibility namespace
    /// (http://schemas.openxmlformats.org/markup-compatibility/2006)
    struct MCAttributes {
        /// mc:Ignorable - Space-separated list of namespace prefixes that can be ignored
        std::string ignorable;

        /// mc:ProcessContent - Space-separated list of namespace prefixes whose content should be processed
        std::string processContent;

        /// mc:MustUnderstand - Space-separated list of namespace prefixes that must be understood
        std::string mustUnderstand;

        /// mc:PreserveElements - Space-separated list of qualified element names to preserve
        std::string preserveElements;

        /// mc:PreserveAttributes - Space-separated list of qualified attribute names to preserve
        std::string preserveAttributes;

        /// Check if any MC attribute is set
        [[nodiscard]] bool IsEmpty() const {
            return ignorable.empty() && processContent.empty() && mustUnderstand.empty() && preserveElements.empty() &&
                   preserveAttributes.empty();
        }

        operator MarkupCompatibilityAttributes() const {
            return MarkupCompatibilityAttributes{
                .Ignorable = ignorable,
                .ProcessContent = processContent,
                .MustUnderstand = mustUnderstand,
                .PreserveElements = preserveElements,
                .PreserveAttributes = preserveAttributes,
            };
        }
    };

    /// Get Markup Compatibility attributes using C#-aligned MarkupCompatibilityAttributes type.
    [[nodiscard]] auto GetMarkupCompatibilityAttributes() const -> MarkupCompatibilityAttributes {
        return static_cast<MarkupCompatibilityAttributes>(GetMCAttributes());
    }

    /// Set Markup Compatibility attributes using C#-aligned MarkupCompatibilityAttributes type.
    void SetMarkupCompatibilityAttributes(const MarkupCompatibilityAttributes& attrs) {
        MCAttributes mc;
        mc.ignorable = attrs.Ignorable;
        mc.processContent = attrs.ProcessContent;
        mc.mustUnderstand = attrs.MustUnderstand;
        mc.preserveElements = attrs.PreserveElements;
        mc.preserveAttributes = attrs.PreserveAttributes;
        SetMCAttributes(mc);
    }

    /// Get Markup Compatibility attributes
    ///
    /// Returns the MC attributes (mc:Ignorable, mc:ProcessContent, mc:MustUnderstand)
    /// for this element.
    ///
    /// @return MCAttributes struct containing all MC attribute values
    ///
    /// @example
    /// ```cpp
    /// auto mc = element->GetMCAttributes();
    /// if (!mc.ignorable.empty()) {
    ///     std::cout << "Ignorable: " << mc.ignorable << "\n";
    /// }
    /// ```
    [[nodiscard]] virtual auto GetMCAttributes() const -> MCAttributes;

    /// Set Markup Compatibility attributes
    ///
    /// Sets the MC attributes for this element. Pass empty strings to remove attributes.
    ///
    /// @param mcAttrs MCAttributes struct with values to set
    ///
    /// @example
    /// ```cpp
    /// OpenXmlElement::MCAttributes mc;
    /// mc.ignorable = "w14 w15";
    /// element->SetMCAttributes(mc);
    /// ```
    virtual void SetMCAttributes(const MCAttributes& mcAttrs);

    /// Check if element has any MC attributes
    ///
    /// @return true if element has any mc:Ignorable, mc:ProcessContent, or mc:MustUnderstand
    [[nodiscard]] virtual auto HasMCAttributes() const -> bool;

    // ===== Namespace Operations =====

    /// Get all namespace declarations on this element
    ///
    /// Returns a list of prefix-URI pairs for all namespace declarations
    /// defined on this element (xmlns:prefix="uri" attributes).
    ///
    /// @return Vector of (prefix, uri) pairs
    ///
    /// @example
    /// ```cpp
    /// auto decls = element->GetNamespaceDeclarations();
    /// for (const auto& [prefix, uri] : decls) {
    ///     std::cout << "xmlns:" << prefix << "=\"" << uri << "\"\n";
    /// }
    /// ```
    [[nodiscard]] virtual auto GetNamespaceDeclarations() const -> std::vector<std::pair<std::string, std::string>>;

    /// Convenience alias for GetNamespaceDeclarations().
    [[nodiscard]] auto NamespaceDeclarations() const -> std::vector<std::pair<std::string, std::string>> {
        return GetNamespaceDeclarations();
    }

    /// Add a namespace declaration with conflict checking.
    [[nodiscard]] auto TryAddNamespaceDeclaration(std::string_view prefix, std::string_view uri)
        -> std::expected<void, DomError>;

    /// Whether the element carries any xmlns declaration. Non-virtual inline
    /// fast path used by the serializer to skip the vector-allocating
    /// GetNamespaceDeclarations() in the common (no-declaration) case.
    [[nodiscard]] auto HasNamespaceDeclarations() const -> bool {
        return rare_ && rare_->namespaceDeclarations && !rare_->namespaceDeclarations->empty();
    }

    /// Add a namespace declaration to this element
    ///
    /// Adds an xmlns:prefix="uri" attribute to this element.
    ///
    /// @param prefix Namespace prefix (empty for default namespace)
    /// @param uri Namespace URI
    ///
    /// @example
    /// ```cpp
    /// element->AddNamespaceDeclaration("w", "http://schemas.openxmlformats.org/wordprocessingml/2006/main");
    /// ```
    virtual void AddNamespaceDeclaration(std::string_view prefix, std::string_view uri);

    /// Remove a namespace declaration from this element
    ///
    /// Removes the xmlns:prefix attribute from this element.
    ///
    /// @param prefix Namespace prefix to remove
    virtual void RemoveNamespaceDeclaration(std::string_view prefix);

    /// Look up namespace URI by prefix
    ///
    /// Searches this element and its ancestors for a namespace declaration
    /// with the given prefix.
    ///
    /// @param prefix Namespace prefix to look up
    /// @return Namespace URI if found, std::nullopt otherwise
    ///
    /// @example
    /// ```cpp
    /// auto uri = element->LookupNamespace("w");
    /// if (uri) {
    ///     std::cout << "w: " << *uri << "\n";
    /// }
    /// ```
    [[nodiscard]] virtual auto LookupNamespace(std::string_view prefix) const -> std::optional<std::string>;

    /// Look up namespace prefix by URI
    ///
    /// Searches this element and its ancestors for a namespace declaration
    /// with the given URI.
    ///
    /// @param uri Namespace URI to look up
    /// @return Namespace prefix if found, std::nullopt otherwise
    [[nodiscard]] virtual auto LookupPrefix(std::string_view uri) const -> std::optional<std::string>;

    // ===== XML Serialization =====

    /// Serialize to XML string
    ///
    /// @return XML string representation
    [[nodiscard]] virtual auto ToXmlString() const -> std::string;

    /// Get outer XML (includes element itself)
    ///
    /// @return Outer XML string
    [[nodiscard]] virtual auto GetOuterXml() const -> std::string;

    /// Non-throwing outer XML accessor.
    [[nodiscard]] auto OuterXml() const -> std::expected<std::string, DomError> { return GetOuterXml(); }

    /// Serialize outer XML directly to output stream (zero-copy optimization)
    ///
    /// This is more efficient than GetOuterXml() for large documents as it
    /// writes directly to the stream without creating intermediate strings.
    ///
    /// @param os Output stream to write to
    virtual void SerializeOuterXmlTo(std::ostream& os) const;

    /// Serialize outer XML into a string buffer (fast path).
    ///
    /// Used by GetOuterXml() and the save pipeline. std::string::append is
    /// memcpy-class (no ostream virtual dispatch / streambuf checks per byte),
    /// which is a measurable win for the whole-document re-serialization that
    /// Save() performs. The ostream overload remains for external callers.
    virtual void SerializeOuterXmlTo(std::string& out) const;

    /// Serialize this element's own typed schema attributes (``name="value"``
    /// pairs) directly into the buffer.
    ///
    /// Generated classes override this to walk their typed attribute members
    /// directly, bypassing the GetAttributeNames()+GetAttribute() string-name
    /// indirection on the serialization hot path (no per-element vector
    /// allocation, no string comparison, no formatted value storage). Only
    /// attributes that carry a typed value are written -- this matches the
    /// semantics of GetAttributeNames() exactly, so enum/list attributes whose
    /// raw value is preserved via extendedAttributes_ (parse-failure case)
    /// remain owned by WritePreservedAttributesTo() and are NOT written here.
    ///
    /// The default implementation (used by handwritten elements such as
    /// OpenXmlUnknownElement) falls back to GetAttributeNames()+GetAttribute(),
    /// preserving the original behavior.
    virtual void SerializeAttributesTo(std::string& out) const;

    /// Get inner XML (contains only child elements)
    ///
    /// @return Inner XML string
    [[nodiscard]] virtual auto GetInnerXml() const -> std::string;

    /// Non-throwing inner XML accessor.
    [[nodiscard]] auto InnerXml() const -> std::expected<std::string, DomError> { return GetInnerXml(); }

    /// Atomically parse and replace inner XML children (leaves element unchanged on error).
    [[nodiscard]] auto SetInnerXml(std::string_view xml) -> std::expected<void, DomError>;

    /// Serialize inner XML directly to output stream (zero-copy optimization)
    ///
    /// @param os Output stream to write to
    virtual void SerializeInnerXmlTo(std::ostream& os) const;

    /// Serialize inner XML into a string buffer (fast path; see
    /// SerializeOuterXmlTo(std::string&)).
    virtual void SerializeInnerXmlTo(std::string& out) const;

    /// Check if element has inner content (for optimization)
    ///
    /// Returns true if element has children or text content.
    /// Used to avoid unnecessary string allocations during serialization.
    ///
    /// @return True if element has inner content
    [[nodiscard]] virtual auto HasInnerContent() const -> bool;

    /// Write this element to an OpenXmlWriter
    ///
    /// Writes the element's start tag, content (including children), and end tag
    /// to the specified writer. Uses streaming output for efficiency.
    ///
    /// @param writer The OpenXmlWriter to write to
    ///
    /// @example
    /// ```cpp
    /// std::ostringstream oss;
    /// OpenXmlPartWriter writer(oss);
    /// writer.WriteStartDocument();
    /// element->WriteTo(writer);
    /// writer.Close();
    /// ```
    virtual void WriteTo(OpenXmlWriter& writer) const;

    // ===== Utility Methods =====

    /// Get element's text content
    ///
    /// Recursively get text content from all descendant Text elements.
    ///
    /// @return Text content
    [[nodiscard]] virtual auto GetTextContent() const -> std::string;

    /// Check if two elements are equal
    ///
    /// @param other Another element
    /// @return true if equal
    [[nodiscard]] virtual auto Equals(const OpenXmlElement& other) const -> bool;

    // ===== XML Deserialization (implemented by subclasses) =====

    /// Load element and its subtree from pugixml node
    ///
    /// Subclasses implement this method to deserialize element state from XML node.
    /// Includes loading attributes and recursively loading child elements.
    /// Default implementation is empty (only loads attributes).
    ///
    /// @param node pugixml's xml_node object
    virtual void LoadFromXmlNode(const void* node);  // void* to avoid pugixml header dependency

    /// Load attributes from attribute map
    ///
    /// Subclasses implement this method to load XML attributes into member variables.
    /// Default implementation is empty (does nothing).
    ///
    /// @param attributes Map from attribute name to attribute value
    virtual void LoadAttributes(const std::map<std::string, std::string>& attributes) {
        // Default implementation: do nothing
        (void)attributes;
    }

    /// Preserve non-schema XML attributes after the typed element has loaded.
    ///
    /// Core readers call this with the original lexical attribute map after
    /// LoadAttributes()/LoadFromXmlNode(). It retains local namespace
    /// declarations, the standard mc:* attributes, and arbitrary attributes
    /// that the typed schema loader did not consume.
    void LoadPreservedAttributes(const std::map<std::string, std::string>& attributes);

    /// As above, but classifies attributes directly from a pugixml xml_node.
    ///
    /// This avoids materializing a map<string, string> for every known parsed
    /// element. `node` must point to a `const pugi::xml_node`; void* keeps the
    /// pugixml dependency out of this public header.
    void LoadPreservedAttributes(const void* node);

    /// Write MC and extended attributes after normal schema attributes.
    ///
    /// This is public only for the core streaming writer; normal callers should
    /// use GetOuterXml()/SerializeOuterXmlTo instead.
    void WritePreservedAttributesTo(std::ostream& os) const;
    void WritePreservedAttributesTo(std::string& out) const;

    /// Copy namespace declarations, MC attributes, and extended attributes.
    ///
    /// Does not copy parent ownership, feature caches, annotations, or children.
    /// Generated Clone() implementations will invoke this through their Phase 5
    /// copy chain; handwritten CloneNode()/unknown clones use it today.
    void CopyBaseMetadataTo(OpenXmlElement& destination) const;

    // ===== Annotation API =====

    /// Add an annotation object of type T to this element.
    ///
    /// Multiple annotations of the same type are allowed.
    /// The annotation is stored by value (copied/moved into shared_ptr<T>).
    ///
    /// @tparam T Annotation type (any copyable or movable type)
    /// @param annotation Annotation object to attach
    ///
    /// @example
    /// ```cpp
    /// element->AddAnnotation(std::string("my note"));
    /// element->AddAnnotation(MyCustomData{42, "hello"});
    /// ```
    template <typename T>
    void AddAnnotation(T annotation) {
        if (!rare_) {
            rare_ = std::make_unique<RareData>();
        }
        rare_->annotations.push_back({features::TypeOf<T>(), std::make_shared<T>(std::move(annotation))});
    }

    /// Get the first annotation of type T.
    ///
    /// @tparam T Annotation type to retrieve
    /// @return Pointer to first annotation of type T, or nullptr if not found
    ///
    /// @example
    /// ```cpp
    /// auto* note = element->Annotation<std::string>();
    /// if (note) std::cout << *note;
    /// ```
    template <typename T>
    [[nodiscard]] auto Annotation() const -> T* {
        if (!rare_) {
            return nullptr;
        }
        for (const auto& entry : rare_->annotations) {
            if (entry.type == features::TypeOf<T>())
                return static_cast<T*>(entry.data.get());
        }
        return nullptr;
    }

    /// Get all annotations of type T.
    ///
    /// @tparam T Annotation type to retrieve
    /// @return Vector of raw pointers to all annotations of type T
    template <typename T>
    [[nodiscard]] auto Annotations() const -> std::vector<T*> {
        std::vector<T*> result;
        if (!rare_) {
            return result;
        }
        for (const auto& entry : rare_->annotations) {
            if (entry.type == features::TypeOf<T>())
                result.push_back(static_cast<T*>(entry.data.get()));
        }
        return result;
    }

    /// Remove all annotations of type T.
    ///
    /// @tparam T Annotation type to remove
    template <typename T>
    void RemoveAnnotations() {
        if (!rare_) {
            return;
        }
        auto& annotations = rare_->annotations;
        auto it = std::remove_if(annotations.begin(), annotations.end(),
                                 [](const AnnotationEntry& e) { return e.type == features::TypeOf<T>(); });
        annotations.erase(it, annotations.end());
    }

   protected:
    /// Attribute write customization point behind SetAttribute() for elements
    /// without a metadata setter (handwritten elements, test doubles). The
    /// default stores the name/value as an extended attribute.
    virtual void SetAttributeCore(std::string_view name, std::string_view value);

   private:
    // OpenXmlPart (packaging) attaches itself as the dirty listener when it
    // adopts a root element, and clears it on release. Fully qualified because
    // this header lives inside namespace openxml::core.
    friend class ::openxml::packaging::OpenXmlPart;
    friend struct ::openxml::packaging::detail::PartContentAccess;

   protected:
    // Protected constructors, only derived classes can construct
    OpenXmlElement() = default;

    /// Keep one stable string per formatted attribute, only on demand.
    [[nodiscard]] auto StoreFormattedAttribute(std::string_view name, std::string value) const -> std::string_view;

    /// Look up a raw extended attribute by name (empty when absent).
    ///
    /// Generated element GetAttribute() implementations use this instead of
    /// touching extendedAttributes_ directly (keeps the base layout free to
    /// change without regenerating 4,500 files).
    [[nodiscard]] auto FindExtendedAttribute(std::string_view name) const -> std::string_view {
        if (!rare_ || !rare_->extendedAttributes) {
            return {};
        }
        const auto it = rare_->extendedAttributes->find(std::string(name));
        if (it == rare_->extendedAttributes->end()) {
            return {};
        }
        return it->second;
    }

    // Subclasses reach the lazily allocated maps through FindExtendedAttribute()
    // and the public SetExtendedAttribute()/GetExtendedAttributes() API. No
    // accessor is added here on purpose: every member of a dllexport class is
    // exported, and the DLL export budget is nearly exhausted.

    // Prevent copy, allow move
    OpenXmlElement(const OpenXmlElement&) = delete;
    OpenXmlElement& operator=(const OpenXmlElement&) = delete;
    OpenXmlElement(OpenXmlElement&&) = default;
    OpenXmlElement& operator=(OpenXmlElement&&) = default;

    /// Create Feature collection
    ///
    /// Subclasses can override this method to create custom Feature collections.
    /// Default implementation creates a Feature collection inherited from parent element.
    ///
    /// @return Feature collection
    [[nodiscard]] virtual std::unique_ptr<features::IFeatureCollection> CreateFeatures() const {
        // If has parent element, inherit Feature from parent
        if (parent_) {
            return std::make_unique<features::FeatureCollection>(&parent_->Features());
        }
        return std::make_unique<features::FeatureCollection>();
    }

    // Parent element pointer (non-owning)
    OpenXmlElement* parent_ = nullptr;

   private:
    friend class OpenXmlCompositeElement;
    friend class detail::NamespaceScope;

    // Use the hot slot for navigation. Only a part root needs a dirty listener.
    std::size_t siblingIndex_ = 0;
    [[nodiscard]] auto SiblingIndex(std::span<const std::unique_ptr<OpenXmlElement>> siblings) const -> std::size_t;

    template <typename T>
    void CollectTypedDescendants(std::vector<T*>& result) const {
        for (const auto& child : GetChildSpan()) {
            if (!child) {
                continue;
            }
            if (auto* typed = child->As<T>()) {
                result.push_back(typed);
            }
            child->CollectTypedDescendants<T>(result);
        }
    }
    // Annotation storage entry
    struct AnnotationEntry {
        features::FeatureKey type;
        std::shared_ptr<void> data;
        AnnotationEntry(features::FeatureKey t, std::shared_ptr<void> d) : type(t), data(std::move(d)) {}
    };

    // Cold/optional per-element state consolidated into a single RareData
    // sidecar so common DOM elements pay only 32 bytes (vptr + parent_ +
    // siblingIndex_ + rare_) and zero heap allocations for unused maps, vectors,
    // MC attributes, annotations, or features.
    struct RareData {
        std::unique_ptr<std::map<std::string, std::string>> namespaceDeclarations;
        std::unique_ptr<std::map<std::string, std::string>> extendedAttributes;
        std::vector<OpenXmlAttribute> orderedExtendedAttributes;
        std::unique_ptr<MCAttributes> mcAttributes;
        std::vector<AnnotationEntry> annotations;
        std::unique_ptr<features::IFeatureCollection> features;
        // Needed only if another namespace occupies the schema prefix.
        std::unique_ptr<std::string> serializationPrefix;
        PartDirtyListener* partOwner = nullptr;
        std::unique_ptr<std::map<std::string, std::string, std::less<>>> formattedAttributes;
    };
    mutable std::unique_ptr<RareData> rare_;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_OPENXMLELEMENT_HPP
