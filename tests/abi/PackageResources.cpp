/**
 * @file PackageResources.cpp
 * @brief Regression tests for binary media resource registration and content-addressed deduplication.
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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "package_resources:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

openxml_slice_t bytes_slice(const void* data, size_t len) {
    openxml_slice_t out{};
    out.ptr = data;
    out.len = static_cast<uint64_t>(len);
    out.elem_stride = 1;
    return out;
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

std::string minimal_docx() {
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
         R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>ok</w:t></w:r></w:p></w:body></w:document>)"},
    });
}

// 1x1 transparent PNG
const uint8_t kPngBytes[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
    0x89, 0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41,
    0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00,
    0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE,
    0x42, 0x60, 0x82
};

// Minimal JPEG header
const uint8_t kJpegBytes[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    0xFF, 0xD9
};

// Minimal GIF89a header
const uint8_t kGifBytes[] = {
    'G', 'I', 'F', '8', '9', 'a', 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x3B
};

// Minimal SVG
constexpr std::string_view kSvgText = R"(<?xml version="1.0"?><svg xmlns="http://www.w3.org/2000/svg" width="1" height="1"/>)";

openxml::fluent::Document open_zip_doc(const openxml::fluent::Environment& env, const std::string& bytes) {
    openxml_doc_t* raw = nullptr;
    if (openxml_doc_open_zip(env.get(), bytes.data(), bytes.size(), nullptr, &raw) != OPENXML_OK || !raw) {
        return {nullptr, openxml_doc_release};
    }
    return {raw, openxml_doc_release};
}

uint64_t doc_revision(openxml_doc_t* doc) {
    uint32_t state = 0;
    uint64_t rev = 0;
    openxml_doc_state(doc, &state, &rev);
    return rev;
}

std::string read_doc_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_blob_lease_t* lease = nullptr;
    const openxml_str_t key = str(uri);
    if (openxml_doc_part(doc, &key, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr = nullptr;
    uint64_t len = 0;
    std::string out;
    if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr && len) {
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
    }
    openxml_blob_release(lease);
    return out;
}

std::string save_zip_bytes(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease = nullptr;
    if (openxml_doc_save_zip(doc, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr = nullptr;
    uint64_t len = 0;
    std::string out;
    if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr && len) {
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
    }
    openxml_blob_release(lease);
    return out;
}

uint32_t count_parts(openxml_doc_t* doc, std::string_view prefix) {
    openxml_view_t* raw_view = nullptr;
    if (openxml_view_acquire(doc, &raw_view) != OPENXML_OK || !raw_view) return UINT32_MAX;
    openxml::fluent::View view(raw_view, openxml_view_release);
    openxml_cmd_package_list_parts_t req{};
    req.hdr.struct_size = sizeof(req);
    if (!prefix.empty()) {
        req.present_bits[0] = 1;
        req.prefix = str(prefix);
    }
    openxml_result_t* res = nullptr;
    openxml_error_t* err = nullptr;
    if (openxml_package_inspect_list_parts(view.get(), &req, &res, &err) != OPENXML_OK || !res) {
        if (err) openxml_error_release(err);
        return UINT32_MAX;
    }
    const openxml_result_view_t* v = openxml_result_as_value(res);
    uint32_t count = 0;
    if (v && v->nodes.ptr) {
        for (uint32_t i = 0; i < v->nodes.len; ++i) {
            const auto& n = *reinterpret_cast<const openxml_value_node_t*>(
                static_cast<const char*>(v->nodes.ptr) + size_t(i) * v->nodes.elem_stride);
            if (n.kind == OPENXML_VALUE_KIND_TEXT &&
                n.key_len == 3 &&
                std::memcmp(v->utf8_pool.ptr + n.key_offset, "uri", 3) == 0) {
                ++count;
            }
        }
    }
    openxml_result_release(res);
    return count;
}

int test_binary_slice_and_dedup() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    auto doc = open_zip_doc(*env, minimal_docx());
    REQUIRE(doc);

    // Add PNG via zero-Base64 binary slice.
    openxml_cmd_package_add_image_resource_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = (1u << 0) | (1u << 3); // data + name
    req.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
    req.name = str("logo");
    openxml_edit_receipt_t receipt{};
    openxml_error_t* err = nullptr;
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(!err);
    REQUIRE(receipt.changed == 1);
    REQUIRE(count_parts(doc.get(), "word/media/") == 1);

    // Verify Content_Types Default registration for png.
    const std::string ct_after_png = read_doc_part(doc.get(), "[Content_Types].xml");
    REQUIRE(ct_after_png.find(R"(Extension="png")") != std::string::npos);
    REQUIRE(ct_after_png.find(R"(ContentType="image/png")") != std::string::npos);

    // Re-adding the exact same bytes deduplicates with changed == 0 and no duplicate part.
    const uint64_t rev_before_dedup = doc_revision(doc.get());
    openxml_edit_receipt_t dedup{};
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &dedup, &err) == OPENXML_OK);
    REQUIRE(!err);
    REQUIRE(dedup.changed == 0);
    REQUIRE(count_parts(doc.get(), "word/media/") == 1);
    REQUIRE(doc_revision(doc.get()) == rev_before_dedup);

    // Add JPEG, GIF, and SVG via binary slice.
    req.present_bits[0] = (1u << 0);
    req.data = bytes_slice(kJpegBytes, sizeof(kJpegBytes));
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(receipt.changed == 1);

    req.data = bytes_slice(kGifBytes, sizeof(kGifBytes));
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(receipt.changed == 1);

    req.data = bytes_slice(kSvgText.data(), kSvgText.size());
    req.present_bits[0] = (1u << 0) | (1u << 2); // data + mime_type
    req.mime_type = str("image/svg+xml");
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(receipt.changed == 1);
    REQUIRE(count_parts(doc.get(), "word/media/") == 4);

    // Verify all Content_Types Default entries exist.
    const std::string ct_all = read_doc_part(doc.get(), "[Content_Types].xml");
    REQUIRE(ct_all.find(R"(Extension="jpeg")") != std::string::npos);
    REQUIRE(ct_all.find(R"(Extension="gif")") != std::string::npos);
    REQUIRE(ct_all.find(R"(Extension="svg")") != std::string::npos);

    // Save/reopen roundtrip preserves exact media bytes.
    const std::string saved = save_zip_bytes(doc.get());
    REQUIRE(!saved.empty());
    auto reopened = open_zip_doc(*env, saved);
    REQUIRE(reopened);
    REQUIRE(count_parts(reopened.get(), "word/media/") == 4);
    const std::string logo_bytes = read_doc_part(reopened.get(), "word/media/logo.png");
    REQUIRE(logo_bytes.size() == sizeof(kPngBytes));
    REQUIRE(std::memcmp(logo_bytes.data(), kPngBytes, sizeof(kPngBytes)) == 0);
    return 0;
}

int test_rejections_and_disk_path() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    auto doc = open_zip_doc(*env, minimal_docx());
    REQUIRE(doc);
    const uint64_t base_rev = doc_revision(doc.get());
    openxml_edit_receipt_t receipt{};

    // Path traversal / invalid custom name rejected.
    for (std::string_view bad_name : {"../evil.png", "sub/a.png", "sub\\a.png", "..", "a..b.png"}) {
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 3);
        req.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
        req.name = str(bad_name);
        openxml_error_t* err = nullptr;
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_ERR_INVALID_ARGUMENT);
        if (err) openxml_error_release(err);
        REQUIRE(doc_revision(doc.get()) == base_rev);
    }

    // Unsupported binary payload rejected.
    {
        const uint8_t bogus[] = {'N', 'O', 'P', 'E', 1, 2, 3, 4};
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0);
        req.data = bytes_slice(bogus, sizeof(bogus));
        openxml_error_t* err = nullptr;
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_ERR_INVALID_ARGUMENT);
        if (err) openxml_error_release(err);
        REQUIRE(doc_revision(doc.get()) == base_rev);
    }

    // MIME mismatch rejected.
    {
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2);
        req.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
        req.mime_type = str("image/jpeg");
        openxml_error_t* err = nullptr;
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_ERR_INVALID_ARGUMENT);
        if (err) openxml_error_release(err);
        REQUIRE(doc_revision(doc.get()) == base_rev);
    }

    // Custom extension mismatch rejected; matching alias (.jpg for image/jpeg) registers matching Default.
    {
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 0) | (1u << 2) | (1u << 3);
        req.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
        req.mime_type = str("image/png");
        req.name = str("plot.jpg");
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_revision(doc.get()) == base_rev);

        req.present_bits[0] = (1u << 0) | (1u << 3);
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, nullptr) == OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_revision(doc.get()) == base_rev);

        // Matching .jpg for JPEG bytes succeeds and registers Extension="jpg".
        auto jdoc = open_zip_doc(*env, minimal_docx());
        REQUIRE(jdoc);
        openxml_cmd_package_add_image_resource_t jreq{};
        jreq.hdr.struct_size = sizeof(jreq);
        jreq.present_bits[0] = (1u << 0) | (1u << 3);
        jreq.data = bytes_slice(kJpegBytes, sizeof(kJpegBytes));
        jreq.name = str("photo.jpg");
        REQUIRE(openxml_package_resources_add_image_resource(jdoc.get(), nullptr, &jreq, &receipt, nullptr) == OPENXML_OK);
        const std::string ct = read_doc_part(jdoc.get(), "[Content_Types].xml");
        REQUIRE(ct.find(R"(Extension="jpg" ContentType="image/jpeg")") != std::string::npos);

        // Extensionless name appends detected extension.
        openxml_cmd_package_add_image_resource_t nreq{};
        nreq.hdr.struct_size = sizeof(nreq);
        nreq.present_bits[0] = (1u << 0) | (1u << 3);
        nreq.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
        nreq.name = str("noext");
        REQUIRE(openxml_package_resources_add_image_resource(jdoc.get(), nullptr, &nreq, &receipt, nullptr) == OPENXML_OK);
        REQUIRE(!read_doc_part(jdoc.get(), "word/media/noext.png").empty());
    }

#if !defined(__wasm__)
    // Missing disk file rejected.
    {
        const auto missing = std::filesystem::temp_directory_path() / "ox_missing_image_test_999.png";
        const auto u8 = missing.u8string();
        const std::string missing_u8(reinterpret_cast<const char*>(u8.data()), u8.size());
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 1);
        req.path = str(missing_u8);
        openxml_error_t* err = nullptr;
        REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_ERR_INVALID_ARGUMENT);
        if (err) openxml_error_release(err);
        REQUIRE(doc_revision(doc.get()) == base_rev);
    }

    // Valid disk file import succeeds.
    {
        const auto tmp = std::filesystem::temp_directory_path() / "ox_add_image_disk_test.png";
        {
            std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
            ofs.write(reinterpret_cast<const char*>(kPngBytes), sizeof(kPngBytes));
        }
        const auto u8 = tmp.u8string();
        const std::string tmp_u8(reinterpret_cast<const char*>(u8.data()), u8.size());
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 1) | (1u << 3);
        req.path = str(tmp_u8);
        req.name = str("from_disk.png");
        openxml_error_t* err = nullptr;
        const int rc = openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err);
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        REQUIRE(rc == OPENXML_OK && !err && receipt.changed == 1);
        REQUIRE(count_parts(doc.get(), "word/media/") == 1);
    }

    // FlightRecorder pins immutable image bytes on path-based registration so replay
    // reproduces original image even after source file is replaced or deleted.
    {
        auto rec_env = openxml::fluent::environment();
        REQUIRE(rec_env);
        REQUIRE(openxml_env_record(rec_env->get(), 1) == OPENXML_OK);
        auto rdoc = open_zip_doc(*rec_env, minimal_docx());
        REQUIRE(rdoc);
        const auto tmp = std::filesystem::temp_directory_path() / "ox_replay_image_src.png";
        {
            std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
            ofs.write(reinterpret_cast<const char*>(kPngBytes), sizeof(kPngBytes));
        }
        const auto u8 = tmp.u8string();
        const std::string tmp_u8(reinterpret_cast<const char*>(u8.data()), u8.size());
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 1) | (1u << 3);
        req.path = str(tmp_u8);
        req.name = str("recorded.png");
        openxml_edit_receipt_t rcp{};
        REQUIRE(openxml_package_resources_add_image_resource(rdoc.get(), nullptr, &req, &rcp, nullptr) == OPENXML_OK);
        const uint64_t expected_rev = doc_revision(rdoc.get());

        // Overwrite with a different valid PNG (kPngBytes2 if available or modified valid chunk/color) and replay.
        {
            std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
            ofs.write(reinterpret_cast<const char*>(kJpegBytes), sizeof(kJpegBytes));
        }
        openxml_doc_t* rep1{};
        REQUIRE(openxml_doc_replay(rdoc.get(), &rep1) == OPENXML_OK && rep1);
        const std::string img1 = read_doc_part(rep1, "word/media/recorded.png");
        REQUIRE(img1.size() == sizeof(kPngBytes) && std::memcmp(img1.data(), kPngBytes, sizeof(kPngBytes)) == 0);
        REQUIRE(doc_revision(rep1) == expected_rev);
        openxml_doc_release(rep1);

        // Delete the source file entirely and replay again.
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        openxml_doc_t* rep2{};
        REQUIRE(openxml_doc_replay(rdoc.get(), &rep2) == OPENXML_OK && rep2);
        const std::string img2 = read_doc_part(rep2, "word/media/recorded.png");
        REQUIRE(img2.size() == sizeof(kPngBytes) && std::memcmp(img2.data(), kPngBytes, sizeof(kPngBytes)) == 0);
        REQUIRE(doc_revision(rep2) == expected_rev);
        openxml_doc_release(rep2);
    }
#endif
    return 0;
}

int test_savepoint_and_cancel() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    auto doc = open_zip_doc(*env, minimal_docx());
    REQUIRE(doc);
    const uint64_t base_rev = doc_revision(doc.get());
    const std::string ct_before = read_doc_part(doc.get(), "[Content_Types].xml");

    // Transaction savepoint rollback leaves no orphan media part or Content_Types Default.
    openxml_tx_t* tx = nullptr;
    REQUIRE(openxml_tx_begin(doc.get(), nullptr, &tx) == OPENXML_OK && tx);
    uint64_t sp = 0;
    REQUIRE(openxml_tx_savepoint(tx, &sp) == OPENXML_OK);

    openxml_cmd_package_add_image_resource_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = (1u << 0) | (1u << 3);
    req.data = bytes_slice(kPngBytes, sizeof(kPngBytes));
    req.name = str("rolled_back");
    openxml_edit_receipt_t receipt{};
    openxml_error_t* err = nullptr;
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), tx, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(receipt.changed == 1);
    REQUIRE(openxml_tx_rollback_to(tx, sp) == OPENXML_OK);
    REQUIRE(openxml_tx_rollback(tx) == OPENXML_OK);
    openxml_tx_release(tx);
    REQUIRE(count_parts(doc.get(), "word/media/") == 0);
    REQUIRE(read_doc_part(doc.get(), "[Content_Types].xml") == ct_before);
    REQUIRE(doc_revision(doc.get()) == base_rev);

    // Cancellation fence leaves revision unchanged and allows clean retry.
    openxml_cancel_t* cancel = nullptr;
    REQUIRE(openxml_cancel_create(env->get(), &cancel) == OPENXML_OK && cancel);
    REQUIRE(openxml_cancel_request(cancel) == OPENXML_OK);
    REQUIRE(openxml_cmd_exec_cancelable(doc.get(), nullptr, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE,
                                        &req, &receipt, &err, cancel) == OPENXML_ERR_CANCELLED);
    if (err) {
        openxml_error_release(err);
        err = nullptr;
    }
    openxml_cancel_release(cancel);
    REQUIRE(doc_revision(doc.get()) == base_rev);
    REQUIRE(count_parts(doc.get(), "word/media/") == 0);

    // Clean retry succeeds.
    REQUIRE(openxml_package_resources_add_image_resource(doc.get(), nullptr, &req, &receipt, &err) == OPENXML_OK);
    REQUIRE(!err && receipt.changed == 1);
    REQUIRE(count_parts(doc.get(), "word/media/") == 1);
    return 0;
}

#ifdef TEST_PROTOCOL
int test_protocol_parity() {
    using namespace openxml::protocol;
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    auto doc = open_zip_doc(*env, minimal_docx());
    REQUIRE(doc);

    // Build JSON request with PNG base64 and verify JSON / CBOR / MsgPack parity & dedup.
    const std::string png_b64 =
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAACklEQVR4nGMAAQAABQABDQottAAAAABJRU5ErkJggg==";
    const std::string json_req = std::string(R"({"data_base64":")") + png_b64 + R"(","name":"proto_img"})";

    for (Encoding fmt : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
        auto wire = transcode(Encoding::Json, fmt, json_req);
        REQUIRE(wire);
        std::string response;
        REQUIRE(execute_encoded(doc.get(), nullptr, "package.add_image_resource", fmt, *wire, response) == OPENXML_OK);
        auto decoded = transcode(fmt, Encoding::Json, response);
        REQUIRE(decoded);
        auto parsed = ParseJson(*decoded);
        REQUIRE(parsed);
        const JsonValue* res = parsed->Find("result");
        REQUIRE(res);
        // First call (JSON) adds the image; subsequent CBOR/MsgPack calls deduplicate it.
        const int64_t expected_changed = (fmt == Encoding::Json) ? 1 : 0;
        REQUIRE(res->Find("changed") && res->Find("changed")->AsInt() == expected_changed);
    }
    REQUIRE(count_parts(doc.get(), "word/media/") == 1);
    return 0;
}
#endif

} // namespace

int test_package_resources() {
    REQUIRE(!test_binary_slice_and_dedup());
    REQUIRE(!test_rejections_and_disk_path());
    REQUIRE(!test_savepoint_and_cancel());
#ifdef TEST_PROTOCOL
    REQUIRE(!test_protocol_parity());
#endif
    return 0;
}
