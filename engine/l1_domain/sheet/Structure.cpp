/**
 * @file Structure.cpp
 * @brief Worksheet structural operations: row/column insert & delete, outline/hidden state,
 *        dimensions/auto-fit, freeze panes, and layout inspection.
 */

#include "Worksheet.hpp"
#include "../XmlWriter.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox {
namespace {
using namespace sheet;
using Event = opc::Event;
using Kind = Event::Kind;

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

bool spreadsheet_ns(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

bool parse_double(Text s, double& out) noexcept {
    if (s.empty()) return false;
    auto [p, ec] = openxml::numeric::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

void write_col_letters(Writer& out, unsigned col0) noexcept {
    char buf[4];
    unsigned len = 0;
    for (unsigned n = col0 + 1; n; n = (n - 1) / 26) buf[len++] = static_cast<char>('A' + (n - 1) % 26);
    while (len) out << Text(&buf[--len], 1);
}

void write_cell_ref(Writer& out, unsigned row0, unsigned col0) noexcept {
    write_col_letters(out, col0);
    out << (row0 + 1);
}

void write_range_ref(Writer& out, CellRange r) noexcept {
    write_cell_ref(out, r.row, r.col);
    if (r.rows > 1 || r.cols > 1) {
        out << ":";
        write_cell_ref(out, r.row + r.rows - 1, r.col + r.cols - 1);
    }
}

void write_double(Writer& out, double v) noexcept {
    char buf[32];
    const int n = std::snprintf(buf, sizeof(buf), "%.4g", v);
    if (n > 0) out << Text(buf, static_cast<std::size_t>(n));
}

auto set_or_replace_attr(Environment& env, Text tag, Text attr_name, Text new_value,
                         bool remove_attr, String& out) noexcept -> Expected<void> {
    out.clear();
    const std::size_t gt = tag.find('>');
    if (gt == Text::npos) return malformed;
    const bool self_close = gt > 0 && tag[gt - 1] == '/';
    const std::size_t head_end = self_close ? gt - 1 : gt;
    const Text head = tag.substr(0, head_end);

    std::size_t pos = 0;
    while (pos < head.size()) {
        const std::size_t f = head.find(attr_name, pos);
        if (f == Text::npos) break;
        const bool ws_before = f > 0 && (head[f - 1] == ' ' || head[f - 1] == '\t' || head[f - 1] == '\r' || head[f - 1] == '\n');
        const std::size_t eq_pos = f + attr_name.size();
        if (ws_before && eq_pos + 1 < head.size() && head[eq_pos] == '=' &&
            (head[eq_pos + 1] == '"' || head[eq_pos + 1] == '\'')) {
            const char q = head[eq_pos + 1];
            const std::size_t endq = head.find(q, eq_pos + 2);
            if (endq != Text::npos) {
                Writer w(env);
                if (remove_attr) {
                    w << tag.substr(0, f - 1) << tag.substr(endq + 1);
                } else {
                    w << tag.substr(0, eq_pos + 2) << new_value << tag.substr(endq);
                }
                if (!w.good()) return budget;
                if (!out.append(w.text().data(), w.text().size())) return budget;
                return {};
            }
        }
        pos = f + 1;
    }

    if (remove_attr) {
        if (!out.append(tag.data(), tag.size())) return budget;
        return {};
    }
    Writer w(env);
    w << tag.substr(0, head_end) << " " << attr_name << "=\"" << new_value << "\"" << tag.substr(head_end);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

void emit_rewritten_r_attr(Writer& out, Text xml_slice, Text new_r_val) noexcept {
    const std::size_t gt = xml_slice.find('>');
    const Text head = gt == Text::npos ? xml_slice : xml_slice.substr(0, gt);
    std::size_t pos = 0;
    while (pos < head.size()) {
        const std::size_t f = head.find("r=", pos);
        if (f == Text::npos) break;
        if (f > 0 && (head[f - 1] == ' ' || head[f - 1] == '\t' || head[f - 1] == '\r' || head[f - 1] == '\n')) {
            if (f + 2 < head.size() && (head[f + 2] == '"' || head[f + 2] == '\'')) {
                const char q = head[f + 2];
                const std::size_t endq = head.find(q, f + 3);
                if (endq != Text::npos) {
                    out << xml_slice.substr(0, f + 3) << new_r_val << xml_slice.substr(endq);
                    return;
                }
            }
        }
        pos = f + 2;
    }
    out << xml_slice;
}

std::size_t find_ws_insert_pos(Text xml, std::span<const Text> before_tags) noexcept {
    std::size_t best = Text::npos;
    for (Text tag : before_tags) {
        const std::size_t p = xml.find(tag);
        if (p != Text::npos && (best == Text::npos || p < best)) best = p;
    }
    return best;
}

struct ColEntry {
    uint32_t min_col{}; // 1-based
    uint32_t max_col{}; // 1-based
    double width{};
    bool has_width{};
    bool custom_width{};
    bool hidden{};
    bool collapsed{};
    uint32_t outline_level{};
    uint32_t style{};
    bool has_style{};
};

struct ColsBlock {
    std::size_t block_start{Text::npos};
    std::size_t block_end{Text::npos};
    Vec<ColEntry> entries;
    explicit ColsBlock(Environment& env) noexcept : entries(env.memory, Budget::staging) {}
};

auto scan_cols(Environment& env, Text xml, Cancel cancel, ColsBlock& out) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return r;
    bool in_cols = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return {};
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "cols") {
                out.block_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                const bool self_close = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (self_close) out.block_end = out.block_start + e->bytes.size();
                else in_cols = true;
            } else if (in_cols && e->depth == 3 && e->local() == "col") {
                ColEntry ce{};
                unsigned mn = 0, mx = 0;
                if (!number(e->attr("min"), mn) || !number(e->attr("max"), mx) || mn == 0 || mx < mn) continue;
                ce.min_col = mn;
                ce.max_col = mx;
                if (double w = 0.0; parse_double(e->attr("width"), w)) {
                    ce.width = w;
                    ce.has_width = true;
                }
                ce.custom_width = e->attr("customWidth") == "1" || eq_ascii(e->attr("customWidth"), "true");
                ce.hidden = e->attr("hidden") == "1" || eq_ascii(e->attr("hidden"), "true");
                ce.collapsed = e->attr("collapsed") == "1" || eq_ascii(e->attr("collapsed"), "true");
                unsigned ol = 0;
                if (number(e->attr("outlineLevel"), ol)) ce.outline_level = ol;
                unsigned st = 0;
                if (number(e->attr("style"), st)) { ce.style = st; ce.has_style = true; }
                if (auto r = out.entries.push(ce); !r) return r;
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "cols") {
            out.block_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - xml.data());
            in_cols = false;
        }
    }
}

void emit_cols_block(Writer& out, Text p, const Vec<ColEntry>& entries) noexcept {
    if (entries.size() == 0) return;
    out << "<" << p << "cols>";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& c = entries[i];
        if (c.min_col == 0 || c.max_col < c.min_col) continue;
        out << "<" << p << "col min=\"" << c.min_col << "\" max=\"" << c.max_col << "\"";
        if (c.has_width) {
            out << " width=\"";
            write_double(out, c.width);
            out << "\"";
        } else {
            out << " width=\"9.140625\"";
        }
        if (c.custom_width) out << " customWidth=\"1\"";
        if (c.hidden) out << " hidden=\"1\"";
        if (c.collapsed) out << " collapsed=\"1\"";
        if (c.outline_level > 0) out << " outlineLevel=\"" << c.outline_level << "\"";
        if (c.has_style) out << " style=\"" << c.style << "\"";
        out << "/>";
    }
    out << "</" << p << "cols>";
}

auto replace_cols_in_xml(Environment& env, Text ws_xml, Text p, const ColsBlock& cb,
                         const Vec<ColEntry>& updated, String& out_xml) noexcept -> Expected<void> {
    out_xml.clear();
    Writer w(env);
    if (cb.block_start != Text::npos && cb.block_end != Text::npos) {
        w << ws_xml.substr(0, cb.block_start);
        emit_cols_block(w, p, updated);
        w << ws_xml.substr(cb.block_end);
    } else if (updated.size() > 0) {
        constexpr Text kBefore[] = {"<sheetData", "</worksheet>"};
        const std::size_t pos = find_ws_insert_pos(ws_xml, kBefore);
        if (pos == Text::npos) return malformed;
        w << ws_xml.substr(0, pos);
        emit_cols_block(w, p, updated);
        w << ws_xml.substr(pos);
    } else {
        w << ws_xml;
    }
    if (!w.good()) return budget;
    if (!out_xml.append(w.text().data(), w.text().size())) return budget;
    return {};
}

// Apply a mutator to exact column interval [start, end] (1-based) by splitting overlapping ColEntry items.
template <typename Fn>
auto apply_col_interval(Environment& env, const Vec<ColEntry>& src, uint32_t start, uint32_t end,
                        Fn&& fn, Vec<ColEntry>& dst) noexcept -> Expected<void> {
    Vec<ColEntry> tmp(env.memory, Budget::staging);
    // Split any existing entries that overlap [start, end].
    for (std::size_t i = 0; i < src.size(); ++i) {
        const auto& e = src[i];
        if (e.max_col < start || e.min_col > end) {
            if (auto r = tmp.push(e); !r) return r;
            continue;
        }
        if (e.min_col < start) {
            ColEntry left = e;
            left.max_col = start - 1;
            if (auto r = tmp.push(left); !r) return r;
        }
        ColEntry mid = e;
        mid.min_col = (std::max)(e.min_col, start);
        mid.max_col = (std::min)(e.max_col, end);
        fn(mid);
        if (auto r = tmp.push(mid); !r) return r;
        if (e.max_col > end) {
            ColEntry right = e;
            right.min_col = end + 1;
            if (auto r = tmp.push(right); !r) return r;
        }
    }
    // Sort by min_col.
    std::sort(tmp.data(), tmp.data() + tmp.size(),
              [](const ColEntry& a, const ColEntry& b) { return a.min_col < b.min_col; });

    // Fill gaps inside [start, end] with new entries.
    uint32_t cur = start;
    for (std::size_t i = 0; i < tmp.size(); ++i) {
        if (tmp[i].max_col < start) continue;
        if (tmp[i].min_col > end) break;
        if (tmp[i].min_col > cur) {
            ColEntry gap{};
            gap.min_col = cur;
            gap.max_col = tmp[i].min_col - 1;
            fn(gap);
            if (auto r = dst.push(gap); !r) return r;
        }
        cur = (std::max)(cur, tmp[i].max_col + 1);
    }
    if (cur <= end) {
        ColEntry gap{};
        gap.min_col = cur;
        gap.max_col = end;
        fn(gap);
        if (auto r = dst.push(gap); !r) return r;
    }
    for (std::size_t i = 0; i < tmp.size(); ++i) {
        if (auto r = dst.push(tmp[i]); !r) return r;
    }
    std::sort(dst.data(), dst.data() + dst.size(),
              [](const ColEntry& a, const ColEntry& b) { return a.min_col < b.min_col; });
    return {};
}

// Shift or clip a CellRange for row/column insert/delete. Returns false if the range is completely deleted.
bool transform_range_rows(CellRange& cr, uint32_t index0, uint32_t count, bool is_insert) noexcept {
    const uint32_t r0 = cr.row;
    const uint32_t r1 = cr.row + cr.rows - 1;
    if (is_insert) {
        const uint32_t nr0 = (r0 >= index0) ? (r0 + count) : r0;
        const uint32_t nr1 = (r1 >= index0) ? (r1 + count) : r1;
        if (nr1 >= max_rows) return false;
        cr.row = nr0;
        cr.rows = nr1 - nr0 + 1;
        return true;
    }
    const uint32_t del_end = index0 + count - 1;
    if (r1 < index0) return true;
    if (r0 > del_end) {
        cr.row -= count;
        return true;
    }
    if (r0 >= index0 && r1 <= del_end) return false; // Completely removed
    const uint32_t nr0 = (r0 < index0) ? r0 : index0;
    const uint32_t nr1 = (r1 <= del_end) ? (index0 - 1) : (r1 - count);
    if (nr1 < nr0) return false;
    cr.row = nr0;
    cr.rows = nr1 - nr0 + 1;
    return true;
}

bool transform_range_cols(CellRange& cr, uint32_t index0, uint32_t count, bool is_insert) noexcept {
    const uint32_t c0 = cr.col;
    const uint32_t c1 = cr.col + cr.cols - 1;
    if (is_insert) {
        const uint32_t nc0 = (c0 >= index0) ? (c0 + count) : c0;
        const uint32_t nc1 = (c1 >= index0) ? (c1 + count) : c1;
        if (nc1 >= max_cols) return false;
        cr.col = nc0;
        cr.cols = nc1 - nc0 + 1;
        return true;
    }
    const uint32_t del_end = index0 + count - 1;
    if (c1 < index0) return true;
    if (c0 > del_end) {
        cr.col -= count;
        return true;
    }
    if (c0 >= index0 && c1 <= del_end) return false;
    const uint32_t nc0 = (c0 < index0) ? c0 : index0;
    const uint32_t nc1 = (c1 <= del_end) ? (index0 - 1) : (c1 - count);
    if (nc1 < nc0) return false;
    cr.col = nc0;
    cr.cols = nc1 - nc0 + 1;
    return true;
}

// Rewrite <dimension>, <mergeCells>, and <hyperlinks> in ws_xml after a row or column shift.
auto rewrite_aux_refs(Environment& env, Text ws_xml, Text p, bool is_row, bool is_insert,
                      uint32_t index0, uint32_t count, Cancel cancel, String& out_xml) noexcept -> Expected<void> {
    out_xml.clear();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;

    struct LinkEntry { Text raw; CellRange new_ref; };
    std::size_t dim_start = Text::npos, dim_end = Text::npos;
    CellRange dim_cr{};
    bool has_dim = false;
    std::size_t mc_start = Text::npos, mc_end = Text::npos;
    Vec<CellRange> merges(env.memory, Budget::staging);
    std::size_t hl_start = Text::npos, hl_end = Text::npos;
    Vec<LinkEntry> links(env.memory, Budget::staging);

    bool in_mc = false, in_hl = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "dimension" && dim_start == Text::npos) {
                dim_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                dim_end = dim_start + e->bytes.size();
                has_dim = parse_range(e->attr("ref"), dim_cr);
            } else if (e->depth == 2 && e->local() == "mergeCells") {
                mc_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                in_mc = true;
            } else if (in_mc && e->depth == 3 && e->local() == "mergeCell") {
                CellRange cr{};
                if (parse_range(e->attr("ref"), cr)) {
                    const bool keep_m = is_row ? transform_range_rows(cr, index0, count, is_insert)
                                               : transform_range_cols(cr, index0, count, is_insert);
                    if (keep_m && (cr.rows > 1 || cr.cols > 1)) {
                        if (auto r = merges.push(cr); !r) return r;
                    }
                }
            } else if (e->depth == 2 && e->local() == "hyperlinks") {
                hl_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                in_hl = true;
            } else if (in_hl && e->depth == 3 && e->local() == "hyperlink") {
                CellRange cr{};
                if (parse_range(e->attr("ref"), cr)) {
                    const bool keep_h = is_row ? transform_range_rows(cr, index0, count, is_insert)
                                               : transform_range_cols(cr, index0, count, is_insert);
                    if (keep_h) {
                        if (auto r = links.push(LinkEntry{e->bytes, cr}); !r) return r;
                    }
                }
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "mergeCells") {
                mc_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                in_mc = false;
            } else if (e->depth == 2 && e->local() == "hyperlinks") {
                hl_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                in_hl = false;
            }
        }
    }

    // Apply replacements in ascending offset order.
    struct Patch { std::size_t start, end; int kind; }; // 0=dim, 1=mc, 2=hl
    Patch patches[3];
    std::size_t pcount = 0;
    if (dim_start != Text::npos && has_dim) patches[pcount++] = {dim_start, dim_end, 0};
    if (mc_start != Text::npos && mc_end != Text::npos) patches[pcount++] = {mc_start, mc_end, 1};
    if (hl_start != Text::npos && hl_end != Text::npos) patches[pcount++] = {hl_start, hl_end, 2};
    std::sort(patches, patches + pcount, [](const Patch& a, const Patch& b) { return a.start < b.start; });

    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < pcount; ++i) {
        w << ws_xml.substr(cursor, patches[i].start - cursor);
        if (patches[i].kind == 0) {
            CellRange dcr = dim_cr;
            if (is_row ? transform_range_rows(dcr, index0, count, is_insert)
                       : transform_range_cols(dcr, index0, count, is_insert)) {
                w << "<" << p << "dimension ref=\"";
                write_range_ref(w, dcr);
                w << "\"/>";
            }
        } else if (patches[i].kind == 1) {
            if (merges.size() > 0) {
                w << "<" << p << "mergeCells count=\"" << merges.size() << "\">";
                for (std::size_t m = 0; m < merges.size(); ++m) {
                    w << "<" << p << "mergeCell ref=\"";
                    write_range_ref(w, merges[m]);
                    w << "\"/>";
                }
                w << "</" << p << "mergeCells>";
            }
        } else if (patches[i].kind == 2) {
            if (links.size() > 0) {
                w << "<" << p << "hyperlinks>";
                for (std::size_t k = 0; k < links.size(); ++k) {
                    Writer rw(env);
                    write_range_ref(rw, links[k].new_ref);
                    String upd(env.memory, Budget::staging);
                    if (rw.good() && set_or_replace_attr(env, links[k].raw, "ref", rw.text(), false, upd)) {
                        w << Text(upd.data(), upd.size());
                    }
                }
                w << "</" << p << "hyperlinks>";
            }
        }
        cursor = patches[i].end;
    }
    w << ws_xml.substr(cursor);
    if (!w.good()) return budget;
    if (!out_xml.append(w.text().data(), w.text().size())) return budget;
    return {};
}

bool is_alpha_s(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_digit_s(char c) noexcept { return c >= '0' && c <= '9'; }
bool is_ident_s(char c) noexcept {
    return is_alpha_s(c) || is_digit_s(c) || c == '_' || c == '.' || static_cast<unsigned char>(c) >= 128;
}

bool parse_a1_ref_s(Text f, std::size_t pos, unsigned& out_row, unsigned& out_col,
                    bool& fixed_row, bool& fixed_col, std::size_t& out_end) noexcept {
    std::size_t j = pos;
    fixed_col = (j < f.size() && f[j] == '$');
    if (fixed_col) ++j;
    const std::size_t col_start = j;
    while (j < f.size() && is_alpha_s(f[j]) && j - col_start < 3) ++j;
    const std::size_t col_end = j;
    if (col_end == col_start) return false;
    fixed_row = (j < f.size() && f[j] == '$');
    if (fixed_row) ++j;
    const std::size_t row_start = j;
    while (j < f.size() && is_digit_s(f[j]) && j - row_start < 7) ++j;
    const std::size_t row_end = j;
    if (row_end == row_start) return false;
    char ref[12];
    const std::size_t clen = col_end - col_start;
    const std::size_t rlen = row_end - row_start;
    if (clen + rlen > sizeof(ref)) return false;
    std::memcpy(ref, f.data() + col_start, clen);
    std::memcpy(ref + clen, f.data() + row_start, rlen);
    if (!address({ref, clen + rlen}, out_row, out_col)) return false;
    out_end = row_end;
    return true;
}

void write_ref_flags(Writer& out, unsigned row0, unsigned col0, bool fixed_row, bool fixed_col) noexcept {
    if (fixed_col) out << "$";
    write_col_letters(out, col0);
    if (fixed_row) out << "$";
    out << (row0 + 1);
}

auto shift_formula_refs(Environment& env, Text expr, Text target_sheet, bool on_target_sheet,
                        bool is_row, bool is_insert, uint32_t index0, uint32_t count,
                        String& out, bool& changed) noexcept -> Expected<void> {
    out.clear();
    changed = false;
    Writer w(env);
    String unquoted(env.memory, Budget::staging);
    std::size_t emit_from = 0;

    for (std::size_t i = 0; i < expr.size();) {
        const char ch = expr[i];
        if (ch == '"') {
            ++i;
            while (i < expr.size()) {
                if (expr[i] == '"') {
                    ++i;
                    if (i < expr.size() && expr[i] == '"') { ++i; continue; }
                    break;
                }
                ++i;
            }
            continue;
        }
        if (ch == '[') {
            const auto close = expr.find(']', i + 1);
            if (close == Text::npos) break;
            i = close + 1;
            continue;
        }

        bool has_qual = false;
        bool qual_matches = false;
        std::size_t ref_pos = i;
        if (ch == '\'') {
            unquoted.clear();
            std::size_t j = i + 1;
            bool closed = false;
            while (j < expr.size()) {
                if (expr[j] == '\'') {
                    if (j + 1 < expr.size() && expr[j + 1] == '\'') {
                        if (!unquoted.push('\'')) return budget;
                        j += 2;
                        continue;
                    }
                    ++j;
                    closed = true;
                    break;
                }
                if (!unquoted.push(expr[j++])) return budget;
            }
            if (!closed || j >= expr.size() || expr[j] != '!') {
                i = closed ? j : expr.size();
                continue;
            }
            has_qual = true;
            qual_matches = !target_sheet.empty() && eq_ascii(Text(unquoted.data(), unquoted.size()), target_sheet);
            ref_pos = j + 1;
        } else if ((i == 0 || !is_ident_s(expr[i - 1])) &&
                   (is_alpha_s(ch) || ch == '_' || static_cast<unsigned char>(ch) >= 128)) {
            std::size_t j = i;
            while (j < expr.size() && is_ident_s(expr[j])) ++j;
            if (j < expr.size() && expr[j] == '!') {
                has_qual = true;
                qual_matches = !target_sheet.empty() && eq_ascii(expr.substr(i, j - i), target_sheet);
                ref_pos = j + 1;
            }
        }

        const bool targets_sheet = has_qual ? qual_matches : on_target_sheet;
        if (!has_qual && !((i == 0 || !is_ident_s(expr[i - 1])) && (ch == '$' || is_alpha_s(ch)))) {
            ++i;
            continue;
        }

        unsigned r1 = 0, c1 = 0;
        bool fr1 = false, fc1 = false;
        std::size_t end1 = 0;
        if (!parse_a1_ref_s(expr, ref_pos, r1, c1, fr1, fc1, end1) ||
            (end1 < expr.size() && (is_ident_s(expr[end1]) || expr[end1] == '(' || expr[end1] == '!'))) {
            i = has_qual ? ref_pos : (i + 1);
            continue;
        }

        if (end1 < expr.size() && expr[end1] == ':') {
            unsigned r2 = 0, c2 = 0;
            bool fr2 = false, fc2 = false;
            std::size_t end2 = 0;
            if (parse_a1_ref_s(expr, end1 + 1, r2, c2, fr2, fc2, end2) &&
                (end2 >= expr.size() || (!is_ident_s(expr[end2]) && expr[end2] != '(' && expr[end2] != '!'))) {
                if (targets_sheet) {
                    const unsigned lr0 = std::min(r1, r2), lr1 = std::max(r1, r2);
                    const unsigned lc0 = std::min(c1, c2), lc1 = std::max(c1, c2);
                    CellRange cr{lr0, lc0, lr1 - lr0 + 1, lc1 - lc0 + 1};
                    const CellRange orig = cr;
                    const bool keep_r = is_row ? transform_range_rows(cr, index0, count, is_insert)
                                               : transform_range_cols(cr, index0, count, is_insert);
                    if (!keep_r) {
                        w << expr.substr(emit_from, ref_pos - emit_from) << "#REF!";
                        emit_from = end2;
                        changed = true;
                    } else if (cr.row != orig.row || cr.col != orig.col || cr.rows != orig.rows || cr.cols != orig.cols) {
                        w << expr.substr(emit_from, ref_pos - emit_from);
                        write_ref_flags(w, cr.row, cr.col, fr1, fc1);
                        w << ":";
                        write_ref_flags(w, cr.row + cr.rows - 1, cr.col + cr.cols - 1, fr2, fc2);
                        emit_from = end2;
                        changed = true;
                    }
                }
                i = end2;
                continue;
            }
        }

        if (targets_sheet) {
            CellRange cr{r1, c1, 1, 1};
            const bool keep_c = is_row ? transform_range_rows(cr, index0, count, is_insert)
                                       : transform_range_cols(cr, index0, count, is_insert);
            if (!keep_c) {
                w << expr.substr(emit_from, ref_pos - emit_from) << "#REF!";
                emit_from = end1;
                changed = true;
            } else if (cr.row != r1 || cr.col != c1) {
                w << expr.substr(emit_from, ref_pos - emit_from);
                write_ref_flags(w, cr.row, cr.col, fr1, fc1);
                emit_from = end1;
                changed = true;
            }
        }
        i = end1;
    }

    if (!changed) return {};
    w << expr.substr(emit_from);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto rewrite_sheet_formulas_for_shift(Environment& env, Text ws_xml, Text target_sheet, bool on_target_sheet,
                                      bool is_row, bool is_insert, uint32_t index0, uint32_t count,
                                      Cancel cancel, String& out_xml, bool& changed) noexcept -> Expected<void> {
    out_xml.clear();
    changed = false;
    if (!ws_xml.contains("<f") && !ws_xml.contains(":f")) return {};

    struct Patch {
        std::size_t c_start, c_open_end, c_end;
        std::size_t f_open_end, f_close_start;
        std::size_t v_start, v_end;
        bool has_v;
        Text new_formula;
    };
    SlabArena arena(env.memory, Budget::staging);
    Vec<Patch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;
    bool in_cell = false, in_f = false, in_v = false, has_f = false;
    std::size_t c_start = 0, c_open_end = 0, f_open_end = 0, f_close_start = 0;
    std::size_t v_start = Text::npos, v_end = Text::npos;
    String fbuf(env.memory, Budget::staging);
    String new_f(env.memory, Budget::staging);

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 4 && e->local() == "c") {
                c_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                c_open_end = c_start + e->bytes.size();
                f_open_end = f_close_start = 0;
                v_start = v_end = Text::npos;
                has_f = false;
                fbuf.clear();
                in_cell = true;
            } else if (in_cell && e->depth == 5) {
                if (e->local() == "f") {
                    const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                    if (!sc) {
                        f_open_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                        has_f = true;
                        in_f = true;
                    }
                } else if (e->local() == "v") {
                    v_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                    const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                    if (sc) v_end = v_start + e->bytes.size();
                    else in_v = true;
                }
            }
        } else if (e->kind == Kind::Text && in_f) {
            if (auto r = pull.append_text(*e, fbuf); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (in_f && e->depth == 5) {
                f_close_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                in_f = false;
            } else if (in_v && e->depth == 5) {
                v_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                in_v = false;
            } else if (in_cell && e->depth == 4) {
                if (has_f) {
                    bool fc = false;
                    if (auto r = shift_formula_refs(env, Text(fbuf.data(), fbuf.size()), target_sheet,
                                                    on_target_sheet, is_row, is_insert, index0, count,
                                                    new_f, fc); !r) return r;
                    if (fc) {
                        auto saved = keep(arena, Text(new_f.data(), new_f.size()));
                        if (!saved) return std::unexpected(saved.error());
                        const std::size_t c_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                        const bool has_v = (v_start != Text::npos && v_end != Text::npos);
                        if (!patches.push({c_start, c_open_end, c_end, f_open_end, f_close_start,
                                           v_start, v_end, has_v, *saved})) return budget;
                    }
                }
                in_cell = false;
                has_f = false;
            }
        }
    }

    if (patches.size() == 0) return {};
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        const auto& p = patches[i];
        out << ws_xml.substr(cursor, p.c_start - cursor);
        const Text open = ws_xml.substr(p.c_start, p.c_open_end - p.c_start);
        if (p.has_v) {
            const std::size_t gt = open.find('>');
            const Text head = gt == Text::npos ? open : open.substr(0, gt);
            bool stripped = false;
            std::size_t pos = head.find_first_of(" \t\r\n");
            while (pos != Text::npos && pos < head.size()) {
                const auto key = head.find_first_not_of(" \t\r\n", pos);
                if (key == Text::npos || head[key] == '/') break;
                const auto split = head.find_first_of("= \t\r\n", key);
                if (split == Text::npos) break;
                const auto q = head.find_first_of("\"'", split);
                if (q == Text::npos) break;
                const auto endq = head.find(head[q], q + 1);
                if (endq == Text::npos) break;
                if (head.substr(key, split - key) == "t") {
                    out << open.substr(0, pos) << open.substr(endq + 1);
                    stripped = true;
                    break;
                }
                pos = endq + 1;
            }
            if (!stripped) out << open;
        } else {
            out << open;
        }
        if (p.has_v && p.v_start < p.f_open_end) {
            out << ws_xml.substr(p.c_open_end, p.v_start - p.c_open_end)
                << ws_xml.substr(p.v_end, p.f_open_end - p.v_end);
            out.escape(p.new_formula);
            out << ws_xml.substr(p.f_close_start, p.c_end - p.f_close_start);
        } else if (p.has_v) {
            out << ws_xml.substr(p.c_open_end, p.f_open_end - p.c_open_end);
            out.escape(p.new_formula);
            out << ws_xml.substr(p.f_close_start, p.v_start - p.f_close_start)
                << ws_xml.substr(p.v_end, p.c_end - p.v_end);
        } else {
            out << ws_xml.substr(p.c_open_end, p.f_open_end - p.c_open_end);
            out.escape(p.new_formula);
            out << ws_xml.substr(p.f_close_start, p.c_end - p.f_close_start);
        }
        cursor = p.c_end;
    }
    out << ws_xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    changed = true;
    return {};
}

auto rewrite_defined_names_for_shift(Environment& env, Text wb_xml, Text target_sheet, uint32_t target_idx,
                                     bool is_row, bool is_insert, uint32_t index0, uint32_t count,
                                     Cancel cancel, String& out_xml, bool& changed) noexcept -> Expected<void> {
    out_xml.clear();
    changed = false;
    if (!wb_xml.contains("definedName")) return {};
    struct Patch { std::size_t open_end, close_start; Text replacement; };
    SlabArena arena(env.memory, Budget::staging);
    Vec<Patch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {.cancel = cancel}); !r) return r;
    bool in_dns = false, in_dn = false, has_local = false;
    unsigned local_id = 0;
    std::size_t open_end = 0;
    String buf(env.memory, Budget::staging);
    String new_f(env.memory, Budget::staging);
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "definedNames") in_dns = true;
            else if (in_dns && e->depth == 3 && e->local() == "definedName") {
                const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (!sc) {
                    const Text ls = e->attr("localSheetId");
                    has_local = !ls.empty() && number(ls, local_id);
                    open_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
                    buf.clear();
                    in_dn = true;
                }
            }
        } else if (e->kind == Kind::Text && in_dn) {
            if (auto r = pull.append_text(*e, buf); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 3 && in_dn) {
                const std::size_t close_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                const bool on_target = has_local && local_id == target_idx;
                bool fc = false;
                if (auto r = shift_formula_refs(env, Text(buf.data(), buf.size()), target_sheet,
                                                on_target, is_row, is_insert, index0, count,
                                                new_f, fc); !r) return r;
                if (fc) {
                    auto saved = keep(arena, Text(new_f.data(), new_f.size()));
                    if (!saved) return std::unexpected(saved.error());
                    if (!patches.push({open_end, close_start, *saved})) return budget;
                }
                in_dn = false;
            } else if (e->depth == 2 && e->local() == "definedNames") {
                in_dns = false;
            }
        }
    }
    if (patches.size() == 0) return {};
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        out << wb_xml.substr(cursor, patches[i].open_end - cursor);
        out.escape(patches[i].replacement);
        cursor = patches[i].close_start;
    }
    out << wb_xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    changed = true;
    return {};
}

auto apply_shift_cross_sheet(Document& doc, HybridTxEngine* writer, Text target_uri,
                             bool is_row, bool is_insert, uint32_t index0, uint32_t count,
                             Text target_xml, Cancel cancel) noexcept -> Expected<void> {
    String target_name_buf(doc.env.memory, Budget::staging);
    uint32_t target_idx = 0;
    if (doc.packaged()) {
        auto found = resolve_sheet_name_by_uri(doc, target_uri, target_name_buf, target_idx, cancel);
        if (!found) return std::unexpected(found.error());
    }
    const Text target_name(target_name_buf.data(), target_name_buf.size());

    String updated_target(doc.env.memory, Budget::staging);
    bool target_changed = false;
    if (auto r = rewrite_sheet_formulas_for_shift(doc.env, target_xml, target_name, true,
                                                  is_row, is_insert, index0, count, cancel,
                                                  updated_target, target_changed); !r) return r;
    const Text final_target = target_changed ? Text(updated_target.data(), updated_target.size()) : target_xml;

    struct Pending { Text uri; Text xml; };
    SlabArena pending_arena(doc.env.memory, Budget::staging);
    Vec<Pending> pendings(doc.env.memory, Budget::staging);
    if (doc.packaged() && !target_name.empty()) {
        if (auto rels = doc.part("xl/_rels/workbook.xml.rels", cancel)) {
            opc::XmlPull lpull;
            if (auto r = lpull.open(doc.env.memory, rels->text(), {.cancel = cancel}); !r) return r;
            for (;;) {
                auto e = lpull.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" ||
                    e->ns() != "http://schemas.openxmlformats.org/package/2006/relationships") continue;
                if (e->attr("TargetMode") == "External" || !e->attr("Type").ends_with("/worksheet")) continue;
                Text t = e->attr("Target");
                if (t.empty()) continue;
                String norm(doc.env.memory, Budget::staging);
                Text base = "xl/";
                if (t.starts_with('/')) { base = {}; t.remove_prefix(1); }
                else if (t.starts_with("../")) { base = {}; t.remove_prefix(3); }
                else if (t.starts_with("./")) t.remove_prefix(2);
                if ((!base.empty() && !norm.append(base.data(), base.size())) || !norm.append(t.data(), t.size()))
                    return budget;
                const Text ws_uri(norm.data(), norm.size());
                if (ws_uri == target_uri) continue;
                auto other_blob = doc.part(ws_uri, cancel);
                if (!other_blob) continue;
                String out_ws(doc.env.memory, Budget::staging);
                bool ch = false;
                if (auto r = rewrite_sheet_formulas_for_shift(doc.env, other_blob->text(), target_name, false,
                                                              is_row, is_insert, index0, count, cancel,
                                                              out_ws, ch); !r) return r;
                if (ch) {
                    auto ku = keep(pending_arena, ws_uri);
                    auto kx = keep(pending_arena, Text(out_ws.data(), out_ws.size()));
                    if (!ku || !kx) return budget;
                    if (!pendings.push({*ku, *kx})) return budget;
                }
            }
        }
        if (auto wb_blob = doc.part("xl/workbook.xml", cancel)) {
            String out_wb(doc.env.memory, Budget::staging);
            bool ch = false;
            if (auto r = rewrite_defined_names_for_shift(doc.env, wb_blob->text(), target_name, target_idx,
                                                         is_row, is_insert, index0, count, cancel,
                                                         out_wb, ch); !r) return r;
            if (ch) {
                auto kx = keep(pending_arena, Text(out_wb.data(), out_wb.size()));
                if (!kx) return budget;
                if (!pendings.push({"xl/workbook.xml", *kx})) return budget;
            }
        }
    }

    if (!doc.packaged()) return {};
    if (auto r = doc.write_xml(writer, target_uri, final_target, cancel); !r) return r;
    for (std::size_t i = 0; i < pendings.size(); ++i) {
        if (auto r = doc.write_xml(writer, pendings[i].uri, pendings[i].xml, cancel); !r) return r;
    }
    return {};
}

auto update_outline_pr(Environment& env, Text ws_xml, Text p,
                       bool has_sb, bool sb, bool has_sr, bool sr,
                       String& out_xml) noexcept -> Expected<void> {
    out_xml.clear();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {}); !r) return r;
    std::size_t ws_open_end = Text::npos;
    std::size_t spr_start = Text::npos, spr_open_end = Text::npos, spr_end = Text::npos;
    bool spr_self_closing = false;
    std::size_t opr_start = Text::npos, opr_end = Text::npos;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 1 && e->local() == "worksheet") {
                ws_open_end = static_cast<std::size_t>(e->bytes.data() - ws_xml.data()) + e->bytes.size();
            } else if (e->depth == 2 && e->local() == "sheetPr") {
                spr_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                spr_open_end = spr_start + e->bytes.size();
                spr_self_closing = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (spr_self_closing) spr_end = spr_open_end;
            } else if (e->depth == 3 && e->local() == "outlinePr" && spr_start != Text::npos) {
                opr_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                opr_end = opr_start + e->bytes.size();
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetPr") {
            spr_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
        }
    }
    if (ws_open_end == Text::npos) return malformed;

    Writer w(env);
    if (opr_start != Text::npos) {
        String tag(env.memory, Budget::staging);
        if (!tag.append(ws_xml.data() + opr_start, opr_end - opr_start)) return budget;
        if (has_sb) {
            String t2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, Text(tag.data(), tag.size()), "summaryBelow", sb ? "1" : "0", false, t2); !r) return r;
            tag = std::move(t2);
        }
        if (has_sr) {
            String t2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, Text(tag.data(), tag.size()), "summaryRight", sr ? "1" : "0", false, t2); !r) return r;
            tag = std::move(t2);
        }
        w << ws_xml.substr(0, opr_start) << Text(tag.data(), tag.size()) << ws_xml.substr(opr_end);
    } else {
        Writer opr(env);
        opr << "<" << p << "outlinePr";
        if (has_sb) opr << " summaryBelow=\"" << (sb ? "1" : "0") << "\"";
        if (has_sr) opr << " summaryRight=\"" << (sr ? "1" : "0") << "\"";
        opr << "/>";
        if (!opr.good()) return budget;
        if (spr_start != Text::npos) {
            if (spr_self_closing) {
                w << ws_xml.substr(0, spr_open_end - 2) << ">" << opr.text() << "</" << p << "sheetPr>" << ws_xml.substr(spr_end);
            } else {
                w << ws_xml.substr(0, spr_open_end) << opr.text() << ws_xml.substr(spr_open_end);
            }
        } else {
            w << ws_xml.substr(0, ws_open_end) << "<" << p << "sheetPr>" << opr.text() << "</" << p << "sheetPr>" << ws_xml.substr(ws_open_end);
        }
    }
    if (!w.good()) return budget;
    if (!out_xml.append(w.text().data(), w.text().size())) return budget;
    return {};
}

// Find <sheetData> open-end and close-start offsets.
bool find_sheet_data_bounds(Environment& env, Text xml, std::size_t& open_start, std::size_t& open_end,
                            std::size_t& close_start, std::size_t& close_end, bool& self_closing) noexcept {
    open_start = open_end = close_start = close_end = Text::npos;
    self_closing = false;
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {})) return false;
    for (;;) {
        auto e = pull.next();
        if (!e || e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetData") {
            open_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
            open_end = open_start + e->bytes.size();
            self_closing = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
            if (self_closing) {
                close_start = open_end;
                close_end = open_end;
                return true;
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetData") {
            close_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
            close_end = close_start + e->bytes.size();
            return true;
        }
    }
    return false;
}

std::size_t row_end_offset(Text xml, const Row& row) noexcept {
    const std::size_t start = static_cast<std::size_t>(row.start.data() - xml.data());
    if (row.insert < xml.size() && xml[row.insert] == '<') {
        const std::size_t gt = xml.find('>', row.insert);
        if (gt != Text::npos) return gt + 1;
    }
    return start + row.start.size();
}

} // namespace

auto Document::insert_sheet_rows(HybridTxEngine* writer, Text locator, uint32_t index_row0,
                                 uint32_t count, Text copy_format_from) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (count == 0 || index_row0 >= max_rows || count > max_rows - index_row0) return invalid;

    bool copy_above = false, copy_below = false;
    if (!copy_format_from.empty() && !eq_ascii(copy_format_from, "none")) {
        if (eq_ascii(copy_format_from, "above")) copy_above = true;
        else if (eq_ascii(copy_format_from, "below")) copy_below = true;
        else return invalid;
    }

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.check_formula_groups({index_row0, 0, max_rows - index_row0, max_cols}); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());

    // Overflow check for existing rows.
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (source.rows[i].index >= index_row0 && source.rows[i].index + count >= max_rows) {
            return std::unexpected(InternalError::SecurityLimit);
        }
    }

    // Locate template row for format copying if requested.
    const Row* fmt_row = nullptr;
    if (copy_above && index_row0 > 0) {
        for (std::size_t i = 0; i < source.rows.size(); ++i) {
            if (source.rows[i].index == index_row0 - 1) { fmt_row = &source.rows[i]; break; }
        }
    } else if (copy_below) {
        for (std::size_t i = 0; i < source.rows.size(); ++i) {
            if (source.rows[i].index == index_row0) { fmt_row = &source.rows[i]; break; }
        }
    }

    std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
    bool sd_self = false;
    if (!find_sheet_data_bounds(env, source.xml, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) {
        return malformed;
    }

    Writer out(env);
    out << source.xml.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
    bool inserted_fmt_rows = false;
    auto emit_fmt_rows = [&]() noexcept {
        if (inserted_fmt_rows || !fmt_row) return;
        inserted_fmt_rows = true;
        for (uint32_t k = 0; k < count; ++k) {
            const uint32_t nr = index_row0 + k;
            out << "<" << source.prefix << "row r=\"" << (nr + 1) << "\">";
            for (std::size_t j = 0; j < fmt_row->count; ++j) {
                const auto& slot = source.slots[fmt_row->first + j];
                if (slot.style == 0) continue;
                out << "<" << source.prefix << "c r=\"";
                write_cell_ref(out, nr, slot.col);
                out << "\" s=\"" << slot.style << "\"/>";
            }
            out << "</" << source.prefix << "row>";
        }
    };

    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = source.rows[i];
        const std::size_t r_start = source.offset(row.start);
        const std::size_t r_end = row_end_offset(source.xml, row);
        if (row.index < index_row0) {
            out << source.xml.substr(r_start, r_end - r_start);
            continue;
        }
        emit_fmt_rows();
        const uint32_t new_row = row.index + count;
        char rbuf[16];
        auto [p, ec] = std::to_chars(rbuf, rbuf + sizeof(rbuf), new_row + 1);
        if (ec != std::errc{}) return invalid;
        emit_rewritten_r_attr(out, row.start, Text(rbuf, static_cast<std::size_t>(p - rbuf)));
        for (std::size_t j = 0; j < row.count; ++j) {
            const auto& slot = source.slots[row.first + j];
            Writer ref_w(env);
            write_cell_ref(ref_w, new_row, slot.col);
            if (!ref_w.good()) return budget;
            emit_rewritten_r_attr(out, slot.xml, ref_w.text());
        }
        if (!(row.start.size() >= 2 && row.start[row.start.size() - 2] == '/')) {
            out << "</" << source.prefix << "row>";
        }
    }
    emit_fmt_rows();
    out << "</" << source.prefix << "sheetData>" << source.xml.substr(sd_close_e);
    if (!out.good()) return budget;

    String final_xml(env.memory, Budget::staging);
    if (auto r = rewrite_aux_refs(env, out.text(), source.prefix, true, true, index_row0, count, cancel, final_xml); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = apply_shift_cross_sheet(*this, writer, source.uri, true, true, index_row0, count,
                                         Text(final_xml.data(), final_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return count;
}

auto Document::delete_sheet_rows(HybridTxEngine* writer, Text locator, uint32_t index_row0,
                                 uint32_t count) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (count == 0 || index_row0 >= max_rows || count > max_rows - index_row0) return invalid;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.check_formula_groups({index_row0, 0, max_rows - index_row0, max_cols}); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());

    std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
    bool sd_self = false;
    if (!find_sheet_data_bounds(env, source.xml, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) {
        return malformed;
    }

    const uint32_t del_end = index_row0 + count;
    Writer out(env);
    out << source.xml.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = source.rows[i];
        if (row.index >= index_row0 && row.index < del_end) continue;
        const std::size_t r_start = source.offset(row.start);
        const std::size_t r_end = row_end_offset(source.xml, row);
        if (row.index < index_row0) {
            out << source.xml.substr(r_start, r_end - r_start);
            continue;
        }
        const uint32_t new_row = row.index - count;
        char rbuf[16];
        auto [p, ec] = std::to_chars(rbuf, rbuf + sizeof(rbuf), new_row + 1);
        if (ec != std::errc{}) return invalid;
        emit_rewritten_r_attr(out, row.start, Text(rbuf, static_cast<std::size_t>(p - rbuf)));
        for (std::size_t j = 0; j < row.count; ++j) {
            const auto& slot = source.slots[row.first + j];
            Writer ref_w(env);
            write_cell_ref(ref_w, new_row, slot.col);
            if (!ref_w.good()) return budget;
            emit_rewritten_r_attr(out, slot.xml, ref_w.text());
        }
        if (!(row.start.size() >= 2 && row.start[row.start.size() - 2] == '/')) {
            out << "</" << source.prefix << "row>";
        }
    }
    out << "</" << source.prefix << "sheetData>" << source.xml.substr(sd_close_e);
    if (!out.good()) return budget;

    String final_xml(env.memory, Budget::staging);
    if (auto r = rewrite_aux_refs(env, out.text(), source.prefix, true, false, index_row0, count, cancel, final_xml); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = apply_shift_cross_sheet(*this, writer, source.uri, true, false, index_row0, count,
                                         Text(final_xml.data(), final_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return count;
}

auto Document::insert_sheet_columns(HybridTxEngine* writer, Text locator, uint32_t index_col0,
                                    uint32_t count) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (count == 0 || index_col0 >= max_cols || count > max_cols - index_col0) return invalid;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.check_formula_groups({0, index_col0, max_rows, max_cols - index_col0}); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());

    for (std::size_t i = 0; i < source.slots.size(); ++i) {
        if (source.slots[i].col >= index_col0 && source.slots[i].col + count >= max_cols) {
            return std::unexpected(InternalError::SecurityLimit);
        }
    }

    std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
    bool sd_self = false;
    if (!find_sheet_data_bounds(env, source.xml, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) {
        return malformed;
    }

    Writer out(env);
    out << source.xml.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = source.rows[i];
        out << row.start;
        for (std::size_t j = 0; j < row.count; ++j) {
            const auto& slot = source.slots[row.first + j];
            if (slot.col < index_col0) {
                out << slot.xml;
            } else {
                Writer ref_w(env);
                write_cell_ref(ref_w, row.index, slot.col + count);
                if (!ref_w.good()) return budget;
                emit_rewritten_r_attr(out, slot.xml, ref_w.text());
            }
        }
        if (!(row.start.size() >= 2 && row.start[row.start.size() - 2] == '/')) {
            out << "</" << source.prefix << "row>";
        }
    }
    out << "</" << source.prefix << "sheetData>" << source.xml.substr(sd_close_e);
    if (!out.good()) return budget;

    // Shift <cols> entries too.
    ColsBlock cb(env);
    if (auto r = scan_cols(env, out.text(), cancel, cb); !r) return std::unexpected(r.error());
    String cols_xml(env.memory, Budget::staging);
    if (cb.entries.size() > 0) {
        Vec<ColEntry> shifted(env.memory, Budget::staging);
        const uint32_t idx1 = index_col0 + 1;
        for (std::size_t i = 0; i < cb.entries.size(); ++i) {
            ColEntry e = cb.entries[i];
            if (e.max_col < idx1) {
                if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
            } else if (e.min_col >= idx1) {
                e.min_col = (std::min)(e.min_col + count, static_cast<uint32_t>(max_cols));
                e.max_col = (std::min)(e.max_col + count, static_cast<uint32_t>(max_cols));
                if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
            } else {
                e.max_col = (std::min)(e.max_col + count, static_cast<uint32_t>(max_cols));
                if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
            }
        }
        if (auto r = replace_cols_in_xml(env, out.text(), source.prefix, cb, shifted, cols_xml); !r) {
            return std::unexpected(r.error());
        }
    } else {
        if (!cols_xml.append(out.text().data(), out.text().size())) return budget;
    }

    String final_xml(env.memory, Budget::staging);
    if (auto r = rewrite_aux_refs(env, Text(cols_xml.data(), cols_xml.size()), source.prefix,
                                  false, true, index_col0, count, cancel, final_xml); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = apply_shift_cross_sheet(*this, writer, source.uri, false, true, index_col0, count,
                                         Text(final_xml.data(), final_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return count;
}

auto Document::delete_sheet_columns(HybridTxEngine* writer, Text locator, uint32_t index_col0,
                                    uint32_t count) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (count == 0 || index_col0 >= max_cols || count > max_cols - index_col0) return invalid;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.check_formula_groups({0, index_col0, max_rows, max_cols - index_col0}); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());

    std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
    bool sd_self = false;
    if (!find_sheet_data_bounds(env, source.xml, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) {
        return malformed;
    }

    const uint32_t del_end = index_col0 + count;
    Writer out(env);
    out << source.xml.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = source.rows[i];
        out << row.start;
        for (std::size_t j = 0; j < row.count; ++j) {
            const auto& slot = source.slots[row.first + j];
            if (slot.col >= index_col0 && slot.col < del_end) continue;
            if (slot.col < index_col0) {
                out << slot.xml;
            } else {
                Writer ref_w(env);
                write_cell_ref(ref_w, row.index, slot.col - count);
                if (!ref_w.good()) return budget;
                emit_rewritten_r_attr(out, slot.xml, ref_w.text());
            }
        }
        if (!(row.start.size() >= 2 && row.start[row.start.size() - 2] == '/')) {
            out << "</" << source.prefix << "row>";
        }
    }
    out << "</" << source.prefix << "sheetData>" << source.xml.substr(sd_close_e);
    if (!out.good()) return budget;

    ColsBlock cb(env);
    if (auto r = scan_cols(env, out.text(), cancel, cb); !r) return std::unexpected(r.error());
    String cols_xml(env.memory, Budget::staging);
    if (cb.entries.size() > 0) {
        Vec<ColEntry> shifted(env.memory, Budget::staging);
        const uint32_t idx1 = index_col0 + 1;
        const uint32_t del_end1 = index_col0 + count;
        for (std::size_t i = 0; i < cb.entries.size(); ++i) {
            ColEntry e = cb.entries[i];
            if (e.max_col < idx1) {
                if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
            } else if (e.min_col > del_end1) {
                e.min_col -= count;
                e.max_col -= count;
                if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
            } else if (e.min_col >= idx1 && e.max_col <= del_end1) {
                continue;
            } else {
                const uint32_t nmin = (e.min_col < idx1) ? e.min_col : idx1;
                const uint32_t nmax = (e.max_col <= del_end1) ? (idx1 - 1) : (e.max_col - count);
                if (nmax >= nmin) {
                    e.min_col = nmin;
                    e.max_col = nmax;
                    if (auto r = shifted.push(e); !r) return std::unexpected(r.error());
                }
            }
        }
        if (auto r = replace_cols_in_xml(env, out.text(), source.prefix, cb, shifted, cols_xml); !r) {
            return std::unexpected(r.error());
        }
    } else {
        if (!cols_xml.append(out.text().data(), out.text().size())) return budget;
    }

    String final_xml(env.memory, Budget::staging);
    if (auto r = rewrite_aux_refs(env, Text(cols_xml.data(), cols_xml.size()), source.prefix,
                                  false, false, index_col0, count, cancel, final_xml); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = apply_shift_cross_sheet(*this, writer, source.uri, false, false, index_col0, count,
                                         Text(final_xml.data(), final_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return count;
}

auto Document::set_sheet_row_col_state(HybridTxEngine* writer, Text locator,
                                       const SheetRowColStateOptions& opts) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);

    const bool is_row = eq_ascii(opts.axis, "row") || eq_ascii(opts.axis, "rows");
    const bool is_col = eq_ascii(opts.axis, "col") || eq_ascii(opts.axis, "column") || eq_ascii(opts.axis, "columns");
    if (!is_row && !is_col) return invalid;
    const uint32_t limit = is_row ? max_rows : max_cols;
    if (opts.start == 0 || opts.end < opts.start || opts.end > limit) return invalid;
    if (opts.has_outline_level && opts.outline_level > 7) return invalid;
    const uint32_t span_count = opts.end - opts.start + 1;
    if (is_row && span_count > 100000u) return std::unexpected(InternalError::SecurityLimit);

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());

    String cur_xml(env.memory, Budget::staging);
    if (!cur_xml.append(source.xml.data(), source.xml.size())) return budget;

    if (opts.has_summary_below || opts.has_summary_right) {
        String next(env.memory, Budget::staging);
        if (auto r = update_outline_pr(env, Text(cur_xml.data(), cur_xml.size()), source.prefix,
                                       opts.has_summary_below, opts.summary_below,
                                       opts.has_summary_right, opts.summary_right, next); !r) {
            return std::unexpected(r.error());
        }
        cur_xml = std::move(next);
    }

    if (is_col) {
        ColsBlock cb(env);
        if (auto r = scan_cols(env, Text(cur_xml.data(), cur_xml.size()), cancel, cb); !r) {
            return std::unexpected(r.error());
        }
        Vec<ColEntry> updated(env.memory, Budget::staging);
        if (auto r = apply_col_interval(env, cb.entries, opts.start, opts.end, [&](ColEntry& ce) {
            if (opts.has_outline_level) ce.outline_level = opts.outline_level;
            if (opts.has_hidden) ce.hidden = opts.hidden;
            if (opts.has_collapsed) ce.collapsed = opts.collapsed;
        }, updated); !r) {
            return std::unexpected(r.error());
        }
        String next(env.memory, Budget::staging);
        if (auto r = replace_cols_in_xml(env, Text(cur_xml.data(), cur_xml.size()), source.prefix, cb, updated, next); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = install_sheet(writer, source.uri, Text(next.data(), next.size())); !r) {
            return std::unexpected(r.error());
        }
        return span_count;
    }

    // Row state: update or insert <row r="N" ...> in sorted order inside <sheetData>.
    if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());
    // Re-locate sheetData in cur_xml (note outlinePr may have shifted offsets relative to source.xml).
    std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
    bool sd_self = false;
    const Text cur_t(cur_xml.data(), cur_xml.size());
    if (!find_sheet_data_bounds(env, cur_t, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) return malformed;

    // Collect existing rows from cur_t directly.
    struct RawRow { uint32_t row1; Text start_tag; Text rest; };
    Vec<RawRow> raw_rows(env.memory, Budget::staging);
    {
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, cur_t, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_sd = false;
        uint32_t cur_r1 = 0;
        std::size_t r_tag_s = 0, r_tag_e = 0;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
                if (e->depth == 2 && e->local() == "sheetData") in_sd = true;
                else if (in_sd && e->depth == 3 && e->local() == "row") {
                    unsigned rn = 0;
                    if (!number(e->attr("r"), rn) || rn == 0) rn = cur_r1 + 1;
                    cur_r1 = rn;
                    r_tag_s = static_cast<std::size_t>(e->bytes.data() - cur_t.data());
                    r_tag_e = r_tag_s + e->bytes.size();
                    const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                    if (sc) {
                        if (auto r = raw_rows.push({cur_r1, e->bytes, Text{}}); !r) return std::unexpected(r.error());
                    }
                }
            } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
                if (e->depth == 2 && e->local() == "sheetData") in_sd = false;
                else if (in_sd && e->depth == 3 && e->local() == "row") {
                    const std::size_t end_e = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - cur_t.data());
                    if (auto r = raw_rows.push({cur_r1, cur_t.substr(r_tag_s, r_tag_e - r_tag_s),
                                                cur_t.substr(r_tag_e, end_e - r_tag_e)}); !r)
                        return std::unexpected(r.error());
                }
            }
        }
    }

    auto patch_row_tag = [&](Text tag, String& out_tag) noexcept -> Expected<void> {
        out_tag.clear();
        if (!out_tag.append(tag.data(), tag.size())) return budget;
        if (opts.has_outline_level) {
            char obuf[16];
            auto [p, ec] = std::to_chars(obuf, obuf + sizeof(obuf), opts.outline_level);
            if (ec != std::errc{}) return invalid;
            String t2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, Text(out_tag.data(), out_tag.size()), "outlineLevel",
                                             Text(obuf, static_cast<std::size_t>(p - obuf)),
                                             opts.outline_level == 0, t2); !r) return r;
            out_tag = std::move(t2);
        }
        if (opts.has_hidden) {
            String t2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, Text(out_tag.data(), out_tag.size()), "hidden",
                                             "1", !opts.hidden, t2); !r) return r;
            out_tag = std::move(t2);
        }
        if (opts.has_collapsed) {
            String t2(env.memory, Budget::staging);
            if (auto r = set_or_replace_attr(env, Text(out_tag.data(), out_tag.size()), "collapsed",
                                             "1", !opts.collapsed, t2); !r) return r;
            out_tag = std::move(t2);
        }
        return {};
    };

    Writer out(env);
    out << cur_t.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
    std::size_t ri = 0;
    uint32_t next_target = opts.start;
    String tag_buf(env.memory, Budget::staging);
    while (ri < raw_rows.size() || next_target <= opts.end) {
        if (cancel.requested()) return cancelled;
        if (ri < raw_rows.size() && (next_target > opts.end || raw_rows[ri].row1 < next_target)) {
            out << raw_rows[ri].start_tag << raw_rows[ri].rest;
            ++ri;
        } else if (ri < raw_rows.size() && raw_rows[ri].row1 == next_target) {
            if (auto r = patch_row_tag(raw_rows[ri].start_tag, tag_buf); !r) return std::unexpected(r.error());
            out << Text(tag_buf.data(), tag_buf.size()) << raw_rows[ri].rest;
            ++ri;
            ++next_target;
        } else {
            Writer new_row(env);
            new_row << "<" << source.prefix << "row r=\"" << next_target << "\"/>";
            if (!new_row.good()) return budget;
            if (auto r = patch_row_tag(new_row.text(), tag_buf); !r) return std::unexpected(r.error());
            out << Text(tag_buf.data(), tag_buf.size());
            ++next_target;
        }
    }
    out << "</" << source.prefix << "sheetData>" << cur_t.substr(sd_close_e);
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return span_count;
}

auto Document::set_sheet_dimensions(HybridTxEngine* writer, Text locator,
                                    std::span<const int64_t> row_heights_emu,
                                    std::span<const int64_t> column_widths_emu,
                                    const SheetAutoFitOptions& auto_fit) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged()) return stale;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());

    String cur_xml(env.memory, Budget::staging);
    if (!cur_xml.append(source.xml.data(), source.xml.size())) return budget;
    uint32_t changed = 0;

    // 1. Apply row_heights_emu (index i -> 1-based row i+1; value > 0 sets ht = emu / 12700.0).
    bool any_row_ht = false;
    for (int64_t h : row_heights_emu) {
        if (h > 0) { any_row_ht = true; break; }
    }
    if (any_row_ht) {
        const Text cur_t(cur_xml.data(), cur_xml.size());
        std::size_t sd_open_s, sd_open_e, sd_close_s, sd_close_e;
        bool sd_self = false;
        if (!find_sheet_data_bounds(env, cur_t, sd_open_s, sd_open_e, sd_close_s, sd_close_e, sd_self)) return malformed;

        struct RawRow { uint32_t row1; Text start_tag; Text rest; };
        Vec<RawRow> raw_rows(env.memory, Budget::staging);
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, cur_t, {.cancel = cancel}); !r) return std::unexpected(r.error());
        bool in_sd = false;
        uint32_t cur_r1 = 0;
        std::size_t r_tag_s = 0, r_tag_e = 0;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
                if (e->depth == 2 && e->local() == "sheetData") in_sd = true;
                else if (in_sd && e->depth == 3 && e->local() == "row") {
                    unsigned rn = 0;
                    if (!number(e->attr("r"), rn) || rn == 0) rn = cur_r1 + 1;
                    cur_r1 = rn;
                    r_tag_s = static_cast<std::size_t>(e->bytes.data() - cur_t.data());
                    r_tag_e = r_tag_s + e->bytes.size();
                    const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                    if (sc) {
                        if (auto r = raw_rows.push({cur_r1, e->bytes, Text{}}); !r) return std::unexpected(r.error());
                    }
                }
            } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
                if (e->depth == 2 && e->local() == "sheetData") in_sd = false;
                else if (in_sd && e->depth == 3 && e->local() == "row") {
                    const std::size_t end_e = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - cur_t.data());
                    if (auto r = raw_rows.push({cur_r1, cur_t.substr(r_tag_s, r_tag_e - r_tag_s),
                                                cur_t.substr(r_tag_e, end_e - r_tag_e)}); !r)
                        return std::unexpected(r.error());
                }
            }
        }

        Writer out(env);
        out << cur_t.substr(0, sd_open_s) << "<" << source.prefix << "sheetData>";
        std::size_t ri = 0;
        std::size_t hi = 0;
        auto advance_hi = [&]() {
            while (hi < row_heights_emu.size() && row_heights_emu[hi] <= 0) ++hi;
        };
        advance_hi();
        while (ri < raw_rows.size() || hi < row_heights_emu.size()) {
            if (cancel.requested()) return cancelled;
            const uint32_t target_r1 = static_cast<uint32_t>(hi + 1);
            if (ri < raw_rows.size() && (hi >= row_heights_emu.size() || raw_rows[ri].row1 < target_r1)) {
                out << raw_rows[ri].start_tag << raw_rows[ri].rest;
                ++ri;
            } else if (ri < raw_rows.size() && raw_rows[ri].row1 == target_r1) {
                const double ht = static_cast<double>(row_heights_emu[hi]) / 12700.0;
                char hbuf[32];
                const int n = std::snprintf(hbuf, sizeof(hbuf), "%.4g", ht);
                String t1(env.memory, Budget::staging), t2(env.memory, Budget::staging);
                if (auto r = set_or_replace_attr(env, raw_rows[ri].start_tag, "ht",
                                                 Text(hbuf, static_cast<std::size_t>(n > 0 ? n : 0)), false, t1); !r)
                    return std::unexpected(r.error());
                if (auto r = set_or_replace_attr(env, Text(t1.data(), t1.size()), "customHeight", "1", false, t2); !r)
                    return std::unexpected(r.error());
                out << Text(t2.data(), t2.size()) << raw_rows[ri].rest;
                ++changed;
                ++ri;
                ++hi;
                advance_hi();
            } else {
                const double ht = static_cast<double>(row_heights_emu[hi]) / 12700.0;
                out << "<" << source.prefix << "row r=\"" << target_r1 << "\" ht=\"";
                write_double(out, ht);
                out << "\" customHeight=\"1\"/>";
                ++changed;
                ++hi;
                advance_hi();
            }
        }
        out << "</" << source.prefix << "sheetData>" << cur_t.substr(sd_close_e);
        if (!out.good()) return budget;
        cur_xml.clear();
        if (!cur_xml.append(out.text().data(), out.text().size())) return budget;
    }

    // 2. Apply column_widths_emu & auto_fit_columns.
    ColsBlock cb(env);
    if (auto r = scan_cols(env, Text(cur_xml.data(), cur_xml.size()), cancel, cb); !r) {
        return std::unexpected(r.error());
    }
    Vec<ColEntry> col_entries(env.memory, Budget::staging);
    for (std::size_t i = 0; i < cb.entries.size(); ++i) {
        if (auto r = col_entries.push(cb.entries[i]); !r) return std::unexpected(r.error());
    }
    bool cols_modified = false;
    for (std::size_t i = 0; i < column_widths_emu.size(); ++i) {
        if (column_widths_emu[i] <= 0) continue;
        const uint32_t col1 = static_cast<uint32_t>(i + 1);
        const double w = static_cast<double>(column_widths_emu[i]) / 12700.0;
        Vec<ColEntry> next_cols(env.memory, Budget::staging);
        if (auto r = apply_col_interval(env, col_entries, col1, col1, [&](ColEntry& ce) {
            ce.width = w;
            ce.has_width = true;
            ce.custom_width = true;
        }, next_cols); !r) return std::unexpected(r.error());
        col_entries = std::move(next_cols);
        cols_modified = true;
        ++changed;
    }

    if (auto_fit.enabled) {
        if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return std::unexpected(r.error());
        if (source.rows.size() > 0) {
            unsigned min_r = max_rows, max_r = 0, min_c = max_cols, max_c = 0;
            for (std::size_t i = 0; i < source.rows.size(); ++i) {
                const auto& row = source.rows[i];
                if (row.count == 0) continue;
                min_r = (std::min)(min_r, row.index);
                max_r = (std::max)(max_r, row.index);
                min_c = (std::min)(min_c, source.slots[row.first].col);
                max_c = (std::max)(max_c, source.slots[row.first + row.count - 1].col);
            }
            if (min_r <= max_r && min_c <= max_c) {
                const CellRange bbox{min_r, min_c, max_r - min_r + 1, max_c - min_c + 1};
                if (uint64_t(bbox.rows) * bbox.cols <= 1048576u) {
                    Writer ref_w(env);
                    write_range_ref(ref_w, bbox);
                    RangeData data(env);
                    if (ref_w.good() && read_range(locator, ref_w.text(), data, false)) {
                        for (unsigned c = 0; c < bbox.cols; ++c) {
                            const uint32_t col1 = bbox.col + c + 1;
                            if (!auto_fit.columns.empty()) {
                                bool listed = false;
                                for (uint32_t tc : auto_fit.columns) if (tc == col1) { listed = true; break; }
                                if (!listed) continue;
                            }
                            std::size_t max_chars = 0;
                            for (unsigned r = 0; r < bbox.rows; ++r) {
                                const auto& cell = data.cells[size_t(r) * bbox.cols + c];
                                std::size_t len = 0;
                                if (cell.kind == 2) len = cell.text.size();
                                else if (cell.kind == 1) len = 10;
                                else if (cell.kind == 3) len = 5;
                                if (len > max_chars) max_chars = len;
                            }
                            if (max_chars == 0) continue;
                            double w = static_cast<double>(max_chars) + auto_fit.padding;
                            w = (std::max)(auto_fit.min_width, (std::min)(auto_fit.max_width, w));
                            Vec<ColEntry> next_cols(env.memory, Budget::staging);
                            if (auto r = apply_col_interval(env, col_entries, col1, col1, [&](ColEntry& ce) {
                                ce.width = w;
                                ce.has_width = true;
                                ce.custom_width = true;
                            }, next_cols); !r) return std::unexpected(r.error());
                            col_entries = std::move(next_cols);
                            cols_modified = true;
                            ++changed;
                        }
                    }
                }
            }
        }
    }

    if (cols_modified) {
        String next(env.memory, Budget::staging);
        if (auto r = replace_cols_in_xml(env, Text(cur_xml.data(), cur_xml.size()), source.prefix, cb, col_entries, next); !r) {
            return std::unexpected(r.error());
        }
        cur_xml = std::move(next);
    }

    if (changed == 0) return 0u;
    if (auto r = install_sheet(writer, source.uri, Text(cur_xml.data(), cur_xml.size())); !r) {
        return std::unexpected(r.error());
    }
    return changed;
}

auto Document::freeze_sheet_panes(HybridTxEngine* writer, Text locator,
                                  uint32_t rows, uint32_t columns) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged()) return stale;
    if (rows >= max_rows || columns >= max_cols) return invalid;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, source.xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    std::size_t svs_start = Text::npos, svs_end = Text::npos;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetViews") {
            svs_start = static_cast<std::size_t>(e->bytes.data() - source.xml.data());
            if (e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/') {
                svs_end = svs_start + e->bytes.size();
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetViews") {
            svs_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - source.xml.data());
        }
    }

    Writer sv_block(env);
    sv_block << "<" << source.prefix << "sheetViews><" << source.prefix << "sheetView tabSelected=\"1\" workbookViewId=\"0\"";
    if (rows == 0 && columns == 0) {
        sv_block << "/>";
    } else {
        const Text active_pane = (rows > 0 && columns > 0) ? "bottomRight"
                                 : (rows > 0 ? "bottomLeft" : "topRight");
        sv_block << "><" << source.prefix << "pane";
        if (columns > 0) sv_block << " xSplit=\"" << columns << "\"";
        if (rows > 0) sv_block << " ySplit=\"" << rows << "\"";
        sv_block << " topLeftCell=\"";
        write_cell_ref(sv_block, rows, columns);
        sv_block << "\" activePane=\"" << active_pane << "\" state=\"frozen\"/>"
                 << "<" << source.prefix << "selection pane=\"" << active_pane << "\" activeCell=\"";
        write_cell_ref(sv_block, rows, columns);
        sv_block << "\" sqref=\"";
        write_cell_ref(sv_block, rows, columns);
        sv_block << "\"/></" << source.prefix << "sheetView>";
    }
    sv_block << "</" << source.prefix << "sheetViews>";
    if (!sv_block.good()) return budget;

    Writer out(env);
    if (svs_start != Text::npos && svs_end != Text::npos) {
        out << source.xml.substr(0, svs_start) << sv_block.text() << source.xml.substr(svs_end);
    } else {
        constexpr Text kBefore[] = {"<sheetFormatPr", "<cols", "<sheetData", "</worksheet>"};
        const std::size_t pos = find_ws_insert_pos(source.xml, kBefore);
        if (pos == Text::npos) return malformed;
        out << source.xml.substr(0, pos) << sv_block.text() << source.xml.substr(pos);
    }
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return 1u;
}

auto Document::inspect_sheet_layout(Text locator, std::span<const uint32_t> row_range,
                                    std::span<const uint32_t> col_range, bool include_print,
                                    SheetLayoutInspectResult& out) const noexcept -> Expected<void> {
    if (cancel.requested()) return cancelled;
    if (!packaged()) return stale;
    const Text loc = locator.empty() ? Text("sheet:0") : locator;
    Worksheet source(*this);
    if (auto r = source.open(loc); !r) return r;

    auto sn = keep(out.strings, loc);
    if (!sn) return std::unexpected(sn.error());
    out.sheet_name = *sn;

    const bool filter_rows = row_range.size() >= 2;
    const uint32_t r_min = filter_rows ? row_range[0] : 0;
    const uint32_t r_max = filter_rows ? row_range[1] : UINT32_MAX;
    const bool filter_cols = col_range.size() >= 2;
    const uint32_t c_min = filter_cols ? col_range[0] : 0;
    const uint32_t c_max = filter_cols ? col_range[1] : UINT32_MAX;

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, source.xml, {.cancel = cancel}); !r) return r;
    bool in_cols = false, in_sd = false, in_mc = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "dimension") {
                auto d = keep(out.strings, e->attr("ref"));
                if (!d) return std::unexpected(d.error());
                out.dimension = *d;
            } else if (e->depth == 3 && e->local() == "outlinePr") {
                const Text sb = e->attr("summaryBelow");
                const Text sr = e->attr("summaryRight");
                if (!sb.empty()) out.summary_below = (sb != "0" && !eq_ascii(sb, "false"));
                if (!sr.empty()) out.summary_right = (sr != "0" && !eq_ascii(sr, "false"));
            } else if (e->depth == 4 && e->local() == "pane") {
                unsigned xs = 0, ys = 0;
                if (number(e->attr("xSplit"), xs)) out.freeze_cols = xs;
                if (number(e->attr("ySplit"), ys)) out.freeze_rows = ys;
                auto tl = keep(out.strings, e->attr("topLeftCell"));
                auto st = keep(out.strings, e->attr("state"));
                if (!tl || !st) return budget;
                out.freeze_top_left = *tl;
                out.freeze_state = *st;
            } else if (e->depth == 2 && e->local() == "cols") {
                in_cols = true;
            } else if (in_cols && e->depth == 3 && e->local() == "col") {
                unsigned mn = 0, mx = 0;
                if (!number(e->attr("min"), mn) || !number(e->attr("max"), mx)) continue;
                if (filter_cols && (mx < c_min || mn > c_max)) continue;
                SheetLayoutColState cs{};
                cs.min_col = mn;
                cs.max_col = mx;
                if (double w = 0.0; parse_double(e->attr("width"), w)) { cs.width = w; cs.has_width = true; }
                cs.hidden = e->attr("hidden") == "1" || eq_ascii(e->attr("hidden"), "true");
                cs.collapsed = e->attr("collapsed") == "1" || eq_ascii(e->attr("collapsed"), "true");
                unsigned ol = 0;
                if (number(e->attr("outlineLevel"), ol)) cs.outline_level = ol;
                if (auto r = out.col_states.push(cs); !r) return r;
            } else if (e->depth == 2 && e->local() == "sheetData") {
                in_sd = true;
            } else if (in_sd && e->depth == 3 && e->local() == "row") {
                unsigned rn = 0;
                if (!number(e->attr("r"), rn) || rn == 0) continue;
                if (filter_rows && (rn < r_min || rn > r_max)) continue;
                SheetLayoutRowState rs{};
                rs.row = rn;
                if (double ht = 0.0; parse_double(e->attr("ht"), ht)) { rs.height_pt = ht; rs.has_height = true; }
                rs.hidden = e->attr("hidden") == "1" || eq_ascii(e->attr("hidden"), "true");
                rs.collapsed = e->attr("collapsed") == "1" || eq_ascii(e->attr("collapsed"), "true");
                unsigned ol = 0;
                if (number(e->attr("outlineLevel"), ol)) rs.outline_level = ol;
                if (rs.has_height || rs.hidden || rs.collapsed || rs.outline_level > 0) {
                    if (auto r = out.row_states.push(rs); !r) return r;
                }
            } else if (e->depth == 2 && e->local() == "mergeCells") {
                in_mc = true;
            } else if (in_mc && e->depth == 3 && e->local() == "mergeCell") {
                auto mr = keep(out.strings, e->attr("ref"));
                if (!mr) return std::unexpected(mr.error());
                if (!mr->empty()) {
                    if (auto r = out.merged_cells.push(*mr); !r) return r;
                }
            } else if (include_print && e->depth == 2 && e->local() == "pageSetup") {
                out.has_print = true;
                auto ori = keep(out.strings, e->attr("orientation"));
                if (!ori) return std::unexpected(ori.error());
                out.print_orientation = *ori;
                unsigned ps = 0, fw = 0, fh = 0;
                if (number(e->attr("paperSize"), ps)) out.paper_size = ps;
                if (number(e->attr("fitToWidth"), fw)) out.fit_to_width = fw;
                if (number(e->attr("fitToHeight"), fh)) out.fit_to_height = fh;
            } else if (include_print && e->depth == 2 && e->local() == "pageMargins") {
                out.has_print = true;
                parse_double(e->attr("left"), out.margin_left);
                parse_double(e->attr("right"), out.margin_right);
                parse_double(e->attr("top"), out.margin_top);
                parse_double(e->attr("bottom"), out.margin_bottom);
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "cols") in_cols = false;
            else if (e->depth == 2 && e->local() == "sheetData") in_sd = false;
            else if (e->depth == 2 && e->local() == "mergeCells") in_mc = false;
        }
    }
    return {};
}

} // namespace ox
