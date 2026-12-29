/**
 * @file PackageMetadata.cpp
 * @brief Regression tests for package core properties, personal info cleanup, comment removal, and placeholder scanning.
 */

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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "package_metadata:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

std::string_view text(openxml_str_t s) {
    return s.ptr ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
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
        put16(0); // stored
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

std::string read_part(openxml_doc_t* doc, std::string_view uri, int* out_code = nullptr) {
    openxml_blob_lease_t* lease{};
    const openxml_str_t uri_str = str(uri);
    int code = openxml_doc_part(doc, &uri_str, &lease, nullptr);
    if (out_code) *out_code = code;
    if (code != OPENXML_OK || !lease) return {};
    const void* ptr{};
    uint64_t len{};
    if (openxml_blob_data(lease, &ptr, &len) != OPENXML_OK) {
        openxml_blob_release(lease);
        return {};
    }
    std::string out(static_cast<const char*>(ptr), static_cast<size_t>(len));
    openxml_blob_release(lease);
    return out;
}

std::string save_zip_bytes(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease{};
    if (openxml_doc_save_zip(doc, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr{};
    uint64_t len{};
    if (openxml_blob_data(lease, &ptr, &len) != OPENXML_OK) {
        openxml_blob_release(lease);
        return {};
    }
    std::string out(static_cast<const char*>(ptr), static_cast<size_t>(len));
    openxml_blob_release(lease);
    return out;
}

const openxml_value_node_t& node_at(const openxml_result_view_t* v, uint32_t i) {
    return *reinterpret_cast<const openxml_value_node_t*>(
        static_cast<const unsigned char*>(v->nodes.ptr) + size_t(i) * v->nodes.elem_stride);
}

std::string find_root_string(const openxml_result_view_t* v, std::string_view key) {
    auto pool = text(v->utf8_pool);
    for (uint32_t i = 1; i < v->nodes.len; ++i) {
        const auto& n = node_at(v, i);
        if (n.parent_idx == 0 && n.kind == OPENXML_VALUE_KIND_TEXT &&
            pool.substr(n.key_offset, n.key_len) == key) {
            return std::string(pool.substr(n.text_offset, n.text_len));
        }
    }
    return {};
}

bool has_root_key(const openxml_result_view_t* v, std::string_view key) {
    auto pool = text(v->utf8_pool);
    for (uint32_t i = 1; i < v->nodes.len; ++i) {
        const auto& n = node_at(v, i);
        if (n.parent_idx == 0 && pool.substr(n.key_offset, n.key_len) == key) return true;
    }
    return false;
}

int64_t find_root_int(const openxml_result_view_t* v, std::string_view key) {
    auto pool = text(v->utf8_pool);
    for (uint32_t i = 1; i < v->nodes.len; ++i) {
        const auto& n = node_at(v, i);
        if (n.parent_idx == 0 && n.kind == OPENXML_VALUE_KIND_INTEGER &&
            pool.substr(n.key_offset, n.key_len) == key) {
            return n.integer_value;
        }
    }
    return -1;
}

std::string make_sample_docx(bool include_core) {
    std::vector<ZipEntry> entries;
    std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Default Extension="png" ContentType="image/png"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(<Override PartName="/word/comments.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"/>)"
        R"(<Override PartName="/docProps/app.xml" ContentType="application/vnd.openxmlformats-officedocument.extended-properties+xml"/>)";
    if (include_core) {
        ct += R"(<Override PartName="/docProps/core.xml" ContentType="application/vnd.openxmlformats-package.core-properties+xml"/>)";
    }
    ct += R"(</Types>)";
    entries.push_back({"[Content_Types].xml", ct});

    std::string rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties" Target="docProps/app.xml"/>)";
    if (include_core) {
        rels += R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)";
    }
    rels += R"(</Relationships>)";
    entries.push_back({"_rels/.rels", rels});

    if (include_core) {
        entries.push_back({"docProps/core.xml",
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:dcterms="http://purl.org/dc/terms/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">)"
            R"(<dc:title>Initial Title</dc:title>)"
            R"(<dc:creator>Alice</dc:creator>)"
            R"(<cp:lastModifiedBy>Bob</cp:lastModifiedBy>)"
            R"(<dcterms:created xsi:type="dcterms:W3CDTF">2026-01-01T00:00:00Z</dcterms:created>)"
            R"(</cp:coreProperties>)"});
    }

    entries.push_back({"docProps/app.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Properties xmlns="http://schemas.openxmlformats.org/officeDocument/2006/extended-properties">)"
        R"(<Application>OpenXML</Application><Manager>Carol</Manager><Company>Acme Corp</Company>)"
        R"(</Properties>)"});

    entries.push_back({"word/_rels/document.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments" Target="comments.xml"/>)"
        R"(</Relationships>)"});

    entries.push_back({"word/document.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
        R"(<w:p><w:commentRangeStart w:id="0"/><w:r><w:t>Hello {{</w:t></w:r><w:r><w:t>client_name}} and [[region]]</w:t></w:r><w:commentRangeEnd w:id="0"/><w:r><w:commentReference w:id="0"/></w:r></w:p>)"
        R"(<w:p><w:ins w:id="1" w:author="Alice" w:initials="AL"><w:r><w:t>Added {{amount}}</w:t></w:r></w:ins></w:p>)"
        R"(</w:body></w:document>)"});

    entries.push_back({"word/comments.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:comments xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:comment w:id="0" w:author="Alice" w:initials="AL"><w:p><w:r><w:t>Please check</w:t></w:r></w:p></w:comment>)"
        R"(</w:comments>)"});

    // Unrelated binary media part to verify lossless passthrough.
    entries.push_back({"word/media/pixel.png", std::string("\x89PNG\r\n\x1a\nPAYLOAD1234", 19)});
    return build_zip(entries);
}

std::string make_sample_xlsx() {
    std::vector<ZipEntry> entries;
    entries.push_back({"[Content_Types].xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
        R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
        R"(<Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>)"
        R"(<Override PartName="/xl/comments1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"/>)"
        R"(</Types>)"});
    entries.push_back({"_rels/.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"xl/workbook.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheets><sheet name="Sheet1" sheetId="1" r:id="rId1" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"/></sheets></workbook>)"});
    entries.push_back({"xl/_rels/workbook.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings" Target="sharedStrings.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"xl/sharedStrings.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" count="1" uniqueCount="1"><si><t>Quarter {{quarter}}</t></si></sst>)"});
    entries.push_back({"xl/worksheets/sheet1.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData><row r="1"><c r="A1" t="inlineStr"><is><t>Owner {{owner}}</t></is></c></row></sheetData></worksheet>)"});
    entries.push_back({"xl/worksheets/_rels/sheet1.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments" Target="../comments1.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"xl/comments1.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<comments xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><authors><author>Dave</author></authors><commentList><comment ref="A1" authorId="0"><text><t>Check formula</t></text></comment></commentList></comments>)"});
    return build_zip(entries);
}

std::string make_sample_pptx() {
    std::vector<ZipEntry> entries;
    entries.push_back({"[Content_Types].xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
        R"(<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)"
        R"(<Override PartName="/ppt/comments/comment1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.comments+xml"/>)"
        R"(<Override PartName="/ppt/commentAuthors.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.commentAuthors+xml"/>)"
        R"(</Types>)"});
    entries.push_back({"_rels/.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"ppt/presentation.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"/>)"});
    entries.push_back({"ppt/_rels/presentation.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/commentAuthors" Target="commentAuthors.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"ppt/slides/slide1.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld><p:spTree><p:sp><p:txBody><a:p><a:r><a:t>Deck {{topic}}</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)"});
    entries.push_back({"ppt/slides/_rels/slide1.xml.rels",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments" Target="../comments/comment1.xml"/>)"
        R"(</Relationships>)"});
    entries.push_back({"ppt/commentAuthors.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:cmAuthorLst xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cmAuthor id="0" name="Eve" initials="EV"/></p:cmAuthorLst>)"});
    entries.push_back({"ppt/comments/comment1.xml",
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:cmLst xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cm authorId="0" idx="1"><p:text>Slide note</p:text></p:cm></p:cmLst>)"});
    return build_zip(entries);
}

int test_core_properties_and_cleanup(openxml_env_t* env) {
    // 1. Existing core.xml: get -> set -> empty deletes property -> persist & reopen -> untouched media lossless
    const std::string zip_bytes = make_sample_docx(true);
    openxml_doc_t* raw_doc{};
    REQUIRE(openxml_doc_open_zip(env, zip_bytes.data(), zip_bytes.size(), nullptr, &raw_doc) == OPENXML_OK);
    openxml::fluent::Document doc(raw_doc, openxml_doc_release);

    // Get initial core properties
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_get_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, &req, &res, &err) == OPENXML_OK);
        REQUIRE(!err && res);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && v->hdr.struct_size == sizeof(*v));
        REQUIRE(find_root_string(v, "title") == "Initial Title");
        REQUIRE(find_root_string(v, "creator") == "Alice");
        REQUIRE(find_root_string(v, "last_modified_by") == "Bob");
        REQUIRE(find_root_string(v, "created") == "2026-01-01T00:00:00Z");
        openxml_result_release(res);
    }

    // Set multiple properties including XML special chars & UTF-8; remove subject/title via empty string
    {
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6);
        req.title = str("Report <Q4> & 中文");
        req.subject = str("Finance");
        req.keywords = str("k1,k2");
        req.description = str("Summary");
        req.category = str("Internal");
        req.revision = str("3");
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.revision == 1 && receipt.changed == 6);
    }
    // Clear title using empty string; verify created/lastModifiedBy preserved
    {
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.title = str("");
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.revision == 2 && receipt.changed == 1);
    }

    // Save ZIP and reopen to verify persisted core.xml and untouched media bytes
    const std::string saved1 = save_zip_bytes(doc.get());
    REQUIRE(!saved1.empty());
    openxml_doc_t* reopened_raw{};
    REQUIRE(openxml_doc_open_zip(env, saved1.data(), saved1.size(), nullptr, &reopened_raw) == OPENXML_OK);
    openxml::fluent::Document reopened(reopened_raw, openxml_doc_release);
    REQUIRE(read_part(reopened.get(), "word/media/pixel.png") == std::string("\x89PNG\r\n\x1a\nPAYLOAD1234", 19));
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(reopened.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_get_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, &req, &res, &err) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(!has_root_key(v, "title"));
        REQUIRE(find_root_string(v, "subject") == "Finance");
        REQUIRE(find_root_string(v, "creator") == "Alice");
        REQUIRE(find_root_string(v, "last_modified_by") == "Bob");
        REQUIRE(find_root_string(v, "created") == "2026-01-01T00:00:00Z");
        openxml_result_release(res);
    }

    // 2. Scan placeholders (default {{}} across split runs + custom [[]])
    {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(reopened.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_scan_placeholders_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, &req, &res, &err) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_root_int(v, "count") == 2);
        auto pool = text(v->utf8_pool);
        REQUIRE(pool.find("client_name") != std::string_view::npos);
        REQUIRE(pool.find("amount") != std::string_view::npos);
        openxml_result_release(res);

        // Custom delimiters [[ ]]
        req.present_bits[0] = 3u;
        req.open_delimiter = str("[[");
        req.close_delimiter = str("]]");
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, &req, &res, &err) == OPENXML_OK);
        v = openxml_result_as_value(res);
        REQUIRE(v && find_root_int(v, "count") == 1);
        REQUIRE(text(v->utf8_pool).find("region") != std::string_view::npos);
        openxml_result_release(res);

        // Empty delimiter rejected before execution
        req.open_delimiter = str("");
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, &req, &res, &err) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(!res && err);
        openxml_error_release(err);
    }

    // 3. Remove personal info with custom anonymized_author
    {
        openxml_cmd_package_remove_personal_info_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = 1u;
        req.anonymized_author = str("Anonymous");
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(reopened.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed >= 4);

        auto app_xml = read_part(reopened.get(), "docProps/app.xml");
        REQUIRE(app_xml.find("Carol") == std::string::npos && app_xml.find("Acme Corp") == std::string::npos);
        auto doc_xml = read_part(reopened.get(), "word/document.xml");
        REQUIRE(doc_xml.find("Alice") == std::string::npos && doc_xml.find("Anonymous") != std::string::npos);
    }

    // 4. Remove comments + verify savepoint rollback & reopen
    {
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(reopened.get(), nullptr, &tx) == OPENXML_OK);
        uint64_t mark{};
        REQUIRE(openxml_tx_savepoint(tx, &mark) == OPENXML_OK);
        openxml_cmd_package_remove_comments_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(reopened.get(), tx, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed == 1);
        // Rollback to savepoint and verify comment part still exists after publish
        REQUIRE(openxml_tx_rollback_to(tx, mark) == OPENXML_OK);
        uint64_t candidate{};
        REQUIRE(openxml_tx_prepare(tx, &candidate, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_publish(tx, candidate) == OPENXML_OK);
        openxml_tx_release(tx);
        int code = 0;
        (void)read_part(reopened.get(), "word/comments.xml", &code);
        REQUIRE(code == OPENXML_OK);

        // Now execute remove_comments for real
        REQUIRE(openxml_cmd_exec(reopened.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed == 1);
        (void)read_part(reopened.get(), "word/comments.xml", &code);
        REQUIRE(code == OPENXML_ERR_STALE_LOCATOR);
        auto doc_xml = read_part(reopened.get(), "word/document.xml");
        REQUIRE(doc_xml.find("commentRangeStart") == std::string::npos);
        REQUIRE(doc_xml.find("commentReference") == std::string::npos);
        REQUIRE(doc_xml.find("client_name") != std::string::npos);
        auto rels_xml = read_part(reopened.get(), "word/_rels/document.xml.rels");
        REQUIRE(rels_xml.find("comments.xml") == std::string::npos);
        auto ct_xml = read_part(reopened.get(), "[Content_Types].xml");
        REQUIRE(ct_xml.find("word/comments.xml") == std::string::npos);

        // Save, reopen, and validate
        const std::string saved2 = save_zip_bytes(reopened.get());
        REQUIRE(!saved2.empty());
        openxml_doc_t* final_raw{};
        REQUIRE(openxml_doc_open_zip(env, saved2.data(), saved2.size(), nullptr, &final_raw) == OPENXML_OK);
        openxml::fluent::Document final_doc(final_raw, openxml_doc_release);
        REQUIRE(read_part(final_doc.get(), "word/media/pixel.png") == std::string("\x89PNG\r\n\x1a\nPAYLOAD1234", 19));
        openxml_validation_report_t report{};
        REQUIRE(openxml_doc_validate(final_doc.get(), nullptr, &report, nullptr, 0, nullptr) == OPENXML_OK);
        REQUIRE(report.introduced == 0);
    }

    // 5. Package without core.xml: set_core_properties creates core.xml + rel + content type
    {
        const std::string no_core = make_sample_docx(false);
        openxml_doc_t* nc_raw{};
        REQUIRE(openxml_doc_open_zip(env, no_core.data(), no_core.size(), nullptr, &nc_raw) == OPENXML_OK);
        openxml::fluent::Document nc(nc_raw, openxml_doc_release);
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.title = str("Created Core");
        req.creator = str("AuthorX");
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec(nc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed == 2);
        const std::string saved = save_zip_bytes(nc.get());
        openxml_doc_t* check_raw{};
        REQUIRE(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &check_raw) == OPENXML_OK);
        openxml::fluent::Document check_doc(check_raw, openxml_doc_release);
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(check_doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_get_core_properties_t get_req{};
        get_req.hdr.struct_size = sizeof(get_req);
        openxml_result_t* res{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, &get_req, &res, &err) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(find_root_string(v, "title") == "Created Core");
        REQUIRE(find_root_string(v, "creator") == "AuthorX");
        openxml_result_release(res);
    }

    // 6. Cancellation leaves revision unchanged and allows clean retry
    {
        openxml_cancel_t* cancel{};
        REQUIRE(openxml_cancel_create(env, &cancel) == OPENXML_OK);
        REQUIRE(openxml_cancel_request(cancel) == OPENXML_OK);
        uint32_t state{};
        uint64_t rev_before{}, rev_after{};
        REQUIRE(openxml_doc_state(reopened.get(), &state, &rev_before) == OPENXML_OK);
        openxml_cmd_package_set_core_properties_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = 1u;
        req.title = str("Cancelled");
        openxml_edit_receipt_t receipt{};
        openxml_error_t* err{};
        REQUIRE(openxml_cmd_exec_cancelable(reopened.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES,
                                            &req, &receipt, &err, cancel) == OPENXML_ERR_CANCELLED);
        REQUIRE(err);
        openxml_error_release(err);
        openxml_cancel_release(cancel);
        REQUIRE(openxml_doc_state(reopened.get(), &state, &rev_after) == OPENXML_OK);
        REQUIRE(rev_after == rev_before);
        // Retry without cancel succeeds
        REQUIRE(openxml_cmd_exec(reopened.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES,
                                 &req, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.revision == rev_before + 1);
    }

    // 7. Preserve untouched core properties (cp:lastPrinted), match alternate Word prefix (m:author),
    // and preserve external hyperlink relationships whose URL contains "/comments".
    {
        const std::string ext_doc =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" )"
            R"(xmlns:m="http://schemas.openxmlformats.org/wordprocessingml/2006/main" )"
            R"(xmlns:x="urn:custom-author" )"
            R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
            R"(<w:body><w:p>)"
            R"(<w:commentRangeStart w:id="0"/>)"
            R"(<w:ins w:id="1" m:author="AltPrefix" m:initials="AP"><w:r><w:t>Hello</w:t></w:r></w:ins>)"
            R"(<w:ins w:id="2" w:author="StdPrefix" w:initials="SP"><w:r><w:t>World</w:t></w:r></w:ins>)"
            R"(<w:r x:author="KeepMe"><w:t>Other</w:t></w:r>)"
            R"(<w:commentRangeEnd w:id="0"/>)"
            R"(<w:r><w:commentReference w:id="0"/></w:r>)"
            R"(<w:hyperlink r:id="rIdExt"><w:r><w:t>Guide</w:t></w:r></w:hyperlink>)"
            R"(</w:p></w:body></w:document>)";
        const std::string ext_comments =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<m:comments xmlns:m="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<m:comment m:id="0" m:author="CommentAuthor" m:initials="CA"><m:p><m:r><m:t>Note</m:t></m:r></m:p></m:comment>)"
            R"(</m:comments>)";
        const std::string ext_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments" Target="comments.xml"/>)"
            R"(<Relationship Id="rIdExt" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="https://example.org/comments/guide" TargetMode="External"/>)"
            R"(</Relationships>)";
        const std::string ext_core =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" )"
            R"(xmlns:dc="http://purl.org/dc/elements/1.1/">)"
            R"(<dc:title>Old Title</dc:title>)"
            R"(<dc:creator>OriginalAuthor</dc:creator>)"
            R"(<cp:lastPrinted>2026-01-15T08:30:00Z</cp:lastPrinted>)"
            R"(</cp:coreProperties>)";
        const std::string ext_root_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)"
            R"(</Relationships>)";
        const std::string ext_ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
            R"(<Override PartName="/word/comments.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"/>)"
            R"(<Override PartName="/docProps/core.xml" ContentType="application/vnd.openxmlformats-package.core-properties+xml"/>)"
            R"(</Types>)";
        const std::string ext_zip = build_zip({
            {"[Content_Types].xml", ext_ct},
            {"_rels/.rels", ext_root_rels},
            {"docProps/core.xml", ext_core},
            {"word/document.xml", ext_doc},
            {"word/comments.xml", ext_comments},
            {"word/_rels/document.xml.rels", ext_rels},
        });

        openxml_doc_t* edoc_raw{};
        REQUIRE(openxml_doc_open_zip(env, ext_zip.data(), ext_zip.size(), nullptr, &edoc_raw) == OPENXML_OK);
        openxml::fluent::Document edoc(edoc_raw, openxml_doc_release);

        // Update only title -> cp:lastPrinted must survive verbatim.
        openxml_cmd_package_set_core_properties_t sreq{};
        sreq.hdr.struct_size = sizeof(sreq);
        sreq.present_bits[0] = 1u;
        sreq.title = str("New Title");
        openxml_edit_receipt_t rcpt{};
        REQUIRE(openxml_cmd_exec(edoc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES, &sreq, &rcpt, nullptr) == OPENXML_OK);
        const std::string core_after_title = read_part(edoc.get(), "docProps/core.xml");
        REQUIRE(core_after_title.find("<dc:title>New Title</dc:title>") != std::string::npos);
        REQUIRE(core_after_title.find("<cp:lastPrinted>2026-01-15T08:30:00Z</cp:lastPrinted>") != std::string::npos);

        // Remove personal info -> both w: and m: Word author/initials replaced; x:author and cp:lastPrinted preserved.
        openxml_cmd_package_remove_personal_info_t preq{};
        preq.hdr.struct_size = sizeof(preq);
        preq.present_bits[0] = 1u;
        preq.anonymized_author = str("Anon");
        REQUIRE(openxml_cmd_exec(edoc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, &preq, &rcpt, nullptr) == OPENXML_OK);
        const std::string core_after_pii = read_part(edoc.get(), "docProps/core.xml");
        REQUIRE(core_after_pii.find("<cp:lastPrinted>2026-01-15T08:30:00Z</cp:lastPrinted>") != std::string::npos);
        const std::string doc_after_pii = read_part(edoc.get(), "word/document.xml");
        REQUIRE(doc_after_pii.find("AltPrefix") == std::string::npos);
        REQUIRE(doc_after_pii.find("StdPrefix") == std::string::npos);
        REQUIRE(doc_after_pii.find("m:author=\"Anon\"") != std::string::npos);
        REQUIRE(doc_after_pii.find("m:initials=\"Anon\"") != std::string::npos);
        REQUIRE(doc_after_pii.find("x:author=\"KeepMe\"") != std::string::npos);
        const std::string cmt_after_pii = read_part(edoc.get(), "word/comments.xml");
        REQUIRE(cmt_after_pii.find("CommentAuthor") == std::string::npos);
        REQUIRE(cmt_after_pii.find("m:author=\"Anon\"") != std::string::npos);

        // Rollback remove_comments preserves both comments and external hyperlink.
        openxml_tx_t* tx{};
        REQUIRE(openxml_tx_begin(edoc.get(), nullptr, &tx) == OPENXML_OK);
        openxml_cmd_package_remove_comments_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        REQUIRE(openxml_cmd_exec(edoc.get(), tx, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &creq, &rcpt, nullptr) == OPENXML_OK);
        REQUIRE(openxml_tx_rollback(tx) == OPENXML_OK);
        openxml_tx_release(tx);
        int code = 0;
        (void)read_part(edoc.get(), "word/comments.xml", &code);
        REQUIRE(code == OPENXML_OK);
        REQUIRE(read_part(edoc.get(), "word/_rels/document.xml.rels").find("https://example.org/comments/guide") != std::string::npos);

        // Real remove_comments removes comment part & rel, keeps external hyperlink rel intact after save/reopen.
        REQUIRE(openxml_cmd_exec(edoc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &creq, &rcpt, nullptr) == OPENXML_OK);
        const std::string saved_ext = save_zip_bytes(edoc.get());
        openxml_doc_t* re_raw{};
        REQUIRE(openxml_doc_open_zip(env, saved_ext.data(), saved_ext.size(), nullptr, &re_raw) == OPENXML_OK);
        openxml::fluent::Document re_doc(re_raw, openxml_doc_release);
        (void)read_part(re_doc.get(), "word/comments.xml", &code);
        REQUIRE(code == OPENXML_ERR_STALE_LOCATOR);
        const std::string rels_final = read_part(re_doc.get(), "word/_rels/document.xml.rels");
        REQUIRE(rels_final.find("comments.xml") == std::string::npos);
        REQUIRE(rels_final.find(R"(Id="rIdExt")") != std::string::npos);
        REQUIRE(rels_final.find(R"(Target="https://example.org/comments/guide")") != std::string::npos);
        REQUIRE(rels_final.find(R"(TargetMode="External")") != std::string::npos);
        REQUIRE(read_part(re_doc.get(), "word/document.xml").find(R"(r:id="rIdExt")") != std::string::npos);
        REQUIRE(read_part(re_doc.get(), "docProps/core.xml").find("<cp:lastPrinted>2026-01-15T08:30:00Z</cp:lastPrinted>") != std::string::npos);
    }

    return 0;
}

int test_sheet_and_deck_packages(openxml_env_t* env) {
    // XLSX: scan_placeholders (sharedStrings + inlineStr), remove_personal_info, remove_comments
    {
        const std::string xlsx = make_sample_xlsx();
        openxml_doc_t* raw{};
        REQUIRE(openxml_doc_open_zip(env, xlsx.data(), xlsx.size(), nullptr, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_scan_placeholders_t scan{};
        scan.hdr.struct_size = sizeof(scan);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, &scan, &res, &err) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_root_int(v, "count") == 2);
        REQUIRE(text(v->utf8_pool).find("quarter") != std::string_view::npos);
        REQUIRE(text(v->utf8_pool).find("owner") != std::string_view::npos);
        openxml_result_release(res);

        openxml_cmd_package_remove_personal_info_t pii{};
        pii.hdr.struct_size = sizeof(pii);
        openxml_edit_receipt_t receipt{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, &pii, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed >= 1);
        REQUIRE(read_part(doc.get(), "xl/comments1.xml").find("Dave") == std::string::npos);

        openxml_cmd_package_remove_comments_t rm{};
        rm.hdr.struct_size = sizeof(rm);
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &rm, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed == 1);
        int code = 0;
        (void)read_part(doc.get(), "xl/comments1.xml", &code);
        REQUIRE(code == OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(read_part(doc.get(), "xl/worksheets/_rels/sheet1.xml.rels").find("comments1.xml") == std::string::npos);
    }

    // PPTX: scan_placeholders, remove_personal_info, remove_comments
    {
        const std::string pptx = make_sample_pptx();
        openxml_doc_t* raw{};
        REQUIRE(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &raw) == OPENXML_OK);
        openxml::fluent::Document doc(raw, openxml_doc_release);

        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        openxml_cmd_package_scan_placeholders_t scan{};
        scan.hdr.struct_size = sizeof(scan);
        openxml_result_t* res{};
        openxml_error_t* err{};
        REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS, &scan, &res, &err) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_root_int(v, "count") == 1);
        REQUIRE(text(v->utf8_pool).find("topic") != std::string_view::npos);
        openxml_result_release(res);

        openxml_cmd_package_remove_personal_info_t pii{};
        pii.hdr.struct_size = sizeof(pii);
        openxml_edit_receipt_t receipt{};
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO, &pii, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed >= 2);
        REQUIRE(read_part(doc.get(), "ppt/commentAuthors.xml").find("Eve") == std::string::npos);

        openxml_cmd_package_remove_comments_t rm{};
        rm.hdr.struct_size = sizeof(rm);
        REQUIRE(openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS, &rm, &receipt, &err) == OPENXML_OK);
        REQUIRE(!err && receipt.changed == 1);
        int code = 0;
        (void)read_part(doc.get(), "ppt/comments/comment1.xml", &code);
        REQUIRE(code == OPENXML_ERR_STALE_LOCATOR);
        (void)read_part(doc.get(), "ppt/commentAuthors.xml", &code);
        REQUIRE(code == OPENXML_ERR_STALE_LOCATOR);
    }

    return 0;
}

#ifdef TEST_PROTOCOL
int test_l3_protocol_equivalence(openxml_env_t* env) {
    using namespace openxml::protocol;
    const std::string zip_bytes = make_sample_docx(true);
    openxml_doc_t* raw{};
    REQUIRE(openxml_doc_open_zip(env, zip_bytes.data(), zip_bytes.size(), nullptr, &raw) == OPENXML_OK);
    openxml::fluent::Document doc(raw, openxml_doc_release);

    constexpr Encoding formats[] = {Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
    for (auto fmt : formats) {
        openxml_view_t* view{};
        REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
        openxml::fluent::View pin(view, openxml_view_release);
        auto empty = transcode(Encoding::Json, fmt, "{}");
        REQUIRE(empty);
        std::string resp;
        REQUIRE(execute_encoded(doc.get(), view, "package.get_core_properties", fmt, *empty, resp) == OPENXML_OK);
        auto json_resp = transcode(fmt, Encoding::Json, resp);
        REQUIRE(json_resp);
        auto parsed = ParseJson(*json_resp);
        REQUIRE(parsed && parsed->IsObject());
        const auto* result = parsed->Find("result");
        REQUIRE(result && result->IsObject());
        REQUIRE(result->Find("title") && result->Find("title")->AsString() == "Initial Title");

        std::string scan_resp;
        REQUIRE(execute_encoded(doc.get(), view, "package.scan_placeholders", fmt, *empty, scan_resp) == OPENXML_OK);
        auto scan_json = transcode(fmt, Encoding::Json, scan_resp);
        REQUIRE(scan_json);
        auto scan_parsed = ParseJson(*scan_json);
        REQUIRE(scan_parsed && scan_parsed->Find("result") && scan_parsed->Find("result")->Find("count"));
        REQUIRE(scan_parsed->Find("result")->Find("count")->AsInt() == 2);
    }

    // Mutate via L3 JSON and verify via pure C
    std::string set_resp;
    REQUIRE(execute_encoded(doc.get(), nullptr, "package.set_core_properties", Encoding::Json,
                            R"({"title":"From L3","category":"Protocol"})", set_resp) == OPENXML_OK);
    openxml_view_t* view{};
    REQUIRE(openxml_view_acquire(doc.get(), &view) == OPENXML_OK);
    openxml::fluent::View pin(view, openxml_view_release);
    openxml_cmd_package_get_core_properties_t get_req{};
    get_req.hdr.struct_size = sizeof(get_req);
    openxml_result_t* res{};
    openxml_error_t* err{};
    REQUIRE(openxml_view_exec(view, OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES, &get_req, &res, &err) == OPENXML_OK);
    const auto* v = openxml_result_as_value(res);
    REQUIRE(find_root_string(v, "title") == "From L3");
    REQUIRE(find_root_string(v, "category") == "Protocol");
    openxml_result_release(res);
    return 0;
}
#endif

} // namespace

int test_package_metadata() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_core_properties_and_cleanup(env->get()));
    REQUIRE(!test_sheet_and_deck_packages(env->get()));
#ifdef TEST_PROTOCOL
    REQUIRE(!test_l3_protocol_equivalence(env->get()));
#endif
    return 0;
}
