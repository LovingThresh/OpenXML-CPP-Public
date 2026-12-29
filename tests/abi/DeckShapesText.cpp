/**
 * @file DeckShapesText.cpp
 * @brief Regression tests for presentation text editing, shape layout, grouping, connectors,
 *        alignment, hyperlinks, z-order, metadata, identity guards, and L3 protocol parity.
 */

#include <openxml/c/openxml_abi.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#else
#include <openxml/fluent/Core.hpp>
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_shapes_text:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_shapes_text:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

inline openxml_slice_t make_slice(const void* ptr, uint32_t len, uint32_t elem_stride) noexcept {
    openxml_slice_t s{};
    s.ptr = ptr;
    s.len = len;
    s.elem_stride = elem_stride;
    return s;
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

std::string full_theme_xml() {
    return R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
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
      <a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>
      <a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="12700"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="19050"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>
      <a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>
      <a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>
    </a:fmtScheme>
  </a:themeElements>
</a:theme>)";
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
        {"ppt/theme/theme1.xml", full_theme_xml()},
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
<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title">
  <p:cSld name="Title Slide"><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr><a:spLocks noGrp="1"/></p:cNvSpPr><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="914400"/><a:ext cx="10363200" cy="1371600"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p/></p:txBody></p:sp>
    <p:sp><p:nvSpPr><p:cNvPr id="3" name="Subtitle 2"/><p:cNvSpPr><a:spLocks noGrp="1"/></p:cNvSpPr><p:nvPr><p:ph type="subTitle" idx="1"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="2500000"/><a:ext cx="10363200" cy="914400"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p/></p:txBody></p:sp>
  </p:spTree></p:cSld>
  <p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>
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
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr><a:spLocks noGrp="1"/></p:cNvSpPr><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="457200"/><a:ext cx="9144000" cy="914400"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US" sz="2800" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill><a:latin typeface="Arial"/></a:rPr><a:t>Hello {{token}}</a:t></a:r></a:p></p:txBody></p:sp>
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
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Keep Untouched"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1000000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Untouched Slide Two</a:t></a:r></a:p></p:txBody></p:sp>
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

int validate_doc_zero_issues(openxml_doc_t* doc) {
    openxml_validation_report_t rep{};
    openxml_validation_issue_t issues[16]{};
    REQUIRE_RC(openxml_doc_validate(doc, nullptr, &rep, issues, 16, nullptr), OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    return 0;
}

#ifdef TEST_PROTOCOL
int exec_json(openxml_doc_t* doc, std::string_view op_name, std::string_view payload,
              int32_t expected_rc = OPENXML_OK) {
    using namespace openxml::protocol;
    openxml_edit_receipt_t rc{};
    openxml_error_t* err = nullptr;
    int32_t code = execute(doc, nullptr, op_name, Encoding::Json, payload, &rc, &err);
    if (err) openxml_error_release(err);
    if (expected_rc != OPENXML_OK) {
        REQUIRE(code == expected_rc);
        return 0;
    }
    REQUIRE_RC(code, OPENXML_OK);
    return 0;
}

int check_read_parity(openxml_doc_t* doc, std::string_view op_name, std::string_view payload) {
    using namespace openxml::protocol;
    openxml_view_t* view = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
    std::string r_j, r_c, r_m;
    auto cbor_req = transcode(Encoding::Json, Encoding::Cbor, payload);
    auto msgp_req = transcode(Encoding::Json, Encoding::MsgPack, payload);
    REQUIRE(cbor_req && msgp_req);
    REQUIRE_RC(execute_encoded(nullptr, view, op_name, Encoding::Json, payload, r_j), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, op_name, Encoding::Cbor, *cbor_req, r_c), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, op_name, Encoding::MsgPack, *msgp_req, r_m), OPENXML_OK);
    auto c_as_j = transcode(Encoding::Cbor, Encoding::Json, r_c);
    auto m_as_j = transcode(Encoding::MsgPack, Encoding::Json, r_m);
    REQUIRE(c_as_j && m_as_j);
    REQUIRE(r_j == *c_as_j);
    REQUIRE(r_j == *m_as_j);
    openxml_view_release(view);
    return 0;
}
#endif

} // namespace

int test_deck_shapes_text() {
    const std::string pptx = make_test_pptx();

    // 1. Core shape, text, group, connector, transform, replace, z-order, align, hyperlink, metadata regression.
    {
        openxml_env_t* env = nullptr;
        REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);
        const std::string slide2_before = read_doc_part(doc, "ppt/slides/slide2.xml");
        REQUIRE(!slide2_before.empty());

        // Set placeholder text (existing title) and materialize inherited layout subtitle.
        {
            openxml_cmd_deck_set_placeholder_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.placeholder_locator = str("title");
            req.text = str("Quarterly Review {{token}}");
            req.present_bits[0] = 1u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, &req, &rcpt, nullptr), OPENXML_OK);
        }
        {
            openxml_cmd_deck_set_placeholder_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.placeholder_locator = str("subTitle:1");
            req.text = str("Executive Summary");
            req.present_bits[0] = 1u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT, &req, &rcpt, nullptr), OPENXML_OK);
        }

        // Add two shapes + one external shape + one text box.
        uint32_t s_a = 0, s_b = 0, s_ext = 0, tb_id = 0;
        {
            openxml_bounds_t b{};
            b.hdr.struct_size = sizeof(b);
            b.present_bits[0] = 0xFu;
            b.left_emu = 1000000; b.top_emu = 3000000; b.width_emu = 1500000; b.height_emu = 800000;
            openxml_cmd_deck_add_shape_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.preset = str("roundRect");
            req.bounds = &b;
            req.name = str("NodeA");
            req.text = str("Alpha Item");
            req.bold = OPENXML_TRIBOOL_YES;
            req.size_pt100 = 1600;
            req.color_rgba8 = 0x112233FFu;
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 5) | (1u << 22) | (1u << 23) | (1u << 24);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &req, &rcpt, nullptr), OPENXML_OK);
            s_a = rcpt.changed;
            REQUIRE(s_a > 0);
        }
        {
            openxml_bounds_t b{};
            b.hdr.struct_size = sizeof(b);
            b.present_bits[0] = 0xFu;
            b.left_emu = 3000000; b.top_emu = 3000000; b.width_emu = 1500000; b.height_emu = 800000;
            openxml_cmd_deck_add_shape_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.preset = str("rect");
            req.bounds = &b;
            req.name = str("NodeB");
            req.text = str("Beta Item");
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 5);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &req, &rcpt, nullptr), OPENXML_OK);
            s_b = rcpt.changed;
            REQUIRE(s_b > s_a);
        }
        {
            openxml_bounds_t b{};
            b.hdr.struct_size = sizeof(b);
            b.present_bits[0] = 0xFu;
            b.left_emu = 7000000; b.top_emu = 3500000; b.width_emu = 1500000; b.height_emu = 800000;
            openxml_cmd_deck_add_shape_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.preset = str("ellipse");
            req.bounds = &b;
            req.name = str("External");
            req.text = str("Target");
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 5);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &req, &rcpt, nullptr), OPENXML_OK);
            s_ext = rcpt.changed;
        }
        {
            openxml_bounds_t b{};
            b.hdr.struct_size = sizeof(b);
            b.present_bits[0] = 0xFu;
            b.left_emu = 1000000; b.top_emu = 5000000; b.width_emu = 4000000; b.height_emu = 700000;
            openxml_cmd_deck_add_text_box_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.bounds = &b;
            req.name = str("SummaryBox");
            req.text = str("Line Alpha");
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, &req, &rcpt, nullptr), OPENXML_OK);
            tb_id = rcpt.changed;
            REQUIRE(tb_id > 0);
        }

        // Group NodeA & NodeB into a parent group.
        uint32_t grp_id = 0;
        {
            std::string sa_s = std::to_string(s_a);
            std::string sb_s = std::to_string(s_b);
            openxml_str_t arr[2] = {str(sa_s), str(sb_s)};
            openxml_cmd_deck_group_shapes_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shapes = make_slice(arr, 2, sizeof(openxml_str_t));
            req.name = str("CardGroup");
            req.present_bits[0] = 1u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES, &req, &rcpt, nullptr), OPENXML_OK);
            grp_id = rcpt.changed;
            REQUIRE(grp_id > 0);
        }

        // Add connector via L3 JSON between grouped NodeB and external shape (tests world-coord lookup).
        [[maybe_unused]] uint32_t cxn_id = 0;
#ifdef TEST_PROTOCOL
        {
            std::string resp;
            std::string args = R"({"slide":0,"preset":"straight","name":"Link","start":{"shape_id":)" + std::to_string(s_b) +
                R"(,"site":"right"},"end":{"shape_id":)" + std::to_string(s_ext) +
                R"(,"site":"left"},"line":{"color":"#336699","width_pt":2},"end_arrow":"triangle"})";
            REQUIRE(!exec_json(doc, "deck.add_connector", args, OPENXML_OK));
            const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            REQUIRE(s1.find("<a:stCxn id=\"" + std::to_string(s_b) + "\"") != std::string::npos);
            REQUIRE(s1.find("<a:endCxn id=\"" + std::to_string(s_ext) + "\"") != std::string::npos);
            REQUIRE(s1.find("tailEnd type=\"triangle\"") != std::string::npos);
            // Parse connector id from slide XML.
            auto np = s1.find("name=\"Link\"");
            REQUIRE(np != std::string::npos);
            auto ip = s1.rfind("id=\"", np);
            REQUIRE(ip != std::string::npos);
            cxn_id = static_cast<uint32_t>(std::stoul(s1.substr(ip + 4)));
            REQUIRE(cxn_id > 0);
        }
#else
        {
            openxml::fluent::NodePoolBuilder start_b;
            const auto sr = start_b.add_object();
            start_b.add_integer(sr, s_b, "shape_id");
            start_b.add_text(sr, "right", "site");
            const auto start_tree = start_b.view();
            openxml::fluent::NodePoolBuilder end_b;
            const auto er = end_b.add_object();
            end_b.add_integer(er, s_ext, "shape_id");
            end_b.add_text(er, "left", "site");
            const auto end_tree = end_b.view();
            openxml_cmd_deck_add_connector_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 0) | (1u << 1);
            req.slide_locator = str("0");
            req.preset = str("straight");
            req.name = str("Link");
            req.start = &start_tree;
            req.end = &end_tree;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR,
                                        &req, &rcpt, nullptr), OPENXML_OK);
        }
#endif

        // Transform the parent group downward & right; verify bound connector refreshes!
        {
            const std::string s1_before = read_doc_part(doc, "ppt/slides/slide1.xml");
            openxml_bounds_t gb{};
            gb.hdr.struct_size = sizeof(gb);
            gb.present_bits[0] = 0xFu;
            gb.left_emu = 1500000; gb.top_emu = 2600000; gb.width_emu = 3500000; gb.height_emu = 800000;
            openxml_cmd_deck_set_shape_geometry_t req{};
            req.hdr.struct_size = sizeof(req);
            std::string grp_s = std::to_string(grp_id);
            req.shape_locator = str(grp_s);
            req.bounds = &gb;
            req.present_bits[0] = 1u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, &req, &rcpt, nullptr), OPENXML_OK);
            const std::string s1_after = read_doc_part(doc, "ppt/slides/slide1.xml");
            REQUIRE(s1_after != s1_before);
            // NodeB right edge in world space moved to 1500000 + 3500000 = 5000000.
            REQUIRE(s1_after.find("<a:off x=\"5000000\"") != std::string::npos);
        }

        // Replace text with expected_count mismatch -> must fail with CONFLICT and zero mutation.
        {
            const std::string s1_before = read_doc_part(doc, "ppt/slides/slide1.xml");
            openxml_cmd_deck_replace_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.old = str("Alpha");
            req.replacement = str("Omega");
            req.slide_locator = str("0");
            req.expected_count = 99;
            req.present_bits[0] = (1u << 1) | (1u << 2);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_REPLACE_TEXT, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
            REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml") == s1_before);
        }

        // Replace text with newline split preserving run formatting (bold + color + size).
        {
            std::string sa_s = std::to_string(s_a);
            openxml_cmd_deck_replace_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.old = str("Alpha");
            req.replacement = str("Gamma\nDelta");
            req.shape_locator = str(sa_s);
            req.slide_locator = str("0");
            req.expected_count = 1;
            req.match_case = OPENXML_TRIBOOL_YES;
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_REPLACE_TEXT, &req, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed == 1u);
            const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            REQUIRE(s1.find("Gamma Item") != std::string::npos || (s1.find("Gamma") != std::string::npos && s1.find("Delta Item") != std::string::npos));
            REQUIRE(s1.find("sz=\"1600\"") != std::string::npos);
            REQUIRE(s1.find("b=\"1\"") != std::string::npos);
            REQUIRE(s1.find("112233") != std::string::npos);
        }

        // Z-order, metadata, hyperlink, fill, shadow, list_style, fill_template, bind_slide_data, align_shapes.
        {
            openxml_cmd_deck_set_shape_zorder_t req{};
            req.hdr.struct_size = sizeof(req);
            std::string ext_s = std::to_string(s_ext);
            req.shape_locator = str(ext_s);
            req.slide_locator = str("0");
            req.action = OPENXML_DECK_ACTION_SET_SHAPE_ZORDER_BRING_TO_FRONT;
            req.present_bits[0] = 3u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER, &req, &rcpt, nullptr), OPENXML_OK);
        }
        {
            openxml_cmd_deck_set_shape_metadata_t req{};
            req.hdr.struct_size = sizeof(req);
            std::string ext_s = std::to_string(s_ext);
            req.shape_locator = str(ext_s);
            req.slide_locator = str("0");
            req.alt_text = str("Target Circle");
            req.title = str("Circle Title");
            req.hidden = OPENXML_TRIBOOL_NO;
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, &req, &rcpt, nullptr), OPENXML_OK);
        }
        {
            openxml_cmd_deck_set_shape_hyperlink_t req{};
            req.hdr.struct_size = sizeof(req);
            std::string ext_s = std::to_string(s_ext);
            req.shape_locator = str(ext_s);
            req.slide_locator = str("0");
            req.kind = str("url");
            req.url = str("https://example.com");
            req.tooltip = str("Docs");
            req.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, &req, &rcpt, nullptr), OPENXML_OK);
            // Clear hyperlink and verify rel cleanup.
            req.kind = str("none");
            req.present_bits[0] = (1u << 0);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, &req, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_doc_part(doc, "ppt/slides/_rels/slide1.xml.rels").find("example.com") == std::string::npos);
        }
        // Align shapes & reject cross-parent align!
        {
            std::string a_s = std::to_string(s_a);
            std::string ext_s = std::to_string(s_ext);
            openxml_str_t cross[2] = {str(a_s), str(ext_s)};
            openxml_cmd_deck_align_shapes_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shapes = make_slice(cross, 2, sizeof(openxml_str_t));
            req.kind = str("left");
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        }
        // Align same-parent shapes left on slide 0.
        {
            std::string tb_s = std::to_string(tb_id);
            std::string ext_s = std::to_string(s_ext);
            openxml_str_t same[2] = {str(tb_s), str(ext_s)};
            openxml_cmd_deck_align_shapes_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shapes = make_slice(same, 2, sizeof(openxml_str_t));
            req.kind = str("left");
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES, &req, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed == 2u);
        }

#ifdef TEST_PROTOCOL
        // Fill, shadow, list_style, set_shape_text, fill_template, bind_slide_data, bind_connector via L3 JSON.
        REQUIRE(!exec_json(doc, "deck.set_shape_fill",
            R"({"shape":")" + std::to_string(s_ext) + R"(","fill":{"kind":"solid","color":"#2255AA"}})"));
        REQUIRE(!exec_json(doc, "deck.set_shape_shadow",
            R"({"shape":")" + std::to_string(s_ext) + R"(","shadow":{"color":"#000000","blur_emu":50800,"dist_emu":38100}})"));
        REQUIRE(!exec_json(doc, "deck.set_list_style",
            R"({"shape":")" + std::to_string(tb_id) + R"(","bullet":{"kind":"char","char":"-"},"margin_left_emu":228600,"level":0})"));
        REQUIRE(!exec_json(doc, "deck.set_shape_text",
            R"({"shape":"slide_index:0,shape_id:)" + std::to_string(tb_id) + R"(","text":"Updated Box","bold":true,"color":"#334455"})"));
        REQUIRE(!exec_json(doc, "deck.fill_template",
            R"({"data":{"token":"2026Q4"}})"));
        REQUIRE(!exec_json(doc, "deck.bind_slide_data",
            R"({"slides":[{"layout":"Title Slide","title":"Bound Slide","subtitle":"Auto"},)"
            R"({"layout":"Title Slide","title":"Another Title"}]})"));
        REQUIRE(read_doc_part(doc, "ppt/slides/slide3.xml").find("Bound Slide") != std::string::npos);
        REQUIRE(read_doc_part(doc, "ppt/slides/slide4.xml").find("Another Title") != std::string::npos);
        REQUIRE(!exec_json(doc, "deck.bind_connector",
            R"({"slide":0,"connector":)" + std::to_string(cxn_id) +
            R"(,"start":{"shape_id":)" + std::to_string(s_ext) + R"(,"site":"left"},"end":{"shape_id":)" + std::to_string(s_b) + R"(,"site":"right"}})"));
        // Verify reverse-quadrant connector produced flipH="1" when start.x > end.x.
        {
            const std::string s1_cxn = read_doc_part(doc, "ppt/slides/slide1.xml");
            REQUIRE(s1_cxn.find("flipH=\"1\"") != std::string::npos || s1_cxn.find("flipV=\"1\"") != std::string::npos);
        }
        // Read text JSON/CBOR/MsgPack parity.
        REQUIRE(!check_read_parity(doc, "deck.read_text", R"({"slide":0,"query":"2026Q4","include_tables":true})"));
#else
        // Reopening the PPTX below must verify the replacement in both configurations.
        {
            openxml::fluent::NodePoolBuilder builder;
            builder.add_text(builder.add_object(), "2026Q4", "token");
            const auto data = builder.view();
            openxml_cmd_deck_fill_template_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = 1;
            req.data = &data;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_FILL_TEMPLATE,
                                        &req, &rcpt, nullptr), OPENXML_OK);
        }
#endif

        // Untouched slide 2 must remain byte-exact!
        REQUIRE(read_doc_part(doc, "ppt/slides/slide2.xml") == slide2_before);

        // Ungroup retires ONLY the group ID, never its children's IDs.
        {
            openxml_cmd_deck_ungroup_shape_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            std::string grp_s = std::to_string(grp_id);
            req.shape_locator = str(grp_s);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE, &req, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed == 2u);
            // Adding a new shape must NOT reuse retired grp_id!
            openxml_cmd_deck_add_shape_t add{};
            add.hdr.struct_size = sizeof(add);
            add.slide_locator = str("0");
            add.preset = str("rect");
            add.present_bits[0] = 1u;
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &add, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed > grp_id);
            // Delete the newly added shape and ensure its ID is also never reused.
            const uint32_t del_id = rcpt.changed;
            openxml_cmd_deck_delete_shape_t del{};
            del.hdr.struct_size = sizeof(del);
            std::string ds = std::to_string(del_id);
            del.shape_locator = str(ds);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, &del, &rcpt, nullptr), OPENXML_OK);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &add, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed > del_id);
        }

        // Explicit zero bounds and partial bounds regression checks (C API + L3 JSON).
        {
            openxml_bounds_t zb{};
            zb.hdr.struct_size = sizeof(zb);
            zb.left_emu = 0;
            zb.top_emu = 0;
            zb.width_emu = 3000000;
            zb.height_emu = 900000;
            zb.present_bits[0] = 0xFu;
            openxml_cmd_deck_add_shape_t zreq{};
            zreq.hdr.struct_size = sizeof(zreq);
            zreq.slide_locator = str("0");
            zreq.preset = str("rect");
            zreq.name = str("OriginShapeC");
            zreq.bounds = &zb;
            zreq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
            openxml_edit_receipt_t zrcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &zreq, &zrcpt, nullptr), OPENXML_OK);
            const uint32_t origin_c_id = zrcpt.changed;
            const std::string zs1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            auto pos = zs1.find("name=\"OriginShapeC\"");
            REQUIRE(pos != std::string::npos);
            auto sp_end = zs1.find("</p:sp>", pos);
            REQUIRE(sp_end != std::string::npos);
            const std::string frag = zs1.substr(pos, sp_end - pos);
            REQUIRE(frag.find("<a:off x=\"0\" y=\"0\"/>") != std::string::npos);
            REQUIRE(frag.find("<a:ext cx=\"3000000\" cy=\"900000\"/>") != std::string::npos);
            REQUIRE(frag.find("4572000") == std::string::npos);
            REQUIRE(frag.find("2286000") == std::string::npos);

            // Partial bounds omitting width/height must succeed with exact x=0, y=0 and default extents.
            openxml_bounds_t pb{};
            pb.hdr.struct_size = sizeof(pb);
            pb.left_emu = 0;
            pb.top_emu = 0;
            pb.present_bits[0] = 0x3u;
            openxml_cmd_deck_add_shape_t preq{};
            preq.hdr.struct_size = sizeof(preq);
            preq.slide_locator = str("0");
            preq.preset = str("rect");
            preq.name = str("PartialPosOnly");
            preq.bounds = &pb;
            preq.present_bits[0] = (1u << 0) | (1u << 1) | (1u << 2);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &preq, &zrcpt, nullptr), OPENXML_OK);
            const std::string ps1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            auto ppos = ps1.find("name=\"PartialPosOnly\"");
            REQUIRE(ppos != std::string::npos);
            const std::string pfrag = ps1.substr(ppos, ps1.find("</p:sp>", ppos) - ppos);
            REQUIRE(pfrag.find("<a:off x=\"0\" y=\"0\"/>") != std::string::npos);
            REQUIRE(pfrag.find("<a:ext cx=\"2743200\" cy=\"914400\"/>") != std::string::npos);

            // Partial bounds in set_shape_geometry must preserve untouched axes and extents.
            const std::string cid_s = std::to_string(origin_c_id);
            openxml_bounds_t gb{};
            gb.hdr.struct_size = sizeof(gb);
            gb.left_emu = 123456;
            gb.present_bits[0] = 0x1u;
            openxml_cmd_deck_set_shape_geometry_t greq{};
            greq.hdr.struct_size = sizeof(greq);
            greq.shape_locator = str(cid_s);
            greq.bounds = &gb;
            greq.present_bits[0] = (1u << 0);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, &greq, &zrcpt, nullptr), OPENXML_OK);

            // Updating width only must NOT zero out left_emu=123456.
            openxml_bounds_t wb{};
            wb.hdr.struct_size = sizeof(wb);
            wb.width_emu = 2500000;
            wb.present_bits[0] = 0x4u;
            openxml_cmd_deck_set_shape_geometry_t wreq{};
            wreq.hdr.struct_size = sizeof(wreq);
            wreq.shape_locator = str(cid_s);
            wreq.bounds = &wb;
            wreq.present_bits[0] = (1u << 0);
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY, &wreq, &zrcpt, nullptr), OPENXML_OK);
            const std::string gs1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            auto gpos = gs1.find("name=\"OriginShapeC\"");
            REQUIRE(gpos != std::string::npos);
            const std::string gfrag = gs1.substr(gpos, gs1.find("</p:sp>", gpos) - gpos);
            REQUIRE(gfrag.find("<a:off x=\"123456\" y=\"0\"/>") != std::string::npos);
            REQUIRE(gfrag.find("<a:ext cx=\"2500000\" cy=\"900000\"/>") != std::string::npos);

#ifdef TEST_PROTOCOL
            REQUIRE(!exec_json(doc, "deck.add_shape",
                R"({"slide":0,"preset":"rect","name":"OriginShapeJson","bounds":{"left_emu":0,"top_emu":0,"width_emu":3000000,"height_emu":900000}})"));
            REQUIRE(!exec_json(doc, "deck.add_text_box",
                R"({"slide":0,"name":"OriginBoxJson","text":"TopLeft","bounds":{"left_emu":0,"top_emu":0,"width_emu":3000000,"height_emu":800000}})"));
            const std::string js1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            for (const char* nm : {"OriginShapeJson", "OriginBoxJson"}) {
                auto jp = js1.find(std::string("name=\"") + nm + "\"");
                REQUIRE(jp != std::string::npos);
                const std::string jfrag = js1.substr(jp, js1.find("</p:sp>", jp) - jp);
                REQUIRE(jfrag.find("<a:off x=\"0\" y=\"0\"/>") != std::string::npos);
                REQUIRE(jfrag.find("4572000") == std::string::npos);
                REQUIRE(jfrag.find("2286000") == std::string::npos);
            }

            // Dict fill alpha/alpha_pct, roundRect corner_radius/adjustments, line dash_style/alpha_pct,
            // and free-endpoint + mixed-endpoint connectors (ECMA-376 preset names).
            REQUIRE(!exec_json(doc, "deck.add_shape",
                R"({"slide":0,"preset":"roundRect","name":"AlphaRoundRect","corner_radius":0.05,"bounds":{"left_emu":457200,"top_emu":1200000,"width_emu":4000000,"height_emu":2000000},"fill":{"kind":"solid","color":"#2563EB","alpha":0.25},"line":{"color":"#112233","width_pt":2,"dash_style":"dash_dot","alpha_pct":50}})"));
            REQUIRE(!exec_json(doc, "deck.add_shape",
                R"({"slide":0,"preset":"roundRect","name":"AdjOverrideRect","adjustments":{"adj":4500},"bounds":{"left_emu":4800000,"top_emu":1200000,"width_emu":3000000,"height_emu":1500000},"fill":{"kind":"solid","color":"#10B981"}})"));
            const std::string ar_s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            auto adj_nm_pos = ar_s1.find("name=\"AdjOverrideRect\"");
            REQUIRE(adj_nm_pos != std::string::npos);
            auto adj_id_pos = ar_s1.rfind("id=\"", adj_nm_pos);
            REQUIRE(adj_id_pos != std::string::npos);
            const uint32_t adj_id = static_cast<uint32_t>(std::stoul(ar_s1.substr(adj_id_pos + 4)));
            REQUIRE(adj_id > 0);
            REQUIRE(!exec_json(doc, "deck.set_shape_fill",
                R"({"shape":")" + std::to_string(adj_id) + R"(","fill":{"kind":"solid","color":"#10B981","alpha_pct":40}})"));
            REQUIRE(!exec_json(doc, "deck.add_connector",
                R"({"slide":0,"name":"FreeElbow","preset":"bentConnector3","start":{"x":1000000,"y":2000000},"end":{"x":4000000,"y":1500000},"line":{"color":"#DC2626","width_pt":1.5,"dash":"dash"},"end_arrow":"triangle"})"));
            REQUIRE(!exec_json(doc, "deck.add_connector",
                R"({"slide":0,"name":"MixedConn","preset":"curvedConnector2","start":{"shape_id":)" + std::to_string(adj_id) + R"(},"end":{"x":9000000,"y":3000000},"line":{"color":"#0F766E","dashed":true}})"));
            const std::string fs1 = read_doc_part(doc, "ppt/slides/slide1.xml");
            {
                auto p = fs1.find("name=\"AlphaRoundRect\"");
                REQUIRE(p != std::string::npos);
                const std::string frag = fs1.substr(p, fs1.find("</p:sp>", p) - p);
                REQUIRE(frag.find(R"(<a:gd name="adj" fmla="val 5000"/>)") != std::string::npos);
                REQUIRE(frag.find(R"(<a:srgbClr val="2563EB"><a:alpha val="25000"/></a:srgbClr>)") != std::string::npos);
                REQUIRE(frag.find(R"(<a:prstDash val="dashDot"/>)") != std::string::npos);
                REQUIRE(frag.find(R"(<a:srgbClr val="112233"><a:alpha val="50000"/></a:srgbClr>)") != std::string::npos);
            }
            {
                auto p = fs1.find("name=\"AdjOverrideRect\"");
                REQUIRE(p != std::string::npos);
                const std::string frag = fs1.substr(p, fs1.find("</p:sp>", p) - p);
                REQUIRE(frag.find(R"(<a:gd name="adj" fmla="val 4500"/>)") != std::string::npos);
                REQUIRE(frag.find(R"(<a:srgbClr val="10B981"><a:alpha val="40000"/></a:srgbClr>)") != std::string::npos);
            }
            {
                auto p = fs1.find("name=\"FreeElbow\"");
                REQUIRE(p != std::string::npos);
                const std::string frag = fs1.substr(p, fs1.find("</p:cxnSp>", p) - p);
                REQUIRE(frag.find(R"(prst="bentConnector3")") != std::string::npos);
                REQUIRE(frag.find(R"(flipV="1")") != std::string::npos);
                REQUIRE(frag.find("<a:stCxn") == std::string::npos);
                REQUIRE(frag.find("<a:endCxn") == std::string::npos);
                REQUIRE(frag.find(R"(<a:prstDash val="dash"/>)") != std::string::npos);
                REQUIRE(frag.find(R"(<a:tailEnd type="triangle")") != std::string::npos);
            }
            {
                auto p = fs1.find("name=\"MixedConn\"");
                REQUIRE(p != std::string::npos);
                const std::string frag = fs1.substr(p, fs1.find("</p:cxnSp>", p) - p);
                REQUIRE(frag.find(R"(prst="curvedConnector2")") != std::string::npos);
                REQUIRE(frag.find("<a:stCxn") != std::string::npos);
                REQUIRE(frag.find("<a:endCxn") == std::string::npos);
                REQUIRE(frag.find(R"(<a:prstDash val="dash"/>)") != std::string::npos);
            }
#endif
        }

        // Validate + ZIP round-trip reopen validation (0/0/0).
        REQUIRE(!validate_doc_zero_issues(doc));
        const std::string saved = save_doc_zip(doc);
        REQUIRE(!saved.empty());
        openxml_doc_release(doc);

        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &reopened), OPENXML_OK);
        REQUIRE(!validate_doc_zero_issues(reopened));
        REQUIRE(read_doc_part(reopened, "ppt/slides/slide2.xml") == slide2_before);
        const std::string rs1 = read_doc_part(reopened, "ppt/slides/slide1.xml");
        REQUIRE(rs1.find("2026Q4") != std::string::npos);
        REQUIRE(rs1.find("Target Circle") != std::string::npos);
        openxml_doc_release(reopened);
        openxml_env_destroy(env);
    }

    // 2. Identity & conflict guards: conflicting slide/shape locators, spTree id collision, corrupt sibling ID.
    {
        openxml_env_t* env = nullptr;
        REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);
        const std::string s1_before = read_doc_part(doc, "ppt/slides/slide1.xml");

        // Wrong slide vs embedded slide_index -> CONFLICT, zero mutation.
        {
            openxml_cmd_deck_set_shape_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shape_locator = str(R"({"slide_index":1,"shape_id":2})");
            req.text = str("Should Fail");
            req.present_bits[0] = (1u << 0) | (1u << 1);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
            REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml") == s1_before);
        }
        // Targeting spTree own id (1) -> CONFLICT.
        {
            openxml_cmd_deck_set_shape_metadata_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shape_locator = str("1");
            req.alt_text = str("Bad");
            req.present_bits[0] = (1u << 0) | (1u << 1);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
        }
        // Shape ID 0 -> INVALID_ARGUMENT.
        {
            openxml_cmd_deck_set_shape_metadata_t req{};
            req.hdr.struct_size = sizeof(req);
            req.slide_locator = str("0");
            req.shape_locator = str("0");
            req.alt_text = str("Bad");
            req.present_bits[0] = (1u << 0) | (1u << 1);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        // Savepoint rollback restores slide1 cleanly before publish.
        {
            openxml_tx_t* tx = nullptr;
            REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
            uint64_t sp = 0;
            REQUIRE_RC(openxml_tx_savepoint(tx, &sp), OPENXML_OK);
            openxml_cmd_deck_add_shape_t add{};
            add.hdr.struct_size = sizeof(add);
            add.slide_locator = str("0");
            add.preset = str("rect");
            add.present_bits[0] = 1u;
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &add, &rcpt, nullptr), OPENXML_OK);
            REQUIRE_RC(openxml_tx_rollback_to(tx, sp), OPENXML_OK);
            uint64_t cand = 0;
            REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
            REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
            openxml_tx_release(tx);
            REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml") == s1_before);
        }
        openxml_doc_release(doc);
        openxml_env_destroy(env);
    }

    // 3. Corrupt spTree root ID and duplicate sibling shape ID rejection.
    {
        std::string bad_zip = make_test_pptx();
        openxml_env_t* env = nullptr;
        REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, bad_zip.data(), bad_zip.size(), nullptr, &doc), OPENXML_OK);
        const std::string corrupt_s1 = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="0" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="S2"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/><a:p/></p:txBody></p:sp>
  </p:spTree></p:cSld>
</p:sld>)";
        openxml_cmd_package_write_part_xml_t wp{};
        wp.hdr.struct_size = sizeof(wp);
        wp.part_uri = str("ppt/slides/slide1.xml");
        wp.xml = str(corrupt_s1);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML, &wp, &rcpt, nullptr), OPENXML_OK);
        openxml_cmd_deck_set_shape_text_t st{};
        st.hdr.struct_size = sizeof(st);
        st.slide_locator = str("0");
        st.shape_locator = str("2");
        st.text = str("Blocked");
        st.present_bits[0] = (1u << 0) | (1u << 1);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &st, &rcpt, nullptr), OPENXML_ERR_INVALID_UTF8_OR_XML);
        openxml_doc_release(doc);
        openxml_env_destroy(env);
    }

    return 0;
}
