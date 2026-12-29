/**
 * @file SheetCellsFormatting.cpp
 * @brief Regression tests for worksheet cell operations, streaming I/O, and deduplicated formatting.
 */

#if OPENXML_ENABLE_SHEET

#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_cells_fmt:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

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

std::string make_minimal_xlsx(bool include_styles) {
    std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
        R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)";
    if (include_styles) {
        ct += R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)";
    }
    ct += "</Types>";

    std::string rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
        R"(</Relationships>)";

    std::string wb =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets>)"
        R"(</workbook>)";

    std::string wb_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)";
    if (include_styles) {
        wb_rels += R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)";
    }
    wb_rels += "</Relationships>";

    std::string sheet1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<sheetData/>)"
        R"(</worksheet>)";

    std::vector<ZipEntry> entries{
        {"[Content_Types].xml", ct},
        {"_rels/.rels", rels},
        {"xl/workbook.xml", wb},
        {"xl/_rels/workbook.xml.rels", wb_rels},
        {"xl/worksheets/sheet1.xml", sheet1},
    };
    if (include_styles) {
        std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellXfs>)"
            R"(</styleSheet>)";
        entries.push_back({"xl/styles.xml", styles});
    }
    return build_zip(entries);
}

int open_xlsx(openxml_env_t* env, const std::string& bytes, openxml_doc_t** out_doc) {
    return openxml_doc_open_zip(env, bytes.data(), bytes.size(), nullptr, out_doc);
}

std::string read_part_xml(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view)) return {};
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_cmd_package_read_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri = str(uri);
    openxml_result_t* res{};
    if (openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr)) return {};
    const auto* val = openxml_result_as_value(res);
    std::string out;
    if (val) {
        const auto* nodes = static_cast<const openxml_value_node_t*>(val->nodes.ptr);
        const std::string_view pool(val->utf8_pool.ptr, val->utf8_pool.byte_len);
        for (uint64_t i = 0; i < val->nodes.len; ++i) {
            const auto key = pool.substr(nodes[i].key_offset, nodes[i].key_len);
            if (key == "xml" && nodes[i].kind == OPENXML_VALUE_KIND_TEXT) {
                out.assign(pool.substr(nodes[i].text_offset, nodes[i].text_len));
                break;
            }
        }
    }
    openxml_result_release(res);
    return out;
}

#ifdef TEST_PROTOCOL
int exec_json_edit(openxml_doc_t* doc, std::string_view wire_name, std::string_view json, openxml_edit_receipt_t& rc) {
    openxml_error_t* err{};
    int code = openxml::protocol::execute(doc, nullptr, wire_name, openxml::protocol::Encoding::Json, json, &rc, &err);
    if (err) openxml_error_release(err);
    return code;
}

int exec_json_query(openxml_doc_t* doc, std::string_view wire_name, std::string_view json,
                    std::optional<openxml::protocol::JsonValue>& out_val) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view)) return OPENXML_ERR_INVALID_ARGUMENT;
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_result_t* res{};
    openxml_error_t* err{};
    int code = openxml::protocol::execute(doc, view, wire_name, openxml::protocol::Encoding::Json, json, &res, &err);
    if (err) openxml_error_release(err);
    if (code) return code;
    const auto* val = openxml_result_as_value(res);
    if (!val) {
        openxml_result_release(res);
        return OPENXML_ERR_INVALID_ARGUMENT;
    }
    // Reconstruct JsonValue from value tree.
    const auto* nodes = static_cast<const openxml_value_node_t*>(val->nodes.ptr);
    const std::string_view pool(val->utf8_pool.ptr, val->utf8_pool.byte_len);
    std::vector<openxml::protocol::JsonValue> built(static_cast<size_t>(val->nodes.len));
    for (size_t i = 0; i < built.size(); ++i) {
        switch (nodes[i].kind) {
        case OPENXML_VALUE_KIND_OBJECT: built[i] = openxml::protocol::JsonValue::MakeObject(); break;
        case OPENXML_VALUE_KIND_ARRAY: built[i] = openxml::protocol::JsonValue::MakeArray(); break;
        case OPENXML_VALUE_KIND_TEXT: built[i] = openxml::protocol::JsonValue(std::string(pool.substr(nodes[i].text_offset, nodes[i].text_len))); break;
        case OPENXML_VALUE_KIND_INTEGER: built[i] = openxml::protocol::JsonValue(static_cast<int64_t>(nodes[i].integer_value)); break;
        case OPENXML_VALUE_KIND_NUMBER: built[i] = openxml::protocol::JsonValue(nodes[i].number_value); break;
        case OPENXML_VALUE_KIND_BOOL: built[i] = openxml::protocol::JsonValue(nodes[i].integer_value != 0); break;
        default: built[i] = openxml::protocol::JsonValue(nullptr); break;
        }
    }
    for (size_t i = built.size(); i-- > 1;) {
        const uint32_t p = nodes[i].parent_idx;
        if (nodes[p].kind == OPENXML_VALUE_KIND_OBJECT) {
            built[p].Set(std::string(pool.substr(nodes[i].key_offset, nodes[i].key_len)), std::move(built[i]));
        } else if (nodes[p].kind == OPENXML_VALUE_KIND_ARRAY) {
            built[p].AsArrayPtr()->push_back(std::move(built[i]));
        }
    }
    // Reverse arrays because we inserted from back to front.
    auto fix_arrays = [](auto& self, openxml::protocol::JsonValue& v) -> void {
        if (auto* arr = v.AsArrayPtr()) {
            std::reverse(arr->begin(), arr->end());
            for (auto& el : *arr) self(self, el);
        } else if (auto* obj = v.AsObjectPtr()) {
            for (auto& [k, el] : *obj) self(self, el);
        }
    };
    fix_arrays(fix_arrays, built[0]);
    out_val = std::move(built[0]);
    openxml_result_release(res);
    return OPENXML_OK;
}
#endif

int test_formatting_and_dedup(openxml_env_t* env) {
#ifdef TEST_PROTOCOL
    // Test automatic xl/styles.xml creation on workbook without styles.xml.
    const std::string zip = make_minimal_xlsx(false);
    openxml_doc_t* raw_doc{};
    REQUIRE(open_xlsx(env, zip, &raw_doc) == OPENXML_OK);
    openxml::fluent::Document doc(raw_doc, openxml_doc_release);

    openxml_edit_receipt_t rc{};
    const char* style_json = R"({
        "range": "A1:C4",
        "style": {
            "font": {"name": "Arial", "size": 12, "bold": true, "color": "#112233"},
            "fill": {"color": "#FFEECC", "pattern": "solid"},
            "border": {"style": "thin", "color": "#000000"},
            "alignment": {"horizontal": "center", "wrap_text": true},
            "number_format": "$#,##0.00"
        }
    })";
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_style", style_json, rc) == OPENXML_OK);
    REQUIRE(rc.changed == 12);

    // Re-applying identical style to D1:D4 must reuse the exact same xf_id (no xf bloat).
    const char* style_json_2 = R"({
        "range": "D1:D4",
        "style": {
            "font": {"name": "Arial", "size": 12, "bold": true, "color": "FF112233"},
            "fill": {"color": "FFFFEECC", "pattern": "solid"},
            "border": {"style": "thin", "color": "FF000000"},
            "alignment": {"horizontal": "center", "wrap_text": true},
            "number_format": "$#,##0.00"
        }
    })";
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_style", style_json_2, rc) == OPENXML_OK);
    REQUIRE(rc.changed == 4);

    // Inspect workbook styles: must have exactly 2 xfs (default 0 + 1 deduplicated style).
    std::optional<openxml::protocol::JsonValue> inspected;
    REQUIRE(exec_json_query(doc.get(), "sheet.inspect_styles", R"({"scope":"workbook"})", inspected) == OPENXML_OK);
    REQUIRE(inspected && inspected->Find("styles") && inspected->Find("styles")->AsArrayPtr() && inspected->Find("styles")->AsArrayPtr()->size() == 2);
    const auto& s1 = (*inspected->Find("styles")->AsArrayPtr())[1];
    REQUIRE(s1.Find("xf_id")->AsInt() == 1);
    REQUIRE(s1.Find("font_name")->AsString() == "Arial");
    REQUIRE(s1.Find("bold")->AsBool() == true);
    REQUIRE(s1.Find("num_fmt_code")->AsString() == "$#,##0.00");

    // Range inspect (dense) across A1:D2 -> all xf_id == 1.
    REQUIRE(exec_json_query(doc.get(), "sheet.inspect_styles",
                            R"({"scope":"range","range":"A1:D2"})", inspected) == OPENXML_OK);
    const auto* sids = inspected->Find("style_ids");
    REQUIRE(sids && sids->AsArrayPtr() && sids->AsArrayPtr()->size() == 2);
    const auto* sids_r0 = (*sids->AsArrayPtr())[0].AsArrayPtr();
    REQUIRE(sids_r0 && sids_r0->size() == 4);
    REQUIRE((*sids_r0)[0].AsInt() == 1);
    REQUIRE((*sids_r0)[3].AsInt() == 1);

    // Range inspect (sparse).
    REQUIRE(exec_json_query(doc.get(), "sheet.inspect_styles",
                            R"({"scope":"range","range":"A1:B1","sparse":true})", inspected) == OPENXML_OK);
    REQUIRE(inspected->Find("cells") && inspected->Find("cells")->AsArrayPtr() && inspected->Find("cells")->AsArrayPtr()->size() == 2);

    // Set number format on A2:C4 -> creates 1 new xf (xf_id == 2) preserving existing font/fill/border.
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_number_format",
                           R"({"range":"A2:C4","format_code":"0.00%"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 9);

    REQUIRE(exec_json_query(doc.get(), "sheet.inspect_styles", R"({"scope":"workbook"})", inspected) == OPENXML_OK);
    REQUIRE(inspected->Find("styles")->AsArrayPtr()->size() == 3);
    REQUIRE((*inspected->Find("styles")->AsArrayPtr())[2].Find("num_fmt_code")->AsString() == "0.00%");
    REQUIRE((*inspected->Find("styles")->AsArrayPtr())[2].Find("font_name")->AsString() == "Arial");

    // Save ZIP and reopen -> verify styles.xml and worksheet cells survive roundtrip.
    openxml_blob_lease_t* saved{};
    REQUIRE(openxml_doc_save_zip(doc.get(), &saved, nullptr) == OPENXML_OK);
    const void* saved_ptr{};
    uint64_t saved_len{};
    REQUIRE(openxml_blob_data(saved, &saved_ptr, &saved_len) == OPENXML_OK && saved_ptr && saved_len);
    const std::string saved_bytes(static_cast<const char*>(saved_ptr), static_cast<size_t>(saved_len));
    openxml_blob_release(saved);

    openxml_doc_t* reopened_raw{};
    REQUIRE(open_xlsx(env, saved_bytes, &reopened_raw) == OPENXML_OK);
    openxml::fluent::Document reopened(reopened_raw, openxml_doc_release);
    REQUIRE(exec_json_query(reopened.get(), "sheet.inspect_styles", R"({"scope":"workbook"})", inspected) == OPENXML_OK);
    REQUIRE(inspected->Find("styles")->AsArrayPtr()->size() == 3);
#else
    (void)env;
#endif
    return 0;
}

int test_merge_move_hyperlink(openxml_env_t* env) {
#ifdef TEST_PROTOCOL
    const std::string zip = make_minimal_xlsx(true);
    openxml_doc_t* raw_doc{};
    REQUIRE(open_xlsx(env, zip, &raw_doc) == OPENXML_OK);
    openxml::fluent::Document doc(raw_doc, openxml_doc_release);

    openxml_edit_receipt_t rc{};
    // Merge A1:B2
    REQUIRE(exec_json_edit(doc.get(), "sheet.merge_cells", R"({"range":"A1:B2"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 1);
    // Idempotent repeat
    REQUIRE(exec_json_edit(doc.get(), "sheet.merge_cells", R"({"range":"A1:B2"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 0);
    // Partial overlap conflict
    REQUIRE(exec_json_edit(doc.get(), "sheet.merge_cells", R"({"range":"B2:C3"})", rc) == OPENXML_ERR_TX_CONFLICT);
    // Exact unmerge miss
    REQUIRE(exec_json_edit(doc.get(), "sheet.unmerge_cells", R"({"range":"A1:C2","kind":"exact"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 0);
    // Intersect unmerge hit
    REQUIRE(exec_json_edit(doc.get(), "sheet.unmerge_cells", R"({"range":"B2:C3","kind":"intersect"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 1);
    REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("mergeCell") == std::string::npos);

    // Move range with overlap + formula shift
    REQUIRE(exec_json_edit(doc.get(), "sheet.append_rows", R"({"values":[[10,20],[30,40]]})", rc) == OPENXML_OK);
    REQUIRE(exec_json_edit(doc.get(), "sheet.move_range", R"({"source":"A1:B2","destination":"B2:C3"})", rc) == OPENXML_OK);
    std::optional<openxml::protocol::JsonValue> range_val;
    REQUIRE(exec_json_query(doc.get(), "sheet.read_range", R"({"range":"A1:C3"})", range_val) == OPENXML_OK);
    const auto& rows = *range_val->Find("rows")->AsArrayPtr();
    REQUIRE((*rows[0].AsArrayPtr())[0].IsNull());
    REQUIRE((*rows[1].AsArrayPtr())[1].AsDouble() == 10.0);
    REQUIRE((*rows[1].AsArrayPtr())[2].AsDouble() == 20.0);
    REQUIRE((*rows[2].AsArrayPtr())[1].AsDouble() == 30.0);
    REQUIRE((*rows[2].AsArrayPtr())[2].AsDouble() == 40.0);

    // External hyperlink + worksheet rels creation
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_hyperlink",
                           R"({"cell":"A1","url":"https://example.com","display_text":"Example","tooltip":"Visit"})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 1);
    const std::string ws_xml = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    REQUIRE(ws_xml.find("<hyperlinks>") != std::string::npos);
    REQUIRE(ws_xml.find("r:id=\"rId1\"") != std::string::npos);
    const std::string rels_xml = read_part_xml(doc.get(), "xl/worksheets/_rels/sheet1.xml.rels");
    REQUIRE(rels_xml.find("https://example.com") != std::string::npos);

    // Reject unsafe scheme
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_hyperlink",
                           R"JSON({"cell":"A2","url":"javascript:alert(1)"})JSON", rc) == OPENXML_ERR_INVALID_ARGUMENT);

    // Internal hyperlink
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_hyperlink",
                           R"({"cell":"A2","target_sheet":"Sheet1","target_ref":"C3"})", rc) == OPENXML_OK);
    REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("location=\"Sheet1!C3\"") != std::string::npos);

    // Clear hyperlink
    REQUIRE(exec_json_edit(doc.get(), "sheet.set_hyperlink", R"({"cell":"A1"})", rc) == OPENXML_OK);
    REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("ref=\"A1\"") == std::string::npos);
#else
    (void)env;
#endif
    return 0;
}

int test_template_replace_stream_tx(openxml_env_t* env) {
#ifdef TEST_PROTOCOL
    const std::string zip = make_minimal_xlsx(true);
    openxml_doc_t* raw_doc{};
    REQUIRE(open_xlsx(env, zip, &raw_doc) == OPENXML_OK);
    openxml::fluent::Document doc(raw_doc, openxml_doc_release);

    openxml_edit_receipt_t rc{};
    REQUIRE(exec_json_edit(doc.get(), "sheet.append_rows",
                           R"({"values":[["Hello {{name}}","Tag"],["{{items.sku}}","{{items.qty}}"]]})", rc) == OPENXML_OK);

    // Fill template (scalar + table expansion)
    REQUIRE(exec_json_edit(doc.get(), "sheet.fill_template",
                           R"({"data":{"name":"Gemini"},"tables":{"items":[{"sku":"SKU-1","qty":5},{"sku":"SKU-2","qty":8}]}})", rc) == OPENXML_OK);
    REQUIRE(rc.changed >= 4);

    std::optional<openxml::protocol::JsonValue> range_val;
    REQUIRE(exec_json_query(doc.get(), "sheet.read_range", R"({"range":"A1:B3"})", range_val) == OPENXML_OK);
    const auto& rows = *range_val->Find("rows")->AsArrayPtr();
    REQUIRE((*rows[0].AsArrayPtr())[0].AsString() == "Hello Gemini");
    REQUIRE((*rows[1].AsArrayPtr())[0].AsString() == "SKU-1");
    REQUIRE((*rows[1].AsArrayPtr())[1].AsString() == "5");
    REQUIRE((*rows[2].AsArrayPtr())[0].AsString() == "SKU-2");
    REQUIRE((*rows[2].AsArrayPtr())[1].AsString() == "8");

    // Replace text (case-insensitive + max_replacements)
    REQUIRE(exec_json_edit(doc.get(), "sheet.replace_text",
                           R"({"old":"sku","new":"ITEM","match_case":false,"max_replacements":1})", rc) == OPENXML_OK);
    REQUIRE(rc.changed == 1);
    REQUIRE(exec_json_query(doc.get(), "sheet.read_range", R"({"range":"A2:A3"})", range_val) == OPENXML_OK);
    REQUIRE((*(*range_val->Find("rows")->AsArrayPtr())[0].AsArrayPtr())[0].AsString() == "ITEM-1");
    REQUIRE((*(*range_val->Find("rows")->AsArrayPtr())[1].AsArrayPtr())[0].AsString() == "SKU-2");

#if !defined(__wasm__)
    // Stream write & stream read roundtrip + overwrite conflict + pagination + security limit
    const auto tmp_path = std::filesystem::temp_directory_path() / "ox_stream_sheet_test.xlsx";
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);
    std::string escaped_path = tmp_path.string();
    std::string json_path;
    for (char c : escaped_path) {
        if (c == '\\' || c == '"') json_path.push_back('\\');
        json_path.push_back(c);
    }

    const std::string sw_json =
        std::string(R"({"path":")") + json_path +
        R"(","string_storage":"shared","overwrite":false,"styles":{"hdr":{"font":{"bold":true},"number_format":"0.00"}},"sheets":[{"name":"Data","rows":[[{"value":"Name","style":"hdr"},{"value":"Score","style":"hdr"}],["Alice",95.5],["Bob",88],["Carol",91]]}]})";
    REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", sw_json, rc) == OPENXML_OK);
    REQUIRE(rc.changed == 4);

    // Overwrite=false on existing file -> conflict
    REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", sw_json, rc) == OPENXML_ERR_TX_CONFLICT);

    // Stream read with pagination: start_row=2 (0-based 1), max_rows=2 -> Alice & Bob, truncated=true
    const std::string sr_json =
        std::string(R"({"path":")") + json_path + R"(","sheet":"Data","start_row":2,"max_rows":2})";
    std::optional<openxml::protocol::JsonValue> sr_val;
    REQUIRE(exec_json_query(doc.get(), "sheet.stream_read", sr_json, sr_val) == OPENXML_OK);
    REQUIRE(sr_val->Find("sheet")->AsString() == "Data");
    REQUIRE(sr_val->Find("truncated")->AsBool() == true);
    const auto& srows = *sr_val->Find("rows")->AsArrayPtr();
    REQUIRE(srows.size() == 2);
    REQUIRE(srows[0].Find("row")->AsInt() == 2);
    REQUIRE((*srows[0].Find("cells")->AsArrayPtr())[0].Find("value")->AsString() == "Alice");
    REQUIRE((*srows[0].Find("cells")->AsArrayPtr())[1].Find("value")->AsDouble() == 95.5);
    REQUIRE((*srows[1].Find("cells")->AsArrayPtr())[0].Find("value")->AsString() == "Bob");

    // Stream read security limit
    const std::string sr_lim =
        std::string(R"({"path":")") + json_path + R"(","max_archive_bytes":16})";
    REQUIRE(exec_json_query(doc.get(), "sheet.stream_read", sr_lim, sr_val) == OPENXML_ERR_SECURITY_LIMIT);

    // Verify stream-written file opens cleanly as a standard OPC package.
    {
        std::ifstream ifs(tmp_path, std::ios::binary);
        std::string file_bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        openxml_doc_t* opened_raw{};
        REQUIRE(open_xlsx(env, file_bytes, &opened_raw) == OPENXML_OK);
        openxml_doc_release(opened_raw);
    }

    // Explicit transaction rejects sheet.stream_write before touching target or revision.
    {
        const std::string sentinel = "KEEP_ORIGINAL_EXPORT_TARGET";
        {
            std::ofstream ofs(tmp_path, std::ios::binary);
            ofs.write(sentinel.data(), static_cast<std::streamsize>(sentinel.size()));
        }
        uint32_t st{};
        uint64_t rev_before{};
        openxml_doc_state(doc.get(), &st, &rev_before);
        openxml_tx_t* etx{};
        REQUIRE(openxml_tx_begin(doc.get(), nullptr, &etx) == OPENXML_OK);
        const std::string p_str = tmp_path.string();
        openxml_value_node_t nodes[5]{};
        std::string pool;
        auto add_str = [&](std::string_view s) {
            uint32_t off = static_cast<uint32_t>(pool.size());
            pool.append(s);
            return std::pair<uint32_t, uint32_t>{off, static_cast<uint32_t>(s.size())};
        };
        nodes[0].parent_idx = UINT32_MAX;
        nodes[0].kind = OPENXML_VALUE_KIND_ARRAY;
        nodes[1].parent_idx = 0;
        nodes[1].kind = OPENXML_VALUE_KIND_OBJECT;
        auto [k_name, kl_name] = add_str("name");
        auto [t_name, tl_name] = add_str("Data");
        nodes[2].parent_idx = 1;
        nodes[2].kind = OPENXML_VALUE_KIND_TEXT;
        nodes[2].key_offset = k_name;
        nodes[2].key_len = kl_name;
        nodes[2].text_offset = t_name;
        nodes[2].text_len = tl_name;
        auto [k_rows, kl_rows] = add_str("rows");
        nodes[3].parent_idx = 1;
        nodes[3].kind = OPENXML_VALUE_KIND_ARRAY;
        nodes[3].key_offset = k_rows;
        nodes[3].key_len = kl_rows;
        nodes[4].parent_idx = 3;
        nodes[4].kind = OPENXML_VALUE_KIND_ARRAY;
        openxml_value_tree_t sheets_tree{};
        sheets_tree.nodes.ptr = nodes;
        sheets_tree.nodes.len = 5;
        sheets_tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        sheets_tree.utf8_pool = str(pool);
        openxml_cmd_sheet_stream_write_t sw_req{};
        sw_req.hdr.struct_size = sizeof(sw_req);
        sw_req.present_bits[0] = UINT64_C(1) << 2;
        sw_req.path = str(p_str);
        sw_req.sheets = &sheets_tree;
        sw_req.overwrite = OPENXML_TRIBOOL_YES;
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(doc.get(), etx, OPENXML_OP_SHEET_CELLS_STREAM_WRITE,
                                 &sw_req, &rc, &err) == OPENXML_ERR_TX_CONFLICT);
        if (err) openxml_error_release(err);
        REQUIRE(openxml_tx_rollback(etx) == OPENXML_OK);
        openxml_tx_release(etx);
        uint64_t rev_after{};
        openxml_doc_state(doc.get(), &st, &rev_after);
        REQUIRE(rev_after == rev_before);
        std::ifstream ifs(tmp_path, std::ios::binary);
        std::string disk((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        REQUIRE(disk == sentinel);
    }

    // FlightRecorder replay consumes recorded stream_write result without rewriting disk target.
    for (const char* ow : {"false", "true"}) {
        const auto replay_path = std::filesystem::temp_directory_path() / "ox_stream_replay_test.xlsx";
        std::filesystem::remove(replay_path, ec);
        std::string r_json_path;
        for (char c : replay_path.string()) {
            if (c == '\\' || c == '"') r_json_path.push_back('\\');
            r_json_path.push_back(c);
        }
        openxml_env_t* renv{};
        REQUIRE(openxml_env_create(nullptr, &renv) == OPENXML_OK);
        REQUIRE(openxml_env_record(renv, 1) == OPENXML_OK);
        openxml_doc_t* rdoc_raw{};
        REQUIRE(open_xlsx(renv, make_minimal_xlsx(true), &rdoc_raw) == OPENXML_OK);
        {
            openxml::fluent::Document rdoc(rdoc_raw, openxml_doc_release);
            const std::string sw_rec = std::string(R"({"path":")") + r_json_path +
                R"(","overwrite":)" + ow + R"(,"sheets":[{"name":"Data","rows":[["ok"]]}]})";
            REQUIRE(exec_json_edit(rdoc.get(), "sheet.stream_write", sw_rec, rc) == OPENXML_OK);
            const std::string sentinel = "REPLAY_SENTINEL_MUST_NOT_CHANGE";
            {
                std::ofstream ofs(replay_path, std::ios::binary);
                ofs.write(sentinel.data(), static_cast<std::streamsize>(sentinel.size()));
            }
            openxml_doc_t* replayed{};
            REQUIRE(openxml_doc_replay(rdoc.get(), &replayed) == OPENXML_OK && replayed);
            openxml_doc_release(replayed);
            std::ifstream ifs(replay_path, std::ios::binary);
            std::string disk((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            REQUIRE(disk == sentinel);
            std::filesystem::remove(replay_path, ec);
        }
        REQUIRE(openxml_env_destroy(renv) == OPENXML_OK);
    }

    // Wide-integer coordinate bounds (reject 0, max+1, 2^32, 2^32+1; accept max).
    {
        const auto bound_path = std::filesystem::temp_directory_path() / "ox_stream_bounds_test.xlsx";
        std::string b_json_path;
        for (char c : bound_path.string()) {
            if (c == '\\' || c == '"') b_json_path.push_back('\\');
            b_json_path.push_back(c);
        }
        const char* bad_coords[] = {
            R"([{"row":0,"cells":["x"]}])",
            R"([{"row":1048577,"cells":["x"]}])",
            R"([{"row":4294967297,"cells":["x"]}])",
            R"([{"row":1,"cells":[{"value":"x","col":0}]}])",
            R"([{"row":1,"cells":[{"value":"x","col":16385}]}])",
            R"([{"row":1,"cells":[{"value":"x","col":4294967296}]}])",
        };
        for (const char* rows_json : bad_coords) {
            std::filesystem::remove(bound_path, ec);
            const std::string req = std::string(R"({"path":")") + b_json_path +
                R"(","overwrite":true,"sheets":[{"name":"B","rows":)" + rows_json + "}]}";
            REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", req, rc) == OPENXML_ERR_INVALID_ARGUMENT);
            REQUIRE(!std::filesystem::exists(bound_path));
        }
        const std::string max_req = std::string(R"({"path":")") + b_json_path +
            R"(","overwrite":true,"sheets":[{"name":"B","rows":[{"row":1048576,"cells":[{"value":"end","col":16384}]}]}]})";
        REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", max_req, rc) == OPENXML_OK);
        {
            std::ifstream ifs(bound_path, std::ios::binary);
            std::string file_bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            openxml_doc_t* opened_raw{};
            REQUIRE(open_xlsx(env, file_bytes, &opened_raw) == OPENXML_OK);
            REQUIRE(read_part_xml(opened_raw, "xl/worksheets/sheet1.xml").find("r=\"XFD1048576\"") != std::string::npos);
            openxml_doc_release(opened_raw);
        }
        std::filesystem::remove(bound_path, ec);
    }

    // 2,000-row stream_write with unique/repeated strings & styles verifying exact order and readback.
    {
        const auto large_path = std::filesystem::temp_directory_path() / "ox_stream_large_shared.xlsx";
        std::filesystem::remove(large_path, ec);
        std::string l_json_path;
        for (char c : large_path.string()) {
            if (c == '\\' || c == '"') l_json_path.push_back('\\');
            l_json_path.push_back(c);
        }
        std::string req = std::string(R"({"path":")") + l_json_path +
            R"(","string_storage":"shared","overwrite":true,"styles":{"hdr":{"font":{"bold":true}}},"sheets":[{"name":"Big","rows":[)";
        for (int r = 0; r < 2000; ++r) {
            if (r) req += ",";
            req += "[";
            req += (r % 2 == 0)
                ? (R"({"value":"uniq_)"+ std::to_string(r) + R"(","style":"hdr"})")
                : (R"("rep_)" + std::to_string(r % 17) + R"(")");
            req += "," + std::to_string(r) + "]";
        }
        req += "]}]}";
        REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", req, rc) == OPENXML_OK);
        REQUIRE(rc.changed == 2000);
        {
            std::ifstream ifs(large_path, std::ios::binary);
            std::string file_bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            openxml_doc_t* opened_raw{};
            REQUIRE(open_xlsx(env, file_bytes, &opened_raw) == OPENXML_OK);
            const std::string sst = read_part_xml(opened_raw, "xl/sharedStrings.xml");
            const std::string ws = read_part_xml(opened_raw, "xl/worksheets/sheet1.xml");
            REQUIRE(sst.find("<si><t>uniq_0</t></si>") != std::string::npos);
            REQUIRE(sst.find("<si><t>rep_1</t></si>") != std::string::npos);
            REQUIRE(sst.find("<si><t>uniq_1998</t></si>") != std::string::npos);
            REQUIRE(ws.find("<c r=\"A1\" s=\"1\" t=\"s\"><v>0</v></c>") != std::string::npos);
            REQUIRE(ws.find("<c r=\"B2000\"><v>1999</v></c>") != std::string::npos);
            openxml_doc_release(opened_raw);
        }

        // overwrite=false preserves existing file with OPENXML_ERR_TX_CONFLICT.
        {
            const std::string overwrite_no = std::string(R"({"path":")") + l_json_path +
                R"(","overwrite":false,"sheets":[{"name":"Nope","rows":[["should_not_write"]]}]})";
            REQUIRE(exec_json_edit(doc.get(), "sheet.stream_write", overwrite_no, rc) == OPENXML_ERR_TX_CONFLICT);
        }

        // Chunked stream_read at limit=1, limit=100, limit=0, start_row0, max_part_bytes, max_row_bytes.
        auto run_sread = [&](const std::string& args, std::string& out_json) -> int32_t {
            openxml_view_t* v{};
            if (openxml_view_acquire(doc.get(), &v) != OPENXML_OK) return -1;
            const int32_t r = openxml::protocol::execute_encoded(
                doc.get(), v, "sheet.stream_read", openxml::protocol::Encoding::Json, args, out_json);
            openxml_view_release(v);
            return r;
        };
        std::string sr_out;
        REQUIRE(run_sread(std::string(R"({"path":")") + l_json_path + R"(","limit":1})", sr_out) == OPENXML_OK);
        REQUIRE(sr_out.find("\"truncated\":true") != std::string::npos && sr_out.find("uniq_0") != std::string::npos);
        REQUIRE(sr_out.find("rep_1") == std::string::npos);

        REQUIRE(run_sread(std::string(R"({"path":")") + l_json_path + R"(","start_row":11,"limit":100})", sr_out) == OPENXML_OK);
        REQUIRE(sr_out.find("\"truncated\":true") != std::string::npos && sr_out.find("uniq_10") != std::string::npos);
        REQUIRE(sr_out.find("uniq_110") == std::string::npos);

        REQUIRE(run_sread(std::string(R"({"path":")") + l_json_path + R"(","limit":0})", sr_out) == OPENXML_OK);
        REQUIRE(sr_out.find("\"truncated\":false") != std::string::npos && sr_out.find("uniq_1998") != std::string::npos);

        REQUIRE(run_sread(std::string(R"({"path":")") + l_json_path + R"(","max_part_bytes":1024})", sr_out) == OPENXML_ERR_SECURITY_LIMIT);
        REQUIRE(run_sread(std::string(R"({"path":")") + l_json_path + R"(","max_row_bytes":16})", sr_out) == OPENXML_ERR_SECURITY_LIMIT);

        std::filesystem::remove(large_path, ec);
    }
    std::filesystem::remove(tmp_path, ec);
#endif

    // Transaction savepoint rollback on merge_cells
    openxml_tx_t* tx{};
    REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
    uint64_t sp = 0;
    REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);
    openxml_cmd_sheet_merge_cells_t mreq{};
    mreq.hdr.struct_size = sizeof(mreq);
    mreq.range = str("D1:E2");
    REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_CELLS_MERGE_CELLS, &mreq, &rc, nullptr) == OPENXML_OK);
    REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
    uint64_t cand = 0;
    REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
    REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
    openxml_tx_release(tx);
    REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("D1:E2") == std::string::npos);

    // L3 CBOR & MsgPack parity check for set_number_format
    for (auto enc : {openxml::protocol::Encoding::Cbor, openxml::protocol::Encoding::MsgPack}) {
        auto payload = openxml::protocol::transcode(
            openxml::protocol::Encoding::Json, enc, R"({"range":"B2:B3","format_code":"#,##0"})");
        REQUIRE(payload.has_value());
        openxml_error_t* err{};
        REQUIRE(openxml::protocol::execute(doc.get(), nullptr, "sheet.set_number_format",
                                           enc, *payload, &rc, &err) == OPENXML_OK);
        REQUIRE(!err);
    }
#else
    (void)env;
#endif
    return 0;
}

int test_merged_slave_and_move_semantics(openxml_env_t* env) {
#ifdef TEST_PROTOCOL
    auto get_rev = [](openxml_doc_t* d) {
        uint32_t st{};
        uint64_t rv{};
        openxml_doc_state(d, &st, &rv);
        return rv;
    };
    auto save_zip = [](openxml_doc_t* d) {
        openxml_blob_lease_t* b{};
        std::string out;
        if (openxml_doc_save_zip(d, &b, nullptr) == OPENXML_OK && b) {
            const void* p{};
            uint64_t n{};
            if (openxml_blob_data(b, &p, &n) == OPENXML_OK && p && n) {
                out.assign(static_cast<const char*>(p), static_cast<size_t>(n));
            }
            openxml_blob_release(b);
        }
        return out;
    };
    auto write_num = [](openxml_doc_t* d, unsigned row0, unsigned col0, double val) {
        openxml_cell_value_t cell{};
        cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        cell.number_val = val;
        openxml_sheet_matrix_write_req_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = str("sheet:0");
        req.start_row0 = row0;
        req.start_col0 = col0;
        req.row_count = 1;
        req.col_count = 1;
        req.cells.ptr = &cell;
        req.cells.len = 1;
        req.cells.elem_stride = sizeof(cell);
        openxml_matrix_write_receipt_t rc{};
        return openxml_cmd_exec(d, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &req, &rc, nullptr);
    };

    // 1. Merged-slave write rejection (matrix, formula, copy) & skipped blank allowed.
    {
        const std::string zip = make_minimal_xlsx(true);
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        REQUIRE(exec_json_edit(doc.get(), "sheet.merge_cells", R"({"range":"D1:E1"})", rc) == OPENXML_OK);
        REQUIRE(write_num(doc.get(), 0, 3, 100.0) == OPENXML_OK);

        // Blank slave skipped is allowed.
        openxml_cell_value_t pair[2]{};
        pair[0].kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        pair[0].number_val = 200.0;
        pair[1].kind = OPENXML_CELL_VALUE_KIND_BLANK;
        openxml_sheet_matrix_write_req_t mreq{};
        mreq.hdr.struct_size = sizeof(mreq);
        mreq.sheet_locator = str("sheet:0");
        mreq.start_row0 = 0;
        mreq.start_col0 = 3;
        mreq.row_count = 1;
        mreq.col_count = 2;
        mreq.cells.ptr = pair;
        mreq.cells.len = 2;
        mreq.cells.elem_stride = sizeof(pair[0]);
        openxml_matrix_write_receipt_t mrc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &mreq, &mrc, nullptr) == OPENXML_OK);

        // Direct write to slave E1 rejected without revision bump.
        const uint64_t rev_before = get_rev(doc.get());
        REQUIRE(write_num(doc.get(), 0, 4, 999.0) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(get_rev(doc.get()) == rev_before);

        // Formula write to slave E1 rejected.
        REQUIRE(exec_json_edit(doc.get(), "sheet.set_formula", R"({"cell":"E1","formula":"1+1"})", rc) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(get_rev(doc.get()) == rev_before);

        // Copy value into slave E1 rejected.
        REQUIRE(write_num(doc.get(), 1, 0, 55.0) == OPENXML_OK);
        openxml_cmd_sheet_copy_range_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 1) | (1u << 2);
        creq.source = str("A2");
        creq.destination = str("E1");
        creq.copy_values = OPENXML_TRIBOOL_YES;
        creq.copy_formulas = OPENXML_TRIBOOL_NO;
        const uint64_t rev_before_copy = get_rev(doc.get());
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_COPY_RANGE, &creq, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(get_rev(doc.get()) == rev_before_copy);

        // Save/reopen confirms no hidden value in E1.
        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);
        std::optional<openxml::protocol::JsonValue> rv;
        REQUIRE(exec_json_query(re.get(), "sheet.read_range", R"({"range":"D1:E1"})", rv) == OPENXML_OK);
        const auto& row0 = *(*rv->Find("rows")->AsArrayPtr())[0].AsArrayPtr();
        REQUIRE(row0[0].AsDouble() == 200.0);
        REQUIRE(row0[1].IsNull());
    }

    // 2. move_range clears destination cells when source cells are empty.
    {
        const std::string zip = make_minimal_xlsx(true);
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        REQUIRE(write_num(doc.get(), 1, 0, 42.0) == OPENXML_OK);
        REQUIRE(exec_json_edit(doc.get(), "sheet.set_formula", R"({"cell":"B1","formula":"1+1"})", rc) == OPENXML_OK);
        REQUIRE(exec_json_edit(doc.get(), "sheet.set_formula", R"({"cell":"B2","formula":"2+2"})", rc) == OPENXML_OK);
        REQUIRE(exec_json_edit(doc.get(), "sheet.move_range", R"({"source":"A1:A2","destination":"B1"})", rc) == OPENXML_OK);

        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);
        std::optional<openxml::protocol::JsonValue> rv;
        REQUIRE(exec_json_query(re.get(), "sheet.read_range", R"({"range":"B1:B2"})", rv) == OPENXML_OK);
        const auto& rows = *rv->Find("rows")->AsArrayPtr();
        REQUIRE((*rows[0].AsArrayPtr())[0].IsNull());
        REQUIRE((*rows[1].AsArrayPtr())[0].AsDouble() == 42.0);
    }

    // 3. move_range shifts absolute refs inside source, preserves external relative refs,
    //    updates cross-sheet formulas, defined names, and moves contained merges.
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
            R"(<sheets><sheet name="SheetA" sheetId="1" r:id="rId1"/><sheet name="Summary" sheetId="2" r:id="rId2"/></sheets>)"
            R"(<definedNames><definedName name="MoveTarget">SheetA!A1:B2</definedName></definedNames>)"
            R"(</workbook>)";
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
            R"(<sheetData>)"
            R"(<row r="1"><c r="A1"><v>5</v></c><c r="B1"><v>10</v></c></row>)"
            R"(<row r="2"><c r="A2"><v>7</v></c><c r="B2"><f>A1+$A$2+Z9</f></c></row>)"
            R"(</sheetData><mergeCells count="1"><mergeCell ref="A1:B1"/></mergeCells></worksheet>)";
        std::string s2 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><f>SUM(SheetA!A1:B2)</f><v>22</v></c></row></sheetData></worksheet>)";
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

        REQUIRE(exec_json_edit(doc.get(), "sheet.move_range",
                               R"({"sheet":"SheetA","source":"A1:B2","destination":"G5"})", rc) == OPENXML_OK);
        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);

        std::optional<openxml::protocol::JsonValue> rv;
        REQUIRE(exec_json_query(re.get(), "sheet.read_range", R"({"sheet":"SheetA","range":"H6"})", rv) == OPENXML_OK);
        REQUIRE((*(*rv->Find("rows")->AsArrayPtr())[0].AsArrayPtr())[0].AsString() == "=G5+$G$6+Z9");

        REQUIRE(exec_json_query(re.get(), "sheet.read_range", R"({"sheet":"Summary","range":"A1"})", rv) == OPENXML_OK);
        REQUIRE((*(*rv->Find("rows")->AsArrayPtr())[0].AsArrayPtr())[0].AsString() == "=SUM(SheetA!G5:H6)");

        const std::string re_wb = read_part_xml(re.get(), "xl/workbook.xml");
        REQUIRE(re_wb.find("SheetA!G5:H6") != std::string::npos);

        const std::string re_s1 = read_part_xml(re.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(re_s1.find("ref=\"G5:H5\"") != std::string::npos);
        REQUIRE(re_s1.find("ref=\"A1:B1\"") == std::string::npos);
    }

    // 4. Stale formula cache invalidation & values-only copy_range rejection.
    {
        std::string ct =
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
        std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)";
        std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        std::string s1 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><v>1</v></c><c r="B1"><f>A1+1</f><v>2</v></c><c r="C1"><v>99</v></c></row></sheetData></worksheet>)";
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
            {"xl/worksheets/sheet1.xml", s1}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);

        // Pin view0 before editing A1 -> cached B1 is still 2 on view0.
        openxml_view_t* v0_raw{};
        REQUIRE(openxml_view_acquire(doc.get(), &v0_raw) == OPENXML_OK);
        openxml::fluent::View v0(v0_raw, openxml_view_release);
        auto read_xml_from_view = [](openxml_view_t* v, std::string_view uri) {
            openxml_cmd_package_read_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(uri);
            openxml_result_t* res{};
            std::string out;
            if (openxml_view_exec(v, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr) == OPENXML_OK && res) {
                const auto* val = openxml_result_as_value(res);
                if (val) {
                    const auto* nodes = static_cast<const openxml_value_node_t*>(val->nodes.ptr);
                    const std::string_view pool(val->utf8_pool.ptr, val->utf8_pool.byte_len);
                    for (uint64_t i = 0; i < val->nodes.len; ++i) {
                        if (pool.substr(nodes[i].key_offset, nodes[i].key_len) == "xml" && nodes[i].kind == OPENXML_VALUE_KIND_TEXT) {
                            out.assign(pool.substr(nodes[i].text_offset, nodes[i].text_len));
                            break;
                        }
                    }
                }
                openxml_result_release(res);
            }
            return out;
        };
        REQUIRE(read_xml_from_view(v0.get(), "xl/worksheets/sheet1.xml").find("<v>2</v>") != std::string::npos);

        // Edit A1 -> 10 invalidates B1's stale cached <v>2</v>.
        REQUIRE(write_num(doc.get(), 0, 0, 10.0) == OPENXML_OK);
        openxml_view_t* v1_raw{};
        REQUIRE(openxml_view_acquire(doc.get(), &v1_raw) == OPENXML_OK);
        openxml::fluent::View v1(v1_raw, openxml_view_release);
        REQUIRE(read_xml_from_view(v0.get(), "xl/worksheets/sheet1.xml").find("<v>2</v>") != std::string::npos);
        REQUIRE(read_xml_from_view(v1.get(), "xl/worksheets/sheet1.xml").find("<v>2</v>") == std::string::npos);

        // Values-only copy of B1 (stale/missing cache) into C1 must fail without touching C1.
        openxml_edit_receipt_t rc{};
        openxml_cmd_sheet_copy_range_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 1) | (1u << 2);
        creq.source = str("B1");
        creq.destination = str("C1");
        creq.copy_values = OPENXML_TRIBOOL_YES;
        creq.copy_formulas = OPENXML_TRIBOOL_NO;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_COPY_RANGE, &creq, &rc, nullptr) == OPENXML_ERR_TX_CONFLICT);
        std::optional<openxml::protocol::JsonValue> rv;
        REQUIRE(exec_json_query(doc.get(), "sheet.read_range", R"({"range":"C1"})", rv) == OPENXML_OK);
        REQUIRE((*(*rv->Find("rows")->AsArrayPtr())[0].AsArrayPtr())[0].AsDouble() == 99.0);

        // Recalculate -> B1 becomes 11 -> values-only copy succeeds and writes 11 to C1.
        REQUIRE(exec_json_edit(doc.get(), "sheet.calculate", R"({})", rc) == OPENXML_OK);
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_COPY_RANGE, &creq, &rc, nullptr) == OPENXML_OK);
        REQUIRE(exec_json_query(doc.get(), "sheet.read_range", R"({"range":"C1"})", rv) == OPENXML_OK);
        REQUIRE((*(*rv->Find("rows")->AsArrayPtr())[0].AsArrayPtr())[0].AsDouble() == 11.0);
    }

    // 5. Hyperlink attribute escaping (quotes in display_text/tooltip) & atomic rejection.
    {
        const std::string zip = make_minimal_xlsx(true);
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        REQUIRE(exec_json_edit(doc.get(), "sheet.set_hyperlink",
                               R"JSON({"cell":"A1","target_sheet":"Sheet1","target_ref":"B2","display_text":"Say \"Hi\"","tooltip":"Click \"here\""})JSON",
                               rc) == OPENXML_OK);
        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);
        const std::string re_ws = read_part_xml(re.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(re_ws.find("tooltip=\"Click &quot;here&quot;\"") != std::string::npos);
        REQUIRE(re_ws.find("display=\"Say &quot;Hi&quot;\"") != std::string::npos);

        // Merging D1:E1 and attempting set_hyperlink with display_text on slave E1 must reject atomically.
        REQUIRE(exec_json_edit(re.get(), "sheet.merge_cells", R"({"range":"D1:E1"})", rc) == OPENXML_OK);
        const uint64_t rev_before = get_rev(re.get());
        REQUIRE(exec_json_edit(re.get(), "sheet.set_hyperlink",
                               R"JSON({"cell":"E1","url":"https://example.com","display_text":"Bad"})JSON",
                               rc) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(get_rev(re.get()) == rev_before);
        REQUIRE(read_part_xml(re.get(), "xl/worksheets/sheet1.xml").find("Bad") == std::string::npos);
    }
#else
    (void)env;
#endif
    return 0;
}

int test_styles_cell_style_xfs_roundtrip(openxml_env_t* env) {
#ifdef TEST_PROTOCOL
    auto save_zip = [](openxml_doc_t* d) {
        openxml_blob_lease_t* b{};
        std::string out;
        if (openxml_doc_save_zip(d, &b, nullptr) == OPENXML_OK && b) {
            const void* p{};
            uint64_t n{};
            if (openxml_blob_data(b, &p, &n) == OPENXML_OK && p && n) {
                out.assign(static_cast<const char*>(p), static_cast<size_t>(n));
            }
            openxml_blob_release(b);
        }
        return out;
    };
    // Case A: Minimal workbook (no <cellStyleXfs>) + set_style + set_number_format
    // must emit <cellStyleXfs count="1"> before <cellXfs and validate cleanly.
    {
        const std::string zip = make_minimal_xlsx(true);
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};

        REQUIRE(exec_json_edit(doc.get(), "sheet.set_style",
                               R"({"sheet":"Sheet1","range":"A1:A1","style":{"font":{"bold":true}}})", rc) == OPENXML_OK);
        REQUIRE(exec_json_edit(doc.get(), "sheet.set_number_format",
                               R"({"sheet":"Sheet1","range":"B1:B1","format_code":"0.00%"})", rc) == OPENXML_OK);

        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);
        const std::string sxml = read_part_xml(re.get(), "xl/styles.xml");
        const auto pos_csx = sxml.find(R"(<cellStyleXfs count="1">)");
        const auto pos_cx = sxml.find("<cellXfs ");
        REQUIRE(pos_csx != std::string::npos);
        REQUIRE(pos_cx != std::string::npos);
        REQUIRE(pos_csx < pos_cx);

        openxml_validation_report_t vrep{};
        REQUIRE(openxml_doc_validate(re.get(), nullptr, &vrep, nullptr, 0, nullptr) == OPENXML_OK);
        REQUIRE(vrep.historical == 0);
        REQUIRE(vrep.current == 0);
        REQUIRE(vrep.introduced == 0);
    }

    // Case B: Existing Excel-like styles.xml with mc:Ignorable, xmlns:x14ac,
    // multiple <cellStyleXfs>, <cellStyles>, <dxfs>, and <extLst>.
    {
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        const std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        const std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)";
        const std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        const std::string ws =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData></worksheet>)";
        const std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:Ignorable="x14ac" xmlns:x14ac="http://schemas.microsoft.com/office/spreadsheetml/2009/9/ac">)"
            R"(<fonts count="2"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellStyleXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/><xf numFmtId="0" fontId="1" fillId="0" borderId="0"/></cellStyleXfs>)"
            R"(<cellXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/><xf numFmtId="0" fontId="1" fillId="0" borderId="0" xfId="1" applyFont="1"/></cellXfs>)"
            R"(<cellStyles count="2"><cellStyle name="Normal" xfId="0" builtinId="0"/><cellStyle name="Strong" xfId="1"/></cellStyles>)"
            R"(<dxfs count="1"><dxf><font><b/><color rgb="FF9C0006"/></font></dxf></dxfs>)"
            R"(<extLst><ext uri="{EB79DEF2-80B8-43e5-95BD-54CBDDF9020C}" xmlns:x14="http://schemas.microsoft.com/office/spreadsheetml/2009/9/main"><x14:slicerStyles defaultSlicerStyle="SlicerStyleLight1"/></ext></extLst>)"
            R"(</styleSheet>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/styles.xml", styles},
            {"xl/worksheets/sheet1.xml", ws}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_edit_receipt_t rc{};
        REQUIRE(exec_json_edit(doc.get(), "sheet.set_style",
                               R"({"sheet":"Sheet1","range":"A1:A1","style":{"font":{"italic":true}}})", rc) == OPENXML_OK);

        const std::string saved = save_zip(doc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(open_xlsx(env, saved, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re(re_raw, openxml_doc_release);
        const std::string sxml = read_part_xml(re.get(), "xl/styles.xml");
        REQUIRE(sxml.find(R"(mc:Ignorable="x14ac")") != std::string::npos);
        REQUIRE(sxml.find(R"(xmlns:x14ac="http://schemas.microsoft.com/office/spreadsheetml/2009/9/ac")") != std::string::npos);
        REQUIRE(sxml.find(R"(<cellStyleXfs count="2"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/><xf numFmtId="0" fontId="1" fillId="0" borderId="0"/></cellStyleXfs>)") != std::string::npos);
        REQUIRE(sxml.find(R"(<cellStyles count="2"><cellStyle name="Normal" xfId="0" builtinId="0"/><cellStyle name="Strong" xfId="1"/></cellStyles>)") != std::string::npos);
        REQUIRE(sxml.find(R"(<dxfs count="1">)") != std::string::npos);
        REQUIRE(sxml.find("<extLst>") != std::string::npos);
        REQUIRE(sxml.find(R"(<cellStyleXfs count="2">)") < sxml.find("<cellXfs "));

        openxml_validation_report_t vrep{};
        REQUIRE(openxml_doc_validate(re.get(), nullptr, &vrep, nullptr, 0, nullptr) == OPENXML_OK);
        REQUIRE(vrep.historical == 0);
        REQUIRE(vrep.current == 0);
        REQUIRE(vrep.introduced == 0);
    }

    // Case C: Negative validation test - xf@xfId="0" with missing <cellStyleXfs>
    // must be caught by openxml_doc_validate.
    {
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        const std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        const std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)";
        const std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        const std::string ws =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData></worksheet>)";
        const std::string bad_styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
            R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
            R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
            R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
            R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>)"
            R"(</styleSheet>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/styles.xml", bad_styles},
            {"xl/worksheets/sheet1.xml", ws}
        });
        openxml_doc_t* raw{};
        REQUIRE(open_xlsx(env, zip, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);
        openxml_validation_report_t vrep{};
        REQUIRE(openxml_doc_validate(doc.get(), nullptr, &vrep, nullptr, 0, nullptr) == OPENXML_OK);
        REQUIRE(vrep.current > 0);
    }
#else
    (void)env;
#endif
    return 0;
}

} // namespace

int test_sheet_cells_formatting() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_formatting_and_dedup(env->get()));
    REQUIRE(!test_merge_move_hyperlink(env->get()));
    REQUIRE(!test_template_replace_stream_tx(env->get()));
    REQUIRE(!test_merged_slave_and_move_semantics(env->get()));
    REQUIRE(!test_styles_cell_style_xfs_roundtrip(env->get()));
    return 0;
}

#endif
