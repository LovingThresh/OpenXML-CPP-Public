/**
 * @file FormulaModel.cpp
 * @brief Load and serialize sheet data, convert cached values and resolve cell dependencies.
 */

#include "FormulaModel.hpp"
#include "Numeric.hpp"
#include "../tx/PackageRoot.hpp"
#include "../XmlWriter.hpp"
#include "../RelationshipIndex.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox::sheet::formula {

constexpr Text kRelsNs = "http://schemas.openxmlformats.org/package/2006/relationships";

constexpr unsigned kCellBlank = 0;
constexpr unsigned kCellNumber = 1;
constexpr unsigned kCellText = 2;
constexpr unsigned kCellBool = 3;
constexpr unsigned kCellError = 5;

auto WorkbookIndex::load(const Document& doc, Cancel cancel) noexcept -> Expected<void> {
    auto wb_blob = doc.part("xl/workbook.xml", cancel);
    if (!wb_blob) return std::unexpected(wb_blob.error());
    auto rels_blob = doc.part("xl/_rels/workbook.xml.rels", cancel);
    if (!rels_blob) return std::unexpected(rels_blob.error());

    struct RelPair { Text id, target; };
    Vec<RelPair> rels(doc.env.memory, Budget::staging);
    {
        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, rels_blob->text(), {.cancel = cancel}); !r) return r;
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && e->depth == 2 && e->local() == "Relationship" && e->ns() == kRelsNs) {
                auto id = keep(strings, e->attr("Id"));
                auto tgt = keep(strings, e->attr("Target"));
                if (!id || !tgt) return budget;
                if (auto r = rels.push(RelPair{*id, *tgt}); !r) return r;
                const Text rtype = e->attr("Type");
                if (rtype.ends_with("/sharedStrings")) {
                    Text t = *tgt;
                    Writer uw(doc.env);
                    if (t.starts_with('/')) { t.remove_prefix(1); uw << t; }
                    else if (t.starts_with("../")) { t.remove_prefix(3); uw << t; }
                    else if (t.starts_with("./")) { t.remove_prefix(2); uw << "xl/" << t; }
                    else uw << "xl/" << t;
                    if (!uw.good()) return budget;
                    auto u = keep(strings, uw.text());
                    if (!u) return std::unexpected(u.error());
                    shared_strings_uri = *u;
                    has_shared_strings_rel = true;
                }
            }
        }
    }

    const RelationshipIndex by_id(doc.env.memory, rels);
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, wb_blob->text(), {.cancel = cancel}); !r) return r;
    bool in_sheets = false, in_dn = false, reading_dn_text = false;
    DefinedNameEntry cur_dn{};
    String dn_buf(doc.env.memory, Budget::staging);
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "workbookPr") {
                const Text d1904 = e->attr("date1904");
                date1904 = (d1904 == "1" || eq_ascii(d1904, "true"));
            } else if (e->depth == 2 && e->local() == "sheets") in_sheets = true;
            else if (in_sheets && e->depth == 3 && e->local() == "sheet") {
                auto nm = keep(strings, e->attr("name"));
                Text rid_raw = e->attr("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id");
                if (rid_raw.empty()) rid_raw = e->attr("http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id");
                auto rid = keep(strings, rid_raw);
                if (!nm || !rid) return budget;
                Text uri_t;
                if (const auto* rel = by_id.find(*rid)) {
                    Text t = rel->target;
                    Writer uw(doc.env);
                    if (t.starts_with('/')) { t.remove_prefix(1); uw << t; }
                    else if (t.starts_with("../")) { t.remove_prefix(3); uw << t; }
                    else if (t.starts_with("./")) { t.remove_prefix(2); uw << "xl/" << t; }
                    else uw << "xl/" << t;
                    if (!uw.good()) return budget;
                    auto u = keep(strings, uw.text());
                    if (!u) return std::unexpected(u.error());
                    uri_t = *u;
                }
                if (auto r = sheets.push(WorkbookSheetRef{*nm, *rid, uri_t}); !r) return r;
            } else if (e->depth == 2 && e->local() == "definedNames") {
                in_dn = true;
            } else if (in_dn && e->depth == 3 && e->local() == "definedName") {
                cur_dn = {};
                auto nm = keep(strings, e->attr("name"));
                if (!nm) return std::unexpected(nm.error());
                cur_dn.name = *nm;
                unsigned lsid = 0;
                if (number(e->attr("localSheetId"), lsid)) cur_dn.local_sheet_id = static_cast<int32_t>(lsid);
                const Text h = e->attr("hidden");
                cur_dn.hidden = (h == "1" || eq_ascii(h, "true"));
                dn_buf.clear();
                reading_dn_text = true;
            }
        } else if (e->kind == Kind::Text && reading_dn_text) {
            if (auto r = pull.append_text(*e, dn_buf); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "sheets") in_sheets = false;
            else if (e->depth == 2 && e->local() == "definedNames") in_dn = false;
            else if (reading_dn_text && e->depth == 3 && e->local() == "definedName") {
                auto f = keep(strings, Text(dn_buf.data(), dn_buf.size()));
                if (!f) return std::unexpected(f.error());
                cur_dn.formula = *f;
                if (auto r = defined_names.push(cur_dn); !r) return r;
                reading_dn_text = false;
            }
        }
    }
    return {};
}

auto load_shared_strings(const Document& doc, Text sst_uri, bool required_rel,
                         SlabArena& arena, Vec<Text>& out, Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return cancelled;
    const Text uri = !sst_uri.empty() ? sst_uri : Text("xl/sharedStrings.xml");
    auto sb = doc.part(uri, cancel);
    if (!sb) {
        if (!required_rel && sb.error() == InternalError::Stale) return {};
        return std::unexpected(sb.error());
    }
    opc::XmlPull sp;
    if (auto r = sp.open(doc.env.memory, sb->text(), {.cancel = cancel}); !r) return r;
    bool in_si = false, in_t = false;
    String acc(doc.env.memory, Budget::staging);
    for (;;) {
        if (cancel.requested()) return cancelled;
        auto e = sp.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "si") { in_si = true; acc.clear(); }
            else if (in_si && e->local() == "t") in_t = true;
        } else if (e->kind == Kind::Text && in_t) {
            if (auto r = sp.append_text(*e, acc); !r) return r;
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->local() == "t") in_t = false;
            else if (e->depth == 2 && e->local() == "si") {
                in_si = false;
                auto s = keep(arena, Text(acc.data(), acc.size()));
                if (!s) return std::unexpected(s.error());
                if (auto r = out.push(*s); !r) return r;
            }
        }
    }
    return {};
}

auto SheetModel::load(const Document& doc, Text sheet_name, Text sheet_uri, Cancel cancel,
          const Vec<Text>* shared_sst,
          Text sst_uri, bool required_sst_rel) noexcept -> Expected<void> {
    auto nm = keep(strings, sheet_name);
    auto ur = keep(strings, sheet_uri);
    if (!nm || !ur) return budget;
    name = *nm;
    uri = *ur;
    auto b = doc.part(uri, cancel);
    if (!b) return std::unexpected(b.error());
    xml_blob = std::move(*b);
    xml = xml_blob.text();

    Vec<Text> owned_sst(doc.env.memory, Budget::staging);
    std::span<const Text> active_sst{};
    if (shared_sst) {
        // Caller owns shared SST arena backing for the lifetime of this SheetModelPool.
        active_sst = {shared_sst->data(), shared_sst->size()};
    } else {
        if (auto r = load_shared_strings(doc, sst_uri, required_sst_rel, strings, owned_sst, cancel); !r) {
            return std::unexpected(r.error());
        }
        active_sst = {owned_sst.data(), owned_sst.size()};
    }

    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel = cancel}); !r) return r;
    bool in_sd = false, in_c = false, in_f = false, in_v = false, in_t = false;
    ParsedCell cur{};
    String f_buf(doc.env.memory, Budget::staging);
    String v_buf(doc.env.memory, Budget::staging);
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 1 && e->local() == "worksheet") {
                prefix = xml_tag_prefix(e->bytes);
            } else if (e->depth == 2 && e->local() == "sheetData") {
                in_sd = true;
            } else if (in_sd && e->depth == 4 && e->local() == "c") {
                cur = {};
                f_buf.clear();
                v_buf.clear();
                if (!parse_a1_cell_simple(e->attr("r"), cur.row0, cur.col0)) continue;
                unsigned s_id = 0, cm_id = 0;
                if (number(e->attr("s"), s_id)) cur.style = s_id;
                if (number(e->attr("cm"), cm_id)) cur.cm = cm_id;
                auto t = keep(strings, e->attr("t"));
                if (!t) return std::unexpected(t.error());
                cur.type = *t;
                in_c = true;
            } else if (in_c && e->depth == 5 && e->local() == "f") {
                cur.has_formula = true;
                auto ft = keep(strings, e->attr("t"));
                auto fr = keep(strings, e->attr("ref"));
                auto fsi = keep(strings, e->attr("si"));
                if (!ft || !fr || !fsi) return budget;
                cur.formula_type = *ft;
                cur.formula_ref = *fr;
                cur.formula_si = *fsi;
                in_f = true;
            } else if (in_c && e->depth == 5 && e->local() == "v") {
                cur.has_value = true;
                in_v = true;
            } else if (in_c && e->depth >= 5 && e->local() == "t") {
                cur.has_value = true;
                in_t = true;
            }
        } else if (e->kind == Kind::Text) {
            if (in_f) { if (auto r = pull.append_text(*e, f_buf); !r) return r; }
            else if (in_v || in_t) { if (auto r = pull.append_text(*e, v_buf); !r) return r; }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "sheetData") in_sd = false;
            else if (in_c && e->depth == 5 && e->local() == "f") in_f = false;
            else if (in_c && e->depth == 5 && e->local() == "v") in_v = false;
            else if (in_c && e->depth >= 5 && e->local() == "t") in_t = false;
            else if (in_c && e->depth == 4 && e->local() == "c") {
                in_c = false;
                if (cur.has_formula) {
                    auto f = keep(strings, Text(f_buf.data(), f_buf.size()));
                    if (!f) return std::unexpected(f.error());
                    cur.formula = *f;
                }
                if (cur.has_value) {
                    Text raw_v(v_buf.data(), v_buf.size());
                    if (cur.type == "s") {
                        unsigned idx = 0;
                        if (!number(raw_v, idx) || idx >= active_sst.size()) {
                            return std::unexpected(InternalError::InvalidXml);
                        }
                        cur.value = active_sst[idx];
                        cur.type = "inlineStr";
                    } else {
                        auto v = keep(strings, raw_v);
                        if (!v) return std::unexpected(v.error());
                        cur.value = *v;
                    }
                }
                if (auto r = cells.push(cur); !r) return r;
            }
        }
    }
    sync_index();
    return {};
}

auto SheetModel::serialize_xml(Environment& env, String& out_xml) const noexcept -> Expected<void> {
    out_xml.clear();
    // Collect only modified cells sorted by (row0, col0); untouched rows/cells are copied verbatim.
    Vec<std::size_t> mod_order(env.memory, Budget::staging);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (cells[i].modified) {
            if (auto r = mod_order.push(i); !r) return r;
        }
    }
    if (mod_order.size() == 0) {
        if (!out_xml.append(xml.data(), xml.size())) return budget;
        return {};
    }
    std::sort(mod_order.data(), mod_order.data() + mod_order.size(), [&](std::size_t a, std::size_t b) {
        if (cells[a].row0 != cells[b].row0) return cells[a].row0 < cells[b].row0;
        return cells[a].col0 < cells[b].col0;
    });

    struct ModGroup {
        uint32_t row0{};
        std::size_t start{};
        std::size_t end{};
    };
    Vec<ModGroup> mod_groups(env.memory, Budget::staging);
    for (std::size_t i = 0; i < mod_order.size();) {
        const uint32_t r0 = cells[mod_order[i]].row0;
        std::size_t j = i + 1;
        while (j < mod_order.size() && cells[mod_order[j]].row0 == r0) ++j;
        if (auto r = mod_groups.push(ModGroup{r0, i, j}); !r) return r;
        i = j;
    }

    auto emit_new_row = [&](Writer& w, const ModGroup& grp) noexcept {
        bool any = false;
        for (std::size_t k = grp.start; k < grp.end; ++k) {
            if (!cells[mod_order[k]].remove) { any = true; break; }
        }
        if (!any) return;
        w << "<" << prefix << "row r=\"" << (grp.row0 + 1u) << "\">";
        for (std::size_t k = grp.start; k < grp.end; ++k) {
            const auto& c = cells[mod_order[k]];
            if (!c.remove) write_cell_xml(w, prefix, c);
        }
        w << "</" << prefix << "row>";
    };

    // Single-pass stream over full worksheet XML (retaining xmlns bindings) and patch
    // only rows/cells belonging to mod_groups.
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {}); !r) return r;

    Writer w(env);
    std::size_t cursor = 0;
    std::size_t gi = 0;
    uint32_t next_row0 = 0;
    bool in_sd = false;
    bool found_sd = false;
    bool patching_row = false;
    ModGroup cur_grp{};
    std::size_t mk = 0;
    uint32_t next_col0 = 0;

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!spreadsheet_ns(*e)) continue;

        const std::size_t ev_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
        const std::size_t ev_end = ev_start + e->bytes.size();

        if (e->kind == Kind::Start && e->depth == 2 && e->local() == "sheetData") {
            found_sd = true;
            const bool sd_self_close = (e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/');
            if (sd_self_close) {
                bool any = false;
                for (std::size_t i = 0; i < mod_order.size(); ++i) {
                    if (!cells[mod_order[i]].remove) { any = true; break; }
                }
                if (!any) {
                    if (!out_xml.append(xml.data(), xml.size())) return budget;
                    return {};
                }
                w << xml.substr(0, ev_start) << "<" << prefix << "sheetData>";
                while (gi < mod_groups.size()) emit_new_row(w, mod_groups[gi++]);
                w << "</" << prefix << "sheetData>" << xml.substr(ev_end);
                if (!w.good()) return budget;
                if (!out_xml.append(w.text().data(), w.text().size())) return budget;
                return {};
            }
            in_sd = true;
            w << xml.substr(0, ev_end);
            cursor = ev_end;
        } else if (in_sd && e->kind == Kind::Start && e->depth == 3 && e->local() == "row") {
            unsigned row1 = 0;
            uint32_t cur_row0 = next_row0;
            if (number(e->attr("r"), row1) && row1 > 0) cur_row0 = row1 - 1u;
            next_row0 = cur_row0 + 1u;

            const bool empty_row = (e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/');

            if (gi < mod_groups.size() && mod_groups[gi].row0 < cur_row0) {
                w << xml.substr(cursor, ev_start - cursor);
                cursor = ev_start;
                while (gi < mod_groups.size() && mod_groups[gi].row0 < cur_row0) {
                    emit_new_row(w, mod_groups[gi++]);
                }
            }

            if (gi < mod_groups.size() && mod_groups[gi].row0 == cur_row0) {
                w << xml.substr(cursor, ev_start - cursor);
                cur_grp = mod_groups[gi++];
                if (empty_row) {
                    bool any = false;
                    for (std::size_t k = cur_grp.start; k < cur_grp.end; ++k) {
                        if (!cells[mod_order[k]].remove) { any = true; break; }
                    }
                    if (!any) {
                        w << e->bytes;
                    } else {
                        w << e->bytes.substr(0, e->bytes.size() - 2) << ">";
                        for (std::size_t k = cur_grp.start; k < cur_grp.end; ++k) {
                            const auto& c = cells[mod_order[k]];
                            if (!c.remove) write_cell_xml(w, prefix, c);
                        }
                        w << "</" << prefix << "row>";
                    }
                    cursor = ev_end;
                } else {
                    w << e->bytes;
                    cursor = ev_end;
                    patching_row = true;
                    mk = cur_grp.start;
                    next_col0 = 0;
                }
            } else {
                auto op = pull.opaque(*e);
                if (!op) return std::unexpected(op.error());
            }
        } else if (patching_row && e->kind == Kind::Start && e->depth == 4 && e->local() == "c") {
            uint32_t cr = 0, cc = next_col0;
            if (parse_a1_cell_simple(e->attr("r"), cr, cc)) {
                next_col0 = cc + 1u;
            } else {
                ++next_col0;
            }
            auto cop = pull.opaque(*e);
            if (!cop) return std::unexpected(cop.error());
            while (mk < cur_grp.end && cells[mod_order[mk]].col0 < cc) {
                const auto& mc = cells[mod_order[mk++]];
                if (!mc.remove) write_cell_xml(w, prefix, mc);
            }
            if (mk < cur_grp.end && cells[mod_order[mk]].col0 == cc) {
                const auto& mc = cells[mod_order[mk++]];
                if (!mc.remove) write_cell_xml(w, prefix, mc);
            } else {
                w << cop->bytes;
            }
            cursor = static_cast<std::size_t>((cop->bytes.data() + cop->bytes.size()) - xml.data());
        } else if (patching_row && e->kind == Kind::End && e->depth == 3 && e->local() == "row") {
            while (mk < cur_grp.end) {
                const auto& mc = cells[mod_order[mk++]];
                if (!mc.remove) write_cell_xml(w, prefix, mc);
            }
            w << e->bytes;
            cursor = ev_end;
            patching_row = false;
        } else if (in_sd && e->kind == Kind::End && e->depth == 2 && e->local() == "sheetData") {
            w << xml.substr(cursor, ev_start - cursor);
            while (gi < mod_groups.size()) {
                emit_new_row(w, mod_groups[gi++]);
            }
            w << xml.substr(ev_start);
            if (!w.good()) return budget;
            if (!out_xml.append(w.text().data(), w.text().size())) return budget;
            return {};
        }
    }
    return found_sd ? malformed : malformed;
}

auto apply_cell_value(Environment& env, SlabArena& strings, ParsedCell& dst, const Cell& val,
                      bool is_formula_cache) noexcept -> Expected<void> {
    if (val.kind == kCellBlank) {
        dst.has_value = false;
        dst.value = {};
        if (!is_formula_cache) dst.type = {};
        return {};
    }
    dst.has_value = true;
    if (val.kind == kCellNumber) {
        bool finite = false;
        const double canon = canonicalize_sheet_number(val.number, finite);
        if (!finite) {
            auto v = keep(strings, "#NUM!");
            if (!v) return std::unexpected(v.error());
            dst.type = "e";
            dst.value = *v;
            return {};
        }
        Writer w(env);
        if (std::floor(canon) == canon && std::fabs(canon) < 1e15) {
            w << static_cast<int64_t>(canon);
        } else {
            w << canon;
        }
        if (!w.good()) return budget;
        auto v = keep(strings, w.text());
        if (!v) return std::unexpected(v.error());
        dst.type = {};
        dst.value = *v;
    } else if (val.kind == kCellBool) {
        dst.type = "b";
        dst.value = val.boolean ? "1" : "0";
    } else if (val.kind == kCellError) {
        auto v = keep(strings, val.text);
        if (!v) return std::unexpected(v.error());
        dst.type = "e";
        dst.value = *v;
    } else {
        auto v = keep(strings, val.text);
        if (!v) return std::unexpected(v.error());
        dst.type = is_formula_cache ? Text("str") : Text("inlineStr");
        dst.value = *v;
    }
    return {};
}

auto apply_formula_value(Environment& env, SlabArena& strings, ParsedCell& dst,
                         const FormulaValue& val, bool is_formula_cache) noexcept -> Expected<void> {
    Cell c{};
    switch (val.kind) {
    case FormulaValue::Kind::Blank: c.kind = kCellBlank; break;
    case FormulaValue::Kind::Number: c.kind = kCellNumber; c.number = val.number; break;
    case FormulaValue::Kind::Bool: c.kind = kCellBool; c.boolean = val.boolean ? 1 : 0; break;
    case FormulaValue::Kind::Text: c.kind = kCellText; c.text = val.text; break;
    case FormulaValue::Kind::Error: c.kind = kCellError; c.text = val.text; break;
    }
    return apply_cell_value(env, strings, dst, c, is_formula_cache);
}

FormulaValue parsed_cell_to_formula_value(const ParsedCell& cell) noexcept {
    if (!cell.has_value) return FormulaValue::make_blank();
    if (cell.type == "b") {
        return FormulaValue::make_bool(cell.value == "1" || eq_ascii(cell.value, "true"));
    }
    if (cell.type == "e") {
        return FormulaValue::make_error(cell.value);
    }
    if (cell.type == "inlineStr" || cell.type == "str") {
        return FormulaValue::make_text(cell.value);
    }
    double d = 0.0;
    if (parse_double(cell.value, d)) return FormulaValue::make_number(d);
    return FormulaValue::make_text(cell.value);
}

auto WorkbookEvalContext::resolve_cell(Text sheet, uint32_t row0, uint32_t col0, FormulaValue& out) noexcept -> Expected<void> {
    const std::size_t sidx = wb_idx.find_sheet_idx(sheet);
    if (sidx == Text::npos || sidx >= sheets.size()) {
        out = FormulaValue::make_error("#REF!");
        return {};
    }
    if (const auto* ce = find_cache(sidx, row0, col0)) {
        out = ce->value;
        return {};
    }
    if (is_visiting(sidx, row0, col0)) {
        out = FormulaValue::make_error("#CYCLE!");
        return {};
    }

    auto sm_r = sheets.ensure_loaded(sidx, doc, wb_idx, shared_sst, cancel);
    if (!sm_r) return std::unexpected(sm_r.error());
    SheetModel& sm = **sm_r;

    const ParsedCell* cell = sm.find_cell(row0, col0);
    if (!cell) {
        out = FormulaValue::make_blank();
        return {};
    }
    if (cell->has_formula && !cell->formula.empty()) {
        if (++formulas_evaluated > max_formulas) {
            hit_limit = true;
            return std::unexpected(InternalError::SecurityLimit);
        }
        if (limits.depth >= limits.max_depth) {
            hit_limit = true;
            return std::unexpected(InternalError::SecurityLimit);
        }
        if (auto r = push_visiting(VisitKey{sidx, row0, col0}); !r) return std::unexpected(r.error());
        ++limits.depth;
        FormulaArrayValue arr(env);
        auto ev = engine.evaluate(env, strings, *this, sm.name, cell->formula, limits, arr);
        --limits.depth;
        pop_visiting();
        if (!ev) return std::unexpected(ev.error());
        if (arr.unknown_function && cell->has_value) {
            out = parsed_cell_to_formula_value(*cell);
        } else {
            out = arr.cells.size() > 0 ? arr.cells[0] : FormulaValue::make_blank();
        }
        if (auto r = push_cache(CacheEntry{sidx, row0, col0, out, arr.unknown_function}); !r) return std::unexpected(r.error());
        return {};
    }
    out = parsed_cell_to_formula_value(*cell);
    return {};
}

} // namespace ox::sheet::formula
