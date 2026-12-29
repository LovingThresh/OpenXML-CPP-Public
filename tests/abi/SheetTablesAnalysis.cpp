/**
 * @file SheetTablesAnalysis.cpp
 * @brief Regression tests for spreadsheet ListObject tables, autofilter, sorting, data validation, conditional formatting, and object inspection.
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
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_tables_analysis:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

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

std::string make_analysis_workbook_xlsx() {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
        R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
        R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
        R"(</Relationships>)";
    const std::string wb =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<sheets><sheet name="Data" sheetId="1" r:id="rId1"/></sheets></workbook>)";
    const std::string wb_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
        R"(</Relationships>)";
    const std::string styles =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
        R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
        R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
        R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
        R"(<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>)"
        R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>)"
        R"(</styleSheet>)";
    // Row 1: Headers (Dept, Score, Tag, KeepOutside)
    // Row 2: Beta, 20, R2, OUT2
    // Row 3: Alpha, 10, R3, OUT3
    // Row 4: (blank Dept), 99, R4, OUT4
    // Row 5: Alpha, 30, R5, OUT5
    // Row 6: Alpha, 30, R6, OUT6 (duplicate key with Row 5 -> stable sort keeps R5 before R6)
    const std::string sheet1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
        R"(<dimension ref="A1:D6"/>)"
        R"(<sheetData>)"
        R"(<row r="1"><c r="A1" t="inlineStr"><is><t>Dept</t></is></c><c r="B1" t="inlineStr"><is><t>Score</t></is></c><c r="C1" t="inlineStr"><is><t>Tag</t></is></c><c r="D1" t="inlineStr"><is><t>KeepOutside</t></is></c></row>)"
        R"(<row r="2"><c r="A2" t="inlineStr"><is><t>Beta</t></is></c><c r="B2"><v>20</v></c><c r="C2" t="inlineStr"><is><t>R2</t></is></c><c r="D2" t="inlineStr"><is><t>OUT2</t></is></c></row>)"
        R"(<row r="3"><c r="A3" t="inlineStr"><is><t>Alpha</t></is></c><c r="B3"><v>10</v></c><c r="C3" t="inlineStr"><is><t>R3</t></is></c><c r="D3" t="inlineStr"><is><t>OUT3</t></is></c></row>)"
        R"(<row r="4"><c r="B4"><v>99</v></c><c r="C4" t="inlineStr"><is><t>R4</t></is></c><c r="D4" t="inlineStr"><is><t>OUT4</t></is></c></row>)"
        R"(<row r="5"><c r="A5" t="inlineStr"><is><t>Alpha</t></is></c><c r="B5"><v>30</v></c><c r="C5" t="inlineStr"><is><t>R5</t></is></c><c r="D5" t="inlineStr"><is><t>OUT5</t></is></c></row>)"
        R"(<row r="6"><c r="A6" t="inlineStr"><is><t>Alpha</t></is></c><c r="B6"><v>30</v></c><c r="C6" t="inlineStr"><is><t>R6</t></is></c><c r="D6" t="inlineStr"><is><t>OUT6</t></is></c></row>)"
        R"(</sheetData>)"
        R"(</worksheet>)";
    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"xl/workbook.xml", wb},
        {"xl/_rels/workbook.xml.rels", wb_rels},
        {"xl/styles.xml", styles},
        {"xl/worksheets/sheet1.xml", sheet1},
    });
}

struct DocGuard {
    openxml_doc_t* ptr{};
    ~DocGuard() { if (ptr) openxml_doc_release(ptr); }
    openxml_doc_t* get() const { return ptr; }
};

int open_zip_doc(openxml_env_t* env, const std::string& zip, DocGuard& out) {
    return openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &out.ptr);
}

struct VtBuilder {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t add(uint32_t parent, uint32_t kind, std::string_view key = {}) {
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        openxml_value_node_t n{};
        n.kind = kind;
        n.parent_idx = parent;
        n.key_offset = static_cast<uint32_t>(pool.size());
        n.key_len = static_cast<uint32_t>(key.size());
        pool.append(key);
        nodes.push_back(n);
        return idx;
    }
    void add_text(uint32_t parent, std::string_view key, std::string_view val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_TEXT, key);
        nodes[idx].text_offset = static_cast<uint32_t>(pool.size());
        nodes[idx].text_len = static_cast<uint32_t>(val.size());
        pool.append(val);
    }
    void add_num(uint32_t parent, std::string_view key, double val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_NUMBER, key);
        nodes[idx].number_value = val;
    }
    void add_bool(uint32_t parent, std::string_view key, bool val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_BOOL, key);
        nodes[idx].integer_value = val ? 1 : 0;
    }
    const openxml_value_tree_t* finish() {
        tree = {};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool = str(pool);
        return &tree;
    }
};

std::string_view vt_node_key(const openxml_result_view_t* v, const openxml_value_node_t& n) {
    if (!n.key_len) return {};
    return std::string_view(v->utf8_pool.ptr + n.key_offset, n.key_len);
}

std::string_view vt_node_text(const openxml_result_view_t* v, const openxml_value_node_t& n) {
    if (!n.text_len) return {};
    return std::string_view(v->utf8_pool.ptr + n.text_offset, n.text_len);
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
    std::string xml;
    const auto* vt = openxml_result_as_value(res);
    if (vt) {
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        for (uint32_t i = 0; i < vt->nodes.len; ++i) {
            if (nodes[i].parent_idx == 0 && vt_node_key(vt, nodes[i]) == "xml") {
                xml.assign(vt_node_text(vt, nodes[i]));
                break;
            }
        }
    }
    openxml_result_release(res);
    return xml;
}

std::vector<std::vector<std::string>> read_range_strings(openxml_doc_t* doc, std::string_view sheet, std::string_view range) {
    std::vector<std::vector<std::string>> out;
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return out;
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_cmd_sheet_read_range_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 1u << 0;
    req.sheet_locator = str(sheet);
    req.range = str(range);
    openxml_result_t* res{};
    if (openxml_view_exec(view, OPENXML_OP_SHEET_CELLS_READ_RANGE, &req, &res, nullptr) != OPENXML_OK) return out;
    const auto* vt = openxml_result_as_value(res);
    if (vt) {
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        uint32_t rows_idx = UINT32_MAX;
        for (uint32_t i = 1; i < vt->nodes.len; ++i) {
            if (nodes[i].parent_idx == 0 && vt_node_key(vt, nodes[i]) == "rows") {
                rows_idx = i;
                break;
            }
        }
        if (rows_idx != UINT32_MAX) {
            for (uint32_t i = rows_idx + 1; i < vt->nodes.len; ++i) {
                if (nodes[i].parent_idx != rows_idx) continue;
                std::vector<std::string> row;
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) {
                    if (nodes[j].parent_idx != i) continue;
                    if (nodes[j].kind == OPENXML_VALUE_KIND_NIL) row.emplace_back();
                    else if (nodes[j].kind == OPENXML_VALUE_KIND_TEXT) row.emplace_back(vt_node_text(vt, nodes[j]));
                    else if (nodes[j].kind == OPENXML_VALUE_KIND_NUMBER) {
                        char buf[64];
                        std::snprintf(buf, sizeof(buf), "%.15g", nodes[j].number_value);
                        row.emplace_back(buf);
                    } else if (nodes[j].kind == OPENXML_VALUE_KIND_BOOL) {
                        row.emplace_back(nodes[j].integer_value ? "TRUE" : "FALSE");
                    } else row.emplace_back();
                }
                out.push_back(std::move(row));
            }
        }
    }
    openxml_result_release(res);
    return out;
}

int test_tables_lifecycle_and_binding(openxml_env_t* env) {
    DocGuard doc;
    REQUIRE(open_zip_doc(env, make_analysis_workbook_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. add_table with style + totals_row
    {
        VtBuilder tot;
        const uint32_t root = tot.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        tot.add_text(root, "Score", "sum");

        openxml_cmd_sheet_add_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
        req.sheet_locator = str("Data");
        req.range = str("A1:C4");
        req.name = str("SalesTable");
        req.style = str("TableStyleMedium9");
        req.totals_row = tot.finish();
        req.has_header = OPENXML_TRIBOOL_YES;
        req.show_row_stripes = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_ADD_TABLE, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed >= 1);

        const std::string tbl = read_part_xml(doc.get(), "xl/tables/table1.xml");
        REQUIRE(tbl.find("name=\"SalesTable\"") != std::string::npos);
        REQUIRE(tbl.find("ref=\"A1:C4\"") != std::string::npos);
        REQUIRE(tbl.find("TableStyleMedium9") != std::string::npos);
        REQUIRE(tbl.find("totalsRowFunction=\"sum\"") != std::string::npos);
        const std::string rels = read_part_xml(doc.get(), "xl/worksheets/_rels/sheet1.xml.rels");
        REQUIRE(rels.find("../tables/table1.xml") != std::string::npos);
        const std::string ct = read_part_xml(doc.get(), "[Content_Types].xml");
        REQUIRE(ct.find("/xl/tables/table1.xml") != std::string::npos);
    }

    // 2. rename_table
    {
        openxml_cmd_sheet_rename_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.sheet_locator = str("Data");
        req.name = str("SalesTable");
        req.new_name = str("RevenueTbl");
        req.new_display_name = str("RevenueTblDisplay");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RENAME_TABLE, &req, &rc, nullptr) == OPENXML_OK);
        const std::string tbl = read_part_xml(doc.get(), "xl/tables/table1.xml");
        REQUIRE(tbl.find("name=\"RevenueTbl\"") != std::string::npos);
        REQUIRE(tbl.find("displayName=\"RevenueTblDisplay\"") != std::string::npos);

        // Old name is now stale
        req.name = str("SalesTable");
        req.new_name = str("OtherTbl");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RENAME_TABLE, &req, &rc, nullptr) == OPENXML_ERR_STALE_LOCATOR);
    }

    // 3. resize_table
    {
        openxml_cmd_sheet_resize_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        req.name = str("RevenueTbl");
        req.range = str("A1:D5");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, &req, &rc, nullptr) == OPENXML_OK);
        const std::string tbl = read_part_xml(doc.get(), "xl/tables/table1.xml");
        REQUIRE(tbl.find("ref=\"A1:D5\"") != std::string::npos);
    }

    // 4. bind_table_data with auto_resize = true (2 columns x 2 data rows -> resizes table to A1:B3)
    {
        openxml_str_t hdrs[2] = {str("Item"), str("Qty")};
        VtBuilder rows;
        const uint32_t root = rows.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t r0 = rows.add(root, OPENXML_VALUE_KIND_ARRAY);
        rows.add_text(r0, {}, "Widget");
        rows.add_num(r0, {}, 12.0);
        const uint32_t r1 = rows.add(root, OPENXML_VALUE_KIND_ARRAY);
        rows.add_text(r1, {}, "Gadget");
        rows.add_num(r1, {}, 25.0);

        openxml_cmd_sheet_bind_table_data_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Data");
        req.name = str("RevenueTbl");
        req.headers.ptr = hdrs;
        req.headers.len = 2;
        req.headers.elem_stride = sizeof(openxml_str_t);
        req.rows = rows.finish();
        req.auto_resize = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed >= 2);
    }

    // 5. read_table_data
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_sheet_read_table_data_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        req.name = str("RevenueTbl");
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA, &req, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt != nullptr);
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        std::string found_name, found_range;
        std::vector<std::string> found_headers;
        uint32_t data_row_count = 0;
        for (uint32_t i = 1; i < vt->nodes.len; ++i) {
            if (nodes[i].parent_idx != 0) continue;
            const auto k = vt_node_key(vt, nodes[i]);
            if (k == "name") found_name.assign(vt_node_text(vt, nodes[i]));
            else if (k == "range") found_range.assign(vt_node_text(vt, nodes[i]));
            else if (k == "headers") {
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) {
                    if (nodes[j].parent_idx == i) found_headers.emplace_back(vt_node_text(vt, nodes[j]));
                }
            } else if (k == "rows") {
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) {
                    if (nodes[j].parent_idx == i) ++data_row_count;
                }
            }
        }
        openxml_result_release(res);
        REQUIRE(found_name == "RevenueTbl");
        REQUIRE(found_headers.size() == 2);
        REQUIRE(found_headers[0] == "Item");
        REQUIRE(found_headers[1] == "Qty");
        REQUIRE(data_row_count >= 2);
    }

    return 0;
}

int test_analysis_sort_autofilter_validation_cf_inspect(openxml_env_t* env) {
    DocGuard doc;
    REQUIRE(open_zip_doc(env, make_analysis_workbook_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. sort_range on A2:C6 by Dept ASC, Score DESC
    // Expected order:
    //   Row 2: Alpha, 30, R5  (duplicate key -> R5 stays before R6)
    //   Row 3: Alpha, 30, R6
    //   Row 4: Alpha, 10, R3
    //   Row 5: Beta,  20, R2
    //   Row 6: (blank), 99, R4 (blank Dept sorts last!)
    // Column D (OUT2..OUT6) must remain completely untouched!
    {
        VtBuilder keys;
        const uint32_t root = keys.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t k0 = keys.add(root, OPENXML_VALUE_KIND_OBJECT);
        keys.add_text(k0, "column", "Dept");
        keys.add_bool(k0, "descending", false);
        const uint32_t k1 = keys.add(root, OPENXML_VALUE_KIND_OBJECT);
        keys.add_text(k1, "column", "B");
        keys.add_bool(k1, "descending", true);

        openxml_cmd_sheet_sort_range_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        req.range = str("A2:C6");
        req.keys = keys.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 5);

        const auto grid = read_range_strings(doc.get(), "Data", "A2:D6");
        REQUIRE(grid.size() == 5);
        REQUIRE(grid[0][0] == "Alpha" && grid[0][1] == "30" && grid[0][2] == "R5" && grid[0][3] == "OUT2");
        REQUIRE(grid[1][0] == "Alpha" && grid[1][1] == "30" && grid[1][2] == "R6" && grid[1][3] == "OUT3");
        REQUIRE(grid[2][0] == "Alpha" && grid[2][1] == "10" && grid[2][2] == "R3" && grid[2][3] == "OUT4");
        REQUIRE(grid[3][0] == "Beta"  && grid[3][1] == "20" && grid[3][2] == "R2" && grid[3][3] == "OUT5");
        REQUIRE(grid[4][0].empty()    && grid[4][1] == "99" && grid[4][2] == "R4" && grid[4][3] == "OUT6");
    }

    // 2. set_autofilter with filter_values, then custom_rule, then clear
    {
        VtBuilder fv;
        const uint32_t root = fv.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        const uint32_t arr = fv.add(root, OPENXML_VALUE_KIND_ARRAY, "Dept");
        fv.add_text(arr, {}, "Alpha");

        openxml_cmd_sheet_set_autofilter_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        req.sheet_locator = str("Data");
        req.range = str("A1:C6");
        req.filter_values = fv.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, &req, &rc, nullptr) == OPENXML_OK);
        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("<autoFilter ref=\"A1:C6\">") != std::string::npos);
        REQUIRE(s1.find("<filter val=\"Alpha\"/>") != std::string::npos);
        REQUIRE(s1.find("hidden=\"1\"") != std::string::npos);

        // Clear autofilter -> removes <autoFilter> and un-hides rows
        openxml_cmd_sheet_set_autofilter_t clr{};
        clr.hdr.struct_size = sizeof(clr);
        clr.present_bits[0] = (1u << 0) | (1u << 4);
        clr.sheet_locator = str("Data");
        clr.clear = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, &clr, &rc, nullptr) == OPENXML_OK);
        const std::string s1_cleared = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1_cleared.find("<autoFilter") == std::string::npos);
        REQUIRE(s1_cleared.find("hidden=\"1\"") == std::string::npos);

        // Re-apply with custom_rule (Score > 15) so inspect_objects sees autofilter
        VtBuilder cr;
        const uint32_t croot = cr.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        cr.add_text(croot, "column", "Score");
        cr.add_text(croot, "operator", "greaterThan");
        cr.add_text(croot, "value", "15");
        openxml_cmd_sheet_set_autofilter_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3);
        creq.sheet_locator = str("Data");
        creq.range = str("A1:C6");
        creq.custom_rule = cr.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER, &creq, &rc, nullptr) == OPENXML_OK);
        const std::string s1_cr = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1_cr.find("<customFilter operator=\"greaterThan\" val=\"15\"/>") != std::string::npos);
    }

    // 3. add_data_validation (list + whole number) + audit mode
    {
        VtBuilder items;
        const uint32_t root = items.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        items.add_text(root, {}, "Alpha");
        items.add_text(root, {}, "Gamma");

        openxml_cmd_sheet_add_data_validation_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 8) | (1u << 9) | (1u << 13);
        req.sheet_locator = str("Data");
        req.range = str("A2:A6");
        req.kind = OPENXML_SHEET_VALIDATION_KIND_LIST;
        req.items = items.finish();
        req.input_title = str("Dept");
        req.input_message = str("Choose Alpha or Gamma");
        req.allow_blank = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, &req, &rc, nullptr) == OPENXML_OK);

        openxml_cmd_sheet_add_data_validation_t req2{};
        req2.hdr.struct_size = sizeof(req2);
        req2.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 5) | (1u << 6) | (1u << 7);
        req2.sheet_locator = str("Data");
        req2.range = str("B2:B6");
        req2.kind = OPENXML_SHEET_VALIDATION_KIND_WHOLE;
        req2.comparison = str("between");
        req2.formula1 = str("1");
        req2.formula2 = str("50");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, &req2, &rc, nullptr) == OPENXML_OK);

        // Audit mode: A5="Beta" fails list (1 invalid; A6 is blank & allow_blank=true), B6=99 fails whole [1..50] (1 invalid) -> total 2 invalid
        openxml_cmd_sheet_add_data_validation_t aud{};
        aud.hdr.struct_size = sizeof(aud);
        aud.present_bits[0] = (1u << 0) | (1u << 12);
        aud.sheet_locator = str("Data");
        aud.audit = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION, &aud, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 2);
    }

    // 4. add_conditional_format (cellIs with dxf + colorScale + dataBar + iconSet)
    {
        openxml_cmd_sheet_add_conditional_format_t cf1{};
        cf1.hdr.struct_size = sizeof(cf1);
        cf1.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 5) | (1u << 7) | (1u << 12);
        cf1.sheet_locator = str("Data");
        cf1.range = str("B2:B6");
        cf1.kind = str("cellIs");
        cf1.comparison = str("greaterThan");
        cf1.formula1 = str("25");
        cf1.fill = str("#FFEB9C");
        cf1.color_rgba8 = 0x9C6500FFu;
        cf1.bold = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, &cf1, &rc, nullptr) == OPENXML_OK);

        const std::string styles = read_part_xml(doc.get(), "xl/styles.xml");
        REQUIRE(styles.find("<dxfs count=\"1\">") != std::string::npos);
        REQUIRE(styles.find("FFFFEB9C") != std::string::npos);

        openxml_cmd_sheet_add_conditional_format_t cf2{};
        cf2.hdr.struct_size = sizeof(cf2);
        cf2.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 6);
        cf2.sheet_locator = str("Data");
        cf2.range = str("B2:B6");
        cf2.kind = str("iconSet");
        cf2.icon_set = str("3TrafficLights1");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT, &cf2, &rc, nullptr) == OPENXML_OK);
    }

    // 5. inspect_objects (all + category filtered)
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_sheet_inspect_objects_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS, &req, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt != nullptr);
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        uint32_t dv_count = 0, cf_count = 0;
        bool af_present = false;
        for (uint32_t i = 1; i < vt->nodes.len; ++i) {
            if (nodes[i].parent_idx != 0) continue;
            const auto k = vt_node_key(vt, nodes[i]);
            if (k == "validations") {
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) if (nodes[j].parent_idx == i) ++dv_count;
            } else if (k == "conditional_formats") {
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) if (nodes[j].parent_idx == i) ++cf_count;
            } else if (k == "autofilter") {
                for (uint32_t j = i + 1; j < vt->nodes.len; ++j) {
                    if (nodes[j].parent_idx == i && vt_node_key(vt, nodes[j]) == "present") {
                        af_present = (nodes[j].integer_value != 0);
                    }
                }
            }
        }
        openxml_result_release(res);
        REQUIRE(af_present);
        REQUIRE(dv_count == 2);
        REQUIRE(cf_count == 2);

        // Filtered to validations only -> conditional_formats array should be empty
        openxml_str_t cats[1] = {str("validations")};
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.categories.ptr = cats;
        req.categories.len = 1;
        req.categories.elem_stride = sizeof(openxml_str_t);
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS, &req, &res, nullptr) == OPENXML_OK);
        const auto* vt2 = openxml_result_as_value(res);
        REQUIRE(vt2 != nullptr);
        const auto* nodes2 = static_cast<const openxml_value_node_t*>(vt2->nodes.ptr);
        uint32_t dv_count2 = 0, cf_count2 = 0;
        for (uint32_t i = 1; i < vt2->nodes.len; ++i) {
            if (nodes2[i].parent_idx != 0) continue;
            const auto k = vt_node_key(vt2, nodes2[i]);
            if (k == "validations") {
                for (uint32_t j = i + 1; j < vt2->nodes.len; ++j) if (nodes2[j].parent_idx == i) ++dv_count2;
            } else if (k == "conditional_formats") {
                for (uint32_t j = i + 1; j < vt2->nodes.len; ++j) if (nodes2[j].parent_idx == i) ++cf_count2;
            }
        }
        openxml_result_release(res);
        REQUIRE(dv_count2 == 2);
        REQUIRE(cf_count2 == 0);
    }

    // 6. Savepoint rollback + ZIP save/reopen roundtrip
    {
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t sp{};
        REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);

        openxml_cmd_sheet_add_table_t treq{};
        treq.hdr.struct_size = sizeof(treq);
        treq.present_bits[0] = (1u << 0);
        treq.sheet_locator = str("Data");
        treq.range = str("A1:C3");
        treq.name = str("TempTable");
        REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_TABLES_ADD_TABLE, &treq, &rc, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("tableParts") == std::string::npos);

        openxml_blob_lease_t* lease{};
        REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
        const void* ptr{};
        uint64_t len{};
        REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
        std::string zip_bytes(static_cast<const char*>(ptr), static_cast<size_t>(len));
        openxml_blob_release(lease);

        DocGuard reopened;
        REQUIRE(open_zip_doc(env, zip_bytes, reopened) == OPENXML_OK);
        const std::string s1_2 = read_part_xml(reopened.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1_2.find("<autoFilter ref=\"A1:C6\">") != std::string::npos);
        REQUIRE(s1_2.find("<dataValidations count=\"2\">") != std::string::npos);
        REQUIRE(s1_2.find("<conditionalFormatting sqref=\"B2:B6\">") != std::string::npos);
        const std::string st_2 = read_part_xml(reopened.get(), "xl/styles.xml");
        REQUIRE(st_2.find("<dxfs count=\"1\">") != std::string::npos);
    }

    return 0;
}

int test_table_patching_display_dup_and_sort_gaps(openxml_env_t* env) {
    // Table with rich metadata (calculatedColumnFormula, filterColumn, tableStyleInfo, extLst).
    // and a second table to verify displayName duplicate detection.
    const std::vector<ZipEntry> tbl_entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/tables/table1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml\"/>"
         "<Override PartName=\"/xl/tables/table2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
         "</Relationships>"},
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
         " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets><sheet name=\"Data\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
         "</workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
         " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheetData>"
         "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>K</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>V</t></is></c></row>"
         "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>B</t></is></c><c r=\"B2\"><v>2</v></c></row>"
         "<row r=\"4\"><c r=\"A4\" t=\"inlineStr\"><is><t>A</t></is></c><c r=\"B4\"><v>1</v></c></row>"
         "<row r=\"10\"><c r=\"A10\" t=\"inlineStr\"><is><t>TAIL</t></is></c></row>"
         "</sheetData>"
         "<tableParts count=\"2\"><tablePart r:id=\"rId1\"/><tablePart r:id=\"rId2\"/></tableParts>"
         "</worksheet>"},
        {"xl/worksheets/_rels/sheet1.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/table\" Target=\"../tables/table1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/table\" Target=\"../tables/table2.xml\"/>"
         "</Relationships>"},
        {"xl/tables/table1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"TblA\" displayName=\"DispA\" ref=\"A1:B3\">"
         "<autoFilter ref=\"A1:B3\"><filterColumn colId=\"0\"><filters><filter val=\"KeepMe\"/></filters></filterColumn></autoFilter>"
         "<tableColumns count=\"2\">"
         "<tableColumn id=\"1\" name=\"K\"><calculatedColumnFormula>1+1</calculatedColumnFormula></tableColumn>"
         "<tableColumn id=\"5\" name=\"V\"><totalsRowFormula>SUM(B2:B3)</totalsRowFormula></tableColumn>"
         "</tableColumns>"
         "<tableStyleInfo name=\"TableStyleMedium2\" showFirstColumn=\"1\" showLastColumn=\"0\" showRowStripes=\"1\" showColumnStripes=\"0\"/>"
         "<extLst><ext uri=\"{00000000-0000-0000-0000-000000000001}\"><keep/></ext></extLst>"
         "</table>"},
        {"xl/tables/table2.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"2\" name=\"TblB\" displayName=\"DispB\" ref=\"F1:G2\">"
         "<tableColumns count=\"2\"><tableColumn id=\"1\" name=\"C1\"/><tableColumn id=\"2\" name=\"C2\"/></tableColumns>"
         "</table>"},
    };
    DocGuard doc;
    REQUIRE(open_zip_doc(env, build_zip(tbl_entries), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // displayName colliding with TblB's displayName must fail.
    {
        openxml_cmd_sheet_rename_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.sheet_locator = str("Data");
        req.name = str("TblA");
        req.new_name = str("TblA_Unique");
        req.new_display_name = str("DispB");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RENAME_TABLE, &req, &rc, nullptr)
                == OPENXML_ERR_INVALID_ARGUMENT);
    }

    // Rename preserves inner XML verbatim.
    {
        openxml_cmd_sheet_rename_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.sheet_locator = str("Data");
        req.name = str("TblA");
        req.new_name = str("TblARenamed");
        req.new_display_name = str("DispARenamed");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RENAME_TABLE, &req, &rc, nullptr) == OPENXML_OK);
        const std::string t1 = read_part_xml(doc.get(), "xl/tables/table1.xml");
        REQUIRE(t1.find("name=\"TblARenamed\"") != std::string::npos);
        REQUIRE(t1.find("displayName=\"DispARenamed\"") != std::string::npos);
        REQUIRE(t1.find("<calculatedColumnFormula>1+1</calculatedColumnFormula>") != std::string::npos);
        REQUIRE(t1.find("<filter val=\"KeepMe\"/>") != std::string::npos);
        REQUIRE(t1.find("<ext uri=\"{00000000-0000-0000-0000-000000000001}\"><keep/></ext>") != std::string::npos);
    }

    // Resize grow to A1:C4 uses max_id+1 (=6) and preserves existing columns/filter/extLst.
    {
        openxml_cmd_sheet_resize_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        req.name = str("TblARenamed");
        req.range = str("A1:C4");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_TABLES_RESIZE_TABLE, &req, &rc, nullptr) == OPENXML_OK);
        const std::string t1 = read_part_xml(doc.get(), "xl/tables/table1.xml");
        REQUIRE(t1.find("ref=\"A1:C4\"") != std::string::npos);
        REQUIRE(t1.find("count=\"3\"") != std::string::npos);
        REQUIRE(t1.find("id=\"6\"") != std::string::npos);
        REQUIRE(t1.find("<calculatedColumnFormula>1+1</calculatedColumnFormula>") != std::string::npos);
        REQUIRE(t1.find("<totalsRowFormula>SUM(B2:B3)</totalsRowFormula>") != std::string::npos);
        REQUIRE(t1.find("<filter val=\"KeepMe\"/>") != std::string::npos);
        REQUIRE(t1.find("<ext uri=\"{00000000-0000-0000-0000-000000000001}\"><keep/></ext>") != std::string::npos);
    }

    // Sort A2:B5 (row 3 missing, row 5 missing & blank sorts last, row 10 is tail).
    // Sorted rows should keep r="2", r="3", r="4" BEFORE <row r="10">, and omit empty missing row 5!
    {
        VtBuilder keys;
        const uint32_t root = keys.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t k0 = keys.add(root, OPENXML_VALUE_KIND_OBJECT);
        keys.add_text(k0, "column", "A");
        keys.add_bool(k0, "descending", false);

        openxml_cmd_sheet_sort_range_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Data");
        req.range = str("A2:B5");
        req.keys = keys.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, &req, &rc, nullptr) == OPENXML_OK);
        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        const auto pos_r3 = s1.find("<row r=\"3\">");
        const auto pos_r5 = s1.find("<row r=\"5\">");
        const auto pos_r10 = s1.find("<row r=\"10\">");
        REQUIRE(pos_r3 != std::string::npos);
        REQUIRE(pos_r10 != std::string::npos);
        REQUIRE(pos_r3 < pos_r10);
        REQUIRE(pos_r5 == std::string::npos);
    }

    // Sort on self-closing <sheetData/> returns OK with 0 changed without corrupting XML.
    {
        const std::vector<ZipEntry> empty_entries = {
            {"[Content_Types].xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
             "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
             "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
             "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
             "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
             "</Types>"},
            {"_rels/.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
             "</Relationships>"},
            {"xl/workbook.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
             " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
             "<sheets><sheet name=\"Empty\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
             "</workbook>"},
            {"xl/_rels/workbook.xml.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
             "</Relationships>"},
            {"xl/worksheets/sheet1.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData/></worksheet>"},
        };
        DocGuard edoc;
        REQUIRE(open_zip_doc(env, build_zip(empty_entries), edoc) == OPENXML_OK);
        VtBuilder keys;
        const uint32_t root = keys.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t k0 = keys.add(root, OPENXML_VALUE_KIND_OBJECT);
        keys.add_text(k0, "column", "A");
        openxml_cmd_sheet_sort_range_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.sheet_locator = str("Empty");
        req.range = str("A1:B3");
        req.keys = keys.finish();
        REQUIRE(openxml_cmd_exec(edoc.get(), nullptr, OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 0);
        REQUIRE(read_part_xml(edoc.get(), "xl/worksheets/sheet1.xml").find("<sheetData/>") != std::string::npos);
    }

    return 0;
}

#ifdef TEST_PROTOCOL
int test_tables_analysis_protocol_parity(openxml_env_t* env) {
    using namespace openxml::protocol;
    constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};

    for (Encoding enc : formats) {
        DocGuard doc;
        REQUIRE(open_zip_doc(env, make_analysis_workbook_xlsx(), doc) == OPENXML_OK);

        auto run_write = [&](std::string_view op, std::string_view json_args) -> int {
            auto payload = transcode(Encoding::Json, enc, json_args);
            if (!payload) return -1;
            openxml_edit_receipt_t rc{};
            return execute(doc.get(), nullptr, op, enc, *payload, &rc, nullptr);
        };

        REQUIRE(run_write("sheet.add_table",
                          R"({"sheet":"Data","range":"A1:C4","name":"TblOne","style":"TableStyleLight1"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.resize_table",
                          R"({"sheet":"Data","name":"TblOne","range":"A1:C5"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.rename_table",
                          R"({"sheet":"Data","name":"TblOne","new_name":"TblTwo"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.bind_table_data",
                          R"({"sheet":"Data","name":"TblTwo","headers":["Dept","Score","Tag"],"rows":[["Beta",20,"R2"],["Alpha",10,"R3"]],"auto_resize":true})") == OPENXML_OK);
        REQUIRE(run_write("sheet.sort_range",
                          R"({"sheet":"Data","range":"A2:C3","keys":[{"column":"Dept","descending":false}]})") == OPENXML_OK);
        REQUIRE(run_write("sheet.set_autofilter",
                          R"({"sheet":"Data","range":"A1:C3","filter_values":{"Dept":["Alpha"]}})") == OPENXML_OK);
        REQUIRE(run_write("sheet.add_data_validation",
                          R"({"sheet":"Data","range":"B2:B3","kind":"whole","operator":"between","formula1":"1","formula2":"100"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.add_conditional_format",
                          R"({"sheet":"Data","range":"B2:B3","kind":"cellIs","operator":"greaterThan","formula1":"15","fill":"#D9EAD3"})") == OPENXML_OK);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        auto q1 = transcode(Encoding::Json, enc, R"({"sheet":"Data","name":"TblTwo"})");
        REQUIRE(q1);
        openxml_result_t* r1{};
        REQUIRE(execute(doc.get(), view, "sheet.read_table_data", enc, *q1, &r1, nullptr) == OPENXML_OK);
        REQUIRE(r1 && openxml_result_as_value(r1) && openxml_result_as_value(r1)->nodes.len >= 3);
        openxml_result_release(r1);

        auto q2 = transcode(Encoding::Json, enc, R"({"sheet":"Data","categories":["tables","autofilter","validations","conditional_formats"]})");
        REQUIRE(q2);
        openxml_result_t* r2{};
        REQUIRE(execute(doc.get(), view, "sheet.inspect_objects", enc, *q2, &r2, nullptr) == OPENXML_OK);
        REQUIRE(r2 && openxml_result_as_value(r2) && openxml_result_as_value(r2)->nodes.len >= 3);
        openxml_result_release(r2);
    }
    return 0;
}
#endif

} // namespace

int test_sheet_tables_analysis() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_tables_lifecycle_and_binding(env->get()));
    REQUIRE(!test_analysis_sort_autofilter_validation_cf_inspect(env->get()));
    REQUIRE(!test_table_patching_display_dup_and_sort_gaps(env->get()));
#ifdef TEST_PROTOCOL
    REQUIRE(!test_tables_analysis_protocol_parity(env->get()));
#endif
    return 0;
}

#endif // OPENXML_ENABLE_SHEET
