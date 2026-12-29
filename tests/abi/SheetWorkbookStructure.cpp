/**
 * @file SheetWorkbookStructure.cpp
 * @brief Regression tests for spreadsheet workbook management and worksheet structure commands.
 */

#if OPENXML_ENABLE_SHEET

#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_wb_struct:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint32_t crc32_ieee(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

struct ZipEntry {
    std::string name;
    std::string data;
};

std::string build_zip(const std::vector<ZipEntry>& entries) {
    std::string out;
    std::vector<uint32_t> offsets;
    auto put16 = [&](uint16_t v) {
        out.push_back(static_cast<char>(v & 0xFF));
        out.push_back(static_cast<char>((v >> 8) & 0xFF));
    };
    auto put32 = [&](uint32_t v) {
        out.push_back(static_cast<char>(v & 0xFF));
        out.push_back(static_cast<char>((v >> 8) & 0xFF));
        out.push_back(static_cast<char>((v >> 16) & 0xFF));
        out.push_back(static_cast<char>((v >> 24) & 0xFF));
    };
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x04034b50u);
        put16(20);
        put16(0x0800);
        put16(0);
        put16(0);
        put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0);
        out.append(e.name);
        out.append(e.data);
    }
    const uint32_t cd_start = static_cast<uint32_t>(out.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x02014b50u);
        put16(20);
        put16(20);
        put16(0x0800);
        put16(0);
        put16(0);
        put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0);
        put16(0);
        put16(0);
        put16(0);
        put32(0);
        put32(offsets[i]);
        out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054b50u);
    put16(0);
    put16(0);
    put16(static_cast<uint16_t>(entries.size()));
    put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size);
    put32(cd_start);
    put16(0);
    return out;
}

std::string make_workbook_xlsx(std::string_view sheet_name = "Main",
                               std::string_view extra_sheet_body = {}) {
    std::string sheet_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<dimension ref=\"A1:C3\"/>"
        "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
        "<sheetData>"
        "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>HeaderA</t></is></c>"
        "<c r=\"B1\" t=\"inlineStr\"><is><t>HeaderB</t></is></c>"
        "<c r=\"C1\" t=\"inlineStr\"><is><t>HeaderC</t></is></c></row>"
        "<row r=\"2\"><c r=\"A2\"><v>10</v></c><c r=\"B2\"><v>20</v></c><c r=\"C2\"><v>30</v></c></row>"
        "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>LongValueTextForAutoFit</t></is></c>"
        "<c r=\"B3\"><v>40</v></c><c r=\"C3\"><v>50</v></c></row>"
        "</sheetData>";
    if (!extra_sheet_body.empty()) {
        sheet_xml.append(extra_sheet_body);
    } else {
        sheet_xml.append(
            "<mergeCells count=\"1\"><mergeCell ref=\"B2:C2\"/></mergeCells>"
            "<hyperlinks><hyperlink ref=\"A2\" r:id=\"rId1\"/></hyperlinks>"
            "<pageMargins left=\"0.7\" right=\"0.7\" top=\"0.75\" bottom=\"0.75\" header=\"0.3\" footer=\"0.3\"/>"
            "<pageSetup paperSize=\"9\" orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/>");
    }
    sheet_xml.append("</worksheet>");

    std::string wb_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<bookViews><workbookView activeTab=\"0\"/></bookViews>"
        "<sheets><sheet name=\"";
    wb_xml.append(sheet_name);
    wb_xml.append("\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
                  "<definedNames><definedName name=\"TotalRange\">'");
    wb_xml.append(sheet_name);
    wb_xml.append("'!$A$1:$C$3</definedName></definedNames>"
                  "<calcPr calcId=\"191029\" calcMode=\"auto\"/>"
                  "</workbook>");

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
         "</Relationships>"},
        {"xl/workbook.xml", wb_xml},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
         "</Relationships>"},
        {"xl/styles.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
         "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
         "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill>"
         "<fill><patternFill patternType=\"gray125\"/></fill></fills>"
         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
         "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
         "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
         "</styleSheet>"},
        {"xl/worksheets/sheet1.xml", sheet_xml},
        {"xl/worksheets/_rels/sheet1.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink\" Target=\"https://example.com\" TargetMode=\"External\"/>"
         "</Relationships>"},
    };
    return build_zip(entries);
}

int open_xlsx(openxml_env_t* env, const std::string& zip, openxml_doc_t** out) {
    return openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, out);
}

std::string read_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return {};
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_cmd_package_read_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri = str(uri);
    openxml_result_t* res{};
    if (openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr) != OPENXML_OK) {
        return {};
    }
    const auto* rv = openxml_result_as_value(res);
    std::string xml;
    if (rv && rv->nodes.len > 0) {
        const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
        for (uint32_t i = 0; i < rv->nodes.len; ++i) {
            if (nodes[i].parent_idx == 0 && nodes[i].kind == OPENXML_VALUE_KIND_TEXT) {
                std::string_view key(rv->utf8_pool.ptr + nodes[i].key_offset, nodes[i].key_len);
                if (key == "xml") {
                    xml.assign(rv->utf8_pool.ptr + nodes[i].text_offset, nodes[i].text_len);
                    break;
                }
            }
        }
    }
    openxml_result_release(res);
    return xml;
}

std::string save_zip_bytes(openxml_doc_t* doc) {
    openxml_blob_lease_t* blob{};
    if (openxml_doc_save_zip(doc, &blob, nullptr) != OPENXML_OK || !blob) return {};
    const void* ptr{};
    uint64_t len{};
    std::string out;
    if (openxml_blob_data(blob, &ptr, &len) == OPENXML_OK && ptr && len > 0) {
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
    }
    openxml_blob_release(blob);
    return out;
}

uint64_t doc_revision(openxml_doc_t* doc) {
    uint32_t state{};
    uint64_t rev{};
    openxml_doc_state(doc, &state, &rev);
    return rev;
}

int test_workbook_operations(openxml_env_t* env) {
    const std::string zip = make_workbook_xlsx("Main");
    openxml_doc_t* raw{};
    REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
    openxml::fluent::Document doc(raw, openxml_doc_release);

    // 1. Cannot delete the last remaining sheet.
    {
        const uint64_t rev0 = doc_revision(doc.get());
        openxml_cmd_sheet_delete_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = str("Main");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, &req, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(doc_revision(doc.get()) == rev0);
    }

    // 2. Cannot hide the last visible sheet.
    {
        const uint64_t rev0 = doc_revision(doc.get());
        openxml_cmd_sheet_set_sheet_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.sheet_locator = str("Main");
        req.visibility = str("hidden");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES, &req, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(doc_revision(doc.get()) == rev0);
    }

    // 3. Add sheets at end and at start; reject invalid and duplicate names.
    {
        openxml_cmd_sheet_add_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.name = str("Data");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed >= 1);

        req.present_bits[0] = (1u << 0);
        req.name = str("Cover");
        req.position = str("start");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        // Duplicate (case-insensitive) rejected without mutating revision.
        const uint64_t rev_before = doc_revision(doc.get());
        req.name = str("data");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &req, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        // Invalid characters rejected.
        req.name = str("Bad[Name]");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &req, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_revision(doc.get()) == rev_before);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        const auto pos_cover = wb.find("name=\"Cover\"");
        const auto pos_main = wb.find("name=\"Main\"");
        const auto pos_data = wb.find("name=\"Data\"");
        REQUIRE(pos_cover != std::string::npos && pos_main != std::string::npos && pos_data != std::string::npos);
        REQUIRE(pos_cover < pos_main && pos_main < pos_data);
    }

    // 4. Rename sheet & verify definedNames updated.
    {
        openxml_cmd_sheet_rename_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = str("Main");
        req.new_name = str("Summary");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("name=\"Summary\"") != std::string::npos);
        REQUIRE(wb.find("name=\"Main\"") == std::string::npos);
        REQUIRE(wb.find("Summary") != std::string::npos);
        REQUIRE(wb.find("Main'!") == std::string::npos);
    }

    // 5. Set sheet properties (visibility + tab color RGBA8 0x112233FF -> OOXML FF112233).
    {
        openxml_cmd_sheet_set_sheet_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Data");
        req.visibility = str("hidden");
        req.tab_color_rgba8 = 0x112233FFu;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("state=\"hidden\"") != std::string::npos);
        const std::string s2 = read_part(doc.get(), "xl/worksheets/sheet2.xml");
        REQUIRE(s2.find("tabColor") != std::string::npos && s2.find("FF112233") != std::string::npos);
    }

    // 6. Set workbook view (active sheet + calc_mode + full_calc_on_load).
    {
        openxml_cmd_sheet_set_workbook_view_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.active_sheet_locator = str("Summary");
        req.calc_mode = str("manual");
        req.full_calc_on_load = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("activeTab=\"1\"") != std::string::npos);
        REQUIRE(wb.find("calcMode=\"manual\"") != std::string::npos);
        REQUIRE(wb.find("fullCalcOnLoad=\"1\"") != std::string::npos);
    }

    // 7. Move sheet (Summary from index 1 -> 0) and verify activeTab follows to 0.
    {
        openxml_cmd_sheet_move_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.from_index = 1;
        req.to_index = 0;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("name=\"Summary\"") < wb.find("name=\"Cover\""));
        REQUIRE(wb.find("activeTab=\"0\"") != std::string::npos);

        // Out-of-range move rejected.
        req.from_index = 99;
        req.to_index = 0;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, &req, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 8. Copy sheet (same workbook + cross-workbook from raw ZIP bytes).
    {
        openxml_cmd_sheet_copy_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 4);
        req.source_sheet_locator = str("Summary");
        req.new_name = str("SummaryCopy");
        req.insert_index = 1;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string ext_zip = make_workbook_xlsx("External");
        openxml_cmd_sheet_copy_sheet_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 0) | (1u << 2);
        creq.source_sheet_locator = str("External");
        creq.source_data.ptr = ext_zip.data();
        creq.source_data.len = static_cast<uint32_t>(ext_zip.size());
        creq.source_data.elem_stride = 1;
        creq.new_name = str("Imported");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &creq, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("name=\"SummaryCopy\"") != std::string::npos);
        REQUIRE(wb.find("name=\"Imported\"") != std::string::npos);
    }

    // 9. Delete sheet and verify cleanup.
    {
        openxml_cmd_sheet_delete_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = str("Cover");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("name=\"Cover\"") == std::string::npos);
    }

    return 0;
}

int test_structure_operations(openxml_env_t* env) {
    const std::string zip = make_workbook_xlsx("Grid");
    openxml_doc_t* raw{};
    REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
    openxml::fluent::Document doc(raw, openxml_doc_release);

    // 1. Insert 2 rows at row index 1 (0-based -> before row 2).
    {
        openxml_cmd_sheet_insert_rows_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.copy_format_from = str("above");
        req.index_row0 = 1;
        req.count = 2;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("r=\"A4\"") != std::string::npos);
        REQUIRE(s1.find("ref=\"B4:C4\"") != std::string::npos);
        REQUIRE(s1.find("ref=\"A4\"") != std::string::npos);
    }

    // 2. Delete 1 row at row index 1 (0-based -> row 2), shifting row 4 -> row 3.
    {
        openxml_cmd_sheet_delete_rows_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.index_row0 = 1;
        req.count = 1;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("ref=\"B3:C3\"") != std::string::npos);
    }

    // 3. Insert 1 column at col index 1 (0-based -> before column B), shifting B->C, C->D.
    {
        openxml_cmd_sheet_insert_columns_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.index_col0 = 1;
        req.count = 1;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("ref=\"C3:D3\"") != std::string::npos);
    }

    // 4. Delete 1 column at col index 1 (0-based -> column B), shifting C:D back to B:C.
    {
        openxml_cmd_sheet_delete_columns_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.index_col0 = 1;
        req.count = 1;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("ref=\"B3:C3\"") != std::string::npos);
    }

    // 5. Set row/col state (outline level, hidden, collapsed, summary_below=false).
    {
        openxml_cmd_sheet_set_row_col_state_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6);
        req.sheet_locator = str("Grid");
        req.axis = str("row");
        req.start = 3;
        req.end = 4;
        req.outline_level = 2;
        req.hidden = OPENXML_TRIBOOL_YES;
        req.collapsed = OPENXML_TRIBOOL_YES;
        req.summary_below = OPENXML_TRIBOOL_NO;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, &req, &rc, nullptr) == OPENXML_OK);

        openxml_cmd_sheet_set_row_col_state_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
        creq.sheet_locator = str("Grid");
        creq.axis = str("col");
        creq.start = 2;
        creq.end = 2;
        creq.outline_level = 1;
        creq.hidden = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE, &creq, &rc, nullptr) == OPENXML_OK);
    }

    // 6. Set dimensions (row_heights_emu, column_widths_emu, auto_fit_columns).
    {
        const int64_t row_h[] = {24 * 12700LL, 0, 30 * 12700LL};
        const int64_t col_w[] = {15 * 12700LL, 22 * 12700LL};
        openxml_cmd_sheet_set_dimensions_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.row_heights_emu.ptr = row_h;
        req.row_heights_emu.len = 3;
        req.row_heights_emu.elem_stride = sizeof(int64_t);
        req.column_widths_emu.ptr = col_w;
        req.column_widths_emu.len = 2;
        req.column_widths_emu.elem_stride = sizeof(int64_t);
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS, &req, &rc, nullptr) == OPENXML_OK);
    }

    // 7. Freeze panes (rows=1, columns=2).
    {
        openxml_cmd_sheet_freeze_panes_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Grid");
        req.rows = 1;
        req.columns = 2;
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES, &req, &rc, nullptr) == OPENXML_OK);
    }

    // 8. Inspect layout via C ABI and verify fields, then save/reopen ZIP roundtrip.
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        openxml_cmd_sheet_inspect_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 3);
        req.sheet_locator = str("Grid");
        req.include_print = OPENXML_TRIBOOL_YES;
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, &req, &res, nullptr) == OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(rv && rv->nodes.len > 5);
        std::string_view pool(rv->utf8_pool.ptr, rv->utf8_pool.byte_len);
        REQUIRE(pool.find("Grid") != std::string_view::npos);
        REQUIRE(pool.find("C2") != std::string_view::npos);
        REQUIRE(pool.find("frozen") != std::string_view::npos);
        REQUIRE(pool.find("B3:C3") != std::string_view::npos);
        REQUIRE(pool.find("landscape") != std::string_view::npos);
        openxml_result_release(res);
    }

    // 9. Transaction savepoint rollback + ZIP roundtrip.
    {
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t sp = 0;
        REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);

        openxml_cmd_sheet_add_sheet_t add{};
        add.hdr.struct_size = sizeof(add);
        add.name = str("TempSheet");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &add, &rc, nullptr) == OPENXML_OK);

        REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);
        REQUIRE(read_part(doc.get(), "xl/workbook.xml").find("TempSheet") == std::string::npos);

        const std::string saved = save_zip_bytes(doc.get());
        REQUIRE(!saved.empty());
        openxml_doc_t* reopened_raw{};
        REQUIRE(open_xlsx(env, saved, &reopened_raw) == OPENXML_OK);
        openxml::fluent::Document reopened(reopened_raw, openxml_doc_release);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(reopened.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_sheet_inspect_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Grid");
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT, &req, &res, nullptr) == OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(rv && rv->nodes.len > 5);
        std::string_view pool(rv->utf8_pool.ptr, rv->utf8_pool.byte_len);
        REQUIRE(pool.find("C2") != std::string_view::npos);
        REQUIRE(pool.find("B3:C3") != std::string_view::npos);
        openxml_result_release(res);
    }

    return 0;
}

#ifdef TEST_PROTOCOL
int test_protocol_parity(openxml_env_t* env) {
    using namespace openxml::protocol;
    const Encoding encodings[] = {Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
    for (Encoding enc : encodings) {
        const std::string zip = make_workbook_xlsx("Sheet1");
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);

        auto run_mut = [&](std::string_view op, std::string_view json_body) -> int {
            auto payload = transcode(Encoding::Json, enc, json_body);
            if (!payload) return -1;
            openxml_edit_receipt_t rc{};
            openxml_error_t* err{};
            int st = execute(doc.get(), nullptr, op, enc, *payload, &rc, &err);
            if (err) openxml_error_release(err);
            return st;
        };

        REQUIRE(run_mut("sheet.add_sheet", R"({"name":"Budget","position":"end"})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.rename_sheet", R"({"sheet":"Budget","new_name":"Q1"})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.set_sheet_properties", R"({"sheet":"Q1","visibility":"visible","tab_color":"#224466"})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.set_workbook_view", R"({"active_sheet":"Q1","calc_mode":"auto","full_calc_on_load":true})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.move_sheet", R"({"from_index":1,"to_index":0})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.copy_sheet", R"({"source_sheet":"Sheet1","new_name":"Sheet1Copy"})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.insert_rows", R"({"sheet":"Sheet1","row":2,"count":1})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.delete_rows", R"({"sheet":"Sheet1","row":2,"count":1})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.insert_columns", R"({"sheet":"Sheet1","column":2,"count":1})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.delete_columns", R"({"sheet":"Sheet1","column":2,"count":1})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.set_row_col_state", R"({"sheet":"Sheet1","axis":"row","start":2,"end":2,"outline_level":1,"hidden":false})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.set_dimensions", R"({"sheet":"Sheet1","row_heights":[22],"column_widths":[18],"auto_fit_columns":{"enabled":true,"min_width":10,"max_width":40,"padding":2,"columns":[1]}})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.freeze_panes", R"({"sheet":"Sheet1","rows":1,"columns":1})") == OPENXML_OK);
        REQUIRE(run_mut("sheet.delete_sheet", R"({"sheet":"Sheet1Copy"})") == OPENXML_OK);

        // Query sheet.inspect_layout over the same encoding.
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        auto qpayload = transcode(Encoding::Json, enc, R"({"sheet":"Sheet1","row_range":[1,3],"col_range":[1,3],"include_print":true})");
        REQUIRE(qpayload);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(execute(doc.get(), view, "sheet.inspect_layout", enc, *qpayload, &res, &err) == OPENXML_OK);
        REQUIRE(!err && res);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(rv && rv->nodes.len > 5);
        std::string_view pool(rv->utf8_pool.ptr, rv->utf8_pool.byte_len);
        REQUIRE(pool.find("Sheet1") != std::string_view::npos);
        REQUIRE(pool.find("B2") != std::string_view::npos);
        openxml_result_release(res);
    }
    return 0;
}
#endif

int test_rename_local_sheet_ids_shift_and_copy(openxml_env_t* env) {
    // 1. rename_sheet: preserve plain text & string literals, update formulas on sheets WITHOUT hyperlinks
    //    and hyperlink location attributes ONLY.
    {
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet3.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Old" sheetId="1" r:id="rId1"/><sheet name="Summary" sheetId="2" r:id="rId2"/><sheet name="Calc" sheetId="3" r:id="rId3"/></sheets>)"
            R"(</workbook>)";
        std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>)"
            R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet3.xml"/>)"
            R"(<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        std::string s1 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1"><v>5</v></c><c r="A2"><v>7</v></c></row></sheetData></worksheet>)";
        std::string s2 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheetData>)"
            R"(<row r="1"><c r="A1" t="inlineStr"><is><t>Old!A1</t></is></c><c r="B1"><f>&quot;Old!A1&quot;&amp;Old!A1</f></c></row>)"
            R"(</sheetData>)"
            R"(<hyperlinks><hyperlink ref="C1" location="Old!B2" display="Old!A1"/></hyperlinks></worksheet>)";
        std::string s3 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><f>SUM('Old'!A1:A2)</f></c></row></sheetData></worksheet>)";
        std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellXfs></styleSheet>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/styles.xml", styles},
            {"xl/worksheets/sheet1.xml", s1}, {"xl/worksheets/sheet2.xml", s2},
            {"xl/worksheets/sheet3.xml", s3}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);

        openxml_cmd_sheet_rename_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = str("Old");
        req.new_name = str("New Sheet");
        openxml_edit_receipt_t rc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s2_after = read_part(doc.get(), "xl/worksheets/sheet2.xml");
        REQUIRE(s2_after.find("<t>Old!A1</t>") != std::string::npos);
        REQUIRE(s2_after.find("display=\"Old!A1\"") != std::string::npos);
        REQUIRE(s2_after.find("location=\"'New Sheet'!B2\"") != std::string::npos);
        REQUIRE(s2_after.find("\"Old!A1\"&amp;'New Sheet'!A1") != std::string::npos);

        const std::string s3_after = read_part(doc.get(), "xl/worksheets/sheet3.xml");
        REQUIRE(s3_after.find("SUM('New Sheet'!A1:A2)") != std::string::npos);
    }

    // 2. localSheetId remapping across move_sheet, add_sheet(start), delete_sheet.
    {
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet3.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(</Types>)";
        std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/><sheet name="West" sheetId="2" r:id="rId2"/><sheet name="East" sheetId="3" r:id="rId3"/></sheets>)"
            R"(<definedNames>)"
            R"(<definedName name="_xlnm.Print_Area" localSheetId="1">West!$A$1:$B$5</definedName>)"
            R"(<definedName name="_xlnm.Print_Titles" localSheetId="2">East!$1:$1</definedName>)"
            R"(<definedName name="GlobalName">Sheet1!$A$1</definedName>)"
            R"(</definedNames></workbook>)";
        std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>)"
            R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet3.xml"/>)"
            R"(</Relationships>)";
        std::string empty_ws =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels},
            {"xl/worksheets/sheet1.xml", empty_ws}, {"xl/worksheets/sheet2.xml", empty_ws},
            {"xl/worksheets/sheet3.xml", empty_ws}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        // Move East (2 -> 0): order becomes [East(0), Sheet1(1), West(2)].
        openxml_cmd_sheet_move_sheet_t mv{};
        mv.hdr.struct_size = sizeof(mv);
        mv.present_bits[0] = (1u << 0) | (1u << 1);
        mv.from_index = 2;
        mv.to_index = 0;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET, &mv, &rc, nullptr) == OPENXML_OK);
        std::string wb_cur = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb_cur.find("name=\"_xlnm.Print_Area\" localSheetId=\"2\"") != std::string::npos);
        REQUIRE(wb_cur.find("name=\"_xlnm.Print_Titles\" localSheetId=\"0\"") != std::string::npos);
        REQUIRE(wb_cur.find("name=\"GlobalName\">Sheet1!$A$1") != std::string::npos);

        // Insert Cover at start -> [Cover(0), East(1), Sheet1(2), West(3)].
        openxml_cmd_sheet_add_sheet_t add{};
        add.hdr.struct_size = sizeof(add);
        add.present_bits[0] = (1u << 0);
        add.name = str("Cover");
        add.position = str("start");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &add, &rc, nullptr) == OPENXML_OK);
        wb_cur = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb_cur.find("name=\"_xlnm.Print_Area\" localSheetId=\"3\"") != std::string::npos);
        REQUIRE(wb_cur.find("name=\"_xlnm.Print_Titles\" localSheetId=\"1\"") != std::string::npos);

        // Delete West -> removes West's Print_Area, keeps East's Print_Titles and GlobalName.
        openxml_cmd_sheet_delete_sheet_t del{};
        del.hdr.struct_size = sizeof(del);
        del.sheet_locator = str("West");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, &del, &rc, nullptr) == OPENXML_OK);
        wb_cur = read_part(doc.get(), "xl/workbook.xml");
        REQUIRE(wb_cur.find("Print_Area") == std::string::npos);
        REQUIRE(wb_cur.find("name=\"_xlnm.Print_Titles\" localSheetId=\"1\"") != std::string::npos);
        REQUIRE(wb_cur.find("name=\"GlobalName\">Sheet1!$A$1") != std::string::npos);
    }

    // 3. Row/column insert & delete shifts formula refs (including '$', cross-sheet, #REF!).
    {
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Grid" sheetId="1" r:id="rId1"/><sheet name="Summary" sheetId="2" r:id="rId2"/></sheets></workbook>)";
        std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>)"
            R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        std::string s1 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><v>5</v></c><c r="B1"><f>A1+$A$1</f><v>10</v></c></row></sheetData></worksheet>)";
        std::string s2 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><f>Grid!A1</f><v>5</v></c></row></sheetData></worksheet>)";
        std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellXfs></styleSheet>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/styles.xml", styles},
            {"xl/worksheets/sheet1.xml", s1}, {"xl/worksheets/sheet2.xml", s2}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        openxml_cmd_sheet_insert_rows_t ins{};
        ins.hdr.struct_size = sizeof(ins);
        ins.present_bits[0] = (1u << 0) | (1u << 2);
        ins.sheet_locator = str("Grid");
        ins.index_row0 = 0;
        ins.count = 1;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS, &ins, &rc, nullptr) == OPENXML_OK);

        REQUIRE(read_part(doc.get(), "xl/worksheets/sheet1.xml").find("<f>A2+$A$2</f>") != std::string::npos);
        REQUIRE(read_part(doc.get(), "xl/worksheets/sheet2.xml").find("<f>Grid!A2</f>") != std::string::npos);

        // Delete row 2 (index 1) -> Summary!A1 referencing deleted Grid!A2 becomes #REF!.
        openxml_cmd_sheet_delete_rows_t del{};
        del.hdr.struct_size = sizeof(del);
        del.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        del.sheet_locator = str("Grid");
        del.index_row0 = 1;
        del.count = 1;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS, &del, &rc, nullptr) == OPENXML_OK);
        REQUIRE(read_part(doc.get(), "xl/worksheets/sheet2.xml").find("<f>Grid!#REF!</f>") != std::string::npos);
    }

    // 4. Cross-workbook copy_sheet preserves external rels, merges styles (currency != date),
    //    and rejects unsupported internal rels before mutation.
    {
        std::string ct_dst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        std::string wb_dst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Dst" sheetId="1" r:id="rId1"/></sheets></workbook>)";
        std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        std::string styles_dst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<numFmts count="1"><numFmt numFmtId="164" formatCode="yyyy-mm-dd"/></numFmts>)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/>)"
            R"(<xf numFmtId="164" fontId="0" fillId="0" borderId="0" applyNumberFormat="1"/></cellXfs></styleSheet>)";
        std::string s1_dst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1" s="1"><v>45200</v></c></row></sheetData></worksheet>)";
        const std::string dst_zip = build_zip({
            {"[Content_Types].xml", ct_dst}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb_dst},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/styles.xml", styles_dst},
            {"xl/worksheets/sheet1.xml", s1_dst}
        });

        std::string styles_src =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<numFmts count="1"><numFmt numFmtId="164" formatCode="$#,##0.00"/></numFmts>)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/>)"
            R"(<xf numFmtId="164" fontId="0" fillId="0" borderId="0" applyNumberFormat="1"/></cellXfs></styleSheet>)";
        std::string s1_src =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheetData><row r="1"><c r="A1" s="1"><v>45200</v></c></row></sheetData>)"
            R"(<hyperlinks><hyperlink ref="A1" r:id="rId1"/></hyperlinks></worksheet>)";
        std::string s1_src_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="https://example.org/copied" TargetMode="External"/>)"
            R"(</Relationships>)";
        const std::string src_zip = build_zip({
            {"[Content_Types].xml", ct_dst}, {"_rels/.rels", rels},
            {"xl/workbook.xml", wb_dst}, {"xl/_rels/workbook.xml.rels", wb_rels},
            {"xl/styles.xml", styles_src}, {"xl/worksheets/sheet1.xml", s1_src},
            {"xl/worksheets/_rels/sheet1.xml.rels", s1_src_rels}
        });

        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, dst_zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        openxml_cmd_sheet_copy_sheet_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 0) | (1u << 2);
        creq.source_sheet_locator = str("Dst");
        creq.source_data.ptr = src_zip.data();
        creq.source_data.len = static_cast<uint32_t>(src_zip.size());
        creq.source_data.elem_stride = 1;
        creq.new_name = str("ImportedMoney");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &creq, &rc, nullptr) == OPENXML_OK);

        const std::string saved = save_zip_bytes(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);

        // External hyperlink rel survived cross-workbook copy.
        const std::string imp_rels = read_part(re.get(), "xl/worksheets/_rels/sheet2.xml.rels");
        REQUIRE(imp_rels.find("https://example.org/copied") != std::string::npos);

        // Style index remapped to currency xf (s="2"), NOT destination's date xf (s="1").
        const std::string imp_ws = read_part(re.get(), "xl/worksheets/sheet2.xml");
        REQUIRE(imp_ws.find("s=\"2\"") != std::string::npos);
        const std::string merged_styles = read_part(re.get(), "xl/styles.xml");
        REQUIRE(merged_styles.find("yyyy-mm-dd") != std::string::npos);
        REQUIRE(merged_styles.find("$#,##0.00") != std::string::npos);

        // Unsupported internal relationship (pivotTable) rejected before mutation.
        std::string bad_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotTable" Target="../pivotTables/pivotTable1.xml"/>)"
            R"(</Relationships>)";
        const std::string bad_src = build_zip({
            {"[Content_Types].xml", ct_dst}, {"_rels/.rels", rels},
            {"xl/workbook.xml", wb_dst}, {"xl/_rels/workbook.xml.rels", wb_rels},
            {"xl/styles.xml", styles_src}, {"xl/worksheets/sheet1.xml", s1_src},
            {"xl/worksheets/_rels/sheet1.xml.rels", bad_rels}
        });
        const uint64_t rev_before = doc_revision(re.get());
        creq.source_data.ptr = bad_src.data();
        creq.source_data.len = static_cast<uint32_t>(bad_src.size());
        creq.new_name = str("ShouldFail");
        REQUIRE(openxml_cmd_exec(re.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &creq, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(doc_revision(re.get()) == rev_before);
        REQUIRE(read_part(re.get(), "xl/workbook.xml").find("ShouldFail") == std::string::npos);

        // Cross-workbook copy with drawing + PNG image migrates drawing, rels, media, and content types.
        std::string draw_src_ws =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData>)"
            R"(<drawing r:id="rId1"/></worksheet>)";
        std::string draw_src_ws_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing" Target="../drawings/drawing1.xml"/>)"
            R"(</Relationships>)";
        std::string draw_xml =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<xdr:wsDr xmlns:xdr="http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"/>)";
        std::string draw_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="../media/image1.png"/>)"
            R"(</Relationships>)";
        const std::string png_bytes("\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR", 16);
        std::string ct_src_draw =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Default Extension="png" ContentType="image/png"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(<Override PartName="/xl/drawings/drawing1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawing+xml"/>)"
            R"(</Types>)";
        const std::string draw_src = build_zip({
            {"[Content_Types].xml", ct_src_draw}, {"_rels/.rels", rels},
            {"xl/workbook.xml", wb_dst}, {"xl/_rels/workbook.xml.rels", wb_rels},
            {"xl/styles.xml", styles_src}, {"xl/worksheets/sheet1.xml", draw_src_ws},
            {"xl/worksheets/_rels/sheet1.xml.rels", draw_src_ws_rels},
            {"xl/drawings/drawing1.xml", draw_xml},
            {"xl/drawings/_rels/drawing1.xml.rels", draw_rels},
            {"xl/media/image1.png", png_bytes}
        });
        creq.source_data.ptr = draw_src.data();
        creq.source_data.len = static_cast<uint32_t>(draw_src.size());
        creq.new_name = str("WithDrawing");
        REQUIRE(openxml_cmd_exec(re.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &creq, &rc, nullptr) == OPENXML_OK);
        REQUIRE(read_part(re.get(), "xl/worksheets/_rels/sheet3.xml.rels").find("../drawings/drawing1.xml") != std::string::npos);
        REQUIRE(read_part(re.get(), "xl/drawings/_rels/drawing1.xml.rels").find("../media/image1.png") != std::string::npos);
        REQUIRE(read_part(re.get(), "[Content_Types].xml").find("Extension=\"png\"") != std::string::npos);

        // FlightRecorder pins source_path bytes so replay succeeds even after source file deletion.
        const auto tmp_src = std::filesystem::temp_directory_path() / "ox_copy_sheet_replay_src.xlsx";
        {
            std::ofstream ofs(tmp_src, std::ios::binary | std::ios::trunc);
            ofs.write(src_zip.data(), static_cast<std::streamsize>(src_zip.size()));
        }
        const std::string tmp_src_str = tmp_src.string();
        REQUIRE(openxml_env_record(env, 1) == OPENXML_OK);
        openxml_doc_t* rec_raw{};
        REQUIRE(open_xlsx(env, dst_zip, &rec_raw) == OPENXML_OK);
        openxml::fluent::Document rec_doc(rec_raw, openxml_doc_release);
        openxml_cmd_sheet_copy_sheet_t preq{};
        preq.hdr.struct_size = sizeof(preq);
        preq.present_bits[0] = (1u << 0) | (1u << 3);
        preq.source_sheet_locator = str("Dst");
        preq.source_path = str(tmp_src_str);
        preq.new_name = str("PinnedReplay");
        REQUIRE(openxml_cmd_exec(rec_doc.get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET, &preq, &rc, nullptr) == OPENXML_OK);
        REQUIRE(openxml_env_record(env, 0) == OPENXML_OK);
        std::error_code rm_ec;
        std::filesystem::remove(tmp_src, rm_ec);

        openxml_doc_t* replayed_raw{};
        REQUIRE(openxml_doc_replay(rec_doc.get(), &replayed_raw) == OPENXML_OK);
        openxml::fluent::Document replayed(replayed_raw, openxml_doc_release);
        REQUIRE(read_part(replayed.get(), "xl/worksheets/_rels/sheet2.xml.rels").find("https://example.org/copied") != std::string::npos);
        REQUIRE(read_part(replayed.get(), "xl/worksheets/sheet2.xml").find("s=\"2\"") != std::string::npos);
    }
    return 0;
}

} // namespace

int test_sheet_workbook_structure() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_workbook_operations(env->get()));
    REQUIRE(!test_structure_operations(env->get()));
    REQUIRE(!test_rename_local_sheet_ids_shift_and_copy(env->get()));
#ifdef TEST_PROTOCOL
    REQUIRE(!test_protocol_parity(env->get()));
#endif
    return 0;
}

#endif
