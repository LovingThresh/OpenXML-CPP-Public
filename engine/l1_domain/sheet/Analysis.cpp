/**
 * @file Analysis.cpp
 * @brief Spreadsheet autofilter, range sorting, data validation, conditional formatting, and object inspection.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ox {
namespace {

using namespace ox::sheet;
using Kind = opc::Event::Kind;

constexpr Text kTableRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/table";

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

int cmp_ascii(Text a, Text b, bool case_sensitive) noexcept {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (!case_sensitive) {
            if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
            if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        }
        if (ca != cb) return ca < cb ? -1 : 1;
    }
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    return 0;
}

bool contains_ascii_ci(Text hay, Text needle) noexcept {
    if (needle.empty()) return true;
    if (needle.size() > hay.size()) return false;
    for (std::size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        if (eq_ascii(hay.substr(i, needle.size()), needle)) return true;
    }
    return false;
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

bool parse_col_letters(Text s, uint32_t& out_col0) noexcept {
    if (s.empty() || s.size() > 3) return false;
    uint32_t acc = 0;
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 'a' + 'A');
        if (c < 'A' || c > 'Z') return false;
        acc = acc * 26u + static_cast<uint32_t>(c - 'A' + 1u);
    }
    if (acc == 0 || acc > max_cols) return false;
    out_col0 = acc - 1u;
    return true;
}

bool parse_double_strict(Text s, double& out) noexcept {
    if (s.empty()) return false;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    if (s.empty() || s.size() >= 64) return false;
    char buf[64];
    std::memcpy(buf, s.data(), s.size());
    buf[s.size()] = '\0';
    char* end = nullptr;
    double v = std::strtod(buf, &end);
    if (end != buf + s.size() || !std::isfinite(v)) return false;
    out = v;
    return true;
}

Text format_cell_text(const Cell& c, char (&num_buf)[64]) noexcept {
    if (c.kind == kCellBlank) return {};
    if (c.kind == kCellNumber) {
        int n = std::snprintf(num_buf, sizeof(num_buf), "%.15g", c.number);
        return (n > 0) ? Text(num_buf, static_cast<std::size_t>(n)) : Text{};
    }
    if (c.kind == kCellBool) return c.boolean ? Text("TRUE") : Text("FALSE");
    return c.text;
}

Text format_argb_from_rgba8(uint32_t rgba8, char (&buf)[9]) noexcept {
    const uint32_t r = (rgba8 >> 24) & 0xFFu;
    const uint32_t g = (rgba8 >> 16) & 0xFFu;
    const uint32_t b = (rgba8 >> 8) & 0xFFu;
    const uint32_t a = rgba8 & 0xFFu;
    const uint32_t alpha = (a == 0 && rgba8 != 0) ? 0xFFu : a;
    std::snprintf(buf, sizeof(buf), "%02X%02X%02X%02X", alpha, r, g, b);
    return Text(buf, 8);
}

bool normalize_hex_argb(Text raw, char (&buf)[9]) noexcept {
    if (!raw.empty() && raw.front() == '#') raw.remove_prefix(1);
    if (raw.size() != 6 && raw.size() != 8) return false;
    for (char ch : raw) {
        const bool hex = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
        if (!hex) return false;
    }
    if (raw.size() == 6) {
        buf[0] = 'F';
        buf[1] = 'F';
        for (std::size_t i = 0; i < 6; ++i) {
            char ch = raw[i];
            if (ch >= 'a' && ch <= 'f') ch = static_cast<char>(ch - 'a' + 'A');
            buf[2 + i] = ch;
        }
    } else {
        for (std::size_t i = 0; i < 8; ++i) {
            char ch = raw[i];
            if (ch >= 'a' && ch <= 'f') ch = static_cast<char>(ch - 'a' + 'A');
            buf[i] = ch;
        }
    }
    buf[8] = '\0';
    return true;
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
    auto kept = keep(strings, w.text());
    return kept ? *kept : Text{};
}

Text resolve_rel_target(Environment& env, SlabArena& strings, Text base_uri, Text target) noexcept {
    if (target.empty()) return {};
    if (target.front() == '/') {
        auto kept = keep(strings, target.substr(1));
        return kept ? *kept : Text{};
    }
    Text dir = {};
    const auto slash = base_uri.rfind('/');
    if (slash != Text::npos) dir = base_uri.substr(0, slash);
    while (target.starts_with("../")) {
        target.remove_prefix(3);
        const auto s2 = dir.rfind('/');
        if (s2 == Text::npos) dir = {};
        else dir = dir.substr(0, s2);
    }
    Writer w(env);
    if (!dir.empty()) w << dir << "/";
    w << target;
    if (!w.good()) return {};
    auto kept = keep(strings, w.text());
    return kept ? *kept : Text{};
}

bool is_ws_char(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Locate an attribute value span within a single raw opening/self-closing XML tag.
bool find_raw_attr_span(Text tag, Text attr_name, std::size_t& attr_start, std::size_t& attr_end) noexcept {
    std::size_t i = 0;
    if (i < tag.size() && tag[i] == '<') ++i;
    while (i < tag.size() && !is_ws_char(tag[i]) && tag[i] != '>' && tag[i] != '/') ++i;
    while (i < tag.size()) {
        std::size_t ws_start = i;
        while (i < tag.size() && is_ws_char(tag[i])) ++i;
        if (i >= tag.size() || tag[i] == '>' || tag[i] == '/') break;
        std::size_t name_start = i;
        while (i < tag.size() && !is_ws_char(tag[i]) && tag[i] != '=' && tag[i] != '>' && tag[i] != '/') ++i;
        Text cur_name = tag.substr(name_start, i - name_start);
        while (i < tag.size() && is_ws_char(tag[i])) ++i;
        if (i >= tag.size() || tag[i] != '=') continue;
        ++i;
        while (i < tag.size() && is_ws_char(tag[i])) ++i;
        if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) continue;
        char q = tag[i++];
        std::size_t val_end = tag.find(q, i);
        if (val_end == Text::npos) break;
        if (cur_name == attr_name) {
            attr_start = ws_start;
            attr_end = val_end + 1;
            return true;
        }
        i = val_end + 1;
    }
    return false;
}

// Emit an opening/self-closing <row ...> tag with `hidden` updated verbatim.
void write_row_tag_with_hidden(Writer& w, Text tag, bool want_hidden) noexcept {
    const bool is_empty = tag.ends_with("/>");
    const std::size_t close_len = is_empty ? 2 : 1;
    const std::size_t body_end = tag.size() - close_len;
    std::size_t hs = 0, he = 0;
    if (find_raw_attr_span(tag, "hidden", hs, he)) {
        w << tag.substr(0, hs) << tag.substr(he, body_end - he);
    } else {
        w << tag.substr(0, body_end);
    }
    if (want_hidden) w << " hidden=\"1\"";
    w << (is_empty ? "/>" : ">");
}

// Emit a `<c ...>` XML fragment with `r="..."` replaced by `new_row0, col0`.
void write_cell_with_new_ref(Writer& w, Text cell_xml, uint32_t new_row0, uint32_t col0) noexcept {
    const auto open_end = cell_xml.find('>');
    if (open_end == Text::npos) {
        w << cell_xml;
        return;
    }
    const Text open_tag = cell_xml.substr(0, open_end + 1);
    const bool is_empty = open_tag.ends_with("/>");
    const std::size_t close_len = is_empty ? 2 : 1;
    const std::size_t body_end = open_tag.size() - close_len;

    std::size_t rs = 0, re = 0;
    if (find_raw_attr_span(open_tag, "r", rs, re)) {
        w << open_tag.substr(0, rs) << " r=\"";
        write_cell_ref(w, new_row0, col0);
        w << "\"" << open_tag.substr(re, body_end - re);
    } else {
        w << "<c r=\"";
        write_cell_ref(w, new_row0, col0);
        w << "\"" << open_tag.substr(2, body_end - 2);
    }
    w << (is_empty ? "/>" : ">");
    w << cell_xml.substr(open_end + 1);
}

// Find byte offset of a top-level child element of <worksheet> (depth 2).
struct Span {
    std::size_t start{Text::npos};
    std::size_t end{Text::npos};
};

Span find_ws_child(Environment& env, Text xml, Text local_name, Cancel cancel) noexcept {
    opc::XmlPull p;
    if (!p.open(env.memory, xml, {.cancel = cancel})) return {};
    for (;;) {
        auto ev = p.next();
        if (!ev || ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && ev->depth == 2 && ev->local() == local_name) {
            auto op = p.opaque(*ev);
            if (!op) break;
            const std::size_t s = static_cast<std::size_t>(op->bytes.data() - xml.data());
            return {s, s + op->bytes.size()};
        }
    }
    return {};
}

// Find byte offset before the first worksheet child appearing in `after_names`,
// or before `</worksheet>` if none exist.
std::size_t find_ws_insert_before(Environment& env, Text xml, std::span<const Text> after_names, Cancel cancel) noexcept {
    opc::XmlPull p;
    if (!p.open(env.memory, xml, {.cancel = cancel})) return Text::npos;
    std::size_t ws_end = Text::npos;
    for (;;) {
        auto ev = p.next();
        if (!ev || ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && ev->depth == 2) {
            const Text loc = ev->local();
            for (Text name : after_names) {
                if (loc == name) {
                    return static_cast<std::size_t>(ev->bytes.data() - xml.data());
                }
            }
        } else if (ev->kind == Kind::End && ev->depth == 1) {
            ws_end = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        }
    }
    return ws_end;
}

bool resolve_col_in_range(Text spec, const CellRange& range, const RangeData* header_data,
                          uint32_t& out_rel_col) noexcept {
    if (spec.empty()) return false;
    unsigned num = 0;
    if (number(spec, num)) {
        if (num < range.cols) {
            out_rel_col = num;
            return true;
        }
        return false;
    }
    if (header_data && header_data->bounds.cols == range.cols && header_data->cells.size() >= range.cols) {
        char buf[64];
        for (uint32_t c = 0; c < range.cols; ++c) {
            const Text h = format_cell_text(header_data->cells[c], buf);
            if (!h.empty() && eq_ascii(h, spec)) {
                out_rel_col = c;
                return true;
            }
        }
    }
    uint32_t abs_col = 0;
    if (parse_col_letters(spec, abs_col)) {
        if (abs_col >= range.col && abs_col < range.col + range.cols) {
            out_rel_col = abs_col - range.col;
            return true;
        }
    }
    return false;
}

bool eval_comparison_op(Text op, const Cell& cell, Text val_text) noexcept {
    char buf[64];
    const Text cell_text = format_cell_text(cell, buf);
    double cell_num = 0.0;
    double val_num = 0.0;
    const bool cell_is_num = (cell.kind == kCellNumber) ? ((cell_num = cell.number), true)
                                                        : parse_double_strict(cell_text, cell_num);
    const bool val_is_num = parse_double_strict(val_text, val_num);
    const bool numeric = cell_is_num && val_is_num;

    if (op.empty() || eq_ascii(op, "equal") || op == "=" || op == "==") {
        return numeric ? (cell_num == val_num) : eq_ascii(cell_text, val_text);
    }
    if (eq_ascii(op, "notEqual") || op == "!=" || op == "<>") {
        return numeric ? (cell_num != val_num) : !eq_ascii(cell_text, val_text);
    }
    if (eq_ascii(op, "greaterThan") || op == ">") {
        return numeric ? (cell_num > val_num) : (cmp_ascii(cell_text, val_text, false) > 0);
    }
    if (eq_ascii(op, "greaterThanOrEqual") || op == ">=") {
        return numeric ? (cell_num >= val_num) : (cmp_ascii(cell_text, val_text, false) >= 0);
    }
    if (eq_ascii(op, "lessThan") || op == "<") {
        return numeric ? (cell_num < val_num) : (cmp_ascii(cell_text, val_text, false) < 0);
    }
    if (eq_ascii(op, "lessThanOrEqual") || op == "<=") {
        return numeric ? (cell_num <= val_num) : (cmp_ascii(cell_text, val_text, false) <= 0);
    }
    if (eq_ascii(op, "contains")) {
        return contains_ascii_ci(cell_text, val_text);
    }
    if (eq_ascii(op, "notContains")) {
        return !contains_ascii_ci(cell_text, val_text);
    }
    if (eq_ascii(op, "beginsWith")) {
        return cell_text.size() >= val_text.size() &&
               eq_ascii(cell_text.substr(0, val_text.size()), val_text);
    }
    if (eq_ascii(op, "endsWith")) {
        return cell_text.size() >= val_text.size() &&
               eq_ascii(cell_text.substr(cell_text.size() - val_text.size()), val_text);
    }
    return false;
}

Text canonical_ooxml_filter_op(Text op) noexcept {
    if (op.empty() || eq_ascii(op, "equal") || op == "=" || op == "==") return "equal";
    if (eq_ascii(op, "notEqual") || op == "!=" || op == "<>") return "notEqual";
    if (eq_ascii(op, "greaterThan") || op == ">") return "greaterThan";
    if (eq_ascii(op, "greaterThanOrEqual") || op == ">=") return "greaterThanOrEqual";
    if (eq_ascii(op, "lessThan") || op == "<") return "lessThan";
    if (eq_ascii(op, "lessThanOrEqual") || op == "<=") return "lessThanOrEqual";
    return {};
}

auto rewrite_row_hidden(Environment& env, Text ws_xml, bool unhide_all,
                        uint32_t first_row0, std::span<const uint8_t> row_flags,
                        String& out_xml, uint32_t& changed_rows, Cancel cancel) noexcept -> Expected<void> {
    Writer w(env);
    opc::XmlPull p;
    if (auto r = p.open(env.memory, ws_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    std::size_t cursor = 0;
    changed_rows = 0;
    for (;;) {
        auto ev = p.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && ev->depth == 3 && ev->local() == "row") {
            const Text r_attr = ev->attr("r");
            unsigned row1 = 0;
            if (!number(r_attr, row1) || row1 == 0) continue;
            const uint32_t row0 = row1 - 1u;
            bool should_update = false;
            bool want_hidden = false;
            const Text cur = ev->attr("hidden");
            if (unhide_all) {
                if (!cur.empty()) {
                    should_update = true;
                    want_hidden = false;
                }
            } else if (row0 >= first_row0 && row0 < first_row0 + row_flags.size()) {
                want_hidden = (row_flags[row0 - first_row0] != 0);
                const bool is_hidden = (cur == "1" || eq_ascii(cur, "true"));
                if (is_hidden != want_hidden) should_update = true;
            }
            if (!should_update) continue;

            const std::size_t tag_start = static_cast<std::size_t>(ev->bytes.data() - ws_xml.data());
            const std::size_t tag_end = tag_start + ev->bytes.size();
            w << ws_xml.substr(cursor, tag_start - cursor);
            write_row_tag_with_hidden(w, ev->bytes, want_hidden);
            cursor = tag_end;
            ++changed_rows;
        }
    }
    w << ws_xml.substr(cursor);
    if (!w.good()) return budget;
    if (auto r = out_xml.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
    return {};
}

int compare_cells_for_sort(const Cell& a, const Cell& b, bool descending, bool case_sensitive) noexcept {
    const bool a_blank = (a.kind == kCellBlank);
    const bool b_blank = (b.kind == kCellBlank);
    if (a_blank && b_blank) return 0;
    if (a_blank) return 1;
    if (b_blank) return -1;

    auto rank = [](unsigned k) noexcept -> int {
        switch (k) {
        case kCellNumber: return 0;
        case kCellText: return 1;
        case kCellBool: return 2;
        case kCellError: return 3;
        default: return 4;
        }
    };
    int cmp = 0;
    const int ra = rank(a.kind);
    const int rb = rank(b.kind);
    if (ra != rb) {
        cmp = (ra < rb) ? -1 : 1;
    } else if (a.kind == kCellNumber) {
        if (a.number < b.number) cmp = -1;
        else if (a.number > b.number) cmp = 1;
    } else if (a.kind == kCellText) {
        cmp = cmp_ascii(a.text, b.text, case_sensitive);
    } else if (a.kind == kCellBool) {
        if (a.boolean != b.boolean) cmp = a.boolean ? 1 : -1;
    } else {
        cmp = cmp_ascii(a.text, b.text, true);
    }
    return descending ? -cmp : cmp;
}

Text dv_kind_name(uint8_t kind) noexcept {
    switch (kind) {
    case 0: return "list";
    case 1: return "whole";
    case 2: return "decimal";
    case 3: return "date";
    case 4: return "time";
    case 5: return "textLength";
    case 6: return "custom";
    default: return {};
    }
}

bool valid_dv_operator(Text op) noexcept {
    return op == "between" || op == "notBetween" || op == "equal" || op == "notEqual" ||
           op == "lessThan" || op == "lessThanOrEqual" || op == "greaterThan" || op == "greaterThanOrEqual";
}

bool eval_numeric_dv_op(Text op, double val, double f1, bool has_f2, double f2) noexcept {
    if (op.empty() || op == "between") return has_f2 ? (val >= f1 && val <= f2) : (val >= f1);
    if (op == "notBetween") return has_f2 ? (val < f1 || val > f2) : (val < f1);
    if (op == "equal") return val == f1;
    if (op == "notEqual") return val != f1;
    if (op == "lessThan") return val < f1;
    if (op == "lessThanOrEqual") return val <= f1;
    if (op == "greaterThan") return val > f1;
    if (op == "greaterThanOrEqual") return val >= f1;
    return true;
}

bool valid_cf_kind(Text k) noexcept {
    return k == "cellIs" || k == "expression" || k == "colorScale" || k == "dataBar" ||
           k == "iconSet" || k == "top10" || k == "duplicateValues" || k == "uniqueValues" ||
           k == "containsText" || k == "notContainsText" || k == "beginsWith" ||
           k == "endsWith" || k == "aboveAverage";
}

uint32_t icon_set_threshold_count(Text icon_set) noexcept {
    if (icon_set.starts_with("5")) return 5;
    if (icon_set.starts_with("4")) return 4;
    return 3;
}

auto append_dxf(Document& doc, HybridTxEngine* writer, const SheetConditionalFormatOptions& opt,
                uint32_t& out_dxf_id) noexcept -> Expected<void> {
    const Text styles_uri = "xl/styles.xml";
    Blob existing{};
    Text styles_xml{};
    if (auto p = doc.part(styles_uri, doc.cancel); p) {
        existing = std::move(*p);
        styles_xml = existing.text();
    } else {
        styles_xml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
            "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
            "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill>"
            "<fill><patternFill patternType=\"gray125\"/></fill></fills>"
            "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
            "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
            "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
            "</styleSheet>";
    }

    Writer dxf(doc.env);
    dxf << "<dxf>";
    if (opt.has_bold || opt.has_italic || opt.has_color) {
        dxf << "<font>";
        if (opt.has_bold && opt.bold) dxf << "<b/>";
        if (opt.has_italic && opt.italic) dxf << "<i/>";
        if (opt.has_color) {
            char argb[9];
            dxf << "<color rgb=\"" << format_argb_from_rgba8(opt.color_rgba8, argb) << "\"/>";
        }
        dxf << "</font>";
    }
    if (!opt.fill.empty()) {
        char argb[9];
        if (!normalize_hex_argb(opt.fill, argb)) return invalid;
        dxf << "<fill><patternFill patternType=\"solid\"><bgColor rgb=\"" << Text(argb, 8)
            << "\"/></patternFill></fill>";
    }
    dxf << "</dxf>";
    if (!dxf.good()) return budget;

    opc::XmlPull p;
    if (auto r = p.open(doc.env.memory, styles_xml, {.cancel = doc.cancel}); !r) return std::unexpected(r.error());
    bool in_dxfs = false;
    uint32_t dxf_count = 0;
    std::size_t dxfs_start = Text::npos;
    std::size_t dxfs_body_start = Text::npos;
    std::size_t dxfs_body_end = Text::npos;
    std::size_t dxfs_end = Text::npos;
    std::size_t insert_before = Text::npos;
    std::size_t root_end = Text::npos;

    for (;;) {
        auto ev = p.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start) {
            const Text loc = ev->local();
            if (ev->depth == 2) {
                if (loc == "dxfs") {
                    dxfs_start = static_cast<std::size_t>(ev->bytes.data() - styles_xml.data());
                    if (ev->bytes.ends_with("/>")) {
                        dxfs_body_start = dxfs_start;
                        dxfs_body_end = dxfs_start;
                        dxfs_end = dxfs_start + ev->bytes.size();
                    } else {
                        in_dxfs = true;
                        dxfs_body_start = dxfs_start + ev->bytes.size();
                    }
                } else if (insert_before == Text::npos &&
                           (loc == "tableStyles" || loc == "colors" || loc == "extLst")) {
                    insert_before = static_cast<std::size_t>(ev->bytes.data() - styles_xml.data());
                }
            } else if (in_dxfs && ev->depth == 3 && loc == "dxf") {
                ++dxf_count;
            }
        } else if (ev->kind == Kind::End) {
            if (in_dxfs && ev->depth == 2) {
                dxfs_body_end = static_cast<std::size_t>(ev->bytes.data() - styles_xml.data());
                dxfs_end = dxfs_body_end + ev->bytes.size();
                in_dxfs = false;
            } else if (ev->depth == 1) {
                root_end = static_cast<std::size_t>(ev->bytes.data() - styles_xml.data());
            }
        }
    }

    out_dxf_id = dxf_count;
    Writer out(doc.env);
    if (dxfs_start != Text::npos && dxfs_end != Text::npos) {
        out << styles_xml.substr(0, dxfs_start) << "<dxfs count=\"" << (dxf_count + 1u) << "\">";
        if (dxfs_body_end > dxfs_body_start) {
            out << styles_xml.substr(dxfs_body_start, dxfs_body_end - dxfs_body_start);
        }
        out << dxf.text() << "</dxfs>" << styles_xml.substr(dxfs_end);
    } else {
        const std::size_t pos = (insert_before != Text::npos) ? insert_before : root_end;
        if (pos == Text::npos) return malformed;
        out << styles_xml.substr(0, pos) << "<dxfs count=\"1\">" << dxf.text() << "</dxfs>"
            << styles_xml.substr(pos);
    }
    if (!out.good()) return budget;
    return doc.write_xml(writer, styles_uri, out.text(), doc.cancel);
}

} // namespace

auto Document::set_sheet_autofilter(HybridTxEngine* writer, Text locator,
                                    const SheetAutofilterOptions& opt) noexcept -> Expected<uint32_t> {
    if (!parts_) return invalid;
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    const Text ws_xml = ws.xml;
    const Span existing_af = find_ws_child(env, ws_xml, "autoFilter", cancel);

    if (opt.clear) {
        uint32_t changed = 0;
        String step1(env.memory, Budget::staging);
        Text cur_xml = ws_xml;
        if (existing_af.start != Text::npos) {
            Writer w(env);
            w << ws_xml.substr(0, existing_af.start) << ws_xml.substr(existing_af.end);
            if (!w.good()) return budget;
            if (auto r = step1.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
            cur_xml = Text(step1.data(), step1.size());
            ++changed;
        }
        String step2(env.memory, Budget::staging);
        uint32_t unhidden = 0;
        if (auto r = rewrite_row_hidden(env, cur_xml, true, 0, {}, step2, unhidden, cancel); !r) {
            return std::unexpected(r.error());
        }
        changed += unhidden;
        if (changed > 0) {
            if (auto r = write_xml(writer, ws.uri, Text(step2.data(), step2.size()), cancel); !r) {
                return std::unexpected(r.error());
            }
        }
        return changed ? changed : 1u;
    }

    CellRange af_range{};
    if (opt.has_range && !opt.range.empty()) {
        if (!parse_range(opt.range, af_range)) return invalid;
    } else if (existing_af.start != Text::npos) {
        opc::XmlPull p;
        if (p.open(env.memory, ws_xml.substr(existing_af.start, existing_af.end - existing_af.start), {.cancel = cancel})) {
            if (auto ev = p.next(); ev && ev->kind == Kind::Start) {
                const Text ref = ev->attr("ref");
                if (!ref.empty()) (void)parse_range(ref, af_range);
            }
        }
    }
    if (af_range.rows == 0 || af_range.cols == 0) {
        if (!ws.dimension.empty()) (void)parse_range(ws.dimension, af_range);
    }
    if (!fits(af_range)) return invalid;

    RangeData data(env);
    const bool has_criteria = !opt.filter_cols.empty() || opt.has_custom_rule;
    if (has_criteria) {
        Writer rw(env);
        write_range_ref(rw, af_range);
        if (!rw.good()) return budget;
        if (auto r = read_range(locator, rw.text(), data, false); !r) {
            return std::unexpected(r.error());
        }
    }

    Vec<uint32_t> resolved_fc_cols(env.memory, Budget::staging);
    for (const auto& fc : opt.filter_cols) {
        uint32_t rel = 0;
        if (!resolve_col_in_range(fc.column, af_range, has_criteria ? &data : nullptr, rel)) {
            return invalid;
        }
        if (!resolved_fc_cols.push(rel)) return budget;
    }
    uint32_t custom_rel_col = 0;
    if (opt.has_custom_rule) {
        if (!resolve_col_in_range(opt.custom_rule.column, af_range, has_criteria ? &data : nullptr, custom_rel_col)) {
            return invalid;
        }
    }

    Writer af(env);
    af << "<autoFilter ref=\"";
    write_range_ref(af, af_range);
    af << "\"";
    if (!has_criteria) {
        af << "/>";
    } else {
        af << ">";
        for (std::size_t i = 0; i < opt.filter_cols.size(); ++i) {
            const auto& fc = opt.filter_cols[i];
            af << "<filterColumn colId=\"" << resolved_fc_cols[i] << "\"><filters>";
            for (uint32_t k = 0; k < fc.val_count; ++k) {
                const uint32_t idx = fc.first_val + k;
                if (idx >= opt.filter_vals.size()) break;
                af << "<filter val=\"";
                write_xml_escaped(af, opt.filter_vals[idx]);
                af << "\"/>";
            }
            af << "</filters></filterColumn>";
        }
        if (opt.has_custom_rule) {
            const auto& cr = opt.custom_rule;
            af << "<filterColumn colId=\"" << custom_rel_col << "\"><customFilters";
            if (cr.has_op2 && cr.and_op) af << " and=\"1\"";
            af << ">";
            const Text op1 = canonical_ooxml_filter_op(cr.op1);
            af << "<customFilter";
            if (!op1.empty() && op1 != "equal") af << " operator=\"" << op1 << "\"";
            af << " val=\"";
            write_xml_escaped(af, cr.val1);
            af << "\"/>";
            if (cr.has_op2) {
                const Text op2 = canonical_ooxml_filter_op(cr.op2);
                af << "<customFilter";
                if (!op2.empty() && op2 != "equal") af << " operator=\"" << op2 << "\"";
                af << " val=\"";
                write_xml_escaped(af, cr.val2);
                af << "\"/>";
            }
            af << "</customFilters></filterColumn>";
        }
        af << "</autoFilter>";
    }
    if (!af.good()) return budget;

    String rows_updated(env.memory, Budget::staging);
    Text base_xml = ws_xml;
    uint32_t hidden_changes = 0;
    if (has_criteria && af_range.rows > 1) {
        const uint32_t data_rows = af_range.rows - 1u;
        Vec<uint8_t> hide_flags(env.memory, Budget::staging);
        char num_buf[64];
        for (uint32_t r = 0; r < data_rows; ++r) {
            bool keep_row = true;
            const std::size_t row_base = static_cast<std::size_t>(r + 1u) * af_range.cols;
            for (std::size_t i = 0; i < opt.filter_cols.size() && keep_row; ++i) {
                const auto& fc = opt.filter_cols[i];
                const Cell& cell = data.cells[row_base + resolved_fc_cols[i]];
                const Text cell_txt = format_cell_text(cell, num_buf);
                bool matched = false;
                for (uint32_t k = 0; k < fc.val_count; ++k) {
                    const uint32_t idx = fc.first_val + k;
                    if (idx < opt.filter_vals.size() && eq_ascii(cell_txt, opt.filter_vals[idx])) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) keep_row = false;
            }
            if (keep_row && opt.has_custom_rule) {
                const auto& cr = opt.custom_rule;
                const Cell& cell = data.cells[row_base + custom_rel_col];
                const bool m1 = eval_comparison_op(cr.op1, cell, cr.val1);
                if (cr.has_op2) {
                    const bool m2 = eval_comparison_op(cr.op2, cell, cr.val2);
                    keep_row = cr.and_op ? (m1 && m2) : (m1 || m2);
                } else {
                    keep_row = m1;
                }
            }
            if (!hide_flags.push(keep_row ? uint8_t{0} : uint8_t{1})) return budget;
        }
        if (auto r = rewrite_row_hidden(env, ws_xml, false, af_range.row + 1u,
                                        {hide_flags.data(), hide_flags.size()},
                                        rows_updated, hidden_changes, cancel); !r) {
            return std::unexpected(r.error());
        }
        base_xml = Text(rows_updated.data(), rows_updated.size());
    }

    static constexpr Text kAfterAutoFilter[] = {
        "sortState", "dataConsolidate", "customSheetViews", "mergeCells", "phoneticPr",
        "conditionalFormatting", "dataValidations", "hyperlinks", "printOptions",
        "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks",
        "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing",
        "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects",
        "controls", "webPublishItems", "tableParts", "extLst"
    };
    const Span cur_af = find_ws_child(env, base_xml, "autoFilter", cancel);
    Writer out(env);
    if (cur_af.start != Text::npos) {
        out << base_xml.substr(0, cur_af.start) << af.text() << base_xml.substr(cur_af.end);
    } else {
        const std::size_t pos = find_ws_insert_before(env, base_xml, kAfterAutoFilter, cancel);
        if (pos == Text::npos) return malformed;
        out << base_xml.substr(0, pos) << af.text() << base_xml.substr(pos);
    }
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, ws.uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u + hidden_changes;
}

auto Document::sort_sheet_range(HybridTxEngine* writer, Text locator, Text range_text,
                                std::span<const SheetSortKey> keys) noexcept -> Expected<uint32_t> {
    if (!parts_ || keys.empty()) return invalid;
    CellRange range{};
    if (!parse_range(range_text, range) || !fits(range)) return invalid;
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    RangeData data(env);
    if (auto r = read_range(locator, range_text, data, false); !r) return std::unexpected(r.error());

    RangeData above_hdr(env);
    bool has_above_hdr = false;
    if (range.row > 0) {
        CellRange hdr_range{range.row - 1u, range.col, 1u, range.cols};
        Writer hw(env);
        write_range_ref(hw, hdr_range);
        if (hw.good() && read_range(locator, hw.text(), above_hdr, false)) {
            has_above_hdr = true;
        }
    }

    struct ResolvedKey {
        uint32_t rel_col{};
        bool descending{};
        bool case_sensitive{};
    };
    Vec<ResolvedKey> rkeys(env.memory, Budget::staging);
    for (const auto& k : keys) {
        uint32_t rel = 0;
        if (!resolve_col_in_range(k.column, range, has_above_hdr ? &above_hdr : nullptr, rel)) {
            if (!resolve_col_in_range(k.column, range, &data, rel)) return invalid;
        }
        if (!rkeys.push(ResolvedKey{rel, k.descending, k.case_sensitive})) return budget;
    }

    Vec<uint32_t> perm(env.memory, Budget::staging);
    for (uint32_t r = 0; r < range.rows; ++r) {
        if (!perm.push(r)) return budget;
    }
    std::stable_sort(perm.data(), perm.data() + perm.size(), [&](uint32_t ra, uint32_t rb) noexcept {
        for (std::size_t k = 0; k < rkeys.size(); ++k) {
            const auto& rk = rkeys[k];
            const Cell& ca = data.cells[static_cast<std::size_t>(ra) * range.cols + rk.rel_col];
            const Cell& cb = data.cells[static_cast<std::size_t>(rb) * range.cols + rk.rel_col];
            const int c = compare_cells_for_sort(ca, cb, rk.descending, rk.case_sensitive);
            if (c != 0) return c < 0;
        }
        return false;
    });

    const Text ws_xml = ws.xml;
    const std::size_t grid_cells = static_cast<std::size_t>(range.rows) * range.cols;
    Vec<Text> raw_cells(env.memory, Budget::staging);
    for (std::size_t i = 0; i < grid_cells; ++i) {
        if (!raw_cells.push(Text{})) return budget;
    }

    struct RowSlice {
        uint32_t row0{};
        std::size_t start{};
        std::size_t end{};
        Text open_tag;
        bool is_empty{};
    };
    Vec<RowSlice> target_rows(env.memory, Budget::staging);

    opc::XmlPull p;
    if (auto r = p.open(env.memory, ws_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_sheet_data = false;
    std::size_t sheet_data_end = Text::npos;
    std::size_t first_after_range_start = Text::npos;

    for (;;) {
        auto ev = p.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start && ev->depth == 2 && ev->local() == "sheetData") {
            if (ev->bytes.ends_with("/>")) {
                return 0u;
            }
            in_sheet_data = true;
        } else if (in_sheet_data && ev->kind == Kind::Start && ev->depth == 3 && ev->local() == "row") {
            unsigned row1 = 0;
            if (!number(ev->attr("r"), row1) || row1 == 0) continue;
            const uint32_t r0 = row1 - 1u;
            if (r0 < range.row) continue;
            if (r0 >= range.row + range.rows) {
                if (first_after_range_start == Text::npos) {
                    first_after_range_start = static_cast<std::size_t>(ev->bytes.data() - ws_xml.data());
                }
                continue;
            }
            const bool empty_row = ev->bytes.ends_with("/>");
            Text open_tag = ev->bytes;
            auto op = p.opaque(*ev);
            if (!op) return std::unexpected(op.error());
            const std::size_t rstart = static_cast<std::size_t>(op->bytes.data() - ws_xml.data());
            const std::size_t rend = rstart + op->bytes.size();
            if (!target_rows.push(RowSlice{r0, rstart, rend, open_tag, empty_row})) return budget;

            if (!empty_row) {
                opc::XmlPull rp;
                if (auto rr = rp.open(env.memory, op->bytes, {.cancel = cancel}); !rr) return std::unexpected(rr.error());
                for (;;) {
                    auto rev = rp.next();
                    if (!rev) return std::unexpected(rev.error());
                    if (rev->kind == Kind::Finished) break;
                    if (rev->kind == Kind::Start && rev->depth == 2 && rev->local() == "c") {
                        unsigned cr = 0, cc = 0;
                        if (address(rev->attr("r"), cr, cc) &&
                            cc >= range.col && cc < range.col + range.cols) {
                            auto cop = rp.opaque(*rev);
                            if (!cop) return std::unexpected(cop.error());
                            const std::size_t idx = static_cast<std::size_t>(r0 - range.row) * range.cols +
                                                    (cc - range.col);
                            raw_cells[idx] = cop->bytes;
                        }
                    }
                }
            }
        } else if (in_sheet_data && ev->kind == Kind::End && ev->depth == 2) {
            sheet_data_end = static_cast<std::size_t>(ev->bytes.data() - ws_xml.data());
            in_sheet_data = false;
        }
    }
    if (sheet_data_end == Text::npos) return malformed;

    auto emit_sorted_row = [&](Writer& out, uint32_t dest_row0, const RowSlice* orig) noexcept -> Expected<void> {
        const uint32_t src_rel = perm[dest_row0 - range.row];
        if (!orig) {
            bool any_cell = false;
            for (uint32_t c = 0; c < range.cols; ++c) {
                if (!raw_cells[static_cast<std::size_t>(src_rel) * range.cols + c].empty()) {
                    any_cell = true;
                    break;
                }
            }
            if (!any_cell) return {};
        }
        if (orig && !orig->is_empty) {
            out << orig->open_tag;
        } else if (orig && orig->is_empty) {
            out << orig->open_tag.substr(0, orig->open_tag.size() - 2) << ">";
        } else {
            out << "<row r=\"" << (dest_row0 + 1u) << "\">";
        }
        struct OutsideCell {
            uint32_t col{};
            Text xml;
        };
        Vec<OutsideCell> before_cells(env.memory, Budget::staging);
        Vec<OutsideCell> after_cells(env.memory, Budget::staging);
        if (orig && !orig->is_empty) {
            const Text row_xml = ws_xml.substr(orig->start, orig->end - orig->start);
            opc::XmlPull rp;
            if (auto rr = rp.open(env.memory, row_xml, {.cancel = cancel}); !rr) return std::unexpected(rr.error());
            for (;;) {
                auto re = rp.next();
                if (!re) return std::unexpected(re.error());
                if (re->kind == Kind::Finished) break;
                if (re->kind == Kind::Start && re->depth == 2 && re->local() == "c") {
                    unsigned rr = 0, cc = 0;
                    if (address(re->attr("r"), rr, cc) &&
                        (cc < range.col || cc >= range.col + range.cols)) {
                        auto cop = rp.opaque(*re);
                        if (!cop) return std::unexpected(cop.error());
                        if (cc < range.col) {
                            if (auto pr = before_cells.push(OutsideCell{cc, cop->bytes}); !pr) return std::unexpected(pr.error());
                        } else {
                            if (auto pr = after_cells.push(OutsideCell{cc, cop->bytes}); !pr) return std::unexpected(pr.error());
                        }
                    }
                }
            }
        }
        for (std::size_t i = 0; i < before_cells.size(); ++i) out << before_cells[i].xml;
        for (uint32_t c = 0; c < range.cols; ++c) {
            const Text frag = raw_cells[static_cast<std::size_t>(src_rel) * range.cols + c];
            if (!frag.empty()) {
                write_cell_with_new_ref(out, frag, dest_row0, range.col + c);
            }
        }
        for (std::size_t i = 0; i < after_cells.size(); ++i) out << after_cells[i].xml;
        out << "</row>";
        if (!out.good()) return budget;
        return {};
    };

    Writer out(env);
    std::size_t cursor = 0;
    std::size_t ti = 0;
    uint32_t next_expected = range.row;
    const uint32_t end_row = range.row + range.rows;

    while (ti < target_rows.size()) {
        const auto& tr = target_rows[ti];
        out << ws_xml.substr(cursor, tr.start - cursor);
        while (next_expected < tr.row0) {
            if (auto er = emit_sorted_row(out, next_expected, nullptr); !er) return std::unexpected(er.error());
            ++next_expected;
        }
        if (auto er = emit_sorted_row(out, tr.row0, &tr); !er) return std::unexpected(er.error());
        next_expected = tr.row0 + 1u;
        cursor = tr.end;
        ++ti;
    }
    const std::size_t tail_insert = (first_after_range_start != Text::npos)
                                        ? first_after_range_start
                                        : sheet_data_end;
    if (next_expected < end_row) {
        out << ws_xml.substr(cursor, tail_insert - cursor);
        while (next_expected < end_row) {
            if (auto er = emit_sorted_row(out, next_expected, nullptr); !er) return std::unexpected(er.error());
            ++next_expected;
        }
        cursor = tail_insert;
    }
    out << ws_xml.substr(cursor);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, ws.uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return range.rows;
}

auto Document::add_sheet_data_validation(HybridTxEngine* writer, Text locator,
                                         const SheetDataValidationOptions& opt) noexcept -> Expected<uint32_t> {
    if (!parts_) return invalid;
    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    if (opt.audit) {
        CellRange filter_range{};
        const bool has_filter = opt.has_range && !opt.range.empty();
        if (has_filter && !parse_range(opt.range, filter_range)) return invalid;

        uint32_t invalid_count = 0;
        opc::XmlPull p;
        if (auto r = p.open(env.memory, ws.xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_dv = false;
        Text dv_type, dv_sqref, dv_op, dv_f1, dv_f2;
        bool dv_allow_blank = true;
        int in_formula = 0;
        SlabArena dv_arena(env.memory, Budget::staging);
        String f1_buf(env.memory, Budget::staging);
        String f2_buf(env.memory, Budget::staging);

        auto audit_one = [&]() noexcept -> Expected<void> {
            Text rem = dv_sqref;
            while (!rem.empty()) {
                while (!rem.empty() && (rem.front() == ' ' || rem.front() == '\t')) rem.remove_prefix(1);
                if (rem.empty()) break;
                std::size_t sp = 0;
                while (sp < rem.size() && rem[sp] != ' ' && rem[sp] != '\t') ++sp;
                const Text part_ref = rem.substr(0, sp);
                rem.remove_prefix(sp);

                CellRange rng{};
                if (!parse_range(part_ref, rng)) continue;
                if (has_filter) {
                    const bool overlap = !(rng.row + rng.rows <= filter_range.row ||
                                           filter_range.row + filter_range.rows <= rng.row ||
                                           rng.col + rng.cols <= filter_range.col ||
                                           filter_range.col + filter_range.cols <= rng.col);
                    if (!overlap) continue;
                }
                RangeData data(env);
                if (auto rr = read_range(locator, part_ref, data, false); !rr) {
                    if (rr.error() == InternalError::BudgetExceeded ||
                        rr.error() == InternalError::Cancelled ||
                        rr.error() == InternalError::SecurityLimit) {
                        return std::unexpected(rr.error());
                    }
                    continue;
                }

                Vec<Text> list_vals(env.memory, Budget::staging);
                RangeData list_ref_data(env);
                SlabArena list_arena(env.memory, Budget::staging);
                if (dv_type == "list") {
                    Text f1 = dv_f1;
                    if (f1.size() >= 2 && f1.front() == '"' && f1.back() == '"') {
                        f1 = f1.substr(1, f1.size() - 2);
                        while (!f1.empty()) {
                            const auto comma = f1.find(',');
                            Text item = (comma == Text::npos) ? f1 : f1.substr(0, comma);
                            while (!item.empty() && item.front() == ' ') item.remove_prefix(1);
                            while (!item.empty() && item.back() == ' ') item.remove_suffix(1);
                            if (!list_vals.push(item)) return budget;
                            if (comma == Text::npos) break;
                            f1.remove_prefix(comma + 1);
                        }
                    } else if (!f1.empty()) {
                        if (f1.front() == '=') f1.remove_prefix(1);
                        Text ref_sheet = locator;
                        Text ref_rng = f1;
                        const auto bang = f1.find('!');
                        if (bang != Text::npos) {
                            ref_sheet = f1.substr(0, bang);
                            if (ref_sheet.size() >= 2 && ref_sheet.front() == '\'' && ref_sheet.back() == '\'') {
                                ref_sheet = ref_sheet.substr(1, ref_sheet.size() - 2);
                            }
                            ref_rng = f1.substr(bang + 1);
                        }
                        Writer clean(env);
                        for (std::size_t i = 0; i < ref_rng.size(); ++i) {
                            if (ref_rng[i] != '$') clean << ref_rng.substr(i, 1);
                        }
                        if (clean.good() && read_range(ref_sheet, clean.text(), list_ref_data, false)) {
                            char nb[64];
                            for (std::size_t i = 0; i < list_ref_data.cells.size(); ++i) {
                                if (list_ref_data.cells[i].kind == kCellBlank) continue;
                                const Text t = format_cell_text(list_ref_data.cells[i], nb);
                                if (auto kt = keep(list_arena, t); kt) (void)list_vals.push(*kt);
                            }
                        }
                    }
                }

                double f1_num = 0.0, f2_num = 0.0;
                const bool has_f1_num = parse_double_strict(dv_f1, f1_num);
                const bool has_f2_num = parse_double_strict(dv_f2, f2_num);

                char nb[64];
                for (std::size_t i = 0; i < data.cells.size(); ++i) {
                    const Cell& cell = data.cells[i];
                    if (cell.kind == kCellBlank) {
                        if (!dv_allow_blank) ++invalid_count;
                        continue;
                    }
                    bool ok = true;
                    if (dv_type == "list") {
                        const Text ct = format_cell_text(cell, nb);
                        ok = false;
                        for (std::size_t j = 0; j < list_vals.size(); ++j) {
                            if (eq_ascii(ct, list_vals[j])) { ok = true; break; }
                        }
                    } else if (dv_type == "whole" || dv_type == "decimal" || dv_type == "date" || dv_type == "time") {
                        double cv = 0.0;
                        const bool is_num = (cell.kind == kCellNumber) ? ((cv = cell.number), true)
                                                                       : parse_double_strict(format_cell_text(cell, nb), cv);
                        if (!is_num) ok = false;
                        else if (dv_type == "whole" && std::floor(cv) != cv) ok = false;
                        else if (has_f1_num) ok = eval_numeric_dv_op(dv_op, cv, f1_num, has_f2_num, f2_num);
                    } else if (dv_type == "textLength") {
                        const double len = static_cast<double>(format_cell_text(cell, nb).size());
                        if (has_f1_num) ok = eval_numeric_dv_op(dv_op, len, f1_num, has_f2_num, f2_num);
                    }
                    if (!ok) ++invalid_count;
                }
            }
            return {};
        };

        for (;;) {
            auto ev = p.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start) {
                const Text loc = ev->local();
                if (loc == "dataValidation") {
                    in_dv = true;
                    dv_type = ev->attr("type");
                    dv_sqref = ev->attr("sqref");
                    dv_op = ev->attr("operator");
                    const Text ab = ev->attr("allowBlank");
                    dv_allow_blank = ab.empty() || ab == "1" || eq_ascii(ab, "true");
                    f1_buf.truncate(0);
                    f2_buf.truncate(0);
                    dv_f1 = {};
                    dv_f2 = {};
                    if (auto kt = keep(dv_arena, dv_type)) dv_type = *kt;
                    if (auto ks = keep(dv_arena, dv_sqref)) dv_sqref = *ks;
                    if (auto ko = keep(dv_arena, dv_op)) dv_op = *ko;
                } else if (in_dv && loc == "formula1") {
                    in_formula = 1;
                } else if (in_dv && loc == "formula2") {
                    in_formula = 2;
                }
            } else if (ev->kind == Kind::Text && in_formula != 0) {
                if (in_formula == 1) {
                    if (auto r = p.append_text(*ev, f1_buf); !r) return std::unexpected(r.error());
                } else if (in_formula == 2) {
                    if (auto r = p.append_text(*ev, f2_buf); !r) return std::unexpected(r.error());
                }
            } else if (ev->kind == Kind::End) {
                const Text loc = ev->local();
                if (in_dv && loc == "formula1") {
                    dv_f1 = Text(f1_buf.data(), f1_buf.size());
                    in_formula = 0;
                } else if (in_dv && loc == "formula2") {
                    dv_f2 = Text(f2_buf.data(), f2_buf.size());
                    in_formula = 0;
                } else if (in_dv && loc == "dataValidation") {
                    in_dv = false;
                    if (auto r = audit_one(); !r) return std::unexpected(r.error());
                }
            }
        }
        return invalid_count;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    if (!opt.has_range || opt.range.empty()) return invalid;
    CellRange rng{};
    if (!parse_range(opt.range, rng) || !fits(rng)) return invalid;

    const uint8_t kind = opt.has_kind ? opt.kind : uint8_t{0};
    const Text type_name = dv_kind_name(kind);
    if (type_name.empty()) return invalid;
    if (!opt.comparison.empty() && !valid_dv_operator(opt.comparison)) return invalid;

    Writer f1(env);
    if (kind == 0) {
        if (!opt.items.empty()) {
            f1 << "\"";
            for (std::size_t i = 0; i < opt.items.size(); ++i) {
                if (i) f1 << ",";
                f1 << opt.items[i];
            }
            f1 << "\"";
        } else if (!opt.list_range.empty()) {
            f1 << opt.list_range;
        } else if (!opt.formula1.empty()) {
            f1 << opt.formula1;
        } else {
            return invalid;
        }
    } else {
        if (opt.formula1.empty()) return invalid;
        f1 << opt.formula1;
    }
    if (!f1.good()) return budget;

    Writer dv(env);
    dv << "<dataValidation type=\"" << type_name << "\"";
    if (!opt.comparison.empty() && kind != 0 && kind != 6) {
        dv << " operator=\"" << opt.comparison << "\"";
    }
    dv << " allowBlank=\"" << (opt.allow_blank ? "1" : "0") << "\"";
    if (!opt.show_dropdown) dv << " showDropDown=\"1\"";
    if (!opt.input_title.empty() || !opt.input_message.empty()) {
        dv << " showInputMessage=\"1\"";
        if (!opt.input_title.empty()) {
            dv << " promptTitle=\"";
            write_xml_escaped(dv, opt.input_title);
            dv << "\"";
        }
        if (!opt.input_message.empty()) {
            dv << " prompt=\"";
            write_xml_escaped(dv, opt.input_message);
            dv << "\"";
        }
    }
    if (!opt.error_title.empty() || !opt.error_message.empty()) {
        dv << " showErrorMessage=\"1\"";
        if (!opt.error_title.empty()) {
            dv << " errorTitle=\"";
            write_xml_escaped(dv, opt.error_title);
            dv << "\"";
        }
        if (!opt.error_message.empty()) {
            dv << " error=\"";
            write_xml_escaped(dv, opt.error_message);
            dv << "\"";
        }
    }
    dv << " sqref=\"";
    write_range_ref(dv, rng);
    dv << "\"><formula1>";
    write_xml_escaped(dv, f1.text());
    dv << "</formula1>";
    if (!opt.formula2.empty()) {
        dv << "<formula2>";
        write_xml_escaped(dv, opt.formula2);
        dv << "</formula2>";
    }
    dv << "</dataValidation>";
    if (!dv.good()) return budget;

    const Text ws_xml = ws.xml;
    const Span existing = find_ws_child(env, ws_xml, "dataValidations", cancel);
    Writer out(env);
    if (existing.start != Text::npos) {
        const Text block = ws_xml.substr(existing.start, existing.end - existing.start);
        opc::XmlPull p;
        if (auto r = p.open(env.memory, block, {.cancel = cancel}); !r) return std::unexpected(r.error());
        uint32_t count = 0;
        std::size_t body_start = 0;
        std::size_t body_end = 0;
        for (;;) {
            auto ev = p.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start) {
                if (ev->depth == 1) {
                    if (ev->bytes.ends_with("/>")) {
                        body_start = 0;
                        body_end = 0;
                    } else {
                        body_start = static_cast<std::size_t>(ev->bytes.data() - block.data()) + ev->bytes.size();
                    }
                } else if (ev->depth == 2 && ev->local() == "dataValidation") {
                    ++count;
                }
            } else if (ev->kind == Kind::End && ev->depth == 1 && body_start > 0) {
                body_end = static_cast<std::size_t>(ev->bytes.data() - block.data());
            }
        }
        out << ws_xml.substr(0, existing.start) << "<dataValidations count=\"" << (count + 1u) << "\">";
        if (body_end > body_start) out << block.substr(body_start, body_end - body_start);
        out << dv.text() << "</dataValidations>" << ws_xml.substr(existing.end);
    } else {
        static constexpr Text kAfterDV[] = {
            "hyperlinks", "printOptions", "pageMargins", "pageSetup", "headerFooter",
            "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors",
            "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF",
            "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"
        };
        const std::size_t pos = find_ws_insert_before(env, ws_xml, kAfterDV, cancel);
        if (pos == Text::npos) return malformed;
        out << ws_xml.substr(0, pos) << "<dataValidations count=\"1\">" << dv.text()
            << "</dataValidations>" << ws_xml.substr(pos);
    }
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, ws.uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::add_sheet_conditional_format(HybridTxEngine* writer, Text locator,
                                            const SheetConditionalFormatOptions& opt) noexcept -> Expected<uint32_t> {
    if (!parts_) return invalid;
    CellRange rng{};
    if (!parse_range(opt.range, rng) || !fits(rng)) return invalid;
    const Text kind = opt.kind.empty() ? Text("cellIs") : opt.kind;
    if (!valid_cf_kind(kind)) return invalid;
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    const bool need_dxf = !opt.fill.empty() || opt.has_color || opt.has_bold || opt.has_italic;
    uint32_t dxf_id = 0;
    if (need_dxf) {
        if (auto r = append_dxf(*this, writer, opt, dxf_id); !r) return std::unexpected(r.error());
    }

    const Text ws_xml = ws.xml;
    int32_t max_priority = 0;
    {
        opc::XmlPull p;
        if (p.open(env.memory, ws_xml, {.cancel = cancel})) {
            for (;;) {
                auto ev = p.next();
                if (!ev || ev->kind == Kind::Finished) break;
                if (ev->kind == Kind::Start && ev->local() == "cfRule") {
                    unsigned pr = 0;
                    if (number(ev->attr("priority"), pr) && static_cast<int32_t>(pr) > max_priority) {
                        max_priority = static_cast<int32_t>(pr);
                    }
                }
            }
        }
    }
    const int32_t priority = max_priority + 1;

    Writer cf(env);
    cf << "<conditionalFormatting sqref=\"";
    write_range_ref(cf, rng);
    cf << "\"><cfRule type=\"" << kind << "\"";
    if (need_dxf) cf << " dxfId=\"" << dxf_id << "\"";
    cf << " priority=\"" << priority << "\"";
    if (!opt.comparison.empty() && (kind == "cellIs" || kind == "containsText" ||
                                    kind == "notContainsText" || kind == "beginsWith" || kind == "endsWith")) {
        cf << " operator=\"" << opt.comparison << "\"";
    }
    if ((kind == "containsText" || kind == "notContainsText" || kind == "beginsWith" || kind == "endsWith") &&
        !opt.formula1.empty()) {
        cf << " text=\"";
        write_xml_escaped(cf, opt.formula1);
        cf << "\"";
    }
    if (kind == "top10") {
        cf << " rank=\"" << (opt.formula1.empty() ? Text("10") : opt.formula1) << "\"";
    }

    if (kind == "colorScale") {
        cf << "><colorScale><cfvo type=\"min\"/>";
        if (opt.has_mid_color) cf << "<cfvo type=\"percentile\" val=\"50\"/>";
        cf << "<cfvo type=\"max\"/>";
        char b1[9], b2[9], b3[9];
        cf << "<color rgb=\"" << (opt.has_min_color ? format_argb_from_rgba8(opt.min_color_rgba8, b1) : Text("FFF8696B")) << "\"/>";
        if (opt.has_mid_color) {
            cf << "<color rgb=\"" << format_argb_from_rgba8(opt.mid_color_rgba8, b2) << "\"/>";
        }
        cf << "<color rgb=\"" << (opt.has_max_color ? format_argb_from_rgba8(opt.max_color_rgba8, b3) : Text("FF63BE7B")) << "\"/>";
        cf << "</colorScale></cfRule>";
    } else if (kind == "dataBar") {
        cf << "><dataBar";
        if (opt.has_show_value && !opt.show_value) cf << " showValue=\"0\"";
        cf << "><cfvo type=\"min\"/><cfvo type=\"max\"/>";
        char b1[9];
        cf << "<color rgb=\"" << (opt.has_bar_color ? format_argb_from_rgba8(opt.bar_color_rgba8, b1) : Text("FF638EC6")) << "\"/>";
        cf << "</dataBar></cfRule>";
    } else if (kind == "iconSet") {
        const Text iset = opt.icon_set.empty() ? Text("3TrafficLights1") : opt.icon_set;
        const uint32_t n = icon_set_threshold_count(iset);
        cf << "><iconSet iconSet=\"";
        write_xml_escaped(cf, iset);
        cf << "\"";
        if (opt.has_show_value && !opt.show_value) cf << " showValue=\"0\"";
        if (opt.has_reverse && opt.reverse) cf << " reverse=\"1\"";
        cf << ">";
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t pct = (i * 100u) / n;
            cf << "<cfvo type=\"percent\" val=\"" << pct << "\"/>";
        }
        cf << "</iconSet></cfRule>";
    } else if (!opt.formula1.empty() || !opt.formula2.empty()) {
        cf << ">";
        if (!opt.formula1.empty()) {
            cf << "<formula>";
            write_xml_escaped(cf, opt.formula1);
            cf << "</formula>";
        }
        if (!opt.formula2.empty()) {
            cf << "<formula>";
            write_xml_escaped(cf, opt.formula2);
            cf << "</formula>";
        }
        cf << "</cfRule>";
    } else {
        cf << "/>";
    }
    cf << "</conditionalFormatting>";
    if (!cf.good()) return budget;

    static constexpr Text kAfterCF[] = {
        "dataValidations", "hyperlinks", "printOptions", "pageMargins", "pageSetup",
        "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches",
        "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF",
        "drawingHF", "picture", "oleObjects", "controls", "webPublishItems",
        "tableParts", "extLst"
    };
    const std::size_t pos = find_ws_insert_before(env, ws_xml, kAfterCF, cancel);
    if (pos == Text::npos) return malformed;
    Writer out(env);
    out << ws_xml.substr(0, pos) << cf.text() << ws_xml.substr(pos);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, ws.uri, out.text(), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::inspect_sheet_objects(Text locator, std::span<const Text> categories,
                                     SheetInspectObjectsResult& out) const noexcept -> Expected<void> {
    if (!parts_) return invalid;
    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    bool want_tables = categories.empty();
    bool want_af = categories.empty();
    bool want_dv = categories.empty();
    bool want_cf = categories.empty();
    for (Text cat : categories) {
        if (eq_ascii(cat, "tables") || eq_ascii(cat, "table")) want_tables = true;
        else if (eq_ascii(cat, "autofilter") || eq_ascii(cat, "autofilters") || eq_ascii(cat, "filter")) want_af = true;
        else if (eq_ascii(cat, "validations") || eq_ascii(cat, "data_validations") || eq_ascii(cat, "validation")) want_dv = true;
        else if (eq_ascii(cat, "conditional_formats") || eq_ascii(cat, "conditional_formatting") || eq_ascii(cat, "cf")) want_cf = true;
        else if (eq_ascii(cat, "all")) { want_tables = want_af = want_dv = want_cf = true; }
        else return invalid;
    }

    if (auto kt = keep(out.strings, locator); kt) out.sheet_name = *kt;
    else return budget;

    const Text ws_xml = ws.xml;

    if (want_tables) {
        const Text rels_uri = rels_uri_for_part(env, out.strings, ws.uri);
        if (!rels_uri.empty()) {
            if (auto rels_blob = part(rels_uri, cancel); rels_blob) {
                opc::XmlPull rp;
                if (rp.open(env.memory, rels_blob->text(), {.cancel = cancel})) {
                    for (;;) {
                        auto re = rp.next();
                        if (!re || re->kind == Kind::Finished) break;
                        if (re->kind != Kind::Start || re->local() != "Relationship") continue;
                        if (re->attr("Type") != kTableRelType) continue;
                        const Text target = re->attr("Target");
                        const Text tbl_uri = resolve_rel_target(env, out.strings, ws.uri, target);
                        if (tbl_uri.empty()) continue;
                        auto tbl_blob = part(tbl_uri, cancel);
                        if (!tbl_blob) continue;

                        SheetObjectTableInfo info{};
                        info.first_col = static_cast<uint32_t>(out.table_columns.size());
                        opc::XmlPull tp;
                        if (tp.open(env.memory, tbl_blob->text(), {.cancel = cancel})) {
                            for (;;) {
                                auto te = tp.next();
                                if (!te || te->kind == Kind::Finished) break;
                                if (te->kind != Kind::Start) continue;
                                const Text tloc = te->local();
                                if (tloc == "table") {
                                    if (auto k = keep(out.strings, te->attr("name")); k) info.name = *k;
                                    if (auto k = keep(out.strings, te->attr("displayName")); k) info.display_name = *k;
                                    if (auto k = keep(out.strings, te->attr("ref")); k) info.range = *k;
                                    const Text hc = te->attr("headerRowCount");
                                    info.has_header = (hc != "0");
                                    unsigned tc = 0;
                                    if (number(te->attr("totalsRowCount"), tc)) info.totals_row_count = tc;
                                } else if (tloc == "tableColumn") {
                                    if (auto k = keep(out.strings, te->attr("name")); k) {
                                        if (!out.table_columns.push(*k)) return budget;
                                        ++info.col_count;
                                    }
                                } else if (tloc == "tableStyleInfo") {
                                    if (auto k = keep(out.strings, te->attr("name")); k) info.style = *k;
                                }
                            }
                        }
                        if (!out.tables.push(info)) return budget;
                    }
                }
            }
        }
    }

    opc::XmlPull p;
    if (auto r = p.open(env.memory, ws_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_af = false;
    bool in_dv = false;
    int dv_formula_idx = 0;
    SheetObjectValidationInfo cur_dv{};
    String f1_buf(env.memory, Budget::staging);
    String f2_buf(env.memory, Budget::staging);

    bool in_cf = false;
    Text cur_cf_sqref{};
    bool in_cf_rule = false;
    bool in_cf_formula = false;
    SheetObjectCondFormatInfo cur_cf{};
    int cf_formula_count = 0;
    String cf_fbuf(env.memory, Budget::staging);

    for (;;) {
        auto ev = p.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start) {
            const Text loc = ev->local();
            if (want_af && loc == "autoFilter") {
                out.has_autofilter = true;
                if (auto k = keep(out.strings, ev->attr("ref")); k) out.autofilter_range = *k;
                in_af = true;
            } else if (in_af && loc == "filterColumn") {
                if (auto k = keep(out.strings, ev->attr("colId")); k) {
                    if (!out.autofilter_cols.push(*k)) return budget;
                }
            } else if (want_dv && loc == "dataValidation") {
                cur_dv = SheetObjectValidationInfo{};
                if (auto k = keep(out.strings, ev->attr("type")); k) cur_dv.type = *k;
                if (auto k = keep(out.strings, ev->attr("sqref")); k) cur_dv.sqref = *k;
                if (auto k = keep(out.strings, ev->attr("operator")); k) cur_dv.comparison = *k;
                const Text ab = ev->attr("allowBlank");
                cur_dv.allow_blank = ab.empty() || ab == "1" || eq_ascii(ab, "true");
                f1_buf.truncate(0);
                f2_buf.truncate(0);
                in_dv = true;
            } else if (in_dv && loc == "formula1") {
                dv_formula_idx = 1;
            } else if (in_dv && loc == "formula2") {
                dv_formula_idx = 2;
            } else if (want_cf && loc == "conditionalFormatting") {
                if (auto k = keep(out.strings, ev->attr("sqref")); k) cur_cf_sqref = *k;
                in_cf = true;
            } else if (in_cf && loc == "cfRule") {
                cur_cf = SheetObjectCondFormatInfo{};
                cur_cf.sqref = cur_cf_sqref;
                if (auto k = keep(out.strings, ev->attr("type")); k) cur_cf.type = *k;
                if (auto k = keep(out.strings, ev->attr("operator")); k) cur_cf.comparison = *k;
                unsigned pr = 0;
                if (number(ev->attr("priority"), pr)) cur_cf.priority = static_cast<int32_t>(pr);
                unsigned dxf = 0;
                if (number(ev->attr("dxfId"), dxf)) cur_cf.dxf_id = static_cast<int32_t>(dxf);
                cf_formula_count = 0;
                in_cf_rule = true;
            } else if (in_cf_rule && loc == "iconSet") {
                const Text iset = ev->attr("iconSet");
                if (auto k = keep(out.strings, iset.empty() ? Text("3TrafficLights1") : iset); k) {
                    cur_cf.icon_set = *k;
                }
            } else if (in_cf_rule && loc == "formula") {
                in_cf_formula = true;
                cf_fbuf.truncate(0);
            }
        } else if (ev->kind == Kind::Text) {
            if (dv_formula_idx == 1) {
                if (auto r = p.append_text(*ev, f1_buf); !r) return std::unexpected(r.error());
            } else if (dv_formula_idx == 2) {
                if (auto r = p.append_text(*ev, f2_buf); !r) return std::unexpected(r.error());
            } else if (in_cf_formula) {
                if (auto r = p.append_text(*ev, cf_fbuf); !r) return std::unexpected(r.error());
            }
        } else if (ev->kind == Kind::End) {
            const Text loc = ev->local();
            if (in_af && loc == "autoFilter") {
                in_af = false;
            } else if (in_dv && loc == "formula1") {
                if (auto k = keep(out.strings, Text(f1_buf.data(), f1_buf.size())); k) cur_dv.formula1 = *k;
                dv_formula_idx = 0;
            } else if (in_dv && loc == "formula2") {
                if (auto k = keep(out.strings, Text(f2_buf.data(), f2_buf.size())); k) cur_dv.formula2 = *k;
                dv_formula_idx = 0;
            } else if (in_dv && loc == "dataValidation") {
                in_dv = false;
                if (!out.validations.push(cur_dv)) return budget;
            } else if (in_cf_formula && loc == "formula") {
                in_cf_formula = false;
                if (auto k = keep(out.strings, Text(cf_fbuf.data(), cf_fbuf.size())); k) {
                    if (cf_formula_count == 0) cur_cf.formula1 = *k;
                    else if (cf_formula_count == 1) cur_cf.formula2 = *k;
                }
                ++cf_formula_count;
            } else if (in_cf_rule && loc == "cfRule") {
                in_cf_rule = false;
                if (!out.conditional_formats.push(cur_cf)) return budget;
            } else if (in_cf && loc == "conditionalFormatting") {
                in_cf = false;
            }
        }
    }
    return {};
}

} // namespace ox
