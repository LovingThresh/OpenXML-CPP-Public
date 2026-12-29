#pragma once

#include <expected>
#include <string>
#include <vector>

#include "openxml/diagnostics/Error.hpp"
#include "openxml/export.hpp"

namespace openxml::core {
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::packaging {
class OpenXmlPart;
}  // namespace openxml::packaging

namespace openxml::drawing {

enum class DrawingReferenceKind {
    BlipEmbed,
    BlipLink,
    SvgBlipEmbed,
    SvgBlipLink,
    Audio,
    Video,
    Media,
    OleObject,
    Chart,
    Other,
};

struct DrawingReference {
    std::string elementPath;
    std::string elementLocalName;
    std::string relationshipId;
    DrawingReferenceKind kind{DrawingReferenceKind::Other};
    bool isExternal{false};
};

/**
 * Scans DrawingML / Presentation / Word / Spreadsheet content for image and
 * embedded/linked object relationship references.
 */
class OPENXML_API BlipReferenceScanner {
   public:
    [[nodiscard]] static auto FindAllReferences(openxml::packaging::OpenXmlPart& part)
        -> std::expected<std::vector<DrawingReference>, diagnostics::ErrorInfo>;

    [[nodiscard]] static auto FindAllReferences(const openxml::core::OpenXmlElement& root)
        -> std::vector<DrawingReference>;
};

}  // namespace openxml::drawing
