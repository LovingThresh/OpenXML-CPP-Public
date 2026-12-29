/**
 * @file SheetNumericDeterminism.cpp
 * @brief Cross-architecture IEEE-754 numeric determinism (x64/Arm64/LoongArch64/Wasm32),
 *        subnormal/NaN/Inf/-0.0 boundary checks, and Excel 1900 leap-year / 1904 epoch tests.
 */

#if OPENXML_ENABLE_SHEET

#include <openxml/fluent/Environment.hpp>
#include <openxml/c/openxml_render_view.h>
#include <openxml/c/openxml_stream.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "sheet_numeric:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint64_t dbl_bits(double v) {
    return std::bit_cast<uint64_t>(v);
}

double bits_dbl(uint64_t b) {
    return std::bit_cast<double>(b);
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

std::string build_workbook_xlsx(bool date1904) {
    const std::string wb_pr = date1904 ? "<workbookPr date1904=\"1\"/>" : "<workbookPr date1904=\"0\"/>";
    const std::vector<ZipEntry> entries = {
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
         + wb_pr +
         "<sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
         "</workbook>"},
        {"xl/_rels/workbook.xml.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
         "</Relationships>"},
        {"xl/worksheets/sheet1.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
         "<sheetData/>"
         "</worksheet>"},
    };
    return build_zip(entries);
}

struct DocGuard {
    openxml_doc_t* doc{};
    ~DocGuard() { if (doc) openxml_doc_release(doc); }
    openxml_doc_t* get() const { return doc; }
};

int set_formula(openxml_doc_t* doc, std::string_view cell, std::string_view formula) {
    openxml_cmd_sheet_set_formula_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = (1u << 0) | (1u << 2);
    req.sheet_locator = str("Sheet1");
    req.cell = str(cell);
    req.formula = str(formula);
    openxml_edit_receipt_t rc{};
    return openxml_cmd_exec(doc, nullptr, OPENXML_OP_SHEET_FORMULAS_SET_FORMULA, &req, &rc, nullptr);
}

int calculate_all(openxml_doc_t* doc) {
    openxml_cmd_sheet_calculate_t req{};
    req.hdr.struct_size = sizeof(req);
    openxml_edit_receipt_t rc{};
    return openxml_cmd_exec(doc, nullptr, OPENXML_OP_SHEET_FORMULAS_CALCULATE, &req, &rc, nullptr);
}

struct ProjectedCell {
    uint8_t kind{};
    uint8_t error_code{};
    double number{};
    std::string text;
};

int project_cell(openxml_doc_t* doc, uint32_t row0, uint32_t col0, ProjectedCell& out) {
    openxml_view_t* view{};
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return 1;
    openxml::fluent::View pin(view, openxml_view_release);

    openxml_sheet_render_query_t q{};
    openxml_sheet_render_query_init(&q);
    openxml_sheet_render_query_set_sheet(&q, str("Sheet1"));
    openxml_sheet_render_query_set_window(&q, row0, 1, col0, 1);

    openxml_result_t* res{};
    if (openxml_view_project_sheet_values(view, &q, &res, nullptr) != OPENXML_OK) return 1;
    const auto* vv = openxml_result_as_sheet_values(res);
    if (!vv || vv->cells.len != 1) {
        openxml_result_release(res);
        return 1;
    }
    const auto* c = openxml_sheet_values_cell_at(vv, 0);
    if (!c) {
        openxml_result_release(res);
        return 1;
    }
    out.kind = c->kind;
    out.error_code = c->error_code;
    out.number = c->number_value;
    if (c->text.ptr && c->text.byte_len > 0) {
        out.text.assign(c->text.ptr, c->text.byte_len);
    } else {
        out.text.clear();
    }
    openxml_result_release(res);
    return 0;
}

int test_ieee754_subnormals_and_non_fma(openxml_env_t* env) {
    const std::string zip = build_workbook_xlsx(false);
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc.doc) == OPENXML_OK);

    // 1. Matrix write + RenderView projection bit-exact roundtrip for extreme IEEE-754 values.
    const uint64_t expected_bits[] = {
        0x0000000000000000ULL, // +0.0
        0x8000000000000000ULL, // -0.0 (preserved in raw matrix write)
        0x0000000000000001ULL, // 5e-324 (min positive subnormal)
        0x8000000000000001ULL, // -5e-324 (max negative subnormal)
        0x000FFFFFFFFFFFFFULL, // 2.2250738585072009e-308 (max positive subnormal)
        0x0010000000000000ULL, // 2.2250738585072014e-308 (min positive normal / DBL_MIN)
        0x7FEFFFFFFFFFFFFFULL, // 1.7976931348623157e+308 (DBL_MAX)
        0xFFEFFFFFFFFFFFFFULL, // -1.7976931348623157e+308 (-DBL_MAX)
        0x3FD3333333333334ULL, // 0.1 + 0.2 = 0.30000000000000004
        0x433FFFFFFFFFFFFFULL, // 2^53 - 1 = 9007199254740991.0
        0x4340000000000000ULL, // 2^53     = 9007199254740992.0
    };
    constexpr uint32_t N = static_cast<uint32_t>(sizeof(expected_bits) / sizeof(expected_bits[0]));

    std::vector<openxml_cell_value_t> cells(N);
    for (uint32_t i = 0; i < N; ++i) {
        cells[i].kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        cells[i].number_val = bits_dbl(expected_bits[i]);
    }
    openxml_sheet_matrix_write_req_t mw{};
    mw.hdr.struct_size = sizeof(mw);
    mw.sheet_locator = str("Sheet1");
    mw.cells.ptr = cells.data();
    mw.cells.len = N;
    mw.cells.elem_stride = sizeof(openxml_cell_value_t);
    mw.start_row0 = 0;
    mw.start_col0 = 0;
    mw.row_count = N;
    mw.col_count = 1;
    mw.exec_mode = OPENXML_MATRIX_EXEC_MODE_ATOMIC;
    openxml_matrix_write_receipt_t mr{};
    REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &mw, &mr, nullptr) == OPENXML_OK);
    REQUIRE(mr.processed == N);

    // Save + reopen to prove XML serialization & parsing are bit-exact.
    openxml_blob_lease_t* lease{};
    REQUIRE(openxml_doc_save_zip(doc.get(), &lease, nullptr) == OPENXML_OK);
    const void* ptr{};
    uint64_t sz{};
    REQUIRE(openxml_blob_data(lease, &ptr, &sz) == OPENXML_OK);
    std::string saved(static_cast<const char*>(ptr), static_cast<size_t>(sz));
    openxml_blob_release(lease);

    DocGuard reopened;
    REQUIRE(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &reopened.doc) == OPENXML_OK);
    for (uint32_t i = 0; i < N; ++i) {
        ProjectedCell pc{};
        REQUIRE(project_cell(reopened.get(), i, 0, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_NUMBER);
        REQUIRE(dbl_bits(pc.number) == expected_bits[i]);
    }

    // 2. Reject NaN (positive qNaN, negative qNaN, payload NaN) and +/-Inf at matrix boundary.
    const uint64_t non_finite_bits[] = {
        0x7FF8000000000000ULL, // +qNaN
        0xFFF8000000000000ULL, // -qNaN
        0x7FF8000000001234ULL, // payload NaN
        0x7FF0000000000000ULL, // +Inf
        0xFFF0000000000000ULL, // -Inf
    };
    for (uint64_t bad : non_finite_bits) {
        openxml_cell_value_t one{};
        one.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        one.number_val = bits_dbl(bad);
        openxml_sheet_matrix_write_req_t bad_mw = mw;
        bad_mw.cells.ptr = &one;
        bad_mw.cells.len = 1;
        bad_mw.row_count = 1;
        bad_mw.col_count = 1;
        openxml_matrix_write_receipt_t bad_mr{};
        REQUIRE(openxml_cmd_exec(reopened.get(), nullptr, OPENXML_OP_SHEET_CELLS_WRITE_MATRIX, &bad_mw, &bad_mr, nullptr)
                == OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 3. Formula IEEE-754 determinism: -0.0 canonicalization, subnormal arithmetic,
    //    non-FMA contraction test, and overflow/domain error classification (#NUM! / #DIV/0!).
    REQUIRE(set_formula(reopened.get(), "B1", "=-0") == OPENXML_OK);                              // +0.0 (0x0000000000000000)
    REQUIRE(set_formula(reopened.get(), "B2", "=0*-1") == OPENXML_OK);                            // +0.0 (0x0000000000000000)
    REQUIRE(set_formula(reopened.get(), "B3", "=0.1+0.2") == OPENXML_OK);                         // 0x3FD3333333333334
    REQUIRE(set_formula(reopened.get(), "B4", "=A3+A3") == OPENXML_OK);                           // 5e-324 + 5e-324 = 0x0000000000000002
    REQUIRE(set_formula(reopened.get(), "B5", "=A6/2") == OPENXML_OK);                            // DBL_MIN / 2 = 0x0008000000000000 (subnormal)
    // Non-FMA contraction witness: (1 + 2^-52)*(1 + 2^-52) - (1 + 2^-51) == 0.0 when FMA is disabled.
    REQUIRE(set_formula(reopened.get(), "B6", "=(1+POWER(2,-52))*(1+POWER(2,-52))-(1+POWER(2,-51))") == OPENXML_OK);
    REQUIRE(set_formula(reopened.get(), "B7", "=ROUND(2.5,0)") == OPENXML_OK);                    // 3
    REQUIRE(set_formula(reopened.get(), "B8", "=ROUND(-2.5,0)") == OPENXML_OK);                   // -3
    REQUIRE(set_formula(reopened.get(), "B9", "=MOD(-7,3)") == OPENXML_OK);                       // 2
    REQUIRE(set_formula(reopened.get(), "B10", "=1E308*10") == OPENXML_OK);                       // #NUM! (overflow)
    REQUIRE(set_formula(reopened.get(), "B11", "=SQRT(-1)") == OPENXML_OK);                       // #NUM! (NaN domain)
    REQUIRE(set_formula(reopened.get(), "B12", "=POWER(-1,0.5)") == OPENXML_OK);                  // #NUM! (NaN domain)
    REQUIRE(set_formula(reopened.get(), "B13", "=1/0") == OPENXML_OK);                            // #DIV/0!
    REQUIRE(set_formula(reopened.get(), "B14", "=POWER(0,-1)") == OPENXML_OK);                    // #DIV/0!
    REQUIRE(set_formula(reopened.get(), "B15", "=ROUND(1.005,2)") == OPENXML_OK);                 // 1.01
    REQUIRE(set_formula(reopened.get(), "B16", "=ROUND(-1.005,2)") == OPENXML_OK);                // -1.01

    REQUIRE(calculate_all(reopened.get()) == OPENXML_OK);

    struct NumExpect { uint32_t row0; uint64_t bits; };
    const NumExpect num_checks[] = {
        {0, 0x0000000000000000ULL}, // B1: +0.0
        {1, 0x0000000000000000ULL}, // B2: +0.0
        {2, 0x3FD3333333333334ULL}, // B3: 0.1 + 0.2
        {3, 0x0000000000000002ULL}, // B4: 2 * min_subnormal
        {4, 0x0008000000000000ULL}, // B5: DBL_MIN / 2
        {5, 0x0000000000000000ULL}, // B6: non-FMA exact 0.0
        {6, dbl_bits(3.0)},         // B7: ROUND(2.5, 0)
        {7, dbl_bits(-3.0)},        // B8: ROUND(-2.5, 0)
        {8, dbl_bits(2.0)},         // B9: MOD(-7, 3)
        {14, 0x3FF028F5C28F5C29ULL}, // B15: ROUND(1.005, 2)
        {15, 0xBFF028F5C28F5C29ULL}, // B16: ROUND(-1.005, 2)
    };
    for (const auto& ck : num_checks) {
        ProjectedCell pc{};
        REQUIRE(project_cell(reopened.get(), ck.row0, 1, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == ck.bits);
    }

    struct ErrExpect { uint32_t row0; uint8_t code; };
    const ErrExpect err_checks[] = {
        {9, OPENXML_SHEET_ERROR_CODE_NUM},
        {10, OPENXML_SHEET_ERROR_CODE_NUM},
        {11, OPENXML_SHEET_ERROR_CODE_NUM},
        {12, OPENXML_SHEET_ERROR_CODE_DIV_ZERO},
        {13, OPENXML_SHEET_ERROR_CODE_DIV_ZERO},
    };
    for (const auto& ck : err_checks) {
        ProjectedCell pc{};
        REQUIRE(project_cell(reopened.get(), ck.row0, 1, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == ck.code);
    }

    return 0;
}

int test_date_1900_leap_year_bug(openxml_env_t* env) {
    const std::string zip = build_workbook_xlsx(false); // 1900 date system
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc.doc) == OPENXML_OK);

    // Serial 0, 1, 59 (1900-02-28), 60 (phantom 1900-02-29), 61 (1900-03-01), 1462 (1904-01-01), 45351 (2024-02-29)
    REQUIRE(set_formula(doc.get(), "A1", "=DATE(1900,1,1)") == OPENXML_OK);        // 1
    REQUIRE(set_formula(doc.get(), "A2", "=DATE(1900,2,28)") == OPENXML_OK);       // 59
    REQUIRE(set_formula(doc.get(), "A3", "=DATE(1900,2,29)") == OPENXML_OK);       // 60 (Lotus 1-2-3 leap day)
    REQUIRE(set_formula(doc.get(), "A4", "=DATE(1900,3,1)") == OPENXML_OK);        // 61
    REQUIRE(set_formula(doc.get(), "A5", "=DATE(1900,3,0)") == OPENXML_OK);        // 60
    REQUIRE(set_formula(doc.get(), "A6", "=DATE(1900,2,30)") == OPENXML_OK);       // 61
    REQUIRE(set_formula(doc.get(), "A7", "=A4-A2") == OPENXML_OK);                 // 2 (includes phantom Feb 29)
    REQUIRE(set_formula(doc.get(), "A8", "=DATE(1904,1,1)") == OPENXML_OK);        // 1462
    REQUIRE(set_formula(doc.get(), "A9", "=DATE(2024,2,29)") == OPENXML_OK);       // 45351
    REQUIRE(set_formula(doc.get(), "A10", "=DATE(9999,12,31)") == OPENXML_OK);     // 2958465

    // Decompose serials 0, 59, 60, 61
    REQUIRE(set_formula(doc.get(), "B1", "=YEAR(0)*10000+MONTH(0)*100+DAY(0)") == OPENXML_OK);     // 19000100
    REQUIRE(set_formula(doc.get(), "B2", "=YEAR(59)*10000+MONTH(59)*100+DAY(59)") == OPENXML_OK);  // 19000228
    REQUIRE(set_formula(doc.get(), "B3", "=YEAR(60)*10000+MONTH(60)*100+DAY(60)") == OPENXML_OK);  // 19000229
    REQUIRE(set_formula(doc.get(), "B4", "=YEAR(61)*10000+MONTH(61)*100+DAY(61)") == OPENXML_OK);  // 19000301
    REQUIRE(set_formula(doc.get(), "B5", "=WEEKDAY(59,1)") == OPENXML_OK);                          // 3 (Tue in Excel 1900)
    REQUIRE(set_formula(doc.get(), "B6", "=WEEKDAY(60,1)") == OPENXML_OK);                          // 4 (Wed)
    REQUIRE(set_formula(doc.get(), "B7", "=WEEKDAY(61,1)") == OPENXML_OK);                          // 5 (Thu)
    REQUIRE(set_formula(doc.get(), "B8", "=YEAR(-1)") == OPENXML_OK);                               // #NUM!
    REQUIRE(set_formula(doc.get(), "B9", "=DATE(-1,1,1)") == OPENXML_OK);                           // #NUM!
    // WEEKDAY return_type 11..17 for serial 61 (Thursday) + invalid/overflow guards
    REQUIRE(set_formula(doc.get(), "C1", "=WEEKDAY(61,11)") == OPENXML_OK);                         // 4
    REQUIRE(set_formula(doc.get(), "C2", "=WEEKDAY(61,12)") == OPENXML_OK);                         // 3
    REQUIRE(set_formula(doc.get(), "C3", "=WEEKDAY(61,13)") == OPENXML_OK);                         // 2
    REQUIRE(set_formula(doc.get(), "C4", "=WEEKDAY(61,14)") == OPENXML_OK);                         // 1
    REQUIRE(set_formula(doc.get(), "C5", "=WEEKDAY(61,15)") == OPENXML_OK);                         // 7
    REQUIRE(set_formula(doc.get(), "C6", "=WEEKDAY(61,16)") == OPENXML_OK);                         // 6
    REQUIRE(set_formula(doc.get(), "C7", "=WEEKDAY(61,17)") == OPENXML_OK);                         // 5
    REQUIRE(set_formula(doc.get(), "C8", "=WEEKDAY(61,10)") == OPENXML_OK);                         // #NUM!
    REQUIRE(set_formula(doc.get(), "C9", "=WEEKDAY(61,1E20)") == OPENXML_OK);                       // #NUM!

    REQUIRE(calculate_all(doc.get()) == OPENXML_OK);

    const double col_a[] = {1.0, 59.0, 60.0, 61.0, 60.0, 61.0, 2.0, 1462.0, 45351.0, 2958465.0};
    for (uint32_t r = 0; r < 10; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 0, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == dbl_bits(col_a[r]));
    }
    const double col_b[] = {19000100.0, 19000228.0, 19000229.0, 19000301.0, 3.0, 4.0, 5.0};
    for (uint32_t r = 0; r < 7; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 1, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == dbl_bits(col_b[r]));
    }
    for (uint32_t r = 7; r <= 8; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 1, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NUM);
    }
    const double col_c[] = {4.0, 3.0, 2.0, 1.0, 7.0, 6.0, 5.0};
    for (uint32_t r = 0; r < 7; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 2, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == dbl_bits(col_c[r]));
    }
    for (uint32_t r = 7; r <= 8; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 2, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NUM);
    }
    return 0;
}

int test_date_1904_epoch(openxml_env_t* env) {
    const std::string zip = build_workbook_xlsx(true); // <workbookPr date1904="1"/>
    DocGuard doc;
    REQUIRE(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc.doc) == OPENXML_OK);

    REQUIRE(set_formula(doc.get(), "A1", "=DATE(1904,1,1)") == OPENXML_OK);        // 0
    REQUIRE(set_formula(doc.get(), "A2", "=DATE(1904,2,29)") == OPENXML_OK);       // 59 (real 1904 leap day)
    REQUIRE(set_formula(doc.get(), "A3", "=DATE(1904,3,1)") == OPENXML_OK);        // 60
    REQUIRE(set_formula(doc.get(), "A4", "=DATE(1904,3,2)") == OPENXML_OK);        // 61
    REQUIRE(set_formula(doc.get(), "A5", "=DATE(2024,2,29)") == OPENXML_OK);       // 43889 (45351 - 1462)
    REQUIRE(set_formula(doc.get(), "A6", "=DATE(1900,2,28)") == OPENXML_OK);       // #NUM! (before 1904-01-01)

    REQUIRE(set_formula(doc.get(), "B1", "=YEAR(0)*10000+MONTH(0)*100+DAY(0)") == OPENXML_OK);     // 19040101
    REQUIRE(set_formula(doc.get(), "B2", "=YEAR(59)*10000+MONTH(59)*100+DAY(59)") == OPENXML_OK);  // 19040229
    REQUIRE(set_formula(doc.get(), "B3", "=YEAR(60)*10000+MONTH(60)*100+DAY(60)") == OPENXML_OK);  // 19040301
    REQUIRE(set_formula(doc.get(), "B4", "=YEAR(61)*10000+MONTH(61)*100+DAY(61)") == OPENXML_OK);  // 19040302
    REQUIRE(set_formula(doc.get(), "B5", "=WEEKDAY(0,1)") == OPENXML_OK);                           // 6 (Fri)
    REQUIRE(set_formula(doc.get(), "B6", "=WEEKDAY(59,1)") == OPENXML_OK);                          // 2 (Mon)

    REQUIRE(calculate_all(doc.get()) == OPENXML_OK);

    const double col_a[] = {0.0, 59.0, 60.0, 61.0, 43889.0};
    for (uint32_t r = 0; r < 5; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 0, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == dbl_bits(col_a[r]));
    }
    {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), 5, 0, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NUM);
    }
    const double col_b[] = {19040101.0, 19040229.0, 19040301.0, 19040302.0, 6.0, 2.0};
    for (uint32_t r = 0; r < 6; ++r) {
        ProjectedCell pc{};
        REQUIRE(project_cell(doc.get(), r, 1, pc) == 0);
        REQUIRE(pc.kind == OPENXML_CELL_VALUE_KIND_FORMULA);
        REQUIRE(pc.error_code == OPENXML_SHEET_ERROR_CODE_NONE);
        REQUIRE(dbl_bits(pc.number) == dbl_bits(col_b[r]));
    }
    return 0;
}

int test_stream_cursor_subnormal_and_nan(openxml_env_t* env) {
    // Verify streaming writer/reader preserves subnormals bit-identically and rejects NaN/Inf.
    const std::string out_path = "ox4_40_26_numeric_stream.xlsx";
    std::remove(out_path.c_str());

    openxml_str_t path = str(out_path);
    openxml_str_t sname = str("Numeric");
    openxml_sheet_stream_writer_options_t wopts{};
    openxml_sheet_stream_writer_options_init(&wopts);
    openxml_sheet_stream_writer_set_string_mode(&wopts, OPENXML_SHEET_STREAM_STRING_MODE_INLINE);

    // Reject NaN and Inf (each invalid write latches writer error state, so use separate writers)
    for (uint64_t bad_bits : {0x7FF8000000000000ULL, 0x7FF0000000000000ULL}) {
        const std::string bad_path_str = "ox4_40_26_numeric_stream_bad.xlsx";
        std::remove(bad_path_str.c_str());
        openxml_str_t bad_path = str(bad_path_str);
        openxml_sheet_stream_writer_t* bw{};
        REQUIRE(openxml_sheet_stream_writer_create(env, &bad_path, &wopts, nullptr, &bw) == OPENXML_OK);
        REQUIRE(openxml_sheet_stream_writer_begin_sheet(bw, &sname, nullptr) == OPENXML_OK);
        openxml_cell_value_t bad_cell{};
        bad_cell.kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        bad_cell.number_val = bits_dbl(bad_bits);
        REQUIRE(openxml_sheet_stream_writer_write_row(bw, &bad_cell, 1u, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        openxml_sheet_stream_writer_release(bw);
        std::remove(bad_path_str.c_str());
    }

    openxml_sheet_stream_writer_t* w{};
    REQUIRE(openxml_sheet_stream_writer_create(env, &path, &wopts, nullptr, &w) == OPENXML_OK);
    REQUIRE(openxml_sheet_stream_writer_begin_sheet(w, &sname, nullptr) == OPENXML_OK);

    const uint64_t row_bits[] = {
        0x0000000000000001ULL, // 5e-324
        0x000FFFFFFFFFFFFFULL, // max subnormal
        0x0010000000000000ULL, // DBL_MIN
        0x7FEFFFFFFFFFFFFFULL, // DBL_MAX
        0x3FD3333333333334ULL, // 0.1 + 0.2
        dbl_bits(59.0),
        dbl_bits(60.0),
        dbl_bits(61.0),
    };
    constexpr uint32_t M = static_cast<uint32_t>(sizeof(row_bits) / sizeof(row_bits[0]));
    std::vector<openxml_cell_value_t> row(M);
    for (uint32_t i = 0; i < M; ++i) {
        row[i].kind = OPENXML_CELL_VALUE_KIND_NUMBER;
        row[i].number_val = bits_dbl(row_bits[i]);
    }
    REQUIRE(openxml_sheet_stream_writer_write_row(w, row.data(), M, nullptr) == OPENXML_OK);
    REQUIRE(openxml_sheet_stream_writer_end_sheet(w, nullptr) == OPENXML_OK);
    openxml_sheet_stream_stats_t wstats{};
    openxml_sheet_stream_stats_init(&wstats);
    REQUIRE(openxml_sheet_stream_writer_finish(w, &wstats, nullptr) == OPENXML_OK);
    openxml_sheet_stream_writer_release(w);

    openxml_sheet_stream_reader_options_t ropts{};
    openxml_sheet_stream_reader_options_init(&ropts);
    openxml_sheet_stream_reader_set_sheet(&ropts, sname);
    openxml_sheet_stream_reader_t* r{};
    REQUIRE(openxml_sheet_stream_reader_open(env, &path, &ropts, nullptr, &r) == OPENXML_OK);

    openxml_sheet_stream_row_t rv{};
    openxml_sheet_stream_row_init(&rv);
    uint32_t step = 0;
    const int32_t rc = openxml_sheet_stream_reader_next_row(r, &step, &rv, nullptr);
    REQUIRE(openxml_stream_is_row(rc, step));
    REQUIRE(rv.cells.len == M);
    const auto* got = static_cast<const openxml_sheet_stream_cell_t*>(rv.cells.ptr);
    for (uint32_t i = 0; i < M; ++i) {
        REQUIRE(got[i].kind == OPENXML_CELL_VALUE_KIND_NUMBER);
        REQUIRE(dbl_bits(got[i].number_value) == row_bits[i]);
    }
    openxml_sheet_stream_reader_release(r);
    std::remove(out_path.c_str());
    return 0;
}

} // namespace

int test_sheet_numeric_determinism() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_ieee754_subnormals_and_non_fma(env->get()));
    REQUIRE(!test_date_1900_leap_year_bug(env->get()));
    REQUIRE(!test_date_1904_epoch(env->get()));
    REQUIRE(!test_stream_cursor_subnormal_and_nan(env->get()));
    return 0;
}

#else
int test_sheet_numeric_determinism() { return 0; }
#endif
