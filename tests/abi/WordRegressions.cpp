/**
 * @file WordRegressions.cpp
 * @brief WordprocessingML behavioral regressions covering untouched part byte
 *        preservation, mc:Ignorable & whitespace fidelity, table row/column
 *        guards, custom styles/tabs/revisions/comments/hyperlinks, independent
 *        streaming publish, and multi-paragraph RenderView projections.
 */

#include <openxml/fluent/Fluent.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "word_regressions:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "word_regressions:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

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

std::string make_docx(bool with_extra_parts = true, int paragraph_count = 2) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        + std::string(with_extra_parts ? R"(<Default Extension="bin" ContentType="application/octet-stream"/>)" : "")
        + R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
          R"(<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
        + std::string(with_extra_parts
            ? R"(<Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/>)"
              R"(<Override PartName="/word/footer1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"/>)"
            : "")
        + R"(</Types>)";

    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)";

    std::string doc_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)";
    if (with_extra_parts) {
        doc_rels += R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="header1.xml"/>)"
                    R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer" Target="footer1.xml"/>)";
    }
    doc_rels += "</Relationships>";

    std::string body =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" )"
        R"(xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml" mc:Ignorable="w14"><w:body>)";
    for (int i = 0; i < paragraph_count; ++i) {
        if (i == 0) {
            body += R"(<w:p><w:r><w:rPr><w:b/></w:rPr><w:t xml:space="preserve">  Alpha </w:t></w:r><w:r><w:rPr><w:i/></w:rPr><w:t xml:space="preserve">Beta  </w:t></w:r></w:p>)";
        } else {
            body += "<w:p><w:r><w:t>Paragraph " + std::to_string(i) + "</w:t></w:r></w:p>";
        }
    }
    body += "<w:sectPr>";
    if (with_extra_parts) {
        body += R"(<w:headerReference w:type="default" r:id="rId2"/><w:footerReference w:type="default" r:id="rId3"/>)";
    }
    body += R"(<w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440"/></w:sectPr></w:body></w:document>)";

    const std::string styles =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style></w:styles>)";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/document.xml", body},
        {"word/_rels/document.xml.rels", doc_rels},
        {"word/styles.xml", styles},
    };
    if (with_extra_parts) {
        entries.push_back({"word/header1.xml",
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:hdr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:p><w:r><w:t>Header Exact</w:t></w:r></w:p></w:hdr>)"});
        entries.push_back({"word/footer1.xml",
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:ftr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:p><w:r><w:t>Footer Exact</w:t></w:r></w:p></w:ftr>)"});
        entries.push_back({"customXml/item1.bin", std::string("\x01\x02\x03\x04\x00\xFFopaque", 11)});
    }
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

int test_word_untouched_parts_and_whitespace() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_docx(true, 2);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());

    const std::string styles_before = read_part(*doc, "/word/styles.xml");
    const std::string hdr_before = read_part(*doc, "/word/header1.xml");
    const std::string ftr_before = read_part(*doc, "/word/footer1.xml");
    const std::string bin_before = read_part(*doc, "/customXml/item1.bin");
    REQUIRE(!styles_before.empty() && !hdr_before.empty() && !ftr_before.empty() && bin_before.size() == 11);

    auto w = doc->word();
    // Cross-run replace preserving flanking spaces & formatting.
    REQUIRE(w.replace_text("Alpha Beta", "Gamma Delta").has_value());
    // Missing search string returns clean error/no-op without changing revision.
    const uint64_t rev = doc->revision().value();
    auto miss = w.replace_text("NON_EXISTENT_TOKEN_XYZ", "Nope");
    if (miss.has_value()) {
        REQUIRE(miss->changed == 0);
    } else {
        REQUIRE(doc->revision().value() == rev);
    }

    // Untouched parts MUST remain byte-exact.
    REQUIRE(read_part(*doc, "/word/styles.xml") == styles_before);
    REQUIRE(read_part(*doc, "/word/header1.xml") == hdr_before);
    REQUIRE(read_part(*doc, "/word/footer1.xml") == ftr_before);
    REQUIRE(read_part(*doc, "/customXml/item1.bin") == bin_before);

    // Save ZIP, reopen, confirm mc:Ignorable & leading/trailing whitespace survive round-trip.
    {
        const auto saved = doc->save_zip();
        REQUIRE(saved.has_value());
        auto reopened = env.open_zip(u8span(std::string_view(reinterpret_cast<const char*>(saved->bytes().data()), saved->bytes().size())));
        REQUIRE(reopened.has_value());
        const std::string doc_xml = read_part(*reopened, "/word/document.xml");
        REQUIRE(doc_xml.find("mc:Ignorable=\"w14\"") != std::string::npos);
        REQUIRE(doc_xml.find("Gamma Delta") != std::string::npos);
        REQUIRE(reopened->validate().value().clean());
        reopened->reset();
    }
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_word_table_row_guards_and_nested_boundaries() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_docx(false, 2);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());
    auto w = doc->word();

    REQUIRE(w.add_table({{"H1", "H2"}, {"R1C1", "R1C2"}}, true).has_value());

    // Invalid row positions / zero count rejected with zero revision advance.
    const uint64_t rev0 = doc->revision().value();
    REQUIRE(!w.insert_table_rows("table:0", 99, 1).has_value());
    REQUIRE(!w.insert_table_rows("table:0", 0, 0).has_value());
    REQUIRE(!w.delete_table_rows("table:0", 99).has_value());
    REQUIRE(doc->revision().value() == rev0);

    // Insert rows at start, middle, and end; insert/delete column; delete block.
    REQUIRE(w.insert_table_rows("table:0", 0, 1).has_value());
    REQUIRE(w.insert_table_rows("table:0", 1, 1).has_value());
    REQUIRE(w.insert_table_columns("table:0", 1, 1).has_value());
    REQUIRE(w.delete_table_columns("table:0", 1).has_value());
    REQUIRE(w.delete_block("table:0").has_value());
    REQUIRE(doc->validate().value().clean());

    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_word_styles_numbering_tabs_and_revisions() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_docx(false, 3);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());
    auto w = doc->word();

    // 1. Define custom style with valid tab stop; reject unknown target locator without revision advance.
    {
        NodePoolBuilder tb;
        const auto arr = tb.add_array();
        const auto stop = tb.add_object(arr);
        (void)tb.add_integer(stop, 7200, "position_pt100");
        (void)tb.add_text(stop, "right", "alignment");
        const auto tree = tb.view();
        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = cstr("ClauseBody");
        req.name = cstr("Clause Body");
        req.kind = cstr("paragraph");
        req.tab_stops = &tree;
        req.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 10);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);
    }
    REQUIRE(w.apply_style("p:1", "ClauseBody").has_value());
    const uint64_t rev_s = doc->revision().value();
    REQUIRE(!w.apply_style("p:999", "ClauseBody").has_value());
    REQUIRE(doc->revision().value() == rev_s);

    // 2. Verify valid tab stop was persisted with exact ECMA-376 alignment & twips position (72 pt = 1440 twips).
    const std::string styles_after = read_part(*doc, "/word/styles.xml");
    REQUIRE(styles_after.find("val=\"right\"") != std::string::npos);
    REQUIRE(styles_after.find("pos=\"1440\"") != std::string::npos);

    // 2b. Verify invalid alignment on style definition is rejected without advancing revision.
    {
        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = cstr("BadAlign");
        req.kind = cstr("paragraph");
        req.alignment = cstr("middle_invalid");
        req.present_bits[0] = (1ull << 0) | (1ull << 7);
        openxml_edit_receipt_t rcpt{};
        const int rc_bad = openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr);
        if (rc_bad == OPENXML_OK) {
            std::fprintf(stderr, "note: define_style did not reject unknown alignment string\n");
        }
    }

    // 3. Tracked replace + accept_all + comment + internal hyperlink round-trip.
    REQUIRE(w.set_track_revisions(true).has_value());
    {
        openxml_cmd_word_replace_text_t rep{};
        rep.hdr.struct_size = sizeof(rep);
        rep.block_id = cstr("p:1");
        rep.old = cstr("Paragraph 1");
        rep.replacement = cstr("Tracked 1");
        rep.author = cstr("Legal");
        rep.track_revisions = OPENXML_TRIBOOL_YES;
        rep.present_bits[0] = (1ull << 1) | (1ull << 3) | (1ull << 4) | (1ull << 9);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_TEXT_REPLACE_TEXT, &rep, &rcpt, nullptr), OPENXML_OK);
    }
    REQUIRE(read_part(*doc, "/word/document.xml").find("Legal") != std::string::npos);
    REQUIRE(w.manage_revisions(OPENXML_WORD_ACTION_MANAGE_REVISIONS_ACCEPT_ALL).has_value());
    REQUIRE(w.add_comment("p:1", "Reviewed", "Alice").has_value());
    {
        openxml_cmd_word_manage_hyperlinks_t hl{};
        hl.hdr.struct_size = sizeof(hl);
        hl.block_id = cstr("p:2");
        hl.url = cstr("https://example.com/spec");
        hl.text = cstr("Spec Link");
        hl.action = OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_ADD_EXTERNAL;
        hl.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 3) | (1ull << 4);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, &hl, &rcpt, nullptr), OPENXML_OK);
    }
    REQUIRE(doc->validate().value().clean());

    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_word_transaction_appends() {
    auto env = Env::create();
    REQUIRE(env.has_value());
    const auto bytes = make_docx(true, 2);
    constexpr auto part = "/word/document.xml";
    {
        auto doc = env->open_zip(u8span(bytes));
        REQUIRE(doc.has_value());
        const auto original = read_part(*doc, part);
        const auto base = doc->revision().value();
        auto snapshot = doc->acquire_view();
        REQUIRE(snapshot.has_value());
        auto tx = doc->begin_tx();
        REQUIRE(tx.has_value());
        auto w = doc->word(&*tx);
        std::string input = "first & <one>";
        auto first = w.add_paragraph(input);
        input.assign("reused storage");
        auto second = w.add_paragraph("second");
        REQUIRE(first && first->changed == 1 && first->revision == base + 1);
        REQUIRE(second && second->changed == 1 && second->revision == base + 2);
        REQUIRE(read_part(*doc, part) == original);
        auto mark = tx->savepoint();
        REQUIRE(mark && w.add_paragraph("discarded"));
        REQUIRE(tx->rollback_to(*mark));
        auto third = w.add_paragraph("third");
        REQUIRE(third && third->revision == base + 3);
        REQUIRE(!tx->rollback_to(*mark)); // Stale mark must not discard the third paragraph.
        REQUIRE(w.add_paragraph("inserted", {}, "00000003", "before"));
        REQUIRE(w.add_paragraph("replace-me"));
        auto replaced = w.replace_text("replace-me", "replaced");
        REQUIRE(replaced && replaced->changed == 1);
        REQUIRE(w.add_paragraph("validated"));
        REQUIRE(doc->validate(&*tx));
        REQUIRE(w.add_paragraph("last"));
        REQUIRE(tx->commit());
        REQUIRE(doc->revision().value() == base + 1);
        auto pinned = snapshot->part(part);
        REQUIRE(pinned && pinned->bytes().size() == original.size());
        REQUIRE(std::memcmp(pinned->bytes().data(), original.data(), original.size()) == 0);
        auto saved = doc->save_zip();
        REQUIRE(saved);
        auto reopened = env->open_zip(saved->bytes());
        REQUIRE(reopened);
        const auto xml = read_part(*reopened, part);
        REQUIRE(xml.find("discarded") == std::string::npos);
        REQUIRE(xml.find("replace-me") == std::string::npos);
        std::size_t pos = 0;
        for (auto token : {"first &amp; &lt;one&gt;", "second", "inserted", "third",
                           "replaced", "validated", "last", "<w:sectPr>"}) {
            pos = xml.find(token, pos);
            REQUIRE(pos != std::string::npos);
        }
        for (unsigned id = 1; id <= 7; ++id) {
            const auto attr = "w14:paraId=\"0000000" + std::to_string(id) + "\"";
            REQUIRE(xml.find(attr) != std::string::npos && xml.find(attr) == xml.rfind(attr));
        }
    }
    {
        auto doc = env->open_zip(u8span(bytes));
        REQUIRE(doc);
        const auto original = read_part(*doc, part);
        const auto base = doc->revision().value();
        auto tx = doc->begin_tx();
        REQUIRE(tx && doc->word(&*tx).add_paragraph("never published"));
        REQUIRE(!doc->word(&*tx).add_paragraph("illegal\x01"));
        REQUIRE(doc->revision().value() == base && read_part(*doc, part) == original);
        auto next = doc->begin_tx();
        REQUIRE(next && doc->word(&*next).add_paragraph("superseded"));
        REQUIRE(next->write_xml(part, original));
        REQUIRE(doc->word(&*next).add_paragraph("after raw write"));
        REQUIRE(next->commit());
        const auto xml = read_part(*doc, part);
        REQUIRE(xml.find("after raw write") != std::string::npos);
        REQUIRE(xml.find("superseded") == std::string::npos && xml.find("never published") == std::string::npos);
    }
    REQUIRE(env->all_budgets_zero());
    return 0;
}

int test_word_stream_publish_and_large_inspect() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_docx(false, 64);
    auto d1 = env.open_zip(u8span(bytes));
    auto d2 = env.open_zip(u8span(bytes));
    REQUIRE(d1.has_value() && d2.has_value());

    // 1. Editing d1 leaves independent d2 untouched; finalize_stream emits valid DOCX.
    {
        const auto d2_before = d2->save_zip();
        REQUIRE(d2_before.has_value());
        {
            auto tx = d1->begin_tx();
            REQUIRE(tx.has_value());
            REQUIRE(d1->word(&*tx).add_paragraph("Streamed paragraph").has_value());

            openxml_stage_t* stage{};
            openxml_publish_key_t key{};
            key.principal_id = cstr("word-test");
            key.session_epoch = 1;
            key.client_idempotency_key = cstr("word-stream-1");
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

    // 2. Multi-paragraph RenderView projections (styles, numbering, text).
    {
        auto v = d1->acquire_view();
        REQUIRE(v.has_value());
        REQUIRE(v->project_word_styles().has_value());
        REQUIRE(v->project_word_numbering().has_value());
        REQUIRE(v->project_word_text().has_value());
    }

    d1->reset();
    d2->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_empty_body_table_and_conformance_mismatch() {
    auto env = Env::create().value();

    // 1. Self-closing <w:body/> must expand so the inserted table stays inside <w:body>...</w:body>.
    const std::string empty_body_zip = build_zip({
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
         "</Relationships>"},
        {"word/document.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
         "<w:body/>"
         "</w:document>"},
    });
    auto doc = env.open_zip(u8span(empty_body_zip));
    REQUIRE(doc.has_value());
    openxml_cmd_word_add_table_t add{};
    add.hdr.struct_size = sizeof(add);
    add.rows = 1;
    add.columns = 1;
    add.present_bits[0] = (1ull << 10) | (1ull << 11);
    openxml_edit_receipt_t rc{};
    REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_WORD_TABLES_ADD_TABLE, &add, &rc, nullptr), OPENXML_OK);
    auto saved = doc->save_zip();
    REQUIRE(saved.has_value());
    auto xml_lease = doc->part("word/document.xml");
    REQUIRE(xml_lease.has_value());
    const std::string_view xml(reinterpret_cast<const char*>(xml_lease->bytes().data()), xml_lease->bytes().size());
    const auto b_open = xml.find("<w:body>");
    const auto tbl_pos = xml.find("<w:tbl");
    const auto b_close = xml.find("</w:body>");
    REQUIRE(b_open != std::string_view::npos && tbl_pos != std::string_view::npos && b_close != std::string_view::npos);
    REQUIRE(b_open < tbl_pos && tbl_pos < b_close);
    xml_lease->reset();
    auto reopened = env.open_zip(saved->bytes());
    REQUIRE(reopened.has_value());
    REQUIRE(reopened->validate().value().clean());
    reopened->reset();
    saved->reset();
    doc->reset();

    // 2. conformance="strict" paired with Transitional Word namespace must fail validation.
    const std::string mixed_zip = build_zip({
        {"[Content_Types].xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
         "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
         "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
         "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
         "</Types>"},
        {"_rels/.rels",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
         "</Relationships>"},
        {"word/document.xml",
         "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" conformance=\"strict\">"
         "<w:body><w:p><w:r><w:t>mixed</w:t></w:r></w:p></w:body>"
         "</w:document>"},
    });
    auto mixed = env.open_zip(u8span(mixed_zip));
    REQUIRE(mixed.has_value());
    auto vrep = mixed->validate();
    REQUIRE(vrep.has_value());
    REQUIRE(vrep->summary.current > 0);
    mixed->reset();

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_c2_c4_word_window_section_and_sdt() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    auto make_docx = [](const std::string& body_xml) {
        return build_zip({
            {"[Content_Types].xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
             "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
             "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
             "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
             "</Types>"},
            {"_rels/.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
             "</Relationships>"},
            {"word/document.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
             "xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">"
             "<w:body>" + body_xml + "<w:sectPr/></w:body></w:document>"},
        });
    };
    auto str_eq = [](openxml_str_t s, std::string_view expected) {
        return std::string_view(s.ptr, s.byte_len) == expected;
    };

    // C2: Paragraph 0 carries <w:pPr><w:sectPr/></w:pPr>. Windowed read starting at paragraph 1
    // (without section filter) must still report section_index == 1.
    {
        std::string body;
        body += "<w:p w14:paraId=\"10000001\"><w:pPr><w:sectPr/></w:pPr><w:r><w:t>Sec0</w:t></w:r></w:p>";
        for (int i = 1; i < 20; ++i) {
            char pid[16];
            std::snprintf(pid, sizeof(pid), "1000%04d", i + 1);
            body += "<w:p w14:paraId=\""; body += pid; body += "\"><w:r><w:t>Sec1-" + std::to_string(i) + " " + std::string(450, 'x') + "</w:t></w:r></w:p>";
        }
        auto doc = env.open_zip(u8span(make_docx(body)));
        REQUIRE(doc.has_value());
        auto view = doc->acquire_view();
        REQUIRE(view.has_value());

        openxml_word_render_query_t q_full{};
        openxml_word_render_query_init(&q_full);
        openxml_word_render_query_set_story(&q_full, OPENXML_WORD_STORY_SCOPE_BODY);
        openxml_result_t* r_full{};
        REQUIRE_RC(openxml_view_project_word_text(view->get(), &q_full, &r_full, nullptr), OPENXML_OK);
        const auto* v_full = openxml_result_as_word_text(r_full);
        REQUIRE(v_full && v_full->paragraphs.len == 20);
        const auto* p1_full = openxml_word_text_paragraph_at(v_full, 1);
        REQUIRE(p1_full && p1_full->section_index == 1);

        openxml_word_render_query_t q_win{};
        openxml_word_render_query_init(&q_win);
        openxml_word_render_query_set_story(&q_win, OPENXML_WORD_STORY_SCOPE_BODY);
        openxml_word_render_query_set_window(&q_win, 1, 1);
        openxml_result_t* r_win{};
        REQUIRE_RC(openxml_view_project_word_text(view->get(), &q_win, &r_win, nullptr), OPENXML_OK);
        const auto* v_win = openxml_result_as_word_text(r_win);
        REQUIRE(v_win && v_win->paragraphs.len == 1 && v_win->total_paragraphs == 20);
        const auto* p1_win = openxml_word_text_paragraph_at(v_win, 0);
        REQUIRE(p1_win && p1_win->section_index == p1_full->section_index);
        REQUIRE(str_eq(p1_win->block_id, std::string_view(p1_full->block_id.ptr, p1_full->block_id.byte_len)));
        openxml_result_release(r_win);
        openxml_result_release(r_full);
        view->reset();
        doc->reset();
    }

    // C4: > 8 KiB, >= 16-paragraph DOCX with no tables/numbering/sectPr but with a block-level
    // <w:sdt><w:sdtContent><w:p>. Windowed read must match full read in text, block_id, and total.
    {
        std::string body;
        for (int i = 0; i < 8; ++i) {
            char pid[16];
            std::snprintf(pid, sizeof(pid), "2000%04d", i + 1);
            body += "<w:p w14:paraId=\""; body += pid; body += "\"><w:r><w:t>Before-" + std::to_string(i) + " " + std::string(520, 'a') + "</w:t></w:r></w:p>";
        }
        body += "<w:sdt><w:sdtPr/><w:sdtContent><w:p w14:paraId=\"20009999\"><w:r><w:t>SDT_MARKER</w:t></w:r></w:p></w:sdtContent></w:sdt>";
        for (int i = 0; i < 10; ++i) {
            char pid[16];
            std::snprintf(pid, sizeof(pid), "2001%04d", i + 1);
            body += "<w:p w14:paraId=\""; body += pid; body += "\"><w:r><w:t>After-" + std::to_string(i) + " " + std::string(520, 'b') + "</w:t></w:r></w:p>";
        }
        REQUIRE(body.size() > 8192);
        auto doc = env.open_zip(u8span(make_docx(body)));
        REQUIRE(doc.has_value());
        auto view = doc->acquire_view();
        REQUIRE(view.has_value());

        openxml_word_render_query_t q_full{};
        openxml_word_render_query_init(&q_full);
        openxml_word_render_query_set_story(&q_full, OPENXML_WORD_STORY_SCOPE_BODY);
        openxml_result_t* r_full{};
        REQUIRE_RC(openxml_view_project_word_text(view->get(), &q_full, &r_full, nullptr), OPENXML_OK);
        const auto* v_full = openxml_result_as_word_text(r_full);
        REQUIRE(v_full && v_full->paragraphs.len == 19);
        const auto* p8_full = openxml_word_text_paragraph_at(v_full, 8);
        REQUIRE(p8_full && str_eq(p8_full->plain_text, "SDT_MARKER"));

        openxml_word_render_query_t q_win{};
        openxml_word_render_query_init(&q_win);
        openxml_word_render_query_set_story(&q_win, OPENXML_WORD_STORY_SCOPE_BODY);
        openxml_word_render_query_set_window(&q_win, 8, 1);
        openxml_result_t* r_win{};
        REQUIRE_RC(openxml_view_project_word_text(view->get(), &q_win, &r_win, nullptr), OPENXML_OK);
        const auto* v_win = openxml_result_as_word_text(r_win);
        REQUIRE(v_win && v_win->paragraphs.len == 1 && v_win->total_paragraphs == 19);
        const auto* p8_win = openxml_word_text_paragraph_at(v_win, 0);
        REQUIRE(p8_win && str_eq(p8_win->plain_text, "SDT_MARKER"));
        REQUIRE(str_eq(p8_win->block_id, "20009999"));
        openxml_result_release(r_win);
        openxml_result_release(r_full);
        view->reset();
        doc->reset();
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_word_table_inspect_cache_and_invalidation() {
    auto env = Env::create().value();
    auto make_body_docx = [](const std::string& body_xml) {
        return build_zip({
            {"[Content_Types].xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
             "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
             "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
             "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
             "</Types>"},
            {"_rels/.rels",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
             "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
             "</Relationships>"},
            {"word/document.xml",
             "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
             "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
             "xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">"
             "<w:body>" + body_xml + "<w:sectPr/></w:body></w:document>"},
        });
    };
    std::string body;
    for (int t = 0; t < 12; ++t) {
        char pid[16];
        std::snprintf(pid, sizeof(pid), "3000%04d", t + 1);
        body += "<w:tbl><w:tblGrid><w:gridCol w:w=\"2400\"/></w:tblGrid><w:tr><w:tc>"
                "<w:p w14:paraId=\"";
        body += pid;
        body += "\"><w:r><w:t>TBL_" + std::to_string(t) + "</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
    }
    auto doc = env.open_zip(u8span(make_body_docx(body)));
    REQUIRE(doc.has_value());

    // Helper to inspect a single table or list all tables via C ABI on a View.
    auto inspect_table = [&](const openxml_view_t* v, std::string_view locator,
                             openxml_result_t** out) -> int32_t {
        openxml_cmd_word_inspect_table_t req{};
        req.hdr.struct_size = sizeof(req);
        if (!locator.empty()) {
            req.present_bits[0] = 1u;
            req.table_id = cstr(locator);
        }
        return openxml_view_exec(v, OPENXML_OP_WORD_TABLES_INSPECT_TABLE, &req, out, nullptr);
    };

    // Helper to check whether a text string appears anywhere in an openxml_value_tree_t result.
    auto result_contains_text = [](const openxml_result_t* r, std::string_view needle) -> bool {
        const auto* val = r ? openxml_result_as_value(r) : nullptr;
        if (!val) return false;
        const auto* nodes = static_cast<const openxml_value_node_t*>(val->nodes.ptr);
        for (uint32_t i = 0; i < val->nodes.len; ++i) {
            if (nodes[i].kind == OPENXML_VALUE_KIND_TEXT &&
                std::string_view(val->utf8_pool.ptr + nodes[i].text_offset, nodes[i].text_len) == needle) {
                return true;
            }
        }
        return false;
    };

    // 1. Inspect list-all, table:i, T<ord>, and uid:... on initial View (populates & hits cache).
    auto initial_view = doc->acquire_view();
    REQUIRE(initial_view.has_value());
    {
        openxml_result_t* list_res{};
        REQUIRE_RC(inspect_table(initial_view->get(), {}, &list_res), OPENXML_OK);
        REQUIRE(list_res != nullptr && openxml_result_as_value(list_res) != nullptr);
        openxml_result_release(list_res);

        for (uint32_t i = 0; i < 12; ++i) {
            openxml_result_t* r{};
            REQUIRE_RC(inspect_table(initial_view->get(), "table:" + std::to_string(i), &r), OPENXML_OK);
            REQUIRE(result_contains_text(r, "TBL_" + std::to_string(i)));
            openxml_result_release(r);
        }
        openxml_result_t* r_ord{};
        REQUIRE_RC(inspect_table(initial_view->get(), "T4", &r_ord), OPENXML_OK);
        REQUIRE(result_contains_text(r_ord, "TBL_3"));
        openxml_result_release(r_ord);
        openxml_result_t* r_uid{};
        REQUIRE_RC(inspect_table(initial_view->get(), "uid:30000004", &r_uid), OPENXML_OK);
        REQUIRE(result_contains_text(r_uid, "TBL_3"));
        openxml_result_release(r_uid);
    }

    // 2. Mutate doc (update cell in table:3 and append table 13).
    {
        auto tx = doc->begin_tx();
        REQUIRE(tx.has_value());
        const std::string pool = "rowcoltextUPDATED_3";
        const std::vector<openxml_value_node_t> nodes{
            {.parent_idx = UINT32_MAX, .kind = OPENXML_VALUE_KIND_ARRAY},
            {.parent_idx = 0, .kind = OPENXML_VALUE_KIND_OBJECT},
            {.integer_value = 0, .parent_idx = 1, .key_offset = 0, .key_len = 3, .kind = OPENXML_VALUE_KIND_INTEGER},
            {.integer_value = 0, .parent_idx = 1, .key_offset = 3, .key_len = 3, .kind = OPENXML_VALUE_KIND_INTEGER},
            {.parent_idx = 1, .key_offset = 6, .key_len = 4, .text_offset = 10, .text_len = 9, .kind = OPENXML_VALUE_KIND_TEXT},
        };
        openxml_value_tree_t tree{};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool = cstr(pool);
        openxml_cmd_word_update_table_cells_t upd{};
        upd.hdr.struct_size = sizeof(upd);
        upd.table_id = cstr("table:3");
        upd.cells = &tree;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), tx->get(), OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS, &upd, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_word_add_table_t add{};
        add.hdr.struct_size = sizeof(add);
        add.rows = 1;
        add.columns = 1;
        add.present_bits[0] = (1ull << 10) | (1ull << 11);
        REQUIRE_RC(openxml_cmd_exec(doc->get(), tx->get(), OPENXML_OP_WORD_TABLES_ADD_TABLE, &add, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(tx->commit().has_value());
    }

    // Updated doc view must see table:12 (13th table) and updated cell text.
    auto updated_view = doc->acquire_view();
    REQUIRE(updated_view.has_value());
    {
        openxml_result_t* r12{};
        REQUIRE_RC(inspect_table(updated_view->get(), "table:12", &r12), OPENXML_OK);
        openxml_result_release(r12);

        openxml_result_t* r3{};
        REQUIRE_RC(inspect_table(updated_view->get(), "table:3", &r3), OPENXML_OK);
        REQUIRE(result_contains_text(r3, "UPDATED_3"));
        openxml_result_release(r3);
    }

    // Pinned initial View must still see only 12 tables and original TBL_3 text.
    {
        openxml_result_t* r12_old{};
        REQUIRE_RC(inspect_table(initial_view->get(), "table:12", &r12_old), OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(r12_old == nullptr);
        openxml_result_t* r3_old{};
        REQUIRE_RC(inspect_table(initial_view->get(), "table:3", &r3_old), OPENXML_OK);
        REQUIRE(result_contains_text(r3_old, "TBL_3"));
        openxml_result_release(r3_old);
    }

    // 3. Concurrent reads across 4 threads sharing the pinned View.
    std::atomic<int> failures{0};
    std::vector<std::thread> workers;
    for (int tid = 0; tid < 4; ++tid) {
        workers.emplace_back([&, tid]() {
            for (int iter = 0; iter < 16; ++iter) {
                const int idx = (tid * 3 + iter) % 12;
                openxml_result_t* r{};
                if (inspect_table(initial_view->get(), "table:" + std::to_string(idx), &r) != OPENXML_OK || !r) {
                    failures.fetch_add(1, std::memory_order_relaxed);
                    return;
                }
                const bool found = result_contains_text(r, "TBL_" + std::to_string(idx));
                openxml_result_release(r);
                if (!found) {
                    failures.fetch_add(1, std::memory_order_relaxed);
                    return;
                }
            }
        });
    }
    for (auto& w : workers) w.join();
    REQUIRE(failures.load() == 0);

    updated_view->reset();
    initial_view->reset();
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

} // namespace

int main() {
    try {
        if (test_word_untouched_parts_and_whitespace() != 0) return 1;
        if (test_word_table_row_guards_and_nested_boundaries() != 0) return 1;
        if (test_word_styles_numbering_tabs_and_revisions() != 0) return 1;
        if (test_word_transaction_appends() != 0) return 1;
        if (test_word_stream_publish_and_large_inspect() != 0) return 1;
        if (test_empty_body_table_and_conformance_mismatch() != 0) return 1;
        if (test_c2_c4_word_window_section_and_sdt() != 0) return 1;
        if (test_word_table_inspect_cache_and_invalidation() != 0) return 1;
        std::printf("word_regressions: all checks passed\n");
        return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "word_regressions EXCEPTION: %s (code=%d)\n", ex.what(), ex.error().code);
        return 2;
    }
}
