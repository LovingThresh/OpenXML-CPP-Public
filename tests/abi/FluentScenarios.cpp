/// @file FluentScenarios.cpp
/// @brief Migrated cross-format v4 Fluent behavioral scenarios and distilled pilot workflows.

#include <openxml/fluent/Fluent.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr)                                                                               \
    do {                                                                                            \
        if (!(expr)) {                                                                              \
            std::fprintf(stderr, "FluentScenarios:%d: FAILED: %s\n", __LINE__, #expr);            \
            return 1;                                                                               \
        }                                                                                           \
    } while (0)

#define REQUIRE_OK(expr)                                                                            \
    do {                                                                                            \
        const auto _ox_r = (expr);                                                                  \
        if (!_ox_r.has_value()) {                                                                   \
            std::fprintf(stderr, "FluentScenarios:%d: FAILED rc=%d path=%s: %s\n", __LINE__,      \
                         _ox_r.error().code, _ox_r.error().detail.path.c_str(), #expr);             \
            return 1;                                                                               \
        }                                                                                           \
    } while (0)

namespace {

using namespace openxml::fluent;

uint32_t crc32_ieee(const uint8_t* data, std::size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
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
        out.push_back(static_cast<char>(v & 0xFFu));
        out.push_back(static_cast<char>((v >> 8) & 0xFFu));
    };
    auto put32 = [&](uint32_t v) {
        out.push_back(static_cast<char>(v & 0xFFu));
        out.push_back(static_cast<char>((v >> 8) & 0xFFu));
        out.push_back(static_cast<char>((v >> 16) & 0xFFu));
        out.push_back(static_cast<char>((v >> 24) & 0xFFu));
    };
    for (const auto& e : entries) {
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size())); put16(0);
        out.append(e.name); out.append(e.data);
    }
    const uint32_t cd_start = static_cast<uint32_t>(out.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        put32(0x02014b50u); put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(static_cast<uint32_t>(e.data.size())); put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size())); put16(0); put16(0); put16(0); put16(0); put32(0);
        put32(offsets[i]); out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054b50u); put16(0); put16(0);
    put16(static_cast<uint16_t>(entries.size())); put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size); put32(cd_start); put16(0);
    return out;
}

std::span<const uint8_t> as_bytes(const std::string& s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

std::vector<uint8_t> tiny_png() {
    static constexpr uint8_t kPng[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
        0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
        0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53, 0xDE, 0x00, 0x00, 0x00,
        0x0C, 0x49, 0x44, 0x41, 0x54, 0x08, 0xD7, 0x63, 0xF8, 0xCF, 0xC0, 0x00,
        0x00, 0x03, 0x01, 0x01, 0x00, 0x18, 0xDD, 0x8D, 0xB0, 0x00, 0x00, 0x00,
        0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
    };
    return {std::begin(kPng), std::end(kPng)};
}

std::string make_docx_zip(std::string_view body_xml, bool with_opaque = false) {
    std::vector<ZipEntry> entries{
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
         std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                     R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)") +
             std::string(body_xml) + R"(<w:sectPr/></w:body></w:document>)"},
    };
    if (with_opaque) {
        entries[0].data =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Default Extension="bin" ContentType="application/octet-stream"/>)"
            R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
            R"(</Types>)";
        entries.push_back({"customXml/opaque.bin", std::string("OPAQUE_BIN_\x00\x01\xFE\xFF_END", 19)});
    }
    return build_zip(entries);
}

std::string make_xlsx_zip(bool with_opaque = false) {
    std::vector<ZipEntry> entries{
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
         R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
         R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
         R"(</Relationships>)"},
        {"xl/workbook.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
         R"(<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)"},
        {"xl/_rels/workbook.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
         R"(</Relationships>)"},
        {"xl/worksheets/sheet1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheetData/></worksheet>)"},
        {"xl/styles.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
         R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
         R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
         R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
         R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellXfs></styleSheet>)"},
    };
    if (with_opaque) {
        entries[0].data =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Default Extension="bin" ContentType="application/octet-stream"/>)"
            R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
            R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
            R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
            R"(</Types>)";
        entries.push_back({"customXml/opaque.bin", std::string("XLSX_OPAQUE_\x00\xAB\xCD", 15)});
    }
    return build_zip(entries);
}

std::string make_pptx_zip(bool with_opaque = false) {
    std::vector<ZipEntry> entries{
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
         R"(<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)"
         R"(<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
         R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
         R"(<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
         R"(<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>)"
         R"(<p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst>)"
         R"(<p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>)"
         R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/slideMasters/slideMaster1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
         R"(<p:cSld name="Office Master"><p:bg><p:bgPr><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>)"
         R"(<p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>)"
         R"(<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>)"
         R"(<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst></p:sldMaster>)"},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/slideLayouts/slideLayout1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">)"
         R"(<p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/theme/theme1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme">)"
         R"(<a:themeElements><a:clrScheme name="Office">)"
         R"(<a:dk1><a:srgbClr val="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>)"
         R"(<a:dk2><a:srgbClr val="44546A"/></a:dk2><a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>)"
         R"(<a:accent1><a:srgbClr val="4472C4"/></a:accent1><a:accent2><a:srgbClr val="ED7D31"/></a:accent2>)"
         R"(<a:accent3><a:srgbClr val="A5A5A5"/></a:accent3><a:accent4><a:srgbClr val="FFC000"/></a:accent4>)"
         R"(<a:accent5><a:srgbClr val="5B9BD5"/></a:accent5><a:accent6><a:srgbClr val="70AD47"/></a:accent6>)"
         R"(<a:hlink><a:srgbClr val="0563C1"/></a:hlink><a:folHlink><a:srgbClr val="954F72"/></a:folHlink>)"
         R"(</a:clrScheme><a:fontScheme name="Office">)"
         R"(<a:majorFont><a:latin typeface="Calibri Light"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont>)"
         R"(<a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont>)"
         R"(</a:fontScheme><a:fmtScheme name="Office">)"
         R"(<a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>)"
         R"(<a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>)"
         R"(<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>)"
         R"(<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>)"
         R"(</a:fmtScheme></a:themeElements></a:theme>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
         R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
         R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Title"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr>)"
         R"(<p:spPr><a:xfrm><a:off x="100" y="200"/><a:ext cx="3000" cy="1000"/></a:xfrm></p:spPr>)"
         R"(<p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr sz="2400" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill></a:rPr><a:t>Initial Slide</a:t></a:r></a:p></p:txBody></p:sp>)"
         R"(</p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)"
         R"(</Relationships>)"},
    };
    if (with_opaque) {
        entries[0].data =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Default Extension="bin" ContentType="application/octet-stream"/>)"
            R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
            R"(<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)"
            R"(<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
            R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
            R"(<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)"
            R"(</Types>)";
        entries.push_back({"customXml/opaque.bin", std::string("PPTX_OPAQUE_\x00\x55\xAA", 15)});
    }
    return build_zip(entries);
}

#if OPENXML_ENABLE_DECK
int test_ppt_geometry_text_roundtrip() {
    auto env = unwrap(Env::create());
    const auto pptx = make_pptx_zip();
    auto doc = unwrap(env.open_zip(as_bytes(pptx)));

    REQUIRE_OK(doc.package().set_core_properties("Consumer Deck", {}, "Dev-3"));
    REQUIRE_OK(doc.deck().set_slide_size(9144000, 5486400));
    REQUIRE_OK(doc.deck().add_shape("slide:0", "roundRect",
                                    make_bounds_emu(914400, 1097280, 5486400, 2286000),
                                    "HeroCard", "Q4 Revenue"));
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        auto properties = unwrap(reopened.package().get_core_properties(view));
        REQUIRE(properties.pool().find("Consumer Deck") != std::string_view::npos);
        auto slide_info = unwrap(reopened.deck().inspect_slide(view, "slide:0"));
        REQUIRE(slide_info.pool().find("HeroCard") != std::string_view::npos);
        openxml_deck_render_query_t dq{};
        dq.hdr.struct_size = static_cast<uint32_t>(sizeof(dq));
        dq.slide_index0 = 0;
        dq.present_bits[0] = UINT64_C(1) << 1;
        auto rendered_slide = unwrap(view.project_deck_slide(dq));
        REQUIRE(rendered_slide.as_deck_slide() != nullptr);
        REQUIRE(unwrap(reopened.validate()).no_regressions());
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_ppt_builders_update_and_inspect() {
    auto env = unwrap(Env::create());
    const auto pptx = make_pptx_zip();
    auto doc = unwrap(env.open_zip(as_bytes(pptx)));

    REQUIRE_OK(doc.deck().add_slide("blank"));
    REQUIRE_OK(doc.deck().add_text_box("slide:1", make_bounds_emu(457200, 457200, 4000000, 900000),
                                       "OLD_METRIC", "MetricBox"));
    REQUIRE_OK(doc.deck().add_table("slide:1", make_bounds_emu(457200, 1500000, 5000000, 1800000),
                                    {{"Region", "Rev"}, {"APAC", "42M"}}));
    REQUIRE_OK(doc.deck().replace_text("OLD_METRIC", "NEW_METRIC", "slide:1"));

    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        const auto txt = unwrap(reopened.deck().read_text(view, "slide:1"));
        REQUIRE(txt.pool().find("NEW_METRIC") != std::string_view::npos);
        REQUIRE(txt.pool().find("APAC") != std::string_view::npos);
        REQUIRE(txt.pool().find("OLD_METRIC") == std::string_view::npos);
        REQUIRE(unwrap(reopened.deck().inspect_slide(view, "slide:1")).node_count() > 0);
        REQUIRE(unwrap(reopened.validate()).no_regressions());
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}
#endif

#if OPENXML_ENABLE_WORD
int test_common_values_image_and_validate() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(R"(<w:p><w:r><w:t>Contract for {{CLIENT}}</w:t></w:r></w:p>)");
    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    const auto png = tiny_png();
    REQUIRE_OK(doc.package().add_image_resource(png, "image/png", "logo.png"));
    REQUIRE_OK(doc.word().add_paragraph("Embedded resource ready"));

    auto saved = unwrap(doc.save_zip());
    REQUIRE_OK(env.validate_package(saved.bytes()));
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    REQUIRE(unwrap(reopened.validate()).no_regressions());
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_word_headings_bookmarks_roundtrip() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(
        R"(<w:p><w:bookmarkStart w:id="1" w:name="ClauseAnchor"/><w:r><w:t>Anchored clause</w:t></w:r><w:bookmarkEnd w:id="1"/></w:p>)");
    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    REQUIRE_OK(doc.word().add_heading(1, "Section One"));
    REQUIRE_OK(doc.word().add_heading(2, "Section Two"));
    REQUIRE_OK(doc.word().add_paragraph("Following body text"));

    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        auto bm = unwrap(view.project_word_bookmarks());
        REQUIRE(bm.as_word_bookmarks() != nullptr);
        REQUIRE(bm.as_word_bookmarks()->bookmarks.len >= 1);
        auto txt = unwrap(reopened.word().inspect_text(view));
        REQUIRE(txt.pool().find("Section One") != std::string_view::npos);
        REQUIRE(txt.pool().find("Section Two") != std::string_view::npos);
        REQUIRE(unwrap(reopened.validate()).no_regressions());
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}
#endif

int test_precancelled_save_preserves_bytes_all_formats() {
    auto env = unwrap(Env::create());
    const auto tmp = std::filesystem::temp_directory_path() / "ox_v4_precancelled_sentinel.bin";
    const auto tmp_u8 = detail::path_to_utf8(tmp);
    const std::string sentinel = "UNCHANGED_SENTINEL_BYTES";
    REQUIRE_OK(detail::write_file_bytes(tmp_u8, as_bytes(sentinel)));

    auto cancel = unwrap(env.create_cancel_token());
    REQUIRE_OK(cancel.cancel());

    auto check_format = [&](const char* label, const std::string& zip_bytes, auto edit_fn) -> int {
        auto doc_r = env.open_zip(as_bytes(zip_bytes));
        if (!doc_r) { std::fprintf(stderr, "  %s open_zip rc=%d\n", label, doc_r.error().code); return 1; }
        auto doc = std::move(*doc_r);
        auto cancelled_mem = doc.save_zip(&cancel);
        REQUIRE(!cancelled_mem && cancelled_mem.error().is_cancelled());
        auto cancelled_file = doc.save_zip_file(tmp_u8, &cancel);
        REQUIRE(!cancelled_file && cancelled_file.error().is_cancelled());
        auto disk = unwrap(detail::read_file_bytes(tmp_u8));
        REQUIRE(std::string(reinterpret_cast<const char*>(disk.data()), disk.size()) == sentinel);

        auto op_r = doc.part("customXml/opaque.bin");
        if (!op_r) { std::fprintf(stderr, "  %s part rc=%d\n", label, op_r.error().code); return 1; }
        const auto orig_opaque = op_r->to_string();
        REQUIRE(!orig_opaque.empty());
        if (edit_fn(doc) != 0) { std::fprintf(stderr, "  %s edit_fn failed\n", label); return 1; }
        auto saved_r = doc.save_zip();
        if (!saved_r) { std::fprintf(stderr, "  %s save_zip rc=%d\n", label, saved_r.error().code); return 1; }
        auto reopened_r = env.open_zip(saved_r->bytes());
        if (!reopened_r) { std::fprintf(stderr, "  %s reopen rc=%d\n", label, reopened_r.error().code); return 1; }
        auto after_r = reopened_r->part("customXml/opaque.bin");
        if (!after_r) { std::fprintf(stderr, "  %s after part rc=%d\n", label, after_r.error().code); return 1; }
        REQUIRE(after_r->to_string() == orig_opaque);
        auto val_r = reopened_r->validate();
        if (!val_r) { std::fprintf(stderr, "  %s validate rc=%d\n", label, val_r.error().code); return 1; }
        REQUIRE(val_r->no_regressions());
        return 0;
    };

#if OPENXML_ENABLE_WORD
    if (check_format("docx", make_docx_zip(R"(<w:p><w:r><w:t>OLD_TOKEN</w:t></w:r></w:p>)", true),
                     [](Document& d) { return d.word().replace_text("OLD_TOKEN", "NEW_TOKEN").has_value() ? 0 : 1; }) != 0) {
        return 1;
    }
#endif
#if OPENXML_ENABLE_SHEET
    if (check_format("xlsx", make_xlsx_zip(true), [](Document& d) {
            const std::array<openxml_cell_value_t, 1> v{CellValue::text("Updated")};
            return d.sheet().matrix("Sheet1").anchor("A1").cells(1, 1, v).exec().has_value() ? 0 : 1;
        }) != 0) {
        return 1;
    }
#endif
#if OPENXML_ENABLE_DECK
    if (check_format("pptx", make_pptx_zip(true), [](Document& d) {
            return d.deck().replace_text("Initial Slide", "Updated Slide", "slide:0").has_value() ? 0 : 1;
        }) != 0) {
        return 1;
    }
#endif

    std::error_code ec;
    std::filesystem::remove(tmp, ec);
    cancel.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

uint64_t dummy_write(void*, const void*, uint64_t) { return 0; }
uint32_t dummy_commit(void*) { return OPENXML_PUBLISH_OUTCOME_PUBLISHED; }

int test_contract_hardening_options_and_orphans() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(R"(<w:p><w:r><w:t>Hardening baseline</w:t></w:r></w:p>)", true);

    // Unsupported/invalid open options must reject explicitly.
    openxml_open_options_t bad_opts{};
    bad_opts.hdr.struct_size = 4; // intentionally malformed struct_size
    auto bad_open = env.open_zip_ex(as_bytes(docx), bad_opts);
    REQUIRE(!bad_open && bad_open.error().is_invalid_argument());

    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    const auto rev0 = unwrap(doc.revision());

    // Invalid stream callback combinations must fail explicitly without advancing revision.
    {
        auto tx = unwrap(doc.begin_tx());
        REQUIRE_OK(doc.word(&tx).add_paragraph("Pending"));
        openxml_publish_key_t key{};
        key.principal_id = to_str("hardening");
        key.session_epoch = 1;
        key.client_idempotency_key = to_str("h-1");
        auto stage = unwrap(tx.stage(OPENXML_STAGE_FORMAT_ZIP, key));
        auto null_write = stage.finalize_stream(nullptr, nullptr, nullptr, nullptr);
        REQUIRE(!null_write && null_write.error().is_invalid_argument());
        auto missing_abort = stage.finalize_stream(nullptr, dummy_write, dummy_commit, nullptr);
        REQUIRE(!missing_abort && missing_abort.error().is_invalid_argument());
        stage.reset();
        tx.reset();
    }
    REQUIRE(unwrap(doc.revision()) == rev0);

    // Unmaterialized orphan/custom part must appear in list_parts and survive round-trip byte-exact.
    const auto orig_opaque = unwrap(doc.part("customXml/opaque.bin")).to_string();
    {
        auto view = unwrap(doc.acquire_view());
        const auto parts = unwrap(doc.package().list_parts(view, "customXml/"));
        REQUIRE(parts.pool().find("customXml/opaque.bin") != std::string_view::npos);
    }
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    REQUIRE(unwrap(reopened.part("customXml/opaque.bin")).to_string() == orig_opaque);

    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE(env.destroy().has_value());
    return 0;
}

int test_package_lifecycle_memory_and_core_props() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(R"(<w:p><w:r><w:t>Lifecycle</w:t></w:r></w:p>)");
    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    REQUIRE_OK(doc.package().set_core_properties("V4 Title", "V4 Subject", "V4 Author"));
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        const auto props = unwrap(reopened.package().get_core_properties(view));
        REQUIRE(props.pool().find("V4 Title") != std::string_view::npos);
        REQUIRE(props.pool().find("V4 Author") != std::string_view::npos);
    }
    REQUIRE_OK(reopened.package().set_core_properties("Updated Title", {}, "Updated Author"));
    {
        auto view = unwrap(reopened.acquire_view());
        const auto props = unwrap(reopened.package().get_core_properties(view));
        REQUIRE(props.pool().find("Updated Title") != std::string_view::npos);
        REQUIRE(props.pool().find("Updated Author") != std::string_view::npos);
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE_OK(env.destroy());
    REQUIRE(Env::can_unload());
    return 0;
}

#if OPENXML_ENABLE_WORD
int test_pilot_word_contract_upgrade() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(
        R"(<w:p><w:r><w:t>Master Service Agreement</w:t></w:r></w:p>)"
        R"(<w:p><w:r><w:t>Party A: {{party_a}} | Effective Date: {{effective_date}}</w:t></w:r></w:p>)"
        R"(<w:p><w:r><w:t>Clause 1 (Scope): Standard delivery under SLA tier Silver.</w:t></w:r></w:p>)");
    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    {
        auto tx = unwrap(doc.begin_tx());
        REQUIRE_OK(doc.word(&tx).replace_text("{{party_a}}", "Contoso Cloud Ltd."));
        REQUIRE_OK(doc.word(&tx).replace_text("{{effective_date}}", "2026-12-26"));
        REQUIRE_OK(doc.word(&tx).replace_text("SLA tier Silver", "SLA tier Gold"));
        REQUIRE_OK(doc.word(&tx).add_table({{"Milestone", "Fee"}, {"M0", "10,000 USD"}}));
        REQUIRE_OK(doc.word(&tx).insert_table_rows("table:0", 1, 1));
        REQUIRE_OK(doc.word(&tx).add_footnote(
            "Clause 1 (Scope): Standard delivery under SLA tier Gold.", "Approved by Legal Ops."));
        REQUIRE_OK(doc.package(&tx).set_core_properties("Master Service Agreement", {}, "Legal Ops Pilot"));
        REQUIRE_OK(tx.commit());
        tx.reset();
    }
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        const auto txt = unwrap(reopened.word().inspect_text(view));
        REQUIRE(txt.pool().find("Contoso Cloud Ltd.") != std::string_view::npos);
        REQUIRE(txt.pool().find("SLA tier Gold") != std::string_view::npos);
        REQUIRE(unwrap(reopened.validate()).no_regressions());
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE_OK(env.destroy());
    return 0;
}

int test_pilot_word_agent_roundtrip() {
    auto env = unwrap(Env::create());
    const auto docx = make_docx_zip(
        R"(<w:p><w:r><w:t>Weekly Report</w:t></w:r></w:p>)"
        R"(<w:p><w:r><w:t>Project status: On Track</w:t></w:r></w:p>)");
    auto doc = unwrap(env.open_zip(as_bytes(docx)));
    REQUIRE_OK(doc.word().add_comment("p:1", "Confirm wording with marketing.", "Reviewer"));
    REQUIRE_OK(doc.word().add_footnote("Project status: On Track", "Metrics refreshed today."));

    {
        auto tx = unwrap(doc.begin_tx());
        REQUIRE_OK(doc.word(&tx).replace_text("On Track", "[agent-updated] On Track"));
        REQUIRE_OK(tx.commit());
        tx.reset();
    }
    auto saved = unwrap(doc.save_zip());
    auto reopened = unwrap(env.open_zip(saved.bytes()));
    {
        auto view = unwrap(reopened.acquire_view());
        const auto txt = unwrap(reopened.word().inspect_text(view));
        REQUIRE(txt.pool().find("[agent-updated] On Track") != std::string_view::npos);
        REQUIRE(unwrap(reopened.part("word/comments.xml")).to_string().find("Confirm wording") != std::string_view::npos);
        REQUIRE(unwrap(reopened.part("word/footnotes.xml")).to_string().find("Metrics refreshed") != std::string_view::npos);
        REQUIRE(unwrap(reopened.validate()).no_regressions());
    }
    saved.reset();
    reopened.reset();
    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE_OK(env.destroy());
    return 0;
}
#endif

#if OPENXML_ENABLE_SHEET
int test_pilot_excel_form_intake() {
    auto env = unwrap(Env::create());
    const auto xlsx = make_xlsx_zip();
    auto doc = unwrap(env.open_zip(as_bytes(xlsx)));

    const std::array<openxml_cell_value_t, 16> rows{
        CellValue::text("Department"), CellValue::text("CostCenter"), CellValue::text("Requested"), CellValue::text("Approved"),
        CellValue::text("Platform"), CellValue::text("CC-101"), CellValue::number(12500.0), CellValue::number(12000.0),
        CellValue::text("WordDomain"), CellValue::text("CC-204"), CellValue::number(8400.0), CellValue::number(8400.0),
        CellValue::text("QualityGate"), CellValue::text("CC-309"), CellValue::number(6200.0), CellValue::number(6200.0),
    };
    REQUIRE(unwrap(doc.sheet().matrix("Sheet1").anchor("A1").cells(4, 4, rows).exec()).processed == 16);
    REQUIRE_OK(doc.sheet().set_formula("Sheet1", "C5", "SUM(C2:C4)"));
    REQUIRE_OK(doc.sheet().set_formula("Sheet1", "D5", "SUM(D2:D4)"));
    REQUIRE_OK(doc.sheet().calculate("Sheet1"));
    REQUIRE(unwrap(doc.validate()).no_regressions());

    const auto dir = std::filesystem::temp_directory_path() / "ox_v4_pilot_intake";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    REQUIRE(!ec);
    const auto tmp = dir / "intake.xlsx";
    const auto tmp_u8 = detail::path_to_utf8(tmp);
    REQUIRE_OK(detail::write_file_bytes(tmp_u8, as_bytes("original")));
    // A rename replaces the directory entry. Truncating in place also changes this link.
    const auto original = dir / "original.xlsx";
    std::filesystem::create_hard_link(tmp, original, ec);
    const bool linked = !ec;
    auto bad_path = doc.save_zip_file(tmp_u8 + std::string("\0ignored", 8));
    REQUIRE(!bad_path);
    REQUIRE(unwrap(detail::read_file_bytes(tmp_u8)).size() == 8);
    REQUIRE_OK(doc.save_zip_file(tmp_u8));
    if (linked) {
        const auto bytes = unwrap(detail::read_file_bytes(detail::path_to_utf8(original)));
        REQUIRE(std::string(bytes.begin(), bytes.end()) == "original");
        REQUIRE(std::filesystem::remove(original, ec));
    }
    const auto occupied = dir / "occupied.xlsx";
    REQUIRE(std::filesystem::create_directory(occupied, ec));
    auto failed = doc.save_zip_file(detail::path_to_utf8(occupied));
    REQUIRE(!failed && failed.error().code == OPENXML_ERR_PUBLISH_IO);
    REQUIRE(std::filesystem::remove(occupied, ec));
    for (const auto& entry : std::filesystem::directory_iterator(dir)) REQUIRE(entry.path() == tmp);

    uint64_t row_count = 0;
    {
        auto reader = unwrap(SheetStreamReader::open(env, tmp_u8));
        while (true) {
            auto step = unwrap(reader.next_row());
            if (openxml_stream_is_eof(OPENXML_OK, step.first)) break;
            if (openxml_stream_is_row(OPENXML_OK, step.first)) ++row_count;
        }
    }
    REQUIRE(std::filesystem::remove(tmp, ec));
    REQUIRE(std::filesystem::remove(dir, ec));
    REQUIRE(row_count == 5);

    doc.reset();
    REQUIRE(env.all_budgets_zero());
    REQUIRE_OK(env.destroy());
    return 0;
}
#endif

} // namespace

int main() {
    try {
#define RUN_SCENARIO(fn) do { std::fprintf(stderr, "-> %s\n", #fn); if (fn() != 0) return 1; } while (0)
#if OPENXML_ENABLE_DECK
    RUN_SCENARIO(test_ppt_geometry_text_roundtrip);
    RUN_SCENARIO(test_ppt_builders_update_and_inspect);
#endif
#if OPENXML_ENABLE_WORD
    RUN_SCENARIO(test_common_values_image_and_validate);
    RUN_SCENARIO(test_word_headings_bookmarks_roundtrip);
#endif
    RUN_SCENARIO(test_precancelled_save_preserves_bytes_all_formats);
    RUN_SCENARIO(test_contract_hardening_options_and_orphans);
    RUN_SCENARIO(test_package_lifecycle_memory_and_core_props);
#if OPENXML_ENABLE_WORD
    RUN_SCENARIO(test_pilot_word_contract_upgrade);
    RUN_SCENARIO(test_pilot_word_agent_roundtrip);
#endif
#if OPENXML_ENABLE_SHEET
    RUN_SCENARIO(test_pilot_excel_form_intake);
#endif
#undef RUN_SCENARIO
    std::printf("FluentScenarios: all checks passed\n");
    return 0;
    } catch (const Exception& ex) {
        std::fprintf(stderr, "FluentScenarios EXCEPTION: %s (code=%d path=%s)\n",
                     ex.what(), ex.error().code, ex.error().detail.path.c_str());
        return 2;
    }
}
