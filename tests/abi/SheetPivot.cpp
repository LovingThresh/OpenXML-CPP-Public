/**
 * @file SheetPivot.cpp
 * @brief C ABI and protocol tests for spreadsheet PivotTable creation, inspection, and cache refresh.
 */

#if OPENXML_ENABLE_SHEET

#include <openxml/c/openxml_sheet_fast.h>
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

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_pivot:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t s(std::string_view v) {
    openxml_str_t out{};
    out.ptr = v.data();
    out.byte_len = static_cast<uint32_t>(v.size());
    return out;
}

template<class T>
openxml_slice_t sl(const T* p, uint32_t n) {
    openxml_slice_t out{};
    out.ptr = p;
    out.len = n;
    out.elem_stride = sizeof(T);
    return out;
}

openxml_cell_value_t c_str(std::string_view v) {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_TEXT;
    c.text_or_formula = s(v);
    return c;
}

openxml_cell_value_t c_num(double v) {
    openxml_cell_value_t c{};
    c.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
    c.number_val = v;
    return c;
}

uint32_t crc32_ieee(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

struct ZipEntry { std::string name; std::string data; };

std::string build_zip(const std::vector<ZipEntry>& entries) {
    std::string out;
    std::vector<uint32_t> offsets;
    auto put16 = [&](uint16_t v) { out.push_back(static_cast<char>(v & 0xFF)); out.push_back(static_cast<char>((v >> 8) & 0xFF)); };
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (i * 8)) & 0xFF)); };
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size())); put16(0);
        out.append(e.name); out.append(e.data);
    }
    const uint32_t cd_start = static_cast<uint32_t>(out.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x02014b50u); put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size())); put16(0); put16(0); put16(0); put16(0); put32(0); put32(offsets[i]);
        out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054b50u); put16(0); put16(0); put16(static_cast<uint16_t>(entries.size())); put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size); put32(cd_start); put16(0);
    return out;
}

std::string make_minimal_xlsx() {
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
    const std::string sheet1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>)";
    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", rels},
        {"xl/workbook.xml", wb},
        {"xl/_rels/workbook.xml.rels", wb_rels},
        {"xl/styles.xml", styles},
        {"xl/worksheets/sheet1.xml", sheet1},
    });
}

int add_sheet(openxml_doc_t* doc, std::string_view name) {
    openxml_cmd_sheet_add_sheet_t req{};
    req.hdr.struct_size = sizeof(req);
    req.name = s(name);
    openxml_edit_receipt_t rcp{};
    openxml_error_t* err{};
    const int code = openxml_sheet_workbook_add_sheet(doc, nullptr, &req, &rcp, &err);
    if (err) openxml_error_release(err);
    return code;
}

int write_cells(openxml_doc_t* doc, std::string_view sheet, uint32_t row0, uint32_t col0,
                uint32_t rows, uint32_t cols, const openxml_cell_value_t* data) {
    openxml_sheet_matrix_write_req_t req{};
    req.hdr.struct_size = sizeof(req);
    req.sheet_locator = s(sheet);
    req.cells = sl(data, rows * cols);
    req.start_row0 = row0;
    req.start_col0 = col0;
    req.row_count = rows;
    req.col_count = cols;
    openxml_matrix_write_receipt_t rcp{};
    rcp.hdr.struct_size = sizeof(rcp);
    openxml_error_t* err{};
    const int code = openxml_sheet_write_matrix(doc, nullptr, &req, &rcp, &err, nullptr);
    if (err) openxml_error_release(err);
    return code;
}

std::string read_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_str_t u = s(uri);
    openxml_blob_lease_t* lease{};
    std::string out;
    if (openxml_doc_part(doc, &u, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr{};
        uint64_t len{};
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr && len) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    return out;
}

bool has_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_str_t u = s(uri);
    openxml_blob_lease_t* lease{};
    const int rc = openxml_doc_part(doc, &u, &lease, nullptr);
    if (lease) openxml_blob_release(lease);
    return rc == OPENXML_OK;
}

const openxml_value_node_t& node_at(const openxml_result_view_t* t, uint32_t i) {
    const auto* base = static_cast<const uint8_t*>(t->nodes.ptr);
    return *reinterpret_cast<const openxml_value_node_t*>(base + static_cast<size_t>(i) * t->nodes.elem_stride);
}

std::string_view node_key(const openxml_result_view_t* t, const openxml_value_node_t& n) {
    if (!t->utf8_pool.ptr || !n.key_len) return {};
    return {t->utf8_pool.ptr + n.key_offset, n.key_len};
}

std::string_view node_str(const openxml_result_view_t* t, const openxml_value_node_t& n) {
    if (!t->utf8_pool.ptr || !n.text_len) return {};
    return {t->utf8_pool.ptr + n.text_offset, n.text_len};
}

bool find_child(const openxml_result_view_t* t, uint32_t parent, std::string_view key, uint32_t& out) {
    for (uint32_t i = 0; i < t->nodes.len; ++i) {
        const auto& n = node_at(t, i);
        if (n.parent_idx == parent && node_key(t, n) == key) {
            out = i;
            return true;
        }
    }
    return false;
}

int read_range_result(openxml_doc_t* doc, std::string_view sheet, std::string_view range,
                      std::vector<std::vector<std::string>>& out_text,
                      std::vector<std::vector<double>>& out_num,
                      std::vector<std::vector<uint8_t>>& out_kind) {
    openxml_view_t* v{};
    CHECK(openxml_view_acquire(doc, &v) == OPENXML_OK);
    openxml::fluent::View vguard(v, openxml_view_release);
    openxml_cmd_sheet_read_range_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 1u;
    req.sheet_locator = s(sheet);
    req.range = s(range);
    openxml_result_t* res{};
    openxml_error_t* err{};
    const int rc = openxml_sheet_cells_read_range(v, &req, &res, &err);
    if (err) openxml_error_release(err);
    CHECK(rc == OPENXML_OK && res);
    const auto* rv = openxml_result_as_value(res);
    CHECK(rv);
    uint32_t rows_idx{};
    CHECK(find_child(rv, 0, "rows", rows_idx));
    out_text.clear();
    out_num.clear();
    out_kind.clear();
    for (uint32_t i = 0; i < rv->nodes.len; ++i) {
        const auto& rn = node_at(rv, i);
        if (rn.parent_idx != rows_idx) continue;
        std::vector<std::string> rt;
        std::vector<double> rnum;
        std::vector<uint8_t> rk;
        for (uint32_t j = i + 1; j < rv->nodes.len; ++j) {
            const auto& cn = node_at(rv, j);
            if (cn.parent_idx != i) continue;
            if (cn.kind == OPENXML_VALUE_KIND_TEXT) {
                rt.emplace_back(node_str(rv, cn));
                rnum.push_back(0.0);
                rk.push_back(OPENXML_CELL_VALUE_KIND_TEXT);
            } else if (cn.kind == OPENXML_VALUE_KIND_NUMBER) {
                rt.push_back({});
                rnum.push_back(cn.number_value);
                rk.push_back(OPENXML_CELL_VALUE_KIND_NUMBER);
            } else if (cn.kind == OPENXML_VALUE_KIND_INTEGER) {
                rt.push_back({});
                rnum.push_back(static_cast<double>(cn.integer_value));
                rk.push_back(OPENXML_CELL_VALUE_KIND_NUMBER);
            } else {
                rt.push_back({});
                rnum.push_back(0.0);
                rk.push_back(OPENXML_CELL_VALUE_KIND_BLANK);
            }
        }
        out_text.push_back(std::move(rt));
        out_num.push_back(std::move(rnum));
        out_kind.push_back(std::move(rk));
    }
    openxml_result_release(res);
    return 0;
}

bool near(double a, double b) {
    return std::fabs(a - b) < 1e-9;
}

uint64_t doc_rev(openxml_doc_t* doc) {
    uint32_t state = 0;
    uint64_t rev = 0;
    openxml_doc_state(doc, &state, &rev);
    return rev;
}

struct TreeBuf {
    std::string pool;
    std::vector<openxml_value_node_t> nodes;
    openxml_value_tree_t tree{};

    uint32_t add(uint32_t parent, uint8_t kind, std::string_view key, std::string_view val = {}) {
        openxml_value_node_t n{};
        n.parent_idx = parent;
        n.kind = kind;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(pool.size());
            n.key_len = static_cast<uint32_t>(key.size());
            pool.append(key);
        }
        if (!val.empty()) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(val.size());
            pool.append(val);
        }
        const auto idx = static_cast<uint32_t>(nodes.size());
        nodes.push_back(n);
        return idx;
    }

    const openxml_value_tree_t* build() {
        tree = {};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool = s(pool);
        return &tree;
    }
};

struct DocGuard {
    openxml_doc_t* ptr{};
    ~DocGuard() { if (ptr) openxml_doc_release(ptr); }
    openxml_doc_t* get() const { return ptr; }
};

} // namespace

int test_sheet_pivot() {
    auto env = openxml::fluent::environment();
    CHECK(env);
    const std::string base_zip = make_minimal_xlsx();
    DocGuard doc;
    CHECK(openxml_doc_open_zip(env->get(), base_zip.data(), base_zip.size(), nullptr, &doc.ptr) == OPENXML_OK && doc.ptr);
    auto* d = doc.get();

    CHECK(add_sheet(d, "Summary") == OPENXML_OK);
    CHECK(add_sheet(d, "Notes") == OPENXML_OK);
    const openxml_cell_value_t note_cells[] = { c_str("Untouched note") };
    CHECK(write_cells(d, "Notes", 0, 0, 1, 1, note_cells) == OPENXML_OK);
    const std::string notes_before = read_part(d, "xl/worksheets/sheet3.xml");
    CHECK(!notes_before.empty());

    // Data!A1:E9 (Region, Category, Quarter, Sales, Units)
    const openxml_cell_value_t data[] = {
        c_str("Region"), c_str("Category"), c_str("Quarter"), c_str("Sales"), c_str("Units"),
        c_str("East"),   c_str("Tech"),     c_str("Q1"),      c_num(100),     c_num(2),
        c_str("East"),   c_str("Office"),   c_str("Q1"),      c_num(50),      c_num(5),
        c_str("East"),   c_str("Tech"),     c_str("Q2"),      c_num(200),     c_num(4),
        c_str("West"),   c_str("Tech"),     c_str("Q1"),      c_num(300),     c_num(6),
        c_str("West"),   c_str("Office"),   c_str("Q2"),      c_num(150),     c_num(3),
        c_str("West"),   c_str("Tech"),     c_str("Q2"),      c_num(250),     c_num(5),
        c_str("East"),   c_str("Office"),   c_str("Q2"),      c_num(100),     c_num(2),
        c_str("West"),   c_str("Office"),   c_str("Q1"),      c_num(50),      c_num(1),
    };
    CHECK(write_cells(d, "Data", 0, 0, 9, 5, data) == OPENXML_OK);

    TreeBuf vals;
    const uint32_t root = vals.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
    const uint32_t v0 = vals.add(root, OPENXML_VALUE_KIND_OBJECT, {});
    vals.add(v0, OPENXML_VALUE_KIND_TEXT, "field", "Sales");
    vals.add(v0, OPENXML_VALUE_KIND_TEXT, "function", "sum");
    vals.add(v0, OPENXML_VALUE_KIND_TEXT, "name", "Total Sales");
    const uint32_t v1 = vals.add(root, OPENXML_VALUE_KIND_OBJECT, {});
    vals.add(v1, OPENXML_VALUE_KIND_TEXT, "field", "Units");
    vals.add(v1, OPENXML_VALUE_KIND_TEXT, "function", "average");
    const auto* vals_tree = vals.build();

    const openxml_str_t row_fields[] = { s("Region") };
    const openxml_str_t col_fields[] = { s("Quarter") };
    const openxml_str_t flt_fields[] = { s("Category") };

    // 1. Negative preflight checks: revision unchanged, zero orphan pivot parts.
    const uint64_t rev_before = doc_rev(d);
    auto expect_fail = [&](const openxml_cmd_sheet_add_pivot_table_t& bad, int expected_code) {
        openxml_edit_receipt_t rcp{};
        openxml_error_t* err{};
        const int rc = openxml_sheet_pivot_add_pivot_table(d, nullptr, &bad, &rcp, &err);
        if (err) openxml_error_release(err);
        CHECK(rc == expected_code && doc_rev(d) == rev_before);
        CHECK(!has_part(d, "xl/pivotTables/pivotTable1.xml"));
        CHECK(!has_part(d, "xl/pivotCache/pivotCacheDefinition1.xml"));
        CHECK(!has_part(d, "xl/pivotCache/pivotCacheRecords1.xml"));
        return 0;
    };

    // Unknown row field
    {
        const openxml_str_t bad_rows[] = { s("NoSuchField") };
        openxml_cmd_sheet_add_pivot_table_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        bad.sheet_locator = s("Summary");
        bad.name = s("BadPivot");
        bad.source_sheet = s("Data");
        bad.source_range = s("A1:E9");
        bad.target_cell = s("A1");
        bad.rows = sl(bad_rows, 1);
        bad.values = vals_tree;
        CHECK(expect_fail(bad, OPENXML_ERR_INVALID_ARGUMENT) == 0);
    }
    // Invalid aggregation function
    {
        TreeBuf badv;
        const uint32_t br = badv.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY, {});
        const uint32_t bo = badv.add(br, OPENXML_VALUE_KIND_OBJECT, {});
        badv.add(bo, OPENXML_VALUE_KIND_TEXT, "field", "Sales");
        badv.add(bo, OPENXML_VALUE_KIND_TEXT, "function", "median_invalid");
        openxml_cmd_sheet_add_pivot_table_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 1);
        bad.sheet_locator = s("Summary");
        bad.name = s("BadFn");
        bad.source_sheet = s("Data");
        bad.source_range = s("A1:E9");
        bad.target_cell = s("A1");
        bad.values = badv.build();
        CHECK(expect_fail(bad, OPENXML_ERR_INVALID_ARGUMENT) == 0);
    }
    // 1-row source range
    {
        openxml_cmd_sheet_add_pivot_table_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 1);
        bad.sheet_locator = s("Summary");
        bad.name = s("TooShort");
        bad.source_sheet = s("Data");
        bad.source_range = s("A1:E1");
        bad.target_cell = s("A1");
        bad.values = vals_tree;
        CHECK(expect_fail(bad, OPENXML_ERR_INVALID_ARGUMENT) == 0);
    }
    // Same-sheet overlap
    {
        openxml_cmd_sheet_add_pivot_table_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 1);
        bad.sheet_locator = s("Data");
        bad.name = s("Overlap");
        bad.source_sheet = s("Data");
        bad.source_range = s("A1:E9");
        bad.target_cell = s("D3");
        bad.values = vals_tree;
        CHECK(expect_fail(bad, OPENXML_ERR_TX_CONFLICT) == 0);
    }

    // 2. Explicit transaction rollback leaves zero pivot parts.
    {
        openxml_tx_t* tx{};
        CHECK(openxml_tx_begin(d, nullptr, &tx) == OPENXML_OK && tx);
        openxml_cmd_sheet_add_pivot_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
        req.sheet_locator = s("Summary");
        req.name = s("SalesPivot");
        req.source_sheet = s("Data");
        req.source_range = s("A1:E9");
        req.target_cell = s("A1");
        req.rows = sl(row_fields, 1);
        req.columns = sl(col_fields, 1);
        req.filters = sl(flt_fields, 1);
        req.values = vals_tree;
        openxml_edit_receipt_t rcp{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_add_pivot_table(d, tx, &req, &rcp, &err) == OPENXML_OK);
        CHECK(openxml_tx_rollback(tx) == OPENXML_OK);
        openxml_tx_release(tx);
        CHECK(!has_part(d, "xl/pivotTables/pivotTable1.xml"));
        CHECK(!has_part(d, "xl/pivotCache/pivotCacheDefinition1.xml"));
        CHECK(!has_part(d, "xl/pivotCache/pivotCacheRecords1.xml"));
        CHECK(read_part(d, "xl/workbook.xml").find("pivotCaches") == std::string::npos);
    }

    // 3. Real add_pivot_table on Summary!A1
    {
        openxml_cmd_sheet_add_pivot_table_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5);
        req.sheet_locator = s("Summary");
        req.name = s("SalesPivot");
        req.source_sheet = s("Data");
        req.source_range = s("A1:E9");
        req.target_cell = s("A1");
        req.rows = sl(row_fields, 1);
        req.columns = sl(col_fields, 1);
        req.filters = sl(flt_fields, 1);
        req.values = vals_tree;
        req.style = s("PivotStyleMedium9");
        openxml_edit_receipt_t rcp{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_add_pivot_table(d, nullptr, &req, &rcp, &err) == OPENXML_OK);
        CHECK(rcp.changed == 28); // 4 rows x 7 cols

        const int dup_rc = openxml_sheet_pivot_add_pivot_table(d, nullptr, &req, &rcp, &err);
        if (err) openxml_error_release(err);
        CHECK(dup_rc == OPENXML_ERR_INVALID_ARGUMENT);
    }

    std::vector<std::vector<std::string>> txt;
    std::vector<std::vector<double>> num;
    std::vector<std::vector<uint8_t>> kind;
    CHECK(!read_range_result(d, "Summary", "A1:G4", txt, num, kind));
    CHECK(txt.size() == 4 && txt[0].size() == 7);
    CHECK(txt[0][0] == "Region");
    CHECK(txt[1][0] == "East" && near(num[1][1], 150) && near(num[1][2], 3.5) && near(num[1][3], 300) && near(num[1][5], 450));
    CHECK(txt[2][0] == "West" && near(num[2][1], 350) && near(num[2][2], 3.5) && near(num[2][3], 400) && near(num[2][5], 750));
    CHECK(txt[3][0] == "Grand Total" && near(num[3][1], 500) && near(num[3][3], 700) && near(num[3][5], 1200) && near(num[3][6], 3.5));
    CHECK(read_part(d, "xl/worksheets/sheet3.xml") == notes_before);

    // 4. inspect_pivot
    auto check_inspect = [&](uint32_t expected_records, std::string_view expected_range, std::string_view expected_loc) -> int {
        openxml_view_t* v{};
        CHECK(openxml_view_acquire(d, &v) == OPENXML_OK);
        openxml::fluent::View vguard(v, openxml_view_release);
        openxml_cmd_sheet_inspect_pivot_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.present_bits[0] = 1u | 2u;
        ireq.sheet_locator = s("Summary");
        ireq.name = s("SalesPivot");
        openxml_result_t* res{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_inspect_pivot(v, &ireq, &res, &err) == OPENXML_OK && res);
        const auto* rv = openxml_result_as_value(res);
        CHECK(rv);
        uint32_t cnt_i{}, arr_i{};
        CHECK(find_child(rv, 0, "count", cnt_i) && node_at(rv, cnt_i).integer_value == 1);
        CHECK(find_child(rv, 0, "pivot_tables", arr_i));
        uint32_t pt_i = UINT32_MAX;
        for (uint32_t i = 0; i < rv->nodes.len; ++i) {
            if (node_at(rv, i).parent_idx == arr_i) { pt_i = i; break; }
        }
        CHECK(pt_i != UINT32_MAX);
        uint32_t f{};
        CHECK(find_child(rv, pt_i, "record_count", f) && node_at(rv, f).integer_value == expected_records);
        CHECK(find_child(rv, pt_i, "source_range", f) && node_str(rv, node_at(rv, f)) == expected_range);
        CHECK(find_child(rv, pt_i, "location", f) && node_str(rv, node_at(rv, f)) == expected_loc);
        CHECK(find_child(rv, pt_i, "cache_definition_uri", f) && node_str(rv, node_at(rv, f)) == "xl/pivotCache/pivotCacheDefinition1.xml");
        CHECK(find_child(rv, pt_i, "cache_records_uri", f) && node_str(rv, node_at(rv, f)) == "xl/pivotCache/pivotCacheRecords1.xml");
        openxml_result_release(res);
        return 0;
    };
    CHECK(!check_inspect(8, "A1:E9", "A1:G4"));

    // 5. Missing pivot name returns STALE.
    {
        openxml_view_t* v{};
        CHECK(openxml_view_acquire(d, &v) == OPENXML_OK);
        openxml::fluent::View vguard(v, openxml_view_release);
        openxml_cmd_sheet_inspect_pivot_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.present_bits[0] = 2u;
        ireq.name = s("Missing");
        openxml_result_t* res{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_inspect_pivot(v, &ireq, &res, &err) == OPENXML_ERR_STALE_LOCATOR);
        if (err) openxml_error_release(err);
    }

    // 6. Expand Data!A1:E11 and refresh_pivot.
    const openxml_cell_value_t extra[] = {
        c_str("North"), c_str("Tech"),   c_str("Q3"), c_num(400), c_num(8),
        c_str("North"), c_str("Office"), c_str("Q1"), c_num(100), c_num(2),
    };
    CHECK(write_cells(d, "Data", 9, 0, 2, 5, extra) == OPENXML_OK);
    {
        openxml_cmd_sheet_refresh_pivot_t rreq{};
        rreq.hdr.struct_size = sizeof(rreq);
        rreq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3);
        rreq.sheet_locator = s("Summary");
        rreq.name = s("SalesPivot");
        rreq.source_range = s("A1:E11");
        openxml_edit_receipt_t rcp{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_refresh_pivot(d, nullptr, &rreq, &rcp, &err) == OPENXML_OK);
        CHECK(rcp.changed == 1);
    }
    CHECK(!check_inspect(10, "A1:E11", "A1:I5"));
    CHECK(!read_range_result(d, "Summary", "A1:I5", txt, num, kind));
    CHECK(txt[2][0] == "North" && near(num[2][1], 100) && near(num[2][5], 400) && near(num[2][7], 500));
    CHECK(txt[4][0] == "Grand Total" && near(num[4][7], 1700));

    // 7. Shrink source_range to A1:E5 and verify stale cells outside A1:G4 are cleared.
    {
        openxml_cmd_sheet_refresh_pivot_t rreq{};
        rreq.hdr.struct_size = sizeof(rreq);
        rreq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3);
        rreq.sheet_locator = s("Summary");
        rreq.name = s("SalesPivot");
        rreq.source_range = s("A1:E5");
        openxml_edit_receipt_t rcp{};
        openxml_error_t* err{};
        CHECK(openxml_sheet_pivot_refresh_pivot(d, nullptr, &rreq, &rcp, &err) == OPENXML_OK);
    }
    CHECK(!check_inspect(4, "A1:E5", "A1:G4"));
    CHECK(!read_range_result(d, "Summary", "H1:I5", txt, num, kind));
    for (const auto& rk : kind) {
        for (uint8_t k : rk) CHECK(k == OPENXML_CELL_VALUE_KIND_BLANK);
    }

    // 8. Validate, save to ZIP, reopen, and validate (0 historical, 0 current, 0 introduced).
    {
        openxml_validation_report_t rep{};
        CHECK(openxml_doc_validate(d, nullptr, &rep, nullptr, 0, nullptr) == OPENXML_OK);
        CHECK(rep.current == 0 && rep.introduced == 0);
    }
    openxml_blob_lease_t* saved{};
    CHECK(openxml_doc_save_zip(d, &saved, nullptr) == OPENXML_OK && saved);
    const void* zptr{};
    uint64_t zlen{};
    CHECK(openxml_blob_data(saved, &zptr, &zlen) == OPENXML_OK && zptr && zlen);
    {
        DocGuard reopened;
        CHECK(openxml_doc_open_zip(env->get(), zptr, zlen, nullptr, &reopened.ptr) == OPENXML_OK && reopened.ptr);
        openxml_validation_report_t rep{};
        CHECK(openxml_doc_validate(reopened.get(), nullptr, &rep, nullptr, 0, nullptr) == OPENXML_OK);
        CHECK(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
        CHECK(read_part(reopened.get(), "xl/worksheets/sheet3.xml") == notes_before);
    }
    openxml_blob_release(saved);

#ifdef TEST_PROTOCOL
    // 9. Protocol equivalence check for inspect_pivot via JSON/CBOR/MsgPack.
    {
        using namespace openxml::protocol;
        DocGuard pdoc;
        CHECK(openxml_doc_open_zip(env->get(), base_zip.data(), base_zip.size(), nullptr, &pdoc.ptr) == OPENXML_OK && pdoc.ptr);
        CHECK(add_sheet(pdoc.get(), "Summary") == OPENXML_OK);
        const openxml_cell_value_t src[] = {
            c_str("Region"), c_str("Sales"),
            c_str("East"),   c_num(100),
            c_str("West"),   c_num(200),
        };
        CHECK(write_cells(pdoc.get(), "Data", 0, 0, 3, 2, src) == OPENXML_OK);
        openxml_view_t* pv{};
        CHECK(openxml_view_acquire(pdoc.get(), &pv) == OPENXML_OK);
        const std::string add_json = R"({"sheet":"Summary","name":"P1","source_sheet":"Data","source_range":"A1:B3","target_cell":"A1","rows":["Region"],"values":[{"field":"Sales","function":"sum"}]})";
        openxml_edit_receipt_t add_rcp{};
        openxml_error_t* perr{};
        CHECK(execute(pdoc.get(), pv, "sheet.add_pivot_table", Encoding::Json, add_json, &add_rcp, &perr) == OPENXML_OK);
        openxml_view_release(pv);
        CHECK(openxml_view_acquire(pdoc.get(), &pv) == OPENXML_OK);
        openxml::fluent::View pvg(pv, openxml_view_release);
        openxml_result_t* rj{};
        openxml_result_t* rc{};
        openxml_result_t* rm{};
        auto cbor_in = transcode(Encoding::Json, Encoding::Cbor, R"({"name":"P1"})");
        auto mp_in = transcode(Encoding::Json, Encoding::MsgPack, R"({"name":"P1"})");
        CHECK(cbor_in && mp_in);
        CHECK(execute(pdoc.get(), pv, "sheet.inspect_pivot", Encoding::Json, R"({"name":"P1"})", &rj, &perr) == OPENXML_OK && rj);
        CHECK(execute(pdoc.get(), pv, "sheet.inspect_pivot", Encoding::Cbor, *cbor_in, &rc, &perr) == OPENXML_OK && rc);
        CHECK(execute(pdoc.get(), pv, "sheet.inspect_pivot", Encoding::MsgPack, *mp_in, &rm, &perr) == OPENXML_OK && rm);
        const auto* vj = openxml_result_as_value(rj);
        const auto* vc = openxml_result_as_value(rc);
        const auto* vm = openxml_result_as_value(rm);
        CHECK(vj && vc && vm && vj->nodes.len == vc->nodes.len && vj->nodes.len == vm->nodes.len);
        openxml_result_release(rj);
        openxml_result_release(rc);
        openxml_result_release(rm);
    }
#endif
    // Regression: Excel-style 2-row banner pivot (firstDataRow="2", A1:D7, saveData="1", sharedStrings t="s").
    {
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>)"
            R"(<Override PartName="/xl/pivotTables/pivotTable1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"/>)"
            R"(<Override PartName="/xl/pivotCache/pivotCacheDefinition1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml"/>)"
            R"(<Override PartName="/xl/pivotCache/pivotCacheRecords1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml"/>)"
            R"(</Types>)";
        const std::string root_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
            R"(</Relationships>)";
        const std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<sheets><sheet name="Data" sheetId="1" r:id="rId1"/><sheet name="Report" sheetId="2" r:id="rId2"/></sheets>)"
            R"(<pivotCaches><pivotCache cacheId="1" r:id="rId4"/></pivotCaches></workbook>)";
        const std::string wb_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>)"
            R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings" Target="sharedStrings.xml"/>)"
            R"(<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotCacheDefinition" Target="pivotCache/pivotCacheDefinition1.xml"/>)"
            R"(</Relationships>)";
        const std::string sst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count="10" uniqueCount="9">)"
            R"(<si><t>Region</t></si><si><t>Channel</t></si><si><t>Amount</t></si>)"
            R"(<si><t>R0</t></si><si><t>R1</t></si><si><t>C0</t></si><si><t>C1</t></si>)"
            R"(<si><t>Sum of Amount</t></si><si><t>Grand Total</t></si></sst>)";
        const std::string s1 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><dimension ref="A1:C3"/><sheetData>)"
            R"(<row r="1"><c r="A1" t="s"><v>0</v></c><c r="B1" t="s"><v>1</v></c><c r="C1" t="s"><v>2</v></c></row>)"
            R"(<row r="2"><c r="A2" t="s"><v>3</v></c><c r="B2" t="s"><v>5</v></c><c r="C2"><v>110</v></c></row>)"
            R"(<row r="3"><c r="A3" t="s"><v>4</v></c><c r="B3" t="s"><v>6</v></c><c r="C3"><v>20</v></c></row>)"
            R"(</sheetData></worksheet>)";
        const std::string s2 =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><dimension ref="A1:D5"/><sheetData>)"
            R"(<row r="1" spans="1:4"><c r="A1" t="s"><v>7</v></c><c r="B1" t="s"><v>1</v></c></row>)"
            R"(<row r="2" spans="1:4"><c r="A2" t="s"><v>0</v></c><c r="B2" t="s"><v>5</v></c><c r="C2" t="s"><v>6</v></c><c r="D2" t="s"><v>8</v></c></row>)"
            R"(<row r="3" spans="1:4"><c r="A3" t="s"><v>3</v></c><c r="B3"><v>10</v></c><c r="C3"><v>0</v></c><c r="D3"><v>10</v></c></row>)"
            R"(<row r="4" spans="1:4"><c r="A4" t="s"><v>4</v></c><c r="B4"><v>0</v></c><c r="C4"><v>20</v></c><c r="D4"><v>20</v></c></row>)"
            R"(<row r="5" spans="1:4"><c r="A5" t="s"><v>8</v></c><c r="B5"><v>10</v></c><c r="C5"><v>20</v></c><c r="D5"><v>30</v></c></row>)"
            R"(</sheetData></worksheet>)";
        const std::string s2_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotTable" Target="../pivotTables/pivotTable1.xml"/>)"
            R"(</Relationships>)";
        const std::string pt =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<pivotTableDefinition xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" name="SalesPivot" cacheId="1" dataCaption="Values" compact="0" compactData="0" rowGrandTotals="1" colGrandTotals="1">)"
            R"(<location ref="A1:D5" firstHeaderRow="1" firstDataRow="2" firstDataCol="1"/>)"
            R"(<pivotFields count="3"><pivotField axis="axisRow" showAll="0"><items count="3"><item x="0"/><item x="1"/><item t="default"/></items></pivotField>)"
            R"(<pivotField axis="axisCol" showAll="0"><items count="3"><item x="0"/><item x="1"/><item t="default"/></items></pivotField>)"
            R"(<pivotField dataField="1" showAll="0"/></pivotFields>)"
            R"(<rowFields count="1"><field x="0"/></rowFields><rowItems count="3"><i><x v="0"/></i><i><x v="1"/></i><i t="grand"><x/></i></rowItems>)"
            R"(<colFields count="1"><field x="1"/></colFields><colItems count="3"><i><x v="0"/></i><i><x v="1"/></i><i t="grand"><x/></i></colItems>)"
            R"(<dataFields count="1"><dataField name="Sum of Amount" fld="2" subtotal="sum"/></dataFields>)"
            R"(<pivotTableStyleInfo name="PivotStyleLight16" showRowHeaders="1" showColHeaders="1" showRowStripes="0" showColStripes="0" showLastColumn="0"/>)"
            R"(</pivotTableDefinition>)";
        const std::string pt_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotCacheDefinition" Target="../pivotCache/pivotCacheDefinition1.xml"/>)"
            R"(</Relationships>)";
        const std::string pcd =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<pivotCacheDefinition xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" r:id="rId1" saveData="1" refreshOnLoad="0" recordCount="2">)"
            R"(<cacheSource type="worksheet"><worksheetSource ref="A1:C3" sheet="Data"/></cacheSource>)"
            R"(<cacheFields count="3"><cacheField name="Region"><sharedItems count="2"><s v="R0"/><s v="R1"/></sharedItems></cacheField>)"
            R"(<cacheField name="Channel"><sharedItems count="2"><s v="C0"/><s v="C1"/></sharedItems></cacheField>)"
            R"(<cacheField name="Amount"><sharedItems containsSemiMixedTypes="0" containsString="0" containsNumber="1" containsInteger="1" minValue="10" maxValue="20"/></cacheField>)"
            R"(</cacheFields></pivotCacheDefinition>)";
        const std::string pcd_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/pivotCacheRecords" Target="pivotCacheRecords1.xml"/>)"
            R"(</Relationships>)";
        const std::string pcr =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<pivotCacheRecords xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" count="2">)"
            R"(<r><x v="0"/><x v="0"/><n v="10"/></r><r><x v="1"/><x v="1"/><n v="20"/></r></pivotCacheRecords>)";
        const std::string z = build_zip({
            {"[Content_Types].xml", ct}, {"_rels/.rels", root_rels}, {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels}, {"xl/sharedStrings.xml", sst},
            {"xl/worksheets/sheet1.xml", s1}, {"xl/worksheets/sheet2.xml", s2},
            {"xl/worksheets/_rels/sheet2.xml.rels", s2_rels},
            {"xl/pivotTables/pivotTable1.xml", pt}, {"xl/pivotTables/_rels/pivotTable1.xml.rels", pt_rels},
            {"xl/pivotCache/pivotCacheDefinition1.xml", pcd},
            {"xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels", pcd_rels},
            {"xl/pivotCache/pivotCacheRecords1.xml", pcr},
        });
        openxml_doc_t* raw_d{};
        CHECK(openxml_doc_open_zip(env->get(), z.data(), z.size(), nullptr, &raw_d) == OPENXML_OK);
        openxml::fluent::Document d2(raw_d, openxml_doc_release);
        openxml_cmd_sheet_refresh_pivot_t rp{};
        rp.hdr.struct_size = sizeof(rp);
        rp.present_bits[0] = 3u;
        rp.sheet_locator = s("Report");
        rp.name = s("SalesPivot");
        openxml_edit_receipt_t rr{};
        CHECK(openxml_cmd_exec(d2.get(), nullptr, OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT, &rp, &rr, nullptr) == OPENXML_OK);
        auto read_part_local = [&](std::string_view uri) -> std::string {
            openxml_view_t* v{};
            if (openxml_view_acquire(d2.get(), &v) != OPENXML_OK || !v) return {};
            openxml::fluent::View vg(v, openxml_view_release);
            openxml_blob_lease_t* bl{};
            auto u = s(uri);
            std::string out;
            if (openxml_view_part(v, &u, &bl, nullptr) == OPENXML_OK && bl) {
                const void* p{}; uint64_t n{};
                if (openxml_blob_data(bl, &p, &n) == OPENXML_OK && p)
                    out.assign(static_cast<const char*>(p), static_cast<size_t>(n));
                openxml_blob_release(bl);
            }
            return out;
        };
        const std::string ptx = read_part_local("xl/pivotTables/pivotTable1.xml");
        const std::string pcdx = read_part_local("xl/pivotCache/pivotCacheDefinition1.xml");
        const std::string rptx = read_part_local("xl/worksheets/sheet2.xml");
        CHECK(ptx.find(R"(ref="A1:D5" firstHeaderRow="1" firstDataRow="2")") != std::string::npos);
        CHECK(pcdx.find(R"(saveData="1")") != std::string::npos);
        CHECK(pcdx.find(R"(maxValue="110")") != std::string::npos);
        CHECK(pcdx.find(R"(containsInteger="1")") != std::string::npos);
        CHECK(rptx.find("inlineStr") == std::string::npos);
        CHECK(rptx.find(R"(t="s")") != std::string::npos);
        CHECK(rptx.find("<v>130</v>") != std::string::npos);
        openxml_validation_report_t vrep{};
        CHECK(openxml_doc_validate(d2.get(), nullptr, &vrep, nullptr, 0, nullptr) == OPENXML_OK);
        CHECK(vrep.historical == 0 && vrep.current == 0 && vrep.introduced == 0);
    }
    return 0;
}

#endif // OPENXML_ENABLE_SHEET
