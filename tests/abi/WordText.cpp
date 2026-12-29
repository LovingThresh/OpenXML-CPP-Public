#include <openxml/fluent/Environment.hpp>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#if OPENXML_ENABLE_WORD
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "word_text:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
namespace {
constexpr std::string_view sample = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:v="urn:schemas-microsoft-com:vml">
<w:body><w:p><w:r><w:t>DRAFT 中文 DR</w:t></w:r><w:r><w:t>AFT!</w:t><w:br/><w:t>尾</w:t></w:r></w:p>
<w:p><w:bookmarkStart w:name="Body" w:id="5"/><w:r><w:t>正文</w:t></w:r><w:bookmarkEnd w:id="5"/></w:p>
<w:p><w:r><w:pict><v:shape id="label"><v:textbox><w:txbxContent><w:p><w:r><w:t>正文</w:t></w:r></w:p>
</w:txbxContent></v:textbox></v:shape></w:pict></w:r></w:p><w:sectPr/></w:body>
</w:document></p:xmlData></p:part></p:package>)";

openxml_str_t str(std::string_view text) {
    openxml_str_t result{};
    result.ptr = text.data();
    result.byte_len = static_cast<uint32_t>(text.size());
    return result;
}

auto open(openxml_env_t* env) {
    openxml_doc_t* raw{};
    openxml_doc_open_flat(env, sample.data(), sample.size(), 0, nullptr, &raw);
    return openxml::fluent::Document(raw, openxml_doc_release);
}

std::string part(openxml_doc_t* doc, std::string_view name = "word/document.xml") {
    openxml_view_t* raw{};
    if (openxml_view_acquire(doc, &raw)) return {};
    openxml::fluent::View view(raw, openxml_view_release);
    openxml_blob_lease_t* lease{};
    auto key = str(name);
    if (openxml_view_part(raw, &key, &lease, nullptr)) return {};
    const void* data{};
    uint64_t len{};
    std::string result;
    if (!openxml_blob_data(lease, &data, &len)) result.assign(static_cast<const char*>(data), len);
    openxml_blob_release(lease);
    return result;
}

int rollback(openxml_env_t* env) {
    auto doc = open(env);
    CHECK(doc);
    auto original = part(doc.get());
    CHECK(original.contains("DRAFT"));
    openxml_tx_t* tx{};
    CHECK(!openxml_tx_begin(doc.get(), nullptr, &tx));
    openxml_cmd_word_replace_text_t req{};
    req.hdr.struct_size = sizeof(req);
    req.present_bits[0] = (1u << 3) | (1u << 5);
    req.old = str("DRAFT");
    req.replacement = str("done");
    req.expected_count = 2;
    openxml_edit_receipt_t receipt{};
    auto replace = [&] { return openxml_cmd_exec(doc.get(), tx, OPENXML_OP_WORD_TEXT_REPLACE_TEXT, &req, &receipt, nullptr); };
    CHECK(!replace() && receipt.changed == 2);
    CHECK(replace() == OPENXML_ERR_TX_CONFLICT);
    openxml_tx_release(tx);
    tx = nullptr;
    CHECK(part(doc.get()) == original);
    CHECK(!replace() && receipt.revision == 1 && receipt.changed == 2);
    CHECK(part(doc.get()).contains("done 中文 done"));
    return 0;
}

#ifdef TEST_PROTOCOL
using namespace openxml::protocol;
int encoded(openxml_env_t* env, Encoding encoding) {
    auto doc = open(env);
    CHECK(doc);
    openxml_view_t* raw{};
    CHECK(!openxml_view_acquire(doc.get(), &raw));
    openxml::fluent::View before(raw, openxml_view_release);
    std::string result;
    auto call = [&](std::string_view name, std::string_view args, int code = 0, openxml_view_t* view = nullptr) {
        auto wire = transcode(Encoding::Json, encoding, args);
        std::string out;
        if (!wire) return false;
        auto status = execute_encoded(view ? nullptr : doc.get(), view, name, encoding, *wire, out);
        auto json = transcode(encoding, Encoding::Json, out);
        if (!json) return false;
        result = *json;
        if (status != code) std::fprintf(stderr, "%s\n", result.c_str());
        return status == code;
    };
    const auto original = part(doc.get());
    CHECK(call("word.move_block", R"({"block_id":"00000001","anchor":"00000002","position":123})", OPENXML_ERR_INVALID_ARGUMENT));
    CHECK(part(doc.get()) == original);
    CHECK(call("word.replace_text", R"({"text_occurrence":{"text":"DRAFT"},"new":"x"})", OPENXML_ERR_TX_CONFLICT));
    CHECK(call("word.replace_text", R"({"text_occurrence":{"text":"DRAFT"},"old":"DRAFT","new":"x"})", OPENXML_ERR_INVALID_ARGUMENT));
    CHECK(call("word.replace_text", R"({"text_occurrence":{"text":"draft","match_case":false,"occurrence":2},"new":"终稿"})"));
    CHECK(result.contains(R"("revision":1,"changed":1)") && part(doc.get()).contains("DRAFT 中文 终稿"));
    CHECK(call("word.inspect_text", R"({"block_id":"p:0","action":"runs","include_inline_tokens":true})", 0, before.get()));
    CHECK(result.contains(R"("stable_uid":")"));
    CHECK(result.contains("DRAFT 中文 DRAFT!") && result.contains(R"("kind":"break")") && result.contains("content_hash"));
    CHECK(call("word.format_text_range", R"({"text_occurrence":{"text":"中文 终稿!"},"format":{"bold":true,"color":"#112233"}})"));
    CHECK(call("word.split_paragraph", R"({"block_id":"p:0","second_prepend_runs":[{"text":"次","italic":true}]})"));
    CHECK(call("word.set_text", R"({"block_id":"p:1","expected_content_hash":"stale","text":"no"})", OPENXML_ERR_STALE_LOCATOR));
    CHECK(call("word.set_text", R"({"block_id":"p:1","prepend_runs":[{"text":"<"}],"append_runs":[{"text":">"}]})"));
    CHECK(call("word.apply_style", R"({"block_ids":["p:0","p:1"],"style":"BodyText"})"));
    CHECK(result.contains(R"("changed":2)"));
    CHECK(call("word.replace_textbox_text", R"({"shape_locator":"label","old":"正文","replacement":"标签"})"));
    CHECK(part(doc.get()).contains(">正文<") && part(doc.get()).contains(">标签<"));
    CHECK(call("word.add_paragraph", R"({"runs":[{"text":"one","bold":true},{"text":"two"}],"paragraph_format":{"alignment":"center","space_after_pt":6}})"));
    CHECK(call("word.add_heading", R"({"level":2,"text":"标题","anchor":"p:2","position":"before"})"));
    CHECK(part(doc.get(), "word/styles.xml").contains("Heading2"));
    CHECK(call("word.add_list", R"({"kind":"numbered","start":3,"items":["项目",{"level":1,"runs":[{"text":"条目"}]}]})"));
    CHECK(part(doc.get(), "word/numbering.xml").contains(R"(w:start w:val="3")"));
    CHECK(call("word.add_markdown", R"({"markdown":"# 小节\n**粗体**与*斜体*"})"));
    CHECK(part(doc.get()).contains(">粗体<") && part(doc.get()).contains(">斜体<"));
    CHECK(call("word.manage_hyperlinks", R"({"action":"add_external","block_id":"p:1","url":"https://example.org/?a=1&b=2","text":"链接"})"));
    CHECK(call("word.manage_hyperlinks", R"({"action":"add_internal","block_id":"p:1","anchor":"home","text":"首页"})"));
    const auto saved = part(doc.get());
    CHECK(call("word.manage_hyperlinks", R"({"action":"list","block_id":"p:1"})"));
    CHECK(result.contains(R"("changed":2)") && part(doc.get()) == saved);
    CHECK(!openxml_view_acquire(doc.get(), &raw));
    openxml::fluent::View after(raw, openxml_view_release);
    CHECK(call("word.inspect_text", R"({"action":"runs","block_id":"p:1"})", 0, after.get()));
    CHECK(result.contains("<次尾>链接首页") && result.contains("https://example.org/?a=1&b=2") && result.contains(R"("anchor":"home")"));
    CHECK(call("word.inspect_text", R"({"action":"runs","block_id":"p:0"})", 0, after.get()));
    CHECK(result.contains("112233") && result.contains(R"("bold":true)") && result.contains(R"("style_id":"BodyText")"));
    CHECK(call("word.inspect_text", R"({"story":"body","limit":1,"offset":2})", 0, after.get()));
    CHECK(result.contains(R"("count":1)") && result.contains("标题"));

    CHECK(call("word.list_bookmarks", R"({"scope":"body"})", 0, after.get()));
    CHECK(result.contains(R"("name":"Body")") && result.contains(R"("text":"正文")"));
    CHECK(call("word.replace_bookmark_text", R"({"name":"Body","text":"新正文"})"));
    CHECK(call("word.move_block", R"({"block_id":"p:3","anchor":"p:0","position":"before"})"));
    CHECK(part(doc.get()).find("新正文") < part(doc.get()).find("DRAFT"));
    CHECK(call("word.delete_block", R"({"block_ids":["p:0"]})"));
    CHECK(!part(doc.get()).contains("新正文"));
    CHECK(call("word.set_custom_property", R"({"name":"Project","value":"中 & 英"})"));
    CHECK(call("word.set_custom_property", R"({"name":"Project","action":"get"})"));
    CHECK(result.contains(R"("changed":1)"));
    CHECK(call("word.merge_documents", R"({"source_path":"absent.docx","insert_page_break":true})", OPENXML_ERR_INVALID_ARGUMENT));
    CHECK(call("word.configure_section", R"({"action":"set_final","orientation":"landscape","page_size":"a4","margins":{"left_pt":28.5}})"));
    CHECK(call("word.set_header_footer", R"({"kind":"first","header":{"text":"首页"},"footer":{"page_number":true}})"));
    CHECK(call("word.add_page_break", R"({"kind":"page"})"));
    CHECK(call("word.add_watermark", R"({"text":"草稿","opacity":0.2})"));
    CHECK(call("word.add_drawing", R"({"kind":"textbox","anchor":"p:0","name":"note","text":"Within","insets_pt":{"left":2.5},"alignment":"center"})"));
    CHECK(call("word.insert_drawing_tree", R"({"anchor_locator":"p:0","drawing":{"name":"line","preset":"line","dash":"dot"}})"));
    CHECK(call("word.format_drawing", R"({"shape_locator":"note","line_cap":"round","opacity_pct100k":65000,"end_arrow":"oval","alignment":"right"})"));
    auto edited = part(doc.get());
    CHECK(edited.contains("Within") && edited.contains("val=\"65000\"") && edited.contains("cap=\"rnd\""));
    CHECK(call("word.format_drawing", R"({"shape_locator":"note","dash":"unsupported"})", OPENXML_ERR_INVALID_ARGUMENT));
    CHECK(call("word.add_image", R"({"source":"media/missing.png"})", OPENXML_ERR_STALE_LOCATOR));
    CHECK(edited == part(doc.get()));
    CHECK(call("word.add_chart", R"({"chart_type":"line","categories":["A","B"],"series":[{"name":"Q","values":[1,2.25]}]})"));
    CHECK(part(doc.get(), "word/charts/chart1.xml").contains("<c:lineChart>"));
    CHECK(call("word.add_equation", R"({"omml_xml":"<m:oMath xmlns:m='http://schemas.openxmlformats.org/officeDocument/2006/math'><m:r><m:t>x</m:t></m:r></m:oMath>"})"));
    CHECK(call("word.add_ole_object", R"({"data_base64":"YWJj","file_name":"abc.bin","label_text":"Payload"})"));
    CHECK(part(doc.get(), "word/embeddings/oleObject1.bin") == "abc");
    CHECK(call("package.add_image_resource", R"({"data_base64":"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=","name":"dot.png"})"));
    CHECK(call("word.add_image", R"({"source":"word/media/dot.png","width_pt":24,"height_pt":12,"floating":true,"wrap_mode":"through"})"));
    CHECK(!openxml_view_acquire(doc.get(), &raw));
    openxml::fluent::View finished(raw, openxml_view_release);
    CHECK(call("word.extract_images", R"({"action":"extract"})", 0, finished.get()));
    CHECK(result.contains("dot.png") && result.contains("iVBORw0KGgo"));
    CHECK(call("word.inspect_layout", R"({"section":0})", 0, finished.get()));
    CHECK(result.contains("首页") && result.contains(R"("has_page_number_field":true)"));
    CHECK(result.contains(R"("orientation":"landscape")") && result.contains(R"("left_twips":570)"));
    CHECK(call("word.inspect_layout", "{}", 0, before.get()));
    CHECK(!result.contains("首页") && !result.contains("landscape"));
    return 0;
}
#endif
} // namespace

int cross_run_and_bookmark_rename(openxml_env_t* env) {
    constexpr std::string_view xml = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
<w:body>
<w:p><w:r><w:t>尚</w:t></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>待审</w:t></w:r><w:r><w:t>核</w:t></w:r></w:p>
<w:p><w:bookmarkStart w:id="1" w:name="Clause_005"/><w:r><w:t>条款 005</w:t></w:r><w:bookmarkEnd w:id="1"/></w:p>
<w:p><w:hyperlink w:anchor="Clause_005"><w:r><w:t>转到</w:t></w:r></w:hyperlink></w:p>
<w:sectPr/></w:body></w:document></p:xmlData></p:part></p:package>)";
    openxml_doc_t* raw{};
    CHECK(!openxml_doc_open_flat(env, xml.data(), xml.size(), 0, nullptr, &raw));
    openxml::fluent::Document doc(raw, openxml_doc_release);

    // 1) Cross-run replace preserves bold middle run and does not mint paraId on global replace.
    {
        openxml_cmd_word_replace_text_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (UINT64_C(1) << 3) | (UINT64_C(1) << 5) | (UINT64_C(1) << 7);
        req.old = str("尚待审核");
        req.replacement = str("已经通过");
        req.expected_count = 1;
        req.match_case = OPENXML_TRIBOOL_YES;
        openxml_edit_receipt_t rcpt{};
        CHECK(!openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_WORD_TEXT_REPLACE_TEXT, &req, &rcpt, nullptr));
        const auto out = part(doc.get());
        CHECK(out.contains("<w:r><w:t>已</w:t></w:r>"));
        CHECK(out.contains("<w:r><w:rPr><w:b/></w:rPr><w:t>经通</w:t></w:r>"));
        CHECK(out.contains("<w:r><w:t>过</w:t></w:r>"));
        CHECK(!out.contains("paraId"));
    }
    // 2) Pure bookmark rename (keep_text=YES) + collision rejection + hyperlink UPDATE_ANCHOR.
    {
        openxml_cmd_word_replace_bookmark_text_t ren{};
        ren.hdr.struct_size = sizeof(ren);
        ren.name = str("Clause_005");
        ren.text = str("");
        ren.new_name = str("Article_005");
        ren.keep_text = OPENXML_TRIBOOL_YES;
        ren.present_bits[0] = (UINT64_C(1) << 6) | (UINT64_C(1) << 7);
        openxml_edit_receipt_t rcpt{};
        CHECK(!openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT, &ren, &rcpt, nullptr));
        CHECK(part(doc.get()).contains(R"(w:name="Article_005")"));
        CHECK(part(doc.get()).contains("条款 005"));

        openxml_cmd_word_manage_hyperlinks_t hl{};
        hl.hdr.struct_size = sizeof(hl);
        hl.anchor = str("Clause_005");
        hl.new_anchor = str("Article_005");
        hl.action = OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_UPDATE_ANCHOR;
        hl.present_bits[0] = (UINT64_C(1) << 2) | (UINT64_C(1) << 4) | (UINT64_C(1) << 5);
        CHECK(!openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS, &hl, &rcpt, nullptr));
        CHECK(rcpt.changed == 1);
        CHECK(part(doc.get()).contains(R"(w:anchor="Article_005")"));
    }
    return 0;
}

int mustache_and_indexed_edits(openxml_env_t* env) {
    // 1) Mustache repeating table row {{#rows}}{{line}}/{{amount}}{{/rows}} and conditional {{#F50}}...{{/F50}}.
    constexpr std::string_view tmpl = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml">
<p:xmlData><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
<w:body>
<w:p><w:r><w:t>{{F01}}</w:t></w:r></w:p>
<w:tbl><w:tblGrid><w:gridCol w:w="3600"/><w:gridCol w:w="3600"/></w:tblGrid>
<w:tr><w:tc><w:p><w:r><w:t>Line</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>Amount</w:t></w:r></w:p></w:tc></w:tr>
<w:tr><w:tc><w:p><w:r><w:t>{{#rows}}{{line}}</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>{{amount}}{{/rows}}</w:t></w:r></w:p></w:tc></w:tr>
</w:tbl>
<w:p><w:r><w:t>{{#F50}}需复核{{/F50}}</w:t></w:r></w:p>
<w:p><w:r><w:t>END</w:t></w:r></w:p>
<w:sectPr/></w:body></w:document></p:xmlData></p:part></p:package>)";

    auto add_node = [](std::vector<openxml_value_node_t>& nodes, std::string& pool,
                       uint32_t parent, uint8_t kind, std::string_view key, std::string_view val = {}) -> uint32_t {
        openxml_value_node_t n{};
        n.parent_idx = parent;
        n.kind = kind;
        if (!key.empty()) {
            n.key_offset = static_cast<uint32_t>(pool.size());
            n.key_len = static_cast<uint32_t>(key.size());
            pool.append(key);
        }
        if (kind == OPENXML_VALUE_KIND_TEXT) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(val.size());
            pool.append(val);
        }
        nodes.push_back(n);
        return static_cast<uint32_t>(nodes.size() - 1);
    };

    for (bool f50_empty : {false, true}) {
        openxml_doc_t* raw{};
        CHECK(!openxml_doc_open_flat(env, tmpl.data(), tmpl.size(), 0, nullptr, &raw));
        openxml::fluent::Document doc(raw, openxml_doc_release);

        std::vector<openxml_value_node_t> dn, tn;
        std::string dp, tp;
        uint32_t dr = add_node(dn, dp, UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
        add_node(dn, dp, dr, OPENXML_VALUE_KIND_TEXT, "F01", " A & <B> ");
        add_node(dn, dp, dr, OPENXML_VALUE_KIND_TEXT, "F50", f50_empty ? "" : "值-50");

        uint32_t tr = add_node(tn, tp, UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
        uint32_t ra = add_node(tn, tp, tr, OPENXML_VALUE_KIND_ARRAY, "rows");
        for (int i = 1; i <= 3; ++i) {
            uint32_t ro = add_node(tn, tp, ra, OPENXML_VALUE_KIND_OBJECT, {});
            add_node(tn, tp, ro, OPENXML_VALUE_KIND_TEXT, "line", std::to_string(i));
            add_node(tn, tp, ro, OPENXML_VALUE_KIND_TEXT, "amount", std::to_string(100 + i));
        }

        openxml_value_tree_t dt{}, tt{};
        dt.hdr.struct_size = sizeof(dt);
        dt.nodes = {dn.data(), static_cast<uint32_t>(dn.size()), sizeof(openxml_value_node_t)};
        dt.utf8_pool = str(dp);
        tt.hdr.struct_size = sizeof(tt);
        tt.nodes = {tn.data(), static_cast<uint32_t>(tn.size()), sizeof(openxml_value_node_t)};
        tt.utf8_pool = str(tp);

        openxml_cmd_word_fill_template_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = 3u;
        req.data = &dt;
        req.tables = &tt;
        openxml_edit_receipt_t rcpt{};
        CHECK(!openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE, &req, &rcpt, nullptr));
        const auto out = part(doc.get());
        CHECK(out.contains(" A &amp; &lt;B&gt; "));
        CHECK(out.contains(">101<") && out.contains(">102<") && out.contains(">103<"));
        CHECK(!out.contains("{{#") && !out.contains("{{/"));
        CHECK(!out.contains("paraId"));
        CHECK(!out.contains("retired"));
        if (f50_empty) CHECK(!out.contains("需复核"));
        else CHECK(out.contains("需复核"));
        openxml_validation_report_t vrep{};
        CHECK(!openxml_doc_validate(doc.get(), nullptr, &vrep, nullptr, 0, nullptr));
        CHECK(vrep.historical == 0 && vrep.current == 0 && vrep.introduced == 0);
    }

    // 2) Sequential indexed-paragraph edits (same-length delta==0 and growing/shrinking delta!=0) + savepoint rollback.
    {
        auto crc32 = [](const char* data, size_t len) -> uint32_t {
            uint32_t crc = 0xFFFFFFFFu;
            for (size_t i = 0; i < len; ++i) {
                crc ^= static_cast<unsigned char>(data[i]);
                for (int b = 0; b < 8; ++b) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
            return ~crc;
        };
        auto build_zip = [&](const std::vector<std::pair<std::string, std::string>>& entries) {
            std::string out;
            std::vector<uint32_t> offs;
            auto u16 = [&](uint16_t v) { out.push_back(char(v & 0xFF)); out.push_back(char((v >> 8) & 0xFF)); };
            auto u32 = [&](uint32_t v) { for (int k = 0; k < 4; ++k) out.push_back(char((v >> (8 * k)) & 0xFF)); };
            for (const auto& [name, data] : entries) {
                offs.push_back(static_cast<uint32_t>(out.size()));
                uint32_t c = crc32(data.data(), data.size());
                u32(0x04034b50u); u16(20); u16(0x0800); u16(0); u16(0); u16(33);
                u32(c); u32(uint32_t(data.size())); u32(uint32_t(data.size()));
                u16(uint16_t(name.size())); u16(0); out.append(name); out.append(data);
            }
            uint32_t cd = static_cast<uint32_t>(out.size());
            for (size_t i = 0; i < entries.size(); ++i) {
                const auto& [name, data] = entries[i];
                uint32_t c = crc32(data.data(), data.size());
                u32(0x02014b50u); u16(20); u16(20); u16(0x0800); u16(0); u16(0); u16(33);
                u32(c); u32(uint32_t(data.size())); u32(uint32_t(data.size()));
                u16(uint16_t(name.size())); u16(0); u16(0); u16(0); u16(0); u32(0); u32(offs[i]);
                out.append(name);
            }
            uint32_t cdsz = static_cast<uint32_t>(out.size()) - cd;
            u32(0x06054b50u); u16(0); u16(0); u16(uint16_t(entries.size())); u16(uint16_t(entries.size()));
            u32(cdsz); u32(cd); u16(0);
            return out;
        };
        std::string body = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
                           R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml"><w:body>)";
        for (int i = 0; i < 20; ++i) {
            char pid[16];
            std::snprintf(pid, sizeof(pid), "1000%04d", i + 1);
            body += "<w:p w14:paraId=\"" + std::string(pid) + "\"><w:r><w:t>P" + std::to_string(i) + " 待审</w:t></w:r></w:p>";
        }
        body += "<w:sectPr/></w:body></w:document>";
        const std::string z = build_zip({
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"},
            {"word/document.xml", body},
        });
        openxml_doc_t* raw{};
        CHECK(!openxml_doc_open_zip(env, z.data(), z.size(), nullptr, &raw));
        openxml::fluent::Document doc(raw, openxml_doc_release);

        auto replace_p = [&](int idx, std::string_view old_s, std::string_view new_s, openxml_tx_t* tx = nullptr) {
            std::string bid = "p:" + std::to_string(idx);
            openxml_cmd_word_replace_text_t req{};
            req.hdr.struct_size = sizeof(req);
            req.present_bits[0] = (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7);
            req.block_id = str(bid);
            req.old = str(old_s);
            req.replacement = str(new_s);
            req.expected_count = 1;
            req.match_case = OPENXML_TRIBOOL_YES;
            openxml_edit_receipt_t rcpt{};
            return openxml_cmd_exec(doc.get(), tx, OPENXML_OP_WORD_TEXT_REPLACE_TEXT, &req, &rcpt, nullptr) == OPENXML_OK && rcpt.changed == 1;
        };

        for (int i = 0; i < 5; ++i) CHECK(replace_p(i, "待审", "通过"));           // delta == 0
        for (int i = 5; i < 8; ++i) CHECK(replace_p(i, "待审", "已经全部通过"));   // delta > 0
        for (int i = 8; i < 10; ++i) CHECK(replace_p(i, "待审", "OK"));            // delta < 0

        openxml_tx_t* tx{};
        uint64_t sp = 0;
        CHECK(!openxml_tx_begin(doc.get(), nullptr, &tx));
        CHECK(!openxml_tx_savepoint(tx, &sp));
        CHECK(replace_p(12, "待审", "回滚测试长文本", tx));
        CHECK(!openxml_tx_rollback_to(tx, sp));
        openxml_tx_release(tx);

        const auto out = part(doc.get());
        CHECK(out.contains("P0 通过") && out.contains("P4 通过"));
        CHECK(out.contains("P5 已经全部通过") && out.contains("P7 已经全部通过"));
        CHECK(out.contains("P8 OK") && out.contains("P9 OK"));
        CHECK(out.contains("P12 待审") && !out.contains("回滚测试长文本"));
        openxml_validation_report_t vrep{};
        CHECK(!openxml_doc_validate(doc.get(), nullptr, &vrep, nullptr, 0, nullptr));
        CHECK(vrep.historical == 0 && vrep.current == 0 && vrep.introduced == 0);
    }
    return 0;
}

auto batch_paragraph_lookup_and_conflicts(openxml_env_t* env) -> int {
    const std::string ct =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)";
    const std::string rels =
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)";
    const std::string doc_xml =
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml" xmlns:wps="http://schemas.microsoft.com/office/word/2010/wordprocessingShape"><w:body>)"
        R"(<w:p w14:paraId="20000001"><w:r><w:t>Body0</w:t></w:r></w:p>)"
        R"(<w:tbl><w:tr><w:tc><w:p w14:paraId="20000090"><w:r><w:t>NestedCell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
        R"(<w:p w14:paraId="20000002"><w:r><w:t>Body1</w:t></w:r></w:p>)"
        R"(<w:p w14:paraId="20000003"><w:r><w:t>Body2</w:t></w:r></w:p>)"
        R"(<w:p><w:r><wps:txbx><wps:txbxContent><w:p w14:paraId="20000091"><w:r><w:t>TextboxPara</w:t></w:r></w:p></wps:txbxContent></wps:txbx></w:r></w:p>)"
        R"(<w:p w14:paraId="20000004"><w:r><w:t>Body4</w:t></w:r></w:p>)"
        R"(<w:sectPr/></w:body></w:document>)";
    const std::string z = std::string(
        R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">)"
        R"(<p:part p:name="/_rels/.rels" p:contentType="application/vnd.openxmlformats-package.relationships+xml"><p:xmlData>)") + rels +
        R"(</p:xmlData></p:part><p:part p:name="/word/document.xml" p:contentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"><p:xmlData>)" + doc_xml +
        R"(</p:xmlData></p:part></p:package>)";
    (void)ct;
    openxml_doc_t* raw{};
    CHECK(!openxml_doc_open_flat(env, z.data(), z.size(), 0, nullptr, &raw));
    openxml::fluent::Document doc(raw, openxml_doc_release);

    auto apply = [&](std::initializer_list<std::string_view> ids, std::string_view style, int expected_rc, uint64_t expected_changed = 0) {
        std::vector<openxml_str_t> list;
        list.reserve(ids.size());
        for (auto s : ids) list.push_back(str(s));
        openxml_cmd_word_apply_style_t req{};
        req.hdr.struct_size = sizeof(req);
        req.present_bits[0] = (1u << 1);
        req.block_ids.ptr = list.data();
        req.block_ids.len = static_cast<uint32_t>(list.size());
        req.block_ids.elem_stride = sizeof(openxml_str_t);
        req.style = str(style);
        openxml_edit_receipt_t rcpt{};
        const int rc = openxml_cmd_exec(doc.get(), nullptr, OPENXML_OP_WORD_TEXT_APPLY_STYLE, &req, &rcpt, nullptr);
        if (rc != expected_rc) return false;
        return expected_rc != OPENXML_OK || rcpt.changed == expected_changed;
    };

    const std::string before = part(doc.get());
    CHECK(apply({"p:0", "p1"}, "BodyText", OPENXML_ERR_TX_CONFLICT));
    CHECK(apply({"p:1", "20000002"}, "BodyText", OPENXML_ERR_TX_CONFLICT));
    CHECK(apply({"p:2", "2"}, "BodyText", OPENXML_ERR_TX_CONFLICT));
    CHECK(part(doc.get()) == before);

    // Reverse/mixed positional locators + native paraId; nested table/textbox paragraphs must stay untouched.
    CHECK(apply({"p:4", "p3", "0", "20000002"}, "BodyText", OPENXML_OK, 4));
    const std::string after = part(doc.get());
    std::size_t hits = 0;
    for (std::size_t pos = 0; (pos = after.find(R"(w:val="BodyText")", pos)) != std::string::npos; pos += 16) ++hits;
    CHECK(hits == 4);
    CHECK(after.find("20000090") != std::string::npos && after.find("20000091") != std::string::npos);
    const auto cell_p = after.find("20000090");
    CHECK(after.substr(cell_p, 120).find("BodyText") == std::string::npos);
    const auto txbx_p = after.find("20000091");
    CHECK(after.substr(txbx_p, 120).find("BodyText") == std::string::npos);
    return 0;
}

int test_word_text() {
    auto env = openxml::fluent::environment();
    CHECK(env);
    CHECK(!rollback(env->get()));
    CHECK(!cross_run_and_bookmark_rename(env->get()));
    CHECK(!mustache_and_indexed_edits(env->get()));
    CHECK(!batch_paragraph_lookup_and_conflicts(env->get()));
#ifdef TEST_PROTOCOL
    for (auto format : {Encoding::Json, Encoding::Cbor, Encoding::MsgPack}) CHECK(!encoded(env->get(), format));
#endif
    CHECK(!openxml_env_destroy(env->release()));
    return 0;
}
#endif
