// Manually written base class for Structured Document Tag (SDT) elements.
// Mirrors C# SDK: DocumentFormat.OpenXml.Wordprocessing.SdtElement
// DO NOT remove — generated classes (SdtBlock, SdtRun, SdtCell, SdtRow, SdtRunRuby) inherit from this.

#pragma once

#include <memory>
#include <vector>

#include "openxml/core/OpenXmlCompositeElement.hpp"
#include "openxml/export.hpp"

namespace openxml::wordprocessing {

/**
 * Abstract base class for Structured Document Tag element variants:
 *   SdtBlock, SdtRun, SdtCell, SdtRow, SdtRunRuby.
 *
 * Unlike CustomXmlElement, SdtElement carries no attributes of its own.
 * It exists solely as a common base to allow polymorphic treatment of all
 * SDT container elements (which can appear at block, inline, cell, row, and
 * ruby levels).
 */
class OPENXML_GENERATED_API SdtElement : public openxml::core::OpenXmlCompositeElement {
   public:
    SdtElement() = default;
    ~SdtElement() override = default;

    SdtElement(const SdtElement&) = delete;
    SdtElement& operator=(const SdtElement&) = delete;
    SdtElement(SdtElement&&) = default;
    SdtElement& operator=(SdtElement&&) = default;

    /// Return the content container child (sdtContent) of this SDT element.
    [[nodiscard]] inline auto GetSdtContent() -> openxml::core::OpenXmlElement* {
        for (const auto& child : GetChildren()) {
            if (child && child->GetLocalName() == "sdtContent") {
                return child.get();
            }
        }
        return nullptr;
    }

    [[nodiscard]] inline auto GetSdtContent() const -> const openxml::core::OpenXmlElement* {
        for (const auto& child : GetChildren()) {
            if (child && child->GetLocalName() == "sdtContent") {
                return child.get();
            }
        }
        return nullptr;
    }

   protected:
    /// No attributes on this handwritten base, but generated subclasses
    /// (SdtBlock, SdtRun, ...) call SdtElement::CopyAttributesTo() from their
    /// generated CopyAttributesTo() chain during Clone(), so it must exist.
    /// Left empty intentionally (Phase 5 B-Clone).
    void CopyAttributesTo(SdtElement& /*other*/) const {}
};

}  // namespace openxml::wordprocessing
