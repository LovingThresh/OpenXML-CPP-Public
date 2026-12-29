/// @file Seeds.hpp
/// @brief Minimal in-memory OOXML (.docx/.xlsx/.pptx) ZIP seed generators (zero external deps).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace openxml::fluent::seeds {

namespace detail {

[[nodiscard]] inline auto crc32_ieee(const uint8_t* data, std::size_t len) noexcept -> uint32_t {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

// Match the workbook's 31-codepoint limit and reject invalid UTF-8 before
// inserting the user-provided name into an XML attribute.
[[nodiscard]] inline auto valid_sheet_name(std::string_view name) noexcept -> bool {
    if (name.empty() || name.size() > 31u * 4u || name.front() == '\'' || name.back() == '\'') return false;
    if (name.find_first_of("\\/?*[]:") != std::string_view::npos) return false;
    unsigned count = 0;
    for (std::size_t i = 0; i < name.size();) {
        if (++count > 31) return false;
        const auto first = static_cast<unsigned char>(name[i++]);
        if (first < 0x20) return false;
        if (first < 0x80) continue;
        if (first < 0xc2 || first > 0xf4) return false;
        const unsigned extra = first < 0xe0 ? 1u : first < 0xf0 ? 2u : 3u;
        if (extra > name.size() - i) return false;
        uint32_t cp = first & (0x3fu >> extra);
        for (unsigned j = 0; j < extra; ++j) {
            const auto b = static_cast<unsigned char>(name[i++]);
            if ((b & 0xc0u) != 0x80u) return false;
            cp = (cp << 6) | (b & 0x3fu);
        }
        if ((extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000) ||
            (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff || cp == 0xfffe || cp == 0xffff) return false;
    }
    return true;
}

[[nodiscard]] inline auto escape_xml_attr(std::string_view value) -> std::string {
    std::string out;
    out.reserve(value.size());
    for (char ch : value) {
        switch (ch) {
        case '&': out.append("&amp;"); break;
        case '"': out.append("&quot;"); break;
        case '<': out.append("&lt;"); break;
        case '>': out.append("&gt;"); break;
        default: out.push_back(ch); break;
        }
    }
    return out;
}

struct StoredEntry {
    std::string_view name;
    std::string_view data;
};

[[nodiscard]] inline auto build_stored_zip(const StoredEntry* entries, std::size_t count) -> std::vector<uint8_t> {
    std::vector<uint8_t> out;
    // This small writer has no ZIP64 records. Check every narrowing before writing.
    if (!entries || count >= UINT16_MAX) return {};
    uint64_t est = 22;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& entry = entries[i];
        if (entry.name.empty() || entry.name.size() > UINT16_MAX || entry.data.size() >= UINT32_MAX) return {};
        est += 76u + 2u * entry.name.size() + static_cast<uint64_t>(entry.data.size());
        if (est >= UINT32_MAX) return {};
    }
    out.reserve(static_cast<std::size_t>(est));

    std::vector<uint32_t> offsets;
    offsets.reserve(count);

    auto put16 = [&out](uint16_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFFu));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    };
    auto put32 = [&out](uint32_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFFu));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
        out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
        out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
    };
    auto put_str = [&out](std::string_view s) {
        const auto* p = reinterpret_cast<const uint8_t*>(s.data());
        out.insert(out.end(), p, p + s.size());
    };

    for (std::size_t i = 0; i < count; ++i) {
        const auto& e = entries[i];
        offsets.push_back(static_cast<uint32_t>(out.size()));
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        const auto sz = static_cast<uint32_t>(e.data.size());
        put32(0x04034B50u); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(sz); put32(sz);
        put16(static_cast<uint16_t>(e.name.size())); put16(0);
        put_str(e.name);
        put_str(e.data);
    }

    const auto cd_start = static_cast<uint32_t>(out.size());
    for (std::size_t i = 0; i < count; ++i) {
        const auto& e = entries[i];
        const uint32_t crc = crc32_ieee(reinterpret_cast<const uint8_t*>(e.data.data()), e.data.size());
        const auto sz = static_cast<uint32_t>(e.data.size());
        put32(0x02014B50u); put16(20); put16(20); put16(0x0800); put16(0); put16(0); put16(33);
        put32(crc); put32(sz); put32(sz);
        put16(static_cast<uint16_t>(e.name.size())); put16(0); put16(0); put16(0); put16(0); put32(0);
        put32(offsets[i]);
        put_str(e.name);
    }

    const auto cd_size = static_cast<uint32_t>(out.size()) - cd_start;
    put32(0x06054B50u); put16(0); put16(0);
    put16(static_cast<uint16_t>(count)); put16(static_cast<uint16_t>(count));
    put32(cd_size); put32(cd_start); put16(0);
    return out;
}

} // namespace detail

/// @brief Generate a minimal valid empty WordprocessingML (.docx) package.
[[nodiscard]] inline auto minimal_docx() -> std::vector<uint8_t> {
    static constexpr std::array<detail::StoredEntry, 3> kEntries{{
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
         R"(</Relationships>)"},
        {"word/document.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
         R"(<w:body><w:sectPr/></w:body></w:document>)"},
    }};
    return detail::build_stored_zip(kEntries.data(), kEntries.size());
}

/// @brief Single-sheet SpreadsheetML seed. Invalid sheet names yield an empty buffer.
[[nodiscard]] inline auto minimal_xlsx(std::string_view sheet_name = "Sheet1") -> std::vector<uint8_t> {
    if (sheet_name.empty()) sheet_name = "Sheet1";
    if (!detail::valid_sheet_name(sheet_name)) return {};
    const std::string safe_name = detail::escape_xml_attr(sheet_name);
    std::string workbook_xml;
    workbook_xml.reserve(240 + safe_name.size());
    workbook_xml.append(
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">)"
        R"(<sheets><sheet name=")");
    workbook_xml.append(safe_name);
    workbook_xml.append(R"(" sheetId="1" r:id="rId1"/></sheets></workbook>)");

    const std::array<detail::StoredEntry, 6> entries{{
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>)"
         R"(<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>)"
         R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>)"
         R"(</Relationships>)"},
        {"xl/workbook.xml", workbook_xml},
        {"xl/_rels/workbook.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
         R"(</Relationships>)"},
        {"xl/worksheets/sheet1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" )"
         R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheetData/></worksheet>)"},
        {"xl/styles.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)"
         R"(<fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts>)"
         R"(<fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills>)"
         R"(<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>)"
         R"(<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>)"
         R"(<cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs>)"
         R"(</styleSheet>)"},
    }};
    return detail::build_stored_zip(entries.data(), entries.size());
}

/// @brief PresentationML seed with 0 slides. Invalid dimensions yield an empty buffer.
/// Call deck().add_slide("blank") to append slides.
[[nodiscard]] inline auto minimal_pptx(int64_t width_emu = 12192000, int64_t height_emu = 6858000)
    -> std::vector<uint8_t> {
    if (width_emu <= 0 || height_emu <= 0 || width_emu > INT32_MAX || height_emu > INT32_MAX) return {};
    std::string pres_xml;
    pres_xml.reserve(400);
    pres_xml.append(
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<p:presentation xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
        R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
        R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
        R"(<p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst>)"
        R"(<p:sldSz cx=")");
    pres_xml.append(std::to_string(width_emu));
    pres_xml.append(R"(" cy=")");
    pres_xml.append(std::to_string(height_emu));
    pres_xml.append(R"("/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)");

    const std::array<detail::StoredEntry, 9> entries{{
        {"[Content_Types].xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
         R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
         R"(<Default Extension="xml" ContentType="application/xml"/>)"
         R"(<Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/>)"
         R"(<Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/>)"
         R"(<Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/>)"
         R"(<Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/>)"
         R"(</Types>)"},
        {"_rels/.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/presentation.xml", pres_xml},
        {"ppt/_rels/presentation.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="slideMasters/slideMaster1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="theme/theme1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/slideMasters/slideMaster1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:sldMaster xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
         R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
         R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main">)"
         R"(<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>)"
         R"(<p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/><a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr>)"
         R"(</p:spTree></p:cSld>)"
         R"(<p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" )"
         R"(accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/>)"
         R"(<p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst>)"
         R"(</p:sldMaster>)"},
        {"ppt/slideMasters/_rels/slideMaster1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout" Target="../slideLayouts/slideLayout1.xml"/>)"
         R"(<Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" Target="../theme/theme1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/slideLayouts/slideLayout1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<p:sldLayout xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" )"
         R"(xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" )"
         R"(xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main" type="blank" preserve="1">)"
         R"(<p:cSld name="Blank"><p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr>)"
         R"(<p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/><a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr>)"
         R"(</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sldLayout>)"},
        {"ppt/slideLayouts/_rels/slideLayout1.xml.rels",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
         R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster" Target="../slideMasters/slideMaster1.xml"/>)"
         R"(</Relationships>)"},
        {"ppt/theme/theme1.xml",
         R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
         R"(<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme">)"
         R"(<a:themeElements>)"
         R"(<a:clrScheme name="Office">)"
         R"(<a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1>)"
         R"(<a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1>)"
         R"(<a:dk2><a:srgbClr val="1F497D"/></a:dk2><a:lt2><a:srgbClr val="EEECE1"/></a:lt2>)"
         R"(<a:accent1><a:srgbClr val="4F81BD"/></a:accent1><a:accent2><a:srgbClr val="C0504D"/></a:accent2>)"
         R"(<a:accent3><a:srgbClr val="9BBB59"/></a:accent3><a:accent4><a:srgbClr val="8064A2"/></a:accent4>)"
         R"(<a:accent5><a:srgbClr val="4BACC6"/></a:accent5><a:accent6><a:srgbClr val="F79646"/></a:accent6>)"
         R"(<a:hlink><a:srgbClr val="0000FF"/></a:hlink><a:folHlink><a:srgbClr val="800080"/></a:folHlink>)"
         R"(</a:clrScheme>)"
         R"(<a:fontScheme name="Office">)"
         R"(<a:majorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont>)"
         R"(<a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont>)"
         R"(</a:fontScheme>)"
         R"(<a:fmtScheme name="Office">)"
         R"(<a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst>)"
         R"(<a:lnStyleLst><a:ln w="9525"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="25400"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="38100"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst>)"
         R"(<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>)"
         R"(<a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst>)"
         R"(</a:fmtScheme></a:themeElements></a:theme>)"},
    }};
    return detail::build_stored_zip(entries.data(), entries.size());
}

} // namespace openxml::fluent::seeds
