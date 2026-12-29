#pragma once

#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "openxml/diagnostics/Error.hpp"
#include "openxml/export.hpp"
#include "openxml/wordprocessing/Enums.hpp"

namespace openxml::core {
class OpenXmlCompositeElement;
class OpenXmlElement;
}  // namespace openxml::core

namespace openxml::wordprocessing {

class Body;
class Drawing;
class HeaderReference;
class OnOffType;
class Paragraph;
class ParagraphProperties;
class Run;
class RunProperties;
class SdtElement;
class SectionProperties;
class Table;
class TableCell;
class TableRow;
class Text;

namespace detail {

[[nodiscard]] OPENXML_API auto GetBodyBlockElements(Body& body) -> std::vector<openxml::core::OpenXmlElement*>;
[[nodiscard]] OPENXML_API auto GetBodyBlockElements(const Body& body)
    -> std::vector<const openxml::core::OpenXmlElement*>;

[[nodiscard]] OPENXML_API auto GetBodySectionProperties(Body& body) -> SectionProperties*;
[[nodiscard]] OPENXML_API auto GetBodySectionProperties(const Body& body) -> const SectionProperties*;

[[nodiscard]] OPENXML_API auto GetParagraphDescendantRuns(Paragraph& para) -> std::vector<Run*>;
[[nodiscard]] OPENXML_API auto GetParagraphDescendantRuns(const Paragraph& para) -> std::vector<const Run*>;

[[nodiscard]] OPENXML_API auto GetOrCreateParagraphProperties(Paragraph& para) -> ParagraphProperties*;
[[nodiscard]] OPENXML_API auto GetOrCreateRunProperties(Run& run) -> RunProperties*;

[[nodiscard]] OPENXML_API auto GetParagraphInnerText(const Paragraph& para) -> std::string;

OPENXML_API void SetParagraphStyleIdValue(ParagraphProperties& pPr, std::string_view styleId);
OPENXML_API void SetRunStyleIdValue(RunProperties& rPr, std::string_view styleId);

[[nodiscard]] OPENXML_API auto IsOnOffTypeOn(const OnOffType& elem) noexcept -> bool;

[[nodiscard]] OPENXML_API auto GetTableRows(Table& table) -> std::vector<TableRow*>;
[[nodiscard]] OPENXML_API auto GetTableRows(const Table& table) -> std::vector<const TableRow*>;

[[nodiscard]] OPENXML_API auto GetTableRowCells(TableRow& row) -> std::vector<TableCell*>;
[[nodiscard]] OPENXML_API auto GetTableRowCells(const TableRow& row) -> std::vector<const TableCell*>;

[[nodiscard]] OPENXML_API auto GetSectionHeaderReference(const SectionProperties& sectPr, HeaderFooterValues kind)
    -> const HeaderReference*;

[[nodiscard]] OPENXML_API auto GetSdtContentElement(SdtElement& sdt) -> openxml::core::OpenXmlElement*;
[[nodiscard]] OPENXML_API auto GetSdtContentElement(const SdtElement& sdt) -> const openxml::core::OpenXmlElement*;

[[nodiscard]] OPENXML_API auto GetDrawingBlipRelationshipIds(const Drawing& drawing) -> std::vector<std::string>;

[[nodiscard]] OPENXML_API auto SetWordTextChecked(Text& textElem, std::string_view text)
    -> std::expected<void, diagnostics::ErrorInfo>;

OPENXML_API auto SetChildInSchemaOrder(openxml::core::OpenXmlCompositeElement& parent,
                                       std::unique_ptr<openxml::core::OpenXmlElement> child)
    -> openxml::core::OpenXmlElement&;

}  // namespace detail
}  // namespace openxml::wordprocessing
