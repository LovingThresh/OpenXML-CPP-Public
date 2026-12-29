/**
 * @file Workbook.cpp
 * @brief Sheet directory, naming, order, properties and workbook views.
 */

#include "WorkbookInternal.hpp"

namespace ox {

// A ZIP ordinal identifies immutable input only within its own archive.
// Forks share the directory. A raw replacement, even with the same URI and
// generation after rollback, cannot reuse the old negative result.
auto sheet::WorkbookDirectory::formula_source(const Document& doc, const Link& link) const noexcept
    -> Expected<const opc::Part*> {
    auto index = doc.parts_->find(link.uri);
    if (!index) return std::unexpected(index.error());
    const auto& part = doc.parts_->items[*index];
    if (const auto* zip = std::get_if<opc::RawCompressed>(&part.content); zip && zip->cache && zip->ordinal) {
        std::lock_guard lock(formula_gate);
        if (link.formula_free_ordinal == zip->ordinal &&
            link.formula_free_archive.get() == zip->cache.get()) return nullptr;
    }
    return &part;
}

void sheet::WorkbookDirectory::remember_formula_free(const Link& link, const opc::Part& part) const noexcept {
    const auto* zip = std::get_if<opc::RawCompressed>(&part.content);
    if (!zip || !zip->cache || !zip->ordinal) return;
    std::lock_guard lock(formula_gate);
    link.formula_free_archive = zip->cache;
    link.formula_free_ordinal = zip->ordinal;
}

} // namespace ox

namespace ox::sheet::workbook {

constexpr Text kWsContentType = "application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml";
constexpr Text kWsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet";

bool needs_sheet_quotes(Text name) noexcept {
    if (name.empty()) return true;
    const char f = name[0];
    if (f >= '0' && f <= '9') return true;
    for (char c : name) {
        const bool alnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9') || c == '_' || c == '.';
        if (!alnum) return true;
    }
    unsigned rr = 0, cc = 0;
    if (address(name, rr, cc)) return true;
    return false;
}

bool is_alpha_ch(char c) noexcept { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_ident_ch(char c) noexcept {
    return is_alpha_ch(c) || (c >= '0' && c <= '9') || c == '_' || c == '.' || static_cast<unsigned char>(c) >= 128;
}

void write_sheet_ref_name(Writer& out, Text name) noexcept {
    if (!needs_sheet_quotes(name)) {
        out << name;
        return;
    }
    out << "'";
    for (char c : name) {
        if (c == '\'') out << "''";
        else out << Text(&c, 1);
    }
    out << "'";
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
                    w << tag.substr(0, eq_pos + 2);
                    write_xml_escaped(w, new_value);
                    w << tag.substr(endq);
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
    w << tag.substr(0, head_end) << " " << attr_name << "=\"";
    write_xml_escaped(w, new_value);
    w << "\"" << tag.substr(head_end);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto allocate_next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept -> Text {
    unsigned max_id = 0;
    std::size_t pos = 0;
    while (pos < rels_xml.size()) {
        const std::size_t f = rels_xml.find("Id=\"rId", pos);
        if (f == Text::npos) break;
        const std::size_t num_start = f + 7;
        std::size_t num_end = num_start;
        while (num_end < rels_xml.size() && rels_xml[num_end] >= '0' && rels_xml[num_end] <= '9') ++num_end;
        unsigned v = 0;
        if (num_end > num_start && number(rels_xml.substr(num_start, num_end - num_start), v)) {
            if (v > max_id) max_id = v;
        }
        pos = num_end;
    }
    const int n = std::snprintf(buf, cap, "rId%u", max_id + 1);
    return n > 0 ? Text(buf, static_cast<std::size_t>(n)) : Text("rId1");
}

auto allocate_next_sheet_uri(const PackageRoot& parts, char* uri_buf, std::size_t uri_cap,
                             char* target_buf, std::size_t target_cap,
                             Text& out_target) noexcept -> Text {
    for (unsigned idx = 1; idx < 100000u; ++idx) {
        const int n = std::snprintf(uri_buf, uri_cap, "xl/worksheets/sheet%u.xml", idx);
        if (n <= 0) break;
        const Text cand(uri_buf, static_cast<std::size_t>(n));
        if (!parts.find(cand)) {
            const int tn = std::snprintf(target_buf, target_cap, "worksheets/sheet%u.xml", idx);
            out_target = tn > 0 ? Text(target_buf, static_cast<std::size_t>(tn)) : Text{};
            return cand;
        }
    }
    out_target = {};
    return {};
}

auto resolve_rel_target_uri(const Document& doc, Text rid, String& out_uri, Cancel cancel) noexcept -> Expected<bool> {
    out_uri.clear();
    auto rels = doc.part("xl/_rels/workbook.xml.rels", cancel);
    if (!rels) return std::unexpected(rels.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, rels->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return false;
        if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" || e->ns() != kRelsNs) continue;
        if (e->attr("Id") != rid) continue;
        Text target = e->attr("Target");
        if (target.empty()) return false;
        Text base = "xl/";
        if (target.starts_with('/')) { base = {}; target.remove_prefix(1); }
        else if (target.starts_with("../")) { base = {}; target.remove_prefix(3); }
        else if (target.starts_with("./")) { target.remove_prefix(2); }
        if (!base.empty() && !out_uri.append(base.data(), base.size())) return budget;
        if (!out_uri.append(target.data(), target.size())) return budget;
        return true;
    }
}

auto add_part_with_rel_and_ct(Document& doc, PackageRoot* parts, Text ws_uri, Text ws_target,
                              Text ws_xml, Text rid, Cancel cancel) noexcept -> Expected<void> {
    if (!parts) return stale;
    if (parts->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
    auto mime = doc.env.blobs.copy(kWsContentType, Budget::shared_baseline);
    if (!mime) return std::unexpected(mime.error());
    auto body = doc.env.blobs.copy(ws_xml, Budget::private_chunks);
    if (!body) return std::unexpected(body.error());
    if (auto r = parts->add(ws_uri, *mime, opc::RawBytes{std::move(*body)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();

    if (auto rel_idx = parts->find("xl/_rels/workbook.xml.rels")) {
        auto rel_blob = parts->items[*rel_idx].materialize(doc.env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        auto close = rxml.rfind("</Relationships>");
        if (close == Text::npos) return malformed;
        Writer w(doc.env);
        w << rxml.substr(0, close)
          << "<Relationship Id=\"" << rid << "\" Type=\"" << kWsRelType << "\" Target=\"" << ws_target << "\"/>"
          << rxml.substr(close);
        if (!w.good()) return budget;
        auto rcopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
        if (!rcopy) return std::unexpected(rcopy.error());
        const auto prev = parts->items[*rel_idx].retained_bytes();
        if (auto r = parts->replace(*rel_idx, opc::RawBytes{std::move(*rcopy)}); !r) return r;
        parts->payload_bytes = parts->payload_bytes - prev + parts->items[*rel_idx].retained_bytes();
    }

    if (auto ct_idx = parts->find("[Content_Types].xml")) {
        auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
        if (!ct_blob) return std::unexpected(ct_blob.error());
        Text cxml = ct_blob->text();
        auto close = cxml.rfind("</Types>");
        if (close == Text::npos) return malformed;
        Writer w(doc.env);
        w << cxml.substr(0, close)
          << "<Override PartName=\"/" << ws_uri << "\" ContentType=\"" << kWsContentType << "\"/>"
          << cxml.substr(close);
        if (!w.good()) return budget;
        auto ccopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
        if (!ccopy) return std::unexpected(ccopy.error());
        const auto prev = parts->items[*ct_idx].retained_bytes();
        if (auto r = parts->replace(*ct_idx, opc::RawBytes{std::move(*ccopy)}); !r) return r;
        parts->payload_bytes = parts->payload_bytes - prev + parts->items[*ct_idx].retained_bytes();
    }
    return {};
}

auto update_active_tab_in_wb(Environment& env, Text wb_xml, Text prefix, uint32_t new_active,
                             bool create_if_missing, String& out) noexcept -> Expected<void> {
    out.clear();
    char num_buf[16];
    auto [p, ec] = std::to_chars(num_buf, num_buf + sizeof(num_buf), new_active);
    if (ec != std::errc{}) return invalid;
    const Text active_str(num_buf, static_cast<std::size_t>(p - num_buf));

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {}); !r) return r;
    std::size_t view_start = Text::npos, view_end = Text::npos;
    std::size_t sheets_start = Text::npos;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 3 && e->local() == "workbookView" && view_start == Text::npos) {
                view_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                view_end = view_start + e->bytes.size();
            } else if (e->depth == 2 && e->local() == "sheets" && sheets_start == Text::npos) {
                sheets_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
            }
        }
    }

    if (view_start != Text::npos) {
        String updated_tag(env.memory, Budget::staging);
        if (auto r = set_or_replace_attr(env, wb_xml.substr(view_start, view_end - view_start),
                                         "activeTab", active_str, false, updated_tag); !r) return r;
        Writer w(env);
        w << wb_xml.substr(0, view_start) << Text(updated_tag.data(), updated_tag.size()) << wb_xml.substr(view_end);
        if (!w.good()) return budget;
        if (!out.append(w.text().data(), w.text().size())) return budget;
        return {};
    }
    if (!create_if_missing || sheets_start == Text::npos) {
        if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
        return {};
    }
    Writer w(env);
    w << wb_xml.substr(0, sheets_start)
      << "<" << prefix << "bookViews><" << prefix << "workbookView activeTab=\"" << active_str << "\"/></" << prefix << "bookViews>"
      << wb_xml.substr(sheets_start);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

bool read_active_tab(Environment& env, Text wb_xml, uint32_t& out_active) noexcept {
    opc::XmlPull pull;
    if (!pull.open(env.memory, wb_xml, {})) return false;
    for (;;) {
        auto e = pull.next();
        if (!e || e->kind == Kind::Finished) return false;
        if (e->kind == Kind::Start && spreadsheet_ns(*e) && e->depth == 3 && e->local() == "workbookView") {
            unsigned v = 0;
            if (number(e->attr("activeTab"), v)) {
                out_active = v;
                return true;
            }
            out_active = 0;
            return true;
        }
    }
}

auto rewrite_sheet_refs_in_formula(Environment& env, Text expr, Text old_name, Text new_name,
                                     String& out, bool& changed) noexcept -> Expected<void> {
    out.clear();
    changed = false;
    Writer rep(env);
    write_sheet_ref_name(rep, new_name);
    rep << "!";
    if (!rep.good()) return budget;
    const Text rep_t = rep.text();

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
            if (!closed) break;
            if (j < expr.size() && expr[j] == '!' && eq_ascii(Text(unquoted.data(), unquoted.size()), old_name)) {
                w << expr.substr(emit_from, i - emit_from) << rep_t;
                emit_from = j + 1;
                changed = true;
                i = j + 1;
                continue;
            }
            i = j;
            continue;
        }
        if ((i == 0 || !is_ident_ch(expr[i - 1])) &&
            (is_alpha_ch(ch) || ch == '_' || static_cast<unsigned char>(ch) >= 128)) {
            std::size_t j = i;
            while (j < expr.size() && is_ident_ch(expr[j])) ++j;
            if (j < expr.size() && expr[j] == '!' && eq_ascii(expr.substr(i, j - i), old_name)) {
                w << expr.substr(emit_from, i - emit_from) << rep_t;
                emit_from = j + 1;
                changed = true;
                i = j + 1;
                continue;
            }
            i = j;
            continue;
        }
        ++i;
    }

    if (!changed) return {};
    w << expr.substr(emit_from);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto rewrite_ws_for_sheet_rename(Environment& env, Text ws_xml, Text old_name, Text new_name,
                                 Cancel cancel, String& out_xml, bool& changed) noexcept -> Expected<void> {
    out_xml.clear();
    changed = false;
    if (!ws_xml.contains("<f") && !ws_xml.contains(":f") &&
        !ws_xml.contains("<hyperlink") && !ws_xml.contains(":hyperlink")) {
        return {};
    }

    struct Patch { std::size_t start, end; Text replacement; bool escape_text; };
    SlabArena arena(env.memory, Budget::staging);
    Vec<Patch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;
    bool in_f = false, in_hl = false;
    std::size_t f_open_end = 0;
    String fbuf(env.memory, Budget::staging);
    String new_f(env.memory, Budget::staging);
    String new_tag(env.memory, Budget::staging);

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->local() == "f") {
                const bool sc = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (!sc) {
                    f_open_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - ws_xml.data());
                    fbuf.clear();
                    in_f = true;
                }
            } else if (e->depth == 2 && e->local() == "hyperlinks") {
                in_hl = true;
            } else if (in_hl && e->depth == 3 && e->local() == "hyperlink") {
                const Text loc = e->attr("location");
                if (!loc.empty()) {
                    bool lc = false;
                    if (auto r = rewrite_sheet_refs_in_formula(env, loc, old_name, new_name, new_f, lc); !r) return r;
                    if (lc) {
                        if (auto r = set_or_replace_attr(env, e->bytes, "location",
                                                         Text(new_f.data(), new_f.size()), false, new_tag); !r) return r;
                        auto saved = keep(arena, Text(new_tag.data(), new_tag.size()));
                        if (!saved) return std::unexpected(saved.error());
                        const std::size_t s = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                        if (!patches.push({s, s + e->bytes.size(), *saved, false})) return budget;
                    }
                }
            }
        } else if (e->kind == Kind::Text && in_f) {
            if (auto r = pull.append_text(*e, fbuf); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (in_f && e->local() == "f") {
                const std::size_t f_close_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                bool fc = false;
                if (auto r = rewrite_sheet_refs_in_formula(env, Text(fbuf.data(), fbuf.size()),
                                                           old_name, new_name, new_f, fc); !r) return r;
                if (fc) {
                    auto saved = keep(arena, Text(new_f.data(), new_f.size()));
                    if (!saved) return std::unexpected(saved.error());
                    if (!patches.push({f_open_end, f_close_start, *saved, true})) return budget;
                }
                in_f = false;
            } else if (in_hl && e->depth == 2 && e->local() == "hyperlinks") {
                in_hl = false;
            }
        }
    }

    if (patches.size() == 0) return {};
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        out << ws_xml.substr(cursor, patches[i].start - cursor);
        if (patches[i].escape_text) out.escape(patches[i].replacement);
        else out << patches[i].replacement;
        cursor = patches[i].end;
    }
    out << ws_xml.substr(cursor);
    if (!out.good()) return budget;
    if (!out_xml.append(out.text().data(), out.text().size())) return budget;
    changed = true;
    return {};
}

auto rewrite_defined_names_for_rename(Environment& env, Text wb_xml, Text old_name, Text new_name,
                                      String& out) noexcept -> Expected<void> {
    out.clear();
    if (!wb_xml.contains("definedName")) {
        if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
        return {};
    }
    struct Patch { std::size_t start, end; Text replacement; };
    SlabArena arena(env.memory, Budget::staging);
    Vec<Patch> patches(env.memory, Budget::staging);

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {}); !r) return r;
    bool in_dns = false, in_dn = false;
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
                    open_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
                    buf.clear();
                    in_dn = true;
                }
            }
        } else if (e->kind == Kind::Text && in_dn) {
            if (auto r = pull.append_text(*e, buf); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (in_dn && e->depth == 3 && e->local() == "definedName") {
                const std::size_t close_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                bool changed = false;
                if (auto r = rewrite_sheet_refs_in_formula(env, Text(buf.data(), buf.size()),
                                                           old_name, new_name, new_f, changed); !r) return r;
                if (changed) {
                    auto saved = keep(arena, Text(new_f.data(), new_f.size()));
                    if (!saved) return std::unexpected(saved.error());
                    if (!patches.push({open_end, close_start, *saved})) return budget;
                }
                in_dn = false;
            } else if (in_dns && e->depth == 2 && e->local() == "definedNames") {
                in_dns = false;
            }
        }
    }
    if (patches.size() == 0) {
        if (!out.append(wb_xml.data(), wb_xml.size())) return budget;
        return {};
    }
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        w << wb_xml.substr(cursor, patches[i].start - cursor);
        w.escape(patches[i].replacement);
        cursor = patches[i].end;
    }
    w << wb_xml.substr(cursor);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

auto set_tab_color_in_ws(Environment& env, Text ws_xml, bool clear_color, Text argb_hex,
                         String& out) noexcept -> Expected<void> {
    out.clear();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, ws_xml, {}); !r) return r;
    Text prefix;
    std::size_t ws_open_end = Text::npos;
    std::size_t spr_start = Text::npos, spr_open_end = Text::npos, spr_close_start = Text::npos, spr_end = Text::npos;
    bool spr_self_closing = false;
    std::size_t tc_start = Text::npos, tc_end = Text::npos;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 1 && e->local() == "worksheet") {
                prefix = xml_tag_prefix(e->bytes);
                ws_open_end = static_cast<std::size_t>(e->bytes.data() - ws_xml.data()) + e->bytes.size();
            } else if (e->depth == 2 && e->local() == "sheetPr") {
                spr_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                spr_open_end = spr_start + e->bytes.size();
                spr_self_closing = e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/';
                if (spr_self_closing) { spr_close_start = spr_open_end; spr_end = spr_open_end; }
            } else if (e->depth == 3 && e->local() == "tabColor" && spr_start != Text::npos) {
                tc_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
                tc_end = tc_start + e->bytes.size();
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "sheetPr") {
            spr_close_start = static_cast<std::size_t>(e->bytes.data() - ws_xml.data());
            spr_end = spr_close_start + e->bytes.size();
        }
    }
    if (ws_open_end == Text::npos) return malformed;

    Writer w(env);
    if (tc_start != Text::npos) {
        w << ws_xml.substr(0, tc_start);
        if (!clear_color) w << "<" << prefix << "tabColor rgb=\"" << argb_hex << "\"/>";
        w << ws_xml.substr(tc_end);
    } else if (clear_color) {
        w << ws_xml;
    } else if (spr_start != Text::npos) {
        if (spr_self_closing) {
            w << ws_xml.substr(0, spr_open_end - 2) << "><" << prefix << "tabColor rgb=\"" << argb_hex
              << "\"/></" << prefix << "sheetPr>" << ws_xml.substr(spr_end);
        } else {
            w << ws_xml.substr(0, spr_open_end) << "<" << prefix << "tabColor rgb=\"" << argb_hex << "\"/>"
              << ws_xml.substr(spr_open_end);
        }
    } else {
        w << ws_xml.substr(0, ws_open_end)
          << "<" << prefix << "sheetPr><" << prefix << "tabColor rgb=\"" << argb_hex << "\"/></" << prefix << "sheetPr>"
          << ws_xml.substr(ws_open_end);
    }
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return {};
}

} // namespace ox::sheet::workbook

namespace ox {

auto Document::add_sheet(HybridTxEngine* writer, Text name, Text position) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_sheet_name(name)) return invalid;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    if (wb.name_exists(name)) return std::unexpected(InternalError::Conflict);

    std::size_t insert_idx = wb.entries.size();
    if (!position.empty() && !eq_ascii(position, "end")) {
        if (eq_ascii(position, "start")) {
            insert_idx = 0;
        } else if (position.starts_with("before:")) {
            const std::size_t f = wb.find_index(position.substr(7));
            if (f == Text::npos) return stale;
            insert_idx = f;
        } else if (position.starts_with("after:")) {
            const std::size_t f = wb.find_index(position.substr(6));
            if (f == Text::npos) return stale;
            insert_idx = f + 1;
        } else {
            unsigned num = 0;
            if (!number(position, num) || num > wb.entries.size()) return invalid;
            insert_idx = num;
        }
    }

    auto rels = part("xl/_rels/workbook.xml.rels", cancel);
    if (!rels) return std::unexpected(rels.error());
    char rid_buf[32];
    const Text rid = allocate_next_rid(rels->text(), rid_buf, sizeof(rid_buf));
    char uri_buf[64], target_buf[64];
    Text ws_target;
    const Text ws_uri = allocate_next_sheet_uri(*parts_, uri_buf, sizeof(uri_buf), target_buf, sizeof(target_buf), ws_target);
    if (ws_uri.empty()) return budget;

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    constexpr Text kEmptySheet =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheetData/></worksheet>";
    if (auto r = add_part_with_rel_and_ct(*this, parts_, ws_uri, ws_target, kEmptySheet, rid, cancel); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t highest_sid = wb.max_sheet_id > max_retired_sheet_id_ ? wb.max_sheet_id : max_retired_sheet_id_;
    const uint32_t new_sid = highest_sid + 1;
    max_retired_sheet_id_ = new_sid;
    Writer out(env);
    out << wb.xml.substr(0, wb.sheets_tag_start) << "<" << wb.prefix << "sheets>";
    for (std::size_t i = 0; i <= wb.entries.size(); ++i) {
        if (i == insert_idx) {
            out << "<" << wb.prefix << "sheet name=\"";
            write_xml_escaped(out, name);
            out << "\" sheetId=\"" << new_sid << "\" r:id=\"" << rid << "\"/>";
        }
        if (i < wb.entries.size()) out << wb.entries[i].raw;
    }
    out << "</" << wb.prefix << "sheets>" << wb.xml.substr(wb.sheets_tag_end);
    if (!out.good()) return budget;

    Text final_wb = out.text();
    String remapped_wb(env.memory, Budget::staging);
    if (auto r = remap_defined_names_local_sheet_id(
            env, final_wb,
            [insert_idx](int64_t old_id) noexcept { return old_id >= static_cast<int64_t>(insert_idx) ? old_id + 1 : old_id; },
            cancel, remapped_wb); !r) {
        return std::unexpected(r.error());
    }
    final_wb = Text(remapped_wb.data(), remapped_wb.size());

    String shifted_wb(env.memory, Budget::staging);
    uint32_t cur_active = 0;
    if (read_active_tab(env, final_wb, cur_active) && insert_idx <= cur_active) {
        if (auto r = update_active_tab_in_wb(env, final_wb, wb.prefix, cur_active + 1, false, shifted_wb); !r) {
            return std::unexpected(r.error());
        }
        final_wb = Text(shifted_wb.data(), shifted_wb.size());
    }

    if (auto r = write_xml(writer, "xl/workbook.xml", final_wb, cancel); !r) return std::unexpected(r.error());
    return 1u;
}

auto Document::rename_sheet(HybridTxEngine* writer, Text locator, Text new_name) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (locator.empty() || !valid_sheet_name(new_name)) return invalid;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    const std::size_t idx = wb.find_index(locator);
    if (idx == Text::npos) return stale;
    const Text old_name = wb.entries[idx].name;
    if (old_name == new_name) return 0u;
    if (wb.name_exists(new_name, idx)) return std::unexpected(InternalError::Conflict);

    String updated_tag(env.memory, Budget::staging);
    if (auto r = set_or_replace_attr(env, wb.entries[idx].raw, "name", new_name, false, updated_tag); !r) {
        return std::unexpected(r.error());
    }
    const std::size_t tag_start = static_cast<std::size_t>(wb.entries[idx].raw.data() - wb.xml.data());
    const std::size_t tag_end = tag_start + wb.entries[idx].raw.size();
    Writer out(env);
    out << wb.xml.substr(0, tag_start) << Text(updated_tag.data(), updated_tag.size()) << wb.xml.substr(tag_end);
    if (!out.good()) return budget;

    String wb_with_dn(env.memory, Budget::staging);
    if (auto r = rewrite_defined_names_for_rename(env, out.text(), old_name, new_name, wb_with_dn); !r) {
        return std::unexpected(r.error());
    }
    if (auto r = write_xml(writer, "xl/workbook.xml", Text(wb_with_dn.data(), wb_with_dn.size()), cancel); !r) {
        return std::unexpected(r.error());
    }

    // Update formulas and internal hyperlink location attributes across ALL worksheets.
    for (std::size_t i = 0; i < wb.entries.size(); ++i) {
        if (cancel.requested()) return cancelled;
        String ws_uri(env.memory, Budget::staging);
        auto found = resolve_rel_target_uri(*this, wb.entries[i].rid, ws_uri, cancel);
        if (!found || !*found) continue;
        const Text uri_t(ws_uri.data(), ws_uri.size());
        auto ws_blob = part(uri_t, cancel);
        if (!ws_blob) continue;
        String updated_ws(env.memory, Budget::staging);
        bool ws_changed = false;
        if (auto r = rewrite_ws_for_sheet_rename(env, ws_blob->text(), old_name, new_name,
                                                 cancel, updated_ws, ws_changed); !r) {
            return std::unexpected(r.error());
        }
        if (ws_changed) {
            if (auto r = write_xml(writer, uri_t, Text(updated_ws.data(), updated_ws.size()), cancel); !r) {
                return std::unexpected(r.error());
            }
        }
    }
    return 1u;
}

auto Document::delete_sheet(HybridTxEngine* writer, Text locator) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (locator.empty()) return invalid;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    const std::size_t idx = wb.find_index(locator);
    if (idx == Text::npos) return stale;
    if (wb.entries.size() <= 1) return std::unexpected(InternalError::Conflict);

    const Text target_rid = wb.entries[idx].rid;
    String ws_uri(env.memory, Budget::staging);
    auto found_uri = resolve_rel_target_uri(*this, target_rid, ws_uri, cancel);
    if (!found_uri) return std::unexpected(found_uri.error());

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    // Rebuild <sheets> without the deleted sheet.
    Writer out(env);
    out << wb.xml.substr(0, wb.sheets_tag_start) << "<" << wb.prefix << "sheets>";
    for (std::size_t i = 0; i < wb.entries.size(); ++i) {
        if (i != idx) out << wb.entries[i].raw;
    }
    out << "</" << wb.prefix << "sheets>" << wb.xml.substr(wb.sheets_tag_end);
    if (!out.good()) return budget;

    Text final_wb = out.text();
    String remapped_wb(env.memory, Budget::staging);
    if (auto r = remap_defined_names_local_sheet_id(
            env, final_wb,
            [idx](int64_t old_id) noexcept -> int64_t {
                if (old_id == static_cast<int64_t>(idx)) return -1;
                return old_id > static_cast<int64_t>(idx) ? old_id - 1 : old_id;
            },
            cancel, remapped_wb); !r) {
        return std::unexpected(r.error());
    }
    final_wb = Text(remapped_wb.data(), remapped_wb.size());

    String adjusted_wb(env.memory, Budget::staging);
    uint32_t cur_active = 0;
    if (read_active_tab(env, final_wb, cur_active)) {
        uint32_t next_active = cur_active;
        const uint32_t remaining = static_cast<uint32_t>(wb.entries.size() - 1);
        if (cur_active > idx) --next_active;
        if (next_active >= remaining) next_active = remaining - 1;
        if (next_active != cur_active) {
            if (auto r = update_active_tab_in_wb(env, final_wb, wb.prefix, next_active, false, adjusted_wb); !r) {
                return std::unexpected(r.error());
            }
            final_wb = Text(adjusted_wb.data(), adjusted_wb.size());
        }
    }

    // Remove Relationship from xl/_rels/workbook.xml.rels.
    if (auto rel_idx = parts_->find("xl/_rels/workbook.xml.rels")) {
        auto rel_blob = parts_->items[*rel_idx].materialize(env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, rxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        std::size_t rm_start = Text::npos, rm_end = Text::npos;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && e->depth == 2 && e->local() == "Relationship" && e->ns() == kRelsNs &&
                e->attr("Id") == target_rid) {
                rm_start = static_cast<std::size_t>(e->bytes.data() - rxml.data());
                rm_end = rm_start + e->bytes.size();
                break;
            }
        }
        if (rm_start != Text::npos) {
            Writer rw(env);
            rw << rxml.substr(0, rm_start) << rxml.substr(rm_end);
            if (!rw.good()) return budget;
            auto rcopy = env.blobs.copy(rw.text(), Budget::private_chunks);
            if (!rcopy) return std::unexpected(rcopy.error());
            const auto prev = parts_->items[*rel_idx].retained_bytes();
            if (auto r = parts_->replace(*rel_idx, opc::RawBytes{std::move(*rcopy)}); !r) return std::unexpected(r.error());
            parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[*rel_idx].retained_bytes();
        }
    }

    // Remove Override from [Content_Types].xml and remove worksheet part (+ its .rels if present).
    if (*found_uri && ws_uri.size() > 0) {
        const Text uri_t(ws_uri.data(), ws_uri.size());
        if (auto ct_idx = parts_->find("[Content_Types].xml")) {
            auto ct_blob = parts_->items[*ct_idx].materialize(env.blobs, cancel);
            if (!ct_blob) return std::unexpected(ct_blob.error());
            Text cxml = ct_blob->text();
            Writer part_attr(env);
            part_attr << "/" << uri_t;
            if (!part_attr.good()) return budget;
            opc::XmlPull pull;
            if (auto r = pull.open(env.memory, cxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
            std::size_t rm_start = Text::npos, rm_end = Text::npos;
            for (;;) {
                auto e = pull.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (e->kind == Kind::Start && e->depth == 2 && e->local() == "Override" &&
                    e->attr("PartName") == part_attr.text()) {
                    rm_start = static_cast<std::size_t>(e->bytes.data() - cxml.data());
                    rm_end = rm_start + e->bytes.size();
                    break;
                }
            }
            if (rm_start != Text::npos) {
                Writer cw(env);
                cw << cxml.substr(0, rm_start) << cxml.substr(rm_end);
                if (!cw.good()) return budget;
                auto ccopy = env.blobs.copy(cw.text(), Budget::private_chunks);
                if (!ccopy) return std::unexpected(ccopy.error());
                const auto prev = parts_->items[*ct_idx].retained_bytes();
                if (auto r = parts_->replace(*ct_idx, opc::RawBytes{std::move(*ccopy)}); !r) return std::unexpected(r.error());
                parts_->payload_bytes = parts_->payload_bytes - prev + parts_->items[*ct_idx].retained_bytes();
            }
        }
        if (auto ws_idx = parts_->find(uri_t)) {
            const auto prev = parts_->items[*ws_idx].retained_bytes();
            if (auto r = parts_->remove(*ws_idx); !r) return std::unexpected(r.error());
            parts_->payload_bytes -= prev;
        }
        const std::size_t slash = uri_t.rfind('/');
        if (slash != Text::npos) {
            Writer rel_uri(env);
            rel_uri << uri_t.substr(0, slash + 1) << "_rels/" << uri_t.substr(slash + 1) << ".rels";
            if (rel_uri.good()) {
                if (auto r_idx = parts_->find(rel_uri.text())) {
                    const auto prev = parts_->items[*r_idx].retained_bytes();
                    if (auto r = parts_->remove(*r_idx); !r) return std::unexpected(r.error());
                    parts_->payload_bytes -= prev;
                }
            }
        }
    }

    if (wb.max_sheet_id > max_retired_sheet_id_) max_retired_sheet_id_ = wb.max_sheet_id;
    if (auto r = write_xml(writer, "xl/workbook.xml", final_wb, cancel); !r) return std::unexpected(r.error());
    return 1u;
}

auto Document::set_sheet_properties(HybridTxEngine* writer, Text locator,
                                    bool has_visibility, Text visibility,
                                    bool has_tab_color, uint32_t tab_color_rgba8) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!has_visibility && !has_tab_color) return 0u;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    const std::size_t idx = wb.find_index(locator.empty() ? Text("sheet:0") : locator);
    if (idx == Text::npos) return stale;

    uint32_t changed = 0;
    if (has_visibility) {
        Text norm_state;
        bool remove_state = false;
        if (eq_ascii(visibility, "visible")) {
            remove_state = true;
        } else if (eq_ascii(visibility, "hidden")) {
            norm_state = "hidden";
        } else if (eq_ascii(visibility, "veryHidden") || eq_ascii(visibility, "very_hidden")) {
            norm_state = "veryHidden";
        } else {
            return invalid;
        }
        if (!remove_state) {
            std::size_t other_visible = 0;
            for (std::size_t i = 0; i < wb.entries.size(); ++i) {
                if (i == idx) continue;
                if (wb.entries[i].state.empty() || eq_ascii(wb.entries[i].state, "visible")) ++other_visible;
            }
            if (other_visible == 0) return std::unexpected(InternalError::Conflict);
        }
        String updated_tag(env.memory, Budget::staging);
        if (auto r = set_or_replace_attr(env, wb.entries[idx].raw, "state", norm_state, remove_state, updated_tag); !r) {
            return std::unexpected(r.error());
        }
        const std::size_t tag_start = static_cast<std::size_t>(wb.entries[idx].raw.data() - wb.xml.data());
        const std::size_t tag_end = tag_start + wb.entries[idx].raw.size();
        Writer out(env);
        out << wb.xml.substr(0, tag_start) << Text(updated_tag.data(), updated_tag.size()) << wb.xml.substr(tag_end);
        if (!out.good()) return budget;
        if (auto r = write_xml(writer, "xl/workbook.xml", out.text(), cancel); !r) return std::unexpected(r.error());
        ++changed;
    }

    if (has_tab_color) {
        String ws_uri(env.memory, Budget::staging);
        auto found = resolve_rel_target_uri(*this, wb.entries[idx].rid, ws_uri, cancel);
        if (!found || !*found) return stale;
        const Text uri_t(ws_uri.data(), ws_uri.size());
        auto ws_blob = part(uri_t, cancel);
        if (!ws_blob) return std::unexpected(ws_blob.error());

        char hex[16];
        const unsigned r_ch = (tab_color_rgba8 >> 24) & 0xFFu;
        const unsigned g_ch = (tab_color_rgba8 >> 16) & 0xFFu;
        const unsigned b_ch = (tab_color_rgba8 >> 8) & 0xFFu;
        const unsigned a_ch = tab_color_rgba8 & 0xFFu;
        std::snprintf(hex, sizeof(hex), "%02X%02X%02X%02X", a_ch, r_ch, g_ch, b_ch);
        String updated_ws(env.memory, Budget::staging);
        if (auto r = set_tab_color_in_ws(env, ws_blob->text(), tab_color_rgba8 == 0, Text(hex, 8), updated_ws); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = write_xml(writer, uri_t, Text(updated_ws.data(), updated_ws.size()), cancel); !r) {
            return std::unexpected(r.error());
        }
        ++changed;
    }
    return changed;
}

auto Document::set_workbook_view(HybridTxEngine* writer,
                                 bool has_active, Text active_locator,
                                 bool has_calc_mode, Text calc_mode,
                                 bool has_full_calc, bool full_calc_on_load) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!has_active && !has_calc_mode && !has_full_calc) return 0u;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());

    Text norm_calc;
    if (has_calc_mode) {
        if (eq_ascii(calc_mode, "auto")) norm_calc = "auto";
        else if (eq_ascii(calc_mode, "manual")) norm_calc = "manual";
        else if (eq_ascii(calc_mode, "autoNoTable")) norm_calc = "autoNoTable";
        else return invalid;
    }

    String cur_xml(env.memory, Budget::staging);
    if (!cur_xml.append(wb.xml.data(), wb.xml.size())) return budget;

    if (has_active) {
        const std::size_t idx = wb.find_index(active_locator);
        if (idx == Text::npos) return stale;
        String next_xml(env.memory, Budget::staging);
        if (auto r = update_active_tab_in_wb(env, Text(cur_xml.data(), cur_xml.size()), wb.prefix,
                                             static_cast<uint32_t>(idx), true, next_xml); !r) {
            return std::unexpected(r.error());
        }
        cur_xml = std::move(next_xml);
    }

    if (has_calc_mode || has_full_calc) {
        const Text src(cur_xml.data(), cur_xml.size());
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, src, {.cancel = cancel}); !r) return std::unexpected(r.error());
        std::size_t cp_start = Text::npos, cp_end = Text::npos;
        std::size_t wb_close = Text::npos;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && spreadsheet_ns(*e) && e->depth == 2 && e->local() == "calcPr") {
                cp_start = static_cast<std::size_t>(e->bytes.data() - src.data());
                cp_end = cp_start + e->bytes.size();
            } else if (e->kind == Kind::End && spreadsheet_ns(*e) && e->depth == 1 && e->local() == "workbook") {
                wb_close = static_cast<std::size_t>(e->bytes.data() - src.data());
            }
        }
        if (cp_start != Text::npos) {
            String tag(env.memory, Budget::staging);
            if (!tag.append(src.data() + cp_start, cp_end - cp_start)) return budget;
            if (has_calc_mode) {
                String t2(env.memory, Budget::staging);
                if (auto r = set_or_replace_attr(env, Text(tag.data(), tag.size()), "calcMode", norm_calc, false, t2); !r)
                    return std::unexpected(r.error());
                tag = std::move(t2);
            }
            if (has_full_calc) {
                String t2(env.memory, Budget::staging);
                if (auto r = set_or_replace_attr(env, Text(tag.data(), tag.size()), "fullCalcOnLoad",
                                                 full_calc_on_load ? "1" : "0", false, t2); !r)
                    return std::unexpected(r.error());
                tag = std::move(t2);
            }
            Writer w(env);
            w << src.substr(0, cp_start) << Text(tag.data(), tag.size()) << src.substr(cp_end);
            if (!w.good()) return budget;
            cur_xml.clear();
            if (!cur_xml.append(w.text().data(), w.text().size())) return budget;
        } else if (wb_close != Text::npos) {
            Writer w(env);
            w << src.substr(0, wb_close) << "<" << wb.prefix << "calcPr calcId=\"191029\"";
            if (has_calc_mode) w << " calcMode=\"" << norm_calc << "\"";
            if (has_full_calc) w << " fullCalcOnLoad=\"" << (full_calc_on_load ? "1" : "0") << "\"";
            w << "/>" << src.substr(wb_close);
            if (!w.good()) return budget;
            cur_xml.clear();
            if (!cur_xml.append(w.text().data(), w.text().size())) return budget;
        }
    }

    if (auto r = write_xml(writer, "xl/workbook.xml", Text(cur_xml.data(), cur_xml.size()), cancel); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::move_sheet(HybridTxEngine* writer, uint32_t from_index, uint32_t to_index) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::workbook;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    WorkbookModel wb(env);
    if (auto r = wb.load(*this, cancel); !r) return std::unexpected(r.error());
    if (from_index >= wb.entries.size() || to_index >= wb.entries.size()) return invalid;
    if (from_index == to_index) return 0u;

    Vec<std::size_t> order(env.memory, Budget::staging);
    if (auto r = order.reserve(wb.entries.size()); !r) return std::unexpected(r.error());
    for (std::size_t i = 0; i < wb.entries.size(); ++i) {
        if (auto r = order.push(i); !r) return std::unexpected(r.error());
    }
    const std::size_t moved = order[from_index];
    if (from_index < to_index) {
        for (std::size_t i = from_index; i < to_index; ++i) order[i] = order[i + 1];
    } else {
        for (std::size_t i = from_index; i > to_index; --i) order[i] = order[i - 1];
    }
    order[to_index] = moved;

    Writer out(env);
    out << wb.xml.substr(0, wb.sheets_tag_start) << "<" << wb.prefix << "sheets>";
    for (std::size_t i = 0; i < order.size(); ++i) out << wb.entries[order[i]].raw;
    out << "</" << wb.prefix << "sheets>" << wb.xml.substr(wb.sheets_tag_end);
    if (!out.good()) return budget;

    Vec<std::size_t> inv(env.memory, Budget::staging);
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (auto r = inv.push(0); !r) return std::unexpected(r.error());
    }
    for (std::size_t new_pos = 0; new_pos < order.size(); ++new_pos) {
        inv[order[new_pos]] = new_pos;
    }

    Text final_wb = out.text();
    String remapped_wb(env.memory, Budget::staging);
    if (auto r = remap_defined_names_local_sheet_id(
            env, final_wb,
            [&inv](int64_t old_id) noexcept -> int64_t {
                return (old_id >= 0 && static_cast<std::size_t>(old_id) < inv.size())
                           ? static_cast<int64_t>(inv[static_cast<std::size_t>(old_id)])
                           : old_id;
            },
            cancel, remapped_wb); !r) {
        return std::unexpected(r.error());
    }
    final_wb = Text(remapped_wb.data(), remapped_wb.size());

    String adjusted_wb(env.memory, Budget::staging);
    uint32_t cur_active = 0;
    if (read_active_tab(env, final_wb, cur_active)) {
        uint32_t next_active = cur_active;
        if (cur_active == from_index) next_active = to_index;
        else if (from_index < cur_active && cur_active <= to_index) --next_active;
        else if (to_index <= cur_active && cur_active < from_index) ++next_active;
        if (next_active != cur_active) {
            if (auto r = update_active_tab_in_wb(env, final_wb, wb.prefix, next_active, false, adjusted_wb); !r) {
                return std::unexpected(r.error());
            }
            final_wb = Text(adjusted_wb.data(), adjusted_wb.size());
        }
    }

    if (auto r = write_xml(writer, "xl/workbook.xml", final_wb, cancel); !r) return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
