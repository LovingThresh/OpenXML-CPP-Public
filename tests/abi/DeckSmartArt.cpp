/**
 * @file DeckSmartArt.cpp
 * @brief Regression tests for PresentationML SmartArt inspection, Tier 1 synchronized in-place edits,
 *        Tier 2 node add/delete across six standard layouts, custom layout gating, savepoint rollback,
 *        package validation, and multi-encoding protocol parity.
 */

#include <openxml/c/openxml_abi.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_smartart:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_smartart:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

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

std::string make_office_smartart_pptx(const char* layout_unique_id, const char* layout_name) {
    std::string data_xml =
        std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<dgm:dataModel xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">
  <dgm:ptLst>
    <dgm:pt modelId="{DOC-ROOT}" type="doc"><dgm:prSet loTypeId=")") + layout_unique_id + R"("/><dgm:spPr/><dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:endParaRPr lang="zh-CN"/></a:p></dgm:t></dgm:pt>
    <dgm:pt modelId="{NODE-A}" type="node"><dgm:prSet/><dgm:spPr><a:solidFill><a:srgbClr val="112233"/></a:solidFill></dgm:spPr><dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN" sz="1400"><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill></a:rPr><a:t>Alpha</a:t></a:r></a:p></dgm:t></dgm:pt>
    <dgm:pt modelId="{NODE-B}" type="node"><dgm:prSet/><dgm:spPr><a:solidFill><a:srgbClr val="445566"/></a:solidFill></dgm:spPr><dgm:t><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN" sz="1400"/><a:t>Beta</a:t></a:r></a:p></dgm:t></dgm:pt>
    <dgm:pt modelId="{PRES-A}" type="pres"><dgm:prSet presAssocID="{NODE-A}"/></dgm:pt>
    <dgm:pt modelId="{PRES-B}" type="pres"><dgm:prSet presAssocID="{NODE-B}"/></dgm:pt>
  </dgm:ptLst>
  <dgm:cxnLst>
    <dgm:cxn modelId="{C1}" type="parOf" srcId="{DOC-ROOT}" destId="{NODE-A}" srcOrd="0" destOrd="0"/>
    <dgm:cxn modelId="{C2}" type="parOf" srcId="{DOC-ROOT}" destId="{NODE-B}" srcOrd="1" destOrd="0"/>
    <dgm:cxn modelId="{P1}" type="presOf" srcId="{NODE-A}" destId="{PRES-A}" srcOrd="0" destOrd="0"/>
    <dgm:cxn modelId="{P2}" type="presOf" srcId="{NODE-B}" destId="{PRES-B}" srcOrd="0" destOrd="0"/>
  </dgm:cxnLst>
  <dgm:extLst>
    <a:ext uri="http://schemas.microsoft.com/office/drawing/2008/diagram">
      <dsp:dataModelExt xmlns:dsp="http://schemas.microsoft.com/office/drawing/2008/diagram" relId="rId5" minVer="http://schemas.openxmlformats.org/drawingml/2006/diagram"/>
    </a:ext>
  </dgm:extLst>
</dgm:dataModel>)";

    std::string layout_xml =
        std::string(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<dgm:layoutDef xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" uniqueId=")") + layout_unique_id + R"(" name=")" + layout_name + R"(">
  <dgm:title val=")" + layout_name + R"("/><dgm:layoutNode name="diagram"/>
</dgm:layoutDef>)";

    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/diagrams/data1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramData+xml"/><Override PartName="/ppt/diagrams/layout1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramLayout+xml"/><Override PartName="/ppt/diagrams/quickStyle1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramStyle+xml"/><Override PartName="/ppt/diagrams/colors1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawingml.diagramColors+xml"/><Override PartName="/ppt/diagrams/drawing1.xml" ContentType="application/vnd.ms-office.drawingml.diagramDrawing+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst><p:sldSz cx="12192000" cy="6858000" type="screen16x9"/></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/></Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="PlainBox"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="100000" cy="100000"/></a:xfrm></p:spPr></p:sp><p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id="10" name="Diagram 10"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr><p:xfrm><a:off x="914400" y="1371600"/><a:ext cx="9144000" cy="4572000"/></p:xfrm><a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/diagram"><dgm:relIds xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" r:dm="rId1" r:lo="rId2" r:qs="rId3" r:cs="rId4"/></a:graphicData></a:graphic></p:graphicFrame></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramData" Target="../diagrams/data1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramLayout" Target="../diagrams/layout1.xml"/><Relationship Id="rId3" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramQuickStyle" Target="../diagrams/quickStyle1.xml"/><Relationship Id="rId4" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/diagramColors" Target="../diagrams/colors1.xml"/><Relationship Id="rId5" Type="http://schemas.microsoft.com/office/2007/relationships/diagramDrawing" Target="../diagrams/drawing1.xml"/></Relationships>)"},
        {"ppt/diagrams/data1.xml", data_xml},
        {"ppt/diagrams/layout1.xml", layout_xml},
        {"ppt/diagrams/quickStyle1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><dgm:styleDef xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" uniqueId="urn:microsoft.com/office/officeart/2005/8/quickstyle/simple1"><dgm:title val="Simple"/><dgm:styleLbl name="node0"/></dgm:styleDef>)"},
        {"ppt/diagrams/colors1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><dgm:colorsDef xmlns:dgm="http://schemas.openxmlformats.org/drawingml/2006/diagram" uniqueId="urn:microsoft.com/office/officeart/2005/8/colors/accent1_2"><dgm:title val="Colorful"/><dgm:styleLbl name="node0"/></dgm:colorsDef>)"},
        {"ppt/diagrams/drawing1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><dsp:drawing xmlns:dsp="http://schemas.microsoft.com/office/drawing/2008/diagram" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><dsp:spTree><dsp:nvGrpSpPr><dsp:cNvPr id="0" name=""/><dsp:cNvGrpSpPr/></dsp:nvGrpSpPr><dsp:grpSpPr/><dsp:sp modelId="{PRES-A}"><dsp:nvSpPr><dsp:cNvPr id="1" name="Shape A"/><dsp:cNvSpPr/></dsp:nvSpPr><dsp:spPr><a:xfrm><a:off x="123456" y="234567"/><a:ext cx="3456789" cy="1234567"/></a:xfrm><a:prstGeom prst="roundRect"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val="112233"/></a:solidFill></dsp:spPr><dsp:txBody><a:bodyPr anchor="ctr"/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN" sz="1400"><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill></a:rPr><a:t>Alpha</a:t></a:r></a:p></dsp:txBody></dsp:sp><dsp:sp modelId="{PRES-B}"><dsp:nvSpPr><dsp:cNvPr id="2" name="Shape B"/><dsp:cNvSpPr/></dsp:nvSpPr><dsp:spPr><a:xfrm><a:off x="4567890" y="234567"/><a:ext cx="3456789" cy="1234567"/></a:xfrm><a:prstGeom prst="roundRect"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val="445566"/></a:solidFill></dsp:spPr><dsp:txBody><a:bodyPr anchor="ctr"/><a:lstStyle/><a:p><a:r><a:rPr lang="zh-CN" sz="1400"/><a:t>Beta</a:t></a:r></a:p></dsp:txBody></dsp:sp></dsp:spTree></dsp:drawing>)"},
    });
}

std::string read_part(openxml_doc_t* doc, std::string_view uri) {
    openxml_blob_lease_t* lease = nullptr;
    openxml_str_t u = sv(uri);
    if (openxml_doc_part(doc, &u, &lease, nullptr) != OPENXML_OK || !lease) return {};
    const void* ptr = nullptr;
    uint64_t sz = 0;
    std::string out;
    if (openxml_blob_data(lease, &ptr, &sz) == OPENXML_OK && ptr && sz) {
        out.assign(static_cast<const char*>(ptr), static_cast<size_t>(sz));
    }
    openxml_blob_release(lease);
    return out;
}

struct NodeInfo {
    std::string model_id, parent_id, text, fill, line, text_color;
    int64_t level = 0, order = 0, x = 0, y = 0, cx = 0, cy = 0;
    bool has_drawing = false;
};

struct InspectData {
    std::string layout_kind, data_uri, drawing_uri;
    bool tier2_supported = false, has_drawing = false;
    int64_t drawing_shape_count = 0;
    std::vector<NodeInfo> nodes;
};

int inspect_smartart(openxml_doc_t* doc, std::string_view slide, std::string_view shape, InspectData& out) {
    out = {};
    openxml_view_t* v = nullptr;
    REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
    openxml_cmd_deck_inspect_smart_art_t req{};
    req.hdr.struct_size = sizeof(req);
    req.slide_locator = sv(slide);
    req.shape_locator = sv(shape);
    openxml_result_t* res = nullptr;
    openxml_error_t* err = nullptr;
    const int rc = openxml_deck_media_charts_inspect_smartart(v, &req, &res, &err);
    if (err) openxml_error_release(err);
    if (rc != OPENXML_OK) { openxml_view_release(v); return rc; }

    const openxml_result_view_t* rv = openxml_result_as_value(res);
    REQUIRE(rv && rv->nodes.ptr && rv->nodes.len >= 1);
    const auto* nodes = static_cast<const openxml_value_node_t*>(rv->nodes.ptr);
    const char* pool = rv->utf8_pool.ptr ? rv->utf8_pool.ptr : "";
    auto key_of = [&](const openxml_value_node_t& n) -> std::string_view {
        return {pool + n.key_offset, n.key_len};
    };
    auto txt_of = [&](const openxml_value_node_t& n) -> std::string {
        return std::string(pool + n.text_offset, n.text_len);
    };

    uint32_t nodes_arr_idx = UINT32_MAX;
    for (uint32_t i = 1; i < rv->nodes.len; ++i) {
        if (nodes[i].parent_idx != 0) continue;
        auto k = key_of(nodes[i]);
        if (k == "layout_kind") out.layout_kind = txt_of(nodes[i]);
        else if (k == "data_uri") out.data_uri = txt_of(nodes[i]);
        else if (k == "drawing_uri") out.drawing_uri = txt_of(nodes[i]);
        else if (k == "tier2_supported") out.tier2_supported = (nodes[i].integer_value != 0);
        else if (k == "has_drawing") out.has_drawing = (nodes[i].integer_value != 0);
        else if (k == "drawing_shape_count") out.drawing_shape_count = nodes[i].integer_value;
        else if (k == "nodes") nodes_arr_idx = i;
    }
    if (nodes_arr_idx != UINT32_MAX) {
        for (uint32_t i = 0; i < rv->nodes.len; ++i) {
            if (nodes[i].parent_idx != nodes_arr_idx) continue;
            NodeInfo ni{};
            for (uint32_t j = 0; j < rv->nodes.len; ++j) {
                if (nodes[j].parent_idx != i) continue;
                auto k = key_of(nodes[j]);
                if (k == "model_id") ni.model_id = txt_of(nodes[j]);
                else if (k == "parent_id") ni.parent_id = txt_of(nodes[j]);
                else if (k == "text") ni.text = txt_of(nodes[j]);
                else if (k == "fill_color") ni.fill = txt_of(nodes[j]);
                else if (k == "line_color") ni.line = txt_of(nodes[j]);
                else if (k == "text_color") ni.text_color = txt_of(nodes[j]);
                else if (k == "level") ni.level = nodes[j].integer_value;
                else if (k == "order") ni.order = nodes[j].integer_value;
                else if (k == "has_drawing_shape") ni.has_drawing = (nodes[j].integer_value != 0);
                else if (k == "x_emu") ni.x = nodes[j].integer_value;
                else if (k == "y_emu") ni.y = nodes[j].integer_value;
                else if (k == "cx_emu") ni.cx = nodes[j].integer_value;
                else if (k == "cy_emu") ni.cy = nodes[j].integer_value;
            }
            out.nodes.push_back(std::move(ni));
        }
    }
    openxml_result_release(res);
    openxml_view_release(v);
    return OPENXML_OK;
}

int validate_zero_introduced(openxml_doc_t* doc, openxml_tx_t* tx = nullptr) {
    openxml_validation_report_t rep{};
    openxml_validation_issue_t issues[16]{};
    REQUIRE_RC(openxml_doc_validate(doc, tx, &rep, issues, 16, nullptr), OPENXML_OK);
    REQUIRE(rep.introduced == 0);
    return 0;
}

int assert_non_overlapping_in_bounds(const InspectData& data, int64_t fw, int64_t fh) {
    for (size_t i = 0; i < data.nodes.size(); ++i) {
        const auto& a = data.nodes[i];
        REQUIRE(a.has_drawing);
        REQUIRE(a.cx > 0 && a.cy > 0);
        REQUIRE(a.x >= 0 && a.y >= 0 && a.x + a.cx <= fw && a.y + a.cy <= fh);
        for (size_t j = i + 1; j < data.nodes.size(); ++j) {
            const auto& b = data.nodes[j];
            const bool overlap = (a.x < b.x + b.cx && b.x < a.x + a.cx &&
                                  a.y < b.y + b.cy && b.y < a.y + a.cy);
            REQUIRE(!overlap);
        }
    }
    return 0;
}

int run_tier1_and_custom_gate(openxml_env_t* env) {
    // 1. Standard Office-style presOf fixture -> Tier 1 in-place edits preserve xfrm verbatim.
    std::string zip = make_office_smartart_pptx("urn:microsoft.com/office/officeart/2005/8/layout/process1", "process1");
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, reinterpret_cast<const uint8_t*>(zip.data()), zip.size(), nullptr, &doc), OPENXML_OK);

    InspectData before;
    REQUIRE(!inspect_smartart(doc, "0", "10", before));
    REQUIRE(before.layout_kind == "basic_process");
    REQUIRE(before.tier2_supported);
    REQUIRE(before.has_drawing);
    REQUIRE(before.drawing_shape_count == 2);
    REQUIRE(before.nodes.size() == 2);
    REQUIRE(before.nodes[0].model_id == "{NODE-A}");
    REQUIRE(before.nodes[0].text == "Alpha");
    REQUIRE(before.nodes[0].x == 123456 && before.nodes[0].y == 234567);

    // Update text with CJK + XML special chars.
    openxml_cmd_deck_edit_smart_art_t upd{};
    upd.hdr.struct_size = sizeof(upd);
    upd.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 3) | (1ull << 10);
    upd.slide_locator = sv("0");
    upd.shape_locator = sv("10");
    upd.node_id = sv("{NODE-A}");
    upd.text = sv("研发阶段 & <交付> \"2027\"");
    upd.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_UPDATE_TEXT;
    openxml_edit_receipt_t rcpt{};
    openxml_error_t* err = nullptr;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &upd, &rcpt, &err), OPENXML_OK);

    // Update colors (fill + line + text).
    openxml_cmd_deck_edit_smart_art_t col{};
    col.hdr.struct_size = sizeof(col);
    col.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 4) | (1ull << 5) | (1ull << 6) | (1ull << 10);
    col.slide_locator = sv("0");
    col.shape_locator = sv("10");
    col.node_id = sv("{NODE-A}");
    col.fill_hex = sv("#aa3300");
    col.line_hex = sv("0055cc");
    col.text_hex = sv("ffee00");
    col.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_SET_COLOR;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &col, &rcpt, &err), OPENXML_OK);

    InspectData after;
    REQUIRE(!inspect_smartart(doc, "0", "10", after));
    REQUIRE(after.nodes[0].text == "研发阶段 & <交付> \"2027\"");
    REQUIRE(after.nodes[0].fill == "AA3300");
    REQUIRE(after.nodes[0].line == "0055CC");
    REQUIRE(after.nodes[0].text_color == "FFEE00");
    REQUIRE(after.nodes[0].x == 123456 && after.nodes[0].y == 234567);
    REQUIRE(after.nodes[0].cx == 3456789 && after.nodes[0].cy == 1234567);
    REQUIRE(after.nodes[1].text == "Beta");

    std::string data_xml = read_part(doc, "ppt/diagrams/data1.xml");
    std::string drw_xml = read_part(doc, "ppt/diagrams/drawing1.xml");
    REQUIRE(data_xml.find("&amp; &lt;交付&gt; \"2027\"") != std::string::npos);
    REQUIRE(drw_xml.find("&amp; &lt;交付&gt; \"2027\"") != std::string::npos);
    REQUIRE(drw_xml.find(R"(<a:xfrm><a:off x="123456" y="234567"/><a:ext cx="3456789" cy="1234567"/></a:xfrm>)") != std::string::npos);
    REQUIRE(!validate_zero_introduced(doc));

    // Error rejections leave revision intact.
    const uint64_t rev_before_err = rcpt.revision;
    openxml_cmd_deck_edit_smart_art_t bad = col;
    bad.fill_hex = sv("NOTHEX");
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &bad, &rcpt, &err), OPENXML_ERR_INVALID_ARGUMENT);
    if (err) openxml_error_release(err);
    bad = upd;
    bad.node_id = sv("{MISSING}");
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &bad, &rcpt, &err), OPENXML_ERR_STALE_LOCATOR);
    if (err) openxml_error_release(err);
    bad = upd;
    bad.shape_locator = sv("2"); // PlainBox is not SmartArt
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &bad, &rcpt, &err), OPENXML_ERR_INVALID_ARGUMENT);
    if (err) openxml_error_release(err);
    openxml_cmd_deck_edit_smart_art_t bad_idx{};
    bad_idx.hdr.struct_size = sizeof(bad_idx);
    bad_idx.present_bits[0] = (1ull << 0) | (1ull << 3) | (1ull << 9) | (1ull << 10);
    bad_idx.slide_locator = sv("0");
    bad_idx.shape_locator = sv("10");
    bad_idx.text = sv("OOB");
    bad_idx.insert_index = 99;
    bad_idx.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_ADD_NODE;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &bad_idx, &rcpt, &err), OPENXML_ERR_INVALID_ARGUMENT);
    if (err) openxml_error_release(err);
    openxml_cmd_deck_edit_smart_art_t del_doc{};
    del_doc.hdr.struct_size = sizeof(del_doc);
    del_doc.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 10);
    del_doc.slide_locator = sv("0");
    del_doc.shape_locator = sv("10");
    del_doc.node_id = sv("{DOC-ROOT}");
    del_doc.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_DELETE_NODE;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &del_doc, &rcpt, &err), OPENXML_ERR_INVALID_ARGUMENT);
    if (err) openxml_error_release(err);
    openxml_cmd_deck_edit_smart_art_t dup_id{};
    dup_id.hdr.struct_size = sizeof(dup_id);
    dup_id.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 3) | (1ull << 10);
    dup_id.slide_locator = sv("0");
    dup_id.shape_locator = sv("10");
    dup_id.node_id = sv("{NODE-A}");
    dup_id.text = sv("Dup");
    dup_id.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_ADD_NODE;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &dup_id, &rcpt, &err), OPENXML_ERR_TX_CONFLICT);
    if (err) openxml_error_release(err);
    uint64_t cur_rev = 0; uint32_t st = 0;
    REQUIRE_RC(openxml_doc_state(doc, &st, &cur_rev), OPENXML_OK);
    REQUIRE(cur_rev == rev_before_err);
    openxml_doc_release(doc);

    // 2. Custom layoutDef: Tier 1 succeeds; Tier 2 without explicit layout_kind returns UNSUPPORTED_REQUIRED.
    std::string custom_zip = make_office_smartart_pptx("urn:example.com/custom/myCustomDiagram", "myCustom");
    REQUIRE_RC(openxml_doc_open_zip(env, reinterpret_cast<const uint8_t*>(custom_zip.data()), custom_zip.size(), nullptr, &doc), OPENXML_OK);
    InspectData ci;
    REQUIRE(!inspect_smartart(doc, "0", "10", ci));
    REQUIRE(ci.layout_kind == "custom");
    REQUIRE(!ci.tier2_supported);
    // Tier 1 still works!
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &upd, &rcpt, &err), OPENXML_OK);
    const uint64_t rev_after_t1 = rcpt.revision;
    // Tier 2 rejected cleanly!
    openxml_cmd_deck_edit_smart_art_t add_custom{};
    add_custom.hdr.struct_size = sizeof(add_custom);
    add_custom.present_bits[0] = (1ull << 0) | (1ull << 3) | (1ull << 10);
    add_custom.slide_locator = sv("0");
    add_custom.shape_locator = sv("10");
    add_custom.text = sv("Gamma");
    add_custom.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_ADD_NODE;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &add_custom, &rcpt, &err), OPENXML_ERR_UNSUPPORTED_REQUIRED);
    if (err) openxml_error_release(err);
    REQUIRE_RC(openxml_doc_state(doc, &st, &cur_rev), OPENXML_OK);
    REQUIRE(cur_rev == rev_after_t1);
    openxml_doc_release(doc);
    return 0;
}

int run_tier2_six_layouts_and_rollback(openxml_env_t* env) {
    const char* layouts[] = {
        "basic_list", "basic_process", "basic_cycle",
        "hierarchy", "basic_matrix", "basic_pyramid"
    };
    const int64_t fw = 8000000, fh = 4200000;
    std::string base_zip = make_office_smartart_pptx("urn:microsoft.com/office/officeart/2005/8/layout/process1", "process1");
    openxml_doc_t* doc = nullptr;
    REQUIRE_RC(openxml_doc_open_zip(env, reinterpret_cast<const uint8_t*>(base_zip.data()), base_zip.size(), nullptr, &doc), OPENXML_OK);

    for (const char* lk : layouts) {
        openxml_bounds_t bounds{};
        bounds.hdr.struct_size = sizeof(bounds);
        bounds.present_bits[0] = 15;
        bounds.left_emu = 500000; bounds.top_emu = 900000;
        bounds.width_emu = fw; bounds.height_emu = fh;

        openxml_cmd_deck_edit_smart_art_t create{};
        create.hdr.struct_size = sizeof(create);
        create.present_bits[0] = (1ull << 3) | (1ull << 7) | (1ull << 8) | (1ull << 10);
        create.slide_locator = sv("0");
        create.layout_kind = sv(lk);
        create.text = sv("Root|Branch A|Branch B");
        create.bounds = &bounds;
        create.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_CREATE;
        openxml_edit_receipt_t rcpt{};
        openxml_error_t* err = nullptr;
        REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &create, &rcpt, &err), OPENXML_OK);
        const std::string shape_id = std::to_string(rcpt.changed);

        InspectData d;
        REQUIRE(!inspect_smartart(doc, "0", shape_id, d));
        REQUIRE(d.layout_kind == lk);
        REQUIRE(d.nodes.size() == 3);
        REQUIRE(!assert_non_overlapping_in_bounds(d, fw, fh));

        // Add node (middle insertion for non-hierarchy, child under Branch A for hierarchy).
        openxml_cmd_deck_edit_smart_art_t add{};
        add.hdr.struct_size = sizeof(add);
        add.slide_locator = sv("0");
        add.shape_locator = sv(shape_id);
        add.text = sv("Added");
        add.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_ADD_NODE;
        if (std::string_view(lk) == "hierarchy") {
            add.present_bits[0] = (1ull << 0) | (1ull << 2) | (1ull << 3) | (1ull << 10);
            add.parent_id = sv("{NODE-2}");
        } else {
            add.present_bits[0] = (1ull << 0) | (1ull << 3) | (1ull << 9) | (1ull << 10);
            add.insert_index = 1;
        }
        REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &add, &rcpt, &err), OPENXML_OK);
        REQUIRE(!inspect_smartart(doc, "0", shape_id, d));
        REQUIRE(d.nodes.size() == 4);
        if (std::string_view(lk) != "hierarchy") {
            REQUIRE(d.nodes[1].text == "Added");
        }
        REQUIRE(!assert_non_overlapping_in_bounds(d, fw, fh));

        // For hierarchy, verify deleting parent without delete_subtree conflicts, then succeeds with delete_subtree=YES.
        if (std::string_view(lk) == "hierarchy") {
            openxml_cmd_deck_edit_smart_art_t del{};
            del.hdr.struct_size = sizeof(del);
            del.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 10);
            del.slide_locator = sv("0");
            del.shape_locator = sv(shape_id);
            del.node_id = sv("{NODE-2}");
            del.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_DELETE_NODE;
            REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &del, &rcpt, &err), OPENXML_ERR_TX_CONFLICT);
            if (err) openxml_error_release(err);
            del.present_bits[0] |= (1ull << 11);
            del.delete_subtree = OPENXML_TRIBOOL_YES;
            REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &del, &rcpt, &err), OPENXML_OK);
            REQUIRE(!inspect_smartart(doc, "0", shape_id, d));
            REQUIRE(d.nodes.size() == 2);
            REQUIRE(!assert_non_overlapping_in_bounds(d, fw, fh));
        } else {
            openxml_cmd_deck_edit_smart_art_t del{};
            del.hdr.struct_size = sizeof(del);
            del.present_bits[0] = (1ull << 0) | (1ull << 1) | (1ull << 10);
            del.slide_locator = sv("0");
            del.shape_locator = sv(shape_id);
            del.node_id = sv("{NODE-4}");
            del.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_DELETE_NODE;
            REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, nullptr, &del, &rcpt, &err), OPENXML_OK);
            REQUIRE(!inspect_smartart(doc, "0", shape_id, d));
            REQUIRE(d.nodes.size() == 3);
            REQUIRE(!assert_non_overlapping_in_bounds(d, fw, fh));
        }
    }

    // Savepoint + rollback test on diagram 10.
    std::string before_data = read_part(doc, "ppt/diagrams/data1.xml");
    openxml_tx_t* tx = nullptr;
    REQUIRE_RC(openxml_tx_begin(doc, nullptr, &tx), OPENXML_OK);
    uint64_t sp = 0;
    REQUIRE_RC(openxml_tx_savepoint(tx, &sp), OPENXML_OK);
    openxml_cmd_deck_edit_smart_art_t add{};
    add.hdr.struct_size = sizeof(add);
    add.present_bits[0] = (1ull << 0) | (1ull << 3) | (1ull << 10);
    add.slide_locator = sv("0");
    add.shape_locator = sv("10");
    add.text = sv("RolledBack");
    add.action = OPENXML_DECK_ACTION_EDIT_SMART_ART_ADD_NODE;
    openxml_edit_receipt_t rcpt{};
    openxml_error_t* err = nullptr;
    REQUIRE_RC(openxml_deck_media_charts_edit_smartart(doc, tx, &add, &rcpt, &err), OPENXML_OK);
    REQUIRE_RC(openxml_tx_rollback_to(tx, sp), OPENXML_OK);
    uint64_t cand = 0;
    REQUIRE_RC(openxml_tx_prepare(tx, &cand, nullptr), OPENXML_OK);
    REQUIRE_RC(openxml_tx_publish(tx, cand), OPENXML_OK);
    openxml_tx_release(tx);
    REQUIRE(read_part(doc, "ppt/diagrams/data1.xml") == before_data);
    REQUIRE(!validate_zero_introduced(doc));

#ifdef TEST_PROTOCOL
    {
        using namespace openxml::protocol;
        for (auto fmt : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
            auto payload = transcode(Encoding::Json, fmt,
                                     R"({"slide":"0","shape":"10","action":"update_text","node_id":"{NODE-B}","text":"Proto"})");
            REQUIRE(payload);
            std::string resp;
            REQUIRE_RC(execute_encoded(doc, nullptr, "deck.edit_smartart", fmt, *payload, resp), OPENXML_OK);
        }
        openxml_view_t* v = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &v), OPENXML_OK);
        for (auto fmt : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) {
            auto qpayload = transcode(Encoding::Json, fmt, R"({"slide":"0","shape":"10"})");
            REQUIRE(qpayload);
            std::string qresp;
            REQUIRE_RC(execute_encoded(doc, v, "deck.inspect_smartart", fmt, *qpayload, qresp), OPENXML_OK);
            auto decoded = transcode(fmt, Encoding::Json, qresp);
            REQUIRE(decoded && decoded->find("Proto") != std::string::npos);
        }
        openxml_view_release(v);
    }
#endif

    openxml_doc_release(doc);
    return 0;
}

} // namespace

int test_deck_smartart() {
    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);
    if (run_tier1_and_custom_gate(env)) { openxml_env_destroy(env); return 1; }
    if (run_tier2_six_layouts_and_rollback(env)) { openxml_env_destroy(env); return 1; }
    for (uint32_t i = 0; i < 7; ++i) {
        uint64_t used = 0, limit = 0;
        REQUIRE_RC(openxml_env_budget(env, i, &used, &limit), OPENXML_OK);
        REQUIRE(used == 0);
    }
    REQUIRE_RC(openxml_env_destroy(env), OPENXML_OK);
    return 0;
}
