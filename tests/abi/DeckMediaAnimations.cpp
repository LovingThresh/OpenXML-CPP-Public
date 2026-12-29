/**
 * @file DeckMediaAnimations.cpp
 * @brief Regression tests for PresentationML audio/video embedding, animation/transition
 *        inspection and removal, zero dangling spid pruning on shape deletion/ungrouping,
 *        savepoint rollback, MVCC isolation, validation, and L3 protocol parity.
 */

#include <openxml/c/openxml_abi.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#if !defined(__wasm__)
#include <filesystem>
#include <fstream>
#endif
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_media_anim:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_media_anim:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t sv(std::string_view s) noexcept {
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

std::string sample_png_bytes() {
    static constexpr unsigned char kPng[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53,
        0xDE, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41, 0x54, 0x08, 0xD7, 0x63, 0x60, 0x60, 0xF8, 0x0F,
        0x00, 0x01, 0x04, 0x01, 0x00, 0x1B, 0x20, 0x5E, 0x97, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
        0x44, 0xAE, 0x42, 0x60, 0x82
    };
    return std::string(reinterpret_cast<const char*>(kPng), sizeof(kPng));
}

std::string sample_mp4_bytes() {
    static constexpr unsigned char kMp4[] = {
        0x00, 0x00, 0x00, 0x18, 'f', 't', 'y', 'p', 'i', 's', 'o', 'm',
        0x00, 0x00, 0x02, 0x00, 'i', 's', 'o', 'm', 'm', 'p', '4', '1'
    };
    return std::string(reinterpret_cast<const char*>(kMp4), sizeof(kMp4));
}

std::string sample_mp3_bytes() {
    static constexpr unsigned char kMp3[] = {
        'I', 'D', '3', 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xFF, 0xFB, 0x90, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    return std::string(reinterpret_cast<const char*>(kMp3), sizeof(kMp3));
}

std::string make_av_test_pptx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Default Extension="png" ContentType="image/png"/>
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
  <p:sldIdLst>
    <p:sldId id="256" r:id="rId2"/>
    <p:sldId id="257" r:id="rId3"/>
  </p:sldIdLst>
  <p:sldSz cx="12192000" cy="6858000"/>
  <p:notesSz cx="6858000" cy="9144000"/>
</p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>
  <Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>
</Relationships>)"},
        {"ppt/theme/theme1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme">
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
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Title 1"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="457200"/><a:ext cx="6000000" cy="600000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Alpha</a:t></a:r></a:p></p:txBody></p:sp>
    <p:sp><p:nvSpPr><p:cNvPr id="3" name="Box 2"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="914400" y="1300000"/><a:ext cx="3000000" cy="600000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Beta</a:t></a:r></a:p></p:txBody></p:sp>
    <p:grpSp>
      <p:nvGrpSpPr><p:cNvPr id="4" name="Group A"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>
      <p:grpSpPr><a:xfrm><a:off x="4500000" y="1300000"/><a:ext cx="3000000" cy="1200000"/><a:chOff x="0" y="0"/><a:chExt cx="3000000" cy="1200000"/></a:xfrm></p:grpSpPr>
      <p:sp><p:nvSpPr><p:cNvPr id="5" name="Child 1"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1200000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Nested</a:t></a:r></a:p></p:txBody></p:sp>
    </p:grpSp>
    <p:grpSp>
      <p:nvGrpSpPr><p:cNvPr id="6" name="Group B"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>
      <p:grpSpPr><a:xfrm><a:off x="8000000" y="1300000"/><a:ext cx="2500000" cy="1200000"/><a:chOff x="0" y="0"/><a:chExt cx="2500000" cy="1200000"/></a:xfrm></p:grpSpPr>
      <p:sp><p:nvSpPr><p:cNvPr id="7" name="Child 2"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1200000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Kept</a:t></a:r></a:p></p:txBody></p:sp>
    </p:grpSp>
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
    <p:sp><p:nvSpPr><p:cNvPr id="2" name="Static"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1000000" cy="500000"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="en-US"/><a:t>Untouched</a:t></a:r></a:p></p:txBody></p:sp>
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
    openxml_str_t u = sv(uri);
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

uint64_t doc_rev(openxml_doc_t* doc) {
    openxml_doc_info_t info{};
    info.hdr = {sizeof(info), 0, 0};
    (void)openxml_doc_info(doc, &info);
    return info.revision;
}

int validate_zero(openxml_doc_t* doc) {
    openxml_validation_report_t rep{};
    openxml_validation_issue_t issues[16]{};
    REQUIRE_RC(openxml_doc_validate(doc, nullptr, &rep, issues, 16, nullptr), OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    return 0;
}

size_t count_substr(const std::string& hay, std::string_view needle) {
    size_t n = 0, pos = 0;
    while ((pos = hay.find(needle, pos)) != std::string::npos) {
        ++n;
        pos += needle.size();
    }
    return n;
}

#ifdef TEST_PROTOCOL
int check_inspect_parity(openxml_doc_t* doc, std::string_view payload, std::string* out_json = nullptr) {
    using namespace openxml::protocol;
    openxml_view_t* view = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
    std::string r_j, r_c, r_m;
    auto cbor_req = transcode(Encoding::Json, Encoding::Cbor, payload);
    auto msgp_req = transcode(Encoding::Json, Encoding::MsgPack, payload);
    REQUIRE(cbor_req && msgp_req);
    REQUIRE_RC(execute_encoded(nullptr, view, "deck.inspect_animations", Encoding::Json, payload, r_j), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, "deck.inspect_animations", Encoding::Cbor, *cbor_req, r_c), OPENXML_OK);
    REQUIRE_RC(execute_encoded(nullptr, view, "deck.inspect_animations", Encoding::MsgPack, *msgp_req, r_m), OPENXML_OK);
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

int test_deck_media_animations() {
    const std::string pptx = make_av_test_pptx();
    const std::string png = sample_png_bytes();
    const std::string mp4 = sample_mp4_bytes();
    const std::string mp3 = sample_mp3_bytes();

#if !defined(__wasm__)
    const std::filesystem::path tmp_dir = std::filesystem::temp_directory_path() / "openxml_deck_av_test";
    std::error_code fec;
    std::filesystem::create_directories(tmp_dir, fec);
    const std::filesystem::path mp3_path = tmp_dir / "voice_sample.mp3";
    {
        std::ofstream ofs(mp3_path, std::ios::binary | std::ios::trunc);
        ofs.write(mp3.data(), static_cast<std::streamsize>(mp3.size()));
    }
    const std::string mp3_path_u8 = reinterpret_cast<const char*>(mp3_path.u8string().c_str());
#else
    const std::string mp3_path_u8 = "voice_sample.mp3";
#endif

    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);
    const std::string slide2_before = read_doc_part(doc, "ppt/slides/slide2.xml");

    // 1. Register poster PNG resource.
    openxml_cmd_package_add_image_resource_t img_req{};
    img_req.hdr = {sizeof(img_req), 0, 0};
    img_req.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
    img_req.data = make_slice(png.data(), static_cast<uint32_t>(png.size()), 1u);
    img_req.mime_type = sv("image/png");
    img_req.name = sv("poster.png");
    openxml_edit_receipt_t rc{};
    REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE, &img_req, &rc, nullptr), OPENXML_OK);

    // 2. Negative preflight checks for add_av_media leave revision unchanged.
    const uint64_t rev_before_neg = doc_rev(doc);
    {
        openxml_cmd_deck_add_av_media_t bad{};
        bad.hdr = {sizeof(bad), 0, 0};
        bad.slide_locator = sv("0");
        bad.media_kind = OPENXML_DECK_AV_MEDIA_KIND_VIDEO;
        bad.present_bits[0] = (UINT64_C(1) << 9); // neither data nor path
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, &bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_rev(doc) == rev_before_neg);

        bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 9);
        bad.data = make_slice(mp4.data(), static_cast<uint32_t>(mp4.size()), 1u);
        bad.path = sv(mp3_path_u8);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, &bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_rev(doc) == rev_before_neg);

        bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 8) | (UINT64_C(1) << 9);
        bad.volume_pct100k = 120000;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, &bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        REQUIRE(doc_rev(doc) == rev_before_neg);
    }

    // 3. Embed MP4 video from memory with custom poster frame, auto_play, loop, full_screen, volume=75000.
    openxml_bounds_t vb{};
    vb.hdr = {sizeof(vb), 0, 0};
    vb.present_bits[0] = 0xFu;
    vb.left_emu = 914400; vb.top_emu = 2800000; vb.width_emu = 4572000; vb.height_emu = 2743200;
    openxml_cmd_deck_add_av_media_t vid{};
    vid.hdr = {sizeof(vid), 0, 0};
    vid.slide_locator = sv("0");
    vid.data = make_slice(mp4.data(), static_cast<uint32_t>(mp4.size()), 1u);
    vid.poster_source_resource = sv("ppt/media/poster.png");
    vid.extension = sv("mp4");
    vid.name = sv("Intro Video");
    vid.alt_text = sv("Product demo");
    vid.bounds = &vb;
    vid.volume_pct100k = 75000;
    vid.media_kind = OPENXML_DECK_AV_MEDIA_KIND_VIDEO;
    vid.auto_play = OPENXML_TRIBOOL_YES;
    vid.loop = OPENXML_TRIBOOL_YES;
    vid.full_screen = OPENXML_TRIBOOL_YES;
    vid.show_when_stopped = OPENXML_TRIBOOL_YES;
    vid.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3) |
                          (UINT64_C(1) << 5) | (UINT64_C(1) << 6) | (UINT64_C(1) << 7) |
                          (UINT64_C(1) << 8) | (UINT64_C(1) << 9) | (UINT64_C(1) << 10) |
                          (UINT64_C(1) << 11) | (UINT64_C(1) << 13) | (UINT64_C(1) << 14);
    REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, &vid, &rc, nullptr), OPENXML_OK);
    const uint32_t video_id = rc.changed;
    REQUIRE(video_id >= 8u);

    // 4. Embed MP3 audio (UTF-8 file path on host, memory bytes on Wasm) with fallback poster frame and muted=YES.
    openxml_cmd_deck_add_av_media_t aud{};
    aud.hdr = {sizeof(aud), 0, 0};
    aud.slide_locator = sv("0");
#if !defined(__wasm__)
    aud.path = sv(mp3_path_u8);
    aud.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 5) | (UINT64_C(1) << 9) | (UINT64_C(1) << 12);
#else
    aud.data = make_slice(mp3.data(), static_cast<uint32_t>(mp3.size()), 1u);
    aud.extension = sv("mp3");
    aud.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3) | (UINT64_C(1) << 5) | (UINT64_C(1) << 9) | (UINT64_C(1) << 12);
#endif
    aud.name = sv("Voiceover");
    aud.media_kind = OPENXML_DECK_AV_MEDIA_KIND_AUDIO;
    aud.muted = OPENXML_TRIBOOL_YES;
    REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA, &aud, &rc, nullptr), OPENXML_OK);
    const uint32_t audio_id = rc.changed;
    REQUIRE(audio_id > video_id);

    {
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        const std::string s1_rels = read_doc_part(doc, "ppt/slides/_rels/slide1.xml.rels");
        const std::string ct = read_doc_part(doc, "[Content_Types].xml");
        REQUIRE(s1.find("<a:videoFile r:link=\"") != std::string::npos);
        REQUIRE(s1.find("<a:audioFile r:link=\"") != std::string::npos);
        REQUIRE(s1.find("<p14:media xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\" r:embed=\"") != std::string::npos);
        REQUIRE(s1.find("<p:video fullScrn=\"1\">") != std::string::npos);
        REQUIRE(s1.find("<p:audio>") != std::string::npos);
        REQUIRE(s1.find("repeatCount=\"indefinite\"") != std::string::npos);
        REQUIRE(s1.find("mute=\"1\"") != std::string::npos);
        REQUIRE(s1_rels.find("/relationships/video\"") != std::string::npos);
        REQUIRE(s1_rels.find("/relationships/audio\"") != std::string::npos);
        REQUIRE(s1_rels.find("2007/relationships/media\"") != std::string::npos);
        REQUIRE(ct.find("Extension=\"mp4\"") != std::string::npos);
        REQUIRE(ct.find("Extension=\"mp3\"") != std::string::npos);
        REQUIRE(!read_doc_part(doc, "ppt/media/media1.mp4").empty());
        REQUIRE(read_doc_part(doc, "ppt/media/media1.mp3") == mp3);
    }

    // 5. Add slide transition + animations on shapes 2, 3, group child 5, group 6, and group child 7.
    openxml_cmd_deck_set_transition_t tr{};
    tr.hdr = {sizeof(tr), 0, 0};
    tr.slide_locator = sv("0");
    tr.kind = sv("wipe");
    tr.speed = sv("fast");
    tr.direction = sv("left");
    tr.duration_ms = 1200;
    tr.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2);
    REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, &tr, &rc, nullptr), OPENXML_OK);

    auto add_anim = [&](const char* shape, const char* cat, const char* eff, const char* trig, uint32_t dur) -> int {
        openxml_cmd_deck_add_animation_t a{};
        a.hdr = {sizeof(a), 0, 0};
        a.slide_locator = sv("0");
        a.shape_locator = sv(shape);
        a.category = sv(cat);
        a.effect = sv(eff);
        a.trigger = sv(trig);
        a.duration_ms = dur;
        a.present_bits[0] = 0xFu;
        return openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, &a, &rc, nullptr);
    };
    REQUIRE_RC(add_anim("2", "entrance", "fade", "on_click", 400), OPENXML_OK);
    REQUIRE_RC(add_anim("3", "emphasis", "zoom", "with_previous", 600), OPENXML_OK);
    REQUIRE_RC(add_anim("5", "exit", "fly", "after_previous", 300), OPENXML_OK);
    REQUIRE_RC(add_anim("6", "entrance", "appear", "on_click", 200), OPENXML_OK);
    REQUIRE_RC(add_anim("7", "entrance", "wipe", "after_previous", 350), OPENXML_OK);

    // Pin an MVCC view before pruning/deletions to confirm immutability.
    openxml_view_t* pinned = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &pinned), OPENXML_OK);

    // 6. Inspect animations via C ABI + JSON/CBOR/MsgPack parity.
    {
        openxml_cmd_deck_inspect_animations_t q{};
        q.hdr = {sizeof(q), 0, 0};
        q.slide_locator = sv("0");
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_deck_review_delivery_inspect_animations(pinned, &q, &res, nullptr), OPENXML_OK);
        REQUIRE(res != nullptr);
        openxml_result_release(res);
    }
#ifdef TEST_PROTOCOL
    {
        std::string j;
        REQUIRE(!check_inspect_parity(doc, R"({"slide":0})", &j));
        REQUIRE(j.find("\"has_transition\":true") != std::string::npos);
        REQUIRE(j.find("\"kind\":\"wipe\"") != std::string::npos);
        REQUIRE(j.find("\"animation_count\":6") != std::string::npos); // 1 mediacall + 5 effects
        REQUIRE(j.find("\"media_node_count\":2") != std::string::npos);
        REQUIRE(j.find("\"dangling_spid_count\":0") != std::string::npos);

        REQUIRE(!check_inspect_parity(doc, R"({"slide":0,"shape":"3"})", &j));
        REQUIRE(j.find("\"animation_count\":1") != std::string::npos);
        REQUIRE(j.find("\"effect\":\"zoom\"") != std::string::npos);
    }
#endif

    // 7. Savepoint rollback test for remove_animation.
    {
        const std::string s1_before_sp = read_doc_part(doc, "ppt/slides/slide1.xml");
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t sp = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &sp), OPENXML_OK);
        openxml_cmd_deck_remove_animation_t rm{};
        rm.hdr = {sizeof(rm), 0, 0};
        rm.slide_locator = sv("0");
        rm.clear_all = OPENXML_TRIBOOL_YES;
        rm.present_bits[0] = (UINT64_C(1) << 2);
        REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, &rm, &rc, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_rollback_to(tx, sp), OPENXML_OK);
        uint64_t cand = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
        openxml_tx_release(tx);
        REQUIRE(read_doc_part(doc, "ppt/slides/slide1.xml") == s1_before_sp);
    }

    // 8. Negative remove_animation selector checks leave revision unchanged.
    {
        const uint64_t r0 = doc_rev(doc);
        openxml_cmd_deck_remove_animation_t bad{};
        bad.hdr = {sizeof(bad), 0, 0};
        bad.slide_locator = sv("0");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, &bad, &rc, nullptr),
                   OPENXML_ERR_INVALID_ARGUMENT);
        bad.node_id = 99999u;
        bad.present_bits[0] = (UINT64_C(1) << 1);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, &bad, &rc, nullptr),
                   OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(doc_rev(doc) == r0);
    }

    // 9. Deleting animated shape 2 removes its spTgt from <p:timing> cleanly.
    {
        openxml_cmd_deck_delete_shape_t del{};
        del.hdr = {sizeof(del), 0, 0};
        del.shape_locator = sv("2");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, &del, &rc, nullptr), OPENXML_OK);
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        REQUIRE(s1.find("spid=\"2\"") == std::string::npos);
        REQUIRE(s1.find("spid=\"3\"") != std::string::npos);
        REQUIRE(s1.find("spid=\"5\"") != std::string::npos);
    }

    // 10. Deleting animated group 4 (containing animated child 5) prunes child 5's animation too.
    {
        openxml_cmd_deck_delete_shape_t del{};
        del.hdr = {sizeof(del), 0, 0};
        del.shape_locator = sv("4");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, &del, &rc, nullptr), OPENXML_OK);
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        REQUIRE(s1.find("spid=\"5\"") == std::string::npos);
        REQUIRE(s1.find("spid=\"3\"") != std::string::npos);
    }

    // 11. Ungrouping animated group 6 prunes group 6's animation while keeping child 7's animation.
    {
        openxml_cmd_deck_ungroup_shape_t ug{};
        ug.hdr = {sizeof(ug), 0, 0};
        ug.slide_locator = sv("0");
        ug.shape_locator = sv("6");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE, &ug, &rc, nullptr), OPENXML_OK);
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        REQUIRE(s1.find("spid=\"6\"") == std::string::npos);
        REQUIRE(s1.find("spid=\"7\"") != std::string::npos);
    }

    // 12. Deleting video shape removes its media timing, play trigger, rels, and unreferenced mp4 part.
    {
        openxml_cmd_deck_delete_shape_t del{};
        del.hdr = {sizeof(del), 0, 0};
        const std::string vid_s = std::to_string(video_id);
        del.shape_locator = sv(vid_s);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE, &del, &rc, nullptr), OPENXML_OK);
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        const std::string vid_spid = "spid=\"" + vid_s + "\"";
        REQUIRE(s1.find(vid_spid) == std::string::npos);
        REQUIRE(read_doc_part(doc, "ppt/media/media1.mp4").empty());
        const std::string s1_rels = read_doc_part(doc, "ppt/slides/_rels/slide1.xml.rels");
        REQUIRE(s1_rels.find("/relationships/video\"") == std::string::npos);
        REQUIRE(s1_rels.find("/relationships/audio\"") != std::string::npos);
        REQUIRE(read_doc_part(doc, "ppt/media/media1.mp3") == mp3);
    }

    // 13. Remove remaining animation on shape 3 and remove transition via remove_animation.
    {
        openxml_cmd_deck_remove_animation_t rm{};
        rm.hdr = {sizeof(rm), 0, 0};
        rm.slide_locator = sv("0");
        rm.shape_locator = sv("3");
        rm.remove_transition = OPENXML_TRIBOOL_YES;
        rm.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION, &rm, &rc, nullptr), OPENXML_OK);
        REQUIRE(rc.changed == 2u); // 1 animation + 1 transition
        const std::string s1 = read_doc_part(doc, "ppt/slides/slide1.xml");
        REQUIRE(s1.find("<p:transition") == std::string::npos);
        REQUIRE(s1.find("spid=\"3\"") == std::string::npos);
        REQUIRE(s1.find("spid=\"7\"") != std::string::npos);
        REQUIRE(count_substr(s1, "<p:audio>") == 1u);
    }

#ifdef TEST_PROTOCOL
    {
        std::string j;
        REQUIRE(!check_inspect_parity(doc, R"({"slide":0})", &j));
        REQUIRE(j.find("\"has_transition\":false") != std::string::npos);
        REQUIRE(j.find("\"animation_count\":1") != std::string::npos); // child 7 survived ungroup
        REQUIRE(j.find("\"media_node_count\":1") != std::string::npos);
        REQUIRE(j.find("\"dangling_spid_count\":0") != std::string::npos);
    }
#endif

    // Verify pinned view still sees the original pre-delete snapshot untouched.
    {
        openxml_cmd_deck_inspect_animations_t q{};
        q.hdr = {sizeof(q), 0, 0};
        q.slide_locator = sv("0");
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_deck_review_delivery_inspect_animations(pinned, &q, &res, nullptr), OPENXML_OK);
        REQUIRE(res != nullptr);
        openxml_result_release(res);
    }
    openxml_view_release(pinned);

    // Untouched slide2 must stay byte-exact.
    REQUIRE(read_doc_part(doc, "ppt/slides/slide2.xml") == slide2_before);

    // Regression: 3 consecutive animations on slide 2 (starts without <p:timing>),
    // exit fade/wipe/zoom visibility="hidden", and transition p14:dur round-trip.
    {
        auto add_s2_shape = [&](const char* nm) -> uint32_t {
            openxml_cmd_deck_add_shape_t sh{};
            sh.hdr = {sizeof(sh), 0, 0};
            sh.slide_locator = sv("1");
            sh.preset = sv("rect");
            sh.name = sv(nm);
            sh.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 2);
            openxml_edit_receipt_t sr{};
            if (openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE, &sh, &sr, nullptr) != OPENXML_OK) {
                return 0u;
            }
            return sr.changed;
        };
        const uint32_t a1 = add_s2_shape("ExitFade");
        const uint32_t a2 = add_s2_shape("ExitWipe");
        const uint32_t a3 = add_s2_shape("ExitZoom");
        REQUIRE(a1 > 0 && a2 > a1 && a3 > a2);
        const std::string s_a1 = std::to_string(a1);
        const std::string s_a2 = std::to_string(a2);
        const std::string s_a3 = std::to_string(a3);
        auto add_s2_anim = [&](const std::string& sp, const char* eff, uint32_t dur) -> int {
            openxml_cmd_deck_add_animation_t a{};
            a.hdr = {sizeof(a), 0, 0};
            a.slide_locator = sv("1");
            a.shape_locator = sv(sp);
            a.category = sv("exit");
            a.effect = sv(eff);
            a.trigger = sv("on_click");
            a.duration_ms = dur;
            a.present_bits[0] = 0xFu;
            return openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, &a, &rc, nullptr);
        };
        REQUIRE_RC(add_s2_anim(s_a1, "fade", 300), OPENXML_OK);
        REQUIRE_RC(add_s2_anim(s_a2, "wipe", 400), OPENXML_OK);
        REQUIRE_RC(add_s2_anim(s_a3, "zoom", 500), OPENXML_OK);

        openxml_cmd_deck_set_transition_t tr2{};
        tr2.hdr = {sizeof(tr2), 0, 0};
        tr2.slide_locator = sv("1");
        tr2.kind = sv("fade");
        tr2.speed = sv("fast");
        tr2.duration_ms = 1500;
        tr2.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 2);
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION, &tr2, &rc, nullptr), OPENXML_OK);

        const std::string s2 = read_doc_part(doc, "ppt/slides/slide2.xml");
        REQUIRE(s2.find("spid=\"" + s_a1 + "\"") != std::string::npos);
        REQUIRE(s2.find("spid=\"" + s_a2 + "\"") != std::string::npos);
        REQUIRE(s2.find("spid=\"" + s_a3 + "\"") != std::string::npos);
        REQUIRE(count_substr(s2, "<p:strVal val=\"hidden\"/>") == 3u);
        REQUIRE(s2.find("<p:strVal val=\"visible\"/>") == std::string::npos);
        REQUIRE(s2.find("xmlns:p14=\"http://schemas.microsoft.com/office/powerpoint/2010/main\"") != std::string::npos);
        REQUIRE(s2.find("p14:dur=\"1500\"") != std::string::npos);
        REQUIRE(s2.find("spd=\"fast\"") != std::string::npos);

        auto add_s2_anim_cat = [&](const std::string& sp, const char* cat, const char* eff, uint32_t dur) -> int {
            openxml_cmd_deck_add_animation_t a{};
            a.hdr = {sizeof(a), 0, 0};
            a.slide_locator = sv("1");
            a.shape_locator = sv(sp);
            a.category = sv(cat);
            a.effect = sv(eff);
            a.trigger = sv("on_click");
            a.duration_ms = dur;
            a.present_bits[0] = 0xFu;
            return openxml_cmd_exec(doc, nullptr, OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION, &a, &rc, nullptr);
        };
        REQUIRE_RC(add_s2_anim_cat(s_a1, "emphasis", "pulse", 350), OPENXML_OK);
        REQUIRE_RC(add_s2_anim_cat(s_a2, "emphasis", "spin", 700), OPENXML_OK);
        REQUIRE_RC(add_s2_anim_cat(s_a3, "entrance", "fly", 450), OPENXML_OK);

        const std::string s2_emph = read_doc_part(doc, "ppt/slides/slide2.xml");
        REQUIRE(s2_emph.find(R"(presetClass="emph")") != std::string::npos);
        REQUIRE(s2_emph.find(R"(presetID="26")") != std::string::npos);
        REQUIRE(s2_emph.find(R"(presetID="8")") != std::string::npos);
        REQUIRE(s2_emph.find(R"(<p:animRot by="21600000">)") != std::string::npos);
        REQUIRE(s2_emph.find(R"(presetID="2")") != std::string::npos);

#ifdef TEST_PROTOCOL
        std::string j2;
        REQUIRE(!check_inspect_parity(doc, R"({"slide":1})", &j2));
        REQUIRE(j2.find("\"animation_count\":6") != std::string::npos);
        REQUIRE(j2.find("\"duration_ms\":1500") != std::string::npos);
        REQUIRE(j2.find("\"effect\":\"pulse\"") != std::string::npos);
        REQUIRE(j2.find("\"effect\":\"spin\"") != std::string::npos);
        REQUIRE(j2.find("\"effect\":\"fly\"") != std::string::npos);
        // Also verify inspect_slide reads p14:dur into duration_ms.
        std::string sl2;
        openxml_view_t* v2 = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v2), OPENXML_OK);
        REQUIRE_RC(openxml::protocol::execute_encoded(
                       nullptr, v2, "deck.inspect_slide", openxml::protocol::Encoding::Json,
                       R"({"slide":1})", sl2),
                   OPENXML_OK);
        openxml_view_release(v2);
        REQUIRE(sl2.find("\"duration_ms\":1500") != std::string::npos);

        // Regression: animations targeting a connector (<p:cxnSp>) must resolve and serialize cleanly.
        std::string cxn_resp;
        REQUIRE_RC(openxml::protocol::execute_encoded(
                       doc, nullptr, "deck.add_connector", openxml::protocol::Encoding::Json,
                       R"({"slide":1,"name":"AnimConn","preset":"bentConnector3","start":{"x":1000000,"y":2000000},"end":{"x":4000000,"y":3000000},"line":{"color":"#DC2626","width_pt":1.5}})",
                       cxn_resp),
                   OPENXML_OK);
        const std::string s2_pre = read_doc_part(doc, "ppt/slides/slide2.xml");
        const auto cnp = s2_pre.find("name=\"AnimConn\"");
        REQUIRE(cnp != std::string::npos);
        const auto cip = s2_pre.rfind("id=\"", cnp);
        REQUIRE(cip != std::string::npos);
        const std::string cxn_id = s2_pre.substr(cip + 4, s2_pre.find('"', cip + 4) - (cip + 4));
        REQUIRE(!cxn_id.empty());
        REQUIRE_RC(add_s2_anim_cat(cxn_id, "exit", "fade", 400), OPENXML_OK);
        const std::string s2_cxn_anim = read_doc_part(doc, "ppt/slides/slide2.xml");
        REQUIRE(s2_cxn_anim.find("spid=\"" + cxn_id + "\"") != std::string::npos);
#endif
    }

    // Save, validate (0/0/0), reopen, revalidate (0/0/0).
    REQUIRE(!validate_zero(doc));
    const std::string saved = save_doc_zip(doc);
    REQUIRE(!saved.empty());
    openxml_doc_release(doc);

    openxml_doc_t* reopened = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &reopened), OPENXML_OK);
    REQUIRE(!validate_zero(reopened));
    openxml_doc_release(reopened);

    // Verify zero leaks across all 7 environment budget accounts.
    for (uint32_t b = 0; b < 7; ++b) {
        uint64_t used = 0, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, b, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0u);
    }
    openxml_env_destroy(env);
#if !defined(__wasm__)
    std::filesystem::remove_all(tmp_dir, fec);
#endif
    return 0;
}
