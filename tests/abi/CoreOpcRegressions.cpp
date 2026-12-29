/**
 * @file CoreOpcRegressions.cpp
 * @brief Core/OPC/TX/Protocol behavioral regressions covering XML escaping and
 *        opaque part fidelity, Flat OPC round-trip idempotency, differential
 *        validation, UTF-8 path finalize/reopen, expected SHA-256 rejection,
 *        pre-cancelled operations, stale borrow vs pinned ReadView, transaction
 *        savepoints, structured error details, and L3 JSON rejection parity.
 */

#include <openxml/fluent/Fluent.hpp>
#include <openxml/c/openxml_stream.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#include "openxml_protocol.h"
namespace openxml::protocol::testing { extern thread_local size_t reserved_frees; }
#endif

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "core_opc_regressions:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "core_opc_regressions:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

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

std::string make_docx(bool with_opaque = true) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        + std::string(with_opaque ? R"(<Default Extension="bin" ContentType="application/octet-stream"/>)" : "")
        + R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
          R"(</Types>)";
    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/document.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Base</w:t></w:r></w:p><w:sectPr><w:pgSz w:w="11906" w:h="16838"/></w:sectPr></w:body></w:document>)"},
    };
    if (with_opaque) {
        entries.push_back({"customXml/opaque.bin", std::string("\xDE\xAD\xBE\xEF\x00\x01\x02\x03", 8)});
    }
    return build_zip(entries);
}

#if OPENXML_ENABLE_SHEET
std::string make_xlsx() {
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
std::string make_pptx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/></Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
    });
}
#endif

std::string read_part(const Document& doc, std::string_view uri) {
    auto v = doc.acquire_view();
    if (!v) return {};
    auto lease = v->part(uri);
    if (!lease) return {};
    const auto b = lease->bytes();
    return std::string(reinterpret_cast<const char*>(b.data()), b.size());
}

int test_core_xml_escaping_and_part_fidelity() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const std::string special = "\xE5\x90\x88\xE5\x90\x8C & <\xE6\x9D\xA1\xE6\xAC\xBE> \"2026\" 'ok'";
    const auto docx = make_docx(true);
    auto doc = env.open_zip(u8span(docx));
    REQUIRE(doc.has_value());

    const std::string bin_before = read_part(*doc, "/customXml/opaque.bin");
    REQUIRE(bin_before.size() == 8);

#if OPENXML_ENABLE_WORD
    REQUIRE(doc->word().add_paragraph(special).has_value());
#endif
    {
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.title = cstr(special);
        req.creator = cstr("Author & <Co>");
        req.keywords = cstr("a,b,\"c\"");
        req.present_bits[0] = (1ull << 0) | (1ull << 2) | (1ull << 3);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, &req, &rcpt, nullptr), OPENXML_OK);
    }
    REQUIRE(read_part(*doc, "/customXml/opaque.bin") == bin_before);
    const std::string doc_xml = read_part(*doc, "/word/document.xml");
    REQUIRE(doc_xml.find("&amp;") != std::string::npos);
    REQUIRE(doc_xml.find("&lt;") != std::string::npos);
    REQUIRE(doc_xml.find("&gt;") != std::string::npos);

    {
        const auto saved = doc->save_zip();
        REQUIRE(saved.has_value());
        auto reopen = env.open_zip(u8span(std::string_view(reinterpret_cast<const char*>(saved->bytes().data()), saved->bytes().size())));
        REQUIRE(reopen.has_value());
        REQUIRE(read_part(*reopen, "/customXml/opaque.bin") == bin_before);
        REQUIRE(reopen->validate().value().clean());
        reopen->reset();
    }
    doc->reset();

#if OPENXML_ENABLE_SHEET
    {
        const auto xlsx = make_xlsx();
        auto sd = env.open_zip(u8span(xlsx));
        REQUIRE(sd.has_value());
        openxml_cell_value_t cell = CellValue::text(special);
        REQUIRE(sd->sheet().write_matrix("sheet:0", 1, 0, 1, 1, std::span(&cell, 1)).has_value());
        const std::string sxml = read_part(*sd, "/xl/worksheets/sheet1.xml");
        REQUIRE(sxml.find("&amp;") != std::string::npos && sxml.find("&lt;") != std::string::npos);
        REQUIRE(sd->validate().value().clean());
        sd->reset();
    }
#endif

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_core_flat_opc_and_differential_validation() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    auto roundtrip_flat = [&](std::string_view zip_bytes) -> int {
        auto d = env.open_zip(u8span(zip_bytes));
        REQUIRE(d.has_value());
        const auto flat1 = d->save_flat();
        REQUIRE(flat1.has_value());
        const std::string_view f1(reinterpret_cast<const char*>(flat1->bytes().data()), flat1->bytes().size());
        auto d2 = env.open_flat(f1);
        REQUIRE(d2.has_value());
        const auto flat2 = d2->save_flat();
        REQUIRE(flat2.has_value());
        const std::string_view f2(reinterpret_cast<const char*>(flat2->bytes().data()), flat2->bytes().size());
        REQUIRE(f1 == f2);
        REQUIRE(d2->validate().value().clean());
        d2->reset();
        d->reset();
        return 0;
    };

    REQUIRE(roundtrip_flat(make_docx(false)) == 0);
#if OPENXML_ENABLE_SHEET
    REQUIRE(roundtrip_flat(make_xlsx()) == 0);
#endif
#if OPENXML_ENABLE_DECK
    REQUIRE(roundtrip_flat(make_pptx()) == 0);
#endif

    // Malformed Flat OPC rejected without tainting Env.
    REQUIRE(!env.open_flat("<pkg:package broken").has_value());

    // Differential validation catches invalid XML inside transaction; rollback leaves (0,0,0).
    {
        const auto docx = make_docx(false);
        auto d = env.open_zip(u8span(docx));
        REQUIRE(d.has_value());
        REQUIRE(d->validate().value().clean());
        auto tx = d->begin_tx();
        REQUIRE(tx.has_value());
        const openxml_str_t part_name = cstr("word/document.xml");
        const openxml_str_t bad_xml = cstr("<w:bogus xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"/>");
        const int wrc = openxml_tx_write_xml(tx->get(), &part_name, &bad_xml, nullptr);
        if (wrc == OPENXML_OK) {
            auto rep = d->validate(&*tx);
            REQUIRE(rep.has_value() && rep->summary.introduced > 0);
        }
        (void)tx->rollback();
        tx->reset();
        REQUIRE(d->validate().value().clean());
        d->reset();
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_core_utf8_save_cancel_and_stale_guards() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    namespace fs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string path_utf8 = [&] {
        const auto dir_u8 = fs::temp_directory_path().u8string();
        std::string s(reinterpret_cast<const char*>(dir_u8.data()), dir_u8.size());
        if (!s.empty() && s.back() != '/' && s.back() != '\\') s.push_back('/');
        s += "ox_utf8_\xE6\xB5\x8B\xE8\xAF\x95 \xE6\x96\x87\xE6\xA1\xA3_";
        s += std::to_string(stamp);
        s += ".docx";
        return s;
    }();
    const fs::path utf8_path(std::u8string_view(reinterpret_cast<const char8_t*>(path_utf8.data()), path_utf8.size()));

    const auto docx = make_docx(false);
    auto d = env.open_zip(u8span(docx));
    REQUIRE(d.has_value());

    // 1. Pre-cancelled save_zip returns OPENXML_ERR_CANCELLED.
    {
        openxml_cancel_t* raw_cancel{};
        REQUIRE_RC(openxml_cancel_create(env.get(), &raw_cancel), OPENXML_OK);
        REQUIRE_RC(openxml_cancel_request(raw_cancel), OPENXML_OK);
        CancelToken cancel(raw_cancel);
        auto saved = d->save_zip(&cancel);
        REQUIRE(!saved.has_value() && saved.error().code == OPENXML_ERR_CANCELLED);
    }

    // 2. Finalize staged transaction to UTF-8 path with CJK + space, then reject wrong expected_sha256.
    {
        auto tx = d->begin_tx();
        REQUIRE(tx.has_value());
#if OPENXML_ENABLE_WORD
        REQUIRE(d->word(&*tx).add_paragraph("UTF-8 path publish").has_value());
#endif
        openxml_stage_t* stage{};
        openxml_publish_key_t key{};
        key.principal_id = cstr("core-test");
        key.session_epoch = 1;
        key.client_idempotency_key = cstr("utf8-save-1");
        REQUIRE_RC(openxml_tx_stage(tx->get(), OPENXML_STAGE_FORMAT_ZIP, &key, 0, nullptr, &stage), OPENXML_OK);
        const openxml_str_t pstr = cstr(path_utf8);
        openxml_publish_receipt_t pub{};
        REQUIRE_RC(openxml_stage_finalize_file(stage, &pstr, nullptr, &pub), OPENXML_OK);
        openxml_stage_release(stage);
        REQUIRE(pub.outcome == OPENXML_PUBLISH_OUTCOME_PUBLISHED);
        tx->reset();

        auto reopened = env.open_zip_file(path_utf8);
        REQUIRE(reopened.has_value());
        REQUIRE(reopened->validate().value().clean());
        reopened->reset();
    }
    {
        auto tx = d->begin_tx();
        REQUIRE(tx.has_value());
#if OPENXML_ENABLE_WORD
        REQUIRE(d->word(&*tx).add_paragraph("Should not overwrite").has_value());
#endif
        openxml_stage_t* stage{};
        openxml_publish_key_t key{};
        key.principal_id = cstr("core-test");
        key.session_epoch = 1;
        key.client_idempotency_key = cstr("utf8-save-bad-sha");
        REQUIRE_RC(openxml_tx_stage(tx->get(), OPENXML_STAGE_FORMAT_ZIP, &key, 0, nullptr, &stage), OPENXML_OK);
        const openxml_str_t pstr = cstr(path_utf8);
        const openxml_str_t wrong_sha = cstr("0000000000000000000000000000000000000000000000000000000000000000");
        openxml_publish_receipt_t pub{};
        REQUIRE(openxml_stage_finalize_file(stage, &pstr, &wrong_sha, &pub) != OPENXML_OK);
        openxml_stage_release(stage);
        tx->reset();
    }
    std::error_code ec;
    fs::remove(utf8_path, ec);

    // 3. Stale borrow rejected after intervening commit while pinned ReadView keeps old revision.
    {
        const auto old_borrow = d->borrow();
        REQUIRE(old_borrow.has_value());
        auto pinned = d->acquire_view();
        REQUIRE(pinned.has_value());
        const auto old_xml = read_part(*d, "/word/document.xml");
#if OPENXML_ENABLE_WORD
        REQUIRE(d->word().add_paragraph("New revision").has_value());
#endif
        openxml_tx_t* stale_tx{};
        REQUIRE_RC(openxml_tx_begin(d->get(), &*old_borrow, &stale_tx), OPENXML_ERR_STALE_LOCATOR);
        auto p_lease = pinned->part("/word/document.xml");
        REQUIRE(p_lease.has_value());
        const std::string_view p_xml(reinterpret_cast<const char*>(p_lease->bytes().data()), p_lease->bytes().size());
        REQUIRE(p_xml == old_xml);
    }

    d->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_core_tx_savepoints_and_protocol_parity() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto docx = make_docx(false);
    auto d = env.open_zip(u8span(docx));
    REQUIRE(d.has_value());

    // 1. Savepoint rollback_to drops edit B while keeping edit A.
    {
        auto tx = d->begin_tx();
        REQUIRE(tx.has_value());
#if OPENXML_ENABLE_WORD
        REQUIRE(d->word(&*tx).add_paragraph("KEEP_A").has_value());
#endif
        const auto sp = tx->savepoint();
        REQUIRE(sp.has_value());
#if OPENXML_ENABLE_WORD
        REQUIRE(d->word(&*tx).add_paragraph("DROP_B").has_value());
#endif
        REQUIRE(tx->rollback_to(*sp).has_value());
        REQUIRE(tx->commit().has_value());
        tx->reset();
    }
    const std::string final_xml = read_part(*d, "/word/document.xml");
    REQUIRE(final_xml.find("KEEP_A") != std::string::npos);
    REQUIRE(final_xml.find("DROP_B") == std::string::npos);
    REQUIRE(d->validate().value().clean());

    // 2. Structured error detail on invalid command.
    {
        openxml_error_t* err{};
        openxml_edit_receipt_t rcpt{};
        const int rc = openxml_cmd_exec(d->get(), nullptr, 0xDEADBEEFu, nullptr, &rcpt, &err);
        REQUIRE(rc != OPENXML_OK);
        if (err) {
            openxml_error_detail_t detail{};
            REQUIRE_RC(openxml_error_detail(err, &detail), OPENXML_OK);
            REQUIRE(detail.code == rc);
            openxml_error_release(err);
        }
    }

#ifdef TEST_PROTOCOL
    // 3. L3 JSON unknown op and malformed JSON rejected without advancing revision.
    {
        using namespace openxml::protocol;
        const uint64_t rev = d->revision().value();
        openxml_edit_receipt_t rcpt{};
        openxml_error_t* err{};
        REQUIRE(execute(d->get(), nullptr, "no.such.op", Encoding::Json, "{}", &rcpt, &err) != OPENXML_OK);
        if (err) { openxml_error_release(err); err = nullptr; }
        REQUIRE(execute(d->get(), nullptr, "word.text.add_paragraph", Encoding::Json, R"({"text":)", &rcpt, &err) != OPENXML_OK);
        if (err) { openxml_error_release(err); err = nullptr; }
        REQUIRE(d->revision().value() == rev);
    }
#endif

    d->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_new_xml_part_validation_parity() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto docx = make_docx(false);
    auto d = env.open_zip(u8span(docx));
    REQUIRE(d.has_value());

    const uint64_t rev_before = d->revision().value();
    const auto bad_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:comments xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:unknownChild/></w:comments>)";
    {
        auto tx = d->begin_tx();
        REQUIRE(tx.has_value());
        auto wr = d->package(&*tx).write_part_xml("word/comments.xml", bad_xml);
        if (wr.has_value()) {
            const auto commit_res = tx->commit();
            REQUIRE(!commit_res.has_value());
        }
        tx->reset();
    }
    REQUIRE(d->revision().value() == rev_before);
    REQUIRE(!d->part("word/comments.xml").has_value());

    d->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_multipart_index_and_view_isolation() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    for (std::size_t extra_parts : {256u, 2048u}) {
        std::vector<ZipEntry> entries = {
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
             R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
             R"(<Default Extension="xml" ContentType="application/xml"/>)"
             R"(<Default Extension="txt" ContentType="text/plain"/>)"
             R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
             R"(</Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
             R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
             R"(</Relationships>)"},
            {"word/document.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Hello</w:t></w:r></w:p></w:body></w:document>)"},
        };
        for (std::size_t i = 0; i < extra_parts; ++i) {
            entries.push_back({"customXml/item" + std::to_string(i) + ".txt", "p" + std::to_string(i)});
        }
        const auto zip = build_zip(entries);
        auto d = env.open_zip(u8span(zip));
        REQUIRE(d.has_value());
        auto pinned = d->acquire_view();
        REQUIRE(pinned.has_value());

        const std::string last_uri = "customXml/item" + std::to_string(extra_parts - 1) + ".txt";
        auto before_lease = pinned->part(last_uri);
        REQUIRE(before_lease.has_value());
        REQUIRE(before_lease->as_string_view() == "p" + std::to_string(extra_parts - 1));

        // Adding a new part inside a tx keeps the pinned view isolated from the new key.
        static const uint8_t kTinyPng[] = {
            0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
            0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
            0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
            0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89,
            0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41, 0x54,
            0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x01,
            0x0D, 0x0A, 0x2D, 0xB4,
            0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82
        };
        {
            auto tx = d->begin_tx();
            REQUIRE(tx.has_value());
            REQUIRE(d->package(&*tx).add_image_resource(kTinyPng, "image/png", "pinned_test.png").has_value());
            REQUIRE(tx->commit().has_value());
        }
        REQUIRE(!pinned->part("word/media/pinned_test.png").has_value());
        REQUIRE(d->part("word/media/pinned_test.png").has_value());
        REQUIRE(pinned->part(last_uri).has_value());
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_validation_serial_fallback_releases_staging() {
    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
         R"(</Relationships>)"},
        {"word/document.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>OK</w:t></w:r></w:p></w:body></w:document>)"},
    };
    // Add 12 newly-validated XML parts that each produce multiple schema issues with keys.
    std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)";
    for (int i = 0; i < 12; ++i) {
        const std::string uri = "word/header" + std::to_string(i) + ".xml";
        ct += R"(<Override PartName="/)" + uri +
              R"(" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>)";
        entries.push_back({uri,
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<w:hdr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:p/></w:hdr>)"});
    }
    ct += "</Types>";
    entries[0].data = ct;
    const auto zip = build_zip(entries);

    auto collect_issues = [&](uint64_t staging_limit, std::vector<std::string>& out,
                              uint64_t& historical, uint64_t& current) -> int32_t {
        EnvOptions opts;
        if (staging_limit > 0) opts.staging(staging_limit);
        auto env_r = Env::create(opts);
        if (!env_r) return env_r.error().code;
        Env env = std::move(*env_r);
        int32_t rc = OPENXML_OK;
        {
            auto d = env.open_zip(u8span(zip));
            if (!d) return d.error().code;
            auto tx = d->begin_tx();
            if (!tx) return tx.error().code;
            for (int i = 0; i < 12; ++i) {
                const std::string uri = "word/header" + std::to_string(i) + ".xml";
                std::string xml =
                    R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                    R"(<w:hdr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)";
                for (int j = 0; j < 4; ++j) {
                    xml += R"(<w:abstractNum><w:name w:val="a"/><w:name w:val="b"/><w:nsid w:val="00000001"/></w:abstractNum>)";
                }
                xml += "</w:hdr>";
                const auto wr = d->package(&*tx).write_part_xml(uri, xml, {}, false, false);
                if (!wr) return wr.error().code;
            }
            openxml_validation_report_t rep{};
            std::vector<openxml_validation_issue_t> buf(256);
            rc = openxml_doc_validate(d->get(), tx->get(), &rep, buf.data(),
                                      static_cast<uint32_t>(buf.size()), nullptr);
            if (rc == OPENXML_OK) {
                historical = rep.historical;
                current = rep.current;
                out.clear();
                for (uint32_t i = 0; i < rep.reported; ++i) {
                    out.push_back(std::to_string(buf[i].part_index) + "|" +
                                  std::to_string(buf[i].code) + "|" +
                                  std::to_string(buf[i].occurrence) + "|" +
                                  std::to_string(buf[i].path_id) + "|" +
                                  std::to_string(buf[i].introduced));
                }
            }
            (void)tx->rollback();
        }
        if (!env.all_budgets_zero()) return -999;
        if (!env.destroy()) return -998;
        return rc;
    };

    std::vector<std::string> baseline;
    uint64_t base_hist = 0, base_curr = 0;
    REQUIRE(collect_issues(0, baseline, base_hist, base_curr) == OPENXML_OK);
    REQUIRE(base_curr >= 12);

    // Sweep progressively tighter staging limits covering parallel job/key OOM fallback.
    // Every succeeding run must match baseline order/contents with zero duplicates.
    bool saw_tight_success = false;
    for (uint64_t cap : {65536u, 32768u, 16384u, 12288u, 8192u, 4096u}) {
        std::vector<std::string> got;
        uint64_t h = 0, c = 0;
        const int32_t rc = collect_issues(cap, got, h, c);
        REQUIRE(rc == OPENXML_OK || rc == OPENXML_ERR_BUDGET_EXCEEDED);
        if (rc == OPENXML_OK) {
            REQUIRE(h == base_hist);
            REQUIRE(c == base_curr);
            REQUIRE(got == baseline);
            if (cap <= 16384u) saw_tight_success = true;
        }
    }
    REQUIRE(saw_tight_success);
    return 0;
}

int test_concurrent_save_validate_and_view_acquire() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto docx = make_docx(true);
    {
        auto doc = env.open_zip(u8span(docx));
        REQUIRE(doc.has_value());
        std::atomic<bool> stop{false};
        std::atomic<int> err{0};
        std::atomic<int> saves_ok{0};
        std::atomic<int> validates_ok{0};
        std::atomic<int> views_ok{0};

        std::thread saver([&]() {
            while (!stop.load(std::memory_order_acquire)) {
                auto saved = doc->save_zip();
                if (!saved) { err.store(1); return; }
                auto re = env.open_zip(saved->bytes());
                if (!re) { err.store(2); return; }
                auto part = re->part("word/document.xml");
                if (!part || part->as_string_view().find("w:document") == std::string_view::npos) {
                    err.store(3);
                    return;
                }
                saves_ok.fetch_add(1, std::memory_order_relaxed);
            }
        });
        std::thread validator([&]() {
            while (!stop.load(std::memory_order_acquire)) {
                auto rep = doc->validate();
                if (!rep || !rep->no_regressions()) { err.store(4); return; }
                validates_ok.fetch_add(1, std::memory_order_relaxed);
            }
        });
        std::vector<std::thread> readers;
        for (int t = 0; t < 4; ++t) {
            readers.emplace_back([&]() {
                while (!stop.load(std::memory_order_acquire)) {
                    auto v = doc->acquire_view();
                    if (!v) { err.store(5); return; }
                    auto p = v->part("word/document.xml");
                    if (!p || p->as_string_view().find("w:document") == std::string_view::npos) {
                        err.store(6);
                        return;
                    }
                    views_ok.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }

#if OPENXML_ENABLE_WORD
        for (int w = 0; w < 20 && err.load() == 0; ++w) {
            auto r = doc->word().add_paragraph("concurrent_para_" + std::to_string(w));
            if (!r) { err.store(7); break; }
        }
#endif
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (err.load() == 0 && std::chrono::steady_clock::now() < deadline &&
               (saves_ok.load() == 0 || validates_ok.load() == 0 || views_ok.load() == 0)) {
            std::this_thread::yield();
        }
        stop.store(true, std::memory_order_release);
        saver.join();
        validator.join();
        for (auto& th : readers) th.join();

        REQUIRE(err.load() == 0);
        REQUIRE(saves_ok.load() > 0 && validates_ok.load() > 0 && views_ok.load() > 0);
        const auto final_saved = doc->save_zip();
        REQUIRE(final_saved.has_value());
        auto final_re = env.open_zip(final_saved->bytes());
        REQUIRE(final_re.has_value() && final_re->validate().value().no_regressions());
    }
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_xml_large_attribute_tags() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    auto make_doc_with_attrs = [&](const std::string& attrs_xml) {
        return build_zip({
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
             R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
             R"(<Default Extension="xml" ContentType="application/xml"/>)"
             R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
             R"(</Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
             R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
             R"(</Relationships>)"},
            {"word/document.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p )" +
             attrs_xml + R"(/></w:body></w:document>)"},
        });
    };

    // Valid tag with >80 distinct prefixed attributes.
    std::string valid_ns_attrs;
    for (int i = 0; i < 45; ++i) {
        valid_ns_attrs += "xmlns:p" + std::to_string(i) + "=\"urn:test:ns" + std::to_string(i) + "\" ";
    }
    for (int i = 0; i < 45; ++i) {
        valid_ns_attrs += "p" + std::to_string(i) + ":a" + std::to_string(i) + "=\"v\" ";
    }
    {
        const auto zip = make_doc_with_attrs(valid_ns_attrs);
        auto d = env.open_zip(u8span(zip));
        REQUIRE(d.has_value());
    }

    // Duplicate expanded attribute across distinct prefixes past inline limit.
    {
        std::string dup_ns = valid_ns_attrs + R"(xmlns:alias="urn:test:ns40" alias:a40="dup")";
        const auto zip = make_doc_with_attrs(dup_ns);
        auto d = env.open_zip(u8span(zip));
        REQUIRE(!d.has_value());
    }

    // Duplicate raw unqualified attribute past inline limit.
    {
        std::string raw_dup;
        for (int i = 0; i < 85; ++i) raw_dup += "a" + std::to_string(i) + "=\"v\" ";
        raw_dup += "a50=\"dup\"";
        const auto zip = make_doc_with_attrs(raw_dup);
        auto d = env.open_zip(u8span(zip));
        REQUIRE(!d.has_value());
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_deferred_part_verification_cache_and_corruption() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const std::string header_ok =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:hdr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:p><w:r><w:t>hdr</w:t></w:r></w:p></w:hdr>)";
    auto make_with_header = [&](const std::string& hdr_xml) {
        return build_zip({
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
             R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
             R"(<Default Extension="xml" ContentType="application/xml"/>)"
             R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
             R"(<Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>)"
             R"(</Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
             R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
             R"(</Relationships>)"},
            {"word/document.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
             R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p/></w:body></w:document>)"},
            {"word/header1.xml", hdr_xml},
        });
    };

    // Valid deferred stored part: repeated reads succeed cleanly.
    {
        const auto zip = make_with_header(header_ok);
        auto d = env.open_zip(u8span(zip));
        REQUIRE(d.has_value());
        for (int i = 0; i < 6; ++i) {
            auto p = d->part("word/header1.xml");
            REQUIRE(p.has_value());
            REQUIRE(p->as_string_view().find("hdr") != std::string_view::npos);
        }
    }

    // Corrupted XML in deferred stored part still fails on access.
    {
        const auto zip = make_with_header("<w:hdr><unclosed>");
        auto d = env.open_zip(u8span(zip));
        if (d.has_value()) {
            REQUIRE(!d->part("word/header1.xml").has_value());
        }
    }

    // Corrupted payload byte (CRC mismatch) in deferred stored part fails on access.
    {
        std::string zip = make_with_header(header_ok);
        const auto pos = zip.find(">hdr<");
        REQUIRE(pos != std::string::npos);
        zip[pos + 1] = 'X';
        auto d = env.open_zip(u8span(zip));
        if (d.has_value()) {
            REQUIRE(!d->part("word/header1.xml").has_value());
        }
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

#ifdef TEST_PROTOCOL
int test_copy_replies(const openxml_view_t* view, const std::filesystem::path& dir) {
    using namespace openxml::protocol;
    using namespace openxml::protocol::testing;
    constexpr std::string_view op = "package.copy_package";
    const auto tools = catalog(Catalog::Mcp, Encoding::Json, op);
    REQUIRE(tools.find(R"("readOnlyHint":false)") != std::string::npos);
    REQUIRE(catalog(Catalog::Agent, Encoding::Json, op).find(R"("mutates":false)") != std::string::npos);
    for (Encoding enc : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        const int raw = static_cast<int>(enc);
        const auto path = dir / ("reply-" + std::to_string(raw) + ".docx");
        const auto file = transcode(Encoding::Json, enc, DumpJson(JsonObject{{"path", path.generic_string()}}));
        const auto memory = transcode(Encoding::Json, enc, R"({"output_base64":true})");
        REQUIRE(file && memory);
        std::string reply;
        auto invoke = [&](const std::string& payload, AllocFault fault) -> int {
            char* bytes = nullptr;
            size_t len = 123;
            set_alloc_fault_for_test(fault);
            const auto rc = openxml_protocol_execute_encoded(nullptr, view, op.data(), op.size(), raw,
                                                            payload.data(), payload.size(), &bytes, &len);
            set_alloc_fault_for_test(AllocFault::None);
            reply.clear();
            if (!bytes) return len == 0 ? rc : -1;
            const auto decoded = transcode(enc, Encoding::Json, {bytes, len});
            openxml_protocol_free(bytes);
            if (!decoded) return -1;
            reply = *decoded;
            return rc;
        };
        const auto frees = reserved_frees;
        for (int i = 0; i < 100; ++i) {
            REQUIRE_RC(invoke(*file, AllocFault::AfterReserve), OPENXML_ERR_BUDGET_EXCEEDED);
            REQUIRE(reply.empty());
        }
        REQUIRE(reserved_frees == frees + 100 && !std::filesystem::exists(path));
        REQUIRE_RC(invoke(*memory, AllocFault::None), OPENXML_OK);
        REQUIRE(reply.size() > 512 && reply.find("base64") != std::string::npos);
        for (auto fault : {AllocFault::EncodeReply, AllocFault::CopyOut}) {
            REQUIRE_RC(invoke(*memory, fault), OPENXML_ERR_BUDGET_EXCEEDED);
            REQUIRE(reply.empty() && !std::filesystem::exists(path));
            REQUIRE_RC(invoke(*file, fault), OPENXML_OK);
            REQUIRE(reply.find(R"("written":true)") != std::string::npos &&
                    reply.find(R"("code":0)") != std::string::npos);
            REQUIRE(std::filesystem::file_size(path) > 0);
            auto conflict = execute_encoded_detailed(nullptr, view, op, enc, *file);
            REQUIRE(conflict.code == OPENXML_ERR_TX_CONFLICT && !conflict.committed && !conflict.file_published);
            REQUIRE(std::filesystem::remove(path));
        }
        REQUIRE_RC(invoke(*file, AllocFault::None), OPENXML_OK);
        REQUIRE(reply.find(R"("written":true)") != std::string::npos && reply.find("sha256") != std::string::npos);
    }
    return 0;
}
#endif

int test_copy_package_single_pass_digest_and_conflict() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ox_copy_pkg_single_pass";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);
    const auto out_path = tmp_dir / "copy.docx";
    const std::string out_u8 = out_path.string();

    {
        const auto docx = make_docx(true);
        auto doc = env.open_zip(u8span(docx));
        REQUIRE(doc.has_value());
        auto v = doc->acquire_view();
        REQUIRE(v.has_value());

        auto find_str_field = [](const openxml_result_t* res, std::string_view key) -> std::string {
            const auto* rv = openxml_result_as_value(res);
            if (!rv || !rv->nodes.ptr || !rv->utf8_pool.ptr) return {};
            const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
            for (uint32_t i = 0; i < rv->nodes.len; ++i) {
                const auto& n = nodes[i];
                if (n.kind != OPENXML_VALUE_KIND_TEXT) continue;
                const std::string_view k(rv->utf8_pool.ptr + n.key_offset, n.key_len);
                if (k == key) return std::string(rv->utf8_pool.ptr + n.text_offset, n.text_len);
            }
            return {};
        };

        // Reference SHA-256 via memory-only copy.
        openxml_cmd_package_copy_package_t mem_req{};
        mem_req.hdr.struct_size = sizeof(mem_req);
        mem_req.present_bits[0] = (UINT64_C(1) << 2);
        mem_req.output_memory = OPENXML_TRIBOOL_YES;
        openxml_result_t* mem_res = nullptr;
        REQUIRE_RC(openxml_package_metadata_copy_package(v->get(), &mem_req, &mem_res, nullptr), OPENXML_OK);
        const std::string expected_sha = find_str_field(mem_res, "sha256");
        openxml_result_release(mem_res);
        REQUIRE(expected_sha.size() == 64 && expected_sha != std::string(64, '0'));

        // File-only copy hashes in one pass while streaming to disk.
        openxml_cmd_package_copy_package_t file_req{};
        file_req.hdr.struct_size = sizeof(file_req);
        file_req.present_bits[0] = (UINT64_C(1) << 0);
        file_req.path = cstr(out_u8);
        openxml_result_t* file_res = nullptr;
        REQUIRE_RC(openxml_package_metadata_copy_package(v->get(), &file_req, &file_res, nullptr), OPENXML_OK);
        const std::string file_sha = find_str_field(file_res, "sha256");
        openxml_result_release(file_res);
        REQUIRE(file_sha == expected_sha);

        {
            std::ifstream ifs(out_path, std::ios::binary);
            const std::string disk_bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            const auto saved = doc->save_zip();
            REQUIRE(saved.has_value());
            REQUIRE(disk_bytes.size() == saved->bytes().size());
            REQUIRE(std::memcmp(disk_bytes.data(), saved->bytes().data(), disk_bytes.size()) == 0);
        }

        // overwrite=false rejects before creating temp files and leaves target intact.
        openxml_result_t* conflict_res = nullptr;
        REQUIRE_RC(openxml_package_metadata_copy_package(v->get(), &file_req, &conflict_res, nullptr),
                   OPENXML_ERR_TX_CONFLICT);
        REQUIRE(conflict_res == nullptr);
        int file_count = 0;
        for (const auto& entry : std::filesystem::directory_iterator(tmp_dir, ec)) {
            const auto name = entry.path().filename().string();
            REQUIRE(name.find(".openxml-") == std::string::npos);
            ++file_count;
        }
        REQUIRE(file_count == 1);
#ifdef TEST_PROTOCOL
        REQUIRE(test_copy_replies(v->get(), tmp_dir) == 0);
#endif
    }

    std::filesystem::remove_all(tmp_dir, ec);
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_validation_patterns_and_deep_path_digests() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    std::string doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)";
    for (int i = 0; i < 6; ++i) {
        doc_xml += R"(<w:p w:rsidR="00AB12CD"><w:r><w:t>ok</w:t></w:r></w:p>)";
        doc_xml += R"(<w:abstractNum><w:name w:val="a"/><w:name w:val="b"/><w:nsid w:val="ZZZZ"/></w:abstractNum>)";
    }
    doc_xml += "</w:body></w:document>";
    const auto zip = build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
         R"(</Relationships>)"},
        {"word/document.xml", doc_xml},
    });

    auto collect = [&](uint64_t& hist, uint64_t& curr, std::vector<uint64_t>& paths) -> bool {
        auto d = env.open_zip(u8span(zip));
        if (!d) return false;
        openxml_validation_report_t rep{};
        std::vector<openxml_validation_issue_t> buf(128);
        if (openxml_doc_validate(d->get(), nullptr, &rep, buf.data(),
                                 static_cast<uint32_t>(buf.size()), nullptr) != OPENXML_OK) {
            return false;
        }
        hist = rep.historical;
        curr = rep.current;
        paths.clear();
        for (uint32_t i = 0; i < rep.reported; ++i) paths.push_back(buf[i].path_id);
        return true;
    };

    uint64_t h1 = 0, c1 = 0, h2 = 0, c2 = 0;
    std::vector<uint64_t> p1, p2;
    REQUIRE(collect(h1, c1, p1));
    REQUIRE(collect(h2, c2, p2));
    REQUIRE(h1 == h2 && c1 == c2 && c1 >= 12);
    REQUIRE(p1 == p2);
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_stream_reader_error_cleanup_and_large_dir() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bad_path = std::filesystem::temp_directory_path() / "ox_stream_zip_trunc.xlsx";
    const auto big_path = std::filesystem::temp_directory_path() / "ox_stream_zip_500.xlsx";
    std::error_code ec;
    {
        std::ofstream ofs(bad_path, std::ios::binary | std::ios::trunc);
        ofs.write("PK\x03\x04truncated", 13);
    }
    std::vector<ZipEntry> entries;
    for (int i = 0; i < 495; ++i) {
        entries.push_back({"customXml/pad" + std::to_string(i) + ".txt", "x"});
    }
    entries.push_back({"[Content_Types].xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/></Types>)"});
    entries.push_back({"_rels/.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"});
    entries.push_back({"xl/workbook.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Last" sheetId="1" r:id="rId1"/></sheets></workbook>)"});
    entries.push_back({"xl/_rels/workbook.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>)"});
    entries.push_back({"xl/worksheets/sheet1.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1"><v>42</v></c></row></sheetData></worksheet>)"});
    {
        const auto zip = build_zip(entries);
        std::ofstream ofs(big_path, std::ios::binary | std::ios::trunc);
        ofs.write(zip.data(), static_cast<std::streamsize>(zip.size()));
    }

    const std::string bad_u8 = bad_path.string();
    const std::string big_u8 = big_path.string();
    const openxml_str_t bad_s = cstr(bad_u8);
    const openxml_str_t big_s = cstr(big_u8);
    openxml_sheet_stream_reader_t* reader = nullptr;
    REQUIRE(openxml_sheet_stream_reader_open(env.get(), &bad_s, nullptr, nullptr, &reader) != OPENXML_OK);
    REQUIRE(reader == nullptr);
    REQUIRE(env.all_budgets_zero());

    REQUIRE_RC(openxml_sheet_stream_reader_open(env.get(), &big_s, nullptr, nullptr, &reader), OPENXML_OK);
    uint32_t step = 0;
    openxml_sheet_stream_row_t row{};
    openxml_sheet_stream_row_init(&row);
    REQUIRE_RC(openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr), OPENXML_OK);
    REQUIRE(step == OPENXML_SHEET_STREAM_STEP_ROW && row.cells.len == 1);
    const auto* cells = static_cast<const openxml_sheet_stream_cell_t*>(row.cells.ptr);
    REQUIRE(cells[0].number_value == 42.0);
    openxml_sheet_stream_reader_release(reader);

    std::filesystem::remove(bad_path, ec);
    std::filesystem::remove(big_path, ec);
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_content_types_extensions_and_stream_error_classes() {
    // 1. Directory dots must not masquerade as file extensions; leading-dot .rels and leaf .xml still match.
    {
        auto env_r = Env::create();
        REQUIRE(env_r.has_value());
        Env env = std::move(*env_r);

        auto make_ct_zip = [](bool override_noext) {
            std::string ct =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
                R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
                R"(<Default Extension="xml" ContentType="application/xml"/>)"
                R"(<Default Extension="v1/noext" ContentType="application/octet-stream"/>)";
            for (int i = 0; i < 36; ++i) {
                ct += R"(<Default Extension="e)" + std::to_string(i) + R"(" ContentType="application/octet-stream"/>)";
            }
            ct += R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)";
            if (override_noext) {
                ct += R"(<Override PartName="/custom/dir.v1/noext" ContentType="application/octet-stream"/>)";
            }
            ct += "</Types>";
            return build_zip({
                {"[Content_Types].xml", std::move(ct)},
                {"_rels/.rels",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
                {"word/document.xml",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p/></w:body></w:document>)"},
                {"custom/dir.v1/item.xml",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><root/>)"},
                {"custom/dir.v1/noext", "payload"},
            });
        };

        const auto bad_zip = make_ct_zip(false);
        REQUIRE(!env.open_zip(u8span(bad_zip)).has_value());

        const auto ok_zip = make_ct_zip(true);
        auto doc = env.open_zip(u8span(ok_zip));
        REQUIRE(doc.has_value());
        REQUIRE(doc->part("custom/dir.v1/item.xml").has_value());
        REQUIRE(doc->part("custom/dir.v1/noext").has_value());
        doc->reset();
        REQUIRE(env.all_budgets_zero());
        REQUIRE(env.destroy().has_value());
    }

    // 2. Streaming XML distinguishes decompress budget exhaustion from security limits.
    {
        const auto xlsx_path = std::filesystem::temp_directory_path() / "ox_stream_xml_err_class.xlsx";
        const auto dtd_path = std::filesystem::temp_directory_path() / "ox_stream_xml_dtd.xlsx";
        std::error_code ec;
        auto make_xlsx_file = [&](const std::filesystem::path& p, const std::string& sheet_xml) {
            const auto zip = build_zip({
                {"[Content_Types].xml",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/></Types>)"},
                {"_rels/.rels",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"},
                {"xl/workbook.xml",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="S" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
                {"xl/_rels/workbook.xml.rels",
                 R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>)"},
                {"xl/worksheets/sheet1.xml", sheet_xml},
            });
            std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
            ofs.write(zip.data(), static_cast<std::streamsize>(zip.size()));
        };

        make_xlsx_file(xlsx_path,
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1"><v>7</v></c></row></sheetData></worksheet>)");
        make_xlsx_file(dtd_path,
            R"(<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE worksheet [<!ELEMENT worksheet ANY>]><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>)");

        const std::string xp = xlsx_path.string();
        const std::string dp = dtd_path.string();
        const openxml_str_t xs = cstr(xp);
        const openxml_str_t ds = cstr(dp);

        // Tight decompress budget triggers OPENXML_ERR_BUDGET_EXCEEDED rather than SecurityLimit.
        {
            EnvOptions tight;
            tight.decompress(70000u);
            auto env_r = Env::create(tight);
            REQUIRE(env_r.has_value());
            Env env = std::move(*env_r);
            openxml_sheet_stream_reader_t* reader = nullptr;
            const int32_t open_rc = openxml_sheet_stream_reader_open(env.get(), &xs, nullptr, nullptr, &reader);
            if (open_rc == OPENXML_OK) {
                uint32_t step = 0;
                openxml_sheet_stream_row_t row{};
                openxml_sheet_stream_row_init(&row);
                const int32_t step_rc = openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr);
                REQUIRE(step_rc == OPENXML_ERR_BUDGET_EXCEEDED);
                openxml_sheet_stream_reader_release(reader);
            } else {
                REQUIRE(open_rc == OPENXML_ERR_BUDGET_EXCEEDED);
            }
            REQUIRE(env.all_budgets_zero());
            REQUIRE(env.destroy().has_value());
        }

        // DTD still triggers OPENXML_ERR_SECURITY_LIMIT.
        {
            auto env_r = Env::create();
            REQUIRE(env_r.has_value());
            Env env = std::move(*env_r);
            openxml_sheet_stream_reader_t* reader = nullptr;
            const int32_t open_rc = openxml_sheet_stream_reader_open(env.get(), &ds, nullptr, nullptr, &reader);
            if (open_rc == OPENXML_OK) {
                uint32_t step = 0;
                openxml_sheet_stream_row_t row{};
                openxml_sheet_stream_row_init(&row);
                REQUIRE_RC(openxml_sheet_stream_reader_next_row(reader, &step, &row, nullptr),
                           OPENXML_ERR_SECURITY_LIMIT);
                openxml_sheet_stream_reader_release(reader);
            } else {
                REQUIRE(open_rc == OPENXML_ERR_SECURITY_LIMIT);
            }
            REQUIRE(env.all_budgets_zero());
            REQUIRE(env.destroy().has_value());
        }

        std::filesystem::remove(xlsx_path, ec);
        std::filesystem::remove(dtd_path, ec);
    }
    return 0;
}

} // namespace

int main() {
    try {
        if (test_core_xml_escaping_and_part_fidelity() != 0) return 1;
        if (test_core_flat_opc_and_differential_validation() != 0) return 1;
        if (test_core_utf8_save_cancel_and_stale_guards() != 0) return 1;
        if (test_core_tx_savepoints_and_protocol_parity() != 0) return 1;
        if (test_new_xml_part_validation_parity() != 0) return 1;
        if (test_multipart_index_and_view_isolation() != 0) return 1;
        if (test_validation_serial_fallback_releases_staging() != 0) return 1;
        if (test_concurrent_save_validate_and_view_acquire() != 0) return 1;
        if (test_xml_large_attribute_tags() != 0) return 1;
        if (test_deferred_part_verification_cache_and_corruption() != 0) return 1;
        if (test_copy_package_single_pass_digest_and_conflict() != 0) return 1;
        if (test_validation_patterns_and_deep_path_digests() != 0) return 1;
        if (test_stream_reader_error_cleanup_and_large_dir() != 0) return 1;
        if (test_content_types_extensions_and_stream_error_classes() != 0) return 1;
        std::printf("core_opc_regressions: all checks passed\n");
        return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "core_opc_regressions EXCEPTION: %s (code=%d)\n", ex.what(), ex.error().code);
        return 2;
    }
}
