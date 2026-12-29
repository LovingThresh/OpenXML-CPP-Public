#include "openxml/core/OpenXmlElement.hpp"

#include "StrictDrawing.hpp"

#include <algorithm>
#include <ranges>
#include <sstream>

#include <pugixml.hpp>

#include "openxml/core/OpenXmlCompositeElement.hpp"
#include "openxml/core/OpenXmlWriter.hpp"
#include "openxml/internal/BoundedXml.hpp"
#include "openxml/internal/XmlEscape.hpp"

namespace openxml::core {

// ============================================================================
// Part-dirty propagation
// ============================================================================

// Per-thread suppression depth. While any PartDirtySuppress is active,
// MarkPartDirty() is a no-op -- used around XML parse entry points so the
// mutations performed while materializing a freshly loaded tree are not
// misreported as user edits.
namespace {
thread_local std::size_t g_suppressPartDirty = 0;

// Lazily materialize a cold sidecar or optional container. Kept as a
// file-local helper so the exported element surface does not grow: every member
// of a dllexport class is exported, and the export budget is nearly exhausted.
template <class T>
auto EnsureSlot(std::unique_ptr<T>& slot) -> T& {
    if (!slot) {
        slot = std::make_unique<T>();
    }
    return *slot;
}
}  // namespace

PartDirtySuppress::PartDirtySuppress() {
    ++g_suppressPartDirty;
}
PartDirtySuppress::~PartDirtySuppress() {
    --g_suppressPartDirty;
}

void OpenXmlElement::MarkPartDirty() {
    if (g_suppressPartDirty) {
        return;
    }
    // Walk up to the root element; only the root carries the Part owner.
    auto* root = this;
    while (root->parent_ != nullptr) {
        root = root->parent_;
    }
    if (auto* owner = root->GetPartOwner()) {
        owner->OnPartDirty();
    }
}

// ============================================================================
// OpenXmlElement Implementation
// ============================================================================

auto OpenXmlElement::GetPrefix() const -> std::string_view {
    // Default implementation: return empty string
    // Derived classes should override to return their namespace prefix
    return {};
}

auto OpenXmlElement::GetQualifiedName() const -> std::string {
    auto prefix = GetPrefix();
    auto localName = GetLocalName();

    if (prefix.empty()) {
        return std::string(localName);
    }

    // Return "prefix:localName"
    std::string result;
    result.reserve(prefix.size() + 1 + localName.size());
    result.append(prefix);
    result.push_back(':');
    result.append(localName);
    return result;
}

namespace {

constexpr std::string_view kXmlNamespace = "http://www.w3.org/XML/1998/namespace";
constexpr std::string_view kXmlnsNamespace = "http://www.w3.org/2000/xmlns/";
constexpr std::string_view kMcNamespace = "http://schemas.openxmlformats.org/markup-compatibility/2006";

auto SplitQName(std::string_view qname) -> std::pair<std::string_view, std::string_view> {
    const auto colon = qname.find(':');
    if (colon == std::string_view::npos) {
        return {std::string_view{}, qname};
    }
    return {qname.substr(0, colon), qname.substr(colon + 1)};
}

auto JoinQName(std::string_view prefix, std::string_view localName) -> std::string {
    if (prefix.empty()) {
        return std::string(localName);
    }
    std::string result;
    result.reserve(prefix.size() + 1 + localName.size());
    result.append(prefix);
    result.push_back(':');
    result.append(localName);
    return result;
}

auto ResolvePrefixUri(const openxml::core::OpenXmlElement& elem, std::string_view prefix) -> std::string {
    if (prefix.empty()) {
        return {};
    }
    if (prefix == "xml") {
        return std::string(kXmlNamespace);
    }
    if (prefix == "xmlns") {
        return std::string(kXmlnsNamespace);
    }
    if (auto found = elem.LookupNamespace(prefix)) {
        return *found;
    }
    if (!elem.GetPrefix().empty() && elem.GetPrefix() == prefix) {
        return std::string(elem.GetNamespaceUri());
    }
    return {};
}

auto WouldCreateCycle(const openxml::core::OpenXmlElement* parent,
                      const openxml::core::OpenXmlElement* candidate) noexcept -> bool {
    if (!candidate) {
        return false;
    }
    for (const auto* cur = parent; cur != nullptr; cur = cur->GetParent()) {
        if (cur == candidate) {
            return true;
        }
    }
    return false;
}

}  // namespace

auto OpenXmlElement::FirstChild() const -> OpenXmlElement* {
    const auto children = GetChildSpan();
    return children.empty() ? nullptr : children.front().get();
}

auto OpenXmlElement::GetChildSpan() const -> std::span<const std::unique_ptr<OpenXmlElement>> {
    if (const auto* composite = this->As<OpenXmlCompositeElement>()) {
        return composite->GetChildren();
    }
    return {};
}

auto OpenXmlElement::Descendants() const -> std::vector<OpenXmlElement*> {
    if (const auto* composite = this->As<OpenXmlCompositeElement>()) {
        return composite->GetDescendants();
    }
    return {};
}

auto OpenXmlElement::GetDepth() const -> size_t {
    size_t depth = 0;
    const OpenXmlElement* current = GetParent();
    while (current != nullptr) {
        ++depth;
        current = current->GetParent();
    }
    return depth;
}

// ============================================================================
// Sibling Navigation
// ============================================================================

auto OpenXmlElement::SiblingIndex(std::span<const std::unique_ptr<OpenXmlElement>> siblings) const -> std::size_t {
    // A mutable GetChildren() span can bypass the indexed mutators. Never
    // trust a stale slot or a manually assigned parent without checking it.
    if (siblingIndex_ < siblings.size() && siblings[siblingIndex_].get() == this)
        return siblingIndex_;
    // Repair the whole range once after a direct reorder, so the remaining
    // sequential walk still takes constant time per sibling.
    auto index = siblings.size();
    for (std::size_t i = 0; i < siblings.size(); ++i) {
        if (siblings[i]) {
            siblings[i]->siblingIndex_ = i;
            if (siblings[i].get() == this)
                index = i;
        }
    }
    return index;
}

auto OpenXmlElement::GetNextSibling() const -> OpenXmlElement* {
    const auto* parent = GetParent();
    if (!parent)
        return nullptr;
    const auto siblings = parent->GetChildSpan();
    const auto index = SiblingIndex(siblings);
    return index + 1 < siblings.size() ? siblings[index + 1].get() : nullptr;
}

auto OpenXmlElement::GetPreviousSibling() const -> OpenXmlElement* {
    const auto* parent = GetParent();
    if (!parent)
        return nullptr;
    const auto siblings = parent->GetChildSpan();
    const auto index = SiblingIndex(siblings);
    return index > 0 && index < siblings.size() ? siblings[index - 1].get() : nullptr;
}

// ============================================================================
// Ancestor Navigation
// ============================================================================

auto OpenXmlElement::GetAncestors() const -> std::vector<OpenXmlElement*> {
    std::vector<OpenXmlElement*> ancestors;

    auto* current = GetParent();
    while (current) {
        ancestors.push_back(current);
        current = current->GetParent();
    }

    return ancestors;
}

// ============================================================================
// Self Operations
// ============================================================================

auto OpenXmlElement::Remove() -> bool {
    // 1. Get parent element
    auto* parent = GetParent();
    if (parent == nullptr) {
        return false;
    }

    // 2. Cast parent to CompositeElement (only composite elements can have children)
    auto* composite = parent->As<OpenXmlCompositeElement>();
    if (composite == nullptr) {
        return false;
    }

    // 3. Remove this element from parent
    return composite->RemoveChild(this) != nullptr;
}

auto OpenXmlElement::TryAppendChild(std::unique_ptr<OpenXmlElement> child) -> std::expected<OpenXmlElement*, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot append null child element"});
    }
    if (child->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Child element already has a parent"});
    }
    if (WouldCreateCycle(this, child.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Appending child would create a cycle in the element tree"});
    }
    return &composite->AppendChild(std::move(child));
}

auto OpenXmlElement::TryPrependChild(std::unique_ptr<OpenXmlElement> child)
    -> std::expected<OpenXmlElement*, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot prepend null child element"});
    }
    if (child->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Child element already has a parent"});
    }
    if (WouldCreateCycle(this, child.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Prepending child would create a cycle in the element tree"});
    }
    return &composite->PrependChild(std::move(child));
}

auto OpenXmlElement::TryInsertBefore(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
    -> std::expected<OpenXmlElement*, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot insert null child element"});
    }
    if (child->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Child element already has a parent"});
    }
    if (WouldCreateCycle(this, child.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Inserting child would create a cycle in the element tree"});
    }
    if (refChild != nullptr && !composite->Contains(refChild)) {
        return std::unexpected(
            DomError{DomErrorCode::ReferenceNotChild, "Reference element is not a child of this element"});
    }
    return &composite->InsertBefore(std::move(child), refChild);
}

auto OpenXmlElement::TryInsertAfter(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
    -> std::expected<OpenXmlElement*, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot insert null child element"});
    }
    if (child->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Child element already has a parent"});
    }
    if (WouldCreateCycle(this, child.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Inserting child would create a cycle in the element tree"});
    }
    if (refChild != nullptr && !composite->Contains(refChild)) {
        return std::unexpected(
            DomError{DomErrorCode::ReferenceNotChild, "Reference element is not a child of this element"});
    }
    return &composite->InsertAfter(std::move(child), refChild);
}

auto OpenXmlElement::TryInsertAt(size_t index, std::unique_ptr<OpenXmlElement> child)
    -> std::expected<OpenXmlElement*, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot insert null child element"});
    }
    if (child->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Child element already has a parent"});
    }
    if (WouldCreateCycle(this, child.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Inserting child would create a cycle in the element tree"});
    }
    if (index > composite->GetChildCount()) {
        return std::unexpected(DomError{DomErrorCode::IndexOutOfRange, "Child insert index out of range"});
    }
    return &composite->InsertAt(index, std::move(child));
}

auto OpenXmlElement::TryRemoveChild(OpenXmlElement* child) -> std::expected<std::unique_ptr<OpenXmlElement>, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!child || !composite->Contains(child)) {
        return std::unexpected(
            DomError{DomErrorCode::ReferenceNotChild, "Target element is not a child of this element"});
    }
    return composite->RemoveChild(child);
}

auto OpenXmlElement::TryRemove() -> std::expected<void, DomError> {
    if (!GetParent()) {
        return std::unexpected(DomError{DomErrorCode::NoParent, "Element has no parent"});
    }
    if (!Remove()) {
        return std::unexpected(DomError{DomErrorCode::ReferenceNotChild, "Element could not be removed from parent"});
    }
    return {};
}

auto OpenXmlElement::TryReplaceChild(OpenXmlElement* oldChild, std::unique_ptr<OpenXmlElement> newChild)
    -> std::expected<std::unique_ptr<OpenXmlElement>, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Leaf elements cannot have child elements"});
    }
    if (!newChild) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Cannot replace with null child element"});
    }
    if (newChild->GetParent() != nullptr) {
        return std::unexpected(DomError{DomErrorCode::AlreadyHasParent, "Replacement child already has a parent"});
    }
    if (WouldCreateCycle(this, newChild.get())) {
        return std::unexpected(
            DomError{DomErrorCode::WouldCreateCycle, "Replacing child would create a cycle in the element tree"});
    }
    if (!oldChild || !composite->Contains(oldChild)) {
        return std::unexpected(
            DomError{DomErrorCode::ReferenceNotChild, "Target element is not a child of this element"});
    }
    return composite->ReplaceChild(oldChild, std::move(newChild));
}

// ============================================================================
// Sibling Range Queries
// ============================================================================

auto OpenXmlElement::ElementsBefore() const -> std::vector<OpenXmlElement*> {
    std::vector<OpenXmlElement*> result;

    // 1. Get parent element
    auto* parent = GetParent();
    if (parent == nullptr) {
        return result;
    }

    // 2. Cast parent to CompositeElement
    auto* composite = parent->As<OpenXmlCompositeElement>();
    if (composite == nullptr) {
        return result;
    }

    // 3. Iterate from first child until we reach this element
    auto children = composite->GetChildren();
    for (const auto& child : children) {
        if (child.get() == this) {
            break;
        }
        result.push_back(child.get());
    }

    return result;
}

auto OpenXmlElement::ElementsAfter() const -> std::vector<OpenXmlElement*> {
    std::vector<OpenXmlElement*> result;

    const auto* parent = GetParent();
    if (!parent)
        return result;
    const auto siblings = parent->GetChildSpan();
    const auto index = SiblingIndex(siblings);
    if (index < siblings.size()) {
        result.reserve(siblings.size() - index - 1);
        for (const auto& sibling : siblings.subspan(index + 1)) {
            if (!sibling)
                break;
            result.push_back(sibling.get());
        }
    }
    return result;
}

// ============================================================================
// Attribute Access (Default Implementation - Can be Overridden by Derived Classes)
// ============================================================================

auto OpenXmlElement::StoreFormattedAttribute(std::string_view name, std::string value) const -> std::string_view {
    // Node-based storage keeps other views stable, including short strings.
    // Reformat from the typed field so setters and reloads need no cache hooks.
    auto& values = EnsureSlot(EnsureSlot(rare_).formattedAttributes);
    auto it = values.find(name);
    if (it == values.end())
        it = values.emplace(std::string(name), std::move(value)).first;
    else if (it->second != value)
        it->second = std::move(value);
    return it->second;
}

auto OpenXmlElement::GetAttribute(std::string_view /*name*/) const -> std::string_view {
    // Default implementation: does not support attributes
    return {};
}

auto OpenXmlElement::GetAttribute(std::string_view localName, std::string_view namespaceUri) const
    -> std::optional<OpenXmlAttribute> {
    if (localName.empty()) {
        return std::nullopt;
    }

    // 1. Check order-preserving extended attributes (includes namespaceUri when set via SetAttribute(local, ns, val))
    if (rare_) {
        for (const auto& attr : rare_->orderedExtendedAttributes) {
            if (attr.localName != localName) {
                continue;
            }
            std::string_view effectiveNs = attr.namespaceUri;
            std::string resolved;
            if (effectiveNs.empty() && !attr.prefix.empty()) {
                resolved = ResolvePrefixUri(*this, attr.prefix);
                effectiveNs = resolved;
            }
            if (effectiveNs == namespaceUri) {
                return OpenXmlAttribute{attr.prefix, attr.localName, effectiveNs, attr.value};
            }
        }
    }

    // 2. Check typed schema / element-exposed attributes
    for (const auto& [name, value] : GetAttributes()) {
        const auto [pfx, loc] = SplitQName(name);
        if (loc != localName) {
            continue;
        }
        const std::string resolvedNs = ResolvePrefixUri(*this, pfx);
        if (resolvedNs == namespaceUri) {
            return OpenXmlAttribute{pfx, loc, resolvedNs, value};
        }
    }

    // 3. Check Markup Compatibility attributes
    if (namespaceUri == kMcNamespace) {
        const auto mc = GetMCAttributes();
        const std::string mcPrefix = LookupPrefix(kMcNamespace).value_or("mc");
        if (localName == "Ignorable" && !mc.ignorable.empty()) {
            return OpenXmlAttribute{mcPrefix, "Ignorable", kMcNamespace, mc.ignorable};
        }
        if (localName == "ProcessContent" && !mc.processContent.empty()) {
            return OpenXmlAttribute{mcPrefix, "ProcessContent", kMcNamespace, mc.processContent};
        }
        if (localName == "MustUnderstand" && !mc.mustUnderstand.empty()) {
            return OpenXmlAttribute{mcPrefix, "MustUnderstand", kMcNamespace, mc.mustUnderstand};
        }
        if (localName == "PreserveElements" && !mc.preserveElements.empty()) {
            return OpenXmlAttribute{mcPrefix, "PreserveElements", kMcNamespace, mc.preserveElements};
        }
        if (localName == "PreserveAttributes" && !mc.preserveAttributes.empty()) {
            return OpenXmlAttribute{mcPrefix, "PreserveAttributes", kMcNamespace, mc.preserveAttributes};
        }
    }

    return std::nullopt;
}

void OpenXmlElement::SetAttribute(std::string_view name, std::string_view value) {
    if (const auto setter = GetMetadata().setAttribute) {
        setter(*this, name, value);
        return;
    }
    SetAttributeCore(name, value);
}

auto OpenXmlElement::SetAttribute(std::string_view localName, std::string_view namespaceUri, std::string_view value)
    -> std::expected<void, DomError> {
    if (!detail::IsValidXmlNcName(localName)) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Invalid attribute local name"});
    }
    if (auto err = detail::ValidateXmlText(value)) {
        return std::unexpected(*err);
    }

    if (namespaceUri == kMcNamespace) {
        auto mc = GetMCAttributes();
        if (localName == "Ignorable") {
            mc.ignorable = std::string(value);
            SetMCAttributes(mc);
            return {};
        }
        if (localName == "ProcessContent") {
            mc.processContent = std::string(value);
            SetMCAttributes(mc);
            return {};
        }
        if (localName == "MustUnderstand") {
            mc.mustUnderstand = std::string(value);
            SetMCAttributes(mc);
            return {};
        }
        if (localName == "PreserveElements") {
            mc.preserveElements = std::string(value);
            SetMCAttributes(mc);
            return {};
        }
        if (localName == "PreserveAttributes") {
            mc.preserveAttributes = std::string(value);
            SetMCAttributes(mc);
            return {};
        }
    }

    std::string prefix;
    if (!namespaceUri.empty()) {
        if (namespaceUri == kXmlNamespace) {
            prefix = "xml";
        } else if (auto found = LookupPrefix(namespaceUri)) {
            prefix = *found;
        } else if (!GetPrefix().empty() && GetNamespaceUri() == namespaceUri) {
            prefix = std::string(GetPrefix());
        }
    }

    if (namespaceUri.empty() || !prefix.empty()) {
        const std::string qname = JoinQName(prefix, localName);
        SetAttribute(qname, value);
        if (rare_) {
            for (auto& attr : rare_->orderedExtendedAttributes) {
                if (attr.localName == localName && attr.prefix == prefix && attr.namespaceUri.empty()) {
                    attr.namespaceUri = std::string(namespaceUri);
                }
            }
        }
        return {};
    }

    // Namespace URI has no declared prefix on this subtree yet: preserve in orderedExtendedAttributes
    auto& rare = EnsureSlot(rare_);
    for (auto& attr : rare.orderedExtendedAttributes) {
        if (attr.localName == localName && attr.namespaceUri == namespaceUri) {
            attr.value = std::string(value);
            EnsureSlot(rare.extendedAttributes)[JoinQName(attr.prefix, localName)] = std::string(value);
            MarkPartDirty();
            return {};
        }
    }
    rare.orderedExtendedAttributes.emplace_back("", localName, namespaceUri, value);
    EnsureSlot(rare.extendedAttributes)[std::string(localName)] = std::string(value);
    MarkPartDirty();
    return {};
}

auto OpenXmlElement::HasAttribute(std::string_view name) const -> bool {
    const auto attributeNames = GetAttributeNames();
    return std::ranges::find(attributeNames, name) != attributeNames.end();
}

void OpenXmlElement::RemoveAttribute(std::string_view name) {
    ClearExtendedAttribute(name);
}

auto OpenXmlElement::RemoveAttribute(std::string_view localName, std::string_view namespaceUri) -> bool {
    if (localName.empty()) {
        return false;
    }

    if (namespaceUri == kMcNamespace && HasMCAttributes()) {
        auto mc = GetMCAttributes();
        bool changed = false;
        if (localName == "Ignorable" && !mc.ignorable.empty()) {
            mc.ignorable.clear();
            changed = true;
        } else if (localName == "ProcessContent" && !mc.processContent.empty()) {
            mc.processContent.clear();
            changed = true;
        } else if (localName == "MustUnderstand" && !mc.mustUnderstand.empty()) {
            mc.mustUnderstand.clear();
            changed = true;
        } else if (localName == "PreserveElements" && !mc.preserveElements.empty()) {
            mc.preserveElements.clear();
            changed = true;
        } else if (localName == "PreserveAttributes" && !mc.preserveAttributes.empty()) {
            mc.preserveAttributes.clear();
            changed = true;
        }
        if (changed) {
            SetMCAttributes(mc);
            return true;
        }
    }

    if (!rare_) {
        return false;
    }

    for (auto it = rare_->orderedExtendedAttributes.begin(); it != rare_->orderedExtendedAttributes.end(); ++it) {
        if (it->localName != localName) {
            continue;
        }
        std::string_view effectiveNs = it->namespaceUri;
        std::string resolved;
        if (effectiveNs.empty() && !it->prefix.empty()) {
            resolved = ResolvePrefixUri(*this, it->prefix);
            effectiveNs = resolved;
        }
        if (effectiveNs == namespaceUri) {
            const std::string qname = JoinQName(it->prefix, it->localName);
            rare_->orderedExtendedAttributes.erase(it);
            if (rare_->extendedAttributes) {
                rare_->extendedAttributes->erase(qname);
                if (rare_->extendedAttributes->empty()) {
                    rare_->extendedAttributes.reset();
                }
            }
            MarkPartDirty();
            return true;
        }
    }

    if (rare_->extendedAttributes) {
        for (auto it = rare_->extendedAttributes->begin(); it != rare_->extendedAttributes->end(); ++it) {
            const auto [pfx, loc] = SplitQName(it->first);
            if (loc == localName && ResolvePrefixUri(*this, pfx) == namespaceUri) {
                rare_->extendedAttributes->erase(it);
                if (rare_->extendedAttributes->empty()) {
                    rare_->extendedAttributes.reset();
                }
                MarkPartDirty();
                return true;
            }
        }
    }

    return false;
}

void OpenXmlElement::SetAttributeCore(std::string_view name, std::string_view value) {
    // Derived generated classes handle schema attributes. Preserve unknown
    // names here so generic consumers such as the reflector do not lose
    // extension and compatibility attributes.
    SetExtendedAttribute(name, value);
}

auto OpenXmlElement::GetAttributeNames() const -> std::vector<std::string> {
    // Default implementation: does not support attributes
    return {};
}

auto OpenXmlElement::HasAttributes() const -> bool {
    // Default implementation: check if any attribute names exist
    return !GetAttributeNames().empty();
}

auto OpenXmlElement::GetAttributes() const -> std::vector<std::pair<std::string, std::string>> {
    // Default implementation: return all attributes as name-value pairs
    std::vector<std::pair<std::string, std::string>> result;
    auto names = GetAttributeNames();
    result.reserve(names.size());
    for (const auto& name : names) {
        result.emplace_back(name, std::string(GetAttribute(name)));
    }
    return result;
}

void OpenXmlElement::ClearAllAttributes() {
    // Default implementation: remove all attributes by name
    auto names = GetAttributeNames();
    for (const auto& name : names) {
        RemoveAttribute(name);
    }
}

void OpenXmlElement::SetAttributes(const std::vector<std::pair<std::string, std::string>>& attributes) {
    // Set each attribute from the collection
    for (const auto& [name, value] : attributes) {
        SetAttribute(name, value);
    }
}

// ============================================================================
// Extended Attributes
// ============================================================================

auto OpenXmlElement::GetExtendedAttributes() const -> std::vector<std::pair<std::string, std::string>> {
    std::vector<std::pair<std::string, std::string>> result;
    if (!rare_) {
        return result;
    }
    const auto* extended = rare_->extendedAttributes.get();
    const std::size_t extendedSize = extended != nullptr ? extended->size() : 0;
    const auto& ordered = rare_->orderedExtendedAttributes;
    result.reserve(std::max(ordered.size(), extendedSize));
    for (const auto& attr : ordered) {
        result.emplace_back(JoinQName(attr.prefix, attr.localName), attr.value);
    }
    // Include any entries added directly to the extended map by legacy subclasses
    if (extended != nullptr && ordered.size() < extendedSize) {
        for (const auto& [name, value] : *extended) {
            const auto [pfx, loc] = SplitQName(name);
            const bool alreadyPresent = std::ranges::any_of(ordered, [&](const OpenXmlAttribute& a) {
                return a.prefix == pfx && a.localName == loc;
            });
            if (!alreadyPresent) {
                result.emplace_back(name, value);
            }
        }
    }
    return result;
}

auto OpenXmlElement::ExtendedAttributes() const -> std::vector<OpenXmlAttribute> {
    std::vector<OpenXmlAttribute> result;
    if (!rare_) {
        return result;
    }
    const auto* extended = rare_->extendedAttributes.get();
    const std::size_t extendedSize = extended != nullptr ? extended->size() : 0;
    const auto& ordered = rare_->orderedExtendedAttributes;
    result.reserve(std::max(ordered.size(), extendedSize));
    for (const auto& attr : ordered) {
        if (attr.namespaceUri.empty() && !attr.prefix.empty()) {
            result.emplace_back(attr.prefix, attr.localName, ResolvePrefixUri(*this, attr.prefix), attr.value);
        } else {
            result.push_back(attr);
        }
    }
    if (extended != nullptr && ordered.size() < extendedSize) {
        for (const auto& [name, value] : *extended) {
            const auto [pfx, loc] = SplitQName(name);
            const bool alreadyPresent = std::ranges::any_of(ordered, [&](const OpenXmlAttribute& a) {
                return a.prefix == pfx && a.localName == loc;
            });
            if (!alreadyPresent) {
                result.emplace_back(pfx, loc, ResolvePrefixUri(*this, pfx), value);
            }
        }
    }
    return result;
}

void OpenXmlElement::SetExtendedAttribute(std::string_view name, std::string_view value) {
    auto& rare = EnsureSlot(rare_);
    EnsureSlot(rare.extendedAttributes)[std::string(name)] = std::string(value);
    const auto [pfx, loc] = SplitQName(name);
    bool updated = false;
    for (auto& attr : rare.orderedExtendedAttributes) {
        if (attr.prefix == pfx && attr.localName == loc) {
            attr.value = std::string(value);
            if (attr.namespaceUri.empty() && !pfx.empty()) {
                attr.namespaceUri = ResolvePrefixUri(*this, pfx);
            }
            updated = true;
            break;
        }
    }
    if (!updated) {
        rare.orderedExtendedAttributes.emplace_back(pfx, loc, ResolvePrefixUri(*this, pfx), value);
    }
    MarkPartDirty();
}

void OpenXmlElement::ClearExtendedAttribute(std::string_view name) {
    if (rare_) {
        if (rare_->extendedAttributes) {
            rare_->extendedAttributes->erase(std::string(name));
            if (rare_->extendedAttributes->empty()) {
                rare_->extendedAttributes.reset();
            }
        }
        const auto [pfx, loc] = SplitQName(name);
        std::erase_if(rare_->orderedExtendedAttributes,
                      [&](const OpenXmlAttribute& attr) { return attr.prefix == pfx && attr.localName == loc; });
    }
    MarkPartDirty();
}

auto OpenXmlElement::HasExtendedAttributes() const -> bool {
    return rare_ && (!rare_->orderedExtendedAttributes.empty() ||
                      (rare_->extendedAttributes && !rare_->extendedAttributes->empty()));
}

// ============================================================================
// Markup Compatibility Attributes
// ============================================================================

auto OpenXmlElement::GetMCAttributes() const -> MCAttributes {
    return (rare_ && rare_->mcAttributes) ? *rare_->mcAttributes : MCAttributes{};
}

void OpenXmlElement::SetMCAttributes(const MCAttributes& mcAttrs) {
    if (mcAttrs.IsEmpty()) {
        if (rare_) {
            rare_->mcAttributes.reset();
        }
    } else {
        EnsureSlot(EnsureSlot(rare_).mcAttributes) = mcAttrs;
    }
    MarkPartDirty();
}

auto OpenXmlElement::HasMCAttributes() const -> bool {
    return rare_ && rare_->mcAttributes && !rare_->mcAttributes->IsEmpty();
}

void OpenXmlElement::LoadPreservedAttributes(const std::map<std::string, std::string>& attributes) {
    // Fast path: no preserved attributes to classify. This is the common case
    // (most elements carry no xmlns / mc: / extended attributes), and skipping
    // the GetAttributeNames() virtual + range scan below is a meaningful win
    // in the parse hot loop.
    if (attributes.empty()) {
        return;
    }
    // Generated LoadAttributes()/LoadFromXmlNode() has already populated typed
    // fields. Its current attribute-name set therefore identifies successfully
    // consumed schema attributes. Anything else must remain available for a
    // lossless read-modify-save cycle rather than being silently discarded.
    const auto schemaNames = GetAttributeNames();
    const auto isSchemaAttribute = [&schemaNames](std::string_view name) {
        return std::ranges::find(schemaNames, name) != schemaNames.end();
    };

    std::optional<MCAttributes> mc;
    auto ensureMc = [this, &mc]() -> MCAttributes& {
        if (!mc) {
            mc = GetMCAttributes();
        }
        return *mc;
    };
    for (const auto& [name, value] : attributes) {
        if (name == "xmlns") {
            AddNamespaceDeclaration("", value);
        } else if (name.starts_with("xmlns:")) {
            AddNamespaceDeclaration(std::string_view{name}.substr(6), value);
        } else if (name == "mc:Ignorable") {
            ensureMc().ignorable = value;
        } else if (name == "mc:ProcessContent") {
            ensureMc().processContent = value;
        } else if (name == "mc:MustUnderstand") {
            ensureMc().mustUnderstand = value;
        } else if (name == "mc:PreserveElements") {
            ensureMc().preserveElements = value;
        } else if (name == "mc:PreserveAttributes") {
            ensureMc().preserveAttributes = value;
        } else if (!isSchemaAttribute(name)) {
            SetExtendedAttribute(name, value);
        }
    }
    if (mc) {
        SetMCAttributes(*mc);
    }
}

namespace {

// Known elements load schema attributes by lexical QName. Resolve noncanonical
// relationship prefixes before the preservation pass can store them as extensions.
// At this point the typed element is not yet attached to its parent: use the
// source node's actual scope, including local redeclarations and shadowing.
auto LoadRelationshipAlias(OpenXmlElement& element, pugi::xml_node node, std::string_view name,
                           std::string_view value) -> bool {
    constexpr std::string_view transitionalRelationships =
        "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    const auto [prefix, local] = SplitQName(name);
    if (prefix.empty() || prefix == "r")
        return false;
    const auto& metadata = element.GetMetadata();
    if (!metadata.setAttribute || !std::ranges::any_of(metadata.validAttributes, [local](const auto& field) {
            return field.name_.prefix_ == "r" && field.name_.localName_ == local;
        }))
        return false;
    const auto binding = [node](const char* declaration) -> std::optional<std::string_view> {
        for (auto current = node; current; current = current.parent()) {
            if (const auto attr = current.attribute(declaration))
                return attr.value();
        }
        return std::nullopt;
    };
    const auto declaration = JoinQName("xmlns", prefix);
    const auto boundUri = binding(declaration.c_str());
    if (!boundUri || (*boundUri != transitionalRelationships && *boundUri != detail::strictRelationships))
        return false;
    const auto canonical = JoinQName("r", local);
    const auto existing = binding("xmlns:r");
    // Never overwrite a distinct lexical attribute or rebind another namespace.
    if ((existing && *existing != *boundUri) || node.attribute(canonical.c_str()))
        return false;
    if (!existing)
        element.AddNamespaceDeclaration("r", *boundUri);
    element.SetAttribute(canonical, value);
    return true;
}

}  // namespace

void OpenXmlElement::LoadPreservedAttributes(const void* node) {
    if (!node) {
        return;
    }

    // This is the parse-hot-path overload used for known elements. Preserve
    // the same compatibility semantics as the map overload without first
    // allocating/copying every lexical attribute into map<string, string>.
    // It runs after LoadFromXmlNode(), so GetAttributeNames() identifies the
    // schema fields successfully consumed by the typed generated loader.
    const auto* xmlNode = static_cast<const pugi::xml_node*>(node);
    if (!xmlNode->first_attribute()) {
        return;
    }

    const auto schemaNames = GetAttributeNames();
    const auto isSchemaAttribute = [&schemaNames](std::string_view name) {
        return std::ranges::find(schemaNames, name) != schemaNames.end();
    };

    std::optional<MCAttributes> mc;
    auto ensureMc = [this, &mc]() -> MCAttributes& {
        if (!mc) {
            mc = GetMCAttributes();
        }
        return *mc;
    };
    for (auto attr = xmlNode->first_attribute(); attr; attr = attr.next_attribute()) {
        const std::string_view name{attr.name()};
        const std::string_view value{attr.value()};
        if (name == "xmlns") {
            AddNamespaceDeclaration(std::string_view{}, value);
        } else if (name.starts_with("xmlns:")) {
            AddNamespaceDeclaration(name.substr(6), value);
        } else if (name == "mc:Ignorable") {
            ensureMc().ignorable = value;
        } else if (name == "mc:ProcessContent") {
            ensureMc().processContent = value;
        } else if (name == "mc:MustUnderstand") {
            ensureMc().mustUnderstand = value;
        } else if (name == "mc:PreserveElements") {
            ensureMc().preserveElements = value;
        } else if (name == "mc:PreserveAttributes") {
            ensureMc().preserveAttributes = value;
        } else if (!isSchemaAttribute(name) && !LoadRelationshipAlias(*this, *xmlNode, name, value)) {
            SetExtendedAttribute(name, value);
        }
    }
    if (mc) {
        SetMCAttributes(*mc);
    }
}

void OpenXmlElement::WritePreservedAttributesTo(std::ostream& os) const {
    // Fast path: the overwhelming majority of elements carry no mc:* attributes
    // and no preserved/extended attributes. Skip the GetAttributeNames() dedup
    // scan (and the extendedAttributes iteration) entirely in that case.
    if (!rare_ || (!HasMCAttributes() && !HasExtendedAttributes())) {
        return;
    }
    const auto mc = GetMCAttributes();
    const auto writeAttribute = [&os](std::string_view name, std::string_view value) {
        if (value.empty()) {
            return;
        }
        os << ' ' << name << "=\"";
        openxml::internal::EscapeXmlTo(os, value);
        os << '\"';
    };

    writeAttribute("mc:Ignorable", mc.ignorable);
    writeAttribute("mc:ProcessContent", mc.processContent);
    writeAttribute("mc:MustUnderstand", mc.mustUnderstand);
    writeAttribute("mc:PreserveElements", mc.preserveElements);
    writeAttribute("mc:PreserveAttributes", mc.preserveAttributes);

    // OpenXmlUnknownElement exposes its extended attributes through
    // GetAttributeNames() for backwards-compatible GetAttribute()/HasAttribute
    // behavior. They have already been emitted as normal attributes above, so
    // do not emit them twice here.
    const auto schemaNames = GetAttributeNames();
    for (const auto& [name, value] : GetExtendedAttributes()) {
        const bool alreadyWritten = std::ranges::find(schemaNames, name) != schemaNames.end();
        if (!alreadyWritten) {
            writeAttribute(name, value);
        }
    }
}

void OpenXmlElement::WritePreservedAttributesTo(std::string& out) const {
    // Fast path: the overwhelming majority of elements carry no mc:* attributes
    // and no preserved/extended attributes. Skip the GetAttributeNames() dedup
    // scan (and the extendedAttributes iteration) entirely in that case.
    if (!rare_ || (!HasMCAttributes() && !HasExtendedAttributes())) {
        return;
    }
    const auto mc = GetMCAttributes();
    const auto writeAttribute = [&out](std::string_view name, std::string_view value) {
        if (value.empty()) {
            return;
        }
        out += ' ';
        out += name;
        out += "=\"";
        openxml::internal::EscapeXmlTo(out, value);
        out += '\"';
    };

    writeAttribute("mc:Ignorable", mc.ignorable);
    writeAttribute("mc:ProcessContent", mc.processContent);
    writeAttribute("mc:MustUnderstand", mc.mustUnderstand);
    writeAttribute("mc:PreserveElements", mc.preserveElements);
    writeAttribute("mc:PreserveAttributes", mc.preserveAttributes);

    // OpenXmlUnknownElement exposes its extended attributes through
    // GetAttributeNames() for backwards-compatible GetAttribute()/HasAttribute
    // behavior. They have already been emitted as normal attributes above, so
    // do not emit them twice here.
    const auto schemaNames = GetAttributeNames();
    for (const auto& [name, value] : GetExtendedAttributes()) {
        const bool alreadyWritten = std::ranges::find(schemaNames, name) != schemaNames.end();
        if (!alreadyWritten) {
            writeAttribute(name, value);
        }
    }
}

void OpenXmlElement::CopyBaseMetadataTo(OpenXmlElement& destination) const {
    if (this == &destination) {
        return;
    }
    const bool hasNs = rare_ && rare_->namespaceDeclarations && !rare_->namespaceDeclarations->empty();
    const bool hasExtMap = rare_ && rare_->extendedAttributes && !rare_->extendedAttributes->empty();
    const bool hasExtOrdered = rare_ && !rare_->orderedExtendedAttributes.empty();
    const bool hasMc = rare_ && rare_->mcAttributes && !rare_->mcAttributes->IsEmpty();

    if (rare_ && rare_->serializationPrefix)
        EnsureSlot(destination.rare_).serializationPrefix = std::make_unique<std::string>(*rare_->serializationPrefix);
    else if (destination.rare_)
        destination.rare_->serializationPrefix.reset();

    if (!hasNs && !hasExtMap && !hasExtOrdered && !hasMc) {
        if (destination.rare_) {
            destination.rare_->namespaceDeclarations.reset();
            destination.rare_->extendedAttributes.reset();
            destination.rare_->orderedExtendedAttributes.clear();
            destination.rare_->mcAttributes.reset();
        }
        return;
    }

    auto& dst = EnsureSlot(destination.rare_);
    if (hasNs) {
        dst.namespaceDeclarations =
            std::make_unique<std::map<std::string, std::string>>(*rare_->namespaceDeclarations);
    } else {
        dst.namespaceDeclarations.reset();
    }
    if (hasExtMap) {
        dst.extendedAttributes = std::make_unique<std::map<std::string, std::string>>(*rare_->extendedAttributes);
    } else {
        dst.extendedAttributes.reset();
    }
    if (hasExtOrdered) {
        dst.orderedExtendedAttributes = rare_->orderedExtendedAttributes;
    } else {
        dst.orderedExtendedAttributes.clear();
    }
    if (hasMc) {
        dst.mcAttributes = std::make_unique<MCAttributes>(*rare_->mcAttributes);
    } else {
        dst.mcAttributes.reset();
    }
}

// ============================================================================
// Namespace Operations
// ============================================================================

auto OpenXmlElement::GetNamespaceDeclarations() const -> std::vector<std::pair<std::string, std::string>> {
    std::vector<std::pair<std::string, std::string>> result;
    const auto* declarations = rare_ ? rare_->namespaceDeclarations.get() : nullptr;
    if (declarations == nullptr) {
        return result;
    }
    result.reserve(declarations->size());
    for (const auto& [prefix, uri] : *declarations) {
        result.emplace_back(prefix, uri);
    }
    return result;
}

void OpenXmlElement::AddNamespaceDeclaration(std::string_view prefix, std::string_view uri) {
    EnsureSlot(EnsureSlot(rare_).namespaceDeclarations)[std::string(prefix)] = std::string(uri);
    MarkPartDirty();
}

auto OpenXmlElement::TryAddNamespaceDeclaration(std::string_view prefix, std::string_view uri)
    -> std::expected<void, DomError> {
    if (!prefix.empty() && !detail::IsValidXmlNcName(prefix)) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Invalid namespace prefix"});
    }
    if (auto err = detail::ValidateXmlText(uri)) {
        return std::unexpected(*err);
    }
    if (prefix == "xmlns") {
        return std::unexpected(DomError{DomErrorCode::NamespaceConflict, "The xmlns prefix cannot be rebound"});
    }
    if (prefix == "xml" && uri != kXmlNamespace) {
        return std::unexpected(
            DomError{DomErrorCode::NamespaceConflict, "The xml prefix must use the XML 1.0 namespace URI"});
    }
    if (!prefix.empty() && uri.empty()) {
        return std::unexpected(
            DomError{DomErrorCode::NamespaceConflict, "A prefixed namespace declaration cannot have an empty URI"});
    }
    if (const auto* declarations = rare_ ? rare_->namespaceDeclarations.get() : nullptr) {
        const auto it = declarations->find(std::string(prefix));
        if (it != declarations->end() && it->second != uri) {
            return std::unexpected(
                DomError{DomErrorCode::NamespaceConflict, "Namespace prefix is already declared with a different URI"});
        }
    }
    EnsureSlot(EnsureSlot(rare_).namespaceDeclarations)[std::string(prefix)] = std::string(uri);
    MarkPartDirty();
    return {};
}

void OpenXmlElement::RemoveNamespaceDeclaration(std::string_view prefix) {
    if (rare_ && rare_->namespaceDeclarations) {
        rare_->namespaceDeclarations->erase(std::string(prefix));
        if (rare_->namespaceDeclarations->empty()) {
            rare_->namespaceDeclarations.reset();
        }
    }
    MarkPartDirty();
}

auto OpenXmlElement::LookupNamespace(std::string_view prefix) const -> std::optional<std::string> {
    // First check this element's declarations
    if (const auto* declarations = rare_ ? rare_->namespaceDeclarations.get() : nullptr) {
        const auto it = declarations->find(std::string(prefix));
        if (it != declarations->end()) {
            return it->second;
        }
    }

    // Then check ancestors
    if (parent_ != nullptr) {
        return parent_->LookupNamespace(prefix);
    }

    return std::nullopt;
}

auto OpenXmlElement::LookupPrefix(std::string_view uri) const -> std::optional<std::string> {
    // A declaration on an ancestor is usable only if no closer element
    // shadowed the prefix, including a reset of the default namespace.
    for (auto* cur = this; cur; cur = cur->parent_) {
        if (!cur->rare_ || !cur->rare_->namespaceDeclarations)
            continue;
        for (const auto& [prefix, nsUri] : *cur->rare_->namespaceDeclarations) {
            if (nsUri == uri && (cur == this || LookupNamespace(prefix) == uri))
                return prefix;
        }
    }
    return std::nullopt;
}

// ============================================================================
// Cloning
// ============================================================================

auto OpenXmlElement::CloneNode(bool deep) const -> std::unique_ptr<OpenXmlElement> {
    if (deep) {
        // Deep clone: use the existing Clone() method which is pure virtual
        // and implemented by derived classes to do full deep copy.
        auto cloned = Clone();
        CopyBaseMetadataTo(*cloned);
        return cloned;
    }

    // Shallow clone: create a copy without children
    // Since Clone() is pure virtual and does deep copy, we call it and then
    // clear children for composite elements. Derived classes can override
    // this method for more efficient shallow cloning.
    auto cloned = Clone();
    CopyBaseMetadataTo(*cloned);

    // For composite elements, remove all children to make it shallow
    if (auto* composite = cloned.get()->As<OpenXmlCompositeElement>()) {
        composite->RemoveAllChildren();
    }

    return cloned;
}

// ============================================================================
// XML Serialization (Default Implementation - Can be Overridden by Derived Classes)
// ============================================================================

auto OpenXmlElement::ToXmlString() const -> std::string {
    return GetOuterXml();
}

auto OpenXmlElement::GetOuterXml() const -> std::string {
    // Fast path: serialize straight into the string (append is memcpy-class,
    // no ostream virtual dispatch / streambuf checks).
    std::string out;
    SerializeOuterXmlTo(out);
    return out;
}

auto OpenXmlElement::GetInnerXml() const -> std::string {
    // Default implementation: return empty string
    // Composite elements and text elements will override this method
    return {};
}

auto OpenXmlElement::SetInnerXml(std::string_view xml) -> std::expected<void, DomError> {
    auto* composite = this->As<OpenXmlCompositeElement>();
    if (!composite) {
        return std::unexpected(
            DomError{DomErrorCode::LeafCannotHaveChildren, "Cannot set inner XML on a leaf element"});
    }

    if (auto err = detail::ValidateXmlText(xml)) {
        return std::unexpected(*err);
    }

    if (xml.empty()) {
        composite->RemoveAllChildren();
        return {};
    }

    const XmlReadLimits limits;
    if (limits.maxInputBytes && xml.size() > limits.maxInputBytes)
        return std::unexpected(DomError{DomErrorCode::InvalidXml, std::string(internal::kXmlResourceError)});

    // Collect in-scope namespace declarations (innermost wins) so inner XML
    // fragments referencing ancestor prefixes parse cleanly.
    std::map<std::string, std::string> scopeDecls;
    for (const OpenXmlElement* cur = this; cur != nullptr; cur = cur->GetParent()) {
        for (const auto& [pfx, uri] : cur->GetNamespaceDeclarations()) {
            scopeDecls.try_emplace(pfx, uri);
        }
    }
    // Explicit declarations take precedence over generated prefix defaults,
    // even when the declaration lives on a more distant ancestor.
    for (const OpenXmlElement* cur = this; cur != nullptr; cur = cur->GetParent()) {
        if (!cur->GetNamespaceUri().empty()) {
            scopeDecls.try_emplace(std::string(cur->GetPrefix()), std::string(cur->GetNamespaceUri()));
        }
    }

    std::string wrapped = "<__openxml_inner_wrapper";
    for (const auto& [pfx, uri] : scopeDecls) {
        if (pfx.empty()) {
            wrapped += " xmlns=\"";
        } else {
            wrapped += " xmlns:";
            wrapped += pfx;
            wrapped += "=\"";
        }
        openxml::internal::EscapeXmlTo(wrapped, uri);
        wrapped += '"';
    }
    wrapped += '>';
    constexpr std::string_view closing = "</__openxml_inner_wrapper>";
    if (limits.maxInputBytes && wrapped.size() + closing.size() > limits.maxInputBytes - xml.size())
        return std::unexpected(DomError{DomErrorCode::InvalidXml, std::string(internal::kXmlResourceError)});
    wrapped.append(xml);
    wrapped += closing;

    std::string errMsg;
    auto wrapperElem = detail::LoadXmlDom(wrapped, errMsg, limits, detail::XmlInput::WrappedFragment);
    if (!wrapperElem) {
        return std::unexpected(
            DomError{DomErrorCode::InvalidXml, errMsg.empty() ? "Invalid inner XML" : std::move(errMsg)});
    }

    auto* wrapperComposite = wrapperElem.get()->As<OpenXmlCompositeElement>();
    if (!wrapperComposite) {
        return std::unexpected(DomError{DomErrorCode::InvalidXml, "Failed to parse inner XML container"});
    }

    // Prepare the replacement before touching the target. The entire vector
    // moves together, so the children's sibling indices stay valid.
    for (auto& child : wrapperComposite->children_)
        child->SetParent(composite);
    for (auto& child : composite->children_)
        child->SetParent(nullptr);
    composite->children_.swap(wrapperComposite->children_);
    MarkPartDirty();
    return {};
}

void OpenXmlElement::SerializeOuterXmlTo(std::ostream& os) const {
    // Start tag
    os << '<';
    const auto prefix = rare_ && rare_->serializationPrefix ? std::string_view(*rare_->serializationPrefix) : GetPrefix();
    const auto localName = GetLocalName();
    if (!prefix.empty()) {
        os << prefix << ':';
    }
    os << localName;

    // Namespace declarations (xmlns:prefix="uri")
    // Fast path: only elements that carry declarations pay for the vector.
    if (HasNamespaceDeclarations()) {
        auto nsDecls = GetNamespaceDeclarations();
        for (const auto& [nsPrefix, uri] : nsDecls) {
            if (nsPrefix.empty()) {
                os << " xmlns=\"";
                openxml::internal::EscapeXmlTo(os, uri);
                os << '"';
            } else {
                os << " xmlns:" << nsPrefix << "=\"";
                openxml::internal::EscapeXmlTo(os, uri);
                os << '"';
            }
        }
    }

    // Attributes — values MUST be XML-escaped (e.g. " → &quot;, & → &amp;)
    const auto percent = detail::StrictPercentage(*this);
    auto attrNames = GetAttributeNames();
    for (const auto& attrName : attrNames) {
        auto attrValue = attrName == "val" && percent ? std::string_view(*percent) : GetAttribute(attrName);
        os << ' ' << attrName << "=\"";
        openxml::internal::EscapeXmlTo(os, attrValue);
        os << '"';
    }

    // MC state and undeclared extension attributes are owned by the base class
    // and must be emitted after typed schema attributes for round-trip fidelity.
    WritePreservedAttributesTo(os);

    // Check if we have inner content using HasInnerContent() virtual method
    if (!HasInnerContent()) {
        // Self-closing tag
        os << "/>";
    } else {
        // Contains content - write inner XML directly
        os << '>';
        SerializeInnerXmlTo(os);
        os << "</";
        if (!prefix.empty()) {
            os << prefix << ':';
        }
        os << localName << '>';
    }
}

void OpenXmlElement::SerializeOuterXmlTo(std::string& out) const {
    // Start tag
    out += '<';
    const auto prefix = rare_ && rare_->serializationPrefix ? std::string_view(*rare_->serializationPrefix) : GetPrefix();
    const auto localName = GetLocalName();
    if (!prefix.empty()) {
        out += prefix;
        out += ':';
    }
    out += localName;

    // Namespace declarations (xmlns:prefix="uri")
    // Fast path: only elements that carry declarations pay for the vector.
    if (HasNamespaceDeclarations()) {
        auto nsDecls = GetNamespaceDeclarations();
        for (const auto& [nsPrefix, uri] : nsDecls) {
            if (nsPrefix.empty()) {
                out += " xmlns=\"";
                openxml::internal::EscapeXmlTo(out, uri);
                out += '"';
            } else {
                out += " xmlns:";
                out += nsPrefix;
                out += "=\"";
                openxml::internal::EscapeXmlTo(out, uri);
                out += '"';
            }
        }
    }

    // Attributes — values MUST be XML-escaped (e.g. " → &quot;, & → &amp;).
    // Routed through SerializeAttributesTo(): generated classes override it to
    // walk typed members directly (no vector/string-comparison/temp), while
    // handwritten classes inherit the GetAttributeNames()+GetAttribute() path.
    if (const auto percent = detail::StrictPercentage(*this)) {
        out += " val=\"";
        out += *percent;
        out += '"';
    } else {
        SerializeAttributesTo(out);
    }

    // MC state and undeclared extension attributes are owned by the base class
    // and must be emitted after typed schema attributes for round-trip fidelity.
    // This also writes the raw-preserved value of enum/list attributes whose
    // typed parse failed (stored in extendedAttributes_).
    WritePreservedAttributesTo(out);

    // Check if we have inner content using HasInnerContent() virtual method
    if (!HasInnerContent()) {
        // Self-closing tag
        out += "/>";
    } else {
        // Contains content - write inner XML directly
        out += '>';
        SerializeInnerXmlTo(out);
        out += "</";
        if (!prefix.empty()) {
            out += prefix;
            out += ':';
        }
        out += localName;
        out += '>';
    }
}

void OpenXmlElement::SerializeAttributesTo(std::string& out) const {
    // Default implementation: the string-name indirection through
    // GetAttributeNames()+GetAttribute(). Generated classes override this to
    // walk typed members directly. Handwritten elements (OpenXmlUnknownElement
    // etc.) rely on this path, as does any element that has not been
    // regenerated with the typed-member override.
    auto attrNames = GetAttributeNames();
    for (const auto& attrName : attrNames) {
        auto attrValue = GetAttribute(attrName);
        out += ' ';
        out += attrName;
        out += "=\"";
        openxml::internal::EscapeXmlTo(out, attrValue);
        out += '"';
    }
}

void OpenXmlElement::SerializeInnerXmlTo(std::ostream& /*os*/) const {
    // Default implementation: no inner content
    // Composite elements and text elements will override this method
}

void OpenXmlElement::SerializeInnerXmlTo(std::string& /*out*/) const {
    // Default implementation: no inner content
}

auto OpenXmlElement::HasInnerContent() const -> bool {
    // Default implementation: no inner content
    // Composite elements and text elements will override this method
    return false;
}

void OpenXmlElement::WriteTo(OpenXmlWriter& writer) const {
    // Default implementation: write the complete element
    // Uses WriteElement which internally calls GetOuterXml()
    // Derived classes can override for more efficient streaming behavior
    writer.WriteElement(*this);
}

// ============================================================================
// Utility Methods
// ============================================================================

auto OpenXmlElement::GetTextContent() const -> std::string {
    // Default implementation: return empty string
    // Composite elements and text elements will override this method
    return {};
}

auto OpenXmlElement::Equals(const OpenXmlElement& other) const -> bool {
    // Basic comparison: type and name
    if (GetLocalName() != other.GetLocalName()) {
        return false;
    }
    if (GetNamespaceUri() != other.GetNamespaceUri()) {
        return false;
    }

    // Compare attributes
    auto thisAttrs = GetAttributeNames();
    auto otherAttrs = other.GetAttributeNames();

    if (thisAttrs.size() != otherAttrs.size()) {
        return false;
    }

    for (const auto& attrName : thisAttrs) {
        if (GetAttribute(attrName) != other.GetAttribute(attrName)) {
            return false;
        }
    }

    // Derived classes should override this method to compare child elements
    return true;
}

// ============================================================================
// XML Deserialization (Default Implementation)
// ============================================================================

void OpenXmlElement::LoadFromXmlNode(const void* /*node*/) {
    // Default implementation: do nothing
    // Derived classes should override this method to load elements and their subtree from pugixml nodes
}

}  // namespace openxml::core
