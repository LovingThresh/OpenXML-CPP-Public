#include "openxml/core/OpenXmlCompositeElement.hpp"

#include <algorithm>
#include <numeric>
#include <sstream>
#include <vector>

#include "openxml/metadata/ElementMetadata.hpp"

namespace openxml::core {

// ============================================================================
// Child Element Access
// ============================================================================

auto OpenXmlCompositeElement::GetChildren() const -> std::span<const std::unique_ptr<OpenXmlElement>> {
    return children_;
}

auto OpenXmlCompositeElement::GetChildren() -> std::span<std::unique_ptr<OpenXmlElement>> {
    return children_;
}

auto OpenXmlCompositeElement::GetChildCount() const -> size_t {
    return children_.size();
}

auto OpenXmlCompositeElement::HasChildren() const -> bool {
    return !children_.empty();
}

auto OpenXmlCompositeElement::GetFirstChild() const -> OpenXmlElement* {
    return children_.empty() ? nullptr : children_.front().get();
}

auto OpenXmlCompositeElement::GetLastChild() const -> OpenXmlElement* {
    return children_.empty() ? nullptr : children_.back().get();
}

auto OpenXmlCompositeElement::GetChildAt(size_t index) const -> OpenXmlElement* {
    return index < children_.size() ? children_[index].get() : nullptr;
}

// ============================================================================
// Child Element Addition
// ============================================================================

void OpenXmlCompositeElement::ReindexFrom(std::size_t first) {
    for (auto i = first; i < children_.size(); ++i) {
        if (children_[i])
            children_[i]->siblingIndex_ = i;
    }
}

auto OpenXmlCompositeElement::AppendChild(std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement& {
    if (!child) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Cannot append null child");
#endif
    }

    child->SetParent(this);
    child->siblingIndex_ = children_.size();
    children_.push_back(std::move(child));
    MarkPartDirty();
    return *children_.back();
}

auto OpenXmlCompositeElement::PrependChild(std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement& {
    if (!child) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Cannot prepend null child");
#endif
    }

    return OpenXmlCompositeElement::InsertAt(0, std::move(child));
}

auto OpenXmlCompositeElement::InsertBefore(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
    -> OpenXmlElement& {
    if (!child) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Cannot insert null child");
#endif
    }

    if (!refChild) {
        // If reference element is null, append to end
        return AppendChild(std::move(child));
    }

    // Find reference element
    auto it =
        std::find_if(children_.begin(), children_.end(), [refChild](const auto& ptr) { return ptr.get() == refChild; });

    if (it == children_.end()) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Reference child not found");
#endif
    }

    return OpenXmlCompositeElement::InsertAt(static_cast<std::size_t>(it - children_.begin()), std::move(child));
}

auto OpenXmlCompositeElement::InsertAfter(std::unique_ptr<OpenXmlElement> child, OpenXmlElement* refChild)
    -> OpenXmlElement& {
    if (!child) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Cannot insert null child");
#endif
    }

    if (!refChild) {
        // If reference element is null, append to end
        return AppendChild(std::move(child));
    }

    // Find reference element
    auto it =
        std::find_if(children_.begin(), children_.end(), [refChild](const auto& ptr) { return ptr.get() == refChild; });

    if (it == children_.end()) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Reference child not found");
#endif
    }

    return OpenXmlCompositeElement::InsertAt(static_cast<std::size_t>(it - children_.begin()) + 1, std::move(child));
}

auto OpenXmlCompositeElement::InsertAt(size_t index, std::unique_ptr<OpenXmlElement> child) -> OpenXmlElement& {
    if (!child) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::invalid_argument("Cannot insert null child");
#endif
    }

    if (index > children_.size()) {
#ifdef OPENXML_PRIVATE_KERNEL
        return *this;  // Invalid legacy insertion. The tree is unchanged.
#else
        throw std::out_of_range("Index out of range");
#endif
    }

    child->SetParent(this);
    auto it = children_.begin() + static_cast<std::ptrdiff_t>(index);
    auto inserted_it = children_.insert(it, std::move(child));
    ReindexFrom(index);
    MarkPartDirty();
    return **inserted_it;
}

// ============================================================================
// Child Element Removal
// ============================================================================

auto OpenXmlCompositeElement::RemoveChild(OpenXmlElement* child) -> std::unique_ptr<OpenXmlElement> {
    if (!child) {
        return nullptr;
    }

    auto it = std::find_if(children_.begin(), children_.end(), [child](const auto& ptr) { return ptr.get() == child; });

    if (it == children_.end()) {
        return nullptr;
    }

    return OpenXmlCompositeElement::RemoveChildAt(static_cast<std::size_t>(it - children_.begin()));
}

auto OpenXmlCompositeElement::RemoveChildAt(size_t index) -> std::unique_ptr<OpenXmlElement> {
    if (index >= children_.size()) {
        return nullptr;
    }

    auto it = children_.begin() + static_cast<std::ptrdiff_t>(index);
    auto removed = std::move(*it);
    removed->SetParent(nullptr);
    children_.erase(it);
    ReindexFrom(index);
    MarkPartDirty();
    return removed;
}

void OpenXmlCompositeElement::RemoveAllChildren() {
    for (auto& child : children_) {
        child->SetParent(nullptr);
    }
    children_.clear();
    MarkPartDirty();
}

// ============================================================================
// Child Element Replacement
// ============================================================================

auto OpenXmlCompositeElement::ReplaceChild(OpenXmlElement* oldChild, std::unique_ptr<OpenXmlElement> newChild)
    -> std::unique_ptr<OpenXmlElement> {
    if (!oldChild || !newChild) {
        return nullptr;
    }

    auto it =
        std::find_if(children_.begin(), children_.end(), [oldChild](const auto& ptr) { return ptr.get() == oldChild; });

    if (it == children_.end()) {
        return nullptr;
    }

    newChild->SetParent(this);
    newChild->siblingIndex_ = static_cast<std::size_t>(it - children_.begin());
    auto removed = std::move(*it);
    removed->SetParent(nullptr);
    *it = std::move(newChild);

    MarkPartDirty();
    return removed;
}

// ============================================================================
// Child Element Query
// ============================================================================

auto OpenXmlCompositeElement::Contains(const OpenXmlElement* child) const -> bool {
    if (!child) {
        return false;
    }

    return std::any_of(children_.begin(), children_.end(), [child](const auto& ptr) { return ptr.get() == child; });
}

auto OpenXmlCompositeElement::IndexOf(const OpenXmlElement* child) const -> int {
    if (!child) {
        return -1;
    }

    auto it = std::find_if(children_.begin(), children_.end(), [child](const auto& ptr) { return ptr.get() == child; });

    if (it == children_.end()) {
        return -1;
    }

    return static_cast<int>(std::distance(children_.begin(), it));
}

// ============================================================================
// Descendant Element Access
// ============================================================================

auto OpenXmlCompositeElement::GetDescendants() const -> std::vector<OpenXmlElement*> {
    std::vector<OpenXmlElement*> result;
    CollectDescendants(result);
    return result;
}

// ============================================================================
// XML Serialization Override
// ============================================================================

auto OpenXmlCompositeElement::GetInnerXml() const -> std::string {
    if (children_.empty()) {
        return {};
    }

    std::ostringstream oss;
    SerializeInnerXmlTo(oss);
    return oss.str();
}

namespace {

// Children are serialized in the schema sequence carried by the element's
// validChildren metadata (matching the .NET OpenXML SDK), NOT in the order they
// were appended. This keeps output valid even when callers build children in a
// non-schema order (e.g. rPr's color appended after sz). Children whose qname
// is not listed (unknown / extension elements) keep their relative insertion
// order at the tail. When the element has no validChildren metadata, the
// original insertion order is preserved.
std::vector<std::size_t> SchemaOrderedChildIndices(
    const std::vector<std::unique_ptr<openxml::core::OpenXmlElement>>& children,
    const openxml::metadata::ElementMetadata& meta) {
    std::vector<std::size_t> order(children.size());
    std::iota(order.begin(), order.end(), std::size_t{0});

    const auto& vc = meta.validChildren;
    // Whether children have one legal order is a property of the schema's
    // particle tree, which code generation records in `strictChildOrder`:
    // a top-level Sequence over the listed children means every child has a
    // fixed position and may be reordered on serialize. Content containers
    // (body / tc / sdtContent / p / r / tbl / tr) model their children through
    // Choice/Group particles, so their flags stay false and document order is
    // preserved.
    //
    // This replaces an earlier local-name heuristic ("ends in Pr" / "Borders" /
    // "Lbls"), which missed strict sequences whose element name does not follow
    // those conventions: w:settings is a Sequence, so appending
    // <w:trackRevisions> after <w:compat> produced a document that failed
    // ECMA-376 validation.
    const auto& selfLocal = meta.typeName.elementName_.localName_;
    const auto& selfNs = meta.typeName.elementName_.namespaceUri_;
    const bool sectionProperties =
        selfLocal == "sectPr" &&
        (selfNs == "http://schemas.openxmlformats.org/wordprocessingml/2006/main" ||
         selfNs == "http://purl.oclc.org/ooxml/wordprocessingml/main");
    // CT_SectPr starts with a repeating header/footer Choice, so code generation
    // marks its strictChildOrder false; still sort sectPr children on save while
    // keeping headerReference/footerReference interleaved at rank 0.
    if (vc.empty() || (!meta.strictChildOrder && !sectionProperties)) {
        return order;
    }
    const auto knownRankOf = [&vc, sectionProperties](const openxml::core::OpenXmlElement& child) -> std::optional<std::size_t> {
        const auto& cq = child.GetMetadata().typeName.elementName_;
        for (std::size_t i = 0; i < vc.size(); ++i) {
            const auto& v = vc[i].elementName_;
            // Match on local name + namespace URI; the prefix is cosmetic and
            // may differ between the schema entry and the live element.
            if (v.localName_ == cq.localName_ && v.namespaceUri_ == cq.namespaceUri_) {
                // Section properties permit any interleaving of header and
                // footer references as the first, repeated schema choice.
                if (sectionProperties && (v.localName_ == "headerReference" || v.localName_ == "footerReference"))
                    return std::size_t{0};
                return i;
            }
        }
        return std::nullopt;
    };

    // Anchor unknown, mc:AlternateContent, and extension children to the known
    // schema child that precedes them instead of moving them to the end.
    // Known children receive even keys 2*(rank+1); following unknown children
    // receive odd keys 2*(lastKnown+1)+1 (or 0 before the first known child).
    // Equal keys keep their original DOM order via std::stable_sort.
    std::vector<std::size_t> keys(children.size(), 0);
    std::optional<std::size_t> lastKnownRank;
    for (std::size_t idx = 0; idx < children.size(); ++idx) {
        if (!children[idx]) {
            keys[idx] = lastKnownRank ? (2 * (*lastKnownRank + 1) + 1) : 0;
            continue;
        }
        if (const auto rank = knownRankOf(*children[idx]); rank.has_value()) {
            keys[idx] = 2 * (*rank + 1);
            lastKnownRank = *rank;
        } else {
            keys[idx] = lastKnownRank ? (2 * (*lastKnownRank + 1) + 1) : 0;
        }
    }

    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return keys[a] < keys[b];
    });
    return order;
}

}  // namespace

void OpenXmlCompositeElement::SerializeInnerXmlTo(std::ostream& os) const {
    for (const auto idx : SchemaOrderedChildIndices(children_, GetMetadata())) {
        children_[idx]->SerializeOuterXmlTo(os);
    }
}

void OpenXmlCompositeElement::SerializeInnerXmlTo(std::string& out) const {
    for (const auto idx : SchemaOrderedChildIndices(children_, GetMetadata())) {
        children_[idx]->SerializeOuterXmlTo(out);
    }
}

auto OpenXmlCompositeElement::HasInnerContent() const -> bool {
    return !children_.empty();
}

auto OpenXmlCompositeElement::GetTextContent() const -> std::string {
    std::string result;
    auto append = [&](auto& self, const OpenXmlCompositeElement& parent) -> void {
        for (const auto& child : parent.children_) {
            const auto* composite = child->As<OpenXmlCompositeElement>();
            if (composite && !composite->children_.empty()) {
                self(self, *composite);
            } else {
                // Empty unknown elements can carry their own text.
                result += child->GetTextContent();
            }
        }
    };
    append(append, *this);
    return result;
}

}  // namespace openxml::core
