/**
 * @file PrintProtect.cpp
 * @brief Spreadsheet worksheet/workbook protection and print setup configuration.
 */

#include "Worksheet.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ox {
namespace {

using namespace ox::sheet;
using Kind = opc::Event::Kind;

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

auto patch_open_tag_attr(Environment& env, String& tag, Text attr_name, Text value) noexcept -> Expected<void> {
    String next(env.memory, Budget::staging);
    if (auto r = set_or_replace_attr(env, Text(tag.data(), tag.size()), attr_name, value, next); !r) return r;
    tag = std::move(next);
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

Text excel_legacy_password_hash(Text pwd, char (&buf)[5]) noexcept {
    uint16_t hash = 0;
    for (int i = static_cast<int>(pwd.size()) - 1; i >= 0; --i) {
        hash = static_cast<uint16_t>(((hash >> 14) & 0x01u) | ((hash << 1) & 0x7FFFu));
        hash ^= static_cast<uint8_t>(pwd[static_cast<std::size_t>(i)]);
    }
    hash = static_cast<uint16_t>(((hash >> 14) & 0x01u) | ((hash << 1) & 0x7FFFu));
    hash ^= static_cast<uint16_t>(pwd.size());
    hash ^= 0xCE4Bu;
    std::snprintf(buf, sizeof(buf), "%04X", static_cast<unsigned>(hash));
    return Text(buf, 4);
}

struct Span {
    std::size_t start{Text::npos};
    std::size_t end{Text::npos};
};

Span find_child_at_depth2(Environment& env, Text xml, Text local_name, Cancel cancel) noexcept {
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

std::size_t find_insert_before_depth2(Environment& env, Text xml, std::span<const Text> after_names, Cancel cancel) noexcept {
    opc::XmlPull p;
    if (!p.open(env.memory, xml, {.cancel = cancel})) return Text::npos;
    std::size_t root_end = Text::npos;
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
            root_end = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        }
    }
    return root_end;
}

auto replace_or_insert_child(Environment& env, Text xml, Text local_name, Text replacement,
                             std::span<const Text> after_names, String& out, Cancel cancel) noexcept -> Expected<void> {
    const Span cur = find_child_at_depth2(env, xml, local_name, cancel);
    Writer w(env);
    if (cur.start != Text::npos) {
        w << xml.substr(0, cur.start) << replacement << xml.substr(cur.end);
    } else if (!replacement.empty()) {
        const std::size_t pos = find_insert_before_depth2(env, xml, after_names, cancel);
        if (pos == Text::npos) return malformed;
        w << xml.substr(0, pos) << replacement << xml.substr(pos);
    } else {
        w << xml;
    }
    if (!w.good()) return budget;
    if (auto r = out.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
    return {};
}

auto extract_open_tag_at_depth2(Environment& env, Text xml, Text local_name, Span& span,
                                String& out_tag, Cancel cancel) noexcept -> Expected<bool> {
    span = find_child_at_depth2(env, xml, local_name, cancel);
    if (span.start == Text::npos) return false;
    const Text blk = xml.substr(span.start, span.end - span.start);
    opc::XmlPull p;
    if (auto r = p.open(env.memory, blk, {.cancel = cancel}); !r) return std::unexpected(r.error());
    auto ev = p.next();
    if (!ev || ev->kind != Kind::Start) return malformed;
    out_tag.clear();
    if (auto r = out_tag.append(ev->bytes.data(), ev->bytes.size()); !r) return std::unexpected(r.error());
    return true;
}

auto splice_open_tag(Environment& env, Text xml, const Span& span, Text orig_open_tag_prefix_ignored,
                     Text new_open_tag, String& out) noexcept -> Expected<void> {
    (void)orig_open_tag_prefix_ignored;
    const Text blk = xml.substr(span.start, span.end - span.start);
    const std::size_t gt = blk.find('>');
    if (gt == Text::npos) return malformed;
    const Text tail = blk.substr(gt + 1u);
    Writer w(env);
    w << xml.substr(0, span.start) << new_open_tag << tail << xml.substr(span.end);
    if (!w.good()) return budget;
    out.clear();
    if (auto r = out.append(w.text().data(), w.text().size()); !r) return std::unexpected(r.error());
    return {};
}

bool parse_paper_size_code(Text spec, uint32_t& code) noexcept {
    if (spec.empty()) return false;
    unsigned n = 0;
    if (number(spec, n) && n >= 1 && n <= 118) {
        code = n;
        return true;
    }
    if (eq_ascii(spec, "letter")) { code = 1; return true; }
    if (eq_ascii(spec, "tabloid")) { code = 3; return true; }
    if (eq_ascii(spec, "ledger")) { code = 4; return true; }
    if (eq_ascii(spec, "legal")) { code = 5; return true; }
    if (eq_ascii(spec, "statement")) { code = 6; return true; }
    if (eq_ascii(spec, "executive")) { code = 7; return true; }
    if (eq_ascii(spec, "a3")) { code = 8; return true; }
    if (eq_ascii(spec, "a4")) { code = 9; return true; }
    if (eq_ascii(spec, "a5")) { code = 11; return true; }
    if (eq_ascii(spec, "b4")) { code = 12; return true; }
    if (eq_ascii(spec, "b5")) { code = 13; return true; }
    return false;
}

bool valid_orientation(Text s) noexcept {
    return eq_ascii(s, "portrait") || eq_ascii(s, "landscape") || eq_ascii(s, "default");
}

Text canonical_orientation(Text s) noexcept {
    if (eq_ascii(s, "portrait")) return "portrait";
    if (eq_ascii(s, "landscape")) return "landscape";
    return "default";
}

void write_sheet_prefix(Writer& w, Text sheet_name) noexcept {
    bool need_quote = sheet_name.empty() || (sheet_name[0] >= '0' && sheet_name[0] <= '9');
    for (char c : sheet_name) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            need_quote = true;
            break;
        }
    }
    if (need_quote) {
        w << "'";
        for (std::size_t i = 0; i < sheet_name.size(); ++i) {
            if (sheet_name[i] == '\'') w << "''";
            else w << sheet_name.substr(i, 1);
        }
        w << "'!";
    } else {
        w << sheet_name << "!";
    }
}

void write_abs_range(Writer& w, const CellRange& r) noexcept {
    w << "$";
    write_col_letters(w, r.col);
    w << "$" << (r.row + 1u);
    if (r.rows > 1 || r.cols > 1) {
        w << ":$";
        write_col_letters(w, r.col + r.cols - 1u);
        w << "$" << (r.row + r.rows);
    }
}

auto upsert_workbook_defined_name(Document& doc, HybridTxEngine* writer, Text name,
                                  uint32_t local_sheet_id, Text formula, Cancel cancel) noexcept -> Expected<void> {
    auto wb = doc.part("xl/workbook.xml", cancel);
    if (!wb) return std::unexpected(wb.error());
    const Text wb_xml = wb->text();

    Writer entry(doc.env);
    entry << "<definedName name=\"";
    write_xml_escaped(entry, name);
    entry << "\" localSheetId=\"" << local_sheet_id << "\">";
    write_xml_escaped(entry, formula);
    entry << "</definedName>";
    if (!entry.good()) return budget;

    const Span dn_span = find_child_at_depth2(doc.env, wb_xml, "definedNames", cancel);
    Writer out(doc.env);
    if (dn_span.start != Text::npos) {
        const Text block = wb_xml.substr(dn_span.start, dn_span.end - dn_span.start);
        opc::XmlPull p;
        if (auto r = p.open(doc.env.memory, block, {.cancel = cancel}); !r) return std::unexpected(r.error());
        out << wb_xml.substr(0, dn_span.start) << "<definedNames>";
        for (;;) {
            auto ev = p.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start && ev->depth == 2 && ev->local() == "definedName") {
                const Text nm = ev->attr("name");
                const Text ls = ev->attr("localSheetId");
                unsigned lsi = UINT32_MAX;
                const bool has_ls = !ls.empty() && number(ls, lsi);
                auto op = p.opaque(*ev);
                if (!op) return std::unexpected(op.error());
                if (eq_ascii(nm, name) && has_ls && lsi == local_sheet_id) {
                    continue;
                }
                out << op->bytes;
            }
        }
        out << entry.text() << "</definedNames>" << wb_xml.substr(dn_span.end);
    } else {
        static constexpr Text kAfterDN[] = {
            "functionGroups", "externalReferences", "calcPr", "oleSize",
            "customWorkbookViews", "pivotCaches", "smartTagPr", "smartTagTypes",
            "webPublishing", "fileRecoveryPr", "webPublishObjects", "extLst"
        };
        const std::size_t pos = find_insert_before_depth2(doc.env, wb_xml, kAfterDN, cancel);
        if (pos == Text::npos) return malformed;
        out << wb_xml.substr(0, pos) << "<definedNames>" << entry.text() << "</definedNames>" << wb_xml.substr(pos);
    }
    if (!out.good()) return budget;
    return doc.write_xml(writer, "xl/workbook.xml", out.text(), cancel);
}

auto ensure_fit_to_page_sheet_pr(Environment& env, Text ws_xml, bool fit_to_page,
                                 String& out, Cancel cancel) noexcept -> Expected<void> {
    const Text val = fit_to_page ? Text("1") : Text("0");
    const Span cur = find_child_at_depth2(env, ws_xml, "sheetPr", cancel);
    if (cur.start != Text::npos) {
        const Text blk = ws_xml.substr(cur.start, cur.end - cur.start);
        opc::XmlPull p;
        if (auto r = p.open(env.memory, blk, {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto ev = p.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == Kind::Finished) break;
            if (ev->kind == Kind::Start && ev->depth == 2 && ev->local() == "pageSetUpPr") {
                const std::size_t ps_start = static_cast<std::size_t>(ev->bytes.data() - blk.data());
                const std::size_t ps_end = ps_start + ev->bytes.size();
                String patched(env.memory, Budget::staging);
                if (auto pr = set_or_replace_attr(env, ev->bytes, "fitToPage", val, patched); !pr) {
                    return std::unexpected(pr.error());
                }
                Writer w(env);
                w << ws_xml.substr(0, cur.start + ps_start) << Text(patched.data(), patched.size())
                  << ws_xml.substr(cur.start + ps_end);
                if (!w.good()) return budget;
                if (auto ar = out.append(w.text().data(), w.text().size()); !ar) return std::unexpected(ar.error());
                return {};
            }
        }
        if (!fit_to_page) {
            if (auto ar = out.append(ws_xml.data(), ws_xml.size()); !ar) return std::unexpected(ar.error());
            return {};
        }
        Writer w(env);
        if (blk.ends_with("/>")) {
            w << ws_xml.substr(0, cur.end - 2) << "><pageSetUpPr fitToPage=\"1\"/></sheetPr>" << ws_xml.substr(cur.end);
        } else {
            const auto close = blk.rfind("</sheetPr>");
            if (close == Text::npos) return malformed;
            w << ws_xml.substr(0, cur.start + close) << "<pageSetUpPr fitToPage=\"1\"/>"
              << ws_xml.substr(cur.start + close);
        }
        if (!w.good()) return budget;
        if (auto ar = out.append(w.text().data(), w.text().size()); !ar) return std::unexpected(ar.error());
        return {};
    }
    if (!fit_to_page) {
        if (auto ar = out.append(ws_xml.data(), ws_xml.size()); !ar) return std::unexpected(ar.error());
        return {};
    }
    static constexpr Text kAfterSheetPr[] = {
        "dimension", "sheetViews", "sheetFormatPr", "cols", "sheetData", "extLst"
    };
    return replace_or_insert_child(env, ws_xml, "sheetPr", "<sheetPr><pageSetUpPr fitToPage=\"1\"/></sheetPr>",
                                   kAfterSheetPr, out, cancel);
}

} // namespace

auto Document::protect_sheet(HybridTxEngine* writer, Text locator,
                             const SheetProtectOptions& opt) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (opt.scope > 1 || opt.action > 1) return invalid;

    // Reject mismatched scope-specific flags.
    const bool has_wb_flags = opt.has_lock_structure || opt.has_lock_windows;
    const bool has_ws_flags = opt.has_select_locked_cells || opt.has_select_unlocked_cells ||
                              opt.has_format_cells || opt.has_sort || opt.has_autofilter;
    if (opt.scope == 1 && has_ws_flags) return invalid;
    if (opt.scope == 0 && has_wb_flags) return invalid;

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    if (opt.scope == 1) {
        auto wb = part("xl/workbook.xml", cancel);
        if (!wb) return std::unexpected(wb.error());
        const Text wb_xml = wb->text();
        const Span existing = find_child_at_depth2(env, wb_xml, "workbookProtection", cancel);

        if (opt.action == 1) {
            if (existing.start == Text::npos) return 0u;
            if (opt.has_password && !opt.password.empty()) {
                opc::XmlPull p;
                if (p.open(env.memory, wb_xml.substr(existing.start, existing.end - existing.start), {.cancel = cancel})) {
                    if (auto ev = p.next(); ev && ev->kind == Kind::Start) {
                        const Text stored = ev->attr("workbookPassword");
                        char hbuf[5];
                        if (!stored.empty() && !eq_ascii(stored, excel_legacy_password_hash(opt.password, hbuf))) {
                            return invalid;
                        }
                    }
                }
            }
            Writer w(env);
            w << wb_xml.substr(0, existing.start) << wb_xml.substr(existing.end);
            if (!w.good()) return budget;
            if (auto r = write_xml(writer, "xl/workbook.xml", w.text(), cancel); !r) return std::unexpected(r.error());
            return 1u;
        }

        Writer tag(env);
        tag << "<workbookProtection";
        if (opt.has_password && !opt.password.empty()) {
            char hbuf[5];
            tag << " workbookPassword=\"" << excel_legacy_password_hash(opt.password, hbuf) << "\"";
        }
        const bool lock_struct = opt.has_lock_structure ? opt.lock_structure : true;
        if (lock_struct) tag << " lockStructure=\"1\"";
        if (opt.has_lock_windows && opt.lock_windows) tag << " lockWindows=\"1\"";
        tag << "/>";
        if (!tag.good()) return budget;

        static constexpr Text kAfterWbProt[] = {
            "bookViews", "sheets", "functionGroups", "externalReferences", "definedNames", "calcPr", "extLst"
        };
        String out(env.memory, Budget::staging);
        if (auto r = replace_or_insert_child(env, wb_xml, "workbookProtection", tag.text(), kAfterWbProt, out, cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = write_xml(writer, "xl/workbook.xml", Text(out.data(), out.size()), cancel); !r) {
            return std::unexpected(r.error());
        }
        return 1u;
    }

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());
    const Text ws_xml = ws.xml;
    const Span existing = find_child_at_depth2(env, ws_xml, "sheetProtection", cancel);

    if (opt.action == 1) {
        if (existing.start == Text::npos) return 0u;
        if (opt.has_password && !opt.password.empty()) {
            opc::XmlPull p;
            if (p.open(env.memory, ws_xml.substr(existing.start, existing.end - existing.start), {.cancel = cancel})) {
                if (auto ev = p.next(); ev && ev->kind == Kind::Start) {
                    const Text stored = ev->attr("password");
                    char hbuf[5];
                    if (!stored.empty() && !eq_ascii(stored, excel_legacy_password_hash(opt.password, hbuf))) {
                        return invalid;
                    }
                }
            }
        }
        Writer w(env);
        w << ws_xml.substr(0, existing.start) << ws_xml.substr(existing.end);
        if (!w.good()) return budget;
        if (auto r = write_xml(writer, ws.uri, w.text(), cancel); !r) return std::unexpected(r.error());
        return 1u;
    }

    Writer tag(env);
    tag << "<sheetProtection";
    if (opt.has_password && !opt.password.empty()) {
        char hbuf[5];
        tag << " password=\"" << excel_legacy_password_hash(opt.password, hbuf) << "\"";
    }
    tag << " sheet=\"1\" objects=\"1\" scenarios=\"1\"";
    if (opt.has_select_locked_cells) tag << " selectLockedCells=\"" << (opt.select_locked_cells ? "0" : "1") << "\"";
    if (opt.has_select_unlocked_cells) tag << " selectUnlockedCells=\"" << (opt.select_unlocked_cells ? "0" : "1") << "\"";
    if (opt.has_format_cells) tag << " formatCells=\"" << (opt.format_cells ? "0" : "1") << "\"";
    if (opt.has_sort) tag << " sort=\"" << (opt.sort ? "0" : "1") << "\"";
    if (opt.has_autofilter) tag << " autoFilter=\"" << (opt.autofilter ? "0" : "1") << "\"";
    tag << "/>";
    if (!tag.good()) return budget;

    static constexpr Text kAfterSheetProt[] = {
        "protectedRanges", "scenarios", "autoFilter", "sortState", "dataConsolidate",
        "customSheetViews", "mergeCells", "phoneticPr", "conditionalFormatting",
        "dataValidations", "hyperlinks", "printOptions", "pageMargins", "pageSetup",
        "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches",
        "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF",
        "drawingHF", "picture", "oleObjects", "controls", "webPublishItems",
        "tableParts", "extLst"
    };
    String out(env.memory, Budget::staging);
    if (auto r = replace_or_insert_child(env, ws_xml, "sheetProtection", tag.text(), kAfterSheetProt, out, cancel); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = write_xml(writer, ws.uri, Text(out.data(), out.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::configure_sheet_print(HybridTxEngine* writer, Text locator,
                                     const SheetPrintOptions& opt) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    uint32_t paper_code = 0;
    if (opt.has_paper_size && !opt.paper_size.empty()) {
        if (!parse_paper_size_code(opt.paper_size, paper_code)) return invalid;
    }
    if (opt.has_orientation && !opt.orientation.empty()) {
        if (!valid_orientation(opt.orientation)) return invalid;
    }
    if (opt.has_scale && (opt.scale < 10u || opt.scale > 400u)) return invalid;
    if (opt.has_title_rows && (opt.title_row_start == 0 || opt.title_row_end < opt.title_row_start || opt.title_row_end > max_rows)) {
        return invalid;
    }
    if (opt.has_title_cols && (opt.title_col_start == 0 || opt.title_col_end < opt.title_col_start || opt.title_col_end > max_cols)) {
        return invalid;
    }
    for (uint32_t rb : opt.row_page_breaks) {
        if (rb == 0 || rb > max_rows) return invalid;
    }
    for (uint32_t cb : opt.col_page_breaks) {
        if (cb == 0 || cb > max_cols) return invalid;
    }
    for (std::size_t i = 0; i < opt.print_area.size(); ++i) {
        CellRange rng{};
        if (!parse_range(opt.print_area[i], rng) || !fits(rng)) return invalid;
    }

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    uint32_t sheet_idx = 0;
    String sheet_nm_buf(env.memory, Budget::staging);
    if (!opt.print_area.empty() || opt.has_title_rows || opt.has_title_cols) {
        auto found = sheet::resolve_sheet_name_by_uri(*this, ws.uri, sheet_nm_buf, sheet_idx, cancel);
        if (!found) return std::unexpected(found.error());
        if (!*found) return stale;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    String cur_buf(env.memory, Budget::staging);
    if (auto r = cur_buf.append(ws.xml.data(), ws.xml.size()); !r) return std::unexpected(r.error());
    uint32_t changed = 0;

    auto apply_step = [&](Text child_name, Text replacement, std::span<const Text> after_names) noexcept -> Expected<void> {
        String next(env.memory, Budget::staging);
        if (auto r = replace_or_insert_child(env, Text(cur_buf.data(), cur_buf.size()), child_name,
                                             replacement, after_names, next, cancel); !r) {
            return r;
        }
        cur_buf = std::move(next);
        return {};
    };

    // 1. fitToPage in <sheetPr>: enable for fit_width/fit_height, disable for explicit scale.
    if (opt.has_fit_width || opt.has_fit_height) {
        String next(env.memory, Budget::staging);
        if (auto r = ensure_fit_to_page_sheet_pr(env, Text(cur_buf.data(), cur_buf.size()), true, next, cancel); !r) {
            return std::unexpected(r.error());
        }
        cur_buf = std::move(next);
    } else if (opt.has_scale) {
        String next(env.memory, Budget::staging);
        if (auto r = ensure_fit_to_page_sheet_pr(env, Text(cur_buf.data(), cur_buf.size()), false, next, cancel); !r) {
            return std::unexpected(r.error());
        }
        cur_buf = std::move(next);
    }

    // 2. <printOptions> (patch existing attributes in place to preserve unrelated settings)
    if (opt.has_grid_lines || opt.has_headings || opt.has_horiz_centered || opt.has_vert_centered) {
        const Text cur_xml(cur_buf.data(), cur_buf.size());
        Span po_span{};
        String po_tag(env.memory, Budget::staging);
        auto has_po = extract_open_tag_at_depth2(env, cur_xml, "printOptions", po_span, po_tag, cancel);
        if (!has_po) return std::unexpected(has_po.error());
        if (*has_po) {
            if (opt.has_horiz_centered) {
                if (auto r = patch_open_tag_attr(env, po_tag, "horizontalCentered", opt.horiz_centered ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            if (opt.has_vert_centered) {
                if (auto r = patch_open_tag_attr(env, po_tag, "verticalCentered", opt.vert_centered ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            if (opt.has_headings) {
                if (auto r = patch_open_tag_attr(env, po_tag, "headings", opt.headings ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            if (opt.has_grid_lines) {
                if (auto r = patch_open_tag_attr(env, po_tag, "gridLines", opt.grid_lines ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            String next(env.memory, Budget::staging);
            if (auto r = splice_open_tag(env, cur_xml, po_span, {}, Text(po_tag.data(), po_tag.size()), next); !r) {
                return std::unexpected(r.error());
            }
            cur_buf = std::move(next);
        } else {
            Writer po(env);
            po << "<printOptions";
            if (opt.has_horiz_centered) po << " horizontalCentered=\"" << (opt.horiz_centered ? "1" : "0") << "\"";
            if (opt.has_vert_centered) po << " verticalCentered=\"" << (opt.vert_centered ? "1" : "0") << "\"";
            if (opt.has_headings) po << " headings=\"" << (opt.headings ? "1" : "0") << "\"";
            if (opt.has_grid_lines) po << " gridLines=\"" << (opt.grid_lines ? "1" : "0") << "\"";
            po << "/>";
            if (!po.good()) return budget;
            static constexpr Text kAfterPO[] = {
                "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks",
                "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing",
                "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects",
                "controls", "webPublishItems", "tableParts", "extLst"
            };
            if (auto r = apply_step("printOptions", po.text(), kAfterPO); !r) return std::unexpected(r.error());
        }
        ++changed;
    }

    // 3. <pageSetup> (patch existing attributes in place to preserve unrelated settings)
    const bool has_ps = (paper_code != 0) || (opt.has_orientation && !opt.orientation.empty()) ||
                        opt.has_scale || opt.has_fit_width || opt.has_fit_height ||
                        opt.has_first_page || opt.has_black_and_white || opt.has_draft;
    if (has_ps) {
        const Text cur_xml(cur_buf.data(), cur_buf.size());
        Span ps_span{};
        String ps_tag(env.memory, Budget::staging);
        auto has_existing_ps = extract_open_tag_at_depth2(env, cur_xml, "pageSetup", ps_span, ps_tag, cancel);
        if (!has_existing_ps) return std::unexpected(has_existing_ps.error());
        if (*has_existing_ps) {
            char nbuf[24];
            if (paper_code != 0) {
                const int n = std::snprintf(nbuf, sizeof(nbuf), "%u", paper_code);
                if (auto r = patch_open_tag_attr(env, ps_tag, "paperSize", Text(nbuf, static_cast<std::size_t>(n))); !r) return std::unexpected(r.error());
            }
            if (opt.has_scale) {
                const int n = std::snprintf(nbuf, sizeof(nbuf), "%u", opt.scale);
                if (auto r = patch_open_tag_attr(env, ps_tag, "scale", Text(nbuf, static_cast<std::size_t>(n))); !r) return std::unexpected(r.error());
            }
            if (opt.has_first_page) {
                const int n = std::snprintf(nbuf, sizeof(nbuf), "%u", opt.first_page);
                if (auto r = patch_open_tag_attr(env, ps_tag, "firstPageNumber", Text(nbuf, static_cast<std::size_t>(n))); !r) return std::unexpected(r.error());
                if (auto r = patch_open_tag_attr(env, ps_tag, "useFirstPageNumber", "1"); !r) return std::unexpected(r.error());
            }
            if (opt.has_fit_width) {
                const int n = std::snprintf(nbuf, sizeof(nbuf), "%u", opt.fit_width);
                if (auto r = patch_open_tag_attr(env, ps_tag, "fitToWidth", Text(nbuf, static_cast<std::size_t>(n))); !r) return std::unexpected(r.error());
            }
            if (opt.has_fit_height) {
                const int n = std::snprintf(nbuf, sizeof(nbuf), "%u", opt.fit_height);
                if (auto r = patch_open_tag_attr(env, ps_tag, "fitToHeight", Text(nbuf, static_cast<std::size_t>(n))); !r) return std::unexpected(r.error());
            }
            if (opt.has_orientation && !opt.orientation.empty()) {
                if (auto r = patch_open_tag_attr(env, ps_tag, "orientation", canonical_orientation(opt.orientation)); !r) return std::unexpected(r.error());
            }
            if (opt.has_black_and_white) {
                if (auto r = patch_open_tag_attr(env, ps_tag, "blackAndWhite", opt.black_and_white ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            if (opt.has_draft) {
                if (auto r = patch_open_tag_attr(env, ps_tag, "draft", opt.draft ? "1" : "0"); !r) return std::unexpected(r.error());
            }
            String next(env.memory, Budget::staging);
            if (auto r = splice_open_tag(env, cur_xml, ps_span, {}, Text(ps_tag.data(), ps_tag.size()), next); !r) {
                return std::unexpected(r.error());
            }
            cur_buf = std::move(next);
        } else {
            Writer ps(env);
            ps << "<pageSetup";
            if (paper_code != 0) ps << " paperSize=\"" << paper_code << "\"";
            if (opt.has_scale) ps << " scale=\"" << opt.scale << "\"";
            if (opt.has_first_page) ps << " firstPageNumber=\"" << opt.first_page << "\" useFirstPageNumber=\"1\"";
            if (opt.has_fit_width) ps << " fitToWidth=\"" << opt.fit_width << "\"";
            if (opt.has_fit_height) ps << " fitToHeight=\"" << opt.fit_height << "\"";
            if (opt.has_orientation && !opt.orientation.empty()) {
                ps << " orientation=\"" << canonical_orientation(opt.orientation) << "\"";
            }
            if (opt.has_black_and_white) ps << " blackAndWhite=\"" << (opt.black_and_white ? "1" : "0") << "\"";
            if (opt.has_draft) ps << " draft=\"" << (opt.draft ? "1" : "0") << "\"";
            ps << "/>";
            if (!ps.good()) return budget;
            static constexpr Text kAfterPS[] = {
                "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches",
                "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF",
                "drawingHF", "picture", "oleObjects", "controls", "webPublishItems",
                "tableParts", "extLst"
            };
            if (auto r = apply_step("pageSetup", ps.text(), kAfterPS); !r) return std::unexpected(r.error());
        }
        ++changed;
    }

    // 4. <headerFooter>
    if (opt.has_header_footer) {
        Writer hf(env);
        hf << "<headerFooter";
        if (opt.has_diff_odd_even) hf << " differentOddEven=\"" << (opt.diff_odd_even ? "1" : "0") << "\"";
        if (opt.has_diff_first) hf << " differentFirst=\"" << (opt.diff_first ? "1" : "0") << "\"";
        hf << ">";
        if (!opt.odd_header.empty()) { hf << "<oddHeader>"; write_xml_escaped(hf, opt.odd_header); hf << "</oddHeader>"; }
        if (!opt.odd_footer.empty()) { hf << "<oddFooter>"; write_xml_escaped(hf, opt.odd_footer); hf << "</oddFooter>"; }
        if (!opt.even_header.empty()) { hf << "<evenHeader>"; write_xml_escaped(hf, opt.even_header); hf << "</evenHeader>"; }
        if (!opt.even_footer.empty()) { hf << "<evenFooter>"; write_xml_escaped(hf, opt.even_footer); hf << "</evenFooter>"; }
        if (!opt.first_header.empty()) { hf << "<firstHeader>"; write_xml_escaped(hf, opt.first_header); hf << "</firstHeader>"; }
        if (!opt.first_footer.empty()) { hf << "<firstFooter>"; write_xml_escaped(hf, opt.first_footer); hf << "</firstFooter>"; }
        hf << "</headerFooter>";
        if (!hf.good()) return budget;
        static constexpr Text kAfterHF[] = {
            "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors",
            "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF",
            "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"
        };
        if (auto r = apply_step("headerFooter", hf.text(), kAfterHF); !r) return std::unexpected(r.error());
        ++changed;
    }

    // 5. <rowBreaks> and <colBreaks>
    static constexpr Text kAfterRB[] = {
        "colBreaks", "customProperties", "cellWatches", "ignoredErrors", "smartTags",
        "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture",
        "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"
    };
    static constexpr Text kAfterCB[] = {
        "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing",
        "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects",
        "controls", "webPublishItems", "tableParts", "extLst"
    };
    if (opt.clear_page_breaks) {
        if (auto r = apply_step("rowBreaks", {}, kAfterRB); !r) return std::unexpected(r.error());
        if (auto r = apply_step("colBreaks", {}, kAfterCB); !r) return std::unexpected(r.error());
        ++changed;
    }
    if (!opt.row_page_breaks.empty()) {
        Vec<uint32_t> sorted(env.memory, Budget::staging);
        for (uint32_t v : opt.row_page_breaks) {
            if (!sorted.push(v)) return budget;
        }
        std::sort(sorted.data(), sorted.data() + sorted.size());
        Writer rb(env);
        rb << "<rowBreaks count=\"" << sorted.size() << "\" manualBreakCount=\"" << sorted.size() << "\">";
        for (std::size_t i = 0; i < sorted.size(); ++i) {
            rb << "<brk id=\"" << sorted[i] << "\" max=\"16383\" man=\"1\"/>";
        }
        rb << "</rowBreaks>";
        if (!rb.good()) return budget;
        if (auto r = apply_step("rowBreaks", rb.text(), kAfterRB); !r) return std::unexpected(r.error());
        ++changed;
    }
    if (!opt.col_page_breaks.empty()) {
        Vec<uint32_t> sorted(env.memory, Budget::staging);
        for (uint32_t v : opt.col_page_breaks) {
            if (!sorted.push(v)) return budget;
        }
        std::sort(sorted.data(), sorted.data() + sorted.size());
        Writer cb(env);
        cb << "<colBreaks count=\"" << sorted.size() << "\" manualBreakCount=\"" << sorted.size() << "\">";
        for (std::size_t i = 0; i < sorted.size(); ++i) {
            cb << "<brk id=\"" << sorted[i] << "\" max=\"1048575\" man=\"1\"/>";
        }
        cb << "</colBreaks>";
        if (!cb.good()) return budget;
        if (auto r = apply_step("colBreaks", cb.text(), kAfterCB); !r) return std::unexpected(r.error());
        ++changed;
    }

    if (changed > 0) {
        if (auto r = write_xml(writer, ws.uri, Text(cur_buf.data(), cur_buf.size()), cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    // 6. Print_Area and Print_Titles definedNames in xl/workbook.xml.
    if (!opt.print_area.empty() || opt.has_title_rows || opt.has_title_cols) {
        const Text sheet_nm(sheet_nm_buf.data(), sheet_nm_buf.size());
        if (!opt.print_area.empty()) {
            Writer pa(env);
            for (std::size_t i = 0; i < opt.print_area.size(); ++i) {
                CellRange rng{};
                if (!parse_range(opt.print_area[i], rng) || !fits(rng)) return invalid;
                if (i) pa << ",";
                write_sheet_prefix(pa, sheet_nm);
                write_abs_range(pa, rng);
            }
            if (!pa.good()) return budget;
            if (auto r = upsert_workbook_defined_name(*this, writer, "_xlnm.Print_Area", sheet_idx, pa.text(), cancel); !r) {
                return std::unexpected(r.error());
            }
            ++changed;
        }
        if (opt.has_title_rows || opt.has_title_cols) {
            Writer pt(env);
            if (opt.has_title_cols) {
                write_sheet_prefix(pt, sheet_nm);
                pt << "$";
                write_col_letters(pt, opt.title_col_start - 1u);
                pt << ":$";
                write_col_letters(pt, opt.title_col_end - 1u);
            }
            if (opt.has_title_rows) {
                if (opt.has_title_cols) pt << ",";
                write_sheet_prefix(pt, sheet_nm);
                pt << "$" << opt.title_row_start << ":$" << opt.title_row_end;
            }
            if (!pt.good()) return budget;
            if (auto r = upsert_workbook_defined_name(*this, writer, "_xlnm.Print_Titles", sheet_idx, pt.text(), cancel); !r) {
                return std::unexpected(r.error());
            }
            ++changed;
        }
    }

    return changed ? changed : 1u;
}

} // namespace ox
