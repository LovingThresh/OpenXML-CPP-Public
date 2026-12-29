/**
 * @file PackageInspect.cpp
 * @brief Regression tests for package validation, part listing, XML read/write escape hatch, and package copying.
 */

#include <openxml/fluent/Environment.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "package_inspect:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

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

const openxml_value_node_t& node_at(const openxml_result_view_t* v, uint32_t i) {
    return *reinterpret_cast<const openxml_value_node_t*>(
        static_cast<const char*>(v->nodes.ptr) + size_t(i) * v->nodes.elem_stride);
}

std::string_view node_key(const openxml_result_view_t* v, const openxml_value_node_t& n) {
    return n.key_len ? std::string_view(v->utf8_pool.ptr + n.key_offset, n.key_len) : std::string_view{};
}

std::string_view node_text(const openxml_result_view_t* v, const openxml_value_node_t& n) {
    return n.text_len ? std::string_view(v->utf8_pool.ptr + n.text_offset, n.text_len) : std::string_view{};
}

const openxml_value_node_t* find_child(const openxml_result_view_t* v, uint32_t parent, std::string_view key,
                                       uint32_t* out_idx = nullptr) {
    for (uint32_t i = 0; i < v->nodes.len; ++i) {
        const auto& n = node_at(v, i);
        if (n.parent_idx == parent && node_key(v, n) == key) {
            if (out_idx) *out_idx = i;
            return &n;
        }
    }
    return nullptr;
}

std::string decode_base64(std::string_view in) {
    auto val = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    std::string out;
    out.reserve((in.size() / 4) * 3);
    for (size_t i = 0; i + 3 < in.size(); i += 4) {
        const int a = val(in[i]);
        const int b = val(in[i + 1]);
        const int c = in[i + 2] == '=' ? 0 : val(in[i + 2]);
        const int d = in[i + 3] == '=' ? 0 : val(in[i + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0) return {};
        const uint32_t t = (uint32_t(a) << 18) | (uint32_t(b) << 12) | (uint32_t(c) << 6) | uint32_t(d);
        out.push_back(static_cast<char>((t >> 16) & 0xFF));
        if (in[i + 2] != '=') out.push_back(static_cast<char>((t >> 8) & 0xFF));
        if (in[i + 3] != '=') out.push_back(static_cast<char>(t & 0xFF));
    }
    return out;
}

std::string sample_docx_zip(std::string_view doc_xml) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Default Extension="png" ContentType="image/png"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(<Override PartName="/docProps/core.xml" ContentType="application/vnd.openxmlformats-package.core-properties+xml"/>)"
        R"(</Types>)";
    const std::string rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)"
        R"(</Relationships>)";
    const std::string core =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" xmlns:dc="http://purl.org/dc/elements/1.1/">)"
        R"(<dc:title>Inspect Sample</dc:title></cp:coreProperties>)";
    const std::string fake_png("\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR", 16);
    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", rels},
        {"word/document.xml", std::string(doc_xml)},
        {"docProps/core.xml", core},
        {"word/media/image1.png", fake_png},
    });
}

std::string sample_flat_opc(std::string_view doc_xml) {
    std::string out =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
        R"(<pkg:part pkg:name="/_rels/.rels" pkg:contentType="application/vnd.openxmlformats-package.relationships+xml"><pkg:xmlData>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"
        R"(</pkg:xmlData></pkg:part>)"
        R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)";
    out.append(doc_xml);
    out.append(
        R"(</pkg:xmlData></pkg:part>)"
        R"(<pkg:part pkg:name="/docProps/core.xml" pkg:contentType="application/vnd.openxmlformats-package.core-properties+xml"><pkg:xmlData>)"
        R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties" xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Frag</dc:title></cp:coreProperties>)"
        R"(</pkg:xmlData></pkg:part></pkg:package>)");
    return out;
}

} // namespace

int test_package_inspect() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);

    const std::string initial_doc =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Hello 中文世界</w:t></w:r></w:p></w:body></w:document>)";
    const std::string updated_doc =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Updated Part</w:t></w:r></w:p></w:body></w:document>)";
    const std::string zip_bytes = sample_docx_zip(initial_doc);

    openxml_doc_t* raw_doc{};
    REQUIRE(openxml_doc_open_zip(env->get(), zip_bytes.data(), zip_bytes.size(), nullptr, &raw_doc) == OPENXML_OK);
    openxml::fluent::Document doc(raw_doc, openxml_doc_release);

    // 1. list_parts (full + prefix + content_type_contains, untouched parts stay RawCompressed)
    {
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        openxml_cmd_package_list_parts_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res{};
        REQUIRE(openxml_package_inspect_list_parts(view.get(), &req, &res, nullptr) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v);
        const auto* count = find_child(v, 0, "count");
        REQUIRE(count && count->kind == OPENXML_VALUE_KIND_INTEGER && count->integer_value == 5);
        uint32_t arr_idx{};
        const auto* arr = find_child(v, 0, "parts", &arr_idx);
        REQUIRE(arr && arr->kind == OPENXML_VALUE_KIND_ARRAY);
        bool saw_png_compressed = false;
        for (uint32_t i = 0; i < v->nodes.len; ++i) {
            const auto& obj = node_at(v, i);
            if (obj.parent_idx != arr_idx) continue;
            const auto* uri = find_child(v, i, "uri");
            const auto* comp = find_child(v, i, "compressed");
            const auto* sz = find_child(v, i, "size_bytes");
            if (uri && node_text(v, *uri) == "word/media/image1.png") {
                REQUIRE(comp && comp->kind == OPENXML_VALUE_KIND_BOOL && comp->integer_value == 1);
                REQUIRE(sz && sz->integer_value == 16);
                saw_png_compressed = true;
            }
        }
        REQUIRE(saw_png_compressed);
        openxml_result_release(res);

        // Prefix filter with leading slash
        req.present_bits[0] = 1u << 0;
        req.prefix = str("/word/");
        res = nullptr;
        REQUIRE(openxml_package_inspect_list_parts(view.get(), &req, &res, nullptr) == OPENXML_OK);
        v = openxml_result_as_value(res);
        REQUIRE(find_child(v, 0, "count")->integer_value == 2);
        openxml_result_release(res);

        // Content-type filter (case-insensitive)
        req.present_bits[0] = 1u << 1;
        req.prefix = {};
        req.content_type_contains = str("CORE-PROPERTIES");
        res = nullptr;
        REQUIRE(openxml_package_inspect_list_parts(view.get(), &req, &res, nullptr) == OPENXML_OK);
        v = openxml_result_as_value(res);
        REQUIRE(find_child(v, 0, "count")->integer_value == 1);
        openxml_result_release(res);
    }

    // 2. read_part_xml (full, truncated UTF-8 safe, binary rejection, missing part)
    std::string doc_sha256;
    {
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        openxml_cmd_package_read_part_xml_t req{};
        req.hdr.struct_size = sizeof(req);
        req.part_uri = str("/word/document.xml");
        openxml_result_t* res{};
        REQUIRE(openxml_package_inspect_read_part_xml(view.get(), &req, &res, nullptr) == OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v);
        REQUIRE(node_text(v, *find_child(v, 0, "part_uri")) == "word/document.xml");
        doc_sha256 = std::string(node_text(v, *find_child(v, 0, "sha256")));
        REQUIRE(doc_sha256.size() == 64);
        REQUIRE(find_child(v, 0, "truncated")->integer_value == 0);
        REQUIRE(node_text(v, *find_child(v, 0, "xml")) == initial_doc);
        openxml_result_release(res);

        // Truncation cutting inside multi-byte UTF-8 ("中文世界")
        const size_t cjk_pos = initial_doc.find("中文世界");
        REQUIRE(cjk_pos != std::string::npos);
        req.present_bits[0] = 1u << 0;
        req.max_bytes = cjk_pos + 1;
        res = nullptr;
        REQUIRE(openxml_package_inspect_read_part_xml(view.get(), &req, &res, nullptr) == OPENXML_OK);
        v = openxml_result_as_value(res);
        REQUIRE(find_child(v, 0, "truncated")->integer_value == 1);
        REQUIRE(find_child(v, 0, "returned_bytes")->integer_value == static_cast<int64_t>(cjk_pos));
        openxml_result_release(res);

        // Reject binary part
        req.present_bits[0] = 0;
        req.part_uri = str("word/media/image1.png");
        res = nullptr;
        REQUIRE(openxml_package_inspect_read_part_xml(view.get(), &req, &res, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        // Reject missing part
        req.part_uri = str("word/does_not_exist.xml");
        REQUIRE(openxml_package_inspect_read_part_xml(view.get(), &req, &res, nullptr) == OPENXML_ERR_STALE_LOCATOR);
    }

    // 3. write_part_xml fences, invalidation, ChangeSet, and clean retry
    {
        uint32_t state{};
        uint64_t rev0{};
        openxml_borrow_t base_borrow{};
        REQUIRE(openxml_doc_state(doc.get(), &state, &rev0) == OPENXML_OK);
        REQUIRE(openxml_doc_borrow(doc.get(), &base_borrow) == OPENXML_OK);

        // Wrong expected_sha256 -> conflict, revision unchanged
        openxml_cmd_package_write_part_xml_t wreq{};
        wreq.hdr.struct_size = sizeof(wreq);
        wreq.present_bits[0] = 1u << 0;
        wreq.part_uri = str("word/document.xml");
        wreq.xml = str(updated_doc);
        wreq.expected_sha256 = str("0000000000000000000000000000000000000000000000000000000000000000");
        openxml_edit_receipt_t receipt{};
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_ERR_TX_CONFLICT);
        uint64_t rev_check{};
        REQUIRE(openxml_doc_state(doc.get(), &state, &rev_check) == OPENXML_OK && rev_check == rev0);

        // Malformed XML -> error, revision unchanged
        wreq.present_bits[0] = 0;
        wreq.xml = str("<w:document><w:unclosed>");
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_ERR_INVALID_UTF8_OR_XML);
        REQUIRE(openxml_doc_state(doc.get(), &state, &rev_check) == OPENXML_OK && rev_check == rev0);

        // OPC metadata fence -> read-only without allow_opc_metadata
        const std::string new_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties" Target="docProps/core.xml"/>)"
            R"(</Relationships>)";
        wreq.part_uri = str("_rels/.rels");
        wreq.xml = str(new_rels);
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_ERR_READ_ONLY);

        // Validation fence: schema-invalid root rejected when validate=YES
        wreq.part_uri = str("word/document.xml");
        wreq.xml = str(R"(<?xml version="1.0" encoding="UTF-8"?><w:badRoot xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"/>)");
        wreq.present_bits[0] = 1u << 2;
        wreq.validate = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_ERR_VALIDATION);
        REQUIRE(openxml_doc_state(doc.get(), &state, &rev_check) == OPENXML_OK && rev_check == rev0);

        // Cancellation fence
        openxml_cancel_t* raw_cancel{};
        REQUIRE(openxml_cancel_create(env->get(), &raw_cancel) == OPENXML_OK);
        openxml_cancel_request(raw_cancel);
        wreq.present_bits[0] = 0;
        wreq.xml = str(updated_doc);
        REQUIRE(openxml_cmd_exec_cancelable(doc.get(), nullptr, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML,
                                            &wreq, &receipt, nullptr, raw_cancel) == OPENXML_ERR_CANCELLED);
        openxml_cancel_release(raw_cancel);
        REQUIRE(openxml_doc_state(doc.get(), &state, &rev_check) == OPENXML_OK && rev_check == rev0);

        // Clean retry with matching expected_sha256 + validate=YES
        wreq.present_bits[0] = (1u << 0) | (1u << 2);
        wreq.expected_sha256 = str(doc_sha256);
        wreq.validate = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_OK);
        REQUIRE(receipt.revision == rev0 + 1);

        // Verify ReadView ChangeSet & bumped generation + untouched media part
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        openxml_change_set_t changes{};
        openxml_part_change_t changed_parts[8]{};
        REQUIRE(openxml_view_changes(view.get(), &base_borrow, &changes, changed_parts, 8) == OPENXML_OK);
        REQUIRE(changes.count >= 1 && changes.reported >= 1);
        REQUIRE(text(changed_parts[0].uri) == "word/document.xml");

        openxml_cmd_package_list_parts_t lreq{};
        lreq.hdr.struct_size = sizeof(lreq);
        openxml_result_t* lres{};
        REQUIRE(openxml_package_inspect_list_parts(view.get(), &lreq, &lres, nullptr) == OPENXML_OK);
        const auto* lv = openxml_result_as_value(lres);
        uint32_t arr_idx{};
        find_child(lv, 0, "parts", &arr_idx);
        bool doc_bumped = false;
        bool png_untouched = false;
        for (uint32_t i = 0; i < lv->nodes.len; ++i) {
            if (node_at(lv, i).parent_idx != arr_idx) continue;
            const auto uri = node_text(lv, *find_child(lv, i, "uri"));
            const auto gen = find_child(lv, i, "generation")->integer_value;
            const auto comp = find_child(lv, i, "compressed")->integer_value;
            if (uri == "word/document.xml" && gen >= 1 && comp == 0) doc_bumped = true;
            if (uri == "word/media/image1.png" && gen == 0 && comp == 1) png_untouched = true;
        }
        REQUIRE(doc_bumped && png_untouched);
        openxml_result_release(lres);

        // OPC metadata write succeeds when allow_opc_metadata=YES
        wreq.part_uri = str("_rels/.rels");
        wreq.xml = str(new_rels);
        wreq.present_bits[0] = 1u << 1;
        wreq.allow_opc_metadata = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_inspect_write_part_xml(doc.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_OK);
    }

    // 4. Fragment fence
    {
        const std::string flat = sample_flat_opc(initial_doc);
        openxml_doc_t* frag_raw{};
        REQUIRE(openxml_doc_open_flat(env->get(), flat.data(), flat.size(), OPENXML_SESSION_FRAGMENT, nullptr, &frag_raw) == OPENXML_OK);
        openxml::fluent::Document frag(frag_raw, openxml_doc_release);

        openxml_cmd_package_write_part_xml_t wreq{};
        wreq.hdr.struct_size = sizeof(wreq);
        wreq.part_uri = str("docProps/core.xml");
        wreq.xml = str(R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties"/>)");
        openxml_edit_receipt_t receipt{};
        REQUIRE(openxml_package_inspect_write_part_xml(frag.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_ERR_READ_ONLY);

        wreq.part_uri = str("word/document.xml");
        wreq.xml = str(updated_doc);
        REQUIRE(openxml_package_inspect_write_part_xml(frag.get(), nullptr, &wreq, &receipt, nullptr) == OPENXML_OK);
    }

    // 5. package.inspect.validate (valid + pre-existing errors + fail_on_error + scope)
    {
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        openxml_cmd_package_validate_t vreq{};
        vreq.hdr.struct_size = sizeof(vreq);
        openxml_result_t* vres{};
        REQUIRE(openxml_package_inspect_validate(view.get(), &vreq, &vres, nullptr) == OPENXML_OK);
        const auto* vv = openxml_result_as_value(vres);
        REQUIRE(find_child(vv, 0, "valid")->integer_value == 1);
        REQUIRE(find_child(vv, 0, "error_count")->integer_value == 0);
        openxml_result_release(vres);

        // Invalid scope rejected
        vreq.present_bits[0] = 1u << 0;
        vreq.scope = str("bogus_scope");
        REQUIRE(openxml_package_inspect_validate(view.get(), &vreq, &vres, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);

        // Package with pre-existing schema issue
        const std::string bad_zip = sample_docx_zip(
            R"(<?xml version="1.0" encoding="UTF-8"?><w:badRoot xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"/>)");
        openxml_doc_t* bad_raw{};
        REQUIRE(openxml_doc_open_zip(env->get(), bad_zip.data(), bad_zip.size(), nullptr, &bad_raw) == OPENXML_OK);
        openxml::fluent::Document bad_doc(bad_raw, openxml_doc_release);
        openxml_view_t* bad_view_raw{};
        REQUIRE(openxml_view_acquire(bad_doc.get(), &bad_view_raw) == OPENXML_OK);
        openxml::fluent::View bad_view(bad_view_raw, openxml_view_release);

        vreq.present_bits[0] = 0;
        vres = nullptr;
        REQUIRE(openxml_package_inspect_validate(bad_view.get(), &vreq, &vres, nullptr) == OPENXML_OK);
        vv = openxml_result_as_value(vres);
        REQUIRE(find_child(vv, 0, "valid")->integer_value == 0);
        REQUIRE(find_child(vv, 0, "error_count")->integer_value >= 1);
        openxml_result_release(vres);

        vreq.present_bits[0] = 1u << 2;
        vreq.fail_on_error = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_inspect_validate(bad_view.get(), &vreq, &vres, nullptr) == OPENXML_ERR_VALIDATION);

        // scope="introduced" ignores historical baseline issues
        vreq.present_bits[0] = (1u << 0) | (1u << 2);
        vreq.scope = str("introduced");
        vreq.fail_on_error = OPENXML_TRIBOOL_YES;
        vres = nullptr;
        REQUIRE(openxml_package_inspect_validate(bad_view.get(), &vreq, &vres, nullptr) == OPENXML_OK);
        vv = openxml_result_as_value(vres);
        REQUIRE(find_child(vv, 0, "valid")->integer_value == 1);
        openxml_result_release(vres);
    }

    // 6. package.metadata.copy_package (memory base64 + file overwrite=false/true)
    {
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        openxml_cmd_package_copy_package_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = 1u << 2;
        creq.output_memory = OPENXML_TRIBOOL_YES;
        openxml_result_t* cres{};
        REQUIRE(openxml_package_metadata_copy_package(view.get(), &creq, &cres, nullptr) == OPENXML_OK);
        const auto* cv = openxml_result_as_value(cres);
        const auto byte_len = find_child(cv, 0, "byte_length")->integer_value;
        const auto b64 = node_text(cv, *find_child(cv, 0, "base64"));
        const std::string decoded = decode_base64(b64);
        REQUIRE(decoded.size() == static_cast<size_t>(byte_len));
        REQUIRE(decoded.size() >= 4 && decoded[0] == 'P' && decoded[1] == 'K' && decoded[2] == 3 && decoded[3] == 4);
        openxml_result_release(cres);

#if !defined(__wasm__)
        const auto tmp_path = (std::filesystem::temp_directory_path() / "ox_copy_package_test.docx").string();
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);

        creq.present_bits[0] = 1u << 0;
        creq.path = str(tmp_path);
        creq.overwrite = OPENXML_TRIBOOL_UNSET;
        creq.output_memory = OPENXML_TRIBOOL_UNSET;
        cres = nullptr;
        REQUIRE(openxml_package_metadata_copy_package(view.get(), &creq, &cres, nullptr) == OPENXML_OK);
        cv = openxml_result_as_value(cres);
        REQUIRE(find_child(cv, 0, "written")->integer_value == 1);
        openxml_result_release(cres);

        // Second write without overwrite fails with conflict
        REQUIRE(openxml_package_metadata_copy_package(view.get(), &creq, &cres, nullptr) == OPENXML_ERR_TX_CONFLICT);

        // Overwrite=YES succeeds and copied file re-opens cleanly
        creq.present_bits[0] = (1u << 0) | (1u << 1);
        creq.overwrite = OPENXML_TRIBOOL_YES;
        cres = nullptr;
        REQUIRE(openxml_package_metadata_copy_package(view.get(), &creq, &cres, nullptr) == OPENXML_OK);
        openxml_result_release(cres);

        std::ifstream ifs(tmp_path, std::ios::binary);
        REQUIRE(ifs.good());
        const std::string disk_bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        ifs.close();
        std::filesystem::remove(tmp_path, ec);
        REQUIRE(disk_bytes == decoded);

        openxml_doc_t* reopened_raw{};
        REQUIRE(openxml_doc_open_zip(env->get(), disk_bytes.data(), disk_bytes.size(), nullptr, &reopened_raw) == OPENXML_OK);
        openxml::fluent::Document reopened(reopened_raw, openxml_doc_release);
        openxml_blob_lease_t* png_lease{};
        const openxml_str_t png_uri = str("word/media/image1.png");
        REQUIRE(openxml_doc_part(reopened.get(), &png_uri, &png_lease, nullptr) == OPENXML_OK);
        const void* png_ptr{};
        uint64_t png_len{};
        REQUIRE(openxml_blob_data(png_lease, &png_ptr, &png_len) == OPENXML_OK && png_len == 16);
        openxml_blob_release(png_lease);
#endif
    }

    // 7. L3 Protocol parity across JSON / CBOR / MsgPack
#ifdef TEST_PROTOCOL
    {
        using namespace openxml::protocol;
        constexpr Encoding encodings[] = {Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(doc.get(), &raw_view) == OPENXML_OK);
        openxml::fluent::View view(raw_view, openxml_view_release);

        for (auto fmt : encodings) {
            auto run_q = [&](std::string_view name, std::string_view args_json, std::string& out_json) -> int {
                auto wire = transcode(Encoding::Json, fmt, args_json);
                if (!wire) return -1;
                std::string resp;
                int code = execute_encoded(doc.get(), view.get(), name, fmt, *wire, resp);
                if (code == OPENXML_OK) {
                    auto decoded = transcode(fmt, Encoding::Json, resp);
                    if (!decoded) return -2;
                    out_json = *decoded;
                }
                return code;
            };

            std::string json_out;
            REQUIRE(run_q("package.list_parts", R"({"prefix":"word/"})", json_out) == OPENXML_OK);
            auto lp = ParseJson(json_out);
            REQUIRE(lp && lp->Find("status")->AsStringView() == "ok" && lp->Find("code")->AsInt() == 0);
            const auto* lres = lp->Find("result");
            REQUIRE(lres && lres->Find("count")->AsInt() == 2);

            REQUIRE(run_q("package.read_part_xml", R"({"part_uri":"word/document.xml"})", json_out) == OPENXML_OK);
            auto rp = ParseJson(json_out);
            REQUIRE(rp && rp->Find("status")->AsStringView() == "ok");
            const auto* rres = rp->Find("result");
            REQUIRE(rres && rres->Find("part_uri")->AsStringView() == "word/document.xml");

            REQUIRE(run_q("package.validate", R"({})", json_out) == OPENXML_OK);
            auto vp = ParseJson(json_out);
            REQUIRE(vp && vp->Find("status")->AsStringView() == "ok");
            const auto* vres = vp->Find("result");
            REQUIRE(vres && vres->Find("valid")->AsBool());

            REQUIRE(run_q("package.copy_package", R"({"output_base64":true})", json_out) == OPENXML_OK);
            auto cp = ParseJson(json_out);
            REQUIRE(cp && cp->Find("status")->AsStringView() == "ok");
            const auto* cres = cp->Find("result");
            REQUIRE(cres && !cres->Find("base64")->AsStringView().empty());
        }

        // Mutating write_part_xml via JSON/CBOR/MsgPack
        for (auto fmt : encodings) {
            const std::string args =
                R"({"part_uri":"word/document.xml","xml":"<?xml version=\"1.0\" encoding=\"UTF-8\"?><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:p><w:r><w:t>Protocol Write</w:t></w:r></w:p></w:body></w:document>","validate":true})";
            auto wire = transcode(Encoding::Json, fmt, args);
            REQUIRE(wire);
            std::string resp;
            REQUIRE(execute_encoded(doc.get(), nullptr, "package.write_part_xml", fmt, *wire, resp) == OPENXML_OK);
        }
    }
#endif

#if !defined(__wasm__)
    // A path-only copy fits below the size of its largest stored frame.
    {
        const std::string input = build_zip({
            {"[Content_Types].xml", R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="bin" ContentType="application/octet-stream"/></Types>)"},
            {"media/data.bin", std::string(1u << 20, 'q')}});
        openxml_env_options_t opts{};
        opts.hdr.struct_size = sizeof(opts);
        opts.present_bits[0] = 1u << 3;
        opts.staging = 128u << 10;
        openxml_env_t* raw_env{};
        REQUIRE(openxml_env_create(&opts, &raw_env) == OPENXML_OK);
        openxml::fluent::Environment small(raw_env, openxml_env_destroy);
        openxml_doc_t* raw_doc{};
        REQUIRE(openxml_doc_open_zip(raw_env, input.data(), input.size(), nullptr, &raw_doc) == OPENXML_OK);
        openxml::fluent::Document source(raw_doc, openxml_doc_release);
        openxml_blob_lease_t* lease{};
        REQUIRE(openxml_doc_save_zip(raw_doc, &lease, nullptr) == OPENXML_ERR_BUDGET_EXCEEDED && !lease);
        openxml_view_t* raw_view{};
        REQUIRE(openxml_view_acquire(raw_doc, &raw_view) == OPENXML_OK);
        openxml::fluent::View pinned(raw_view, openxml_view_release);
        const auto path = std::filesystem::temp_directory_path() / "ox_copy_path_budget.zip";
        const auto utf8 = path.u8string();
        openxml_cmd_package_copy_package_t request{};
        request.hdr.struct_size = sizeof(request);
        request.present_bits[0] = 3;
        request.path = str({reinterpret_cast<const char*>(utf8.data()), utf8.size()});
        request.overwrite = OPENXML_TRIBOOL_YES;
        openxml_result_t* result{};
        REQUIRE(openxml_package_metadata_copy_package(raw_view, &request, &result, nullptr) == OPENXML_OK);
        openxml_result_release(result);
        std::ifstream in(path, std::ios::binary);
        const std::string disk((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        std::error_code ec;
        std::filesystem::remove(path, ec);
        REQUIRE(disk.size() == input.size());
        REQUIRE(openxml_package_validate(raw_env, disk.data(), disk.size()) == OPENXML_OK);
    }

    // copy_package must not create or overwrite target file when result handle budget is exhausted.
    {
        openxml_env_options_t tight_opts{};
        tight_opts.hdr.struct_size = sizeof(tight_opts);
        tight_opts.present_bits[0] = (UINT64_C(1) << 6); // blob_leases
        tight_opts.blob_leases = 16u;
        openxml_env_t* tight_env_raw{};
        REQUIRE(openxml_env_create(&tight_opts, &tight_env_raw) == OPENXML_OK);
        openxml::fluent::Environment tight_env(tight_env_raw, openxml_env_destroy);

        const std::string zip = sample_docx_zip(initial_doc);
        openxml_doc_t* tdoc_raw{};
        REQUIRE(openxml_doc_open_zip(tight_env.get(), zip.data(), zip.size(), nullptr, &tdoc_raw) == OPENXML_OK);
        openxml::fluent::Document tdoc(tdoc_raw, openxml_doc_release);
        openxml_view_t* tview_raw{};
        REQUIRE(openxml_view_acquire(tdoc.get(), &tview_raw) == OPENXML_OK);
        openxml::fluent::View tview(tview_raw, openxml_view_release);

        const auto tmp_dir = std::filesystem::temp_directory_path();
        const auto fresh_path = tmp_dir / "ox_copy_budget_fresh.docx";
        const auto exist_path = tmp_dir / "ox_copy_budget_exist.docx";
        std::error_code ec;
        std::filesystem::remove(fresh_path, ec);
        const std::string sentinel = "SENTINEL_BYTES_UNTOUCHED";
        {
            std::ofstream ofs(exist_path, std::ios::binary | std::ios::trunc);
            ofs.write(sentinel.data(), static_cast<std::streamsize>(sentinel.size()));
        }
        auto to_u8 = [](const std::filesystem::path& p) {
            auto u = p.u8string();
            return std::string(reinterpret_cast<const char*>(u.data()), u.size());
        };
        const std::string fresh_u8 = to_u8(fresh_path);
        const std::string exist_u8 = to_u8(exist_path);

        openxml_cmd_package_copy_package_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.present_bits[0] = (1u << 0);
        creq.path = str(fresh_u8);
        openxml_result_t* cres{};
        REQUIRE(openxml_package_metadata_copy_package(tview.get(), &creq, &cres, nullptr) == OPENXML_ERR_BUDGET_EXCEEDED);
        REQUIRE(!cres && !std::filesystem::exists(fresh_path));

        creq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
        creq.path = str(exist_u8);
        creq.overwrite = OPENXML_TRIBOOL_YES;
        creq.output_memory = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_metadata_copy_package(tview.get(), &creq, &cres, nullptr) == OPENXML_ERR_BUDGET_EXCEEDED);
        REQUIRE(!cres);
        {
            std::ifstream ifs(exist_path, std::ios::binary);
            std::string after((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            REQUIRE(after == sentinel);
        }

        // Retry on normal budget succeeds and writes expected file.
        openxml_doc_t* okdoc_raw{};
        REQUIRE(openxml_doc_open_zip(env->get(), zip.data(), zip.size(), nullptr, &okdoc_raw) == OPENXML_OK);
        openxml::fluent::Document okdoc(okdoc_raw, openxml_doc_release);
        openxml_view_t* okview_raw{};
        REQUIRE(openxml_view_acquire(okdoc.get(), &okview_raw) == OPENXML_OK);
        openxml::fluent::View okview(okview_raw, openxml_view_release);
        creq.present_bits[0] = (1u << 0) | (1u << 1);
        creq.path = str(exist_u8);
        creq.overwrite = OPENXML_TRIBOOL_YES;
        REQUIRE(openxml_package_metadata_copy_package(okview.get(), &creq, &cres, nullptr) == OPENXML_OK && cres);
        openxml_result_release(cres);
        std::filesystem::remove(fresh_path, ec);
        std::filesystem::remove(exist_path, ec);
    }
#endif

    return 0;
}
