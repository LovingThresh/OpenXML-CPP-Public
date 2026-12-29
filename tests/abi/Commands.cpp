#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
int test_protocol();
#endif
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <thread>
#include <atomic>
#include <array>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)
namespace {
openxml_str_t str(const char* p) {
    openxml_str_t s{};
    s.ptr = p;
    s.byte_len = static_cast<uint32_t>(std::strlen(p));
    return s;
}
template<class T, size_t N> openxml_slice_t slice(const T (&a)[N]) {
    openxml_slice_t result{};
    result.ptr = a;
    result.len = N;
    result.elem_stride = sizeof(T);
    return result;
}
std::string snapshot(openxml_doc_t* doc) {
    uint64_t n = 0;
    if (openxml_doc_snapshot(doc, nullptr, 0, &n)) return "failed";
    std::string xml(static_cast<size_t>(n), '\0');
    if (openxml_doc_snapshot(doc, xml.data(), n, &n)) return "failed";
    return xml;
}
} // namespace

extern "C" int test_operation_catalog();
int test_runtime();
int test_editing();
int test_read_view();
int test_package_metadata();
int test_package_inspect();
int test_package_resources();
int test_live_session();
#if OPENXML_ENABLE_WORD
int test_word_tables();
int test_word_styles();
int test_word_text();
int test_word_table_split_notes();
int test_word_render_view();
#endif
#if OPENXML_ENABLE_SHEET
int test_sheet_cells_formatting();
int test_sheet_workbook_structure();
int test_sheet_formulas();
int test_sheet_tables_analysis();
int test_sheet_pivot();
int test_sheet_chart_formula_ext();
int test_sheet_review_print();
int test_sheet_stream_cursor();
int test_sheet_render_view();
int test_sheet_numeric_determinism();
#endif
#if OPENXML_ENABLE_DECK
int test_deck_slides();
int test_deck_shapes_text();
int test_deck_tables_media_review();
int test_deck_slide_reader();
int test_deck_render_view();
int test_deck_master_theme();
int test_deck_smartart();
int test_deck_media_animations();
#endif

int main() {
    REQUIRE(!test_operation_catalog());
#ifdef TEST_PROTOCOL
    REQUIRE(!test_protocol());
#endif
    REQUIRE(!test_runtime());
    REQUIRE(!test_editing());
    REQUIRE(!test_read_view());
    REQUIRE(!test_package_metadata());
    REQUIRE(!test_package_inspect());
    REQUIRE(!test_package_resources());
    REQUIRE(!test_live_session());
#if OPENXML_ENABLE_WORD
    REQUIRE(!test_word_tables());
    REQUIRE(!test_word_styles());
    REQUIRE(!test_word_text());
    REQUIRE(!test_word_table_split_notes());
    REQUIRE(!test_word_render_view());
#endif
#if OPENXML_ENABLE_SHEET
    REQUIRE(!test_sheet_cells_formatting());
    REQUIRE(!test_sheet_workbook_structure());
    REQUIRE(!test_sheet_formulas());
    REQUIRE(!test_sheet_tables_analysis());
    REQUIRE(!test_sheet_pivot());
    REQUIRE(!test_sheet_chart_formula_ext());
    REQUIRE(!test_sheet_review_print());
    REQUIRE(!test_sheet_stream_cursor());
    REQUIRE(!test_sheet_render_view());
    REQUIRE(!test_sheet_numeric_determinism());
#endif
#if OPENXML_ENABLE_DECK
    REQUIRE(!test_deck_slides());
    REQUIRE(!test_deck_shapes_text());
    REQUIRE(!test_deck_tables_media_review());
    REQUIRE(!test_deck_slide_reader());
    REQUIRE(!test_deck_render_view());
    REQUIRE(!test_deck_master_theme());
    REQUIRE(!test_deck_smartart());
    REQUIRE(!test_deck_media_animations());
#endif
#if !defined(__wasm__)
    std::atomic_int failures{};
    std::array<std::thread, 8> threads;
    for (auto& worker : threads) worker = std::thread([&] {
        openxml_env_t* e{};
        if (openxml_env_create(nullptr, &e) || openxml_env_destroy(e)) ++failures;
    });
    for (auto& worker : threads) worker.join();
    REQUIRE(!failures);
#endif
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    auto doc = openxml::fluent::document(*env);
    REQUIRE(doc);
    auto d = doc->get();
    REQUIRE(openxml_env_destroy(env->get()) == OPENXML_ERR_ENV_BUSY);
    openxml_matrix_write_receipt_t receipt{};
#define REJECT_HEADER(op, type) do { \
    type q{}; q.hdr.struct_size = sizeof(q)-1; \
    auto err = openxml_cmd_exec(d, nullptr, op, &q, &receipt, nullptr); \
    const bool enabled = ((op >> 24) == 1 ? OPENXML_ENABLE_WORD : (op >> 24) == 2 ? OPENXML_ENABLE_SHEET : \
                          (op >> 24) == 3 ? OPENXML_ENABLE_DECK : true); \
    REQUIRE(err == (enabled ? OPENXML_ERR_ABI_STRUCT_MISMATCH : OPENXML_ERR_FEATURE_DISABLED)); \
    if (!enabled) break; \
    q.hdr.struct_size = sizeof(q); q.hdr.flags = 1; \
    REQUIRE(openxml_cmd_exec(d, nullptr, op, &q, &receipt, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH); \
    q.hdr.flags = 0; q.present_bits[0] = UINT64_C(1) << 63; \
    REQUIRE(openxml_cmd_exec(d, nullptr, op, &q, &receipt, nullptr) == OPENXML_ERR_UNSUPPORTED_REQUIRED); \
    q.present_bits[0] = 0; q.present_bits[1] = UINT64_C(1) << 0; \
    REQUIRE(openxml_cmd_exec(d, nullptr, op, &q, &receipt, nullptr) == OPENXML_ERR_UNSUPPORTED_REQUIRED); \
    q.present_bits[1] = 0; q.hdr.abi_minor = OPENXML_ABI_MINOR + 1; \
    REQUIRE(openxml_cmd_exec(d, nullptr, op, &q, &receipt, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH); \
} while (0);
#include "generated/negative.inc"
#undef REJECT_HEADER
    REQUIRE(snapshot(d).empty());
#ifdef TEST_PROTOCOL
    auto json = openxml::fluent::document(*env);
    REQUIRE(json);
    using openxml::protocol::execute;
#endif
#if OPENXML_ENABLE_WORD
    openxml_view_t* view{};
    REQUIRE(openxml_view_acquire(d, &view) == 0);
    openxml_edit_receipt_t edit{};
    openxml_cmd_word_insert_columns_t cols{};
    cols.hdr.struct_size = sizeof(cols);
    cols.table_locator = str("table:0");
    cols.col_count = 2;
    auto insert = [&] { return openxml_cmd_exec(d, nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, &cols, &edit, nullptr); };
    std::swap(cols.insert_at_col0, cols.col_count);
    REQUIRE(insert() == OPENXML_ERR_INVALID_ARGUMENT);
    std::swap(cols.insert_at_col0, cols.col_count);
    openxml_str_t strings[] = {str("A&B"), str("Z")};
    cols.present_bits[0] = 2;
    cols.initial_cell_texts = slice(strings);
    --cols.initial_cell_texts.elem_stride;
    REQUIRE(insert() == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    cols.initial_cell_texts.elem_stride = 0xfffffff8;
    REQUIRE(insert() == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    cols.initial_cell_texts = slice(strings);
    strings[1].ptr = nullptr;
    REQUIRE(insert() == OPENXML_ERR_INVALID_ARGUMENT);
    for (auto bad : {"\x01", "\xC0\x80", "\xED\xA0\x80", "\xef\xbf\xbe", "\xF4\x90\x80\x80"}) {
        strings[1] = str(bad);
        REQUIRE(insert() == OPENXML_ERR_INVALID_UTF8_OR_XML);
    }
    // Verify SSE2 16/32-byte fast-path boundaries catch illegal control & UTF-8 bytes
    // and preserve escaping of '&', '<', '>' at every lane boundary.
    {
        std::string base(68, 'a');
        for (size_t pos : {size_t(0), size_t(15), size_t(16), size_t(31), size_t(32), size_t(33), size_t(67)}) {
            std::string ctrl = base;
            ctrl[pos] = '\x01';
            strings[1] = str(ctrl.c_str());
            REQUIRE(insert() == OPENXML_ERR_INVALID_UTF8_OR_XML);

            std::string bad_u8 = base;
            bad_u8[pos] = '\xC0';
            if (pos + 1 < bad_u8.size()) bad_u8[pos + 1] = '\x80';
            strings[1] = str(bad_u8.c_str());
            REQUIRE(insert() == OPENXML_ERR_INVALID_UTF8_OR_XML);
        }
        std::string boundary_ok = "0123456789abcde&<>\t\n\r0123456789\xE4\xB8\xAD\xE6\x96\x87" "0123456789abcdef&<";
        strings[1].ptr = boundary_ok.data();
        strings[1].byte_len = static_cast<uint32_t>(boundary_ok.size());
        auto esc_doc = openxml::fluent::document(*env);
        REQUIRE(esc_doc);
        REQUIRE(openxml_cmd_exec(esc_doc->get(), nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, &cols, &edit, nullptr) == 0);
        auto esc_xml = snapshot(esc_doc->get());
        REQUIRE(esc_xml.find("abcde&amp;&lt;&gt;\t\n\r") != std::string::npos);
        REQUIRE(esc_xml.find("abcdef&amp;&lt;") != std::string::npos);
        // Verify 3-byte UTF-8 fast-path edge cases (overlong E0, non-char FFFF, valid FFFD, CJK across 16/32B).
        for (auto bad3 : {"\xE0\x9F\x80", "\xEF\xBF\xBF"}) {
            strings[1] = str(bad3);
            REQUIRE(insert() == OPENXML_ERR_INVALID_UTF8_OR_XML);
        }
        std::string cjk_valid = "0123456789abcdef\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95\xEF\xBF\xBD"
                                "0123456789abcdef0123456789abcdef\xE5\x90\x88\xE5\x90\x8C";
        strings[1].ptr = cjk_valid.data();
        strings[1].byte_len = static_cast<uint32_t>(cjk_valid.size());
        auto cjk_doc = openxml::fluent::document(*env);
        REQUIRE(cjk_doc);
        REQUIRE(openxml_cmd_exec(cjk_doc->get(), nullptr, OPENXML_OP_WORD_TABLE_INSERT_COLUMNS, &cols, &edit, nullptr) == 0);
    }
    strings[1] = str("Z");
    REQUIRE(snapshot(d).empty());
    REQUIRE(insert() == 0 && edit.changed == 2 && edit.revision == 1);
    auto first = snapshot(d);
    REQUIRE(first.find("A&amp;B") < first.find(">Z<") && first.find(">Z<") != std::string::npos);
#ifdef TEST_PROTOCOL
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0,"initial_cell_texts":["A&B","Z"]})", &edit) == 0);
    REQUIRE(snapshot(json->get()) == first);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0,"bad":1})", &edit) != 0);
    // Streaming JSON decoder edge & rejection checks (escaped string, duplicates, missing, trailing, leading zero, UTF-8, ctrl).
    {
        auto esc_json_doc = openxml::fluent::document(*env);
        REQUIRE(esc_json_doc);
        REQUIRE(execute(esc_json_doc->get(), nullptr, "word.insert_table_columns",
            R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0,"initial_cell_texts":["A\u0026B","Z"]})", &edit) == 0);
        REQUIRE(snapshot(esc_json_doc->get()) == first);
    }
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":2,"col_count":2,"insert_at_col0":0})", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","insert_at_col0":0})", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0,})", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0} trailing)", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        R"({"table_locator":"table:0","col_count":02,"insert_at_col0":0})", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        "{\"table_locator\":\"table:\xC0\x80\",\"col_count\":2,\"insert_at_col0\":0}", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "word.insert_table_columns",
        "{\"table_locator\":\"table:\x01\",\"col_count\":2,\"insert_at_col0\":0}", &edit) != 0);
    REQUIRE(execute(json->get(), nullptr, "unknown.op", "{bad", &edit) == OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE(execute(json->get(), nullptr, "unknown.op", "{}", &edit) == OPENXML_ERR_UNSUPPORTED_REQUIRED);
#endif
    constexpr unsigned x = UINT32_MAX;
    openxml_omml_node_t nodes[] = {{0,0,x,1,x,0,0,x,0}, {2,1,0,2,x,0,0,0,0},
                                   {1,2,1,x,3,0,1,x,0}, {1,3,1,x,x,1,1,x,0}};
    openxml_omml_props_t props[1]{};
    props[0].hdr.struct_size = sizeof(props[0]);
    openxml_omml_tree_t tree{};
    tree.hdr.struct_size = sizeof(tree);
    tree.present_bits[0] = 1;
    tree.utf8_pool = str("ab");
    tree.nodes = slice(nodes);
    tree.props_pool = slice(props);
    openxml_cmd_word_insert_omml_t math{};
    math.hdr.struct_size = sizeof(math);
    math.anchor_locator = str("p:0");
    math.tree = &tree;
    auto equation = [&] { return openxml_cmd_exec(d, nullptr, OPENXML_OP_WORD_MATH_INSERT_OMML, &math, &edit, nullptr); };
    nodes[1].parent_idx = 1;
    REQUIRE(equation() != 0 && snapshot(d) == first);
    nodes[1].parent_idx = 0;
    nodes[3].text_offset = UINT32_MAX;
    REQUIRE(equation() != 0 && snapshot(d) == first);
    nodes[3].text_offset = 1;
    REQUIRE(equation() == 0 && edit.revision == 2);
    REQUIRE(snapshot(d).find("<m:den><m:r><m:t>b</m:t>") != std::string::npos);
#ifdef TEST_PROTOCOL
    REQUIRE(execute(json->get(), nullptr, "word.insert_omml",
        R"({"anchor_locator":"p:0","insert_position":"BEFORE","tree":{"root":{"kind":"ROOT","role":"NONE","children":[{"kind":"FRAC","role":"BODY","children":[{"kind":"RUN","role":"NUM","text":"a"},{"kind":"RUN","role":"DEN","text":"b"}]}]}}})", &edit) == 0);
    REQUIRE(snapshot(json->get()) == snapshot(d));
#endif
    openxml_result_t* result{};
    openxml_cmd_word_inspect_style_t query{};
    query.target_locator = str("run:0");
    REQUIRE(openxml_view_inspect_word_style(view, &query, &result, nullptr) == OPENXML_ERR_ABI_STRUCT_MISMATCH);
    query.hdr.struct_size = sizeof(query);
    REQUIRE(openxml_view_inspect_word_style(view, &query, &result, nullptr) == 0);
#ifdef TEST_PROTOCOL
    openxml_result_t* other{};
    REQUIRE(execute(nullptr, view, "word.styles.inspect", R"({"target_locator":"run:0"})", &other) == 0);
    REQUIRE(openxml_result_as_word_style(other)->font_size_pt100 == openxml_result_as_word_style(result)->font_size_pt100);
    openxml_result_release(other);
#endif
    openxml_view_release(view);
    auto style = openxml_result_as_word_style(result);
    REQUIRE(style && style->revision == 0 && style->font_size_pt100 == 1100);
    REQUIRE(style->style_id.byte_len == 6 && !std::memcmp(style->style_id.ptr, "Normal", 6));
    REQUIRE(style->source_style_id.byte_len == 6 && !std::memcmp(style->source_style_id.ptr, "Normal", 6));
    REQUIRE(style->font_family.byte_len == 7 && !std::memcmp(style->font_family.ptr, "Calibri", 7));
    openxml_result_release(result);
#endif
#if OPENXML_ENABLE_SHEET
    openxml_cell_value_t cells[2]{};
    cells[0].kind = 1;
    cells[0].number_val = 42;
    cells[1].kind = 3;
    cells[1].bool_val = 1;
    openxml_sheet_matrix_write_req_t matrix{};
    matrix.hdr.struct_size = sizeof(matrix);
    matrix.sheet_locator = str("sheet:0");
    matrix.cells = slice(cells);
    matrix.row_count = 1;
    matrix.col_count = 2;
    auto write = [&] { return openxml_cmd_exec(d, nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &matrix, &receipt, nullptr); };
    auto before = snapshot(d);
    matrix.exec_mode = 2;
    REQUIRE(!write() && snapshot(d) == before);
    matrix.exec_mode = 0;
    REQUIRE(!write() && receipt.processed == 2 && receipt.failed_index0 == UINT64_MAX);
    auto valid = snapshot(d);
    REQUIRE(valid.find("r=\"A1\"><v>42</v>") != std::string::npos);
#ifdef TEST_PROTOCOL
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":42},{"kind":"BOOL","bool_val":1}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":2,"exec_mode":"ATOMIC"})", &receipt) == 0);
    REQUIRE(snapshot(json->get()) == valid);
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":42},],"start_row0":0,"start_col0":0,"row_count":1,"col_count":1,"exec_mode":"ATOMIC"})", &receipt) != 0);
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":01}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":1,"exec_mode":"ATOMIC"})", &receipt) != 0);
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":1,"extra":2}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":1,"exec_mode":"ATOMIC"})", &receipt) != 0);
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":1,"number_val":2}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":1,"exec_mode":"ATOMIC"})", &receipt) != 0);
    REQUIRE(execute(json->get(), nullptr, "sheet.cells.write_matrix",
        R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":1}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":1,"exec_mode":"ATOMIC"} x)", &receipt) != 0);
#endif
    cells[1].bool_val = 2;
    REQUIRE(write() != 0 && !receipt.processed && receipt.failed_index0 == 1 && snapshot(d) == valid);
    matrix.exec_mode = 1;
    REQUIRE(write() != 0 && receipt.processed == 1 && receipt.failed_index0 == 1);
    matrix.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    cells[0].kind = cells[1].kind = OPENXML_CELL_VALUE_KIND_TEXT;
    cells[0].text_or_formula = cells[1].text_or_formula = str("A<&>");
    cells[0].apply_style_xf = cells[1].apply_style_xf = OPENXML_TRIBOOL_YES;
    cells[0].style_xf_id = 42;
    cells[1].style_xf_id = 65490;
    const auto prior = snapshot(d);
    REQUIRE(write() == OPENXML_ERR_INVALID_ARGUMENT && !receipt.processed && receipt.failed_index0 == 1);
    REQUIRE(snapshot(d) == prior);
    cells[1].style_xf_id = 65489;
    REQUIRE(!write() && receipt.processed == 2);
    auto repeated = snapshot(d);
    REQUIRE(repeated.find(R"(s="42" t="inlineStr"><is><t>A&lt;&amp;&gt;</t>)") != std::string::npos);
    REQUIRE(repeated.find(R"(s="65489" t="inlineStr"><is><t>A&lt;&amp;&gt;</t>)") != std::string::npos);
#ifdef TEST_PROTOCOL
    {
        struct FaultGuard {
            ~FaultGuard() {
                openxml::protocol::testing::set_alloc_fault_for_test(openxml::protocol::testing::AllocFault::None);
            }
        } guard;
        using openxml::protocol::Encoding;
        using openxml::protocol::testing::AllocFault;
        using openxml::protocol::testing::set_alloc_fault_for_test;

        const std::string add_json =
            R"({"table_locator":"table:0","col_count":2,"insert_at_col0":0,"initial_cell_texts":["proto_fb","Z"]})";
        const std::string mat_json =
            R"({"sheet_locator":"sheet:0","cells":[{"kind":"NUMBER","number_val":888},{"kind":"BOOL","bool_val":2}],"start_row0":0,"start_col0":0,"row_count":1,"col_count":2,"exec_mode":"INCREMENTAL"})";

        for (Encoding enc : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
            const auto add_payload = (enc == Encoding::Json)
                ? add_json
                : openxml::protocol::transcode(Encoding::Json, enc, add_json).value();
            const auto mat_payload = (enc == Encoding::Json)
                ? mat_json
                : openxml::protocol::transcode(Encoding::Json, enc, mat_json).value();

#if OPENXML_ENABLE_WORD
            {
                auto pd = openxml::fluent::document(*env);
                REQUIRE(pd);
                uint32_t st = 0;
                uint64_t rev0 = 0, rev1 = 0;
                REQUIRE(!openxml_doc_state(pd->get(), &st, &rev0));

                set_alloc_fault_for_test(AllocFault::BeforeDispatch);
                auto pre = openxml::protocol::execute_encoded_detailed(
                    pd->get(), nullptr, "word.insert_table_columns", enc, add_payload);
                set_alloc_fault_for_test(AllocFault::None);
                REQUIRE(pre.code == OPENXML_ERR_BUDGET_EXCEEDED && !pre.committed);
                REQUIRE(!openxml_doc_state(pd->get(), &st, &rev1) && rev1 == rev0);

                set_alloc_fault_for_test(AllocFault::EncodeReply);
                auto fb = openxml::protocol::execute_encoded_detailed(
                    pd->get(), nullptr, "word.insert_table_columns", enc, add_payload);
                set_alloc_fault_for_test(AllocFault::None);
                if (!(fb.code == OPENXML_OK && fb.committed && fb.response_fallback)) {
                    std::fprintf(stderr, "proto word fallback fail enc=%d code=%d committed=%d fallback=%d\n",
                                 int(enc), fb.code, int(fb.committed), int(fb.response_fallback));
                }
                REQUIRE(fb.code == OPENXML_OK && fb.committed && fb.response_fallback);
                REQUIRE(!openxml_doc_state(pd->get(), &st, &rev1) && rev1 > rev0 && fb.revision == rev1);
                const auto as_json = (enc == Encoding::Json)
                    ? fb.response
                    : openxml::protocol::transcode(enc, Encoding::Json, fb.response).value();
                REQUIRE(as_json.find("\"status\":\"ok\"") != std::string::npos);
                REQUIRE(as_json.find("\"revision\":" + std::to_string(rev1)) != std::string::npos);
                REQUIRE(snapshot(pd->get()).find("proto_fb") != std::string::npos);
            }
#endif
            {
                auto md = openxml::fluent::document(*env);
                REQUIRE(md);
                uint32_t st = 0;
                uint64_t rev0 = 0, rev1 = 0;
                REQUIRE(!openxml_doc_state(md->get(), &st, &rev0));

                set_alloc_fault_for_test(AllocFault::BeforeDispatch);
                auto pre = openxml::protocol::execute_encoded_detailed(
                    md->get(), nullptr, "sheet.cells.write_matrix", enc, mat_payload);
                set_alloc_fault_for_test(AllocFault::None);
                REQUIRE(pre.code == OPENXML_ERR_BUDGET_EXCEEDED && !pre.committed);
                REQUIRE(!openxml_doc_state(md->get(), &st, &rev1) && rev1 == rev0);

                set_alloc_fault_for_test(AllocFault::EncodeReply);
                auto fb = openxml::protocol::execute_encoded_detailed(
                    md->get(), nullptr, "sheet.cells.write_matrix", enc, mat_payload);
                set_alloc_fault_for_test(AllocFault::None);
                REQUIRE(fb.code != OPENXML_OK && fb.committed && fb.response_fallback && fb.is_matrix);
                REQUIRE(fb.matrix_receipt.processed == 1 && fb.matrix_receipt.failed_index0 == 1);
                REQUIRE(!openxml_doc_state(md->get(), &st, &rev1) && rev1 > rev0 && fb.revision == rev1);
                const auto as_json = (enc == Encoding::Json)
                    ? fb.response
                    : openxml::protocol::transcode(enc, Encoding::Json, fb.response).value();
                REQUIRE(as_json.find("\"processed\":1") != std::string::npos);
                REQUIRE(as_json.find("\"failed_index0\":1") != std::string::npos);
                REQUIRE(as_json.find("\"revision\":" + std::to_string(rev1)) != std::string::npos);
                REQUIRE(snapshot(md->get()).find("<v>888</v>") != std::string::npos);
            }
        }
    }

    // Large JSON object duplicate detection, insertion order vs canonical sorting, and cached catalog parity.
    {
        using namespace openxml::protocol;
        // Duplicate key rejected under inline path (<=16 keys) and hashed path (>16 keys).
        REQUIRE(!ParseJson(R"({"a":1,"b":2,"a":3})").has_value());
        std::string large = "{";
        std::string expected_insertion = "{";
        for (int i = 39; i >= 0; --i) {
            const std::string k = "k" + (i < 10 ? std::string("0") : std::string()) + std::to_string(i);
            if (i < 39) {
                large.push_back(',');
                expected_insertion.push_back(',');
            }
            const std::string kv = "\"" + k + "\":" + std::to_string(i);
            large += kv;
            expected_insertion += kv;
        }
        expected_insertion.push_back('}');
        const std::string large_dup = large + R"(,"k20":999})";
        large.push_back('}');
        REQUIRE(!ParseJson(large_dup).has_value());
        auto parsed = ParseJson(large);
        REQUIRE(parsed.has_value());
        REQUIRE(DumpJson(*parsed, false) == expected_insertion);
        const std::string canon = DumpJson(*parsed, true);
        REQUIRE(canon.find("\"k00\":0,\"k01\":1") == 1);

        const std::string cat_agent_1 = catalog(Catalog::Agent, Encoding::Json, "word.");
        const std::string cat_agent_2 = catalog(Catalog::Agent, Encoding::Json, "word.");
        const std::string cat_mcp_1 = catalog(Catalog::Mcp, Encoding::Json, "sheet.");
        const std::string cat_mcp_2 = catalog(Catalog::Mcp, Encoding::Json, "sheet.");
        REQUIRE(!cat_agent_1.empty() && cat_agent_1 == cat_agent_2);
        REQUIRE(!cat_mcp_1.empty() && cat_mcp_1 == cat_mcp_2);
    }
#endif
#endif
    return 0;
}
