#include "ox/WordRenderTypes.hpp"
#include "ox/WordStoryCursor.hpp"
#include "../../engine/l1_domain/word/WordScanProbe.hpp"

#include <atomic>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "WordProjection:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {
using namespace ox;
constexpr Text main_uri = "word/document.xml";
constexpr Text styles_uri = "word/styles.xml";
constexpr Text num_uri = "word/numbering.xml";
constexpr Text w = R"(xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main")";
constexpr Text rels = R"(xmlns="http://schemas.openxmlformats.org/package/2006/relationships")";

std::string part(Text name, Text mime, Text xml) {
    return "<pkg:part pkg:name=\"/" + std::string(name) + "\" pkg:contentType=\"" + std::string(mime) +
           "\"><pkg:xmlData>" + std::string(xml) + "</pkg:xmlData></pkg:part>";
}

std::string relationship(Text kind, Text target) {
    return "<Relationship Id=\"r" + std::string(kind) +
           "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/" +
           std::string(kind) + "\" Target=\"" + std::string(target) + "\"/>";
}

std::string body_xml(Text paragraphs) {
    return "<w:document " + std::string(w) +
           R"( xmlns:w14="http://schemas.microsoft.com/office/word/2010/wordml"><w:body>)" +
           std::string(paragraphs) + "</w:body></w:document>";
}

std::string package(Text body, Text links = {}, Text extra = {}) {
    constexpr Text rel_type = "application/vnd.openxmlformats-package.relationships+xml";
    const auto start = "<Relationships " + std::string(rels) + ">";
    return R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)" +
           part("_rels/.rels", rel_type, start + relationship("officeDocument", main_uri) + "</Relationships>") +
           part(main_uri, "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml",
                body_xml(body)) +
           (links.empty() ? std::string{} : part("word/_rels/document.xml.rels", rel_type,
                                                  start + std::string(links) + "</Relationships>")) +
           std::string(extra) + "</pkg:package>";
}

std::string styles_part(Text content) {
    return part(styles_uri, "application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml",
                "<w:styles " + std::string(w) + ">" + std::string(content) + "</w:styles>");
}

std::string numbering_part() {
    return part(num_uri, "application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml",
                "<w:numbering " + std::string(w) +
                R"(><w:abstractNum w:abstractNumId="1"><w:lvl w:ilvl="0"><w:start w:val="1"/>)"
                R"(<w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/></w:lvl></w:abstractNum>)"
                R"(<w:num w:numId="7"><w:abstractNumId w:val="1"/></w:num></w:numbering>)");
}

bool open_flat(Document& doc, const std::string& flat) {
    return doc.open_package(std::as_bytes(std::span(flat)), true, false, {}).has_value();
}

int projection_errors(Environment& env) {
    WordRenderQuerySpec query{};
    query.include_theme = false;
    {
        Document doc(env);
        CHECK(open_flat(doc, package("<w:p/>")));
        WordRenderStylesData styles(env);
        WordRenderNumberingData nums(env);
        CHECK(doc.project_word_styles(query, styles) && !styles.styles.size());
        CHECK(doc.project_word_numbering(query, nums) && !nums.definitions.size());
    }
    for (Text kind : {Text("styles"), Text("numbering")}) {
        // Binary fixtures keep the package loader from validating the bytes
        // before the projection. Each truncated stream has a completed record.
        const Text truncated = kind == "styles"
            ? "PHc6c3R5bGVzIHhtbG5zOnc9Imh0dHA6Ly9zY2hlbWFzLm9wZW54bWxmb3JtYXRzLm9yZy93b3JkcHJvY2Vzc2luZ21sLzIwMDYvbWFpbiI+PHc6c3R5bGUgdzpzdHlsZUlkPSJvbmUiLz48dzpzdHlsZQ=="
            : "PHc6bnVtYmVyaW5nIHhtbG5zOnc9Imh0dHA6Ly9zY2hlbWFzLm9wZW54bWxmb3JtYXRzLm9yZy93b3JkcHJvY2Vzc2luZ21sLzIwMDYvbWFpbiI+PHc6bnVtIHc6bnVtSWQ9IjciPjx3OmFic3RyYWN0TnVtSWQgdzp2YWw9IjEiLz48L3c6bnVtPjx3Om51bQ==";
        for (Text data : {Text{}, Text("AA=="), truncated}) {
            Document doc(env);
            std::string extra;
            if (!data.empty())
                extra = R"(<pkg:part pkg:name="/word/test.bin" pkg:contentType="application/octet-stream"><pkg:binaryData>)" +
                        std::string(data) + "</pkg:binaryData></pkg:part>";
            CHECK(open_flat(doc, package("<w:p/>", relationship(kind, "test.bin"), extra)));
            const auto error = data.empty() ? InternalError::Stale : InternalError::InvalidXml;
            WordRenderStylesData styles(env);
            WordRenderNumberingData nums(env);
            WordRenderTextData text(env);
            auto result = kind == "styles" ? doc.project_word_styles(query, styles)
                                           : doc.project_word_numbering(query, nums);
            CHECK(!result && result.error() == error);
            CHECK(!styles.styles.size() && !nums.definitions.size());
            auto r = doc.project_word_text(query, text);
            CHECK(!r && r.error() == error && !text.paragraphs.size());
        }
    }

    // The relationships and first style fit in the existing slab. Only
    // the second styleId needs another slab. A skipped copy used to succeed.
    for (const auto length : {4u, 96000u}) {
        const auto xml = styles_part("<w:style w:styleId=\"one\"/><w:style w:styleId=\"" +
                                     std::string(length, 's') + "\"/>");
        Document doc(env);
        CHECK(open_flat(doc, package("<w:p/>", relationship("styles", "styles.xml"), xml)));
        WordRenderStylesData out(env);
        CHECK(out.arena.take(1));
        const auto budget = Budget::staging;
        const auto hold = env.memory.limit(budget) - env.memory.used(budget) - 16384;
        CHECK(env.memory.charge(budget, hold));
        auto result = doc.project_word_styles(query, out);
        env.memory.refund(budget, hold);
        if (length == 4) {
            CHECK(result && out.styles.size() == 2);
        } else {
            CHECK(!result && result.error() == InternalError::BudgetExceeded && !out.styles.size());
            WordRenderStylesData retry(env);
            CHECK(doc.project_word_styles(query, retry) && retry.styles.size() == 2);
            CHECK(retry.styles[1].style_id.size() == length);
        }
    }

    // A real compressed part exists but cannot be inflated. Ensure the
    // relationship is readable under the same budget and retry after refund.
    std::string many;
    for (int i = 0; i < 6000; ++i) many += "<w:style w:styleId=\"id" + std::to_string(i) + "\"/>";
    Document input(env), reopened(env);
    CHECK(open_flat(input, package("<w:p/>", relationship("styles", "styles.xml"), styles_part(many))));
    auto saved = input.save_zip({});
    CHECK(saved && reopened.open_package(saved->bytes(), false, false, {}));
    const auto budget = Budget::decompress;
    const auto hold = env.memory.limit(budget) - env.memory.used(budget) - 98304;
    CHECK(env.memory.charge(budget, hold));
    CHECK(reopened.part("word/_rels/document.xml.rels", {}));
    auto denied = reopened.part(styles_uri, {});
    WordRenderStylesData out(env);
    auto result = reopened.project_word_styles(query, out);
    env.memory.refund(budget, hold);
    CHECK(!denied && denied.error() == InternalError::BudgetExceeded);
    CHECK(!result && result.error() == denied.error() && !out.styles.size());
    WordRenderStylesData retry(env);
    CHECK(reopened.project_word_styles(query, retry) && retry.styles.size() == 6000);
    return 0;
}

std::size_t occurrences(Text xml, Text tag) {
    std::size_t count = 0;
    for (auto pos = xml.find(tag); pos != Text::npos; pos = xml.find(tag, pos + tag.size())) ++count;
    return count;
}

int batch_numbering(Environment& env) {
    const auto links = relationship("numbering", "numbering.xml");
    const auto nums = numbering_part();
    WordSetParagraphNumberingOptions opt{};
    opt.has_num_id = opt.has_ilvl = opt.has_restart_at = true;
    opt.num_id = 7;
    opt.restart_at = 42;
    {
        Document doc(env);
        CHECK(open_flat(doc, package(R"(<w:p w14:paraId="000000AB"/><w:p w14:paraId="000000ab"/>)", links, nums)));
        opt.block_id = "000000AB";
        const auto rev = doc.revision;
        auto conflict = doc.set_word_paragraph_numbering(nullptr, opt);
        CHECK(!conflict && conflict.error() == InternalError::Conflict && doc.revision == rev);
        opt.block_id = "00123456";
        auto stale = doc.set_word_paragraph_numbering(nullptr, opt);
        CHECK(!stale && stale.error() == InternalError::Stale && doc.revision == rev);
    }

    {
        Document doc(env);
        constexpr Text variants =
            R"(<w:p w14:paraId="00000001"/><w:p><w:pPr></w:pPr></w:p>)"
            R"(<w:p xmlns:q="urn:test" q:marker="a>b"><w:r><w:t>c</w:t></w:r></w:p>)"
            R"(<w:p><w:pPr><w:numPr/><w:spacing w:after="40"/></w:pPr></w:p>)";
        CHECK(open_flat(doc, package(variants, links, nums)));
        constexpr Text targets[]{"P4", "p:1", "p:2", "P1"};
        auto single_part = opt;
        single_part.has_restart_at = false;
        single_part.block_id = {};
        single_part.block_ids = targets;
        auto changed = doc.set_word_paragraph_numbering(nullptr, single_part);
        CHECK(changed && *changed == 4);
        const auto xml = doc.part(main_uri, {});
        CHECK(xml && occurrences(xml->text(), "<w:numPr>") == 4);
        CHECK(xml->text().contains(R"(q:marker="a>b"><w:pPr>)"));
        CHECK(xml->text().contains(R"(</w:numPr><w:spacing w:after="40"/>)"));
    }

    for (bool all : {false, true}) {
        word::probe::PullCounts previous{};
        for (const auto n : {1000u, 2000u, 4000u}) {
            std::string body;
            std::vector<std::string> ids;
            for (unsigned i = 0; i < n; ++i) {
                ids.push_back(std::to_string(10000000 + i));
                body += "<w:p w14:paraId=\"" + ids.back() + "\">";
                if (i % 4 == 0) body += "<w:pPr/>";
                if (i % 4 == 1) body += "<w:pPr><w:keepNext/><w:spacing w:after=\"20\"/></w:pPr>";
                if (i % 4 == 2) body += "<w:pPr><w:numPr><w:numId w:val=\"0\"/></w:numPr></w:pPr>";
                body += "<w:r><w:t>" + std::to_string(i) + "</w:t></w:r></w:p>";
            }
            Document doc(env);
            CHECK(open_flat(doc, package(body, links, nums)));
            const auto before_doc = doc.part(main_uri, {});
            const auto before_num = doc.part(num_uri, {});
            CHECK(before_doc && before_num);
            const auto rev = doc.revision;
            std::vector<Text> targets;
            opt.block_id = all ? Text{} : Text(ids.back());
            if (all) {
                for (auto it = ids.rbegin(); it != ids.rend(); ++it) targets.push_back(*it);
            }
            targets.push_back(ids.front());
            targets.push_back("p:0");
            targets.push_back(ids.back());
            opt.block_ids = targets;
            const auto last_text = std::to_string(n - 1);
            const auto hash = sha256(std::as_bytes(std::span(last_text)));
            opt.expected_content_hash = "bad";
            auto mismatch = doc.set_word_paragraph_numbering(nullptr, opt);
            CHECK(!mismatch && mismatch.error() == InternalError::Conflict && doc.revision == rev);
            opt.expected_content_hash = Text(hash.data(), hash.size());

            // Enough private storage for the list definition, not for the main XML.
            const auto budget = Budget::private_chunks;
            const auto hold = env.memory.limit(budget) - env.memory.used(budget) - 65536;
            CHECK(env.memory.charge(budget, hold));
            auto failed = doc.set_word_paragraph_numbering(nullptr, opt);
            env.memory.refund(budget, hold);
            CHECK(!failed && failed.error() == InternalError::BudgetExceeded && doc.revision == rev);
            auto unchanged_doc = doc.part(main_uri, {});
            auto unchanged_num = doc.part(num_uri, {});
            CHECK(unchanged_doc && unchanged_doc->text() == before_doc->text());
            CHECK(unchanged_num && unchanged_num->text() == before_num->text());

            word::probe::counts = {};
            auto changed = doc.set_word_paragraph_numbering(nullptr, opt);
            const auto steps = word::probe::counts;
            const unsigned expected = all ? n : 2u;
            CHECK(changed && *changed == expected && doc.revision == rev + 1);
            std::printf("Word numbering n=%u targets=%u opens=%llu events=%llu\n", n, expected,
                        static_cast<unsigned long long>(steps.opens), static_cast<unsigned long long>(steps.events));
            CHECK(steps.opens > 0 && steps.opens <= 5 && steps.events >= n && steps.events < 48u * n);
            if (previous.events) {
                CHECK(steps.opens == previous.opens);
                CHECK(steps.events <= 2 * previous.events && steps.events * 10 >= 19 * previous.events);
            }
            previous = steps;

            auto saved = doc.save_zip({});
            Document reopened(env);
            CHECK(saved && reopened.open_package(saved->bytes(), false, false, {}));
            const auto xml = reopened.part(main_uri, {});
            const auto numbering = reopened.part(num_uri, {});
            CHECK(xml && numbering);
            CHECK(occurrences(xml->text(), R"(<w:numId w:val="8"/>)") == expected);
            CHECK(xml->text().contains(R"(<w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="8"/></w:numPr></w:pPr>)"));
            if (all) {
                CHECK(occurrences(xml->text(), "<w:numPr>") == n);
                CHECK(xml->text().contains("<w:keepNext/><w:numPr>") &&
                      xml->text().contains("</w:numPr><w:spacing"));
            } else {
                CHECK(occurrences(xml->text(), R"(<w:numId w:val="0"/>)") == n / 4);
            }
            CHECK(occurrences(numbering->text(), R"(<w:num w:numId="8">)") == 1);
            CHECK(numbering->text().contains(R"(<w:lvlOverride w:ilvl="0"><w:startOverride w:val="42"/>)"));
            WordRenderNumberingData projected(env);
            CHECK(reopened.project_word_numbering({}, projected));
            CHECK(projected.items.size() == n && projected.total_numbered == expected);
            CHECK(projected.items[0].rendered_label == "42.");
            CHECK(projected.items[n - 1].counter_value == 41 + expected);
        }
    }
    return 0;
}

auto run_fields(const WordRenderRunData& r) {
    return std::tie(r.text, r.r_style_id, r.source_style_id, r.font_family, r.east_asia_font,
                    r.underline, r.highlight, r.hyperlink_url, r.hyperlink_anchor, r.para_index,
                    r.run_index, r.source_byte_offset, r.source_byte_len, r.font_size_pt100,
                    r.foreground_rgba8, r.shading_rgba8, r.source_layer, r.resource_index, r.bold,
                    r.italic, r.strike, r.caps, r.small_caps, r.vanish, r.has_foreground,
                    r.has_shading, r.is_tab, r.is_break, r.cycle_detected, r.chain_truncated);
}

auto para_fields(const WordRenderParagraphData& p) {
    return std::tie(p.part_uri, p.block_id, p.style_id, p.rendered_list_label, p.plain_text,
                    p.para_index, p.section_index, p.story_scope, p.table_index, p.table_row0, p.table_col0,
                    p.alignment, p.outline_level, p.space_before_pt100, p.space_after_pt100, p.line_spacing_pt100,
                    p.indent_left_pt100, p.indent_right_pt100, p.first_line_pt100, p.hanging_pt100,
                    p.num_id, p.ilvl, p.first_run, p.run_count, p.table_depth, p.textbox_depth,
                    p.keep_next, p.keep_lines, p.page_break_before, p.widow_control, p.bidi, p.numbered);
}

std::string style_catalog(unsigned padding, unsigned depth) {
    std::string xml;
    for (unsigned i = 0; i < padding; ++i)
        xml += "<w:style w:styleId=\"pad" + std::to_string(i) + "\"/>";
    // Every pair of intermediate toggles cancels. Vary the lookup set
    // and ancestry without changing effective values or provenance.
    for (unsigned i = 1; i <= depth; ++i) {
        xml += "<w:style w:styleId=\"Base" + std::to_string(i) + "\">";
        if (i > 1) xml += "<w:basedOn w:val=\"Base" + std::to_string(i - 1) + "\"/>";
        xml += "<w:rPr><w:b/><w:i/><w:caps/></w:rPr></w:style>";
    }
    xml += R"(<w:style w:type="paragraph" w:default="1" w:styleId="P">)";
    if (depth) xml += "<w:basedOn w:val=\"Base" + std::to_string(depth) + "\"/>";
    xml += R"(<w:pPr><w:keepNext/><w:spacing w:after="120"/></w:pPr>)"
           R"(<w:rPr><w:rFonts w:ascii="First"/><w:b/><w:color w:val="112233"/></w:rPr></w:style>)"
           R"(<w:style w:type="paragraph" w:default="1" w:styleId="Later"><w:rPr><w:i/></w:rPr></w:style>)"
           R"(<w:style w:type="paragraph" w:styleId="P"><w:rPr><w:rFonts w:ascii="Wrong"/></w:rPr></w:style>)"
           R"(<w:style w:type="table" w:styleId="T"><w:rPr><w:b/></w:rPr></w:style>)"
           R"(<w:style w:type="character" w:styleId="C"><w:rPr><w:b/><w:caps/></w:rPr></w:style>)"
           R"(<w:style w:styleId="A"><w:basedOn w:val="B"/><w:rPr><w:b/></w:rPr></w:style>)"
           R"(<w:style w:styleId="B"><w:basedOn w:val="A"/><w:rPr><w:i/></w:rPr></w:style>)";
    for (unsigned i = 0; i <= 32; ++i) {
        xml += "<w:style w:styleId=\"D" + std::to_string(i) + "\">";
        if (i) xml += "<w:basedOn w:val=\"D" + std::to_string(i - 1) + "\"/>";
        else xml += "<w:rPr><w:b/></w:rPr>";
        xml += "</w:style>";
    }
    return styles_part(xml);
}

int style_chains(Environment& env) {
    const auto links = relationship("styles", "styles.xml");
    for (const unsigned runs : {4u, 32u, 256u}) {
        const std::string letters(512u / runs, 'x');
        std::string p = "<w:p>";
        for (unsigned i = 0; i < runs; ++i) {
            p += "<w:r><w:rPr>";
            if (i % 4) p += R"(<w:rStyle w:val="C"/>)";
            if (i % 4 == 2) p += R"(<w:b w:val="0"/>)";
            if (i % 4 == 3) p += "<w:b/>";
            p += "</w:rPr><w:t>" + letters + "</w:t></w:r>";
        }
        p += "</w:p>";
        const auto body = p + R"(<w:tbl><w:tblPr><w:tblStyle w:val="T"/></w:tblPr><w:tr><w:tc>)" +
                          p + "</w:tc></w:tr></w:tbl>" + p +
                          R"(<w:p><w:pPr><w:pStyle w:val="A"/></w:pPr><w:r><w:t>cycle</w:t></w:r></w:p>)"
                          R"(<w:p><w:pPr><w:pStyle w:val="D31"/></w:pPr><w:r><w:t>boundary</w:t></w:r></w:p>)"
                          R"(<w:p><w:pPr><w:pStyle w:val="D32"/></w:pPr><w:r><w:t>truncated</w:t></w:r></w:p>)";
        Document base(env), expanded(env);
        CHECK(open_flat(base, package(body, links, style_catalog(0, 0))));
        CHECK(open_flat(expanded, package(body, links, style_catalog(runs * 4, runs == 4 ? 2 : 30))));
        WordRenderTextData expected(env), actual(env);
        CHECK(base.project_word_text({}, expected) && expanded.project_word_text({}, actual));
        CHECK(actual.paragraphs.size() == 6 && actual.paragraphs.size() == expected.paragraphs.size());
        CHECK(actual.runs.size() == 3 * runs + 3 && actual.runs.size() == expected.runs.size());
        for (unsigned i = 0; i < actual.paragraphs.size(); ++i) {
            CHECK(para_fields(actual.paragraphs[i]) == para_fields(expected.paragraphs[i]));
            if (i < 3) {
                CHECK(actual.paragraphs[i].plain_text.size() == 512 && actual.paragraphs[i].style_id == "P");
                CHECK(actual.paragraphs[i].keep_next && actual.paragraphs[i].table_depth == (i == 1));
            }
        }
        for (unsigned i = 0; i < actual.runs.size(); ++i) {
            const auto& r = actual.runs[i];
            CHECK(run_fields(r) == run_fields(expected.runs[i]));
            if (i >= 3 * runs) continue;
            const bool in_table = i / runs == 1;
            const bool bold = i % 4 == 0 ? !in_table : i % 4 == 1 ? in_table : i % 4 == 3;
            CHECK(r.bold == (bold ? 2 : 1) && r.font_family == "First");
            CHECK(r.source_layer == (i % 4 == 0 ? 4u : i % 4 == 1 ? 5u : 6u));
            CHECK(r.source_style_id == (i % 4 ? "C" : "P") && r.italic == 1);
            CHECK(r.caps == (i % 4 ? 2 : 1) && !r.cycle_detected && !r.chain_truncated);
        }
        const auto& loop = actual.runs[3 * runs];
        const auto& cap = actual.runs[3 * runs + 1];
        const auto& longer = actual.runs[3 * runs + 2];
        CHECK(loop.cycle_detected && !loop.chain_truncated && loop.bold == 2 && loop.italic == 2);
        CHECK(!cap.chain_truncated && cap.bold == 2);
        CHECK(longer.chain_truncated && !longer.cycle_detected && longer.bold == 1);
        WordRenderStylesData styles(env);
        CHECK(expanded.project_word_styles({}, styles));
        unsigned duplicates = 0;
        for (std::size_t i = 0; i < styles.styles.size(); ++i) {
            const auto& style = styles.styles[i];
            if (style.style_id == "P") {
                ++duplicates;
                CHECK(style.font_family == "First" && style.bold == 2);
            }
            if (style.style_id == "A" || style.style_id == "B") CHECK(style.cycle_detected);
            if (style.style_id == "D32") CHECK(style.chain_truncated);
        }
        CHECK(duplicates == 2);
    }
    return 0;
}

int paged_stories(Environment& env) {
    constexpr unsigned total = 4096;
    std::string body =
        R"(<w:p w14:paraId="10000001"><w:r><w:t>left</w:t><w:txbxContent>)"
        R"(<w:tbl><w:tr><w:tc><w:p w14:paraId="10000002"><w:r><w:t>inner</w:t></w:r></w:p>)"
        R"(</w:tc></w:tr></w:tbl><w:p/></w:txbxContent><w:t>right</w:t></w:r></w:p>)"
        R"(<w:del><w:p><w:r><w:t>hidden</w:t></w:r></w:p></w:del><w:p/>)";
    for (unsigned i = 4; i < total; ++i)
        body += "<w:p><w:r><w:t>row " + std::to_string(i) + "</w:t></w:r></w:p>";

    WordStoryPageCursor cursor;
    WordStoryReadResult reference(env);
    {
        Document doc(env);
        CHECK(open_flat(doc, package("<w:p/>")));
        CHECK(doc.write_xml(nullptr, main_uri, body_xml(body)));
        ImmutableRenderSnapshot view(env);
        CHECK(view.pin(doc, 81));
        CHECK(view.image().read_word_story("body", {}, 0, 0, reference));
        CHECK(reference.paragraphs.size() == total && !reference.has_more);
        CHECK(reference.paragraphs[0].text == "leftright" && reference.paragraphs[1].text == "inner");
        CHECK(reference.paragraphs[1].textbox_depth == 1 && reference.paragraphs[1].table_depth == 1);
        CHECK(cursor.open(view, "body"));
        WordStoryReadResult first(env);
        CHECK(cursor.next_page(1, first) && first.has_more && first.window_end);
        CHECK(first.paragraphs.size() == 1 && first.paragraphs[0].text == "leftright");
        CHECK(cursor.matches(view, "body", {}, 1) && !cursor.matches(view, "body", {}, 3));
        CHECK(!cursor.matches(view, "header", {}, 1));
        CHECK(!cursor.matches(view, "body", "word/other.xml", 1));
        CHECK(cursor.paragraphs_scanned() == 3);
        WordStoryReadResult random(env);
        CHECK(view.image().read_word_story("body", {}, total - 2, 2, random));
        CHECK(random.paragraphs.size() == 2 && !random.has_more && random.window_end);
        CHECK(random.paragraphs[1].ordinal == total - 1 && random.paragraphs[1].text == "row 4095");

        Document changed(env);
        CHECK(changed.clone(doc));
        CHECK(changed.write_xml(nullptr, main_uri, body_xml("<w:p><w:r><w:t>new</w:t></w:r></w:p>")));
        ImmutableRenderSnapshot other(env), newer(env);
        CHECK(other.pin(doc, 82) && newer.pin(changed, 81));
        CHECK(!cursor.matches(other, "body", {}, 1) && !cursor.matches(newer, "body", {}, 1));
        WordStoryPageCursor second;
        CHECK(second.open(newer, "body", "/word/document.xml"));
        WordStoryReadResult current(env);
        CHECK(second.next_page(1, current) && !current.has_more && current.paragraphs.size() == 1);
        CHECK(current.paragraphs[0].text == "new");

        WordStoryPageCursor cancelled;
        const auto staging = env.memory.used(Budget::staging);
        const auto decompress = env.memory.used(Budget::decompress);
        CHECK(cancelled.open(view, "body"));
        {
            WordStoryReadResult p(env);
            CHECK(cancelled.next_page(1, p) && p.has_more);
        }
        std::atomic_bool stop{true};
        WordStoryReadResult empty(env);
        auto r = cancelled.next_page(1, empty, {&stop});
        CHECK(!r && r.error() == InternalError::Cancelled && !empty.paragraphs.size());
        CHECK(!cancelled.matches(view, "body", {}, 1));
        CHECK(env.memory.used(Budget::staging) == staging && env.memory.used(Budget::decompress) == decompress);
    }

    // The immutable XML and the suspended parser remain valid even after
    // the opening snapshot, document and every prior page have gone away.
    for (unsigned offset = 1; offset < total;) {
        const unsigned limit = offset < 5 ? 1 : 31;
        WordStoryReadResult page(env);
        CHECK(cursor.next_page(limit, page));
        CHECK(page.paragraphs.size() == std::min(total - offset, limit));
        CHECK(page.story == "body" && page.part_uri == main_uri);
        for (unsigned i = 0; i < page.paragraphs.size(); ++i) {
            const auto& p = page.paragraphs[i];
            const auto& ref = reference.paragraphs[offset + i];
            CHECK(p.ordinal == offset + i && p.text == ref.text && p.paragraph_id == ref.paragraph_id);
            CHECK(p.part_uri == ref.part_uri && p.record_id == ref.record_id && p.scope == ref.scope);
            CHECK(p.table_depth == ref.table_depth && p.textbox_depth == ref.textbox_depth);
        }
        offset += static_cast<unsigned>(page.paragraphs.size());
        CHECK(page.has_more == (offset < total));
        CHECK(cursor.paragraphs_scanned() <= offset + 2);
    }
    CHECK(cursor.paragraphs_scanned() == total);
    WordStoryReadResult eof(env);
    CHECK(cursor.next_page(31, eof) && !eof.has_more && !eof.window_end && !eof.paragraphs.size());
    cursor.close();
    CHECK(reference.paragraphs[total - 1].text == "row 4095");
    return 0;
}

} // namespace

int test_word_projection() {
    ox::Limits limits{};
    limits.fill(128u << 20);
    ox::Environment env(limits);
    CHECK(!projection_errors(env));
    CHECK(!batch_numbering(env));
    CHECK(!style_chains(env));
    CHECK(!paged_stories(env));
    for (unsigned i = 0; i < ox::budget_count; ++i)
        CHECK(env.memory.used(static_cast<ox::Budget>(i)) == 0);
    return 0;
}
