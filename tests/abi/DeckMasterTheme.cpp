/**
 * @file DeckMasterTheme.cpp
 * @brief Regression tests for PresentationML theme palette/font updates,
 *        master/layout edits, layout cloning, dependency-closure invalidation,
 *        savepoint rollback, package validation, and multi-encoding protocol parity.
 */

#include <openxml/c/openxml_render_view.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_master_theme:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_master_theme:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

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
    <a:fmtScheme name="Office"><a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst><a:lnStyleLst><a:ln w="6350"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="12700"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="19050"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst><a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst><a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst></a:fmtScheme>
  </a:themeElements>
</a:theme>)";
}

std::string make_master_xml(const char* name, const char* bg_hex, const char* layout_rid, uint32_t layout_id) {
    return std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
  <p:cSld name=")") + name + R"("><p:bg><p:bgPr><a:solidFill><a:srgbClr val=")" + bg_hex + R"("/></a:solidFill><a:effectLst/></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
  <p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>
  <p:sldLayoutIdLst><p:sldLayoutId id=")" + std::to_string(layout_id) + R"(" r:id=")" + layout_rid + R"("/></p:sldLayoutIdLst>
  <p:txStyles>
    <p:titleStyle><a:lvl1pPr><a:defRPr sz="3200" b="1"><a:solidFill><a:srgbClr val="112233"/></a:solidFill><a:latin typeface="Calibri"/></a:defRPr></a:lvl1pPr></p:titleStyle>
    <p:bodyStyle><a:lvl1pPr><a:defRPr sz="1800"><a:solidFill><a:srgbClr val="334455"/></a:solidFill><a:latin typeface="Arial"/></a:defRPr></a:lvl1pPr></p:bodyStyle>
  </p:txStyles>
</p:sldMaster>)";
}

std::string make_multi_master_pptx() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideMasters/slideMaster2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/ppt/theme/theme2.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/slides/slide3.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/><p:sldMasterId id="2147483649" r:id="rId2"/></p:sldMasterIdLst><p:sldIdLst><p:sldId id="256" r:id="rId3"/><p:sldId id="257" r:id="rId4"/><p:sldId id="258" r:id="rId5"/></p:sldIdLst><p:sldSz cx="12192000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster2.xml"/><Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/><Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/><Relationship Id="rId5" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide3.xml"/></Relationships>)"},
        {"ppt/theme/theme1.xml", make_theme_xml("CorpBlue", "2B579A", "Calibri", "Arial")},
        {"ppt/theme/theme2.xml", make_theme_xml("ForestGreen", "107C10", "Georgia", "Verdana")},
        {"ppt/slideMasters/slideMaster1.xml", make_master_xml("MasterOne", "F0F4F8", "rId1", 2147483650u)},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/></Relationships>)"},
        {"ppt/slideMasters/slideMaster2.xml", make_master_xml("MasterTwo", "FFF8E7", "rId1", 2147483651u)},
        {"ppt/slideMasters/_rels/slideMaster2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme2.xml"/></Relationships>)"},
        {"ppt/slideLayouts/slideLayout1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title"><p:cSld name="LayoutOne"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/></Relationships>)"},
        {"ppt/slideLayouts/slideLayout2.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank"><p:cSld name="LayoutTwo"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster2.xml"/></Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="Overview"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="AccentBox"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="500000" y="500000"/><a:ext cx="2000000" cy="800000"/></a:xfrm><a:prstGeom prst="roundRect"/><a:solidFill><a:schemeClr val="accent1"/></a:solidFill></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr sz="1800"/><a:t>Master 1 Slide 1</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/></Relationships>)"},
        {"ppt/slides/slide2.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="InheritsM1"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide2.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/></Relationships>)"},
        {"ppt/slides/slide3.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="OnMaster2"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide3.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/></Relationships>)"}
    });
}

struct TreeBuilder {
    std::vector<openxml_value_node_t> nodes;
    std::string pool;
    openxml_value_tree_t tree{};

    uint32_t add(uint32_t parent, uint8_t kind, std::string_view key = {}, std::string_view text = {}) {
        openxml_value_node_t n{};
        n.parent_idx = parent;
        n.kind = kind;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(pool.size());
            n.key_len = static_cast<uint32_t>(key.size());
            pool.append(key);
        }
        if (kind == OPENXML_VALUE_KIND_TEXT && !text.empty()) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(text.size());
            pool.append(text);
        }
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        nodes.push_back(n);
        return idx;
    }

    uint32_t add_int(uint32_t parent, std::string_view key, int64_t val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_INTEGER, key);
        nodes[idx].integer_value = val;
        return idx;
    }

    uint32_t add_bool(uint32_t parent, std::string_view key, bool val) {
        const uint32_t idx = add(parent, OPENXML_VALUE_KIND_BOOL, key);
        nodes[idx].integer_value = val ? 1 : 0;
        return idx;
    }

    const openxml_value_tree_t* finalize() {
        tree = {};
        tree.hdr.struct_size = sizeof(tree);
        tree.nodes.ptr = nodes.data();
        tree.nodes.len = static_cast<uint32_t>(nodes.size());
        tree.nodes.elem_stride = sizeof(openxml_value_node_t);
        tree.utf8_pool = sv(pool);
        return &tree;
    }
};

bool contains_part(const openxml_part_change_t* parts, uint32_t count, std::string_view uri,
                   uint32_t* out_kind = nullptr) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        if (eq(parts[i].uri, uri)) {
            if (out_kind) *out_kind = parts[i].kind;
            return true;
        }
    }
    return false;
}

bool pool_contains(const openxml_result_view_t* v, std::string_view needle) noexcept {
    if (!v || !v->utf8_pool.ptr) return false;
    return std::string_view(v->utf8_pool.ptr, v->utf8_pool.byte_len).find(needle) != std::string_view::npos;
}

std::string read_part_text(openxml_doc_t* doc, std::string_view uri) {
    openxml_blob_lease_t* lease = nullptr;
    openxml_str_t u = sv(uri);
    if (openxml_doc_part(doc, &u, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr = nullptr;
    uint64_t sz = 0;
    std::string out;
    if (openxml_blob_data(lease, &ptr, &sz) == OPENXML_OK && ptr && sz)
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(sz));
    openxml_blob_release(lease);
    return out;
}

std::string save_zip_bytes(openxml_doc_t* doc) {
    openxml_blob_lease_t* lease = nullptr;
    if (openxml_doc_save_zip(doc, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr = nullptr;
    uint64_t sz = 0;
    std::string out;
    if (openxml_blob_data(lease, &ptr, &sz) == OPENXML_OK && ptr && sz)
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(sz));
    openxml_blob_release(lease);
    return out;
}

} // namespace

int test_deck_master_theme() {
    const std::string pptx = make_multi_master_pptx();
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &doc), OPENXML_OK);

    // Pin v1 view.
    openxml_view_t* v1 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v1), OPENXML_OK);
    openxml_borrow_t b1{};
    REQUIRE_RC(openxml_view_borrow(v1, &b1), OPENXML_OK);

    // 1. Update theme1 palette + fonts + name.
    {
        TreeBuilder colors;
        const uint32_t root = colors.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        colors.add(root, OPENXML_VALUE_KIND_TEXT, "accent1", "#1B6E8C");
        colors.add(root, OPENXML_VALUE_KIND_TEXT, "accent2", "D95F02");
        colors.add(root, OPENXML_VALUE_KIND_TEXT, "dk1", "101820");
        colors.add(root, OPENXML_VALUE_KIND_TEXT, "lt1", "F7F9FC");

        openxml_cmd_deck_set_theme_colors_fonts_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 0) | (1ull << 2) | (1ull << 3) |
                              (1ull << 4) | (1ull << 5) | (1ull << 7);
        req.master_locator = sv("master:0");
        req.theme_name = sv("SlateTeal");
        req.colors = colors.finalize();
        req.major_latin_font = sv("Segoe UI");
        req.major_east_asia_font = sv("Microsoft YaHei UI");
        req.minor_latin_font = sv("Calibri");

        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 8);
    }

    openxml_view_t* v2 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v2), OPENXML_OK);
    openxml_borrow_t b2{};
    REQUIRE_RC(openxml_view_borrow(v2, &b2), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[32]{};
        REQUIRE_RC(openxml_view_changes(v2, &b1, &cs, parts, 32), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        uint32_t k1 = 0, k2 = 0, km = 0, kl = 0;
        REQUIRE(contains_part(parts, cs.reported, "ppt/theme/theme1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster1.xml", &km) && km == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout1.xml", &kl) && kl == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide1.xml", &k1) && k1 == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide2.xml", &k2) && k2 == OPENXML_CHANGE_KIND_THEME);
        REQUIRE(!contains_part(parts, cs.reported, "ppt/theme/theme2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));
    }

    // Verify pinned v1 stays immutable while v2 reflects updated theme RGBA8 & fonts.
    {
        openxml_result_t *pr1 = nullptr, *pr2 = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(v1, &pr1, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_view_project_deck_presentation(v2, &pr2, nullptr), OPENXML_OK);
        const auto* t0_v1 = openxml_deck_presentation_theme_at(openxml_result_as_deck_presentation(pr1), 0);
        const auto* t0_v2 = openxml_deck_presentation_theme_at(openxml_result_as_deck_presentation(pr2), 0);
        const auto* t1_v2 = openxml_deck_presentation_theme_at(openxml_result_as_deck_presentation(pr2), 1);
        REQUIRE(t0_v1 && eq(t0_v1->theme_name, "CorpBlue") && eq(t0_v1->major_latin_font, "Calibri"));
        REQUIRE(t0_v2 && eq(t0_v2->theme_name, "SlateTeal") && eq(t0_v2->major_latin_font, "Segoe UI") &&
                eq(t0_v2->major_ea_font, "Microsoft YaHei UI"));
        REQUIRE(t1_v2 && eq(t1_v2->theme_name, "ForestGreen"));
        const auto* a1_v1 = openxml_deck_presentation_theme_color_at(openxml_result_as_deck_presentation(pr1), t0_v1->color_start + 4);
        const auto* a1_v2 = openxml_deck_presentation_theme_color_at(openxml_result_as_deck_presentation(pr2), t0_v2->color_start + 4);
        REQUIRE(a1_v1 && a1_v1->base_rgba8 == 0x2B579AFFu);
        REQUIRE(a1_v2 && a1_v2->base_rgba8 == 0x1B6E8CFFu);
        openxml_result_release(pr1);
        openxml_result_release(pr2);
    }

    // 2. Edit master:0 (name, solid background, preserve, text_styles).
    {
        TreeBuilder styles;
        const uint32_t root = styles.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        const uint32_t title = styles.add(root, OPENXML_VALUE_KIND_OBJECT, "title");
        styles.add_int(title, "size_pt", 36);
        styles.add_bool(title, "bold", true);
        styles.add(title, OPENXML_VALUE_KIND_TEXT, "color", "#101820");
        styles.add(title, OPENXML_VALUE_KIND_TEXT, "font", "Segoe UI");
        const uint32_t body = styles.add(root, OPENXML_VALUE_KIND_OBJECT, "body");
        styles.add_int(body, "size_pt100", 1600);
        styles.add(body, OPENXML_VALUE_KIND_TEXT, "color", "2C3E50");

        openxml_cmd_deck_edit_master_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 0) | (1ull << 2) | (1ull << 3) | (1ull << 7) | (1ull << 10) | (1ull << 11);
        req.master_locator = sv("master:0");
        req.name = sv("Corporate Master");
        req.background_kind = sv("solid");
        req.background_color_rgba8 = 0xE6EEF4FFu;
        req.preserve = OPENXML_TRIBOOL_YES;
        req.text_styles = styles.finalize();

        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_edit_master_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
    }

    openxml_view_t* v3 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v3), OPENXML_OK);
    openxml_borrow_t b3{};
    REQUIRE_RC(openxml_view_borrow(v3, &b3), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[32]{};
        REQUIRE_RC(openxml_view_changes(v3, &b2, &cs, parts, 32), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        uint32_t k1 = 0, k2 = 0;
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide1.xml", &k1) && k1 == OPENXML_CHANGE_KIND_MASTER);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide2.xml", &k2) && k2 == OPENXML_CHANGE_KIND_MASTER);
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));

        openxml_result_t* pr3 = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(v3, &pr3, nullptr), OPENXML_OK);
        const auto* m0 = openxml_deck_presentation_master_at(openxml_result_as_deck_presentation(pr3), 0);
        REQUIRE(m0 && eq(m0->name, "Corporate Master") && m0->bg_rgba8 == 0xE6EEF4FFu);
        openxml_result_release(pr3);
    }

    // 3. Edit layout:0 (name, gradient background, show_master_shapes=NO).
    {
        openxml_cmd_deck_edit_master_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 1) | (1ull << 2) | (1ull << 3) | (1ull << 4) | (1ull << 5) | (1ull << 6) | (1ull << 9);
        req.layout_locator = sv("layout:0");
        req.name = sv("Hero Title");
        req.background_kind = sv("gradient");
        req.background_start = sv("1B6E8C");
        req.background_end = sv("0F2940");
        req.background_angle_deg = 135.0;
        req.show_master_shapes = OPENXML_TRIBOOL_NO;

        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_edit_master_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
    }
    openxml_view_t* v4 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v4), OPENXML_OK);
    openxml_borrow_t b4{};
    REQUIRE_RC(openxml_view_borrow(v4, &b4), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[32]{};
        REQUIRE_RC(openxml_view_changes(v4, &b3, &cs, parts, 32), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide1.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster1.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));
    }

    // 4. Clone layout:0 under same master -> MUST narrow to ChangeScope::Parts with zero slide3 invalidation!
    {
        openxml_cmd_deck_clone_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 1) | (1ull << 2) | (1ull << 3);
        req.source_layout_locator = sv("layout:0");
        req.name = sv("Executive Two-Column");
        req.type_attr = sv("twoObj");
        req.preserve = OPENXML_TRIBOOL_YES;
        req.show_master_shapes = OPENXML_TRIBOOL_YES;

        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
    }
    openxml_view_t* v5 = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v5), OPENXML_OK);
    openxml_borrow_t b5{};
    REQUIRE_RC(openxml_view_borrow(v5, &b5), OPENXML_OK);
    {
        openxml_change_set_t cs{};
        openxml_part_change_t parts[32]{};
        REQUIRE_RC(openxml_view_changes(v5, &b4, &cs, parts, 32), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout3.xml"));
        REQUIRE(contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster1.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide3.xml"));

        // Verify list_layouts exposes the cloned layout with unique ID >= 2147483648.
        openxml_cmd_deck_list_layouts_t lreq{};
        lreq.hdr.struct_size = sizeof(lreq);
        openxml_result_t* lres = nullptr;
        REQUIRE_RC(openxml_deck_slides_list_layouts(v5, &lreq, &lres, nullptr), OPENXML_OK);
        const auto* lv = openxml_result_as_value(lres);
        REQUIRE(pool_contains(lv, "Executive Two-Column"));
        REQUIRE(pool_contains(lv, "TwoContent"));
        openxml_result_release(lres);

        // Verify DeckRenderView layout count incremented 2 -> 3.
        openxml_result_t* pr5 = nullptr;
        REQUIRE_RC(openxml_view_project_deck_presentation(v5, &pr5, nullptr), OPENXML_OK);
        const auto* pv5 = openxml_result_as_deck_presentation(pr5);
        REQUIRE(pv5 && pv5->layout_count == 3);
        const auto* cloned_l = openxml_deck_presentation_layout_at(pv5, 1);
        REQUIRE(cloned_l && eq(cloned_l->name, "Executive Two-Column") && cloned_l->master_index == 0);
        openxml_result_release(pr5);
    }

    // Add a slide using the cloned layout.
    {
        openxml_cmd_deck_add_slide_t add{};
        add.hdr.struct_size = sizeof(add);
        add.present_bits[0] = (1ull << 0);
        add.layout = sv("Executive Two-Column");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_add_slide(doc, nullptr, &add, &rcpt, nullptr), OPENXML_OK);
    }

    // Cross-master clone into master:1 -> must leave slideMaster1.xml unchanged.
    {
        const std::string m1_before = read_part_text(doc, "ppt/slideMasters/slideMaster1.xml");
        openxml_cmd_deck_clone_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 0) | (1ull << 1);
        req.source_layout_locator = sv("Hero Title");
        req.name = sv("Alt Two-Column");
        req.target_master_locator = sv("master:1");
        req.type_attr = sv("obj");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "ppt/slideMasters/slideMaster1.xml") == m1_before);
        REQUIRE(read_part_text(doc, "ppt/slideMasters/slideMaster2.xml").find("rId3") != std::string::npos);
        REQUIRE(read_part_text(doc, "ppt/slideLayouts/_rels/slideLayout4.xml.rels").find("slideMaster2.xml") != std::string::npos);
    }

    // 5. Negative preflight rejections (revision must stay unchanged).
    uint32_t st = 0;
    uint64_t rev_before = 0, rev_after = 0;
    REQUIRE_RC(openxml_doc_state(doc, &st, &rev_before), OPENXML_OK);
    {
        // Invalid hex color.
        TreeBuilder bad;
        const uint32_t r = bad.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        bad.add(r, OPENXML_VALUE_KIND_TEXT, "accent1", "NOTHEX");
        openxml_cmd_deck_set_theme_colors_fonts_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 3);
        req.colors = bad.finalize();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    {
        // Unknown color slot.
        TreeBuilder bad;
        const uint32_t r = bad.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        bad.add(r, OPENXML_VALUE_KIND_TEXT, "accent99", "FF0000");
        openxml_cmd_deck_set_theme_colors_fonts_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 3);
        req.colors = bad.finalize();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    {
        // Mismatched master_locator + theme_locator.
        openxml_cmd_deck_set_theme_colors_fonts_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 2);
        req.master_locator = sv("master:0");
        req.theme_locator = sv("theme:1");
        req.theme_name = sv("Conflict");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
    }
    {
        // show_master_shapes rejected on master.
        openxml_cmd_deck_edit_master_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 0) | (1ull << 9);
        req.master_locator = sv("master:0");
        req.show_master_shapes = OPENXML_TRIBOOL_NO;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_edit_master_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    {
        // text_styles rejected on layout.
        TreeBuilder ts;
        const uint32_t r = ts.add(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT);
        const uint32_t t = ts.add(r, OPENXML_VALUE_KIND_OBJECT, "title");
        ts.add_int(t, "size_pt", 24);
        openxml_cmd_deck_edit_master_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 1) | (1ull << 11);
        req.layout_locator = sv("layout:0");
        req.text_styles = ts.finalize();
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_edit_master_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    {
        // Duplicate layout name on target master.
        openxml_cmd_deck_clone_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.source_layout_locator = sv("layout:0");
        req.name = sv("Executive Two-Column");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);
    }
    {
        // Invalid layout type.
        openxml_cmd_deck_clone_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1ull << 1);
        req.source_layout_locator = sv("layout:0");
        req.name = sv("BadTypeLayout");
        req.type_attr = sv("notAValidType");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    {
        // Missing layout.
        openxml_cmd_deck_clone_layout_t req{};
        req.hdr.struct_size = sizeof(req);
        req.source_layout_locator = sv("NoSuchLayout");
        req.name = sv("Ghost");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, nullptr, &req, &rcpt, nullptr), OPENXML_ERR_STALE_LOCATOR);
    }
    REQUIRE_RC(openxml_doc_state(doc, &st, &rev_after), OPENXML_OK);
    REQUIRE(rev_after == rev_before);

    // 6. Savepoint rollback restores theme + layout list cleanly.
    {
        const std::string t1_before = read_part_text(doc, "ppt/theme/theme1.xml");
        const std::string m1_before = read_part_text(doc, "ppt/slideMasters/slideMaster1.xml");
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t mark = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &mark), OPENXML_OK);

        openxml_cmd_deck_set_theme_colors_fonts_t treq{};
        treq.hdr.struct_size = sizeof(treq);
        treq.present_bits[0] = (1ull << 2);
        treq.theme_name = sv("TempRollbackTheme");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(doc, tx, &treq, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_deck_clone_layout_t creq{};
        creq.hdr.struct_size = sizeof(creq);
        creq.source_layout_locator = sv("layout:0");
        creq.name = sv("TempRollbackLayout");
        REQUIRE_RC(openxml_deck_slides_clone_layout(doc, tx, &creq, &rcpt, nullptr), OPENXML_OK);

        REQUIRE_RC(openxml_tx_rollback_to(tx, mark), OPENXML_OK);
        REQUIRE_RC(openxml_tx_rollback(tx), OPENXML_OK);
        openxml_tx_release(tx);

        REQUIRE(read_part_text(doc, "ppt/theme/theme1.xml") == t1_before);
        REQUIRE(read_part_text(doc, "ppt/slideMasters/slideMaster1.xml") == m1_before);
    }

    // 7. Save ZIP & reopen validate -> 0/0/0.
    {
        const std::string saved = save_zip_bytes(doc);
        REQUIRE(!saved.empty());
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, saved.data(), saved.size(), nullptr, &reopened), OPENXML_OK);
        openxml_validation_report_t report{};
        REQUIRE_RC(openxml_doc_validate(reopened, nullptr, &report, nullptr, 0, nullptr), OPENXML_OK);
        REQUIRE(report.historical == 0 && report.current == 0 && report.introduced == 0);
        openxml_doc_release(reopened);
    }

#ifdef TEST_PROTOCOL
    // 8. Protocol parity across JSON / CBOR / MsgPack.
    {
        using namespace openxml::protocol;
        constexpr Encoding encodings[3] = {Encoding::Json, Encoding::Cbor, Encoding::MsgPack};
        std::string saved_theme[3], saved_master[3], saved_layouts[3];
        for (int i = 0; i < 3; ++i) {
            openxml_doc_t* pdoc = nullptr;
            REQUIRE_RC(openxml_doc_open_zip(env, pptx.data(), pptx.size(), nullptr, &pdoc), OPENXML_OK);
            auto run_op = [&](std::string_view name, std::string_view json) -> int {
                auto wire = transcode(Encoding::Json, encodings[i], json);
                if (!wire) return -1;
                openxml_edit_receipt_t rcpt{};
                openxml_error_t* err = nullptr;
                const int rc = execute(pdoc, nullptr, name, encodings[i], *wire, &rcpt, &err);
                if (err) openxml_error_release(err);
                return rc;
            };
            REQUIRE_RC(run_op("deck.set_theme_colors_fonts",
                R"({"master":"master:0","theme_name":"ProtoTheme","colors":{"accent1":"#225588"},"major_latin_font":"Georgia"})"), OPENXML_OK);
            REQUIRE_RC(run_op("deck.edit_master_layout",
                R"({"master":"master:0","name":"ProtoMaster","background_kind":"solid","background_color":"#EEF2F6","preserve":true,"text_styles":{"title":{"size_pt":34,"bold":true,"color":"#112233"}}})"), OPENXML_OK);
            REQUIRE_RC(run_op("deck.clone_layout",
                R"({"source_layout":"layout:0","name":"ProtoClone","type":"twoObj","preserve":true})"), OPENXML_OK);
            saved_theme[i] = read_part_text(pdoc, "ppt/theme/theme1.xml");
            saved_master[i] = read_part_text(pdoc, "ppt/slideMasters/slideMaster1.xml");
            saved_layouts[i] = read_part_text(pdoc, "ppt/slideLayouts/slideLayout3.xml");
            openxml_doc_release(pdoc);
        }
        REQUIRE(saved_theme[0] == saved_theme[1] && saved_theme[1] == saved_theme[2]);
        REQUIRE(saved_master[0] == saved_master[1] && saved_master[1] == saved_master[2]);
        REQUIRE(saved_layouts[0] == saved_layouts[1] && saved_layouts[1] == saved_layouts[2]);
    }
#endif

    openxml_view_release(v5);
    openxml_view_release(v4);
    openxml_view_release(v3);
    openxml_view_release(v2);
    openxml_view_release(v1);
    openxml_doc_release(doc);

    for (uint32_t acct = 0; acct < 7; ++acct) {
        uint64_t used = 0, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, acct, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0);
    }

    // 9. High-slide-count dependency closure (48 slides on master1/theme1, 16 on master2/theme2).
    {
        std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideMasters/slideMaster2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/slideLayouts/slideLayout2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/><Override PartName="/ppt/theme/theme2.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)";
        std::string pres =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/><p:sldMasterId id="2147483649" r:id="rId2"/></p:sldMasterIdLst><p:sldIdLst>)";
        std::string prels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster2.xml"/>)";
        std::vector<ZipEntry> entries = {
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
            {"ppt/theme/theme1.xml", make_theme_xml("BulkBlue", "2B579A", "Calibri", "Arial")},
            {"ppt/theme/theme2.xml", make_theme_xml("BulkGreen", "107C10", "Georgia", "Verdana")},
            {"ppt/slideMasters/slideMaster1.xml", make_master_xml("BulkM1", "F0F4F8", "rId1", 2147483650u)},
            {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/></Relationships>)"},
            {"ppt/slideMasters/slideMaster2.xml", make_master_xml("BulkM2", "FFF8E7", "rId1", 2147483651u)},
            {"ppt/slideMasters/_rels/slideMaster2.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme2.xml"/></Relationships>)"},
            {"ppt/slideLayouts/slideLayout1.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="title"><p:cSld name="BulkL1"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
            {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/></Relationships>)"},
            {"ppt/slideLayouts/slideLayout2.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank"><p:cSld name="BulkL2"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sldLayout>)"},
            {"ppt/slideLayouts/_rels/slideLayout2.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster2.xml"/></Relationships>)"},
        };
        constexpr const char* kBlankSlide =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>)";
        constexpr const char* kLayout1Rel =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/></Relationships>)";
        constexpr const char* kLayout2Rel =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout2.xml"/></Relationships>)";
        for (int i = 1; i <= 64; ++i) {
            const std::string idx = std::to_string(i);
            const std::string rid = "rId" + std::to_string(i + 2);
            ct += "<Override PartName=\"/ppt/slides/slide" + idx + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slide+xml\"/>";
            pres += "<p:sldId id=\"" + std::to_string(255 + i) + "\" r:id=\"" + rid + "\"/>";
            prels += "<Relationship Id=\"" + rid + "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide" + idx + ".xml\"/>";
            entries.push_back({"ppt/slides/slide" + idx + ".xml", kBlankSlide});
            entries.push_back({"ppt/slides/_rels/slide" + idx + ".xml.rels", i <= 48 ? kLayout1Rel : kLayout2Rel});
        }
        ct += "</Types>";
        pres += "</p:sldIdLst><p:sldSz cx=\"12192000\" cy=\"6858000\"/><p:notesSz cx=\"6858000\" cy=\"9144000\"/></p:presentation>";
        prels += "</Relationships>";
        entries.push_back({"[Content_Types].xml", ct});
        entries.push_back({"ppt/presentation.xml", pres});
        entries.push_back({"ppt/_rels/presentation.xml.rels", prels});
        const std::string bulk_pptx = build_zip(entries);

        openxml_doc_t* bdoc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, bulk_pptx.data(), bulk_pptx.size(), nullptr, &bdoc), OPENXML_OK);
        openxml_view_t* bv0 = nullptr;
        REQUIRE_RC(openxml_view_acquire(bdoc, &bv0), OPENXML_OK);
        openxml_borrow_t bb0{};
        REQUIRE_RC(openxml_view_borrow(bv0, &bb0), OPENXML_OK);

        openxml_cmd_deck_set_theme_colors_fonts_t treq{};
        treq.hdr.struct_size = sizeof(treq);
        treq.present_bits[0] = (1ull << 0) | (1ull << 2);
        treq.master_locator = sv("master:0");
        treq.theme_name = sv("BulkUpdatedTheme");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_deck_slides_set_theme_colors_fonts(bdoc, nullptr, &treq, &rcpt, nullptr), OPENXML_OK);

        openxml_view_t* bv1 = nullptr;
        REQUIRE_RC(openxml_view_acquire(bdoc, &bv1), OPENXML_OK);
        openxml_borrow_t bb1{};
        REQUIRE_RC(openxml_view_borrow(bv1, &bb1), OPENXML_OK);
        openxml_change_set_t cs{};
        openxml_part_change_t parts[128]{};
        REQUIRE_RC(openxml_view_changes(bv1, &bb0, &cs, parts, 128), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        REQUIRE(cs.reported == 51u); // theme1 + master1 + layout1 + 48 slides
        for (int i = 1; i <= 48; ++i) {
            uint32_t k = 0;
            REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide" + std::to_string(i) + ".xml", &k) &&
                    k == OPENXML_CHANGE_KIND_THEME);
        }
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideMasters/slideMaster2.xml"));
        REQUIRE(!contains_part(parts, cs.reported, "ppt/slideLayouts/slideLayout2.xml"));
        for (int i = 49; i <= 64; ++i) {
            REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide" + std::to_string(i) + ".xml"));
        }

        openxml_cmd_deck_edit_master_layout_t mreq{};
        mreq.hdr.struct_size = sizeof(mreq);
        mreq.present_bits[0] = (1ull << 0) | (1ull << 2);
        mreq.master_locator = sv("master:0");
        mreq.name = sv("BulkUpdatedMaster");
        REQUIRE_RC(openxml_deck_slides_edit_master_layout(bdoc, nullptr, &mreq, &rcpt, nullptr), OPENXML_OK);

        openxml_view_t* bv2 = nullptr;
        REQUIRE_RC(openxml_view_acquire(bdoc, &bv2), OPENXML_OK);
        REQUIRE_RC(openxml_view_changes(bv2, &bb1, &cs, parts, 128), OPENXML_OK);
        REQUIRE(cs.scope == OPENXML_CHANGE_SCOPE_PARTS);
        REQUIRE(cs.reported == 50u); // master1 + layout1 + 48 slides
        for (int i = 1; i <= 48; ++i) {
            uint32_t k = 0;
            REQUIRE(contains_part(parts, cs.reported, "ppt/slides/slide" + std::to_string(i) + ".xml", &k) &&
                    k == OPENXML_CHANGE_KIND_MASTER);
        }
        for (int i = 49; i <= 64; ++i) {
            REQUIRE(!contains_part(parts, cs.reported, "ppt/slides/slide" + std::to_string(i) + ".xml"));
        }

        openxml_view_release(bv2);
        openxml_view_release(bv1);
        openxml_view_release(bv0);
        openxml_doc_release(bdoc);
    }

    for (uint32_t acct = 0; acct < 7; ++acct) {
        uint64_t used = 0, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, acct, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0);
    }
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}
