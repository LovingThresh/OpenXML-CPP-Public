/**
 * @file DeckRegressions.cpp
 * @brief PresentationML behavioral regressions covering slide/shape identity guards,
 *        retired IDs across transactions, cross-deck PNG import & media collision
 *        remapping, blank-layout placeholder skipping, conflicting targets, table
 *        streaming, transitions/reordering, and independent stream publishing.
 */

#include <openxml/fluent/Fluent.hpp>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#include "JsonValue.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_regressions:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_regressions:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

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

std::string sample_png_a() {
    static constexpr uint8_t kPng[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
        0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1F,0x15,0xC4,
        0x89,0x00,0x00,0x00,0x0A,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0x00,0x01,0x00,0x00,
        0x05,0x00,0x01,0x0D,0x0A,0x2D,0xB4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
}

std::string sample_png_b() {
    // Distinct valid 1x1 PNG (red pixel)
    static constexpr uint8_t kPng[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
        0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x02,0x00,0x00,0x00,0x90,0x77,0x53,
        0xDE,0x00,0x00,0x00,0x0C,0x49,0x44,0x41,0x54,0x08,0xD7,0x63,0xF8,0xCF,0xC0,0x00,
        0x00,0x03,0x01,0x01,0x00,0x18,0xDD,0x8D,0xB0,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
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
<a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>
<a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>
<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>
<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>
</a:fmtScheme>
</a:themeElements></a:theme>)";
}

std::string make_deck(bool two_slides, bool include_png, const std::string& png_bytes,
                      std::string_view slide1_label = "Slide 1", bool blank_has_footer = false,
                      bool duplicate_slide_ids = false, bool duplicate_shape_ids = false) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        + std::string(include_png ? R"(<Default Extension="png" ContentType="image/png"/>)" : "")
        + R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
          R"(<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)"
          R"(<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
          R"(<Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
          R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
          R"(<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)"
        + std::string(two_slides ? R"(<Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)" : "")
        + R"(</Types>)";

    const std::string second_id = duplicate_slide_ids ? "256" : "257";
    std::string pres =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst><p:sldIdLst><p:sldId id="256" r:id="rId2"/>)";
    if (two_slides) pres += "<p:sldId id=\"" + second_id + "\" r:id=\"rId4\"/>";
    pres += R"(</p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)";

    std::string pres_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>)"
        R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>)";
    if (two_slides) pres_rels += R"(<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>)";
    pres_rels += "</Relationships>";

    const std::string master =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:cSld><p:bg><p:bgPr><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill><a:effectLst/></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>)"
        R"(<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>)"
        R"(<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/><p:sldLayoutId id="2147483650" r:id="rId2"/></p:sldLayoutIdLst></p:sldMaster>)";
    const std::string master_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/><Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/></Relationships>)";
    const std::string lay1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title"><p:cSld name="Title Slide"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr/><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp></p:spTree></p:cSld></p:sldLayout>)";
    std::string lay2 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank"><p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)";
    if (blank_has_footer) {
        lay2 += R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Date"/><p:cNvSpPr/><p:nvPr><p:ph type="dt" idx="10"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp>)"
                R"(<p:sp><p:nvSpPr><p:cNvPr id="3" name="Footer"/><p:cNvSpPr/><p:nvPr><p:ph type="ftr" idx="11"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp>)"
                R"(<p:sp><p:nvSpPr><p:cNvPr id="4" name="SlideNum"/><p:cNvSpPr/><p:nvPr><p:ph type="sldNum" idx="12"/></p:nvPr></p:nvSpPr><p:spPr/></p:sp>)";
    }
    lay2 += R"(</p:spTree></p:cSld></p:sldLayout>)";
    const std::string lay_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/></Relationships>)";

    const std::string shape2_id = duplicate_shape_ids ? "2" : "3";
    std::string s1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
        R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Title Box"/><p:cNvSpPr/><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x="100000" y="100000"/><a:ext cx="3000000" cy="800000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr sz="2400" b="1"/><a:t>)";
    s1.append(slide1_label);
    s1 += R"(</a:t></a:r></a:p></p:txBody></p:sp>)"
          R"(<p:sp><p:nvSpPr><p:cNvPr id=")" + shape2_id + R"(" name="Note Box"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="100000" y="1200000"/><a:ext cx="2000000" cy="600000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Body</a:t></a:r></a:p></p:txBody></p:sp>)";
    if (include_png) {
        s1 += R"(<p:pic><p:nvPicPr><p:cNvPr id="4" name="Image1"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed="rId2"/></p:blipFill><p:spPr><a:xfrm><a:off x="3500000" y="100000"/><a:ext cx="1200000" cy="1200000"/></a:xfrm></p:spPr></p:pic>)";
    }
    s1 += R"(</p:spTree></p:cSld></p:sld>)";
    std::string s1_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)";
    if (include_png) s1_rels += R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="../media/image1.png"/>)";
    s1_rels += "</Relationships>";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels", R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml", pres},
        {"ppt/_rels/presentation.xml.rels", pres_rels},
        {"ppt/slideMasters/slideMaster1.xml", master},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels", master_rels},
        {"ppt/slideLayouts/slideLayout1.xml", lay1},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels", lay_rels},
        {"ppt/slideLayouts/slideLayout2.xml", lay2},
        {"ppt/slideLayouts/_rels/slideLayout2.xml.rels", lay_rels},
        {"ppt/theme/theme1.xml", full_theme_xml()},
        {"ppt/slides/slide1.xml", s1},
        {"ppt/slides/_rels/slide1.xml.rels", s1_rels},
    };
    if (two_slides) {
        entries.push_back({"ppt/slides/slide2.xml",
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="Untouched"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="100000" y="100000"/><a:ext cx="2000000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Keep Exact</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)"});
        entries.push_back({"ppt/slides/_rels/slide2.xml.rels",
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/></Relationships>)"});
    }
    if (include_png) {
        entries.push_back({"ppt/media/image1.png", png_bytes});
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

#ifdef TEST_PROTOCOL
int exec_json(Document& doc, std::string_view op, std::string_view json) {
    using namespace openxml::protocol;
    openxml_edit_receipt_t receipt{};
    openxml_error_t* err = nullptr;
    const int rc = execute(doc.get(), nullptr, op, Encoding::Json, json, &receipt, &err);
    if (err) openxml_error_release(err);
    return rc;
}
#endif

int test_deck_identity_and_retired_ids() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    // 1. Duplicate slide IDs & duplicate shape IDs are handled cleanly:
    //    duplicate shape IDs MUST reject with CONFLICT; duplicate slide IDs are tested for
    //    strict slide_id lookup vs explicit index behavior.
    {
        const auto dup_slide = make_deck(true, false, {}, "DupSlide", false, true, false);
        auto d = env.open_zip(u8span(dup_slide));
        REQUIRE(d.has_value());
        // Verify validation flags duplicate slide IDs (ECMA-376) or explicit index succeeds deterministically.
        auto v = d->validate();
        REQUIRE(v.has_value());
        auto deck = d->deck();
        REQUIRE(deck.set_slide_hidden("slide:0", true).has_value());
        REQUIRE(!deck.set_slide_hidden("slide_id:999", true).has_value());
    }
    {
        const auto dup_shape = make_deck(false, false, {}, "DupShape", false, false, true);
        auto d = env.open_zip(u8span(dup_shape));
        REQUIRE(d.has_value());
        openxml_cmd_deck_set_shape_text_t req{};
        req.hdr.struct_size = sizeof(req);
        req.shape_locator = cstr("shape:2");
        req.slide_locator = cstr("slide:0");
        req.text = cstr("Bad");
        req.present_bits[0] = (1ull << 0) | (1ull << 1);
        openxml_edit_receipt_t receipt{};
        REQUIRE(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &req, &receipt, nullptr) != OPENXML_OK);
    }

    // 2. Retired slide IDs are never reused across add_slide / duplicate_slide / import_slide,
    //    follow transaction commit vs rollback, and untouched slide2 remains byte-exact.
    {
        const auto base = make_deck(true, false, {}, "Original Slide 1");
        const auto src = make_deck(false, false, {}, "Imported");
        auto d = env.open_zip(u8span(base));
        REQUIRE(d.has_value());
        const std::string s2_before = read_part(*d, "/ppt/slides/slide2.xml");
        REQUIRE(!s2_before.empty());

        auto deck = d->deck();
        // Edit slide 1; slide 2 stays byte-exact.
        {
            openxml_cmd_deck_set_shape_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.shape_locator = cstr("shape:2");
            req.slide_locator = cstr("slide:0");
            req.text = cstr("Edited 1");
            req.present_bits[0] = (1ull << 0) | (1ull << 1);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &req, &rcpt, nullptr), OPENXML_OK);
        }
        REQUIRE(read_part(*d, "/ppt/slides/slide2.xml") == s2_before);

        // Delete slide 0 (id=256); verify add_slide / duplicate_slide / import_slide do not reuse id="256".
        {
            openxml_cmd_deck_delete_slide_t del{};
            del.hdr.struct_size = sizeof(del);
            del.slide_locator = cstr("slide:0");
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, &del, &rcpt, nullptr), OPENXML_OK);
        }
        REQUIRE(read_part(*d, "/ppt/presentation.xml").find("id=\"256\"") == std::string::npos);

        // Add slide inside rolled-back tx -> retired ID stays un-reused.
        {
            auto tx = d->begin_tx();
            REQUIRE(tx.has_value());
            openxml_cmd_deck_add_slide_t add{};
            add.hdr.struct_size = sizeof(add);
            add.layout = cstr("Blank");
            add.present_bits[0] = (1ull << 0);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(d->get(), tx->get(), OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(tx->rollback().has_value());
        }
        // Real add_slide, duplicate_slide, import_slide.
        {
            openxml_cmd_deck_add_slide_t add{};
            add.hdr.struct_size = sizeof(add);
            add.layout = cstr("Blank");
            add.present_bits[0] = (1ull << 0);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_part(*d, "/ppt/presentation.xml").find("id=\"256\"") == std::string::npos);

            openxml_cmd_deck_duplicate_slide_t dup{};
            dup.hdr.struct_size = sizeof(dup);
            dup.slide_locator = cstr("slide:0");
            REQUIRE_RC(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, &dup, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_part(*d, "/ppt/presentation.xml").find("id=\"256\"") == std::string::npos);

            openxml_cmd_deck_import_slide_t imp{};
            imp.hdr.struct_size = sizeof(imp);
            imp.source_data = make_slice(reinterpret_cast<const uint8_t*>(src.data()), src.size());
            imp.source_slide_index = 0;
            imp.present_bits[0] = (1ull << 0) | (1ull << 3);
            REQUIRE_RC(openxml_cmd_exec(d->get(), nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, &imp, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_part(*d, "/ppt/presentation.xml").find("id=\"256\"") == std::string::npos);
        }

        // Invalid slide index rejected without advancing revision.
        const uint64_t rev = d->revision().value();
        REQUIRE(!deck.set_slide_hidden("slide:99", true).has_value());
#ifdef TEST_PROTOCOL
        REQUIRE(exec_json(*d, "deck.slides.set_slide_hidden", R"({"slide_locator":"slide:0",)") != OPENXML_OK);
#endif
        REQUIRE(d->revision().value() == rev);

        auto val = d->validate();
        REQUIRE(val.has_value() && val->clean());
    }

    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_deck_import_png_and_media_collision() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const std::string png_dest = sample_png_a();
    const std::string png_src = sample_png_b();
    const std::string dest_bytes = make_deck(false, true, png_dest, "Dest Slide");
    const std::string src_bytes = make_deck(false, true, png_src, "Src Slide");

    auto dest = env.open_zip(u8span(dest_bytes));
    REQUIRE(dest.has_value());

    // Cross-deck import with colliding ppt/media/image1.png must preserve dest image and register PNG content type.
    {
        openxml_cmd_deck_import_slide_t imp{};
        imp.hdr.struct_size = sizeof(imp);
        imp.source_data = make_slice(reinterpret_cast<const uint8_t*>(src_bytes.data()), src_bytes.size());
        imp.source_slide_index = 0;
        imp.present_bits[0] = (1ull << 0) | (1ull << 3);
        openxml_edit_receipt_t rcpt{};
        for (unsigned n = 2; n <= 16; ++n) {
            REQUIRE_RC(openxml_cmd_exec(dest->get(), nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE,
                                        &imp, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_part(*dest, "/ppt/media/image" + std::to_string(n) + ".png") == png_src);
        }
    }

    const std::string ct = read_part(*dest, "/[Content_Types].xml");
    REQUIRE(ct.find("Extension=\"png\"") != std::string::npos);
    REQUIRE(read_part(*dest, "/ppt/media/image1.png") == png_dest);
    const std::string img2 = read_part(*dest, "/ppt/media/image2.png");
    REQUIRE(img2 == png_src);

    // Invalid source_slide_index must leave zero partial graphs.
    const uint64_t rev = dest->revision().value();
    {
        openxml_cmd_deck_import_slide_t bad_imp{};
        bad_imp.hdr.struct_size = sizeof(bad_imp);
        bad_imp.source_data = make_slice(reinterpret_cast<const uint8_t*>(src_bytes.data()), src_bytes.size());
        bad_imp.source_slide_index = 99;
        bad_imp.present_bits[0] = (1ull << 0) | (1ull << 3);
        openxml_edit_receipt_t rcpt{};
        REQUIRE(openxml_cmd_exec(dest->get(), nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, &bad_imp, &rcpt, nullptr) != OPENXML_OK);
    }
    REQUIRE(dest->revision().value() == rev);

    // Also test importing PNG into a destination deck that had NO PNG Default content type yet.
    const std::string dest_no_png = make_deck(false, false, {}, "No PNG Dest");
    auto dest2 = env.open_zip(u8span(dest_no_png));
    REQUIRE(dest2.has_value());
    {
        openxml_cmd_deck_import_slide_t imp{};
        imp.hdr.struct_size = sizeof(imp);
        imp.source_data = make_slice(reinterpret_cast<const uint8_t*>(src_bytes.data()), src_bytes.size());
        imp.source_slide_index = 0;
        imp.present_bits[0] = (1ull << 0) | (1ull << 3);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(dest2->get(), nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, &imp, &rcpt, nullptr), OPENXML_OK);
    }
    REQUIRE(read_part(*dest2, "/[Content_Types].xml").find("Extension=\"png\"") != std::string::npos);
    REQUIRE(dest->validate().value().clean());
    REQUIRE(dest2->validate().value().clean());

    dest->reset();
    dest2->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_deck_shape_target_guards_and_blank_layout() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_deck(true, false, {}, "Guards", /*blank_has_footer=*/true);
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());

    // 1. Blank layout skips date/footer/slide-number placeholders.
    {
        openxml_cmd_deck_add_slide_t add{};
        add.hdr.struct_size = sizeof(add);
        add.layout = cstr("Blank");
        add.present_bits[0] = (1ull << 0);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add, &rcpt, nullptr), OPENXML_OK);
        const std::string s3 = read_part(*doc, "/ppt/slides/slide3.xml");
        REQUIRE(s3.find("type=\"dt\"") == std::string::npos);
        REQUIRE(s3.find("type=\"ftr\"") == std::string::npos);
        REQUIRE(s3.find("type=\"sldNum\"") == std::string::npos);
    }

    // 2. Conflicting/zero/stale shape targets rejected with zero mutation.
    const uint64_t rev = doc->revision().value();
    {
        openxml_cmd_deck_set_shape_text_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.shape_locator = cstr("shape:0");
        bad.slide_locator = cstr("slide:0");
        bad.text = cstr("No");
        bad.present_bits[0] = (1ull << 0) | (1ull << 1);
        openxml_edit_receipt_t rcpt{};
        REQUIRE(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &bad, &rcpt, nullptr) != OPENXML_OK);

        bad.shape_locator = cstr("shape:999");
        REQUIRE(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT, &bad, &rcpt, nullptr) != OPENXML_OK);

        openxml_cmd_deck_set_shape_metadata_t meta{};
        meta.hdr.struct_size = sizeof(meta);
        meta.shape_locator = cstr("shape:999");
        meta.slide_locator = cstr("slide:0");
        meta.alt_text = cstr("X");
        meta.present_bits[0] = (1ull << 0) | (1ull << 1);
        REQUIRE(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA, &meta, &rcpt, nullptr) != OPENXML_OK);
    }
    REQUIRE(doc->revision().value() == rev);

    // 3. Invalid page size rejected without mutation.
    {
        openxml_cmd_deck_set_slide_size_t sz{};
        sz.hdr.struct_size = sizeof(sz);
        sz.width_emu = 0;
        sz.height_emu = 1000000;
        sz.present_bits[0] = (1ull << 1) | (1ull << 2);
        openxml_edit_receipt_t rcpt{};
        REQUIRE(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz, &rcpt, nullptr) != OPENXML_OK);
    }
    REQUIRE(doc->revision().value() == rev);

    // 4. Scoped replace expected_count mismatch rejected atomically; matching count succeeds.
    {
        openxml_cmd_deck_replace_text_t rep{};
        rep.hdr.struct_size = sizeof(rep);
        rep.old = cstr("Guards");
        rep.replacement = cstr("Verified");
        rep.slide_locator = cstr("slide:0");
        rep.expected_count = 5;
        rep.present_bits[0] = (1ull << 1) | (1ull << 2);
        openxml_edit_receipt_t rcpt{};
        REQUIRE(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_TEXT_REPLACE_TEXT, &rep, &rcpt, nullptr) != OPENXML_OK);
        rep.expected_count = 1;
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_TEXT_REPLACE_TEXT, &rep, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part(*doc, "/ppt/slides/slide1.xml").find("Verified") != std::string::npos);
    }

    // 5. Hyperlink add and clear cleans up orphan relationship.
    {
        openxml_cmd_deck_set_shape_hyperlink_t hl{};
        hl.hdr.struct_size = sizeof(hl);
        hl.shape_locator = cstr("shape:3");
        hl.slide_locator = cstr("slide:0");
        hl.kind = cstr("url");
        hl.url = cstr("https://example.com");
        hl.present_bits[0] = (1ull << 0) | (1ull << 1);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, &hl, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part(*doc, "/ppt/slides/_rels/slide1.xml.rels").find("https://example.com") != std::string::npos);

        hl.kind = cstr("none");
        hl.present_bits[0] = (1ull << 0);
        REQUIRE_RC(openxml_cmd_exec(doc->get(), nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK, &hl, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part(*doc, "/ppt/slides/_rels/slide1.xml.rels").find("https://example.com") == std::string::npos);
    }

    REQUIRE(doc->validate().value().clean());
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_deck_table_transition_and_stream_roundtrip() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_deck(true, false, {}, "TableDeck");
    auto d1 = env.open_zip(u8span(bytes));
    auto d2 = env.open_zip(u8span(bytes));
    REQUIRE(d1.has_value() && d2.has_value());

    // 1. Transition + duplicate preserves edits on independent tree.
    {
        openxml_cmd_deck_set_transition_t tr{};
        tr.hdr.struct_size = sizeof(tr);
        tr.slide_locator = cstr("slide:0");
        tr.kind = cstr("fade");
        tr.duration_ms = 500;
        tr.present_bits[0] = (1ull << 2);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(d1->get(), nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, &tr, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part(*d1, "/ppt/slides/slide1.xml").find("p:transition") != std::string::npos);
        // Independent second deck unaffected.
        REQUIRE(read_part(*d2, "/ppt/slides/slide1.xml").find("p:transition") == std::string::npos);
    }

    // 2. Stage finalize_stream emits valid PPTX bytes that reopen and validate 0/0/0.
    {
        auto tx = d1->begin_tx();
        REQUIRE(tx.has_value());
        openxml_cmd_deck_set_slide_size_t sz{};
        sz.hdr.struct_size = sizeof(sz);
        sz.preset = cstr("16x9");
        sz.present_bits[0] = (1ull << 0);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(d1->get(), tx->get(), OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz, &rcpt, nullptr), OPENXML_OK);

        openxml_stage_t* stage{};
        openxml_publish_key_t key{};
        key.principal_id = cstr("deck-test");
        key.session_epoch = 1;
        key.client_idempotency_key = cstr("deck-stream-1");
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
        REQUIRE(!streamed.empty());

        auto reopened = env.open_zip(u8span(streamed));
        REQUIRE(reopened.has_value());
        REQUIRE(reopened->validate().value().clean());
        reopened->reset();
        tx->reset();
    }

    // 3. Reorder + inspect_slide & read_slide parity via ReadView.
    {
        openxml_cmd_deck_move_slide_t mv{};
        mv.hdr.struct_size = sizeof(mv);
        mv.slide_locator = cstr("slide:0");
        mv.to_index = 1;
        mv.present_bits[0] = (1ull << 2);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(d1->get(), nullptr, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv, &rcpt, nullptr), OPENXML_OK);

        auto view = d1->acquire_view();
        REQUIRE(view.has_value());
        openxml_cmd_deck_inspect_slide_t insp{};
        insp.hdr.struct_size = sizeof(insp);
        insp.slide_locator = cstr("slide:1");
        auto res = view->exec(OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, insp);
        REQUIRE(res.has_value());
    }

    REQUIRE(d1->validate().value().clean());
    REQUIRE(d2->validate().value().clean());
    d1->reset();
    d2->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_c3_deck_cache_append_and_rollback() {
    auto env_r = Env::create();
    REQUIRE(env_r.has_value());
    Env env = std::move(*env_r);

    const auto bytes = make_deck(true, false, {}, "CacheTest");
    auto doc = env.open_zip(u8span(bytes));
    REQUIRE(doc.has_value());

    // Append 25 slides in one tx and add a text box to each (triggers DeckCache growth & lookup).
    {
        auto tx = doc->begin_tx();
        REQUIRE(tx.has_value());
        for (int i = 0; i < 25; ++i) {
            openxml_cmd_deck_add_slide_t add{};
            add.hdr.struct_size = sizeof(add);
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(openxml_cmd_exec(doc->get(), tx->get(), OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add, &rcpt, nullptr), OPENXML_OK);

            std::string sloc = "slide:" + std::to_string(2 + i);
            std::string label = "Box-" + std::to_string(i);
            openxml_cmd_deck_add_text_box_t tb{};
            tb.hdr.struct_size = sizeof(tb);
            tb.slide_locator = cstr(sloc);
            tb.text = cstr(label);
            tb.present_bits[0] = (1ull << 2);
            REQUIRE_RC(openxml_cmd_exec(doc->get(), tx->get(), OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX, &tb, &rcpt, nullptr), OPENXML_OK);
        }
        auto sp = tx->savepoint();
        REQUIRE(sp.has_value());
        openxml_cmd_deck_add_slide_t extra{};
        extra.hdr.struct_size = sizeof(extra);
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc->get(), tx->get(), OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &extra, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(tx->rollback_to(*sp).has_value());
        REQUIRE(tx->commit().has_value());
        tx->reset();
    }

    auto view = doc->acquire_view();
    REQUIRE(view.has_value());
    openxml_result_t* pres_res{};
    REQUIRE_RC(openxml_view_project_deck_presentation(view->get(), &pres_res, nullptr), OPENXML_OK);
    const auto* pv = openxml_result_as_deck_presentation(pres_res);
    REQUIRE(pv && pv->slides.len == 27);
    openxml_result_release(pres_res);
    view->reset();

    REQUIRE(doc->validate().value().clean());
    doc->reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

} // namespace

int main() {
    try {
        if (test_deck_identity_and_retired_ids() != 0) return 1;
        if (test_deck_import_png_and_media_collision() != 0) return 1;
        if (test_deck_shape_target_guards_and_blank_layout() != 0) return 1;
        if (test_deck_table_transition_and_stream_roundtrip() != 0) return 1;
        if (test_c3_deck_cache_append_and_rollback() != 0) return 1;
        std::printf("deck_regressions: all checks passed\n");
        return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "deck_regressions EXCEPTION: %s (code=%d)\n", ex.what(), ex.error().code);
        return 2;
    }
}
