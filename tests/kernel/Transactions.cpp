#include "ox/Engine.hpp"
#include "ox/DeckTypes.hpp"
#include <cstdio>
#include <string>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Transactions:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

namespace {
using namespace ox;
std::string snapshot(const Document& doc) {
    uint64_t n{};
    if (!doc.snapshot(nullptr, 0, n)) return "error";
    std::string text(n, '\0');
    return doc.snapshot(text.data(), n, n) ? text : "error";
}
}

// Failure between an in-package slide edit and its presentation order
// update must discard both private parts. Keep a real pinned root alive.
static int slide_rollback() {
    using namespace ox;
    constexpr Text flat = R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">
<pkg:part pkg:name="/ppt/presentation.xml" pkg:contentType="application/xml">
<pkg:xmlData><p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
<p:sldIdLst><p:sldId id="256"/><p:sldId id="257"/></p:sldIdLst></p:presentation></pkg:xmlData></pkg:part>
<pkg:part pkg:name="/ppt/slides/slide1.xml" pkg:contentType="application/xml">
<pkg:xmlData><p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"/></pkg:xmlData></pkg:part>
<pkg:part pkg:name="/ppt/slides/slide2.xml" pkg:contentType="application/xml">
<pkg:xmlData><p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" show="0"/></pkg:xmlData></pkg:part>
</pkg:package>)";
    constexpr Text slide = "ppt/slides/slide2.xml";
    constexpr Text list = "ppt/presentation.xml";
    constexpr Text moved = R"(<p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
<p:sldIdLst><p:sldId id="257"/><p:sldId id="256"/></p:sldIdLst></p:presentation>)";
    Limits limits;
    limits.fill(1 << 20);
    Environment env(limits);
    Document root(env), pinned(env);
    CHECK(root.open_package(std::as_bytes(std::span(flat)), true, false, {}) && pinned.clone(root));
    auto original = root.save_zip({});
    auto old = pinned.part(slide, {});
    CHECK(original && old);
    HybridTxEngine writer;
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 1));
        auto source = draft.part("ppt/slides/slide1.xml", {});
        CHECK(source && draft.write_xml(&writer, slide, source->text()));
        CHECK(draft.part(slide, {})->text() != old->text());
        auto available = env.memory.limit(Budget::private_chunks) - env.memory.used(Budget::private_chunks);
        CHECK(env.memory.charge(Budget::private_chunks, available));
        auto r = draft.write_xml(&writer, list, moved);
        CHECK(!r && r.error() == InternalError::BudgetExceeded);
        auto before = env.memory.allocations();
        CHECK(writer.restore(root) && env.memory.allocations() == before);
        env.memory.refund(Budget::private_chunks, available);
    }
    CHECK(!root.revision && writer.state() == WriteState::Ready);
    CHECK(root.save_zip({})->text() == original->text());
    {
        Document rejected(env);
        CHECK(writer.begin(root, rejected, 2));
        CHECK(rejected.write_xml(&writer, list, moved));
        const auto account = Budget::private_chunks;
        auto hold = env.memory.limit(account) - env.memory.used(account);
        CHECK(env.memory.charge(account, hold));
        auto r = writer.prepare(root, rejected);
        CHECK(!r && r.error() == InternalError::BudgetExceeded && writer.state() == WriteState::Ready);
        env.memory.refund(account, hold);
        CHECK(!root.revision && root.save_zip({})->text() == original->text());
    }
    Document draft(env);
    CHECK(writer.begin(root, draft, 2));
    CHECK(draft.write_xml(&writer, list, moved));
    CHECK(writer.prepare(root, draft));
    auto before = env.memory.allocations();
    CHECK(writer.publish(root, draft, 2) && env.memory.allocations() == before);
    CHECK(root.revision == 1 && root.part(list, {})->text() == moved);
    CHECK(pinned.save_zip({})->text() == original->text());
    return 0;
}

static int worksheet_savepoints() {
    using namespace ox;
    constexpr Text uri = "xl/worksheets/sheet1.xml";
    auto sheet = [](unsigned value, bool inserted = false) {
        return std::string(R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)")
             + (inserted ? R"(<row r="1"/><row r="2"><c r="A2">)" : R"(<row r="1"><c r="A1">)")
             + "<v>" + std::to_string(value) + "</v></c></row></sheetData></worksheet>";
    };
    auto flat = std::string(R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">)")
              + R"(<p:part p:name="/xl/worksheets/sheet1.xml" p:contentType="application/xml"><p:xmlData>)"
              + sheet(0) + "</p:xmlData></p:part></p:package>";
    Limits limits;
    limits.fill(1 << 20);
    Environment env(limits);
    Document root(env);
    CHECK(root.open_package(std::as_bytes(std::span(flat)), true, false, {}));
    CHECK(root.part(uri, {})->text() == sheet(0));
    auto original = root.save_zip({});
    CHECK(original);
    HybridTxEngine writer;
    uint64_t last = 0;
    for (bool local_only : {true, false}) {
        Document draft(env);
        constexpr auto account = Budget::shared_baseline;
        auto baseline = env.memory.used(account);
        CHECK(writer.begin(root, draft, 1));
        auto table_cost = env.memory.used(account) - baseline;
        CHECK(table_cost);
        uint64_t marks[3]{};
        for (unsigned i = 0; i < 3; ++i) {
            auto mark = writer.savepoint(draft, i);
            CHECK(mark && *mark > last);
            marks[i] = last = *mark;
            CHECK(draft.write_xml(&writer, uri, sheet(i+1)));
            CHECK(env.memory.used(account) == baseline + table_cost);
        }
        // In-part XML structural edits stay on zero-table-copy local undo.
        auto before = env.memory.allocations();
        auto edit = draft.write_xml(&writer, uri, sheet(3, true));
        CHECK(edit && draft.part(uri, {})->text() == sheet(3, true));
        CHECK(env.memory.used(account) == baseline + table_cost);
        (void)local_only;
        for (int i = 2; i >= 0; --i) {
            before = env.memory.allocations();
            CHECK(writer.rewind(draft, marks[i]) == std::size_t(i));
            CHECK(env.memory.allocations() == before && draft.revision == uint64_t(i));
            auto bytes = draft.part(uri, {});
            CHECK(bytes && bytes->text() == sheet(i));
            CHECK(!writer.rewind(draft, marks[i]));
        }
        CHECK(writer.restore(root) && writer.state() == WriteState::Ready);
        CHECK(draft.save_zip({})->text() == original->text() && root.save_zip({})->text() == original->text());
    }
    for (unsigned version = 1; version <= 7; ++version) {
        Document draft(env);
        CHECK(writer.begin(root, draft, version));
        CHECK(draft.write_xml(&writer, uri, sheet(version)));
        CHECK(writer.prepare(root, draft) && writer.publish(root, draft, version));
    }
    Document pinned(env), draft(env);
    CHECK(pinned.clone(root) && pinned.revision == 7);
    CHECK(writer.begin(root, draft, 8) && draft.write_xml(&writer, uri, sheet(8)));
    ++root.revision; // inject a broken exclusive-root invariant
    CHECK(!writer.restore(root) && !writer.readable());
    CHECK(writer.state() == WriteState::Quarantined && !writer.begin(root, draft, 9));
    CHECK(pinned.revision == 7 && pinned.part(uri, {})->text() == sheet(7));
    return 0;
}

// An edit to a second part needs its own before-image, even when an outer
// mark has already seen one of the two parts. No table copies until insert.
static int overlapping_parts() {
    using namespace ox;
    constexpr Text flat = R"(<p:package xmlns:p="http://schemas.microsoft.com/office/2006/xmlPackage">
<p:part p:name="/a.xml" p:contentType="application/xml"><p:xmlData><a>0</a></p:xmlData></p:part>
<p:part p:name="/word/comments.xml" p:contentType="application/xml"><p:xmlData><comments><comment/></comments></p:xmlData></p:part>
<p:part p:name="/b.xml" p:contentType="application/xml"><p:xmlData><b>0</b></p:xmlData></p:part>
</p:package>)";
    Limits limits;
    limits.fill(1 << 20);
    Environment env(limits);
    HybridTxEngine writer;
    Document root(env);
    CHECK(root.open_package(std::as_bytes(std::span(flat)), true, false, {}));
    auto original = root.save_zip({});
    CHECK(original);
    for (bool promote : {false, true}) {
        Document draft(env);
        const auto initial = env.memory.used(Budget::shared_baseline);
        CHECK(writer.begin(root, draft, 1));
        const auto baseline = env.memory.used(Budget::shared_baseline);
        auto outer = writer.savepoint(draft, 0);
        CHECK(outer && draft.write_xml(&writer, "a.xml", "<a>1</a>"));
        auto middle = writer.savepoint(draft, 1);
        CHECK(middle && draft.write_xml(&writer, "b.xml", "<b>2</b>"));
        CHECK(env.memory.used(Budget::shared_baseline) == baseline);
        const auto free = env.memory.limit(Budget::undo) - env.memory.used(Budget::undo);
        CHECK(env.memory.charge(Budget::undo, free));
        CHECK(draft.write_xml(&writer, "b.xml", "<b>3</b>")); // same slot
        auto rejected = draft.write_xml(&writer, "a.xml", "<a>4</a>");
        CHECK(!rejected && rejected.error() == InternalError::BudgetExceeded);
        CHECK(draft.revision == 3 && draft.part("a.xml", {})->text() == "<a>1</a>");
        env.memory.refund(Budget::undo, free);
        CHECK(draft.write_xml(&writer, "a.xml", "<a>4</a>"));
        auto inner = writer.savepoint(draft, 4);
        CHECK(inner && draft.write_xml(&writer, "a.xml", "<a>5</a>"));
        CHECK(draft.write_xml(&writer, "b.xml", "<b>6</b>"));
        CHECK(env.memory.used(Budget::shared_baseline) == baseline);
        CleanupSummary removed{};
        if (promote) {
            CHECK(draft.remove_comments(&writer, removed) && removed.removed_items == 1);
            CHECK(draft.part_count() + 1 == root.part_count());
            const auto cost = env.memory.used(Budget::shared_baseline);
            auto later = writer.savepoint(draft, 7);
            CHECK(later && draft.write_xml(&writer, "b.xml", "<b><insert/></b>"));
            CHECK(env.memory.used(Budget::shared_baseline) == cost);
            auto count = env.memory.allocations();
            CHECK(writer.rewind(draft, *later) == 7 && env.memory.allocations() == count);
            CHECK(draft.revision == 7 && draft.part("b.xml", {})->text() == "<b>6</b>");
        } else {
            // Fail between allocating the structural root and forking its
            // page directory. All local deltas must still be usable.
            const auto account = Budget::shared_baseline;
            auto hold = env.memory.limit(account) - baseline - (baseline - initial) + 1;
            CHECK(env.memory.charge(account, hold));
            const auto count = env.memory.allocations();
            auto result = draft.remove_comments(&writer, removed);
            CHECK(!result && result.error() == InternalError::BudgetExceeded);
            CHECK(env.memory.allocations() > count);
            env.memory.refund(account, hold);
            CHECK(env.memory.used(account) == baseline && draft.revision == 6);
            CHECK(draft.part("a.xml", {})->text() == "<a>5</a>" && draft.part("b.xml", {})->text() == "<b>6</b>");
        }
        const auto account = Budget::private_chunks;
        const auto hold = env.memory.limit(account) - env.memory.used(account);
        CHECK(env.memory.charge(account, hold));
        auto before = env.memory.allocations();
        CHECK(writer.rewind(draft, *middle) == 1 && !writer.rewind(draft, *inner));
        CHECK(env.memory.allocations() == before && draft.revision == 1);
        env.memory.refund(account, hold);
        CHECK(draft.part_count() == root.part_count() && draft.part("word/comments.xml", {}));
        CHECK(draft.part("a.xml", {})->text() == "<a>1</a>" && draft.part("b.xml", {})->text() == "<b>0</b>");
        CHECK(draft.write_xml(&writer, "b.xml", "<b>retry</b>"));
        before = env.memory.allocations();
        CHECK(writer.rewind(draft, *outer) == 0 && env.memory.allocations() == before);
        CHECK(!draft.revision && draft.save_zip({})->text() == original->text());
        CHECK(writer.restore(root) && writer.state() == WriteState::Ready);
        CHECK(!env.memory.used(Budget::undo));
    }
    return 0;
}

#if OPENXML_ENABLE_SHEET
static int sheet_pool_publication() {
    using namespace ox;
    Limits limits;
    limits.fill(64u << 20);
    Environment env(limits);
    {
        Document root(env), pinned(env);
        HybridTxEngine writer;
        constexpr Text label = "shared value repeated across the sheet <&> with a single physical entry";
        Matrix matrix{0, 0, 50000, 10, 0, &label, [](const void* input, unsigned) noexcept {
            return Cell{2, *static_cast<const Text*>(input), 0, 0, 0, 7, true};
        }};
        {
            Document draft(env);
            CHECK(writer.begin(root, draft, 1));
            Receipt receipt;
            CHECK(draft.matrix(matrix, receipt) && receipt.processed == 500000);
            CHECK(draft.shared_strings() == 1 && draft.referenced_formats() == 1);
            CHECK(writer.prepare(root, draft) && !root.shared_strings());
            auto allocations = env.memory.allocations();
            CHECK(writer.publish(root, draft, 1) && allocations == env.memory.allocations());
            CHECK(root.shared_strings() == 1 && root.referenced_formats() == 1);
            CHECK(env.memory.used(Budget::private_chunks) < 32u << 20);
            uint64_t size{};
            CHECK(root.snapshot(nullptr, 0, size) && size > label.size()*500000);
            CHECK(pinned.clone(root));
        }
        matrix.rows = matrix.cols = 1;
        matrix.source = nullptr;
        matrix.get = [](const void*, unsigned) noexcept {
            return Cell{2, "new", 0, 0, 0, 16391, true}; // collision with xf 7
        };
        for (bool interrupt : {true, false}) {
            Document draft(env);
            CHECK(writer.begin(root, draft, 2));
            auto mark = writer.savepoint(draft, 0);
            Receipt receipt;
            CHECK(mark && draft.matrix(matrix, receipt));
            CHECK(draft.shared_strings() == 2 && draft.referenced_formats() == 2);
            CHECK(writer.rewind(draft, *mark) == 0 && draft.shared_strings() == 1);
            CHECK(draft.referenced_formats() == 1 && draft.matrix(matrix, receipt));
            CHECK(draft.matrix(matrix, receipt) && draft.shared_strings() == 2);
            if (interrupt) {
                auto b = Budget::private_chunks;
                auto hold = env.memory.limit(b) - env.memory.used(b);
                CHECK(env.memory.charge(b, hold));
                auto r = writer.prepare(root, draft);
                CHECK(!r && r.error() == InternalError::BudgetExceeded);
                env.memory.refund(b, hold);
                CHECK(writer.state() == WriteState::Ready && root.revision == 1);
                CHECK(root.shared_strings() == 1 && root.referenced_formats() == 1);
            } else {
                CHECK(writer.prepare(root, draft));
                auto allocations = env.memory.allocations();
                CHECK(writer.publish(root, draft, 2) && allocations == env.memory.allocations());
                CHECK(root.shared_strings() == 2 && root.referenced_formats() == 2);
                CHECK(snapshot(root).find(R"(s="16391" t="inlineStr"><is><t>new</t>)") != std::string::npos);
            }
        }
        CHECK(pinned.shared_strings() == 1 && pinned.referenced_formats() == 1);
        CHECK(pinned.revision == 1 && root.revision == 2);
    }
    for (unsigned b = 0; b < budget_count; ++b) CHECK(!env.memory.used(Budget(b)));
    return 0;
}

static int sheet_pool_boundaries() {
    using namespace ox;
    Limits limits;
    limits.fill(16u << 20);
    Environment env(limits);
    Document root(env);
    HybridTxEngine writer;
    std::string values[4097];
    for (unsigned i = 1; i < 4097; ++i) values[i] = "value-" + std::to_string(i);
    Matrix batch{0, 0, 4097, 1, 0, values, [](const void* source, unsigned i) noexcept {
        return Cell{2, static_cast<const std::string*>(source)[i], 0, 0, 0, i, true};
    }};
    for (unsigned version = 1; version <= 2; ++version) {
        Document draft(env);
        Receipt receipt;
        CHECK(writer.begin(root, draft, version));
        batch.mode = 2;
        CHECK(draft.matrix(batch, receipt) && draft.shared_strings() == root.shared_strings());
        batch.mode = 0;
        CHECK(draft.matrix(batch, receipt) && writer.prepare(root, draft));
        CHECK(writer.publish(root, draft, version));
        CHECK(root.shared_strings() == 4097 && root.referenced_formats() == 4097);
        auto xml = snapshot(root);
        CHECK(xml.find("<t></t>") != std::string::npos);
        CHECK(xml.find("<t>value-4095</t>") < xml.find("<t>value-4096</t>"));
        CHECK(xml.find("<t>value-4096</t>") != std::string::npos);
    }
    return 0;
}
static int sheet_pool_highcard_and_arena() {
    using namespace ox;
    Limits limits;
    limits.fill(64u << 20);
    Environment env(limits);
    {
        Document root(env), pinned(env);
        HybridTxEngine writer;
        constexpr unsigned kCount = 2600;
        std::vector<std::string> items;
        items.reserve(kCount);
        for (unsigned i = 0; i < kCount; ++i) {
            // Exceed 64 KiB CharBlock with mixed ASCII/CJK and XML escapes.
            items.push_back("条目#" + std::to_string(i) + " <A&B> " + std::string(32, static_cast<char>('a' + (i % 26))));
        }
        // Oversized string spilled to BlobStore (> 64 KiB).
        items.push_back("BIG:" + std::string(70000, 'Z') + "&<>");
        const unsigned total = static_cast<unsigned>(items.size());
        Matrix batch{0, 0, total, 1, 0, &items, [](const void* src, unsigned i) noexcept {
            const auto& v = *static_cast<const std::vector<std::string>*>(src);
            return Cell{2, v[i], 0, 0, 0, i % 128, true};
        }};
        {
            Document draft(env);
            Receipt receipt;
            CHECK(writer.begin(root, draft, 1));
            CHECK(draft.matrix(batch, receipt) && receipt.processed == total);
            CHECK(draft.shared_strings() == total && draft.referenced_formats() == 128);
            CHECK(writer.prepare(root, draft));
            auto allocs = env.memory.allocations();
            CHECK(writer.publish(root, draft, 1) && env.memory.allocations() == allocs);
            CHECK(pinned.clone(root));
        }
        auto xml = snapshot(root);
        CHECK(xml.find("<t>条目#0 &lt;A&amp;B&gt; ") != std::string::npos);
        CHECK(xml.find("BIG:" + std::string(70000, 'Z') + "&amp;&lt;&gt;") != std::string::npos);
        // Edit draft across a new CharBlock boundary and confirm pinned snapshot stays intact.
        {
            Document draft(env);
            Receipt receipt;
            const std::string extra = "post-pin-entry";
            Matrix one{total, 0, 1, 1, 0, &extra, [](const void* src, unsigned) noexcept {
                return Cell{2, *static_cast<const std::string*>(src), 0, 0, 0, 7, true};
            }};
            CHECK(writer.begin(root, draft, 2));
            CHECK(draft.matrix(one, receipt));
            CHECK(draft.shared_strings() == total + 1);
            CHECK(writer.prepare(root, draft) && writer.publish(root, draft, 2));
        }
        CHECK(pinned.shared_strings() == total);
        CHECK(snapshot(pinned).find("post-pin-entry") == std::string::npos);
        CHECK(snapshot(root).find("post-pin-entry") != std::string::npos);
    }
    for (unsigned b = 0; b < budget_count; ++b) CHECK(!env.memory.used(Budget(b)));
    return 0;
}
#endif

#if OPENXML_ENABLE_DECK
// Duplicate a slide with shared media and notes, inject private_chunks budget
// exhaustion during MoveSlide, and verify full rollback to pre-duplicate state.
static int deck_move_slide_alloc_failure_rollback() {
    using namespace ox;
    constexpr Text ct = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
<Default Extension="xml" ContentType="application/xml"/>
<Default Extension="png" ContentType="image/png"/>
<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>
<Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>
<Override PartName="/ppt/slides/slide2.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>
</Types>)";
    constexpr Text root_rels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>
</Relationships>)";
    constexpr Text pres = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
<p:sldIdLst><p:sldId id="256" r:id="rId1"/><p:sldId id="257" r:id="rId2"/></p:sldIdLst>
<p:sldSz cx="12192000" cy="6858000"/>
</p:presentation>)";
    constexpr Text pres_rels = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/>
<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide2.xml"/>
</Relationships>)";
    constexpr Text s1 = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">
<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld>
</p:sld>)";
    constexpr Text flat_prefix = R"(<pkg:package xmlns:pkg="http://schemas.microsoft.com/office/2006/xmlPackage">)";
    auto wrap = [](Text name, Text type, Text body) {
        std::string out = "<pkg:part pkg:name=\"";
        out.append(name);
        out.append("\" pkg:contentType=\"");
        out.append(type);
        out.append("\"><pkg:xmlData>");
        auto decl_end = body.find("?>");
        if (body.starts_with("<?xml") && decl_end != Text::npos) body.remove_prefix(decl_end + 2);
        out.append(body);
        out.append("</pkg:xmlData></pkg:part>");
        return out;
    };
    std::string pkg(flat_prefix);
    pkg += wrap("/_rels/.rels", "application/vnd.openxmlformats-package.relationships+xml", root_rels);
    pkg += wrap("/ppt/presentation.xml", "application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml", pres);
    pkg += wrap("/ppt/_rels/presentation.xml.rels", "application/vnd.openxmlformats-package.relationships+xml", pres_rels);
    pkg += wrap("/ppt/slides/slide1.xml", "application/vnd.openxmlformats-officedocument.presentationml.slide+xml", s1);
    pkg += wrap("/ppt/slides/slide2.xml", "application/vnd.openxmlformats-officedocument.presentationml.slide+xml", s1);
    pkg += "</pkg:package>";
    (void)ct;

    Limits limits;
    limits.fill(4u << 20);
    Environment env(limits);
    Document root(env);
    CHECK(root.open_package(std::as_bytes(std::span(pkg)), true, false, {}));
    auto original = root.save_zip({});
    CHECK(original);
    const uint32_t orig_parts = root.part_count();

    HybridTxEngine writer;
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 1));
        DeckDuplicateSlideSpec dup{};
        dup.slide_locator = "slide:0";
        CHECK(draft.duplicate_deck_slide(&writer, dup, {}));
        CHECK(draft.part_count() > orig_parts);

        // Exhaust private_chunks budget right before MoveSlide
        const auto available = env.memory.limit(Budget::private_chunks) - env.memory.used(Budget::private_chunks);
        CHECK(env.memory.charge(Budget::private_chunks, available));
        DeckMoveSlideSpec mv{};
        mv.slide_locator = "slide:1";
        mv.has_to_index = true;
        mv.to_index = 2;
        auto mv_res = draft.move_deck_slide(&writer, mv, {});
        CHECK(!mv_res && mv_res.error() == InternalError::BudgetExceeded);

        const auto allocs_before = env.memory.allocations();
        CHECK(writer.restore(root));
        CHECK(env.memory.allocations() == allocs_before);
        env.memory.refund(Budget::private_chunks, available);
    }
    CHECK(writer.state() == WriteState::Ready);
    CHECK(root.revision == 0);
    CHECK(root.part_count() == orig_parts);
    CHECK(root.save_zip({})->text() == original->text());

    // Retry duplicate + move after refund succeeds cleanly
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 2));
        DeckDuplicateSlideSpec dup{};
        dup.slide_locator = "slide:0";
        CHECK(draft.duplicate_deck_slide(&writer, dup, {}));
        DeckMoveSlideSpec mv{};
        mv.slide_locator = "slide:1";
        mv.has_to_index = true;
        mv.to_index = 2;
        CHECK(draft.move_deck_slide(&writer, mv, {}));
        CHECK(writer.prepare(root, draft));
        CHECK(writer.publish(root, draft, 2));
    }
    CHECK(root.revision == 1);
    auto final_pres = root.part("ppt/presentation.xml", {});
    CHECK(final_pres && final_pres->text().find("id=\"258\"") != Text::npos);
    return 0;
}
#endif

int test_transactions() {
#if OPENXML_ENABLE_SHEET
    CHECK(!sheet_pool_publication());
    CHECK(!sheet_pool_boundaries());
    CHECK(!sheet_pool_highcard_and_arena());
#endif
#if OPENXML_ENABLE_DECK
    CHECK(!deck_move_slide_alloc_failure_rollback());
#endif
    CHECK(!slide_rollback());
    CHECK(!worksheet_savepoints());
    CHECK(!overlapping_parts());
    using namespace ox;
    Limits limits;
    limits.fill(1u << 20);
    Environment env(limits);
    Document root(env);
    HybridTxEngine writer;
    Document initial(env);
    CHECK(writer.begin(root, initial, 1));
#if OPENXML_ENABLE_WORD
    const Column columns[] = {{914400, "left"}, {914400, "right"}};
    CHECK(initial.insert(0, columns));
#endif
    CHECK(writer.prepare(root, initial));
    CHECK(writer.state() == WriteState::Pending && !root.revision);
    auto before = env.memory.allocations();
    CHECK(!writer.publish(root, initial, 2) && writer.state() == WriteState::Pending);
    CHECK(writer.publish(root, initial, 1));
    CHECK(env.memory.allocations() == before && writer.state() == WriteState::Ready);
    auto original = snapshot(root);
    auto base = root.revision;
    Document pinned(env);
    CHECK(pinned.clone(root));

#if OPENXML_ENABLE_WORD
    CHECK(base == 1 && original.find("right") != std::string::npos);
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 2));
        auto top = writer.savepoint(draft, 0);
        CHECK(top && draft.insert(0, columns));
        auto level = writer.savepoint(draft, 1);
        CHECK(level && draft.insert(2, columns));
        auto third = writer.savepoint(draft, 2);
        CHECK(third && draft.insert(4, columns));
        auto charged = env.memory.used(Budget::private_chunks);
        auto reserve = limits[1] - charged;
        CHECK(env.memory.charge(Budget::private_chunks, reserve));
        auto failed = draft.insert(6, columns);
        CHECK(!failed && failed.error() == InternalError::BudgetExceeded);
        env.memory.refund(Budget::private_chunks, reserve);
        before = env.memory.allocations();
        CHECK(writer.rewind(draft, *top) == 0);
        CHECK(!writer.rewind(draft, *level) && !writer.rewind(draft, *third));
        CHECK(env.memory.allocations() == before && snapshot(draft) == original);
        CHECK(!draft.insert(99, columns));
        CHECK(writer.restore(root) && writer.state() == WriteState::Ready);
        CHECK(snapshot(root) == original && root.revision == base);
    }
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 3) && draft.insert(1, columns));
        std::atomic_bool cancel{true};
        before = env.memory.allocations();
        auto r = writer.prepare(root, draft, Cancel{&cancel});
        CHECK(!r && r.error() == InternalError::Cancelled && env.memory.allocations() == before);
        CHECK(writer.state() == WriteState::Ready && snapshot(root) == original);
    }
#endif
    for (unsigned i = 0; i < budget_count; ++i) {
        Document draft(env);
        CHECK(writer.begin(root, draft, 4+i));
        auto b = Budget(i);
        auto available = limits[i] - env.memory.used(b);
        CHECK(env.memory.charge(b, available));
        auto rejected = env.memory.allocate(b, 1);
        CHECK(!rejected && rejected.error() == (b == Budget::pinned_views ? InternalError::ViewPinBudget
                                                                         : InternalError::BudgetExceeded));
        before = env.memory.allocations();
        CHECK(writer.restore(root) && writer.state() == WriteState::Ready);
        CHECK(env.memory.allocations() == before);
        env.memory.refund(b, available);
        CHECK(snapshot(root) == original && root.revision == base);
    }
    {
        Document draft(env);
        CHECK(writer.begin(root, draft, 99));
        ++root.revision; // simulate a violated exclusive-root invariant
        CHECK(!writer.restore(root) && writer.state() == WriteState::Quarantined);
        CHECK(!writer.begin(root, draft, 100));
        CHECK(snapshot(pinned) == original && pinned.revision == base);
    }
    return 0;
}
