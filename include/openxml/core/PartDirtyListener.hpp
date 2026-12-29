#ifndef OPENXML_CORE_PARTDIRTYLISTENER_HPP
#define OPENXML_CORE_PARTDIRTYLISTENER_HPP

#include "openxml/export.hpp"

namespace openxml::core {

/// Abstract sink for "an element belonging to a Part was mutated" notifications.
///
/// The element model lives in `core` and must not depend on `packaging`. To let
/// in-place DOM edits (SetText / AppendChild / generated SetXxx ...) mark their
/// owning Part dirty without a layering violation, the owning Part implements
/// this interface and registers itself as the root element's part owner. Any
/// element that mutates calls `OpenXmlElement::MarkPartDirty()`, which walks up
/// to the root and — if a listener is attached — fires `OnPartDirty()`.
class OPENXML_API PartDirtyListener {
   public:
    virtual ~PartDirtyListener() = default;

    /// Called when any element in the owned subtree is mutated.
    /// Implementations should mark the Part (and transitively the Package)
    /// dirty so the next Save actually writes the change.
    virtual void OnPartDirty() = 0;
};

}  // namespace openxml::core

#endif  // OPENXML_CORE_PARTDIRTYLISTENER_HPP
