/**
 * @file LimitsAndSchema.cpp
 * @brief Kernel-level regression tests for generated schema invariants (enum raw
 *        retention, list attributes, choice exclusivity, inherited Clone) and
 *        OPC/XML/stream read limits under -fno-exceptions -fno-rtti.
 */

#include "ox/Package.hpp"
#include "openxml/core/XmlReader.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <zlib.h>

#if OPENXML_ENABLE_SHEET
#include "openxml/spreadsheet/Enums.hpp"
#include "openxml/spreadsheet/Selection.hpp"
#include "openxml/spreadsheet/SheetData.hpp"
#include "openxml/spreadsheet/SheetFormatProperties.hpp"
#include "openxml/spreadsheet/SheetViews.hpp"
#include "openxml/spreadsheet/Worksheet.hpp"
#endif

#if OPENXML_ENABLE_WORD
#include "openxml/vml/wordprocessing/BorderType.hpp"
#include "openxml/vml/wordprocessing/Enums.hpp"
#include "openxml/vml/wordprocessing/TopBorder.hpp"
#include "openxml/wordprocessing/CustomXmlBlock.hpp"
#include "openxml/wordprocessing/Paragraph.hpp"
#include "openxml/wordprocessing/ParagraphProperties.hpp"
#include "openxml/wordprocessing/Run.hpp"
#include "openxml/wordprocessing/Text.hpp"
#endif

#if OPENXML_ENABLE_WORD || OPENXML_ENABLE_SHEET || OPENXML_ENABLE_DECK
#include "openxml/drawing/Fill.hpp"
#include "openxml/drawing/GradientFill.hpp"
#include "openxml/drawing/SolidFill.hpp"
#include "openxml/drawing/diagrams/ForEach.hpp"
#endif

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "limits_schema:%d: %s\n", __LINE__, #expr); return 1; } } while (0)

using namespace ox;

namespace {

std::string deflate_bytes(std::string_view input) {
    z_stream zs{};
    if (deflateInit2(&zs, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return {};
    }
    std::string out(deflateBound(&zs, static_cast<uLong>(input.size())) + 16, '\0');
    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    zs.avail_in = static_cast<uInt>(input.size());
    zs.next_out = reinterpret_cast<Bytef*>(out.data());
    zs.avail_out = static_cast<uInt>(out.size());
    const int rc = deflate(&zs, Z_FINISH);
    const std::size_t used = zs.total_out;
    deflateEnd(&zs);
    if (rc != Z_STREAM_END) return {};
    out.resize(used);
    return out;
}

struct ZipEntrySpec {
    std::string name;
    std::string plain;
    uint16_t method{0}; // 0 = STORE, 8 = DEFLATE
};

std::string build_zip_bytes(const std::vector<ZipEntrySpec>& entries) {
    std::string out;
    std::vector<uint32_t> offsets;
    auto put16 = [&](uint16_t v) {
        out.push_back(static_cast<char>(v & 0xFF));
        out.push_back(static_cast<char>((v >> 8) & 0xFF));
    };
    auto put32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (i * 8)) & 0xFF));
    };
    std::vector<std::string> payloads;
    payloads.reserve(entries.size());
    for (const auto& e : entries) {
        if (e.method == 8) {
            payloads.push_back(deflate_bytes(e.plain));
        } else {
            payloads.push_back(e.plain);
        }
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const auto& body = payloads[i];
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = opc::crc32_ieee(reinterpret_cast<const std::byte*>(e.plain.data()), e.plain.size());
        put32(0x04034b50u);
        put16(20);
        put16(0x0800);
        put16(e.method);
        put16(0);
        put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(body.size()));
        put32(static_cast<uint32_t>(e.plain.size()));
        put16(static_cast<uint16_t>(e.name.size()));
        put16(0);
        out.append(e.name);
        out.append(body);
    }
    const uint32_t cd_start = static_cast<uint32_t>(out.size());
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        const auto& body = payloads[i];
        const uint32_t crc = opc::crc32_ieee(reinterpret_cast<const std::byte*>(e.plain.data()), e.plain.size());
        put32(0x02014b50u);
        put16(20);
        put16(20);
        put16(0x0800);
        put16(e.method);
        put16(0);
        put16(33);
        put32(crc);
        put32(static_cast<uint32_t>(body.size()));
        put32(static_cast<uint32_t>(e.plain.size()));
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

std::string nested_xml(unsigned depth) {
    std::string xml;
    xml.reserve(depth * 7u + 16u);
    for (unsigned i = 0; i < depth; ++i) xml += "<a>";
    xml += "x";
    for (unsigned i = 0; i < depth; ++i) xml += "</a>";
    return xml;
}

bool all_budgets_zero(const EnvAllocator& memory) {
    for (unsigned i = 0; i < budget_count; ++i) {
        if (memory.used(Budget(i)) != 0) return false;
    }
    return true;
}

int test_enum_raw_retention() {
#if OPENXML_ENABLE_SHEET
    {
        namespace ss = openxml::spreadsheet;
        constexpr std::string_view xml =
            "<selection xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " pane=\"garbagePane\"/>";
        auto result = openxml::core::XmlReader::LoadFromXml(xml);
        REQUIRE(result.has_value());
        REQUIRE(result->get() != nullptr && result->get()->GetLocalName() == "selection");
        auto* sel = static_cast<ss::Selection*>(result->get());
        REQUIRE(!sel->GetPane().has_value());
        const auto out = sel->GetOuterXml();
        REQUIRE(out.find("pane=\"garbagePane\"") != std::string::npos);

        sel->SetPane(ss::PaneValues::TopLeft);
        REQUIRE(sel->GetPane().has_value() && *sel->GetPane() == ss::PaneValues::TopLeft);
        const auto updated = sel->GetOuterXml();
        REQUIRE(updated.find("garbagePane") == std::string::npos);
    }
#endif
#if OPENXML_ENABLE_WORD || OPENXML_ENABLE_SHEET || OPENXML_ENABLE_DECK
    {
        namespace diag = openxml::drawing::diagrams;
        constexpr std::string_view xml =
            "<forEach xmlns=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\""
            " axis=\"self ch GARBAGE\"/>";
        auto result = openxml::core::XmlReader::LoadFromXml(xml);
        REQUIRE(result.has_value());
        REQUIRE(result->get() != nullptr && result->get()->GetLocalName() == "forEach");
        auto* fe = static_cast<diag::ForEach*>(result->get());
        const auto axis = fe->GetAxis();
        REQUIRE(axis.size() == 2u);
        REQUIRE(axis[0].has_value() && *axis[0] == diag::AxisValues::Self);
        REQUIRE(axis[1].has_value() && *axis[1] == diag::AxisValues::Child);
        const auto out = fe->GetOuterXml();
        REQUIRE(out.find("axis=\"self ch GARBAGE\"") != std::string::npos);

        fe->SetAxis({std::make_optional(diag::AxisValues::Self),
                     std::make_optional(diag::AxisValues::Child)});
        const auto updated = fe->GetOuterXml();
        REQUIRE(updated.find("GARBAGE") == std::string::npos);
    }
#endif
    return 0;
}

int test_list_attribute_roundtrip() {
#if OPENXML_ENABLE_SHEET
    {
        namespace ss = openxml::spreadsheet;
        auto sel = std::make_unique<ss::Selection>();
        REQUIRE(!sel->HasAttribute("sqref"));
        REQUIRE(sel->GetOuterXml().find("sqref=\"\"") == std::string::npos);

        sel->SetSequenceOfReferences({std::make_optional<std::string>("A1"),
                                      std::make_optional<std::string>("B2"),
                                      std::make_optional<std::string>("C3")});
        REQUIRE(sel->HasAttribute("sqref"));
        const auto out = sel->GetOuterXml();
        REQUIRE(out.find("sqref=\"A1 B2 C3\"") != std::string::npos);
        REQUIRE(out.find("sqref=\"\"") == std::string::npos);

        constexpr std::string_view xml =
            "<selection xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
            " sqref=\"A1 B2 C3\"/>";
        auto parsed = openxml::core::XmlReader::LoadFromXml(xml);
        REQUIRE(parsed.has_value() && parsed->get() != nullptr);
        REQUIRE(parsed->get()->GetLocalName() == "selection");
        auto* psel = static_cast<ss::Selection*>(parsed->get());
        const auto refs = psel->GetSequenceOfReferences();
        REQUIRE(refs.size() == 3u);
        REQUIRE(refs[0].has_value() && *refs[0] == "A1");
        REQUIRE(refs[1].has_value() && *refs[1] == "B2");
        REQUIRE(refs[2].has_value() && *refs[2] == "C3");
    }
#endif
#if OPENXML_ENABLE_WORD || OPENXML_ENABLE_SHEET || OPENXML_ENABLE_DECK
    {
        namespace diag = openxml::drawing::diagrams;
        constexpr std::string_view int_xml =
            "<forEach xmlns=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\""
            " st=\"10 20 30\"/>";
        auto r1 = openxml::core::XmlReader::LoadFromXml(int_xml);
        REQUIRE(r1.has_value() && r1->get() != nullptr && r1->get()->GetLocalName() == "forEach");
        auto* fe1 = static_cast<diag::ForEach*>(r1->get());
        const auto starts = fe1->GetStart();
        REQUIRE(starts.size() == 3u);
        REQUIRE(starts[0].has_value() && *starts[0] == 10);
        REQUIRE(starts[1].has_value() && *starts[1] == 20);
        REQUIRE(starts[2].has_value() && *starts[2] == 30);

        constexpr std::string_view empty_xml =
            "<forEach xmlns=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\""
            " st=\"\"/>";
        auto r2 = openxml::core::XmlReader::LoadFromXml(empty_xml);
        REQUIRE(r2.has_value() && r2->get() != nullptr);
        auto* fe2 = static_cast<diag::ForEach*>(r2->get());
        REQUIRE(fe2->GetStart().empty());

        constexpr std::string_view bool_xml =
            "<forEach xmlns=\"http://schemas.openxmlformats.org/drawingml/2006/diagram\""
            " hideLastTrans=\"1 0 true\"/>";
        auto r3 = openxml::core::XmlReader::LoadFromXml(bool_xml);
        REQUIRE(r3.has_value() && r3->get() != nullptr);
        auto* fe3 = static_cast<diag::ForEach*>(r3->get());
        const auto vals = fe3->GetHideLastTrans();
        REQUIRE(vals.size() == 3u);
        REQUIRE(vals[0].has_value() && *vals[0] == true);
        REQUIRE(vals[1].has_value() && *vals[1] == false);
        REQUIRE(vals[2].has_value() && *vals[2] == true);
    }
#endif
    return 0;
}

int test_choice_exclusivity() {
#if OPENXML_ENABLE_WORD || OPENXML_ENABLE_SHEET || OPENXML_ENABLE_DECK
    namespace drw = openxml::drawing;
    auto fill = std::make_unique<drw::Fill>();
    fill->SetSolidFill(std::make_unique<drw::SolidFill>());
    REQUIRE(fill->GetSolidFill() != nullptr);

    fill->SetGradientFill(std::make_unique<drw::GradientFill>());
    REQUIRE(fill->GetSolidFill() == nullptr);
    REQUIRE(fill->GetGradientFill() != nullptr);

    auto first = std::make_unique<drw::SolidFill>();
    auto* first_ptr = first.get();
    fill->SetSolidFill(std::move(first));
    fill->SetSolidFill(std::make_unique<drw::SolidFill>());
    REQUIRE(fill->GetSolidFill() != nullptr);
    REQUIRE(fill->GetSolidFill() != first_ptr);
    int solid_count = 0;
    for (const auto& child : fill->GetChildren()) {
        if (child && child->GetLocalName() == "solidFill") ++solid_count;
    }
    REQUIRE(solid_count == 1);
#endif
    return 0;
}

int test_inherited_attributes_clone() {
#if OPENXML_ENABLE_WORD
    namespace vml = openxml::vml::wordprocessing;
    namespace wp = openxml::wordprocessing;
    {
        auto original = std::make_unique<vml::TopBorder>();
        original->SetType(vml::BorderValues::Single);
        original->SetWidth(int64_t{42});
        original->SetShadow(true);
        auto cloned = original->Clone();
        REQUIRE(cloned != nullptr && cloned->GetLocalName() == "bordertop");
        auto* typed = static_cast<vml::TopBorder*>(cloned.get());
        REQUIRE(typed->GetType().has_value() && *typed->GetType() == vml::BorderValues::Single);
        REQUIRE(typed->GetWidth().has_value() && *typed->GetWidth() == int64_t{42});
        REQUIRE(typed->GetShadow().has_value() && *typed->GetShadow());
    }
    {
        auto original = std::make_unique<vml::TopBorder>();
        auto cloned = original->Clone();
        REQUIRE(cloned != nullptr);
        auto* typed = static_cast<vml::TopBorder*>(cloned.get());
        REQUIRE(!typed->GetType().has_value());
        REQUIRE(!typed->GetWidth().has_value());
        REQUIRE(!typed->GetShadow().has_value());
    }
    {
        auto original = std::make_unique<vml::TopBorder>();
        original->SetWidth(int64_t{10});
        auto cloned = original->Clone();
        REQUIRE(cloned != nullptr);
        auto* typed = static_cast<vml::TopBorder*>(cloned.get());
        typed->SetWidth(int64_t{99});
        REQUIRE(original->GetWidth().has_value() && *original->GetWidth() == int64_t{10});
        REQUIRE(typed->GetWidth().has_value() && *typed->GetWidth() == int64_t{99});
    }
    {
        auto original = std::make_unique<wp::CustomXmlBlock>();
        original->SetUri("http://example.com/ns");
        original->SetElement("invoice");
        auto cloned = original->Clone();
        REQUIRE(cloned != nullptr && cloned->GetLocalName() == "customXml");
        auto* typed = static_cast<wp::CustomXmlBlock*>(cloned.get());
        REQUIRE(typed->GetUri().has_value() && *typed->GetUri() == "http://example.com/ns");
        REQUIRE(typed->GetElement().has_value() && *typed->GetElement() == "invoice");
    }
#endif
    return 0;
}

int test_xml_read_limits() {
    Limits mem_limits;
    mem_limits.fill(16u << 20);
    EnvAllocator memory(mem_limits);

    // 1. Exact depth boundary inclusive at max_depth=8, rejected at 9.
    {
        opc::Limits lim{};
        lim.max_depth = 8;
        const std::string ok_xml = nested_xml(8);
        const std::string bad_xml = nested_xml(9);
        {
            opc::XmlPull pull;
            REQUIRE(pull.open(memory, ok_xml, lim));
            while (true) {
                auto ev = pull.next();
                REQUIRE(ev.has_value());
                if (ev->kind == opc::Event::Kind::Finished) break;
            }
        }
        {
            opc::XmlPull pull;
            auto opened = pull.open(memory, bad_xml, lim);
            bool rejected = !opened;
            if (opened) {
                while (true) {
                    auto ev = pull.next();
                    if (!ev) {
                        rejected = (ev.error() == InternalError::SecurityLimit ||
                                    ev.error() == InternalError::InvalidXml);
                        break;
                    }
                    if (ev->kind == opc::Event::Kind::Finished) break;
                }
            }
            REQUIRE(rejected);
        }
        REQUIRE(all_budgets_zero(memory));
    }

    // 2. Text, comments, and processing instructions accepted within depth/byte budgets.
    {
        constexpr std::string_view misc_xml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><!-- header --><root><?pi data?>hello<!-- mid -->world</root>";
        opc::Limits lim{};
        lim.max_depth = 4;
        lim.max_part_bytes = misc_xml.size();
        REQUIRE(opc::validate_xml(memory, misc_xml, lim));
        {
            opc::XmlPull pull;
            REQUIRE(pull.open(memory, misc_xml, lim));
            while (true) {
                auto ev = pull.next();
                REQUIRE(ev.has_value());
                if (ev->kind == opc::Event::Kind::Finished) break;
            }
        }
        // Exact byte budget minus 1 must reject.
        lim.max_part_bytes = misc_xml.size() - 1;
        auto too_small = opc::validate_xml(memory, misc_xml, lim);
        REQUIRE(!too_small);
        REQUIRE(all_budgets_zero(memory));
    }

    // 3. Default depth limit (256) rejects >256 nested XML, accepts 256.
    {
        const std::string ok256 = nested_xml(256);
        const std::string bad257 = nested_xml(257);
        REQUIRE(opc::validate_xml(memory, ok256));
        auto deep = opc::validate_xml(memory, bad257);
        REQUIRE(!deep);
        REQUIRE(all_budgets_zero(memory));
    }

    // 4. UTF-16, malformed XML, and multiple root elements rejected with typed errors.
    {
        const std::string utf16_deep = [] {
            std::string s;
            s.push_back(static_cast<char>(0xFF));
            s.push_back(static_cast<char>(0xFE));
            for (int i = 0; i < 300; ++i) { s += "<\0a\0>\0"; }
            return s;
        }();
        auto r_u16 = opc::validate_xml(memory, std::string_view(utf16_deep.data(), utf16_deep.size()));
        REQUIRE(!r_u16);
        REQUIRE(!opc::validate_xml(memory, "<a/><b></b>"));
        REQUIRE(!opc::validate_xml(memory, "<a><b></a>"));
        REQUIRE(all_budgets_zero(memory));
    }

    // 5. StreamXmlReader enforces exact depth boundary.
    {
        opc::StreamXmlCallbacks cb{};
        {
            opc::StreamXmlReader sr;
            REQUIRE(sr.open(memory, cb, 1u << 20, 6));
            const std::string ok6 = nested_xml(6);
            auto r_ok = sr.parse_chunk(ok6, true);
            REQUIRE(r_ok.has_value() && !*r_ok); // finish_status returns false on EOF completion, true only if suspended.
            sr.close();

            REQUIRE(sr.open(memory, cb, 1u << 20, 6));
            const std::string bad7 = nested_xml(7);
            auto r_bad = sr.parse_chunk(bad7, true);
            REQUIRE(!r_bad && r_bad.error() == InternalError::SecurityLimit);
            sr.close();
        }
        REQUIRE(all_budgets_zero(memory));
    }

    // 6. StreamXmlReader::parse_entry handles multi-chunk DEFLATE XML, suspend/resume, and sticky errors.
    {
        const auto tmp_dir = std::filesystem::temp_directory_path() / "ox_stream_parse_entry_test";
        std::filesystem::create_directories(tmp_dir);
        const auto zip_path = tmp_dir / "deflated.zip";
        const auto zip_path_str = zip_path.string();

        // Build >128 KiB XML with entities and multi-byte UTF-8 straddling 64 KiB boundaries.
        const std::string prefix = "<root>";
        std::string xml = prefix;
        const std::vector<std::pair<std::string, std::string>> items = {
            {"payload_0", "alpha"},
            {"split_ent_1", "&amp;&#x4E2D;&#x1f600;"},
            {"split_utf8_2", "\xc3\xa9\xe4\xb8\xad\xf0\x9f\x98\x80"},
        };
        const std::vector<std::string> expected_texts = {
            "alpha",
            "&\xe4\xb8\xad\xf0\x9f\x98\x80",
            "\xc3\xa9\xe4\xb8\xad\xf0\x9f\x98\x80",
        };
        std::string pad_chunk(65500, 'a');
        xml += "<item>" + items[0].second + "</item>";
        xml += "<pad>" + pad_chunk + "</pad>";
        xml += "<item>" + items[1].second + "</item>";
        xml += "<pad>" + pad_chunk + "</pad>";
        xml += "<item>" + items[2].second + "</item>";
        xml += "</root>";
        REQUIRE(xml.size() > 128u * 1024u);

        {
            opc::StreamZipWriter zw;
            REQUIRE(zw.open(memory, zip_path_str, 6, 64u << 20, 64u << 20));
            REQUIRE(zw.begin_entry("part.xml"));
            REQUIRE(zw.write(xml));
            REQUIRE(zw.end_entry());
            REQUIRE(zw.finish());
        }

        struct Ctx {
            opc::StreamXmlReader* reader{};
            bool in_item{};
            std::string cur;
            std::vector<std::string> items;
        } ctx{};
        opc::StreamXmlCallbacks cb{};
        cb.ctx = &ctx;
        cb.on_start = [](void* raw, std::string_view, std::string_view local, unsigned, const char* const*) noexcept {
            auto& c = *static_cast<Ctx*>(raw);
            if (local == "item") {
                c.in_item = true;
                c.cur.clear();
            }
        };
        cb.on_text = [](void* raw, std::string_view utf8, unsigned) noexcept {
            auto& c = *static_cast<Ctx*>(raw);
            if (c.in_item) c.cur.append(utf8.data(), utf8.size());
        };
        cb.on_end = [](void* raw, std::string_view, std::string_view local, unsigned) noexcept {
            auto& c = *static_cast<Ctx*>(raw);
            if (local == "item" && c.in_item) {
                c.in_item = false;
                c.items.push_back(std::move(c.cur));
                c.cur.clear();
                c.reader->suspend();
            }
        };

        // Repeated suspend()/parse_entry() resume to EOF.
        {
            opc::StreamZipReader zr;
            opc::StreamXmlReader sr;
            ctx = {};
            ctx.reader = &sr;
            REQUIRE(zr.open(memory, zip_path_str, 64u << 20));
            REQUIRE(zr.open_entry("part.xml", 64u << 20));
            REQUIRE(sr.open(memory, cb, 4u << 20, 16));
            unsigned pauses = 0;
            for (;;) {
                auto paused = sr.parse_entry(zr);
                REQUIRE(paused.has_value());
                if (!*paused) break;
                ++pauses;
            }
            REQUIRE(pauses == expected_texts.size());
            REQUIRE(ctx.items == expected_texts);
            sr.close();
            zr.close_entry();
            zr.close();
        }

        // Sticky error on cancel.requested().
        {
            opc::StreamZipReader zr;
            opc::StreamXmlReader sr;
            ctx = {};
            ctx.reader = &sr;
            REQUIRE(zr.open(memory, zip_path_str, 64u << 20));
            REQUIRE(zr.open_entry("part.xml", 64u << 20));
            REQUIRE(sr.open(memory, cb, 4u << 20, 16));
            std::atomic_bool stop{true};
            auto r1 = sr.parse_entry(zr, {&stop});
            REQUIRE(!r1 && r1.error() == InternalError::Cancelled);
            auto r2 = sr.parse_entry(zr);
            REQUIRE(!r2 && r2.error() == InternalError::Cancelled);
            sr.close();
            zr.close_entry();
            zr.close();
        }

        // Sticky error when zip.read_chunk fails (corrupt CRC in deflated member).
        {
            const auto bad_zip_path = tmp_dir / "bad_crc.zip";
            const auto bad_zip_str = bad_zip_path.string();
            auto bad_zip = build_zip_bytes({{"part.xml", xml, 8}});
            // Flip CRC-32 inside local file header (offset 14) and central directory (after data).
            // Easier: corrupt the first byte of the uncompressed checksum stored in CDH via flipping CDH CRC.
            const std::uint32_t eocd_sig = 0x06054b50u;
            std::size_t eocd = bad_zip.size() - 22u;
            while (eocd > 0) {
                std::uint32_t sig{};
                std::memcpy(&sig, bad_zip.data() + eocd, 4);
                if (sig == eocd_sig) break;
                --eocd;
            }
            std::uint32_t cd_off{};
            std::memcpy(&cd_off, bad_zip.data() + eocd + 16, 4);
            bad_zip[cd_off + 16] ^= 0xFF;
            {
                std::FILE* fp = nullptr;
#ifdef _WIN32
                fp = _wfopen(bad_zip_path.wstring().c_str(), L"wb");
#else
                fp = std::fopen(bad_zip_str.c_str(), "wb");
#endif
                REQUIRE(fp != nullptr);
                REQUIRE(std::fwrite(bad_zip.data(), 1, bad_zip.size(), fp) == bad_zip.size());
                REQUIRE(std::fclose(fp) == 0);
            }
            opc::StreamZipReader zr;
            opc::StreamXmlReader sr;
            ctx = {};
            ctx.reader = &sr;
            REQUIRE(zr.open(memory, bad_zip_str, 64u << 20));
            REQUIRE(zr.open_entry("part.xml", 64u << 20));
            REQUIRE(sr.open(memory, cb, 4u << 20, 16));
            Expected<bool> r1 = true;
            for (;;) {
                r1 = sr.parse_entry(zr);
                if (!r1 || !*r1) break;
            }
            REQUIRE(!r1 && r1.error() == InternalError::MalformedArchive);
            auto r2 = sr.parse_entry(zr);
            REQUIRE(!r2 && r2.error() == InternalError::MalformedArchive);
            sr.close();
            zr.close_entry();
            zr.close();
        }

        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);
        REQUIRE(all_budgets_zero(memory));
    }
    return 0;
}

// A full report includes untouched history. A failed read, baseline capture
// or parallel worker startup must leave the same original bytes available.
int test_zip_validation() {
    Limits limits;
    limits.fill(32u << 20);
    EnvAllocator memory(limits);
    {
        BlobStore store(memory);
        const std::string manifest =
            R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="application/xml"/><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/></Types>)";
        const std::string root =
            R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"/>)";
        std::string xml = R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>)";
        for (int i = 1; i <= 13000; ++i) xml += "<row r=\"" + std::to_string(i) + "\"/>";
        xml += "</sheetData><sheetData/></worksheet>";
        auto zip = build_zip_bytes({{"[Content_Types].xml", manifest}, {"_rels/.rels", root},
                                    {"a.xml", xml, 8}, {"b.xml", xml, 8}, {"c.xml", xml, 8}});
        opc::Parts parts(store), strict(store);
        auto input = std::as_bytes(std::span(zip));
        const auto budget = Budget::decompress;
        const auto hold = memory.limit(budget) - (128u << 10);
        REQUIRE(memory.charge(budget, hold));
        REQUIRE(parts.open_zip_package(input, {}, opc::ZipCheck::Lazy));
        auto full = strict.open_zip_package(input, {}, opc::ZipCheck::Strict);
        REQUIRE(!full && full.error() == InternalError::BudgetExceeded && !strict.items.size());
        auto fail = parts.items[2].materialize(store);
        REQUIRE(!fail && fail.error() == InternalError::BudgetExceeded);
        auto body = store.copy("<x/>");
        REQUIRE(body);
        auto edit = parts.replace(2, opc::RawBytes{*body});
        REQUIRE(!edit && edit.error() == InternalError::BudgetExceeded && !parts.items[2].generation);
        memory.refund(budget, hold);
        REQUIRE(!memory.used(budget));
        REQUIRE(strict.open_zip_package(input, {}, opc::ZipCheck::Strict));
        auto first = parts.items[2].materialize(store);
        REQUIRE(first && first->text() == xml && !memory.used(budget));
        auto count = memory.allocations();
        auto next = parts.items[2].materialize(store);
        REQUIRE(next && next->bytes().data() == first->bytes().data() && memory.allocations() == count);
        std::atomic_bool stop{true};
        auto cancelled = parts.items[2].materialize(store, {&stop});
        REQUIRE(!cancelled && cancelled.error() == InternalError::Cancelled);

        auto worse = xml;
        worse.insert(worse.find("</worksheet>"), "<sheetData/>");
        auto replacement = store.copy(worse);
        REQUIRE(replacement);
        for (auto* table : {&parts, &strict}) {
            ValidationReport history{};
            REQUIRE(table->validate(history));
            REQUIRE(history.historical == 3 && history.current == 3 && !history.introduced);
            for (unsigned i = 2; i <= 4; ++i)
                REQUIRE(table->replace(i, opc::RawBytes{*replacement}));
        }
        Blob reference;
        ValidationIssue expected[6]{};
        for (int spawn : {0, 1, -1}) {
            opc::set_parallel_spawn_fail_after_for_test(spawn);
            ValidationIssue issues[6]{};
            ValidationReport report{};
            report.emit = [](void* p, unsigned i, ValidationIssue issue) noexcept {
                static_cast<ValidationIssue*>(p)[i] = issue;
            };
            report.capacity = 6;
            report.context = issues;
            auto& table = spawn == 0 ? strict : parts;
            REQUIRE(table.validate(report));
            REQUIRE(report.historical == 3 && report.current == 6 && report.introduced == 3 && report.reported == 6);
            for (unsigned j = 0; j < 6; ++j) {
                REQUIRE(issues[j].part == 2 + j / 2 && issues[j].code == 4);
                REQUIRE(issues[j].occurrence == 1 + j % 2 && issues[j].introduced == (j % 2 != 0));
                if (spawn == 0) expected[j] = issues[j];
                REQUIRE(issues[j].path == expected[j].path);
            }
            report.capacity = 1;
            REQUIRE(table.validate(report) && report.reported == 1 && report.introduced == 3);
            auto saved = table.save_zip();
            REQUIRE(saved && opc::validate_package(memory, saved->bytes()));
            if (!reference) reference = *saved;
            REQUIRE(saved->text() == reference.text());
            REQUIRE(!memory.used(budget) && !memory.used(Budget::staging));
        }
        auto offset = zip.find("a.xml");
        auto central = zip.rfind("a.xml");
        REQUIRE(offset >= 30 && offset < central && central != std::string::npos);
        // Intact DEFLATE stream, matching but incorrect local/central CRCs.
        zip[offset - 30 + 14] ^= 1;
        zip[central - 46 + 16] ^= 1;
        auto verified = opc::validate_package(memory, input);
        REQUIRE(!verified && verified.error() == InternalError::MalformedArchive);
        auto damaged = strict.open_zip_package(input, {}, opc::ZipCheck::Strict);
        REQUIRE(!damaged && damaged.error() == InternalError::MalformedArchive);
        REQUIRE(strict.items[2].materialize(store)->text() == worse);
        opc::Parts lazy(store);
        REQUIRE(lazy.open_zip_package(input, {}, opc::ZipCheck::Lazy));
        auto read = lazy.items[2].materialize(store);
        REQUIRE(!read && read.error() == InternalError::MalformedArchive);
        ValidationReport report{};
        auto bad = lazy.validate(report);
        REQUIRE(!bad && bad.error() == InternalError::MalformedArchive);
    }
    REQUIRE(all_budgets_zero(memory));
    return 0;
}

// Cross several byte-aligned DEFLATE block boundaries, including a short
// tail. Check the output with both the archive verifier and an actual read.
int test_split_deflate() {
    Limits limits;
    limits.fill(32u << 20);
    EnvAllocator memory(limits);
    {
        BlobStore store(memory);
        opc::Parts parts(store);
        std::string text = "<x>";
        for (unsigned i = 0; text.size() <= (4u << 20); ++i) text += std::to_string(i) + " ";
        text += "</x>";
        auto data = store.copy(text, Budget::private_chunks);
        auto type = store.copy("application/xml");
        REQUIRE(data && type && parts.add("large.xml", *type, opc::RawBytes{*data}));
        Blob reference;
        for (int spawn : {0, 1, -1}) {
            opc::set_parallel_spawn_fail_after_for_test(spawn);
            auto zip = parts.save_zip();
            REQUIRE(zip && zip->bytes()[8] == std::byte{8});
            REQUIRE(opc::validate_package(memory, zip->bytes()));
            if (!reference) reference = *zip;
            REQUIRE(zip->text() == reference.text());
            REQUIRE(!memory.used(Budget::staging) && !memory.used(Budget::decompress));
        }
        opc::Parts reopened(store);
        REQUIRE(reopened.open_zip(reference.bytes()));
        auto result = reopened.items[0].materialize(store);
        REQUIRE(result && result->text() == text);
        {
            opc::ZipPlan plan(memory);
            REQUIRE(parts.plan_zip(plan));
            REQUIRE(plan.size() == reference.bytes().size());
            REQUIRE(plan.digest({}) == opc::digest(reference.bytes()));
        }
        // Even if multiple blocks compress very well, the complete entry
        // must reopen under exactly the same expansion-ratio limit.
        auto tiny = store.copy("<x>" + std::string(4u << 20, 'a') + "</x>", Budget::private_chunks);
        REQUIRE(tiny && parts.replace(0, opc::RawBytes{*tiny}));
        auto stored = parts.save_zip();
        REQUIRE(stored && stored->bytes()[8] == std::byte{0});
        REQUIRE(opc::validate_package(memory, stored->bytes()));
        const auto account = Budget::staging;
        const auto hold = memory.limit(account) - (128u << 10);
        REQUIRE(memory.charge(account, hold));
        auto failed = parts.save_zip();
        REQUIRE(!failed && failed.error() == InternalError::BudgetExceeded && memory.used(account) == hold);
        memory.refund(account, hold);
        REQUIRE(parts.items[0].materialize(store)->text() == tiny->text());
    }
    REQUIRE(all_budgets_zero(memory));
    return 0;
}

int test_package_read_limits() {
    REQUIRE(test_zip_validation() == 0);
    REQUIRE(test_split_deflate() == 0);
    Limits mem_limits;
    mem_limits.fill(32u << 20);
    EnvAllocator memory(mem_limits);

    const std::string types_xml =
        R"(<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="application/xml"/></Types>)";
    const std::string part_a = "<a/>";
    const std::string part_b = "<bb/>";
    const std::string zip_ok = build_zip_bytes({
        {"[Content_Types].xml", types_xml, 0},
        {"a.xml", part_a, 0},
        {"b.xml", part_b, 0},
    });
    const auto zip_ok_bytes = std::as_bytes(std::span(zip_ok));
    const std::size_t total_plain = types_xml.size() + part_a.size() + part_b.size();

    // 1. Exact boundaries succeed; +1 over each budget rejects with SecurityLimit.
    {
        opc::Limits exact{};
        exact.max_parts = 3;
        exact.max_part_bytes = types_xml.size();
        exact.max_total_bytes = total_plain;
        exact.max_ratio = 100;
        REQUIRE(opc::validate_package(memory, zip_ok_bytes, exact));
        REQUIRE(opc::validate_package(memory, zip_ok_bytes, exact));

        opc::Limits too_few_parts = exact;
        too_few_parts.max_parts = 2;
        auto r_parts = opc::validate_package(memory, zip_ok_bytes, too_few_parts);
        REQUIRE(!r_parts && r_parts.error() == InternalError::SecurityLimit);

        opc::Limits too_small_part = exact;
        too_small_part.max_part_bytes = types_xml.size() - 1;
        auto r_part = opc::validate_package(memory, zip_ok_bytes, too_small_part);
        REQUIRE(!r_part && r_part.error() == InternalError::SecurityLimit);

        opc::Limits too_small_total = exact;
        too_small_total.max_total_bytes = total_plain - 1;
        auto r_total = opc::validate_package(memory, zip_ok_bytes, too_small_total);
        REQUIRE(!r_total && r_total.error() == InternalError::SecurityLimit);
        REQUIRE(all_budgets_zero(memory));
    }

    // 2. Compressed zip-bomb payload exceeding max_ratio rejected before full expansion.
    {
        const std::string bomb_plain(256u * 1024u, 'A');
        const std::string bomb_zip = build_zip_bytes({
            {"[Content_Types].xml", types_xml, 0},
            {"bomb.xml", bomb_plain, 8},
        });
        const auto bomb_bytes = std::as_bytes(std::span(bomb_zip));
        opc::Limits tight{};
        tight.max_ratio = 20;
        tight.max_part_bytes = 1u << 20;
        tight.max_total_bytes = 2u << 20;
        auto r_ratio = opc::validate_package(memory, bomb_bytes, tight);
        REQUIRE(!r_ratio && r_ratio.error() == InternalError::SecurityLimit);

        // Compressed payload whose expanded size exceeds max_part_bytes.
        opc::Limits part_cap{};
        part_cap.max_ratio = 5000;
        part_cap.max_part_bytes = bomb_plain.size() - 1;
        part_cap.max_total_bytes = 2u << 20;
        auto r_exp = opc::validate_package(memory, bomb_bytes, part_cap);
        REQUIRE(!r_exp && r_exp.error() == InternalError::SecurityLimit);

        // Raising limits allows clean reload immediately on the same allocator.
        const std::string bomb_valid_xml = "<b data=\"" + std::string(64u * 1024u, 'A') + "\"/>";
        const std::string bomb_valid_zip = build_zip_bytes({
            {"[Content_Types].xml", types_xml, 0},
            {"bomb.xml", bomb_valid_xml, 8},
        });
        opc::Limits raised{};
        raised.max_ratio = 5000;
        raised.max_part_bytes = bomb_valid_xml.size();
        raised.max_total_bytes = bomb_valid_xml.size() + types_xml.size();
        REQUIRE(opc::validate_package(memory, std::as_bytes(std::span(bomb_valid_zip)), raised));
        REQUIRE(all_budgets_zero(memory));
    }

    // 3. StreamZipReader bounded read_small_entry / open_entry exact vs -1 byte.
#if !defined(__wasm__)
    {
        namespace fs = std::filesystem;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto tmp = (fs::temp_directory_path() / ("ox_limits_" + std::to_string(stamp) + ".zip")).string();
        const std::string payload(4096, 'Z');
        const std::string zdata = build_zip_bytes({
            {"[Content_Types].xml", types_xml, 0},
            {"data.xml", payload, 8},
        });
        {
            std::error_code ec;
            fs::remove(tmp, ec);
            auto h = opc::digest(std::as_bytes(std::span(zdata)));
            REQUIRE(opc::write_file(tmp, true, std::as_bytes(std::span(zdata)), h) == FileOutcome::Published);
        }
        {
            opc::StreamZipReader zr;
            REQUIRE(zr.open(memory, tmp, zdata.size()));
            String out(memory, Budget::staging);
            auto r_fail = zr.read_small_entry("data.xml", payload.size() - 1, out);
            REQUIRE(!r_fail && r_fail.error() == InternalError::SecurityLimit);
            REQUIRE(zr.read_small_entry("data.xml", payload.size(), out));
            REQUIRE(out.size() == payload.size());
            out.clear();
            auto r_open_fail = zr.open_entry("data.xml", payload.size() - 1);
            REQUIRE(!r_open_fail && r_open_fail.error() == InternalError::SecurityLimit);
            REQUIRE(zr.open_entry("data.xml", payload.size()));
            char buf[1024];
            std::size_t total = 0;
            while (true) {
                std::size_t n = 0;
                auto more = zr.read_chunk(buf, sizeof(buf), n);
                REQUIRE(more.has_value());
                total += n;
                if (!*more) break;
            }
            REQUIRE(total == payload.size());
            zr.close_entry();
            zr.close();
        }
        std::error_code ec;
        fs::remove(tmp, ec);
        REQUIRE(all_budgets_zero(memory));
    }
#endif
    return 0;
}

int test_worksheet_child_order() {
#if OPENXML_ENABLE_SHEET
    namespace ss = openxml::spreadsheet;
    {
        auto ws = std::make_unique<ss::Worksheet>();
        ws->AppendChild(std::make_unique<ss::SheetData>());
        auto views = std::make_unique<ss::SheetViews>();
        auto* views_ptr = views.get();
        ws->SetSheetViews(std::move(views));
        const auto xml = ws->GetOuterXml();
        const auto vp = xml.find("sheetViews");
        const auto dp = xml.find("sheetData");
        REQUIRE(vp != std::string::npos && dp != std::string::npos && vp < dp);
        REQUIRE(ws->GetSheetViews() == views_ptr);
    }
    {
        auto ws = std::make_unique<ss::Worksheet>();
        ws->AppendChild(std::make_unique<ss::SheetData>());
        ws->SetSheetViews(std::make_unique<ss::SheetViews>());
        ws->SetSheetViews(std::make_unique<ss::SheetViews>());
        const auto xml = ws->GetOuterXml();
        REQUIRE(ws->GetSheetViews() != nullptr);
        REQUIRE(xml.find("sheetViews") < xml.find("sheetData"));
    }
    {
        auto ws = std::make_unique<ss::Worksheet>();
        ws->SetSheetViews(std::make_unique<ss::SheetViews>());
        REQUIRE(ws->GetSheetViews() != nullptr);
        ws->SetSheetViews(nullptr);
        REQUIRE(ws->GetSheetViews() == nullptr);
        REQUIRE(ws->GetOuterXml().find("sheetViews") == std::string::npos);
    }
    {
        auto ws = std::make_unique<ss::Worksheet>();
        ws->AppendChild(std::make_unique<ss::SheetData>());
        ws->SetSheetFormatProperties(std::make_unique<ss::SheetFormatProperties>());
        ws->SetSheetViews(std::make_unique<ss::SheetViews>());
        const auto xml = ws->GetOuterXml();
        const auto vp = xml.find("sheetViews");
        const auto fp = xml.find("sheetFormatPr");
        const auto dp = xml.find("sheetData");
        REQUIRE(vp != std::string::npos && fp != std::string::npos && dp != std::string::npos);
        REQUIRE(vp < fp && fp < dp);
    }
#endif
    return 0;
}

int test_paragraph_child_order() {
#if OPENXML_ENABLE_WORD
    namespace wp = openxml::wordprocessing;
    auto p = std::make_unique<wp::Paragraph>();
    auto run = std::make_unique<wp::Run>();
    run->AppendChild(std::make_unique<wp::Text>("hello"));
    p->AppendChild(std::move(run));
    p->SetParagraphProperties(std::make_unique<wp::ParagraphProperties>());
    const auto xml = p->GetOuterXml();
    const auto ppr = xml.find("pPr");
    const auto txt = xml.find(">hello<");
    REQUIRE(ppr != std::string::npos && txt != std::string::npos && ppr < txt);

    auto t = std::make_unique<wp::Text>("sample");
    REQUIRE(t->GetText() == "sample");
#endif
    return 0;
}

} // namespace

int test_limits_and_schema() {
    REQUIRE(opc::initialize_schemas());
    if (test_enum_raw_retention() != 0) return 1;
    if (test_list_attribute_roundtrip() != 0) return 1;
    if (test_choice_exclusivity() != 0) return 1;
    if (test_inherited_attributes_clone() != 0) return 1;
    if (test_worksheet_child_order() != 0) return 1;
    if (test_paragraph_child_order() != 0) return 1;
    if (test_xml_read_limits() != 0) return 1;
    if (test_package_read_limits() != 0) return 1;
    std::printf("limits_and_schema: all checks passed\n");
    return 0;
}
