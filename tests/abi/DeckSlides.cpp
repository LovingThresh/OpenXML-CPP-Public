/**
 * @file DeckSlides.cpp
 * @brief Regression tests for presentation slide lifecycle, layout/theme/slide inspection,
 *        shared media preservation, atomic rollback, cross-deck import, and L3 protocol parity.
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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_slides:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_slides:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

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

// 1x1 PNG bytes
std::string sample_png() {
    static constexpr uint8_t kPng[] = {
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
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
}

std::string make_pptx(std::string_view slide1_text = "Slide One Title", bool with_media_and_notes = true) {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Default Extension="png" ContentType="image/png"/>)"
        R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
        R"(<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)"
        R"(<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
        R"(<Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
        R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
        R"(<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)"
        + std::string(with_media_and_notes
            ? R"(<Override PartName="/ppt/notesSlides/notesSlide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml"/>)"
              R"(<Override PartName="/ppt/comments/comment1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.comments+xml"/>)"
              R"(<Override PartName="/ppt/commentAuthors.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.commentAuthors+xml"/>)"
            : "")
        + R"(</Types>)";

    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>)"
        R"(</Relationships>)";

    const std::string pres =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>)"
        R"(<p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst>)"
        R"(<p:sldSz cx="12192000" cy="6858000"/>)"
        R"(<p:notesSz cx="6858000" cy="9144000"/>)"
        R"(</p:presentation>)";

    const std::string pres_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>)"
        R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>)"
        + std::string(with_media_and_notes
            ? R"(<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/commentAuthors" Target="commentAuthors.xml"/>)"
            : "")
        + R"(</Relationships>)";

    const std::string master =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:cSld name="Office Master">)"
        R"(<p:bg><p:bgPr><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>)"
        R"(<p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree>)"
        R"(</p:cSld>)"
        R"(<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>)"
        R"(<p:sldLayoutIdLst>)"
        R"(<p:sldLayoutId id="2147483649" r:id="rId1"/>)"
        R"(<p:sldLayoutId id="2147483650" r:id="rId2"/>)"
        R"(</p:sldLayoutIdLst>)"
        R"(<p:txStyles><p:titleStyle><a:lvl1pPr><a:defRPr sz="4400" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill><a:latin typeface="Calibri"/></a:defRPr></a:lvl1pPr></p:titleStyle></p:txStyles>)"
        R"(</p:sldMaster>)";

    const std::string master_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/>)"
        R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>)"
        R"(</Relationships>)";

    const std::string lay1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title">)"
        R"(<p:cSld name="Title Slide"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
        R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr/><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x="838200" y="2130425"/><a:ext cx="10515600" cy="1470025"/></a:xfrm></p:spPr></p:sp>)"
        R"(</p:spTree></p:cSld></p:sldLayout>)";

    const std::string lay2 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank">)"
        R"(<p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)";

    const std::string lay_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>)"
        R"(</Relationships>)";

    const std::string theme =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme">)"
        R"(<a:themeElements>)"
        R"(<a:clrScheme name="Office">)"
        R"(<a:dk1><a:srgbClr val="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>)"
        R"(<a:dk2><a:srgbClr val="44546A"/></a:dk2><a:lt2><a:srgbClr val="E7E6E6"/></a:lt2>)"
        R"(<a:accent1><a:srgbClr val="4472C4"/></a:accent1><a:accent2><a:srgbClr val="ED7D31"/></a:accent2>)"
        R"(<a:accent3><a:srgbClr val="A5A5A5"/></a:accent3><a:accent4><a:srgbClr val="FFC000"/></a:accent4>)"
        R"(<a:accent5><a:srgbClr val="5B9BD5"/></a:accent5><a:accent6><a:srgbClr val="70AD47"/></a:accent6>)"
        R"(<a:hlink><a:srgbClr val="0563C1"/></a:hlink><a:folHlink><a:srgbClr val="954F72"/></a:folHlink>)"
        R"(</a:clrScheme>)"
        R"(<a:fontScheme name="Office">)"
        R"(<a:majorFont><a:latin typeface="Calibri Light"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont>)"
        R"(<a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont>)"
        R"(</a:fontScheme>)"
        R"(<a:fmtScheme name="Office">)"
        R"(<a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>)"
        R"(<a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>)"
        R"(<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>)"
        R"(<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>)"
        R"(</a:fmtScheme>)"
        R"(</a:themeElements></a:theme>)";

    std::string s1 =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
        R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Title Box"/><p:cNvSpPr/><p:nvPr><p:ph type="title"/></p:nvPr></p:nvSpPr>)"
        R"(<p:spPr><a:xfrm><a:off x="100" y="200"/><a:ext cx="3000" cy="1000"/></a:xfrm><a:solidFill><a:srgbClr val="ABCDEF"/></a:solidFill></p:spPr>)"
        R"(<p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:pPr algn="ctr"/><a:r><a:rPr sz="2400" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill><a:latin typeface="Arial"/></a:rPr><a:t>)";
    s1.append(slide1_text);
    s1 += R"(</a:t></a:r></a:p></p:txBody></p:sp>)";
    if (with_media_and_notes) {
        s1 += R"(<p:pic><p:nvPicPr><p:cNvPr id="3" name="Logo"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr>)"
              R"(<p:blipFill><a:blip r:embed="rId2"/></p:blipFill>)"
              R"(<p:spPr><a:xfrm><a:off x="500" y="600"/><a:ext cx="1200" cy="800"/></a:xfrm></p:spPr></p:pic>)";
    }
    s1 += R"(</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>)"
          R"(<p:transition spd="fast" advClick="1" advTm="2500"><p:fade/></p:transition>)"
          R"(<p:timing><p:tnLst><p:par><p:cTn id="5" presetClass="entr" presetID="10" nodeType="clickEffect" dur="500"/>)"
          R"(<p:tgtEl><p:spTgt spid="2"/></p:tgtEl></p:par></p:tnLst></p:timing></p:sld>)";

    const std::string s1_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)"
        + std::string(with_media_and_notes
            ? R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="../media/image1.png"/>)"
              R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesSlide" Target="../notesSlides/notesSlide1.xml"/>)"
              R"(<Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments" Target="../comments/comment1.xml"/>)"
            : "")
        + R"(</Relationships>)";

    std::vector<ZipEntry> entries = {
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"ppt/presentation.xml", pres},
        {"ppt/_rels/presentation.xml.rels", pres_rels},
        {"ppt/slideMasters/slideMaster1.xml", master},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels", master_rels},
        {"ppt/slideLayouts/slideLayout1.xml", lay1},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels", lay_rels},
        {"ppt/slideLayouts/slideLayout2.xml", lay2},
        {"ppt/slideLayouts/_rels/slideLayout2.xml.rels", lay_rels},
        {"ppt/theme/theme1.xml", theme},
        {"ppt/slides/slide1.xml", s1},
        {"ppt/slides/_rels/slide1.xml.rels", s1_rels},
    };
    if (with_media_and_notes) {
        const std::string notes =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<p:notes xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
            R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/>)"
            R"(<p:sp><p:nvSpPr><p:cNvPr id="2" name="Notes Placeholder"/><p:cNvSpPr/><p:nvPr><p:ph type="body" idx="1"/></p:nvPr></p:nvSpPr><p:spPr/>)"
            R"(<p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Speaker note for slide 1</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:notes>)";
        const std::string notes_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="../slides/slide1.xml"/>)"
            R"(</Relationships>)";
        const std::string authors =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<p:cmAuthorLst xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
            R"(<p:cmAuthor id="1" name="Alice Reviewer" initials="AR" lastIdx="1" clrIdx="0"/>)"
            R"(</p:cmAuthorLst>)";
        const std::string comments =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<p:cmLst xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
            R"(<p:cm authorId="1" dt="2026-12-23T10:00:00.000" idx="1"><p:pos x="120" y="240"/><p:text>Tighten headline</p:text></p:cm>)"
            R"(</p:cmLst>)";
        entries.push_back({"ppt/media/image1.png", sample_png()});
        entries.push_back({"ppt/notesSlides/notesSlide1.xml", notes});
        entries.push_back({"ppt/notesSlides/_rels/notesSlide1.xml.rels", notes_rels});
        entries.push_back({"ppt/commentAuthors.xml", authors});
        entries.push_back({"ppt/comments/comment1.xml", comments});
    }
    return build_zip(entries);
}

openxml_doc_t* open_pptx(openxml_env_t* env, const std::string& bytes) {
    openxml_doc_t* doc = nullptr;
    if (openxml_doc_open_zip(env, bytes.data(), bytes.size(), nullptr, &doc) != OPENXML_OK) return nullptr;
    return doc;
}

std::string read_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view = nullptr;
    if (openxml_view_acquire(doc, &view) != OPENXML_OK) return {};
    openxml_blob_lease_t* lease = nullptr;
    const openxml_str_t u = str(uri);
    std::string out;
    if (openxml_view_part(view, &u, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    openxml_view_release(view);
    return out;
}

std::string save_pptx(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease = nullptr;
    std::string out;
    if (openxml_doc_save_zip(doc, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr) {
            out.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    return out;
}

struct TreeBuilder {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t add_int_root(int64_t v) {
        openxml_value_node_t n{};
        n.kind = OPENXML_VALUE_KIND_INTEGER;
        n.parent_idx = UINT32_MAX;
        n.integer_value = v;
        nodes.push_back(n);
        return 0;
    }
    uint32_t add_arr_root(const std::vector<int64_t>& vals) {
        openxml_value_node_t root{};
        root.kind = OPENXML_VALUE_KIND_ARRAY;
        root.parent_idx = UINT32_MAX;
        nodes.push_back(root);
        for (int64_t v : vals) {
            openxml_value_node_t n{};
            n.kind = OPENXML_VALUE_KIND_INTEGER;
            n.parent_idx = 0;
            n.integer_value = v;
            nodes.push_back(n);
        }
        return 0;
    }
    uint32_t add_obj_kv_int(std::string_view key, int64_t v) {
        openxml_value_node_t root{};
        root.kind = OPENXML_VALUE_KIND_OBJECT;
        root.parent_idx = UINT32_MAX;
        nodes.push_back(root);
        openxml_value_node_t n{};
        n.kind = OPENXML_VALUE_KIND_INTEGER;
        n.parent_idx = 0;
        n.key_offset = static_cast<uint32_t>(pool.size());
        n.key_len = static_cast<uint32_t>(key.size());
        pool.append(key);
        n.integer_value = v;
        nodes.push_back(n);
        return 0;
    }
    const openxml_value_tree_t* build() {
        tree = {};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool.ptr = pool.empty() ? nullptr : pool.data();
        tree.utf8_pool.byte_len = static_cast<uint32_t>(pool.size());
        return &tree;
    }
};

std::string result_pool(openxml_result_t* res) {
    const auto* v = openxml_result_as_value(res);
    if (!v || !v->utf8_pool.ptr) return {};
    return std::string(v->utf8_pool.ptr, v->utf8_pool.byte_len);
}

int64_t find_int(const openxml_result_view_t* v, std::string_view key) {
    std::string_view pool(v->utf8_pool.ptr ? v->utf8_pool.ptr : "", v->utf8_pool.byte_len);
    const auto* nodes = static_cast<const openxml_value_node_t*>(v->nodes.ptr);
    for (uint32_t i = 0; i < v->nodes.len; ++i) {
        if (nodes[i].kind == OPENXML_VALUE_KIND_INTEGER &&
            pool.substr(nodes[i].key_offset, nodes[i].key_len) == key) {
            return nodes[i].integer_value;
        }
    }
    return -1;
}

std::string_view find_str(const openxml_result_view_t* v, std::string_view key) {
    std::string_view pool(v->utf8_pool.ptr ? v->utf8_pool.ptr : "", v->utf8_pool.byte_len);
    const auto* nodes = static_cast<const openxml_value_node_t*>(v->nodes.ptr);
    for (uint32_t i = 0; i < v->nodes.len; ++i) {
        if (nodes[i].kind == OPENXML_VALUE_KIND_TEXT &&
            pool.substr(nodes[i].key_offset, nodes[i].key_len) == key) {
            return pool.substr(nodes[i].text_offset, nodes[i].text_len);
        }
    }
    return {};
}

bool find_bool(const openxml_result_view_t* v, std::string_view key, bool fallback = false) {
    std::string_view pool(v->utf8_pool.ptr ? v->utf8_pool.ptr : "", v->utf8_pool.byte_len);
    const auto* nodes = static_cast<const openxml_value_node_t*>(v->nodes.ptr);
    for (uint32_t i = 0; i < v->nodes.len; ++i) {
        if (nodes[i].kind == OPENXML_VALUE_KIND_BOOL &&
            pool.substr(nodes[i].key_offset, nodes[i].key_len) == key) {
            return nodes[i].integer_value != 0;
        }
    }
    return fallback;
}

int test_lifecycle_and_shared_media(openxml_env_t* env) {
    openxml_doc_t* doc = open_pptx(env, make_pptx("Original Hero", true));
    REQUIRE(doc);
    openxml_edit_receipt_t rc{};

    // 1. Inspect layouts & theme
    {
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_deck_list_layouts_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS, &req, &res, nullptr), OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_int(v, "count") == 2);
        const std::string p = result_pool(res);
        REQUIRE(p.find("Title Slide") != std::string::npos && p.find("Blank") != std::string::npos);
        openxml_result_release(res);

        openxml_cmd_deck_inspect_theme_t treq{};
        treq.hdr.struct_size = sizeof(treq);
        treq.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        treq.include_placeholders = OPENXML_TRIBOOL_YES;
        treq.include_text_styles = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_THEME, &treq, &res, nullptr), OPENXML_OK);
        const auto* tv = openxml_result_as_value(res);
        REQUIRE(tv && find_int(tv, "width_emu") == 12192000 && find_int(tv, "height_emu") == 6858000);
        const std::string tp = result_pool(res);
        REQUIRE(tp.find("Office Theme") != std::string::npos);
        REQUIRE(tp.find("4472C4") != std::string::npos);
        REQUIRE(tp.find("Calibri Light") != std::string::npos);
        REQUIRE(tp.find("Office Master") != std::string::npos);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    // 2. add_slide with Blank layout and conflicting position+after rejection
    {
        TreeBuilder tb_pos, tb_after;
        tb_pos.add_int_root(1);
        tb_after.add_int_root(0);
        openxml_cmd_deck_add_slide_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        bad.position = tb_pos.build();
        bad.after = tb_after.build();
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);

        openxml_cmd_deck_add_slide_t add{};
        add.hdr.struct_size = sizeof(add);
        add.present_bits[0] = (UINT64_C(1) << 0);
        add.layout = str("Blank");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add, &rc, nullptr), OPENXML_OK);
        REQUIRE(rc.revision == 1 && rc.changed == 1);
    }

    // 3. duplicate_slide on slide:0 (with shared media, notes, comments) -> move_slide -> delete_slide original
    {
        openxml_cmd_deck_duplicate_slide_t dup{};
        dup.hdr.struct_size = sizeof(dup);
        dup.slide_locator = str("slide:0");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, &dup, &rc, nullptr), OPENXML_OK);
        // Order now: [256 (orig), 258 (dup), 257 (blank)]
        const std::string p1 = read_part(doc, "ppt/presentation.xml");
        REQUIRE(p1.find("id=\"256\"") < p1.find("id=\"258\""));
        REQUIRE(p1.find("id=\"258\"") < p1.find("id=\"257\""));
        // Media is SHARED, not duplicated
        REQUIRE(!read_part(doc, "ppt/media/image1.png").empty());
        REQUIRE(read_part(doc, "ppt/media/image2.png").empty());
        // Notes and comments are independently cloned with updated back-rel
        REQUIRE(!read_part(doc, "ppt/notesSlides/notesSlide2.xml").empty());
        REQUIRE(read_part(doc, "ppt/notesSlides/_rels/notesSlide2.xml.rels").find("slide3.xml") != std::string::npos);

        // Move dup (index 1, id=258) to end (index 2)
        openxml_cmd_deck_move_slide_t mv{};
        mv.hdr.struct_size = sizeof(mv);
        mv.slide_locator = str("slide_id:258");
        mv.present_bits[0] = (UINT64_C(1) << 2);
        mv.to_index = 2;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv, &rc, nullptr), OPENXML_OK);
        const std::string p2 = read_part(doc, "ppt/presentation.xml");
        REQUIRE(p2.find("id=\"256\"") < p2.find("id=\"257\""));
        REQUIRE(p2.find("id=\"257\"") < p2.find("id=\"258\""));

        // Delete original (id=256)
        openxml_cmd_deck_delete_slide_t del{};
        del.hdr.struct_size = sizeof(del);
        del.slide_locator = str("slide_id:256");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, &del, &rc, nullptr), OPENXML_OK);
        // Original slide and its unshared notes deleted; shared media & master & layout PRESERVED!
        REQUIRE(read_part(doc, "ppt/slides/slide1.xml").empty());
        REQUIRE(read_part(doc, "ppt/notesSlides/notesSlide1.xml").empty());
        REQUIRE(!read_part(doc, "ppt/media/image1.png").empty());
        REQUIRE(!read_part(doc, "ppt/slideMasters/slideMaster1.xml").empty());
        REQUIRE(!read_part(doc, "ppt/slideLayouts/slideLayout1.xml").empty());

        // Inspect surviving dup slide (id=258, now index 1)
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_deck_inspect_slide_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.slide_locator = str("slide_id:258");
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, &ireq, &res, nullptr), OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_int(v, "slide_id") == 258 && find_int(v, "slide_index") == 1);
        REQUIRE(find_bool(v, "has_notes"));
        const std::string ip = result_pool(res);
        REQUIRE(ip.find("Original Hero") != std::string::npos);
        REQUIRE(ip.find("Speaker note for slide 1") != std::string::npos);
        REQUIRE(ip.find("Tighten headline") != std::string::npos);
        REQUIRE(ip.find("Alice Reviewer") != std::string::npos);
        REQUIRE(ip.find("ppt/media/image1.png") != std::string::npos);
        openxml_result_release(res);

        // Missing shape_ids rejected
        openxml_str_t bad_shape = str("999");
        ireq.present_bits[0] = (UINT64_C(1) << 0);
        ireq.shape_ids.ptr = &bad_shape;
        ireq.shape_ids.len = 1;
        ireq.shape_ids.elem_stride = sizeof(openxml_str_t);
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, &ireq, &res, nullptr),
                   OPENXML_ERR_STALE_LOCATOR);
        openxml_view_release(view);

        // Retired ID 256 is never reused on subsequent add_slide
        openxml_cmd_deck_add_slide_t add2{};
        add2.hdr.struct_size = sizeof(add2);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add2, &rc, nullptr), OPENXML_OK);
        const std::string p3 = read_part(doc, "ppt/presentation.xml");
        REQUIRE(p3.find("id=\"256\"") == std::string::npos);
        REQUIRE(p3.find("id=\"259\"") != std::string::npos);
    }

    // 4. set_slide_size, set_slide_hidden, set_slide_background (solid/gradient/none)
    {
        openxml_cmd_deck_set_slide_size_t sz{};
        sz.hdr.struct_size = sizeof(sz);
        sz.present_bits[0] = (UINT64_C(1) << 0);
        sz.preset = str("4x3");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("cx=\"9144000\" cy=\"6858000\"") != std::string::npos);

        // Invalid preset rejected without mutating revision
        const uint64_t rev_before = rc.revision;
        sz.preset = str("bogus_size");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        uint32_t state = 0;
        uint64_t rev_now = 0;
        REQUIRE_RC(openxml_doc_state(doc, &state, &rev_now), OPENXML_OK);
        REQUIRE(rev_now == rev_before);

        // Hide slide 0 and verify via inspect_slide
        openxml_cmd_deck_set_slide_hidden_t hd{};
        hd.hdr.struct_size = sizeof(hd);
        hd.slide_locator = str("slide:0");
        hd.hidden = 99; // invalid tribool rejected
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, &hd, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        hd.hidden = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN, &hd, &rc, nullptr), OPENXML_OK);

        // Solid background with alpha
        openxml_cmd_deck_set_slide_background_t bg{};
        bg.hdr.struct_size = sizeof(bg);
        bg.slide_locator = str("slide:0");
        bg.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 4) | (UINT64_C(1) << 5);
        bg.kind = str("solid");
        bg.color_rgba8 = 0x112233FFu;
        bg.alpha_pct100k = 80000;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, &bg, &rc, nullptr), OPENXML_OK);

        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_deck_inspect_slide_t ireq{};
        ireq.hdr.struct_size = sizeof(ireq);
        ireq.slide_locator = str("slide:0");
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, &ireq, &res, nullptr), OPENXML_OK);
        const auto* v = openxml_result_as_value(res);
        REQUIRE(v && find_bool(v, "hidden"));
        REQUIRE(find_str(v, "source") == "slide");
        REQUIRE(find_str(v, "color") == "112233");
        REQUIRE(find_int(v, "alpha_pct100k") == 80000);
        openxml_result_release(res);
        openxml_view_release(view);

        // Gradient then clear/inherit
        openxml_cmd_deck_set_slide_background_t grad{};
        grad.hdr.struct_size = sizeof(grad);
        grad.slide_locator = str("slide:0");
        grad.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        grad.start = str("#FF0000");
        grad.end = str("#0000FF");
        grad.angle_deg = 45.0;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, &grad, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/slides/slide2.xml").find("gradFill") != std::string::npos);

        openxml_cmd_deck_set_slide_background_t clr{};
        clr.hdr.struct_size = sizeof(clr);
        clr.slide_locator = str("slide:0");
        clr.present_bits[0] = (UINT64_C(1) << 0);
        clr.kind = str("inherit");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, &clr, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/slides/slide2.xml").find("<p:bg") == std::string::npos);

        // Embedded RGBA alpha without explicit alpha_pct100k emits <a:alpha .../>
        openxml_cmd_deck_set_slide_background_t rgba_bg{};
        rgba_bg.hdr.struct_size = sizeof(rgba_bg);
        rgba_bg.slide_locator = str("slide:0");
        rgba_bg.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 4);
        rgba_bg.kind = str("solid");
        rgba_bg.color_rgba8 = 0x11223380u;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND, &rgba_bg, &rc, nullptr), OPENXML_OK);
        const std::string s2_rgba = read_part(doc, "ppt/slides/slide2.xml");
        REQUIRE(s2_rgba.find("srgbClr val=\"112233\"") != std::string::npos && s2_rgba.find("a:alpha val=\"") != std::string::npos);

        // Conflicting preset + width_emu rejected; custom valid dims accepted
        openxml_cmd_deck_set_slide_size_t sz_bad{};
        sz_bad.hdr.struct_size = sizeof(sz_bad);
        sz_bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        sz_bad.preset = str("16x9");
        sz_bad.width_emu = 10000000;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz_bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        openxml_cmd_deck_set_slide_size_t sz_cust{};
        sz_cust.hdr.struct_size = sizeof(sz_cust);
        sz_cust.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        sz_cust.preset = str("custom");
        sz_cust.width_emu = 10000000;
        sz_cust.height_emu = 7500000;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE, &sz_cust, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("cx=\"10000000\" cy=\"7500000\"") != std::string::npos);
    }

    // 4b. Expanded add/move/inspect/delete-to-zero regressions
    {
        // Unknown layout rejected
        openxml_cmd_deck_add_slide_t bad_lay{};
        bad_lay.hdr.struct_size = sizeof(bad_lay);
        bad_lay.present_bits[0] = (UINT64_C(1) << 0);
        bad_lay.layout = str("NoSuchLayoutXYZ");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &bad_lay, &rc, nullptr),
                   OPENXML_ERR_STALE_LOCATOR);

        // add_slide with position=0 and after=slide:0
        TreeBuilder tb0, tba;
        tb0.add_int_root(0);
        tba.add_int_root(0);
        openxml_cmd_deck_add_slide_t add_pos{};
        add_pos.hdr.struct_size = sizeof(add_pos);
        add_pos.present_bits[0] = (UINT64_C(1) << 1);
        add_pos.position = tb0.build();
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add_pos, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("id=\"260\"") < read_part(doc, "ppt/presentation.xml").find("id=\"257\""));

        openxml_cmd_deck_add_slide_t add_aft{};
        add_aft.hdr.struct_size = sizeof(add_aft);
        add_aft.present_bits[0] = (UINT64_C(1) << 2);
        add_aft.after = tba.build();
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &add_aft, &rc, nullptr), OPENXML_OK);
        const std::string p_aft = read_part(doc, "ppt/presentation.xml");
        REQUIRE(p_aft.find("id=\"260\"") < p_aft.find("id=\"261\"") && p_aft.find("id=\"261\"") < p_aft.find("id=\"257\""));

        // move_slide conflicting after+to_index rejected; after & before ValueTree locators work
        TreeBuilder tb_mv_a, tb_mv_b;
        tb_mv_a.add_obj_kv_int("slide_id", 258);
        tb_mv_b.add_obj_kv_int("slide_id", 260);
        openxml_cmd_deck_move_slide_t mv_bad{};
        mv_bad.hdr.struct_size = sizeof(mv_bad);
        mv_bad.slide_locator = str("slide_id:261");
        mv_bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 2);
        mv_bad.after = tb_mv_a.build();
        mv_bad.to_index = 0;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv_bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);

        openxml_cmd_deck_move_slide_t mv_aft{};
        mv_aft.hdr.struct_size = sizeof(mv_aft);
        mv_aft.slide_locator = str("slide_id:261");
        mv_aft.present_bits[0] = (UINT64_C(1) << 0);
        mv_aft.after = tb_mv_a.build();
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv_aft, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("id=\"258\"") < read_part(doc, "ppt/presentation.xml").find("id=\"261\""));

        openxml_cmd_deck_move_slide_t mv_bef{};
        mv_bef.hdr.struct_size = sizeof(mv_bef);
        mv_bef.slide_locator = str("slide_id:261");
        mv_bef.present_bits[0] = (UINT64_C(1) << 1);
        mv_bef.before = tb_mv_b.build();
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv_bef, &rc, nullptr), OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("id=\"261\"") < read_part(doc, "ppt/presentation.xml").find("id=\"260\""));

        // inspect_slide valid shape_ids filter ["2"] + include_*=NO toggles
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_str_t only_sh2 = str("2");
        openxml_cmd_deck_inspect_slide_t freq{};
        freq.hdr.struct_size = sizeof(freq);
        freq.slide_locator = str("slide_id:258");
        freq.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3) | (UINT64_C(1) << 4);
        freq.shape_ids.ptr = &only_sh2;
        freq.shape_ids.len = 1;
        freq.shape_ids.elem_stride = sizeof(openxml_str_t);
        freq.include_text_runs = OPENXML_TRIBOOL_NO;
        freq.include_notes = OPENXML_TRIBOOL_NO;
        openxml_result_t* fres = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, &freq, &fres, nullptr), OPENXML_OK);
        const std::string fp = result_pool(fres);
        REQUIRE(fp.find("Title Box") != std::string::npos);
        REQUIRE(fp.find("Logo") == std::string::npos);
        REQUIRE(fp.find("Speaker note for slide 1") == std::string::npos);
        REQUIRE(fp.find("Arial") == std::string::npos);
        openxml_result_release(fres);

        freq.present_bits[0] = (UINT64_C(1) << 2);
        freq.include_shapes = OPENXML_TRIBOOL_NO;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE, &freq, &fres, nullptr), OPENXML_OK);
        REQUIRE(result_pool(fres).find("Title Box") == std::string::npos);
        openxml_result_release(fres);
        openxml_view_release(view);
    }

    // 5. Save ZIP, reopen, and validate with 0 errors (both historical and introduced)
    const std::string saved = save_pptx(doc);
    REQUIRE(!saved.empty());
    openxml_doc_t* reopened = open_pptx(env, saved);
    REQUIRE(reopened);
    openxml_validation_report_t vrep{};
    openxml_validation_issue_t diags[16]{};
    REQUIRE_RC(openxml_doc_validate(reopened, nullptr, &vrep, diags, 16, nullptr), OPENXML_OK);
    if (vrep.introduced != 0 || vrep.current != 0) {
        std::fprintf(stderr, "validate hist=%llu cur=%llu intro=%llu reported=%u\n",
                     (unsigned long long)vrep.historical, (unsigned long long)vrep.current,
                     (unsigned long long)vrep.introduced, vrep.reported);
        for (uint32_t i = 0; i < vrep.reported && i < 16; ++i) {
            std::fprintf(stderr, "  diag[%u]: code=%u part=%u occ=%u intro=%u\n",
                         i, diags[i].code, diags[i].part_index, diags[i].occurrence, diags[i].introduced);
        }
    }
    REQUIRE(vrep.introduced == 0 && vrep.current == 0);
    openxml_doc_release(reopened);

    // 6. Delete all slides down to 0 and re-add cleanly without reusing retired IDs
    {
        openxml_cmd_deck_delete_slide_t del0{};
        del0.hdr.struct_size = sizeof(del0);
        del0.slide_locator = str("slide:0");
        for (int i = 0; i < 5; ++i) {
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_DELETE_SLIDE, &del0, &rc, nullptr), OPENXML_OK);
        }
        REQUIRE(read_part(doc, "ppt/presentation.xml").find("<p:sldId ") == std::string::npos);
        openxml_cmd_deck_add_slide_t readd{};
        readd.hdr.struct_size = sizeof(readd);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_ADD_SLIDE, &readd, &rc, nullptr), OPENXML_OK);
        const std::string p_re = read_part(doc, "ppt/presentation.xml");
        REQUIRE(p_re.find("id=\"262\"") != std::string::npos);
        REQUIRE(p_re.find("id=\"256\"") == std::string::npos && p_re.find("id=\"261\"") == std::string::npos);
    }
    openxml_doc_release(doc);
    return 0;
}

int test_import_and_rollback(openxml_env_t* env) {
    const std::string dst_bytes = make_pptx("Destination Slide", false);
    const std::string src_bytes = make_pptx("Imported From Memory", true);
    openxml_doc_t* doc = open_pptx(env, dst_bytes);
    REQUIRE(doc);
    openxml_edit_receipt_t rc{};

    // Import from source_data (memory)
    {
        openxml_cmd_deck_import_slide_t imp{};
        imp.hdr.struct_size = sizeof(imp);
        imp.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3) | (UINT64_C(1) << 4);
        imp.source_data.ptr = src_bytes.data();
        imp.source_data.len = static_cast<uint32_t>(src_bytes.size());
        imp.source_data.elem_stride = 1;
        imp.source_slide_index = 0;
        imp.insert_index = 1;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, &imp, &rc, nullptr), OPENXML_OK);
        REQUIRE(!read_part(doc, "ppt/media/image1.png").empty());
        REQUIRE(read_part(doc, "ppt/slides/slide2.xml").find("Imported From Memory") != std::string::npos);
    }

#if !defined(__wasm__)
    // Import from UTF-8 source_path with source_slides array
    {
        const auto dir = std::filesystem::temp_directory_path() / "openxml_deck_import_中文";
        std::filesystem::create_directories(dir);
        const auto file = dir / "源幻灯片.pptx";
        {
            std::ofstream ofs(file, std::ios::binary);
            const std::string p2 = make_pptx("Imported From UTF8 Path", false);
            ofs.write(p2.data(), static_cast<std::streamsize>(p2.size()));
        }
        const std::u8string u8 = file.u8string();
        const std::string path_utf8(reinterpret_cast<const char*>(u8.data()), u8.size());
        TreeBuilder tb;
        tb.add_arr_root({0});
        openxml_cmd_deck_import_slide_t imp{};
        imp.hdr.struct_size = sizeof(imp);
        imp.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
        imp.source_path = str(path_utf8);
        imp.source_slides = tb.build();
        const int irc = openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE, &imp, &rc, nullptr);
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        REQUIRE_RC(irc, OPENXML_OK);
        REQUIRE(read_part(doc, "ppt/slides/slide3.xml").find("Imported From UTF8 Path") != std::string::npos);
    }
#endif

    // Explicit transaction: (a) savepoint rollback + prepare/publish reverts duplicate+move
    //                       (b) failing move_slide aborts tx leaving doc unchanged
    {
        const std::string before = save_pptx(doc);
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t sp = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &sp), OPENXML_OK);
        openxml_cmd_deck_duplicate_slide_t dup{};
        dup.hdr.struct_size = sizeof(dup);
        dup.slide_locator = str("slide:0");
        REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, &dup, &rc, nullptr), OPENXML_OK);
        openxml_cmd_deck_move_slide_t mv{};
        mv.hdr.struct_size = sizeof(mv);
        mv.slide_locator = str("slide:1");
        mv.present_bits[0] = (UINT64_C(1) << 2);
        mv.to_index = 2;
        REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv, &rc, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_rollback_to(tx, sp), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);
        REQUIRE(save_pptx(doc) == before);

        // Failing move_slide inside explicit tx aborts tx cleanly and leaves doc untouched
        openxml_tx_t* tx2 = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx2), OPENXML_OK);
        REQUIRE_RC(openxml_cmd_exec(doc, tx2, OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE, &dup, &rc, nullptr), OPENXML_OK);
        mv.to_index = 99;
        REQUIRE_RC(openxml_cmd_exec(doc, tx2, OPENXML_OP_DECK_SLIDES_MOVE_SLIDE, &mv, &rc, nullptr),
                   OPENXML_ERR_STALE_LOCATOR);
        openxml_tx_release(tx2);
        REQUIRE(save_pptx(doc) == before);
    }

    openxml_doc_release(doc);
    return 0;
}

#ifdef TEST_PROTOCOL
int test_deck_protocol(openxml_env_t* env) {
    using namespace openxml::protocol;
    constexpr Encoding formats[]{Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
    for (Encoding fmt : formats) {
        openxml_doc_t* doc = open_pptx(env, make_pptx("Proto Deck", true));
        REQUIRE(doc);
        auto exec_m = [&](std::string_view op, std::string_view json_args) -> int {
            auto wire = transcode(Encoding::Json, fmt, json_args);
            if (!wire) return -1;
            openxml_edit_receipt_t rc{};
            openxml_error_t* err = nullptr;
            const int code = execute(doc, nullptr, op, fmt, *wire, &rc, &err);
            if (err) openxml_error_release(err);
            return code;
        };
        REQUIRE_RC(exec_m("deck.add_slide", R"({"layout":"Blank"})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.add_slide", R"({"position":{"count":0}})"), OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE_RC(exec_m("deck.add_slide", R"({"position":{"index":1,"count":2}})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.duplicate_slide", R"({"slide":"slide:0"})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.move_slide", R"({"slide":"slide:1","to_index":2})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.set_slide_size", R"({"preset":"4x3"})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.set_slide_hidden", R"({"slide":"slide:0","hidden":true})"), OPENXML_OK);
        REQUIRE_RC(exec_m("deck.set_slide_background", R"({"slide":"slide:0","kind":"solid","color":"#224466"})"), OPENXML_OK);

        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        auto exec_q = [&](std::string_view op, std::string_view json_args, std::string& resp) -> int {
            auto wire = transcode(Encoding::Json, fmt, json_args);
            if (!wire) return -1;
            return execute_encoded(nullptr, view, op, fmt, *wire, resp);
        };
        std::string resp;
        REQUIRE_RC(exec_q("deck.list_layouts", R"({})", resp), OPENXML_OK);
        REQUIRE_RC(exec_q("deck.inspect_theme", R"({"include_placeholders":true,"include_text_styles":true})", resp), OPENXML_OK);
        REQUIRE_RC(exec_q("deck.inspect_slide", R"({"slide":"slide:0"})", resp), OPENXML_OK);
        auto json_resp = transcode(fmt, Encoding::Json, resp);
        REQUIRE(json_resp && json_resp->find("224466") != std::string::npos);
        openxml_view_release(view);
        openxml_doc_release(doc);
    }
    return 0;
}
#endif

} // namespace

int test_deck_slides() {
    auto env = openxml::fluent::environment();
    REQUIRE(env);
    REQUIRE(!test_lifecycle_and_shared_media(env->get()));
    REQUIRE(!test_import_and_rollback(env->get()));
#ifdef TEST_PROTOCOL
    REQUIRE(!test_deck_protocol(env->get()));
#endif
    return 0;
}
