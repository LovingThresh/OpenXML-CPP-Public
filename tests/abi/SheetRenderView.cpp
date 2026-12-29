#include <openxml/c/openxml_render_view.h>
#include "RenderQueryChecks.hpp"
#include <openxml/c/openxml_abi.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "SheetRenderView:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t cstr(const char* s) {
    openxml_str_t r{};
    r.ptr = s;
    r.byte_len = static_cast<uint32_t>(std::strlen(s));
    return r;
}

openxml_str_t stdstr(const std::string& s) {
    openxml_str_t r{};
    r.ptr = s.data();
    r.byte_len = static_cast<uint32_t>(s.size());
    return r;
}

bool eq(openxml_str_t a, const char* b) {
    const std::size_t n = std::strlen(b);
    return a.byte_len == n && (n == 0 || (a.ptr && std::memcmp(a.ptr, b, n) == 0));
}

// Minimal valid 1x1 PNG bytes for embedded media resource verification.
const uint8_t kTinyPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53,
    0xDE, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41,
    0x54, 0x08, 0xD7, 0x63, 0xF8, 0xCF, 0xC0, 0x00,
    0x00, 0x03, 0x01, 0x01, 0x00, 0x18, 0xDD, 0x8D,
    0xB0, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
    0x44, 0xAE, 0x42, 0x60, 0x82
};

std::string make_theme_xml(const char* theme_name, const char* accent1_hex) {
    std::string xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"";
    xml += theme_name;
    xml += "\"><a:themeElements><a:clrScheme name=\"Custom\">"
           "<a:dk1><a:sysClr val=\"windowText\" lastClr=\"000000\"/></a:dk1>"
           "<a:lt1><a:sysClr val=\"window\" lastClr=\"FFFFFF\"/></a:lt1>"
           "<a:dk2><a:srgbClr val=\"1F497D\"/></a:dk2>"
           "<a:lt2><a:srgbClr val=\"EEECE1\"/></a:lt2>"
           "<a:accent1><a:srgbClr val=\"";
    xml += accent1_hex;
    xml += "\"/></a:accent1>"
           "<a:accent2><a:srgbClr val=\"D24726\"><a:lumMod val=\"80000\"/><a:lumOff val=\"20000\"/></a:srgbClr></a:accent2>"
           "<a:accent3><a:srgbClr val=\"217346\"><a:tint val=\"60000\"/></a:srgbClr></a:accent3>"
           "<a:accent4><a:srgbClr val=\"80397B\"><a:shade val=\"75000\"/></a:srgbClr></a:accent4>"
           "<a:accent5><a:srgbClr val=\"4BACC6\"/></a:accent5>"
           "<a:accent6><a:srgbClr val=\"F79646\"/></a:accent6>"
           "<a:hlink><a:srgbClr val=\"0000FF\"/></a:hlink>"
           "<a:folHlink><a:srgbClr val=\"800080\"/></a:folHlink>"
           "</a:clrScheme></a:themeElements></a:theme>";
    return xml;
}

std::string make_sheet_xml(bool row2_hidden, const char* merge_ref, const char* b2_formula_val) {
    std::string xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheetPr><pageSetUpPr fitToPage=\"1\"/></sheetPr>"
        "<dimension ref=\"A1:D4\"/>"
        "<sheetViews><sheetView tabSelected=\"1\" showGridLines=\"1\" workbookViewId=\"0\">"
        "<pane xSplit=\"1\" ySplit=\"1\" topLeftCell=\"B2\" activePane=\"bottomRight\" state=\"frozen\"/>"
        "</sheetView></sheetViews>"
        "<sheetFormatPr defaultRowHeight=\"15.5\" defaultColWidth=\"12.25\"/>"
        "<cols>"
        "<col min=\"1\" max=\"1\" width=\"18.5\" customWidth=\"1\" style=\"1\"/>"
        "<col min=\"2\" max=\"3\" width=\"14.0\" outlineLevel=\"1\"/>"
        "</cols>"
        "<sheetData>"
        "<row r=\"1\" ht=\"24.0\" customHeight=\"1\" s=\"1\">"
        "<c r=\"A1\" t=\"s\" s=\"1\"><v>0</v></c>"
        "<c r=\"B1\" t=\"inlineStr\"><is><t>Q&amp;A &lt;1&gt; &#x4E2D;</t></is></c>"
        "</row>"
        "<row r=\"2\" ht=\"18.0\"";
    if (row2_hidden) xml += " hidden=\"1\"";
    xml += ">"
           "<c r=\"A2\" s=\"2\"><v>42.5</v></c>"
           "<c r=\"B2\" s=\"2\"><f>SUM(A2,10)</f><v>";
    xml += b2_formula_val;
    xml += "</v></c>"
           "<c r=\"C2\" t=\"b\"><v>1</v></c>"
           "<c r=\"D2\" t=\"e\"><v>#DIV/0!</v></c>"
           "</row>"
           "<row r=\"3\"><c r=\"A3\" t=\"s\"><v>1</v></c></row>"
           "</sheetData>"
           "<mergeCells count=\"1\"><mergeCell ref=\"";
    xml += merge_ref;
    xml += "\"/></mergeCells>"
           "<pageSetup orientation=\"landscape\" scale=\"85\" fitToWidth=\"1\" fitToHeight=\"0\"/>"
           "<drawing r:id=\"rId1\"/>"
           "</worksheet>";
    return xml;
}

int create_rich_workbook(openxml_env_t* env, openxml_doc_t** out_doc) {
    openxml_doc_t* doc = nullptr;
    REQUIRE(openxml_doc_create(env, &doc) == OPENXML_OK);

    // Seed a valid packaged workbook using flat OPC XML, then publish revisions on top.
    const char* flat_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/workbook.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\">"
        "<pkg:xmlData><workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"Summary\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/_rels/workbook.xml.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"sharedStrings.xml\"/>"
        "<Relationship Id=\"rId4\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"theme/theme1.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/sharedStrings.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\">"
        "<pkg:xmlData><sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"2\" uniqueCount=\"2\">"
        "<si><t xml:space=\"preserve\"> Revenue &amp; &lt;Q&gt; &amp;amp; &#x4e2d;&#25991; </t></si>"
        "<si><t>Footer</t></si></sst></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/styles.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\">"
        "<pkg:xmlData><styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"$#,##0.00\"/></numFmts>"
        "<fonts count=\"2\">"
        "<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"14\"/><color theme=\"4\" tint=\"0.4\"/><name val=\"Segoe UI\"/></font>"
        "</fonts>"
        "<fills count=\"3\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor theme=\"4\" tint=\"-0.25\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"2\">"
        "<border><left/><right/><top/><bottom/></border>"
        "<border><left style=\"thin\"><color rgb=\"FF336699\"/></left><right/><top/><bottom/></border>"
        "</borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"3\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\">"
        "<alignment horizontal=\"center\" vertical=\"center\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"
        "</cellXfs></styleSheet></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/worksheets/_rels/sheet1.xml.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing\" Target=\"../drawings/drawing1.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/drawings/drawing1.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.drawing+xml\">"
        "<pkg:xmlData><xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" "
        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<xdr:twoCellAnchor><xdr:from><xdr:col>2</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>1</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
        "<xdr:to><xdr:col>4</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>5</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>"
        "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"2\" name=\"Logo1\"/><xdr:cNvPicPr/></xdr:nvPicPr>"
        "<xdr:blipFill><a:blip r:embed=\"rId1\"/></xdr:blipFill></xdr:pic><xdr:clientData/></xdr:twoCellAnchor>"
        "</xdr:wsDr></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/drawings/_rels/drawing1.xml.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/image1.png\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/media/image1.png\" pkg:contentType=\"image/png\">"
        "<pkg:binaryData>iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR412P4z8AAAAMBAQAY3Y2wAAAAAElFTkSuQmCC</pkg:binaryData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/theme/theme1.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.theme+xml\">"
        "<pkg:xmlData><a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"BaseTheme\">"
        "<a:themeElements><a:clrScheme name=\"Custom\">"
        "<a:dk1><a:sysClr val=\"windowText\" lastClr=\"000000\"/></a:dk1>"
        "<a:lt1><a:sysClr val=\"window\" lastClr=\"FFFFFF\"/></a:lt1>"
        "<a:dk2><a:srgbClr val=\"1F497D\"/></a:dk2>"
        "<a:lt2><a:srgbClr val=\"EEECE1\"/></a:lt2>"
        "<a:accent1><a:srgbClr val=\"2B579A\"/></a:accent1>"
        "<a:accent2><a:srgbClr val=\"D24726\"><a:lumMod val=\"80000\"/><a:lumOff val=\"20000\"/></a:srgbClr></a:accent2>"
        "<a:accent3><a:srgbClr val=\"217346\"><a:tint val=\"60000\"/></a:srgbClr></a:accent3>"
        "<a:accent4><a:srgbClr val=\"80397B\"><a:shade val=\"75000\"/></a:srgbClr></a:accent4>"
        "<a:accent5><a:srgbClr val=\"4BACC6\"/></a:accent5>"
        "<a:accent6><a:srgbClr val=\"F79646\"/></a:accent6>"
        "<a:hlink><a:srgbClr val=\"0000FF\"/></a:hlink>"
        "<a:folHlink><a:srgbClr val=\"800080\"/></a:folHlink>"
        "</a:clrScheme></a:themeElements></a:theme></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/worksheets/sheet1.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\">"
        "<pkg:xmlData><worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"/></pkg:xmlData></pkg:part>"
        "</pkg:package>";

    openxml_doc_release(doc);
    doc = nullptr;
    REQUIRE(openxml_doc_open_flat(env, flat_xml, std::strlen(flat_xml), OPENXML_SESSION_PACKAGE, nullptr, &doc) == OPENXML_OK);

    // Populate initial sheet1.xml cleanly via transaction.
    openxml_tx_t* tx = nullptr;
    REQUIRE(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_OK);
    const std::string sheet_v1 = make_sheet_xml(false, "A1:B1", "52.5");
    const openxml_str_t uri = cstr("xl/worksheets/sheet1.xml");
    const openxml_str_t body = stdstr(sheet_v1);
    REQUIRE(openxml_tx_write_xml(tx, &uri, &body, nullptr) == OPENXML_OK);
    uint64_t cand = 0;
    REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
    REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
    openxml_tx_release(tx);

    *out_doc = doc;
    return 0;
}

int test_render_view_dates_implicit_refs_and_effective_styles(openxml_env_t* env) {
    // ISO date parsing, implicit cell coordinates, and effective style inheritance:
    // - cellStyleXfs[1] defines Segoe UI 13pt theme color + solid indexed=10 (red) fill
    // - cellXfs[1] derives from xfId=1, overriding numFmtId=2 only (applyFont="0" applyFill="0")
    // - C1 has explicit s="1", D2 inherits row customFormat="1" s="1", E3 inherits col 5 style="1"
    // - Implicit <row><c><v>7</v></c><c><v>8</v></c></row> and explicit C4 followed by implicit D4
    // - ISO date t="d" distinguishes from number 0
    const char* flat_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<pkg:package xmlns:pkg=\"http://schemas.microsoft.com/office/2006/xmlPackage\">"
        "<pkg:part pkg:name=\"/_rels/.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/workbook.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\">"
        "<pkg:xmlData><workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"S1\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/_rels/workbook.xml.rels\" pkg:contentType=\"application/vnd.openxmlformats-package.relationships+xml\">"
        "<pkg:xmlData><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"theme/theme1.xml\"/>"
        "</Relationships></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/theme/theme1.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.theme+xml\">"
        "<pkg:xmlData><a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"T1\">"
        "<a:themeElements><a:clrScheme name=\"C1\">"
        "<a:dk1><a:srgbClr val=\"000000\"/></a:dk1><a:lt1><a:srgbClr val=\"FFFFFF\"/></a:lt1>"
        "<a:dk2><a:srgbClr val=\"112233\"/></a:dk2><a:lt2><a:srgbClr val=\"EEEEEE\"/></a:lt2>"
        "<a:accent1><a:srgbClr val=\"2B579A\"/></a:accent1><a:accent2><a:srgbClr val=\"D24726\"/></a:accent2>"
        "<a:accent3><a:srgbClr val=\"217346\"/></a:accent3><a:accent4><a:srgbClr val=\"80397B\"/></a:accent4>"
        "<a:accent5><a:srgbClr val=\"4BACC6\"/></a:accent5><a:accent6><a:srgbClr val=\"F79646\"/></a:accent6>"
        "<a:hlink><a:srgbClr val=\"0000FF\"/></a:hlink><a:folHlink><a:srgbClr val=\"800080\"/></a:folHlink>"
        "</a:clrScheme></a:themeElements></a:theme></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/styles.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\">"
        "<pkg:xmlData><styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"2\">"
        "<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
        "<font><sz val=\"13\"/><color theme=\"4\"/><name val=\"Segoe UI\"/></font>"
        "</fonts>"
        "<fills count=\"3\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor indexed=\"10\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/></border></borders>"
        "<cellStyleXfs count=\"2\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\"/>"
        "</cellStyleXfs>"
        "<cellXfs count=\"2\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"2\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"1\" applyNumberFormat=\"1\" applyFont=\"0\" applyFill=\"0\"/>"
        "</cellXfs></styleSheet></pkg:xmlData></pkg:part>"
        "<pkg:part pkg:name=\"/xl/worksheets/sheet1.xml\" pkg:contentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\">"
        "<pkg:xmlData><worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<cols><col min=\"5\" max=\"5\" style=\"1\"/></cols>"
        "<sheetData>"
        "<row><c><v>7</v></c><c><v>8</v></c><c r=\"C1\" s=\"1\"><v>10</v></c></row>"
        "<row r=\"2\" s=\"1\" customFormat=\"1\"><c r=\"D2\"><v>20</v></c></row>"
        "<row r=\"3\"><c r=\"E3\"><v>30</v></c></row>"
        "<row r=\"4\"><c r=\"A4\" t=\"d\"><v>2024-02-29T00:00:00</v></c><c r=\"B4\"><v>0</v></c><c r=\"C4\"><v>1</v></c><c><v>2</v></c></row>"
        "</sheetData></worksheet></pkg:xmlData></pkg:part>"
        "</pkg:package>";

    openxml_doc_t* doc = nullptr;
    REQUIRE(openxml_doc_open_flat(env, flat_xml, std::strlen(flat_xml), OPENXML_SESSION_PACKAGE, nullptr, &doc) == OPENXML_OK);
    openxml_view_t* view = nullptr;
    REQUIRE(openxml_view_acquire(doc, &view) == OPENXML_OK);

    openxml_sheet_render_query_t q{};
    openxml_sheet_render_query_init(&q);
    openxml_sheet_render_query_set_sheet(&q, cstr("S1"));
    {
        using Query = openxml_sheet_render_query_t;
        constexpr size_t ends[] = {
            offsetof(Query, sheet_locator) + sizeof(Query::sheet_locator),
            offsetof(Query, start_row0) + sizeof(Query::start_row0),
            offsetof(Query, max_rows) + sizeof(Query::max_rows),
            offsetof(Query, start_col0) + sizeof(Query::start_col0),
            offsetof(Query, max_cols) + sizeof(Query::max_cols),
            offsetof(Query, include_print) + sizeof(Query::include_print),
            offsetof(Query, include_resources) + sizeof(Query::include_resources),
        };
        REQUIRE(check_render_prefix(view, openxml_view_project_sheet_layout, q, ends, ends[0]));
    }

    openxml_result_t* rl = nullptr;
    openxml_result_t* rs = nullptr;
    openxml_result_t* rv = nullptr;
    REQUIRE(openxml_view_project_sheet_layout(view, &q, &rl, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_styles(view, &q, &rs, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_values(view, &q, &rv, nullptr) == OPENXML_OK);

    const auto* layout = openxml_result_as_sheet_layout(rl);
    const auto* styles = openxml_result_as_sheet_styles(rs);
    const auto* values = openxml_result_as_sheet_values(rv);
    REQUIRE(layout && styles && values);

    // Layout sees 4 rows and 5 cols (E3).
    REQUIRE(layout->row_count == 4 && layout->col_count == 5);
    // Values sees all 9 cells (A1, B1, C1, D2, E3, A4, B4, C4, D4).
    REQUIRE(values->total_cells_in_sheet == 9 && values->cells.len == 9);
    const auto* c_a1 = openxml_sheet_values_cell_at(values, 0);
    const auto* c_b1 = openxml_sheet_values_cell_at(values, 1);
    const auto* c_c1 = openxml_sheet_values_cell_at(values, 2);
    const auto* c_d2 = openxml_sheet_values_cell_at(values, 3);
    const auto* c_e3 = openxml_sheet_values_cell_at(values, 4);
    const auto* c_a4 = openxml_sheet_values_cell_at(values, 5);
    const auto* c_b4 = openxml_sheet_values_cell_at(values, 6);
    const auto* c_d4 = openxml_sheet_values_cell_at(values, 8);
    REQUIRE(c_a1 && c_a1->cell_row0 == 0 && c_a1->cell_col0 == 0 && c_a1->number_value == 7.0);
    REQUIRE(c_b1 && c_b1->cell_row0 == 0 && c_b1->cell_col0 == 1 && c_b1->number_value == 8.0);
    REQUIRE(c_d4 && c_d4->cell_row0 == 3 && c_d4->cell_col0 == 3 && c_d4->number_value == 2.0);
    // ISO date t="d" is TEXT, not NUMBER 0.0.
    REQUIRE(c_a4 && c_a4->kind == OPENXML_CELL_VALUE_KIND_TEXT && eq(c_a4->text, "2024-02-29T00:00:00"));
    REQUIRE(c_b4 && c_b4->kind == OPENXML_CELL_VALUE_KIND_NUMBER && c_b4->number_value == 0.0);
    // Effective cell XF inheritance (cell -> row customFormat -> col style).
    REQUIRE(c_c1 && c_c1->style_xf_id == 1);
    REQUIRE(c_d2 && c_d2->style_xf_id == 1);
    REQUIRE(c_e3 && c_e3->style_xf_id == 1);
    // Derived xf 1 inherits Segoe UI, theme accent1 font color, and indexed red fill.
    const auto* st1 = openxml_sheet_styles_entry_at(styles, 1);
    REQUIRE(st1 && eq(st1->font_name, "Segoe UI") && st1->font_size_pt100 == 1300);
    REQUIRE(st1->font_theme_index == 4 && st1->font_rgba8 == 0x2B579AFFu);
    REQUIRE(st1->has_fill == 1 && st1->fill_rgba8 == 0xFF0000FFu);
    REQUIRE(eq(st1->num_fmt_code, "0.00"));

    // sheet.inspect_styles direct vs effective on C1:E3.
    auto inspect_resolve = [&](const char* mode, openxml_result_t** out_res) -> int {
        openxml_cmd_sheet_inspect_styles_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3);
        req.scope = cstr("range");
        req.sheet_locator = cstr("S1");
        req.range = cstr("C1:E3");
        req.resolve = cstr(mode);
        return openxml_view_exec(view, OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES, &req, out_res, nullptr);
    };
    openxml_result_t* ir_eff = nullptr;
    openxml_result_t* ir_dir = nullptr;
    REQUIRE(inspect_resolve("effective", &ir_eff) == OPENXML_OK);
    REQUIRE(inspect_resolve("direct", &ir_dir) == OPENXML_OK);
    const auto* vt_eff = openxml_result_as_value(ir_eff);
    const auto* vt_dir = openxml_result_as_value(ir_dir);
    REQUIRE(vt_eff && vt_dir);

    auto find_style1_field = [](const openxml_result_view_t* vt, std::string_view key) -> std::string {
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        auto str_of = [&](uint32_t off, uint32_t len) -> std::string {
            return (vt->utf8_pool.ptr && len)
                       ? std::string(vt->utf8_pool.ptr + off, len)
                       : std::string{};
        };
        for (uint32_t i = 0; i < vt->nodes.len; ++i) {
            if (str_of(nodes[i].key_offset, nodes[i].key_len) == "styles") {
                uint32_t idx = 0;
                for (uint32_t j = 0; j < vt->nodes.len; ++j) {
                    if (nodes[j].parent_idx != i) continue;
                    if (idx == 1) {
                        for (uint32_t k = 0; k < vt->nodes.len; ++k) {
                            if (nodes[k].parent_idx == j && str_of(nodes[k].key_offset, nodes[k].key_len) == key) {
                                return str_of(nodes[k].text_offset, nodes[k].text_len);
                            }
                        }
                    }
                    ++idx;
                }
            }
        }
        return {};
    };
    REQUIRE(find_style1_field(vt_eff, "font_name") == "Segoe UI");
    REQUIRE(find_style1_field(vt_eff, "fill_color") == "FFFF0000");
    REQUIRE(find_style1_field(vt_dir, "font_name").empty());
    REQUIRE(find_style1_field(vt_dir, "fill_color").empty());

    openxml_result_release(ir_eff);
    openxml_result_release(ir_dir);
    openxml_result_release(rl);
    openxml_result_release(rs);
    openxml_result_release(rv);
    openxml_view_release(view);
    openxml_doc_release(doc);
    return 0;
}

} // namespace

int test_sheet_render_view() {
    openxml_env_t* env = nullptr;
    REQUIRE(openxml_env_create(nullptr, &env) == OPENXML_OK);

    if (int rc = test_render_view_dates_implicit_refs_and_effective_styles(env)) {
        openxml_env_destroy(env);
        return rc;
    }

    openxml_doc_t* doc = nullptr;
    REQUIRE(create_rich_workbook(env, &doc) == 0);

    // Pin fixed MVCC snapshot v1.
    openxml_view_t* v1 = nullptr;
    REQUIRE(openxml_view_acquire(doc, &v1) == OPENXML_OK);
    openxml_borrow_t v1_borrow{};
    REQUIRE(openxml_view_borrow(v1, &v1_borrow) == OPENXML_OK);

    // Project all 3 views on v1.
    openxml_sheet_render_query_t q{};
    openxml_sheet_render_query_init(&q);
    openxml_sheet_render_query_set_sheet(&q, cstr("Summary"));
    openxml_sheet_render_query_set_flags(&q, 1, 1);

    openxml_result_t* r_layout1 = nullptr;
    openxml_result_t* r_styles1 = nullptr;
    openxml_result_t* r_values1 = nullptr;
    REQUIRE(openxml_view_project_sheet_layout(v1, &q, &r_layout1, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_styles(v1, &q, &r_styles1, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_values(v1, &q, &r_values1, nullptr) == OPENXML_OK);

    const auto* layout1 = openxml_result_as_sheet_layout(r_layout1);
    const auto* styles1 = openxml_result_as_sheet_styles(r_styles1);
    const auto* values1 = openxml_result_as_sheet_values(r_values1);
    REQUIRE(layout1 && styles1 && values1);
    // Cross-accessor safety: wrong accessor returns NULL.
    REQUIRE(openxml_result_as_sheet_styles(r_layout1) == nullptr);
    REQUIRE(openxml_result_as_sheet_values(r_styles1) == nullptr);
    REQUIRE(openxml_result_as_sheet_layout(r_values1) == nullptr);

    // Verify View 1 (Layout & Merges) on v1.
    REQUIRE(layout1->revision == v1_borrow.revision);
    REQUIRE(eq(layout1->sheet_name, "Summary"));
    REQUIRE(eq(layout1->sheet_uri, "xl/worksheets/sheet1.xml"));
    REQUIRE(layout1->row_count == 4 && layout1->col_count == 4);
    REQUIRE(layout1->frozen_rows == 1 && layout1->frozen_cols == 1);
    REQUIRE(layout1->default_row_height_pt100 == 1550);
    REQUIRE(layout1->default_col_width_pt100 == 1225);
    REQUIRE(layout1->show_gridlines == 1 && layout1->landscape == 1 && layout1->fit_to_page == 1);
    REQUIRE(layout1->scale_pct100k == 85000 && layout1->fit_pages_wide == 1);
    REQUIRE(layout1->cols.len == 2);
    const auto* col0 = openxml_sheet_layout_col_at(layout1, 0);
    REQUIRE(col0 && col0->min_col0 == 0 && col0->max_col0 == 0 && col0->width_pt100 == 1850 && col0->custom_metric == 1);
    REQUIRE(layout1->rows.len == 3);
    const auto* row1 = openxml_sheet_layout_row_at(layout1, 1);
    REQUIRE(row1 && row1->index_row0 == 1 && row1->height_pt100 == 1800 && row1->hidden == 0);
    REQUIRE(layout1->merges.len == 1);
    const auto* m0 = openxml_sheet_layout_merge_at(layout1, 0);
    REQUIRE(m0 && m0->start_row0 == 0 && m0->start_col0 == 0 && m0->row_count == 1 && m0->col_count == 2);

    // Verify View 2 (Styles & Theme) on v1.
    REQUIRE(styles1->revision == v1_borrow.revision);
    REQUIRE(eq(styles1->theme_name, "BaseTheme"));
    REQUIRE(eq(styles1->theme_uri, "xl/theme/theme1.xml"));
    REQUIRE(styles1->theme_color_count == 12 && styles1->theme_colors.len == 12);
    const auto* accent1_v1 = openxml_sheet_styles_theme_color_at(styles1, 4);
    const auto* accent2_v1 = openxml_sheet_styles_theme_color_at(styles1, 5);
    const auto* accent3_v1 = openxml_sheet_styles_theme_color_at(styles1, 6);
    const auto* accent4_v1 = openxml_sheet_styles_theme_color_at(styles1, 7);
    REQUIRE(accent1_v1 && eq(accent1_v1->name, "accent1") && accent1_v1->base_rgba8 == 0x2B579AFFu);
    // accent2 had lumMod=80000 + lumOff=20000, accent3 had tint=60000, accent4 had shade=75000 -> all transformed from base.
    REQUIRE(accent2_v1 && accent2_v1->base_rgba8 != 0xD24726FFu && (accent2_v1->base_rgba8 & 0xFFu) == 0xFFu);
    REQUIRE(accent3_v1 && accent3_v1->base_rgba8 != 0x217346FFu && (accent3_v1->base_rgba8 & 0xFFu) == 0xFFu);
    REQUIRE(accent4_v1 && accent4_v1->base_rgba8 != 0x80397BFFu && (accent4_v1->base_rgba8 & 0xFFu) == 0xFFu);

    REQUIRE(styles1->style_count == 3 && styles1->styles.len == 3);
    const auto* st1_v1 = openxml_sheet_styles_entry_at(styles1, 1);
    const auto* st2_v1 = openxml_sheet_styles_entry_at(styles1, 2);
    REQUIRE(st1_v1 && st1_v1->xf_id == 1 && st1_v1->font_id == 1 && st1_v1->fill_id == 2 && st1_v1->border_id == 1);
    REQUIRE(st1_v1->source_layer == OPENXML_SHEET_RENDER_SOURCE_LAYER_THEME);
    REQUIRE(eq(st1_v1->font_name, "Segoe UI") && st1_v1->font_size_pt100 == 1400 && st1_v1->bold == 1);
    REQUIRE(st1_v1->font_theme_index == 4 && st1_v1->font_tint_pct100k == 40000);
    REQUIRE(st1_v1->fill_theme_index == 4 && st1_v1->fill_tint_pct100k == -25000);
    REQUIRE(st1_v1->font_rgba8 != 0x2B579AFFu && st1_v1->fill_rgba8 != 0x2B579AFFu);
    REQUIRE(st1_v1->font_rgba8 != st1_v1->fill_rgba8);
    REQUIRE(st1_v1->has_border == 1 && st1_v1->border_rgba8 == 0x336699FFu);
    REQUIRE(st1_v1->horizontal == OPENXML_SHEET_RENDER_ALIGN_H_CENTER &&
            st1_v1->vertical == OPENXML_SHEET_RENDER_ALIGN_V_CENTER && st1_v1->wrap_text == 1);
    REQUIRE(st2_v1 && st2_v1->num_fmt_id == 164 && eq(st2_v1->num_fmt_code, "$#,##0.00"));
    const uint32_t v1_font_rgba8 = st1_v1->font_rgba8;
    const uint32_t v1_fill_rgba8 = st1_v1->fill_rgba8;

    // Verify View 3 (Values & Resources) on v1.
    REQUIRE(values1->revision == v1_borrow.revision);
    REQUIRE(values1->total_cells_in_sheet == 7 && values1->cells.len == 7 && values1->truncated == 0);
    const auto* c0 = openxml_sheet_values_cell_at(values1, 0);
    const auto* c1 = openxml_sheet_values_cell_at(values1, 1);
    const auto* c2 = openxml_sheet_values_cell_at(values1, 2);
    const auto* c3 = openxml_sheet_values_cell_at(values1, 3);
    const auto* c4 = openxml_sheet_values_cell_at(values1, 4);
    const auto* c5 = openxml_sheet_values_cell_at(values1, 5);
    REQUIRE(c0 && c0->kind == OPENXML_CELL_VALUE_KIND_TEXT &&
            eq(c0->text, " Revenue & <Q> &amp; \xE4\xB8\xAD\xE6\x96\x87 ") && c0->style_xf_id == 1);
    REQUIRE(c1 && c1->kind == OPENXML_CELL_VALUE_KIND_TEXT && eq(c1->text, "Q&A <1> \xE4\xB8\xAD"));
    REQUIRE(c2 && c2->kind == OPENXML_CELL_VALUE_KIND_NUMBER && c2->number_value == 42.5);
    REQUIRE(c3 && c3->kind == OPENXML_CELL_VALUE_KIND_FORMULA && eq(c3->formula, "SUM(A2,10)") && c3->number_value == 52.5);
    REQUIRE(c4 && c4->kind == OPENXML_CELL_VALUE_KIND_BOOL && c4->bool_value == 1);
    REQUIRE(c5 && c5->kind == OPENXML_CELL_VALUE_KIND_ERROR && c5->error_code == OPENXML_SHEET_ERROR_CODE_DIV_ZERO);

    // Verify worksheet resource projection + direct ReadView BlobLease part read.
    REQUIRE(values1->resources.len == 2);
    const openxml_sheet_render_resource_t* img_res = nullptr;
    for (uint64_t i = 0; i < values1->resources.len; ++i) {
        const auto* res = openxml_sheet_values_resource_at(values1, i);
        if (res && res->kind == OPENXML_SHEET_RENDER_RESOURCE_KIND_IMAGE) img_res = res;
    }
    REQUIRE(img_res && eq(img_res->part_uri, "xl/media/image1.png"));
    REQUIRE(eq(img_res->anchor_ref, "C2") && eq(img_res->title, "Logo1"));
    REQUIRE(img_res->byte_size == sizeof(kTinyPng));

    openxml_blob_lease_t* img_lease = nullptr;
    REQUIRE(openxml_view_part(v1, &img_res->part_uri, &img_lease, nullptr) == OPENXML_OK);
    const void* img_ptr = nullptr;
    uint64_t img_len = 0;
    REQUIRE(openxml_blob_data(img_lease, &img_ptr, &img_len) == OPENXML_OK);
    REQUIRE(img_len == img_res->byte_size && std::memcmp(img_ptr, kTinyPng, 8) == 0);
    openxml_blob_release(img_lease);

    // Verify windowed query truncation.
    openxml_sheet_render_query_t qw{};
    openxml_sheet_render_query_init(&qw);
    openxml_sheet_render_query_set_sheet(&qw, cstr("Summary"));
    openxml_sheet_render_query_set_window(&qw, 0, 1, 0, 2);
    openxml_sheet_render_query_set_flags(&qw, 0, 0);
    openxml_result_t* r_win = nullptr;
    REQUIRE(openxml_view_project_sheet_values(v1, &qw, &r_win, nullptr) == OPENXML_OK);
    const auto* vwin = openxml_result_as_sheet_values(r_win);
    REQUIRE(vwin && vwin->cells.len == 2 && vwin->total_cells_in_sheet == 7 && vwin->truncated == 1 && vwin->resources.len == 0);
    openxml_result_release(r_win);

    openxml_result_release(r_layout1);
    openxml_result_release(r_styles1);
    openxml_result_release(r_values1);

    // Mutate live document to v2: hide row 2, change merge, update formula cache, and replace theme accent1 -> #FF0000.
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_OK);
        const std::string sheet_v2 = make_sheet_xml(true, "A1:C1", "99.0");
        const std::string theme_v2 = make_theme_xml("CrimsonTheme", "FF0000");
        const openxml_str_t ws_uri = cstr("xl/worksheets/sheet1.xml");
        const openxml_str_t ws_body = stdstr(sheet_v2);
        const openxml_str_t th_uri = cstr("xl/theme/theme1.xml");
        const openxml_str_t th_body = stdstr(theme_v2);
        REQUIRE(openxml_tx_write_xml(tx, &ws_uri, &ws_body, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_write_xml(tx, &th_uri, &th_body, nullptr) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);
    }

    // Re-project OLD pinned v1: must remain 100% immutable!
    REQUIRE(openxml_view_project_sheet_layout(v1, &q, &r_layout1, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_styles(v1, &q, &r_styles1, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_values(v1, &q, &r_values1, nullptr) == OPENXML_OK);
    layout1 = openxml_result_as_sheet_layout(r_layout1);
    styles1 = openxml_result_as_sheet_styles(r_styles1);
    values1 = openxml_result_as_sheet_values(r_values1);
    REQUIRE(layout1->revision == v1_borrow.revision);
    REQUIRE(openxml_sheet_layout_row_at(layout1, 1)->hidden == 0);
    REQUIRE(openxml_sheet_layout_merge_at(layout1, 0)->col_count == 2);
    REQUIRE(openxml_sheet_styles_theme_color_at(styles1, 4)->base_rgba8 == 0x2B579AFFu);
    REQUIRE(openxml_sheet_styles_entry_at(styles1, 1)->font_rgba8 == v1_font_rgba8);
    REQUIRE(openxml_sheet_styles_entry_at(styles1, 1)->fill_rgba8 == v1_fill_rgba8);
    REQUIRE(openxml_sheet_values_cell_at(values1, 3)->number_value == 52.5);
    openxml_result_release(r_layout1);
    openxml_result_release(r_styles1);
    openxml_result_release(r_values1);

    // Acquire v2 and verify all updates + ChangeSet escalation to Document scope.
    openxml_view_t* v2 = nullptr;
    REQUIRE(openxml_view_acquire(doc, &v2) == OPENXML_OK);
    openxml_change_set_t changes{};
    openxml_part_change_t changed_parts[8]{};
    REQUIRE(openxml_view_changes(v2, &v1_borrow, &changes, changed_parts, 8) == OPENXML_OK);
    REQUIRE(changes.scope == OPENXML_CHANGE_SCOPE_DOCUMENT);
    REQUIRE(openxml_render_view_needs_full_reproject(&changes) == 1);
    bool saw_theme = false, saw_content = false;
    for (uint32_t i = 0; i < changes.reported && i < 8; ++i) {
        if (changed_parts[i].kind == OPENXML_CHANGE_KIND_THEME) saw_theme = true;
        if (changed_parts[i].kind == OPENXML_CHANGE_KIND_CONTENT) saw_content = true;
    }
    REQUIRE(saw_theme && saw_content);

    openxml_result_t* r_layout2 = nullptr;
    openxml_result_t* r_styles2 = nullptr;
    openxml_result_t* r_values2 = nullptr;
    REQUIRE(openxml_view_project_sheet_layout(v2, &q, &r_layout2, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_styles(v2, &q, &r_styles2, nullptr) == OPENXML_OK);
    REQUIRE(openxml_view_project_sheet_values(v2, &q, &r_values2, nullptr) == OPENXML_OK);
    const auto* layout2 = openxml_result_as_sheet_layout(r_layout2);
    const auto* styles2 = openxml_result_as_sheet_styles(r_styles2);
    const auto* values2 = openxml_result_as_sheet_values(r_values2);
    REQUIRE(layout2 && styles2 && values2);
    REQUIRE(layout2->revision == v1_borrow.revision + 1);
    REQUIRE(openxml_sheet_layout_row_at(layout2, 1)->hidden == 1);
    REQUIRE(openxml_sheet_layout_merge_at(layout2, 0)->col_count == 3);
    REQUIRE(eq(styles2->theme_name, "CrimsonTheme"));
    REQUIRE(openxml_sheet_styles_theme_color_at(styles2, 4)->base_rgba8 == 0xFF0000FFu);
    REQUIRE(openxml_sheet_styles_entry_at(styles2, 1)->font_rgba8 != v1_font_rgba8);
    REQUIRE(openxml_sheet_styles_entry_at(styles2, 1)->fill_rgba8 != v1_fill_rgba8);
    REQUIRE(openxml_sheet_values_cell_at(values2, 3)->number_value == 99.0);
    openxml_result_release(r_layout2);
    openxml_result_release(r_styles2);
    openxml_result_release(r_values2);
    openxml_view_release(v2);

#if !defined(__wasm__)
    // Multi-threaded concurrent read stress test while writer publishes revisions.
    std::atomic_bool writer_done{false};
    std::atomic_int failures{0};
    constexpr int kReaderThreads = 6;
    std::vector<std::thread> readers;
    readers.reserve(kReaderThreads);
    for (int t = 0; t < kReaderThreads; ++t) {
        readers.emplace_back([&, t] {
            openxml_sheet_render_query_t lq{};
            openxml_sheet_render_query_init(&lq);
            openxml_sheet_render_query_set_sheet(&lq, cstr("Summary"));
            for (int iter = 0; iter < 40 || !writer_done.load(std::memory_order_acquire); ++iter) {
                // Concurrently read pinned v1 snapshot: must always observe v1 revision & unhidden row 2.
                openxml_result_t* rl = nullptr;
                openxml_result_t* rs = nullptr;
                openxml_result_t* rv = nullptr;
                if (openxml_view_project_sheet_layout(v1, &lq, &rl, nullptr) != OPENXML_OK ||
                    openxml_view_project_sheet_styles(v1, &lq, &rs, nullptr) != OPENXML_OK ||
                    openxml_view_project_sheet_values(v1, &lq, &rv, nullptr) != OPENXML_OK) {
                    ++failures;
                    break;
                }
                const auto* lv = openxml_result_as_sheet_layout(rl);
                const auto* sv = openxml_result_as_sheet_styles(rs);
                const auto* vv = openxml_result_as_sheet_values(rv);
                if (!lv || !sv || !vv ||
                    lv->revision != v1_borrow.revision ||
                    sv->revision != v1_borrow.revision ||
                    vv->revision != v1_borrow.revision ||
                    openxml_sheet_layout_row_at(lv, 1)->hidden != 0 ||
                    openxml_sheet_styles_theme_color_at(sv, 4)->base_rgba8 != 0x2B579AFFu) {
                    ++failures;
                }
                openxml_result_release(rl);
                openxml_result_release(rs);
                openxml_result_release(rv);

                // Also acquire a fresh live snapshot every other iteration and verify self-consistency.
                if ((iter + t) % 2 == 0) {
                    openxml_view_t* vn = nullptr;
                    if (openxml_view_acquire(doc, &vn) == OPENXML_OK) {
                        openxml_result_t* rnl = nullptr;
                        openxml_result_t* rnv = nullptr;
                        if (openxml_view_project_sheet_layout(vn, &lq, &rnl, nullptr) != OPENXML_OK ||
                            openxml_view_project_sheet_values(vn, &lq, &rnv, nullptr) != OPENXML_OK) {
                            ++failures;
                        } else {
                            const auto* lvn = openxml_result_as_sheet_layout(rnl);
                            const auto* vvn = openxml_result_as_sheet_values(rnv);
                            if (!lvn || !vvn || lvn->revision != vvn->revision || lvn->revision <= v1_borrow.revision) {
                                ++failures;
                            }
                            openxml_result_release(rnl);
                            openxml_result_release(rnv);
                        }
                        openxml_view_release(vn);
                    } else {
                        ++failures;
                    }
                }
                if (iter > 200) break;
            }
        });
    }

    for (int step = 0; step < 8; ++step) {
        openxml_tx_t* tx = nullptr;
        REQUIRE(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_OK);
        const std::string val = std::to_string(100 + step);
        const std::string ws = make_sheet_xml((step % 2) == 0, "A1:C1", val.c_str());
        const openxml_str_t uri = cstr("xl/worksheets/sheet1.xml");
        const openxml_str_t body = stdstr(ws);
        REQUIRE(openxml_tx_write_xml(tx, &uri, &body, nullptr) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);
    }
    writer_done.store(true, std::memory_order_release);
    for (auto& th : readers) th.join();
    REQUIRE(failures.load() == 0);
#endif

    // Release v1 and verify pinned_views budget + pin count return cleanly to 0.
    openxml_view_release(v1);
    openxml_view_pins_t pins{};
    REQUIRE(openxml_doc_view_pins(doc, &pins) == OPENXML_OK);
    REQUIRE(pins.count == 0);
    uint64_t used = 0, limit = 0;
    REQUIRE(openxml_env_budget(env, OPENXML_BUDGET_PINNED_VIEWS, &used, &limit) == OPENXML_OK);
    REQUIRE(used == 0);

    openxml_doc_release(doc);
    REQUIRE(openxml_env_destroy(env) == OPENXML_OK);
    return 0;
}
