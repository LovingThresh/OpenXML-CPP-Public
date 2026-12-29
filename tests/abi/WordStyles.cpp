/**
 * @file WordStyles.cpp
 * @brief Regression tests for Word style definitions, 7-level inheritance chain,
 *        XOR toggle properties, theme color pre-resolution, cycle detection,
 *        Class C Arena lifecycle, numbering, fields, references, TOC, footnotes,
 *        captions, rollback/cancel, ZIP roundtrip, and L3 protocol parity.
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

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "word_styles:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "word_styles:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t str(std::string_view s) {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

std::string_view view_of(openxml_str_t s) {
    return s.ptr ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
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
        put16(20); put16(0x0800); put16(0); put16(0); put16(33);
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
        put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(e.data.size()));
        put32(static_cast<uint32_t>(e.data.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0); put16(0); put16(0); put16(0); put32(0);
        put32(offsets[i]);
        out.append(e.name);
    }
    const uint32_t cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054b50u);
    put16(0); put16(0);
    put16(static_cast<uint16_t>(entries.size()));
    put16(static_cast<uint16_t>(entries.size()));
    put32(cd_size);
    put32(cd_start);
    put16(0);
    return out;
}

std::string read_part_text(openxml_doc_t* doc, std::string_view uri) {
    openxml_view_t* view = nullptr;
    if (openxml_view_acquire(doc, &view) != OPENXML_OK || !view) return {};
    openxml_blob_lease_t* lease = nullptr;
    openxml_str_t u = str(uri);
    std::string result;
    if (openxml_view_part(view, &u, &lease, nullptr) == OPENXML_OK && lease) {
        const void* ptr = nullptr;
        uint64_t len = 0;
        if (openxml_blob_data(lease, &ptr, &len) == OPENXML_OK && ptr) {
            result.assign(static_cast<const char*>(ptr), static_cast<size_t>(len));
        }
        openxml_blob_release(lease);
    }
    openxml_view_release(view);
    return result;
}

// Helper to inspect value tree nodes by key under a parent
const openxml_value_node_t* find_child(const openxml_result_view_t* rv, uint32_t parent, std::string_view key) {
    const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
    const std::string_view pool = view_of(rv->utf8_pool);
    for (uint32_t i = 0; i < rv->nodes.len; ++i) {
        if (nodes[i].parent_idx != parent) continue;
        if (pool.substr(nodes[i].key_offset, nodes[i].key_len) == key) return &nodes[i];
    }
    return nullptr;
}

uint32_t find_child_idx(const openxml_result_view_t* rv, uint32_t parent, std::string_view key) {
    const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
    const std::string_view pool = view_of(rv->utf8_pool);
    for (uint32_t i = 0; i < rv->nodes.len; ++i) {
        if (nodes[i].parent_idx != parent) continue;
        if (pool.substr(nodes[i].key_offset, nodes[i].key_len) == key) return i;
    }
    return UINT32_MAX;
}

std::string_view node_text(const openxml_result_view_t* rv, const openxml_value_node_t* n) {
    if (!n || n->kind != OPENXML_VALUE_KIND_TEXT) return {};
    return view_of(rv->utf8_pool).substr(n->text_offset, n->text_len);
}

std::string build_rich_styles_docx() {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
        R"(<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>)"
        R"(<Override PartName="/word/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    const std::string doc_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering" Target="numbering.xml"/>)"
        R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>)"
        R"(</Relationships>)";
    const std::string theme =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office">)"
        R"(<a:themeElements><a:clrScheme name="Custom">)"
        R"(<a:dk1><a:srgbClr val="101010"/></a:dk1>)"
        R"(<a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>)"
        R"(<a:dk2><a:srgbClr val="202020"/></a:dk2>)"
        R"(<a:lt2><a:srgbClr val="EEEEEE"/></a:lt2>)"
        R"(<a:accent1><a:srgbClr val="2F5597"/></a:accent1>)"
        R"(<a:accent2><a:srgbClr val="C55A11"/></a:accent2>)"
        R"(<a:accent3><a:srgbClr val="A5A5A5"/></a:accent3>)"
        R"(<a:accent4><a:srgbClr val="FFC000"/></a:accent4>)"
        R"(<a:accent5><a:srgbClr val="5B9BD5"/></a:accent5>)"
        R"(<a:accent6><a:srgbClr val="70AD47"/></a:accent6>)"
        R"(<a:hlink><a:srgbClr val="0563C1"/></a:hlink>)"
        R"(<a:folHlink><a:srgbClr val="954F72"/></a:folHlink>)"
        R"(</a:clrScheme></a:themeElements></a:theme>)";
    const std::string styles =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Georgia" w:hAnsi="Georgia"/><w:sz w:val="24"/></w:rPr></w:rPrDefault><w:pPrDefault/></w:docDefaults>)"
        R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
        R"(<w:style w:type="table" w:styleId="GridAccent"><w:name w:val="Grid Accent"/><w:rPr><w:rFonts w:ascii="Verdana"/><w:sz w:val="20"/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="BaseBold"><w:name w:val="Base Bold"/><w:basedOn w:val="Normal"/><w:rPr><w:b/><w:sz w:val="28"/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="ChildToggle"><w:name w:val="Child Toggle"/><w:basedOn w:val="BaseBold"/><w:rPr><w:b/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="GrandChildToggle"><w:name w:val="GrandChild Toggle"/><w:basedOn w:val="ChildToggle"/><w:rPr><w:b/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="ExplicitOff"><w:name w:val="Explicit Off"/><w:basedOn w:val="BaseBold"/><w:rPr><w:b w:val="0"/></w:rPr></w:style>)"
        R"(<w:style w:type="character" w:styleId="CharAccent"><w:name w:val="Char Accent"/><w:rPr><w:b/><w:i/><w:color w:themeColor="accent1" w:themeTint="80"/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="CycleA"><w:name w:val="CycleA"/><w:basedOn w:val="CycleB"/><w:rPr><w:i/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="CycleB"><w:name w:val="CycleB"/><w:basedOn w:val="CycleA"/><w:rPr><w:sz w:val="30"/></w:rPr></w:style>)"
        R"(</w:styles>)";
    const std::string numbering =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:numbering xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:abstractNum w:abstractNumId="0"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/>)"
        R"(<w:rPr><w:rFonts w:ascii="Courier New"/><w:color w:themeColor="accent2" w:themeShade="BF"/></w:rPr></w:lvl></w:abstractNum>)"
        R"(<w:num w:numId="1"><w:abstractNumId w:val="0"/></w:num>)"
        R"(</w:numbering>)";
    const std::string doc =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:body>)"
        // p:0 - docDefaults only (layer 1: Georgia 12pt)
        R"(<w:p><w:r><w:t>Plain docDefaults text</w:t></w:r></w:p>)"
        // p:1 - BaseBold + CharAccent on r:0 (XOR bold -> off, italic -> on, theme accent1 tint 80) + direct override on r:1
        R"(<w:p><w:pPr><w:pStyle w:val="BaseBold"/></w:pPr>)"
        R"(<w:r><w:rPr><w:rStyle w:val="CharAccent"/></w:rPr><w:t>Char toggled</w:t></w:r>)"
        R"(<w:r><w:rPr><w:b/><w:color w:val="FF00AA"/></w:rPr><w:t>Direct override</w:t></w:r></w:p>)"
        // p:2 - ChildToggle (BaseBold + ChildToggle XOR -> bold=NO)
        R"(<w:p><w:pPr><w:pStyle w:val="ChildToggle"/></w:pPr><w:r><w:t>Child XOR off</w:t></w:r></w:p>)"
        // p:3 - GrandChildToggle (BaseBold + ChildToggle + GrandChildToggle XOR -> bold=YES)
        R"(<w:p><w:pPr><w:pStyle w:val="GrandChildToggle"/></w:pPr><w:r><w:t>GrandChild XOR on</w:t></w:r></w:p>)"
        // p:4 - ExplicitOff (BaseBold + b val=0 -> bold=NO)
        R"(<w:p><w:pPr><w:pStyle w:val="ExplicitOff"/></w:pPr><w:r><w:t>Explicit off</w:t></w:r></w:p>)"
        // p:5 - Numbered item 1 (layer 3: Courier New + accent2 shade BF)
        R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>Numbered One</w:t></w:r></w:p>)"
        // p:6 - Numbered item 2
        R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>Numbered Two</w:t></w:r></w:p>)"
        // p:7 - Bookmark + REF fields (one valid, one broken, one stale)
        R"(<w:p><w:bookmarkStart w:id="1" w:name="SecOne"/><w:r><w:t>Section One</w:t></w:r><w:bookmarkEnd w:id="1"/>)"
        R"(<w:fldSimple w:instr=" REF SecOne \h "><w:r><w:t>Old Section Label</w:t></w:r></w:fldSimple>)"
        R"(<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText> REF MissingBm \h </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>Broken</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>)"
        // p:8 - inside table (p:8 in full document traversal) with GridAccent table style (layer 2: Verdana 10pt)
        R"(<w:tbl><w:tblPr><w:tblStyle w:val="GridAccent"/></w:tblPr><w:tr><w:tc><w:p><w:r><w:t>In table</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
        R"(<w:sectPr/>)"
        R"(</w:body></w:document>)";

    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/_rels/document.xml.rels", doc_rels},
        {"word/theme/theme1.xml", theme},
        {"word/styles.xml", styles},
        {"word/numbering.xml", numbering},
        {"word/document.xml", doc},
    });
}

std::string build_minimal_docx_no_styles() {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    const std::string doc =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
        R"(<w:p><w:r><w:t>Hello minimal doc</w:t></w:r></w:p>)"
        R"(<w:sectPr/></w:body></w:document>)";
    return build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/document.xml", doc},
    });
}

int test_seven_level_inheritance_and_theme_colors() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    const std::string zip = build_rich_styles_docx();
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    openxml_view_t* view = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);

    auto inspect_run = [&](std::string_view locator, uint8_t inc_chain, uint8_t res_theme,
                           openxml_result_t** out_res) -> int {
        openxml_cmd_word_inspect_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.target_locator = str(locator);
        if (inc_chain != 0) { req.present_bits[0] |= (UINT64_C(1) << 0); req.include_chain = inc_chain; }
        if (res_theme != 0) { req.present_bits[0] |= (UINT64_C(1) << 1); req.resolve_theme_rgba = res_theme; }
        return openxml_view_inspect_word_style(view, &req, out_res, nullptr);
    };

    // 1) Layer 1: docDefaults (p:0/r:0 -> Georgia 12pt = 1200, source_layer == 1)
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:0/r:0", 0, 0, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(view_of(st->font_family) == "Georgia");
        REQUIRE(st->font_size_pt100 == 1200);
        REQUIRE(st->source_layer == 1u);
        REQUIRE(view_of(st->source_style_id) == "docDefaults");
        REQUIRE(st->bold == OPENXML_TRIBOOL_NO);
        openxml_result_release(res);
    }

    // 2) Layer 5 + XOR toggle + Theme tint: p:1/r:0 (BaseBold bold=ON + CharAccent bold XOR->OFF, italic=ON, accent1 2F5597 tint 80)
    // tint 0x80 = 128: R = round(47*128/255 + 255*127/255) = round(23.59 + 127) = 151 = 0x97
    //                  G = round(85*128/255 + 127) = round(42.67 + 127) = 170 = 0xAA
    //                  B = round(151*128/255 + 127) = round(75.80 + 127) = 203 = 0xCB
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:1/r:0", OPENXML_TRIBOOL_YES, OPENXML_TRIBOOL_YES, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(view_of(st->style_id) == "CharAccent");
        REQUIRE(view_of(st->source_style_id) == "CharAccent");
        REQUIRE(st->source_layer == 5u);
        REQUIRE(st->font_size_pt100 == 1400); // inherited from BaseBold (sz=28)
        REQUIRE(st->bold == OPENXML_TRIBOOL_NO);  // XOR toggled OFF!
        REQUIRE(st->italic == OPENXML_TRIBOOL_YES);
        REQUIRE(st->foreground_rgba8 == 0x97AACBFFu);
        openxml_result_release(res);
    }

    // 2b) Same run with include_chain=NO and resolve_theme_rgba=NO
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:1/r:0", OPENXML_TRIBOOL_NO, OPENXML_TRIBOOL_NO, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(view_of(st->source_style_id).empty());
        REQUIRE(st->foreground_rgba8 == 0u);
        openxml_result_release(res);
    }

    // 3) Layer 6: Direct formatting override (p:1/r:1 -> bold=YES, FF00AAFF, source_layer=6)
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:1/r:1", 0, 0, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(st->source_layer == 6u);
        REQUIRE(view_of(st->source_style_id) == "direct");
        REQUIRE(st->bold == OPENXML_TRIBOOL_YES);
        REQUIRE(st->foreground_rgba8 == 0xFF00AAFFu);
        openxml_result_release(res);
    }

    // 4) Layer 4 XOR chain: ChildToggle (bold OFF), GrandChildToggle (bold ON),
    //    ExplicitOff (style w:b w:val="0" preserves inherited bold ON per ECMA-376 17.7.3.3)
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:2/r:0", 0, 0, &res), OPENXML_OK);
        REQUIRE(openxml_result_as_word_style(res)->bold == OPENXML_TRIBOOL_NO);
        openxml_result_release(res);

        REQUIRE_RC(inspect_run("p:3/r:0", 0, 0, &res), OPENXML_OK);
        REQUIRE(openxml_result_as_word_style(res)->bold == OPENXML_TRIBOOL_YES);
        openxml_result_release(res);

        REQUIRE_RC(inspect_run("p:4/r:0", 0, 0, &res), OPENXML_OK);
        REQUIRE(openxml_result_as_word_style(res)->bold == OPENXML_TRIBOOL_YES);
        openxml_result_release(res);
    }

    // 5) Body run vs numbering symbol separation: body run p:5/r:0 keeps docDefaults (Georgia),
    //    while p:5/num evaluates numbering level rPr (Courier New + accent2 C55A11 shade 0xBF -> 0x94430DFF)
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:5/r:0", 0, 0, &res), OPENXML_OK);
        const auto* body_st = openxml_result_as_word_style(res);
        REQUIRE(body_st != nullptr);
        REQUIRE(view_of(body_st->font_family) == "Georgia");
        REQUIRE(body_st->source_layer == 1u);
        openxml_result_release(res);

        REQUIRE_RC(inspect_run("p:5/num", 0, 0, &res), OPENXML_OK);
        const auto* num_st = openxml_result_as_word_style(res);
        REQUIRE(num_st != nullptr);
        REQUIRE(view_of(num_st->font_family) == "Courier New");
        REQUIRE(num_st->source_layer == 3u);
        REQUIRE(num_st->foreground_rgba8 == 0x94430DFFu);
        openxml_result_release(res);
    }

    // 6) Layer 2 Table style: p:8/r:0 -> Verdana 10pt (1000), source_layer == 2
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:8/r:0", 0, 0, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(view_of(st->font_family) == "Verdana");
        REQUIRE(st->font_size_pt100 == 1000);
        REQUIRE(st->source_layer == 2u);
        REQUIRE(view_of(st->source_style_id) == "GridAccent");
        openxml_result_release(res);
    }

    // 7) Cyclic style detection (style:CycleA -> CycleB -> CycleA terminates cleanly and sets cycle bit)
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("style:CycleA", 0, 0, &res), OPENXML_OK);
        const auto* st = openxml_result_as_word_style(res);
        REQUIRE(st != nullptr);
        REQUIRE(view_of(st->style_id) == "CycleA");
        REQUIRE(st->italic == OPENXML_TRIBOOL_YES);
        REQUIRE(st->font_size_pt100 == 1500); // from CycleB (sz=30)
        REQUIRE((st->present_bits[0] & (UINT64_C(1) << 7)) != 0u);
        REQUIRE((st->present_bits[0] & (UINT64_C(1) << 8)) != 0u);
        REQUIRE(st->cycle_detected == OPENXML_TRIBOOL_YES);
        REQUIRE(st->chain_truncated == OPENXML_TRIBOOL_NO);
        openxml_result_release(res);
    }

    // 8) Stale locators rejected cleanly
    {
        openxml_result_t* res = nullptr;
        REQUIRE_RC(inspect_run("p:99/r:0", 0, 0, &res), OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(res == nullptr);
        REQUIRE_RC(inspect_run("style:DoesNotExist", 0, 0, &res), OPENXML_ERR_STALE_LOCATOR);
        REQUIRE(res == nullptr);
    }

    openxml_view_release(view);
    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_define_style_and_numbering_and_fields() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    const std::string zip = build_rich_styles_docx();
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    // 1) define_style with east_asia_font, indent, hanging, tab_stops, suppress_numbering
    {
        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = str("CN_Clause");
        req.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) |
                              (UINT64_C(1) << 4) | (UINT64_C(1) << 5) | (UINT64_C(1) << 15) |
                              (UINT64_C(1) << 19) | (UINT64_C(1) << 20) | (UINT64_C(1) << 23) |
                              (UINT64_C(1) << 26) | (UINT64_C(1) << 28) | (UINT64_C(1) << 29) |
                              (UINT64_C(1) << 32);
        req.kind = str("paragraph");
        req.name = str("Chinese Clause");
        req.based_on = str("Normal");
        req.font = str("Arial");
        req.east_asia_font = str("SimSun");
        req.size_pt100 = 1100;
        req.space_after_pt100 = 600;
        req.indent_left_pt100 = 3600;
        req.hanging_pt100 = 1800;
        req.bold = OPENXML_TRIBOOL_NO;
        req.keep_next = OPENXML_TRIBOOL_YES;
        req.keep_lines = OPENXML_TRIBOOL_YES;
        req.suppress_numbering = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.revision == 1u && rcpt.changed == 1u);

        const std::string sxml = read_part_text(doc, "word/styles.xml");
        REQUIRE(sxml.find("w:styleId=\"CN_Clause\"") != std::string::npos);
        REQUIRE(sxml.find("w:eastAsia=\"SimSun\"") != std::string::npos);
        REQUIRE(sxml.find("w:b w:val=\"0\"") != std::string::npos);
        REQUIRE(sxml.find("w:left=\"720\"") != std::string::npos);
        REQUIRE(sxml.find("w:hanging=\"360\"") != std::string::npos);
        REQUIRE(sxml.find("w:numId w:val=\"0\"") != std::string::npos);
    }

    // 1b) Reject conflicting suppress_numbering + num_id and self-cycle without bumping revision
    {
        openxml_cmd_word_define_style_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.style_id = str("BadConflict");
        bad.present_bits[0] = (UINT64_C(1) << 24) | (UINT64_C(1) << 32);
        bad.num_id = 5;
        bad.suppress_numbering = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);

        openxml_cmd_word_define_style_t cyc{};
        cyc.hdr.struct_size = sizeof(cyc);
        cyc.style_id = str("SelfLoop");
        cyc.present_bits[0] = (UINT64_C(1) << 2);
        cyc.based_on = str("SelfLoop");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &cyc, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);

        uint32_t st{}; uint64_t rev{};
        REQUIRE_RC(openxml_doc_state(doc, &st, &rev), OPENXML_OK);
        REQUIRE(rev == 1u);
    }

    // 2) inspect_numbering before mutation: 2 numbered paragraphs (p:5, p:6)
    {
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_inspect_numbering_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, &req, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(rv != nullptr);
        const auto* tn = find_child(rv, 0, "total_numbered");
        REQUIRE(tn && tn->integer_value == 2);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    // 3) set_paragraph_numbering: suppress p:5, restart_at=1 on p:6, reject conflict
    {
        openxml_cmd_word_set_paragraph_numbering_t sup{};
        sup.hdr.struct_size = sizeof(sup);
        sup.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 6);
        sup.block_id = str("p:5");
        sup.suppress_numbering = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &sup, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.revision == 2u && rcpt.changed == 1u);

        openxml_cmd_word_set_paragraph_numbering_t rst{};
        rst.hdr.struct_size = sizeof(rst);
        rst.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
        rst.block_id = str("p:6");
        rst.restart_at = 1;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &rst, &rcpt, nullptr), OPENXML_OK);
        {
            uint32_t st{}; uint64_t rev{};
            REQUIRE_RC(openxml_doc_state(doc, &st, &rev), OPENXML_OK);
            REQUIRE(rev == 3u && rcpt.revision == rev && rcpt.changed == 1u); // multi-part write folds into one published revision
        }
        const std::string nxml = read_part_text(doc, "word/numbering.xml");
        REQUIRE(nxml.find("w:startOverride w:val=\"1\"") != std::string::npos);

        // Verify inspect_numbering now reports total_numbered == 1
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_inspect_numbering_t inq{};
        inq.hdr.struct_size = sizeof(inq);
        inq.present_bits[0] = (UINT64_C(1) << 0);
        inq.block_id = str("p:5");
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, &inq, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "total_numbered")->integer_value == 1);
        openxml_result_release(res);
        openxml_view_release(view);

        // Conflict: suppress_numbering + num_id
        openxml_cmd_word_set_paragraph_numbering_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3) | (UINT64_C(1) << 6);
        bad.block_id = str("p:6");
        bad.num_id = 1;
        bad.suppress_numbering = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 4) list_fields + validate_references (1 broken, 1 stale) + update_field + move_field
    {
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_list_fields_t lf{};
        lf.hdr.struct_size = sizeof(lf);
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_LIST_FIELDS, &lf, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "count")->integer_value == 2);
        openxml_result_release(res);

        openxml_cmd_word_validate_references_t vr{};
        vr.hdr.struct_size = sizeof(vr);
        vr.present_bits[0] = (UINT64_C(1) << 0);
        vr.check_stale_labels = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, &vr, &res, nullptr), OPENXML_OK);
        rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "valid")->integer_value == 0);
        REQUIRE(find_child(rv, 0, "broken_count")->integer_value == 1);
        REQUIRE(find_child(rv, 0, "stale_count")->integer_value == 1);
        openxml_result_release(res);
        openxml_view_release(view);

        // Fix f:0 cached text and f:1 target bookmark
        openxml_cmd_word_update_field_t uf0{};
        uf0.hdr.struct_size = sizeof(uf0);
        uf0.field_id = str("f:0");
        uf0.present_bits[0] = (UINT64_C(1) << 3);
        uf0.cached_text = str("Section One");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf0, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_word_update_field_t uf1{};
        uf1.hdr.struct_size = sizeof(uf1);
        uf1.field_id = str("f:1");
        uf1.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3);
        uf1.target_bookmark = str("SecOne");
        uf1.cached_text = str("Section One");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf1, &rcpt, nullptr), OPENXML_OK);

        // Move f:1 to p:0
        openxml_cmd_word_move_field_t mf{};
        mf.hdr.struct_size = sizeof(mf);
        mf.field_id = str("f:1");
        mf.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        mf.block_id = str("p:0");
        mf.position = str("end");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_MOVE_FIELD, &mf, &rcpt, nullptr), OPENXML_OK);

        // Validate references now passes!
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, &vr, &res, nullptr), OPENXML_OK);
        rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "valid")->integer_value == 1);
        REQUIRE(find_child(rv, 0, "broken_count")->integer_value == 0);
        REQUIRE(find_child(rv, 0, "stale_count")->integer_value == 0);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    // 5) add_toc + add_footnote (footnote & endnote) + add_caption (caption & cross-ref)
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_add_toc_t toc{};
        toc.hdr.struct_size = sizeof(toc);
        toc.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 6) | (UINT64_C(1) << 7) | (UINT64_C(1) << 10);
        toc.title_text = str("Contents");
        toc.min_level = 1;
        toc.max_level = 3;
        toc.update_fields_on_open = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_TOC, &toc, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/settings.xml").find("updateFields") != std::string::npos);

        openxml_cmd_word_add_footnote_t fn{};
        fn.hdr.struct_size = sizeof(fn);
        fn.present_bits[0] = (UINT64_C(1) << 0);
        fn.kind = str("footnote");
        fn.body_text = str("Plain docDefaults text");
        fn.text = str("Footnote explanation.");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &fn, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/footnotes.xml").find("Footnote explanation.") != std::string::npos);

        openxml_cmd_word_add_footnote_t en{};
        en.hdr.struct_size = sizeof(en);
        en.present_bits[0] = (UINT64_C(1) << 0);
        en.kind = str("endnote");
        en.body_text = str("Plain docDefaults text");
        en.text = str("Endnote explanation.");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &en, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/endnotes.xml").find("Endnote explanation.") != std::string::npos);

        openxml_cmd_word_add_caption_t cap{};
        cap.hdr.struct_size = sizeof(cap);
        cap.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 4) | (UINT64_C(1) << 5);
        cap.kind = str("Figure");
        cap.description = str("System Architecture");
        cap.chapter_number = 2;
        cap.chapter_numbered = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &cap, &rcpt, nullptr), OPENXML_OK);

        // Save ZIP and reopen to verify full OPC roundtrip
        openxml_blob_lease_t* saved = nullptr;
        REQUIRE_RC(openxml_doc_save_zip(doc, &saved, nullptr), OPENXML_OK);
        const void* zptr = nullptr; uint64_t zlen = 0;
        REQUIRE_RC(openxml_blob_data(saved, &zptr, &zlen), OPENXML_OK);
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zptr, zlen, nullptr, &reopened), OPENXML_OK);

        const std::string dxml = read_part_text(reopened, "word/document.xml");
        REQUIRE(dxml.find("TOCHeading") != std::string::npos);
        REQUIRE(dxml.find("footnoteReference") != std::string::npos);
        REQUIRE(dxml.find("endnoteReference") != std::string::npos);
        REQUIRE(dxml.find("SEQ Figure") != std::string::npos);

        openxml_doc_release(reopened);
        openxml_blob_release(saved);
    }

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_savepoint_rollback_cancel_and_auto_create_styles() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    const std::string zip = build_minimal_docx_no_styles();
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    // 1) Savepoint rollback of auto-created word/styles.xml
    {
        openxml_tx_t* tx = nullptr;
        REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
        uint64_t sp = 0;
        REQUIRE_RC(openxml_tx_savepoint(tx, &sp), OPENXML_OK);

        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = str("TempStyle");
        req.present_bits[0] = (UINT64_C(1) << 4);
        req.font = str("Consolas");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);

        REQUIRE_RC(openxml_tx_rollback_to(tx, sp), OPENXML_OK);
        // Perform a subsequent valid edit on document.xml so publish() actually swaps draft -> root.
        openxml_cmd_word_add_caption_t cap{};
        cap.hdr.struct_size = sizeof(cap);
        cap.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        cap.kind = str("Table");
        cap.description = str("PostRollback");
        REQUIRE_RC(openxml_cmd_exec(doc, tx, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &cap, &rcpt, nullptr), OPENXML_OK);
        uint64_t candidate = 0;
        REQUIRE_RC(openxml_tx_prepare(tx, &candidate, nullptr), OPENXML_OK);
        REQUIRE_RC(openxml_tx_publish(tx, candidate), OPENXML_OK);
        openxml_tx_release(tx);
        REQUIRE(read_part_text(doc, "word/styles.xml").empty());
        REQUIRE(read_part_text(doc, "word/document.xml").find("PostRollback") != std::string::npos);
    }

    // 2) Cancel token stops execution cleanly and retries succeed
    {
        openxml_cancel_t* tok = nullptr;
        REQUIRE_RC(openxml_cancel_create(env, &tok), OPENXML_OK);
        openxml_cancel_request(tok);
        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = str("RetryStyle");
        req.present_bits[0] = (UINT64_C(1) << 4);
        req.font = str("Calibri");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec_cancelable(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr, tok), OPENXML_ERR_CANCELLED);
        openxml_cancel_release(tok);

        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/styles.xml").find("w:styleId=\"RetryStyle\"") != std::string::npos);
    }

#ifdef TEST_PROTOCOL
    // 3) Independent per-encoding L3 protocol parity (JSON, CBOR, MsgPack each define a distinct style)
    {
        using namespace openxml::protocol;
        struct EncCase { Encoding enc; const char* id; const char* font; };
        const EncCase cases[] = {
            {Encoding::Json, "ProtoJsonStyle", "Times New Roman"},
            {Encoding::Cbor, "ProtoCborStyle", "Palatino"},
            {Encoding::MsgPack, "ProtoMsgPackStyle", "Garamond"},
        };
        for (const auto& c : cases) {
            const std::string def_json = std::string(R"({"style_id":")") + c.id +
                                         R"(","font":")" + c.font + R"(","size_pt":12,"bold":true})";
            auto payload = transcode(Encoding::Json, c.enc, def_json);
            REQUIRE(payload.has_value());
            openxml_edit_receipt_t rcpt{};
            REQUIRE_RC(execute(doc, nullptr, "word.define_style", c.enc, *payload, &rcpt, nullptr), OPENXML_OK);
        }
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        for (const auto& c : cases) {
            const std::string insp_json = std::string(R"({"target_locator":"style:)") + c.id + R"("})";
            auto payload = transcode(Encoding::Json, c.enc, insp_json);
            REQUIRE(payload.has_value());
            openxml_result_t* res = nullptr;
            REQUIRE_RC(execute(doc, view, "word.styles.inspect", c.enc, *payload, &res, nullptr), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st && view_of(st->font_family) == c.font && st->font_size_pt100 == 1200 && st->bold == OPENXML_TRIBOOL_YES);
            openxml_result_release(res);
        }
        openxml_view_release(view);
    }
#endif

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_style_evaluation_and_package_edge_cases() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    // 1) Direct false clears inherited bold, direct auto color clears inherited color,
    //    paragraph mark (p:0/mark) evaluates separately from body run (p:0/r:0), and >256B font spills Arena cleanly.
    {
        const std::string long_font(300, 'F');
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/custom/main.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
            R"(<Override PartName="/custom/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
            R"(</Types>)";
        const std::string root_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="custom/main.xml"/>)"
            R"(</Relationships>)";
        const std::string doc_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(</Relationships>)";
        std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<w:style w:type="paragraph" w:styleId="RedBold"><w:rPr><w:b/><w:color w:val="CC1122"/></w:rPr></w:style>)"
            R"(<w:style w:type="paragraph" w:styleId="LongFont"><w:rPr><w:rFonts w:ascii=")" + long_font + R"("/></w:rPr></w:style>)";
        // Build a 66-node chain (Chain0 -> ... -> Chain65) to test truncation flag
        styles += R"(<w:style w:type="paragraph" w:styleId="Chain0"><w:rPr><w:sz w:val="26"/></w:rPr></w:style>)";
        for (int i = 1; i <= 65; ++i) {
            styles += "<w:style w:type=\"paragraph\" w:styleId=\"Chain" + std::to_string(i) +
                      "\"><w:basedOn w:val=\"Chain" + std::to_string(i - 1) + "\"/></w:style>";
        }
        styles += "</w:styles>";
        const std::string doc_xml =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
            R"(<w:p><w:pPr><w:pStyle w:val="RedBold"/><w:rPr><w:i/></w:rPr></w:pPr>)"
            R"(<w:r><w:rPr><w:b w:val="0"/><w:color w:val="auto"/></w:rPr><w:t>Reset</w:t></w:r></w:p>)"
            R"(<w:sectPr/></w:body></w:document>)";
        const std::string zip = build_zip({
            {"[Content_Types].xml", ct},
            {"_rels/.rels", root_rels},
            {"custom/_rels/main.xml.rels", doc_rels},
            {"custom/styles.xml", styles},
            {"custom/main.xml", doc_xml},
        });

        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);

        auto inspect = [&](std::string_view loc, openxml_result_t** out_res) {
            openxml_cmd_word_inspect_style_t req{};
            req.hdr.struct_size = sizeof(req);
            req.target_locator = str(loc);
            return openxml_view_inspect_word_style(view, &req, out_res, nullptr);
        };

        // Direct false clears bold, direct auto clears color (present_bits bit 4 unset), paragraph mark italic does not leak to body run
        {
            openxml_result_t* res = nullptr;
            REQUIRE_RC(inspect("p:0/r:0", &res), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st && st->bold == OPENXML_TRIBOOL_NO && st->italic == OPENXML_TRIBOOL_NO);
            REQUIRE(st->foreground_rgba8 == 0u);
            REQUIRE((st->present_bits[0] & (UINT64_C(1) << 4)) == 0u);
            openxml_result_release(res);
        }
        // Paragraph mark locator evaluates pPr/rPr separately (italic=YES, inherited bold=YES, color=CC1122FF)
        {
            openxml_result_t* res = nullptr;
            REQUIRE_RC(inspect("p:0/mark", &res), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st && st->italic == OPENXML_TRIBOOL_YES && st->bold == OPENXML_TRIBOOL_YES);
            REQUIRE(st->foreground_rgba8 == 0xCC1122FFu);
            REQUIRE((st->present_bits[0] & (UINT64_C(1) << 4)) != 0u);
            openxml_result_release(res);
        }
        // Class C Arena >256B string spill
        {
            openxml_result_t* res = nullptr;
            REQUIRE_RC(inspect("style:LongFont", &res), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st && view_of(st->font_family) == long_font);
            openxml_result_release(res);
        }
        // Deep chain (>64 nodes) sets chain_truncated (bit 8) and NOT cycle_detected (bit 7)
        {
            openxml_result_t* res = nullptr;
            REQUIRE_RC(inspect("style:Chain65", &res), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st != nullptr);
            REQUIRE((st->present_bits[0] & (UINT64_C(1) << 7)) != 0u);
            REQUIRE((st->present_bits[0] & (UINT64_C(1) << 8)) != 0u);
            REQUIRE(st->chain_truncated == OPENXML_TRIBOOL_YES);
            REQUIRE(st->cycle_detected == OPENXML_TRIBOOL_NO);
            openxml_result_release(res);
        }
#ifdef TEST_PROTOCOL
        // L3 JSON receipt preserves null for auto color and exposes cycle_detected / chain_truncated booleans
        {
            using namespace openxml::protocol;
            auto payload = transcode(Encoding::Json, Encoding::Json, R"({"target_locator":"p:0/r:0"})");
            REQUIRE(payload.has_value());
            std::string response;
            REQUIRE_RC(execute_encoded(doc, view, "word.styles.inspect", Encoding::Json, *payload, response), OPENXML_OK);
            REQUIRE(response.find("\"foreground_rgba8\":null") != std::string::npos);
            REQUIRE(response.find("\"cycle_detected\":false") != std::string::npos);
            REQUIRE(response.find("\"chain_truncated\":false") != std::string::npos);

            auto trunc_payload = transcode(Encoding::Json, Encoding::Json, R"({"target_locator":"style:Chain65"})");
            REQUIRE(trunc_payload.has_value());
            response.clear();
            REQUIRE_RC(execute_encoded(doc, view, "word.styles.inspect", Encoding::Json, *trunc_payload, response), OPENXML_OK);
            REQUIRE(response.find("\"chain_truncated\":true") != std::string::npos);
            REQUIRE(response.find("\"cycle_detected\":false") != std::string::npos);
        }
#endif
        openxml_view_release(view);

        // define_style rejects indirect cycle and chain depth > 64, and writes under custom/styles.xml
        openxml_edit_receipt_t rcpt{};
        {
            openxml_cmd_word_define_style_t s1{};
            s1.hdr.struct_size = sizeof(s1);
            s1.style_id = str("IndA");
            s1.present_bits[0] = (UINT64_C(1) << 2);
            s1.based_on = str("IndB");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &s1, &rcpt, nullptr), OPENXML_OK);

            openxml_cmd_word_define_style_t s2{};
            s2.hdr.struct_size = sizeof(s2);
            s2.style_id = str("IndB");
            s2.present_bits[0] = (UINT64_C(1) << 2);
            s2.based_on = str("IndA");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &s2, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);

            openxml_cmd_word_define_style_t deep{};
            deep.hdr.struct_size = sizeof(deep);
            deep.style_id = str("TooDeep");
            deep.present_bits[0] = (UINT64_C(1) << 2);
            deep.based_on = str("Chain65");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &deep, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        // Footnote under non-word/ main part creates custom/footnotes.xml (not word/footnotes.xml)
        {
            openxml_cmd_word_add_footnote_t fn{};
            fn.hdr.struct_size = sizeof(fn);
            fn.present_bits[0] = (UINT64_C(1) << 0);
            fn.kind = str("footnote");
            fn.body_text = str("Reset");
            fn.text = str("Custom dir note");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &fn, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(read_part_text(doc, "custom/footnotes.xml").find("Custom dir note") != std::string::npos);
            REQUIRE(read_part_text(doc, "word/footnotes.xml").empty());
        }
        openxml_doc_release(doc);
    }

    // 2) First define_style("Normal") on minimal doc without styles.xml emits exactly ONE Normal style
    {
        const std::string zip = build_minimal_docx_no_styles();
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);
        openxml_cmd_word_define_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.style_id = str("Normal");
        req.present_bits[0] = (UINT64_C(1) << 4);
        req.font = str("Aptos");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);
        const std::string sxml = read_part_text(doc, "word/styles.xml");
        const auto first = sxml.find("w:styleId=\"Normal\"");
        REQUIRE(first != std::string::npos);
        REQUIRE(sxml.find("w:styleId=\"Normal\"", first + 1) == std::string::npos);
        openxml_doc_release(doc);
    }

    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_numbering_table_and_override_regressions() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
        R"(<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    const std::string doc_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
        R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering" Target="numbering.xml"/>)"
        R"(</Relationships>)";
    const std::string styles =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:style w:type="paragraph" w:styleId="ListStyle"><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr></w:style>)"
        R"(</w:styles>)";
    const std::string numbering =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:numbering xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:abstractNum w:abstractNumId="0"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/></w:lvl></w:abstractNum>)"
        R"(<w:num w:numId="1"><w:abstractNumId w:val="0"/></w:num>)"
        R"(</w:numbering>)";
    // Leading table paragraph is p:0; body paragraphs are p:1 (style-inherited numbering), p:2 (style-inherited), p:3 (plain)
    const std::string doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
        R"(<w:tbl><w:tr><w:tc><w:p><w:r><w:t>CellZero</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
        R"(<w:p><w:pPr><w:pStyle w:val="ListStyle"/></w:pPr><w:r><w:t>ItemOne</w:t></w:r></w:p>)"
        R"(<w:p><w:pPr><w:pStyle w:val="ListStyle"/></w:pPr><w:r><w:t>ItemTwo</w:t></w:r></w:p>)"
        R"(<w:p><w:r><w:t>Unnumbered</w:t></w:r></w:p>)"
        R"(<w:sectPr/></w:body></w:document>)";

    const std::string zip = build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/_rels/document.xml.rels", doc_rels},
        {"word/styles.xml", styles},
        {"word/numbering.xml", numbering},
        {"word/document.xml", doc_xml},
    });
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    // 1) Bare block_id without mutation fields is a clean no-op
    {
        openxml_cmd_word_set_paragraph_numbering_t noop{};
        noop.hdr.struct_size = sizeof(noop);
        noop.present_bits[0] = (UINT64_C(1) << 0);
        noop.block_id = str("p:0");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &noop, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 0u && rcpt.revision == 0u);
    }
    // 2) restart_at on unnumbered p:3 (no base numId) is rejected cleanly
    {
        openxml_cmd_word_set_paragraph_numbering_t bad{};
        bad.hdr.struct_size = sizeof(bad);
        bad.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
        bad.block_id = str("p:3");
        bad.restart_at = 5;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &bad, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }
    // 3) restart_at=5 on style-inherited p:2 clones numId=2 with startOverride=5 while numId=1 stays start=1
    {
        openxml_cmd_word_set_paragraph_numbering_t rst{};
        rst.hdr.struct_size = sizeof(rst);
        rst.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
        rst.block_id = str("p:2");
        rst.restart_at = 5;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &rst, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 1u);

        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_inspect_numbering_t req{};
        req.hdr.struct_size = sizeof(req);
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING, &req, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
        const uint32_t defs_idx = find_child_idx(rv, 0, "definitions");
        REQUIRE(defs_idx != UINT32_MAX);
        int64_t start_num1 = -1, start_num2 = -1;
        for (uint32_t i = 0; i < rv->nodes.len; ++i) {
            if (nodes[i].parent_idx != defs_idx) continue;
            const auto* nid = find_child(rv, i, "num_id");
            const uint32_t lvls_idx = find_child_idx(rv, i, "levels");
            REQUIRE(nid && lvls_idx != UINT32_MAX);
            for (uint32_t j = 0; j < rv->nodes.len; ++j) {
                if (nodes[j].parent_idx != lvls_idx) continue;
                const auto* st = find_child(rv, j, "start");
                if (nid->integer_value == 1 && st) start_num1 = st->integer_value;
                if (nid->integer_value == 2 && st) start_num2 = st->integer_value;
            }
        }
        REQUIRE(start_num1 == 1 && start_num2 == 5);
        // Verify p:0 is CellZero (table paragraph consistent with body indexing)
        const uint32_t paras_idx = find_child_idx(rv, 0, "paragraphs");
        REQUIRE(paras_idx != UINT32_MAX);
        bool saw_p0_cell = false;
        for (uint32_t i = 0; i < rv->nodes.len; ++i) {
            if (nodes[i].parent_idx != paras_idx) continue;
            const auto* bid = find_child(rv, i, "block_id");
            const auto* txt = find_child(rv, i, "text");
            if (bid && node_text(rv, bid) == "p:0" && txt && node_text(rv, txt) == "CellZero") {
                saw_p0_cell = true;
            }
        }
        REQUIRE(saw_p0_cell);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_fields_bookmarks_footnotes_and_captions_regressions() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(<Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    const std::string doc_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings" Target="settings.xml"/>)"
        R"(</Relationships>)";
    const std::string settings =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:settings xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:updateFields w:val="false"/></w:settings>)";
    const std::string doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
        // p:0: nested bookmarks Outer(id=1) containing Inner(id=2), plus XML entity A&amp;B and space before </w:p >
        R"(<w:p><w:bookmarkStart w:id="1" w:name="Outer"/><w:r><w:t xml:space="preserve">Alpha </w:t></w:r>)"
        R"(<w:bookmarkStart w:id="2" w:name="Inner"/><w:r><w:t>A&amp;B</w:t></w:r><w:bookmarkEnd w:id="2"/>)"
        R"(<w:r><w:t xml:space="preserve"> Omega</w:t></w:r><w:bookmarkEnd w:id="1"/></w:p >)"
        // p:1: shared-run field f:0 (PAGEREF Outer \h) with text before begin and after end in same runs, plus rPr on cache
        R"(<w:p><w:r><w:t>PRE:</w:t><w:fldChar w:fldCharType="begin"/></w:r>)"
        R"(<w:r><w:instrText xml:space="preserve"> PAGEREF Outer \h </w:instrText></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="separate"/></w:r>)"
        R"(<w:r><w:rPr><w:b/></w:rPr><w:t>A&amp;B TAIL</w:t></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="end"/><w:t>:POST</w:t></w:r></w:p>)"
        // p:2: nested complex fields f:1 (outer IF) containing f:2 (inner REF Inner)
        R"(<w:p><w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText>IF </w:instrText></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText>REF Inner</w:instrText></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>A&amp;B</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>OK</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>)"
        // p:3: repeated anchor words for occurrence=2 run-splitting test + existing _RefCap10 bookmark
        R"(<w:p><w:bookmarkStart w:id="10" w:name="_RefCap10"/><w:r><w:t>hit one hit two</w:t></w:r><w:bookmarkEnd w:id="10"/></w:p>)"
        // p:4: SEQ field f:3 (non-bookmark) and REF Outer f:4
        R"(<w:p><w:fldSimple w:instr="SEQ Figure \* ARABIC"><w:r><w:t>1</w:t></w:r></w:fldSimple>)"
        R"(<w:fldSimple w:instr="REF Outer \h"><w:r><w:t>Alpha A&amp;B Omega</w:t></w:r></w:fldSimple></w:p>)"
        R"(<w:sectPr/></w:body></w:document>)";

    const std::string zip = build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/_rels/document.xml.rels", doc_rels},
        {"word/settings.xml", settings},
        {"word/document.xml", doc_xml},
    });
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    // 1) Nested bookmarks retain full text: REF Outer with "Alpha A&B Omega" validates cleanly
    {
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_validate_references_t vr{};
        vr.hdr.struct_size = sizeof(vr);
        vr.present_bits[0] = (UINT64_C(1) << 0);
        vr.check_stale_labels = OPENXML_TRIBOOL_YES;
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, &vr, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "valid")->integer_value == 1);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    // 2) Nested field f:1 rejects update_field & move_field with CONFLICT; non-bookmark SEQ f:3 rejects target_bookmark
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_update_field_t uf_nested{};
        uf_nested.hdr.struct_size = sizeof(uf_nested);
        uf_nested.field_id = str("f:1");
        uf_nested.present_bits[0] = (UINT64_C(1) << 3);
        uf_nested.cached_text = str("Changed");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf_nested, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

        openxml_cmd_word_move_field_t mf_nested{};
        mf_nested.hdr.struct_size = sizeof(mf_nested);
        mf_nested.field_id = str("f:1");
        mf_nested.present_bits[0] = (UINT64_C(1) << 0);
        mf_nested.block_id = str("p:0");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_MOVE_FIELD, &mf_nested, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

        openxml_cmd_word_update_field_t uf_seq{};
        uf_seq.hdr.struct_size = sizeof(uf_seq);
        uf_seq.field_id = str("f:3");
        uf_seq.present_bits[0] = (UINT64_C(1) << 0);
        uf_seq.target_bookmark = str("Inner");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf_seq, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
    }

    // 3) update_field on f:0: reject mismatched extract_trailing_text; then update target_bookmark + extract " TAIL"
    //    preserving PAGEREF \h, outer PRE:/:POST, entity A&amp;B (no double-escape), and <w:b/> on extracted run
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_update_field_t bad_trail{};
        bad_trail.hdr.struct_size = sizeof(bad_trail);
        bad_trail.field_id = str("f:0");
        bad_trail.present_bits[0] = (UINT64_C(1) << 4);
        bad_trail.extract_trailing_text = str("NO_MATCH");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &bad_trail, &rcpt, nullptr), OPENXML_ERR_TX_CONFLICT);

        openxml_cmd_word_update_field_t uf{};
        uf.hdr.struct_size = sizeof(uf);
        uf.field_id = str("f:0");
        uf.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 4);
        uf.target_bookmark = str("Inner");
        uf.extract_trailing_text = str(" TAIL");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf, &rcpt, nullptr), OPENXML_OK);

        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find("PAGEREF Inner \\h") != std::string::npos);
        REQUIRE(dxml.find("PRE:") != std::string::npos);
        REQUIRE(dxml.find(":POST") != std::string::npos);
        REQUIRE(dxml.find("A&amp;B") != std::string::npos);
        REQUIRE(dxml.find("A&amp;amp;B") == std::string::npos);
        REQUIRE(dxml.find("<w:rPr><w:b/></w:rPr><w:t xml:space=\"preserve\"> TAIL</w:t>") != std::string::npos);
    }

    // 4) move_field with block_id + anchor_text + occurrence=2 + after_text splits run cleanly; invalid position rejected
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_move_field_t bad_pos{};
        bad_pos.hdr.struct_size = sizeof(bad_pos);
        bad_pos.field_id = str("f:0");
        bad_pos.present_bits[0] = (UINT64_C(1) << 1);
        bad_pos.position = str("sideways");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_MOVE_FIELD, &bad_pos, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);

        openxml_cmd_word_move_field_t mf{};
        mf.hdr.struct_size = sizeof(mf);
        mf.field_id = str("f:0");
        mf.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        mf.block_id = str("p:3");
        mf.position = str("after_text");
        mf.anchor_text = str("hit");
        mf.occurrence = 2;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_MOVE_FIELD, &mf, &rcpt, nullptr), OPENXML_OK);
        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find(">hit one hit</w:t></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/>") != std::string::npos);
        REQUIRE(dxml.find("> two</w:t></w:r>") != std::string::npos);
    }

    // 5) add_toc replaces existing <w:updateFields w:val="false"/> with true
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_add_toc_t toc{};
        toc.hdr.struct_size = sizeof(toc);
        toc.present_bits[0] = (UINT64_C(1) << 10);
        toc.update_fields_on_open = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_TOC, &toc, &rcpt, nullptr), OPENXML_OK);
        const std::string sxml = read_part_text(doc, "word/settings.xml");
        REQUIRE(sxml.find("w:val=\"false\"") == std::string::npos);
        REQUIRE(sxml.find("<w:updateFields w:val=\"true\"/>") != std::string::npos);
    }

    // 6) add_footnote matches decoded entity "A&B" in paragraph closing with </w:p >;
    //    failed add_footnote leaves revision and footnotes.xml untouched
    {
        uint32_t st{}; uint64_t rev_before{};
        REQUIRE_RC(openxml_doc_state(doc, &st, &rev_before), OPENXML_OK);
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_add_footnote_t bad_fn{};
        bad_fn.hdr.struct_size = sizeof(bad_fn);
        bad_fn.body_text = str("NonExistentBodyAnchor");
        bad_fn.text = str("Should not write");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &bad_fn, &rcpt, nullptr), OPENXML_ERR_STALE_LOCATOR);
        uint64_t rev_after{};
        REQUIRE_RC(openxml_doc_state(doc, &st, &rev_after), OPENXML_OK);
        REQUIRE(rev_after == rev_before);
        REQUIRE(read_part_text(doc, "word/footnotes.xml").empty());

        openxml_cmd_word_add_footnote_t fn{};
        fn.hdr.struct_size = sizeof(fn);
        fn.body_text = str("A&B");
        fn.text = str("Entity note");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &fn, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/footnotes.xml").find("Entity note") != std::string::npos);
    }

    // 7) add_caption avoids bookmark id/name collision with existing id="10"/_RefCap10,
    //    and cross_ref_target populates cached text so validate_references passes immediately
    {
        openxml_edit_receipt_t rcpt{};
        openxml_cmd_word_add_caption_t cap{};
        cap.hdr.struct_size = sizeof(cap);
        cap.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        cap.kind = str("Figure");
        cap.description = str("Second Diagram");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &cap, &rcpt, nullptr), OPENXML_OK);
        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find("w:id=\"11\" w:name=\"_RefCap11\"") != std::string::npos);

        openxml_cmd_word_add_caption_t xref{};
        xref.hdr.struct_size = sizeof(xref);
        xref.present_bits[0] = (UINT64_C(1) << 2) | (UINT64_C(1) << 3);
        xref.cross_ref_target = str("_RefCap11");
        xref.cross_ref_prefix = str("See ");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &xref, &rcpt, nullptr), OPENXML_OK);

        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
        openxml_cmd_word_validate_references_t vr{};
        vr.hdr.struct_size = sizeof(vr);
        vr.present_bits[0] = (UINT64_C(1) << 0);
        vr.check_stale_labels = OPENXML_TRIBOOL_YES;
        openxml_result_t* res = nullptr;
        REQUIRE_RC(openxml_view_exec(view, OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES, &vr, &res, nullptr), OPENXML_OK);
        const auto* rv = openxml_result_as_value(res);
        REQUIRE(find_child(rv, 0, "valid")->integer_value == 1);
        REQUIRE(find_child(rv, 0, "stale_count")->integer_value == 0);
        openxml_result_release(res);
        openxml_view_release(view);
    }

    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_default_ns_custom_prefix_and_review_regressions() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    // 1) Default-namespace WordprocessingML document (<document xmlns="...">)
    {
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
            R"(<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
            R"(<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>)"
            R"(<Override PartName="/word/settings.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"/>)"
            R"(</Types>)";
        const std::string root_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
            R"(</Relationships>)";
        const std::string doc_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering" Target="numbering.xml"/>)"
            R"(<Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings" Target="settings.xml"/>)"
            R"(</Relationships>)";
        const std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<styles xmlns="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<style w:type="paragraph" w:default="1" w:styleId="Normal"><name w:val="Normal"/></style>)"
            R"(</styles>)";
        const std::string numbering =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<numbering xmlns="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<abstractNum w:abstractNumId="0"><lvl w:ilvl="0"><start w:val="1"/><numFmt w:val="decimal"/><lvlText w:val="%1."/></lvl></abstractNum>)"
            R"(<abstractNum w:abstractNumId="1"><lvl w:ilvl="0"><start w:val="1"/><numFmt w:val="bullet"/><lvlText w:val="-"/></lvl></abstractNum>)"
            R"(<num w:numId="1"><abstractNumId w:val="0"/></num>)"
            R"(<num w:numId="2"><abstractNumId w:val="1"/></num>)"
            R"(</numbering>)";
        const std::string settings =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<settings xmlns="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><updateFields w:val="false"/></settings>)";
        const std::string doc_xml =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<document xmlns="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><body>)"
            R"(<p><pPr><pStyle w:val="Normal"/><spacing w:after="120"/><pPrChange w:id="1" w:author="A"><pPr/></pPrChange></pPr><r><t>First</t></r></p>)"
            R"(<p><pPr><numPr><ilvl w:val="0"/><numId w:val="1"/></numPr></pPr><r><t>NumA</t></r></p>)"
            R"(<p><pPr><numPr><ilvl w:val="0"/><numId w:val="2"/></numPr></pPr><r><t>NumB</t></r></p>)"
            R"(<p><r><fldChar w:fldCharType="begin"/></r><r><instrText xml:space="preserve"> HYPERLINK "https://x.test/a\l" \L OldBm </instrText></r><r><fldChar w:fldCharType="separate"/></r><r><t>Link</t></r><r><fldChar w:fldCharType="end"/></r></p>)"
            R"(<tbl><tr ><tc><p><r><t>TableAnchor</t></r></p></tc></tr></tbl>)"
            R"(<sectPr/></body></document>)";

        const std::string zip = build_zip({
            {"[Content_Types].xml", ct},
            {"_rels/.rels", root_rels},
            {"word/_rels/document.xml.rels", doc_rels},
            {"word/styles.xml", styles},
            {"word/numbering.xml", numbering},
            {"word/settings.xml", settings},
            {"word/document.xml", doc_xml},
        });
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

        // inspect /num on level WITHOUT <rPr> must NOT report source_layer == 3
        {
            openxml_view_t* view = nullptr;
            REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);
            openxml_cmd_word_inspect_style_t req{};
            req.hdr.struct_size = sizeof(req);
            req.target_locator = str("p:1/num");
            openxml_result_t* res = nullptr;
            REQUIRE_RC(openxml_view_inspect_word_style(view, &req, &res, nullptr), OPENXML_OK);
            const auto* st = openxml_result_as_word_style(res);
            REQUIRE(st && st->source_layer != 3u);
            openxml_result_release(res);
            openxml_view_release(view);
        }

        openxml_edit_receipt_t rcpt{};
        // define_style into default-ns styles.xml
        {
            openxml_cmd_word_define_style_t req{};
            req.hdr.struct_size = sizeof(req);
            req.style_id = str("DefaultNsStyle");
            req.present_bits[0] = (UINT64_C(1) << 4);
            req.font = str("Arial");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &req, &rcpt, nullptr), OPENXML_OK);
        }
        // set_paragraph_numbering inserts numPr before spacing (CT_PPr order) and ignores pPrChange
        {
            openxml_cmd_word_set_paragraph_numbering_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 3) | (UINT64_C(1) << 4);
            req.block_id = str("p:0");
            req.num_id = 1;
            req.ilvl = 0;
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &req, &rcpt, nullptr), OPENXML_OK);
            const std::string dxml = read_part_text(doc, "word/document.xml");
            const auto numpr_pos = dxml.find("numPr");
            const auto sp_pos = dxml.find("<spacing");
            REQUIRE(numpr_pos != std::string::npos && sp_pos != std::string::npos && numpr_pos < sp_pos);
        }
        // multi-target set_paragraph_numbering changing only ilvl preserves each paragraph's own numId
        {
            openxml_str_t bids[] = {str("p:2"), str("p:1"), str("P3"), str("p:1")};
            openxml_cmd_word_set_paragraph_numbering_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 4);
            // SHA-256 of NumB, the first requested paragraph, before sorting and alias deduplication.
            req.expected_content_hash = str("5cdd0c20e32bf78575978367701d94e0d401129d3d0e1a032ea3744f058f5829");
            req.block_ids.ptr = bids;
            req.block_ids.len = 4;
            req.block_ids.elem_stride = sizeof(openxml_str_t);
            req.ilvl = 1;
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &req, &rcpt, nullptr), OPENXML_OK);
            REQUIRE(rcpt.changed == 2);
            const std::string dxml = read_part_text(doc, "word/document.xml");
            REQUIRE(dxml.find("w:ilvl w:val=\"1\"/><w:numId w:val=\"1\"") != std::string::npos);
            REQUIRE(dxml.find("w:ilvl w:val=\"1\"/><w:numId w:val=\"2\"") != std::string::npos);
        }
        // update_field HYPERLINK \L skips \l inside quoted URL and updates bookmark target
        {
            openxml_cmd_word_update_field_t uf{};
            uf.hdr.struct_size = sizeof(uf);
            uf.field_id = str("f:0");
            uf.present_bits[0] = (UINT64_C(1) << 0);
            uf.target_bookmark = str("NewBm");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &uf, &rcpt, nullptr), OPENXML_OK);
            const std::string dxml = read_part_text(doc, "word/document.xml");
            REQUIRE(dxml.find("https://x.test/a\\l") != std::string::npos);
            REQUIRE(dxml.find("\\L NewBm") != std::string::npos);
        }
        // add_toc rejects anchor inside table without corrupting document
        {
            openxml_cmd_word_add_toc_t bad_toc{};
            bad_toc.hdr.struct_size = sizeof(bad_toc);
            bad_toc.present_bits[0] = (UINT64_C(1) << 3);
            bad_toc.anchor = str("TableAnchor");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_TOC, &bad_toc, &rcpt, nullptr), OPENXML_ERR_INVALID_ARGUMENT);
        }
        // add_toc, add_footnote, and add_caption produce valid XML on default-ns doc
        {
            openxml_cmd_word_add_toc_t toc{};
            toc.hdr.struct_size = sizeof(toc);
            toc.present_bits[0] = (UINT64_C(1) << 10);
            toc.update_fields_on_open = OPENXML_TRIBOOL_YES;
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_TOC, &toc, &rcpt, nullptr), OPENXML_OK);

            openxml_cmd_word_add_footnote_t fn{};
            fn.hdr.struct_size = sizeof(fn);
            fn.body_text = str("First");
            fn.text = str("Default ns note");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &fn, &rcpt, nullptr), OPENXML_OK);

            openxml_cmd_word_add_caption_t cap{};
            cap.hdr.struct_size = sizeof(cap);
            cap.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
            cap.kind = str("Figure");
            cap.description = str("DefaultNsFig");
            REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &cap, &rcpt, nullptr), OPENXML_OK);
        }

        // Save ZIP and reopen to prove full well-formed roundtrip
        openxml_blob_lease_t* saved = nullptr;
        REQUIRE_RC(openxml_doc_save_zip(doc, &saved, nullptr), OPENXML_OK);
        const void* zptr = nullptr; uint64_t zlen = 0;
        REQUIRE_RC(openxml_blob_data(saved, &zptr, &zlen), OPENXML_OK);
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zptr, zlen, nullptr, &reopened), OPENXML_OK);
        REQUIRE(read_part_text(reopened, "word/footnotes.xml").find("Default ns note") != std::string::npos);
        openxml_doc_release(reopened);
        openxml_blob_release(saved);
        openxml_doc_release(doc);
    }

    // 2) Custom-prefix WordprocessingML document (<wml:document xmlns:wml="...">)
    {
        const std::string ct =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
            R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
            R"(<Default Extension="xml" ContentType="application/xml"/>)"
            R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
            R"(<Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/>)"
            R"(<Override PartName="/word/numbering.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"/>)"
            R"(</Types>)";
        const std::string root_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
            R"(</Relationships>)";
        const std::string doc_rels =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
            R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
            R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering" Target="numbering.xml"/>)"
            R"(</Relationships>)";
        const std::string styles =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<wml:styles xmlns:wml="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<wml:style wml:type="paragraph" wml:default="1" wml:styleId="Normal"><wml:name wml:val="Normal"/></wml:style>)"
            R"(</wml:styles >)";
        const std::string numbering =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<wml:numbering xmlns:wml="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
            R"(<wml:abstractNum wml:abstractNumId="0"><wml:lvl wml:ilvl="0"><wml:start wml:val="1"/><wml:numFmt wml:val="decimal"/><wml:lvlText wml:val="%1."/></wml:lvl></wml:abstractNum>)"
            R"(<wml:num wml:numId="1"><wml:abstractNumId wml:val="0"/></wml:num>)"
            R"(</wml:numbering >)";
        const std::string doc_xml =
            R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
            R"(<wml:document xmlns:wml="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><wml:body>)"
            R"(<wml:p><wml:pPr><wml:numPr><wml:ilvl wml:val="0"/><wml:numId wml:val="1"/></wml:numPr></wml:pPr><wml:r><wml:t>CustomPrefix</wml:t></wml:r></wml:p>)"
            R"(<wml:sectPr/></wml:body></wml:document>)";

        const std::string zip = build_zip({
            {"[Content_Types].xml", ct},
            {"_rels/.rels", root_rels},
            {"word/_rels/document.xml.rels", doc_rels},
            {"word/styles.xml", styles},
            {"word/numbering.xml", numbering},
            {"word/document.xml", doc_xml},
        });
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);
        openxml_edit_receipt_t rcpt{};

        openxml_cmd_word_define_style_t ds{};
        ds.hdr.struct_size = sizeof(ds);
        ds.style_id = str("WmlStyle");
        ds.present_bits[0] = (UINT64_C(1) << 4);
        ds.font = str("Georgia");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_DEFINE_STYLE, &ds, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/styles.xml").find("wml:styleId=\"WmlStyle\"") != std::string::npos);

        openxml_cmd_word_set_paragraph_numbering_t rst{};
        rst.hdr.struct_size = sizeof(rst);
        rst.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 5);
        rst.block_id = str("p:0");
        rst.restart_at = 3;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING, &rst, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(read_part_text(doc, "word/numbering.xml").find("wml:startOverride wml:val=\"3\"") != std::string::npos);

        openxml_cmd_word_add_toc_t toc{};
        toc.hdr.struct_size = sizeof(toc);
        toc.present_bits[0] = (UINT64_C(1) << 10);
        toc.update_fields_on_open = OPENXML_TRIBOOL_YES;
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_TOC, &toc, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_word_add_footnote_t fn{};
        fn.hdr.struct_size = sizeof(fn);
        fn.body_text = str("CustomPrefix");
        fn.text = str("Wml note");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE, &fn, &rcpt, nullptr), OPENXML_OK);

        openxml_cmd_word_add_caption_t cap{};
        cap.hdr.struct_size = sizeof(cap);
        cap.present_bits[0] = (UINT64_C(1) << 0) | (UINT64_C(1) << 1);
        cap.kind = str("Figure");
        cap.description = str("WmlFig");
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_ADD_CAPTION, &cap, &rcpt, nullptr), OPENXML_OK);

        openxml_blob_lease_t* saved = nullptr;
        REQUIRE_RC(openxml_doc_save_zip(doc, &saved, nullptr), OPENXML_OK);
        const void* zptr = nullptr; uint64_t zlen = 0;
        REQUIRE_RC(openxml_blob_data(saved, &zptr, &zlen), OPENXML_OK);
        openxml_doc_t* reopened = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, zptr, zlen, nullptr, &reopened), OPENXML_OK);
        REQUIRE(read_part_text(reopened, "word/footnotes.xml").find("Wml note") != std::string::npos);
        openxml_doc_release(reopened);
        openxml_blob_release(saved);
        openxml_doc_release(doc);
    }

    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

int test_field_id_aliases_locked_and_evaluate() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
        R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
        R"(<Default Extension="xml" ContentType="application/xml"/>)"
        R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
        R"(</Types>)";
    const std::string root_rels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    const std::string doc_xml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>)"
        R"(<w:p><w:bookmarkStart w:id="1" w:name="Project"/><w:r><w:t>PhaseTwo</w:t></w:r><w:bookmarkEnd w:id="1"/></w:p>)"
        R"(<w:p><w:fldSimple w:instr=" REF Project " w:dirty="true"><w:r><w:t>PhaseOne</w:t></w:r></w:fldSimple>)"
        R"(<w:fldSimple w:instr=" REF Project " w:fldLock="true"><w:r><w:t>LockedVal</w:t></w:r></w:fldSimple>)"
        R"(<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> SEQ </w:instrText></w:r><w:r><w:instrText xml:space="preserve">Item \r 1 </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>0</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> SEQ Item </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>0</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>)"
        R"(<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> REF Pro</w:instrText></w:r><w:r><w:instrText xml:space="preserve">ject \h </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>Old</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>)"
        R"(<w:sectPr/></w:body></w:document>)";

    const std::string zip = build_zip({
        {"[Content_Types].xml", ct},
        {"_rels/.rels", root_rels},
        {"word/document.xml", doc_xml},
    });
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, zip.data(), zip.size(), nullptr, &doc), OPENXML_OK);

    // 1) Locked field fld:1 rejects manual update with CONFLICT.
    {
        openxml_cmd_word_update_field_t req{};
        req.hdr.struct_size = sizeof(req);
        req.field_id = str("fld:1");
        req.present_bits[0] = (UINT64_C(1) << 3);
        req.cached_text = str("Override");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &req, &rcpt, nullptr),
                   OPENXML_ERR_TX_CONFLICT);
    }
    // 2) "fld:0" alias updates unlocked w:fldSimple in place (stays fldSimple, strips w:dirty).
    {
        openxml_cmd_word_update_field_t req{};
        req.hdr.struct_size = sizeof(req);
        req.field_id = str("fld:0");
        req.present_bits[0] = (UINT64_C(1) << 3);
        req.cached_text = str("Interim");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &req, &rcpt, nullptr), OPENXML_OK);
        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find("<w:fldSimple") != std::string::npos);
        REQUIRE(dxml.find("w:dirty") == std::string::npos);
        REQUIRE(dxml.find(">Interim</w:t>") != std::string::npos);
    }
    // 3) evaluate=YES on "all" updates unlocked REF + SEQ (\r 1) while skipping locked fld:1
    //    and preserving split <w:instrText> runs + bold <w:rPr><w:b/></w:rPr>.
    {
        openxml_cmd_word_update_field_t req{};
        req.hdr.struct_size = sizeof(req);
        req.field_id = str("all");
        req.present_bits[0] = (UINT64_C(1) << 5);
        req.evaluate = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &req, &rcpt, nullptr), OPENXML_OK);
        REQUIRE(rcpt.changed == 4u);
        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find("LockedVal") != std::string::npos);
        REQUIRE(dxml.find("w:fldLock=\"true\"") != std::string::npos);
        REQUIRE(dxml.find("<w:r><w:rPr><w:b/></w:rPr><w:t>1</w:t></w:r>") != std::string::npos);
        REQUIRE(dxml.find("<w:r><w:rPr><w:b/></w:rPr><w:t>2</w:t></w:r>") != std::string::npos);
        REQUIRE(dxml.find("<w:instrText xml:space=\"preserve\"> REF Pro</w:instrText>") != std::string::npos);
        REQUIRE(dxml.find("<w:instrText xml:space=\"preserve\">ject \\h </w:instrText>") != std::string::npos);
        REQUIRE(dxml.find("<w:r><w:rPr><w:b/></w:rPr><w:t>PhaseTwo</w:t></w:r>") != std::string::npos);
    }
    // 4) Split <w:instrText> target_bookmark update keeps 2 separate instrText runs.
    {
        openxml_cmd_word_update_field_t req{};
        req.hdr.struct_size = sizeof(req);
        req.field_id = str("fld:4");
        req.present_bits[0] = (UINT64_C(1) << 0);
        req.target_bookmark = str("Section_05");
        openxml_edit_receipt_t rcpt{};
        REQUIRE_RC(openxml_cmd_exec(doc, nullptr, OPENXML_OP_WORD_STYLES_UPDATE_FIELD, &req, &rcpt, nullptr), OPENXML_OK);
        const std::string dxml = read_part_text(doc, "word/document.xml");
        REQUIRE(dxml.find("> REF Sectio</w:instrText>") != std::string::npos);
        REQUIRE(dxml.find(">n_05 \\h </w:instrText>") != std::string::npos);
    }

    openxml_validation_report_t rep{};
    REQUIRE_RC(openxml_doc_validate(doc, nullptr, &rep, nullptr, 0, nullptr), OPENXML_OK);
    REQUIRE(rep.historical == 0 && rep.current == 0 && rep.introduced == 0);
    openxml_doc_release(doc);
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}

} // namespace

int test_word_styles() {
    if (int r = test_seven_level_inheritance_and_theme_colors()) return r;
    if (int r = test_define_style_and_numbering_and_fields()) return r;
    if (int r = test_savepoint_rollback_cancel_and_auto_create_styles()) return r;
    if (int r = test_style_evaluation_and_package_edge_cases()) return r;
    if (int r = test_numbering_table_and_override_regressions()) return r;
    if (int r = test_fields_bookmarks_footnotes_and_captions_regressions()) return r;
    if (int r = test_default_ns_custom_prefix_and_review_regressions()) return r;
    if (int r = test_field_id_aliases_locked_and_evaluate()) return r;
    return 0;
}
