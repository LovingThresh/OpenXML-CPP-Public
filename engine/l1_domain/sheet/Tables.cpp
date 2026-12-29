/**
 * @file Tables.cpp
 * @brief Spreadsheet ListObject table lifecycle, resizing, renaming, data binding, and reading.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox {
namespace {

using namespace ox::sheet;
using Kind = opc::Event::Kind;

constexpr Text kMainNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr Text kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text kTableRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/table";
constexpr Text kTableContentType = "application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml";
constexpr Text kRelsContentType = "application/vnd.openxmlformats-package.relationships+xml";

constexpr unsigned kCellBlank = 0;
constexpr unsigned kCellNumber = 1;
constexpr unsigned kCellText = 2;
constexpr unsigned kCellBool = 3;
constexpr unsigned kCellError = 5;

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

bool valid_table_name(Text name) noexcept {
    if (name.empty() || name.size() > 255) return false;
    unsigned char c0 = static_cast<unsigned char>(name[0]);
    if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_' || c0 == '\\')) return false;
    for (std::size_t i = 1; i < name.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '_' || c == '.' || c == '\\')) return false;
    }
    return true;
}

void write_xml_escaped(Writer& w, Text s) noexcept {
    for (std::size_t i = 0; i < s.size(); ++i) {
        switch (s[i]) {
        case '&': w << "&amp;"; break;
        case '<': w << "&lt;"; break;
        case '>': w << "&gt;"; break;
        case '"': w << "&quot;"; break;
        case '\'': w << "&apos;"; break;
        default: w << s.substr(i, 1); break;
        }
    }
}

auto set_or_replace_attr(Environment& env, Text open_tag, Text attr_name, Text value,
                         String& out) noexcept -> Expected<void> {
    out.clear();
    const bool self_close = open_tag.ends_with("/>");
    const std::size_t body_end = open_tag.size() - (self_close ? 2u : 1u);
    std::size_t pos = 0;
    while (pos < body_end && open_tag[pos] != ' ' && open_tag[pos] != '\t' &&
           open_tag[pos] != '\r' && open_tag[pos] != '\n') {
        ++pos;
    }
    Writer w(env);
    w << open_tag.substr(0, pos);
    bool replaced = false;
    while (pos < body_end) {
        const std::size_t ws_start = pos;
        while (pos < body_end && (open_tag[pos] == ' ' || open_tag[pos] == '\t' ||
                                  open_tag[pos] == '\r' || open_tag[pos] == '\n')) {
            ++pos;
        }
        if (pos >= body_end) break;
        const std::size_t name_start = pos;
        while (pos < body_end && open_tag[pos] != '=' && open_tag[pos] != ' ' &&
               open_tag[pos] != '\t' && open_tag[pos] != '\r' && open_tag[pos] != '\n') {
            ++pos;
        }
        const Text cur_name = open_tag.substr(name_start, pos - name_start);
        while (pos < body_end && (open_tag[pos] == ' ' || open_tag[pos] == '\t' ||
                                  open_tag[pos] == '\r' || open_tag[pos] == '\n')) {
            ++pos;
        }
        if (pos >= body_end || open_tag[pos] != '=') return malformed;
        ++pos;
        while (pos < body_end && (open_tag[pos] == ' ' || open_tag[pos] == '\t' ||
                                  open_tag[pos] == '\r' || open_tag[pos] == '\n')) {
            ++pos;
        }
        if (pos >= body_end || (open_tag[pos] != '"' && open_tag[pos] != '\'')) return malformed;
        const char q = open_tag[pos++];
        while (pos < body_end && open_tag[pos] != q) ++pos;
        if (pos >= body_end) return malformed;
        ++pos;
        if (cur_name == attr_name) {
            w << open_tag.substr(ws_start, name_start - ws_start) << attr_name << "=\"";
            w.escape_attr(value);
            w << "\"";
            replaced = true;
        } else {
            w << open_tag.substr(ws_start, pos - ws_start);
        }
    }
    if (!replaced) {
        w << " " << attr_name << "=\"";
        w.escape_attr(value);
        w << "\"";
    }
    w << (self_close ? "/>" : ">");
    if (!w.good()) return budget;
    if (auto r = out.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
    return {};
}

void write_col_letters(Writer& w, uint32_t col0) noexcept {
    char buf[8];
    int n = 0;
    uint32_t c = col0 + 1;
    while (c > 0 && n < 8) {
        --c;
        buf[n++] = static_cast<char>('A' + (c % 26));
        c /= 26;
    }
    for (int i = n - 1; i >= 0; --i) w << Text(&buf[i], 1);
}

void write_cell_ref(Writer& w, uint32_t row0, uint32_t col0) noexcept {
    write_col_letters(w, col0);
    w << (row0 + 1);
}

void write_range_ref(Writer& w, const CellRange& r) noexcept {
    write_cell_ref(w, r.row, r.col);
    if (r.rows > 1 || r.cols > 1) {
        w << ":";
        write_cell_ref(w, r.row + r.rows - 1, r.col + r.cols - 1);
    }
}

Text rels_uri_for_part(Environment& env, SlabArena& strings, Text part_uri) noexcept {
    const auto slash = part_uri.rfind('/');
    Writer w(env);
    if (slash == Text::npos) {
        w << "_rels/" << part_uri << ".rels";
    } else {
        w << part_uri.substr(0, slash + 1) << "_rels/" << part_uri.substr(slash + 1) << ".rels";
    }
    if (!w.good()) return {};
    auto k = keep(strings, w.text());
    return k ? *k : Text{};
}

Text resolve_relative_uri(Environment& env, SlabArena& strings, Text base_part_uri, Text target) noexcept {
    if (target.empty()) return {};
    if (target[0] == '/') {
        auto k = keep(strings, target.substr(1));
        return k ? *k : Text{};
    }
    const auto slash = base_part_uri.rfind('/');
    Text dir = (slash == Text::npos) ? Text{} : base_part_uri.substr(0, slash);
    Text t = target;
    while (t.starts_with("../")) {
        t = t.substr(3);
        const auto p = dir.rfind('/');
        dir = (p == Text::npos) ? Text{} : dir.substr(0, p);
    }
    Writer w(env);
    if (!dir.empty()) w << dir << "/";
    w << t;
    if (!w.good()) return {};
    auto k = keep(strings, w.text());
    return k ? *k : Text{};
}

Text allocate_next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept {
    unsigned max_id = 0;
    std::size_t pos = 0;
    while ((pos = rels_xml.find("Id=\"rId", pos)) != Text::npos) {
        pos += 7;
        std::size_t end = pos;
        while (end < rels_xml.size() && rels_xml[end] >= '0' && rels_xml[end] <= '9') ++end;
        unsigned v = 0;
        if (end > pos && number(rels_xml.substr(pos, end - pos), v) && v > max_id) max_id = v;
        pos = end;
    }
    const int n = std::snprintf(buf, cap, "rId%u", max_id + 1);
    return n > 0 ? Text(buf, static_cast<std::size_t>(n)) : Text("rId1");
}

struct TableColDef {
    uint32_t id{};
    Text name;
    Text totals_row_function;
    Text totals_row_label;
};

struct ParsedTable {
    uint32_t id{};
    Text uri;
    Text name;
    Text display_name;
    Text ref_str;
    CellRange range{};
    bool has_header{true};
    uint32_t totals_row_count{};
    Text style_name;
    bool show_first_col{};
    bool show_last_col{};
    bool show_row_stripes{true};
    bool show_col_stripes{};
    SlabArena strings;
    Vec<TableColDef> columns;

    explicit ParsedTable(Environment& env) noexcept
        : strings(env.memory, Budget::staging), columns(env.memory, Budget::staging) {}

    auto parse(const Document& doc, Text table_uri, Cancel cancel) noexcept -> Expected<void> {
        auto blob = doc.part(table_uri, cancel);
        if (!blob) return std::unexpected(blob.error());
        auto u = keep(strings, table_uri);
        if (!u) return std::unexpected(u.error());
        uri = *u;

        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start) continue;
            const Text loc = e->local();
            if (loc == "table") {
                if (Text a = e->attr("id"); !a.empty()) {
                    unsigned v = 0;
                    if (number(a, v)) id = v;
                }
                if (Text a = e->attr("name"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    name = *k;
                }
                if (Text a = e->attr("displayName"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    display_name = *k;
                }
                if (Text a = e->attr("ref"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    ref_str = *k;
                    parse_range(ref_str, range);
                }
                if (Text a = e->attr("headerRowCount"); !a.empty()) {
                    unsigned v = 1;
                    if (number(a, v)) has_header = (v != 0);
                }
                if (Text a = e->attr("totalsRowCount"); !a.empty()) {
                    unsigned v = 0;
                    if (number(a, v)) totals_row_count = v;
                }
            } else if (loc == "tableColumn") {
                TableColDef col{};
                if (Text a = e->attr("id"); !a.empty()) {
                    unsigned v = 0;
                    if (number(a, v)) col.id = v;
                }
                if (Text a = e->attr("name"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    col.name = *k;
                }
                if (Text a = e->attr("totalsRowFunction"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    col.totals_row_function = *k;
                }
                if (Text a = e->attr("totalsRowLabel"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    col.totals_row_label = *k;
                }
                if (auto r = columns.push(col); !r) return std::unexpected(r.error());
            } else if (loc == "tableStyleInfo") {
                if (Text a = e->attr("name"); !a.empty()) {
                    auto k = keep(strings, a);
                    if (!k) return std::unexpected(k.error());
                    style_name = *k;
                }
                if (Text a = e->attr("showFirstColumn"); !a.empty()) show_first_col = (a == "1" || a == "true");
                if (Text a = e->attr("showLastColumn"); !a.empty()) show_last_col = (a == "1" || a == "true");
                if (Text a = e->attr("showRowStripes"); !a.empty()) show_row_stripes = (a == "1" || a == "true");
                if (Text a = e->attr("showColumnStripes"); !a.empty()) show_col_stripes = (a == "1" || a == "true");
            }
        }
        return {};
    }

    auto serialize(Environment& env, String& out) const noexcept -> Expected<void> {
        Writer w(env);
        w << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
          << "<table xmlns=\"" << kMainNs << "\" id=\"" << id << "\" name=\"";
        write_xml_escaped(w, name);
        w << "\" displayName=\"";
        write_xml_escaped(w, display_name.empty() ? name : display_name);
        w << "\" ref=\"";
        write_range_ref(w, range);
        w << "\"";
        if (!has_header) w << " headerRowCount=\"0\"";
        if (totals_row_count > 0) {
            w << " totalsRowCount=\"" << totals_row_count << "\" totalsRowShown=\"1\"";
        } else {
            w << " totalsRowShown=\"0\"";
        }
        w << ">";
        if (has_header) {
            CellRange af = range;
            if (totals_row_count > 0 && af.rows > totals_row_count) af.rows -= totals_row_count;
            w << "<autoFilter ref=\"";
            write_range_ref(w, af);
            w << "\"/>";
        }
        w << "<tableColumns count=\"" << columns.size() << "\">";
        for (std::size_t i = 0; i < columns.size(); ++i) {
            const auto& c = columns[i];
            w << "<tableColumn id=\"" << (c.id ? c.id : static_cast<uint32_t>(i + 1)) << "\" name=\"";
            write_xml_escaped(w, c.name);
            w << "\"";
            if (!c.totals_row_function.empty()) {
                w << " totalsRowFunction=\"";
                write_xml_escaped(w, c.totals_row_function);
                w << "\"";
            }
            if (!c.totals_row_label.empty()) {
                w << " totalsRowLabel=\"";
                write_xml_escaped(w, c.totals_row_label);
                w << "\"";
            }
            w << "/>";
        }
        w << "</tableColumns>";
        w << "<tableStyleInfo name=\"";
        write_xml_escaped(w, style_name.empty() ? Text("TableStyleMedium9") : style_name);
        w << "\" showFirstColumn=\"" << (show_first_col ? "1" : "0")
          << "\" showLastColumn=\"" << (show_last_col ? "1" : "0")
          << "\" showRowStripes=\"" << (show_row_stripes ? "1" : "0")
          << "\" showColumnStripes=\"" << (show_col_stripes ? "1" : "0") << "\"/>";
        w << "</table>";
        if (!w.good()) return budget;
        if (auto r = out.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
        return {};
    }
};

struct SheetTableRef {
    Text rid;
    Text table_uri;
};

auto collect_sheet_table_uris(const Document& doc, Text sheet_uri, SlabArena& strings,
                              Vec<SheetTableRef>& out, Cancel cancel) noexcept -> Expected<void> {
    const Text rels_uri = rels_uri_for_part(doc.env, strings, sheet_uri);
    if (rels_uri.empty()) return budget;
    auto blob = doc.part(rels_uri, cancel);
    if (!blob) return {};

    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->local() != "Relationship") continue;
        Text tp = e->attr("Type");
        if (tp != kTableRelType) continue;
        Text rid = e->attr("Id");
        Text tgt = e->attr("Target");
        if (rid.empty() || tgt.empty()) continue;
        auto rk = keep(strings, rid);
        if (!rk) return std::unexpected(rk.error());
        Text resolved = resolve_relative_uri(doc.env, strings, sheet_uri, tgt);
        if (resolved.empty()) return budget;
        if (auto r = out.push(SheetTableRef{*rk, resolved}); !r) return std::unexpected(r.error());
    }
    return {};
}

auto scan_all_tables(const Document& doc, uint32_t& max_id, uint32_t& max_part_num,
                     Text check_dup_name, Text exclude_uri, bool& dup_found, Cancel cancel) noexcept -> Expected<void> {
    max_id = 0;
    max_part_num = 0;
    dup_found = false;
    const uint32_t n = doc.part_count();
    for (uint32_t i = 0; i < n; ++i) {
        Text uri = doc.part_uri_at(i);
        if (!uri.starts_with("xl/tables/table") || !uri.ends_with(".xml")) continue;
        Text num_str = uri.substr(15, uri.size() - 19);
        unsigned pnum = 0;
        if (number(num_str, pnum) && pnum > max_part_num) max_part_num = pnum;

        ParsedTable pt(doc.env);
        if (auto r = pt.parse(doc, uri, cancel); !r) continue;
        if (pt.id > max_id) max_id = pt.id;
        if (!check_dup_name.empty() && uri != exclude_uri) {
            if (eq_ascii(pt.name, check_dup_name) || eq_ascii(pt.display_name, check_dup_name)) {
                dup_found = true;
            }
        }
    }
    return {};
}

auto find_table_by_name(const Document& doc, Text sheet_uri, Text name, ParsedTable& out,
                        Cancel cancel) noexcept -> Expected<void> {
    SlabArena tmp(doc.env.memory, Budget::staging);
    Vec<SheetTableRef> refs(doc.env.memory, Budget::staging);
    if (auto r = collect_sheet_table_uris(doc, sheet_uri, tmp, refs, cancel); !r) return r;
    for (std::size_t i = 0; i < refs.size(); ++i) {
        ParsedTable pt(doc.env);
        if (auto r = pt.parse(doc, refs[i].table_uri, cancel); !r) continue;
        if (eq_ascii(pt.name, name) || eq_ascii(pt.display_name, name)) {
            if (auto r = out.parse(doc, refs[i].table_uri, cancel); !r) return r;
            return {};
        }
    }
    return stale;
}

auto ensure_content_type_override(Document& doc, PackageRoot* parts, Text part_name_with_slash,
                                  Text content_type, Cancel cancel) noexcept -> Expected<void> {
    auto ct_idx = parts->find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    Text cxml = ct_blob->text();
    if (cxml.find(part_name_with_slash) != Text::npos) return {};
    const auto close = cxml.rfind("</Types>");
    if (close == Text::npos) return malformed;
    Writer w(doc.env);
    w << cxml.substr(0, close)
      << "<Override PartName=\"" << part_name_with_slash << "\" ContentType=\"" << content_type << "\"/>"
      << cxml.substr(close);
    if (!w.good()) return budget;
    auto copy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
    if (!copy) return std::unexpected(copy.error());
    const auto prev = parts->items[*ct_idx].retained_bytes();
    if (auto r = parts->replace(*ct_idx, opc::RawBytes{std::move(*copy)}); !r) return r;
    parts->payload_bytes = parts->payload_bytes - prev + parts->items[*ct_idx].retained_bytes();
    return {};
}

auto add_table_part_to_worksheet_xml(Environment& env, Text ws_xml, Text rid, String& out) noexcept -> Expected<void> {
    const auto tp_pos = ws_xml.find("<tableParts");
    Writer w(env);
    // Ensure xmlns:r is declared on <worksheet> before emitting r:id attributes.
    Text prefix_head;
    Text prefix_tail = ws_xml;
    const auto ws_start = ws_xml.find("<worksheet");
    const auto ws_tag_end = (ws_start != Text::npos) ? ws_xml.find('>', ws_start) : Text::npos;
    const bool need_r_ns = (ws_tag_end != Text::npos) &&
                           (ws_xml.substr(ws_start, ws_tag_end - ws_start).find("xmlns:r=") == Text::npos);
    if (need_r_ns) {
        w << ws_xml.substr(0, ws_tag_end) << " xmlns:r=\"" << kRelNs << "\"";
        prefix_tail = ws_xml.substr(ws_tag_end);
    }
    const std::size_t base_offset = need_r_ns ? ws_tag_end : 0;

    if (tp_pos != Text::npos && tp_pos >= base_offset) {
        const std::size_t rel_tp = tp_pos - base_offset;
        const auto tp_close = prefix_tail.find("</tableParts>", rel_tp);
        if (tp_close == Text::npos) return malformed;
        const auto tag_end = prefix_tail.find('>', rel_tp);
        if (tag_end == Text::npos || tag_end > tp_close) return malformed;
        Text open_tag = prefix_tail.substr(rel_tp, tag_end - rel_tp + 1);
        const auto cnt_pos = open_tag.find("count=\"");
        w << prefix_tail.substr(0, rel_tp);
        if (cnt_pos != Text::npos) {
            const auto vstart = cnt_pos + 7;
            const auto vend = open_tag.find('"', vstart);
            unsigned cnt = 0;
            if (vend != Text::npos && number(open_tag.substr(vstart, vend - vstart), cnt)) {
                w << open_tag.substr(0, vstart) << (cnt + 1) << open_tag.substr(vend);
            } else {
                w << open_tag;
            }
        } else {
            w << open_tag;
        }
        w << prefix_tail.substr(tag_end + 1, tp_close - (tag_end + 1))
          << "<tablePart r:id=\"" << rid << "\"/>"
          << prefix_tail.substr(tp_close);
    } else {
        auto insert_at = prefix_tail.find("<extLst");
        if (insert_at == Text::npos) insert_at = prefix_tail.rfind("</worksheet>");
        if (insert_at == Text::npos) return malformed;
        w << prefix_tail.substr(0, insert_at)
          << "<tableParts count=\"1\"><tablePart r:id=\"" << rid << "\"/></tableParts>"
          << prefix_tail.substr(insert_at);
    }
    if (!w.good()) return budget;
    if (auto r = out.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
    return {};
}

// Simple cell grid writer for bind_table_data using Document::write_matrix.
struct CellSpanAdapter {
    const Cell* ptr{};
    static Cell get(const void* src, unsigned idx) noexcept {
        return static_cast<const CellSpanAdapter*>(src)->ptr[idx];
    }
};

} // namespace

auto Document::add_sheet_table(HybridTxEngine* writer, Text locator,
                               const SheetAddTableOptions& opts) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_table_name(opts.name)) return invalid;

    CellRange range{};
    if (!parse_range(opts.range, range) || !fits(range)) return invalid;
    if (opts.has_header && range.rows < 2 && !opts.has_totals_row) {
        // Allow 1-row header-only table if needed, or >= 1 row.
    }

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    uint32_t max_id = 0, max_part = 0;
    bool dup = false;
    if (auto r = scan_all_tables(*this, max_id, max_part, opts.name, {}, dup, cancel); !r) {
        return std::unexpected(r.error());
    }
    if (dup) return invalid;

    // Read top row cells to derive header names.
    CellRange header_range{range.row, range.col, 1, range.cols};
    RangeData hdr_data(env);
    if (auto r = read_range(locator, opts.range, hdr_data); !r) {
        // Fallback cleanly if range has no existing cells yet.
    }

    ParsedTable tbl(env);
    tbl.id = max_id + 1;
    tbl.name = opts.name;
    tbl.display_name = opts.name;
    tbl.range = range;
    tbl.has_header = opts.has_header;
    tbl.totals_row_count = opts.has_totals_row ? 1u : 0u;
    tbl.style_name = opts.has_style && !opts.style.empty() ? opts.style : Text("TableStyleMedium9");
    tbl.show_first_col = opts.show_first_column;
    tbl.show_last_col = opts.show_last_column;
    tbl.show_row_stripes = opts.show_row_stripes;
    tbl.show_col_stripes = opts.show_column_stripes;

    for (uint32_t c = 0; c < range.cols; ++c) {
        TableColDef col{};
        col.id = c + 1;
        Text derived;
        if (opts.has_header && c < hdr_data.cells.size()) {
            const auto& hc = hdr_data.cells[c];
            if (hc.kind == kCellText && !hc.text.empty()) {
                derived = hc.text;
            } else if (hc.kind == kCellNumber) {
                Writer nw(env);
                if (std::floor(hc.number) == hc.number && std::fabs(hc.number) < 1e15) {
                    nw << static_cast<int64_t>(hc.number);
                } else {
                    nw << hc.number;
                }
                if (nw.good()) {
                    if (auto k = keep(tbl.strings, nw.text())) derived = *k;
                }
            }
        }
        if (derived.empty()) {
            char cbuf[32];
            int n = std::snprintf(cbuf, sizeof(cbuf), "Column%u", c + 1);
            auto k = keep(tbl.strings, Text(cbuf, static_cast<std::size_t>(n)));
            if (!k) return std::unexpected(k.error());
            derived = *k;
        } else {
            auto k = keep(tbl.strings, derived);
            if (!k) return std::unexpected(k.error());
            derived = *k;
        }
        // Ensure unique column name inside table.
        bool name_used = true;
        uint32_t suffix = 2;
        Text unique_name = derived;
        while (name_used) {
            name_used = false;
            for (std::size_t prev = 0; prev < tbl.columns.size(); ++prev) {
                if (eq_ascii(tbl.columns[prev].name, unique_name)) {
                    name_used = true;
                    Writer uw(env);
                    uw << derived << suffix++;
                    if (!uw.good()) return budget;
                    auto uk = keep(tbl.strings, uw.text());
                    if (!uk) return std::unexpected(uk.error());
                    unique_name = *uk;
                    break;
                }
            }
        }
        col.name = unique_name;

        // Match totals_row specification by column name or 1-based index.
        if (opts.has_totals_row) {
            char idx_buf[16];
            int in = std::snprintf(idx_buf, sizeof(idx_buf), "%u", c + 1);
            Text idx_text(idx_buf, static_cast<std::size_t>(in));
            for (const auto& te : opts.totals) {
                if (eq_ascii(te.column, col.name) || te.column == idx_text) {
                    if (eq_ascii(te.function, "label")) {
                        col.totals_row_label = "Total";
                    } else if (!eq_ascii(te.function, "none") && !te.function.empty()) {
                        col.totals_row_function = te.function;
                    }
                    break;
                }
            }
        }
        if (auto r = tbl.columns.push(col); !r) return std::unexpected(r.error());
    }

    String tbl_xml(env.memory, Budget::staging);
    if (auto r = tbl.serialize(env, tbl_xml); !r) return std::unexpected(r.error());

    char uri_buf[64], target_buf[64], ct_buf[64];
    const uint32_t next_part = max_part + 1;
    const int un = std::snprintf(uri_buf, sizeof(uri_buf), "xl/tables/table%u.xml", next_part);
    const int tn = std::snprintf(target_buf, sizeof(target_buf), "../tables/table%u.xml", next_part);
    const int cn = std::snprintf(ct_buf, sizeof(ct_buf), "/xl/tables/table%u.xml", next_part);
    const Text table_uri(uri_buf, static_cast<std::size_t>(un));
    const Text table_target(target_buf, static_cast<std::size_t>(tn));
    const Text table_ct_uri(ct_buf, static_cast<std::size_t>(cn));

    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    // 1. Add xl/tables/tableN.xml part.
    auto mime = env.blobs.copy(kTableContentType, Budget::shared_baseline);
    auto body = env.blobs.copy(Text(tbl_xml.data(), tbl_xml.size()), Budget::private_chunks);
    if (!mime || !body) return budget;
    if (auto r = parts_->add(table_uri, *mime, opc::RawBytes{std::move(*body)}); !r) return std::unexpected(r.error());
    parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();

    // 2. Register in [Content_Types].xml.
    if (auto r = ensure_content_type_override(*this, parts_, table_ct_uri, kTableContentType, cancel); !r) {
        return std::unexpected(r.error());
    }

    // 3. Add relationship in worksheet .rels (create if missing).
    SlabArena tmp(env.memory, Budget::staging);
    const Text rels_uri = rels_uri_for_part(env, tmp, ws.uri);
    if (rels_uri.empty()) return budget;
    char rid_buf[32];
    Text rid;
    if (auto rel_idx = parts_->find(rels_uri)) {
        auto rel_blob = parts_->items[*rel_idx].materialize(env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        const auto close = rxml.rfind("</Relationships>");
        if (close == Text::npos) return malformed;
        rid = allocate_next_rid(rxml, rid_buf, sizeof(rid_buf));
        Writer rw(env);
        rw << rxml.substr(0, close)
           << "<Relationship Id=\"" << rid << "\" Type=\"" << kTableRelType << "\" Target=\"" << table_target << "\"/>"
           << rxml.substr(close);
        if (!rw.good()) return budget;
        auto rcopy = env.blobs.copy(rw.text(), Budget::private_chunks);
        if (!rcopy) return std::unexpected(rcopy.error());
        const auto prev = parts_->items[*rel_idx].retained_bytes();
        if (auto r = parts_->replace(*rel_idx, opc::RawBytes{std::move(*rcopy)}); !r) return std::unexpected(r.error());
        parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[*rel_idx].retained_bytes();
    } else {
        rid = "rId1";
        Writer rw(env);
        rw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           << "<Relationships xmlns=\"" << kPkgRelNs << "\">"
           << "<Relationship Id=\"rId1\" Type=\"" << kTableRelType << "\" Target=\"" << table_target << "\"/>"
           << "</Relationships>";
        if (!rw.good()) return budget;
        auto rmime = env.blobs.copy(kRelsContentType, Budget::shared_baseline);
        auto rcopy = env.blobs.copy(rw.text(), Budget::private_chunks);
        if (!rmime || !rcopy) return budget;
        if (auto r = parts_->add(rels_uri, *rmime, opc::RawBytes{std::move(*rcopy)}); !r) {
            return std::unexpected(r.error());
        }
        parts_->payload_bytes += parts_->items[parts_->items.size() - 1].retained_bytes();
    }

    // 4. Add <tablePart r:id="..."/> to worksheet XML.
    String new_ws_xml(env.memory, Budget::staging);
    if (auto r = add_table_part_to_worksheet_xml(env, ws.xml, rid, new_ws_xml); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = write_xml(writer, ws.uri, Text(new_ws_xml.data(), new_ws_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::resize_sheet_table(HybridTxEngine* writer, Text locator, Text name,
                                  Text range_str) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    CellRange new_range{};
    if (!parse_range(range_str, new_range) || !fits(new_range)) return invalid;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    ParsedTable tbl(env);
    if (auto r = find_table_by_name(*this, ws.uri, name, tbl, cancel); !r) return std::unexpected(r.error());

    auto cur_blob = part(tbl.uri, cancel);
    if (!cur_blob) return std::unexpected(cur_blob.error());
    const Text src_xml = cur_blob->text();

    uint32_t max_col_id = 0;
    for (std::size_t i = 0; i < tbl.columns.size(); ++i) {
        if (tbl.columns[i].id > max_col_id) max_col_id = tbl.columns[i].id;
    }

    struct NewCol {
        uint32_t id{};
        Text name;
    };
    Vec<NewCol> added_cols(env.memory, Budget::staging);
    SlabArena added_strings(env.memory, Budget::staging);
    if (tbl.columns.size() < new_range.cols) {
        RangeData hdr_data(env);
        (void)read_range(locator, range_str, hdr_data);
        for (uint32_t c = static_cast<uint32_t>(tbl.columns.size()); c < new_range.cols; ++c) {
            NewCol nc{};
            nc.id = ++max_col_id;
            Text derived;
            if (tbl.has_header && c < hdr_data.cells.size() && hdr_data.cells[c].kind == kCellText &&
                !hdr_data.cells[c].text.empty()) {
                derived = hdr_data.cells[c].text;
            }
            if (derived.empty()) {
                char cbuf[32];
                int n = std::snprintf(cbuf, sizeof(cbuf), "Column%u", c + 1);
                auto k = keep(added_strings, Text(cbuf, static_cast<std::size_t>(n)));
                if (!k) return std::unexpected(k.error());
                nc.name = *k;
            } else {
                auto k = keep(added_strings, derived);
                if (!k) return std::unexpected(k.error());
                nc.name = *k;
            }
            if (auto r = added_cols.push(nc); !r) return std::unexpected(r.error());
        }
    }

    Writer ref_w(env);
    write_range_ref(ref_w, new_range);
    if (!ref_w.good()) return budget;

    CellRange af = new_range;
    if (tbl.totals_row_count > 0 && af.rows > tbl.totals_row_count) af.rows -= tbl.totals_row_count;
    Writer af_ref_w(env);
    write_range_ref(af_ref_w, af);
    if (!af_ref_w.good()) return budget;

    char count_buf[16];
    const int count_len = std::snprintf(count_buf, sizeof(count_buf), "%u", new_range.cols);
    const Text count_str(count_buf, static_cast<std::size_t>(count_len));

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, src_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Writer out(env);
    std::size_t cursor = 0;
    std::size_t seen_cols = 0;
    bool in_table_columns = false;
    bool table_patched = false;
    String tag_buf(env.memory, Budget::staging);

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        const std::size_t ev_start = static_cast<std::size_t>(e->bytes.data() - src_xml.data());
        const std::size_t ev_end = ev_start + e->bytes.size();
        if (e->kind == Kind::Start && e->depth == 1 && e->local() == "table") {
            if (auto r = set_or_replace_attr(env, e->bytes, "ref", ref_w.text(), tag_buf); !r) return std::unexpected(r.error());
            out << src_xml.substr(cursor, ev_start - cursor) << Text(tag_buf.data(), tag_buf.size());
            cursor = ev_end;
            table_patched = true;
        } else if (e->kind == Kind::Start && e->depth == 2 && e->local() == "autoFilter") {
            if (auto r = set_or_replace_attr(env, e->bytes, "ref", af_ref_w.text(), tag_buf); !r) return std::unexpected(r.error());
            out << src_xml.substr(cursor, ev_start - cursor) << Text(tag_buf.data(), tag_buf.size());
            cursor = ev_end;
        } else if (e->kind == Kind::Start && e->depth == 2 && e->local() == "tableColumns") {
            const bool self_close = e->bytes.ends_with("/>");
            if (auto r = set_or_replace_attr(env, e->bytes, "count", count_str, tag_buf); !r) return std::unexpected(r.error());
            out << src_xml.substr(cursor, ev_start - cursor);
            if (self_close) {
                Text t(tag_buf.data(), tag_buf.size());
                out << t.substr(0, t.size() - 2) << ">";
                for (std::size_t i = 0; i < added_cols.size(); ++i) {
                    out << "<tableColumn id=\"" << added_cols[i].id << "\" name=\"";
                    out.escape_attr(added_cols[i].name);
                    out << "\"/>";
                }
                out << "</tableColumns>";
            } else {
                out << Text(tag_buf.data(), tag_buf.size());
                in_table_columns = true;
                seen_cols = 0;
            }
            cursor = ev_end;
        } else if (in_table_columns && e->kind == Kind::Start && e->depth == 3 && e->local() == "tableColumn") {
            auto op = pull.opaque(*e);
            if (!op) return std::unexpected(op.error());
            const std::size_t col_start = static_cast<std::size_t>(op->bytes.data() - src_xml.data());
            const std::size_t col_end = col_start + op->bytes.size();
            if (seen_cols >= new_range.cols) {
                out << src_xml.substr(cursor, col_start - cursor);
                cursor = col_end;
            }
            ++seen_cols;
        } else if (in_table_columns && e->kind == Kind::End && e->depth == 2 && e->local() == "tableColumns") {
            out << src_xml.substr(cursor, ev_start - cursor);
            for (std::size_t i = 0; i < added_cols.size(); ++i) {
                out << "<tableColumn id=\"" << added_cols[i].id << "\" name=\"";
                out.escape_attr(added_cols[i].name);
                out << "\"/>";
            }
            out << e->bytes;
            cursor = ev_end;
            in_table_columns = false;
        }
    }
    if (!table_patched) return malformed;
    out << src_xml.substr(cursor);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, tbl.uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::rename_sheet_table(HybridTxEngine* writer, Text locator, Text name, Text new_name,
                                  bool has_display, Text new_display) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_table_name(new_name)) return invalid;
    const Text eff_display = (has_display && !new_display.empty()) ? new_display : new_name;
    if (!valid_table_name(eff_display)) return invalid;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    ParsedTable tbl(env);
    if (auto r = find_table_by_name(*this, ws.uri, name, tbl, cancel); !r) return std::unexpected(r.error());

    uint32_t max_id = 0, max_part = 0;
    bool dup = false;
    if (auto r = scan_all_tables(*this, max_id, max_part, new_name, tbl.uri, dup, cancel); !r) {
        return std::unexpected(r.error());
    }
    if (dup) return invalid;
    if (!eq_ascii(eff_display, new_name)) {
        if (auto r = scan_all_tables(*this, max_id, max_part, eff_display, tbl.uri, dup, cancel); !r) {
            return std::unexpected(r.error());
        }
        if (dup) return invalid;
    }

    auto cur_blob = part(tbl.uri, cancel);
    if (!cur_blob) return std::unexpected(cur_blob.error());
    const Text src_xml = cur_blob->text();

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, src_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return malformed;
        if (e->kind == Kind::Start && e->depth == 1 && e->local() == "table") {
            const std::size_t ev_start = static_cast<std::size_t>(e->bytes.data() - src_xml.data());
            const std::size_t ev_end = ev_start + e->bytes.size();
            String tmp1(env.memory, Budget::staging);
            String tmp2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, e->bytes, "name", new_name, tmp1); !r) return std::unexpected(r.error());
            if (auto r = set_or_replace_attr(env, Text(tmp1.data(), tmp1.size()), "displayName", eff_display, tmp2); !r) {
                return std::unexpected(r.error());
            }
            Writer out(env);
            out << src_xml.substr(0, ev_start) << Text(tmp2.data(), tmp2.size()) << src_xml.substr(ev_end);
            if (!out.good()) return budget;
            if (auto r = write_xml(writer, tbl.uri, out.text(), cancel); !r) {
                return std::unexpected(r.error());
            }
            return 1u;
        }
    }
}

auto Document::bind_sheet_table_data(HybridTxEngine* writer, Text locator,
                                     const SheetBindTableDataOptions& opts) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    ParsedTable tbl(env);
    if (auto r = find_table_by_name(*this, ws.uri, opts.name, tbl, cancel); !r) return std::unexpected(r.error());

    const uint32_t old_data_rows = tbl.range.rows > (tbl.has_header ? 1u : 0u) + tbl.totals_row_count
                                       ? tbl.range.rows - (tbl.has_header ? 1u : 0u) - tbl.totals_row_count
                                       : 0u;
    const uint32_t eff_cols = opts.headers.size() > 0
                                  ? static_cast<uint32_t>(opts.headers.size())
                                  : (opts.col_count > 0 ? opts.col_count : tbl.range.cols);
    if (eff_cols == 0) return invalid;

    uint32_t changed = 0;

    // 1. Update headers if provided.
    if (opts.headers.size() > 0 && tbl.has_header) {
        Vec<Cell> hcells(env.memory, Budget::staging);
        tbl.columns.clear();
        for (uint32_t c = 0; c < eff_cols; ++c) {
            Cell hc{};
            hc.kind = kCellText;
            hc.text = opts.headers[c];
            if (auto r = hcells.push(hc); !r) return std::unexpected(r.error());

            TableColDef col{};
            col.id = c + 1;
            auto k = keep(tbl.strings, opts.headers[c]);
            if (!k) return std::unexpected(k.error());
            col.name = *k;
            if (auto r = tbl.columns.push(col); !r) return std::unexpected(r.error());
        }
        CellSpanAdapter adapter{hcells.data()};
        Matrix m{tbl.range.row, tbl.range.col, 1, eff_cols, 0, &adapter, &CellSpanAdapter::get};
        Receipt rcp{};
        if (auto r = write_matrix(writer, locator, m, rcp, true, false); !r) return std::unexpected(r.error());
        changed += eff_cols;
    }

    // 2. Write data rows (and clear leftover old rows if shrinking).
    const uint32_t data_start_row = tbl.range.row + (tbl.has_header ? 1u : 0u);
    const uint32_t write_rows = opts.auto_resize ? opts.row_count : std::min(opts.row_count, old_data_rows);
    const uint32_t clear_rows = old_data_rows > write_rows ? old_data_rows - write_rows : 0u;
    const uint32_t total_grid_rows = write_rows + clear_rows;
    const uint32_t grid_cols = std::max(eff_cols, tbl.range.cols);

    if (total_grid_rows > 0 && grid_cols > 0) {
        Vec<Cell> grid(env.memory, Budget::staging);
        if (auto r = grid.reserve(static_cast<std::size_t>(total_grid_rows) * grid_cols); !r) {
            return std::unexpected(r.error());
        }
        for (uint32_t rr = 0; rr < total_grid_rows; ++rr) {
            for (uint32_t cc = 0; cc < grid_cols; ++cc) {
                Cell cell{};
                if (rr < write_rows && cc < opts.col_count &&
                    static_cast<std::size_t>(rr) * opts.col_count + cc < opts.rows.size()) {
                    cell = opts.rows[static_cast<std::size_t>(rr) * opts.col_count + cc];
                } else {
                    cell.kind = kCellBlank;
                }
                if (auto r = grid.push(cell); !r) return std::unexpected(r.error());
            }
        }
        CellSpanAdapter adapter{grid.data()};
        Matrix m{data_start_row, tbl.range.col, total_grid_rows, grid_cols, 0, &adapter, &CellSpanAdapter::get};
        Receipt rcp{};
        if (auto r = write_matrix(writer, locator, m, rcp, true, false); !r) return std::unexpected(r.error());
        changed += write_rows * eff_cols + clear_rows;
    }

    // 3. Auto-resize table definition if requested.
    if (opts.auto_resize) {
        const uint32_t header_rows = tbl.has_header ? 1u : 0u;
        const uint32_t new_rows = std::max(1u, header_rows + opts.row_count + tbl.totals_row_count);
        tbl.range.rows = new_rows;
        tbl.range.cols = eff_cols;
        if (tbl.columns.size() > eff_cols) {
            tbl.columns.truncate(eff_cols);
        } else {
            for (uint32_t c = static_cast<uint32_t>(tbl.columns.size()); c < eff_cols; ++c) {
                TableColDef col{};
                col.id = c + 1;
                char cbuf[32];
                int n = std::snprintf(cbuf, sizeof(cbuf), "Column%u", c + 1);
                auto k = keep(tbl.strings, Text(cbuf, static_cast<std::size_t>(n)));
                if (!k) return std::unexpected(k.error());
                col.name = *k;
                if (auto r = tbl.columns.push(col); !r) return std::unexpected(r.error());
            }
        }
    }

    String tbl_xml(env.memory, Budget::staging);
    if (auto r = tbl.serialize(env, tbl_xml); !r) return std::unexpected(r.error());
    if (auto r = write_xml(writer, tbl.uri, Text(tbl_xml.data(), tbl_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return changed ? changed : 1u;
}

auto Document::read_sheet_table_data(Text locator, Text name, SheetTableReadResult& out) const noexcept -> Expected<void> {
    if (cancel.requested()) return cancelled;
    if (!packaged() || !parts_) return stale;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return r;

    ParsedTable tbl(env);
    if (auto r = find_table_by_name(*this, ws.uri, name, tbl, cancel); !r) return r;

    auto sn = keep(out.strings, locator);
    auto tn = keep(out.strings, tbl.name);
    auto dn = keep(out.strings, tbl.display_name.empty() ? tbl.name : tbl.display_name);
    auto st = keep(out.strings, tbl.style_name);
    if (!sn || !tn || !dn || !st) return budget;
    out.sheet_name = *sn;
    out.name = *tn;
    out.display_name = *dn;
    out.style = *st;
    out.has_header = tbl.has_header;
    out.totals_row_count = tbl.totals_row_count;

    Writer rw(env);
    write_range_ref(rw, tbl.range);
    if (!rw.good()) return budget;
    auto rk = keep(out.strings, rw.text());
    if (!rk) return std::unexpected(rk.error());
    out.range = *rk;

    for (std::size_t i = 0; i < tbl.columns.size(); ++i) {
        auto ck = keep(out.strings, tbl.columns[i].name);
        if (!ck) return std::unexpected(ck.error());
        if (auto r = out.headers.push(*ck); !r) return r;
    }

    const uint32_t header_rows = tbl.has_header ? 1u : 0u;
    const uint32_t data_rows = tbl.range.rows > header_rows + tbl.totals_row_count
                                   ? tbl.range.rows - header_rows - tbl.totals_row_count
                                   : 0u;
    out.row_count = data_rows;
    out.col_count = tbl.range.cols;

    if (data_rows > 0 && tbl.range.cols > 0) {
        CellRange dr{tbl.range.row + header_rows, tbl.range.col, data_rows, tbl.range.cols};
        Writer drw(env);
        write_range_ref(drw, dr);
        if (!drw.good()) return budget;
        RangeData data(env);
        if (auto r = read_range(locator, drw.text(), data); !r) return r;
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            Cell c = data.cells[i];
            if (!c.text.empty()) {
                auto tk = keep(out.strings, c.text);
                if (!tk) return std::unexpected(tk.error());
                c.text = *tk;
            }
            if (auto r = out.cells.push(c); !r) return r;
        }
    }
    return {};
}

} // namespace ox
