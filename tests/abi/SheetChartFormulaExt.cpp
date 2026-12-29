/**
 * @file SheetChartFormulaExt.cpp
 * @brief Regression tests for worksheet chart inspection/update symmetry and extended formula evaluation.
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
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_chart_formula:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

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
        put16(20); put16(0x0800); put16(0); put16(0); put16(33);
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
        put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0); put16(0); put16(0); put16(0); put32(0);
        put32(offsets[i]);
        out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054b50u);
    put16(0); put16(0);
    put16(static_cast<uint16_t>(entries.size()));
    put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size);
    put32(cd_start);
    put16(0);
    return out;
}

struct DocGuard {
    openxml_doc_t* doc{};
    ~DocGuard() { if (doc) openxml_doc_release(doc); }
    openxml_doc_t* get() const { return doc; }
};

struct VtBuf {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t add(uint32_t parent, uint8_t kind, std::string_view key, std::string_view txt = {},
                 int64_t iv = 0, double dv = 0.0) {
        openxml_value_node_t n{};
        n.parent_idx = parent;
        n.kind = kind;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(pool.size());
            n.key_len = static_cast<uint32_t>(key.size());
            pool.append(key);
        }
        if (!txt.empty()) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(txt.size());
            pool.append(txt);
        }
        n.integer_value = iv;
        n.number_value = dv;
        nodes.push_back(n);
        return static_cast<uint32_t>(nodes.size() - 1);
    }

    const openxml_value_tree_t* ptr() {
        tree = {};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool = str(pool);
        return &tree;
    }
};

std::string make_chart_and_formula_xlsx() {
    std::string s1 =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
        "<sheetData>"
        "<row r=\"1\">"
          "<c r=\"A1\" t=\"inlineStr\"><is><t>Code</t></is></c>"
          "<c r=\"B1\" t=\"inlineStr\"><is><t>Region</t></is></c>"
          "<c r=\"C1\" t=\"inlineStr\"><is><t>Sales</t></is></c>"
          "<c r=\"D1\" t=\"inlineStr\"><is><t>Cost</t></is></c>"
          "<c r=\"E1\" t=\"inlineStr\"><is><t>Margin</t></is></c>"
          "<c r=\"M1\"><f>CUSTOM_FUTURE_FN(C2)</f><v>42.5</v></c>"
        "</row>"
        "<row r=\"2\">"
          "<c r=\"A2\" t=\"inlineStr\"><is><t>P01</t></is></c>"
          "<c r=\"B2\" t=\"inlineStr\"><is><t>East</t></is></c>"
          "<c r=\"C2\"><v>120</v></c><c r=\"D2\"><v>80</v></c><c r=\"E2\"><v>40</v></c>"
          "<c r=\"M2\" t=\"str\"><f>UNKNOWN_STR(A2)</f><v>KeepMe</v></c>"
        "</row>"
        "<row r=\"3\">"
          "<c r=\"A3\" t=\"inlineStr\"><is><t>P02</t></is></c>"
          "<c r=\"B3\" t=\"inlineStr\"><is><t>West</t></is></c>"
          "<c r=\"C3\"><v>90</v></c><c r=\"D3\"><v>60</v></c><c r=\"E3\"><v>30</v></c>"
          "<c r=\"M3\"><f>M1*2</f></c>"
        "</row>"
        "<row r=\"4\">"
          "<c r=\"A4\" t=\"inlineStr\"><is><t>P03</t></is></c>"
          "<c r=\"B4\" t=\"inlineStr\"><is><t>East</t></is></c>"
          "<c r=\"C4\"><v>200</v></c><c r=\"D4\"><v>110</v></c><c r=\"E4\"><v>90</v></c>"
          "<c r=\"M4\"><f>NO_CACHE_FN(C2)</f></c>"
        "</row>"
        "<row r=\"5\">"
          "<c r=\"A5\" t=\"inlineStr\"><is><t>P04</t></is></c>"
          "<c r=\"B5\" t=\"inlineStr\"><is><t>North</t></is></c>"
          "<c r=\"C5\"><v>150</v></c><c r=\"D5\"><v>100</v></c><c r=\"E5\"><v>50</v></c>"
        "</row>"
        "<row r=\"6\">"
          "<c r=\"A6\" t=\"inlineStr\"><is><t>P05</t></is></c>"
          "<c r=\"B6\" t=\"inlineStr\"><is><t>East</t></is></c>"
          "<c r=\"C6\"><v>80</v></c><c r=\"D6\"><v>50</v></c><c r=\"E6\"><v>30</v></c>"
        "</row>"
        "<row r=\"7\">"
          "<c r=\"A7\" t=\"inlineStr\"><is><t>P06</t></is></c>"
          "<c r=\"B7\" t=\"inlineStr\"><is><t>West</t></is></c>"
          "<c r=\"C7\"><v>300</v></c><c r=\"D7\"><v>180</v></c><c r=\"E7\"><v>120</v></c>"
        "</row>"
        // Financial cashflows & Excel 1900 date serials for XIRR golden test:
        // 2008-01-01=39448, 2008-03-01=39508, 2008-10-30=39751, 2009-02-15=39859, 2009-04-01=39904
        "<row r=\"10\"><c r=\"A10\"><v>-10000</v></c><c r=\"B10\"><v>39448</v></c></row>"
        "<row r=\"11\"><c r=\"A11\"><v>2750</v></c><c r=\"B11\"><v>39508</v></c></row>"
        "<row r=\"12\"><c r=\"A12\"><v>4250</v></c><c r=\"B12\"><v>39751</v></c></row>"
        "<row r=\"13\"><c r=\"A13\"><v>3250</v></c><c r=\"B13\"><v>39859</v></c></row>"
        "<row r=\"14\"><c r=\"A14\"><v>2750</v></c><c r=\"B14\"><v>39904</v></c></row>"
        // Negative IRR & invalid test data
        "<row r=\"15\"><c r=\"A15\"><v>-1000</v></c><c r=\"B15\"><v>44927</v></c><c r=\"C15\"><v>100</v></c></row>"
        "<row r=\"16\"><c r=\"A16\"><v>800</v></c><c r=\"B16\"><v>45292</v></c><c r=\"C16\"><v>200</v></c></row>"
        "<row r=\"17\"><c r=\"A17\"><v>100</v></c><c r=\"B17\"><v>44927</v></c><c r=\"C17\"><v>45292</v></c></row>"
        "<row r=\"18\"><c r=\"A18\"><v>200</v></c><c r=\"B18\"><v>45292</v></c><c r=\"C18\"><v>44927</v></c></row>"
        // Horizontal row table & UNIQUE by_col matrix
        "<row r=\"20\">"
          "<c r=\"A20\" t=\"inlineStr\"><is><t>k1</t></is></c>"
          "<c r=\"B20\" t=\"inlineStr\"><is><t>k2</t></is></c>"
          "<c r=\"C20\" t=\"inlineStr\"><is><t>k3</t></is></c>"
          "<c r=\"D20\" t=\"inlineStr\"><is><t>k1</t></is></c>"
        "</row>"
        "<row r=\"21\">"
          "<c r=\"A21\"><v>10</v></c><c r=\"B21\"><v>20</v></c><c r=\"C21\"><v>30</v></c><c r=\"D21\"><v>10</v></c>"
        "</row>"
        // Numeric sorted lookup array for XLOOKUP approximate/binary modes
        "<row r=\"23\"><c r=\"A23\"><v>10</v></c><c r=\"B23\" t=\"inlineStr\"><is><t>Low</t></is></c></row>"
        "<row r=\"24\"><c r=\"A24\"><v>20</v></c><c r=\"B24\" t=\"inlineStr\"><is><t>Mid</t></is></c></row>"
        "<row r=\"25\"><c r=\"A25\"><v>30</v></c><c r=\"B25\" t=\"inlineStr\"><is><t>High</t></is></c></row>"
        "<row r=\"26\"><c r=\"A26\"><v>40</v></c><c r=\"B26\" t=\"inlineStr\"><is><t>Max</t></is></c></row>"
        // Descending array for search_mode=-2
        "<row r=\"28\"><c r=\"A28\"><v>40</v></c><c r=\"B28\"><v>4</v></c></row>"
        "<row r=\"29\"><c r=\"A29\"><v>30</v></c><c r=\"B29\"><v>3</v></c></row>"
        "<row r=\"30\"><c r=\"A30\"><v>20</v></c><c r=\"B30\"><v>2</v></c></row>"
        "<row r=\"31\"><c r=\"A31\"><v>10</v></c><c r=\"B31\"><v>1</v></c></row>"
        // Duplicate-only block for UNIQUE exactly_once -> #CALC!
        "<row r=\"33\"><c r=\"A33\" t=\"inlineStr\"><is><t>Dup</t></is></c></row>"
        "<row r=\"34\"><c r=\"A34\" t=\"inlineStr\"><is><t>dup</t></is></c></row>"
        // Spill blocker at H41
        "<row r=\"41\"><c r=\"H41\" t=\"inlineStr\"><is><t>BLOCK</t></is></c></row>"
        // Data block for SUMPRODUCT / TEXT / COUNTIF / MATCH / SUBSTITUTE / ROW tests
        "<row r=\"45\">"
          "<c r=\"A45\" t=\"inlineStr\"><is><t>ID-1</t></is></c>"
          "<c r=\"B45\" t=\"inlineStr\"><is><t>Done</t></is></c>"
          "<c r=\"C45\" t=\"inlineStr\"><is><t>ID-1; ID-2</t></is></c>"
          "<c r=\"D45\" t=\"inlineStr\"><is><t>East</t></is></c>"
        "</row>"
        "<row r=\"46\">"
          "<c r=\"A46\" t=\"inlineStr\"><is><t>ID-2</t></is></c>"
          "<c r=\"B46\" t=\"inlineStr\"><is><t>Open</t></is></c>"
          "<c r=\"D46\" t=\"inlineStr\"><is><t>West</t></is></c>"
        "</row>"
        "<row r=\"47\">"
          "<c r=\"A47\" t=\"inlineStr\"><is><t>ID-10</t></is></c>"
          "<c r=\"B47\" t=\"inlineStr\"><is><t>Open</t></is></c>"
          "<c r=\"D47\" t=\"inlineStr\"><is><t>South</t></is></c>"
        "</row>"
        "</sheetData>"
        "</worksheet>";

    std::string s2 =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
        " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
        "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Untouched</t></is></c></row></sheetData>"
        "</worksheet>";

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
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
         " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets>"
         "<sheet name=\"Data\" sheetId=\"1\" r:id=\"rId1\"/>"
         "<sheet name=\"Other\" sheetId=\"2\" r:id=\"rId2\"/>"
         "</sheets>"
         "</workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml", s1},
        {"xl/worksheets/sheet2.xml", s2},
    };
    return build_zip(entries);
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

std::string cell_v_from_xml(const std::string& xml, std::string_view ref) {
    std::string needle = "r=\"" + std::string(ref) + "\"";
    auto p = xml.find(needle);
    if (p == std::string::npos) return {};
    auto end_c = xml.find("</c>", p);
    auto self_c = xml.find("/>", p);
    if (self_c != std::string::npos && (end_c == std::string::npos || self_c < end_c)) return {};
    if (end_c == std::string::npos) return {};
    std::string sub = xml.substr(p, end_c - p);
    auto vs = sub.find("<v>");
    auto ve = sub.find("</v>");
    if (vs != std::string::npos && ve != std::string::npos && ve >= vs + 3) {
        return sub.substr(vs + 3, ve - (vs + 3));
    }
    auto ts = sub.find("<t>");
    auto te = sub.find("</t>");
    if (ts != std::string::npos && te != std::string::npos && te >= ts + 3) {
        return sub.substr(ts + 3, te - (ts + 3));
    }
    return {};
}

bool near_double(const std::string& s, double want, double tol = 1e-6) {
    if (s.empty()) return false;
    char* end = nullptr;
    const double got = std::strtod(s.c_str(), &end);
    if (!end || *end != '\0') return false;
    return std::fabs(got - want) <= tol;
}

std::string vt_get_text(const openxml_result_view_t* vt, uint32_t parent, std::string_view key) {
    const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
    std::string_view pool(vt->utf8_pool.ptr ? vt->utf8_pool.ptr : "", vt->utf8_pool.byte_len);
    for (uint32_t i = 0; i < vt->nodes.len; ++i) {
        if (nodes[i].parent_idx != parent) continue;
        std::string_view k = nodes[i].key_len ? pool.substr(nodes[i].key_offset, nodes[i].key_len) : std::string_view{};
        if (k == key && nodes[i].kind == OPENXML_VALUE_KIND_TEXT) {
            return std::string(pool.substr(nodes[i].text_offset, nodes[i].text_len));
        }
    }
    return {};
}

int64_t vt_get_int(const openxml_result_view_t* vt, uint32_t parent, std::string_view key, int64_t fallback = -1) {
    const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
    std::string_view pool(vt->utf8_pool.ptr ? vt->utf8_pool.ptr : "", vt->utf8_pool.byte_len);
    for (uint32_t i = 0; i < vt->nodes.len; ++i) {
        if (nodes[i].parent_idx != parent) continue;
        std::string_view k = nodes[i].key_len ? pool.substr(nodes[i].key_offset, nodes[i].key_len) : std::string_view{};
        if (k == key && nodes[i].kind == OPENXML_VALUE_KIND_INTEGER) return nodes[i].integer_value;
    }
    return fallback;
}

int test_sheet_chart_symmetry(openxml_env_t* env) {
    const std::string base = make_chart_and_formula_xlsx();
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, base.data(), base.size(), nullptr, &doc.doc) == OPENXML_OK);
    const std::string other_before = read_part_xml(doc.get(), "xl/worksheets/sheet2.xml");

    // 1. Add primary column + secondary line combo chart ("Chart 1").
    VtBuf pser;
    uint32_t ps_root = pser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
    uint32_t ps0 = pser.add(ps_root, OPENXML_VALUE_KIND_OBJECT, {});
    pser.add(ps0, OPENXML_VALUE_KIND_TEXT, "name", "Sales");
    pser.add(ps0, OPENXML_VALUE_KIND_TEXT, "categories", "Data!$A$2:$A$7");
    pser.add(ps0, OPENXML_VALUE_KIND_TEXT, "values", "Data!$C$2:$C$7");

    VtBuf sser;
    uint32_t ss_root = sser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
    uint32_t ss0 = sser.add(ss_root, OPENXML_VALUE_KIND_OBJECT, {});
    sser.add(ss0, OPENXML_VALUE_KIND_TEXT, "name", "Margin");
    sser.add(ss0, OPENXML_VALUE_KIND_TEXT, "categories", "Data!$A$2:$A$7");
    sser.add(ss0, OPENXML_VALUE_KIND_TEXT, "values", "Data!$E$2:$E$7");

    VtBuf dl;
    uint32_t dl_root = dl.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    dl.add(dl_root, OPENXML_VALUE_KIND_BOOL, "show_val", {}, 1);

    VtBuf vax;
    uint32_t vax_root = vax.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    vax.add(vax_root, OPENXML_VALUE_KIND_TEXT, "title", "USD");
    vax.add(vax_root, OPENXML_VALUE_KIND_NUMBER, "min", {}, 0, 0.0);
    vax.add(vax_root, OPENXML_VALUE_KIND_NUMBER, "max", {}, 0, 400.0);

    VtBuf cax;
    uint32_t cax_root = cax.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    cax.add(cax_root, OPENXML_VALUE_KIND_TEXT, "title", "Product");

    openxml_cmd_sheet_add_chart_t add_req{};
    add_req.hdr.struct_size = sizeof(add_req);
    add_req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 4) | (1u << 5) |
                              (1u << 6) | (1u << 7) | (1u << 8) | (1u << 9);
    add_req.sheet_locator = str("Data");
    add_req.chart_type = str("column");
    add_req.secondary_chart_type = str("line");
    add_req.title = str("Initial Revenue");
    add_req.legend = str("bottom");
    add_req.series = pser.ptr();
    add_req.secondary_series = sser.ptr();
    add_req.data_labels = dl.ptr();
    add_req.value_axis = vax.ptr();
    add_req.category_axis = cax.ptr();

    openxml_edit_receipt_t rc{};
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, &add_req, &rc, nullptr) == OPENXML_OK);
    REQUIRE(rc.changed == 1);

    // Add a second unrelated chart ("Chart 2") to verify targeted update leaves it untouched.
    VtBuf pser2;
    uint32_t ps2_root = pser2.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
    uint32_t ps2_0 = pser2.add(ps2_root, OPENXML_VALUE_KIND_OBJECT, {});
    pser2.add(ps2_0, OPENXML_VALUE_KIND_TEXT, "name", "Cost");
    pser2.add(ps2_0, OPENXML_VALUE_KIND_TEXT, "categories", "Data!$A$2:$A$7");
    pser2.add(ps2_0, OPENXML_VALUE_KIND_TEXT, "values", "Data!$D$2:$D$7");

    openxml_cmd_sheet_add_chart_t add2{};
    add2.hdr.struct_size = sizeof(add2);
    add2.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 4);
    add2.sheet_locator = str("Data");
    add2.chart_type = str("bar");
    add2.title = str("Unchanged Cost");
    add2.series = pser2.ptr();
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, &add2, &rc, nullptr) == OPENXML_OK);
    const std::string chart2_before = read_part_xml(doc.get(), "xl/charts/chart2.xml");

    // 2. Inspect all charts (empty chart_locator) and specific chart by name and "chart:0".
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        openxml_cmd_sheet_inspect_chart_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.present_bits[0] = (1u << 0);
        ireq.sheet_locator = str("Data");
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, &ireq, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt && vt_get_int(vt, 0, "chart_count") == 2);
        REQUIRE(vt_get_text(vt, 0, "title") == "Initial Revenue");
        REQUIRE(vt_get_text(vt, 0, "chart_type") == "column");
        REQUIRE(vt_get_text(vt, 0, "secondary_chart_type") == "line");
        REQUIRE(vt_get_text(vt, 0, "legend") == "b");
        openxml_result_release(res);

        ireq.present_bits[0] = (1u << 0) | (1u << 1);
        ireq.chart_locator = str("chart:0");
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, &ireq, &res, nullptr) == OPENXML_OK);
        vt = openxml_result_as_value(res);
        REQUIRE(vt && vt_get_text(vt, 0, "name") == "Chart 1");
        REQUIRE(vt_get_text(vt, 0, "chart_uri") == "xl/charts/chart1.xml");
        openxml_result_release(res);

        // Missing chart -> STALE_LOCATOR.
        ireq.chart_locator = str("MissingChart");
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, &ireq, &res, nullptr) == OPENXML_ERR_STALE_LOCATOR);
    }

    // 3. Negative preflight rejections leave revision unchanged.
    uint32_t st = 0;
    uint64_t rev_before = 0, rev_after = 0;
    REQUIRE(openxml_doc_state(doc.get(), &st, &rev_before) == OPENXML_OK);
    {
        openxml_cmd_sheet_update_chart_data_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 3);
        bad.sheet_locator = str("Data");
        bad.chart_locator = str("NoSuchChart");
        bad.title = str("Bad");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &bad, &rc, nullptr) == OPENXML_ERR_STALE_LOCATOR);

        bad.chart_locator = str("Chart 1");
        bad.present_bits[0] = (1u << 0) | (1u << 1);
        bad.chart_type = str("invalid_3d_donut_pie");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &bad, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        VtBuf nan_ser;
        uint32_t ns_r = nan_ser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
        uint32_t ns_0 = nan_ser.add(ns_r, OPENXML_VALUE_KIND_OBJECT, {});
        nan_ser.add(ns_0, OPENXML_VALUE_KIND_TEXT, "name", "Bad");
        uint32_t ns_v = nan_ser.add(ns_0, OPENXML_VALUE_KIND_ARRAY, "values");
        nan_ser.add(ns_v, OPENXML_VALUE_KIND_NUMBER, {}, {}, 0, std::numeric_limits<double>::quiet_NaN());
        bad.present_bits[0] = (1u << 0) | (1u << 6);
        bad.series = nan_ser.ptr();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &bad, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        REQUIRE(openxml_doc_state(doc.get(), &st, &rev_after) == OPENXML_OK);
        REQUIRE(rev_after == rev_before);
    }

    // 4. Update Chart 1 (range-ref update) and verify unrelated Chart 2 + sheet2 bytes unchanged.
    {
        VtBuf up_ser;
        uint32_t us_r = up_ser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
        uint32_t us_0 = up_ser.add(us_r, OPENXML_VALUE_KIND_OBJECT, {});
        up_ser.add(us_0, OPENXML_VALUE_KIND_TEXT, "name", "Net Sales");
        up_ser.add(us_0, OPENXML_VALUE_KIND_TEXT, "categories", "Data!$B$2:$B$7");
        up_ser.add(us_0, OPENXML_VALUE_KIND_TEXT, "values", "Data!$C$2:$C$7");

        VtBuf up_vax;
        uint32_t uv = up_vax.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
        up_vax.add(uv, OPENXML_VALUE_KIND_TEXT, "title", "Revenue ($)");
        up_vax.add(uv, OPENXML_VALUE_KIND_NUMBER, "max", {}, 0, 500.0);

        openxml_cmd_sheet_update_chart_data_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.present_bits[0] = (1u << 0) | (1u << 3) | (1u << 4) | (1u << 6) | (1u << 9);
        upd.sheet_locator = str("Data");
        upd.chart_locator = str("Chart 1");
        upd.title = str("Updated Regional Sales");
        upd.legend = str("top");
        upd.series = up_ser.ptr();
        upd.value_axis = up_vax.ptr();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &upd, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 1);

        const std::string c1 = read_part_xml(doc.get(), "xl/charts/chart1.xml");
        REQUIRE(c1.find("Updated Regional Sales") != std::string::npos);
        REQUIRE(c1.find("legendPos val=\"t\"") != std::string::npos);
        REQUIRE(c1.find("Net Sales") != std::string::npos);
        REQUIRE(c1.find("Data!$B$2:$B$7") != std::string::npos);
        REQUIRE(c1.find("Revenue ($)") != std::string::npos);
        REQUIRE(c1.find("c:max val=\"500\"") != std::string::npos);
        REQUIRE(c1.find("c:lineChart") != std::string::npos); // preserved secondary plot
        REQUIRE(read_part_xml(doc.get(), "xl/charts/chart2.xml") == chart2_before);
        REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet2.xml") == other_before);
    }

    // 5. Savepoint rollback on Chart 1.
    {
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t sp = 0;
        REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);
        openxml_cmd_sheet_update_chart_data_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.present_bits[0] = (1u << 0) | (1u << 3);
        upd.sheet_locator = str("Data");
        upd.chart_locator = str("Chart 1");
        upd.title = str("ROLLED_BACK_TITLE");
        REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &upd, &rc, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);
        REQUIRE(read_part_xml(doc.get(), "xl/charts/chart1.xml").find("ROLLED_BACK_TITLE") == std::string::npos);
    }

    // 6. Inline literal update on Chart 2 (Deck symmetry: <c:strLit> & <c:numLit>).
    {
        VtBuf lit_ser;
        uint32_t ls_r = lit_ser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
        uint32_t ls_0 = lit_ser.add(ls_r, OPENXML_VALUE_KIND_OBJECT, {});
        lit_ser.add(ls_0, OPENXML_VALUE_KIND_TEXT, "name", "LiteralSeries");
        uint32_t lc = lit_ser.add(ls_0, OPENXML_VALUE_KIND_ARRAY, "categories");
        lit_ser.add(lc, OPENXML_VALUE_KIND_TEXT, {}, "Q1");
        lit_ser.add(lc, OPENXML_VALUE_KIND_TEXT, {}, "Q2");
        lit_ser.add(lc, OPENXML_VALUE_KIND_TEXT, {}, "Q3");
        uint32_t lv = lit_ser.add(ls_0, OPENXML_VALUE_KIND_ARRAY, "values");
        lit_ser.add(lv, OPENXML_VALUE_KIND_NUMBER, {}, {}, 0, 12.5);
        lit_ser.add(lv, OPENXML_VALUE_KIND_NUMBER, {}, {}, 0, 25.0);
        lit_ser.add(lv, OPENXML_VALUE_KIND_NUMBER, {}, {}, 0, 37.5);

        openxml_cmd_sheet_update_chart_data_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.present_bits[0] = (1u << 0) | (1u << 3) | (1u << 6);
        upd.sheet_locator = str("Data");
        upd.chart_locator = str("Chart 2");
        upd.title = str("Inline Deck Symmetry");
        upd.series = lit_ser.ptr();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &upd, &rc, nullptr) == OPENXML_OK);

        const std::string c2 = read_part_xml(doc.get(), "xl/charts/chart2.xml");
        REQUIRE(c2.find("<c:strLit>") != std::string::npos);
        REQUIRE(c2.find("<c:numLit>") != std::string::npos);
        REQUIRE(c2.find("12.5") != std::string::npos);
        REQUIRE(c2.find("Q2") != std::string::npos);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_sheet_inspect_chart_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.present_bits[0] = (1u << 0) | (1u << 1);
        ireq.sheet_locator = str("Data");
        ireq.chart_locator = str("Chart 2");
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART, &ireq, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt && vt_get_text(vt, 0, "title") == "Inline Deck Symmetry");
        openxml_result_release(res);
    }

    // 7. Save ZIP, reopen, and validate 0/0/0.
    openxml_blob_lease_t* lease{};
    REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
    const void* ptr{};
    uint64_t len{};
    REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
    std::string zip_bytes(static_cast<const char*>(ptr), static_cast<size_t>(len));
    openxml_blob_release(lease);

    DocGuard reopened;
    REQUIRE(openxml_doc_open_zip(env, zip_bytes.data(), zip_bytes.size(), nullptr, &reopened.doc) == OPENXML_OK);
    openxml_validation_report_t rep{};
    REQUIRE(openxml_doc_validate(reopened.get(), nullptr, &rep, nullptr, 0, nullptr) == OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    return 0;
}

int test_formula_extensions_and_unknown_cache(openxml_env_t* env) {
    const std::string base = make_chart_and_formula_xlsx();
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, base.data(), base.size(), nullptr, &doc.doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    auto set_f = [&](std::string_view cell, std::string_view formula, bool dyn = false) {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (dyn ? (1u << 8) : 0u);
        req.sheet_locator = str("Data");
        req.cell = str(cell);
        req.formula = str(formula);
        req.dynamic_array = dyn ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_UNSET;
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr);
    };

    // SUMIFS
    REQUIRE(set_f("F2", "=SUMIFS(C2:C7,B2:B7,\"East\",C2:C7,\">=100\")") == OPENXML_OK); // 120 + 200 = 320
    REQUIRE(set_f("F3", "=SUMIFS(C2:C7,B2:B7,\"w*\",D2:D7,\"<100\")") == OPENXML_OK);     // West & Cost<100 -> 90
    REQUIRE(set_f("F4", "=SUMIFS(C2:C7,B2:B6,\"East\")") == OPENXML_OK);                  // mismatch -> #VALUE!

    // XLOOKUP (exact, fallback, #N/A, approximate -1/1, wildcard 2, search_mode -1/2/-2, omitted args, horizontal, 2D spill)
    REQUIRE(set_f("F5", "=XLOOKUP(\"P03\",A2:A7,C2:C7)") == OPENXML_OK);                           // 200
    REQUIRE(set_f("F6", "=XLOOKUP(\"P99\",A2:A7,C2:C7,\"Missing\")") == OPENXML_OK);               // Missing
    REQUIRE(set_f("F7", "=XLOOKUP(\"P99\",A2:A7,C2:C7)") == OPENXML_OK);                           // #N/A
    REQUIRE(set_f("F8", "=XLOOKUP(25,A23:A26,B23:B26,,-1)") == OPENXML_OK);                        // Mid (omitted arg)
    REQUIRE(set_f("F9", "=XLOOKUP(25,A23:A26,B23:B26,,1)") == OPENXML_OK);                         // High
    REQUIRE(set_f("F10", "=XLOOKUP(\"*05\",A2:A7,B2:B7,,2)") == OPENXML_OK);                       // North
    REQUIRE(set_f("F11", "=XLOOKUP(\"East\",B2:B7,A2:A7,,0,-1)") == OPENXML_OK);                   // P05 (last East)
    REQUIRE(set_f("F12", "=XLOOKUP(30,A23:A26,B23:B26,,0,2)") == OPENXML_OK);                      // High (binary asc)
    REQUIRE(set_f("F13", "=XLOOKUP(20,A28:A31,B28:B31,,0,-2)") == OPENXML_OK);                     // 2 (binary desc)
    REQUIRE(set_f("F14", "=XLOOKUP(\"k2\",A20:D20,A21:D21)") == OPENXML_OK);                       // 20 (horizontal)
    REQUIRE(set_f("F15", "=XLOOKUP(\"P04\",A2:A7,C2:E7)", true) == OPENXML_OK);                    // spills 150,100,50 to F15:H15

    // FILTER (single, AND broadcast, OR broadcast, col filter, if_empty, #CALC!, #SPILL!)
    REQUIRE(set_f("J2", "=FILTER(A2:C7,(B2:B7=\"East\")*(C2:C7>100))", true) == OPENXML_OK);      // P01/East/120, P03/East/200
    REQUIRE(set_f("J6", "=FILTER(A2:A7,(B2:B7=\"North\")+(B2:B7=\"West\"))", true) == OPENXML_OK); // P02, P04, P06
    REQUIRE(set_f("J10", "=FILTER(A2:A7,B2:B7=\"South\",\"None\")") == OPENXML_OK);                // None
    REQUIRE(set_f("J11", "=FILTER(A2:A7,B2:B7=\"South\")") == OPENXML_OK);                         // #CALC!
    REQUIRE(set_f("H40", "=FILTER(A2:A7,B2:B7=\"East\")", true) == OPENXML_OK);                    // blocked by H41 -> #SPILL!

    // UNIQUE (row unique, by_col=TRUE, exactly_once=TRUE, #CALC!) — placed in col N away from J2:L3 spill.
    REQUIRE(set_f("N2", "=UNIQUE(B2:B7)", true) == OPENXML_OK);                                    // East, West, North
    REQUIRE(set_f("N6", "=UNIQUE(A20:D20,TRUE)", true) == OPENXML_OK);                             // k1, k2, k3
    REQUIRE(set_f("N8", "=UNIQUE(B2:B7,FALSE,TRUE)", true) == OPENXML_OK);                         // North
    REQUIRE(set_f("N10", "=UNIQUE(A33:A34,FALSE,TRUE)") == OPENXML_OK);                            // #CALC!

    // NPV (col Q, clear of N6:P6 UNIQUE by_col spill)
    // NPV(0.1, -10000, 3000, 4200, 6800) = 1188.4434123352208
    REQUIRE(set_f("Q2", "=NPV(0.1,-10000,3000,4200,6800)") == OPENXML_OK);
    REQUIRE(set_f("Q3", "=NPV(-1,100,200)") == OPENXML_OK);                                       // #DIV/0!

    // XIRR (col Q)
    // Golden Excel case: 0.3733625335
    REQUIRE(set_f("Q4", "=XIRR(A10:A14,B10:B14)") == OPENXML_OK);
    REQUIRE(set_f("Q5", "=XIRR(A15:A16,B15:B16)") == OPENXML_OK);                                  // -0.2 (negative IRR)
    REQUIRE(set_f("Q6", "=XIRR(A10:A14,B10:B14,0.5)") == OPENXML_OK);                              // custom guess
    REQUIRE(set_f("Q7", "=XIRR(A17:A18,B17:B18)") == OPENXML_OK);                                  // same sign -> #NUM!
    REQUIRE(set_f("Q8", "=XIRR(A15:A16,C17:C18)") == OPENXML_OK);                                  // date before d0 -> #NUM!

    // OOXML _xlfn. / _xlfn._xlws. prefixed dynamic array & lookup names match bare names.
    REQUIRE(set_f("R2", "=_xlfn.XLOOKUP(\"P03\",A2:A7,C2:C7)") == OPENXML_OK);                     // 200
    REQUIRE(set_f("R3", "=_xlfn._xlws.FILTER(A2:A7,B2:B7=\"North\")", true) == OPENXML_OK);        // P04
    REQUIRE(set_f("R4", "=_xlfn.UNIQUE(B2:B7)", true) == OPENXML_OK);                              // East, West, North

    // SUMPRODUCT, double negation, array SEARCH/ISNUMBER/SUBSTITUTE, COUNTIFS array criteria, TEXT, MATCH, ROW
    REQUIRE(set_f("S2", "=SUMPRODUCT(C2:C4,D2:D4)") == OPENXML_OK);                                // 120*80+90*60+200*110=37000
    REQUIRE(set_f("S3", "=SUMPRODUCT(C2:C4,D2:D3)") == OPENXML_OK);                                // mismatch -> #VALUE!
    REQUIRE(set_f("S4", "=SUMPRODUCT(--ISNUMBER(SEARCH(\";\"&A45:A47&\";\",\";\"&SUBSTITUTE(C45,\" \",\"\")&\";\")),--(B45:B47<>\"Done\"))") == OPENXML_OK); // 1
    REQUIRE(set_f("S5", "=SUMPRODUCT(--(COUNTIFS(B2:B7,D45:D47)>0))") == OPENXML_OK);              // East>0, West>0, South=0 -> 2
    REQUIRE(set_f("S6", "=COUNTIF(B2:B7,\"East\")") == OPENXML_OK);                                // 3
    REQUIRE(set_f("S7", "=TEXT(54/146,\"0.0%\")") == OPENXML_OK);                                  // 37.0%
    REQUIRE(set_f("S8", "=TEXT(1234567.895,\"#,##0.00\")") == OPENXML_OK);                         // 1,234,567.90
    REQUIRE(set_f("S9", "=TEXT(-12.3,\"0.00;(0.00);\"\"zero\"\"\")") == OPENXML_OK);               // (12.30)
    REQUIRE(set_f("S10", "=TEXT(45292,\"yyyy-mm-dd\")") == OPENXML_OK);                            // 2024-01-01
    REQUIRE(set_f("S11", "=TEXT(45292.5625,\"hh:mm:ss\")") == OPENXML_OK);                         // 13:30:00
    REQUIRE(set_f("S12", "=INDEX(A2:A7,MATCH(\"North\",B2:B7,0))") == OPENXML_OK);                 // P04
    REQUIRE(set_f("S13", "=ROW()-10") == OPENXML_OK);                                              // 3
    REQUIRE(set_f("S14", "=SUBSTITUTE(\"a b c\",\" \",\"\")") == OPENXML_OK);                      // abc

    // Calculate sheet.
    openxml_cmd_sheet_calculate_t calc{};
    calc.hdr.struct_size = sizeof(calc);
    calc.present_bits[0] = (1u << 0);
    calc.sheet_locator = str("Data");
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

    const std::string xml = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    // SUMIFS
    REQUIRE(cell_v_from_xml(xml, "F2") == "320");
    REQUIRE(cell_v_from_xml(xml, "F3") == "90");
    REQUIRE(cell_v_from_xml(xml, "F4") == "#VALUE!");
    // XLOOKUP
    REQUIRE(cell_v_from_xml(xml, "F5") == "200");
    REQUIRE(cell_v_from_xml(xml, "F6") == "Missing");
    REQUIRE(cell_v_from_xml(xml, "F7") == "#N/A");
    REQUIRE(cell_v_from_xml(xml, "F8") == "Mid");
    REQUIRE(cell_v_from_xml(xml, "F9") == "High");
    REQUIRE(cell_v_from_xml(xml, "F10") == "East");
    REQUIRE(cell_v_from_xml(xml, "F11") == "P05");
    REQUIRE(cell_v_from_xml(xml, "F12") == "High");
    REQUIRE(cell_v_from_xml(xml, "F13") == "2");
    REQUIRE(cell_v_from_xml(xml, "F14") == "20");
    REQUIRE(cell_v_from_xml(xml, "F15") == "150");
    REQUIRE(cell_v_from_xml(xml, "G15") == "100");
    REQUIRE(cell_v_from_xml(xml, "H15") == "50");
    // FILTER
    REQUIRE(cell_v_from_xml(xml, "J2") == "P01");
    REQUIRE(cell_v_from_xml(xml, "K2") == "East");
    REQUIRE(cell_v_from_xml(xml, "L2") == "120");
    REQUIRE(cell_v_from_xml(xml, "J3") == "P03");
    REQUIRE(cell_v_from_xml(xml, "K3") == "East");
    REQUIRE(cell_v_from_xml(xml, "L3") == "200");
    REQUIRE(cell_v_from_xml(xml, "J6") == "P02");
    REQUIRE(cell_v_from_xml(xml, "J7") == "P04");
    REQUIRE(cell_v_from_xml(xml, "J8") == "P06");
    REQUIRE(cell_v_from_xml(xml, "J10") == "None");
    REQUIRE(cell_v_from_xml(xml, "J11") == "#CALC!");
    REQUIRE(cell_v_from_xml(xml, "H40") == "#SPILL!");
    REQUIRE(cell_v_from_xml(xml, "H41") == "BLOCK");
    // UNIQUE
    REQUIRE(cell_v_from_xml(xml, "N2") == "East");
    REQUIRE(cell_v_from_xml(xml, "N3") == "West");
    REQUIRE(cell_v_from_xml(xml, "N4") == "North");
    REQUIRE(cell_v_from_xml(xml, "N6") == "k1");
    REQUIRE(cell_v_from_xml(xml, "O6") == "k2");
    REQUIRE(cell_v_from_xml(xml, "P6") == "k3");
    REQUIRE(cell_v_from_xml(xml, "N8") == "North");
    REQUIRE(cell_v_from_xml(xml, "N10") == "#CALC!");
    // NPV
    REQUIRE(near_double(cell_v_from_xml(xml, "Q2"), 1188.4434123352208, 1e-6));
    REQUIRE(cell_v_from_xml(xml, "Q3") == "#DIV/0!");
    // XIRR
    REQUIRE(near_double(cell_v_from_xml(xml, "Q4"), 0.3733625335, 1e-7));
    REQUIRE(near_double(cell_v_from_xml(xml, "Q5"), -0.2, 1e-6));
    REQUIRE(near_double(cell_v_from_xml(xml, "Q6"), 0.3733625335, 1e-7));
    REQUIRE(cell_v_from_xml(xml, "Q7") == "#NUM!");
    REQUIRE(cell_v_from_xml(xml, "Q8") == "#NUM!");
    // Unknown-function cache preservation + downstream dependency reuse + uncached #NAME?
    REQUIRE(cell_v_from_xml(xml, "M1") == "42.5");
    REQUIRE(cell_v_from_xml(xml, "M2") == "KeepMe");
    REQUIRE(xml.find("r=\"M2\" t=\"str\"") != std::string::npos);
    REQUIRE(cell_v_from_xml(xml, "M3") == "85");
    REQUIRE(cell_v_from_xml(xml, "M4") == "#NAME?");
    // Prefixed _xlfn. / _xlfn._xlws. equivalence
    REQUIRE(cell_v_from_xml(xml, "R2") == "200");
    REQUIRE(cell_v_from_xml(xml, "R3") == "P04");
    REQUIRE(cell_v_from_xml(xml, "R4") == "East");
    REQUIRE(cell_v_from_xml(xml, "R5") == "West");
    REQUIRE(cell_v_from_xml(xml, "R6") == "North");
    // SUMPRODUCT, TEXT, COUNTIF, MATCH, ROW, SUBSTITUTE
    REQUIRE(cell_v_from_xml(xml, "S2") == "37000");
    REQUIRE(cell_v_from_xml(xml, "S3") == "#VALUE!");
    REQUIRE(cell_v_from_xml(xml, "S4") == "1");
    REQUIRE(cell_v_from_xml(xml, "S5") == "2");
    REQUIRE(cell_v_from_xml(xml, "S6") == "3");
    REQUIRE(cell_v_from_xml(xml, "S7") == "37.0%");
    REQUIRE(cell_v_from_xml(xml, "S8") == "1,234,567.90");
    REQUIRE(cell_v_from_xml(xml, "S9") == "(12.30)");
    REQUIRE(cell_v_from_xml(xml, "S10") == "2024-01-01");
    REQUIRE(cell_v_from_xml(xml, "S11") == "13:30:00");
    REQUIRE(cell_v_from_xml(xml, "S12") == "P04");
    REQUIRE(cell_v_from_xml(xml, "S13") == "3");
    REQUIRE(cell_v_from_xml(xml, "S14") == "abc");
    // Dynamic array metadata created
    REQUIRE(read_part_xml(doc.get(), "xl/metadata.xml").find("XLDAPR") != std::string::npos);

    return 0;
}

#ifdef TEST_PROTOCOL
int test_sheet_chart_protocol_parity(openxml_env_t* env) {
    using namespace openxml::protocol;
    constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
    const std::string base = make_chart_and_formula_xlsx();

    for (Encoding enc : formats) {
        DocGuard doc;
        REQUIRE(openxml_doc_open_zip(env, base.data(), base.size(), nullptr, &doc.doc) == OPENXML_OK);

        auto run_w = [&](std::string_view op, std::string_view j) -> int {
            auto wire = transcode(Encoding::Json, enc, j);
            if (!wire) return -1;
            openxml_edit_receipt_t rc{};
            return execute(doc.get(), nullptr, op, enc, *wire, &rc, nullptr);
        };

        REQUIRE(run_w("sheet.add_chart",
            R"({"sheet":"Data","chart_type":"column","title":"ProtoV1","series":[{"name":"Sales","categories":"Data!$A$2:$A$7","values":"Data!$C$2:$C$7"}]})") == OPENXML_OK);
        REQUIRE(run_w("sheet.update_chart_data",
            R"({"sheet":"Data","chart":"Chart 1","title":"ProtoV2","legend":"bottom","series":[{"name":"Sales2","categories":["Q1","Q2","Q3"],"values":[10,20,30]}]})") == OPENXML_OK);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        auto qw = transcode(Encoding::Json, enc, R"({"sheet":"Data","chart":"Chart 1"})");
        REQUIRE(qw);
        openxml_result_t* res{};
        REQUIRE(execute(doc.get(), view, "sheet.inspect_chart", enc, *qw, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt && vt_get_text(vt, 0, "title") == "ProtoV2");
        REQUIRE(vt_get_text(vt, 0, "legend") == "b");
        openxml_result_release(res);
    }
    return 0;
}
#endif

int test_cjk_sheet_formula(openxml_env_t* env) {
    const std::string cjk_name = "\xE6\x95\xB0\xE6\x8D\xAE"; // 数据
    const std::string s1 =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetData><row r=\"1\"><c r=\"A1\"><f>" + cjk_name + "!A1+1</f></c></row></sheetData>"
        "</worksheet>";
    const std::string s2 =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetData><row r=\"1\"><c r=\"A1\"><v>41</v></c></row></sheetData>"
        "</worksheet>";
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
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
         " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets>"
         "<sheet name=\"Main\" sheetId=\"1\" r:id=\"rId1\"/>"
         "<sheet name=\"" + cjk_name + "\" sheetId=\"2\" r:id=\"rId2\"/>"
         "</sheets></workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml", s1},
        {"xl/worksheets/sheet2.xml", s2},
    };
    const std::string base = build_zip(entries);
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, base.data(), base.size(), nullptr, &doc.doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};
    openxml_cmd_sheet_calculate_t calc{};
    calc.hdr.struct_size = sizeof(calc);
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
    REQUIRE(cell_v_from_xml(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml"), "A1") == "42");
    return 0;
}

int test_chart_inplace_cache_population(openxml_env_t* env) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
        R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
        R"(<Override PartName="/xl/drawings/drawing1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawing+xml"/>)"
        R"(<Override PartName="/xl/charts/chart1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.chart+xml"/>)"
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
        R"(</Relationships>)";
    const std::string s1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<sheetData>)"
        R"(<row r="1"><c r="A1" t="inlineStr"><is><t>Cat</t></is></c><c r="B1" t="inlineStr"><is><t>Old</t></is></c><c r="C1" t="inlineStr"><is><t>New</t></is></c></row>)"
        R"(<row r="2"><c r="A2" t="inlineStr"><is><t>K1</t></is></c><c r="B2"><v>2</v></c><c r="C2"><v>4</v></c></row>)"
        R"(<row r="3"><c r="A3" t="inlineStr"><is><t>K2</t></is></c><c r="B3"><v>5</v></c><c r="C3"><v>9</v></c></row>)"
        R"(</sheetData><drawing r:id="rId1"/></worksheet>)";
    const std::string s1_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing" Target="../drawings/drawing1.xml"/>)"
        R"(</Relationships>)";
    const std::string drw =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<xdr:wsDr xmlns:xdr="http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<xdr:twoCellAnchor><xdr:from><xdr:col>0</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>5</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>5</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>15</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>)"
        R"(<xdr:graphicFrame><xdr:nvGraphicFramePr><xdr:cNvPr id="2" name="Target"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/></xdr:xfrm><a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/chart"><c:chart r:id="rId1"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor></xdr:wsDr>)";
    const std::string drw_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart" Target="../charts/chart1.xml"/>)"
        R"(</Relationships>)";
    const std::string chart1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<c:chartSpace xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<c:style val="10"/><c:chart><c:plotArea><c:layout/><c:lineChart><c:grouping val="standard"/>)"
        R"(<c:ser><c:idx val="0"/><c:order val="0"/><c:tx><c:v>Target</c:v></c:tx><c:marker><c:symbol val="none"/></c:marker>)"
        R"(<c:cat><c:strRef><c:f>Data!$A$2:$A$3</c:f><c:strCache><c:ptCount val="2"/><c:pt idx="0"><c:v>K1</c:v></c:pt><c:pt idx="1"><c:v>K2</c:v></c:pt></c:strCache></c:strRef></c:cat>)"
        R"(<c:val><c:numRef><c:f>Data!$B$2:$B$3</c:f><c:numCache><c:formatCode>General</c:formatCode><c:ptCount val="2"/><c:pt idx="0"><c:v>2</c:v></c:pt><c:pt idx="1"><c:v>5</c:v></c:pt></c:numCache></c:numRef></c:val></c:ser>)"
        R"(<c:axId val="50010001"/><c:axId val="50010002"/></c:lineChart>)"
        R"(<c:catAx><c:axId val="50010001"/><c:scaling><c:orientation val="minMax"/></c:scaling><c:axPos val="b"/><c:crossAx val="50010002"/></c:catAx>)"
        R"(<c:valAx><c:axId val="50010002"/><c:scaling><c:orientation val="minMax"/></c:scaling><c:axPos val="l"/><c:crossAx val="50010001"/></c:valAx>)"
        R"(</c:plotArea></c:chart></c:chartSpace>)";
    const std::string z = build_zip({
        {"[Content_Types].xml", ct}, {"_rels/.rels", root_rels}, {"xl/workbook.xml", wb},
        {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/worksheets/sheet1.xml", s1},
        {"xl/worksheets/_rels/sheet1.xml.rels", s1_rels}, {"xl/drawings/drawing1.xml", drw},
        {"xl/drawings/_rels/drawing1.xml.rels", drw_rels}, {"xl/charts/chart1.xml", chart1},
    });
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &doc.doc) == OPENXML_OK);

    VtBuf ser;
    uint32_t root = ser.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
    uint32_t s0 = ser.add(root, OPENXML_VALUE_KIND_OBJECT, {});
    ser.add(s0, OPENXML_VALUE_KIND_TEXT, "name", "Target");
    ser.add(s0, OPENXML_VALUE_KIND_TEXT, "categories", "Data!$A$2:$A$3");
    ser.add(s0, OPENXML_VALUE_KIND_TEXT, "values", "Data!$C$2:$C$3");

    openxml_cmd_sheet_update_chart_data_t upd{};
    upd.hdr.struct_size = sizeof(upd);
    upd.present_bits[0] = (1u << 0) | (1u << 6);
    upd.sheet_locator = str("Data");
    upd.chart_locator = str("chart:0");
    upd.series = ser.ptr();
    openxml_edit_receipt_t rc{};
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA, &upd, &rc, nullptr) == OPENXML_OK);
    const std::string c1 = read_part_xml(doc.get(), "xl/charts/chart1.xml");
    REQUIRE(c1.find(R"(<c:style val="10"/>)") != std::string::npos);
    REQUIRE(c1.find(R"(<c:axId val="50010001"/>)") != std::string::npos);
    REQUIRE(c1.find(R"(<c:formatCode>General</c:formatCode>)") != std::string::npos);
    REQUIRE(c1.find("<c:strCache>") != std::string::npos);
    REQUIRE(c1.find("<c:numCache>") != std::string::npos);
    REQUIRE(c1.find("<c:f>Data!$C$2:$C$3</c:f>") != std::string::npos);
    REQUIRE(c1.find(R"(<c:pt idx="0"><c:v>4</c:v></c:pt>)") != std::string::npos);
    REQUIRE(c1.find(R"(<c:pt idx="1"><c:v>9</c:v></c:pt>)") != std::string::npos);
    openxml_validation_report_t rep{};
    REQUIRE(openxml_doc_validate(doc.get(), nullptr, &rep, nullptr, 0, nullptr) == OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    return 0;
}

} // namespace

int test_sheet_chart_formula_ext() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_sheet_chart_symmetry(env->get()));
    REQUIRE(!test_formula_extensions_and_unknown_cache(env->get()));
    REQUIRE(!test_cjk_sheet_formula(env->get()));
    REQUIRE(!test_chart_inplace_cache_population(env->get()));
#ifdef TEST_PROTOCOL
    REQUIRE(!test_sheet_chart_protocol_parity(env->get()));
#endif
    return 0;
}

#endif // OPENXML_ENABLE_SHEET
