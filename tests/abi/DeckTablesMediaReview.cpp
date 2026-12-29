/**
 * @file DeckTablesMediaReview.cpp
 * @brief Regression tests for presentation tables, images (SVG blip, crop, BlobLease), OLE objects,
 *        charts, speaker notes, transitions, animations, threaded comments, and L3 protocol parity.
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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_tmr:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_tmr:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint32_t crc32_ieee(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

struct ZipEntry { std::string name; std::string data; };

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
    for (size_t i = 0; i < entries.size(); ++i) {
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

std::string sample_png_bytes() {
    static constexpr uint8_t kPng[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
        0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00,
        0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE,
        0x42, 0x60, 0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
}

std::string sample_png_bytes_alt() {
    // 2x1 PNG with distinct bytes so replace_image produces a second media part.
    static constexpr uint8_t kPng2[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x7D, 0xD4, 0xF5,
        0xB6, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0x00,
        0x00, 0x03, 0x03, 0x01, 0x01, 0xC5, 0x9F, 0x91, 0x16, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
        0x44, 0xAE, 0x42, 0x60, 0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng2), sizeof(kPng2));
}

std::string sample_svg_bytes() {
    return R"(<?xml version="1.0" encoding="UTF-8"?><svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="red"/></svg>)";
}

std::string make_test_pptx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>
  <Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>
  <Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>
  <Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>
  <Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>
  <Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>
</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>
</Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>
  <p:sldIdLst><p:sldId id="256" r:id="rId2"/><p:sldId id="257" r:id="rId3"/></p:sldIdLst>
  <p:sldSz cx="12192000" cy="6858000"/>
  <p:notesSz cx="6858000" cy="9144000"/>
</p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>
  <Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>
  <Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>
</Relationships>)"},
        {"ppt/theme/theme1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office">
  <a:themeElements>
    <a:clrScheme name="Office">
      <a:dk1><a:srgbClr val="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>
      <a:dk2><a:srgbClr val="44546A"/></a:dk2><a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>
      <a:accent1><a:srgbClr val="4472C4"/></a:accent1><a:accent2><a:srgbClr val="ED7D31"/></a:accent2>
      <a:accent3><a:srgbClr val="A5A5A5"/></a:accent3><a:accent4><a:srgbClr val="FFC000"/></a:accent4>
      <a:accent5><a:srgbClr val="5B9BD5"/></a:accent5><a:accent6><a:srgbClr val="70AD47"/></a:accent6>
      <a:hlink><a:srgbClr val="0563C1"/></a:hlink><a:folHlink><a:srgbClr val="954F72"/></a:folHlink>
    </a:clrScheme>
    <a:fontScheme name="Office">
      <a:majorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont>
      <a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont>
    </a:fontScheme>
    <a:fmtScheme name="Office">
      <a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>
      <a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>
      <a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>
      <a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>
    </a:fmtScheme>
  </a:themeElements>
</a:theme>)"},
        {"ppt/slideMasters/slideMaster1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
  <p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>
  <p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst>
</p:sldMaster>)"},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>
</Relationships>)"},
        {"ppt/slideLayouts/slideLayout1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">
  <p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>
</Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="457200"/><a:ext cx="9144000" cy="600000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Heading</a:t></a:r></a:p></p:txBody></p:sp>
  </p:spTree></p:cSld>
  <p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>
</p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>
</Relationships>)"},
        {"ppt/slides/slide2.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Static"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1000000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Keep Byte Exact</a:t></a:r></a:p></p:txBody></p:sp>
  </p:spTree></p:cSld>
  <p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>
</p:sld>)"},
        {"ppt/slides/_rels/slide2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>
</Relationships>)"},
    });
}

std::string read_doc_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_blob_lease_t* lease = nullptr;
    openxml_str_t u = str(uri);
    if (openxml_doc_part(doc, &u, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* p = nullptr;
    uint64_t n = 0;
    openxml_blob_data(lease, &p, &n);
    std::string out(reinterpret_cast<const char*>(p), size_t(n));
    openxml_blob_release(lease);
    return out;
}

std::string save_doc_zip(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease = nullptr;
    if (openxml_doc_save_zip(doc, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* p = nullptr;
    uint64_t n = 0;
    openxml_blob_data(lease, &p, &n);
    std::string out(reinterpret_cast<const char*>(p), size_t(n));
    openxml_blob_release(lease);
    return out;
}

int validate_zero(openxml_doc_t* doc) {
    openxml_validation_report_t rep{};
    openxml_validation_issue_t issues[16]{};
    REQUIRE_RC(openxml_doc_validate(doc, nullptr, &rep, issues, 16, nullptr), OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    return 0;
}

uint32_t find_shape_id_by_name(const std::string& xml, std::string_view name) {
    std::string needle = "name=\"" + std::string(name) + "\"";
    auto np = xml.find(needle);
    if (np == std::string::npos) return 0;
    auto ip = xml.rfind("id=\"", np);
    if (ip == std::string::npos) return 0;
    return static_cast<uint32_t>(std::stoul(xml.substr(ip + 4)));
}

#ifdef TEST_PROTOCOL
int exec_json(openxml_doc_t* doc, std::string_view op, std::string_view payload,
              int32_t expected_rc = OPENXML_OK) {
    using namespace openxml::protocol;
    openxml_edit_receipt_t rc{};
    openxml_error_t* err = nullptr;
    int32_t code = execute(doc, nullptr, op, Encoding::Json, payload, &rc, &err);
    if (err) {
        if (code != expected_rc) {
            openxml_error_detail_t d{};
            if (openxml_error_detail(err, &d) == OPENXML_OK)
                std::fprintf(stderr, "  err detail: code=%d path=%.*s\n", d.code, int(d.path.byte_len), d.path.ptr ? d.path.ptr : "");
        }
        openxml_error_release(err);
    }
    if (expected_rc != OPENXML_OK) {
        REQUIRE(code == expected_rc);
        return 0;
    }
    REQUIRE_RC(code, OPENXML_OK);
    return 0;
}

int check_read_parity(openxml_doc_t* doc, std::string_view op, std::string_view payload, std::string* out_json = nullptr) {
    using namespace openxml::protocol;
    openxml_view_t* view = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
    std::string r_j, r_c, r_m;
    auto cbor_req = transcode(Encoding::Json, Encoding::Cbor, payload);
    auto msgp_req = transcode(Encoding::Json, Encoding::MsgPack, payload);
    REQUIRE(cbor_req && msgp_req);
    REQUIRE_RC(execute_encoded(nullptr, view, op, Encoding::Json, payload, r_j), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, op, Encoding::Cbor, *cbor_req, r_c), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, op, Encoding::MsgPack, *msgp_req, r_m), OPENXML_OK);
    auto c_as_j = transcode(Encoding::Cbor, Encoding::Json, r_c);
    auto m_as_j = transcode(Encoding::MsgPack, Encoding::Json, r_m);
    REQUIRE(c_as_j && m_as_j);
    REQUIRE(r_j == *c_as_j);
    REQUIRE(r_j == *m_as_j);
    if (out_json) *out_json = r_j;
    openxml_view_release(view);
    return 0;
}
#endif

} // namespace

int test_deck_tables_media_review() {
    const std::string pptx = make_test_pptx();
    const std::string png1 = sample_png_bytes();
    const std::string png2 = sample_png_bytes_alt();
    const std::string svg1 = sample_svg_bytes();

    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);
    const std::string slide2_before = read_doc_part(doc, "ppt/slides/slide2.xml");

    // Register media resources (content-addressed in PackageResources).
    auto add_res = [&](const std::string& bytes) -> int {
        openxml_cmd_package_add_image_resource_t req{};
        req.hdr.struct_size = sizeof(req);
        req.data.ptr = bytes.data();
        req.data.len = static_cast<uint32_t>(bytes.size());
        req.data.elem_stride = 1u;
        req.present_bits[0] = 1u;
        openxml_edit_receipt_t rcpt{};
        return openxml_cmd_exec(doc, nullptr, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &req, &rcpt, nullptr);
    };
    REQUIRE_RC(add_res(png1), OPENXML_OK);
    REQUIRE_RC(add_res(png2), OPENXML_OK);
    REQUIRE_RC(add_res(svg1), OPENXML_OK);

#ifdef TEST_PROTOCOL
    // 1. Table lifecycle: add, atomic invalid color reject, update, merge, vertical merge reject/adjust, col insert/delete, inspect parity.
    REQUIRE(!exec_json(doc, "deck.add_table",
        R"({"slide":0,"bounds":{"left_emu":500000,"top_emu":1200000,"width_emu":4500000,"height_emu":1200000},"data":[["H1","H2"],["A1","A2"],["B1","B2"]],"header_row":true})"));
    const std::string tbl_s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
    const uint32_t tbl_id = find_shape_id_by_name(tbl_s1, "Table 3");
    REQUIRE(tbl_id > 0);
    const std::string tbl_id_s = std::to_string(tbl_id);

    // Malformed color must reject atomically without mutating slide XML.
    REQUIRE(!exec_json(doc, "deck.update_table_cells",
        R"({"shape":")" + tbl_id_s + R"(","cell_styles":[{"row":0,"col":0,"fill":"#GGGGGG"}]})",
        OPENXML_ERR_INVALID_ARGUMENT));
    REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml") == tbl_s1);

    REQUIRE(!exec_json(doc, "deck.update_table_cells",
        R"({"shape":")" + tbl_id_s + R"(","start_row":1,"start_col":0,"data":[["X1","X2"]],"col_widths":[2000000,2500000],"cell_styles":[{"row":0,"col":0,"fill":"#DDEEFF","bold":true}]})"));
    REQUIRE(!exec_json(doc, "deck.merge_table_cells",
        R"({"shape":")" + tbl_id_s + R"(","start_row":1,"start_col":0,"end_row":2,"end_col":0})"));
    // Overlapping merge must fail with conflict.
    REQUIRE(!exec_json(doc, "deck.merge_table_cells",
        R"({"shape":")" + tbl_id_s + R"(","start_row":1,"start_col":0,"end_row":1,"end_col":1})",
        OPENXML_ERR_TX_CONFLICT));
    // Inserting a row inside vertical merge rejects under default "reject" policy, succeeds under "adjust".
    REQUIRE(!exec_json(doc, "deck.insert_table_rows",
        R"({"shape":")" + tbl_id_s + R"(","row":2,"rows":[["M1","M2"]],"merge_policy":"reject"})",
        OPENXML_ERR_TX_CONFLICT));
    REQUIRE(!exec_json(doc, "deck.insert_table_rows",
        R"({"shape":")" + tbl_id_s + R"(","row":2,"rows":[["M1","M2"]],"merge_policy":"adjust","copy_style_from_row":1})"));
    REQUIRE(!exec_json(doc, "deck.delete_table_rows",
        R"({"shape":")" + tbl_id_s + R"(","row":2,"count":1,"merge_policy":"adjust"})"));
    REQUIRE(!exec_json(doc, "deck.insert_table_columns",
        R"({"shape":")" + tbl_id_s + R"(","column":1,"count":1,"width_emu":1500000,"values":["H_Mid","X_Mid","B_Mid"]})"));
    REQUIRE(!exec_json(doc, "deck.delete_table_columns",
        R"({"shape":")" + tbl_id_s + R"(","column":1,"count":1})"));
    // Deleting last remaining column is rejected.
    REQUIRE(!exec_json(doc, "deck.delete_table_columns",
        R"({"shape":")" + tbl_id_s + R"(","column":0,"count":2})",
        OPENXML_ERR_TX_CONFLICT));
    {
        std::string tj;
        REQUIRE(!check_read_parity(doc, "deck.inspect_table",
            R"({"slide":0,"shape":")" + tbl_id_s + R"("})", &tj));
        REQUIRE(tj.find("X1") != std::string::npos);
        REQUIRE(tj.find("DDEEFF") != std::string::npos);
    }

    // 2. Images: add with SVG blip + PNG fallback, crop, replace (cover), extract parity, BlobLease zero-copy read.
    REQUIRE(!exec_json(doc, "deck.add_image",
        R"({"slide":0,"source":"ppt/media/image1.png","fallback_source":"ppt/media/image1.png","svg_source":"ppt/media/image1.svg","bounds":{"left_emu":5200000,"top_emu":1200000,"width_emu":1800000,"height_emu":1800000},"name":"HeroPic","alt_text":"Hero"})"));
    const uint32_t pic_id = find_shape_id_by_name(read_doc_part(doc, "ppt/slides/slide1.xml"), "HeroPic");
    REQUIRE(pic_id > 0);
    const std::string pic_id_s = std::to_string(pic_id);
    REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml").find("asvg:svgBlip") != std::string::npos);

    // Replace on non-picture shape fails cleanly.
    REQUIRE(!exec_json(doc, "deck.replace_image",
        R"({"shape":")" + tbl_id_s + R"(","source":"ppt/media/image2.png"})",
        OPENXML_ERR_INVALID_ARGUMENT));
    REQUIRE(!exec_json(doc, "deck.replace_image",
        R"({"shape":")" + pic_id_s + R"(","source":"ppt/media/image2.png","fit":"cover"})"));
    // Invalid crop sum >= 100000 fails cleanly.
    REQUIRE(!exec_json(doc, "deck.set_image_crop",
        R"({"shape":")" + pic_id_s + R"(","left_pct":60000,"right_pct":40000})",
        OPENXML_ERR_INVALID_ARGUMENT));
    REQUIRE(!exec_json(doc, "deck.set_image_crop",
        R"({"shape":")" + pic_id_s + R"(","left_pct":10000,"top_pct":5000,"right_pct":10000,"bottom_pct":5000})"));
    {
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        auto bp = s1.find("<a:blip ");
        auto sp = s1.find("<a:srcRect ");
        auto st = s1.find("<a:stretch>");
        REQUIRE(bp != std::string::npos && sp != std::string::npos && st != std::string::npos);
        REQUIRE(bp < sp && sp < st);
    }
    // Extract images JSON/CBOR/MsgPack parity + zero-copy BlobLease via openxml_view_part.
    {
        std::string ej;
        REQUIRE(!check_read_parity(doc, "deck.extract_images", R"({"action":"list"})", &ej));
        REQUIRE(ej.find("image2.png") != std::string::npos);
        REQUIRE(!check_read_parity(doc, "deck.extract_images", R"({"action":"extract","image_id":"image2.png"})", &ej));
        REQUIRE(ej.find("base64") != std::string::npos);

        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_str_t uri = str("ppt/media/image2.png");
        openxml_blob_lease_t* lease = nullptr;
        REQUIRE_RC(openxml_view_part(view, &uri, &lease, nullptr), OPENXML_OK);
        const void* ptr = nullptr; uint64_t sz = 0;
        REQUIRE_RC(openxml_blob_data(lease, &ptr, &sz), OPENXML_OK);
        REQUIRE(sz == png2.size() && std::memcmp(ptr, png2.data(), png2.size()) == 0);
        openxml_blob_release(lease);
        openxml_view_release(view);
    }

    // 3. OLE object embedding (inline binary payload).
    REQUIRE(!exec_json(doc, "deck.add_ole_object",
        R"({"slide":0,"data_base64":"AQIDBA==","extension":"bin","name":"EmbeddedPayload","prog_id":"Package","show_as_icon":true})"));

    // 4. Native DrawingML chart: add, update data, inspect parity.
    REQUIRE(!exec_json(doc, "deck.add_chart",
        R"({"slide":0,"bounds":{"left_emu":5200000,"top_emu":3300000,"width_emu":4800000,"height_emu":2800000},"chart_type":"column","title":"Q4 Sales","legend":"bottom","data_labels":{"show_value":true},"value_axis":{"number_format":"$#,##0"},"categories":["Q1","Q2"],"series":[{"name":"Rev","values":[10,20]}]})"));
    const std::string ch_s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
    REQUIRE(ch_s1.find("xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"") != std::string::npos);
    // Find chart shape id by searching for "Chart " name.
    uint32_t chart_id = 0;
    {
        auto cp = ch_s1.find("name=\"Chart ");
        REQUIRE(cp != std::string::npos);
        auto ip = ch_s1.rfind("id=\"", cp);
        chart_id = static_cast<uint32_t>(std::stoul(ch_s1.substr(ip + 4)));
    }
    const std::string chart_id_s = std::to_string(chart_id);
    REQUIRE(!exec_json(doc, "deck.update_chart_data",
        R"({"shape":")" + chart_id_s + R"(","title":"Updated Sales","categories":["Q1","Q2","Q3"],"series":[{"name":"Rev","values":[15,25,40]}]})"));
    {
        std::string cj;
        REQUIRE(!check_read_parity(doc, "deck.inspect_chart",
            R"({"slide":0,"shape":")" + chart_id_s + R"("})", &cj));
        REQUIRE(cj.find("Updated Sales") != std::string::npos);
        REQUIRE(cj.find("Q3") != std::string::npos);
    }

    // 5. Notes, transition, animation, and threaded comments.
    REQUIRE(!exec_json(doc, "deck.manage_slide_notes",
        R"({"slide":0,"action":"set","text":"Highlight growth drivers"})"));
    REQUIRE(!exec_json(doc, "deck.manage_slide_notes",
        R"({"slide":0,"action":"get"})"));
    REQUIRE(!exec_json(doc, "deck.set_transition",
        R"({"slide":0,"kind":"wipe","speed":"fast","direction":"left","duration_ms":1500})"));
    REQUIRE(!exec_json(doc, "deck.add_animation",
        R"({"slide":0,"shape":"2","category":"entrance","effect":"fade","trigger":"on_click","duration_ms":400})"));
    // Verify <p:transition> precedes <p:timing>.
    {
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        auto tp = s1.find("<p:transition ");
        auto mp = s1.find("<p:timing>");
        REQUIRE(tp != std::string::npos && mp != std::string::npos && tp < mp);
    }
    // Comments: add, reply (p15:threadingInfo), reject missing parent, list, delete.
    REQUIRE(!exec_json(doc, "deck.manage_comments",
        R"({"slide":0,"action":"add","text":"Check margin","author":"Alice","initials":"A","x":500,"y":600})"));
    REQUIRE(!exec_json(doc, "deck.manage_comments",
        R"({"slide":0,"action":"reply","parent_comment_id":"1:1","text":"Done","author":"Bob","initials":"B"})"));
    REQUIRE(!exec_json(doc, "deck.manage_comments",
        R"({"slide":0,"action":"reply","parent_comment_id":"9:9","text":"Orphan","author":"Bob"})",
        OPENXML_ERR_STALE_LOCATOR));
    REQUIRE(!exec_json(doc, "deck.manage_comments", R"({"slide":0,"action":"list"})"));
    REQUIRE(read_doc_part(doc, "ppt/comments/comment1.xml").find("threadingInfo") != std::string::npos);
#endif

    // Untouched slide2 must remain byte-exact.
    REQUIRE(read_doc_part(doc, "ppt/slides/slide2.xml") == slide2_before);

    // Validate, save ZIP, reopen, revalidate (0/0/0), and inspect slide!
    REQUIRE(!validate_zero(doc));
    const std::string saved = save_doc_zip(doc);
    REQUIRE(!saved.empty());
    openxml_doc_release(doc);

    openxml_doc_t* reopened = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &reopened), OPENXML_OK);
    REQUIRE(!validate_zero(reopened));
    REQUIRE(read_doc_part(reopened, "ppt/slides/slide2.xml") == slide2_before);
#ifdef TEST_PROTOCOL
    {
        std::string ij;
        REQUIRE(!check_read_parity(reopened, "deck.inspect_slide", R"({"slide":0})", &ij));
        REQUIRE(ij.find("Highlight growth drivers") != std::string::npos);
        REQUIRE(ij.find("Check margin") != std::string::npos);
        REQUIRE(ij.find("wipe") != std::string::npos);
        REQUIRE(ij.find("\"shape_id\":2") != std::string::npos);
    }
    // Delete reply comment cleanly on reopened doc.
    REQUIRE(!exec_json(reopened, "deck.manage_comments",
        R"({"slide":0,"action":"delete","comment_id":"2:1"})"));
    REQUIRE(!validate_zero(reopened));

    // Multi-row table overflow & zero-bounds regression: 10 rows x 4 cols in tight 2286000 EMU height + omitted height.
    {
        auto sum_attr_values = [](const std::string& xml, const std::string& tag_prefix, const std::string& attr) -> int64_t {
            int64_t total = 0;
            std::size_t pos = 0;
            const std::string needle = attr + "=\"";
            while ((pos = xml.find(tag_prefix, pos)) != std::string::npos) {
                const auto gt = xml.find('>', pos);
                if (gt == std::string::npos) break;
                const auto ap = xml.find(needle, pos);
                if (ap != std::string::npos && ap < gt) {
                    total += std::stoll(xml.substr(ap + needle.size()));
                }
                pos = gt + 1;
            }
            return total;
        };
        auto parse_ext_cy = [](const std::string& frame) -> int64_t {
            const auto ep = frame.find("<a:ext ");
            if (ep == std::string::npos) return -1;
            const auto cp = frame.find("cy=\"", ep);
            if (cp == std::string::npos) return -1;
            return std::stoll(frame.substr(cp + 4));
        };
        auto parse_first_int_attr = [](const std::string& s, const std::string& attr) -> int64_t {
            const auto ap = s.find(attr + "=\"");
            if (ap == std::string::npos) return -1;
            return std::stoll(s.substr(ap + attr.size() + 2));
        };

        REQUIRE(!exec_json(reopened, "deck.add_table",
            R"({"slide":1,"bounds":{"left_emu":0,"top_emu":0,"width_emu":10000000,"height_emu":2286000},"header_row":true,"data":[)"
            R"(["Col A","Col B","Col C","Col D"],)"
            R"(["R1","中文内容测试","Alpha",""],)"
            R"(["R2","Data 2","Beta","OK"],)"
            R"(["R3","Data 3","Gamma","OK"],)"
            R"(["R4","Data 4","Delta","OK"],)"
            R"(["R5","Data 5","Epsilon","OK"],)"
            R"(["R6","Data 6","Zeta","OK"],)"
            R"(["R7","Data 7","Eta","OK"],)"
            R"(["R8","Data 8","Theta","OK"],)"
            R"(["R9","Data 9","Iota","OK"]]})"));
        const std::string s2_tight = read_doc_part(reopened, "ppt/slides/slide2.xml");
        const auto gf_pos = s2_tight.find("<p:graphicFrame>");
        REQUIRE(gf_pos != std::string::npos);
        const auto gf_end = s2_tight.find("</p:graphicFrame>", gf_pos);
        REQUIRE(gf_end != std::string::npos);
        const std::string frame = s2_tight.substr(gf_pos, gf_end - gf_pos);
        REQUIRE(frame.find("<a:off x=\"0\" y=\"0\"/>") != std::string::npos);
        const int64_t cy = parse_ext_cy(frame);
        REQUIRE(cy == 2286000);
        REQUIRE(sum_attr_values(frame, "<a:tr ", "h") == 2286000);
        // Every cell must have compact marT/marB/marL/marR and explicit sz in [600, 1200] on both rPr and endParaRPr.
        std::size_t tc_pos = 0;
        std::size_t tc_count = 0;
        while ((tc_pos = frame.find("<a:tc", tc_pos)) != std::string::npos) {
            if (tc_pos + 5 < frame.size() && frame[tc_pos + 5] != '>' && frame[tc_pos + 5] != ' ') {
                tc_pos += 5;
                continue;
            }
            const auto tc_end = frame.find("</a:tc>", tc_pos);
            REQUIRE(tc_end != std::string::npos);
            const std::string tc = frame.substr(tc_pos, tc_end - tc_pos);
            const auto tcpr = tc.find("<a:tcPr ");
            REQUIRE(tcpr != std::string::npos);
            const std::string tcpr_s = tc.substr(tcpr);
            REQUIRE(parse_first_int_attr(tcpr_s, "marT") >= 0);
            REQUIRE(parse_first_int_attr(tcpr_s, "marT") <= 25400);
            REQUIRE(parse_first_int_attr(tcpr_s, "marB") <= 25400);
            REQUIRE(parse_first_int_attr(tcpr_s, "marL") >= 0);
            REQUIRE(parse_first_int_attr(tcpr_s, "marR") >= 0);
            const auto ep = tc.find("<a:endParaRPr ");
            REQUIRE(ep != std::string::npos);
            const int64_t ep_sz = parse_first_int_attr(tc.substr(ep), "sz");
            REQUIRE(ep_sz >= 600 && ep_sz <= 1200);
            const auto rp = tc.find("<a:rPr ");
            if (rp != std::string::npos) {
                const int64_t r_sz = parse_first_int_attr(tc.substr(rp), "sz");
                REQUIRE(r_sz >= 600 && r_sz <= 1200);
            }
            ++tc_count;
            tc_pos = tc_end + 7;
        }
        REQUIRE(tc_count == 40u);

        // Find tight table shape ID and confirm update_table_cells & insert_table_rows preserve marT and sz.
        auto nm_pos = frame.find("name=\"Table ");
        REQUIRE(nm_pos != std::string::npos);
        auto id_pos = frame.rfind("id=\"", nm_pos);
        REQUIRE(id_pos != std::string::npos);
        const std::string tight_id_s = std::to_string(std::stoul(frame.substr(id_pos + 4)));
        REQUIRE(!exec_json(reopened, "deck.update_table_cells",
            R"({"shape":")" + tight_id_s + R"(","start_row":1,"start_col":0,"data":[["R1u"]]})"));
        REQUIRE(!exec_json(reopened, "deck.insert_table_rows",
            R"({"slide":1,"shape":")" + tight_id_s + R"(","row":2,"rows":[["Ins","Inserted","Row","Here"]]})"));
        const std::string s2_after = read_doc_part(reopened, "ppt/slides/slide2.xml");
        auto ins_pos = s2_after.find("Inserted");
        REQUIRE(ins_pos != std::string::npos);
        const auto ins_tc_start = s2_after.rfind("<a:tc", ins_pos);
        const auto ins_tc_end = s2_after.find("</a:tc>", ins_pos);
        const std::string ins_tc = s2_after.substr(ins_tc_start, ins_tc_end - ins_tc_start);
        REQUIRE(parse_first_int_attr(ins_tc, "sz") >= 600);
        REQUIRE(parse_first_int_attr(ins_tc, "sz") <= 1200);
        REQUIRE(parse_first_int_attr(ins_tc, "marT") >= 0);

        // Omitted height_emu on 10-row table scales beyond 1828800 while staying inside slide height (6858000).
        REQUIRE(!exec_json(reopened, "deck.add_table",
            R"({"slide":1,"bounds":{"left_emu":457200,"top_emu":914400,"width_emu":10000000},"data":[)"
            R"(["H1","H2"],["1","A"],["2","B"],["3","C"],["4","D"],["5","E"],["6","F"],["7","G"],["8","H"],["9","I"]]})"));
        const std::string s2_auto = read_doc_part(reopened, "ppt/slides/slide2.xml");
        const auto gf2_pos = s2_auto.rfind("<p:graphicFrame>");
        REQUIRE(gf2_pos != std::string::npos && gf2_pos > gf_pos);
        const std::string frame2 = s2_auto.substr(gf2_pos, s2_auto.find("</p:graphicFrame>", gf2_pos) - gf2_pos);
        const int64_t cy2 = parse_ext_cy(frame2);
        REQUIRE(cy2 > 1828800);
        REQUIRE(914400 + cy2 <= 6858000);
        REQUIRE(sum_attr_values(frame2, "<a:tr ", "h") == cy2);
        REQUIRE(!validate_zero(reopened));
    }
#endif
    openxml_doc_release(reopened);
    openxml_env_destroy(env);
    return 0;
}
