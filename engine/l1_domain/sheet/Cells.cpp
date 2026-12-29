/**
 * @file Cells.cpp
 * @brief Worksheet cell range operations: merge, unmerge, move, hyperlink, template fill, and text replace.
 */

#include "Worksheet.hpp"
#include "../XmlWriter.hpp"
#include "../tx/PackageRoot.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>

namespace ox {
namespace {
using namespace sheet;
using Event = opc::Event;
using Kind = Event::Kind;

bool spreadsheet_ns(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

bool starts_with_ascii(Text s, Text prefix) noexcept {
    return s.size() >= prefix.size() && eq_ascii(s.substr(0, prefix.size()), prefix);
}

void write_ref(Writer& out, unsigned row, unsigned col, bool fixed_row = false, bool fixed_col = false) noexcept {
    char letters[3];
    unsigned n = 3;
    for (++col; col; col /= 26) {
        --col;
        letters[--n] = static_cast<char>('A' + col % 26);
    }
    if (fixed_col) out << "$";
    out << Text(letters + n, 3 - n);
    if (fixed_row) out << "$";
    out << row + 1;
}

void write_range_ref(Writer& out, CellRange b) noexcept {
    write_ref(out, b.row, b.col);
    if (b.rows > 1 || b.cols > 1) {
        out << ":";
        write_ref(out, b.row + b.rows - 1, b.col + b.cols - 1);
    }
}

bool ranges_overlap(CellRange a, CellRange b) noexcept {
    return a.row < b.row + b.rows && b.row < a.row + a.rows &&
           a.col < b.col + b.cols && b.col < a.col + a.cols;
}

bool ranges_equal(CellRange a, CellRange b) noexcept {
    return a.row == b.row && a.col == b.col && a.rows == b.rows && a.cols == b.cols;
}

// Find byte offset to insert a worksheet child element in OOXML schema order.
std::size_t find_ws_insert_pos(Text xml, std::span<const Text> before_tags) noexcept {
    for (Text tag : before_tags) {
        auto pos = xml.find(tag);
        if (pos != Text::npos) return pos;
    }
    return xml.rfind("</worksheet>");
}

bool valid_external_url(Text url) noexcept {
    return starts_with_ascii(url, "http://") || starts_with_ascii(url, "https://") ||
           starts_with_ascii(url, "mailto:") || starts_with_ascii(url, "ftp://");
}

bool has_illegal_xml_char(Text s) noexcept {
    for (unsigned char c : s) {
        if (c < 0x20u && c != '\t' && c != '\r' && c != '\n') return true;
    }
    return false;
}

bool letter(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool name_char(char c) noexcept {
    return letter(c) || digit(c) || c == '_' || c == '.' || static_cast<unsigned char>(c) >= 128;
}

bool parse_a1_ref_token(Text f, std::size_t pos, unsigned& out_row, unsigned& out_col,
                        bool& fixed_row, bool& fixed_col, std::size_t& out_end) noexcept {
    std::size_t j = pos;
    fixed_col = (j < f.size() && f[j] == '$');
    if (fixed_col) ++j;
    const std::size_t col_start = j;
    while (j < f.size() && letter(f[j]) && j - col_start < 3) ++j;
    const std::size_t col_end = j;
    if (col_end == col_start) return false;
    fixed_row = (j < f.size() && f[j] == '$');
    if (fixed_row) ++j;
    const std::size_t row_start = j;
    while (j < f.size() && digit(f[j]) && j - row_start < 7) ++j;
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

bool inside_range(CellRange box, unsigned r, unsigned c) noexcept {
    return r >= box.row && r < box.row + box.rows && c >= box.col && c < box.col + box.cols;
}

// Move-aware formula rewriter: shifts references whose target lies inside `src`
// on `moved_sheet` by (dr, dc) regardless of '$' anchors, while preserving '$'
// flags and leaving references outside `src` completely unchanged.
auto rewrite_formula_for_move(Environment& env, Text expr, Text moved_sheet, bool on_moved_sheet,
                              CellRange src, int dr, int dc, String& out, bool& changed) noexcept -> Expected<void> {
    out.clear();
    changed = false;
    Writer w(env);
    String unquoted(env.memory, Budget::staging);
    std::size_t emit_from = 0;

    auto emit_shifted = [&](unsigned r, unsigned c, bool fr, bool fc) noexcept {
        const int nr = static_cast<int>(r) + dr;
        const int nc = static_cast<int>(c) + dc;
        if (nr < 0 || nc < 0 || unsigned(nr) >= max_rows || unsigned(nc) >= max_cols) {
            w << "#REF!";
        } else {
            write_ref(w, static_cast<unsigned>(nr), static_cast<unsigned>(nc), fr, fc);
        }
    };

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

        // Check optional sheet qualifier: 'Sheet Name'! or SheetName!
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
            qual_matches = !moved_sheet.empty() && eq_ascii(Text(unquoted.data(), unquoted.size()), moved_sheet);
            ref_pos = j + 1;
        } else if ((i == 0 || !name_char(expr[i - 1])) &&
                   (letter(ch) || ch == '_' || static_cast<unsigned char>(ch) >= 128)) {
            std::size_t j = i;
            while (j < expr.size() && name_char(expr[j])) ++j;
            if (j < expr.size() && expr[j] == '!') {
                has_qual = true;
                qual_matches = !moved_sheet.empty() && eq_ascii(expr.substr(i, j - i), moved_sheet);
                ref_pos = j + 1;
            }
        }

        const bool targets_moved = has_qual ? qual_matches : on_moved_sheet;
        if (!has_qual && !((i == 0 || !name_char(expr[i - 1])) && (ch == '$' || letter(ch)))) {
            ++i;
            continue;
        }

        unsigned r1 = 0, c1 = 0;
        bool fr1 = false, fc1 = false;
        std::size_t end1 = 0;
        if (!parse_a1_ref_token(expr, ref_pos, r1, c1, fr1, fc1, end1) ||
            (end1 < expr.size() && (name_char(expr[end1]) || expr[end1] == '(' || expr[end1] == '!'))) {
            i = has_qual ? ref_pos : (i + 1);
            continue;
        }

        if (end1 < expr.size() && expr[end1] == ':') {
            unsigned r2 = 0, c2 = 0;
            bool fr2 = false, fc2 = false;
            std::size_t end2 = 0;
            if (parse_a1_ref_token(expr, end1 + 1, r2, c2, fr2, fc2, end2) &&
                (end2 >= expr.size() || (!name_char(expr[end2]) && expr[end2] != '(' && expr[end2] != '!'))) {
                if (targets_moved && inside_range(src, r1, c1) && inside_range(src, r2, c2)) {
                    w << expr.substr(emit_from, ref_pos - emit_from);
                    const int nr1 = static_cast<int>(r1) + dr, nc1 = static_cast<int>(c1) + dc;
                    const int nr2 = static_cast<int>(r2) + dr, nc2 = static_cast<int>(c2) + dc;
                    if (nr1 < 0 || nc1 < 0 || unsigned(nr1) >= max_rows || unsigned(nc1) >= max_cols ||
                        nr2 < 0 || nc2 < 0 || unsigned(nr2) >= max_rows || unsigned(nc2) >= max_cols) {
                        w << "#REF!";
                    } else {
                        write_ref(w, static_cast<unsigned>(nr1), static_cast<unsigned>(nc1), fr1, fc1);
                        w << ":";
                        write_ref(w, static_cast<unsigned>(nr2), static_cast<unsigned>(nc2), fr2, fc2);
                    }
                    emit_from = end2;
                    changed = true;
                }
                i = end2;
                continue;
            }
        }

        if (targets_moved && inside_range(src, r1, c1)) {
            w << expr.substr(emit_from, ref_pos - emit_from);
            emit_shifted(r1, c1, fr1, fc1);
            emit_from = end1;
            changed = true;
        }
        i = end1;
    }

    if (!changed) return {};
    w << expr.substr(emit_from);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto rewrite_sheet_formulas_for_move(Environment& env, Text ws_xml, Text moved_sheet, bool on_moved_sheet,
                                     CellRange src, int dr, int dc, bool has_skip, CellRange skip_range,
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
    bool in_sd = false, in_row = false, in_cell = false, in_f = false, in_v = false;
    unsigned cur_row = 0, cur_col = 0, next_row = 0, next_col = 0;
    std::size_t c_start = 0, c_open_end = 0, f_open_end = 0, f_close_start = 0;
    std::size_t v_start = Text::npos, v_end = Text::npos;
    bool has_f = false;
    String fbuf(env.memory, Budget::staging);
    String new_f(env.memory, Budget::staging);

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start) {
            if (e->depth == 2 && spreadsheet_ns(*e) && e->local() == "sheetData") in_sd = true;
            else if (in_sd && e->depth == 3 && spreadsheet_ns(*e) && e->local() == "row") {
                unsigned rn = next_row + 1;
                if (!e->attr("r").empty()) number(e->attr("r"), rn);
                next_row = rn;
                cur_row = rn > 0 ? rn - 1 : 0;
                next_col = 0;
                in_row = true;
            } else if (in_row && e->depth == 4 && spreadsheet_ns(*e) && e->local() == "c") {
                unsigned rr = cur_row, cc = next_col;
                if (!e->attr("r").empty()) address(e->attr("r"), rr, cc);
                cur_col = cc;
                next_col = cc + 1;
                c_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                c_open_end = c_start + e->bytes.size();
                f_open_end = f_close_start = 0;
                v_start = v_end = Text::npos;
                has_f = false;
                fbuf.clear();
                in_cell = true;
            } else if (in_cell && e->depth == 5 && spreadsheet_ns(*e)) {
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
        } else if (e->kind == Kind::Text) {
            if (in_f) {
                if (auto r = pull.append_text(*e, fbuf); !r) return r;
            }
        } else if (e->kind == Kind::End) {
            if (in_f && e->depth == 5) {
                f_close_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                in_f = false;
            } else if (in_v && e->depth == 5) {
                v_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                in_v = false;
            } else if (in_cell && e->depth == 4) {
                if (has_f && !(has_skip && inside_range(skip_range, cur_row, cur_col))) {
                    bool fc = false;
                    const Text ftxt(fbuf.data(), fbuf.size());
                    if (auto r = rewrite_formula_for_move(env, ftxt, moved_sheet, on_moved_sheet,
                                                          src, dr, dc, new_f, fc); !r) return r;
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
            } else if (in_row && e->depth == 3) {
                in_row = false;
            } else if (in_sd && e->depth == 2) {
                in_sd = false;
            }
        }
    }

    if (patches.size() == 0) return {};
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        const auto& p = patches[i];
        out << ws_xml.substr(cursor, p.c_start - cursor);
        // Strip cached t attribute on <c> if stripping <v>.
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
        // Emit body with rewritten <f> and optional stripped <v>.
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

auto rewrite_defined_names_for_move(Environment& env, Text wb_xml, Text moved_sheet, uint32_t moved_sheet_idx,
                                    CellRange src, int dr, int dc, Cancel cancel,
                                    String& out_xml, bool& changed) noexcept -> Expected<void> {
    out_xml.clear();
    changed = false;
    if (!wb_xml.contains("definedName")) return {};

    struct DnPatch {
        std::size_t open_end, close_start;
        Text new_formula;
    };
    SlabArena arena(env.memory, Budget::staging);
    Vec<DnPatch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {.cancel = cancel}); !r) return r;
    bool in_dns = false, in_dn = false;
    bool has_local = false;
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
                const bool on_moved = has_local && local_id == moved_sheet_idx;
                bool fc = false;
                if (auto r = rewrite_formula_for_move(env, Text(buf.data(), buf.size()), moved_sheet,
                                                      on_moved, src, dr, dc, new_f, fc); !r) return r;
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
        out.escape(patches[i].new_formula);
        cursor = patches[i].close_start;
    }
    out << wb_xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    changed = true;
    return {};
}

bool needs_sheet_quotes(Text name) noexcept {
    for (char c : name) {
        const bool simple = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                            (c >= '0' && c <= '9') || c == '_';
        if (!simple) return true;
    }
    return name.empty();
}

// Find a matching substring (case-sensitive or ASCII case-insensitive).
std::size_t find_substr(Text haystack, Text needle, std::size_t from, bool match_case) noexcept {
    if (needle.empty() || from + needle.size() > haystack.size()) return Text::npos;
    if (match_case) return haystack.find(needle, from);
    for (std::size_t i = from; i + needle.size() <= haystack.size(); ++i) {
        if (eq_ascii(haystack.substr(i, needle.size()), needle)) return i;
    }
    return Text::npos;
}

// Build worksheet .rels path from worksheet URI, e.g. "xl/worksheets/sheet1.xml" -> "xl/worksheets/_rels/sheet1.xml.rels".
auto worksheet_rels_uri(Environment& env, Text ws_uri, String& out) noexcept -> Expected<Text> {
    const auto slash = ws_uri.rfind('/');
    if (slash == Text::npos) return malformed;
    const Text dir = ws_uri.substr(0, slash + 1);
    const Text file = ws_uri.substr(slash + 1);
    if (!out.append(dir.data(), dir.size()) ||
        !out.append("_rels/", 6) ||
        !out.append(file.data(), file.size()) ||
        !out.append(".rels", 5)) {
        return budget;
    }
    return Text(out.data(), out.size());
}

auto prepare_external_hyperlink_rel(const Document& doc, const PackageRoot* parts,
                                    Text rels_uri, Text url, String& out_rid, String& out_xml,
                                    bool& out_is_new, bool& out_changed, Cancel cancel) noexcept -> Expected<void> {
    out_rid.clear();
    out_xml.clear();
    out_is_new = false;
    out_changed = false;
    if (!parts) return stale;
    auto existing_idx = parts->find(rels_uri);
    if (existing_idx) {
        auto blob = parts->items[*existing_idx].materialize(doc.env.blobs, cancel);
        if (!blob) return std::unexpected(blob.error());
        Text rxml = blob->text();
        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, rxml, {.cancel = cancel}); !r) return r;
        uint32_t max_id = 0;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship") continue;
            Text id = e->attr("Id");
            if (e->attr("TargetMode") == "External" && e->attr("Target") == url &&
                e->attr("Type").ends_with("/hyperlink") && !id.empty()) {
                if (!out_rid.append(id.data(), id.size())) return budget;
                return {};
            }
            if (id.starts_with("rId")) {
                unsigned n = 0;
                if (number(id.substr(3), n) && n > max_id) max_id = n;
            }
        }
        Writer rid_w(doc.env);
        rid_w << "rId" << (max_id + 1);
        if (!rid_w.good()) return budget;
        Text rid = rid_w.text();
        if (!out_rid.append(rid.data(), rid.size())) return budget;

        const auto close = rxml.rfind("</Relationships>");
        if (close == Text::npos) return malformed;
        Writer w(doc.env);
        w << rxml.substr(0, close)
          << R"(<Relationship Id=")" << rid
          << R"(" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target=")";
        w.escape_attr(url);
        w << R"(" TargetMode="External"/>)" << rxml.substr(close);
        if (!w.good()) return budget;
        if (auto vr = opc::validate_xml(doc.env.memory, w.text(), {.cancel = cancel}); !vr) return vr;
        if (!out_xml.append(w.text().data(), w.text().size())) return budget;
        out_changed = true;
        return {};
    }

    if (!out_rid.append("rId1", 4)) return budget;
    Writer w(doc.env);
    w << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
      << R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
      << R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target=")";
    w.escape_attr(url);
    w << R"(" TargetMode="External"/></Relationships>)";
    if (!w.good()) return budget;
    if (auto vr = opc::validate_xml(doc.env.memory, w.text(), {.cancel = cancel}); !vr) return vr;
    if (!out_xml.append(w.text().data(), w.text().size())) return budget;
    out_is_new = true;
    out_changed = true;
    return {};
}

auto commit_external_hyperlink_rel(Document& doc, PackageRoot* parts, HybridTxEngine* writer,
                                   Text rels_uri, Text rels_xml, bool is_new, Cancel cancel) noexcept -> Expected<void> {
    if (!parts) return stale;
    if (!is_new) return doc.write_xml(writer, rels_uri, rels_xml, cancel);
    auto mime = doc.env.blobs.copy("application/vnd.openxmlformats-package.relationships+xml", Budget::shared_baseline);
    if (!mime) return std::unexpected(mime.error());
    auto body = doc.env.blobs.copy(rels_xml, Budget::private_chunks);
    if (!body) return std::unexpected(body.error());
    if (auto r = parts->add(rels_uri, *mime, opc::RawBytes{std::move(*body)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();
    return {};
}

// Parse existing <mergeCells> block span and entries.
struct MergeSpan {
    std::size_t block_start{Text::npos};
    std::size_t block_end{Text::npos};
    Vec<CellRange> entries;
    explicit MergeSpan(Environment& env) noexcept : entries(env.memory, Budget::staging) {}
};

auto scan_merge_cells(Environment& env, Text xml, Cancel cancel, MergeSpan& out) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return r;
    bool in_merges = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return {};
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "mergeCells") {
                out.block_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                in_merges = true;
            } else if (in_merges && e->depth == 3 && e->local() == "mergeCell") {
                CellRange cr{};
                if (parse_range(e->attr("ref"), cr)) {
                    if (auto r = out.entries.push(cr); !r) return r;
                }
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "mergeCells") {
            out.block_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - xml.data());
            in_merges = false;
        }
    }
}

void emit_inline_cell(Writer& out, Text p, unsigned row, unsigned col, unsigned style, Text value) noexcept {
    out << "<" << p << "c r=\"";
    write_ref(out, row, col);
    out << "\"";
    if (style) out << " s=\"" << style << "\"";
    out << " t=\"inlineStr\"><" << p << "is><" << p << "t";
    if (preserve_space(value)) out << " xml:space=\"preserve\"";
    out << ">";
    out.escape_cell(value);
    out << "</" << p << "t></" << p << "is></" << p << "c>";
}

} // namespace

auto Document::merge_cells(HybridTxEngine* writer, Text locator, Text range) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    CellRange target{};
    if (!parse_range(range, target) || !fits(target) || (target.rows == 1 && target.cols == 1))
        return invalid;

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (source.xml.rfind("</worksheet>") == Text::npos) return stale;

    MergeSpan ms(env);
    if (auto r = scan_merge_cells(env, source.xml, cancel, ms); !r) return std::unexpected(r.error());

    for (std::size_t i = 0; i < ms.entries.size(); ++i) {
        if (ranges_equal(ms.entries[i], target)) return 0u;
        if (ranges_overlap(ms.entries[i], target)) return std::unexpected(InternalError::Conflict);
    }
    if (auto r = ms.entries.push(target); !r) return std::unexpected(r.error());

    Writer out(env);
    const Text p = source.prefix;
    auto emit_block = [&]() noexcept {
        out << "<" << p << "mergeCells count=\"" << ms.entries.size() << "\">";
        for (std::size_t i = 0; i < ms.entries.size(); ++i) {
            out << "<" << p << "mergeCell ref=\"";
            write_range_ref(out, ms.entries[i]);
            out << "\"/>";
        }
        out << "</" << p << "mergeCells>";
    };

    if (ms.block_start != Text::npos && ms.block_end != Text::npos) {
        out << source.xml.substr(0, ms.block_start);
        emit_block();
        out << source.xml.substr(ms.block_end);
    } else {
        constexpr Text kBefore[] = {
            "<phoneticPr", "<conditionalFormatting", "<dataValidations", "<hyperlinks",
            "<printOptions", "<pageMargins", "<pageSetup", "<headerFooter",
            "<rowBreaks", "<colBreaks", "<drawing", "<extLst", "</worksheet>"
        };
        const std::size_t pos = find_ws_insert_pos(source.xml, kBefore);
        if (pos == Text::npos) return malformed;
        out << source.xml.substr(0, pos);
        emit_block();
        out << source.xml.substr(pos);
    }
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return 1u;
}

auto Document::unmerge_cells(HybridTxEngine* writer, Text locator, Text range, Text kind) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    CellRange target{};
    if (!parse_range(range, target) || !fits(target)) return invalid;
    if (!kind.empty() && !eq_ascii(kind, "intersect") && !eq_ascii(kind, "exact")) return invalid;
    const bool exact = eq_ascii(kind, "exact");

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (source.xml.rfind("</worksheet>") == Text::npos) return stale;

    MergeSpan ms(env);
    if (auto r = scan_merge_cells(env, source.xml, cancel, ms); !r) return std::unexpected(r.error());
    if (ms.block_start == Text::npos || ms.block_end == Text::npos) return 0u;

    Vec<CellRange> kept(env.memory, Budget::staging);
    uint32_t removed = 0;
    for (std::size_t i = 0; i < ms.entries.size(); ++i) {
        const bool match = exact ? ranges_equal(ms.entries[i], target)
                                 : ranges_overlap(ms.entries[i], target);
        if (match) {
            ++removed;
        } else {
            if (auto r = kept.push(ms.entries[i]); !r) return std::unexpected(r.error());
        }
    }
    if (removed == 0) return 0u;

    Writer out(env);
    const Text p = source.prefix;
    out << source.xml.substr(0, ms.block_start);
    if (kept.size() > 0) {
        out << "<" << p << "mergeCells count=\"" << kept.size() << "\">";
        for (std::size_t i = 0; i < kept.size(); ++i) {
            out << "<" << p << "mergeCell ref=\"";
            write_range_ref(out, kept[i]);
            out << "\"/>";
        }
        out << "</" << p << "mergeCells>";
    }
    out << source.xml.substr(ms.block_end);
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return removed;
}

auto Document::move_range(HybridTxEngine* writer, Text locator, Text from, Text to) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    CellRange src{};
    if (!parse_range(from, src) || !fits(src)) return invalid;
    CellRange dst = src;
    if (!address(to, dst.row, dst.col)) {
        CellRange parsed_to{};
        if (!parse_range(to, parsed_to)) return invalid;
        dst.row = parsed_to.row;
        dst.col = parsed_to.col;
    }
    if (!fits(dst)) return invalid;
    if (src.row == dst.row && src.col == dst.col) return 0u;

    const int dr = static_cast<int>(dst.row) - static_cast<int>(src.row);
    const int dc = static_cast<int>(dst.col) - static_cast<int>(src.col);

    auto range_contained = [](CellRange inner, CellRange outer) noexcept {
        return inner.row >= outer.row && inner.row + inner.rows <= outer.row + outer.rows &&
               inner.col >= outer.col && inner.col + inner.cols <= outer.col + outer.cols;
    };

    // Preflight formula groups and merge regions before mutating anything.
    String moved_uri(env.memory, Budget::staging);
    Vec<CellRange> next_merges(env.memory, Budget::staging);
    bool merges_changed = false;
    {
        Worksheet check(*this);
        if (auto r = check.open(locator); !r) return std::unexpected(r.error());
        if (auto r = check.check_formula_groups(src); !r) return std::unexpected(r.error());
        if (auto r = check.check_formula_groups(dst); !r) return std::unexpected(r.error());
        if (!moved_uri.append(check.uri.data(), check.uri.size())) return budget;

        MergeSpan ms(env);
        if (auto r = scan_merge_cells(env, check.xml, cancel, ms); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < ms.entries.size(); ++i) {
            const CellRange m = ms.entries[i];
            if (range_contained(m, src)) {
                const CellRange shifted{static_cast<unsigned>(static_cast<int>(m.row) + dr),
                                        static_cast<unsigned>(static_cast<int>(m.col) + dc),
                                        m.rows, m.cols};
                if (!fits(shifted)) return invalid;
                if (!next_merges.push(shifted)) return budget;
                merges_changed = true;
            } else if (ranges_overlap(m, src)) {
                return std::unexpected(InternalError::Conflict);
            } else if (ranges_overlap(m, dst)) {
                if (!range_contained(m, dst)) return std::unexpected(InternalError::Conflict);
                merges_changed = true; // Overwritten by moved block.
            } else {
                if (!next_merges.push(m)) return budget;
            }
        }
    }

    // Read source cells (values, formulas, styles) into memory before clearing.
    RangeData data(env);
    if (auto r = read_range(locator, from, data, false); !r) return std::unexpected(r.error());

    String moved_sheet_buf(env.memory, Budget::staging);
    uint32_t moved_sheet_idx = 0;
    if (packaged()) {
        auto found = resolve_sheet_name_by_uri(*this, Text(moved_uri.data(), moved_uri.size()),
                                               moved_sheet_buf, moved_sheet_idx, cancel);
        if (!found) return std::unexpected(found.error());
    }
    const Text moved_sheet(moved_sheet_buf.data(), moved_sheet_buf.size());

    // Rewrite formulas inside the moved source block using move rules:
    // refs inside `src` shift even when '$' anchored; refs outside `src` stay unchanged.
    String rewritten_f(env.memory, Budget::staging);
    for (std::size_t idx = 0; idx < data.cells.size(); ++idx) {
        auto& cell = data.cells[idx];
        if (cell.kind != 4) continue;
        bool fc = false;
        if (auto r = rewrite_formula_for_move(env, cell.text, moved_sheet, true, src, dr, dc,
                                              rewritten_f, fc); !r) {
            return std::unexpected(r.error());
        }
        if (fc) {
            auto saved = keep(data.strings, Text(rewritten_f.data(), rewritten_f.size()));
            if (!saved) return std::unexpected(saved.error());
            cell.text = *saved;
        }
    }

    // Pre-build updated XML for other worksheets and xl/workbook.xml definedNames before mutating.
    struct PendingPart { Text uri; Text xml; };
    SlabArena pending_arena(env.memory, Budget::staging);
    Vec<PendingPart> pending_parts(env.memory, Budget::staging);
    if (packaged()) {
        if (auto rels = part("xl/_rels/workbook.xml.rels", cancel)) {
            opc::XmlPull lpull;
            if (auto r = lpull.open(env.memory, rels->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
            for (;;) {
                auto e = lpull.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" ||
                    e->ns() != "http://schemas.openxmlformats.org/package/2006/relationships") continue;
                if (e->attr("TargetMode") == "External" || !e->attr("Type").ends_with("/worksheet")) continue;
                Text target = e->attr("Target");
                if (target.empty()) continue;
                String norm(env.memory, Budget::staging);
                Text base = "xl/";
                if (target.starts_with('/')) { base = {}; target.remove_prefix(1); }
                else if (target.starts_with("../")) { base = {}; target.remove_prefix(3); }
                else if (target.starts_with("./")) target.remove_prefix(2);
                if ((!base.empty() && !norm.append(base.data(), base.size())) || !norm.append(target.data(), target.size()))
                    return budget;
                const Text ws_uri(norm.data(), norm.size());
                if (ws_uri == Text(moved_uri.data(), moved_uri.size())) continue;
                auto other_blob = part(ws_uri, cancel);
                if (!other_blob) continue;
                String updated_ws(env.memory, Budget::staging);
                bool ws_changed = false;
                if (auto r = rewrite_sheet_formulas_for_move(env, other_blob->text(), moved_sheet, false,
                                                             src, dr, dc, false, {}, cancel, updated_ws, ws_changed); !r)
                    return std::unexpected(r.error());
                if (ws_changed) {
                    auto ku = keep(pending_arena, ws_uri);
                    auto kx = keep(pending_arena, Text(updated_ws.data(), updated_ws.size()));
                    if (!ku || !kx) return budget;
                    if (!pending_parts.push({*ku, *kx})) return budget;
                }
            }
        }
        if (auto wb_blob = part("xl/workbook.xml", cancel)) {
            String updated_wb(env.memory, Budget::staging);
            bool wb_changed = false;
            if (auto r = rewrite_defined_names_for_move(env, wb_blob->text(), moved_sheet, moved_sheet_idx,
                                                        src, dr, dc, cancel, updated_wb, wb_changed); !r)
                return std::unexpected(r.error());
            if (wb_changed) {
                auto kx = keep(pending_arena, Text(updated_wb.data(), updated_wb.size()));
                if (!kx) return budget;
                if (!pending_parts.push({"xl/workbook.xml", *kx})) return budget;
            }
        }
    }

    // Temporarily clear moved/overwritten merges so writing moved cells into dst won't trip merged-slave guard.
    if (merges_changed) {
        Worksheet cur(*this);
        if (auto r = cur.open(locator); !r) return std::unexpected(r.error());
        MergeSpan ms(env);
        if (auto r = scan_merge_cells(env, cur.xml, cancel, ms); !r) return std::unexpected(r.error());
        if (ms.block_start != Text::npos && ms.block_end != Text::npos) {
            Writer out(env);
            out << cur.xml.substr(0, ms.block_start) << cur.xml.substr(ms.block_end);
            if (!out.good()) return budget;
            if (auto r = install_sheet(writer, cur.uri, out.text()); !r) return std::unexpected(r.error());
        }
    }

    Writer dst_ref_w(env);
    write_range_ref(dst_ref_w, dst);
    if (!dst_ref_w.good()) return budget;

    // Clear full source AND full destination rectangles so blank source cells replace old destination content.
    if (auto r = clear_range(writer, locator, from, "all"); !r) return std::unexpected(r.error());
    if (auto r = clear_range(writer, locator, dst_ref_w.text(), "all"); !r) return std::unexpected(r.error());

    const Matrix m{dst.row, dst.col, dst.rows, dst.cols, 0, data.cells.data(),
        [](const void* p, unsigned i) noexcept { return static_cast<const Cell*>(p)[i]; }};
    Receipt receipt{};
    if (auto r = write_matrix(writer, locator, m, receipt, false); !r) return std::unexpected(r.error());

    // Re-apply unmoved + shifted merges and rewrite unmoved same-sheet formulas referencing src.
    {
        Worksheet cur(*this);
        if (auto r = cur.open(locator); !r) return std::unexpected(r.error());
        String cur_xml(env.memory, Budget::staging);
        if (!cur_xml.append(cur.xml.data(), cur.xml.size())) return budget;

        String f_rewritten(env.memory, Budget::staging);
        bool f_changed = false;
        if (auto r = rewrite_sheet_formulas_for_move(env, Text(cur_xml.data(), cur_xml.size()),
                                                     moved_sheet, true, src, dr, dc, true, dst,
                                                     cancel, f_rewritten, f_changed); !r)
            return std::unexpected(r.error());
        if (f_changed) {
            cur_xml = std::move(f_rewritten);
        }

        if (merges_changed) {
            const Text xml_t(cur_xml.data(), cur_xml.size());
            MergeSpan ms(env);
            if (auto r = scan_merge_cells(env, xml_t, cancel, ms); !r) return std::unexpected(r.error());
            Writer out(env);
            const Text p = cur.prefix;
            auto emit_block = [&]() noexcept {
                if (next_merges.size() == 0) return;
                out << "<" << p << "mergeCells count=\"" << next_merges.size() << "\">";
                for (std::size_t i = 0; i < next_merges.size(); ++i) {
                    out << "<" << p << "mergeCell ref=\"";
                    write_range_ref(out, next_merges[i]);
                    out << "\"/>";
                }
                out << "</" << p << "mergeCells>";
            };
            if (ms.block_start != Text::npos && ms.block_end != Text::npos) {
                out << xml_t.substr(0, ms.block_start);
                emit_block();
                out << xml_t.substr(ms.block_end);
            } else {
                constexpr Text kBefore[] = {
                    "<phoneticPr", "<conditionalFormatting", "<dataValidations", "<hyperlinks",
                    "<printOptions", "<pageMargins", "<pageSetup", "<headerFooter",
                    "<rowBreaks", "<colBreaks", "<drawing", "<extLst", "</worksheet>"
                };
                const std::size_t pos = find_ws_insert_pos(xml_t, kBefore);
                if (pos == Text::npos) return malformed;
                out << xml_t.substr(0, pos);
                emit_block();
                out << xml_t.substr(pos);
            }
            if (!out.good()) return budget;
            cur_xml.clear();
            if (!cur_xml.append(out.text().data(), out.text().size())) return budget;
        }

        if (f_changed || merges_changed) {
            if (auto r = install_sheet(writer, cur.uri, Text(cur_xml.data(), cur_xml.size())); !r)
                return std::unexpected(r.error());
        }
    }

    // Commit pre-built cross-sheet formula updates and workbook definedNames.
    for (std::size_t i = 0; i < pending_parts.size(); ++i) {
        if (auto r = write_xml(writer, pending_parts[i].uri, pending_parts[i].xml, cancel); !r)
            return std::unexpected(r.error());
    }

    // Invalidate any remaining stale caches referencing src or dst across other sheets.
    if (packaged() && !moved_sheet.empty()) {
        const CellRange edited[2]{src, dst};
        if (auto r = invalidate_workbook_formula_caches(*this, writer, Text(moved_uri.data(), moved_uri.size()),
                                                        moved_sheet, edited, cancel); !r)
            return std::unexpected(r.error());
    }
    return static_cast<uint32_t>(data.cells.size());
}

auto Document::set_hyperlink(HybridTxEngine* writer, Text locator, const SheetHyperlinkSpec& spec) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    unsigned row = 0, col = 0;
    if (!address(spec.cell, row, col)) return invalid;
    if (!packaged()) return stale;

    const bool is_external = spec.has_url && !spec.url.empty();
    const bool is_internal = !is_external && (spec.has_target_sheet || spec.has_target_ref);
    if (is_external && !valid_external_url(spec.url)) return invalid;
    if ((spec.has_url && has_illegal_xml_char(spec.url)) ||
        (spec.has_target_sheet && has_illegal_xml_char(spec.target_sheet)) ||
        (spec.has_display_text && has_illegal_xml_char(spec.display_text)) ||
        (spec.has_tooltip && has_illegal_xml_char(spec.tooltip))) {
        return invalid;
    }

    CellRange target_ref_range{};
    if (is_internal) {
        const Text tref = (spec.has_target_ref && !spec.target_ref.empty()) ? spec.target_ref : Text("A1");
        if (!parse_range(tref, target_ref_range) || !fits(target_ref_range)) return invalid;
    }

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (source.xml.rfind("</worksheet>") == Text::npos) return stale;

    const bool update_display = (is_external || is_internal) && spec.has_display_text && !spec.display_text.empty();
    if (update_display) {
        if (auto r = source.check_formula_groups({row, col, 1, 1}); !r) return std::unexpected(r.error());
        if (auto r = source.check_merged_cell(row, col); !r) return std::unexpected(r.error());
    }

    // Build candidate worksheet XML in memory (updating display cell inline if requested).
    String candidate_ws(env.memory, Budget::staging);
    if (update_display) {
        if (auto r = source.scan({row, col, 1, 1}); !r) return std::unexpected(r.error());
        const Text p = source.prefix;
        Writer dw(env);
        std::size_t cursor = 0;
        auto until = [&](std::size_t pos) noexcept {
            dw << source.xml.substr(cursor, pos - cursor);
            cursor = pos;
        };
        auto consume = [&](Text span) noexcept {
            until(source.offset(span));
            cursor += span.size();
        };
        const bool sd_empty = source.data.ends_with("/>");
        if (sd_empty) {
            consume(source.data);
            dw << source.data.substr(0, source.data.size() - 2) << ">";
        }
        const bool row_present = source.rows.size() > 0 && source.rows[0].index == row;
        const bool row_close = !row_present || source.rows[0].start.ends_with("/>");
        if (row_present) {
            if (row_close) {
                consume(source.rows[0].start);
                dw << source.rows[0].start.substr(0, source.rows[0].start.size() - 2) << ">";
            }
            const bool cell_exists = source.rows[0].count > 0 && source.slots[source.rows[0].first].col == col;
            if (cell_exists) {
                const auto& slot = source.slots[source.rows[0].first];
                consume(slot.xml);
                emit_inline_cell(dw, p, row, col, slot.style, spec.display_text);
            } else {
                until(source.rows[0].insert ? source.rows[0].insert : source.offset(source.rows[0].start) + source.rows[0].start.size());
                emit_inline_cell(dw, p, row, col, 0, spec.display_text);
            }
        } else {
            until(source.insert);
            dw << "<" << p << "row r=\"" << (row + 1) << "\">";
            emit_inline_cell(dw, p, row, col, 0, spec.display_text);
        }
        if (row_close) dw << "</" << p << "row>";
        if (sd_empty) dw << "</" << p << "sheetData>";
        until(source.xml.size());
        if (!dw.good()) return budget;
        if (!candidate_ws.append(dw.text().data(), dw.text().size())) return budget;
    } else {
        if (!candidate_ws.append(source.xml.data(), source.xml.size())) return budget;
    }

    // Canonical uppercase cell ref (e.g. "A1").
    Writer ref_w(env);
    write_ref(ref_w, row, col);
    if (!ref_w.good()) return budget;
    const Text cell_ref = ref_w.text();

    // Pre-build & validate external hyperlink relationship XML before mutating anything.
    String rid_buf(env.memory, Budget::staging);
    String rels_uri_buf(env.memory, Budget::staging);
    String rels_xml_buf(env.memory, Budget::staging);
    bool rels_is_new = false, rels_changed = false;
    if (is_external) {
        auto rels_uri = worksheet_rels_uri(env, source.uri, rels_uri_buf);
        if (!rels_uri) return std::unexpected(rels_uri.error());
        if (auto r = prepare_external_hyperlink_rel(*this, parts_, *rels_uri, spec.url,
                                                    rid_buf, rels_xml_buf, rels_is_new, rels_changed, cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    // Parse existing <hyperlinks> block on candidate_ws.
    Text ws_xml(candidate_ws.data(), candidate_ws.size());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    std::size_t block_start = Text::npos, block_end = Text::npos;
    bool in_links = false;
    Vec<Text> kept_links(env.memory, Budget::staging);
    bool removed_existing = false;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "hyperlinks") {
                block_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                in_links = true;
            } else if (in_links && e->depth == 3 && e->local() == "hyperlink") {
                if (eq_ascii(e->attr("ref"), cell_ref)) {
                    removed_existing = true;
                } else {
                    if (auto r = kept_links.push(e->bytes); !r) return std::unexpected(r.error());
                }
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "hyperlinks") {
            block_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
            in_links = false;
        }
    }

    if (!is_external && !is_internal && !removed_existing) return 0u;

    const Text p = source.prefix;
    Writer new_entry(env);
    if (is_external || is_internal) {
        new_entry << "<" << p << "hyperlink ref=\"" << cell_ref << "\"";
        if (is_external) {
            new_entry << " r:id=\"" << Text(rid_buf.data(), rid_buf.size()) << "\"";
        } else {
            Writer loc_w(env);
            if (spec.has_target_sheet && !spec.target_sheet.empty()) {
                if (needs_sheet_quotes(spec.target_sheet)) {
                    loc_w << "'";
                    for (char c : spec.target_sheet) {
                        if (c == '\'') loc_w << "''";
                        else loc_w << Text(&c, 1);
                    }
                    loc_w << "'!";
                } else {
                    loc_w << spec.target_sheet << "!";
                }
            }
            write_range_ref(loc_w, target_ref_range);
            if (!loc_w.good()) return budget;
            new_entry << " location=\"";
            new_entry.escape_attr(loc_w.text());
            new_entry << "\"";
        }
        if (spec.has_display_text && !spec.display_text.empty()) {
            new_entry << " display=\"";
            new_entry.escape_attr(spec.display_text);
            new_entry << "\"";
        }
        if (spec.has_tooltip && !spec.tooltip.empty()) {
            new_entry << " tooltip=\"";
            new_entry.escape_attr(spec.tooltip);
            new_entry << "\"";
        }
        new_entry << "/>";
        if (!new_entry.good()) return budget;
    }

    // Ensure xmlns:r exists on <worksheet> if we emit r:id.
    String ws_with_ns(env.memory, Budget::staging);
    if (is_external && ws_xml.find("xmlns:r=") == Text::npos) {
        auto gt = ws_xml.find('>');
        if (gt != Text::npos && ws_xml.substr(0, gt).find("<worksheet") != Text::npos) {
            Writer nsw(env);
            nsw << ws_xml.substr(0, gt)
                << R"( xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships")"
                << ws_xml.substr(gt);
            if (!nsw.good()) return budget;
            Text t = nsw.text();
            const std::size_t added = t.size() - ws_xml.size();
            if (block_start != Text::npos) block_start += added;
            if (block_end != Text::npos) block_end += added;
            if (!ws_with_ns.append(t.data(), t.size())) return budget;
            ws_xml = Text(ws_with_ns.data(), ws_with_ns.size());
        }
    }

    Writer out(env);
    auto emit_links = [&]() noexcept {
        if (kept_links.size() == 0 && !(is_external || is_internal)) return;
        out << "<" << p << "hyperlinks>";
        for (std::size_t i = 0; i < kept_links.size(); ++i) out << kept_links[i];
        if (is_external || is_internal) out << new_entry.text();
        out << "</" << p << "hyperlinks>";
    };

    if (block_start != Text::npos && block_end != Text::npos) {
        out << ws_xml.substr(0, block_start);
        emit_links();
        out << ws_xml.substr(block_end);
    } else {
        constexpr Text kBefore[] = {
            "<printOptions", "<pageMargins", "<pageSetup", "<headerFooter",
            "<rowBreaks", "<colBreaks", "<drawing", "<extLst", "</worksheet>"
        };
        const std::size_t pos = find_ws_insert_pos(ws_xml, kBefore);
        if (pos == Text::npos) return malformed;
        out << ws_xml.substr(0, pos);
        emit_links();
        out << ws_xml.substr(pos);
    }
    if (!out.good()) return budget;

    // Invalidate dependent formula caches in the candidate XML if display text changed.
    Writer stripped(env);
    if (update_display) {
        const CellRange edited[]{{row, col, 1, 1}};
        if (auto r = invalidate_workbook_formula_caches(*this, writer, source.uri, source.name, edited,
                                                        cancel, out.text(), &stripped); !r)
            return std::unexpected(r.error());
    }
    const Text final_ws_t = stripped.size() ? stripped.text() : out.text();

    // Validate complete candidate worksheet XML BEFORE mutating rels or worksheet part.
    if (auto vr = opc::validate_xml(env.memory, final_ws_t, {.cancel = cancel}); !vr) {
        return std::unexpected(vr.error());
    }

    if (rels_changed) {
        if (rels_is_new && writer) {
            if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
        }
        if (auto r = commit_external_hyperlink_rel(*this, parts_, writer,
                                                   Text(rels_uri_buf.data(), rels_uri_buf.size()),
                                                   Text(rels_xml_buf.data(), rels_xml_buf.size()),
                                                   rels_is_new, cancel); !r) {
            return std::unexpected(r.error());
        }
    }
    if (auto r = install_sheet(writer, source.uri, final_ws_t, &source.part); !r) return std::unexpected(r.error());
    return 1u;
}

namespace {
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

auto substitute_placeholders(Environment& env, Text cur,
                             std::span<const SheetTemplateBinding> bindings,
                             const SheetTemplateTable* tbl, std::size_t tbl_row,
                             String& replaced, uint32_t& count) noexcept -> Expected<bool> {
    replaced.clear();
    bool cell_changed = false;
    std::size_t pos = 0;
    while (pos < cur.size()) {
        const auto open = cur.find("{{", pos);
        if (open == Text::npos) {
            if (!replaced.append(cur.data() + pos, cur.size() - pos)) return budget;
            break;
        }
        const auto close = cur.find("}}", open + 2);
        if (close == Text::npos) {
            if (!replaced.append(cur.data() + pos, cur.size() - pos)) return budget;
            break;
        }
        if (open > pos && !replaced.append(cur.data() + pos, open - pos)) return budget;
        Text key = cur.substr(open + 2, close - (open + 2));
        while (!key.empty() && (key.front() == ' ' || key.front() == '\t')) key.remove_prefix(1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.remove_suffix(1);
        bool matched = false;
        if (tbl && key.size() > tbl->key.size() + 1 &&
            key.substr(0, tbl->key.size()) == tbl->key && key[tbl->key.size()] == '.') {
            const Text col_name = key.substr(tbl->key.size() + 1);
            for (std::size_t ci = 0; ci < tbl->columns.size(); ++ci) {
                if (tbl->columns[ci] == col_name) {
                    const Text val = tbl->values[tbl_row * tbl->columns.size() + ci];
                    if (!val.empty() && !replaced.append(val.data(), val.size())) return budget;
                    matched = true;
                    cell_changed = true;
                    ++count;
                    break;
                }
            }
        }
        if (!matched) {
            for (const auto& b : bindings) {
                if (b.key == key) {
                    if (!b.value.empty() && !replaced.append(b.value.data(), b.value.size())) return budget;
                    matched = true;
                    cell_changed = true;
                    ++count;
                    break;
                }
            }
        }
        if (!matched) {
            const Text raw = cur.substr(open, close + 2 - open);
            if (!replaced.append(raw.data(), raw.size())) return budget;
        }
        pos = close + 2;
    }
    (void)env;
    return cell_changed;
}

auto find_row_table(Text text, std::span<const SheetTemplateTable> tables) noexcept -> const SheetTemplateTable* {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto open = text.find("{{", pos);
        if (open == Text::npos) break;
        const auto close = text.find("}}", open + 2);
        if (close == Text::npos) break;
        Text key = text.substr(open + 2, close - (open + 2));
        while (!key.empty() && (key.front() == ' ' || key.front() == '\t')) key.remove_prefix(1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.remove_suffix(1);
        for (const auto& tbl : tables) {
            if (key.size() > tbl.key.size() + 1 &&
                key.substr(0, tbl.key.size()) == tbl.key && key[tbl.key.size()] == '.') {
                const Text col_name = key.substr(tbl.key.size() + 1);
                for (const auto& col : tbl.columns) {
                    if (col == col_name) return &tbl;
                }
            }
        }
        pos = close + 2;
    }
    return nullptr;
}
} // namespace

auto Document::fill_sheet_template(HybridTxEngine* writer, Text locator,
                                   std::span<const SheetTemplateBinding> bindings,
                                   std::span<const SheetTemplateTable> tables) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    const CellRange full{0, 0, max_rows, max_cols};
    if (auto r = source.scan(full); !r) return std::unexpected(r.error());
    if (source.rows.size() == 0 || (bindings.empty() && tables.empty())) return 0u;

    // Scan existing cells to find text values via read_range on actual bounding box.
    unsigned min_r = max_rows, max_r = 0, min_c = max_cols, max_c = 0;
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        const auto& row = source.rows[i];
        if (row.count == 0) continue;
        min_r = std::min(min_r, row.index);
        max_r = std::max(max_r, row.index);
        min_c = std::min(min_c, source.slots[row.first].col);
        max_c = std::max(max_c, source.slots[row.first + row.count - 1].col);
    }
    if (min_r > max_r || min_c > max_c) return 0u;
    const CellRange bbox{min_r, min_c, max_r - min_r + 1, max_c - min_c + 1};
    if (uint64_t(bbox.rows) * bbox.cols > 1048576u) return std::unexpected(InternalError::SecurityLimit);

    Writer bbox_ref(env);
    write_range_ref(bbox_ref, bbox);
    if (!bbox_ref.good()) return budget;

    RangeData data(env);
    if (auto r = read_range(locator, bbox_ref.text(), data, false); !r) return std::unexpected(r.error());

    uint32_t replacements = 0;
    bool any_structural = false;
    int64_t row_shift = 0;
    Writer out(env);
    std::size_t cursor = 0;
    auto until = [&](std::size_t pos) noexcept {
        out << source.xml.substr(cursor, pos - cursor);
        cursor = pos;
    };
    auto consume = [&](Text span) noexcept {
        until(source.offset(span));
        cursor += span.size();
    };

    String replaced(env.memory, Budget::staging);
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& row = source.rows[i];
        const SheetTemplateTable* matched_table = nullptr;
        if (!tables.empty()) {
            for (std::size_t j = 0; j < row.count && !matched_table; ++j) {
                const auto& slot = source.slots[row.first + j];
                const std::size_t idx = size_t(row.index - bbox.row) * bbox.cols + (slot.col - bbox.col);
                if (idx >= data.cells.size()) continue;
                const auto& cell = data.cells[idx];
                if (cell.kind == 2 && cell.text.find("{{") != Text::npos) {
                    matched_table = find_row_table(cell.text, tables);
                }
            }
        }

        const std::size_t row_start = source.offset(row.start);
        std::size_t row_end = row_start + row.start.size();
        if (row.insert < source.xml.size() && source.xml[row.insert] == '<') {
            const std::size_t gt = source.xml.find('>', row.insert);
            if (gt != Text::npos) row_end = gt + 1;
        }

        auto emit_row_with_index = [&](unsigned out_row, const SheetTemplateTable* tbl, std::size_t tbl_row) noexcept -> Expected<void> {
            char row_buf[16];
            auto [p, ec] = std::to_chars(row_buf, row_buf + sizeof(row_buf), out_row + 1);
            if (ec != std::errc{}) return invalid;
            const Text row_num_text(row_buf, static_cast<std::size_t>(p - row_buf));
            emit_rewritten_r_attr(out, row.start, row_num_text);
            for (std::size_t j = 0; j < row.count; ++j) {
                const auto& slot = source.slots[row.first + j];
                const std::size_t idx = size_t(row.index - bbox.row) * bbox.cols + (slot.col - bbox.col);
                bool emitted = false;
                if (idx < data.cells.size()) {
                    const auto& cell = data.cells[idx];
                    if (cell.kind == 2 && cell.text.find("{{") != Text::npos) {
                        auto changed = substitute_placeholders(env, cell.text, bindings, tbl, tbl_row, replaced, replacements);
                        if (!changed) return std::unexpected(changed.error());
                        if (*changed) {
                            emit_inline_cell(out, source.prefix, out_row, slot.col, slot.style,
                                             Text(replaced.data(), replaced.size()));
                            emitted = true;
                        }
                    }
                }
                if (!emitted) {
                    Writer ref_w(env);
                    write_ref(ref_w, out_row, slot.col);
                    if (!ref_w.good()) return budget;
                    emit_rewritten_r_attr(out, slot.xml, ref_w.text());
                }
            }
            out << "</" << source.prefix << "row>";
            return {};
        };

        if (matched_table) {
            until(row_start);
            cursor = row_end;
            any_structural = true;
            for (std::size_t tr = 0; tr < matched_table->row_count; ++tr) {
                if (cancel.requested()) return cancelled;
                const int64_t next_row = int64_t(row.index) + row_shift + int64_t(tr);
                if (next_row < 0 || next_row >= int64_t(max_rows)) return std::unexpected(InternalError::SecurityLimit);
                if (auto r = emit_row_with_index(static_cast<unsigned>(next_row), matched_table, tr); !r) {
                    return std::unexpected(r.error());
                }
            }
            row_shift += int64_t(matched_table->row_count) - 1;
        } else if (row_shift != 0) {
            until(row_start);
            cursor = row_end;
            const int64_t next_row = int64_t(row.index) + row_shift;
            if (next_row < 0 || next_row >= int64_t(max_rows)) return std::unexpected(InternalError::SecurityLimit);
            if (auto r = emit_row_with_index(static_cast<unsigned>(next_row), nullptr, 0); !r) {
                return std::unexpected(r.error());
            }
        } else {
            for (std::size_t j = 0; j < row.count; ++j) {
                if (cancel.requested()) return cancelled;
                const auto& slot = source.slots[row.first + j];
                const std::size_t idx = size_t(row.index - bbox.row) * bbox.cols + (slot.col - bbox.col);
                if (idx >= data.cells.size()) continue;
                const auto& cell = data.cells[idx];
                if (cell.kind != 2 || cell.text.find("{{") == Text::npos) continue;
                auto changed = substitute_placeholders(env, cell.text, bindings, nullptr, 0, replaced, replacements);
                if (!changed) return std::unexpected(changed.error());
                if (*changed) {
                    consume(slot.xml);
                    emit_inline_cell(out, source.prefix, row.index, slot.col, slot.style,
                                     Text(replaced.data(), replaced.size()));
                }
            }
        }
    }

    if (replacements == 0 && !any_structural) return 0u;
    until(source.xml.size());
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return replacements > 0 ? replacements : 1u;
}

auto Document::replace_sheet_text(HybridTxEngine* writer, Text locator,
                                  const SheetReplaceTextOptions& opts) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (opts.old_text.empty()) return invalid;

    CellRange target{0, 0, max_rows, max_cols};
    if (opts.has_range) {
        if (!parse_range(opts.range, target) || !fits(target)) return invalid;
    }

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.scan(target); !r) return std::unexpected(r.error());
    if (source.rows.size() == 0) return 0u;

    unsigned min_r = max_rows, max_r = 0, min_c = max_cols, max_c = 0;
    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        const auto& row = source.rows[i];
        if (row.count == 0) continue;
        min_r = std::min(min_r, row.index);
        max_r = std::max(max_r, row.index);
        min_c = std::min(min_c, source.slots[row.first].col);
        max_c = std::max(max_c, source.slots[row.first + row.count - 1].col);
    }
    if (min_r > max_r || min_c > max_c) return 0u;
    const CellRange bbox{min_r, min_c, max_r - min_r + 1, max_c - min_c + 1};
    if (uint64_t(bbox.rows) * bbox.cols > 1048576u) return std::unexpected(InternalError::SecurityLimit);

    Writer bbox_ref(env);
    write_range_ref(bbox_ref, bbox);
    if (!bbox_ref.good()) return budget;

    RangeData data(env);
    if (auto r = read_range(locator, bbox_ref.text(), data, false); !r) return std::unexpected(r.error());

    uint32_t replacements = 0;
    Writer out(env);
    std::size_t cursor = 0;
    auto until = [&](std::size_t pos) noexcept {
        out << source.xml.substr(cursor, pos - cursor);
        cursor = pos;
    };
    auto consume = [&](Text span) noexcept {
        until(source.offset(span));
        cursor += span.size();
    };

    for (std::size_t i = 0; i < source.rows.size(); ++i) {
        const auto& row = source.rows[i];
        for (std::size_t j = 0; j < row.count; ++j) {
            if (cancel.requested()) return cancelled;
            if (opts.has_max_replacements && opts.max_replacements > 0 && replacements >= opts.max_replacements) break;
            const auto& slot = source.slots[row.first + j];
            const std::size_t idx = size_t(row.index - bbox.row) * bbox.cols + (slot.col - bbox.col);
            if (idx >= data.cells.size()) continue;
            const auto& cell = data.cells[idx];
            if (cell.kind != 2) continue;

            if (opts.match_entire_cell) {
                const bool eq = opts.match_case ? (cell.text == opts.old_text)
                                                : eq_ascii(cell.text, opts.old_text);
                if (!eq) continue;
                consume(slot.xml);
                emit_inline_cell(out, source.prefix, row.index, slot.col, slot.style, opts.new_text);
                ++replacements;
                continue;
            }

            std::size_t hit = find_substr(cell.text, opts.old_text, 0, opts.match_case);
            if (hit == Text::npos) continue;

            String replaced(env.memory, Budget::staging);
            std::size_t pos = 0;
            while (hit != Text::npos) {
                if (opts.has_max_replacements && opts.max_replacements > 0 && replacements >= opts.max_replacements) break;
                if (hit > pos && !replaced.append(cell.text.data() + pos, hit - pos)) return budget;
                if (!opts.new_text.empty() && !replaced.append(opts.new_text.data(), opts.new_text.size())) return budget;
                ++replacements;
                pos = hit + opts.old_text.size();
                hit = find_substr(cell.text, opts.old_text, pos, opts.match_case);
            }
            if (pos < cell.text.size() && !replaced.append(cell.text.data() + pos, cell.text.size() - pos)) return budget;
            consume(slot.xml);
            emit_inline_cell(out, source.prefix, row.index, slot.col, slot.style,
                             Text(replaced.data(), replaced.size()));
        }
    }

    if (replacements == 0) return 0u;
    until(source.xml.size());
    if (!out.good()) return budget;
    if (auto r = install_sheet(writer, source.uri, out.text()); !r) return std::unexpected(r.error());
    return replacements;
}

} // namespace ox
