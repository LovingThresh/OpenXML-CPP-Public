/**
 * @file WordRenderView.cpp
 * @brief Regression tests for fixed-revision MVCC WordprocessingML render view projections,
 *        7-level style & numbering resolution, ChangeSet invalidation, BlobLease isolation, and concurrency.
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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "word_render_view:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "word_render_view:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

bool eq(openxml_str_t s, std::string_view expected) noexcept {
    return s.byte_len == expected.size() &&
           (expected.empty() || (s.ptr && std::memcmp(s.ptr, expected.data(), expected.size()) == 0));
}

bool contains(openxml_str_t s, std::string_view needle) noexcept {
    if (!s.ptr || s.byte_len < needle.size()) return false;
    return std::string_view(s.ptr, s.byte_len).find(needle) != std::string_view::npos;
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

std::string sample_png(unsigned char fill_byte) {
    unsigned char png[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
        0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1F,0x15,0xC4,
        0x89,0x00,0x00,0x00,0x0D,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,fill_byte,0x01,0x00,0x00,
        0x05,0x00,0x01,0x0D,0x0A,0x2D,0xB4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82
    };
    return std::string(reinterpret_cast<const char*>(png), sizeof(png));
}

std::string sample_svg() {
    return R"(<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><circle cx="8" cy="8" r="6" fill="teal"/></svg>)";
}

std::string make_theme_xml(const char* name, const char* accent1) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name=")") + name + R"(">
  <a:themeElements>
    <a:clrScheme name="Custom">
      <a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1>
      <a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1>
      <a:dk2><a:srgbClr val="1F497D"/></a:dk2>
      <a:lt2><a:srgbClr val="EEECE1"/></a:lt2>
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
      <a:majorFont><a:latin typeface="Georgia"/><a:ea typeface="Microsoft YaHei"/><a:cs typeface=""/></a:majorFont>
      <a:minorFont><a:latin typeface="Calibri"/><a:ea typeface="SimSun"/><a:cs typeface=""/></a:minorFont>
    </a:fontScheme>
  </a:themeElements>
</a:theme>)";
}

std::string make_styles_xml(const char* heading_rgb) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
  <w:docDefaults>
    <w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:eastAsia="SimSun"/><w:sz w:val="22"/></w:rPr></w:rPrDefault>
    <w:pPrDefault><w:pPr><w:spacing w:after="160" w:line="276"/></w:pPr></w:pPrDefault>
  </w:docDefaults>
  <w:style w:type="paragraph" w:default="1" w:styleId="Normal">
    <w:name w:val="Normal"/>
    <w:rPr><w:b w:val="0"/></w:rPr>
  </w:style>
  <w:style w:type="paragraph" w:styleId="BaseBold">
    <w:name w:val="BaseBold"/>
    <w:basedOn w:val="Normal"/>
    <w:rPr><w:b/></w:rPr>
  </w:style>
  <w:style w:type="paragraph" w:styleId="Heading1">
    <w:name w:val="Heading 1"/>
    <w:basedOn w:val="BaseBold"/>
    <w:pPr><w:outlineLvl w:val="0"/><w:keepNext/><w:spacing w:before="240"/></w:pPr>
    <w:rPr><w:rFonts w:asciiTheme="majorHAnsi"/><w:sz w:val="32"/><w:color w:val=")") + heading_rgb + R"(" w:themeColor="accent1" w:themeTint="CC"/><w:b/></w:rPr>
  </w:style>
  <w:style w:type="character" w:styleId="Emph">
    <w:name w:val="Emphasis"/>
    <w:rPr><w:i/><w:b/></w:rPr>
  </w:style>
  <w:style w:type="paragraph" w:styleId="LoopA">
    <w:name w:val="LoopA"/>
    <w:basedOn w:val="LoopB"/>
  </w:style>
  <w:style w:type="paragraph" w:styleId="LoopB">
    <w:name w:val="LoopB"/>
    <w:basedOn w:val="LoopA"/>
  </w:style>
</w:styles>)";
}

std::string make_numbering_xml(const char* lvl0_fmt, const char* lvl0_text) {
    return std::string(R"xml(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:numbering xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
  <w:abstractNum w:abstractNumId="1">
    <w:lvl w:ilvl="0">
      <w:start w:val="1"/>
      <w:numFmt w:val=")xml") + lvl0_fmt + R"xml("/>
      <w:lvlText w:val=")xml" + lvl0_text + R"xml("/>
      <w:pPr><w:ind w:left="720" w:hanging="360"/></w:pPr>
    </w:lvl>
    <w:lvl w:ilvl="1">
      <w:start w:val="1"/>
      <w:numFmt w:val="lowerLetter"/>
      <w:lvlText w:val="%2)"/>
      <w:pPr><w:ind w:left="1440" w:hanging="360"/></w:pPr>
    </w:lvl>
  </w:abstractNum>
  <w:num w:numId="1"><w:abstractNumId w:val="1"/></w:num>
  <w:num w:numId="2">
    <w:abstractNumId w:val="1"/>
    <w:lvlOverride w:ilvl="0"><w:startOverride w:val="10"/></w:lvlOverride>
  </w:num>
</w:numbering>)xml";
}

std::string make_doc_xml(const char* run_rgb, const char* shd_fill) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"
  xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml"
  xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"
  xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"
  xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"
  xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture"
  xmlns:asvg="http://schemas.microsoft.com/office/drawing/2016/SVG/main">
  <w:body>
    <w:p w14:paraId="10000001">
      <w:pPr><w:pStyle w:val="Heading1"/></w:pPr>
      <w:bookmarkStart w:id="1" w:name="sec_intro"/>
      <w:r><w:rPr><w:color w:val=")") + run_rgb + R"("/><w:shd w:fill=")" + shd_fill + R"("/></w:rPr><w:t>Hello Render 中文</w:t></w:r>
      <w:bookmarkEnd w:id="1"/>
    </w:p>
    <w:p w14:paraId="10000002">
      <w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr>
      <w:r><w:rPr><w:rStyle w:val="Emph"/></w:rPr><w:t>Item One</w:t></w:r>
      <w:hyperlink r:id="rIdLink"><w:r><w:t>Docs</w:t></w:r></w:hyperlink>
    </w:p>
    <w:p w14:paraId="10000003">
      <w:pPr><w:numPr><w:ilvl w:val="1"/><w:numId w:val="1"/></w:numPr></w:pPr>
      <w:r><w:t>Sub Item</w:t></w:r>
    </w:p>
    <w:p w14:paraId="10000004">
      <w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="2"/></w:numPr></w:pPr>
      <w:r><w:t>Restarted Ten</w:t></w:r>
    </w:p>
    <w:p w14:paraId="10000005">
      <w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="0"/></w:numPr></w:pPr>
      <w:fldSimple w:instr="REF&#13;&#10;&quot;sec_intro&quot;"><w:r><w:t>Cached Intro</w:t></w:r></w:fldSimple>
      <w:r><w:fldChar w:fldCharType="begin" w:dirty="1"/></w:r>
      <w:r><w:instrText xml:space="preserve"> PAGEREF "sec_intro" </w:instrText></w:r>
      <w:r><w:fldChar w:fldCharType="separate"/></w:r>
      <w:r><w:t>3</w:t></w:r>
      <w:r><w:fldChar w:fldCharType="end"/></w:r>
    </w:p>
    <w:p w14:paraId="10000006">
      <w:r><w:drawing>
        <wp:anchor>
          <wp:positionH><wp:posOffset>127000</wp:posOffset></wp:positionH>
          <wp:positionV><wp:posOffset>254000</wp:posOffset></wp:positionV>
          <wp:extent cx="914400" cy="457200"/>
          <wp:wrapSquare wrapText="bothSides"/>
          <wp:docPr id="7" name="Logo" descr="Company Logo"/>
          <a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">
            <pic:pic>
              <pic:blipFill>
                <a:blip r:embed="rIdImg"><a:alphaModFix amt="80000"/><a:extLst><a:ext uri="{96DAC541-7B7A-43D3-8B79-37D633B846F1}"><asvg:svgBlip r:embed="rIdSvg"/></a:ext></a:extLst></a:blip>
                <a:srcRect l="10000" t="0" r="5000" b="0"/>
              </pic:blipFill>
              <pic:spPr><a:xfrm rot="5400000"/></pic:spPr>
            </pic:pic>
          </a:graphicData></a:graphic>
        </wp:anchor>
      </w:drawing></w:r>
    </w:p>
    <w:tbl>
      <w:tblPr><w:tblStyle w:val="TableGrid"/><w:tblW w:w="6000" w:type="dxa"/><w:jc w:val="center"/></w:tblPr>
      <w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>
      <w:tr><w:trPr><w:tblHeader/><w:trHeight w:val="400" w:hRule="atLeast"/></w:trPr>
        <w:tc><w:tcPr><w:gridSpan w:val="2"/><w:shd w:fill="DDEEFF"/><w:tcBorders><w:top w:val="single" w:color="334455"/></w:tcBorders><w:vAlign w:val="center"/></w:tcPr>
          <w:p w14:paraId="20000001"><w:r><w:t>HeaderSpan</w:t></w:r></w:p>
        </w:tc>
      </w:tr>
      <w:tr>
        <w:tc><w:tcPr><w:vMerge w:val="restart"/></w:tcPr><w:p w14:paraId="20000002"><w:r><w:t>R1C0</w:t></w:r></w:p></w:tc>
        <w:tc><w:tcPr/><w:p w14:paraId="20000003"><w:r><w:t>R1C1</w:t></w:r></w:p></w:tc>
      </w:tr>
      <w:tr>
        <w:tc><w:tcPr><w:vMerge/></w:tcPr><w:p w14:paraId="20000004"><w:r><w:t/></w:r></w:p></w:tc>
        <w:tc><w:tcPr/><w:p w14:paraId="20000005"><w:r><w:t>R2C1</w:t></w:r></w:p></w:tc>
      </w:tr>
    </w:tbl>
    <w:p w14:paraId="30000001">
      <w:pPr><w:sectPr>
        <w:headerReference w:type="default" r:id="rIdHdr1"/>
        <w:pgSz w:w="11906" w:h="16838" w:orient="portrait"/>
        <w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="720" w:footer="720" w:gutter="0"/>
      </w:sectPr></w:pPr>
    </w:p>
    <w:p w14:paraId="30000002"><w:r><w:t>Section Two Body</w:t></w:r></w:p>
    <w:sectPr>
      <w:type w:val="nextPage"/>
      <w:pgSz w:w="23811" w:h="16838" w:orient="landscape"/>
      <w:pgMar w:top="720" w:right="720" w:bottom="720" w:left="720" w:header="360" w:footer="360" w:gutter="0"/>
      <w:cols w:num="2" w:space="720"/>
      <w:titlePg/>
      <w:pgNumType w:start="5"/>
    </w:sectPr>
  </w:body>
</w:document>)";
}

std::string make_rich_docx(const std::string& png, const std::string& svg) {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/><Default Extension="svg" ContentType="image/svg+xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/><Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/><Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/><Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/><Override PartName="/word/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/word/header1.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
        {"word/_rels/document.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rIdStyles" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/><Relationship Id="rIdNum" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering" Target="numbering.xml"/><Relationship Id="rIdSet" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings" Target="settings.xml"/><Relationship Id="rIdTheme" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/><Relationship Id="rIdHdr1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="header1.xml"/><Relationship Id="rIdImg" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/logo.png"/><Relationship Id="rIdSvg" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/logo.svg"/><Relationship Id="rIdLink" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="https://example.org/docs" TargetMode="External"/></Relationships>)"},
        {"word/document.xml", make_doc_xml("112233", "FFF0CC")},
        {"word/styles.xml", make_styles_xml("2B579A")},
        {"word/numbering.xml", make_numbering_xml("decimal", "%1.")},
        {"word/settings.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:settings xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:evenAndOddHeaders/><w:trackRevisions/><w:defaultTabStop w:val="720"/><w:zoom w:percent="125"/></w:settings>)"},
        {"word/theme/theme1.xml", make_theme_xml("CorpTheme", "2B579A")},
        {"word/header1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:hdr xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:p><w:r><w:t>Confidential </w:t></w:r><w:fldSimple w:instr="PAGE"><w:r><w:t>1</w:t></w:r></w:fldSimple><w:r><w:t>/</w:t></w:r><w:fldSimple w:instr="NUMPAGES"><w:r><w:t>2</w:t></w:r></w:fldSimple></w:p></w:hdr>)"},
        {"word/media/logo.png", png},
        {"word/media/logo.svg", svg}
    });
}

void publish_part(openxml_doc_t* doc, const char* uri, const std::string& xml) {
    openxml_tx_t* tx = nullptr;
    openxml_tx_begin(doc, nullptr, &tx);
    openxml_str_t u = sv(uri), b = sv(xml);
    openxml_tx_write_xml(tx, &u, &b, nullptr);
    uint64_t cand = 0;
    openxml_tx_prepare(tx, &cand, nullptr);
    openxml_tx_publish(tx, cand);
    openxml_tx_release(tx);
}

int test_missing_projection_part(openxml_env_t* env) {
    for (const auto* kind : {"styles", "numbering"}) {
        // An explicit internal relationship is not an optional absence.
        const std::string flat =
            R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)"
            R"(<pkg:part pkg:name="/word/document.xml" pkg:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><pkg:xmlData>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p/></w:body></w:document></pkg:xmlData></pkg:part>)"
            R"(<pkg:part pkg:name="/word/_rels/document.xml.rels" pkg:contentType="application/vnd.openxmlformats-package.relationships+xml"><pkg:xmlData>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="r1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/)" +
            std::string(kind) + R"(" Target="missing.xml"/></Relationships></pkg:xmlData></pkg:part></pkg:package>)";
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_flat(env, flat.data(), flat.size(), OPENXML_SESSION_PACKAGE, nullptr, &doc), OPENXML_OK);
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_result_t* result = nullptr;
        const auto project = std::string_view(kind) == "styles" ? openxml_view_project_word_styles
                                                               : openxml_view_project_word_numbering;
        REQUIRE_RC(project(view, nullptr, &result, nullptr), OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(!result);
        REQUIRE_RC(openxml_view_project_word_text(view, nullptr, &result, nullptr), OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(!result);
        openxml_view_release(view);
        openxml_doc_release(doc);
    }
    return 0;
}

} // namespace

int test_word_render_view() {
    const std::string png1 = sample_png(0x11);
    const std::string svg = sample_svg();
    const std::string docx = make_rich_docx(png1, svg);

    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    REQUIRE(!test_missing_projection_part(env));
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, docx.data(), docx.size(), nullptr, &doc), OPENXML_OK);

    // 1. Negative ABI checks on query validation.
    openxml_view_t* v1 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v1), OPENXML_OK);
    {
        using Query = openxml_word_render_query_t;
        Query q{};
        q.present_bits[0] = UINT64_C(1) << 1;
        constexpr size_t ends[] = {
            offsetof(Query, part_uri) + sizeof(Query::part_uri),
            offsetof(Query, start_block0) + sizeof(Query::start_block0),
            offsetof(Query, max_blocks) + sizeof(Query::max_blocks),
            offsetof(Query, section_index0) + sizeof(Query::section_index0),
            offsetof(Query, story_scope) + sizeof(Query::story_scope),
            offsetof(Query, include_headers_footers) + sizeof(Query::include_headers_footers),
            offsetof(Query, include_theme) + sizeof(Query::include_theme),
            offsetof(Query, resolve_theme_rgba) + sizeof(Query::resolve_theme_rgba),
            offsetof(Query, include_table_paragraphs) + sizeof(Query::include_table_paragraphs),
        };
        REQUIRE(check_render_prefix(v1, openxml_view_project_word_styles, q, ends, ends[1]));
    }
    openxml_borrow_t b1{};
    REQUIRE_RC(openxml_view_borrow(v1, &b1), OPENXML_OK);
#if !OPENXML_ENABLE_SHEET
    // Disabled projections retain their C symbols without linking the sheet domain.
    for (auto project : {openxml_view_project_sheet_layout, openxml_view_project_sheet_styles,
                         openxml_view_project_sheet_values}) {
        openxml_result_t* result = nullptr;
        REQUIRE_RC(project(v1, nullptr, &result, nullptr), OPENXML_ERR_UNSUPPORTED_REQUIRED);
        REQUIRE(!result);
    }
#endif
    {
        openxml_result_t* bad = nullptr;
        openxml_word_render_query_t q{};
        q.hdr.struct_size = sizeof(q.hdr) + sizeof(q.present_bits) - 1;
        REQUIRE_RC(openxml_view_project_word_styles(v1, &q, &bad, nullptr), OPENXML_ERR_ABI_STRUCT_MISMATCH);
        q.hdr.struct_size = sizeof(q);
        q.hdr.flags = 1;
        REQUIRE_RC(openxml_view_project_word_styles(v1, &q, &bad, nullptr), OPENXML_ERR_ABI_STRUCT_MISMATCH);
        openxml_word_render_query_init(&q);
        q.reserved_tail = 1;
        REQUIRE_RC(openxml_view_project_word_styles(v1, &q, &bad, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        q.reserved_tail = 0;
        q.present_bits[0] = UINT64_C(1) << 63;
        REQUIRE_RC(openxml_view_project_word_styles(v1, &q, &bad, nullptr), OPENXML_ERR_UNSUPPORTED_REQUIRED);
        openxml_word_render_query_init(&q);
        openxml_word_render_query_set_story(&q, 99);
        REQUIRE_RC(openxml_view_project_word_text(v1, &q, &bad, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        openxml_word_render_query_init(&q);
        openxml_word_render_query_set_section(&q, 99);
        REQUIRE_RC(openxml_view_project_word_layout(v1, &q, &bad, nullptr), OPENXML_ERR_STALE_LOCATOR);
    }

    // 2. View 1: Styles (theme colors/fonts, XOR toggle, cycle detection).
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_styles(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* sv1 = openxml_result_as_word_styles(r);
        REQUIRE(sv1 && eq(sv1->theme_name, "CorpTheme") && sv1->theme_color_count == 12);
        REQUIRE(eq(sv1->major_latin_font, "Georgia") && eq(sv1->minor_ea_font, "SimSun"));
        REQUIRE(sv1->default_font_size_pt100 == 1100 && sv1->style_count == 6);
        const auto* c4 = openxml_word_styles_theme_color_at(sv1, 4);
        REQUIRE(c4 && eq(c4->name, "accent1") && c4->base_rgba8 == 0x2B579AFFu);
        bool saw_h1 = false, saw_loop = false;
        for (uint32_t i = 0; i < sv1->style_count; ++i) {
            const auto* se = openxml_word_styles_entry_at(sv1, i);
            if (eq(se->style_id, "Heading1")) {
                saw_h1 = true;
                REQUIRE(eq(se->font_family, "Georgia") && se->font_size_pt100 == 1600);
                // BaseBold sets bold=YES, Heading1 XOR toggles bold -> NO.
                REQUIRE(se->bold == OPENXML_TRIBOOL_NO);
                REQUIRE(se->has_foreground == 1 && se->foreground_rgba8 != 0x2B579AFFu);
            } else if (eq(se->style_id, "LoopA")) {
                saw_loop = true;
                REQUIRE(se->cycle_detected == 1);
            }
        }
        REQUIRE(saw_h1 && saw_loop);
        openxml_result_release(r);
    }

    // 3. View 2: Numbering (2-level, startOverride, explicit numId=0 suppression).
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_numbering(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* nv = openxml_result_as_word_numbering(r);
        REQUIRE(nv && nv->definitions.len == 2 && nv->total_numbered == 3);
        const auto* it1 = openxml_word_numbering_item_at(nv, 1);
        const auto* it2 = openxml_word_numbering_item_at(nv, 2);
        const auto* it3 = openxml_word_numbering_item_at(nv, 3);
        const auto* it4 = openxml_word_numbering_item_at(nv, 4);
        REQUIRE(it1 && it1->numbered == 1 && eq(it1->rendered_label, "1."));
        REQUIRE(it2 && it2->numbered == 1 && it2->ilvl == 1 && eq(it2->rendered_label, "a)"));
        REQUIRE(it3 && it3->numbered == 1 && eq(it3->rendered_label, "10."));
        REQUIRE(it4 && it4->numbered == 0 && it4->suppressed == 1);
        openxml_result_release(r);
    }

    // 4. View 3: Layout (settings, A4 portrait / A3 landscape, inherited header with PAGE/NUMPAGES).
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_layout(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* lv = openxml_result_as_word_layout(r);
        REQUIRE(lv && lv->section_count == 2 && lv->even_odd_headers == 1 && lv->track_revisions == 1);
        REQUIRE(lv->default_tab_stop_pt100 == 3600 && lv->zoom_pct100k == 125000);
        const auto* s0 = openxml_word_layout_section_at(lv, 0);
        const auto* s1 = openxml_word_layout_section_at(lv, 1);
        REQUIRE(s0 && s0->landscape == 0 && s0->page_width_emu == 11906 * 635);
        REQUIRE(s1 && s1->landscape == 1 && s1->column_count == 2 && s1->different_first_page == 1);
        REQUIRE(s1->has_page_num_start == 1 && s1->page_num_start == 5);
        REQUIRE(s1->story_ref_count == 1);
        const auto* hr = openxml_word_layout_story_ref_at(lv, s1->first_story_ref);
        REQUIRE(hr && hr->inherited == 1 && hr->has_page_field == 1 && hr->has_numpages_field == 1);
        REQUIRE(contains(hr->text, "Confidential"));
        openxml_result_release(r);
    }

    // 5. View 4: Tables (gridSpan, vMerge restart/continue, shading, border, vAlign).
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_tables(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* tv = openxml_result_as_word_tables(r);
        REQUIRE(tv && tv->table_count == 1 && tv->grid_col_widths_emu.len == 2);
        const auto* tbl = openxml_word_tables_table_at(tv, 0);
        REQUIRE(tbl && tbl->row_count == 3 && tbl->col_count == 2 && eq(tbl->tbl_style, "TableGrid"));
        const auto* row0 = openxml_word_tables_row_at(tv, 0);
        REQUIRE(row0 && row0->is_header == 1 && row0->height_emu == 400 * 635);
        const auto* c0 = openxml_word_tables_cell_at(tv, 0);
        REQUIRE(c0 && c0->grid_span == 2 && c0->has_fill == 1 && c0->fill_rgba8 == 0xDDEEFFu * 256u + 0xFFu);
        REQUIRE(c0->has_border == 1 && c0->border_rgba8 == 0x334455FFu && eq(c0->text, "HeaderSpan"));
        const auto* c1 = openxml_word_tables_cell_at(tv, 1);
        const auto* c3 = openxml_word_tables_cell_at(tv, 3);
        REQUIRE(c1 && c1->v_merge == 1 && c3 && c3->v_merge == 2);
        openxml_result_release(r);
    }

    // 6. View 5: Text (windowing, UTF-8 byte spans, hyperlink, resolved runs, linked media index).
    {
        openxml_word_render_query_t q{};
        openxml_word_render_query_init(&q);
        openxml_word_render_query_set_window(&q, 0, 2);
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_text(v1, &q, &r, nullptr), OPENXML_OK);
        const auto* txv = openxml_result_as_word_text(r);
        REQUIRE(txv && txv->truncated == 1 && txv->paragraphs.len == 2);
        const auto* p0 = openxml_word_text_paragraph_at(txv, 0);
        REQUIRE(p0 && eq(p0->block_id, "10000001") && eq(p0->plain_text, "Hello Render 中文"));
        const auto* r0 = openxml_word_text_run_at(txv, p0->first_run);
        REQUIRE(r0 && r0->source_byte_offset > 0 && r0->source_byte_len > 0);
        REQUIRE(r0->foreground_rgba8 == 0x112233FFu && r0->shading_rgba8 == 0xFFF0CCFFu);
        const auto* p1 = openxml_word_text_paragraph_at(txv, 1);
        REQUIRE(p1 && p1->numbered == 1 && eq(p1->rendered_list_label, "1.") && p1->run_count == 2);
        const auto* r_link = openxml_word_text_run_at(txv, p1->first_run + 1);
        REQUIRE(r_link && eq(r_link->hyperlink_url, "https://example.org/docs"));
        openxml_result_release(r);
    }

    // 7. View 6: Fields (simple + complex + header fields).
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_fields(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* fv = openxml_result_as_word_fields(r);
        REQUIRE(fv && fv->field_count >= 4);
        bool saw_simple = false, saw_complex = false;
        for (uint32_t i = 0; i < fv->field_count; ++i) {
            const auto* f = openxml_word_fields_field_at(fv, i);
            if (!f->is_complex && eq(f->field_type, "REF")) {
                saw_simple = true;
                REQUIRE(eq(f->target_bookmark, "sec_intro") && eq(f->cached_text, "Cached Intro"));
            }
            if (f->is_complex && eq(f->field_type, "PAGEREF")) {
                saw_complex = true;
                REQUIRE(f->is_dirty == 1 && eq(f->cached_text, "3") && eq(f->target_bookmark, "sec_intro"));
            }
        }
        REQUIRE(saw_simple && saw_complex);
        openxml_result_release(r);
    }

    // 8. View 7: Bookmarks.
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_bookmarks(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* bv = openxml_result_as_word_bookmarks(r);
        REQUIRE(bv && bv->bookmark_count == 1);
        const auto* bm = openxml_word_bookmarks_bookmark_at(bv, 0);
        REQUIRE(bm && eq(bm->name, "sec_intro") && bm->has_end == 1 && bm->spans_blocks == 0);
        REQUIRE(eq(bm->text, "Hello Render 中文"));
        openxml_result_release(r);
    }

    // 9. View 8: Media + SVG + independent BlobLease surviving view/doc release.
    openxml_blob_lease_t* pinned_png_lease = nullptr;
    {
        openxml_result_t* r = nullptr;
        REQUIRE_RC(openxml_view_project_word_media(v1, nullptr, &r, nullptr), OPENXML_OK);
        const auto* mv = openxml_result_as_word_media(r);
        REQUIRE(mv && mv->item_count == 1);
        const auto* mi = openxml_word_media_item_at(mv, 0);
        REQUIRE(mi && mi->kind == OPENXML_WORD_RENDER_RESOURCE_KIND_SVG && mi->is_floating == 1);
        REQUIRE(mi->has_svg == 1 && mi->has_crop == 1 && mi->crop_l_pct100k == 10000);
        REQUIRE(mi->cx_emu == 914400 && mi->cy_emu == 457200 && mi->x_emu == 127000 && mi->y_emu == 254000);
        REQUIRE(mi->opacity_pct100k == 80000 && mi->rotation_60k == 5400000 && eq(mi->wrap_mode, "wrapSquare"));
        REQUIRE(mi->byte_size == png1.size() && mi->svg_byte_size == svg.size());
        REQUIRE_RC(openxml_word_media_acquire_blob(v1, mi, &pinned_png_lease, nullptr), OPENXML_OK);
        openxml_blob_lease_t* svg_lease = nullptr;
        REQUIRE_RC(openxml_word_media_acquire_svg_blob(v1, mi, &svg_lease, nullptr), OPENXML_OK);
        const void* sp = nullptr; uint64_t ss = 0;
        REQUIRE_RC(openxml_blob_data(svg_lease, &sp, &ss), OPENXML_OK);
        REQUIRE(ss == svg.size() && std::memcmp(sp, svg.data(), svg.size()) == 0);
        openxml_blob_release(svg_lease);
        openxml_result_release(r);
    }

    // 10. Deterministic ChangeSet invalidation with identical plain-text fingerprint:
    //     a) run color edit -> PARTS + APPEARANCE
    publish_part(doc, "word/document.xml", make_doc_xml("FF0000", "FFF0CC"));
    openxml_view_t* v2 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v2), OPENXML_OK);
    openxml_borrow_t b2{};
    REQUIRE_RC(openxml_view_borrow(v2, &b2), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t pc[4]{};
        REQUIRE_RC(openxml_view_changes(v2, &b1, &cs, pc, 4), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS && cs.reported == 1);
        REQUIRE(pc[0].kind == OPENXML_CHANGE_KIND_APPEARANCE);
    }
    // Verify v1 still reads old run color while v2 reads new run color.
    {
        openxml_result_t *r1 = nullptr, *r2 = nullptr;
        REQUIRE_RC(openxml_view_project_word_text(v1, nullptr, &r1, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_word_text(v2, nullptr, &r2, nullptr), OPENXML_OK);
        REQUIRE(openxml_word_text_run_at(openxml_result_as_word_text(r1), 0)->foreground_rgba8 == 0x112233FFu);
        REQUIRE(openxml_word_text_run_at(openxml_result_as_word_text(r2), 0)->foreground_rgba8 == 0xFF0000FFu);
        openxml_result_release(r1); openxml_result_release(r2);
    }
    //     b) shading fill edit -> PARTS + APPEARANCE
    publish_part(doc, "word/document.xml", make_doc_xml("FF0000", "AABBCC"));
    openxml_view_t* v3 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v3), OPENXML_OK);
    openxml_borrow_t b3{};
    REQUIRE_RC(openxml_view_borrow(v3, &b3), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t pc[4]{};
        REQUIRE_RC(openxml_view_changes(v3, &b2, &cs, pc, 4), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS && cs.reported == 1);
        REQUIRE(pc[0].kind == OPENXML_CHANGE_KIND_APPEARANCE);
    }
    //     c) styles.xml edit -> DOCUMENT + STYLES
    publish_part(doc, "word/styles.xml", make_styles_xml("CC0000"));
    openxml_view_t* v4 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v4), OPENXML_OK);
    openxml_borrow_t b4{};
    REQUIRE_RC(openxml_view_borrow(v4, &b4), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t pc[4]{};
        REQUIRE_RC(openxml_view_changes(v4, &b3, &cs, pc, 4), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && cs.reported == 1);
        REQUIRE(pc[0].kind == OPENXML_CHANGE_KIND_STYLES);
    }
    //     d) numbering.xml edit -> DOCUMENT + NUMBERING (v1 keeps "1.", v5 reads "i.")
    publish_part(doc, "word/numbering.xml", make_numbering_xml("lowerRoman", "%1."));
    openxml_view_t* v5 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v5), OPENXML_OK);
    openxml_borrow_t b5{};
    REQUIRE_RC(openxml_view_borrow(v5, &b5), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t pc[4]{};
        REQUIRE_RC(openxml_view_changes(v5, &b4, &cs, pc, 4), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && cs.reported == 1);
        REQUIRE(pc[0].kind == OPENXML_CHANGE_KIND_NUMBERING);
        openxml_result_t *r1 = nullptr, *r5 = nullptr;
        REQUIRE_RC(openxml_view_project_word_numbering(v1, nullptr, &r1, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_word_numbering(v5, nullptr, &r5, nullptr), OPENXML_OK);
        REQUIRE(eq(openxml_word_numbering_item_at(openxml_result_as_word_numbering(r1), 1)->rendered_label, "1."));
        REQUIRE(eq(openxml_word_numbering_item_at(openxml_result_as_word_numbering(r5), 1)->rendered_label, "i."));
        openxml_result_release(r1); openxml_result_release(r5);
    }
    //     e) theme1.xml edit -> DOCUMENT + THEME
    publish_part(doc, "word/theme/theme1.xml", make_theme_xml("RedTheme", "C62828"));
    openxml_view_t* v6 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v6), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t pc[4]{};
        REQUIRE_RC(openxml_view_changes(v6, &b5, &cs, pc, 4), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_DOCUMENT && cs.reported == 1);
        REQUIRE(pc[0].kind == OPENXML_CHANGE_KIND_THEME);
        openxml_result_t* r6 = nullptr;
        REQUIRE_RC(openxml_view_project_word_styles(v6, nullptr, &r6, nullptr), OPENXML_OK);
        const auto* c4 = openxml_word_styles_theme_color_at(openxml_result_as_word_styles(r6), 4);
        REQUIRE(c4 && c4->base_rgba8 == 0xC62828FFu);
        openxml_result_release(r6);
    }

#if !defined(__wasm__)
    // 11. 6-thread concurrent MVCC stress reading pinned v1 & latest views while publishing 8 revisions.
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
                    if (openxml_view_project_word_text(lv, nullptr, &r, nullptr) == OPENXML_OK) {
                        const auto* txv = openxml_result_as_word_text(r);
                        if (!txv || txv->paragraphs.len < 2) err.store(2);
                        if (t % 2 == 0 && openxml_word_text_run_at(txv, 0)->foreground_rgba8 != 0x112233FFu) err.store(3);
                        openxml_result_release(r);
                    } else {
                        err.store(4);
                    }
                    if (t % 2 != 0) openxml_view_release(lv);
                }
            });
        }
        for (int w = 0; w < 8; ++w) {
            publish_part(doc, "word/document.xml", make_doc_xml((w % 2 == 0) ? "00AA55" : "5500AA", "AABBCC"));
        }
        stop.store(true);
        for (auto& th : readers) th.join();
        REQUIRE(err.load() == 0);
    }
#endif

    openxml_view_release(v6);
    openxml_view_release(v5);
    openxml_view_release(v4);
    openxml_view_release(v3);
    openxml_view_release(v2);
    openxml_view_release(v1);
    openxml_doc_release(doc);

    // Pinned BlobLease must still deliver the exact original PNG bytes after view & doc release.
    {
        const void* ptr = nullptr; uint64_t sz = 0;
        REQUIRE_RC(openxml_blob_data(pinned_png_lease, &ptr, &sz), OPENXML_OK);
        REQUIRE(sz == png1.size() && std::memcmp(ptr, png1.data(), png1.size()) == 0);
        openxml_blob_release(pinned_png_lease);
    }

    for (uint32_t acct = 0; acct < 7; ++acct) {
        uint64_t used = 0, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, acct, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0);
    }
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}
