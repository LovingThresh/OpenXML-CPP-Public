/**
 * @file PivotTables.cpp
 * @brief Pivot sources, package relationships, report creation and inspection.
 */

#include "PivotInternal.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox::sheet::pivot {

bool eq_ascii_ci(Text a, Text b) noexcept {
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

bool parse_agg_fn(Text s, AggFn& out) noexcept {
    if (s.empty() || eq_ascii_ci(s, "sum")) { out = AggFn::Sum; return true; }
    if (eq_ascii_ci(s, "count")) { out = AggFn::Count; return true; }
    if (eq_ascii_ci(s, "average") || eq_ascii_ci(s, "avg")) { out = AggFn::Average; return true; }
    if (eq_ascii_ci(s, "min")) { out = AggFn::Min; return true; }
    if (eq_ascii_ci(s, "max")) { out = AggFn::Max; return true; }
    if (eq_ascii_ci(s, "product")) { out = AggFn::Product; return true; }
    if (eq_ascii_ci(s, "countnums")) { out = AggFn::CountNums; return true; }
    if (eq_ascii_ci(s, "stddev")) { out = AggFn::StdDev; return true; }
    if (eq_ascii_ci(s, "stddevp")) { out = AggFn::StdDevp; return true; }
    if (eq_ascii_ci(s, "var")) { out = AggFn::Var; return true; }
    if (eq_ascii_ci(s, "varp")) { out = AggFn::Varp; return true; }
    return false;
}

Text agg_display_prefix(AggFn fn) noexcept {
    switch (fn) {
    case AggFn::Sum: return "Sum of ";
    case AggFn::Count: return "Count of ";
    case AggFn::Average: return "Average of ";
    case AggFn::Min: return "Min of ";
    case AggFn::Max: return "Max of ";
    case AggFn::Product: return "Product of ";
    case AggFn::CountNums: return "CountNums of ";
    case AggFn::StdDev: return "StdDev of ";
    case AggFn::StdDevp: return "StdDevp of ";
    case AggFn::Var: return "Var of ";
    case AggFn::Varp: return "Varp of ";
    }
    return "Sum of ";
}

bool valid_pivot_name(Text name) noexcept {
    if (name.empty() || name.size() > 255) return false;
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7f) return false;
    }
    return true;
}

auto rels_uri_for(Environment& env, SlabArena& strings, Text part_uri) noexcept -> Expected<Text> {
    const auto slash = part_uri.rfind('/');
    Writer w(env);
    if (slash == Text::npos) w << "_rels/" << part_uri << ".rels";
    else w << part_uri.substr(0, slash + 1) << "_rels/" << part_uri.substr(slash + 1) << ".rels";
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    return keep(strings, w.text());
}

auto resolve_rel_target(Environment& env, SlabArena& strings, Text base_uri, Text target) noexcept -> Expected<Text> {
    if (target.empty()) return invalid;
    if (target[0] == '/') return keep(strings, target.substr(1));
    const auto slash = base_uri.rfind('/');
    Text dir = (slash == Text::npos) ? Text{} : base_uri.substr(0, slash);
    Text t = target;
    while (t.starts_with("./")) t.remove_prefix(2);
    while (t.starts_with("../")) {
        t = t.substr(3);
        const auto p = dir.rfind('/');
        dir = (p == Text::npos) ? Text{} : dir.substr(0, p);
    }
    Writer w(env);
    if (!dir.empty()) w << dir << "/";
    w << t;
    if (!w.good()) return budget;
    return keep(strings, w.text());
}

Text next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept {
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

auto replace_or_add_part(Document& doc, PackageRoot* parts, Text uri, Text mime_type, Text xml) noexcept -> Expected<void> {
    auto body = doc.env.blobs.copy(xml, Budget::private_chunks);
    if (!body) return std::unexpected(body.error());
    if (auto idx = parts->find(uri)) {
        const auto prev = parts->items[*idx].retained_bytes();
        if (auto r = parts->replace(*idx, opc::RawBytes{std::move(*body)}); !r) return r;
        parts->payload_bytes = parts->payload_bytes - prev + parts->items[*idx].retained_bytes();
        return {};
    }
    auto mime = doc.env.blobs.copy(mime_type, Budget::shared_baseline);
    if (!mime) return std::unexpected(mime.error());
    if (auto r = parts->add(uri, *mime, opc::RawBytes{std::move(*body)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();
    return {};
}

auto ensure_ct_override(Document& doc, PackageRoot* parts, Text part_name_slash, Text content_type,
                        Cancel cancel) noexcept -> Expected<void> {
    auto ct_idx = parts->find("[Content_Types].xml");
    if (!ct_idx) return {};
    auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
    if (!ct_blob) return std::unexpected(ct_blob.error());
    Text cxml = ct_blob->text();
    if (cxml.find(part_name_slash) != Text::npos) return {};
    const auto close = cxml.rfind("</Types>");
    if (close == Text::npos) return malformed;
    Writer w(doc.env);
    w << cxml.substr(0, close)
      << "<Override PartName=\"" << part_name_slash << "\" ContentType=\"" << content_type << "\"/>"
      << cxml.substr(close);
    if (!w.good()) return budget;
    return replace_or_add_part(doc, parts, "[Content_Types].xml", "", w.text());
}

auto add_rel_entry(Document& doc, PackageRoot* parts, Text rels_uri, Text rel_type, Text target,
                   char* rid_buf, std::size_t rid_cap, Text& out_rid, Cancel cancel) noexcept -> Expected<void> {
    if (auto rel_idx = parts->find(rels_uri)) {
        auto rel_blob = parts->items[*rel_idx].materialize(doc.env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        // Reuse existing identical relationship if already present.
        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, rxml, {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && e->local() == "Relationship" &&
                e->attr("Type") == rel_type && e->attr("Target") == target) {
                Text existing = e->attr("Id");
                const std::size_t n = std::min(existing.size(), rid_cap);
                if (n) std::memcpy(rid_buf, existing.data(), n);
                out_rid = Text(rid_buf, n);
                return {};
            }
        }
        const auto close = rxml.rfind("</Relationships>");
        if (close == Text::npos) return malformed;
        out_rid = next_rid(rxml, rid_buf, rid_cap);
        Writer rw(doc.env);
        rw << rxml.substr(0, close)
           << "<Relationship Id=\"" << out_rid << "\" Type=\"" << rel_type << "\" Target=\"";
        rw.escape_attr(target);
        rw << "\"/>" << rxml.substr(close);
        if (!rw.good()) return budget;
        return replace_or_add_part(doc, parts, rels_uri, kRelsCT, rw.text());
    }
    const int n = std::snprintf(rid_buf, rid_cap, "rId1");
    out_rid = Text(rid_buf, static_cast<std::size_t>(n > 0 ? n : 4));
    Writer rw(doc.env);
    rw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<Relationships xmlns=\"" << kPkgRelNs << "\">"
       << "<Relationship Id=\"" << out_rid << "\" Type=\"" << rel_type << "\" Target=\"";
    rw.escape_attr(target);
    rw << "\"/></Relationships>";
    if (!rw.good()) return budget;
    return replace_or_add_part(doc, parts, rels_uri, kRelsCT, rw.text());
}

auto ensure_workbook_pivot_cache(Document& doc, PackageRoot* parts, uint32_t cache_id, Text rid,
                                 Cancel cancel) noexcept -> Expected<void> {
    auto wb_idx = parts->find("xl/workbook.xml");
    if (!wb_idx) return stale;
    auto wb_blob = parts->items[*wb_idx].materialize(doc.env.blobs, cancel);
    if (!wb_blob) return std::unexpected(wb_blob.error());
    Text xml = wb_blob->text();

    Writer w(doc.env);
    const auto wb_start = xml.find("<workbook");
    const auto wb_end = (wb_start != Text::npos) ? xml.find('>', wb_start) : Text::npos;
    if (wb_end == Text::npos) return malformed;
    const bool need_r_ns = xml.substr(wb_start, wb_end - wb_start).find("xmlns:r=") == Text::npos;

    auto emit_head_and_rest = [&](Text body) noexcept -> Expected<void> {
        const auto pc_pos = body.find("<pivotCaches");
        if (pc_pos != Text::npos) {
            const auto pc_close = body.find("</pivotCaches>", pc_pos);
            if (pc_close == Text::npos) return malformed;
            w << body.substr(0, pc_close)
              << "<pivotCache cacheId=\"" << cache_id << "\" r:id=\"" << rid << "\"/>"
              << body.substr(pc_close);
            return {};
        }
        // Insert at schema-valid CT_Workbook slot after customWorkbookViews/calcPr/definedNames/sheets
        // and before webPublishing/fileRecoveryPr/webPublishObjects/extLst.
        std::size_t insert_at = Text::npos;
        static constexpr Text before_tags[] = {
            "<webPublishing", "<fileRecoveryPr", "<webPublishObjects", "<extLst", "</workbook>"
        };
        for (Text tag : before_tags) {
            auto p = body.find(tag);
            if (p != Text::npos && (insert_at == Text::npos || p < insert_at)) {
                insert_at = p;
            }
        }
        if (insert_at == Text::npos) return malformed;
        w << body.substr(0, insert_at)
          << "<pivotCaches><pivotCache cacheId=\"" << cache_id << "\" r:id=\"" << rid << "\"/></pivotCaches>"
          << body.substr(insert_at);
        return {};
    };

    if (need_r_ns) {
        w << xml.substr(0, wb_end) << " xmlns:r=\"" << kRelNs << "\"";
        if (auto r = emit_head_and_rest(xml.substr(wb_end)); !r) return r;
    } else {
        if (auto r = emit_head_and_rest(xml); !r) return r;
    }
    if (!w.good()) return budget;
    return replace_or_add_part(doc, parts, "xl/workbook.xml", "", w.text());
}

auto list_workbook_sheets(const Document& doc, SlabArena& strings, Vec<SheetEntry>& out,
                          Cancel cancel, Text* sst_uri) noexcept -> Expected<void> {
    auto wb = doc.part("xl/workbook.xml", cancel);
    if (!wb) return std::unexpected(wb.error());
    auto rels = doc.part("xl/_rels/workbook.xml.rels", cancel);
    if (!rels) return std::unexpected(rels.error());

    struct RelPair { Text rid; Text uri; };
    Vec<RelPair> ws_rels(doc.env.memory, Budget::staging);
    opc::XmlPull rpull;
    if (auto r = rpull.open(doc.env.memory, rels->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = rpull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->depth != 2 || e->ns() != kPkgRelNs || e->local() != "Relationship") continue;
        if (sst_uri && e->attr("Type") == "http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings") {
            if (!sst_uri->empty() || e->attr("TargetMode") == "External") return malformed;
            auto uri = resolve_rel_target(doc.env, strings, "xl/workbook.xml", e->attr("Target"));
            if (!uri) return std::unexpected(uri.error());
            *sst_uri = *uri;
        }
        if (e->attr("Type") != kWorksheetRelType) continue;
        auto rk = keep(strings, e->attr("Id"));
        if (!rk) return std::unexpected(rk.error());
        auto uk = resolve_rel_target(doc.env, strings, "xl/workbook.xml", e->attr("Target"));
        if (!uk) return std::unexpected(uk.error());
        if (!ws_rels.push(RelPair{*rk, *uk})) return budget;
    }

    opc::XmlPull wpull;
    if (auto r = wpull.open(doc.env.memory, wb->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = wpull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->depth != 3 || e->ns() != kMainNs || e->local() != "sheet") continue;
        Text sname = e->attr("name");
        Text srid = e->attr(Text("http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1fid"));
        if (srid.empty()) srid = e->attr("r:id");
        if (sname.empty() || srid.empty()) continue;
        Text suri;
        for (std::size_t i = 0; i < ws_rels.size(); ++i) {
            if (ws_rels[i].rid == srid) { suri = ws_rels[i].uri; break; }
        }
        if (suri.empty()) continue;
        auto nk = keep(strings, sname);
        auto rk = keep(strings, srid);
        if (!nk || !rk) return budget;
        if (!out.push(SheetEntry{*nk, *rk, suri})) return budget;
    }
    return {};
}

// Resolve a sheet locator (name, index, sheet:N, or empty -> first sheet).
auto select_sheet(std::span<const SheetEntry> sheets, Text locator, SheetEntry& out) noexcept -> Expected<void> {
    if (sheets.size() == 0) return stale;
    if (locator.empty()) {
        out = sheets[0];
        return {};
    }
    if (locator.starts_with("sheet:")) {
        unsigned idx = 0;
        if (number(locator.substr(6), idx) && idx < sheets.size()) {
            out = sheets[idx];
            return {};
        }
        return stale;
    }
    for (std::size_t i = 0; i < sheets.size(); ++i) {
        if (sheets[i].name == locator) {
            out = sheets[i];
            return {};
        }
    }
    unsigned idx = 0;
    if (number(locator, idx) && idx < sheets.size()) {
        out = sheets[idx];
        return {};
    }
    return stale;
}

auto resolve_sheet_entry(const Document& doc, SlabArena& strings, Text locator,
                         SheetEntry& out, Cancel cancel) noexcept -> Expected<void> {
    Vec<SheetEntry> sheets(doc.env.memory, Budget::staging);
    if (auto r = list_workbook_sheets(doc, strings, sheets, cancel); !r) return r;
    return select_sheet({sheets.data(), sheets.size()}, locator, out);
}

auto resolve_sheet_rel_target(const Document& doc, SlabArena& strings, Text part_uri, Text rel_type,
                              Text rid_filter, Text& out_uri, Cancel cancel, Text* out_rid = nullptr) noexcept -> Expected<bool> {
    auto rels_uri = rels_uri_for(doc.env, strings, part_uri);
    if (!rels_uri) return std::unexpected(rels_uri.error());
    auto rels_blob = doc.part(*rels_uri, cancel);
    if (!rels_blob) {
        if (rels_blob.error() == InternalError::Stale) return false;
        return std::unexpected(rels_blob.error());
    }
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, rels_blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->local() != "Relationship") continue;
        if (e->attr("Type") != rel_type) continue;
        if (!rid_filter.empty() && e->attr("Id") != rid_filter) continue;
        auto target = resolve_rel_target(doc.env, strings, part_uri, e->attr("Target"));
        if (!target) return std::unexpected(target.error());
        out_uri = *target;
        if (out_rid) {
            auto rid = keep(strings, e->attr("Id"));
            if (!rid) return std::unexpected(rid.error());
            *out_rid = *rid;
        }
        return true;
    }
    return false;
}

// Parse optional "Sheet!Range" or "'Sheet Name'!Range" prefix.
bool split_sheet_range(Text input, Text& out_sheet, Text& out_range) noexcept {
    out_sheet = {};
    out_range = input;
    if (input.empty()) return false;
    if (input[0] == '\'') {
        std::size_t pos = 1;
        while (pos < input.size()) {
            if (input[pos] == '\'') {
                if (pos + 1 < input.size() && input[pos + 1] == '\'') { pos += 2; continue; }
                break;
            }
            ++pos;
        }
        if (pos + 1 < input.size() && input[pos] == '\'' && input[pos + 1] == '!') {
            out_sheet = input.substr(1, pos - 1);
            out_range = input.substr(pos + 2);
            return !out_range.empty();
        }
        return false;
    }
    const auto bang = input.find('!');
    if (bang != Text::npos) {
        out_sheet = input.substr(0, bang);
        out_range = input.substr(bang + 1);
        return !out_sheet.empty() && !out_range.empty();
    }
    return true;
}

// If source_range names a ListObject table, resolve its sheet name and A1 ref.
auto try_resolve_list_object(const Document& doc, SlabArena& strings, Text table_name,
                             Text& out_sheet, Text& out_range, Cancel cancel) noexcept -> Expected<bool> {
    Vec<SheetEntry> sheets(doc.env.memory, Budget::staging);
    if (auto r = list_workbook_sheets(doc, strings, sheets, cancel); !r) return std::unexpected(r.error());
    for (std::size_t si = 0; si < sheets.size(); ++si) {
        auto rels_uri = rels_uri_for(doc.env, strings, sheets[si].uri);
        if (!rels_uri) return std::unexpected(rels_uri.error());
        auto rels_blob = doc.part(*rels_uri, cancel);
        if (!rels_blob) continue;
        opc::XmlPull rpull;
        if (auto r = rpull.open(doc.env.memory, rels_blob->text(), {.cancel = cancel}); !r) {
            return std::unexpected(r.error());
        }
        for (;;) {
            auto e = rpull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->local() != "Relationship") continue;
            if (e->attr("Type") != kTableRelType) continue;
            auto turi = resolve_rel_target(doc.env, strings, sheets[si].uri, e->attr("Target"));
            if (!turi) continue;
            auto tblob = doc.part(*turi, cancel);
            if (!tblob) continue;
            opc::XmlPull tpull;
            if (auto r = tpull.open(doc.env.memory, tblob->text(), {.cancel = cancel}); !r) continue;
            for (;;) {
                auto te = tpull.next();
                if (!te || te->kind == Kind::Finished) break;
                if (te->kind != Kind::Start || te->local() != "table") continue;
                Text nm = te->attr("name");
                Text disp = te->attr("displayName");
                if (eq_ascii_ci(nm, table_name) || eq_ascii_ci(disp, table_name)) {
                    auto rf = keep(strings, te->attr("ref"));
                    if (!rf) return std::unexpected(rf.error());
                    out_sheet = sheets[si].name;
                    out_range = *rf;
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

// Attributes are valid until the next pull. ID allocation needs only this
// start tag, not the field tree, relationships or cache definition.
auto pivot_header(opc::XmlPull& pull) noexcept -> Expected<opc::Event> {
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) return malformed;
        if (e->kind != Kind::Start) continue;
        if (e->depth != 1 || e->local() != "pivotTableDefinition" ||
            (e->ns() != kMainNs && e->ns() != "http://purl.oclc.org/ooxml/spreadsheetml/main")) return malformed;
        return *e;
    }
}

auto ParsedPivotDef::parse_table(const Document& doc, Text pt_uri, Text filter, Cancel cancel) noexcept -> Expected<void> {
    auto blob = doc.part(pt_uri, cancel);
    if (!blob) return std::unexpected(blob.error());
    table_xml = std::move(*blob);
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, table_xml.text(), {.cancel = cancel}); !r) return r;
    auto root = pivot_header(pull);
    if (!root) return std::unexpected(root.error());
    if (!filter.empty() && !eq_ascii_ci(root->attr("name"), filter)) return {};
    auto nk = keep(strings, root->attr("name"));
    if (!nk) return std::unexpected(nk.error());
    name = *nk;
    uri = pt_uri;
    number(root->attr("cacheId"), cache_id);
    if (Text a = root->attr("rowGrandTotals"); !a.empty()) row_grand_totals = (a == "1" || a == "true");
    if (Text a = root->attr("colGrandTotals"); !a.empty()) col_grand_totals = (a == "1" || a == "true");

    enum class Sec { None, RowFields, ColFields, PageFields, DataFields } sec = Sec::None;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::End) {
            const Text loc = e->local();
            if (loc == "rowFields" || loc == "colFields" || loc == "pageFields" || loc == "dataFields") {
                sec = Sec::None;
            }
            continue;
        }
        if (e->kind != Kind::Start) continue;
        const Text loc = e->local();
        if (loc == "location") {
            auto lk = keep(strings, e->attr("ref"));
            if (!lk) return std::unexpected(lk.error());
            location = *lk;
            parse_range(location, location_range);
            unsigned fhr = 0, fdr = 0, fdc = 0;
            if (number(e->attr("firstHeaderRow"), fhr)) first_header_row = fhr;
            if (number(e->attr("firstDataRow"), fdr)) first_data_row = fdr;
            if (number(e->attr("firstDataCol"), fdc)) first_data_col = fdc;
        } else if (loc == "rowFields") sec = Sec::RowFields;
        else if (loc == "colFields") sec = Sec::ColFields;
        else if (loc == "pageFields") sec = Sec::PageFields;
        else if (loc == "dataFields") sec = Sec::DataFields;
        else if (loc == "field") {
            Text xs = e->attr("x");
            int32_t idx = -1;
            if (xs == "-2") idx = -2;
            else {
                unsigned u = 0;
                if (number(xs, u)) idx = static_cast<int32_t>(u);
            }
            if (sec == Sec::RowFields && idx >= 0) {
                if (!row_field_idxs.push(idx)) return budget;
            } else if (sec == Sec::ColFields && idx >= 0) {
                if (!col_field_idxs.push(idx)) return budget;
            }
        } else if (loc == "pageField" && sec == Sec::PageFields) {
            unsigned u = 0;
            if (number(e->attr("fld"), u)) {
                if (!page_field_idxs.push(static_cast<int32_t>(u))) return budget;
            }
        } else if (loc == "dataField" && sec == Sec::DataFields) {
            SheetPivotValueInfo vi{};
            unsigned u = 0;
            if (number(e->attr("fld"), u)) vi.field_index = u;
            auto nk = keep(strings, e->attr("name"));
            Text sub = e->attr("subtotal");
            auto fk = keep(strings, sub.empty() ? Text("sum") : sub);
            if (!nk || !fk) return budget;
            vi.name = *nk;
            vi.function = *fk;
            if (!data_fields.push(vi)) return budget;
        } else if (loc == "pivotTableStyleInfo") {
            auto sk = keep(strings, e->attr("name"));
            if (!sk) return std::unexpected(sk.error());
            style = *sk;
        }
    }

    auto found = resolve_sheet_rel_target(doc, strings, uri, kPivotCacheDefRelType, {}, cache_def_uri, cancel);
    if (!found) return std::unexpected(found.error());
    return {};
}

auto ParsedPivotDef::parse_cache_def(const Document& doc, Cancel cancel) noexcept -> Expected<void> {
    if (cache_def_uri.empty()) return {};
    auto rec = resolve_sheet_rel_target(doc, strings, cache_def_uri, kPivotCacheRecRelType,
                                        {}, cache_rec_uri, cancel, &records_rid);
    if (!rec) return std::unexpected(rec.error());
    auto blob = doc.part(cache_def_uri, cancel);
    if (!blob) return std::unexpected(blob.error());
    cache_xml = std::move(*blob);
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, cache_xml.text(), {.cancel = cancel}); !r) return r;
    int cur_field = -1;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::End) {
            if (e->local() == "cacheField") cur_field = -1;
            continue;
        }
        if (e->kind != Kind::Start) continue;
        const Text loc = e->local();
        if (loc == "pivotCacheDefinition") {
            unsigned rc = 0;
            if (number(e->attr("recordCount"), rc)) record_count = rc;
        } else if (loc == "cacheSource") {
            auto tk = keep(strings, e->attr("type"));
            if (!tk) return std::unexpected(tk.error());
            source_type = *tk;
        } else if (loc == "worksheetSource") {
            auto sk = keep(strings, e->attr("sheet"));
            auto rk = keep(strings, e->attr("ref"));
            if (!sk || !rk) return budget;
            source_sheet = *sk;
            source_range = *rk;
        } else if (loc == "cacheField") {
            SheetPivotCacheFieldInfo cf{};
            cf.index = static_cast<uint32_t>(cache_fields.size());
            auto nk = keep(strings, e->attr("name"));
            if (!nk) return std::unexpected(nk.error());
            cf.name = *nk;
            cur_field = static_cast<int>(cf.index);
            if (!cache_fields.push(cf)) return budget;
        } else if (loc == "sharedItems" && cur_field >= 0) {
            unsigned cnt = 0;
            if (number(e->attr("count"), cnt)) cache_fields[static_cast<std::size_t>(cur_field)].unique_count = cnt;
        }
    }
    return {};
}

struct CellSpanAdapter {
    const Cell* ptr{};
    static Cell get(const void* src, unsigned idx) noexcept {
        return static_cast<const CellSpanAdapter*>(src)->ptr[idx];
    }
};

auto scan_pivot_ids(const Document& doc, uint32_t& max_pt_num, uint32_t& max_cache_num,
                    uint32_t& max_cache_id, Text check_dup_name, bool& dup_found,
                    Cancel cancel) noexcept -> Expected<void> {
    max_pt_num = 0;
    max_cache_num = 0;
    max_cache_id = 0;
    dup_found = false;

    const uint32_t n = doc.part_count();
    for (uint32_t i = 0; i < n; ++i) {
        Text uri = doc.part_uri_at(i);
        if (uri.starts_with("xl/pivotTables/pivotTable") && uri.ends_with(".xml")) {
            unsigned num = 0;
            if (number(uri.substr(25, uri.size() - 29), num) && num > max_pt_num) max_pt_num = num;
            auto blob = doc.part(uri, cancel);
            if (!blob) return std::unexpected(blob.error());
            opc::XmlPull pull;
            if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = cancel}); !r) return r;
            auto root = pivot_header(pull);
            if (!root) return std::unexpected(root.error());
            unsigned cid = 0;
            if (number(root->attr("cacheId"), cid)) max_cache_id = std::max(max_cache_id, cid);
            if (!check_dup_name.empty() && eq_ascii_ci(root->attr("name"), check_dup_name)) dup_found = true;
        } else if (uri.starts_with("xl/pivotCache/pivotCacheDefinition") && uri.ends_with(".xml")) {
            unsigned num = 0;
            if (number(uri.substr(34, uri.size() - 38), num) && num > max_cache_num) max_cache_num = num;
        } else if (uri.starts_with("xl/pivotCache/pivotCacheRecords") && uri.ends_with(".xml")) {
            unsigned num = 0;
            if (number(uri.substr(31, uri.size() - 35), num) && num > max_cache_num) max_cache_num = num;
        }
    }

    auto wb = doc.part("xl/workbook.xml", cancel);
    if (!wb) return std::unexpected(wb.error());
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, wb->text(), {.cancel = cancel}); !r) return r;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && e->local() == "pivotCache") {
            unsigned cid = 0;
            if (number(e->attr("cacheId"), cid)) max_cache_id = std::max(max_cache_id, cid);
        }
    }
    if (max_cache_id == UINT32_MAX || max_pt_num == UINT32_MAX || max_cache_num == UINT32_MAX) return invalid;
    return {};
}

auto write_pivot_grid(Document& doc, HybridTxEngine* writer, Text dest_sheet_name,
                      const PivotPlan& plan) noexcept -> Expected<void> {
    if (plan.grid.size() == 0) return {};
    CellSpanAdapter adapter{plan.grid.data()};
    Matrix m{plan.location.row, plan.location.col, plan.grid_rows, plan.grid_cols, 0, &adapter, &CellSpanAdapter::get};
    Receipt rcp{};
    return doc.write_matrix(writer, dest_sheet_name, m, rcp, true, false);
}

auto load_source_headers_and_data(const Document& doc, PivotPlan& plan, Text src_sheet_opt,
                                  Text src_range_input, RangeData& out_data,
                                  std::span<const SheetEntry> sheets, const Vec<Text>* batch_shared) noexcept -> Expected<void> {
    Text prefix_sheet, raw_range;
    if (!split_sheet_range(src_range_input, prefix_sheet, raw_range)) return invalid;

    Text eff_sheet_name = !src_sheet_opt.empty() ? src_sheet_opt : prefix_sheet;
    Text eff_range_str = raw_range;

    // Support ListObject table name when not A1 range syntax.
    CellRange parsed{};
    if (!parse_range(eff_range_str, parsed)) {
        Text tbl_sheet, tbl_ref;
        auto found = try_resolve_list_object(doc, plan.strings, eff_range_str, tbl_sheet, tbl_ref, doc.cancel);
        if (!found) return std::unexpected(found.error());
        if (!*found) return invalid;
        eff_sheet_name = tbl_sheet;
        eff_range_str = tbl_ref;
        if (!parse_range(eff_range_str, parsed)) return invalid;
    }
    if (!fits(parsed) || parsed.rows < 2 || parsed.cols < 1) return invalid;

    SheetEntry src_entry{};
    Text src_loc = eff_sheet_name.empty() ? plan.dest_sheet_name : eff_sheet_name;
    auto resolved = sheets.empty() ? resolve_sheet_entry(doc, plan.strings, src_loc, src_entry, doc.cancel)
                                   : select_sheet(sheets, src_loc, src_entry);
    if (!resolved) return resolved;
    plan.source_sheet_name = src_entry.name;
    plan.source_sheet_uri = src_entry.uri;
    plan.source_range = parsed;

    if (batch_shared) {
        const uint64_t count = uint64_t(parsed.rows) * parsed.cols;
        if (count > 1048576) return std::unexpected(InternalError::SecurityLimit);
        Worksheet source(doc);
        auto blob = doc.part(src_entry.uri, doc.cancel);
        if (!blob) return std::unexpected(blob.error());
        source.xml = blob->text();
        source.batch_shared = batch_shared;
        out_data.bounds = parsed;
        auto cells = out_data.cells.append_uninitialized(static_cast<std::size_t>(count));
        if (!cells) return std::unexpected(cells.error());
        std::fill_n(*cells, out_data.cells.size(), Cell{});
        if (auto r = source.scan(parsed, &out_data); !r) return r;
    } else {
        Writer rw(doc.env);
        write_range_ref(rw, parsed);
        if (!rw.good()) return budget;
        if (auto r = doc.read_range(src_entry.name, rw.text(), out_data); !r) return r;
    }

    bool any_non_blank_header = false;
    Vec<uint32_t> suffixes(doc.env.memory, Budget::staging);
    if (!plan.headers.reserve(parsed.cols) || !suffixes.reserve(parsed.cols)) return budget;
    Writer candidate(doc.env);
    for (uint32_t c = 0; c < parsed.cols; ++c) {
        auto header = parse_cell_value_text(doc.env, plan.strings, out_data.cells[c]);
        if (!header) return std::unexpected(header.error());
        Text h = *header;
        if (!h.empty()) any_non_blank_header = true;
        else {
            char buf[32];
            const auto n = std::snprintf(buf, sizeof(buf), "Column%u", c + 1);
            auto hk = keep(plan.strings, Text(buf, static_cast<std::size_t>(n)));
            if (!hk) return std::unexpected(hk.error());
            h = *hk;
        }
        // Resume after the last suffix used for this base, including case variants.
        uint32_t base = 0;
        if (plan.header_ids.find(h, base)) {
            uint32_t ignored = 0;
            do {
                candidate.clear();
                candidate << h << suffixes[base]++;
                if (!candidate.good()) return budget;
            } while (plan.header_ids.find(candidate.text(), ignored));
            auto saved = keep(plan.strings, candidate.text());
            if (!saved) return std::unexpected(saved.error());
            h = *saved;
        }
        if (!plan.headers.push(h) || !suffixes.push(2)) return budget;
        if (auto r = plan.header_ids.intern(h, c); !r) return std::unexpected(r.error());
    }
    if (!any_non_blank_header) return invalid;
    return {};
}

} // namespace ox::sheet::pivot

namespace ox {

auto Document::add_sheet_pivot_table(HybridTxEngine* writer, Text locator,
                                     const SheetAddPivotTableOptions& opts) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::pivot;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_pivot_name(opts.name)) return invalid;
    if (opts.values.empty()) return invalid;

    PivotPlan plan(env);
    auto nk = keep(plan.strings, opts.name);
    if (!nk) return std::unexpected(nk.error());
    plan.name = *nk;
    if (opts.has_style && !opts.style.empty()) {
        auto sk = keep(plan.strings, opts.style);
        if (!sk) return std::unexpected(sk.error());
        plan.style = *sk;
    }
    plan.row_grand_totals = opts.show_row_grand_totals;
    plan.col_grand_totals = opts.show_col_grand_totals;

    SheetEntry dest{};
    if (auto r = resolve_sheet_entry(*this, plan.strings, locator, dest, cancel); !r) return std::unexpected(r.error());
    plan.dest_sheet_name = dest.name;
    plan.dest_sheet_uri = dest.uri;

    CellRange target{};
    if (!parse_range(opts.target_cell, target) || !fits(target) || target.rows != 1 || target.cols != 1) {
        return invalid;
    }
    plan.target_cell = target;

    uint32_t max_pt_num = 0, max_cache_num = 0, max_cache_id = 0;
    bool dup_name = false;
    if (auto r = scan_pivot_ids(*this, max_pt_num, max_cache_num, max_cache_id, opts.name, dup_name, cancel); !r) {
        return std::unexpected(r.error());
    }
    if (dup_name) return invalid;

    RangeData src_data(env);
    if (auto r = load_source_headers_and_data(*this, plan, opts.source_sheet, opts.source_range, src_data); !r) {
        return std::unexpected(r.error());
    }

    auto bind_axis = [&](std::span<const Text> names, Vec<uint32_t>& dst) noexcept -> Expected<void> {
        for (Text nm : names) {
            uint32_t idx = 0;
            if (!plan.header_ids.find(nm, idx)) return invalid;
            if (contains_u32(plan.row_fields, idx) || contains_u32(plan.col_fields, idx) ||
                contains_u32(plan.page_fields, idx) || contains_u32(dst, idx)) {
                return invalid;
            }
            if (!dst.push(idx)) return budget;
        }
        return {};
    };
    if (auto r = bind_axis(opts.rows, plan.row_fields); !r) return std::unexpected(r.error());
    if (auto r = bind_axis(opts.columns, plan.col_fields); !r) return std::unexpected(r.error());
    if (auto r = bind_axis(opts.filters, plan.page_fields); !r) return std::unexpected(r.error());

    for (const auto& vs : opts.values) {
        uint32_t idx = 0;
        if (!plan.header_ids.find(vs.field, idx)) return invalid;
        AggFn fn = AggFn::Sum;
        if (!parse_agg_fn(vs.function, fn)) return invalid;
        Text vname;
        if (!vs.name.empty()) {
            auto vk = keep(plan.strings, vs.name);
            if (!vk) return std::unexpected(vk.error());
            vname = *vk;
        } else {
            Writer nw(env);
            nw << agg_display_prefix(fn) << plan.headers[idx];
            if (!nw.good()) return budget;
            auto vk = keep(plan.strings, nw.text());
            if (!vk) return std::unexpected(vk.error());
            vname = *vk;
        }
        if (!plan.values.push(PivotValueDef{idx, fn, vname})) return budget;
    }

    if (auto r = build_pivot_cache(*this, plan, src_data); !r) return std::unexpected(r.error());
    if (auto r = build_pivot_grid(*this, plan); !r) return std::unexpected(r.error());

    // Serialize all three new XML parts in memory before mutating package state.
    String rec_xml(env.memory, Budget::staging);
    String def_xml(env.memory, Budget::staging);
    String pt_xml(env.memory, Budget::staging);
    const uint32_t pt_num = max_pt_num + 1;
    const uint32_t cache_num = max_cache_num + 1;
    const uint32_t cache_id = max_cache_id + 1;
    if (auto r = serialize_cache_records(env, plan, rec_xml); !r) return std::unexpected(r.error());
    if (auto r = serialize_cache_definition(env, plan, "rId1", def_xml); !r) return std::unexpected(r.error());
    if (auto r = serialize_pivot_table_def(env, plan, cache_id, pt_xml); !r) return std::unexpected(r.error());

    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    char rec_uri_b[80], rec_ct_b[80], rec_tgt_b[64];
    char def_uri_b[80], def_ct_b[80], def_rels_b[96], def_wb_tgt_b[80], def_pt_tgt_b[80];
    char pt_uri_b[80], pt_ct_b[80], pt_rels_b[96], pt_ws_tgt_b[80];
    std::snprintf(rec_uri_b, sizeof(rec_uri_b), "xl/pivotCache/pivotCacheRecords%u.xml", cache_num);
    std::snprintf(rec_ct_b, sizeof(rec_ct_b), "/xl/pivotCache/pivotCacheRecords%u.xml", cache_num);
    std::snprintf(rec_tgt_b, sizeof(rec_tgt_b), "pivotCacheRecords%u.xml", cache_num);
    std::snprintf(def_uri_b, sizeof(def_uri_b), "xl/pivotCache/pivotCacheDefinition%u.xml", cache_num);
    std::snprintf(def_ct_b, sizeof(def_ct_b), "/xl/pivotCache/pivotCacheDefinition%u.xml", cache_num);
    std::snprintf(def_rels_b, sizeof(def_rels_b), "xl/pivotCache/_rels/pivotCacheDefinition%u.xml.rels", cache_num);
    std::snprintf(def_wb_tgt_b, sizeof(def_wb_tgt_b), "pivotCache/pivotCacheDefinition%u.xml", cache_num);
    std::snprintf(def_pt_tgt_b, sizeof(def_pt_tgt_b), "../pivotCache/pivotCacheDefinition%u.xml", cache_num);
    std::snprintf(pt_uri_b, sizeof(pt_uri_b), "xl/pivotTables/pivotTable%u.xml", pt_num);
    std::snprintf(pt_ct_b, sizeof(pt_ct_b), "/xl/pivotTables/pivotTable%u.xml", pt_num);
    std::snprintf(pt_rels_b, sizeof(pt_rels_b), "xl/pivotTables/_rels/pivotTable%u.xml.rels", pt_num);
    std::snprintf(pt_ws_tgt_b, sizeof(pt_ws_tgt_b), "../pivotTables/pivotTable%u.xml", pt_num);

    // 1. pivotCacheRecords
    if (auto r = replace_or_add_part(*this, parts_, rec_uri_b, kPivotCacheRecCT, Text(rec_xml.data(), rec_xml.size())); !r) return std::unexpected(r.error());
    if (auto r = ensure_ct_override(*this, parts_, rec_ct_b, kPivotCacheRecCT, cancel); !r) return std::unexpected(r.error());

    // 2. pivotCacheDefinition + its .rels -> records
    if (auto r = replace_or_add_part(*this, parts_, def_uri_b, kPivotCacheDefCT, Text(def_xml.data(), def_xml.size())); !r) return std::unexpected(r.error());
    if (auto r = ensure_ct_override(*this, parts_, def_ct_b, kPivotCacheDefCT, cancel); !r) return std::unexpected(r.error());
    char rid_buf[32];
    Text dummy_rid;
    if (auto r = add_rel_entry(*this, parts_, def_rels_b, kPivotCacheRecRelType, rec_tgt_b,
                               rid_buf, sizeof(rid_buf), dummy_rid, cancel); !r) return std::unexpected(r.error());

    // 3. workbook.xml <pivotCaches> + xl/_rels/workbook.xml.rels
    Text wb_rid;
    if (auto r = add_rel_entry(*this, parts_, "xl/_rels/workbook.xml.rels", kPivotCacheDefRelType, def_wb_tgt_b,
                               rid_buf, sizeof(rid_buf), wb_rid, cancel); !r) return std::unexpected(r.error());
    if (auto r = ensure_workbook_pivot_cache(*this, parts_, cache_id, wb_rid, cancel); !r) return std::unexpected(r.error());

    // 4. pivotTable + its .rels -> cacheDefinition + worksheet .rels -> pivotTable
    if (auto r = replace_or_add_part(*this, parts_, pt_uri_b, kPivotTableCT, Text(pt_xml.data(), pt_xml.size())); !r) return std::unexpected(r.error());
    if (auto r = ensure_ct_override(*this, parts_, pt_ct_b, kPivotTableCT, cancel); !r) return std::unexpected(r.error());
    if (auto r = add_rel_entry(*this, parts_, pt_rels_b, kPivotCacheDefRelType, def_pt_tgt_b,
                               rid_buf, sizeof(rid_buf), dummy_rid, cancel); !r) return std::unexpected(r.error());
    auto ws_rels_uri = rels_uri_for(env, plan.strings, plan.dest_sheet_uri);
    if (!ws_rels_uri) return std::unexpected(ws_rels_uri.error());
    Text ws_rid;
    if (auto r = add_rel_entry(*this, parts_, *ws_rels_uri, kPivotTableRelType, pt_ws_tgt_b,
                               rid_buf, sizeof(rid_buf), ws_rid, cancel); !r) return std::unexpected(r.error());

    // 5. Materialize summary grid onto destination worksheet.
    if (auto r = write_pivot_grid(*this, writer, plan.dest_sheet_name, plan); !r) return std::unexpected(r.error());
    return plan.grid_rows * plan.grid_cols;
}

auto Document::inspect_sheet_pivot(Text locator, Text name, SheetPivotInspectResult& out) const noexcept -> Expected<void> {
    using namespace sheet;
    using namespace sheet::pivot;
    if (cancel.requested()) return cancelled;
    if (!packaged() || !parts_) return stale;

    Vec<SheetEntry> sheets(env.memory, Budget::staging);
    if (!locator.empty()) {
        SheetEntry se{};
        if (auto r = resolve_sheet_entry(*this, out.strings, locator, se, cancel); !r) return r;
        if (!sheets.push(se)) return budget;
    } else {
        if (auto r = list_workbook_sheets(*this, out.strings, sheets, cancel); !r) return r;
    }

    for (std::size_t si = 0; si < sheets.size(); ++si) {
        auto rels_uri = rels_uri_for(env, out.strings, sheets[si].uri);
        if (!rels_uri) return std::unexpected(rels_uri.error());
        auto rels_blob = part(*rels_uri, cancel);
        if (!rels_blob) continue;

        opc::XmlPull rpull;
        if (auto r = rpull.open(env.memory, rels_blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto e = rpull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->local() != "Relationship") continue;
            if (e->attr("Type") != kPivotTableRelType) continue;
            auto pt_uri = resolve_rel_target(env, out.strings, sheets[si].uri, e->attr("Target"));
            if (!pt_uri) return std::unexpected(pt_uri.error());

            SlabArena strings(env.memory, Budget::staging);
            ParsedPivotDef pd(env, strings);
            if (auto r = pd.parse_table(*this, *pt_uri, name, cancel); !r) return r;
            if (pd.uri.empty()) continue;
            if (auto r = pd.parse_cache_def(*this, cancel); !r) return r;

            SheetPivotTableInfo info(env);
            auto copy_t = [&](Text t, Text& dst) noexcept -> Expected<void> {
                auto k = keep(out.strings, t);
                if (!k) return std::unexpected(k.error());
                dst = *k;
                return {};
            };
            if (auto r = copy_t(pd.name, info.name); !r) return r;
            if (auto r = copy_t(sheets[si].name, info.sheet); !r) return r;
            if (auto r = copy_t(pd.uri, info.part_uri); !r) return r;
            info.cache_id = pd.cache_id;
            if (auto r = copy_t(pd.cache_def_uri, info.cache_definition_uri); !r) return r;
            if (auto r = copy_t(pd.cache_rec_uri, info.cache_records_uri); !r) return r;
            if (auto r = copy_t(pd.source_type, info.source_type); !r) return r;
            if (auto r = copy_t(pd.source_sheet, info.source_sheet); !r) return r;
            if (auto r = copy_t(pd.source_range, info.source_range); !r) return r;
            if (auto r = copy_t(pd.location, info.location); !r) return r;
            info.record_count = pd.record_count;
            if (auto r = copy_t(pd.style, info.style); !r) return r;
            info.row_grand_totals = pd.row_grand_totals;
            info.col_grand_totals = pd.col_grand_totals;

            for (std::size_t i = 0; i < pd.cache_fields.size(); ++i) {
                SheetPivotCacheFieldInfo cf{};
                cf.index = pd.cache_fields[i].index;
                cf.unique_count = pd.cache_fields[i].unique_count;
                if (auto r = copy_t(pd.cache_fields[i].name, cf.name); !r) return r;
                if (!info.cache_fields.push(cf)) return budget;
            }
            auto push_axis = [&](const Vec<int32_t>& idxs, Vec<Text>& dst) noexcept -> Expected<void> {
                for (std::size_t i = 0; i < idxs.size(); ++i) {
                    const auto idx = static_cast<std::size_t>(idxs[i]);
                    if (idx < info.cache_fields.size()) {
                        if (!dst.push(info.cache_fields[idx].name)) return budget;
                    }
                }
                return {};
            };
            if (auto r = push_axis(pd.row_field_idxs, info.rows); !r) return r;
            if (auto r = push_axis(pd.col_field_idxs, info.columns); !r) return r;
            if (auto r = push_axis(pd.page_field_idxs, info.filters); !r) return r;
            for (std::size_t i = 0; i < pd.data_fields.size(); ++i) {
                SheetPivotValueInfo vi{};
                vi.field_index = pd.data_fields[i].field_index;
                if (auto r = copy_t(pd.data_fields[i].name, vi.name); !r) return r;
                if (auto r = copy_t(pd.data_fields[i].function, vi.function); !r) return r;
                if (vi.field_index < info.cache_fields.size()) vi.field = info.cache_fields[vi.field_index].name;
                if (!info.values.push(vi)) return budget;
            }
            if (!out.tables.push(std::move(info))) return budget;
        }
    }
    if (!name.empty() && out.tables.size() == 0) return stale;
    return {};
}

} // namespace ox
