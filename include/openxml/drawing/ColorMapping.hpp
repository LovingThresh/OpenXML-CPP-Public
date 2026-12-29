#pragma once

#include "openxml/drawing/Enums.hpp"
#include "openxml/export.hpp"

namespace openxml::core {
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::presentation {
class ColorMap;
class ColorMapOverride;
}  // namespace openxml::presentation

namespace openxml::drawing {

class ColorMappingType;

/**
 * Resolves logical theme color references (bg1/tx1/bg2/tx2) through an OOXML
 * clrMap or clrMapOvr element to a concrete theme color scheme slot.
 */
class OPENXML_API ColorMapping {
   public:
    [[nodiscard]] static auto Map(const ColorMappingType* mapping, SchemeColorValues logical) noexcept
        -> ColorSchemeIndexValues;

    [[nodiscard]] static auto Map(const openxml::presentation::ColorMap* mapping, SchemeColorValues logical) noexcept
        -> ColorSchemeIndexValues;

    [[nodiscard]] static auto Map(const openxml::presentation::ColorMapOverride* overrideElement,
                                  SchemeColorValues logical,
                                  const openxml::core::OpenXmlElement* fallbackMasterMap = nullptr) noexcept
        -> ColorSchemeIndexValues;

    [[nodiscard]] static auto Map(const openxml::core::OpenXmlElement* mappingElement,
                                  SchemeColorValues logical) noexcept -> ColorSchemeIndexValues;
};

}  // namespace openxml::drawing
