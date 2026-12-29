/**
 * @file SheetFormulaEvaluation.cpp
 * @brief Built-in functions, spills, dependency cycles and lazy calculation.
 */

#if OPENXML_ENABLE_SHEET

#include "SheetFormulaSupport.hpp"

namespace sheet_formula_tests {

int test_dynamic_array_spill_cycle_and_limits(openxml_env_t* env) {
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, make_formula_workbook_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. Dynamic array SEQUENCE(3,1,10,5) in F1 -> spills 10, 15, 20 into F1:F3 with xl/metadata.xml
    {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 8);
        req.sheet_locator = str("Main");
        req.cell = str("F1");
        req.formula = str("=SEQUENCE(3,1,10,5)");
        req.dynamic_array = OPENXML_TRIBOOL_YES;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);

        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        calc.present_bits[0] = (1u << 0);
        calc.sheet_locator = str("Main");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

        const std::string meta = read_part_xml(doc.get(), "xl/metadata.xml");
        SHEET_FORMULA_REQUIRE(meta.find("XLDAPR") != std::string::npos);
        const std::string rels = read_part_xml(doc.get(), "xl/_rels/workbook.xml.rels");
        SHEET_FORMULA_REQUIRE(rels.find("metadata.xml") != std::string::npos);
        const std::string ct = read_part_xml(doc.get(), "[Content_Types].xml");
        SHEET_FORMULA_REQUIRE(ct.find("/xl/metadata.xml") != std::string::npos);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("cm=\"1\"") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("<v>15</v>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("<v>20</v>") != std::string::npos);

        InspectSnapshot snap;
        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "F1", OPENXML_SHEET_ACTION_INSPECT_FORMULA_SPILL_INFO, {}, snap) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(snap.is_dynamic_array);
        SHEET_FORMULA_REQUIRE(snap.has_metadata_part);
        SHEET_FORMULA_REQUIRE(!snap.blocked);
        SHEET_FORMULA_REQUIRE(snap.anchor == "F1");
        SHEET_FORMULA_REQUIRE(snap.spill_range == "F1:F3");
    }

    // 2. Spill blocking: H2 already holds static value "BLOCKER", set =SEQUENCE(3,1,1,1) in H1 -> #SPILL! without overwriting H2
    {

        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 8);
        req.sheet_locator = str("Main");
        req.cell = str("H1");
        req.formula = str("=SEQUENCE(3,1,1,1)");
        req.dynamic_array = OPENXML_TRIBOOL_YES;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);

        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        calc.present_bits[0] = (1u << 0);
        calc.sheet_locator = str("Main");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("#SPILL!") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("BLOCKER") != std::string::npos);

        InspectSnapshot snap;
        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "H1", OPENXML_SHEET_ACTION_INSPECT_FORMULA_SPILL_INFO, {}, snap) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(snap.blocked);
    }

    // 3. Circular reference detection: J1 = J2 + 1, J2 = J1 + 1 -> #CYCLE!
    {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.sheet_locator = str("Main");
        req.cell = str("J1");
        req.formula = str("=J2+1");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);

        req.cell = str("J2");
        req.formula = str("=J1+1");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);

        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        calc.present_bits[0] = (1u << 0);
        calc.sheet_locator = str("Main");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("#CYCLE!") != std::string::npos);
    }

    // 4. Security limit enforcement: max_formula_count = 1 with 4 formulas -> OPENXML_ERR_SECURITY_LIMIT
    {
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        calc.present_bits[0] = (1u << 0) | (1u << 2);
        calc.sheet_locator = str("Main");
        calc.max_formula_count = 1;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_ERR_SECURITY_LIMIT);
    }

    // 5. Transaction savepoint rollback + ZIP save/reopen roundtrip
    {
        openxml_tx_t* tx{};
        SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t sp{};
        SHEET_FORMULA_REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);

        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.sheet_locator = str("Main");
        req.cell = str("K1");
        req.formula = str("=A1*999");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), tx, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
        uint64_t cand = 0;
        SHEET_FORMULA_REQUIRE(openxml_tx_prepare(tx, &cand, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(openxml_tx_publish(tx, cand) == OPENXML_OK);
        openxml_tx_release(tx);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("A1*999") == std::string::npos);

        // Save to ZIP and reopen
        openxml_blob_lease_t* lease{};
        SHEET_FORMULA_REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
        const void* ptr{};
        uint64_t len{};
        SHEET_FORMULA_REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
        std::string zip_bytes(static_cast<const char*>(ptr), static_cast<size_t>(len));
        openxml_blob_release(lease);

        DocGuard reopened;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, zip_bytes, reopened) == OPENXML_OK);
        const std::string meta2 = read_part_xml(reopened.get(), "xl/metadata.xml");
        SHEET_FORMULA_REQUIRE(meta2.find("XLDAPR") != std::string::npos);
        const std::string s1_2 = read_part_xml(reopened.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1_2.find("SEQUENCE(3,1,10,5)") != std::string::npos);
    }

    return 0;
}

int test_formula_semantics_preservation_and_spill_bounds(openxml_env_t* env) {
    // Rich sheet with row attributes (hidden/ht/customHeight), rich text, shared string, shared formula si.
    const std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
         "<Override PartName=\"/xl/sharedStrings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>"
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
         "<sheets><sheet name=\"Main\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
         "</workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"sharedStrings.xml\"/>"
         "</Relationships>"},
        {"xl/sharedStrings.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"1\" uniqueCount=\"1\">"
         "<si><t>KeepSST</t></si></sst>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
         "<sheetData>"
         "<row r=\"1\" ht=\"24\" customHeight=\"1\" hidden=\"1\">"
         "<c r=\"A1\" t=\"s\"><v>0</v></c>"
         "<c r=\"B1\" t=\"inlineStr\"><is><r><rPr><b/></rPr><t>Bold</t></r></is></c>"
         "<c r=\"C1\"><f t=\"shared\" ref=\"C1:C2\" si=\"0\">1+2</f><v>3</v></c>"
         "</row>"
         "<row r=\"2\"><c r=\"C2\"><f t=\"shared\" si=\"0\"/><v>3</v></c></row>"
         "</sheetData>"
         "</worksheet>"},
    };
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, build_zip(entries), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    auto set_f = [&](std::string_view cell, std::string_view formula, bool dyn = false, std::string_view spill = {}) -> int {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.sheet_locator = str("Main");
        req.cell = str(cell);
        req.formula = str(formula);
        if (dyn) {
            req.present_bits[0] |= (1u << 8);
            req.dynamic_array = OPENXML_TRIBOOL_YES;
        }
        if (!spill.empty()) {
            req.present_bits[0] |= (1u << 5);
            req.spill_range = str(spill);
        }
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr);
    };
    auto calc = [&]() -> int {
        openxml_cmd_sheet_calculate_t c{};
        c.hdr.struct_size = sizeof(c);
        c.present_bits[0] = (1u << 0);
        c.sheet_locator = str("Main");
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &c, &rc, nullptr);
    };

    // Neither end of a shared group may be edited independently.
    const auto before_group = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    SHEET_FORMULA_REQUIRE(set_f("C1", "=42") == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(set_f("C2", "=42") == OPENXML_ERR_TX_CONFLICT);
    openxml_cmd_sheet_fill_formula_down_t fill{};
    fill.hdr.struct_size = sizeof(fill);
    fill.present_bits[0] = 3;
    fill.sheet_locator = str("Main");
    fill.source = str("C1");
    fill.count = 1;
    SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, &fill, &rc,
                             nullptr) == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml") == before_group);

    // Left-associative exponentiation.
    SHEET_FORMULA_REQUIRE(set_f("E1", "=2^3^2") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E2", "=2^(3^2)") == OPENXML_OK);
    // UTF-8 codepoint LEN / LEFT / RIGHT and error propagation.
    SHEET_FORMULA_REQUIRE(set_f("E3", "=LEN(\"中文abc\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E4", "=LEFT(\"中文abc\",2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E5", "=RIGHT(\"ab中文\",2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E6", "=LEFT(#DIV/0!,2)") == OPENXML_OK);
    // Huge numeric arguments must not trigger undefined behavior.
    SHEET_FORMULA_REQUIRE(set_f("E7", "=INDEX(E1:E2,1E20,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E8", "=SEQUENCE(1E20,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E9", "=LEFT(\"abc\",1E20)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("E10", "=SEQUENCE(2,1,1E308*10,1)") == OPENXML_OK);
    // Shrinking a dynamic array spill clears stale cells (array -> smaller array -> scalar).
    SHEET_FORMULA_REQUIRE(set_f("G1", "=SEQUENCE(3,1,10,5)", true) == OPENXML_OK);
    // Out-of-bounds spill at the last row produces #SPILL! without emitting row 1048577.
    SHEET_FORMULA_REQUIRE(set_f("A1048576", "=SEQUENCE(3,1,1,1)", true) == OPENXML_OK);

    SHEET_FORMULA_REQUIRE(calc() == OPENXML_OK);

    const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    // Untouched rows and cells are preserved verbatim.
    SHEET_FORMULA_REQUIRE(s1.find("ht=\"24\" customHeight=\"1\" hidden=\"1\"") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("<c r=\"A1\" t=\"s\"><v>0</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("<rPr><b/></rPr><t>Bold</t>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("si=\"0\"") != std::string::npos);

    // Left-associative vs parenthesized exponentiation.
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E1\"><f>2^3^2</f><v>64</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E2\"><f>2^(3^2)</f><v>512</v></c>") != std::string::npos);
    // UTF-8 codepoint string functions and error propagation.
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E3\"><f>LEN(&quot;中文abc&quot;)</f><v>5</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E4\" t=\"str\"><f>LEFT(&quot;中文abc&quot;,2)</f><v>中文</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E5\" t=\"str\"><f>RIGHT(&quot;ab中文&quot;,2)</f><v>中文</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E6\" t=\"e\"><f>LEFT(#DIV/0!,2)</f><v>#DIV/0!</v></c>") != std::string::npos);
    // Guarded huge numeric arguments.
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E7\" t=\"e\"><f>INDEX(E1:E2,1E20,1)</f><v>#REF!</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E8\" t=\"e\"><f>SEQUENCE(1E20,1)</f><v>#VALUE!</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E9\" t=\"str\"><f>LEFT(&quot;abc&quot;,1E20)</f><v>abc</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"E10\" t=\"e\"><f>SEQUENCE(2,1,1E308*10,1)</f><v>#NUM!</v></c>") != std::string::npos);
    // Initial dynamic array spill.
    SHEET_FORMULA_REQUIRE(s1.find("r=\"G3\"><v>20</v></c>") != std::string::npos);
    // Out-of-bounds spill produces #SPILL! without emitting row 1048577.
    SHEET_FORMULA_REQUIRE(s1.find("r=\"A1048576\"") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("#SPILL!") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s1.find("r=\"1048577\"") == std::string::npos);

    // Shrink spill G1:G3 -> G1:G2 clears G3.
    SHEET_FORMULA_REQUIRE(set_f("G1", "=SEQUENCE(2,1,100,5)", true, "G1:G3") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(calc() == OPENXML_OK);
    const std::string s2 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    SHEET_FORMULA_REQUIRE(s2.find("r=\"G1\" cm=\"1\"><f t=\"array\" ref=\"G1:G2\">SEQUENCE(2,1,100,5)</f><v>100</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s2.find("r=\"G2\"><v>105</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s2.find("r=\"G3\"") == std::string::npos);

    // Shrink spill G1:G2 -> scalar clears G2.
    SHEET_FORMULA_REQUIRE(set_f("G1", "=77", true, "G1:G2") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(calc() == OPENXML_OK);
    const std::string s3 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    SHEET_FORMULA_REQUIRE(s3.find("r=\"G1\"><f>77</f><v>77</v></c>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(s3.find("r=\"G2\"") == std::string::npos);

    return 0;
}

int test_builtin_function_library(openxml_env_t* env) {
    const std::string s1 =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetData>"
        "<row r=\"1\">"
          "<c r=\"A1\" t=\"inlineStr\"><is><t>ID</t></is></c>"
          "<c r=\"B1\" t=\"inlineStr\"><is><t>Region</t></is></c>"
          "<c r=\"C1\" t=\"inlineStr\"><is><t>Amount</t></is></c>"
          "<c r=\"D1\" t=\"inlineStr\"><is><t>Flag</t></is></c>"
        "</row>"
        "<row r=\"2\">"
          "<c r=\"A2\" t=\"inlineStr\"><is><t>K1</t></is></c>"
          "<c r=\"B2\" t=\"inlineStr\"><is><t>East</t></is></c>"
          "<c r=\"C2\"><v>10</v></c>"
          "<c r=\"D2\" t=\"b\"><v>1</v></c>"
        "</row>"
        "<row r=\"3\">"
          "<c r=\"A3\" t=\"inlineStr\"><is><t>K2</t></is></c>"
          "<c r=\"B3\" t=\"inlineStr\"><is><t>West</t></is></c>"
          "<c r=\"C3\"><v>20</v></c>"
          "<c r=\"D3\" t=\"b\"><v>0</v></c>"
        "</row>"
        "<row r=\"4\">"
          "<c r=\"A4\" t=\"inlineStr\"><is><t>K3</t></is></c>"
          "<c r=\"B4\" t=\"inlineStr\"><is><t>East</t></is></c>"
          "<c r=\"C4\"><v>30</v></c>"
          "<c r=\"D4\" t=\"b\"><v>1</v></c>"
        "</row>"
        "<row r=\"5\">"
          "<c r=\"A5\" t=\"inlineStr\"><is><t>K4</t></is></c>"
          "<c r=\"B5\" t=\"inlineStr\"><is><t>North</t></is></c>"
          "<c r=\"C5\"><v>40</v></c>"
          "<c r=\"D5\" t=\"inlineStr\"><is><t></t></is></c>"
        "</row>"
        "<row r=\"7\"><c r=\"A7\"><v>10</v></c><c r=\"B7\" t=\"inlineStr\"><is><t>S</t></is></c></row>"
        "<row r=\"8\"><c r=\"A8\"><v>20</v></c><c r=\"B8\" t=\"inlineStr\"><is><t>M</t></is></c></row>"
        "<row r=\"9\"><c r=\"A9\"><v>30</v></c><c r=\"B9\" t=\"inlineStr\"><is><t>L</t></is></c></row>"
        "<row r=\"11\"><c r=\"A11\" t=\"inlineStr\"><is><t>H1</t></is></c><c r=\"B11\" t=\"inlineStr\"><is><t>H2</t></is></c><c r=\"C11\" t=\"inlineStr\"><is><t>H3</t></is></c></row>"
        "<row r=\"12\"><c r=\"A12\"><v>100</v></c><c r=\"B12\"><v>200</v></c><c r=\"C12\"><v>300</v></c></row>"
        "<row r=\"14\"><c r=\"A14\"><v>-100</v></c><c r=\"B14\"><v>60</v></c><c r=\"C14\"><v>60</v></c></row>"
        "<row r=\"15\"><c r=\"A15\"><v>45292</v></c></row>"
        "</sheetData></worksheet>";

    std::vector<ZipEntry> entries = {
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
         "<sheets><sheet name=\"Main\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml", s1},
    };
    const std::string base = build_zip(entries);
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, base, doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    auto set_f = [&](std::string_view cell, std::string_view formula, bool dyn = false) {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (dyn ? (1u << 8) : 0u);
        req.sheet_locator = str("Main");
        req.cell = str(cell);
        req.formula = str(formula);
        req.dynamic_array = dyn ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_UNSET;
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr);
    };

    // Lookup & Ref
    SHEET_FORMULA_REQUIRE(set_f("F1", "=VLOOKUP(\"K3\",A2:C5,3,FALSE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F2", "=VLOOKUP(25,A7:B9,2,TRUE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F3", "=VLOOKUP(\"K9\",A2:C5,3,FALSE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F4", "=HLOOKUP(\"H2\",A11:C12,2,FALSE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F5", "=XMATCH(\"East\",B2:B5,0,-1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F6", "=CHOOSE(2,\"a\",\"b\",\"c\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F7", "=COLUMN()") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F8", "=ROWS(A2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F9", "=COLUMNS(A2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("G1", "=SORT(C2:C5,1,-1)", true) == OPENXML_OK);

    // Conditional & Stats
    SHEET_FORMULA_REQUIRE(set_f("F10", "=SUMIF(B2:B5,\"East\",C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F11", "=AVERAGEIF(B2:B5,\"East\",C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F12", "=AVERAGEIFS(C2:C5,B2:B5,\"East\",C2:C5,\">15\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F13", "=MAXIFS(C2:C5,B2:B5,\"East\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F14", "=MINIFS(C2:C5,B2:B5,\"East\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F15", "=COUNTBLANK(D2:D5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F16", "=MEDIAN(C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F17", "=LARGE(C2:C5,2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F18", "=SMALL(C2:C5,2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F19", "=RANK.EQ(30,C2:C5,0)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F20", "=STDEV.P(C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F21", "=VAR.S(C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F22", "=SUBTOTAL(9,C2:C5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("F23", "=SUBTOTAL(101,C2:C5)") == OPENXML_OK);

    // Logic, Array literals, Array-IF
    SHEET_FORMULA_REQUIRE(set_f("I1", "=IFNA(VLOOKUP(\"ZZ\",A2:C5,2,FALSE),\"Fallback\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I2", "=IFS(1=2,\"a\",2=2,\"b\",3=3,\"c\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I3", "=SWITCH(2,1,\"one\",2,\"two\",\"other\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I4", "=XOR(TRUE,FALSE,FALSE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I5", "=AND(TRUE(),NOT(FALSE()))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I6", "=SUM(COUNTIF(B2:B5,{\"East\",\"West\"}))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I7", "=SUMPRODUCT(IF(C2:C5>20,C2:C5,0))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("J1", "={1,2;3,4}", true) == OPENXML_OK);

    // Math
    SHEET_FORMULA_REQUIRE(set_f("I8", "=ROUNDUP(3.141,2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I9", "=ROUNDDOWN(3.149,2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I10", "=TRUNC(3.99,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I11", "=CEILING.MATH(4.2,0.5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I12", "=FLOOR.MATH(4.8,0.5)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I13", "=SIGN(-42)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I14", "=PI()") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I15", "=EXP(0)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I16", "=LN(1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I17", "=LOG(8,2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I18", "=LOG10(1000)") == OPENXML_OK);

    // Text
    SHEET_FORMULA_REQUIRE(set_f("I19", "=MID(\"OpenXML\",5,3)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I20", "=FIND(\"X\",\"OpenXML\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I21", "=TRIM(\"  a   b  c \")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I22", "=VALUE(\"$1,234.50\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I23", "=EXACT(\"Abc\",\"abc\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I24", "=PROPER(\"hello WORLD\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I25", "=REPT(\"ha\",3)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I26", "=REPLACE(\"abcdef\",3,2,\"XY\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I27", "=TEXTJOIN(\",\",TRUE,\"a\",\"\",\"b\",\"c\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I28", "=TEXTBEFORE(\"a-b-c\",\"-\",2)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I29", "=TEXTAFTER(\"a-b-c\",\"-\",-1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("I30", "=\"a\"&\"b\"") == OPENXML_OK);

    // Date & Time
    SHEET_FORMULA_REQUIRE(set_f("L1", "=EDATE(45292,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L2", "=EOMONTH(45292,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L3", "=DATEDIF(45292,45658,\"Y\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L4", "=DAYS(45302,45292)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L5", "=NETWORKDAYS(45292,45296,A15)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L6", "=WORKDAY(45292,4)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L7", "=HOUR(TIME(13,30,45))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L8", "=MINUTE(TIME(13,30,45))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L9", "=SECOND(TIME(13,30,45))") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L10", "=TODAY()>=DATE(2024,1,1)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L11", "=NOW()>=TODAY()") == OPENXML_OK);

    // Info & Financial
    SHEET_FORMULA_REQUIRE(set_f("L12", "=ISTEXT(\"hi\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L13", "=ISLOGICAL(TRUE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L14", "=ISERR(NA())") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L15", "=ISNA(NA())") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L16", "=TYPE(\"hi\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L17", "=N(TRUE)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L18", "=T(\"ok\")") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L19", "=PMT(0.05/12,12,1000)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L20", "=PV(0.05/12,12,L19)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L21", "=FV(0.05,10,0,-1000)") == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set_f("L22", "=IRR(A14:C14)") == OPENXML_OK);

    openxml_cmd_sheet_calculate_t calc{};
    calc.hdr.struct_size = sizeof(calc);
    calc.present_bits[0] = (1u << 0);
    calc.sheet_locator = str("Main");
    SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

    const std::string xml = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
    auto cell_v_from_xml = [](const std::string& ws, std::string_view ref) -> std::string {
        const std::string needle = "r=\"" + std::string(ref) + "\"";
        const auto pos = ws.find(needle);
        if (pos == std::string::npos) return {};
        const auto end = ws.find("</c>", pos);
        if (end == std::string::npos) return {};
        const std::string_view chunk(ws.data() + pos, end - pos);
        if (const auto vs = chunk.find("<v>"); vs != std::string_view::npos) {
            const auto ve = chunk.find("</v>", vs + 3);
            if (ve != std::string_view::npos) return std::string(chunk.substr(vs + 3, ve - vs - 3));
        }
        return {};
    };
    auto near_d = [](const std::string& s, double exp, double tol = 1e-5) {
        char* end = nullptr;
        const double v = std::strtod(s.c_str(), &end);
        return end && *end == '\0' && std::fabs(v - exp) <= tol;
    };

    // Lookup & Ref
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F1") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F2") == "M");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F3") == "#N/A");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F4") == "200");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F5") == "3");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F6") == "b");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F7") == "6");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F8") == "4");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F9") == "3");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "G1") == "40");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "G2") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "G4") == "10");

    // Conditional & Stats
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F10") == "40");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F11") == "20");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F12") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F13") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F14") == "10");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F15") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F16") == "25");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F17") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F18") == "20");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F19") == "2");
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "F20"), std::sqrt(125.0), 1e-6));
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "F21"), 500.0 / 3.0, 1e-6));
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F22") == "100");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "F23") == "25");

    // Logic, Array literals, Array-IF
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I1") == "Fallback");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I2") == "b");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I3") == "two");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I4") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I5") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I6") == "3");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I7") == "70");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "J1") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "K1") == "2");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "J2") == "3");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "K2") == "4");

    // Math
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I8") == "3.15");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I9") == "3.14");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I10") == "3.9");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I11") == "4.5");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I12") == "4.5");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I13") == "-1");
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "I14"), 3.141592653589793, 1e-6));
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I15") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I16") == "0");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I17") == "3");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I18") == "3");

    // Text
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I19") == "XML");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I20") == "5");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I21") == "a b c");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I22") == "1234.5");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I23") == "0");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I24") == "Hello World");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I25") == "hahaha");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I26") == "abXYef");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I27") == "a,b,c");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I28") == "a-b");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I29") == "c");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "I30") == "ab");

    // Date & Time
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L1") == "45323");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L2") == "45351");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L3") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L4") == "10");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L5") == "4");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L6") == "45296");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L7") == "13");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L8") == "30");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L9") == "45");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L10") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L11") == "1");

    // Info & Financial
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L12") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L13") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L14") == "0");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L15") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L16") == "2");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L17") == "1");
    SHEET_FORMULA_REQUIRE(cell_v_from_xml(xml, "L18") == "ok");
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "L19"), -85.6074817884673, 1e-5));
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "L20"), 1000.0, 1e-4));
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "L21"), 1628.894626777442, 1e-4));
    SHEET_FORMULA_REQUIRE(near_d(cell_v_from_xml(xml, "L22"), 0.1306623862918075, 1e-6));

    // Verify RenderView XML entity unescaping for SheetRenderCell::formula (I30 = "a"&"b").
    {
        openxml_view_t* view{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_sheet_render_query_t q{};
        q.hdr.struct_size = sizeof(q);
        q.present_bits[0] = 1u | 2u | 4u | 8u | 16u;
        q.sheet_locator = str("Main");
        q.start_row0 = 29;
        q.max_rows = 1;
        q.start_col0 = 8;
        q.max_cols = 1;
        openxml_result_t* res{};
        SHEET_FORMULA_REQUIRE(openxml_view_project_sheet_values(view, &q, &res, nullptr) == OPENXML_OK);
        const auto* sv = openxml_result_as_sheet_values(res);
        SHEET_FORMULA_REQUIRE(sv && sv->cells.len == 1);
        const auto* cell = openxml_sheet_values_cell_at(sv, 0);
        SHEET_FORMULA_REQUIRE(cell != nullptr);
        const std::string f_str(cell->formula.ptr, cell->formula.byte_len);
        SHEET_FORMULA_REQUIRE(f_str == "\"a\"&\"b\"");
        openxml_result_release(res);
    }

    return 0;
}

int test_formula_depth_cycles_and_sst(openxml_env_t* env) {
    auto get_rev = [](openxml_doc_t* d) {
        uint32_t st{};
        uint64_t rv{};
        openxml_doc_state(d, &st, &rv);
        return rv;
    };
    auto make_wb = [](std::string_view wb_extra, std::string_view s1_body, std::string_view s2_body = {},
                      std::string_view sst_uri = {}, std::string_view sst_target = {}, std::string_view sst_xml = {}) {
        std::string ct =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
            "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>";
        if (!s2_body.empty()) {
            ct += "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>";
        }
        if (!sst_uri.empty()) {
            ct += "<Override PartName=\"/" + std::string(sst_uri) + "\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>";
        }
        ct += "</Types>";
        const std::string rels =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
            "</Relationships>";
        std::string sheets = "<sheet name=\"S1\" sheetId=\"1\" r:id=\"rId1\"/>";
        if (!s2_body.empty()) sheets += "<sheet name=\"S2\" sheetId=\"2\" r:id=\"rId2\"/>";
        const std::string wb =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<sheets>" + sheets + "</sheets>" + std::string(wb_extra) + "</workbook>";
        std::string wb_rels =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>";
        if (!s2_body.empty()) {
            wb_rels += "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>";
        }
        if (!sst_target.empty()) {
            wb_rels += "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"" + std::string(sst_target) + "\"/>";
        }
        wb_rels += "</Relationships>";
        std::vector<ZipEntry> entries = {
            {"[Content_Types].xml", ct},
            {"_rels/.rels", rels},
            {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", wb_rels},
            {"xl/worksheets/sheet1.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>" +
             std::string(s1_body) + "</sheetData></worksheet>"},
        };
        if (!s2_body.empty()) {
            entries.push_back({"xl/worksheets/sheet2.xml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><sheetData>" +
                std::string(s2_body) + "</sheetData></worksheet>"});
        }
        if (!sst_uri.empty() && !sst_xml.empty()) {
            entries.push_back({std::string(sst_uri), std::string(sst_xml)});
        }
        return build_zip(entries);
    };

    // 1. Mutually recursive defined names -> #CYCLE!
    {
        const std::string z = make_wb(
            "<definedNames><definedName name=\"NameA\">NameB+1</definedName><definedName name=\"NameB\">NameA+1</definedName></definedNames>",
            "<row r=\"1\"><c r=\"A1\"><f>NameA</f></c></row>");
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("#CYCLE!") != std::string::npos);
    }

    // 2. Long iterative unary sign chain (2,000 '-' -> 7) and step limit check.
    {
        const std::string unary_2000 = std::string(2000, '-') + "7";
        const std::string z = make_wb({}, "<row r=\"1\"><c r=\"A1\"><f>" + unary_2000 + "</f><v>99</v></c></row>");
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("<v>7</v>") != std::string::npos);

        // Tight max_evaluation_steps rejects without changing cache or revision.
        const uint64_t rev0 = get_rev(doc.get());
        calc.present_bits[0] = UINT64_C(1) << 2;
        calc.max_evaluation_steps = 500;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_ERR_SECURITY_LIMIT);
        SHEET_FORMULA_REQUIRE(get_rev(doc.get()) == rev0);
    }

    // 3. Deep nested parentheses (depth 300) -> OPENXML_ERR_SECURITY_LIMIT, revision & old <v> intact.
    {
        const std::string expr = std::string(300, '(') + "42" + std::string(300, ')');
        const std::string z = make_wb({}, "<row r=\"1\"><c r=\"A1\"><f>" + expr + "</f><v>123</v></c></row>");
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        const uint64_t rev0 = get_rev(doc.get());
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_ERR_SECURITY_LIMIT);
        SHEET_FORMULA_REQUIRE(get_rev(doc.get()) == rev0);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("<v>123</v>") != std::string::npos);
    }

    // 4. Acyclic cross-sheet chain (80 cells across S1/S2).
    {
        std::string s1 = "<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>";
        std::string s2;
        for (int r = 2; r <= 40; ++r) {
            s1 += "<row r=\"" + std::to_string(r) + "\"><c r=\"A" + std::to_string(r) + "\"><f>A" + std::to_string(r - 1) + "+1</f></c></row>";
        }
        s2 += "<row r=\"1\"><c r=\"A1\"><f>S1!A40+1</f></c></row>";
        for (int r = 2; r <= 40; ++r) {
            s2 += "<row r=\"" + std::to_string(r) + "\"><c r=\"A" + std::to_string(r) + "\"><f>A" + std::to_string(r - 1) + "+1</f></c></row>";
        }
        const std::string z = make_wb({}, s1, s2);
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet2.xml").find("<v>80</v>") != std::string::npos);
    }

    // 5a. No SST & no t="s" succeeds.
    {
        const std::string z = make_wb({}, "<row r=\"1\"><c r=\"A1\"><f>2+3</f></c></row>");
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("<v>5</v>") != std::string::npos);
    }

    // 5b. Non-default SST rel target xl/customStrings.xml + legitimate empty <si><t></t></si>.
    {
        const std::string sst =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"2\" uniqueCount=\"2\">"
            "<si><t>hello</t></si><si><t></t></si></sst>";
        const std::string z = make_wb({},
            "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\"><f>A1&amp;\"!\"</f></c></row>"
            "<row r=\"2\"><c r=\"A2\" t=\"s\"><v>1</v></c><c r=\"B2\"><f>LEN(A2)</f></c></row>",
            {}, "xl/customStrings.xml", "customStrings.xml", sst);
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        const std::string out_s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(out_s1.find("<v>hello!</v>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(out_s1.find("r=\"B2\"><f>LEN(A2)</f><v>0</v></c>") != std::string::npos);
    }

    // 5c. Out-of-bounds t="s" index rejects without changing revision or cached XML.
    {
        const std::string sst =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"1\" uniqueCount=\"1\">"
            "<si><t>only0</t></si></sst>";
        const std::string z = make_wb({},
            "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>99</v></c><c r=\"B1\"><f>A1&amp;\"!\"</f><v>old</v></c></row>",
            {}, "xl/sharedStrings.xml", "sharedStrings.xml", sst);
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, z, doc) == OPENXML_OK);
        const uint64_t rev0 = get_rev(doc.get());
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) != OPENXML_OK);
        SHEET_FORMULA_REQUIRE(get_rev(doc.get()) == rev0);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("<v>old</v>") != std::string::npos);
    }

    // 5d. Tight staging budget failing mid-SST-parse returns BUDGET_EXCEEDED with state intact.
    {
        std::string sst =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"200\" uniqueCount=\"200\">";
        for (int i = 0; i < 200; ++i) sst += "<si><t>item_" + std::to_string(i) + "_" + std::string(120, 'x') + "</t></si>";
        sst += "</sst>";
        const std::string z = make_wb({},
            "<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\"><f>LEN(A1)</f><v>77</v></c></row>",
            {}, "xl/sharedStrings.xml", "sharedStrings.xml", sst);
        openxml_env_options_t eopts{};
        eopts.hdr.struct_size = sizeof(eopts);
        eopts.present_bits[0] = UINT64_C(1) << OPENXML_BUDGET_STAGING;
        eopts.staging = 8192u;
        openxml_env_t* tenv{};
        SHEET_FORMULA_REQUIRE(openxml_env_create(&eopts, &tenv) == OPENXML_OK);
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(tenv, z, doc) == OPENXML_OK);
            const uint64_t rev0 = get_rev(doc.get());
            openxml_cmd_sheet_calculate_t calc{};
            calc.hdr.struct_size = sizeof(calc);
            openxml_edit_receipt_t rc{};
            const int32_t r = openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr);
            SHEET_FORMULA_REQUIRE(r == OPENXML_ERR_BUDGET_EXCEEDED);
            SHEET_FORMULA_REQUIRE(get_rev(doc.get()) == rev0);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("<v>77</v>") != std::string::npos);
        }
        SHEET_FORMULA_REQUIRE(openxml_env_destroy(tenv) == OPENXML_OK);
    }
    return 0;
}

int test_sparse_spill_cleanup_and_lazy_calc(openxml_env_t* env) {
    // 1. Dynamic array anchor with huge declared sparse ref (A1:CV100000 = 10M cells).
    {
        std::vector<ZipEntry> z = {
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
             R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
             R"(<Default Extension="xml" ContentType="application/xml"/>)"
             R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
             R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
             R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
             R"(</Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
             R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
             R"(</Relationships>)"},
            {"xl/workbook.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="S1" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
            {"xl/_rels/workbook.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
             R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
             R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
             R"(</Relationships>)"},
            {"xl/styles.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><cellXfs count="2"><xf/><xf/></cellXfs></styleSheet>)"},
            {"xl/worksheets/sheet1.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)"
             R"(<row r="1"><c r="A1" cm="1"><f t="array" ref="A1:CV100000">42</f><v>1</v></c><c r="B1"><v>2</v></c><c r="C1"><f>99</f><v>99</v></c></row>)"
             R"(<row r="2"><c r="A2" s="1"><v>3</v></c></row>)"
             R"(<row r="50000"><c r="A50000"><v>4</v></c></row>)"
             R"(</sheetData></worksheet>)"},
        };
        const std::string zip = build_zip(z);
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, zip, doc) == OPENXML_OK);

        // Pre-cancelled token must abort without mutating document.
        openxml_cancel_t* tok = nullptr;
        SHEET_FORMULA_REQUIRE(openxml_cancel_create(env, &tok) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(openxml_cancel_request(tok) == OPENXML_OK);
        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec_cancelable(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE,
                                            &calc, &rc, nullptr, tok) == OPENXML_ERR_CANCELLED);
        openxml_cancel_release(tok);

        // Normal calc transitions sparse 10M spill to scalar 42: A2 keeps style but drops value;
        // B1 and A50000 are removed; C1 formula is untouched.
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);
        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("r=\"A1\"><f>42</f><v>42</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"A2\" s=\"1\"/>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"B1\"") == std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"A50000\"") == std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"C1\"><f>99</f><v>99</v></c>") != std::string::npos);
    }

    // 2. 20-sheet workbook with shared strings, pre-parsed target filter with duplicates,
    //    unknown-function cache preservation, and lazy cross-sheet / defined-name resolution.
    {
        constexpr int kSheets = 20;
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>)";
        std::string wb =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets>)";
        std::string rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
        for (int i = 1; i <= kSheets; ++i) {
            ct += R"(<Override PartName="/xl/worksheets/sheet)" + std::to_string(i) +
                  R"(.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)";
            wb += R"(<sheet name="Sheet)" + std::to_string(i) + R"(" sheetId=")" + std::to_string(i) +
                  R"(" r:id="rId)" + std::to_string(i) + R"("/>)";
            rels += R"(<Relationship Id="rId)" + std::to_string(i) +
                    R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet)" +
                    std::to_string(i) + R"(.xml"/>)";
        }
        wb += R"(</sheets><definedNames><definedName name="NamedTen">Sheet10!$B$2</definedName></definedNames></workbook>)";
        rels += R"(<Relationship Id="rIdSst" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings" Target="sharedStrings.xml"/></Relationships>)";
        ct += "</Types>";

        std::string sst =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count="2" uniqueCount="2"><si><t>hello</t></si><si><t>world</t></si></sst>)";

        std::vector<ZipEntry> z = {
            {"[Content_Types].xml", ct},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"},
            {"xl/workbook.xml", wb},
            {"xl/_rels/workbook.xml.rels", rels},
            {"xl/sharedStrings.xml", sst},
        };
        for (int i = 1; i <= kSheets; ++i) {
            std::string body;
            if (i == 1) {
                body = R"(<row r="1"><c r="A1" t="s"><v>0</v></c><c r="B1"><f>LEN(A1)</f><v>0</v></c><c r="C1"><f>UNKNOWNFN(1)</f><v>777</v></c><c r="D1"><f>Sheet5!A1+NamedTen</f><v>0</v></c></row>)";
                for (int r = 2; r <= 26; ++r) {
                    body += "<row r=\"" + std::to_string(r) + "\"><c r=\"B" + std::to_string(r) +
                            "\"><f>" + std::to_string(r * 10) + "</f><v>0</v></c></row>";
                }
            } else if (i == 5) {
                body = R"(<row r="1"><c r="A1"><v>12</v></c></row>)";
            } else if (i == 10) {
                body = R"(<row r="2"><c r="B2"><v>30</v></c></row>)";
            } else {
                body = R"(<row r="1"><c r="A1" t="s"><v>1</v></c><c r="B1"><f>LEN(A1)</f><v>0</v></c></row>)";
            }
            z.push_back({"xl/worksheets/sheet" + std::to_string(i) + ".xml",
                         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)" +
                         body + "</sheetData></worksheet>"});
        }
        const std::string zip = build_zip(z);
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, zip, doc) == OPENXML_OK);

        // Single-sheet targeted calc with 28 entries including duplicates.
        std::vector<std::string> refs = {"B1", "B1", "C1", "D1"};
        for (int r = 2; r <= 25; ++r) refs.push_back("B" + std::to_string(r));
        std::vector<openxml_value_node_t> nodes;
        std::string pool;
        openxml_value_node_t root{};
        root.parent_idx = UINT32_MAX;
        root.kind = OPENXML_VALUE_KIND_ARRAY;
        nodes.push_back(root);
        for (const auto& s : refs) {
            openxml_value_node_t n{};
            n.parent_idx = 0;
            n.kind = OPENXML_VALUE_KIND_TEXT;
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(s.size());
            pool.append(s);
            nodes.push_back(n);
        }
        openxml_value_tree_t cells_tree{};
        cells_tree.hdr.struct_size = sizeof(cells_tree);
        cells_tree.nodes = {nodes.data(), static_cast<uint32_t>(nodes.size()), static_cast<uint32_t>(sizeof(openxml_value_node_t))};
        cells_tree.utf8_pool = str(pool);

        openxml_cmd_sheet_calculate_t calc{};
        calc.hdr.struct_size = sizeof(calc);
        calc.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        calc.sheet_locator = str("Sheet1");
        calc.cells = &cells_tree;
        openxml_edit_receipt_t rc{};
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc, &rc, nullptr) == OPENXML_OK);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("r=\"B1\"><f>LEN(A1)</f><v>5</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"C1\"><f>UNKNOWNFN(1)</f><v>777</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"D1\"><f>Sheet5!A1+NamedTen</f><v>42</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"B25\"><f>250</f><v>250</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("r=\"B26\"><f>260</f><v>0</v></c>") != std::string::npos);
        // Sheet2 was not targeted so remains untouched.
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet2.xml").find("<v>0</v>") != std::string::npos);

        // Whole-workbook calc updates remaining sheets as well.
        openxml_cmd_sheet_calculate_t calc_all{};
        calc_all.hdr.struct_size = sizeof(calc_all);
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &calc_all, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet1.xml").find("r=\"B26\"><f>260</f><v>260</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet2.xml").find("r=\"B1\"><f>LEN(A1)</f><v>5</v></c>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/worksheets/sheet20.xml").find("r=\"B1\"><f>LEN(A1)</f><v>5</v></c>") != std::string::npos);
    }
    return 0;
}

} // namespace sheet_formula_tests

#endif // OPENXML_ENABLE_SHEET
