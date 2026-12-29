#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "openxml/diagnostics/Error.hpp"
#include "openxml/export.hpp"
#include "openxml/presentation/Enums.hpp"

namespace openxml::core {
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::drawing {
class Table;
}  // namespace openxml::drawing

namespace openxml::packaging {
class ImagePart;
class PresentationPart;
class SlidePart;
}  // namespace openxml::packaging

namespace openxml::presentation {

class GraphicFrame;
class Picture;
class PlaceholderShape;
class Shape;
class ShapeTree;
class Slide;
class SlideId;
class SlideIdList;
class TextBody;

/// Effective placeholder matching key (type + optional idx).
struct PlaceholderKey {
    PlaceholderValues type{PlaceholderValues::Body};
    std::optional<std::uint32_t> index;

    friend constexpr auto operator==(const PlaceholderKey&, const PlaceholderKey&) noexcept -> bool = default;
};

namespace detail {

[[nodiscard]] OPENXML_API auto GetSlideIds(SlideIdList& list) -> std::vector<SlideId*>;
[[nodiscard]] OPENXML_API auto GetSlideIds(const SlideIdList& list) -> std::vector<const SlideId*>;
[[nodiscard]] OPENXML_API auto InsertSlideId(SlideIdList& list, std::string_view relId,
                                             std::optional<std::size_t> position = std::nullopt) -> SlideId*;
OPENXML_API auto MoveSlideId(SlideIdList& list, std::size_t fromIndex, std::size_t toIndex) -> bool;
OPENXML_API auto RemoveSlideId(SlideIdList& list, std::string_view relId) -> bool;

[[nodiscard]] OPENXML_API auto GetShapeTreeShapes(ShapeTree& tree) -> std::vector<openxml::core::OpenXmlElement*>;
[[nodiscard]] OPENXML_API auto GetShapeTreeShapes(const ShapeTree& tree)
    -> std::vector<const openxml::core::OpenXmlElement*>;
[[nodiscard]] OPENXML_API auto FindShapeById(ShapeTree& tree, std::uint32_t shapeId) -> openxml::core::OpenXmlElement*;
[[nodiscard]] OPENXML_API auto NextShapeId(const ShapeTree& tree) noexcept -> std::uint32_t;
[[nodiscard]] OPENXML_API auto GetPlaceholderEffectiveKey(const PlaceholderShape& ph) noexcept -> PlaceholderKey;
[[nodiscard]] OPENXML_API auto FindMatchingPlaceholder(ShapeTree& tree, PlaceholderValues type,
                                                       std::optional<std::uint32_t> idx = std::nullopt) -> Shape*;

[[nodiscard]] OPENXML_API auto GetPictureImageReference(const Picture& pic) -> std::string;
[[nodiscard]] OPENXML_API auto GetGraphicFrameTable(GraphicFrame& frame) -> openxml::drawing::Table*;
[[nodiscard]] OPENXML_API auto GetGraphicFrameChartRelationshipId(const GraphicFrame& frame) -> std::string;
[[nodiscard]] OPENXML_API auto GetPresentationTextBodyPlainText(const TextBody& body) -> std::string;

// PresentationPart / SlidePart helpers
[[nodiscard]] OPENXML_API auto AddNewSlidePart(openxml::packaging::PresentationPart& presPart,
                                               std::optional<std::size_t> position = std::nullopt)
    -> std::expected<openxml::packaging::SlidePart*, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto GetSlidePartById(openxml::packaging::PresentationPart& presPart, std::string_view rId)
    -> std::expected<openxml::packaging::SlidePart*, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto GetSlidePartsInOrder(openxml::packaging::PresentationPart& presPart)
    -> std::vector<openxml::packaging::SlidePart*>;
[[nodiscard]] OPENXML_API auto DeleteSlideFromPresentation(openxml::packaging::PresentationPart& presPart,
                                                           std::size_t index)
    -> std::expected<void, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto AddSlideImagePart(openxml::packaging::SlidePart& slidePart, std::string_view contentType,
                                                 std::string_view extension)
    -> std::pair<openxml::packaging::ImagePart*, std::string>;

}  // namespace detail
}  // namespace openxml::presentation
