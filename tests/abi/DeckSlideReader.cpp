/**
 * @file DeckSlideReader.cpp
 * @brief Regression tests for O(1)-memory streaming SlideReader, lazy failure semantics,
 *        500-slide large-media memory bound, skip/notes support, and deck.read_slide parity.
 */

#include <openxml/c/openxml_stream.h>
#ifdef TEST_PROTOCOL
#include "Protocol.hpp"
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "deck_slide_reader:%d: %s\n", __LINE__, #expr); return 1; } } while (0)
#define REQUIRE_RC(call, expected) do { const int _rc = (call); if (_rc != (expected)) { std::fprintf(stderr, "deck_slide_reader:%d: %s returned %d (expected %d)\n", __LINE__, #call, _rc, (int)(expected)); return 1; } } while (0)

namespace {

openxml_str_t sv(std::string_view s) noexcept {
    openxml_str_t out{};
    out.ptr = s.data();
    out.byte_len = static_cast<uint32_t>(s.size());
    return out;
}

std::string to_str(openxml_str_t s) {
    return (s.ptr && s.byte_len) ? std::string(s.ptr, s.byte_len) : std::string();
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
    offsets.reserve(entries.size());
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

void write_bytes(const std::filesystem::path& p, const std::string& bytes) {
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    ofs.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

uint64_t total_env_used(const openxml_env_t* env) noexcept {
    uint64_t sum = 0;
    for (uint32_t i = 0; i < 7u; ++i) {
        uint64_t used = 0, limit = 0;
        if (openxml_env_budget(env, i, &used, &limit) == OPENXML_OK) sum += used;
    }
    return sum;
}

std::string make_strict_deck(std::string_view second_slide, std::string_view second_id = "521", bool external = false) {
    std::vector<ZipEntry> entries;
    entries.push_back({"_rels/.rels",
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="doc" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument" Target="custom/pres.xml"/></Relationships>)"});
    entries.push_back({"custom/pres.xml",
        std::string(R"(<pres:presentation xmlns:pres="http://purl.oclc.org/ooxml/presentationml/main" xmlns:rel="http://purl.oclc.org/ooxml/officeDocument/relationships"><pres:sldIdLst><pres:sldId id="543" rel:id="r9"/><pres:sldId id=")") +
        std::string(second_id) + R"(" rel:id="r2"/></pres:sldIdLst></pres:presentation>)"});
    entries.push_back({"custom/_rels/pres.xml.rels",
        std::string(R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="r2" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/slide" Target="/pages/a.xml")") +
        (external ? R"( TargetMode="External")" : "") +
        R"(/><Relationship Id="r9" Type="http://purl.oclc.org/ooxml/officeDocument/relationships/slide" Target="../pages/z.xml"/></Relationships>)"});
    auto& relationships = entries.back().data;
    for (int i = 0; i < 64; ++i)
        relationships.insert(relationships.find("</Relationships>"),
            "<Relationship Id=\"other" + std::to_string(i) + "\" Type=\"urn:extra\" Target=\"unused.xml\"/>");
    // A duplicate must not replace the first, even if it is external.
    relationships.insert(relationships.find("</Relationships>"),
        R"(<Relationship Id="r9" Type="urn:extra" Target="https://example.org/" TargetMode="External"/>)");
    entries.push_back({"pages/z.xml",
        R"(<p:sld xmlns:p="http://purl.oclc.org/ooxml/presentationml/main" xmlns:a="http://purl.oclc.org/ooxml/drawingml/main" xmlns:m="http://schemas.openxmlformats.org/markup-compatibility/2006"><p:cSld name="Opening"><p:spTree><p:nvGrpSpPr><p:cNvPr id="99" name="tree"/></p:nvGrpSpPr><p:grpSp><p:nvGrpSpPr><p:cNvPr id="2" name="group"/></p:nvGrpSpPr><p:sp><p:nvSpPr><p:cNvPr id="3" name="textbox"/></p:nvSpPr><p:txBody><a:p><a:r><a:t>A &amp; B</a:t></a:r><a:br/><a:fld><a:t>field</a:t></a:fld></a:p><a:p/></p:txBody></p:sp></p:grpSp><m:AlternateContent><m:Choice Requires="a"><p:pic><p:nvPicPr><p:cNvPr id="7" name="skip"/></p:nvPicPr></p:pic></m:Choice><m:Fallback><p:pic><p:nvPicPr><p:cNvPr id="8" name="image"/></p:nvPicPr></p:pic></m:Fallback></m:AlternateContent><p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id="9" name="table"/></p:nvGraphicFramePr><a:graphic><a:graphicData><a:tbl><a:tr><a:tc><a:txBody><a:p><a:r><a:t>cell</a:t></a:r></a:p></a:txBody></a:tc></a:tr></a:tbl></a:graphicData></a:graphic></p:graphicFrame></p:spTree></p:cSld></p:sld>)"});
    if (!second_slide.empty()) {
        entries.push_back({"pages/a.xml", std::string(second_slide)});
    }
    // Text-only scan must not touch secondary relationship parts.
    entries.push_back({"pages/_rels/z.xml.rels", "invalid xml"});
    return build_zip(entries);
}

std::string make_transitional_notes_deck() {
    return build_zip({
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/notesSlides/notesSlide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml"/></Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
        {"ppt/presentation.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst></p:presentation>)"},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/></Relationships>)"},
        {"ppt/slides/slide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:sld xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld name="Agenda"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="Title"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Hello Stream</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)"},
        {"ppt/slides/_rels/slide1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesSlide" Target="../notesSlides/notesSlide1.xml"/></Relationships>)"},
        {"ppt/notesSlides/notesSlide1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:notes xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main"><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/><p:sp><p:nvSpPr><p:cNvPr id="2" name="NotesBody"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr/><p:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Speaker note 1</a:t></a:r></a:p><a:p><a:r><a:t>Speaker note 2</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:notes>)"}
    });
}

// Builds a 500-slide PPTX with ~40 MB of embedded stored media without allocating duplicate copies.
void write_500_slide_large_media_pptx(const std::filesystem::path& path, uint32_t slide_count, uint32_t media_count, size_t media_bytes_each) {
    struct Meta { std::string name; uint32_t offset; uint32_t crc; uint32_t size; };
    std::vector<Meta> metas;
    metas.reserve(slide_count + media_count + 4);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    uint32_t pos = 0;
    auto put16 = [&](uint16_t v) { char b[2] = {char(v & 0xFF), char((v >> 8) & 0xFF)}; ofs.write(b, 2); pos += 2; };
    auto put32 = [&](uint32_t v) { char b[4] = {char(v & 0xFF), char((v >> 8) & 0xFF), char((v >> 16) & 0xFF), char((v >> 24) & 0xFF)}; ofs.write(b, 4); pos += 4; };
    auto write_entry = [&](const std::string& name, const char* data, size_t len) {
        const uint32_t off = pos;
        const uint32_t crc = crc32_ieee(data, len);
        put32(0x04034b50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(uint32_t(len)); put32(uint32_t(len));
        put16(uint16_t(name.size())); put16(0);
        ofs.write(name.data(), static_cast<std::streamsize>(name.size())); pos += uint32_t(name.size());
        ofs.write(data, static_cast<std::streamsize>(len)); pos += uint32_t(len);
        metas.push_back({name, off, crc, uint32_t(len)});
    };

    std::string pres = R"(<p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><p:sldIdLst>)";
    std::string rels = R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
    for (uint32_t i = 0; i < slide_count; ++i) {
        const uint32_t id = 256u + i;
        pres += "<p:sldId id=\"" + std::to_string(id) + "\" r:id=\"r" + std::to_string(i + 1) + "\"/>";
        rels += "<Relationship Id=\"r" + std::to_string(slide_count - i) +
                "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide" +
                std::to_string(slide_count - i) + ".xml\"/>";
    }
    pres += "</p:sldIdLst></p:presentation>";
    rels += "</Relationships>";

    const std::string root_rels =
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="r1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)";
    write_entry("_rels/.rels", root_rels.data(), root_rels.size());
    write_entry("ppt/presentation.xml", pres.data(), pres.size());
    write_entry("ppt/_rels/presentation.xml.rels", rels.data(), rels.size());

    for (uint32_t i = 0; i < slide_count; ++i) {
        const std::string sxml =
            R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld name="S)" +
            std::to_string(i) + R"("><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/></p:nvGrpSpPr><p:sp><p:nvSpPr><p:cNvPr id="2" name="B"/></p:nvSpPr><p:txBody><a:p><a:r><a:t>Slide )" +
            std::to_string(i) + R"(</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)";
        write_entry("ppt/slides/slide" + std::to_string(i + 1) + ".xml", sxml.data(), sxml.size());
    }

    // Add large media entries (never decompressed during text streaming!).
    std::string media_buf(media_bytes_each, 'M');
    for (uint32_t m = 0; m < media_count; ++m) {
        media_buf[0] = static_cast<char>('A' + (m % 26));
        write_entry("ppt/media/blob" + std::to_string(m + 1) + ".bin", media_buf.data(), media_buf.size());
    }

    const uint32_t cd_start = pos;
    for (const auto& mt : metas) {
        put32(0x02014b50u); put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(mt.crc); put32(mt.size); put32(mt.size);
        put16(uint16_t(mt.name.size())); put16(0); put16(0); put16(0); put16(0); put32(0); put32(mt.offset);
        ofs.write(mt.name.data(), static_cast<std::streamsize>(mt.name.size())); pos += uint32_t(mt.name.size());
    }
    const uint32_t cd_size = pos - cd_start;
    put32(0x06054b50u); put16(0); put16(0);
    put16(uint16_t(metas.size())); put16(uint16_t(metas.size()));
    put32(cd_size); put32(cd_start); put16(0);
}

} // namespace

int test_deck_slide_reader() {
    const auto base = std::filesystem::temp_directory_path() /
        ("ox_slide_reader_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(base);
    struct Cleanup {
        std::filesystem::path dir;
        ~Cleanup() { std::error_code ec; std::filesystem::remove_all(dir, ec); }
    } cleanup{base};

    openxml_env_t* env = nullptr;
    REQUIRE_RC(openxml_env_create(nullptr, &env), OPENXML_OK);

    const std::string empty_slide =
        R"(<p:sld xmlns:p="http://purl.oclc.org/ooxml/presentationml/main"><p:cSld><p:spTree/></p:cSld></p:sld>)";

    // 1. Strict OOXML order, nested group depth, table cells, mc:AlternateContent Fallback, corrupt slide rels skipped.
    {
        const auto p = base / "strict.pptx";
        write_bytes(p, make_strict_deck(empty_slide));
        const std::string ps = p.string();
        openxml_str_t path = sv(ps);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &path, nullptr, nullptr, &reader), OPENXML_OK);

        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide(OPENXML_OK, step));
        REQUIRE(page.slide_index0 == 0u);
        REQUIRE(page.slide_id == 543u);
        REQUIRE(to_str(page.part_uri) == "pages/z.xml");
        REQUIRE(to_str(page.name) == "Opening");
        REQUIRE(page.shapes.len == 4u);
        REQUIRE(page.shapes.elem_stride == sizeof(openxml_slide_stream_shape_t));
        REQUIRE(page.paragraphs.elem_stride == sizeof(openxml_str_t));
        const auto* sh = static_cast<const openxml_slide_stream_shape_t*>(page.shapes.ptr);
        const auto* paras = static_cast<const openxml_str_t*>(page.paragraphs.ptr);
        REQUIRE(sh[0].kind == OPENXML_SLIDE_STREAM_SHAPE_KIND_GROUP && sh[0].id == 2u && sh[0].group_depth == 0u);
        REQUIRE(sh[1].kind == OPENXML_SLIDE_STREAM_SHAPE_KIND_SHAPE && sh[1].id == 3u && sh[1].group_depth == 1u);
        REQUIRE(to_str(sh[1].name) == "textbox");
        REQUIRE(sh[1].paragraph_count == 2u);
        REQUIRE(to_str(paras[sh[1].first_paragraph]) == "A & B\nfield");
        REQUIRE(to_str(paras[sh[1].first_paragraph + 1]).empty());
        REQUIRE(sh[2].kind == OPENXML_SLIDE_STREAM_SHAPE_KIND_IMAGE && sh[2].id == 8u && sh[2].group_depth == 0u);
        REQUIRE(sh[3].kind == OPENXML_SLIDE_STREAM_SHAPE_KIND_GRAPHIC_FRAME && sh[3].id == 9u);
        REQUIRE(sh[3].paragraph_count == 1u && to_str(paras[sh[3].first_paragraph]) == "cell");

        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide(OPENXML_OK, step));
        REQUIRE(page.slide_index0 == 1u && page.slide_id == 521u);
        REQUIRE(to_str(page.part_uri) == "pages/a.xml");
        REQUIRE(page.shapes.len == 0u);

        // Idempotent EOF.
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide_eof(OPENXML_OK, step));
        REQUIRE(!page.shapes.len && page.shapes.elem_stride == sizeof(openxml_slide_stream_shape_t));
        REQUIRE(!page.paragraphs.len && page.paragraphs.elem_stride == sizeof(openxml_str_t));
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide_eof(OPENXML_OK, step));

        openxml_slide_reader_release(reader);
    }

    // 2. Lazy per-slide failure & sticky error semantics.
    {
        const auto p_bad = base / "corrupt_slide2.pptx";
        write_bytes(p_bad, make_strict_deck(R"(<p:sld xmlns:p="http://purl.oclc.org/ooxml/presentationml/main"><p:cSld><p:spTree/></p:cSld></wrong>)"));
        const std::string ps = p_bad.string();
        openxml_str_t path = sv(ps);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &path, nullptr, nullptr, &reader), OPENXML_OK);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide(OPENXML_OK, step));
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_ERR_INVALID_UTF8_OR_XML);
        // Sticky on subsequent call.
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_ERR_INVALID_UTF8_OR_XML);
        openxml_slide_reader_release(reader);

        const auto p_miss = base / "missing_slide2.pptx";
        write_bytes(p_miss, make_strict_deck({}));
        const std::string pm = p_miss.string();
        openxml_str_t mpath = sv(pm);
        REQUIRE_RC(openxml_slide_reader_open(env, &mpath, nullptr, nullptr, &reader), OPENXML_OK);
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_ERR_STALE_LOCATOR);
        openxml_slide_reader_release(reader);
    }

    // 3. Index, relationship, and per-slide limits + mid-stream cancellation.
    {
        const auto p = base / "limits.pptx";
        write_bytes(p, make_strict_deck(empty_slide));
        const std::string ps = p.string();
        openxml_str_t path = sv(ps);
        openxml_slide_reader_options_t opts{};
        openxml_slide_reader_t* reader = nullptr;

        openxml_slide_reader_options_init(&opts);
        openxml_slide_reader_set_limits(&opts, 0, 1, 0, 0, 0);
        REQUIRE_RC(openxml_slide_reader_open(env, &path, &opts, nullptr, &reader), OPENXML_ERR_SECURITY_LIMIT);

        openxml_slide_reader_options_init(&opts);
        openxml_slide_reader_set_limits(&opts, 0, 0, 1, 0, 0);
        REQUIRE_RC(openxml_slide_reader_open(env, &path, &opts, nullptr, &reader), OPENXML_ERR_SECURITY_LIMIT);

        openxml_slide_reader_options_init(&opts);
        openxml_slide_reader_set_limits(&opts, 0, 0, 0, 64, 0);
        REQUIRE_RC(openxml_slide_reader_open(env, &path, &opts, nullptr, &reader), OPENXML_OK);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_ERR_SECURITY_LIMIT);
        openxml_slide_reader_release(reader);

        openxml_cancel_t* cancel = nullptr;
        REQUIRE_RC(openxml_cancel_create(env, &cancel), OPENXML_OK);
        REQUIRE_RC(openxml_slide_reader_open(env, &path, nullptr, cancel, &reader), OPENXML_OK);
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, cancel), OPENXML_OK);
        REQUIRE_RC(openxml_cancel_request(cancel), OPENXML_OK);
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, cancel), OPENXML_ERR_CANCELLED);
        openxml_slide_reader_release(reader);
        openxml_cancel_release(cancel);
    }

    // 4. Reject duplicate slide IDs and external slide relationships.
    {
        const auto p_dup = base / "dup_id.pptx";
        write_bytes(p_dup, make_strict_deck(empty_slide, "543", false));
        const std::string pd = p_dup.string();
        openxml_str_t dpath = sv(pd);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &dpath, nullptr, nullptr, &reader), OPENXML_ERR_INVALID_UTF8_OR_XML);

        const auto p_ext = base / "ext_rel.pptx";
        write_bytes(p_ext, make_strict_deck(empty_slide, "521", true));
        const std::string pe = p_ext.string();
        openxml_str_t epath = sv(pe);
        REQUIRE_RC(openxml_slide_reader_open(env, &epath, nullptr, nullptr, &reader), OPENXML_ERR_INVALID_UTF8_OR_XML);
    }

    // 5. 500-slide PPTX with ~40 MB embedded media: O(1) memory strictly < 32 MB, media never decompressed, skip & early close clean.
    {
        const auto p_big = base / "large_500.pptx";
        write_500_slide_large_media_pptx(p_big, 500, 10, 4u << 20); // 10 x 4 MB = 40 MB media
        const std::string pb = p_big.string();
        openxml_str_t bpath = sv(pb);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &bpath, nullptr, nullptr, &reader), OPENXML_OK);
        uint64_t peak_env_bytes = total_env_used(env);
        uint32_t count = 0;
        for (;;) {
            uint32_t step = 0;
            openxml_slide_stream_page_t page{};
            openxml_slide_stream_page_init(&page);
            REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
            if (openxml_stream_is_slide_eof(OPENXML_OK, step)) break;
            REQUIRE(page.slide_index0 == count);
            REQUIRE(page.slide_id == 256u + count);
            const uint64_t cur = total_env_used(env);
            if (cur > peak_env_bytes) peak_env_bytes = cur;
            ++count;
        }
        REQUIRE(count == 500u);
        openxml_slide_reader_stats_t stats{};
        openxml_slide_reader_stats_init(&stats);
        REQUIRE_RC(openxml_slide_reader_stats(reader, &stats), OPENXML_OK);
        REQUIRE(stats.slides_read == 500u && stats.slides_total == 500u);
        REQUIRE(stats.zip_bytes > (40ULL << 20));
        REQUIRE(stats.uncompressed_bytes < (2ULL << 20)); // Media never decompressed!
        REQUIRE(stats.peak_slide_bytes < (1ULL << 20));
        REQUIRE(peak_env_bytes < (32ULL << 20));
        openxml_slide_reader_release(reader);
        REQUIRE(total_env_used(env) == 0u);

        // Skip test + early release with zero leaked budget.
        REQUIRE_RC(openxml_slide_reader_open(env, &bpath, nullptr, nullptr, &reader), OPENXML_OK);
        uint32_t skipped = 0;
        REQUIRE_RC(openxml_slide_reader_skip(reader, 498u, &skipped, nullptr), OPENXML_OK);
        REQUIRE(skipped == 498u);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide(OPENXML_OK, step) && page.slide_index0 == 498u);
        openxml_slide_reader_release(reader);
        REQUIRE(total_env_used(env) == 0u);
    }

    // 6. Notes extraction + 7. deck.read_slide via openxml_view_exec and L3 JSON/CBOR/MsgPack parity.
    {
        const std::string notes_zip = make_transitional_notes_deck();
        const auto p_notes = base / "notes.pptx";
        write_bytes(p_notes, notes_zip);
        const std::string pn = p_notes.string();
        openxml_str_t npath = sv(pn);
        openxml_slide_reader_options_t opts{};
        openxml_slide_reader_options_init(&opts);
        openxml_slide_reader_set_include_notes(&opts, 1);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &npath, &opts, nullptr, &reader), OPENXML_OK);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(openxml_stream_is_slide(OPENXML_OK, step));
        REQUIRE(to_str(page.notes) == "Speaker note 1\nSpeaker note 2");
        openxml_slide_reader_release(reader);

#ifdef TEST_PROTOCOL
        openxml_doc_t* doc = nullptr;
        REQUIRE_RC(openxml_doc_open_zip(env, notes_zip.data(), notes_zip.size(), nullptr, &doc), OPENXML_OK);
        openxml_view_t* view = nullptr;
        REQUIRE_RC(openxml_view_acquire(doc, &view), OPENXML_OK);

        auto check_parity = [&](std::string_view payload, std::string& out_json) -> int {
            using namespace openxml::protocol;
            std::string rc_str, rm_str;
            auto c_req = transcode(Encoding::Json, Encoding::Cbor, payload);
            auto m_req = transcode(Encoding::Json, Encoding::MsgPack, payload);
            REQUIRE(c_req && m_req);
            REQUIRE_RC(execute_encoded(nullptr, view, "deck.read_slide", Encoding::Json, payload, out_json), OPENXML_OK);
            REQUIRE_RC(execute_encoded(nullptr, view, "deck.read_slide", Encoding::Cbor, *c_req, rc_str), OPENXML_OK);
            REQUIRE_RC(execute_encoded(nullptr, view, "deck.read_slide", Encoding::MsgPack, *m_req, rm_str), OPENXML_OK);
            auto cj = transcode(Encoding::Cbor, Encoding::Json, rc_str);
            auto mj = transcode(Encoding::MsgPack, Encoding::Json, rm_str);
            REQUIRE(cj && mj && out_json == *cj && out_json == *mj);
            return 0;
        };

        std::string j_no, j_yes;
        REQUIRE(!check_parity(R"({"slide_index0":0,"include_notes":false})", j_no));
        REQUIRE(j_no.find("Hello Stream") != std::string::npos);
        REQUIRE(j_no.find("Speaker note 1") == std::string::npos);
        REQUIRE(!check_parity(R"({"slide_index0":0,"include_notes":true})", j_yes));
        REQUIRE(j_yes.find("Speaker note 1") != std::string::npos);
        REQUIRE(j_yes.find("Speaker note 2") != std::string::npos);

        // Out-of-range slide index returns STALE_LOCATOR.
        {
            using namespace openxml::protocol;
            std::string resp;
            REQUIRE_RC(execute_encoded(nullptr, view, "deck.read_slide", Encoding::Json, R"({"slide_index0":5})", resp),
                       OPENXML_ERR_STALE_LOCATOR);
        }

        openxml_view_release(view);
        openxml_doc_release(doc);
#endif
    }

    // Large slide index (120 slides): unique IDs succeed; duplicate ID is rejected.
    {
        auto make_many_slides = [&](bool duplicate_last) -> std::string {
            constexpr int kCount = 120;
            std::vector<ZipEntry> entries;
            std::string ct =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)";
            std::string pres =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><p:sldIdLst>)";
            std::string prels =
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
            for (int i = 0; i < kCount; ++i) {
                const int sid = (duplicate_last && i == kCount - 1) ? 256 + 17 : (256 + i);
                const std::string sname = "slide" + std::to_string(i + 1) + ".xml";
                const std::string rid = "rId" + std::to_string(i + 1);
                ct += R"(<Override PartName="/ppt/slides/)" + sname +
                      R"(" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/>)";
                pres += R"(<p:sldId id=")" + std::to_string(sid) + R"(" r:id=")" + rid + R"("/>)";
                prels += R"(<Relationship Id=")" + rid +
                         R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/)" +
                         sname + R"("/>)";
                entries.push_back({"ppt/slides/" + sname,
                    R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld name="S)" +
                    std::to_string(i) + R"("><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name="root"/></p:nvGrpSpPr><p:sp><p:nvSpPr><p:cNvPr id="2" name="box"/></p:nvSpPr><p:txBody><a:p><a:r><a:t>p)" +
                    std::to_string(i) + R"(</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>)"});
            }
            ct += "</Types>";
            pres += "</p:sldIdLst></p:presentation>";
            prels += "</Relationships>";
            entries.push_back({"[Content_Types].xml", std::move(ct)});
            entries.push_back({"_rels/.rels",
                R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"});
            entries.push_back({"ppt/presentation.xml", std::move(pres)});
            entries.push_back({"ppt/_rels/presentation.xml.rels", std::move(prels)});
            return build_zip(entries);
        };

        const auto ok_path = std::filesystem::temp_directory_path() / "ox_slide_reader_120_ok.pptx";
        const auto dup_path = std::filesystem::temp_directory_path() / "ox_slide_reader_120_dup.pptx";
        write_bytes(ok_path, make_many_slides(false));
        write_bytes(dup_path, make_many_slides(true));
        const std::string ok_u8 = ok_path.string();
        const std::string dup_u8 = dup_path.string();
        const openxml_str_t ok_s = sv(ok_u8);
        const openxml_str_t dup_s = sv(dup_u8);

        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &dup_s, nullptr, nullptr, &reader), OPENXML_ERR_INVALID_UTF8_OR_XML);
        REQUIRE(reader == nullptr);
        REQUIRE(total_env_used(env) == 0);

        REQUIRE_RC(openxml_slide_reader_open(env, &ok_s, nullptr, nullptr, &reader), OPENXML_OK);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        uint32_t count = 0;
        while (openxml_slide_reader_next(reader, &step, &page, nullptr) == OPENXML_OK &&
               step == OPENXML_SLIDE_STREAM_STEP_SLIDE) {
            REQUIRE(page.slide_index0 == count);
            REQUIRE(page.shapes.len == 1);
            REQUIRE(page.paragraphs.len == 1);
            const auto* paras = static_cast<const openxml_str_t*>(page.paragraphs.ptr);
            REQUIRE(to_str(paras[0]) == "p" + std::to_string(count));
            ++count;
        }
        REQUIRE(count == 120);
        openxml_slide_reader_release(reader);
        std::error_code ec;
        std::filesystem::remove(ok_path, ec);
        std::filesystem::remove(dup_path, ec);
        REQUIRE(total_env_used(env) == 0);
    }

    // Many shapes (150 shapes x 3 paragraphs) plus nested group shape with line breaks.
    {
        std::string sxml =
            R"(<p:sld xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"><p:cSld name="Dense"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name="root"/></p:nvGrpSpPr>)";
        for (int i = 0; i < 150; ++i) {
            sxml += R"(<p:sp><p:nvSpPr><p:cNvPr id=")" + std::to_string(10 + i) +
                    R"(" name="s)" + std::to_string(i) + R"("/></p:nvSpPr><p:txBody>)";
            for (int p = 0; p < 3; ++p) {
                sxml += R"(<a:p><a:r><a:t>s)" + std::to_string(i) + "_p" + std::to_string(p) +
                        R"(</a:t></a:r>)" + (p == 1 ? R"(<a:br/><a:r><a:t>nl</a:t></a:r>)" : "") +
                        R"(</a:p>)";
            }
            sxml += R"(</p:txBody></p:sp>)";
        }
        sxml += R"(<p:grpSp><p:nvGrpSpPr><p:cNvPr id="500" name="outer"/></p:nvGrpSpPr><p:sp><p:nvSpPr><p:cNvPr id="501" name="inner"/></p:nvSpPr><p:txBody><a:p><a:r><a:t>gA</a:t></a:r><a:br/><a:r><a:t>gB</a:t></a:r></a:p></p:txBody></p:sp></p:grpSp>)";
        sxml += R"(</p:spTree></p:cSld></p:sld>)";

        const std::string zip = build_zip({
            {"[Content_Types].xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/></Types>)"},
            {"_rels/.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"},
            {"ppt/presentation.xml",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><p:presentation xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><p:sldIdLst><p:sldId id="256" r:id="rId1"/></p:sldIdLst></p:presentation>)"},
            {"ppt/_rels/presentation.xml.rels",
             R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide" Target="slides/slide1.xml"/></Relationships>)"},
            {"ppt/slides/slide1.xml", std::move(sxml)},
        });
        const auto dense_path = std::filesystem::temp_directory_path() / "ox_slide_reader_dense.pptx";
        write_bytes(dense_path, zip);
        const std::string dense_u8 = dense_path.string();
        const openxml_str_t dense_s = sv(dense_u8);
        openxml_slide_reader_t* reader = nullptr;
        REQUIRE_RC(openxml_slide_reader_open(env, &dense_s, nullptr, nullptr, &reader), OPENXML_OK);
        uint32_t step = 0;
        openxml_slide_stream_page_t page{};
        openxml_slide_stream_page_init(&page);
        REQUIRE_RC(openxml_slide_reader_next(reader, &step, &page, nullptr), OPENXML_OK);
        REQUIRE(step == OPENXML_SLIDE_STREAM_STEP_SLIDE);
        REQUIRE(page.shapes.len == 152); // 150 shapes + outer group + inner shape
        REQUIRE(page.paragraphs.len == 451);
        const auto* shapes = static_cast<const openxml_slide_stream_shape_t*>(page.shapes.ptr);
        const auto* paras = static_cast<const openxml_str_t*>(page.paragraphs.ptr);
        for (int i = 0; i < 150; ++i) {
            const auto& sh = shapes[i];
            REQUIRE(sh.paragraph_count == 3);
            REQUIRE(to_str(paras[sh.first_paragraph + 0]) == "s" + std::to_string(i) + "_p0");
            REQUIRE(to_str(paras[sh.first_paragraph + 1]) == "s" + std::to_string(i) + "_p1\nnl");
            REQUIRE(to_str(paras[sh.first_paragraph + 2]) == "s" + std::to_string(i) + "_p2");
        }
        const auto& outer = shapes[150];
        const auto& inner = shapes[151];
        REQUIRE(outer.paragraph_count == 0);
        REQUIRE(inner.paragraph_count == 1);
        REQUIRE(to_str(paras[inner.first_paragraph]) == "gA\ngB");
        openxml_slide_reader_release(reader);
        std::error_code ec;
        std::filesystem::remove(dense_path, ec);
        REQUIRE(total_env_used(env) == 0);
    }

    openxml_env_destroy(env);
    return 0;
}
