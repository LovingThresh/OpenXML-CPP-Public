/**
 * @file SheetFormulaSupport.cpp
 * @brief Build XLSX fixtures and inspect worksheet XML and formula results through the ABI.
 */

#if OPENXML_ENABLE_SHEET

#include "SheetFormulaSupport.hpp"

namespace sheet_formula_tests {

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

std::string make_formula_workbook_xlsx(std::string_view extra_rows, bool with_dependencies) {
    std::string sheet1_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<dimension ref=\"A1:D6\"/>"
        "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
        "<sheetData>"
        "<row r=\"1\"><c r=\"A1\"><v>10</v></c><c r=\"B1\"><v>5</v></c></row>"
        "<row r=\"2\"><c r=\"A2\"><v>20</v></c><c r=\"B2\"><v>2</v></c><c r=\"H2\" t=\"inlineStr\"><is><t>BLOCKER</t></is></c></row>"
        "<row r=\"3\"><c r=\"A3\"><v>30</v></c><c r=\"B3\"><v>3</v></c></row>"
        "<row r=\"4\"><c r=\"A4\"><v>40</v></c><c r=\"B4\"><v>4</v></c></row>"
        "<row r=\"5\"><c r=\"A5\"><v>50</v></c><c r=\"B5\"><v>5</v></c></row>"
        "<row r=\"6\"><c r=\"A6\"><v>60</v></c><c r=\"B6\"><v>6</v></c></row>"
        "</sheetData>"
        "</worksheet>";

    if (!extra_rows.empty()) sheet1_xml.insert(sheet1_xml.find("</sheetData>"), extra_rows);
    std::string sheet2_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<dimension ref=\"A1:B2\"/>"
        "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
        "<sheetData>"
        "<row r=\"1\"><c r=\"A1\"><v>100</v></c><c r=\"B1\"><v>200</v></c></row>"
        "</sheetData>"
        "</worksheet>";

    std::string wb_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<bookViews><workbookView activeTab=\"0\"/></bookViews>"
        "<sheets>"
        "<sheet name=\"Main\" sheetId=\"1\" r:id=\"rId1\"/>"
        "<sheet name=\"Rates\" sheetId=\"2\" r:id=\"rId2\"/>"
        "</sheets>"
        "<calcPr calcId=\"191029\" calcMode=\"auto\"/>"
        "</workbook>";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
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
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml", sheet1_xml},
        {"xl/worksheets/sheet2.xml", sheet2_xml},
    };
    if (with_dependencies) {
        for (auto& e : entries) {
            if (e.name == "xl/worksheets/sheet2.xml") {
                e.data.insert(e.data.find("</sheetData>"),
                    R"(<row r="2"><c r="A2"><f>Main!A1+1</f><v>11</v></c>)"
                    R"(<c r="B2"><f>SUM(A2:A3)</f><v>11</v></c>)"
                    R"(<c r="C2"><f>Main!B1+2</f><v>7</v></c></row>)");
            } else if (e.name == "[Content_Types].xml") {
                e.data.insert(e.data.find("</Types>"),
                    R"(<Override PartName="/xl/calcChain.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.calcChain+xml"/>)");
            } else if (e.name == "xl/_rels/workbook.xml.rels") {
                e.data.insert(e.data.find("</Relationships>"),
                    R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/calcChain" Target="calcChain.xml"/>)");
            }
        }
        entries.push_back({"xl/calcChain.xml",
            R"(<calcChain xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><c r="A2" i="2"/><c r="B2"/></calcChain>)"});
    }
    return build_zip(entries);
}

int open_zip_doc(openxml_env_t* env, const std::string& zip, DocGuard& out) {
    openxml_doc_t* doc{};
    const int rc = openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc);
    if (rc != OPENXML_OK) return rc;
    out.doc = doc;
    return OPENXML_OK;
}

std::string read_part_xml(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return {};
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_cmd_package_read_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri = str(uri);
    openxml_result_t* res{};
    if (openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr) != OPENXML_OK) return {};
    const auto* vt = openxml_result_as_value(res);
    std::string out;
    if (vt && vt->nodes.ptr && vt->utf8_pool.ptr) {
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        std::string_view pool(vt->utf8_pool.ptr, vt->utf8_pool.byte_len);
        for (uint32_t i = 0; i < vt->nodes.len; ++i) {
            std::string_view key = nodes[i].key_len ? pool.substr(nodes[i].key_offset, nodes[i].key_len) : std::string_view{};
            if (key == "xml" && nodes[i].kind == OPENXML_VALUE_KIND_TEXT) {
                out.assign(pool.substr(nodes[i].text_offset, nodes[i].text_len));
                break;
            }
        }
    }
    openxml_result_release(res);
    return out;
}

int inspect_formula_cmd(openxml_doc_t* doc, std::string_view sheet, std::string_view cell,
                        uint8_t action, std::string_view override_formula, InspectSnapshot& out) {
    out = {};
    openxml_view_t* view{};
    SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc, &view) == OPENXML_OK);
    openxml::fluent::View pin(view, openxml_view_release);

    openxml_cmd_sheet_inspect_formula_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = (1u << 0) | (1u << 2);
    req.sheet_locator = str(sheet);
    req.cell = str(cell);
    req.action = action;
    if (!override_formula.empty()) {
        req.present_bits[0] |= (1u << 1);
        req.formula = str(override_formula);
    }

    openxml_result_t* res{};
    const int rc = openxml_view_exec(view, OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA, &req, &res, nullptr);
    if (rc != OPENXML_OK) return rc;
    const auto* vt = openxml_result_as_value(res);
    SHEET_FORMULA_REQUIRE(vt && vt->nodes.ptr && vt->nodes.len > 0);
    const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
    std::string_view pool(vt->utf8_pool.ptr ? vt->utf8_pool.ptr : "", vt->utf8_pool.byte_len);

    uint32_t list_idx = UINT32_MAX;
    for (uint32_t i = 1; i < vt->nodes.len; ++i) {
        const auto& n = nodes[i];
        if (n.parent_idx == 0) {
            std::string_view k = n.key_len ? pool.substr(n.key_offset, n.key_len) : std::string_view{};
            auto sval = [&]() { return std::string(pool.substr(n.text_offset, n.text_len)); };
            if (k == "sheet" && n.kind == OPENXML_VALUE_KIND_TEXT) out.sheet = sval();
            else if (k == "cell" && n.kind == OPENXML_VALUE_KIND_TEXT) out.cell = sval();
            else if (k == "action" && n.kind == OPENXML_VALUE_KIND_TEXT) out.action = sval();
            else if (k == "formula" && n.kind == OPENXML_VALUE_KIND_TEXT) out.formula = sval();
            else if (k == "converted" && n.kind == OPENXML_VALUE_KIND_TEXT) out.converted = sval();
            else if (k == "anchor" && n.kind == OPENXML_VALUE_KIND_TEXT) out.anchor = sval();
            else if (k == "spill_range" && n.kind == OPENXML_VALUE_KIND_TEXT) out.spill_range = sval();
            else if (k == "is_dynamic_array" && n.kind == OPENXML_VALUE_KIND_BOOL) out.is_dynamic_array = (n.integer_value != 0);
            else if (k == "has_metadata_part" && n.kind == OPENXML_VALUE_KIND_BOOL) out.has_metadata_part = (n.integer_value != 0);
            else if (k == "blocked" && n.kind == OPENXML_VALUE_KIND_BOOL) out.blocked = (n.integer_value != 0);
            else if ((k == "precedents" || k == "dependents") && n.kind == OPENXML_VALUE_KIND_ARRAY) list_idx = i;
        } else if (n.parent_idx == list_idx && n.kind == OPENXML_VALUE_KIND_TEXT) {
            out.refs.emplace_back(pool.substr(n.text_offset, n.text_len));
        }
    }
    openxml_result_release(res);
    return OPENXML_OK;
}

} // namespace sheet_formula_tests

#endif // OPENXML_ENABLE_SHEET
