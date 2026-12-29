"""Extra inline C++ methods and includes keyed by generated element type."""

# Matrix-required inline helper methods injected ONLY on the targeted Element classes
# (costing 0 DLL exports on generated element classes).
ELEMENT_INCLUDES: dict[tuple[str, str], list[str]] = {
    ("openxml::drawing", "ColorScheme"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "Theme"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "FontScheme"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "Blip"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "ShapeProperties"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "TextBody"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing", "Table"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing::charts", "PlotArea"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::drawing::charts", "NumberReference"): ["openxml/drawing/DrawingHelpers.hpp"],
    ("openxml::wordprocessing", "Body"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "Paragraph"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "Run"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "ParagraphProperties"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "RunProperties"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "OnOffType"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "Table"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "TableRow"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "SectionProperties"): ["openxml/wordprocessing/WordHelpers.hpp", "openxml/wordprocessing/Enums.hpp"],
    ("openxml::wordprocessing", "Drawing"): ["openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::wordprocessing", "Text"): ["openxml/core/DomError.hpp", "openxml/wordprocessing/WordHelpers.hpp"],
    ("openxml::spreadsheet", "Workbook"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "DefinedNames"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "SheetData"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "Row"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "Cell"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "Worksheet"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "SharedStringTable"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "SharedStringItem"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "Stylesheet"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "NumberingFormats"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::spreadsheet", "MergeCells"): ["openxml/spreadsheet/SpreadsheetHelpers.hpp"],
    ("openxml::presentation", "SlideIdList"): ["openxml/presentation/PresentationHelpers.hpp"],
    ("openxml::presentation", "ShapeTree"): ["openxml/presentation/PresentationHelpers.hpp"],
    ("openxml::presentation", "PlaceholderShape"): ["openxml/presentation/PresentationHelpers.hpp"],
    ("openxml::presentation", "Picture"): ["openxml/presentation/PresentationHelpers.hpp"],
    ("openxml::presentation", "GraphicFrame"): ["openxml/presentation/PresentationHelpers.hpp"],
    ("openxml::presentation", "TextBody"): ["openxml/presentation/PresentationHelpers.hpp"],
}

ELEMENT_METHODS: dict[tuple[str, str], list[str]] = {
    ("openxml::drawing", "ColorScheme"): [
        "[[nodiscard]] auto GetColor(SchemeColorValues slot) -> std::expected<ColorSchemeColorVariant, openxml::diagnostics::ErrorInfo> { return detail::GetColorSchemeColor(*this, slot); }",
        "[[nodiscard]] auto GetColor(SchemeColorValues slot) const -> std::expected<ConstColorSchemeColorVariant, openxml::diagnostics::ErrorInfo> { return detail::GetColorSchemeColor(*this, slot); }",
    ],
    ("openxml::drawing", "Theme"): [
        "[[nodiscard]] auto ResolveSchemeColor(const openxml::core::OpenXmlElement* colorElement, const openxml::core::OpenXmlElement* colorMapping = nullptr) const -> std::expected<ArgbColor, openxml::diagnostics::ErrorInfo> { return detail::ResolveThemeColor(this, colorElement, colorMapping); }",
    ],
    ("openxml::drawing", "FontScheme"): [
        "[[nodiscard]] auto ResolveThemeFont(std::string_view themeFontRef, std::string_view scriptTag = {}) const -> std::expected<ResolvedThemeFont, openxml::diagnostics::ErrorInfo> { return detail::ResolveThemeFont(*this, themeFontRef, scriptTag); }",
    ],
    ("openxml::drawing", "Blip"): [
        "[[nodiscard]] auto ResolveImagePart(const openxml::packaging::OpenXmlPart& hostPart) const -> std::expected<openxml::packaging::ImagePart*, openxml::diagnostics::ErrorInfo> { return detail::ResolveBlipImagePart(*this, hostPart); }",
    ],
    ("openxml::drawing", "ShapeProperties"): [
        "[[nodiscard]] auto GetFill() -> std::optional<ShapeFillVariant> { return detail::GetShapeFill(*this); }",
        "[[nodiscard]] auto GetFill() const -> std::optional<ConstShapeFillVariant> { return detail::GetShapeFill(*this); }",
        "void SetFill(std::unique_ptr<openxml::core::OpenXmlElement> fill) { detail::SetShapeFill(*this, std::move(fill)); }",
    ],
    ("openxml::drawing", "TextBody"): [
        "[[nodiscard]] auto GetParagraphs() -> std::vector<Paragraph*> { return detail::GetTextBodyParagraphs(*this); }",
        "[[nodiscard]] auto GetParagraphs() const -> std::vector<const Paragraph*> { return detail::GetTextBodyParagraphs(*this); }",
        "[[nodiscard]] auto GetPlainText() const -> std::string { return detail::GetTextBodyPlainText(*this); }",
    ],
    ("openxml::drawing", "Table"): [
        "[[nodiscard]] auto GetCell(std::size_t row, std::size_t col) -> TableCell* { return detail::GetDrawingTableCell(*this, row, col); }",
        "[[nodiscard]] auto GetCell(std::size_t row, std::size_t col) const -> const TableCell* { return detail::GetDrawingTableCell(*this, row, col); }",
    ],
    ("openxml::drawing::charts", "PlotArea"): [
        "[[nodiscard]] auto GetChartGroups() -> std::vector<ChartGroupInfo> { return openxml::drawing::detail::GetPlotAreaChartGroups(*this); }",
        "[[nodiscard]] auto GetChartGroups() const -> std::vector<ConstChartGroupInfo> { return openxml::drawing::detail::GetPlotAreaChartGroups(*this); }",
    ],
    ("openxml::drawing::charts", "NumberReference"): [
        "[[nodiscard]] auto GetCachedValues() const -> std::expected<NumberCacheResult, openxml::diagnostics::ErrorInfo> { return openxml::drawing::detail::GetNumberReferenceCachedValues(*this); }",
    ],
    ("openxml::wordprocessing", "Body"): [
        "[[nodiscard]] auto GetBlockElements() -> std::vector<openxml::core::OpenXmlElement*> { return detail::GetBodyBlockElements(*this); }",
        "[[nodiscard]] auto GetBlockElements() const -> std::vector<const openxml::core::OpenXmlElement*> { return detail::GetBodyBlockElements(*this); }",
    ],
    ("openxml::wordprocessing", "Paragraph"): [
        "[[nodiscard]] auto DescendantRuns() -> std::vector<Run*> { return detail::GetParagraphDescendantRuns(*this); }",
        "[[nodiscard]] auto DescendantRuns() const -> std::vector<const Run*> { return detail::GetParagraphDescendantRuns(*this); }",
        "[[nodiscard]] auto GetOrCreateParagraphProperties() -> ParagraphProperties* { return detail::GetOrCreateParagraphProperties(*this); }",
        "[[nodiscard]] auto GetInnerText() const -> std::string { return detail::GetParagraphInnerText(*this); }",
    ],
    ("openxml::wordprocessing", "Run"): [
        "[[nodiscard]] auto GetOrCreateRunProperties() -> RunProperties* { return detail::GetOrCreateRunProperties(*this); }",
    ],
    ("openxml::wordprocessing", "ParagraphProperties"): [
        "auto SetChildInSchemaOrder(std::unique_ptr<openxml::core::OpenXmlElement> child) -> openxml::core::OpenXmlElement& { return detail::SetChildInSchemaOrder(*this, std::move(child)); }",
        "void SetParagraphStyleId(std::string_view styleId) { detail::SetParagraphStyleIdValue(*this, styleId); }",
    ],
    ("openxml::wordprocessing", "RunProperties"): [
        "void SetRunStyleId(std::string_view styleId) { detail::SetRunStyleIdValue(*this, styleId); }",
    ],
    ("openxml::wordprocessing", "OnOffType"): [
        "[[nodiscard]] auto IsOn() const noexcept -> bool { return detail::IsOnOffTypeOn(*this); }",
    ],
    ("openxml::wordprocessing", "Table"): [
        "[[nodiscard]] auto GetRows() -> std::vector<TableRow*> { return detail::GetTableRows(*this); }",
        "[[nodiscard]] auto GetRows() const -> std::vector<const TableRow*> { return detail::GetTableRows(*this); }",
    ],
    ("openxml::wordprocessing", "TableRow"): [
        "[[nodiscard]] auto GetCells() -> std::vector<TableCell*> { return detail::GetTableRowCells(*this); }",
        "[[nodiscard]] auto GetCells() const -> std::vector<const TableCell*> { return detail::GetTableRowCells(*this); }",
    ],
    ("openxml::wordprocessing", "SectionProperties"): [
        "[[nodiscard]] auto GetHeaderReference(HeaderFooterValues kind = HeaderFooterValues::Default) const -> const HeaderReference* { return detail::GetSectionHeaderReference(*this, kind); }",
    ],
    ("openxml::wordprocessing", "Drawing"): [
        "[[nodiscard]] auto GetBlipRelationshipIds() const -> std::vector<std::string> { return detail::GetDrawingBlipRelationshipIds(*this); }",
    ],
    ("openxml::wordprocessing", "Text"): [
        "void SetText(std::string_view text) override { (void)TrySetText(text); }",
        "[[nodiscard]] auto TrySetText(std::string_view text) -> std::expected<void, openxml::diagnostics::ErrorInfo> {",
        "    if (openxml::core::detail::ValidateXmlText(text).has_value()) {",
        "        openxml::diagnostics::ErrorInfo err;",
        "        err.domain = openxml::diagnostics::ErrorDomain::Xml;",
        "        err.code = openxml::diagnostics::ErrorCode::InvalidArgument;",
        "        err.operation = \"wordprocessing.Text.SetText\";",
        "        err.message = \"Text contains invalid UTF-8 or disallowed XML 1.0 character\";",
        "        return std::unexpected(std::move(err));",
        "    }",
        "    openxml::core::OpenXmlLeafTextElement::SetText(text);",
        "    if (!text.empty() && (text.front() == ' ' || text.front() == '\\t' || text.back() == ' ' ||",
        "                          text.back() == '\\t' || text.find(\"  \") != std::string_view::npos)) {",
        "        SetSpace(SpaceProcessingModeValues::Preserve);",
        "    }",
        "    return {};",
        "}",
    ],
    ("openxml::spreadsheet", "Workbook"): [
        "[[nodiscard]] auto FindSheetByName(std::string_view name) -> Sheet* { return detail::FindSheetByName(*this, name); }",
        "[[nodiscard]] auto FindSheetByName(std::string_view name) const -> const Sheet* { return detail::FindSheetByName(*this, name); }",
    ],
    ("openxml::spreadsheet", "DefinedNames"): [
        "[[nodiscard]] auto Find(std::string_view name, std::optional<std::uint32_t> localSheetId = std::nullopt) -> DefinedName* { return detail::FindDefinedName(*this, name, localSheetId); }",
    ],
    ("openxml::spreadsheet", "SheetData"): [
        "[[nodiscard]] auto GetRow(std::uint32_t rowIndex) -> Row* { return detail::GetSheetDataRow(*this, rowIndex); }",
        "[[nodiscard]] auto GetOrCreateRow(std::uint32_t rowIndex) -> Row* { return detail::GetOrCreateSheetDataRow(*this, rowIndex); }",
    ],
    ("openxml::spreadsheet", "Row"): [
        "[[nodiscard]] auto GetCell(std::string_view cellRef) -> Cell* { return detail::GetRowCell(*this, cellRef); }",
        "[[nodiscard]] auto GetOrCreateCell(std::string_view cellRef) -> Cell* { return detail::GetOrCreateRowCell(*this, cellRef); }",
    ],
    ("openxml::spreadsheet", "Cell"): [
        "[[nodiscard]] auto GetReference() const -> std::expected<CellReference, openxml::diagnostics::ErrorInfo> { return detail::GetCellReferenceParsed(*this); }",
        "[[nodiscard]] auto GetEffectiveDataType() const noexcept -> CellValues { return detail::GetEffectiveCellDataType(*this); }",
        "[[nodiscard]] auto GetValueText(const SharedStringTable* sst = nullptr) const -> std::string { return detail::GetCellValueText(*this, sst); }",
        "void SetNumber(double value) { detail::SetCellNumber(*this, value); }",
        "void SetSharedStringIndex(std::uint32_t sstIndex) { detail::SetCellSharedStringIndex(*this, sstIndex); }",
        "void SetInlineString(std::string_view text) { detail::SetCellInlineString(*this, text); }",
        "void SetInlineString(decltype(nullptr)) { detail::ClearCellInlineString(*this); }",
        "void SetFormula(std::string_view formula) { detail::SetCellFormula(*this, formula); }",
    ],
    ("openxml::spreadsheet", "Worksheet"): [
        "[[nodiscard]] auto GetOrCreateMergeCells() -> MergeCells* { return detail::GetOrCreateMergeCells(*this); }",
    ],
    ("openxml::spreadsheet", "SharedStringTable"): [
        "auto FindOrAppend(std::string_view text) -> std::uint32_t { return detail::FindOrAppendSharedString(*this, text); }",
        "[[nodiscard]] auto GetItem(std::uint32_t index) -> SharedStringItem* { return detail::GetSharedStringItem(*this, index); }",
    ],
    ("openxml::spreadsheet", "SharedStringItem"): [
        "[[nodiscard]] auto GetPlainText() const -> std::string { return detail::GetSharedStringItemPlainText(*this); }",
    ],
    ("openxml::spreadsheet", "Stylesheet"): [
        "[[nodiscard]] static auto CreateMinimal() -> std::unique_ptr<Stylesheet> { return detail::CreateMinimalStylesheet(); }",
        "auto AppendCellFormat(std::uint32_t fontId = 0, std::uint32_t fillId = 0, std::uint32_t borderId = 0, std::uint32_t numFmtId = 0) -> std::uint32_t { return detail::AppendCellFormat(*this, fontId, fillId, borderId, numFmtId); }",
    ],
    ("openxml::spreadsheet", "NumberingFormats"): [
        "auto AddCustom(std::string_view formatCode) -> std::uint32_t { return detail::AddCustomNumberingFormat(*this, formatCode); }",
    ],
    ("openxml::spreadsheet", "MergeCells"): [
        "void Add(std::string_view ref) { detail::AddMergeCell(*this, ref); }",
    ],
    ("openxml::presentation", "Slide"): [
        "[[nodiscard]] auto Show() const noexcept -> bool { return GetShow().value_or(true); }",
    ],
    ("openxml::presentation", "SlideIdList"): [
        "[[nodiscard]] auto SlideIds() -> std::vector<SlideId*> { return detail::GetSlideIds(*this); }",
        "[[nodiscard]] auto SlideIds() const -> std::vector<const SlideId*> { return detail::GetSlideIds(*this); }",
        "auto InsertSlideId(std::string_view relId, std::optional<std::size_t> position = std::nullopt) -> SlideId* { return detail::InsertSlideId(*this, relId, position); }",
        "auto MoveSlideId(std::size_t fromIndex, std::size_t toIndex) -> bool { return detail::MoveSlideId(*this, fromIndex, toIndex); }",
        "auto RemoveSlideId(std::string_view relId) -> bool { return detail::RemoveSlideId(*this, relId); }",
    ],
    ("openxml::presentation", "ShapeTree"): [
        "[[nodiscard]] auto Shapes() -> std::vector<openxml::core::OpenXmlElement*> { return detail::GetShapeTreeShapes(*this); }",
        "[[nodiscard]] auto Shapes() const -> std::vector<const openxml::core::OpenXmlElement*> { return detail::GetShapeTreeShapes(*this); }",
        "[[nodiscard]] auto FindById(std::uint32_t shapeId) -> openxml::core::OpenXmlElement* { return detail::FindShapeById(*this, shapeId); }",
        "[[nodiscard]] auto NextShapeId() const noexcept -> std::uint32_t { return detail::NextShapeId(*this); }",
        "[[nodiscard]] auto FindMatchingPlaceholder(PlaceholderValues type, std::optional<std::uint32_t> idx = std::nullopt) -> Shape* { return detail::FindMatchingPlaceholder(*this, type, idx); }",
    ],
    ("openxml::presentation", "PlaceholderShape"): [
        "[[nodiscard]] auto EffectiveKey() const noexcept -> PlaceholderKey { return detail::GetPlaceholderEffectiveKey(*this); }",
    ],
    ("openxml::presentation", "Picture"): [
        "[[nodiscard]] auto GetImageReference() const -> std::string { return detail::GetPictureImageReference(*this); }",
    ],
    ("openxml::presentation", "GraphicFrame"): [
        "[[nodiscard]] auto GetTable() -> openxml::drawing::Table* { return detail::GetGraphicFrameTable(*this); }",
        "[[nodiscard]] auto GetChartRelationshipId() const -> std::string { return detail::GetGraphicFrameChartRelationshipId(*this); }",
    ],
    ("openxml::presentation", "TextBody"): [
        "[[nodiscard]] auto GetPlainText() const -> std::string { return detail::GetPresentationTextBodyPlainText(*this); }",
    ],
}
