/**
 * @file DeckRenderView.cpp
 * @brief Regression tests for fixed-revision MVCC PresentationML render projections,
 *        multi-master/theme dependency-closure invalidation, and concurrent snapshot isolation.
 */

#include <openxml/c/openxml_render_view.h>
#include "RenderQueryChecks.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_render_view:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_render_view:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

bool eq(openxml_str_t s, std::string_view expected) noexcept {
    return s.byte_len == expected.size() &&
           (expected.empty() || (s.ptr && std::memcmp(s.ptr, expected.data(), expected.size()) == 0));
}

openxml_str_t sv(std::string_view s) noexcept {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

uint32_t crc32_ieee(const char* data, size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<unsigned char>(data[i]);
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
        const uint32_t crc = crc32_ieee(e.data.data(), e.data.size());
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(uint32_t(e.data.size())); put32(uint32_t(e.data.size()));
        put16(uint16_t(e.name.size())); put16(0);
        out.append(e.name); out.append(e.data);
    }
    const uint32_t cd_start = uint32_t(out.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(e.data.data(), e.data.size());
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

std::string make_theme_xml(const char* name, const char* accent1, const char* major_latin, const char* minor_latin) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name=")") + name + R"(">
  <a:themeElements>
    <a:clrScheme name="Custom">
      <a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1>
      <a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1>
      <a:dk2><a:srgbClr val="44546A"/></a:dk2>
      <a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>
      <a:accent1><a:srgbClr val=")" + accent1 + R"("/></a:accent1>
      <a:accent2><a:srgbClr val="ED7D31"/></a:accent2>
      <a:accent3><a:srgbClr val="A5A5A5"/></a:accent3>
      <a:accent4><a:srgbClr val="FFC000"/></a:accent4>
      <a:accent5><a:srgbClr val="5B9BD5"/></a:accent5>
      <a:accent6><a:srgbClr val="70AD47"/></a:accent6>
      <a:hlink><a:srgbClr val="0563C1"/></a:hlink>
      <a:folHlink><a:srgbClr val="954F72"/></a:folHlink>
    </a:clrScheme>
    <a:fontScheme name="Fonts">
      <a:majorFont><a:latin typeface=")" + major_latin + R"("/><a:ea typeface="Microsoft YaHei"/><a:cs typeface=""/></a:majorFont>
      <a:minorFont><a:latin typeface=")" + minor_latin + R"("/><a:ea typeface="Microsoft YaHei"/><a:cs typeface=""/></a:minorFont>
    </a:fontScheme>
  </a:themeElements>
</a:theme>)";
}

std::string make_master_xml(const char* name, const char* bg_hex) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld name=")") + name + R"("><p:bg><p:bgPr><a:solidFill><a:srgbClr val=")" + bg_hex + R"("/></a:solidFill></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sldMaster>)";
}

std::string sample_png() {
    static constexpr unsigned char kPng[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
        0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1F,0x15,0xC4,
        0x89,0x00,0x00,0x00,0x0D,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0x00,0x01,0x00,0x00,
        0x05,0x00,0x01,0x0D,0x0A,0x2D,0xB4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
}

std::string sample_svg() {
    return R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="blue"/></svg>)";
}

std::string make_multi_master_pptx(const std::string& png, const std::string& svg) {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/><Default Extension="svg" ContentType="image/svg+xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideMasters/slideMaster2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/ppt/theme/theme2.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/slides/slide3.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/charts/chart1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.chart+xml"/><Override PartName="/ppt/notesSlides/notesSlide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/><p:sldMasterId id="2147483649" r:id="rId2"/></p:sldMasterIdLst><p:sldIdLst><p:sldId id="256" r:id="rId3"/><p:sldId id="257" r:id="rId4"/><p:sldId id="258" r:id="rId5"/></p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster2.xml"/><Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/><Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/><Relationship Id="rId5" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide3.xml"/></Relationships>)"},
        {"ppt/theme/theme1.xml", make_theme_xml("CorpBlue", "2B579A", "Calibri", "Arial")},
        {"ppt/theme/theme2.xml", make_theme_xml("ForestGreen", "107C10", "Georgia", "Verdana")},
        {"ppt/slideMasters/slideMaster1.xml", make_master_xml("MasterOne", "F0F4F8")},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/></Relationships>)"},
        {"ppt/slideMasters/slideMaster2.xml", make_master_xml("MasterTwo", "FFF8E7")},
        {"ppt/slideMasters/_rels/slideMaster2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme2.xml"/></Relationships>)"},
        {"ppt/slideLayouts/slideLayout1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title"><p:cSld name="LayoutOne"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/></Relationships>)"},
        {"ppt/slideLayouts/slideLayout2.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank"><p:cSld name="LayoutTwo"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster2.xml"/></Relationships>)"},
        {"ppt/media/image1.png", png},
        {"ppt/media/image1.svg", svg},
        {"ppt/charts/chart1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><c:chartSpace xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><c:chart><c:title><c:tx><c:rich><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Revenue</a:t></a:r></a:p></c:rich></c:tx><c:overlay val="0"/></c:title><c:plotArea><c:layout/><c:barChart><c:barDir val="col"/><c:grouping val="clustered"/><c:ser><c:idx val="0"/><c:order val="0"/><c:tx><c:v>Q4</c:v></c:tx><c:cat><c:strLit><c:ptCount val="2"/><c:pt idx="0"><c:v>A</c:v></c:pt><c:pt idx="1"><c:v>B</c:v></c:pt></c:strLit></c:cat><c:val><c:numLit><c:formatCode>General</c:formatCode><c:ptCount val="2"/><c:pt idx="0"><c:v>10</c:v></c:pt><c:pt idx="1"><c:v>25</c:v></c:pt></c:numLit></c:val></c:ser><c:axId val="1"/><c:axId val="2"/></c:barChart></c:plotArea></c:chart></c:chartSpace>)"},
        {"ppt/notesSlides/notesSlide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:notes xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="Notes"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Slide1Note</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:notes>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:asvg="http://schemas.microsoft.com/office/drawing/2016/SVG/main">
  <p:cSld name="Overview"><p:spTree>
    <p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>
    <p:grpSp><p:nvGrpSpPr><p:cNvPr id="2" name="GroupA"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>
      <p:grpSpPr><a:xfrm><a:off x="1000000" y="500000"/><a:ext cx="2000000" cy="1000000"/><a:chOff x="0" y="0"/><a:chExt cx="2000000" cy="1000000"/></a:xfrm></p:grpSpPr>
      <p:sp><p:nvSpPr><p:cNvPr id="3" name="ThemedBox"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr>
        <p:spPr><a:xfrm><a:off x="100000" y="200000"/><a:ext cx="800000" cy="400000"/></a:xfrm><a:prstGeom prst="roundRect"/><a:solidFill><a:schemeClr val="accent1"/></a:solidFill></p:spPr>
        <p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:pPr algn="ctr" lvl="1"><a:buChar char="*"/></a:pPr><a:r><a:rPr sz="1800" b="1"><a:solidFill><a:schemeClr val="accent1"><a:tint val="60000"/></a:schemeClr></a:solidFill><a:latin typeface="Segoe UI"/></a:rPr><a:t>Hello Render</a:t></a:r></a:p></p:txBody>
      </p:sp>
    </p:grpSp>
    <p:pic><p:nvPicPr><p:cNvPr id="4" name="Logo"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr>
      <p:blipFill><a:blip r:embed="rId2"><a:extLst><a:ext uri="{96DAC541-7B7A-43D3-8B79-37D633B846F1}"><asvg:svgBlip r:embed="rId3"/></a:ext></a:extLst></a:blip><a:srcRect l="10000" t="5000" r="10000" b="5000"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>
      <p:spPr><a:xfrm><a:off x="4000000" y="500000"/><a:ext cx="1000000" cy="1000000"/></a:xfrm></p:spPr>
    </p:pic>
    <p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id="5" name="Tbl"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>
      <p:xfrm><a:off x="500000" y="2500000"/><a:ext cx="3000000" cy="1200000"/></p:xfrm>
      <a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/table">
        <a:tbl><a:tblGrid><a:gridCol w="1500000"/><a:gridCol w="1500000"/></a:tblGrid>
          <a:tr h="600000"><a:tc gridSpan="2"><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr b="1"/><a:t>Hdr</a:t></a:r></a:p></a:txBody><a:tcPr><a:solidFill><a:srgbClr val="DDEEFF"/></a:solidFill></a:tcPr></a:tc><a:tc hMerge="1"><a:txBody><a:p/></a:txBody><a:tcPr/></a:tc></a:tr>
        </a:tbl>
      </a:graphicData></a:graphic>
    </p:graphicFrame>
    <p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id="6" name="Chrt"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>
      <p:xfrm><a:off x="4000000" y="2500000"/><a:ext cx="3000000" cy="2000000"/></p:xfrm>
      <a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/chart"><c:chart xmlns:c="http://schemas.openxmlformats.org/drawingml/2006/chart" r:id="rId4"/></a:graphicData></a:graphic>
    </p:graphicFrame>
  </p:spTree></p:cSld>
</p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="../media/image1.png"/><Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="../media/image1.svg"/><Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart" Target="../charts/chart1.xml"/><Relationship Id="rId5" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesSlide" Target="../notesSlides/notesSlide1.xml"/></Relationships>)"},
        {"ppt/slides/slide2.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="InheritsM1"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/></Relationships>)"},
        {"ppt/slides/slide3.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="OnMaster2"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide3.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/></Relationships>)"}
    });
}

bool contains_part(const openxml_part_change_t* parts, uint32_t count, std::string_view uri, uint32_t* out_kind = nullptr) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        if (eq(parts[i].uri, uri)) {
            if (out_kind) *out_kind = parts[i].kind;
            return true;
        }
    }
    return false;
}

} // namespace

int test_deck_render_view() {
    const std::string png = sample_png();
    const std::string svg = sample_svg();
    const std::string pptx = make_multi_master_pptx(png, svg);

    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);

    // 1. Acquire v1 pinned view and inspect Presentation projection.
    openxml_view_t* v1 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v1), OPENXML_OK);
    openxml_borrow_t v1_borrow{};
    REQUIRE_RC(openxml_view_borrow(v1, &v1_borrow), OPENXML_OK);

    openxml_result_t* pres_res = nullptr;
    REQUIRE_RC(openxml_view_project_deck_presentation(v1, &pres_res, nullptr), OPENXML_OK);
    const auto* pv = openxml_result_as_deck_presentation(pres_res);
    REQUIRE(pv && pv->theme_count == 2 && pv->master_count == 2 && pv->layout_count == 2 && pv->slide_count == 3);
    REQUIRE(pv->slide_width_emu == 12192000 && pv->slide_height_emu == 6858000);
    const auto* t0 = openxml_deck_presentation_theme_at(pv, 0);
    const auto* t1 = openxml_deck_presentation_theme_at(pv, 1);
    REQUIRE(t0 && eq(t0->theme_name, "CorpBlue") && eq(t0->major_latin_font, "Calibri") && t0->color_count == 12);
    REQUIRE(t1 && eq(t1->theme_name, "ForestGreen") && eq(t1->major_latin_font, "Georgia"));
    const auto* c_a1_t0 = openxml_deck_presentation_theme_color_at(pv, t0->color_start + 4);
    const auto* c_a1_t1 = openxml_deck_presentation_theme_color_at(pv, t1->color_start + 4);
    REQUIRE(c_a1_t0 && c_a1_t0->base_rgba8 == 0x2B579AFFu);
    REQUIRE(c_a1_t1 && c_a1_t1->base_rgba8 == 0x107C10FFu);
    const auto* l0 = openxml_deck_presentation_layout_at(pv, 0);
    const auto* l1 = openxml_deck_presentation_layout_at(pv, 1);
    REQUIRE(l0 && l0->used_by_slides == 2 && l1 && l1->used_by_slides == 1);
    openxml_result_release(pres_res);

    // 2. Slide 1 projection (nested world bounds, theme+tint, table, chart, SVG+PNG BlobLease, notes).
    openxml_deck_render_query_t q1{};
    openxml_deck_render_query_init(&q1);
    openxml_deck_render_query_set_index(&q1, 0);
    {
        using Query = openxml_deck_render_query_t;
        constexpr size_t ends[] = {
            offsetof(Query, slide_locator) + sizeof(Query::slide_locator),
            offsetof(Query, slide_index0) + sizeof(Query::slide_index0),
            offsetof(Query, include_tables) + sizeof(Query::include_tables),
            offsetof(Query, include_charts) + sizeof(Query::include_charts),
            offsetof(Query, include_resources) + sizeof(Query::include_resources),
            offsetof(Query, include_notes) + sizeof(Query::include_notes),
        };
        REQUIRE(check_render_prefix(v1, openxml_view_project_deck_slide, q1, ends, ends[1]));
    }
    openxml_result_t* s1_v1_res = nullptr;
    REQUIRE_RC(openxml_view_project_deck_slide(v1, &q1, &s1_v1_res, nullptr), OPENXML_OK);
    const auto* s1 = openxml_result_as_deck_slide(s1_v1_res);
    REQUIRE(s1 && eq(s1->name, "Overview") && eq(s1->notes, "Slide1Note"));
    REQUIRE(s1->bg_source_layer == OPENXML_DECK_RENDER_SOURCE_LAYER_MASTER && s1->bg_rgba8 == 0xF0F4F8FFu);
    REQUIRE(s1->shapes.len == 5 && s1->tables.len == 1 && s1->charts.len == 1 && s1->resources.len == 2);

    const auto* themed_box = openxml_deck_slide_shape_at(s1, 1);
    REQUIRE(themed_box && eq(themed_box->name, "ThemedBox") && themed_box->group_depth == 1);
    REQUIRE(themed_box->x_emu == 1100000 && themed_box->y_emu == 700000); // World coords!
    REQUIRE(themed_box->fill_source_layer == OPENXML_DECK_RENDER_SOURCE_LAYER_THEME);
    REQUIRE(themed_box->fill_rgba8 == 0x2B579AFFu);
    const auto* p0 = openxml_deck_slide_paragraph_at(s1, themed_box->first_paragraph);
    REQUIRE(p0 && eq(p0->bullet_char, "*") && eq(p0->align, "ctr") && p0->level == 1);
    const auto* r0 = openxml_deck_slide_run_at(s1, p0->first_run);
    REQUIRE(r0 && eq(r0->text, "Hello Render") && r0->bold == 1 && r0->font_size_pt100 == 1800);
    REQUIRE(r0->color_source_layer == OPENXML_DECK_RENDER_SOURCE_LAYER_THEME && r0->color_rgba8 != 0x2B579AFFu);

    const auto* pic = openxml_deck_slide_shape_at(s1, 2);
    REQUIRE(pic && pic->kind == OPENXML_DECK_RENDER_SHAPE_KIND_IMAGE && pic->crop_l_pct100k == 10000);
    const auto* res0 = openxml_deck_slide_resource_at(s1, pic->resource_index);
    REQUIRE(res0 && res0->kind == OPENXML_DECK_RENDER_RESOURCE_KIND_SVG && eq(res0->svg_part_uri, "ppt/media/image1.svg"));
    {
        openxml_blob_lease_t* lease = nullptr;
        openxml_str_t uri = res0->part_uri;
        REQUIRE_RC(openxml_view_part(v1, &uri, &lease, nullptr), OPENXML_OK);
        const void* ptr = nullptr; uint64_t sz = 0;
        REQUIRE_RC(openxml_blob_data(lease, &ptr, &sz), OPENXML_OK);
        REQUIRE(sz == png.size() && std::memcmp(ptr, png.data(), png.size()) == 0);
        openxml_blob_release(lease);
    }

    const auto* tbl = openxml_deck_slide_table_at(s1, 0);
    REQUIRE(tbl && tbl->row_count == 1 && tbl->col_count == 2 && tbl->cell_count == 2);
    const auto* tc0 = openxml_deck_slide_table_cell_at(s1, tbl->first_cell);
    REQUIRE(tc0 && eq(tc0->text, "Hdr") && tc0->col_span == 2 && tc0->fill_rgba8 == ((0xDDEEFFu << 8) | 0xFFu));
    const auto* ch = openxml_deck_slide_chart_at(s1, 0);
    REQUIRE(ch && eq(ch->chart_type, "column") && eq(ch->title, "Revenue") && ch->category_count == 2 && ch->series_count == 1);
    openxml_result_release(s1_v1_res);

    // 3. Mutate Master 1 background (#F0F4F8 -> #DDEEFF) -> v2:
    //    ChangeSet MUST be Scope=PARTS containing slide1 & slide2, NOT slide3!
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        const std::string m1_v2 = make_master_xml("MasterOne", "DDEEFF");
        openxml_str_t uri = sv("ppt/slideMasters/slideMaster1.xml");
        openxml_str_t body = sv(m1_v2);
        REQUIRE_RC(openxml_tx_write_xml(tx, &uri, &body, nullptr), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);
    }
    openxml_view_t* v2 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v2), OPENXML_OK);
    openxml_borrow_t v2_borrow{};
    REQUIRE_RC(openxml_view_borrow(v2, &v2_borrow), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[16]{};
        REQUIRE_RC(openxml_view_changes(v2, &v1_borrow, &cs, parts, 16), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        uint32_t k1 = 0, k2 = 0;
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide1.xml", &k1) && k1 == OPENXML_CHANGE_KIND_MASTER);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide2.xml", &k2) && k2 == OPENXML_CHANGE_KIND_MASTER);
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));
        REQUIRE(openxml_render_view_part_invalidated(&cs, parts, cs.reported, sv("ppt/slides/slide2.xml")) == 1);
        REQUIRE(openxml_render_view_part_invalidated(&cs, parts, cs.reported, sv("ppt/slides/slide3.xml")) == 0);
    }
    // Verify v1 Slide 2 stays #F0F4F8 while v2 Slide 2 becomes #DDEEFF and v2 Slide 3 stays #FFF8E7!
    {
        openxml_deck_render_query_t q2{}, q3{};
        openxml_deck_render_query_init(&q2); openxml_deck_render_query_set_index(&q2, 1);
        openxml_deck_render_query_init(&q3); openxml_deck_render_query_set_index(&q3, 2);
        openxml_result_t *r1 = nullptr, *r2 = nullptr, *r3 = nullptr;
        REQUIRE_RC(openxml_view_project_deck_slide(v1, &q2, &r1, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_deck_slide(v2, &q2, &r2, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_deck_slide(v2, &q3, &r3, nullptr), OPENXML_OK);
        REQUIRE(openxml_result_as_deck_slide(r1)->bg_rgba8 == 0xF0F4F8FFu);
        REQUIRE(openxml_result_as_deck_slide(r2)->bg_rgba8 == ((0xDDEEFFu << 8) | 0xFFu));
        REQUIRE(openxml_result_as_deck_slide(r3)->bg_rgba8 == 0xFFF8E7FFu);
        openxml_result_release(r1); openxml_result_release(r2); openxml_result_release(r3);
    }

    // 4. Mutate Theme 1 accent1 (#2B579A -> #C62828) -> v3:
    //    ChangeSet MUST be Scope=PARTS containing slide1 & slide2 (THEME), NOT slide3!
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        const std::string t1_v3 = make_theme_xml("CorpRed", "C62828", "Calibri", "Arial");
        openxml_str_t uri = sv("ppt/theme/theme1.xml");
        openxml_str_t body = sv(t1_v3);
        REQUIRE_RC(openxml_tx_write_xml(tx, &uri, &body, nullptr), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);
    }
    openxml_view_t* v3 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v3), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[16]{};
        REQUIRE_RC(openxml_view_changes(v3, &v2_borrow, &cs, parts, 16), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        uint32_t k1 = 0, k2 = 0;
        REQUIRE(contains_part(parts, cs.reported, "ppt/theme/theme1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide1.xml", &k1) && k1 == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide2.xml", &k2) && k2 == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));
    }
    {
        openxml_result_t *rv1 = nullptr, *rv3 = nullptr;
        REQUIRE_RC(openxml_view_project_deck_slide(v1, &q1, &rv1, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_deck_slide(v3, &q1, &rv3, nullptr), OPENXML_OK);
        REQUIRE(openxml_deck_slide_shape_at(openxml_result_as_deck_slide(rv1), 1)->fill_rgba8 == 0x2B579AFFu);
        REQUIRE(openxml_deck_slide_shape_at(openxml_result_as_deck_slide(rv3), 1)->fill_rgba8 == 0xC62828FFu);
        openxml_result_release(rv1); openxml_result_release(rv3);
    }

#if !defined(__wasm__)
    // 5. 6-thread concurrent MVCC stress reading pinned v1 & latest views while publishing 8 revisions.
    {
        std::atomic_bool stop{false};
        std::atomic_int err{0};
        std::vector<std::thread> readers;
        for (int t = 0; t < 6; ++t) {
            readers.emplace_back([&, t]() {
                while (!stop.load(std::memory_order_relaxed)) {
                    openxml_view_t* lv = (t % 2 == 0) ? v1 : nullptr;
                    if (!lv && openxml_view_acquire(doc, &lv) != OPENXML_OK) { err.store(1); return; }
                    openxml_result_t* r = nullptr;
                    if (openxml_view_project_deck_slide(lv, &q1, &r, nullptr) == OPENXML_OK) {
                        const auto* s = openxml_result_as_deck_slide(r);
                        if (!s || s->shapes.len != 5) err.store(2);
                        if (t % 2 == 0 && openxml_deck_slide_shape_at(s, 1)->fill_rgba8 != 0x2B579AFFu) err.store(3);
                        openxml_result_release(r);
                    } else {
                        err.store(4);
                    }
                    if (t % 2 != 0) openxml_view_release(lv);
                }
            });
        }
        for (int w = 0; w < 8; ++w) {
            openxml_tx_t* tx = nullptr;
            if (openxml_tx_begin(doc, nullptr, &tx) != OPENXML_OK) { err.store(5); break; }
            const std::string m1 = make_master_xml("MasterOne", (w % 2 == 0) ? "112233" : "445566");
            openxml_str_t uri = sv("ppt/slideMasters/slideMaster1.xml");
            openxml_str_t body = sv(m1);
            uint64_t cand = 0;
            if (openxml_tx_write_xml(tx, &uri, &body, nullptr) != OPENXML_OK ||
                openxml_tx_prepare(tx, &cand, nullptr) != OPENXML_OK ||
                openxml_tx_publish(tx, cand) != OPENXML_OK) {
                err.store(6);
            }
            openxml_tx_release(tx);
        }
        stop.store(true);
        for (auto& th : readers) th.join();
        REQUIRE(err.load() == 0);
    }
#endif

    openxml_view_release(v3);
    openxml_view_release(v2);
    openxml_view_release(v1);
    openxml_doc_release(doc);

    // Theme registration alignment across missing, reversed, all-missing, and shared themes.
    auto make_scheme_master = [](const char* name) {
        return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld name=")") + name + R"("><p:bg><p:bgPr><a:solidFill><a:schemeClr val="accent1"/></a:solidFill></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sldMaster>)";
    };
    auto make_scheme_layout = [](const char* name) {
        return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">
  <p:cSld name=")") + name + R"("><p:bg><p:bgPr><a:solidFill><a:schemeClr val="accent1"/></a:solidFill></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sldLayout>)";
    };
    auto make_two_master_deck = [&](const char* m1_theme_rel, const char* m2_theme_rel, bool include_theme1) {
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideMasters/slideMaster2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)";
        if (include_theme1) {
            ct += R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)";
        }
        ct += "</Types>";
        std::string m1_rels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)";
        if (m1_theme_rel && *m1_theme_rel) {
            m1_rels += std::string(R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target=")") + m1_theme_rel + R"("/>)";
        }
        m1_rels += "</Relationships>";
        std::string m2_rels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/>)";
        if (m2_theme_rel && *m2_theme_rel) {
            m2_rels += std::string(R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target=")") + m2_theme_rel + R"("/>)";
        }
        m2_rels += "</Relationships>";
        std::vector<ZipEntry> z = {
            {"[Content_Types].xml", ct},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
            {"ppt/presentation.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/><p:sldMasterId id="2147483649" r:id="rId2"/></p:sldMasterIdLst><p:sldIdLst/><p:sldSz cx="12192000" cy="6858000"/></p:presentation>)"},
            {"ppt/_rels/presentation.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster2.xml"/></Relationships>)"},
            {"ppt/slideMasters/slideMaster1.xml", make_scheme_master("M1")},
            {"ppt/slideMasters/_rels/slideMaster1.xml.rels", m1_rels},
            {"ppt/slideMasters/slideMaster2.xml", make_scheme_master("M2")},
            {"ppt/slideMasters/_rels/slideMaster2.xml.rels", m2_rels},
            {"ppt/slideLayouts/slideLayout1.xml", make_scheme_layout("L1")},
            {"ppt/slideLayouts/slideLayout2.xml", make_scheme_layout("L2")},
        };
        if (include_theme1) z.push_back({"ppt/theme/theme1.xml", make_theme_xml("Custom", "112233", "Calibri", "Arial")});
        return build_zip(z);
    };

    // (a) Master 1 missing theme, Master 2 custom theme.
    {
        const std::string z = make_two_master_deck(nullptr, "../theme/theme1.xml", true);
        openxml_doc_t* td = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &td), OPENXML_OK);
        openxml_view_t* tv = nullptr;
        REQUIRE_RC(openxml_view_acquire(td, &tv), OPENXML_OK);
        openxml_result_t* tr = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(tv, &tr, nullptr), OPENXML_OK);
        const auto* p = openxml_result_as_deck_presentation(tr);
        REQUIRE(p && p->theme_count == 2 && p->master_count == 2 && p->layout_count == 2);
        const auto* m0 = openxml_deck_presentation_master_at(p, 0);
        const auto* m1 = openxml_deck_presentation_master_at(p, 1);
        const auto* l0 = openxml_deck_presentation_layout_at(p, 0);
        const auto* l1 = openxml_deck_presentation_layout_at(p, 1);
        REQUIRE(m0 && m1 && l0 && l1);
        REQUIRE(m0->theme_index == 0 && m0->bg_rgba8 == 0x4472C4FFu && l0->bg_rgba8 == 0x4472C4FFu);
        REQUIRE(m1->theme_index == 1 && m1->bg_rgba8 == 0x112233FFu && l1->bg_rgba8 == 0x112233FFu);
        openxml_result_release(tr);
        openxml_view_release(tv);
        openxml_doc_release(td);
    }
    // (b) Reverse order: Master 1 custom theme, Master 2 missing theme.
    {
        const std::string z = make_two_master_deck("../theme/theme1.xml", nullptr, true);
        openxml_doc_t* td = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &td), OPENXML_OK);
        openxml_view_t* tv = nullptr;
        REQUIRE_RC(openxml_view_acquire(td, &tv), OPENXML_OK);
        openxml_result_t* tr = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(tv, &tr, nullptr), OPENXML_OK);
        const auto* p = openxml_result_as_deck_presentation(tr);
        REQUIRE(p && p->theme_count == 2 && p->master_count == 2 && p->layout_count == 2);
        const auto* m0 = openxml_deck_presentation_master_at(p, 0);
        const auto* m1 = openxml_deck_presentation_master_at(p, 1);
        const auto* l0 = openxml_deck_presentation_layout_at(p, 0);
        const auto* l1 = openxml_deck_presentation_layout_at(p, 1);
        REQUIRE(m0 && m1 && l0 && l1);
        REQUIRE(m0->theme_index == 0 && m0->bg_rgba8 == 0x112233FFu && l0->bg_rgba8 == 0x112233FFu);
        REQUIRE(m1->theme_index == 1 && m1->bg_rgba8 == 0x4472C4FFu && l1->bg_rgba8 == 0x4472C4FFu);
        openxml_result_release(tr);
        openxml_view_release(tv);
        openxml_doc_release(td);
    }
    // (c) All masters missing theme -> single default theme at index 0.
    {
        const std::string z = make_two_master_deck(nullptr, nullptr, false);
        openxml_doc_t* td = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &td), OPENXML_OK);
        openxml_view_t* tv = nullptr;
        REQUIRE_RC(openxml_view_acquire(td, &tv), OPENXML_OK);
        openxml_result_t* tr = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(tv, &tr, nullptr), OPENXML_OK);
        const auto* p = openxml_result_as_deck_presentation(tr);
        REQUIRE(p && p->theme_count == 1 && p->master_count == 2);
        const auto* m0 = openxml_deck_presentation_master_at(p, 0);
        const auto* m1 = openxml_deck_presentation_master_at(p, 1);
        REQUIRE(m0 && m1 && m0->theme_index == 0 && m1->theme_index == 0);
        REQUIRE(m0->bg_rgba8 == 0x4472C4FFu && m1->bg_rgba8 == 0x4472C4FFu);
        openxml_result_release(tr);
        openxml_view_release(tv);
        openxml_doc_release(td);
    }
    // (d) Both masters sharing the same custom theme -> single theme entry at index 0.
    {
        const std::string z = make_two_master_deck("../theme/theme1.xml", "../theme/theme1.xml", true);
        openxml_doc_t* td = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &td), OPENXML_OK);
        openxml_view_t* tv = nullptr;
        REQUIRE_RC(openxml_view_acquire(td, &tv), OPENXML_OK);
        openxml_result_t* tr = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(tv, &tr, nullptr), OPENXML_OK);
        const auto* p = openxml_result_as_deck_presentation(tr);
        REQUIRE(p && p->theme_count == 1 && p->master_count == 2);
        const auto* m0 = openxml_deck_presentation_master_at(p, 0);
        const auto* m1 = openxml_deck_presentation_master_at(p, 1);
        REQUIRE(m0 && m1 && m0->theme_index == 0 && m1->theme_index == 0);
        REQUIRE(m0->bg_rgba8 == 0x112233FFu && m1->bg_rgba8 == 0x112233FFu);
        openxml_result_release(tr);
        openxml_view_release(tv);
        openxml_doc_release(td);
    }

    // Large slide/layout deck with forward and reversed relationship orders + concurrent cold cache race.
    for (bool reverse_rels : {false, true}) {
        constexpr int kSlides = 60;
        constexpr int kLayouts = 15;
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)";
        for (int l = 1; l <= kLayouts; ++l) {
            ct += R"(<Override PartName="/ppt/slideLayouts/slideLayout)" + std::to_string(l) +
                  R"(.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)";
        }
        for (int s = 1; s <= kSlides; ++s) {
            ct += R"(<Override PartName="/ppt/slides/slide)" + std::to_string(s) +
                  R"(.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)";
        }
        ct += "</Types>";

        std::string sld_ids;
        std::vector<std::string> prels_items;
        prels_items.push_back(R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>)");
        for (int s = 1; s <= kSlides; ++s) {
            const std::string rid = "rId" + std::to_string(s + 1);
            sld_ids += R"(<p:sldId id=")" + std::to_string(255 + s) + R"(" r:id=")" + rid + R"("/>)";
            prels_items.push_back(R"(<Relationship Id=")" + rid +
                R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide)" +
                std::to_string(s) + R"(.xml"/>)");
        }
        std::string prels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
        if (reverse_rels) {
            for (size_t i = prels_items.size(); i > 0; --i) prels += prels_items[i - 1];
        } else {
            for (const auto& it : prels_items) prels += it;
        }
        prels += "</Relationships>";

        std::string mrels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
        for (int l = 1; l <= kLayouts; ++l) {
            mrels += R"(<Relationship Id="rId)" + std::to_string(l) +
                     R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout)" +
                     std::to_string(l) + R"(.xml"/>)";
        }
        mrels += "</Relationships>";

        std::vector<ZipEntry> z = {
            {"[Content_Types].xml", ct},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
            {"ppt/presentation.xml",
             std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst><p:sldIdLst>)") + sld_ids + R"(</p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/></p:presentation>)"},
            {"ppt/_rels/presentation.xml.rels", prels},
            {"ppt/slideMasters/slideMaster1.xml", make_master_xml("Master", "FFFFFF")},
            {"ppt/slideMasters/_rels/slideMaster1.xml.rels", mrels},
        };
        for (int l = 1; l <= kLayouts; ++l) {
            z.push_back({"ppt/slideLayouts/slideLayout" + std::to_string(l) + ".xml",
                         std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank"><p:cSld name="L)") + std::to_string(l) + R"("><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"});
        }
        for (int s = 1; s <= kSlides; ++s) {
            const int lidx = ((s - 1) % kLayouts) + 1;
            z.push_back({"ppt/slides/slide" + std::to_string(s) + ".xml",
                         std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="S)") + std::to_string(s) + R"("><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"});
            z.push_back({"ppt/slides/_rels/slide" + std::to_string(s) + ".xml.rels",
                         std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout)") + std::to_string(lidx) + R"(.xml"/></Relationships>)"});
        }

        const std::string big_zip = build_zip(z);
        openxml_doc_t* bd = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, big_zip.data(), big_zip.size(), nullptr, &bd), OPENXML_OK);
        openxml_view_t* bv = nullptr;
        REQUIRE_RC(openxml_view_acquire(bd, &bv), OPENXML_OK);

#if !defined(__EMSCRIPTEN__)
        // Race 8 threads on cold DeckViewCache population.
        std::atomic<int> race_err{0};
        std::vector<std::thread> racers;
        for (int t = 0; t < 8; ++t) {
            racers.emplace_back([&, t]() {
                const uint32_t sidx = static_cast<uint32_t>((t * 7) % kSlides);
                openxml_deck_render_query_t q{};
                openxml_deck_render_query_init(&q);
                q.slide_index0 = sidx;
                q.present_bits[0] = 1u << 1;
                openxml_result_t* r = nullptr;
                if (openxml_view_project_deck_slide(bv, &q, &r, nullptr) != OPENXML_OK) {
                    race_err.store(1);
                    return;
                }
                const auto* s = openxml_result_as_deck_slide(r);
                const std::string exp_uri = "ppt/slides/slide" + std::to_string(sidx + 1) + ".xml";
                if (!s || !eq(s->slide_uri, exp_uri)) race_err.store(2);
                openxml_result_release(r);
            });
        }
        for (auto& th : racers) th.join();
        REQUIRE(race_err.load() == 0);
#endif

        // Verify warm single-slide lookup and full presentation layout usage counts.
        openxml_result_t* pr = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(bv, &pr, nullptr), OPENXML_OK);
        const auto* p = openxml_result_as_deck_presentation(pr);
        REQUIRE(p && p->slide_count == kSlides && p->layout_count == kLayouts);
        for (uint32_t l = 0; l < kLayouts; ++l) {
            const auto* lo = openxml_deck_presentation_layout_at(p, l);
            REQUIRE(lo && lo->used_by_slides == static_cast<uint32_t>(kSlides / kLayouts));
        }
        for (uint32_t s = 0; s < kSlides; ++s) {
            const auto* so = openxml_deck_presentation_slide_at(p, s);
            const std::string exp_uri = "ppt/slides/slide" + std::to_string(s + 1) + ".xml";
            const std::string exp_luri = "ppt/slideLayouts/slideLayout" + std::to_string((s % kLayouts) + 1) + ".xml";
            REQUIRE(so && eq(so->slide_uri, exp_uri) && eq(so->layout_uri, exp_luri));
        }
        openxml_result_release(pr);
        openxml_view_release(bv);
        openxml_doc_release(bd);
    }

    uint64_t used = 0, limit = 0;
    REQUIRE_RC(openxml_env_budget(env, 5, &used, &limit), OPENXML_OK); // pinned_views
    REQUIRE(used == 0);
    REQUIRE_RC(openxml_env_budget(env, 6, &used, &limit), OPENXML_OK); // blob_leases
    REQUIRE(used == 0);
    openxml_env_destroy(env);
    return 0;
}
