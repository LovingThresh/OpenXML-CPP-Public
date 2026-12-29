#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "openxml/diagnostics/Error.hpp"
#include "openxml/export.hpp"
#include "openxml/spreadsheet/Enums.hpp"

namespace openxml::packaging {
class SharedStringTablePart;
class WorkbookPart;
class WorkbookStylesPart;
class WorksheetPart;
}  // namespace openxml::packaging

namespace openxml::spreadsheet {

class Cell;
class DefinedName;
class DefinedNames;
class MergeCells;
class NumberingFormats;
class Row;
class SharedStringItem;
class SharedStringTable;
class Sheet;
class SheetData;
class Stylesheet;
class Workbook;
class Worksheet;

/// Parsed A1-style Excel cell reference (1-based row/column, up to XFD1048576).
struct CellReference {
    static constexpr std::uint32_t kMaxRow = 1048576;
    static constexpr std::uint32_t kMaxColumn = 16384;  // XFD

    std::uint32_t row{1};
    std::uint32_t column{1};
    bool absoluteRow{false};
    bool absoluteColumn{false};

    [[nodiscard]] static inline auto ColumnIndexFromName(std::string_view colName)
        -> std::expected<std::uint32_t, diagnostics::ErrorInfo> {
        if (colName.empty() || colName.size() > 3) {
            diagnostics::ErrorInfo err;
            err.domain = diagnostics::ErrorDomain::General;
            err.code = diagnostics::ErrorCode::InvalidArgument;
            err.message = "Invalid column name";
            return std::unexpected(std::move(err));
        }
        std::uint32_t col = 0;
        for (char c : colName) {
            if (c >= 'a' && c <= 'z') {
                c = static_cast<char>(c - 'a' + 'A');
            }
            if (c < 'A' || c > 'Z') {
                diagnostics::ErrorInfo err;
                err.domain = diagnostics::ErrorDomain::General;
                err.code = diagnostics::ErrorCode::InvalidArgument;
                err.message = "Invalid character in column name";
                return std::unexpected(std::move(err));
            }
            col = col * 26u + static_cast<std::uint32_t>(c - 'A' + 1);
        }
        if (col == 0 || col > kMaxColumn) {
            diagnostics::ErrorInfo err;
            err.domain = diagnostics::ErrorDomain::General;
            err.code = diagnostics::ErrorCode::InvalidArgument;
            err.message = "Column index exceeds XFD";
            return std::unexpected(std::move(err));
        }
        return col;
    }

    [[nodiscard]] static inline auto ColumnNameFromIndex(std::uint32_t colIndex)
        -> std::expected<std::string, diagnostics::ErrorInfo> {
        if (colIndex == 0 || colIndex > kMaxColumn) {
            diagnostics::ErrorInfo err;
            err.domain = diagnostics::ErrorDomain::General;
            err.code = diagnostics::ErrorCode::InvalidArgument;
            err.message = "Column index out of range 1..16384";
            return std::unexpected(std::move(err));
        }
        std::string out;
        std::uint32_t n = colIndex;
        while (n > 0) {
            --n;
            out.push_back(static_cast<char>('A' + (n % 26u)));
            n /= 26u;
        }
        std::reverse(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] static inline auto Parse(std::string_view ref)
        -> std::expected<CellReference, diagnostics::ErrorInfo> {
        const auto fail = [&](std::string msg) -> std::unexpected<diagnostics::ErrorInfo> {
            diagnostics::ErrorInfo err;
            err.domain = diagnostics::ErrorDomain::General;
            err.code = diagnostics::ErrorCode::InvalidArgument;
            err.message = std::move(msg);
            return std::unexpected(std::move(err));
        };
        if (ref.empty()) {
            return fail("Empty cell reference");
        }
        std::size_t pos = 0;
        bool absCol = false;
        if (ref[pos] == '$') {
            absCol = true;
            ++pos;
        }
        std::size_t colStart = pos;
        while (pos < ref.size() && std::isalpha(static_cast<unsigned char>(ref[pos]))) {
            ++pos;
        }
        if (pos == colStart) {
            return fail("Missing column letters in cell reference");
        }
        auto colRes = ColumnIndexFromName(ref.substr(colStart, pos - colStart));
        if (!colRes) {
            return std::unexpected(colRes.error());
        }
        bool absRow = false;
        if (pos < ref.size() && ref[pos] == '$') {
            absRow = true;
            ++pos;
        }
        if (pos >= ref.size()) {
            return fail("Missing row number in cell reference");
        }
        std::uint32_t r = 0;
        for (std::size_t i = pos; i < ref.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(ref[i]))) {
                return fail("Invalid row digit in cell reference");
            }
            if (r == 0 && ref[i] == '0') {
                return fail("Row index must be >= 1");
            }
            r = r * 10u + static_cast<std::uint32_t>(ref[i] - '0');
            if (r > kMaxRow) {
                return fail("Row index exceeds 1048576");
            }
        }
        if (r == 0) {
            return fail("Row index must be >= 1");
        }
        return CellReference{r, *colRes, absRow, absCol};
    }

    [[nodiscard]] inline auto ToString() const -> std::string {
        auto colName = ColumnNameFromIndex(column);
        std::string result;
        if (absoluteColumn)
            result.push_back('$');
        result.append(colName ? *colName : std::string("A"));
        if (absoluteRow)
            result.push_back('$');
        result.append(std::to_string(row));
        return result;
    }

    friend constexpr auto operator==(const CellReference&, const CellReference&) noexcept -> bool = default;
};

/// Parsed A1:B2 range reference.
struct CellRange {
    CellReference start;
    CellReference end;

    [[nodiscard]] static inline auto Parse(std::string_view range) -> std::expected<CellRange, diagnostics::ErrorInfo> {
        const auto colon = range.find(':');
        if (colon == std::string_view::npos) {
            auto single = CellReference::Parse(range);
            if (!single)
                return std::unexpected(single.error());
            return CellRange{*single, *single};
        }
        auto a = CellReference::Parse(range.substr(0, colon));
        if (!a)
            return std::unexpected(a.error());
        auto b = CellReference::Parse(range.substr(colon + 1));
        if (!b)
            return std::unexpected(b.error());
        return CellRange{
            CellReference{(std::min)(a->row, b->row), (std::min)(a->column, b->column), a->absoluteRow,
                          a->absoluteColumn},
            CellReference{(std::max)(a->row, b->row), (std::max)(a->column, b->column), b->absoluteRow,
                          b->absoluteColumn},
        };
    }

    [[nodiscard]] inline auto ToString() const -> std::string { return start.ToString() + ":" + end.ToString(); }

    friend constexpr auto operator==(const CellRange&, const CellRange&) noexcept -> bool = default;
};

namespace detail {

[[nodiscard]] OPENXML_API auto FindSheetByName(Workbook& wb, std::string_view name) -> Sheet*;
[[nodiscard]] OPENXML_API auto FindSheetByName(const Workbook& wb, std::string_view name) -> const Sheet*;

[[nodiscard]] OPENXML_API auto FindDefinedName(DefinedNames& names, std::string_view name,
                                               std::optional<std::uint32_t> localSheetId = std::nullopt)
    -> DefinedName*;

[[nodiscard]] OPENXML_API auto GetSheetDataRow(SheetData& sheetData, std::uint32_t rowIndex) -> Row*;
[[nodiscard]] OPENXML_API auto GetOrCreateSheetDataRow(SheetData& sheetData, std::uint32_t rowIndex) -> Row*;

[[nodiscard]] OPENXML_API auto GetRowCell(Row& row, std::string_view cellRef) -> Cell*;
[[nodiscard]] OPENXML_API auto GetOrCreateRowCell(Row& row, std::string_view cellRef) -> Cell*;

[[nodiscard]] OPENXML_API auto GetCellReferenceParsed(const Cell& cell)
    -> std::expected<CellReference, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto GetEffectiveCellDataType(const Cell& cell) noexcept -> CellValues;
[[nodiscard]] OPENXML_API auto GetCellValueText(const Cell& cell, const SharedStringTable* sst = nullptr)
    -> std::string;

OPENXML_API void SetCellNumber(Cell& cell, double value);
OPENXML_API void SetCellSharedStringIndex(Cell& cell, std::uint32_t sstIndex);
OPENXML_API void SetCellInlineString(Cell& cell, std::string_view text);
OPENXML_API void ClearCellInlineString(Cell& cell);
OPENXML_API void SetCellFormula(Cell& cell, std::string_view formula);

[[nodiscard]] OPENXML_API auto GetOrCreateMergeCells(Worksheet& ws) -> MergeCells*;
OPENXML_API void AddMergeCell(MergeCells& merges, std::string_view ref);

[[nodiscard]] OPENXML_API auto FindOrAppendSharedString(SharedStringTable& sst, std::string_view text) -> std::uint32_t;
[[nodiscard]] OPENXML_API auto GetSharedStringItem(SharedStringTable& sst, std::uint32_t index) -> SharedStringItem*;
[[nodiscard]] OPENXML_API auto GetSharedStringItemPlainText(const SharedStringItem& item) -> std::string;

[[nodiscard]] OPENXML_API auto CreateMinimalStylesheet() -> std::unique_ptr<Stylesheet>;
OPENXML_API auto AppendCellFormat(Stylesheet& stylesheet, std::uint32_t fontId = 0, std::uint32_t fillId = 0,
                                  std::uint32_t borderId = 0, std::uint32_t numFmtId = 0) -> std::uint32_t;
OPENXML_API auto AddCustomNumberingFormat(NumberingFormats& numFmts, std::string_view formatCode) -> std::uint32_t;

// WorkbookPart / SharedStringTablePart / WorkbookStylesPart helpers
[[nodiscard]] OPENXML_API auto InsertWorkbookSheet(openxml::packaging::WorkbookPart& wbPart, std::string_view name,
                                                   std::optional<std::size_t> position = std::nullopt)
    -> std::expected<openxml::packaging::WorksheetPart*, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto GetWorksheetPartBySheetName(openxml::packaging::WorkbookPart& wbPart,
                                                           std::string_view name) -> openxml::packaging::WorksheetPart*;
[[nodiscard]] OPENXML_API auto DeleteWorkbookSheet(openxml::packaging::WorkbookPart& wbPart, std::string_view name)
    -> std::expected<void, diagnostics::ErrorInfo>;
[[nodiscard]] OPENXML_API auto GetOrAddSharedStringTablePart(openxml::packaging::WorkbookPart& wbPart)
    -> openxml::packaging::SharedStringTablePart*;
[[nodiscard]] OPENXML_API auto GetOrAddWorkbookStylesPart(openxml::packaging::WorkbookPart& wbPart)
    -> openxml::packaging::WorkbookStylesPart*;
[[nodiscard]] OPENXML_API auto GetSharedStringTablePartItem(openxml::packaging::SharedStringTablePart& sstPart,
                                                            std::uint32_t index) -> SharedStringItem*;
[[nodiscard]] OPENXML_API auto AppendOrFindSharedStringTablePart(openxml::packaging::SharedStringTablePart& sstPart,
                                                                 std::string_view text) -> std::uint32_t;
OPENXML_API auto EnsureMinimalStylesheet(openxml::packaging::WorkbookStylesPart& stylesPart) -> Stylesheet*;

}  // namespace detail
}  // namespace openxml::spreadsheet
