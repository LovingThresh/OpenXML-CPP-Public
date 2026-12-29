/**
 * @file SheetFormulas.cpp
 * @brief Formula edits, replay and protocol parity, and the formula test entry point.
 */

#if OPENXML_ENABLE_SHEET

#include "SheetFormulaSupport.hpp"
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

namespace sheet_formula_tests {

int test_formula_index_tail(openxml_env_t* env) {
    // The fixture has 13 cells. Load exactly 100, append one and then
    // overwrite the last original coordinate in the same model.
    std::string rows;
    for (int i = 7; i <= 91; ++i) {
        const auto n = std::to_string(i);
        rows += "<row r=\"" + n + "\"><c r=\"A" + n + "\"><v>" + n + "</v></c>";
        if (i == 89) rows += R"(<c r="C89"><f>A89+1</f></c>)";
        if (i == 91) rows += R"(<c r="C91"><v>999</v></c>)";
        rows += "</row>";
    }
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, make_formula_workbook_xlsx(rows), doc) == OPENXML_OK);
    openxml_cmd_sheet_fill_formula_down_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = 3u;
    req.sheet_locator = str("Main");
    req.source = str("C89");
    req.count = 2;
    openxml_edit_receipt_t receipt{};
    SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN,
                             &req, &receipt, nullptr) == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(receipt.changed == 2);
    openxml_blob_lease_t* lease{};
    SHEET_FORMULA_REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
    const void* ptr{};
    uint64_t len{};
    SHEET_FORMULA_REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
    DocGuard reopened;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, std::string(static_cast<const char*>(ptr), static_cast<size_t>(len)), reopened) == OPENXML_OK);
    openxml_blob_release(lease);
    const auto xml = read_part_xml(reopened.get(), "xl/worksheets/sheet1.xml");
    SHEET_FORMULA_REQUIRE(xml.contains("A90+1") && xml.contains("A91+1"));
    SHEET_FORMULA_REQUIRE(xml.contains("r=\"C91\"") && xml.find("r=\"C91\"") == xml.rfind("r=\"C91\""));
    SHEET_FORMULA_REQUIRE(!xml.contains("<v>999</v>"));
    return 0;
}

int test_set_fill_defined_names_and_calculate(openxml_env_t* env) {
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, make_formula_workbook_xlsx(), doc) == OPENXML_OK);
    openxml_edit_receipt_t rc{};

    // 1. Define workbook-scoped and sheet-scoped names
    {
        openxml_cmd_sheet_manage_defined_names_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.name = str("TaxRate");
        req.formula = str("=0.15");
        req.action = OPENXML_SHEET_ACTION_MANAGE_DEFINED_NAMES_DEFINE;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 1);

        // Sheet-scoped hidden defined name
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3);
        req.name = str("LocalFactor");
        req.formula = str("=2");
        req.sheet_scope = str("Main");
        req.hidden = OPENXML_TRIBOOL_YES;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 1);

        // Resolve existing name
        openxml_cmd_sheet_manage_defined_names_t res_req{};
        res_req.hdr.struct_size = sizeof(res_req);
        res_req.present_bits[0] = (1u << 2);
        res_req.name = str("TaxRate");
        res_req.action = OPENXML_SHEET_ACTION_MANAGE_DEFINED_NAMES_RESOLVE;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, &res_req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 1);

        // Resolve missing name
        res_req.name = str("MissingName");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, &res_req, &rc, nullptr) == OPENXML_ERR_STALE_LOCATOR);

        // Invalid name rejected
        req.name = str("123Invalid");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES, &req, &rc, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        const std::string wb = read_part_xml(doc.get(), "xl/workbook.xml");
        SHEET_FORMULA_REQUIRE(wb.find("name=\"TaxRate\"") != std::string::npos);
        SHEET_FORMULA_REQUIRE(wb.find("name=\"LocalFactor\"") != std::string::npos);
        SHEET_FORMULA_REQUIRE(wb.find("localSheetId=\"0\"") != std::string::npos);
        SHEET_FORMULA_REQUIRE(wb.find("hidden=\"1\"") != std::string::npos);
    }

    // 2. Set normal formula with cached scalar value in C1: =A1+$B$1
    {
        openxml_value_node_t cv_node{};
        cv_node.parent_idx = UINT32_MAX;
        cv_node.kind = OPENXML_VALUE_KIND_INTEGER;
        cv_node.integer_value = 999;
        openxml_value_tree_t cv_tree{};
        cv_tree.hdr.struct_size = sizeof(cv_tree);
        cv_tree.nodes.ptr = &cv_node;
        cv_tree.nodes.len = 1;
        cv_tree.nodes.elem_stride = sizeof(cv_node);

        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3);
        req.sheet_locator = str("Main");
        req.cell = str("C1");
        req.formula = str("=A1+$B$1");
        req.cached_value = &cv_tree;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 1);
    }

    // 3. Fill formula down from C1 with count=2 (C2, C3), then until_row0=4 (Excel row 5 -> C4, C5)
    {
        openxml_cmd_sheet_fill_formula_down_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1);
        req.sheet_locator = str("Main");
        req.source = str("C1");
        req.count = 2;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 2);

        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.source = str("C3");
        req.until_row0 = 4;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed == 2);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("A2+$B$1") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("A5+$B$1") != std::string::npos);
    }

    // 4. Set cross-sheet & defined-name formula in D1: =SUM(C1:C5)+Rates!A1*TaxRate*LocalFactor
    //    C1..C5 = 15, 25, 35, 45, 55 -> SUM = 175
    //    Rates!A1 * TaxRate * LocalFactor = 100 * 0.15 * 2 = 30 -> Total = 205
    {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.sheet_locator = str("Main");
        req.cell = str("D1");
        req.formula = str("=SUM(C1:C5)+Rates!A1*TaxRate*LocalFactor");
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr) == OPENXML_OK);
    }

    // 5. Calculate workbook
    {
        openxml_cmd_sheet_calculate_t req{};
        req.hdr.struct_size = sizeof(req);
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &req, &rc, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(rc.changed >= 6);

        const std::string s1 = read_part_xml(doc.get(), "xl/worksheets/sheet1.xml");
        SHEET_FORMULA_REQUIRE(s1.find("<v>15</v>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("<v>55</v>") != std::string::npos);
        SHEET_FORMULA_REQUIRE(s1.find("<v>205</v>") != std::string::npos);
    }

    // 6. Inspect formula: PRECEDENTS, DEPENDENTS, A1_TO_R1C1, R1C1_TO_A1
    {
        InspectSnapshot snap;
        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "C2", OPENXML_SHEET_ACTION_INSPECT_FORMULA_PRECEDENTS, {}, snap) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(snap.refs.size() >= 2);

        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "A2", OPENXML_SHEET_ACTION_INSPECT_FORMULA_DEPENDENTS, {}, snap) == OPENXML_OK);
        bool found_c2 = false;
        for (const auto& r : snap.refs) {
            if (r == "C2") found_c2 = true;
        }
        SHEET_FORMULA_REQUIRE(found_c2);

        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "C2", OPENXML_SHEET_ACTION_INSPECT_FORMULA_A1_TO_R1C1, {}, snap) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(!snap.converted.empty());
        SHEET_FORMULA_REQUIRE(snap.converted.find("RC[-2]") != std::string::npos);
        SHEET_FORMULA_REQUIRE(snap.converted.find("R1C2") != std::string::npos);

        const std::string r1c1 = snap.converted;
        SHEET_FORMULA_REQUIRE(inspect_formula_cmd(doc.get(), "Main", "C2", OPENXML_SHEET_ACTION_INSPECT_FORMULA_R1C1_TO_A1, r1c1, snap) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(snap.converted.find("A2") != std::string::npos);
        SHEET_FORMULA_REQUIRE(snap.converted.find("$B$1") != std::string::npos);
    }

    return 0;
}

int test_formula_invalidation_paths(openxml_env_t* env) {
    constexpr auto main_uri = "xl/worksheets/sheet1.xml";
    constexpr auto rates_uri = "xl/worksheets/sheet2.xml";
    const auto zip = make_formula_workbook_xlsx(
        R"(<row r="7"><c r="A7"><f>Rates!B2*2</f><v>22</v></c><c r="B7"><f>A1+5</f><v>15</v></c></row>)", true);
    auto project = [](openxml_view_t* view, bool cached) {
        openxml_sheet_render_query_t query{};
        openxml_sheet_render_query_init(&query);
        openxml_sheet_render_query_set_sheet(&query, str("Rates"));
        openxml_result_t* result{};
        SHEET_FORMULA_REQUIRE(openxml_view_project_sheet_values(view, &query, &result, nullptr) == OPENXML_OK);
        const auto* values = openxml_result_as_sheet_values(result);
        SHEET_FORMULA_REQUIRE(values && values->cells.len == 5);
        const auto* a2 = openxml_sheet_values_cell_at(values, 2);
        SHEET_FORMULA_REQUIRE(a2 && a2->kind == OPENXML_CELL_VALUE_KIND_FORMULA &&
                std::string_view(a2->formula.ptr, a2->formula.byte_len) == "Main!A1+1");
        SHEET_FORMULA_REQUIRE(a2->number_value == (cached ? 11.0 : 0.0) && a2->text.byte_len == (cached ? 2u : 0u));
        openxml_result_release(result);
        return 0;
    };
    enum class Path { Package, Transaction, Matrix };
    for (auto path : {Path::Package, Path::Transaction, Path::Matrix}) {
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, zip, doc) == OPENXML_OK);
        openxml_view_t* pin{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &pin) == OPENXML_OK);
        openxml::fluent::View old(pin, openxml_view_release);
        uint32_t state{};
        uint64_t before{}, after{};
        SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &state, &before) == OPENXML_OK);
        auto xml = read_part_xml(doc.get(), main_uri);
        xml.replace(xml.find("<v>10</v>"), 9, "<v>19</v>");
        openxml_edit_receipt_t receipt{};
        if (path == Path::Package) {
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str("/xl/worksheets/sheet1.xml");
            req.xml = str(xml);
            req.present_bits[0] = 1u << 2;
            req.validate = OPENXML_TRIBOOL_YES;
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(receipt.revision == before + 1);
        } else if (path == Path::Transaction) {
            openxml_tx_t* tx{};
            SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
            const auto uri = str(main_uri), body = str(xml);
            uint64_t mark{}, candidate{};
            SHEET_FORMULA_REQUIRE(openxml_tx_savepoint(tx, &mark) == OPENXML_OK);
            auto other = xml;
            other.replace(other.find("<v>5</v>"), 8, "<v>6</v>");
            const auto discarded = str(other);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &discarded, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_rollback_to(tx, mark) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &body, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_publish(tx, candidate) == OPENXML_OK);
            openxml_tx_release(tx);
        } else {
            openxml_cell_value_t value{};
            value.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
            value.number_val = 19;
            openxml_sheet_matrix_write_req_t req{};
            req.hdr.struct_size = sizeof(req);
            req.sheet_locator = str("Main");
            req.row_count = req.col_count = 1;
            req.cells.ptr = &value;
            req.cells.len = 1;
            req.cells.elem_stride = sizeof(value);
            openxml_matrix_write_receipt_t rc{};
            SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &req, &rc, nullptr) == OPENXML_OK);
        }
        SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &state, &after) == OPENXML_OK && after == before + 1);
        const auto rates = read_part_xml(doc.get(), rates_uri);
        const auto main = read_part_xml(doc.get(), main_uri);
        SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!A1+1</f></c>") && rates.contains("<f>SUM(A2:A3)</f></c>"));
        SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!B1+2</f><v>7</v>"));
        SHEET_FORMULA_REQUIRE(main.contains("<v>19</v>") && main.contains("<f>Rates!B2*2</f></c>") && main.contains("<f>A1+5</f></c>"));
        SHEET_FORMULA_REQUIRE(project(old.get(), true) == 0);
        openxml_view_t* current{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &current) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(project(current, false) == 0);
        openxml_view_release(current);
        openxml_cmd_sheet_copy_range_t copy{};
        copy.hdr.struct_size = sizeof(copy);
        copy.present_bits[0] = 7;
        copy.sheet_locator = str("Rates");
        copy.source = str("B2");
        copy.destination = str("A1");
        copy.copy_values = OPENXML_TRIBOOL_YES;
        copy.copy_formulas = OPENXML_TRIBOOL_NO;
        SHEET_FORMULA_REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_COPY_RANGE, &copy, &receipt, nullptr) == OPENXML_ERR_TX_CONFLICT);
        SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &state, &after) == OPENXML_OK && after == before + 1);
        openxml_blob_lease_t* lease{};
        SHEET_FORMULA_REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
        const void* ptr{};
        uint64_t len{};
        SHEET_FORMULA_REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
        DocGuard reopened;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, std::string(static_cast<const char*>(ptr), static_cast<size_t>(len)), reopened) == OPENXML_OK);
        openxml_blob_release(lease);
        SHEET_FORMULA_REQUIRE(read_part_xml(reopened.get(), main_uri) == main && read_part_xml(reopened.get(), rates_uri) == rates);
        SHEET_FORMULA_REQUIRE(read_part_xml(reopened.get(), "xl/workbook.xml").contains("fullCalcOnLoad=\"1\""));
        SHEET_FORMULA_REQUIRE(read_part_xml(reopened.get(), "xl/calcChain.xml").contains("r=\"A2\""));
    }
    return 0;
}

int test_formula_replay_and_failures() {
    constexpr auto main_uri = "xl/worksheets/sheet1.xml";
    constexpr auto rates_uri = "xl/worksheets/sheet2.xml";
    constexpr auto wb_uri = "xl/workbook.xml";
    constexpr auto sst_uri = "xl/sharedStrings.xml";
    constexpr auto chain_uri = "xl/calcChain.xml";

    const auto zip = make_formula_workbook_xlsx(
        R"(<row r="7"><c r="A7"><f>Rates!B2*2</f><v>22</v></c><c r="B7"><f>A1+5</f><v>15</v></c></row>)", true);

    auto make_sst_zip = [&]() {
        auto s1 = std::string(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<dimension ref=\"A1:D7\"/>"
            "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
            "<sheetData>"
            "<row r=\"1\"><c r=\"A1\"><v>10</v></c><c r=\"B1\"><v>5</v></c><c r=\"D1\" t=\"s\"><v>0</v></c></row>"
            "<row r=\"2\"><c r=\"A2\"><v>20</v></c><c r=\"B2\"><v>2</v></c></row>"
            "<row r=\"7\"><c r=\"A7\"><f>Rates!B2*2</f><v>22</v></c><c r=\"B7\"><f>A1+5</f><v>15</v></c><c r=\"C7\"><f>LEN(D1)</f><v>5</v></c></row>"
            "</sheetData></worksheet>");
        auto s2 = std::string(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<dimension ref=\"A1:C2\"/>"
            "<sheetViews><sheetView workbookViewId=\"0\"/></sheetViews>"
            "<sheetData>"
            "<row r=\"1\"><c r=\"A1\"><v>100</v></c><c r=\"B1\"><v>200</v></c></row>"
            "<row r=\"2\"><c r=\"A2\"><f>Main!A1+1</f><v>11</v></c>"
            "<c r=\"B2\"><f>SUM(A2:A3)</f><v>11</v></c>"
            "<c r=\"C2\"><f>Main!B1+2</f><v>7</v></c></row>"
            "</sheetData></worksheet>");
        auto wb = std::string(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<bookViews><workbookView activeTab=\"0\"/></bookViews>"
            "<sheets><sheet name=\"Main\" sheetId=\"1\" r:id=\"rId1\"/>"
            "<sheet name=\"Rates\" sheetId=\"2\" r:id=\"rId2\"/></sheets>"
            "<calcPr calcId=\"191029\" calcMode=\"auto\"/>"
            "</workbook>");
        return build_zip({
            {"[Content_Types].xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
             "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
             "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
             "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
             "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
             "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
             "<Override PartName=\"/xl/sharedStrings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml\"/>"
             "<Override PartName=\"/xl/calcChain.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.calcChain+xml\"/>"
             "</Types>"},
            {"_rels/.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
             "</Relationships>"},
            {wb_uri, wb},
            {"xl/_rels/workbook.xml.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
             "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
             "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/calcChain\" Target=\"calcChain.xml\"/>"
             "<Relationship Id=\"rId4\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings\" Target=\"sharedStrings.xml\"/>"
             "</Relationships>"},
            {main_uri, s1},
            {rates_uri, s2},
            {sst_uri,
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"1\" uniqueCount=\"1\">"
             "<si><t>alpha</t></si></sst>"},
            {chain_uri,
             R"(<calcChain xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><c r="A2" i="2"/><c r="B2"/></calcChain>)"},
        });
    };

    auto assert_replay_matches = [](openxml_doc_t* source, bool check_sst) {
        openxml_doc_t* raw_replayed{};
        SHEET_FORMULA_REQUIRE(openxml_doc_replay(source, &raw_replayed) == OPENXML_OK && raw_replayed);
        DocGuard replayed{raw_replayed};
        uint32_t st1{}, st2{};
        uint64_t r1{}, r2{};
        SHEET_FORMULA_REQUIRE(openxml_doc_state(source, &st1, &r1) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(openxml_doc_state(replayed.get(), &st2, &r2) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(st2 == OPENXML_DOC_STATE_READY && r1 == r2);
        SHEET_FORMULA_REQUIRE(read_part_xml(replayed.get(), main_uri) == read_part_xml(source, main_uri));
        SHEET_FORMULA_REQUIRE(read_part_xml(replayed.get(), rates_uri) == read_part_xml(source, rates_uri));
        SHEET_FORMULA_REQUIRE(read_part_xml(replayed.get(), wb_uri) == read_part_xml(source, wb_uri));
        SHEET_FORMULA_REQUIRE(read_part_xml(replayed.get(), chain_uri) == read_part_xml(source, chain_uri));
        if (check_sst) {
            SHEET_FORMULA_REQUIRE(read_part_xml(replayed.get(), sst_uri) == read_part_xml(source, sst_uri));
        }
        return 0;
    };

    auto project_rates_a2 = [](openxml_view_t* view, bool cached) {
        openxml_sheet_render_query_t query{};
        openxml_sheet_render_query_init(&query);
        openxml_sheet_render_query_set_sheet(&query, str("Rates"));
        openxml_result_t* result{};
        SHEET_FORMULA_REQUIRE(openxml_view_project_sheet_values(view, &query, &result, nullptr) == OPENXML_OK);
        const auto* values = openxml_result_as_sheet_values(result);
        SHEET_FORMULA_REQUIRE(values && values->cells.len == 5);
        const auto* a2 = openxml_sheet_values_cell_at(values, 2);
        SHEET_FORMULA_REQUIRE(a2 && a2->kind == OPENXML_CELL_VALUE_KIND_FORMULA &&
                std::string_view(a2->formula.ptr, a2->formula.byte_len) == "Main!A1+1");
        SHEET_FORMULA_REQUIRE(a2->number_value == (cached ? 11.0 : 0.0) && a2->text.byte_len == (cached ? 2u : 0u));
        openxml_result_release(result);
        return 0;
    };

    // 1. Explicit replay coverage using an isolated recording environment.
    {
        auto rec_env = openxml::fluent::environment();
        SHEET_FORMULA_REQUIRE(rec_env);
        SHEET_FORMULA_REQUIRE(openxml_env_record(rec_env->get(), 1u) == OPENXML_OK);

        // (a) Package write_part_xml replay
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), zip, doc) == OPENXML_OK);
            auto xml = read_part_xml(doc.get(), main_uri);
            xml.replace(xml.find("<v>10</v>"), 9, "<v>19</v>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str("/xl/worksheets/sheet1.xml");
            req.xml = str(xml);
            req.present_bits[0] = 1u << 2;
            req.validate = OPENXML_TRIBOOL_YES;
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), rates_uri).contains("<f>Main!A1+1</f></c>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), rates_uri).contains("<f>SUM(A2:A3)</f></c>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), rates_uri).contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), false));
        }

        // (b) Transaction write_xml with savepoint + rollback_to + prepare + publish replay
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), zip, doc) == OPENXML_OK);
            auto xml = read_part_xml(doc.get(), main_uri);
            auto discarded_xml = xml;
            discarded_xml.replace(discarded_xml.find("<v>5</v>"), 8, "<v>6</v>");
            xml.replace(xml.find("<v>10</v>"), 9, "<v>19</v>");
            openxml_tx_t* tx{};
            SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
            const auto uri = str(main_uri), bad = str(discarded_xml), good = str(xml);
            uint64_t mark{}, candidate{};
            SHEET_FORMULA_REQUIRE(openxml_tx_savepoint(tx, &mark) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &bad, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_rollback_to(tx, mark) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &good, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_publish(tx, candidate) == OPENXML_OK);
            openxml_tx_release(tx);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), rates_uri).contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), false));
        }

        // (c) Global invalidation via manage_defined_names
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), zip, doc) == OPENXML_OK);
            openxml_cmd_sheet_manage_defined_names_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 0) | (1u << 2);
            req.name = str("TaxRate2");
            req.formula = str("0.25");
            req.action = OPENXML_SHEET_ACTION_MANAGE_DEFINED_NAMES_DEFINE;
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_sheet_formulas_manage_defined_names(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates = read_part_xml(doc.get(), rates_uri);
            const auto main = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!A1+1</f></c>") && rates.contains("<f>SUM(A2:A3)</f></c>") &&
                    rates.contains("<f>Main!B1+2</f></c>"));
            SHEET_FORMULA_REQUIRE(main.contains("<f>Rates!B2*2</f></c>") && main.contains("<f>A1+5</f></c>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), false));
        }

        // (d) Global invalidation via raw xl/workbook.xml replacement
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), zip, doc) == OPENXML_OK);
            auto wb = read_part_xml(doc.get(), wb_uri);
            wb.replace(wb.find("activeTab=\"0\""), 13, "activeTab=\"1\"");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(wb_uri);
            req.xml = str(wb);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates = read_part_xml(doc.get(), rates_uri);
            const auto main = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!A1+1</f></c>") && rates.contains("<f>SUM(A2:A3)</f></c>") &&
                    rates.contains("<f>Main!B1+2</f></c>"));
            SHEET_FORMULA_REQUIRE(main.contains("<f>Rates!B2*2</f></c>") && main.contains("<f>A1+5</f></c>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("activeTab=\"1\""));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), false));
        }

        // (e) Global invalidation via raw xl/sharedStrings.xml replacement
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), make_sst_zip(), doc) == OPENXML_OK);
            auto sst = read_part_xml(doc.get(), sst_uri);
            sst.replace(sst.find("<t>alpha</t>"), 12, "<t>beta</t>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(sst_uri);
            req.xml = str(sst);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates = read_part_xml(doc.get(), rates_uri);
            const auto main = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(main.contains("<f>LEN(D1)</f></c>"));
            SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!A1+1</f><v>11</v>") && rates.contains("<f>SUM(A2:A3)</f><v>11</v>") &&
                    rates.contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(main.contains("<f>Rates!B2*2</f><v>22</v>") && main.contains("<f>A1+5</f><v>15</v>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), sst_uri).contains("<t>beta</t>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), true));
        }

        // (f) Explicit tx_rollback on a recorded doc leaves replay matching unmodified state.
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(rec_env->get(), zip, doc) == OPENXML_OK);
            const auto orig_main = read_part_xml(doc.get(), main_uri);
            const auto orig_rates = read_part_xml(doc.get(), rates_uri);
            const auto orig_wb = read_part_xml(doc.get(), wb_uri);
            uint32_t st{};
            uint64_t rev0{}, rev1{};
            SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &st, &rev0) == OPENXML_OK);
            auto edited = orig_main;
            edited.replace(edited.find("<v>10</v>"), 9, "<v>99</v>");
            openxml_tx_t* tx{};
            SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
            const auto uri = str(main_uri), body = str(edited);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &body, nullptr) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_tx_rollback(tx) == OPENXML_OK);
            openxml_tx_release(tx);
            SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &st, &rev1) == OPENXML_OK &&
                    st == OPENXML_DOC_STATE_READY && rev1 == rev0);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), main_uri) == orig_main);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), rates_uri) == orig_rates);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri) == orig_wb);
            SHEET_FORMULA_REQUIRE(!assert_replay_matches(doc.get(), false));
        }
    }

    // 2. Raw worksheet diff edge cases.
    {
        auto env = openxml::fluent::environment();
        SHEET_FORMULA_REQUIRE(env);

        // (a) Non-cell raw edit and attribute-only cell edit leave formula caches intact and do not flip fullCalcOnLoad.
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(env->get(), zip, doc) == OPENXML_OK);
            auto main = read_part_xml(doc.get(), main_uri);
            const std::string target = R"(<sheetView workbookViewId="0"/>)";
            main.replace(main.find(target), target.size(), R"(<sheetView tabSelected="1" workbookViewId="0"/>)");
            const std::string cell_a1 = R"(<c r="A1">)";
            main.replace(main.find(cell_a1), cell_a1.size(), R"(<c t="n" s="1" r="A1">)");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(main_uri);
            req.xml = str(main);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates = read_part_xml(doc.get(), rates_uri);
            const auto main_after = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(rates.contains("<f>Main!A1+1</f><v>11</v>") && rates.contains("<f>SUM(A2:A3)</f><v>11</v>") &&
                    rates.contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(main_after.contains("<f>Rates!B2*2</f><v>22</v>") && main_after.contains("<f>A1+5</f><v>15</v>"));
            SHEET_FORMULA_REQUIRE(!read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
        }

        // (a2) Editing inlineStr <is> payload invalidates dependent formula caches.
        {
            const auto inline_zip = make_formula_workbook_xlsx(
                R"(<row r="7"><c r="A7"><f>LEN(H2)</f><v>7</v></c><c r="B7"><f>A1+5</f><v>15</v></c></row>)", true);
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(env->get(), inline_zip, doc) == OPENXML_OK);
            auto main = read_part_xml(doc.get(), main_uri);
            const std::string old_is = "<is><t>BLOCKER</t></is>";
            main.replace(main.find(old_is), old_is.size(), "<is><t>CHANGED</t></is>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(main_uri);
            req.xml = str(main);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto main_after = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(main_after.contains("<f>LEN(H2)</f></c>"));
            SHEET_FORMULA_REQUIRE(main_after.contains("<f>A1+5</f><v>15</v>"));
            SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), wb_uri).contains("fullCalcOnLoad=\"1\""));
        }

        // (b) Editing formula <f> while carrying old <v> strips stale <v> and invalidates dependents.
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(env->get(), zip, doc) == OPENXML_OK);
            auto rates = read_part_xml(doc.get(), rates_uri);
            rates.replace(rates.find("<f>Main!A1+1</f>"), 16, "<f>Main!A1+2</f>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(rates_uri);
            req.xml = str(rates);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates_after = read_part_xml(doc.get(), rates_uri);
            const auto main_after = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(rates_after.contains("<f>Main!A1+2</f></c>") && rates_after.contains("<f>SUM(A2:A3)</f></c>"));
            SHEET_FORMULA_REQUIRE(rates_after.contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(main_after.contains("<f>Rates!B2*2</f></c>") && main_after.contains("<f>A1+5</f><v>15</v>"));
        }

        // (c) Editing formula <f> with a newly supplied <v> preserves the new <v> and invalidates dependents.
        {
            DocGuard doc;
            SHEET_FORMULA_REQUIRE(open_zip_doc(env->get(), zip, doc) == OPENXML_OK);
            auto rates = read_part_xml(doc.get(), rates_uri);
            const std::string old_cell = "<f>Main!A1+1</f><v>11</v>";
            rates.replace(rates.find(old_cell), old_cell.size(), "<f>Main!A1+3</f><v>13</v>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(rates_uri);
            req.xml = str(rates);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_OK);
            const auto rates_after = read_part_xml(doc.get(), rates_uri);
            const auto main_after = read_part_xml(doc.get(), main_uri);
            SHEET_FORMULA_REQUIRE(rates_after.contains("<f>Main!A1+3</f><v>13</v>") && rates_after.contains("<f>SUM(A2:A3)</f></c>"));
            SHEET_FORMULA_REQUIRE(rates_after.contains("<f>Main!B1+2</f><v>7</v>"));
            SHEET_FORMULA_REQUIRE(main_after.contains("<f>Rates!B2*2</f></c>") && main_after.contains("<f>A1+5</f><v>15</v>"));
        }
    }

    // 3. Explicit failure and rollback atomicity coverage.
    {
        auto env = openxml::fluent::environment();
        SHEET_FORMULA_REQUIRE(env);

        auto assert_untouched = [&](openxml_doc_t* doc, openxml_view_t* pinned,
                                    uint64_t rev0, const std::string& orig_main,
                                    const std::string& orig_rates, const std::string& orig_wb) {
            uint32_t st{};
            uint64_t rev1{};
            SHEET_FORMULA_REQUIRE(openxml_doc_state(doc, &st, &rev1) == OPENXML_OK &&
                    st == OPENXML_DOC_STATE_READY && rev1 == rev0);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc, main_uri) == orig_main);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc, rates_uri) == orig_rates);
            SHEET_FORMULA_REQUIRE(read_part_xml(doc, wb_uri) == orig_wb);
            SHEET_FORMULA_REQUIRE(!project_rates_a2(pinned, true));
            openxml_view_t* fresh{};
            SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc, &fresh) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(!project_rates_a2(fresh, true));
            openxml_view_release(fresh);
            return 0;
        };

        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env->get(), zip, doc) == OPENXML_OK);
        openxml_view_t* pin{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &pin) == OPENXML_OK);
        openxml::fluent::View pinned(pin, openxml_view_release);
        uint32_t st{};
        uint64_t rev0{};
        SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &st, &rev0) == OPENXML_OK);
        const auto orig_main = read_part_xml(doc.get(), main_uri);
        const auto orig_rates = read_part_xml(doc.get(), rates_uri);
        const auto orig_wb = read_part_xml(doc.get(), wb_uri);

        // (a) Schema validation failure leaves revision, parts, and views untouched.
        {
            auto invalid = orig_main;
            invalid.replace(invalid.find("<v>10</v>"), 9, "<v>19</v>");
            invalid.insert(invalid.find("</worksheet>"), "<sheetData/>");
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(main_uri);
            req.xml = str(invalid);
            req.present_bits[0] = 1u << 2;
            req.validate = OPENXML_TRIBOOL_YES;
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_ERR_VALIDATION);
            SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));
        }

        // (b) Malformed XML (unclosed tag and out-of-order rows) rejected atomically on both paths.
        {
            auto unclosed = orig_main;
            unclosed.insert(unclosed.find("</sheetData>"), R"(<row r="99"><c r="A99">)");
            auto dup_row = orig_main;
            dup_row.insert(dup_row.find("</sheetData>"), R"(<row r="1"><c r="C1"><v>1</v></c></row>)");
            for (const auto& bad_xml : {unclosed, dup_row}) {
                openxml_cmd_package_write_part_xml_t req{};
                req.hdr.struct_size = sizeof(req);
                req.part_uri = str(main_uri);
                req.xml = str(bad_xml);
                openxml_edit_receipt_t receipt{};
                SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) ==
                        OPENXML_ERR_INVALID_UTF8_OR_XML);
                SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));

                openxml_tx_t* tx{};
                SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
                const auto uri = str(main_uri), body = str(bad_xml);
                SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &body, nullptr) == OPENXML_ERR_INVALID_UTF8_OR_XML);
                openxml_tx_release(tx);
                SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));
            }
        }

        // (c) expected_sha256 mismatch rejects with conflict without invalidating caches.
        {
            auto edited = orig_main;
            edited.replace(edited.find("<v>10</v>"), 9, "<v>19</v>");
            const std::string wrong_sha(64, '0');
            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(main_uri);
            req.xml = str(edited);
            req.present_bits[0] = 1u << 0;
            req.expected_sha256 = str(wrong_sha);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_ERR_TX_CONFLICT);
            SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));
        }

        // (d) Pre-cancelled token aborts both write_part_xml and tx_write_xml cleanly.
        {
            auto edited = orig_main;
            edited.replace(edited.find("<v>10</v>"), 9, "<v>19</v>");
            openxml_cancel_t* tok{};
            SHEET_FORMULA_REQUIRE(openxml_cancel_create(env->get(), &tok) == OPENXML_OK);
            SHEET_FORMULA_REQUIRE(openxml_cancel_request(tok) == OPENXML_OK);

            openxml_cmd_package_write_part_xml_t req{};
            req.hdr.struct_size = sizeof(req);
            req.part_uri = str(main_uri);
            req.xml = str(edited);
            openxml_edit_receipt_t receipt{};
            SHEET_FORMULA_REQUIRE(openxml_cmd_exec_cancelable(doc.get(), nullptr, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
                                                &req, &receipt, nullptr, tok) == OPENXML_ERR_CANCELLED);
            SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));

            openxml_tx_t* tx{};
            SHEET_FORMULA_REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK);
            const auto uri = str(main_uri), body = str(edited);
            SHEET_FORMULA_REQUIRE(openxml_tx_write_xml(tx, &uri, &body, tok) == OPENXML_ERR_CANCELLED);
            openxml_tx_release(tx);
            SHEET_FORMULA_REQUIRE(!assert_untouched(doc.get(), pinned.get(), rev0, orig_main, orig_rates, orig_wb));

            openxml_cancel_release(tok);
        }
    }
    return 0;
}

int test_formula_write_preflight(openxml_env_t* env) {
    const auto zip = make_formula_workbook_xlsx(
        R"(<row r="7"><c r="A7"><f>1</f></c><c r="C7"><f>2</f></c><c r="E7"><f>3</f></c></row>)"
        R"(<row r="8"><c r="B8"><f t="array" ref="B8:B9">1</f></c>)"
        R"(<c r="E8"><f t="dataTable" ref="E8:E9" r1="B1"/></c></row>)");
    DocGuard doc;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, zip, doc) == OPENXML_OK);
    openxml_edit_receipt_t receipt{};
    auto set = [&](const char* anchor, const char* ref, const openxml_value_tree_t* grid = nullptr) {
        openxml_cmd_sheet_set_formula_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.sheet_locator = str("Main");
        req.cell = str(anchor);
        req.formula = str("=1");
        if (ref) {
            req.present_bits[0] |= (1u << 5) | (1u << 8);
            req.dynamic_array = OPENXML_TRIBOOL_YES;
            req.spill_range = str(ref);
        }
        if (grid) {
            req.present_bits[0] |= 1u << 6;
            req.cached_values = grid;
        }
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &receipt, nullptr);
    };
    auto fill = [&](const char* source) {
        openxml_cmd_sheet_fill_formula_down_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = 3;
        req.sheet_locator = str("Main");
        req.source = str(source);
        req.count = 2;
        return openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN, &req, &receipt, nullptr);
    };
    constexpr auto uri = "xl/worksheets/sheet1.xml";
    const auto original = read_part_xml(doc.get(), uri);
    uint32_t state{};
    uint64_t before{}, after{};
    SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &state, &before) == OPENXML_OK);
    SHEET_FORMULA_REQUIRE(set("B9", nullptr) == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(set("B8", "B8:B9") == OPENXML_ERR_TX_CONFLICT); // static array, not a dynamic anchor
    SHEET_FORMULA_REQUIRE(set("E9", nullptr) == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(set("D8", "D8:F8") == OPENXML_ERR_TX_CONFLICT); // only the spill intersects
    SHEET_FORMULA_REQUIRE(fill("A7:E7") == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(set("F1", "G1:G2") == OPENXML_ERR_INVALID_ARGUMENT);

    openxml_value_node_t nodes[7]{};
    nodes[0].kind = OPENXML_VALUE_KIND_ARRAY;
    nodes[0].parent_idx = UINT32_MAX;
    for (unsigned i = 1; i <= 4; i += 3) {
        nodes[i].kind = OPENXML_VALUE_KIND_ARRAY;
        for (unsigned j = 1; j <= 2; ++j) {
            nodes[i + j].kind = OPENXML_VALUE_KIND_INTEGER;
            nodes[i + j].parent_idx = i;
            nodes[i + j].integer_value = i + j;
        }
    }
    openxml_value_tree_t grid{};
    grid.hdr.struct_size = sizeof(grid);
    grid.nodes.ptr = nodes;
    grid.nodes.elem_stride = sizeof(nodes[0]);
    grid.nodes.len = 7;
    SHEET_FORMULA_REQUIRE(set("G1", "G1:G2", &grid) == OPENXML_ERR_INVALID_ARGUMENT); // H2 is a sentinel
    SHEET_FORMULA_REQUIRE(set("G1", "G1:H1", &grid) == OPENXML_ERR_INVALID_ARGUMENT);
    SHEET_FORMULA_REQUIRE(set("XFD1048576", "XFD1048576", &grid) == OPENXML_ERR_INVALID_ARGUMENT);
    SHEET_FORMULA_REQUIRE(set("G1", "G1:H2", &grid) == OPENXML_ERR_TX_CONFLICT); // don't adopt the blocker
    SHEET_FORMULA_REQUIRE(set("J1", nullptr, &grid) == OPENXML_ERR_INVALID_ARGUMENT);
    nodes[4].kind = OPENXML_VALUE_KIND_INTEGER;
    grid.nodes.len = 5;
    SHEET_FORMULA_REQUIRE(set("J1", "J1:K2", &grid) == OPENXML_ERR_INVALID_ARGUMENT); // mixed scalars and rows
    nodes[4].kind = OPENXML_VALUE_KIND_ARRAY;
    grid.nodes.len = 7;
    SHEET_FORMULA_REQUIRE(openxml_doc_state(doc.get(), &state, &after) == OPENXML_OK && after == before);
    SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), uri) == original);
    SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), "xl/metadata.xml").empty());

    SHEET_FORMULA_REQUIRE(fill("A7:C7") == OPENXML_OK && receipt.changed == 4); // skip column B
    SHEET_FORMULA_REQUIRE(set("J1", "J1:K2", &grid) == OPENXML_OK && receipt.changed == 4);
    const auto full = read_part_xml(doc.get(), uri);
    SHEET_FORMULA_REQUIRE(full.find("ref=\"J1:K2\"") != std::string::npos);
    SHEET_FORMULA_REQUIRE(full.find("r=\"K2\"><v>6</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(set("K2", nullptr) == OPENXML_ERR_TX_CONFLICT);
    SHEET_FORMULA_REQUIRE(read_part_xml(doc.get(), uri) == full);
    grid.nodes.len = 4;
    SHEET_FORMULA_REQUIRE(set("J1", "J1:K1", &grid) == OPENXML_OK); // shrink at the same dynamic anchor
    const auto shrunk = read_part_xml(doc.get(), uri);
    SHEET_FORMULA_REQUIRE(shrunk.find("r=\"K2\"") == std::string::npos && shrunk.find("r=\"J2\"") == std::string::npos);
    SHEET_FORMULA_REQUIRE(shrunk.find("r=\"K1\"><v>3</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(shrunk.find("BLOCKER") != std::string::npos);
    SHEET_FORMULA_REQUIRE(shrunk.find("ref=\"B8:B9\"") != std::string::npos);

    // Flat and ragged inputs keep their row-major layout and trailing blank padding.
    grid.nodes.len = 6;
    SHEET_FORMULA_REQUIRE(set("M1", "M1:N2", &grid) == OPENXML_OK && receipt.changed == 4);
    nodes[1].kind = OPENXML_VALUE_KIND_INTEGER;
    nodes[1].integer_value = 11;
    nodes[2].parent_idx = 0;
    grid.nodes.len = 3;
    SHEET_FORMULA_REQUIRE(set("P1", "P1:Q1", &grid) == OPENXML_OK && receipt.changed == 2);
    const auto padded = read_part_xml(doc.get(), uri);
    SHEET_FORMULA_REQUIRE(padded.find("r=\"M2\"><v>5</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(padded.find("r=\"N2\"/>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(padded.find("r=\"Q1\"><v>2</v>") != std::string::npos);

    // A tall cache exposed the repeated suffix scans. Exercise the public ABI
    // with padded strides and verify the first, middle and final rows on reopen.
    constexpr uint32_t rows = 10000;
    struct PaddedNode { openxml_value_node_t node; uint64_t padding; };
    std::vector<PaddedNode> tall(1 + 2 * rows);
    tall[0].node = nodes[0];
    for (uint32_t r = 0; r < rows; ++r) {
        const auto parent = 1 + 2 * r;
        tall[parent].node.kind = OPENXML_VALUE_KIND_ARRAY;
        auto& value = tall[parent + 1].node;
        value.kind = OPENXML_VALUE_KIND_INTEGER;
        value.parent_idx = parent;
        value.integer_value = r + 1;
    }
    grid.nodes.ptr = tall.data();
    grid.nodes.elem_stride = sizeof(PaddedNode);
    grid.nodes.len = static_cast<uint32_t>(tall.size());
    SHEET_FORMULA_REQUIRE(set("T1", "T1:T10000", &grid) == OPENXML_OK && receipt.changed == rows);
    openxml_blob_lease_t* lease{};
    SHEET_FORMULA_REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
    const void* ptr{};
    uint64_t len{};
    SHEET_FORMULA_REQUIRE(openxml_blob_data(lease, &ptr, &len) == OPENXML_OK);
    const std::string saved(static_cast<const char*>(ptr), static_cast<size_t>(len));
    openxml_blob_release(lease);
    DocGuard reopened;
    SHEET_FORMULA_REQUIRE(open_zip_doc(env, saved, reopened) == OPENXML_OK);
    const auto xml = read_part_xml(reopened.get(), uri);
    SHEET_FORMULA_REQUIRE(xml.find("ref=\"T1:T10000\">1</f><v>1</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(xml.find("r=\"T5000\"><v>5000</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(xml.find("r=\"T10000\"><v>10000</v>") != std::string::npos);
    SHEET_FORMULA_REQUIRE(xml.find("r=\"K2\"") == std::string::npos);
    return 0;
}

#ifdef TEST_PROTOCOL
int test_formulas_protocol_parity(openxml_env_t* env) {
    using namespace openxml::protocol;
    constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};

    for (Encoding enc : formats) {
        DocGuard doc;
        SHEET_FORMULA_REQUIRE(open_zip_doc(env, make_formula_workbook_xlsx(), doc) == OPENXML_OK);
        openxml_view_t* view{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);

        auto run_write = [&](std::string_view op, std::string_view json_args) -> int {
            auto payload = transcode(Encoding::Json, enc, json_args);
            if (!payload) return -1;
            openxml_edit_receipt_t rc{};
            return execute(doc.get(), nullptr, op, enc, *payload, &rc, nullptr);
        };

        SHEET_FORMULA_REQUIRE(run_write("sheet.manage_defined_names",
                          R"({"name":"Rate","formula":"=0.2","action":"define"})") == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(run_write("sheet.set_formula",
                          R"({"sheet":"Main","cell":"C1","formula":"=A1*Rate"})") == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(run_write("sheet.fill_formula_down",
                          R"({"sheet":"Main","source":"C1","count":2})") == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(run_write("sheet.calculate",
                          R"({"sheet":"Main"})") == OPENXML_OK);

        // Acquire fresh view to inspect formula via protocol
        openxml_view_t* view2{};
        SHEET_FORMULA_REQUIRE(openxml_view_acquire(doc.get(), &view2) == OPENXML_OK);
        openxml::fluent::View pin2(view2, openxml_view_release);
        auto q_payload = transcode(Encoding::Json, enc, R"({"sheet":"Main","cell":"C2","action":"precedents"})");
        SHEET_FORMULA_REQUIRE(q_payload);
        openxml_result_t* res{};
        SHEET_FORMULA_REQUIRE(execute(doc.get(), view2, "sheet.inspect_formula", enc, *q_payload, &res, nullptr) == OPENXML_OK);
        SHEET_FORMULA_REQUIRE(res != nullptr);
        const auto* vt = openxml_result_as_value(res);
        SHEET_FORMULA_REQUIRE(vt && vt->nodes.len >= 3);
        openxml_result_release(res);
    }
    return 0;
}
#endif

} // namespace sheet_formula_tests

int test_sheet_formulas() {
    using namespace sheet_formula_tests;
    auto env = openxml::fluent::environment();
    SHEET_FORMULA_REQUIRE(env);
    SHEET_FORMULA_REQUIRE(!test_formula_index_tail(env->get()));
    SHEET_FORMULA_REQUIRE(!test_set_fill_defined_names_and_calculate(env->get()));
    SHEET_FORMULA_REQUIRE(!test_formula_invalidation_paths(env->get()));
    SHEET_FORMULA_REQUIRE(!test_formula_replay_and_failures());
    SHEET_FORMULA_REQUIRE(!test_formula_write_preflight(env->get()));
    SHEET_FORMULA_REQUIRE(!test_dynamic_array_spill_cycle_and_limits(env->get()));
    SHEET_FORMULA_REQUIRE(!test_formula_semantics_preservation_and_spill_bounds(env->get()));
    SHEET_FORMULA_REQUIRE(!test_builtin_function_library(env->get()));
    SHEET_FORMULA_REQUIRE(!test_formula_depth_cycles_and_sst(env->get()));
    SHEET_FORMULA_REQUIRE(!test_sparse_spill_cleanup_and_lazy_calc(env->get()));
#ifdef TEST_PROTOCOL
    SHEET_FORMULA_REQUIRE(!test_formulas_protocol_parity(env->get()));
#endif
    return 0;
}

#endif // OPENXML_ENABLE_SHEET
