/**
 * @file WordTables.cpp
 * @brief Regression tests for word.tables (8 ops), atomic multi-column insertion,
 *        merge conflict policies (REJECT/EXPAND/SPLIT), 5-way tribool overwrite matrix,
 *        rollback/cancel isolation, legacy Word table edge cases, and L3 protocol parity.
 */

#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "word_tables:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "word_tables:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

inline openxml_slice_t make_slice(const void* ptr, uint32_t len, uint32_t elem_stride) noexcept {
    openxml_slice_t s{};
    s.ptr = ptr;
    s.len = len;
    s.elem_stride = elem_stride;
    return s;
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

std::string make_docx(std::string_view body_inner_xml) {
    std::string doc_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
        "xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">"
        "<w:body>";
    doc_xml.append(body_inner_xml);
    doc_xml.append("<w:sectPr/></w:body></w:document>");

    const std::string ct =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "</Types>";
    const std::string rels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships>";
    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", rels},
        {"word/document.xml", doc_xml},
    });
}

openxml_doc_t* open_docx_mem(openxml_env_t* env, const std::string& bytes) {
    openxml_doc_t* doc = nullptr;
    if (openxml_doc_open_zip(env, bytes.data(), bytes.size(), nullptr, &doc) != OPENXML_OK) {
        return nullptr;
    }
    return doc;
}

std::string read_doc_xml(openxml_doc_t* doc) {
    openxml_view_t* view = nullptr;
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return {};
    openxml_blob_lease_t* lease = nullptr;
    const openxml_str_t uri = str("word/document.xml");
    std::string out;
    if (openxml_view_part(view, &uri, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    openxml_view_release(view);
    return out;
}

std::string save_docx_mem(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease = nullptr;
    std::string out;
    if (openxml_doc_save_zip(doc, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    return out;
}

struct TreeBuilder {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t put_str(std::string_view s, uint32_t& out_len) {
        const uint32_t off = static_cast<uint32_t>(pool.size());
        pool.append(s);
        out_len = static_cast<uint32_t>(s.size());
        return off;
    }

    uint32_t add_node(uint32_t parent, uint8_t kind, std::string_view key = {}) {
        openxml_value_node_t n{};
        n.parent_idx = parent;
        n.kind = kind;
        if (!key.empty()) n.key_offset = put_str(key, n.key_len);
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        nodes.push_back(n);
        return idx;
    }

    uint32_t add_str(uint32_t parent, std::string_view key, std::string_view val) {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_TEXT, key);
        nodes[idx].text_offset = put_str(val, nodes[idx].text_len);
        return idx;
    }

    uint32_t add_int(uint32_t parent, std::string_view key, int64_t val) {
        const uint32_t idx = add_node(parent, OPENXML_VALUE_KIND_INTEGER, key);
        nodes[idx].integer_value = val;
        return idx;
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

struct ResultView {
    openxml_result_t* handle = nullptr;
    const openxml_result_view_t* view = nullptr;

    ~ResultView() {
        if (handle) openxml_result_release(handle);
    }

    bool open(openxml_doc_t* doc, std::string_view table_id = {}) {
        openxml_view_t* v = nullptr;
        if (openxml_view_acquire(doc, &v) != OPENXML_OK) return false;
        openxml_cmd_word_inspect_table_t req{};
        req.hdr.struct_size = sizeof(req);
        if (!table_id.empty()) {
            req.present_bits[0] |= (1u << 0);
            req.table_id = str(table_id);
        }
        const int rc = openxml_word_tables_inspect_table(v, &req, &handle, nullptr);
        openxml_view_release(v);
        if (rc != OPENXML_OK || !handle) return false;
        view = openxml_result_as_value(handle);
        return view != nullptr;
    }

    const openxml_value_node_t* nodes() const {
        return static_cast<const openxml_value_node_t*>(view->nodes.ptr);
    }
    uint32_t count() const { return view->nodes.len; }

    std::string_view key_of(uint32_t idx) const {
        const auto& n = nodes()[idx];
        return n.key_len ? std::string_view(view->utf8_pool.ptr + n.key_offset, n.key_len) : std::string_view{};
    }

    std::string_view str_of(uint32_t idx) const {
        const auto& n = nodes()[idx];
        return n.text_len ? std::string_view(view->utf8_pool.ptr + n.text_offset, n.text_len) : std::string_view{};
    }

    uint32_t find_child(uint32_t parent, std::string_view key) const {
        for (uint32_t i = parent + 1; i < count(); ++i) {
            if (nodes()[i].parent_idx == parent && key_of(i) == key) return i;
        }
        return UINT32_MAX;
    }

    std::vector<uint32_t> children_of(uint32_t parent) const {
        std::vector<uint32_t> out;
        for (uint32_t i = parent + 1; i < count(); ++i) {
            if (nodes()[i].parent_idx == parent) out.push_back(i);
        }
        return out;
    }

    int64_t int_field(uint32_t parent, std::string_view key, int64_t fallback = -1) const {
        const uint32_t c = find_child(parent, key);
        if (c == UINT32_MAX || nodes()[c].kind != OPENXML_VALUE_KIND_INTEGER) return fallback;
        return nodes()[c].integer_value;
    }

    std::string_view str_field(uint32_t parent, std::string_view key) const {
        const uint32_t c = find_child(parent, key);
        if (c == UINT32_MAX || nodes()[c].kind != OPENXML_VALUE_KIND_TEXT) return {};
        return str_of(c);
    }

    bool bool_field(uint32_t parent, std::string_view key, bool fallback = false) const {
        const uint32_t c = find_child(parent, key);
        if (c == UINT32_MAX || nodes()[c].kind != OPENXML_VALUE_KIND_BOOL) return fallback;
        return nodes()[c].integer_value != 0;
    }
};

// 1. add_table + inspect_table + row heights/alignment + nested table boundary + UTF-8 order
int test_add_inspect_and_nested_boundary(openxml_env_t* env) {
    const std::string body =
        "<w:p w14:paraId=\"10000001\"><w:r><w:t>Intro</w:t></w:r></w:p>"
        "<w:tbl>"
          "<w:tblPr><w:tblStyle w:val=\"LegacyGrid\"/></w:tblPr>"
          "<w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid>"
          "<w:tr>"
            "<w:tc>"
              "<w:p w14:paraId=\"10000002\"><w:r><w:t>OuterCell</w:t></w:r></w:p>"
              "<w:tbl>"
                "<w:tblGrid><w:gridCol w:w=\"1200\"/></w:tblGrid>"
                "<w:tr><w:tc><w:p><w:r><w:t>NestedKeep</w:t></w:r></w:p></w:tc></w:tr>"
              "</w:tbl>"
            "</w:tc>"
            "<w:tc><w:p><w:r><w:t>OuterRight</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
        "</w:tbl>";
    openxml_doc_t* doc = open_docx_mem(env, make_docx(body));
    REQUIRE(doc != nullptr);

    // Inspect summary: must see exactly 1 top-level body table (nested <w:tbl> is NOT counted)
    {
        ResultView rv;
        REQUIRE(rv.open(doc));
        REQUIRE(rv.int_field(0, "table_count") == 1);
        const uint32_t arr = rv.find_child(0, "tables");
        REQUIRE(arr != UINT32_MAX);
        const auto items = rv.children_of(arr);
        REQUIRE(items.size() == 1);
        REQUIRE(rv.str_field(items[0], "block_id") == "T2");
        REQUIRE(rv.int_field(items[0], "row_count") == 1);
        REQUIRE(rv.int_field(items[0], "col_count") == 2);
    }

    // Add a 2x3 UTF-8 table with explicit col_widths, row_heights, style, alignment, borders, repeat_header
    TreeBuilder tb;
    const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
    const uint32_t r0 = tb.add_node(root, OPENXML_VALUE_KIND_ARRAY);
    tb.add_str(r0, {}, "\xE5\xA7\x93\xE5\x90\x8D"); // 姓名
    tb.add_str(r0, {}, "\xE9\x83\xA8\xE9\x97\xA8"); // 部门
    tb.add_str(r0, {}, "\xE5\x88\x86\xE6\x95\xB0"); // 分数
    const uint32_t r1 = tb.add_node(root, OPENXML_VALUE_KIND_ARRAY);
    tb.add_str(r1, {}, "\xE5\xBC\xA0\xE4\xB8\x89"); // 张三
    tb.add_str(r1, {}, "\xE7\xA0\x94\xE5\x8F\x91"); // 研发
    tb.add_int(r1, {}, 98);

    const int64_t col_widths[3] = {1270000, 1905000, 1270000}; // 2000, 3000, 2000 dxa
    const int64_t row_heights[2] = {381000, 254000};          // 600, 400 dxa

    openxml_cmd_word_add_table_t add{};
    add.hdr.struct_size = sizeof(add);
    add.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) |
                          (1u << 5) | (1u << 6) | (1u << 7) | (1u << 15);
    add.data = tb.finish();
    add.style = str("TableGrid");
    add.col_widths_emu = make_slice(col_widths, 3, sizeof(int64_t));
    add.row_heights_emu = make_slice(row_heights, 2, sizeof(int64_t));
    add.row_height_rule = str("exact");
    add.alignment = str("center");
    add.borders = str("all");
    add.vertical_alignment = str("center");
    add.repeat_header = OPENXML_TRIBOOL_YES;

    openxml_edit_receipt_t receipt{};
    REQUIRE(openxml_word_tables_add_table(doc, nullptr, &add, &receipt, nullptr) == OPENXML_OK);
    REQUIRE(receipt.revision == 1);
    REQUIRE(receipt.changed == 6);

    // Inspect summary & detail by "table:1" and "uid:10000002"
    {
        ResultView rv;
        REQUIRE(rv.open(doc));
        REQUIRE(rv.int_field(0, "table_count") == 2);
    }
    {
        ResultView rv;
        REQUIRE(rv.open(doc, "table:1"));
        REQUIRE(rv.int_field(0, "table_index") == 1);
        REQUIRE(rv.int_field(0, "row_count") == 2);
        REQUIRE(rv.int_field(0, "col_count") == 3);
        REQUIRE(rv.str_field(0, "tbl_style") == "TableGrid");
        REQUIRE(rv.str_field(0, "alignment") == "center");
        const uint32_t gcols = rv.find_child(0, "grid_cols_dxa");
        REQUIRE(gcols != UINT32_MAX);
        const auto gc = rv.children_of(gcols);
        REQUIRE(gc.size() == 3);
        REQUIRE(rv.nodes()[gc[0]].integer_value == 2000);
        REQUIRE(rv.nodes()[gc[1]].integer_value == 3000);
        REQUIRE(rv.nodes()[gc[2]].integer_value == 2000);

        const uint32_t rows = rv.find_child(0, "rows");
        const auto rlist = rv.children_of(rows);
        REQUIRE(rlist.size() == 2);
        REQUIRE(rv.int_field(rlist[0], "height_dxa") == 600);
        REQUIRE(rv.str_field(rlist[0], "height_rule") == "exact");
        REQUIRE(rv.bool_field(rlist[0], "is_header") == true);
        REQUIRE(rv.int_field(rlist[1], "height_dxa") == 400);
        const auto r0_cells = rv.children_of(rv.find_child(rlist[0], "cells"));
        REQUIRE(r0_cells.size() == 3);
        REQUIRE(rv.str_field(r0_cells[0], "text") == "\xE5\xA7\x93\xE5\x90\x8D");
        REQUIRE(rv.str_field(r0_cells[0], "v_align") == "center");
    }
    {
        ResultView rv;
        REQUIRE(rv.open(doc, "uid:10000002"));
        REQUIRE(rv.int_field(0, "table_index") == 0);
    }

    // Nested table must remain intact in word/document.xml
    const std::string xml = read_doc_xml(doc);
    REQUIRE(xml.find("NestedKeep") != std::string::npos);

    openxml_doc_release(doc);
    return 0;
}

// 2. Benchmark word.table.insert_columns: atomic v2->v3, 3 merge policies, style/grid, rollback/cancel/63-col
int test_insert_columns_benchmark(openxml_env_t* env) {
    const std::string base_body =
        "<w:tbl>"
          "<w:tblPr><w:tblStyle w:val=\"TableGrid\"/></w:tblPr>"
          "<w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
          "<w:tr>"
            "<w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/><w:gridSpan w:val=\"2\"/><w:shd w:val=\"clear\" w:fill=\"FFEEAA\"/></w:tcPr>"
              "<w:p><w:r><w:t>Merged01</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>"
              "<w:p><w:r><w:t>R0C2</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
          "<w:tr>"
            "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/><w:shd w:val=\"clear\" w:fill=\"DDEEFF\"/></w:tcPr>"
              "<w:p><w:r><w:t>R1C0</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>"
              "<w:p><w:r><w:t>R1C1</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>"
              "<w:p><w:r><w:t>R1C2</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
        "</w:tbl>";

    // 2A. Atomic 2-column insertion at col 2 (no merge conflict), single revision v2 -> v3
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(base_body));
        REQUIRE(doc != nullptr);

        // Bump revision v0 -> v1 -> v2 with cell updates so insert_columns verifies exact v2 -> v3
        TreeBuilder utb;
        const uint32_t uroot = utb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t uobj = utb.add_node(uroot, OPENXML_VALUE_KIND_OBJECT);
        utb.add_int(uobj, "row", 1);
        utb.add_int(uobj, "column", 2);
        utb.add_str(uobj, "text", "R1C2_v2");
        openxml_cmd_word_update_table_cells_t ureq{};
        ureq.hdr.struct_size = sizeof(ureq);
        ureq.table_id = str("table:0");
        ureq.cells = utb.finish();
        openxml_edit_receipt_t r_v1{};
        REQUIRE(openxml_word_tables_update_table_cells(doc, nullptr, &ureq, &r_v1, nullptr) == OPENXML_OK);
        REQUIRE(r_v1.revision == 1);
        openxml_edit_receipt_t r_v2{};
        REQUIRE(openxml_word_tables_update_table_cells(doc, nullptr, &ureq, &r_v2, nullptr) == OPENXML_OK);
        REQUIRE(r_v2.revision == 2);

        // Insert 2 columns at col 2 in a single atomic revision: v2 -> v3
        const int64_t widths[2] = {952500, 1270000}; // 1500, 2000 dxa
        const openxml_str_t init_texts[2] = {str("N0A"), str("N0B")};
        openxml_cmd_word_insert_columns_t ins{};
        ins.hdr.struct_size = sizeof(ins);
        ins.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3) | (1u << 4) | (1u << 5);
        ins.table_locator = str("table:0");
        ins.col_widths_emu = make_slice(widths, 2, sizeof(int64_t));
        ins.initial_cell_texts = make_slice(init_texts, 2, sizeof(openxml_str_t));
        ins.insert_at_col0 = 2;
        ins.col_count = 2;
        ins.copy_adjacent_style = OPENXML_TRIBOOL_YES;
        ins.adjust_table_grid = OPENXML_TRIBOOL_YES;
        ins.merge_conflict_policy = OPENXML_MERGE_CONFLICT_POLICY_REJECT;

        openxml_edit_receipt_t r_v3{};
        REQUIRE_RC(openxml_word_table_insert_columns(doc, nullptr, &ins, &r_v3, nullptr), OPENXML_OK);
        REQUIRE(r_v3.revision == 3);
        REQUIRE(r_v3.changed == 2);

        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        REQUIRE(rv.int_field(0, "col_count") == 5);
        const auto gc = rv.children_of(rv.find_child(0, "grid_cols_dxa"));
        REQUIRE(gc.size() == 5);
        REQUIRE(rv.nodes()[gc[2]].integer_value == 1500);
        REQUIRE(rv.nodes()[gc[3]].integer_value == 2000);
        const auto rlist = rv.children_of(rv.find_child(0, "rows"));
        const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
        REQUIRE(r0c.size() == 4);
        REQUIRE(rv.str_field(r0c[1], "text") == "N0A");
        REQUIRE(rv.str_field(r0c[1], "shading") == "FFEEAA");
        REQUIRE(rv.str_field(r0c[2], "text") == "N0B");
        REQUIRE(rv.str_field(r0c[3], "text") == "R0C2");

        // Out-of-range (insert_at_col0 = 99) -> full rollback, revision stays 3
        const std::string xml_before = read_doc_xml(doc);
        ins.insert_at_col0 = 99;
        REQUIRE(openxml_word_table_insert_columns(doc, nullptr, &ins, &r_v3, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(read_doc_xml(doc) == xml_before);

        // Exceeding 63-col OOXML limit (5 + 60 = 65 > 63) -> rejected, revision stays 3
        ins.insert_at_col0 = 0;
        ins.col_count = 60;
        ins.present_bits[0] &= ~((1u << 0) | (1u << 1));
        REQUIRE(openxml_word_table_insert_columns(doc, nullptr, &ins, &r_v3, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(read_doc_xml(doc) == xml_before);

        // Cancellation via pre-requested cancel token -> OPENXML_ERR_CANCELLED, zero side effects, then retry succeeds
        openxml_cancel_t* cancel = nullptr;
        REQUIRE(openxml_cancel_create(env, &cancel) == OPENXML_OK);
        REQUIRE(openxml_cancel_request(cancel) == OPENXML_OK);
        ins.col_count = 1;
        ins.insert_at_col0 = 0;
        REQUIRE(openxml_cmd_exec_cancelable(doc, nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS,
                                            &ins, &r_v3, nullptr, cancel) == OPENXML_ERR_CANCELLED);
        openxml_cancel_release(cancel);
        REQUIRE(read_doc_xml(doc) == xml_before);

        // Clean retry after cancel succeeds and produces revision 4
        REQUIRE(openxml_word_table_insert_columns(doc, nullptr, &ins, &r_v3, nullptr) == OPENXML_OK);
        REQUIRE(r_v3.revision == 4);

        openxml_doc_release(doc);
    }

    // 2B. MergeConflictPolicy = REJECT / EXPAND / SPLIT at col 1 (strictly inside row 0's [0..1] gridSpan)
    {
        // REJECT
        openxml_doc_t* doc_r = open_docx_mem(env, make_docx(base_body));
        REQUIRE(doc_r != nullptr);
        const std::string xml_before = read_doc_xml(doc_r);
        openxml_cmd_word_insert_columns_t ins{};
        ins.hdr.struct_size = sizeof(ins);
        ins.present_bits[0] = (1u << 5);
        ins.table_locator = str("table:0");
        ins.insert_at_col0 = 1;
        ins.col_count = 2;
        ins.merge_conflict_policy = OPENXML_MERGE_CONFLICT_POLICY_REJECT;
        openxml_edit_receipt_t rec{};
        REQUIRE(openxml_word_table_insert_columns(doc_r, nullptr, &ins, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(read_doc_xml(doc_r) == xml_before);
        openxml_doc_release(doc_r);

        // EXPAND
        openxml_doc_t* doc_e = open_docx_mem(env, make_docx(base_body));
        REQUIRE(doc_e != nullptr);
        ins.merge_conflict_policy = OPENXML_MERGE_CONFLICT_POLICY_EXPAND;
        REQUIRE(openxml_word_table_insert_columns(doc_e, nullptr, &ins, &rec, nullptr) == OPENXML_OK);
        REQUIRE(rec.revision == 1);
        {
            ResultView rv;
            REQUIRE(rv.open(doc_e, "table:0"));
            REQUIRE(rv.int_field(0, "col_count") == 5);
            const auto rlist = rv.children_of(rv.find_child(0, "rows"));
            const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
            REQUIRE(r0c.size() == 2);
            REQUIRE(rv.int_field(r0c[0], "grid_span") == 4);
            REQUIRE(rv.str_field(r0c[0], "text") == "Merged01");
            const auto r1c = rv.children_of(rv.find_child(rlist[1], "cells"));
            REQUIRE(r1c.size() == 5);
        }
        openxml_doc_release(doc_e);

        // SPLIT
        openxml_doc_t* doc_s = open_docx_mem(env, make_docx(base_body));
        REQUIRE(doc_s != nullptr);
        ins.merge_conflict_policy = OPENXML_MERGE_CONFLICT_POLICY_SPLIT;
        ins.present_bits[0] |= (1u << 3);
        ins.copy_adjacent_style = OPENXML_TRIBOOL_NO;
        REQUIRE(openxml_word_table_insert_columns(doc_s, nullptr, &ins, &rec, nullptr) == OPENXML_OK);
        REQUIRE(rec.revision == 1);
        {
            ResultView rv;
            REQUIRE(rv.open(doc_s, "table:0"));
            REQUIRE(rv.int_field(0, "col_count") == 5);
            const auto rlist = rv.children_of(rv.find_child(0, "rows"));
            const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
            REQUIRE(r0c.size() == 5);
            REQUIRE(rv.int_field(r0c[0], "grid_span") == 1);
            REQUIRE(rv.str_field(r0c[0], "text") == "Merged01");
            REQUIRE(rv.str_field(r0c[1], "shading").empty());
            REQUIRE(rv.str_field(r0c[4], "text") == "R0C2");
        }
        openxml_doc_release(doc_s);
    }
    return 0;
}

// 3. merge_table_cells: 5-way tribool test + discard_content + gridBefore/hMerge refusal
int test_merge_and_tribool_5way(openxml_env_t* env) {
    const std::string body =
        "<w:tbl>"
          "<w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
          "<w:tr>"
            "<w:tc><w:p><w:r><w:t>A0</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>B0</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>C0</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
          "<w:tr>"
            "<w:tc><w:p><w:r><w:t>A1</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>B1</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>C1</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
        "</w:tbl>";
    openxml_doc_t* doc = open_docx_mem(env, make_docx(body));
    REQUIRE(doc != nullptr);

    // Step 1: Merge (0,0)-(0,1) with discard_content unset (defaults to false -> preserves "A0 B0")
    openxml_cmd_word_merge_table_cells_t m{};
    m.hdr.struct_size = sizeof(m);
    m.present_bits[0] = 0xFu;
    m.table_id = str("table:0");
    m.start_row0 = 0; m.start_col0 = 0;
    m.end_row0 = 0;   m.end_col0 = 1;
    openxml_edit_receipt_t rec{};
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_OK);
    REQUIRE(rec.revision == 1);
    {
        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        const auto rlist = rv.children_of(rv.find_child(0, "rows"));
        const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
        REQUIRE(r0c.size() == 2);
        REQUIRE(rv.int_field(r0c[0], "grid_span") == 2);
        REQUIRE(rv.str_field(r0c[0], "text") == "A0\nB0");
    }

    // Step 2: 5-way tribool matrix for allow_overwrite_existing_merge (bit 5)
    const std::string xml_v2 = read_doc_xml(doc);
    m.start_row0 = 0; m.start_col0 = 1;
    m.end_row0 = 1;   m.end_col0 = 2;

    // Way 1: bit 5 unset -> TX_CONFLICT
    m.present_bits[0] = 0xFu;
    m.allow_overwrite_existing_merge = OPENXML_TRIBOOL_YES;
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
    REQUIRE(read_doc_xml(doc) == xml_v2);

    // Way 2: bit 5 set, OPENXML_TRIBOOL_UNSET (0) -> TX_CONFLICT
    m.present_bits[0] = 0xFu | (1u << 5);
    m.allow_overwrite_existing_merge = OPENXML_TRIBOOL_UNSET;
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
    REQUIRE(read_doc_xml(doc) == xml_v2);

    // Way 3: bit 5 set, OPENXML_TRIBOOL_NO (1) -> TX_CONFLICT
    m.allow_overwrite_existing_merge = OPENXML_TRIBOOL_NO;
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
    REQUIRE(read_doc_xml(doc) == xml_v2);

    // Way 4: bit 5 set, invalid tribool value (3) -> OPENXML_ERR_INVALID_ARGUMENT (preflight)
    m.allow_overwrite_existing_merge = 3;
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE(read_doc_xml(doc) == xml_v2);

    // Way 5: bit 5 set, OPENXML_TRIBOOL_YES (2) + discard_content = YES -> OPENXML_OK
    m.present_bits[0] = 0xFu | (1u << 4) | (1u << 5);
    m.discard_content = OPENXML_TRIBOOL_YES;
    m.allow_overwrite_existing_merge = OPENXML_TRIBOOL_YES;
    REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_OK);
    REQUIRE(rec.revision == 2);
    {
        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        const auto rlist = rv.children_of(rv.find_child(0, "rows"));
        const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
        const auto r1c = rv.children_of(rv.find_child(rlist[1], "cells"));
        REQUIRE(r0c.size() == 2);
        REQUIRE(rv.int_field(r0c[0], "grid_span") == 1);
        REQUIRE(rv.int_field(r0c[1], "grid_span") == 2);
        REQUIRE(rv.str_field(r0c[1], "v_merge") == "restart");
        REQUIRE(r1c.size() == 2);
        REQUIRE(rv.int_field(r1c[1], "grid_span") == 2);
        REQUIRE(rv.str_field(r1c[1], "v_merge") == "continue");
    }
    openxml_doc_release(doc);

    // Step 3: Legacy regression - refuse skipped columns (gridBefore) and legacy w:hMerge
    const std::string bad_body =
        "<w:tbl>"
          "<w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
          "<w:tr><w:trPr><w:gridBefore w:val=\"1\"/></w:trPr><w:tc><w:p><w:r><w:t>Skip</w:t></w:r></w:p></w:tc></w:tr>"
          "<w:tr><w:tc><w:tcPr><w:hMerge w:val=\"restart\"/></w:tcPr><w:p/></w:tc><w:tc><w:tcPr><w:hMerge/></w:tcPr><w:p/></w:tc></w:tr>"
        "</w:tbl>";
    openxml_doc_t* bad_doc = open_docx_mem(env, make_docx(bad_body));
    REQUIRE(bad_doc != nullptr);
    openxml_cmd_word_merge_table_cells_t bm{};
    bm.hdr.struct_size = sizeof(bm);
    bm.present_bits[0] = 0xFu | (1u << 5);
    bm.table_id = str("table:0");
    bm.start_row0 = 0; bm.start_col0 = 0;
    bm.end_row0 = 1;   bm.end_col0 = 1;
    bm.allow_overwrite_existing_merge = OPENXML_TRIBOOL_YES;
    REQUIRE(openxml_word_tables_merge_table_cells(bad_doc, nullptr, &bm, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
    openxml_doc_release(bad_doc);
    return 0;
}

// 4. insert_table_rows, delete_table_rows (with vMerge promotion & conflict guard), delete_table_columns (with gridSpan)
int test_rows_and_columns_ops(openxml_env_t* env) {
    const std::string body =
        "<w:tbl>"
          "<w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>"
          "<w:tr>"
            "<w:tc><w:tcPr><w:vMerge w:val=\"restart\"/></w:tcPr><w:p><w:r><w:t>VM0</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:tcPr><w:gridSpan w:val=\"2\"/></w:tcPr><w:p><w:r><w:t>Span0</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
          "<w:tr>"
            "<w:tc><w:tcPr><w:vMerge/></w:tcPr><w:p><w:r><w:t>VM1</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>R1C1</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>R1C2</w:t></w:r></w:p></w:tc>"
          "</w:tr>"
        "</w:tbl>";
    openxml_doc_t* doc = open_docx_mem(env, make_docx(body));
    REQUIRE(doc != nullptr);

    openxml_edit_receipt_t rec{};
    const std::string xml_v1 = read_doc_xml(doc);

    // 4A. Inserting a row at index 1 cuts across vMerge [0..1] -> TX_CONFLICT, table intact
    {
        openxml_cmd_word_insert_table_rows_t ir{};
        ir.hdr.struct_size = sizeof(ir);
        ir.present_bits[0] = (1u << 2) | (1u << 3);
        ir.table_id = str("table:0");
        ir.index_row0 = 1;
        ir.count = 1;
        REQUIRE(openxml_word_tables_insert_table_rows(doc, nullptr, &ir, &rec, nullptr) == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(read_doc_xml(doc) == xml_v1);

        // Out-of-range row index -> OUT_OF_RANGE, table intact
        ir.index_row0 = 9;
        REQUIRE(openxml_word_tables_insert_table_rows(doc, nullptr, &ir, &rec, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(read_doc_xml(doc) == xml_v1);
    }

    // 4B. Append 1 row with 1D values and row height
    {
        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        tb.add_str(root, {}, "R2C0");
        tb.add_str(root, {}, "R2C1");
        tb.add_str(root, {}, "R2C2");
        openxml_cmd_word_insert_table_rows_t ir{};
        ir.hdr.struct_size = sizeof(ir);
        ir.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 4);
        ir.table_id = str("table:0");
        ir.values = tb.finish();
        ir.row_height_rule = str("atLeast");
        ir.row_height_pt100 = 2400; // 24pt = 480 dxa
        REQUIRE(openxml_word_tables_insert_table_rows(doc, nullptr, &ir, &rec, nullptr) == OPENXML_OK);
        REQUIRE(rec.revision == 1);
    }

    // 4C. Delete row 0 (top of vMerge) -> row 1 col 0 must be promoted from continue to restart
    {
        openxml_cmd_word_delete_table_rows_t dr{};
        dr.hdr.struct_size = sizeof(dr);
        dr.present_bits[0] = (1u << 1);
        dr.table_id = str("table:0");
        dr.index_row0 = 0;
        REQUIRE(openxml_word_tables_delete_table_rows(doc, nullptr, &dr, &rec, nullptr) == OPENXML_OK);
        REQUIRE(rec.revision == 2);

        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        REQUIRE(rv.int_field(0, "row_count") == 2);
        const auto rlist = rv.children_of(rv.find_child(0, "rows"));
        const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
        REQUIRE(rv.str_field(r0c[0], "v_merge") == "restart");
        REQUIRE(rv.int_field(rlist[1], "height_dxa") == 480);
    }

    // 4D. Delete column inside gridSpan
    {
        openxml_cmd_word_merge_table_cells_t m{};
        m.hdr.struct_size = sizeof(m);
        m.present_bits[0] = 0xFu;
        m.table_id = str("table:0");
        m.start_row0 = 0; m.start_col0 = 1;
        m.end_row0 = 0;   m.end_col0 = 2;
        REQUIRE(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rec, nullptr) == OPENXML_OK);

        openxml_cmd_word_delete_table_columns_t dc{};
        dc.hdr.struct_size = sizeof(dc);
        dc.present_bits[0] = (1u << 0);
        dc.table_id = str("table:0");
        dc.index_col0 = 1;
        REQUIRE(openxml_word_tables_delete_table_columns(doc, nullptr, &dc, &rec, nullptr) == OPENXML_OK);

        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        REQUIRE(rv.int_field(0, "col_count") == 2);
        const auto rlist = rv.children_of(rv.find_child(0, "rows"));
        const auto r0c = rv.children_of(rv.find_child(rlist[0], "cells"));
        REQUIRE(r0c.size() == 2);
        REQUIRE(rv.int_field(r0c[1], "grid_span") == 1);

        // Out-of-range delete_table_columns -> OUT_OF_RANGE
        dc.index_col0 = 5;
        REQUIRE(openxml_word_tables_delete_table_columns(doc, nullptr, &dc, &rec, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        // Delete remaining 2nd col -> 1 col left; deleting last remaining col -> TX_CONFLICT
        dc.index_col0 = 1;
        REQUIRE_RC(openxml_word_tables_delete_table_columns(doc, nullptr, &dc, &rec, nullptr), OPENXML_OK);
        dc.index_col0 = 0;
        REQUIRE_RC(openxml_word_tables_delete_table_columns(doc, nullptr, &dc, &rec, nullptr), OPENXML_ERR_TX_CONFLICT);
    }

    // 4E. Delete all remaining rows -> TX_CONFLICT
    {
        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        tb.add_int(root, {}, 0);
        tb.add_int(root, {}, 1);
        openxml_cmd_word_delete_table_rows_t dr{};
        dr.hdr.struct_size = sizeof(dr);
        dr.present_bits[0] = (1u << 0);
        dr.table_id = str("table:0");
        dr.rows = tb.finish();
        REQUIRE_RC(openxml_word_tables_delete_table_rows(doc, nullptr, &dr, &rec, nullptr), OPENXML_ERR_TX_CONFLICT);
    }

    openxml_doc_release(doc);
    return 0;
}

// 5. Transaction savepoint rollback + ZIP save/reopen roundtrip + L3 protocol parity
int test_tx_roundtrip_and_protocol(openxml_env_t* env) {
    openxml_doc_t* doc = open_docx_mem(env, make_docx("<w:p><w:r><w:t>Root</w:t></w:r></w:p>"));
    REQUIRE(doc != nullptr);

    // Add initial 2x2 table
    openxml_cmd_word_add_table_t add{};
    add.hdr.struct_size = sizeof(add);
    add.present_bits[0] = (1u << 10) | (1u << 11);
    add.rows = 2;
    add.columns = 2;
    openxml_edit_receipt_t rec{};
    REQUIRE(openxml_word_tables_add_table(doc, nullptr, &add, &rec, nullptr) == OPENXML_OK);

    // Savepoint rollback inside explicit transaction
    openxml_tx_t* tx = nullptr;
    REQUIRE(openxml_tx_begin(doc, nullptr, &tx) == OPENXML_OK);
    uint64_t sp = 0;
    REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);
    openxml_cmd_word_insert_columns_t ins{};
    ins.hdr.struct_size = sizeof(ins);
    ins.table_locator = str("table:0");
    ins.insert_at_col0 = 1;
    ins.col_count = 2;
    REQUIRE(openxml_word_table_insert_columns(doc, tx, &ins, &rec, nullptr) == OPENXML_OK);
    REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
    uint64_t candidate = 0;
    REQUIRE(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_OK);
    REQUIRE(openxml_tx_publish(tx, candidate) == OPENXML_OK);
    openxml_tx_release(tx);
    {
        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        REQUIRE(rv.int_field(0, "col_count") == 2); // reverted cleanly
    }

    // Commit a real 2-column insertion, save to ZIP, reopen and verify
    REQUIRE(openxml_word_table_insert_columns(doc, nullptr, &ins, &rec, nullptr) == OPENXML_OK);
    const std::string saved = save_docx_mem(doc);
    REQUIRE(!saved.empty());
    openxml_doc_release(doc);

    openxml_doc_t* reopened = open_docx_mem(env, saved);
    REQUIRE(reopened != nullptr);
    {
        ResultView rv;
        REQUIRE(rv.open(reopened, "table:0"));
        REQUIRE(rv.int_field(0, "row_count") == 2);
        REQUIRE(rv.int_field(0, "col_count") == 4);
    }
    openxml_doc_release(reopened);

#ifdef TEST_PROTOCOL
    {
        using namespace openxml::protocol;
        openxml_doc_t* pdoc = open_docx_mem(env, make_docx("<w:p><w:r><w:t>Proto</w:t></w:r></w:p>"));
        REQUIRE(pdoc != nullptr);

        std::string resp;
        REQUIRE(execute_encoded(pdoc, nullptr, "word.add_table", Encoding::Json,
                                R"({"rows":2,"columns":3,"data":[["H1","H2","H3"],["V1","V2","V3"]]})", resp) == OPENXML_OK);
        REQUIRE(execute_encoded(pdoc, nullptr, "word.insert_table_columns", Encoding::Json,
                                R"({"table_locator":"table:0","insert_at_col0":1,"col_count":2})", resp) == OPENXML_OK);
        REQUIRE_RC(execute_encoded(pdoc, nullptr, "word.merge_table_cells", Encoding::Json,
                                   R"({"table_id":"table:0","start_row":0,"start_col":0,"end_row":0,"end_col":1})", resp), OPENXML_OK);
        // Overlapping merge without allow_overwrite_existing_merge must fail via protocol too
        REQUIRE_RC(execute_encoded(pdoc, nullptr, "word.merge_table_cells", Encoding::Json,
                                   R"({"table_id":"table:0","start_row":0,"start_col":1,"end_row":0,"end_col":2})", resp), OPENXML_ERR_TX_CONFLICT);

        // Inspect via JSON, CBOR, MsgPack
        constexpr Encoding formats[] = {Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
        for (auto fmt : formats) {
            openxml_view_t* view = nullptr;
            REQUIRE(openxml_view_acquire(pdoc, &view) == OPENXML_OK);
            auto req_payload = transcode(Encoding::Json, fmt, R"({"table_id":"table:0"})");
            REQUIRE(req_payload);
            std::string inspect_resp;
            REQUIRE(execute_encoded(pdoc, view, "word.inspect_table", fmt, *req_payload, inspect_resp) == OPENXML_OK);
            openxml_view_release(view);
            auto json_resp = transcode(fmt, Encoding::Json, inspect_resp);
            REQUIRE(json_resp);
            auto parsed = ParseJson(*json_resp);
            REQUIRE(parsed && parsed->IsObject());
            const auto* result = parsed->Find("result");
            REQUIRE(result && result->IsObject());
            REQUIRE(result->Find("col_count") && result->Find("col_count")->AsInt() == 5);
        }
        openxml_doc_release(pdoc);
    }
#endif
    return 0;
}

} // namespace

int test_table_safety_and_fidelity_regressions(openxml_env_t* env) {
    // Updating merged non-anchor cells (gridSpan interior & vMerge continue) rejects atomically.
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="2000"/><w:gridCol w:w="2000"/></w:tblGrid>)"
            R"(<w:tr><w:tc><w:tcPr><w:gridSpan w:val="2"/><w:vMerge w:val="restart"/></w:tcPr><w:p><w:r><w:t>Anchor</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:tcPr><w:gridSpan w:val="2"/><w:vMerge/></w:tcPr><w:p/></w:tc></w:tr></w:tbl>)"));
        REQUIRE(doc != nullptr);
        uint32_t st{}; uint64_t rev0{}, rev1{};
        REQUIRE(openxml_doc_state(doc, &st, &rev0) == OPENXML_OK);

        auto send_cell_update = [&](uint32_t r0, uint32_t c0, std::string_view txt) -> int32_t {
            TreeBuilder tb;
            const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
            const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
            tb.add_int(obj, "row", static_cast<int64_t>(r0));
            tb.add_int(obj, "col", static_cast<int64_t>(c0));
            tb.add_str(obj, "text", txt);
            openxml_cmd_word_update_table_cells_t req{};
            req.hdr.struct_size = sizeof(req);
            req.table_id = str("table:0");
            req.cells = tb.finish();
            openxml_edit_receipt_t rcpt{};
            return openxml_word_tables_update_table_cells(doc, nullptr, &req, &rcpt, nullptr);
        };
        // Mixed batch: valid anchor + interior gridSpan (0,1) must reject without modifying anchor.
        {
            TreeBuilder tb;
            const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
            const uint32_t o0 = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
            tb.add_int(o0, "row", 0); tb.add_int(o0, "col", 0); tb.add_str(o0, "text", "Bad");
            const uint32_t o1 = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
            tb.add_int(o1, "row", 0); tb.add_int(o1, "col", 1); tb.add_str(o1, "text", "Interior");
            openxml_cmd_word_update_table_cells_t req{};
            req.hdr.struct_size = sizeof(req);
            req.table_id = str("table:0");
            req.cells = tb.finish();
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        }
        REQUIRE_RC(send_cell_update(1, 0, "Hidden"), OPENXML_ERR_TX_CONFLICT);
        REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK && rev1 == rev0);
        REQUIRE(read_doc_xml(doc).find("Anchor") != std::string::npos);
        // Retry anchor alone succeeds.
        REQUIRE_RC(send_cell_update(0, 0, "UpdatedAnchor"), OPENXML_OK);
        REQUIRE(read_doc_xml(doc).find("UpdatedAnchor") != std::string::npos);
        openxml_doc_release(doc);
    }

    // Nested table cells reject destructive text overwrite and survive merge(discard_content=NO).
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="2500"/><w:gridCol w:w="2500"/></w:tblGrid>)"
            R"(<w:tr><w:tc><w:p><w:r><w:t>Outer</w:t></w:r></w:p>)"
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="1000"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>NestedKeep</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
            R"(</w:tc><w:tc><w:p><w:r><w:t>Right</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"));
        REQUIRE(doc != nullptr);
        uint32_t st{}; uint64_t rev0{}, rev1{};
        REQUIRE(openxml_doc_state(doc, &st, &rev0) == OPENXML_OK);

        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
        tb.add_int(obj, "row", 0); tb.add_int(obj, "col", 0); tb.add_str(obj, "text", "Overwrite");
        openxml_cmd_word_update_table_cells_t ureq{};
        ureq.hdr.struct_size = sizeof(ureq);
        ureq.table_id = str("table:0");
        ureq.cells = tb.finish();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &ureq, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK && rev1 == rev0);
        REQUIRE(read_doc_xml(doc).find("NestedKeep") != std::string::npos);

        // Merge (0,0):(0,1) with discard_content=NO must preserve nested table XML.
        openxml_cmd_word_merge_table_cells_t mreq{};
        mreq.hdr.struct_size = sizeof(mreq);
        mreq.present_bits[0] = 0xFu | (1u << 4);
        mreq.table_id = str("table:0");
        mreq.start_row0 = 0; mreq.start_col0 = 0; mreq.end_row0 = 0; mreq.end_col0 = 1;
        mreq.discard_content = OPENXML_TRIBOOL_NO;
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &mreq, &rcpt, nullptr), OPENXML_OK);
        const std::string merged_xml = read_doc_xml(doc);
        REQUIRE(merged_xml.find("NestedKeep") != std::string::npos);
        REQUIRE(merged_xml.find("Right") != std::string::npos);
        openxml_doc_release(doc);
    }

    // Overwriting A1:B1 with B1:C1 must NOT split unrelated vertical merge B4:B5.
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="1500"/><w:gridCol w:w="1500"/><w:gridCol w:w="1500"/></w:tblGrid>)"
            R"(<w:tr><w:tc><w:tcPr><w:gridSpan w:val="2"/></w:tcPr><w:p><w:r><w:t>A1B1</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>C1</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p/></w:tc><w:tc><w:p/></w:tc><w:tc><w:p/></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p/></w:tc><w:tc><w:p/></w:tc><w:tc><w:p/></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p/></w:tc><w:tc><w:tcPr><w:vMerge w:val="restart"/></w:tcPr><w:p><w:r><w:t>B4</w:t></w:r></w:p></w:tc><w:tc><w:p/></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p/></w:tc><w:tc><w:tcPr><w:vMerge/></w:tcPr><w:p/></w:tc><w:tc><w:p/></w:tc></w:tr></w:tbl>)"));
        REQUIRE(doc != nullptr);
        openxml_cmd_word_merge_table_cells_t mreq{};
        mreq.hdr.struct_size = sizeof(mreq);
        mreq.present_bits[0] = 0xFu | (1u << 5);
        mreq.table_id = str("table:0");
        mreq.start_row0 = 0; mreq.start_col0 = 1; mreq.end_row0 = 0; mreq.end_col0 = 2;
        mreq.allow_overwrite_existing_merge = OPENXML_TRIBOOL_NO;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &mreq, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

        mreq.allow_overwrite_existing_merge = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &mreq, &rcpt, nullptr), OPENXML_OK);
        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        const auto rows = rv.children_of(rv.find_child(0, "rows"));
        REQUIRE(rows.size() == 5);
        const auto r3 = rv.children_of(rv.find_child(rows[3], "cells"));
        const auto r4 = rv.children_of(rv.find_child(rows[4], "cells"));
        REQUIRE(rv.str_field(r3[1], "v_merge") == "restart");
        REQUIRE(rv.str_field(r4[1], "v_merge") == "continue");
        openxml_doc_release(doc);
    }

    // gridBefore / gridAfter tables reject insert_columns and delete_table_columns cleanly.
    for (const char* trpr : {R"(<w:trPr><w:gridBefore w:val="1"/></w:trPr>)",
                             R"(<w:trPr><w:gridAfter w:val="1"/></w:trPr>)"}) {
        std::string tbl =
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="1000"/><w:gridCol w:w="1000"/><w:gridCol w:w="1000"/></w:tblGrid><w:tr>)";
        tbl += trpr;
        tbl += R"(<w:tc><w:p><w:r><w:t>B</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>C</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        openxml_doc_t* doc = open_docx_mem(env, make_docx(tbl));
        REQUIRE(doc != nullptr);
        uint32_t st{}; uint64_t rev0{}, rev1{};
        REQUIRE(openxml_doc_state(doc, &st, &rev0) == OPENXML_OK);

        openxml_cmd_word_insert_columns_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.table_locator = str("table:0");
        ireq.insert_at_col0 = 0;
        ireq.col_count = 1;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_table_insert_columns(doc, nullptr, &ireq, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

        openxml_cmd_word_delete_table_columns_t dreq{};
        dreq.hdr.struct_size = sizeof(dreq);
        dreq.present_bits[0] = (1u << 0);
        dreq.table_id = str("table:0");
        dreq.index_col0 = 0;
        REQUIRE_RC(openxml_word_tables_delete_table_columns(doc, nullptr, &dreq, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK && rev1 == rev0);
        openxml_doc_release(doc);
    }

    // Editing another cell preserves untouched tcW pct width and tblHeader val="0".
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="2500"/><w:gridCol w:w="2500"/></w:tblGrid>)"
            R"(<w:tr><w:trPr><w:tblHeader w:val="0"/></w:trPr>)"
            R"(<w:tc><w:tcPr><w:tcW w:w="2500" w:type="pct"/></w:tcPr><w:p><w:r><w:t>H0</w:t></w:r></w:p></w:tc>)"
            R"(<w:tc><w:p><w:r><w:t>H1</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:p><w:r><w:t>A</w:t></w:r></w:p></w:tc>)"
            R"(<w:tc><w:p><w:r><w:t>B</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"));
        REQUIRE(doc != nullptr);
        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
        tb.add_int(obj, "row", 1); tb.add_int(obj, "col", 1); tb.add_str(obj, "text", "B2");
        openxml_cmd_word_update_table_cells_t req{};
        req.hdr.struct_size = sizeof(req);
        req.table_id = str("table:0");
        req.cells = tb.finish();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
        const std::string xml = read_doc_xml(doc);
        REQUIRE(xml.find(R"(w:type="pct")") != std::string::npos);
        REQUIRE(xml.find(R"(w:tblHeader w:val="0")") != std::string::npos);
        ResultView rv;
        REQUIRE(rv.open(doc, "table:0"));
        const auto rows = rv.children_of(rv.find_child(0, "rows"));
        REQUIRE(rv.bool_field(rows[0], "is_header") == false);
        openxml_doc_release(doc);
    }

    // Non-w prefix (m:) and default WordprocessingML namespace roundtrip cleanly.
    {
        auto make_custom_ns_docx = [](std::string_view doc_xml) -> std::string {
            const std::string ct =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
                R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
                R"(<Default Extension="xml" ContentType="application/xml"/>)"
                R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
                R"(</Types>)";
            const std::string rels =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
                R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
                R"(</Relationships>)";
            return build_zip({
                {"[Content_Types].xml", ct},
                {"_rels/.rels", rels},
                {"word/document.xml", std::string(doc_xml)},
            });
        };
        const std::string m_doc =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<m:document xmlns:m="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<m:body><m:tbl><m:tblGrid><m:gridCol m:w="2000"/></m:tblGrid>)"
            R"(<m:tr><m:tc><m:p><m:r><m:t>Old</m:t></m:r></m:p></m:tc></m:tr></m:tbl></m:body></m:document>)";
        const std::string def_doc =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<document xmlns="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<body><tbl><tblGrid><gridCol xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" w:w="2000"/></tblGrid>)"
            R"(<tr><tc><p><r><t>Old</t></r></p></tc></tr></tbl></body></document>)";
        for (const std::string& xml : {m_doc, def_doc}) {
            openxml_doc_t* doc = open_docx_mem(env, make_custom_ns_docx(xml));
            REQUIRE(doc != nullptr);
            TreeBuilder tb;
            const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
            const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
            tb.add_int(obj, "row", 0); tb.add_int(obj, "col", 0); tb.add_str(obj, "text", "New");
            openxml_cmd_word_update_table_cells_t ureq{};
            ureq.hdr.struct_size = sizeof(ureq);
            ureq.table_id = str("table:0");
            ureq.cells = tb.finish();
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &ureq, &rcpt, nullptr), OPENXML_OK);
            openxml_cmd_word_insert_columns_t ireq{};
            ireq.hdr.struct_size = sizeof(ireq);
            ireq.table_locator = str("table:0");
            ireq.insert_at_col0 = 1;
            ireq.col_count = 1;
            REQUIRE_RC(openxml_word_table_insert_columns(doc, nullptr, &ireq, &rcpt, nullptr), OPENXML_OK);
            ResultView rv;
            REQUIRE(rv.open(doc, "table:0"));
            REQUIRE(rv.int_field(0, "col_count") == 2);
            openxml_doc_release(doc);
        }
    }

    // Conflicting column/col aliases rejected regardless of key order.
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="1500"/><w:gridCol w:w="1500"/></w:tblGrid>)"
            R"(<w:tr><w:tc><w:p><w:r><w:t>A</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>B</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"));
        REQUIRE(doc != nullptr);
        uint32_t st{}; uint64_t rev0{}, rev1{};
        REQUIRE(openxml_doc_state(doc, &st, &rev0) == OPENXML_OK);
        for (bool flip : {false, true}) {
            TreeBuilder tb;
            const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
            const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
            tb.add_int(obj, "row", 0);
            if (!flip) { tb.add_int(obj, "column", 0); tb.add_int(obj, "col", 1); }
            else { tb.add_int(obj, "col", 1); tb.add_int(obj, "column", 0); }
            tb.add_str(obj, "text", "X");
            openxml_cmd_word_update_table_cells_t req{};
            req.hdr.struct_size = sizeof(req);
            req.table_id = str("table:0");
            req.cells = tb.finish();
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK && rev1 == rev0);
        openxml_doc_release(doc);
    }

    // header_row semantics/conflict, invalid position typo, and empty uid: anchor rejected.
    {
        openxml_doc_t* doc = open_docx_mem(env, make_docx(
            R"(<w:p><w:r><w:t>P0</w:t></w:r></w:p><w:p><w:r><w:t>P1</w:t></w:r></w:p>)"));
        REQUIRE(doc != nullptr);
        uint32_t st{}; uint64_t rev0{}, rev1{};
        REQUIRE(openxml_doc_state(doc, &st, &rev0) == OPENXML_OK);
        openxml_edit_receipt_t rcpt{};

        // Contradictory header_row=NO + repeat_header=YES rejected.
        {
            openxml_cmd_word_add_table_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 10) | (1u << 11) | (1u << 14) | (1u << 15);
            req.rows = 2; req.columns = 2;
            req.header_row = OPENXML_TRIBOOL_NO;
            req.repeat_header = OPENXML_TRIBOOL_YES;
            REQUIRE_RC(openxml_word_tables_add_table(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        // Invalid position typo rejected.
        {
            openxml_cmd_word_add_table_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11);
            req.rows = 1; req.columns = 1;
            req.anchor = str("p:0");
            req.position = str("befroe");
            REQUIRE_RC(openxml_word_tables_add_table(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        // Empty uid: anchor rejected even when un-ID'd paragraphs exist.
        {
            openxml_cmd_word_add_table_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 8) | (1u << 10) | (1u << 11);
            req.rows = 1; req.columns = 1;
            req.anchor = str("uid:");
            REQUIRE_RC(openxml_word_tables_add_table(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK && rev1 == rev0);

        // header_row=YES alone sets tblHeader -> is_header == true.
        {
            openxml_cmd_word_add_table_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | (1u << 14);
            req.rows = 2; req.columns = 2;
            req.anchor = str("p:0");
            req.position = str("before");
            req.header_row = OPENXML_TRIBOOL_YES;
            REQUIRE_RC(openxml_word_tables_add_table(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
            ResultView rv;
            REQUIRE(rv.open(doc, "table:0"));
            const auto rows = rv.children_of(rv.find_child(0, "rows"));
            REQUIRE(rv.bool_field(rows[0], "is_header") == true);
            const std::string xml = read_doc_xml(doc);
            REQUIRE(xml.find("<w:tbl>") < xml.find("P0"));
        }
        openxml_doc_release(doc);
    }
    return 0;
}

int test_inplace_cell_patch_and_batch_update(openxml_env_t* env) {
    // 1. Custom prefix table with row attributes, extension nodes, merges, nested table, and paraIds.
    const std::string custom_doc =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
        " xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">"
        "<x:body>"
        "<x:tbl><x:tblPr><x:tblW w:w=\"9000\" w:type=\"dxa\"/></x:tblPr>"
        "<x:tblGrid><x:gridCol x:w=\"3000\"/><x:gridCol x:w=\"3000\"/><x:gridCol x:w=\"3000\"/></x:tblGrid>"
        "<x:tr x:rsidR=\"00AA11BB\" x:rsidTr=\"00CC22DD\">"
        "<x:tc><x:tcPr><x:gridSpan x:val=\"2\"/><x:customTag x:val=\"keep0\"/></x:tcPr>"
        "<x:p w14:paraId=\"11112222\"><x:r><x:t>MergedHeader</x:t></x:r></x:p></x:tc>"
        "<x:tc><x:p w14:paraId=\"33334444\"><x:r><x:t>NestedHost</x:t></x:r></x:p>"
        "<x:tbl><x:tr><x:tc><x:p w14:paraId=\"55556666\"><x:r><x:t>Inner</x:t></x:r></x:p></x:tc></x:tr></x:tbl>"
        "</x:tc></x:tr>"
        "<x:tr x:rsidR=\"00EE33FF\" x:rsidTr=\"00998877\">"
        "<x:tc x:custom=\"tcAttr\"><x:tcPr><x:tcW x:w=\"3000\" x:type=\"dxa\"/></x:tcPr>"
        "<x:p w14:paraId=\"77778888\"><x:r><x:t>EditMe</x:t></x:r></x:p></x:tc>"
        "<x:tc><x:p w14:paraId=\"9999AAAA\"><x:r><x:t>Keep1</x:t></x:r></x:p></x:tc>"
        "<x:tc><x:p w14:paraId=\"BBBBCCCC\"><x:r><x:t>Keep2</x:t></x:r></x:p></x:tc>"
        "</x:tr></x:tbl><x:sectPr/></x:body></x:document>";

    auto build_custom_docx = [&]() -> std::string {
        const std::string ct =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
            "</Types>";
        const std::string rels =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
            "</Relationships>";
        const std::string doc_fixed =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
            " xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">"
            "<x:body>"
            "<x:tbl><x:tblPr><x:tblW x:w=\"9000\" x:type=\"dxa\"/></x:tblPr>"
            "<x:tblGrid><x:gridCol x:w=\"3000\"/><x:gridCol x:w=\"3000\"/><x:gridCol x:w=\"3000\"/></x:tblGrid>"
            "<x:tr x:rsidR=\"00AA11BB\" x:rsidTr=\"00CC22DD\">"
            "<x:tc><x:tcPr><x:gridSpan x:val=\"2\"/><x:customTag x:val=\"keep0\"/></x:tcPr>"
            "<x:p w14:paraId=\"11112222\"><x:r><x:t>MergedHeader</x:t></x:r></x:p></x:tc>"
            "<x:tc><x:p w14:paraId=\"33334444\"><x:r><x:t>NestedHost</x:t></x:r></x:p>"
            "<x:tbl><x:tr><x:tc><x:p w14:paraId=\"55556666\"><x:r><x:t>Inner</x:t></x:r></x:p></x:tc></x:tr></x:tbl>"
            "</x:tc></x:tr>"
            "<x:tr x:rsidR=\"00EE33FF\" x:rsidTr=\"00998877\">"
            "<x:tc x:custom=\"tcAttr\"><x:tcPr><x:tcW x:w=\"3000\" x:type=\"dxa\"/></x:tcPr>"
            "<x:p w14:paraId=\"77778888\"><x:r><x:t>EditMe</x:t></x:r></x:p></x:tc>"
            "<x:tc><x:p w14:paraId=\"9999AAAA\"><x:r><x:t>Keep1</x:t></x:r></x:p></x:tc>"
            "<x:tc><x:p w14:paraId=\"BBBBCCCC\"><x:r><x:t>Keep2</x:t></x:r></x:p></x:tc>"
            "</x:tr></x:tbl><x:sectPr/></x:body></x:document>";
        (void)custom_doc;
        return build_zip({{"[Content_Types].xml", ct}, {"_rels/.rels", rels}, {"word/document.xml", doc_fixed}});
    };

    openxml_doc_t* doc = open_docx_mem(env, build_custom_docx());
    REQUIRE(doc != nullptr);
    {
        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
        tb.add_int(obj, "row", 1);
        tb.add_int(obj, "col", 0);
        tb.add_str(obj, "shading", "D9E2F3");
        openxml_cmd_word_update_table_cells_t req{};
        req.hdr.struct_size = sizeof(req);
        req.table_id = str("table:0");
        req.cells = tb.finish();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_tables_update_table_cells(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 1u);
    }
    const std::string saved = save_docx_mem(doc);
    openxml_doc_release(doc);
    openxml_doc_t* reopened = open_docx_mem(env, saved);
    REQUIRE(reopened != nullptr);
    const std::string xml = read_doc_xml(reopened);
    REQUIRE(xml.find("<x:tr x:rsidR=\"00AA11BB\" x:rsidTr=\"00CC22DD\">") != std::string::npos);
    REQUIRE(xml.find("<x:customTag x:val=\"keep0\"/>") != std::string::npos);
    REQUIRE(xml.find("w14:paraId=\"55556666\"") != std::string::npos);
    REQUIRE(xml.find("w14:paraId=\"9999AAAA\"") != std::string::npos);
    REQUIRE(xml.find("w14:paraId=\"BBBBCCCC\"") != std::string::npos);
    REQUIRE(xml.find("x:rsidR=\"00EE33FF\"") != std::string::npos);
    REQUIRE(xml.find("x:custom=\"tcAttr\"") != std::string::npos);
    REQUIRE(xml.find("x:fill=\"D9E2F3\"") != std::string::npos);
    openxml_doc_release(reopened);

    // 2. Batch update 200 cells in a single call.
    std::string rows_xml;
    for (int r = 0; r < 100; ++r) {
        rows_xml += "<w:tr><w:tc><w:p><w:r><w:t>oldA" + std::to_string(r) + "</w:t></w:r></w:p></w:tc>"
                    "<w:tc><w:p><w:r><w:t>oldB" + std::to_string(r) + "</w:t></w:r></w:p></w:tc></w:tr>";
    }
    openxml_doc_t* bdoc = open_docx_mem(env, make_docx("<w:tbl>" + rows_xml + "</w:tbl>"));
    REQUIRE(bdoc != nullptr);
    {
        TreeBuilder tb;
        const uint32_t root = tb.add_node(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        for (int r = 0; r < 100; ++r) {
            for (int c = 0; c < 2; ++c) {
                const uint32_t obj = tb.add_node(root, OPENXML_VALUE_KIND_OBJECT);
                tb.add_int(obj, "row", r);
                tb.add_int(obj, "col", c);
                tb.add_str(obj, "text", "new_" + std::to_string(r) + "_" + std::to_string(c));
                tb.add_str(obj, "shading", (r % 2 == 0) ? "EEEEEE" : "FFFFFF");
            }
        }
        openxml_cmd_word_update_table_cells_t req{};
        req.hdr.struct_size = sizeof(req);
        req.table_id = str("table:0");
        req.cells = tb.finish();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_word_tables_update_table_cells(bdoc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 200u);
    }
    const std::string bxml = read_doc_xml(bdoc);
    REQUIRE(bxml.find("new_0_0") != std::string::npos);
    REQUIRE(bxml.find("new_99_1") != std::string::npos);
    REQUIRE(bxml.find("w:fill=\"EEEEEE\"") != std::string::npos);
    openxml_doc_release(bdoc);
    return 0;
}

int test_word_tables() {
    openxml_env_t* env = nullptr;
    REQUIRE(openxml_env_create(nullptr, &env) == OPENXML_OK);
    int rc = 0;
    if (!rc) rc = test_add_inspect_and_nested_boundary(env);
    if (!rc) rc = test_insert_columns_benchmark(env);
    if (!rc) rc = test_merge_and_tribool_5way(env);
    if (!rc) rc = test_rows_and_columns_ops(env);
    if (!rc) rc = test_tx_roundtrip_and_protocol(env);
    if (!rc) rc = test_table_safety_and_fidelity_regressions(env);
    if (!rc) rc = test_inplace_cell_patch_and_batch_update(env);
    REQUIRE(openxml_env_destroy(env) == OPENXML_OK);
    return rc;
}
