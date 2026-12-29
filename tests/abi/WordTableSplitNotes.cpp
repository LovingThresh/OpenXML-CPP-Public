/**
 * @file WordTableSplitNotes.cpp
 * @brief Regression tests for WordprocessingML table cell splitting and footnote/endnote
 *        inspection, creation, update, deletion, separator protection, rollback, MVCC
 *        isolation, and multi-encoding protocol parity.
 */

#include <openxml/c/openxml_abi.h>
#include <openxml/c/openxml_render_view.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "word_table_split_notes:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "word_table_split_notes:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

constexpr uint64_t kBit0 = UINT64_C(1) << 0;
constexpr uint64_t kBit1 = UINT64_C(1) << 1;
constexpr uint64_t kBit2 = UINT64_C(1) << 2;
constexpr uint64_t kBit3 = UINT64_C(1) << 3;
constexpr uint64_t kBit4 = UINT64_C(1) << 4;
constexpr uint64_t kBit5 = UINT64_C(1) << 5;

openxml_str_t sv(std::string_view s) noexcept {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint32_t crc32_ieee(const char* data, size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<unsigned char>(data[i]);
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

struct ZipEntry { std::string name; std::string data; };

std::string build_zip(const std::vector<ZipEntry>& entries) {
    std::string out;
    std::vector<uint32_t> offsets;
    auto put16 = [&](uint16_t v) { out.push_back(char(v & 0xFF)); out.push_back(char((v >> 8) & 0xFF)); };
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(char((v >> (i * 8)) & 0xFF)); };
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(e.data.data(), e.data.size());
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(uint32_t(e.data.size())); put32(uint32_t(e.data.size()));
        put16(uint16_t(e.name.size())); put16(0);
        out.append(e.name); out.append(e.data);
    }
    const uint32_t cd_start = uint32_t(out.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(e.data.data(), e.data.size());
        put32(0x02014b50u); put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(uint32_t(e.data.size())); put32(uint32_t(e.data.size()));
        put16(uint16_t(e.name.size())); put16(0); put16(0); put16(0); put16(0); put32(0); put32(offsets[i]);
        out.append(e.name);
    }
    const uint32_t cd_size = uint32_t(out.size()) - cd_start;
    put32(0x06054b50u); put16(0); put16(0);
    put16(uint16_t(entries.size())); put16(uint16_t(entries.size()));
    put32(cd_size); put32(cd_start); put16(0);
    return out;
}

std::string read_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* v = nullptr;
    if (openxml_view_acquire(doc, &v) != OPENXML_OK) return {};
    openxml_blob_lease_t* blob = nullptr;
    const openxml_str_t u = sv(uri);
    std::string out;
    if (openxml_view_part(v, &u, &blob, nullptr) == OPENXML_OK && blob) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(blob, &ptr, &len) == OPENXML_OK && ptr && len) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(blob);
    }
    openxml_view_release(v);
    return out;
}

uint64_t doc_rev(openxml_doc_t* doc) {
    openxml_view_t* v = nullptr;
    if (openxml_view_acquire(doc, &v) != OPENXML_OK) return UINT64_MAX;
    openxml_borrow_t b{};
    openxml_view_borrow(v, &b);
    openxml_view_release(v);
    return b.revision;
}

std::string make_basic_docx(const std::string& body_inner,
                            const std::string& footnotes_xml = {},
                            const std::string& endnotes_xml = {}) {
    std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)";
    std::string rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
    if (!footnotes_xml.empty()) {
        ct += R"(<Override PartName="/word/footnotes.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml"/>)";
        rels += R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes" Target="footnotes.xml"/>)";
    }
    if (!endnotes_xml.empty()) {
        ct += R"(<Override PartName="/word/endnotes.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml"/>)";
        rels += R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/endnotes" Target="endnotes.xml"/>)";
    }
    ct += "</Types>";
    rels += "</Relationships>";

    std::string doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml"><w:body>)"
        + body_inner +
        R"(<w:sectPr><w:pgSz w:w="12240" w:h="15840"/><w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440"/></w:sectPr></w:body></w:document>)";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/document.xml", doc_xml},
        {"word/_rels/document.xml.rels", rels},
    };
    if (!footnotes_xml.empty()) entries.push_back({"word/footnotes.xml", footnotes_xml});
    if (!endnotes_xml.empty()) entries.push_back({"word/endnotes.xml", endnotes_xml});
    return build_zip(entries);
}

int find_obj_field(const openxml_result_view_t* rv, uint32_t parent_idx, std::string_view key,
                   const openxml_value_node_t*& out_node, uint32_t& out_idx) {
    if (!rv || !rv->utf8_pool.ptr || !rv->nodes.ptr) return -1;
    const char* pool = rv->utf8_pool.ptr;
    const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
    for (uint32_t i = 0; i < rv->nodes.len; ++i) {
        if (nodes[i].parent_idx != parent_idx) continue;
        std::string_view k(pool + nodes[i].key_offset, nodes[i].key_len);
        if (k == key) {
            out_node = &nodes[i];
            out_idx = i;
            return 0;
        }
    }
    return -1;
}

std::string node_str(const openxml_result_view_t* rv, const openxml_value_node_t& n) {
    const char* pool = rv->utf8_pool.ptr;
    return std::string(pool + n.text_offset, n.text_len);
}

std::vector<uint32_t> array_children(const openxml_result_view_t* rv, uint32_t arr_idx) {
    std::vector<uint32_t> out;
    const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
    for (uint32_t i = 0; i < rv->nodes.len; ++i) {
        if (nodes[i].parent_idx == arr_idx) out.push_back(i);
    }
    return out;
}

int inspect_table_raw(openxml_view_t* view, std::string_view table_id, openxml_result_t** out) {
    openxml_cmd_word_inspect_table_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = kBit0;
    req.table_id = sv(table_id);
    return openxml_word_tables_inspect_table(view, &req, out, nullptr);
}

int inspect_notes_raw(openxml_view_t* view, std::string_view kind, bool has_id, int32_t id,
                      bool include_seps, openxml_result_t** out) {
    openxml_cmd_word_inspect_notes_t req{};
    req.hdr.struct_size = sizeof(req);
    if (!kind.empty()) { req.present_bits[0] |= kBit0; req.kind = sv(kind); }
    if (has_id) { req.present_bits[0] |= kBit1; req.note_id = id; }
    if (include_seps) { req.present_bits[0] |= kBit2; req.include_separators = OPENXML_TRIBOOL_YES; }
    return openxml_word_styles_inspect_notes(view, &req, out, nullptr);
}

int test_table_splitting() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string tbl_body =
        R"(<w:p w14:paraId="11111111"><w:r><w:t>Table Split Test</w:t></w:r></w:p>)"
        R"(<w:tbl><w:tblPr><w:tblW w:w="9000" w:type="dxa"/></w:tblPr>)"
        R"(<w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>)"
        R"(<w:tr><w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000001"><w:r><w:t>R0C0</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000002"><w:r><w:t>R0C1</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000003"><w:r><w:t>R0C2</w:t></w:r></w:p></w:tc></w:tr>)"
        R"(<w:tr><w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000004"><w:r><w:t>R1C0</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000005"><w:r><w:t>R1C1</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000006"><w:r><w:t>R1C2</w:t></w:r></w:p></w:tc></w:tr>)"
        R"(<w:tr><w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000007"><w:r><w:t>R2C0</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000008"><w:r><w:t>R2C1</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr><w:p w14:paraId="20000009"><w:r><w:t>R2C2</w:t></w:r></w:p></w:tc></w:tr>)"
        R"(</w:tbl>)";

    const std::string zip = make_basic_docx(tbl_body);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    openxml_edit_receipt_t rcpt{};
    // 1) Merge (0,0)-(0,1) horizontally, then unmerge by omitting target dimensions.
    {
        openxml_cmd_word_merge_table_cells_t m{};
        m.hdr.struct_size = sizeof(m);
        m.table_id = sv("table:0");
        m.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        m.start_row0 = 0; m.start_col0 = 0; m.end_row0 = 0; m.end_col0 = 1;
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 2);

        openxml_view_t* pinned = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &pinned), OPENXML_OK);
        const uint64_t pinned_rev = doc_rev(doc);

        openxml_cmd_word_split_table_cell_t sp{};
        sp.hdr.struct_size = sizeof(sp);
        sp.table_id = sv("table:0");
        sp.present_bits[0] = kBit0 | kBit1;
        sp.index_row0 = 0; sp.index_col0 = 1;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &sp, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 2);

        openxml_result_t* r_old = nullptr;
        REQUIRE_RC(inspect_table_raw(pinned, "table:0", &r_old), OPENXML_OK);
        const auto* rv_old = openxml_result_as_value(r_old);
        REQUIRE(rv_old != nullptr);
        const openxml_value_node_t* rows_n = nullptr; uint32_t rows_idx = 0;
        REQUIRE(find_obj_field(rv_old, 0, "rows", rows_n, rows_idx) == 0);
        auto old_rows = array_children(rv_old, rows_idx);
        const openxml_value_node_t* c_n = nullptr; uint32_t c_idx = 0;
        REQUIRE(find_obj_field(rv_old, old_rows[0], "cells", c_n, c_idx) == 0);
        REQUIRE(array_children(rv_old, c_idx).size() == 2);
        REQUIRE(rv_old->revision == pinned_rev);
        openxml_result_release(r_old);
        openxml_view_release(pinned);

        openxml_view_t* v_new = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v_new), OPENXML_OK);
        openxml_result_t* r_new = nullptr;
        REQUIRE_RC(inspect_table_raw(v_new, "table:0", &r_new), OPENXML_OK);
        const auto* rv_new = openxml_result_as_value(r_new);
        REQUIRE(rv_new != nullptr);
        REQUIRE(find_obj_field(rv_new, 0, "rows", rows_n, rows_idx) == 0);
        auto new_rows = array_children(rv_new, rows_idx);
        REQUIRE(find_obj_field(rv_new, new_rows[0], "cells", c_n, c_idx) == 0);
        auto r0_cells = array_children(rv_new, c_idx);
        REQUIRE(r0_cells.size() == 3);
        const openxml_value_node_t* txt_n = nullptr; uint32_t txt_idx = 0;
        REQUIRE(find_obj_field(rv_new, r0_cells[0], "text", txt_n, txt_idx) == 0);
        REQUIRE(node_str(rv_new, *txt_n).find("R0C0") != std::string::npos);
        openxml_result_release(r_new);
        openxml_view_release(v_new);
    }

    // 2) Negative preflight checks: zero revision change.
    {
        const uint64_t rev_before = doc_rev(doc);
        openxml_cmd_word_split_table_cell_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.table_id = sv("table:99");
        bad.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        bad.index_row0 = 0; bad.index_col0 = 0; bad.target_rows = 1; bad.target_cols = 2;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &bad, &rcpt, nullptr), OPENXML_ERR_STALE_LOCATOR);
        bad.table_id = sv("table:0");
        bad.index_row0 = 5;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        bad.index_row0 = 0; bad.target_rows = 1; bad.target_cols = 1;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        bad.target_cols = 64;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        bad.present_bits[0] = kBit0 | kBit1;
        bad.index_row0 = 2; bad.index_col0 = 2;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_rev(doc) == rev_before);
    }

    // 3) 2D merge (1,1)-(2,2) -> unmerge with distribute_content=YES.
    {
        openxml_cmd_word_merge_table_cells_t m{};
        m.hdr.struct_size = sizeof(m);
        m.table_id = sv("table:0");
        m.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        m.start_row0 = 1; m.start_col0 = 1; m.end_row0 = 2; m.end_col0 = 2;
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 4);

        openxml_cmd_word_split_table_cell_t sp{};
        sp.hdr.struct_size = sizeof(sp);
        sp.table_id = sv("table:0");
        sp.present_bits[0] = kBit0 | kBit1 | kBit4;
        sp.index_row0 = 2; sp.index_col0 = 2;
        sp.distribute_content = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &sp, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 4);

        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(inspect_table_raw(v, "table:0", &r), OPENXML_OK);
        const auto* rv = openxml_result_as_value(r);
        const openxml_value_node_t* rows_n = nullptr; uint32_t rows_idx = 0;
        REQUIRE(find_obj_field(rv, 0, "rows", rows_n, rows_idx) == 0);
        auto rows = array_children(rv, rows_idx);
        REQUIRE(rows.size() == 3);
        const openxml_value_node_t* c_n = nullptr; uint32_t c_idx = 0;
        REQUIRE(find_obj_field(rv, rows[1], "cells", c_n, c_idx) == 0);
        auto r1 = array_children(rv, c_idx);
        REQUIRE(r1.size() == 3);
        const openxml_value_node_t* t_n = nullptr; uint32_t t_idx = 0;
        REQUIRE(find_obj_field(rv, r1[1], "text", t_n, t_idx) == 0);
        REQUIRE(node_str(rv, *t_n) == "R1C1");
        REQUIRE(find_obj_field(rv, r1[2], "text", t_n, t_idx) == 0);
        REQUIRE(node_str(rv, *t_n) == "R1C2");
        openxml_result_release(r);
        openxml_view_release(v);
    }

    // 4) LCM horizontal re-split: merge (0,0)-(0,1) -> split into 1x3 (tblGrid becomes 7 cols, width sum == 9000).
    {
        openxml_cmd_word_merge_table_cells_t m{};
        m.hdr.struct_size = sizeof(m);
        m.table_id = sv("table:0");
        m.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        m.start_row0 = 0; m.start_col0 = 0; m.end_row0 = 0; m.end_col0 = 1;
        REQUIRE_RC(openxml_word_tables_merge_table_cells(doc, nullptr, &m, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_word_split_table_cell_t sp{};
        sp.hdr.struct_size = sizeof(sp);
        sp.table_id = sv("table:0");
        sp.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        sp.index_row0 = 0; sp.index_col0 = 0;
        sp.target_rows = 1; sp.target_cols = 3;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &sp, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 3);

        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(inspect_table_raw(v, "table:0", &r), OPENXML_OK);
        const auto* rv = openxml_result_as_value(r);
        const openxml_value_node_t* col_n = nullptr; uint32_t col_idx = 0;
        REQUIRE(find_obj_field(rv, 0, "col_count", col_n, col_idx) == 0);
        REQUIRE(col_n->integer_value == 7);
        const openxml_value_node_t* gc_n = nullptr; uint32_t gc_idx = 0;
        REQUIRE(find_obj_field(rv, 0, "grid_cols_dxa", gc_n, gc_idx) == 0);
        auto gcols = array_children(rv, gc_idx);
        REQUIRE(gcols.size() == 7);
        int64_t width_sum = 0;
        const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
        for (uint32_t gi : gcols) width_sum += nodes[gi].integer_value;
        REQUIRE(width_sum == 9000);
        openxml_result_release(r);
        openxml_view_release(v);
    }

    // 5) Savepoint rollback + retry on 1x1 -> 2x2 split.
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t sp_id = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &sp_id), OPENXML_OK);

        openxml_cmd_word_split_table_cell_t sp{};
        sp.hdr.struct_size = sizeof(sp);
        sp.table_id = sv("table:0");
        sp.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        sp.index_row0 = 2; sp.index_col0 = 6;
        sp.target_rows = 2; sp.target_cols = 2;
        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, tx, &sp, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 4);
        REQUIRE_RC(openxml_tx_rollback_to(tx, sp_id), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);

        REQUIRE_RC(openxml_word_tables_split_table_cell(doc, nullptr, &sp, &rcpt, nullptr), OPENXML_OK);

        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(inspect_table_raw(v, "table:0", &r), OPENXML_OK);
        const auto* rv = openxml_result_as_value(r);
        const openxml_value_node_t* rc_n = nullptr; uint32_t rc_idx = 0;
        const openxml_value_node_t* cc_n = nullptr; uint32_t cc_idx = 0;
        REQUIRE(find_obj_field(rv, 0, "row_count", rc_n, rc_idx) == 0);
        REQUIRE(find_obj_field(rv, 0, "col_count", cc_n, cc_idx) == 0);
        REQUIRE(rc_n->integer_value == 4);
        REQUIRE(cc_n->integer_value == 8);
        openxml_result_release(r);
        openxml_view_release(v);
    }

    // 6) Save ZIP, reopen, validate (0, 0, 0).
    {
        openxml_blob_lease_t* saved = nullptr;
        REQUIRE_RC(openxml_doc_save_zip(doc, &saved, nullptr), OPENXML_OK);
        const void* ptr = nullptr; uint64_t len = 0;
        REQUIRE_RC(openxml_blob_data(saved, &ptr, &len), OPENXML_OK);
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, ptr, len, nullptr, &reopened), OPENXML_OK);
        openxml_validation_report_t report{};
        REQUIRE_RC(openxml_doc_validate(reopened, nullptr, &report, nullptr, 0, nullptr), OPENXML_OK);
        REQUIRE(report.historical == 0 && report.current == 0 && report.introduced == 0);
        openxml_doc_release(reopened);
        openxml_blob_release(saved);
    }

    // 7) Reject gridBefore tables with Conflict.
    {
        const std::string bad_tbl = make_basic_docx(
            R"(<w:tbl><w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>)"
            R"(<w:tr><w:trPr><w:gridBefore w:val="1"/></w:trPr><w:tc><w:p><w:r><w:t>Skip</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)");
        openxml_doc_t* bdoc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, bad_tbl.data(), bad_tbl.size(), nullptr, &bdoc), OPENXML_OK);
        const uint64_t r0 = doc_rev(bdoc);
        openxml_cmd_word_split_table_cell_t sp{};
        sp.hdr.struct_size = sizeof(sp);
        sp.table_id = sv("table:0");
        sp.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit3;
        sp.index_row0 = 0; sp.index_col0 = 0; sp.target_rows = 1; sp.target_cols = 2;
        REQUIRE_RC(openxml_word_tables_split_table_cell(bdoc, nullptr, &sp, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        REQUIRE(doc_rev(bdoc) == r0);
        openxml_doc_release(bdoc);
    }

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_notes_lifecycle() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string body =
        R"(<w:p w14:paraId="AAAAAAAA"><w:r><w:t>Alpha paragraph</w:t></w:r></w:p>)"
        R"(<w:p w14:paraId="BBBBBBBB"><w:r><w:t>Beta paragraph</w:t></w:r></w:p>)"
        R"(<w:tbl><w:tblGrid><w:gridCol w:w="4000"/></w:tblGrid><w:tr><w:tc><w:p w14:paraId="CCCCCCCC"><w:r><w:t>Cell paragraph</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
    const std::string zip = make_basic_docx(body);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    openxml_edit_receipt_t rcpt{};
    // 1) Add footnotes & endnotes via both add_footnote and manage_notes(ADD).
    {
        openxml_cmd_word_add_footnote_t fn{};
        fn.hdr.struct_size = sizeof(fn);
        fn.body_text = sv("Alpha paragraph");
        fn.text = sv("First footnote.");
        REQUIRE_RC(openxml_word_styles_add_footnote(doc, nullptr, &fn, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 1);

        openxml_cmd_word_manage_notes_t add_fn2{};
        add_fn2.hdr.struct_size = sizeof(add_fn2);
        add_fn2.present_bits[0] = kBit1 | kBit3 | kBit5;
        add_fn2.text = sv("Second footnote in table.");
        add_fn2.block_id = sv("uid:CCCCCCCC");
        add_fn2.action = OPENXML_WORD_ACTION_MANAGE_NOTES_ADD;
        REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &add_fn2, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 1);

        openxml_cmd_word_manage_notes_t add_en{};
        add_en.hdr.struct_size = sizeof(add_en);
        add_en.present_bits[0] = kBit0 | kBit1 | kBit2 | kBit5;
        add_en.kind = sv("endnote");
        add_en.text = sv("First endnote.");
        add_en.body_text = sv("Beta paragraph");
        add_en.action = OPENXML_WORD_ACTION_MANAGE_NOTES_ADD;
        REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &add_en, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 1);

        const std::string fxml = read_part(doc, "word/footnotes.xml");
        REQUIRE(fxml.find(R"(w:type="separator" w:id="0")") != std::string::npos);
        REQUIRE(fxml.find(R"(w:type="continuationSeparator" w:id="1")") != std::string::npos);
        const std::string exml = read_part(doc, "word/endnotes.xml");
        REQUIRE(exml.find(R"(w:type="separator" w:id="0")") != std::string::npos);
        REQUIRE(exml.find(R"(w:type="continuationSeparator" w:id="1")") != std::string::npos);
    }

    // 2) Inspect notes.
    {
        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(inspect_notes_raw(v, "", false, 0, false, &r), OPENXML_OK);
        const auto* rv = openxml_result_as_value(r);
        const openxml_value_node_t* n = nullptr; uint32_t idx = 0;
        REQUIRE(find_obj_field(rv, 0, "footnote_count", n, idx) == 0 && n->integer_value == 2);
        REQUIRE(find_obj_field(rv, 0, "endnote_count", n, idx) == 0 && n->integer_value == 1);
        REQUIRE(find_obj_field(rv, 0, "separator_count", n, idx) == 0 && n->integer_value == 4);
        REQUIRE(find_obj_field(rv, 0, "orphan_reference_count", n, idx) == 0 && n->integer_value == 0);
        REQUIRE(find_obj_field(rv, 0, "note_count", n, idx) == 0 && n->integer_value == 3);
        openxml_result_release(r);

        REQUIRE_RC(inspect_notes_raw(v, "footnote", false, 0, true, &r), OPENXML_OK);
        rv = openxml_result_as_value(r);
        REQUIRE(find_obj_field(rv, 0, "note_count", n, idx) == 0 && n->integer_value == 4);
        openxml_result_release(r);

        REQUIRE_RC(inspect_notes_raw(v, "footnote", true, 999, false, &r), OPENXML_ERR_STALE_LOCATOR);
        openxml_view_release(v);
    }

    // 3) Separator protection on fresh 0/1 doc.
    {
        const uint64_t r0 = doc_rev(doc);
        for (int32_t sep_id : {0, 1}) {
            openxml_cmd_word_manage_notes_t upd{};
            upd.hdr.struct_size = sizeof(upd);
            upd.present_bits[0] = kBit0 | kBit1 | kBit4 | kBit5;
            upd.kind = sv("footnote");
            upd.text = sv("Should fail");
            upd.note_id = sep_id;
            upd.action = OPENXML_WORD_ACTION_MANAGE_NOTES_UPDATE;
            REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &upd, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

            openxml_cmd_word_manage_notes_t del{};
            del.hdr.struct_size = sizeof(del);
            del.present_bits[0] = kBit0 | kBit4 | kBit5;
            del.kind = sv("endnote");
            del.note_id = sep_id;
            del.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE;
            REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &del, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        }
        REQUIRE(doc_rev(doc) == r0);
    }

    // 4) UPDATE note 2 with XML special chars and multi-paragraph text; verify MVCC isolation.
    {
        openxml_view_t* pinned = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &pinned), OPENXML_OK);

        openxml_cmd_word_manage_notes_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.present_bits[0] = kBit0 | kBit1 | kBit4 | kBit5;
        upd.kind = sv("footnote");
        upd.text = sv("Updated <A&B>\nSecond paragraph");
        upd.note_id = 2;
        upd.action = OPENXML_WORD_ACTION_MANAGE_NOTES_UPDATE;
        REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &upd, &rcpt, nullptr), OPENXML_OK);

        openxml_result_t* ro = nullptr;
        REQUIRE_RC(inspect_notes_raw(pinned, "footnote", true, 2, false, &ro), OPENXML_OK);
        const auto* rvo = openxml_result_as_value(ro);
        const openxml_value_node_t* notes_n = nullptr; uint32_t notes_idx = 0;
        REQUIRE(find_obj_field(rvo, 0, "notes", notes_n, notes_idx) == 0);
        auto old_list = array_children(rvo, notes_idx);
        const openxml_value_node_t* t_n = nullptr; uint32_t t_idx = 0;
        REQUIRE(find_obj_field(rvo, old_list[0], "text", t_n, t_idx) == 0);
        REQUIRE(node_str(rvo, *t_n) == "First footnote.");
        openxml_result_release(ro);
        openxml_view_release(pinned);

        openxml_view_t* vnew = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &vnew), OPENXML_OK);
        openxml_result_t* rn = nullptr;
        REQUIRE_RC(inspect_notes_raw(vnew, "footnote", true, 2, false, &rn), OPENXML_OK);
        const auto* rvn = openxml_result_as_value(rn);
        REQUIRE(find_obj_field(rvn, 0, "notes", notes_n, notes_idx) == 0);
        auto new_list = array_children(rvn, notes_idx);
        REQUIRE(find_obj_field(rvn, new_list[0], "text", t_n, t_idx) == 0);
        REQUIRE(node_str(rvn, *t_n) == "Updated <A&B>\nSecond paragraph");
        REQUIRE(find_obj_field(rvn, new_list[0], "paragraph_count", t_n, t_idx) == 0);
        REQUIRE(t_n->integer_value == 2);
        openxml_result_release(rn);
        openxml_view_release(vnew);
        REQUIRE(read_part(doc, "word/footnotes.xml").find("<w:footnoteRef/>") != std::string::npos);
    }

    // 5) Savepoint rollback + DELETE note 3 and note 2.
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t sp_id = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &sp_id), OPENXML_OK);
        openxml_cmd_word_manage_notes_t del{};
        del.hdr.struct_size = sizeof(del);
        del.present_bits[0] = kBit0 | kBit4 | kBit5;
        del.kind = sv("footnote");
        del.note_id = 3;
        del.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE;
        REQUIRE_RC(openxml_word_styles_manage_notes(doc, tx, &del, &rcpt, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_rollback_to(tx, sp_id), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);

        REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &del, &rcpt, nullptr), OPENXML_OK);
        del.note_id = 2;
        REQUIRE_RC(openxml_word_styles_manage_notes(doc, nullptr, &del, &rcpt, nullptr), OPENXML_OK);

        const std::string dxml = read_part(doc, "word/document.xml");
        REQUIRE(dxml.find("footnoteReference") == std::string::npos);
        const std::string fxml = read_part(doc, "word/footnotes.xml");
        REQUIRE(fxml.find(R"(w:type="separator" w:id="0")") != std::string::npos);
        REQUIRE(fxml.find(R"(w:type="continuationSeparator" w:id="1")") != std::string::npos);

        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(inspect_notes_raw(v, "", false, 0, false, &r), OPENXML_OK);
        const auto* rv = openxml_result_as_value(r);
        const openxml_value_node_t* n = nullptr; uint32_t idx = 0;
        REQUIRE(find_obj_field(rv, 0, "footnote_count", n, idx) == 0 && n->integer_value == 0);
        REQUIRE(find_obj_field(rv, 0, "endnote_count", n, idx) == 0 && n->integer_value == 1);
        REQUIRE(find_obj_field(rv, 0, "orphan_reference_count", n, idx) == 0 && n->integer_value == 0);
        openxml_result_release(r);

        openxml_cmd_word_validate_references_t vr{};
        vr.hdr.struct_size = sizeof(vr);
        REQUIRE_RC(openxml_word_styles_validate_references(v, &vr, &r, nullptr), OPENXML_OK);
        rv = openxml_result_as_value(r);
        REQUIRE(find_obj_field(rv, 0, "valid", n, idx) == 0 && n->integer_value == 1);
        openxml_result_release(r);
        openxml_view_release(v);
    }

    // 6) Save ZIP, reopen, validate (0, 0, 0).
    {
        openxml_blob_lease_t* saved = nullptr;
        REQUIRE_RC(openxml_doc_save_zip(doc, &saved, nullptr), OPENXML_OK);
        const void* ptr = nullptr; uint64_t len = 0;
        REQUIRE_RC(openxml_blob_data(saved, &ptr, &len), OPENXML_OK);
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, ptr, len, nullptr, &reopened), OPENXML_OK);
        openxml_validation_report_t report{};
        REQUIRE_RC(openxml_doc_validate(reopened, nullptr, &report, nullptr, 0, nullptr), OPENXML_OK);
        REQUIRE(report.historical == 0 && report.current == 0 && report.introduced == 0);
        openxml_doc_release(reopened);
        openxml_blob_release(saved);
    }

    // 7) External doc with -1/0 separators and normal footnote id="1" + shared-run reference.
    {
        const std::string ext_fn =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<w:footnotes xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<w:footnote w:type="separator" w:id="-1"><w:p><w:r><w:separator/></w:r></w:p></w:footnote>)"
            R"(<w:footnote w:type="continuationSeparator" w:id="0"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:footnote>)"
            R"(<w:footnote w:id="1"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space="preserve"> External note</w:t></w:r></w:p></w:footnote>)"
            R"(</w:footnotes>)";
        const std::string ext_body =
            R"(<w:p w14:paraId="DDDDDDDD"><w:r><w:t>Keep me</w:t><w:footnoteReference w:id="1"/><w:t> after</w:t></w:r></w:p>)";
        const std::string ext_zip = make_basic_docx(ext_body, ext_fn);
        openxml_doc_t* edoc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, ext_zip.data(), ext_zip.size(), nullptr, &edoc), OPENXML_OK);

        for (int32_t sid : {-1, 0}) {
            openxml_cmd_word_manage_notes_t del{};
            del.hdr.struct_size = sizeof(del);
            del.present_bits[0] = kBit0 | kBit4 | kBit5;
            del.kind = sv("footnote");
            del.note_id = sid;
            del.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE;
            REQUIRE_RC(openxml_word_styles_manage_notes(edoc, nullptr, &del, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        }

        openxml_cmd_word_manage_notes_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.present_bits[0] = kBit0 | kBit1 | kBit4 | kBit5;
        upd.kind = sv("footnote");
        upd.text = sv("Edited external");
        upd.note_id = 1;
        upd.action = OPENXML_WORD_ACTION_MANAGE_NOTES_UPDATE;
        REQUIRE_RC(openxml_word_styles_manage_notes(edoc, nullptr, &upd, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part(edoc, "word/footnotes.xml").find("Edited external") != std::string::npos);

        openxml_cmd_word_manage_notes_t del{};
        del.hdr.struct_size = sizeof(del);
        del.present_bits[0] = kBit0 | kBit4 | kBit5;
        del.kind = sv("footnote");
        del.note_id = 1;
        del.action = OPENXML_WORD_ACTION_MANAGE_NOTES_DELETE;
        REQUIRE_RC(openxml_word_styles_manage_notes(edoc, nullptr, &del, &rcpt, nullptr), OPENXML_OK);
        const std::string dxml = read_part(edoc, "word/document.xml");
        REQUIRE(dxml.find("footnoteReference") == std::string::npos);
        REQUIRE(dxml.find("Keep me") != std::string::npos);
        REQUIRE(dxml.find("after") != std::string::npos);
        openxml_doc_release(edoc);
    }

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

#ifdef TEST_PROTOCOL
int test_protocol_parity() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    const std::string body =
        R"(<w:p w14:paraId="10000001"><w:r><w:t>Protocol paragraph</w:t></w:r></w:p>)"
        R"(<w:tbl><w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>)"
        R"(<w:tr><w:tc><w:p w14:paraId="10000002"><w:r><w:t>A</w:t></w:r></w:p></w:tc>)"
        R"(<w:tc><w:p w14:paraId="10000003"><w:r><w:t>B</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
    const std::string zip = make_basic_docx(body);
    for (auto fmt : {openxml::protocol::Encoding::Json,
                     openxml::protocol::Encoding::Cbor,
                     openxml::protocol::Encoding::MsgPack}) {
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

        auto enc = [&](std::string_view json) -> std::string {
            if (fmt == openxml::protocol::Encoding::Json) return std::string(json);
            auto r = openxml::protocol::transcode(openxml::protocol::Encoding::Json, fmt, json);
            return r ? *r : std::string{};
        };
        auto dec = [&](std::string_view wire) -> std::string {
            if (fmt == openxml::protocol::Encoding::Json) return std::string(wire);
            auto r = openxml::protocol::transcode(fmt, openxml::protocol::Encoding::Json, wire);
            return r ? *r : std::string{};
        };

        std::string resp;
        REQUIRE_RC(openxml::protocol::execute_encoded(
            doc, nullptr, "word.split_table_cell", fmt,
            enc(R"({"table_id":"table:0","row":0,"col":0,"target_rows":1,"target_cols":2})"), resp), OPENXML_OK);
        REQUIRE(dec(resp).find("changed") != std::string::npos);

        resp.clear();
        REQUIRE_RC(openxml::protocol::execute_encoded(
            doc, nullptr, "word.manage_notes", fmt,
            enc(R"({"kind":"footnote","action":"add","body_text":"Protocol paragraph","text":"Proto note"})"), resp), OPENXML_OK);
        REQUIRE(dec(resp).find("changed") != std::string::npos);

        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        resp.clear();
        REQUIRE_RC(openxml::protocol::execute_encoded(
            nullptr, v, "word.inspect_notes", fmt, enc(R"({"kind":"all"})"), resp), OPENXML_OK);
        REQUIRE(dec(resp).find("Proto note") != std::string::npos);
        openxml_view_release(v);
        openxml_doc_release(doc);
    }
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}
#endif

} // namespace

int test_word_table_split_notes() {
    if (int rc = test_table_splitting()) return rc;
    if (int rc = test_notes_lifecycle()) return rc;
#ifdef TEST_PROTOCOL
    if (int rc = test_protocol_parity()) return rc;
#endif
    return 0;
}
