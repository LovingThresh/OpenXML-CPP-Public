/**
 * @file SheetReviewPrint.cpp
 * @brief Regression tests for spreadsheet notes, 365 threaded comments, charts, images, protection, and print setup.
 */

#if OPENXML_ENABLE_SHEET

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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_review_print:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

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

std::string make_review_print_xlsx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
         R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
         R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
         R"(</Relationships>)"},
        {"xl/workbook.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
         R"(<sheets><sheet name="Summary" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
        {"xl/_rels/workbook.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
         R"(</Relationships>)"},
        {"xl/styles.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
         R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
         R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
         R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
         R"(<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>)"
         R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>)"
         R"(</styleSheet>)"},
        {"xl/worksheets/sheet1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
         R"(<sheetData>)"
         R"(<row r="1"><c r="A1" t="inlineStr"><is><t>Quarter</t></is></c><c r="B1" t="inlineStr"><is><t>Revenue</t></is></c><c r="C1" t="inlineStr"><is><t>Margin</t></is></c></row>)"
         R"(<row r="2"><c r="A2" t="inlineStr"><is><t>Q1</t></is></c><c r="B2"><v>120</v></c><c r="C2"><v>0.24</v></c></row>)"
         R"(<row r="3"><c r="A3" t="inlineStr"><is><t>Q2</t></is></c><c r="B3"><v>185</v></c><c r="C3"><v>0.28</v></c></row>)"
         R"(<row r="4"><c r="A4" t="inlineStr"><is><t>Q3</t></is></c><c r="B4"><v>210</v></c><c r="C4"><v>0.31</v></c></row>)"
         R"(</sheetData>)"
         R"(</worksheet>)"}
    });
}

// Valid 1x1 transparent PNG (67 bytes)
const uint8_t kTinyPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00,
    0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00,
    0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49,
    0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82
};

struct DocGuard {
    openxml_doc_t* doc{};
    ~DocGuard() { if (doc) openxml_doc_release(doc); }
    openxml_doc_t* get() const { return doc; }
};

int open_zip_doc(openxml_env_t* env, const std::string& bytes, DocGuard& out) {
    return openxml_doc_open_zip(env, bytes.data(), bytes.size(), nullptr, &out.doc);
}

std::string read_part_bytes(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return {};
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_blob_lease_t* lease{};
    const openxml_str_t part = str(uri);
    if (openxml_view_part(view, &part, &lease, nullptr) != OPENXML_OK) return {};
    const void* ptr{};
    uint64_t len{};
    std::string out;
    if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr && len) {
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
    }
    openxml_blob_release(lease);
    return out;
}

struct VtBuilder {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t add(uint32_t parent, uint32_t kind, std::string_view key = {}, std::string_view text = {}) {
        openxml_value_node_t n{};
        n.kind = kind;
        n.parent_idx = parent;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(pool.size());
            n.key_len = static_cast<uint32_t>(key.size());
            pool.append(key);
        }
        if (!text.empty()) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(text.size());
            pool.append(text);
        }
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        nodes.push_back(n);
        return idx;
    }

    uint32_t add_text(uint32_t parent, std::string_view key, std::string_view text) {
        return add(parent, OPENXML_VALUE_KIND_TEXT, key, text);
    }

    uint32_t add_int(uint32_t parent, std::string_view key, int64_t val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_INTEGER, key);
        nodes[idx].integer_value = val;
        return idx;
    }

    uint32_t add_num(uint32_t parent, std::string_view key, double val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_NUMBER, key);
        nodes[idx].number_value = val;
        return idx;
    }

    uint32_t add_bool(uint32_t parent, std::string_view key, bool val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_BOOL, key);
        nodes[idx].integer_value = val ? 1 : 0;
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

std::string_view vt_node_key(const openxml_result_view_t* vt, const openxml_value_node_t& n) {
    if (!n.key_len || !vt->utf8_pool.ptr) return {};
    return std::string_view(vt->utf8_pool.ptr + n.key_offset, n.key_len);
}

std::string_view vt_node_text(const openxml_result_view_t* vt, const openxml_value_node_t& n) {
    if (!n.text_len || !vt->utf8_pool.ptr) return {};
    return std::string_view(vt->utf8_pool.ptr + n.text_offset, n.text_len);
}

int test_notes_and_threaded_comments(openxml_env_t* env) {
    DocGuard doc;
    REQUIRE(open_zip_doc(env, make_review_print_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. Add legacy note on B2
    {
        openxml_cmd_sheet_manage_notes_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5);
        req.sheet_locator = str("Summary");
        req.cell = str("B2");
        req.author = str("Alice");
        req.text = str("Verify Q1 bookings");
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_ADD;
        req.visible = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 1);

        // Duplicate add on B2 fails
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 2. Update note on B2 and add another on C2
    {
        openxml_cmd_sheet_manage_notes_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3) | (1u << 4);
        req.sheet_locator = str("Summary");
        req.cell = str("B2");
        req.text = str("Confirmed Q1 bookings");
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_UPDATE;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);

        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
        req.cell = str("C2");
        req.author = str("Bob");
        req.text = str("Check margin basis");
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_ADD;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);

        // Get + List actions
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 4);
        req.cell = str("B2");
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_GET;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 1);

        req.present_bits[0] = (1u << 0) | (1u << 4);
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_LIST;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 2);

        // Delete C2
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 4);
        req.cell = str("C2");
        req.action = OPENXML_SHEET_ACTION_MANAGE_NOTES_DELETE;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES, &req, &rc, nullptr) == OPENXML_OK);
    }

    // 3. Add 365 threaded comment + reply + set_done on B2 (coexisting with legacy note!)
    {
        openxml_cmd_sheet_manage_threaded_comments_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7);
        req.sheet_locator = str("Summary");
        req.cell = str("B2");
        req.comment_id = str("{11111111-2222-4333-8444-555555555555}");
        req.author = str("Alice");
        req.text = str("Please sign off on Q1 revenue.");
        req.timestamp_utc = str("2026-04-01T10:00:00Z");
        req.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_ADD;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &req, &rc, nullptr) == OPENXML_OK);

        // Reply referencing parent_comment_id
        openxml_cmd_sheet_manage_threaded_comments_t rep{};
        rep.hdr.struct_size = sizeof(rep);
        rep.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7);
        rep.sheet_locator = str("Summary");
        rep.cell = str("B2");
        rep.comment_id = str("{11111111-2222-4333-8444-666666666666}");
        rep.parent_comment_id = str("{11111111-2222-4333-8444-555555555555}");
        rep.author = str("Carol");
        rep.text = str("Signed off.");
        rep.timestamp_utc = str("2026-04-01T11:30:00Z");
        rep.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_REPLY;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &rep, &rc, nullptr) == OPENXML_OK);

        // Mark root thread done
        openxml_cmd_sheet_manage_threaded_comments_t done{};
        done.hdr.struct_size = sizeof(done);
        done.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 7) | (1u << 8);
        done.sheet_locator = str("Summary");
        done.comment_id = str("{11111111-2222-4333-8444-555555555555}");
        done.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_SET_DONE;
        done.done = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &done, &rc, nullptr) == OPENXML_OK);

        // List threaded comments
        openxml_cmd_sheet_manage_threaded_comments_t lst{};
        lst.hdr.struct_size = sizeof(lst);
        lst.present_bits[0] = (1u << 0) | (1u << 7);
        lst.sheet_locator = str("Summary");
        lst.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_LIST;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &lst, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 2);
    }

    // Verify lossless coexistence of legacy comments1.xml + persons/person.xml + threadedComment1.xml
    const std::string comments_xml = read_part_bytes(doc.get(), "xl/comments1.xml");
    REQUIRE(comments_xml.find("Confirmed Q1 bookings") != std::string::npos);
    REQUIRE(comments_xml.find("Check margin basis") == std::string::npos);
    const std::string persons_xml = read_part_bytes(doc.get(), "xl/persons/person.xml");
    REQUIRE(persons_xml.find("displayName=\"Alice\"") != std::string::npos);
    REQUIRE(persons_xml.find("displayName=\"Carol\"") != std::string::npos);
    const std::string tc_xml = read_part_bytes(doc.get(), "xl/threadedComments/threadedComment1.xml");
    REQUIRE(tc_xml.find("id=\"{11111111-2222-4333-8444-555555555555}\"") != std::string::npos);
    REQUIRE(tc_xml.find("parentId=\"{11111111-2222-4333-8444-555555555555}\"") != std::string::npos);
    REQUIRE(tc_xml.find("done=\"1\"") != std::string::npos);
    const std::string rels = read_part_bytes(doc.get(), "xl/worksheets/_rels/sheet1.xml.rels");
    REQUIRE(rels.find("../comments1.xml") != std::string::npos);
    REQUIRE(rels.find("../threadedComments/threadedComment1.xml") != std::string::npos);
    const std::string ct = read_part_bytes(doc.get(), "[Content_Types].xml");
    REQUIRE(ct.find("/xl/comments1.xml") != std::string::npos);
    REQUIRE(ct.find("/xl/persons/person.xml") != std::string::npos);
    REQUIRE(ct.find("/xl/threadedComments/threadedComment1.xml") != std::string::npos);
    return 0;
}

int test_charts_and_images(openxml_env_t* env) {
    DocGuard doc;
    REQUIRE(open_zip_doc(env, make_review_print_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. Add primary column + secondary line combo chart
    {
        VtBuilder anchor;
        const uint32_t ar = anchor.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        anchor.add_int(ar, "from_col", 4);
        anchor.add_int(ar, "from_row", 1);
        anchor.add_int(ar, "to_col", 12);
        anchor.add_int(ar, "to_row", 16);

        VtBuilder series;
        const uint32_t sr = series.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t s0 = series.add(sr, OPENXML_VALUE_KIND_OBJECT);
        series.add_text(s0, "name", "Revenue");
        series.add_text(s0, "categories", "Summary!$A$2:$A$4");
        series.add_text(s0, "values", "Summary!$B$2:$B$4");

        VtBuilder sec_series;
        const uint32_t ssr = sec_series.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        const uint32_t ss0 = sec_series.add(ssr, OPENXML_VALUE_KIND_OBJECT);
        sec_series.add_text(ss0, "name", "Margin");
        sec_series.add_text(ss0, "categories", "Summary!$A$2:$A$4");
        sec_series.add_text(ss0, "values", "Summary!$C$2:$C$4");

        VtBuilder dlabels;
        const uint32_t dl = dlabels.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        dlabels.add_bool(dl, "show_val", true);

        VtBuilder vaxis;
        const uint32_t va = vaxis.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        vaxis.add_text(va, "title", "USD (M)");
        vaxis.add_num(va, "min", 0.0);
        vaxis.add_num(va, "max", 250.0);

        VtBuilder caxis;
        const uint32_t ca = caxis.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        caxis.add_text(ca, "title", "Quarter");

        VtBuilder svaxis;
        const uint32_t sva = svaxis.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        svaxis.add_text(sva, "title", "Margin %");

        openxml_cmd_sheet_add_chart_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) |
                              (1u << 6) | (1u << 7) | (1u << 8) | (1u << 9) | (1u << 10);
        req.sheet_locator = str("Summary");
        req.chart_type = str("column");
        req.secondary_chart_type = str("line");
        req.anchor = anchor.finish();
        req.title = str("Quarterly Performance");
        req.legend = str("bottom");
        req.series = series.finish();
        req.secondary_series = sec_series.finish();
        req.data_labels = dlabels.finish();
        req.value_axis = vaxis.finish();
        req.category_axis = caxis.finish();
        req.secondary_value_axis = svaxis.finish();

        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART, &req, &rc, nullptr) == OPENXML_OK);
        REQUIRE(rc.changed == 1);

        const std::string chart_xml = read_part_bytes(doc.get(), "xl/charts/chart1.xml");
        REQUIRE(chart_xml.find("<c:barChart>") != std::string::npos);
        REQUIRE(chart_xml.find("<c:lineChart>") != std::string::npos);
        REQUIRE(chart_xml.find("Quarterly Performance") != std::string::npos);
        REQUIRE(chart_xml.find("Summary!$B$2:$B$4") != std::string::npos);
        REQUIRE(chart_xml.find("Summary!$C$2:$C$4") != std::string::npos);
        REQUIRE(chart_xml.find("USD (M)") != std::string::npos);
        const std::string drawing_xml = read_part_bytes(doc.get(), "xl/drawings/drawing1.xml");
        REQUIRE(drawing_xml.find("<xdr:graphicFrame ") != std::string::npos);
        const std::string drels = read_part_bytes(doc.get(), "xl/drawings/_rels/drawing1.xml.rels");
        REQUIRE(drels.find("../charts/chart1.xml") != std::string::npos);
    }

    // 2. Register PNG resource in package media and place image on sheet
    std::string media_uri;
    {
        openxml_cmd_package_add_image_resource_t add_res{};
        add_res.hdr.struct_size = sizeof(add_res);
        add_res.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3);
        add_res.data.ptr = kTinyPng;
        add_res.data.len = sizeof(kTinyPng);
        add_res.data.elem_stride = 1;
        add_res.mime_type = str("image/png");
        add_res.name = str("logo");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &add_res, &rc, nullptr) == OPENXML_OK);
        media_uri = "xl/media/logo.png";

        // Confirm media part is stored in package
        const std::string raw = read_part_bytes(doc.get(), media_uri);
        REQUIRE(raw.size() == sizeof(kTinyPng));
        REQUIRE(std::memcmp(raw.data(), kTinyPng, sizeof(kTinyPng)) == 0);

        VtBuilder anchor;
        const uint32_t ar = anchor.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        anchor.add_text(ar, "from", "E18");
        anchor.add_text(ar, "to", "H24");

        openxml_cmd_sheet_add_image_t img{};
        img.hdr.struct_size = sizeof(img);
        img.present_bits[0] = (1u << 0) | (1u << 3) | (1u << 4) | (1u << 5);
        img.sheet_locator = str("Summary");
        img.source_resource = str(media_uri);
        img.anchor = anchor.finish();
        img.name = str("BrandLogo");
        img.alt_text = str("Company Logo");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE, &img, &rc, nullptr) == OPENXML_OK);

        const std::string drawing_xml = read_part_bytes(doc.get(), "xl/drawings/drawing1.xml");
        REQUIRE(drawing_xml.find("BrandLogo") != std::string::npos);
        REQUIRE(drawing_xml.find("Company Logo") != std::string::npos);
        const std::string drels = read_part_bytes(doc.get(), "xl/drawings/_rels/drawing1.xml.rels");
        REQUIRE(drels.find("../media/logo.png") != std::string::npos);
    }

    // 3. Extract images (list + extract) and verify sha256 + base64
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        openxml_cmd_sheet_extract_images_t q{};
        q.hdr.struct_size = sizeof(q);
        q.present_bits[0] = (1u << 1);
        q.action = OPENXML_SHEET_ACTION_EXTRACT_IMAGES_LIST;
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES, &q, &res, nullptr) == OPENXML_OK);
        const auto* vt = openxml_result_as_value(res);
        REQUIRE(vt != nullptr);
        const auto* nodes = static_cast<const openxml_value_node_t*>(vt->nodes.ptr);
        int64_t count = 0;
        std::string found_id, found_uri, found_mime;
        for (uint32_t i = 1; i < vt->nodes.len; ++i) {
            const auto k = vt_node_key(vt, nodes[i]);
            if (nodes[i].parent_idx == 0 && k == "count") count = nodes[i].integer_value;
            if (k == "id") found_id = std::string(vt_node_text(vt, nodes[i]));
            if (k == "uri") found_uri = std::string(vt_node_text(vt, nodes[i]));
            if (k == "mime_type") found_mime = std::string(vt_node_text(vt, nodes[i]));
        }
        openxml_result_release(res);
        REQUIRE(count == 1);
        REQUIRE(found_uri == media_uri);
        REQUIRE(found_mime == "image/png");

        // Extract with image_id -> must include non-empty base64 and sha256
        q.present_bits[0] = (1u << 0) | (1u << 1);
        q.image_id = str(found_id);
        q.action = OPENXML_SHEET_ACTION_EXTRACT_IMAGES_EXTRACT;
        REQUIRE(openxml_view_exec(view, OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES, &q, &res, nullptr) == OPENXML_OK);
        const auto* vt2 = openxml_result_as_value(res);
        REQUIRE(vt2 != nullptr);
        const auto* nodes2 = static_cast<const openxml_value_node_t*>(vt2->nodes.ptr);
        std::string b64, sha;
        int64_t sz = 0;
        for (uint32_t i = 1; i < vt2->nodes.len; ++i) {
            const auto k = vt_node_key(vt2, nodes2[i]);
            if (k == "base64") b64 = std::string(vt_node_text(vt2, nodes2[i]));
            if (k == "sha256") sha = std::string(vt_node_text(vt2, nodes2[i]));
            if (k == "size_bytes") sz = nodes2[i].integer_value;
        }
        openxml_result_release(res);
        REQUIRE(sz == static_cast<int64_t>(sizeof(kTinyPng)));
        REQUIRE(sha.size() == 64);
        REQUIRE(!b64.empty());
    }
    return 0;
}

int test_protect_and_print_and_roundtrip(openxml_env_t* env) {
    DocGuard doc;
    REQUIRE(open_zip_doc(env, make_review_print_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. Sheet protection: mismatched workbook flag rejected
    {
        openxml_cmd_sheet_protect_sheet_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 4);
        bad.scope = OPENXML_SHEET_PROTECTION_SCOPE_SHEET;
        bad.sheet_locator = str("Summary");
        bad.lock_structure = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &bad, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 2. Protect sheet with password + options, reject wrong password on unprotect, then unprotect & re-protect
    {
        openxml_cmd_sheet_protect_sheet_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 8) | (1u << 9) | (1u << 10);
        req.scope = OPENXML_SHEET_PROTECTION_SCOPE_SHEET;
        req.sheet_locator = str("Summary");
        req.password = str("s3cr3t");
        req.action = OPENXML_SHEET_ACTION_PROTECT_SHEET_PROTECT;
        req.format_cells = OPENXML_TRIBOOL_YES;
        req.sort = OPENXML_TRIBOOL_YES;
        req.autofilter = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("<sheetProtection ") != std::string::npos);
        REQUIRE(s1.find("password=\"") != std::string::npos);
        REQUIRE(s1.find("formatCells=\"0\"") != std::string::npos);
        REQUIRE(s1.find("sort=\"0\"") != std::string::npos);
        REQUIRE(s1.find("autoFilter=\"0\"") != std::string::npos);

        // Wrong password rejected
        openxml_cmd_sheet_protect_sheet_t unp{};
        unp.hdr.struct_size = sizeof(unp);
        unp.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3);
        unp.scope = OPENXML_SHEET_PROTECTION_SCOPE_SHEET;
        unp.sheet_locator = str("Summary");
        unp.password = str("wrong");
        unp.action = OPENXML_SHEET_ACTION_PROTECT_SHEET_UNPROTECT;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &unp, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        // Correct password unprotects
        unp.password = str("s3cr3t");
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &unp, &rc, nullptr) == OPENXML_OK);
        const std::string s1_unp = read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1_unp.find("<sheetProtection") == std::string::npos);

        // Re-protect for roundtrip check
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &req, &rc, nullptr) == OPENXML_OK);
    }

    // 3. Workbook protection
    {
        openxml_cmd_sheet_protect_sheet_t wb{};
        wb.hdr.struct_size = sizeof(wb);
        wb.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5);
        wb.scope = OPENXML_SHEET_PROTECTION_SCOPE_WORKBOOK;
        wb.password = str("wbpass");
        wb.action = OPENXML_SHEET_ACTION_PROTECT_SHEET_PROTECT;
        wb.lock_structure = OPENXML_TRIBOOL_YES;
        wb.lock_windows = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET, &wb, &rc, nullptr) == OPENXML_OK);
        const std::string wb_xml = read_part_bytes(doc.get(), "xl/workbook.xml");
        REQUIRE(wb_xml.find("<workbookProtection ") != std::string::npos);
        REQUIRE(wb_xml.find("lockStructure=\"1\"") != std::string::npos);
        REQUIRE(wb_xml.find("lockWindows=\"1\"") != std::string::npos);
    }

    // 4. Print configuration: invalid scale rejected, then full print setup
    {
        openxml_cmd_sheet_configure_print_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (1u << 0) | (1u << 10);
        bad.sheet_locator = str("Summary");
        bad.scale = 500;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &bad, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        VtBuilder area;
        const uint32_t ar = area.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        area.add_text(ar, {}, "A1:C4");

        VtBuilder trows;
        const uint32_t tr = trows.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        trows.add_int(tr, {}, 1);
        trows.add_int(tr, {}, 1);

        VtBuilder tcols;
        const uint32_t tc = tcols.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        tcols.add_int(tc, {}, 1);
        tcols.add_int(tc, {}, 1);

        VtBuilder hf;
        const uint32_t hfr = hf.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        hf.add_text(hfr, "odd_header", "&CQuarterly Summary");
        hf.add_text(hfr, "odd_footer", "&RPage &P of &N");
        hf.add_bool(hfr, "different_first", true);

        VtBuilder popts;
        const uint32_t por = popts.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        popts.add_bool(por, "grid_lines", true);
        popts.add_bool(por, "headings", true);
        popts.add_bool(por, "horizontal_centered", true);

        VtBuilder rbrk;
        const uint32_t rbr = rbrk.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        rbrk.add_int(rbr, {}, 2);

        VtBuilder cbrk;
        const uint32_t cbr = cbrk.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        cbrk.add_int(cbr, {}, 2);

        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) |
                              (1u << 6) | (1u << 7) | (1u << 8) | (1u << 9) | (1u << 11) | (1u << 12) |
                              (1u << 13) | (1u << 14);
        req.sheet_locator = str("Summary");
        req.paper_size = str("A4");
        req.orientation = str("landscape");
        req.print_area = area.finish();
        req.print_title_rows = trows.finish();
        req.print_title_cols = tcols.finish();
        req.header_footer = hf.finish();
        req.print_options = popts.finish();
        req.row_page_breaks = rbrk.finish();
        req.col_page_breaks = cbrk.finish();
        req.fit_to_width_pages = 1;
        req.fit_to_height_pages = 0;
        req.first_page_number = 1;
        req.black_and_white = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &req, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1.find("fitToPage=\"1\"") != std::string::npos);
        REQUIRE(s1.find("paperSize=\"9\"") != std::string::npos);
        REQUIRE(s1.find("orientation=\"landscape\"") != std::string::npos);
        REQUIRE(s1.find("gridLines=\"1\"") != std::string::npos);
        REQUIRE(s1.find("Quarterly Summary") != std::string::npos);
        REQUIRE(s1.find("<rowBreaks ") != std::string::npos);
        REQUIRE(s1.find("<colBreaks ") != std::string::npos);
        const std::string wb = read_part_bytes(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("_xlnm.Print_Area") != std::string::npos);
        REQUIRE(wb.find("_xlnm.Print_Titles") != std::string::npos);
    }

    // 5. Savepoint rollback of clear_page_breaks + ZIP save/reopen roundtrip
    {
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t sp{};
        REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);

        openxml_cmd_sheet_configure_print_t clr{};
        clr.hdr.struct_size = sizeof(clr);
        clr.present_bits[0] = (1u << 0) | (1u << 16);
        clr.sheet_locator = str("Summary");
        clr.clear_page_breaks = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &clr, &rc, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);

        // Save ZIP and reopen
        openxml_blob_lease_t* lease{};
        REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
        const void* ptr{};
        uint64_t len{};
        REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
        std::string zip_bytes(static_cast<const char*>(ptr), static_cast<size_t>(len));
        openxml_blob_release(lease);

        DocGuard reopened;
        REQUIRE(open_zip_doc(env, zip_bytes, reopened) == OPENXML_OK);
        const std::string s1_2 = read_part_bytes(reopened.get(), "xl/worksheets/sheet1.xml");
        REQUIRE(s1_2.find("<sheetProtection ") != std::string::npos);
        REQUIRE(s1_2.find("<rowBreaks ") != std::string::npos);
        REQUIRE(s1_2.find("orientation=\"landscape\"") != std::string::npos);
        const std::string wb_2 = read_part_bytes(reopened.get(), "xl/workbook.xml");
        REQUIRE(wb_2.find("<workbookProtection ") != std::string::npos);
        REQUIRE(wb_2.find("_xlnm.Print_Area") != std::string::npos);
    }

    // Implicit transaction rolls back partial writes on failure and backfills final revision on multi-write success.
    {
        DocGuard doc;
        REQUIRE(open_zip_doc(env, make_review_print_xlsx(), doc) == OPENXML_OK);
        uint32_t st{};
        uint64_t rev0{};
        REQUIRE(openxml_doc_state(doc.get(), &st, &rev0) == OPENXML_OK);
        const std::string sheet_before = read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml");
        const std::string wb_before = read_part_bytes(doc.get(), "xl/workbook.xml");

        // Invalid print area after valid orientation must roll back pageSetup completely.
        VtBuilder bad_pa;
        const uint32_t pa_root = bad_pa.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        bad_pa.add_text(pa_root, {}, "XFE1");

        openxml_cmd_sheet_configure_print_t preq{};
        preq.hdr.struct_size = sizeof(preq);
        preq.sheet_locator = str("Summary");
        preq.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3);
        preq.orientation = str("landscape");
        preq.print_area = bad_pa.finish();
        openxml_edit_receipt_t prc{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT,
                                 &preq, &prc, nullptr) != OPENXML_OK);
        uint64_t rev_after_fail{};
        REQUIRE(openxml_doc_state(doc.get(), &st, &rev_after_fail) == OPENXML_OK);
        REQUIRE(rev_after_fail == rev0);
        REQUIRE(read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml") == sheet_before);
        REQUIRE(read_part_bytes(doc.get(), "xl/workbook.xml") == wb_before);

        // Retry with valid print area: multi-part write folds draft revisions into rev0 + 1 in receipt and view.
        VtBuilder ok_pa;
        const uint32_t ok_root = ok_pa.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        ok_pa.add_text(ok_root, {}, "A1:C4");
        preq.print_area = ok_pa.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT,
                                 &preq, &prc, nullptr) == OPENXML_OK);
        uint64_t rev_after_ok{};
        REQUIRE(openxml_doc_state(doc.get(), &st, &rev_after_ok) == OPENXML_OK);
        REQUIRE(rev_after_ok == rev0 + 1);
        REQUIRE(prc.revision == rev_after_ok);
        openxml_view_t* v{};
        REQUIRE(openxml_view_acquire(doc.get(), &v) == OPENXML_OK);
        openxml_borrow_t b{};
        REQUIRE(openxml_view_borrow(v, &b) == OPENXML_OK);
        REQUIRE(b.revision == prc.revision);
        openxml_view_release(v);
    }
    return 0;
}

int test_print_merge_fit_locator_and_comment_ids(openxml_env_t* env) {
    // Sheet named "2026Q1" (digit-leading) with pre-existing pageSetUpPr and duplicate threadedComment IDs
    const std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/threadedComments/threadedComment1.xml\" ContentType=\"application/vnd.ms-excel.threadedcomments+xml\"/>"
         "<Override PartName=\"/xl/persons/person.xml\" ContentType=\"application/vnd.ms-excel.person+xml\"/>"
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
         "<sheets><sheet name=\"2026Q1\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
         "</workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.microsoft.com/office/2017/10/relationships/person\" Target=\"persons/person.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
         "<sheetPr><pageSetUpPr fitToPage=\"0\"/></sheetPr>"
         "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>"
         "</worksheet>"},
        {"xl/worksheets/_rels/sheet1.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.microsoft.com/office/2017/10/relationships/threadedComment\" Target=\"../threadedComments/threadedComment1.xml\"/>"
         "</Relationships>"},
        {"xl/persons/person.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<personList xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\">"
         "<person displayName=\"Alice\" id=\"{11111111-1111-4111-8111-111111111111}\" userId=\"Alice\" providerId=\"None\"/>"
         "</personList>"},
        {"xl/threadedComments/threadedComment1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<ThreadedComments xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\">"
         "<threadedComment ref=\"A1\" dT=\"2026-01-01T00:00:00.00\" personId=\"{11111111-1111-4111-8111-111111111111}\" id=\"{DUP-ID}\"><text>First</text></threadedComment>"
         "<threadedComment ref=\"A1\" dT=\"2026-01-01T00:00:00.00\" personId=\"{11111111-1111-4111-8111-111111111111}\" id=\"{DUP-ID}\"><text>Second</text></threadedComment>"
         "</ThreadedComments>"},
    };
    DocGuard doc;
    REQUIRE(open_zip_doc(env, build_zip(entries), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // Invalid print_area fails before mutating worksheet.
    {
        VtBuilder bad_pa;
        const uint32_t root = bad_pa.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        bad_pa.add_text(root, {}, "BAD!!!");
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3);
        req.sheet_locator = str("sheet:0");
        req.paper_size = str("a4");
        req.print_area = bad_pa.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &req, &rc, nullptr)
                == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml").find("pageSetup") == std::string::npos);
    }

    // sheet:0 locator resolves "2026Q1", quotes digit-leading prefix, updates fitToPage in place, preserves attrs.
    {
        VtBuilder pa;
        const uint32_t par = pa.add(UINT32_MAX, OPENXML_VALUE_KIND_ARRAY);
        pa.add_text(par, {}, "A1:B2");
        VtBuilder popts;
        const uint32_t por = popts.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        popts.add_bool(por, "grid_lines", true);

        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 7) | (1u << 11);
        req.sheet_locator = str("sheet:0");
        req.paper_size = str("a4");
        req.orientation = str("landscape");
        req.fit_to_width_pages = 1;
        req.print_options = popts.finish();
        req.print_area = pa.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &req, &rc, nullptr) == OPENXML_OK);

        const std::string wb = read_part_bytes(doc.get(), "xl/workbook.xml");
        REQUIRE(wb.find("localSheetId=\"0\"") != std::string::npos);
        REQUIRE(wb.find("&apos;2026Q1&apos;!$A$1:$B$2") != std::string::npos);

        // Second call sets scale=85 and headings=true -> disables fitToPage in place without duplicating pageSetUpPr,
        // and preserves paperSize="9", orientation="landscape", gridLines="1".
        VtBuilder popts2;
        const uint32_t por2 = popts2.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        popts2.add_bool(por2, "headings", true);

        openxml_cmd_sheet_configure_print_t req2{};
        req2.hdr.struct_size = sizeof(req2);
        req2.present_bits[0] = (1u << 0) | (1u << 7) | (1u << 10);
        req2.sheet_locator = str("sheet:0");
        req2.scale = 85;
        req2.print_options = popts2.finish();
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &req2, &rc, nullptr) == OPENXML_OK);

        const std::string ws = read_part_bytes(doc.get(), "xl/worksheets/sheet1.xml");
        const auto first_psup = ws.find("pageSetUpPr");
        REQUIRE(first_psup != std::string::npos);
        REQUIRE(ws.find("pageSetUpPr", first_psup + 1) == std::string::npos);
        REQUIRE(ws.find("fitToPage=\"0\"") != std::string::npos);
        REQUIRE(ws.find("paperSize=\"9\"") != std::string::npos);
        REQUIRE(ws.find("orientation=\"landscape\"") != std::string::npos);
        REQUIRE(ws.find("scale=\"85\"") != std::string::npos);
        REQUIRE(ws.find("gridLines=\"1\"") != std::string::npos);
        REQUIRE(ws.find("headings=\"1\"") != std::string::npos);
    }

    // Duplicate comment_id on ADD rejected with TX_CONFLICT without mutating persons.
    {
        openxml_cmd_sheet_manage_threaded_comments_t add{};
        add.hdr.struct_size = sizeof(add);
        add.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 4) | (1u << 5) | (1u << 7);
        add.sheet_locator = str("2026Q1");
        add.cell = str("A1");
        add.comment_id = str("{DUP-ID}");
        add.author = str("ShouldNotExist");
        add.text = str("Dup");
        add.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_ADD;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &add, &rc, nullptr)
                == OPENXML_ERR_TX_CONFLICT);
        REQUIRE(read_part_bytes(doc.get(), "xl/persons/person.xml").find("ShouldNotExist") == std::string::npos);
    }

    // Ambiguous pre-existing duplicate ID rejected with TX_CONFLICT on REPLY and SET_DONE.
    {
        openxml_cmd_sheet_manage_threaded_comments_t rep{};
        rep.hdr.struct_size = sizeof(rep);
        rep.present_bits[0] = (1u << 0) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 7);
        rep.sheet_locator = str("2026Q1");
        rep.parent_comment_id = str("{DUP-ID}");
        rep.author = str("Bob");
        rep.text = str("Ambiguous reply");
        rep.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_REPLY;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &rep, &rc, nullptr)
                == OPENXML_ERR_TX_CONFLICT);

        openxml_cmd_sheet_manage_threaded_comments_t done{};
        done.hdr.struct_size = sizeof(done);
        done.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 7) | (1u << 8);
        done.sheet_locator = str("2026Q1");
        done.comment_id = str("{DUP-ID}");
        done.action = OPENXML_SHEET_ACTION_MANAGE_THREADED_COMMENTS_SET_DONE;
        done.done = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS, &done, &rc, nullptr)
                == OPENXML_ERR_TX_CONFLICT);
    }

    return 0;
}

#ifdef TEST_PROTOCOL
int test_review_print_protocol_parity(openxml_env_t* env) {
    using namespace openxml::protocol;
    constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};

    for (Encoding enc : formats) {
        DocGuard doc;
        REQUIRE(open_zip_doc(env, make_review_print_xlsx(), doc) == OPENXML_OK);

        // Seed a PNG resource via C ABI so sheet.add_image and sheet.extract_images work over L3 protocol
        {
            openxml_cmd_package_add_image_resource_t add_res{};
            add_res.hdr.struct_size = sizeof(add_res);
            add_res.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3);
            add_res.data.ptr = kTinyPng;
            add_res.data.len = sizeof(kTinyPng);
            add_res.data.elem_stride = 1;
            add_res.mime_type = str("image/png");
            add_res.name = str("badge");
            openxml_edit_receipt_t rc{};
            REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &add_res, &rc, nullptr) == OPENXML_OK);
        }

        auto run_write = [&](std::string_view op, std::string_view json_args) -> int {
            auto payload = transcode(Encoding::Json, enc, json_args);
            if (!payload) return -1;
            openxml_edit_receipt_t rc{};
            return execute(doc.get(), nullptr, op, enc, *payload, &rc, nullptr);
        };

        REQUIRE(run_write("sheet.manage_notes",
                          R"({"sheet":"Summary","cell":"B2","author":"Alice","text":"Proto note","action":"add"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.manage_threaded_comments",
                          R"({"sheet":"Summary","cell":"B2","comment_id":"{AAAAAAAA-BBBB-4CCC-8DDD-EEEEEEEEEEEE}","author":"Alice","text":"Proto thread","action":"add"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.add_chart",
                          R"({"sheet":"Summary","chart_type":"column","title":"Sales","legend":"right","anchor":{"from_col":4,"from_row":1,"to_col":10,"to_row":14},"series":[{"name":"Rev","categories":"Summary!$A$2:$A$4","values":"Summary!$B$2:$B$4"}]})") == OPENXML_OK);
        REQUIRE(run_write("sheet.add_image",
                          R"({"sheet":"Summary","source":"xl/media/badge.png","anchor":{"from":"E16","to":"G20"},"name":"Badge","alt_text":"Status Badge"})") == OPENXML_OK);
        REQUIRE(run_write("sheet.protect_sheet",
                          R"({"scope":"sheet","sheet":"Summary","password":"pw","action":"protect","sort":true})") == OPENXML_OK);
        REQUIRE(run_write("sheet.configure_print",
                          R"({"sheet":"Summary","paper_size":"letter","orientation":"portrait","scale":90,"print_area":["A1:C4"],"row_page_breaks":[3]})") == OPENXML_OK);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        auto q = transcode(Encoding::Json, enc, R"({"action":"list"})");
        REQUIRE(q);
        openxml_result_t* r{};
        REQUIRE(execute(doc.get(), view, "sheet.extract_images", enc, *q, &r, nullptr) == OPENXML_OK);
        REQUIRE(r && openxml_result_as_value(r) && openxml_result_as_value(r)->nodes.len >= 3);
        openxml_result_release(r);
    }
    return 0;
}
#endif

} // namespace

int test_sheet_review_print() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    if (int rc = test_notes_and_threaded_comments(env->get())) return rc;
    if (int rc = test_charts_and_images(env->get())) return rc;
    if (int rc = test_protect_and_print_and_roundtrip(env->get())) return rc;
    if (int rc = test_print_merge_fit_locator_and_comment_ids(env->get())) return rc;
#ifdef TEST_PROTOCOL
    if (int rc = test_review_print_protocol_parity(env->get())) return rc;
#endif
    return 0;
}

#else
int test_sheet_review_print() { return 0; }
#endif
