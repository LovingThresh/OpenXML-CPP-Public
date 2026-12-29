#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "openxml/diagnostics/Error.hpp"
#include "openxml/drawing/Enums.hpp"
#include "openxml/export.hpp"

namespace openxml::core {
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::packaging {
class ChartPart;
class EmbeddedPackagePart;
class ImagePart;
class OpenXmlPart;
class ThemePart;
}  // namespace openxml::packaging

namespace openxml::presentation {
class ShapeProperties;
}  // namespace openxml::presentation

namespace openxml::drawing {

class Blip;
class BlipFill;
class ColorScheme;
class FontScheme;
class GradientFill;
class GroupFill;
class NoFill;
class Paragraph;
class PatternFill;
class PresetColor;
class RgbColorModelHex;
class RgbColorModelPercentage;
class HslColor;
class ShapeProperties;
class SolidFill;
class SystemColor;
class Table;
class TableCell;
class TextBody;
class Theme;

struct ArgbColor {
    std::uint8_t a{255};
    std::uint8_t r{0};
    std::uint8_t g{0};
    std::uint8_t b{0};

    [[nodiscard]] constexpr auto ToUint32() const noexcept -> std::uint32_t {
        return (static_cast<std::uint32_t>(a) << 24U) | (static_cast<std::uint32_t>(r) << 16U) |
               (static_cast<std::uint32_t>(g) << 8U) | static_cast<std::uint32_t>(b);
    }

    friend constexpr auto operator==(ArgbColor, ArgbColor) noexcept -> bool = default;
};

using ColorSchemeColorVariant =
    std::variant<RgbColorModelHex*, SystemColor*, RgbColorModelPercentage*, HslColor*, PresetColor*>;

using ConstColorSchemeColorVariant = std::variant<const RgbColorModelHex*, const SystemColor*,
                                                  const RgbColorModelPercentage*, const HslColor*, const PresetColor*>;

struct ResolvedThemeFont {
    std::string typeface;
    std::string panose;
    std::optional<std::int8_t> charset;
    std::optional<std::int8_t> pitchFamily;
};

using ShapeFillVariant = std::variant<NoFill*, SolidFill*, GradientFill*, BlipFill*, PatternFill*, GroupFill*>;

using ConstShapeFillVariant = std::variant<const NoFill*, const SolidFill*, const GradientFill*, const BlipFill*,
                                           const PatternFill*, const GroupFill*>;

namespace charts {

class ChartSpace;
class MultiLevelStringReference;
class NumberLiteral;
class NumberReference;
class PlotArea;
class StringLiteral;
class StringReference;

enum class ChartGroupKind {
    AreaChart,
    Area3DChart,
    LineChart,
    Line3DChart,
    StockChart,
    RadarChart,
    ScatterChart,
    PieChart,
    Pie3DChart,
    DoughnutChart,
    BarChart,
    Bar3DChart,
    OfPieChart,
    SurfaceChart,
    Surface3DChart,
    BubbleChart,
};

struct ChartGroupInfo {
    ChartGroupKind kind{ChartGroupKind::BarChart};
    openxml::core::OpenXmlElement* element{nullptr};
};

struct ConstChartGroupInfo {
    ChartGroupKind kind{ChartGroupKind::BarChart};
    const openxml::core::OpenXmlElement* element{nullptr};
};

enum class SeriesDataRole {
    Tx,
    Cat,
    Val,
    XVal,
    YVal,
    BubbleSize,
};

using SeriesDataSourceVariant =
    std::variant<NumberReference*, StringReference*, NumberLiteral*, StringLiteral*, MultiLevelStringReference*>;

struct SeriesDataSource {
    SeriesDataSourceVariant source;
    std::string formula;
};

struct NumberCacheResult {
    std::string formatCode;
    std::vector<std::optional<double>> values;
};

struct EmbeddedWorkbookInfo {
    openxml::packaging::EmbeddedPackagePart* embeddedPart{nullptr};
    std::string externalUri;
    std::string relationshipId;
    bool isExternal{false};
};

class OPENXML_API Series {
   public:
    [[nodiscard]] static auto GetDataSource(openxml::core::OpenXmlElement* seriesElement, SeriesDataRole role)
        -> std::expected<SeriesDataSource, diagnostics::ErrorInfo>;
};

}  // namespace charts

namespace detail {

[[nodiscard]] OPENXML_API auto TryGetThemeRoot(openxml::packaging::ThemePart& part)
    -> std::expected<Theme*, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto TryGetThemeRoot(const openxml::packaging::ThemePart& part)
    -> std::expected<const Theme*, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto TryGetChartSpaceRoot(openxml::packaging::ChartPart& part)
    -> std::expected<charts::ChartSpace*, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto TryGetChartSpaceRoot(const openxml::packaging::ChartPart& part)
    -> std::expected<const charts::ChartSpace*, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto GetChartEmbeddedWorkbook(openxml::packaging::ChartPart& part)
    -> std::expected<charts::EmbeddedWorkbookInfo, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto GetColorSchemeColor(ColorScheme& scheme, SchemeColorValues slot)
    -> std::expected<ColorSchemeColorVariant, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto GetColorSchemeColor(const ColorScheme& scheme, SchemeColorValues slot)
    -> std::expected<ConstColorSchemeColorVariant, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto ResolveThemeColor(const Theme* theme, const openxml::core::OpenXmlElement* colorElement,
                                                 const openxml::core::OpenXmlElement* colorMapping = nullptr)
    -> std::expected<ArgbColor, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto ResolveThemeFont(const FontScheme& fontScheme, std::string_view themeFontRef,
                                                std::string_view scriptTag = {})
    -> std::expected<ResolvedThemeFont, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto ResolveBlipImagePart(const Blip& blip, const openxml::packaging::OpenXmlPart& hostPart)
    -> std::expected<openxml::packaging::ImagePart*, diagnostics::ErrorInfo>;

[[nodiscard]] OPENXML_API auto GetShapeFill(openxml::core::OpenXmlElement& spPr) -> std::optional<ShapeFillVariant>;

[[nodiscard]] OPENXML_API auto GetShapeFill(const openxml::core::OpenXmlElement& spPr)
    -> std::optional<ConstShapeFillVariant>;

OPENXML_API void SetShapeFill(openxml::core::OpenXmlElement& spPr, std::unique_ptr<openxml::core::OpenXmlElement> fill);

[[nodiscard]] OPENXML_API auto GetTextBodyParagraphs(openxml::core::OpenXmlElement& textBody)
    -> std::vector<Paragraph*>;

[[nodiscard]] OPENXML_API auto GetTextBodyParagraphs(const openxml::core::OpenXmlElement& textBody)
    -> std::vector<const Paragraph*>;

[[nodiscard]] OPENXML_API auto GetTextBodyPlainText(const openxml::core::OpenXmlElement& textBody) -> std::string;

[[nodiscard]] OPENXML_API auto GetDrawingTableCell(Table& table, std::size_t row, std::size_t col) -> TableCell*;

[[nodiscard]] OPENXML_API auto GetDrawingTableCell(const Table& table, std::size_t row, std::size_t col)
    -> const TableCell*;

[[nodiscard]] OPENXML_API auto GetPlotAreaChartGroups(charts::PlotArea& plotArea)
    -> std::vector<charts::ChartGroupInfo>;

[[nodiscard]] OPENXML_API auto GetPlotAreaChartGroups(const charts::PlotArea& plotArea)
    -> std::vector<charts::ConstChartGroupInfo>;

[[nodiscard]] OPENXML_API auto GetNumberReferenceCachedValues(const charts::NumberReference& numRef)
    -> std::expected<charts::NumberCacheResult, diagnostics::ErrorInfo>;

}  // namespace detail

}  // namespace openxml::drawing
