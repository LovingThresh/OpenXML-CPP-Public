/**
 * @file PivotRefresh.cpp
 * @brief Preserve report XML and shared strings when refreshing related pivot tables.
 */

#include "PivotInternal.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox::sheet::pivot {

// Replace or update a single unqualified attribute inside an opening/empty XML tag.
void rewrite_xml_attr(Writer& w, Text tag_bytes, Text attr_name, Text attr_val,
                      bool add_if_missing = false) noexcept {
    const auto name_end = tag_bytes.find_first_of(" \t\r\n/>", 1);
    if (name_end == Text::npos) { w << tag_bytes; return; }
    w << tag_bytes.substr(0, name_end);
    Text rest = tag_bytes.substr(name_end);
    bool found = false;
    while (!rest.empty()) {
        const auto first = rest.find_first_not_of(" \t\r\n");
        if (first == Text::npos || rest[first] == '/' || rest[first] == '>') break;
        rest.remove_prefix(first);
        const auto eq = rest.find_first_of("= \t\r\n");
        if (eq == Text::npos) break;
        const Text aname = rest.substr(0, eq);
        const auto q = rest.find_first_of("\"'", eq);
        if (q == Text::npos) break;
        const auto qend = rest.find(rest[q], q + 1);
        if (qend == Text::npos) break;
        const Text raw_attr = rest.substr(0, qend + 1);
        rest.remove_prefix(qend + 1);
        if (aname == attr_name) {
            w << " " << aname << "=\"";
            w.escape_attr(attr_val);
            w << "\"";
            found = true;
        } else {
            w << " " << raw_attr;
        }
    }
    if (!found && add_if_missing) {
        w << " " << attr_name << "=\"";
        w.escape_attr(attr_val);
        w << "\"";
    }
    w << (tag_bytes.ends_with("/>") ? "/>" : ">");
}

void write_shared_item_elem(Writer& w, const SharedItem& si) noexcept {
    switch (si.kind) {
    case kCellNumber:
        w << "<n v=\""; write_double(w, si.number); w << "\"/>";
        break;
    case kCellBool:
        w << "<b v=\"" << (si.boolean ? "1" : "0") << "\"/>";
        break;
    case kCellText:
        w << "<s v=\""; w.escape_attr(si.text); w << "\"/>";
        break;
    case kCellError:
        w << "<e v=\""; w.escape_attr(si.text); w << "\"/>";
        break;
    default:
        w << "<m/>";
        break;
    }
}

// Preserve original <pivotCacheDefinition> attributes, <cacheField> attributes, and
// existing <sharedItems> metadata while updating recordCount, min/max, and items.
auto patch_cache_definition(Environment& env, Text old_xml, const PivotPlan& plan,
                            bool source_changed, Cancel cancel, String& out) noexcept -> Expected<bool> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, old_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    const char* const base = old_xml.data();
    struct SpanPatch { std::size_t begin, end; Text replacement; };
    Vec<SpanPatch> patches(env.memory, Budget::staging);
    SlabArena pa(env.memory, Budget::staging);

    int field_idx = -1;
    std::size_t cf_count = 0;
    bool ok = true;
    bool in_shared = false;
    unsigned shared_depth = 0;
    std::size_t shared_begin = 0;
    Text shared_open_tag{};

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        const std::size_t eb = static_cast<std::size_t>(e->bytes.data() - base);
        const std::size_t ee = eb + e->bytes.size();
        if (e->kind == Kind::Start) {
            const Text loc = e->local();
            if (loc == "pivotCacheDefinition") {
                char rcbuf[32];
                const int rcn = std::snprintf(rcbuf, sizeof(rcbuf), "%u", plan.record_count);
                Writer tw(env);
                rewrite_xml_attr(tw, e->bytes, "recordCount", Text(rcbuf, static_cast<std::size_t>(rcn)), true);
                if (!tw.good()) return budget;
                // Update refreshOnLoad="0" only if present on the source tag.
                String step1(env.memory, Budget::staging);
                if (!step1.append(tw.text().data(), tw.text().size())) return budget;
                Writer tw2(env);
                if (e->attr("refreshOnLoad").size()) {
                    rewrite_xml_attr(tw2, Text(step1.data(), step1.size()), "refreshOnLoad", "0", false);
                } else {
                    tw2 << Text(step1.data(), step1.size());
                }
                if (!tw2.good()) return budget;
                auto rk = keep(pa, tw2.text());
                if (!rk) return budget;
                if (!patches.push({eb, ee, *rk})) return budget;
            } else if (loc == "worksheetSource" && source_changed) {
                Writer sw(env);
                sw << "<worksheetSource ref=\"";
                write_range_ref(sw, plan.source_range);
                sw << "\" sheet=\"";
                sw.escape_attr(plan.source_sheet_name);
                sw << "\"/>";
                if (!sw.good()) return budget;
                auto rk = keep(pa, sw.text());
                if (!rk) return budget;
                if (!patches.push({eb, ee, *rk})) return budget;
            } else if (loc == "cacheField") {
                field_idx = static_cast<int>(cf_count++);
                if (static_cast<std::size_t>(field_idx) >= plan.cache_fields.size() ||
                    !eq_ascii_ci(e->attr("name"), plan.cache_fields[static_cast<std::size_t>(field_idx)].name)) {
                    ok = false;
                    break;
                }
            } else if (loc == "sharedItems" && field_idx >= 0) {
                in_shared = true;
                shared_depth = e->depth;
                shared_begin = eb;
                shared_open_tag = e->bytes;
            }
        } else if (e->kind == Kind::End) {
            const Text loc = e->local();
            if (loc == "sharedItems" && in_shared && e->depth == shared_depth) {
                in_shared = false;
                const auto& fb = plan.cache_fields[static_cast<std::size_t>(field_idx)];
                Writer sw(env);
                const bool empty_tag = (shared_begin == eb && ee == shared_begin + shared_open_tag.size() &&
                                        shared_open_tag.ends_with("/>"));
                if (fb.use_shared_items) {
                    char cbuf[32];
                    const int cn = std::snprintf(cbuf, sizeof(cbuf), "%zu", fb.shared_items.size());
                    rewrite_xml_attr(sw, shared_open_tag, "count", Text(cbuf, static_cast<std::size_t>(cn)), true);
                    if (!sw.good()) return budget;
                    String open_patched(env.memory, Budget::staging);
                    Text ot = sw.text();
                    if (ot.ends_with("/>")) ot.remove_suffix(2);
                    else if (ot.ends_with(">")) ot.remove_suffix(1);
                    if (!open_patched.append(ot.data(), ot.size())) return budget;
                    Writer fw(env);
                    fw << Text(open_patched.data(), open_patched.size()) << ">";
                    for (std::size_t s = 0; s < fb.shared_items.size(); ++s) {
                        write_shared_item_elem(fw, fb.shared_items[s]);
                    }
                    fw << "</sharedItems>";
                    if (!fw.good()) return budget;
                    auto rk = keep(pa, fw.text());
                    if (!rk) return budget;
                    if (!patches.push({shared_begin, ee, *rk})) return budget;
                } else {
                    // Numeric / non-sharedItems field: preserve existing flags (e.g. containsInteger="1"),
                    // update minValue / maxValue / containsBlank.
                    String cur(env.memory, Budget::staging);
                    if (!cur.append(shared_open_tag.data(), shared_open_tag.size())) return budget;
                    if (fb.has_number && fb.min_max_init && std::isfinite(fb.min_num) && std::isfinite(fb.max_num)) {
                        Writer mn(env), mx(env);
                        write_double(mn, fb.min_num);
                        write_double(mx, fb.max_num);
                        if (!mn.good() || !mx.good()) return budget;
                        Writer w1(env);
                        rewrite_xml_attr(w1, Text(cur.data(), cur.size()), "minValue", mn.text(), true);
                        if (!w1.good()) return budget;
                        cur.clear();
                        if (!cur.append(w1.text().data(), w1.text().size())) return budget;
                        Writer w2(env);
                        rewrite_xml_attr(w2, Text(cur.data(), cur.size()), "maxValue", mx.text(), true);
                        if (!w2.good()) return budget;
                        cur.clear();
                        if (!cur.append(w2.text().data(), w2.text().size())) return budget;
                    }
                    if (!fb.all_integer && Text(cur.data(), cur.size()).contains("containsInteger=")) {
                        Writer w3(env);
                        rewrite_xml_attr(w3, Text(cur.data(), cur.size()), "containsInteger", "0", false);
                        if (!w3.good()) return budget;
                        cur.clear();
                        if (!cur.append(w3.text().data(), w3.text().size())) return budget;
                    }
                    if (empty_tag) {
                        auto rk = keep(pa, Text(cur.data(), cur.size()));
                        if (!rk) return budget;
                        if (!patches.push({shared_begin, ee, *rk})) return budget;
                    } else {
                        Writer fw(env);
                        fw << Text(cur.data(), cur.size()) << old_xml.substr(shared_begin + shared_open_tag.size(),
                                                                              ee - (shared_begin + shared_open_tag.size()));
                        if (!fw.good()) return budget;
                        auto rk = keep(pa, fw.text());
                        if (!rk) return budget;
                        if (!patches.push({shared_begin, ee, *rk})) return budget;
                    }
                }
            } else if (loc == "cacheField") {
                field_idx = -1;
            }
        }
    }
    if (!ok || cf_count != plan.cache_fields.size()) return false;

    out.clear();
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        if (patches[i].begin < cursor || patches[i].end > old_xml.size()) return false;
        w << old_xml.substr(cursor, patches[i].begin - cursor) << patches[i].replacement;
        cursor = patches[i].end;
    }
    w << old_xml.substr(cursor);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return true;
}

// Preserve original <pivotTableDefinition>, <location> header/data row attributes,
// <pivotField> attributes, <rowFields>, <colFields>, <pageFields>, <dataFields>, and style info.
auto patch_pivot_table_def(Environment& env, Text old_xml, const PivotPlan& plan,
                           Cancel cancel, String& out) noexcept -> Expected<bool> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, old_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    const char* const base = old_xml.data();
    struct SpanPatch { std::size_t begin, end; Text replacement; };
    Vec<SpanPatch> patches(env.memory, Budget::staging);
    SlabArena pa(env.memory, Budget::staging);

    int pf_idx = -1;
    std::size_t pf_count = 0;
    bool in_items = false, in_row_items = false, in_col_items = false;
    unsigned items_depth = 0, ri_depth = 0, ci_depth = 0;
    std::size_t items_begin = 0, ri_begin = 0, ci_begin = 0;
    bool saw_location = false;

    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        const std::size_t eb = static_cast<std::size_t>(e->bytes.data() - base);
        const std::size_t ee = eb + e->bytes.size();
        if (e->kind == Kind::Start) {
            const Text loc = e->local();
            if (loc == "location") {
                saw_location = true;
                Writer rw(env);
                write_range_ref(rw, plan.location);
                if (!rw.good()) return budget;
                Writer lw(env);
                rewrite_xml_attr(lw, e->bytes, "ref", rw.text(), true);
                if (!lw.good()) return budget;
                auto rk = keep(pa, lw.text());
                if (!rk) return budget;
                if (!patches.push({eb, ee, *rk})) return budget;
            } else if (loc == "pivotField") {
                pf_idx = static_cast<int>(pf_count++);
            } else if (loc == "items" && pf_idx >= 0) {
                in_items = true;
                items_depth = e->depth;
                items_begin = eb;
            } else if (loc == "rowItems") {
                in_row_items = true;
                ri_depth = e->depth;
                ri_begin = eb;
            } else if (loc == "colItems") {
                in_col_items = true;
                ci_depth = e->depth;
                ci_begin = eb;
            }
        } else if (e->kind == Kind::End) {
            const Text loc = e->local();
            if (loc == "items" && in_items && e->depth == items_depth) {
                in_items = false;
                if (static_cast<std::size_t>(pf_idx) >= plan.cache_fields.size()) return false;
                const auto& fb = plan.cache_fields[static_cast<std::size_t>(pf_idx)];
                if (fb.use_shared_items) {
                    Writer iw(env);
                    iw << "<items count=\"" << (fb.shared_items.size() + 1) << "\">";
                    for (std::size_t s = 0; s < fb.shared_items.size(); ++s) iw << "<item x=\"" << s << "\"/>";
                    iw << "<item t=\"default\"/></items>";
                    if (!iw.good()) return budget;
                    auto rk = keep(pa, iw.text());
                    if (!rk) return budget;
                    if (!patches.push({items_begin, ee, *rk})) return budget;
                }
            } else if (loc == "pivotField") {
                pf_idx = -1;
            } else if (loc == "rowItems" && in_row_items && e->depth == ri_depth) {
                in_row_items = false;
                const uint32_t rdim = static_cast<uint32_t>(plan.row_fields.size());
                const uint32_t ritems = plan.row_key_count + (plan.col_grand_totals ? 1u : 0u);
                Writer rw(env);
                rw << "<rowItems count=\"" << ritems << "\">";
                for (uint32_t ri = 0; ri < plan.row_key_count; ++ri) {
                    rw << "<i>";
                    for (uint32_t k = 0; k < rdim; ++k) {
                        rw << "<x v=\"" << plan.row_key_tuples[static_cast<std::size_t>(ri) * rdim + k] << "\"/>";
                    }
                    rw << "</i>";
                }
                if (plan.col_grand_totals) rw << "<i t=\"grand\"><x/></i>";
                rw << "</rowItems>";
                if (!rw.good()) return budget;
                auto rk = keep(pa, rw.text());
                if (!rk) return budget;
                if (!patches.push({ri_begin, ee, *rk})) return budget;
            } else if (loc == "colItems" && in_col_items && e->depth == ci_depth) {
                in_col_items = false;
                const bool need_values_on_col = (plan.values.size() > 1);
                const uint32_t cdim = static_cast<uint32_t>(plan.col_fields.size());
                const uint32_t cgroups = cdim > 0 ? plan.col_key_count : 1u;
                const bool emit_cgrand = plan.row_grand_totals && cdim > 0;
                const uint32_t vdim = need_values_on_col ? static_cast<uint32_t>(plan.values.size()) : 1u;
                const uint32_t citems = (cgroups + (emit_cgrand ? 1u : 0u)) * vdim;
                Writer cw(env);
                cw << "<colItems count=\"" << citems << "\">";
                for (uint32_t ci = 0; ci < cgroups; ++ci) {
                    for (uint32_t v = 0; v < vdim; ++v) {
                        cw << "<i>";
                        for (uint32_t k = 0; k < cdim; ++k) {
                            cw << "<x v=\"" << plan.col_key_tuples[static_cast<std::size_t>(ci) * cdim + k] << "\"/>";
                        }
                        if (need_values_on_col) cw << "<x v=\"" << v << "\"/>";
                        cw << "</i>";
                    }
                }
                if (emit_cgrand) {
                    for (uint32_t v = 0; v < vdim; ++v) {
                        cw << "<i t=\"grand\">";
                        if (need_values_on_col) cw << "<x v=\"" << v << "\"/>";
                        else cw << "<x/>";
                        cw << "</i>";
                    }
                }
                cw << "</colItems>";
                if (!cw.good()) return budget;
                auto rk = keep(pa, cw.text());
                if (!rk) return budget;
                if (!patches.push({ci_begin, ee, *rk})) return budget;
            }
        }
    }
    if (!saw_location || pf_count != plan.cache_fields.size()) return false;

    out.clear();
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        if (patches[i].begin < cursor || patches[i].end > old_xml.size()) return false;
        w << old_xml.substr(cursor, patches[i].begin - cursor) << patches[i].replacement;
        cursor = patches[i].end;
    }
    w << old_xml.substr(cursor);
    if (!w.good()) return budget;
    if (!out.append(w.text().data(), w.text().size())) return budget;
    return true;
}

// The original entries stay in file order even if two rich strings have the
// same display text. New cells reuse the first matching index.
struct PivotStrings {
    Text uri, opening;
    Blob part;
    // Source reads must never resolve a bad index against pending additions.
    Vec<Text> values, appended;
    TextIndex ids;
    SlabArena& storage;
    std::size_t insertion{};
    uint64_t added{}, removed{};
    unsigned count{};
    bool has_count{}, has_unique{};

    PivotStrings(Environment& env, SlabArena& arena) noexcept
        : values(env.memory, Budget::staging), appended(env.memory, Budget::staging), ids(env), storage(arena) {}

    auto load(const Document& doc) noexcept -> Expected<void> {
        if (uri.empty()) return {};
        auto blob = doc.part(uri, doc.cancel);
        if (!blob) return std::unexpected(blob.error());
        part = std::move(*blob);
        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, part.text(), {.cancel = doc.cancel}); !r) return r;
        String buf(doc.env.memory, Budget::staging);
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::End && e->depth == 1 && !insertion) {
                insertion = static_cast<std::size_t>(e->bytes.data() - part.text().data());
            }
            if (e->kind != Kind::Start) continue;
            const bool main = e->ns() == kMainNs || e->ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
            if (e->depth == 1) {
                if (!main || e->local() != "sst") return malformed;
                opening = e->bytes;
                has_count = number(e->attr("count"), count);
                has_unique = !e->attr("uniqueCount").empty();
            } else if (main && e->depth == 2 && e->local() == "extLst") {
                insertion = static_cast<std::size_t>(e->bytes.data() - part.text().data());
            } else if (main && e->depth == 2 && e->local() == "si") {
                buf.clear();
                if (auto r = read_sheet_string(pull, e->depth, buf); !r) return r;
                auto saved = keep(storage, buf.size() ? Text(buf.data(), buf.size()) : Text{});
                if (!saved) return std::unexpected(saved.error());
                if (values.size() >= UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
                if (auto id = ids.intern(*saved, static_cast<uint32_t>(values.size())); !id)
                    return std::unexpected(id.error());
                if (!values.push(*saved)) return budget;
            }
        }
        if (opening.empty() || (!opening.ends_with("/>") && !insertion)) return malformed;
        return {};
    }

    auto intern(Text text) noexcept -> Expected<uint32_t> {
        ++added;
        const auto next = values.size() + appended.size();
        if (next >= UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
        auto entry = ids.intern(text, static_cast<uint32_t>(next), &storage);
        if (!entry) return std::unexpected(entry.error());
        if (entry->index == next && !appended.push(entry->key)) return budget;
        return entry->index;
    }

    auto write(Document& candidate) const noexcept -> Expected<void> {
        if (uri.empty() || (!appended.size() && (!has_count || added == removed))) return {};
        const Text xml = part.text();
        const auto start = static_cast<std::size_t>(opening.data() - xml.data());
        const bool empty = opening.ends_with("/>");
        const auto end = start + opening.size();
        const Text tag = opening.substr(1, opening.find_first_of(" \t\r\n/>") - 1);
        const Text prefix = tag.substr(0, tag.size() - Text("sst").size());
        Writer unique(candidate.env), header(candidate.env), out(candidate.env);
        Writer number_text(candidate.env);
        number_text << values.size() + appended.size();
        if (has_unique || has_count) rewrite_xml_attr(unique, opening, "uniqueCount", number_text.text(), true);
        else unique << opening;
        if (!number_text.good() || !unique.good()) return budget;
        if (has_count) {
            // count tracks references, not the number of new <si> entries.
            const uint64_t refs = (count >= removed ? count - removed : 0) + added;
            if (refs > UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
            number_text.clear();
            number_text << refs;
            rewrite_xml_attr(header, unique.text(), "count", number_text.text());
        } else header << unique.text();
        if (!number_text.good() || !header.good()) return budget;
        out << xml.substr(0, start);
        if (empty) out << header.text().substr(0, header.size() - 2) << ">";
        else out << header.text() << xml.substr(end, insertion - end);
        for (std::size_t i = 0; i < appended.size(); ++i) {
            if (candidate.cancel.requested()) return cancelled;
            out << "<" << prefix << "si><" << prefix << "t";
            if (preserve_space(appended[i])) out << " xml:space=\"preserve\"";
            out << ">";
            out.escape_cell(appended[i]);
            out << "</" << prefix << "t></" << prefix << "si>";
        }
        if (empty) out << "</" << tag << ">" << xml.substr(end);
        else out << xml.substr(insertion);
        if (!out.good()) return budget;
        return candidate.write_xml(nullptr, uri, out.text(), candidate.cancel);
    }
};

struct RefreshTarget {
    SheetEntry sheet;
    ParsedPivotDef table;
    CellRange location;
    Vec<Cell> grid;
    Vec<uint32_t> shared_ids;

    RefreshTarget(Environment& env, SlabArena& arena, SheetEntry dest) noexcept
        : sheet(dest), table(env, arena), grid(env.memory, Budget::staging), shared_ids(env.memory, Budget::staging) {}

    auto retain_grid(PivotPlan& plan, PivotStrings& strings) noexcept -> Expected<void> {
        location = plan.location;
        grid = std::move(plan.grid);
        const bool shared = !strings.uri.empty();
        if (shared && !shared_ids.reserve(grid.size())) return budget;
        for (std::size_t i = 0; i < grid.size(); ++i) {
            Cell& cell = grid[i];
            uint32_t id = UINT32_MAX;
            if (cell.kind == kCellText && shared) {
                auto index = strings.intern(cell.text);
                if (!index) return std::unexpected(index.error());
                id = *index;
                cell.text = {};
            } else if (!cell.text.empty()) {
                auto copy = keep(strings.storage, cell.text);
                if (!copy) return std::unexpected(copy.error());
                cell.text = *copy;
            }
            if (shared && !shared_ids.push(id)) return budget;
        }
        return {};
    }
};

struct RefreshGroup {
    Vec<uint32_t> members;
    explicit RefreshGroup(Environment& env) noexcept : members(env.memory, Budget::staging) {}
};

// Remap the axes once. The cache must contain shared items for the union
// of fields used by its reports, even when they have different layouts.
auto bind_cache_fields(ParsedPivotDef& table, std::span<const uint32_t> columns,
                       std::span<uint8_t> shared) noexcept -> Expected<void> {
    for (auto* axis : {&table.row_field_idxs, &table.col_field_idxs, &table.page_field_idxs}) {
        for (std::size_t i = 0; i < axis->size(); ++i) {
            const auto old = static_cast<uint32_t>((*axis)[i]);
            if (old >= columns.size() || columns[old] == UINT32_MAX) return invalid;
            (*axis)[i] = static_cast<int32_t>(columns[old]);
            shared[columns[old]] = 1;
        }
    }
    for (std::size_t i = 0; i < table.data_fields.size(); ++i) {
        auto& field = table.data_fields[i].field_index;
        if (field >= columns.size() || columns[field] == UINT32_MAX) return invalid;
        field = columns[field];
    }
    if (!table.data_fields.size()) return malformed;
    return {};
}

auto build_report(Document& candidate, PackageRoot* parts, PivotPlan& plan, RefreshTarget& target,
                  PivotStrings& strings, bool same_layout) noexcept -> Expected<void> {
    const auto& pd = target.table;
    plan.name = pd.name;
    plan.style = pd.style;
    plan.dest_sheet_name = target.sheet.name;
    plan.dest_sheet_uri = target.sheet.uri;
    plan.row_grand_totals = pd.row_grand_totals;
    plan.col_grand_totals = pd.col_grand_totals;
    plan.target_cell = {pd.location_range.row, pd.location_range.col, 1, 1};
    plan.header_rows = pd.first_data_row >= 2 && pd.col_field_idxs.size() ? 2 : 1;
    auto axis = [](const Vec<int32_t>& from, Vec<uint32_t>& to) {
        to.clear();
        for (std::size_t i = 0; i < from.size(); ++i)
            if (!to.push(static_cast<uint32_t>(from[i]))) return false;
        return true;
    };
    if (!axis(pd.row_field_idxs, plan.row_fields) || !axis(pd.col_field_idxs, plan.col_fields) ||
        !axis(pd.page_field_idxs, plan.page_fields)) return budget;
    plan.values.clear();
    for (std::size_t i = 0; i < pd.data_fields.size(); ++i) {
        const auto& value = pd.data_fields[i];
        AggFn fn{};
        if (!parse_agg_fn(value.function, fn)) return invalid;
        if (!plan.values.push({value.field_index, fn, value.name})) return budget;
    }
    if (auto r = build_pivot_grid(candidate, plan); !r) return r;
    String xml(candidate.env.memory, Budget::staging);
    Expected<bool> patched = false;
    if (same_layout) patched = patch_pivot_table_def(candidate.env, pd.table_xml.text(), plan, candidate.cancel, xml);
    if (!patched) return std::unexpected(patched.error());
    if (!*patched) {
        if (auto r = serialize_pivot_table_def(candidate.env, plan, pd.cache_id, xml); !r) return r;
    }
    if (auto r = replace_or_add_part(candidate, parts, pd.uri, kPivotTableCT, {xml.data(), xml.size()}); !r) return r;
    return target.retain_grid(plan, strings);
}

auto refresh_cache(const Document& source, Document& candidate, PackageRoot* parts,
                   std::span<const SheetEntry> sheets, const SheetRefreshPivotOptions& opts,
                   const RefreshGroup& group, Vec<RefreshTarget>& targets, PivotStrings& strings) noexcept -> Expected<void> {
    auto& first = targets[group.members[0]];
    auto& cache = first.table;
    if (auto r = cache.parse_cache_def(source, source.cancel); !r) return r;
    if (cache.cache_rec_uri.empty()) return malformed;
    const Text sheet = opts.source_sheet.empty() ? cache.source_sheet : opts.source_sheet;
    const Text range = opts.source_range.empty() ? cache.source_range : opts.source_range;
    if (range.empty()) return malformed;
    RangeData data(source.env);
    PivotPlan plan(source.env);
    plan.dest_sheet_name = first.sheet.name;
    if (auto r = load_source_headers_and_data(source, plan, sheet, range, data, sheets, &strings.values); !r) return r;
    Vec<uint8_t> shared(source.env.memory, Budget::staging);
    auto mask = shared.append_uninitialized(plan.headers.size());
    if (!mask) return std::unexpected(mask.error());
    std::fill_n(*mask, shared.size(), uint8_t{});
    // A filtered refresh can share this cache with an unselected report.
    // Retain its indexed fields even if none of the selected axes use them.
    Vec<uint32_t> columns(source.env.memory, Budget::staging);
    if (!columns.reserve(cache.cache_fields.size())) return budget;
    bool same_layout = plan.headers.size() == cache.cache_fields.size();
    for (std::size_t i = 0; i < cache.cache_fields.size(); ++i) {
        const auto& field = cache.cache_fields[i];
        uint32_t column = UINT32_MAX;
        if (plan.header_ids.find(field.name, column) && field.unique_count) shared[column] = 1;
        if (!columns.push(column)) return budget;
        if (column != i) same_layout = false;
    }
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        auto& table = targets[group.members[i]].table;
        if (table.cache_id != cache.cache_id) return malformed;
        if (auto r = bind_cache_fields(table, {columns.data(), columns.size()}, {shared.data(), shared.size()}); !r) return r;
    }
    if (auto r = build_pivot_cache(source, plan, data, {shared.data(), shared.size()}); !r) return r;
    {
        String xml(source.env.memory, Budget::staging);
        if (auto r = serialize_cache_records(source.env, plan, xml); !r) return r;
        if (auto r = replace_or_add_part(candidate, parts, cache.cache_rec_uri, kPivotCacheRecCT,
                                         {xml.data(), xml.size()}); !r) return r;
        const bool changed = !opts.source_sheet.empty() || !opts.source_range.empty();
        Expected<bool> patched = false;
        if (same_layout) patched = patch_cache_definition(source.env, cache.cache_xml.text(), plan, changed, source.cancel, xml);
        if (!patched) return std::unexpected(patched.error());
        if (!*patched) {
            if (cache.records_rid.empty()) return malformed;
            if (auto r = serialize_cache_definition(source.env, plan, cache.records_rid, xml); !r) return r;
        }
        if (auto r = replace_or_add_part(candidate, parts, cache.cache_def_uri, kPivotCacheDefCT,
                                         {xml.data(), xml.size()}); !r) return r;
    }
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        auto& target = targets[group.members[i]];
        if (auto r = build_report(candidate, parts, plan, target, strings, same_layout); !r) return r;
    }
    return {};
}

auto refresh_grids(const Document& source, Document& candidate, std::span<const SheetEntry> sheets,
                   const Vec<RefreshTarget>& targets, PivotStrings& strings) noexcept -> Expected<void> {
    struct SheetPatch {
        Writer xml;
        Vec<CellRange> ranges;
        explicit SheetPatch(Environment& env) noexcept : xml(env), ranges(env.memory, Budget::staging) {}
    };
    Vec<SheetPatch> patches(source.env.memory, Budget::staging);
    Vec<SheetEdit> edits(source.env.memory, Budget::staging);
    Vec<GridReplacement> grids(source.env.memory, Budget::staging);
    // Target discovery keeps all the tables on one worksheet contiguous.
    std::size_t i = 0;
    if (!edits.reserve(sheets.size())) return budget;
    for (const auto& sheet : sheets) {
        const Text uri = sheet.uri;
        if (i == targets.size() || targets[i].sheet.uri != uri) {
            if (!edits.push({uri, sheet.name, {}, {}})) return budget;
            continue;
        }
        grids.clear();
        do {
            const auto& t = targets[i++];
            if (!grids.push({t.table.location_range, t.location, {t.grid.data(), t.grid.size()},
                             {t.shared_ids.data(), t.shared_ids.size()}})) return budget;
        } while (i < targets.size() && targets[i].sheet.uri == uri);

        Worksheet ws(source);
        auto part = source.part(uri, source.cancel);
        if (!part) return std::unexpected(part.error());
        ws.xml = part->text();
        SheetPatch patch(source.env);
        if (auto r = replace_grids(ws, {grids.data(), grids.size()}, patch.ranges, patch.xml, strings.removed); !r)
            return r;
        if (!edits.push({uri, sheet.name, patch.xml.text(), {patch.ranges.data(), patch.ranges.size()}}) ||
            !patches.push(std::move(patch))) return budget;
    }
    if (auto r = strings.write(candidate); !r) return r;
    return write_worksheet_batch(candidate, {edits.data(), edits.size()}, source.cancel);
}

} // namespace ox::sheet::pivot

namespace ox {

auto Document::refresh_sheet_pivot(HybridTxEngine* writer, Text locator,
                                   const SheetRefreshPivotOptions& opts) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::pivot;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (parts_->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);

    SlabArena tmp(env.memory, Budget::staging);
    Vec<SheetEntry> sheets(env.memory, Budget::staging);
    PivotStrings strings(env, tmp);
    if (auto r = list_workbook_sheets(*this, tmp, sheets, cancel, &strings.uri); !r) return std::unexpected(r.error());
    const std::span<const SheetEntry> all(sheets.data(), sheets.size());
    SheetEntry selected{};
    if (!locator.empty()) {
        if (auto r = select_sheet(all, locator, selected); !r) return std::unexpected(r.error());
    }
    Vec<RefreshTarget> targets(env.memory, Budget::staging);
    Vec<RefreshGroup> groups(env.memory, Budget::staging);
    TextIndex cache_ids(env), table_ids(env);
    for (const auto& sheet : all) {
        if (!locator.empty() && sheet.uri != selected.uri) continue;
        auto rels_uri = rels_uri_for(env, tmp, sheet.uri);
        if (!rels_uri) return std::unexpected(rels_uri.error());
        auto rels = part(*rels_uri, cancel);
        if (!rels) {
            if (rels.error() == InternalError::Stale) continue;
            return std::unexpected(rels.error());
        }
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, rels->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->local() != "Relationship" || e->ns() != kPkgRelNs ||
                e->attr("Type") != kPivotTableRelType) continue;
            if (e->attr("TargetMode") == "External") return malformed;
            auto uri = resolve_rel_target(env, tmp, sheet.uri, e->attr("Target"));
            if (!uri) return std::unexpected(uri.error());
            RefreshTarget target(env, tmp, sheet);
            if (auto r = target.table.parse_table(*this, *uri, opts.name, cancel); !r) return std::unexpected(r.error());
            if (target.table.uri.empty()) continue;
            if (target.table.cache_def_uri.empty() || !fits(target.table.location_range)) return malformed;
            if (targets.size() >= UINT32_MAX) return std::unexpected(InternalError::SecurityLimit);
            const auto index = static_cast<uint32_t>(targets.size());
            auto table = table_ids.intern(*uri, index);
            if (!table) return std::unexpected(table.error());
            if (table->index != index) return malformed;
            auto group = cache_ids.intern(target.table.cache_def_uri, static_cast<uint32_t>(groups.size()));
            if (!group) return std::unexpected(group.error());
            if (group->index == groups.size() && !groups.push(RefreshGroup(env))) return budget;
            if (!groups[group->index].members.push(index) || !targets.push(std::move(target))) return budget;
        }
    }
    if (!targets.size()) return stale;
    if (auto r = strings.load(*this); !r) return std::unexpected(r.error());

    // All reads use the original document. Only a fully prepared, validated
    // candidate may replace it, including inside an explicit transaction.
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    for (std::size_t i = 0; i < groups.size(); ++i) {
        auto r = refresh_cache(*this, candidate, candidate.parts_, all, opts, groups[i], targets, strings);
        if (!r) return std::unexpected(r.error());
    }
    if (auto r = refresh_grids(*this, candidate, all, targets, strings); !r) return std::unexpected(r.error());
    if (cancel.requested()) return cancelled;
    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    exchange(candidate);
    return static_cast<uint32_t>(targets.size());
}

} // namespace ox
