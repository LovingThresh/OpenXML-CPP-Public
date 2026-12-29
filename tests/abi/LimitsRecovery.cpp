/**
 * @file LimitsRecovery.cpp
 * @brief Public C ABI & Fluent v4 regression tests for null/stale handle rejection,
 *        budget exhaustion and recovery, part XML truncation boundaries, corrupt
 *        package isolation across formats, strict range checks, and transaction
 *        atomicity.
 */

#include <openxml/fluent/Fluent.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "limits_recovery:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "limits_recovery:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

using namespace openxml::fluent;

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

std::string nested_xml(unsigned depth) {
    std::string xml;
    xml.reserve(depth * 7u + 16u);
    for (unsigned i = 0; i < depth; ++i) xml += "<a>";
    xml += "x";
    for (unsigned i = 0; i < depth; ++i) xml += "</a>";
    return xml;
}

#if OPENXML_ENABLE_WORD
std::string make_valid_docx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/document.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Hello</w:t></w:r></w:p></w:body></w:document>)"},
    });
}
#endif

#if OPENXML_ENABLE_SHEET
std::string make_valid_xlsx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"},
        {"xl/workbook.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
        {"xl/_rels/workbook.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>)"},
        {"xl/worksheets/sheet1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1"><v>1</v></c></row></sheetData></worksheet>)"},
    });
}
#endif

#if OPENXML_ENABLE_DECK
std::string make_valid_pptx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/></Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
    });
}
#endif

int test_cabi_null_and_closed_handles() {
    openxml_env_t* env{};
    REQUIRE_RC(openxml_env_create(nullptr, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    REQUIRE_RC(openxml_env_destroy(nullptr), OPENXML_ERR_INVALID_ARGUMENT);

    openxml_doc_t* doc{};
    REQUIRE_RC(openxml_doc_create(nullptr, &doc), OPENXML_ERR_INVALID_ARGUMENT);
    openxml_borrow_t borrow{};
    REQUIRE_RC(openxml_doc_borrow(nullptr, &borrow), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_doc_check(nullptr, &borrow), OPENXML_ERR_STALE_LOCATOR);

    openxml_tx_t* tx{};
    REQUIRE_RC(openxml_tx_begin(nullptr, nullptr, &tx), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_tx_rollback(nullptr), OPENXML_ERR_STALE_LOCATOR);
    openxml_tx_release(nullptr);

    openxml_view_t* view{};
    REQUIRE_RC(openxml_view_acquire(nullptr, &view), OPENXML_ERR_INVALID_ARGUMENT);
    openxml_view_release(nullptr);

    openxml_cancel_t* cancel{};
    REQUIRE_RC(openxml_cancel_create(nullptr, &cancel), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_cancel_request(nullptr), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_cancel_poll(nullptr), OPENXML_ERR_STALE_LOCATOR);
    openxml_cancel_release(nullptr);

    openxml_error_detail_t detail{};
    REQUIRE_RC(openxml_error_detail(nullptr, &detail), OPENXML_ERR_STALE_LOCATOR);
    openxml_error_release(nullptr);
    openxml_stage_release(nullptr);
    openxml_doc_release(nullptr);

    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    REQUIRE_RC(openxml_doc_create(env, &doc), OPENXML_OK);
    REQUIRE_RC(openxml_doc_borrow(doc, &borrow), OPENXML_OK);
    openxml_doc_release(doc);
    REQUIRE_RC(openxml_doc_borrow(doc, &borrow), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_doc_check(doc, &borrow), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_tx_begin(doc, &borrow, &tx), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    REQUIRE_RC(openxml_doc_create(env, &doc), OPENXML_ERR_STALE_LOCATOR);
    REQUIRE(openxml_can_unload() == 1);
    return 0;
}

int test_cabi_budget_and_part_limits() {
    auto verify_budget_reject_and_reload = [](std::string_view zip_bytes) -> int {
        openxml_env_options_t opts{};
        opts.hdr.struct_size = sizeof(opts);
        opts.present_bits[0] = (1ull << 0); // shared_baseline
        opts.shared_baseline = 128;
        openxml_env_t* env{};
        REQUIRE_RC(openxml_env_create(&opts, &env), OPENXML_OK);
        openxml_doc_t* doc{};
        const int rc = openxml_doc_open_zip(env, zip_bytes.data(), zip_bytes.size(), nullptr, &doc);
        REQUIRE(rc == OPENXML_ERR_BUDGET_EXCEEDED && doc == nullptr);
        uint64_t used = 1, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, OPENXML_BUDGET_SHARED_BASELINE, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0);
        REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);

        opts.shared_baseline = 32ull << 20;
        REQUIRE_RC(openxml_env_create(&opts, &env), OPENXML_OK);
        REQUIRE_RC(openxml_doc_open_zip(env, zip_bytes.data(), zip_bytes.size(), nullptr, &doc), OPENXML_OK);
        REQUIRE(doc != nullptr);
        openxml_doc_release(doc);
        REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
        return 0;
    };

#if OPENXML_ENABLE_WORD
    const auto docx = make_valid_docx();
    REQUIRE(verify_budget_reject_and_reload(docx) == 0);
#endif
#if OPENXML_ENABLE_SHEET
    const auto xlsx = make_valid_xlsx();
    REQUIRE(verify_budget_reject_and_reload(xlsx) == 0);
#endif
#if OPENXML_ENABLE_DECK
    const auto pptx = make_valid_pptx();
    REQUIRE(verify_budget_reject_and_reload(pptx) == 0);
#endif

#if OPENXML_ENABLE_WORD
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);
    const std::string utf8_part =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>你好世界Hello</w:t></w:r></w:p></w:body></w:document>)";
    const auto z = build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/document.xml", utf8_part},
    });
    auto u8 = [](std::string_view s) {
        return std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    };
    auto doc_r = env.open_zip(u8(z));
    REQUIRE(doc_r.has_value());
    Document doc = std::move(*doc_r);
    openxml_view_t* view{};
    REQUIRE_RC(openxml_view_acquire(doc.get(), &view), OPENXML_OK);

    openxml_cmd_package_read_part_xml_t req{};
    req.hdr.struct_size = sizeof(req);
    req.part_uri = cstr("/word/document.xml");
    req.present_bits[0] = (1ull << 0);
    req.max_bytes = 0;
    openxml_result_t* res{};
    REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr), OPENXML_ERR_INVALID_ARGUMENT);

    req.max_bytes = utf8_part.size();
    REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr), OPENXML_OK);
    {
        ValueTree full(res);
        auto xml_node = full.find_child(0, "xml");
        REQUIRE(xml_node.valid() && xml_node.kind() == OPENXML_VALUE_KIND_TEXT);
        REQUIRE(xml_node.text() == utf8_part);
        auto trunc_node = full.find_child(0, "truncated");
        REQUIRE(!trunc_node.valid() || !trunc_node.boolean());
    }

    req.max_bytes = utf8_part.find("\xE4\xBD\xA0\xE5\xA5\xBD") + 1; // cut inside UTF-8 multibyte sequence
    REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML, &req, &res, nullptr), OPENXML_OK);
    {
        ValueTree trunc(res);
        auto trunc_node = trunc.find_child(0, "truncated");
        REQUIRE(trunc_node.valid() && trunc_node.kind() == OPENXML_VALUE_KIND_BOOL && trunc_node.boolean());
        auto xml_node = trunc.find_child(0, "xml");
        REQUIRE(xml_node.valid() && xml_node.kind() == OPENXML_VALUE_KIND_TEXT);
        REQUIRE(xml_node.text().size() <= req.max_bytes);
    }

    openxml_view_release(view);
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
#endif
    return 0;
}

int test_cabi_corrupt_recovery_all_formats() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const std::string non_zip = "not a zip archive at all";
    const std::string trunc_zip("PK\x03\x04\x14\x00\x00\x00", 8);
    const std::string deep_part = nested_xml(300);
    const std::string deep_docx = build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/document.xml", deep_part},
    });
    const std::string bad_xml_xlsx = build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"},
        {"xl/workbook.xml", "<workbook><broken"},
    });

    for (const std::string* bad : {&non_zip, &trunc_zip, &deep_docx, &bad_xml_xlsx}) {
        openxml_doc_t* d{};
        const int rc = openxml_doc_open_zip(env.get(), bad->data(), bad->size(), nullptr, &d);
        REQUIRE(rc != OPENXML_OK && d == nullptr);
    }
    REQUIRE(env.all_budgets_zero());

    auto check_valid = [&](std::string_view bytes) -> int {
        const std::span<const uint8_t> sp(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        auto d = env.open_zip(sp);
        REQUIRE(d.has_value());
        auto saved = d->save_zip();
        REQUIRE(saved.has_value() && !saved->bytes().empty());
        const std::span<const uint8_t> saved_sp(reinterpret_cast<const uint8_t*>(saved->bytes().data()), saved->bytes().size());
        auto reopen = env.open_zip(saved_sp);
        REQUIRE(reopen.has_value());
        return 0;
    };
#if OPENXML_ENABLE_WORD
    REQUIRE(check_valid(make_valid_docx()) == 0);
#endif
#if OPENXML_ENABLE_SHEET
    REQUIRE(check_valid(make_valid_xlsx()) == 0);
#endif
#if OPENXML_ENABLE_DECK
    REQUIRE(check_valid(make_valid_pptx()) == 0);
#endif
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_cabi_range_and_batch_atomicity() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

#if OPENXML_ENABLE_SHEET
    {
        const auto xlsx = make_valid_xlsx();
        const std::span<const uint8_t> xlsx_sp(reinterpret_cast<const uint8_t*>(xlsx.data()), xlsx.size());
        auto doc_r = env.open_zip(xlsx_sp);
        REQUIRE(doc_r.has_value());
        Document doc = std::move(*doc_r);
        const auto before = doc.save_zip();
        REQUIRE(before.has_value());
        const uint64_t rev0 = doc.revision().value();

        auto sh = doc.sheet();
        REQUIRE(!sh.merge_cells("sheet:0", "B5:A1").has_value());
        REQUIRE(!sh.merge_cells("sheet:0", "INVALID").has_value());
        REQUIRE(doc.revision().value() == rev0);

        // Multi-op tx: first write succeeds, second op fails; verify tx either rolls back cleanly
        // or was already auto-aborted, and document revision + exact saved bytes stay untouched.
        auto tx_r = doc.begin_tx();
        REQUIRE(tx_r.has_value());
        Transaction tx = std::move(*tx_r);
        auto sh_tx = doc.sheet(&tx);
        openxml_cell_value_t cell_val = CellValue::text("Temp");
        REQUIRE(sh_tx.write_matrix("sheet:0", 1, 0, 1, 1, std::span(&cell_val, 1)).has_value());
        REQUIRE(!sh_tx.merge_cells("sheet:0", "Z9:A1").has_value());
        auto rb = tx.rollback();
        (void)rb;
        tx.reset();
        REQUIRE(doc.revision().value() == rev0);
        const auto after = doc.save_zip();
        REQUIRE(after.has_value());
        REQUIRE(after->bytes().size() == before->bytes().size());
        REQUIRE(std::memcmp(after->bytes().data(), before->bytes().data(), after->bytes().size()) == 0);
        doc.reset();
    }
#endif

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

} // namespace

int main() {
    try {
        if (test_cabi_null_and_closed_handles() != 0) return 1;
        if (test_cabi_budget_and_part_limits() != 0) return 1;
        if (test_cabi_corrupt_recovery_all_formats() != 0) return 1;
        if (test_cabi_range_and_batch_atomicity() != 0) return 1;
        std::printf("limits_recovery: all checks passed\n");
        return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "limits_recovery EXCEPTION: %s (code=%d)\n", ex.what(), ex.error().code);
        return 2;
    }
}
