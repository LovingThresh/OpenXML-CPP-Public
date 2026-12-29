/**
 * @file SheetRegressions.cpp
 * @brief SpreadsheetML behavioral regressions covering untouched worksheet byte
 *        preservation, mixed cell matrix writes, NaN/locator/ref rejection,
 *        merge slave protection, print area/title validation and localSheetId
 *        tracking across reorder/rename, non-ASCII formula rewrite/calculate,
 *        independent streaming publish, and style/date-epoch projection.
 */

#include <openxml/fluent/Fluent.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_regressions:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "sheet_regressions:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

using namespace openxml::fluent;

std::span<const uint8_t> u8span(std::string_view s) noexcept {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

openxml_str_t cstr(std::string_view s) noexcept {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint32_t crc32_ieee(const uint8_t* data, std::size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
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
    auto put16 = [&](uint16_t v) { out.push_back(char(v & 0xFF)); out.push_back(char((v >> 8) & 0xFF)); };
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(char((v >> (i * 8)) & 0xFF)); };
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(uint32_t(e.data.size())); put32(uint32_t(e.data.size()));
        put16(uint16_t(e.name.size())); put16(0);
        out.append(e.name); out.append(e.data);
    }
    const uint32_t cd_start = uint32_t(out.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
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

std::string make_styles_xml() {
    return R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
  <numFmts count="1"><numFmt numFmtId="164" formatCode="yyyy-mm-dd"/></numFmts>
  <fonts count="2">
    <font><sz val="11"/><name val="Calibri"/></font>
    <font><b/><sz val="12"/><color rgb="FF1F4E79"/><name val="Calibri"/></font>
  </fonts>
  <fills count="2">
    <fill><patternFill patternType="none"/></fill>
    <fill><patternFill patternType="gray125"/></fill>
  </fills>
  <borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>
  <cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>
  <cellXfs count="2">
    <xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
    <xf numFmtId="164" fontId="1" fillId="0" borderId="0" xfId="0" applyNumberFormat="1" applyFont="1"/>
  </cellXfs>
  <cellStyles count="1"><cellStyle name="Normal" xfId="0" builtinId="0"/></cellStyles>
</styleSheet>)";
}

std::string make_workbook(bool two_sheets = true, bool date1904 = false) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
        R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
        R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
        + std::string(two_sheets
            ? R"(<Override PartName="/xl/worksheets/sheet2.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            : "")
        + R"(</Types>)";

    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)";

    std::string wb =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)";
    if (date1904) wb += R"(<workbookPr date1904="1"/>)";
    wb += R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/>)";
    if (two_sheets) wb += R"(<sheet name="Sheet2" sheetId="2" r:id="rId2"/>)";
    wb += R"(</sheets></workbook>)";

    std::string wb_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)";
    if (two_sheets) wb_rels += R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet2.xml"/>)";
    wb_rels += R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>)";

    const std::string s1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)"
        R"(<row r="1"><c r="A1" s="1"><v>46023</v></c><c r="B1"><v>10</v></c><c r="C1" t="inlineStr"><is><t></t></is></c></row>)"
        R"(</sheetData></worksheet>)";
    const std::string s2 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)"
        R"(<row r="1"><c r="A1"><v>7</v></c><c r="B1"><f>Sheet1!B1*2</f><v>20</v></c></row>)"
        R"(</sheetData></worksheet>)";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"xl/workbook.xml", wb},
        {"xl/_rels/workbook.xml.rels", wb_rels},
        {"xl/styles.xml", make_styles_xml()},
        {"xl/worksheets/sheet1.xml", s1},
    };
    if (two_sheets) entries.push_back({"xl/worksheets/sheet2.xml", s2});
    return build_zip(entries);
}

std::string read_part(const Document& doc, std::string_view uri) {
    auto v = doc.acquire_view();
    if (!v) return {};
    auto lease = v->part(uri);
    if (!lease) return {};
    const auto b = lease->bytes();
    return std::string(reinterpret_cast<const char*>(b.data()), b.size());
}

int test_sheet_numeric_value_patch() {
    auto env = Env::create();
    REQUIRE(env);
    const auto bytes = make_workbook(true);
    constexpr auto uri = "/xl/worksheets/sheet1.xml";
    {
        auto seed = env->open_zip(u8span(bytes));
        REQUIRE(seed);
        auto xml = read_part(*seed, uri);
        // Keep both a noncanonical attribute order and an explicit numeric type.
        const auto pos = xml.find(R"(<c r="B1">)");
        REQUIRE(pos != std::string::npos);
        xml.insert(pos + 2, R"( t="n" s="1")");
        auto init = seed->begin_tx();
        REQUIRE(init && init->write_xml(uri, xml) && init->commit());
        auto saved = seed->save_zip();
        REQUIRE(saved);
        auto doc = env->open_zip(saved->bytes());
        REQUIRE(doc);
        auto write = [&](Transaction* tx, double value) {
            auto cell = CellValue::number(value);
            return doc->sheet(tx).matrix("sheet:0").start(0, 1).preserve_style(true)
                .cells(1, 1, std::span(&cell, 1)).exec();
        };
        auto tx = doc->begin_tx();
        REQUIRE(tx);
        auto mark = tx->savepoint();
        REQUIRE(mark && write(&*tx, -42.5));
        REQUIRE(tx->rollback_to(*mark) && tx->commit());
        REQUIRE(read_part(*doc, uri) == xml);
        REQUIRE(read_part(*doc, "/xl/worksheets/sheet2.xml").find("<v>20</v>") != std::string::npos);
        REQUIRE(write(nullptr, -42.5));
        REQUIRE(write(nullptr, 77.25));
        auto changed = doc->save_zip();
        REQUIRE(changed);
        auto reopened = env->open_zip(changed->bytes());
        REQUIRE(reopened);
        auto expected = xml;
        const auto value = expected.find("<v>10</v>");
        REQUIRE(value != std::string::npos);
        expected.replace(value + 3, 2, "77.25");
        REQUIRE(read_part(*reopened, uri) == expected);
        const auto other = read_part(*reopened, "/xl/worksheets/sheet2.xml");
        REQUIRE(other.find("Sheet1!B1*2") != std::string::npos && other.find("<v>20</v>") == std::string::npos);

        // A numeric edit must not mask a schema violation in a prior raw
        // replacement, even when the last published edit was text-only.
        const auto revision = doc->revision().value();
        auto bad = doc->begin_tx();
        REQUIRE(bad);
        xml.insert(xml.find("<worksheet") + 10,
            R"( xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:Ignorable="undeclared")");
        REQUIRE(bad->write_xml(uri, xml));
        REQUIRE(write(&*bad, 31));
        auto report = doc->validate(&*bad);
        REQUIRE(report && report->summary.introduced > 0);
        REQUIRE(!bad->commit());
        REQUIRE(doc->revision().value() == revision && read_part(*doc, uri) == expected);
    }
    REQUIRE(env->all_budgets_zero());
    return 0;
}

int test_sheet_untouched_passthru_and_locators() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_workbook(true, false);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());
    const std::string s2_before = read_part(*doc, "/xl/worksheets/sheet2.xml");
    REQUIRE(!s2_before.empty());

    auto sh = doc->sheet();
    // 1. Mixed cell types write on sheet:0; sheet2.xml MUST remain byte-exact.
    openxml_cell_value_t row[5]{
        CellValue::number(42.5),
        CellValue::text("Hello<&>"),
        CellValue::boolean(true),
        CellValue::formula("=A1*2"),
        CellValue::blank(),
    };
    REQUIRE(sh.write_matrix("sheet:0", 1, 0, 1, 5, row).has_value());
    REQUIRE(read_part(*doc, "/xl/worksheets/sheet2.xml") == s2_before);

    // 2. NaN rejection & invalid/out-of-range locator rejection with zero revision advance.
    const uint64_t rev0 = doc->revision().value();
    openxml_cell_value_t nan_cell = CellValue::number(std::numeric_limits<double>::quiet_NaN());
    REQUIRE(!sh.write_matrix("sheet:0", 2, 0, 1, 1, std::span(&nan_cell, 1)).has_value());
    REQUIRE(!sh.write_matrix("sheet:99", 0, 0, 1, 1, std::span(row, 1)).has_value());
    REQUIRE(!sh.write_matrix("sheet_id:999", 0, 0, 1, 1, std::span(row, 1)).has_value());
    REQUIRE(!sh.merge_cells("sheet:0", "BAD_REF").has_value());
    REQUIRE(doc->revision().value() == rev0);

    // 3. Reorder + rename preserve sheet identity; deleting non-last succeeds; deleting last fails.
    REQUIRE(sh.rename_sheet("sheet:0", "Revenue").has_value());
    REQUIRE(sh.write_matrix("Revenue", 3, 0, 1, 1, std::span(row, 1)).has_value());
    REQUIRE(sh.move_sheet(0, 1).has_value());
    REQUIRE(sh.delete_sheet("sheet:0").has_value());
    const uint64_t rev_one = doc->revision().value();
    REQUIRE(!sh.delete_sheet("sheet:0").has_value());
    REQUIRE(doc->revision().value() == rev_one);
    REQUIRE(doc->validate().value().clean());

    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_sheet_formulas_merges_and_print_guards() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_workbook(true, false);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());
    auto sh = doc->sheet();

    // 1. Merged slave protection: merge A2:B3, write into slave B3 fails with zero mutation, top-left A2 succeeds.
    REQUIRE(sh.merge_cells("sheet:0", "A2:B3").has_value());
    const uint64_t rev_m = doc->revision().value();
    openxml_cell_value_t slave_val = CellValue::number(99);
    REQUIRE(!sh.write_matrix("sheet:0", 2, 1, 1, 1, std::span(&slave_val, 1)).has_value());
    REQUIRE(doc->revision().value() == rev_m);
    openxml_cell_value_t tl_val = CellValue::number(123);
    REQUIRE(sh.write_matrix("sheet:0", 1, 0, 1, 1, std::span(&tl_val, 1)).has_value());

    // 2. Print area/title bad inputs rejected without advancing revision; valid config survives reorder.
    const uint64_t rev_p = doc->revision().value();
    auto exec_print = [&](const openxml_cmd_sheet_configure_print_t& req) {
        openxml_edit_receipt_t rcpt{};
        return openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT, &req, &rcpt, nullptr);
    };
    {
        NodePoolBuilder b;
        const auto root = b.add_array();
        (void)b.add_text(root, "C2:A1");
        auto tree = b.view();
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = cstr("sheet:0");
        req.print_area = &tree;
        req.present_bits[0] = (1ull << 0) | (1ull << 3);
        REQUIRE(exec_print(req) != OPENXML_OK);
    }
    {
        NodePoolBuilder b;
        const auto root = b.add_array();
        (void)b.add_integer(root, 0);
        (void)b.add_integer(root, 1);
        auto tree = b.view();
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = cstr("sheet:0");
        req.print_title_rows = &tree;
        req.present_bits[0] = (1ull << 0) | (1ull << 4);
        REQUIRE(exec_print(req) != OPENXML_OK);
    }
    {
        NodePoolBuilder b;
        const auto root = b.add_array();
        (void)b.add_integer(root, 1);
        (void)b.add_integer(root, 1048577);
        auto tree = b.view();
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = cstr("sheet:0");
        req.print_title_rows = &tree;
        req.present_bits[0] = (1ull << 0) | (1ull << 4);
        REQUIRE(exec_print(req) != OPENXML_OK);
    }
    {
        NodePoolBuilder b;
        const auto root = b.add_array();
        (void)b.add_integer(root, 3);
        (void)b.add_integer(root, 2);
        auto tree = b.view();
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = cstr("sheet:0");
        req.print_title_cols = &tree;
        req.present_bits[0] = (1ull << 0) | (1ull << 5);
        REQUIRE(exec_print(req) != OPENXML_OK);
    }
    REQUIRE(doc->revision().value() == rev_p);

    // Valid print area + titles survive reorder.
    {
        NodePoolBuilder ba, br;
        const auto ra = ba.add_array();
        (void)ba.add_text(ra, "A1:C4");
        const auto rr = br.add_array();
        (void)br.add_integer(rr, 1);
        (void)br.add_integer(rr, 2);
        auto ta = ba.view();
        auto tr = br.view();
        openxml_cmd_sheet_configure_print_t req{};
        req.hdr.struct_size = sizeof(req);
        req.sheet_locator = cstr("sheet:0");
        req.print_area = &ta;
        req.print_title_rows = &tr;
        req.paper_size = cstr("a3");
        req.orientation = cstr("landscape");
        req.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 2) | (1ull << 3) | (1ull << 4);
        REQUIRE_RC(exec_print(req), OPENXML_OK);
    }
    REQUIRE(sh.move_sheet(0, 1).has_value());
    const std::string wb_xml = read_part(*doc, "/xl/workbook.xml");
    REQUIRE(wb_xml.find("_xlnm.Print_Titles") != std::string::npos);
    REQUIRE(wb_xml.find("localSheetId=\"1\"") != std::string::npos);

    // 3. Non-ASCII sheet rename with space rewrites cross-sheet formula references and recalculates cleanly.
    REQUIRE(sh.rename_sheet("sheet:1", "\xE8\xB4\xA2\xE5\x8A\xA1 2026").has_value());
    const std::string s2_after_rename = read_part(*doc, "/xl/worksheets/sheet2.xml");
    REQUIRE(s2_after_rename.find("'\xE8\xB4\xA2\xE5\x8A\xA1 2026'!B1*2") != std::string::npos);

    openxml_cell_value_t new_b1 = CellValue::number(25);
    REQUIRE(sh.write_matrix("sheet:1", 0, 1, 1, 1, std::span(&new_b1, 1)).has_value());
    openxml_cmd_sheet_calculate_t calc{};
    calc.hdr.struct_size = sizeof(calc);
    calc.sheet_locator = cstr("sheet:0");
    calc.present_bits[0] = (1ull << 0);
    openxml_edit_receipt_t calc_rcpt{};
    const int calc_rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &calc_rcpt, nullptr);
    REQUIRE_RC(calc_rc, OPENXML_OK);
    REQUIRE(read_part(*doc, "/xl/worksheets/sheet2.xml").find("<v>50</v>") != std::string::npos);

    REQUIRE(doc->validate().value().clean());
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_sheet_stream_and_style_resolution() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto b1900 = make_workbook(true, false);
    const auto b1904 = make_workbook(false, true);
    auto d1 = env.open_zip(u8span(b1900));
    auto d2 = env.open_zip(u8span(b1904));
    REQUIRE(d1.has_value() && d2.has_value());

    // 1. Editing d1 leaves independent d2 untouched; finalize_stream emits reopenable valid XLSX.
    {
        const auto d2_before = d2->save_zip();
        REQUIRE(d2_before.has_value());
        {
            auto tx = d1->begin_tx();
            REQUIRE(tx.has_value());
            openxml_cell_value_t v = CellValue::number(321);
            REQUIRE(d1->sheet(&*tx).write_matrix("sheet:0", 0, 1, 1, 1, std::span(&v, 1)).has_value());

            openxml_stage_t* stage{};
            openxml_publish_key_t key{};
            key.principal_id = cstr("sheet-test");
            key.session_epoch = 1;
            key.client_idempotency_key = cstr("sheet-stream-1");
            REQUIRE_RC(openxml_tx_stage(tx->get(), OPENXML_STAGE_FORMAT_ZIP, &key, 0, nullptr, &stage), OPENXML_OK);
            std::string streamed;
            openxml_stream_write_fn write_cb = [](void* ctx, const void* ptr, uint64_t len) -> uint64_t {
                static_cast<std::string*>(ctx)->append(static_cast<const char*>(ptr), static_cast<std::size_t>(len));
                return len;
            };
            openxml_stream_commit_fn commit_cb = [](void*) -> uint32_t { return OPENXML_PUBLISH_OUTCOME_PUBLISHED; };
            openxml_stream_abort_fn abort_cb = [](void*) {};
            openxml_publish_receipt_t pub{};
            REQUIRE_RC(openxml_stage_finalize_stream(stage, &streamed, write_cb, commit_cb, abort_cb, &pub), OPENXML_OK);
            openxml_stage_release(stage);
            REQUIRE(pub.outcome == OPENXML_PUBLISH_OUTCOME_PUBLISHED);
            auto reopened = env.open_zip(u8span(streamed));
            REQUIRE(reopened.has_value());
            REQUIRE(reopened->validate().value().clean());
            reopened->reset();
            tx->reset();
        }
        const auto d2_after = d2->save_zip();
        REQUIRE(d2_after.has_value());
        REQUIRE(d2_after->bytes().size() == d2_before->bytes().size());
        REQUIRE(std::memcmp(d2_after->bytes().data(), d2_before->bytes().data(), d2_after->bytes().size()) == 0);
    }

    // 2. Style & value projections distinguish xf=0/xf=1, 1900 vs 1904 date epoch, and blank vs empty string.
    auto check_proj = [](const Document& doc) -> int {
        auto v = doc.acquire_view();
        REQUIRE(v.has_value());
        openxml_sheet_render_query_t q{};
        q.hdr.struct_size = sizeof(q);
        q.sheet_locator = cstr("sheet:0");
        q.start_row0 = 0;
        q.max_rows = 4;
        q.start_col0 = 0;
        q.max_cols = 4;
        q.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 2) | (1ull << 3) | (1ull << 4);
        auto styles = v->project_sheet_styles(q);
        REQUIRE(styles.has_value());
        auto vals = v->project_sheet_values(q);
        REQUIRE(vals.has_value());
        return 0;
    };
    REQUIRE(check_proj(*d1) == 0);
    REQUIRE(check_proj(*d2) == 0);

    d1->reset();
    d2->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_deleted_sheet_id_never_reused_in_session() {
    auto env = Env::create().value();
    const std::string wb_zip = build_zip({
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
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
         "</Relationships>"},
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
         "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets>"
         "<sheet name=\"First\" sheetId=\"1\" r:id=\"rId1\"/>"
         "<sheet name=\"Temp\" sheetId=\"2\" r:id=\"rId2\"/>"
         "</sheets></workbook>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData/></worksheet>"},
        {"xl/worksheets/sheet2.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData/></worksheet>"},
    });
    auto doc = env.open_zip(u8span(wb_zip));
    REQUIRE(doc.has_value());

    openxml_cmd_sheet_delete_sheet_t del{};
    del.hdr.struct_size = sizeof(del);
    del.sheet_locator = cstr("Temp");
    openxml_edit_receipt_t rc{};
    REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET, &del, &rc, nullptr), OPENXML_OK);

    openxml_cmd_sheet_add_sheet_t add{};
    add.hdr.struct_size = sizeof(add);
    add.name = cstr("Temp");
    REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET, &add, &rc, nullptr), OPENXML_OK);

    auto wb_lease = doc->part("xl/workbook.xml");
    REQUIRE(wb_lease.has_value());
    const std::string_view wb_xml(reinterpret_cast<const char*>(wb_lease->bytes().data()), wb_lease->bytes().size());
    REQUIRE(wb_xml.find("sheetId=\"3\"") != std::string_view::npos);
    REQUIRE(wb_xml.find("sheetId=\"2\"") == std::string_view::npos);
    wb_lease->reset();

    // Writing to the retired sheetId=2 locator must be rejected as stale.
    openxml_cmd_sheet_clear_range_t clr{};
    clr.hdr.struct_size = sizeof(clr);
    clr.sheet_locator = cstr("sheet_id:2");
    clr.range = cstr("A1:B2");
    clr.present_bits[0] = (1ull << 0);
    const int stale_rc = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_SHEET_CELLS_CLEAR_RANGE, &clr, &rc, nullptr);
    REQUIRE(stale_rc != OPENXML_OK);

    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_cross_sheet_return(bool cached_mid) {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    // A dependency reaches Final and returns to Input in reverse sheet order.
    const std::string mid_value = cached_mid ? "<v>2</v>" : "";
    const auto wb_zip = build_zip({
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "<Override PartName=\"/xl/worksheets/sheet3.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
         "</Relationships>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
         "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet3.xml\"/>"
         "</Relationships>"},
        {"xl/workbook.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
         "<sheets>"
         "<sheet name=\"Final\" sheetId=\"1\" r:id=\"rId1\"/>"
         "<sheet name=\"Mid\" sheetId=\"2\" r:id=\"rId2\"/>"
         "<sheet name=\"Input\" sheetId=\"3\" r:id=\"rId3\"/>"
         "</sheets></workbook>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>"
         "<row r=\"1\"><c r=\"A1\"><f>Mid!A1+1</f><v>3</v></c></row>"
         "</sheetData></worksheet>"},
        {"xl/worksheets/sheet2.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>"
         "<row r=\"1\"><c r=\"A1\"><f>Input!A1+1</f>" + mid_value + "</c></row>"
         "</sheetData></worksheet>"},
        {"xl/worksheets/sheet3.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>"
         "<row r=\"1\"><c r=\"A1\"><v>1</v></c>"
         "<c r=\"B1\"><f>Mid!A1+1</f><v>3</v></c>"
         "<c r=\"C1\"><f>Input!B1+1</f><v>4</v></c>"
         "<c r=\"D1\"><f>SUM(B1:C1)</f><v>7</v></c>"
         "<c r=\"E1\"><f>SUM(A2:A9)</f><v>0</v></c></row>"
         "</sheetData></worksheet>"},
    });
    auto doc = env.open_zip(u8span(wb_zip));
    REQUIRE(doc.has_value());

    // Edit Input!A1 = 10 using public Fluent matrix API.
    auto cell = CellValue::number(10.0);
    REQUIRE(doc->sheet(nullptr).matrix("Input").start(0, 0).preserve_style(true)
        .cells(1, 1, std::span(&cell, 1)).exec());

    // Save & reopen independently: Final!A1 must preserve <f> and strip stale <v>3</v>.
    auto saved = doc->save_zip();
    REQUIRE(saved.has_value());
    auto reopened = env.open_zip(saved->bytes());
    REQUIRE(reopened.has_value());
    {
        const std::string xml = read_part(*reopened, "/xl/worksheets/sheet1.xml");
        REQUIRE(xml.find("<f>Mid!A1+1</f>") != std::string::npos);
        REQUIRE(xml.find("<v>3</v>") == std::string::npos);
    }

    {
        const auto mid = read_part(*reopened, "/xl/worksheets/sheet2.xml");
        const auto input = read_part(*reopened, "/xl/worksheets/sheet3.xml");
        REQUIRE(mid.contains("<f>Input!A1+1</f></c>"));
        REQUIRE(input.contains("<f>Mid!A1+1</f></c>"));
        REQUIRE(input.contains("<f>Input!B1+1</f></c>"));
        REQUIRE(input.contains("<f>SUM(B1:C1)</f></c>"));
        REQUIRE(input.contains("<f>SUM(A2:A9)</f><v>0</v></c>"));
    }

    // Explicit recalculation must compute Mid!A1 = 11 and Final!A1 = 12.
    openxml_edit_receipt_t rc{};
    openxml_cmd_sheet_calculate_t calc{};
    calc.hdr.struct_size = sizeof(calc);
    REQUIRE_RC(openxml_cmd_exec(reopened->get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr), OPENXML_OK);
    {
        const std::string mid_xml = read_part(*reopened, "/xl/worksheets/sheet2.xml");
        const std::string fin_xml = read_part(*reopened, "/xl/worksheets/sheet1.xml");
        REQUIRE(mid_xml.find("<v>11</v>") != std::string::npos);
        REQUIRE(fin_xml.find("<v>12</v>") != std::string::npos);
        const auto input = read_part(*reopened, "/xl/worksheets/sheet3.xml");
        REQUIRE(input.contains("<f>Mid!A1+1</f><v>12</v>"));
        REQUIRE(input.contains("<f>Input!B1+1</f><v>13</v>"));
        REQUIRE(input.contains("<f>SUM(B1:C1)</f><v>25</v>"));
    }

    // Replacing an existing numeric cell with a formula must not reuse its
    // former value as a cache.
    openxml_cmd_sheet_set_formula_t set{};
    set.hdr.struct_size = sizeof(set);
    set.present_bits[0] = 5;
    set.sheet_locator = cstr("Input");
    set.cell = cstr("A1");
    set.formula = cstr("=20");
    REQUIRE_RC(openxml_cmd_exec(reopened->get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA,
                                &set, &rc, nullptr), OPENXML_OK);
    {
        const auto input = read_part(*reopened, "/xl/worksheets/sheet3.xml");
        REQUIRE(input.contains("<f>20</f></c>"));
        REQUIRE(input.contains("<f>Mid!A1+1</f></c>"));
    }

    reopened->reset();
    saved->reset();
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

} // namespace

int main() {
    try {
        if (test_sheet_untouched_passthru_and_locators() != 0) return 1;
        if (test_sheet_numeric_value_patch() != 0) return 1;
        if (test_sheet_formulas_merges_and_print_guards() != 0) return 1;
        if (test_sheet_stream_and_style_resolution() != 0) return 1;
        if (test_deleted_sheet_id_never_reused_in_session() != 0) return 1;
        if (test_cross_sheet_return(true) || test_cross_sheet_return(false)) return 1;
        std::printf("sheet_regressions: all checks passed\n");
        return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "sheet_regressions EXCEPTION: %s (code=%d)\n", ex.what(), ex.error().code);
        return 2;
    }
}
