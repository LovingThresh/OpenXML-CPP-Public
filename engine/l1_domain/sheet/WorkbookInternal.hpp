#pragma once

/**
 * @file WorkbookInternal.hpp
 * @brief Workbook sheet directory, relationship edits and defined name remapping.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace ox::sheet::workbook {

using Event = opc::Event;
using Kind = Event::Kind;

inline constexpr Text kRelsNs = "http://schemas.openxmlformats.org/package/2006/relationships";

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

inline bool spreadsheet_ns(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

inline bool valid_sheet_name(Text name) noexcept {
    if (name.empty()) return false;
    if (name.front() == '\'' || name.back() == '\'') return false;
    std::size_t codepoints = 0;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if ((c & 0xC0u) != 0x80u) ++codepoints;
        if (c == '\\' || c == '/' || c == '?' || c == '*' || c == '[' || c == ']' || c == ':') return false;
        if (c < 0x20u) return false;
    }
    return codepoints > 0 && codepoints <= 31;
}

inline void write_xml_escaped(Writer& out, Text s) noexcept {
    out.escape_attr(s);
}

inline Text xml_tag_prefix(Text tag) noexcept {
    if (tag.size() < 2 || tag[0] != '<') return {};
    std::size_t i = 1;
    while (i < tag.size() && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '\r' &&
           tag[i] != '\n' && tag[i] != '>' && tag[i] != '/') {
        if (tag[i] == ':') return tag.substr(1, i);
        ++i;
    }
    return {};
}

struct SheetEntry {
    Text name;
    Text rid;
    Text state;
    Text raw;
    uint32_t sheet_id{};
};

struct WorkbookModel {
    Blob wb_blob;
    SlabArena strings;
    Text xml;
    Text prefix;
    std::size_t sheets_open_end{Text::npos};
    std::size_t sheets_close_start{Text::npos};
    std::size_t sheets_tag_start{Text::npos};
    std::size_t sheets_tag_end{Text::npos};
    bool sheets_self_closing{};
    Vec<SheetEntry> entries;
    uint32_t max_sheet_id{};

    explicit WorkbookModel(Environment& env) noexcept
        : strings(env.memory, Budget::staging), entries(env.memory, Budget::staging) {}

    auto load(const Document& doc, Cancel cancel) noexcept -> Expected<void> {
        auto b = doc.part("xl/workbook.xml", cancel);
        if (!b) return std::unexpected(b.error());
        wb_blob = std::move(*b);
        xml = wb_blob.text();

        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, xml, {.cancel = cancel}); !r) return r;
        bool in_sheets = false;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
                if (e->depth == 1 && e->local() == "workbook") {
                    prefix = xml_tag_prefix(e->bytes);
                } else if (e->depth == 2 && e->local() == "sheets") {
                    sheets_tag_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                    sheets_open_end = sheets_tag_start + e->bytes.size();
                    sheets_self_closing = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                    in_sheets = true;
                } else if (in_sheets && e->depth == 3 && e->local() == "sheet") {
                    SheetEntry entry{};
                    auto n_copy = keep(strings, e->attr("name"));
                    auto s_copy = keep(strings, e->attr("state"));
                    Text rid_raw = e->attr("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id");
                    if (rid_raw.empty()) {
                        rid_raw = e->attr("http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id");
                    }
                    auto r_copy = keep(strings, rid_raw);
                    if (!n_copy || !s_copy || !r_copy) return budget;
                    entry.name = *n_copy;
                    entry.state = *s_copy;
                    entry.rid = *r_copy;
                    unsigned sid = 0;
                    if (number(e->attr("sheetId"), sid)) {
                        entry.sheet_id = sid;
                        if (sid > max_sheet_id) max_sheet_id = sid;
                    }
                    entry.raw = e->bytes;
                    if (auto r = entries.push(entry); !r) return r;
                }
            } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheets") {
                sheets_close_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                sheets_tag_end = sheets_close_start + e->bytes.size();
                in_sheets = false;
            }
        }
        if (sheets_tag_start == Text::npos) return malformed;
        if (sheets_self_closing) {
            sheets_close_start = sheets_open_end;
            sheets_tag_end = sheets_open_end;
        }
        return {};
    }

    auto find_index(Text locator) const noexcept -> std::size_t {
        if (locator.empty()) return entries.size() ? 0 : Text::npos;
        unsigned idx = 0;
        if (locator.starts_with("sheet:") && number(locator.substr(6), idx)) {
            return idx < entries.size() ? idx : Text::npos;
        }
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].name == locator) return i;
        }
        return Text::npos;
    }

    bool name_exists(Text name, std::size_t skip_index = Text::npos) const noexcept {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (i == skip_index) continue;
            if (eq_ascii(entries[i].name, name)) return true;
        }
        return false;
    }
};

auto set_or_replace_attr(Environment& env, Text tag, Text attr_name, Text new_value,
                         bool remove_attr, String& out) noexcept -> Expected<void>;
auto allocate_next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept -> Text;
auto allocate_next_sheet_uri(const PackageRoot& parts, char* uri_buf, std::size_t uri_cap,
                             char* target_buf, std::size_t target_cap,
                             Text& out_target) noexcept -> Text;
auto resolve_rel_target_uri(const Document& doc, Text rid, String& out_uri, Cancel cancel) noexcept -> Expected<bool>;
auto add_part_with_rel_and_ct(Document& doc, PackageRoot* parts, Text ws_uri, Text ws_target,
                              Text ws_xml, Text rid, Cancel cancel) noexcept -> Expected<void>;
auto update_active_tab_in_wb(Environment& env, Text wb_xml, Text prefix, uint32_t new_active,
                             bool create_if_missing, String& out) noexcept -> Expected<void>;
bool read_active_tab(Environment& env, Text wb_xml, uint32_t& out_active) noexcept;

template <typename Fn>
auto remap_defined_names_local_sheet_id(Environment& env, Text wb_xml, Fn&& remap_fn, Cancel cancel,
                                        String& out) noexcept -> Expected<void> {
    out.clear();
    if (!wb_xml.contains("definedName")) {
        if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
        return {};
    }
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {.cancel = cancel}); !r) return r;

    std::size_t block_start = Text::npos, block_open_end = Text::npos, block_close_start = Text::npos, block_end = Text::npos;
    bool in_dns = false, in_dn = false;
    bool changed = false;
    struct DnItem { Text raw_open; Text rest; int64_t new_id; bool has_id; bool drop; };
    Vec<DnItem> items(env.memory, Budget::staging);
    DnItem cur{};
    std::size_t dn_open_end = 0;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "definedNames") {
                block_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                block_open_end = block_start + e->bytes.size();
                const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (sc) {
                    if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
                    return {};
                }
                in_dns = true;
            } else if (in_dns && e->depth == 3 && e->local() == "definedName") {
                const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                cur = DnItem{};
                cur.raw_open = e->bytes;
                const Text ls = e->attr("localSheetId");
                unsigned old_id = 0;
                if (!ls.empty() && number(ls, old_id)) {
                    cur.has_id = true;
                    const int64_t mapped = remap_fn(static_cast<int64_t>(old_id));
                    if (mapped < 0) {
                        cur.drop = true;
                        changed = true;
                    } else {
                        cur.new_id = mapped;
                        if (mapped != static_cast<int64_t>(old_id)) changed = true;
                    }
                }
                if (sc) {
                    if (!items.push(cur)) return budget;
                } else {
                    dn_open_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
                    in_dn = true;
                }
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (in_dn && e->depth == 3 && e->local() == "definedName") {
                const std::size_t end_pos = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
                cur.rest = wb_xml.substr(dn_open_end, end_pos - dn_open_end);
                if (!items.push(cur)) return budget;
                in_dn = false;
            } else if (in_dns && e->depth == 2 && e->local() == "definedNames") {
                block_close_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                block_end = block_close_start + e->bytes.size();
                in_dns = false;
            }
        }
    }

    if (!changed || block_start == Text::npos || block_end == Text::npos) {
        if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
        return {};
    }

    std::size_t kept = 0;
    for (std::size_t i = 0; i < items.size(); ++i) if (!items[i].drop) ++kept;

    Writer w(env);
    w << wb_xml.substr(0, block_start);
    if (kept > 0) {
        w << wb_xml.substr(block_start, block_open_end - block_start);
        String upd_tag(env.memory, Budget::staging);
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i].drop) continue;
            if (items[i].has_id) {
                char num_buf[24];
                auto [p, ec] = std::to_chars(num_buf, num_buf + sizeof(num_buf), items[i].new_id);
                if (ec != std::errc{}) return invalid;
                if (auto r = set_or_replace_attr(env, items[i].raw_open, "localSheetId",
                                                 Text(num_buf, static_cast<std::size_t>(p - num_buf)),
                                                 false, upd_tag); !r) return r;
                w << Text(upd_tag.data(), upd_tag.size()) << items[i].rest;
            } else {
                w << items[i].raw_open << items[i].rest;
            }
        }
        w << wb_xml.substr(block_close_start, block_end - block_close_start);
    }
    w << wb_xml.substr(block_end);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

} // namespace ox::sheet::workbook
