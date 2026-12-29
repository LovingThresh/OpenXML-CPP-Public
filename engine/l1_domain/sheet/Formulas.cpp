/**
 * @file Formulas.cpp
 * @brief Document formula edits, recalculation, defined names and inspection.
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

constexpr Text kMetaUri = "xl/metadata.xml";
constexpr Text kMetaTarget = "metadata.xml";
constexpr Text kMetaContentType = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheetMetadata+xml";
constexpr Text kMetaRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/sheetMetadata";

constexpr Text kDynamicArrayMetadataXml =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
    "<metadata xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""
    " xmlns:xda=\"http://schemas.microsoft.com/office/spreadsheetml/2017/dynamicarray\">"
    "<metadataTypes count=\"1\">"
    "<metadataType name=\"XLDAPR\" minSupportedVersion=\"120000\" copy=\"1\" pasteAll=\"1\""
    " pasteValues=\"1\" merge=\"1\" splitFirst=\"1\" rowColShift=\"1\" clearFormats=\"1\""
    " clearComments=\"1\" assign=\"1\" coerce=\"1\"/>"
    "</metadataTypes>"
    "<futureMetadata name=\"XLDAPR\" count=\"1\">"
    "<bk><extLst><ext uri=\"{BDBB8CDC-FA1E-496E-A857-3C3F30C029C3}\">"
    "<xda:dynamicArrayProperties fDynamic=\"1\" fCollapsed=\"0\"/>"
    "</ext></extLst></bk>"
    "</futureMetadata>"
    "<cellMetadata count=\"1\"><bk><rc t=\"1\" v=\"0\"/></bk></cellMetadata>"
    "</metadata>";

void write_range_ref(Writer& w, uint32_t r0, uint32_t c0, uint32_t r1, uint32_t c1) noexcept {
    write_cell_ref(w, r0, c0);
    if (r0 != r1 || c0 != c1) {
        w << ":";
        write_cell_ref(w, r1, c1);
    }
}

bool parse_a1_range_simple(Text s, uint32_t& r0, uint32_t& c0, uint32_t& r1, uint32_t& c1) noexcept {
    const std::size_t colon = s.find(':');
    if (colon == Text::npos) {
        if (!parse_a1_cell_simple(s, r0, c0)) return false;
        r1 = r0;
        c1 = c0;
        return true;
    }
    if (!parse_a1_cell_simple(s.substr(0, colon), r0, c0)) return false;
    if (!parse_a1_cell_simple(s.substr(colon + 1), r1, c1)) return false;
    if (r0 > r1) std::swap(r0, r1);
    if (c0 > c1) std::swap(c0, c1);
    return true;
}

bool valid_defined_name(Text name) noexcept {
    if (name.empty() || name.size() > 255) return false;
    if (!is_ident_start(name[0])) return false;
    for (char c : name) {
        if (!is_ident_char(c)) return false;
    }
    if (eq_ascii(name, "TRUE") || eq_ascii(name, "FALSE") || eq_ascii(name, "R") || eq_ascii(name, "C")) return false;
    uint32_t r = 0, c = 0;
    if (parse_a1_cell_simple(name, r, c)) return false;
    return true;
}

auto allocate_next_rid(Text rels_xml, char* buf, std::size_t cap) noexcept -> Text {
    unsigned max_id = 0;
    std::size_t pos = 0;
    while (pos < rels_xml.size()) {
        const std::size_t f = rels_xml.find("Id=\"rId", pos);
        if (f == Text::npos) break;
        const std::size_t ns = f + 7;
        std::size_t ne = ns;
        while (ne < rels_xml.size() && is_digit(rels_xml[ne])) ++ne;
        unsigned v = 0;
        if (ne > ns && number(rels_xml.substr(ns, ne - ns), v) && v > max_id) max_id = v;
        pos = ne;
    }
    const int n = std::snprintf(buf, cap, "rId%u", max_id + 1);
    return n > 0 ? Text(buf, static_cast<std::size_t>(n)) : Text("rId1");
}

constexpr uint8_t kActionDefine = 0;
constexpr uint8_t kActionResolve = 1;
constexpr uint8_t kInspectPrecedents = 0;
constexpr uint8_t kInspectDependents = 1;
constexpr uint8_t kInspectSpillInfo = 2;
constexpr uint8_t kInspectA1ToR1C1 = 3;
constexpr uint8_t kInspectR1C1ToA1 = 4;

auto ensure_dynamic_array_metadata(Document& doc, PackageRoot* parts,
                                   Cancel cancel) noexcept -> Expected<void> {
    if (!parts) return stale;
    if (parts->find(kMetaUri)) return {};
    if (parts->refs.load(std::memory_order_acquire) != 1) return std::unexpected(InternalError::Conflict);
    auto mime = doc.env.blobs.copy(kMetaContentType, Budget::shared_baseline);
    auto body = doc.env.blobs.copy(kDynamicArrayMetadataXml, Budget::private_chunks);
    if (!mime || !body) return budget;
    if (auto r = parts->add(kMetaUri, *mime, opc::RawBytes{std::move(*body)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();

    if (auto rel_idx = parts->find("xl/_rels/workbook.xml.rels")) {
        auto rel_blob = parts->items[*rel_idx].materialize(doc.env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        if (rxml.find(kMetaRelType) == Text::npos) {
            const auto close = rxml.rfind("</Relationships>");
            if (close == Text::npos) return malformed;
            char rid_buf[32];
            const Text rid = allocate_next_rid(rxml, rid_buf, sizeof(rid_buf));
            Writer w(doc.env);
            w << rxml.substr(0, close)
              << "<Relationship Id=\"" << rid << "\" Type=\"" << kMetaRelType << "\" Target=\"" << kMetaTarget << "\"/>"
              << rxml.substr(close);
            if (!w.good()) return budget;
            auto rcopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
            if (!rcopy) return std::unexpected(rcopy.error());
            const auto prev = parts->items[*rel_idx].retained_bytes();
            if (auto r = parts->replace(*rel_idx, opc::RawBytes{std::move(*rcopy)}); !r) return r;
            parts->payload_bytes = parts->payload_bytes - prev + parts->items[*rel_idx].retained_bytes();
        }
    }

    if (auto ct_idx = parts->find("[Content_Types].xml")) {
        auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
        if (!ct_blob) return std::unexpected(ct_blob.error());
        Text cxml = ct_blob->text();
        if (cxml.find("/xl/metadata.xml") == Text::npos) {
            const auto close = cxml.rfind("</Types>");
            if (close == Text::npos) return malformed;
            Writer w(doc.env);
            w << cxml.substr(0, close)
              << "<Override PartName=\"/xl/metadata.xml\" ContentType=\"" << kMetaContentType << "\"/>"
              << cxml.substr(close);
            if (!w.good()) return budget;
            auto ccopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
            if (!ccopy) return std::unexpected(ccopy.error());
            const auto prev = parts->items[*ct_idx].retained_bytes();
            if (auto r = parts->replace(*ct_idx, opc::RawBytes{std::move(*ccopy)}); !r) return r;
            parts->payload_bytes = parts->payload_bytes - prev + parts->items[*ct_idx].retained_bytes();
        }
    }
    return {};
}

} // namespace ox::sheet::formula

namespace ox {

auto Document::set_sheet_formula(HybridTxEngine* writer, Text locator,
                                 const SheetSetFormulaOptions& opts) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::formula;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    const Text formula_body = strip_leading_eq(opts.formula);
    if (formula_body.empty()) return invalid;
    if (!opts.has_cell && !opts.has_range) return invalid;

    uint32_t r0 = 0, c0 = 0, r1 = 0, c1 = 0;
    if (opts.has_cell) {
        if (!parse_a1_cell_simple(opts.cell, r0, c0)) return invalid;
        r1 = r0; c1 = c0;
    } else {
        if (!parse_a1_range_simple(opts.range, r0, c0, r1, c1)) return invalid;
    }

    uint32_t sr0 = r0, sc0 = c0, sr1 = r1, sc1 = c1;
    if (opts.has_spill_range) {
        if (!parse_a1_range_simple(opts.spill_range, sr0, sc0, sr1, sc1)) return invalid;
        if (sr0 != r0 || sc0 != c0) return invalid;
    }

    const bool is_dyn = opts.is_dynamic_array ||
                        (opts.has_formula_type && eq_ascii(opts.formula_type, "dynamic_array")) ||
                        opts.has_spill_range;
    const bool is_arr = is_dyn || opts.is_array ||
                        (opts.has_formula_type && eq_ascii(opts.formula_type, "array"));

    const CellRange target{r0, c0, r1 - r0 + 1, c1 - c0 + 1};
    const CellRange spill{r0, c0, sr1 - r0 + 1, sc1 - c0 + 1};
    const bool has_grid = !opts.cached_values.empty();
    if (has_grid && (!is_arr || !opts.cached_rows || !opts.cached_cols ||
                     opts.cached_rows > spill.rows || opts.cached_cols > spill.cols ||
                     uint64_t(opts.cached_rows) * opts.cached_cols != opts.cached_values.size())) return invalid;
    if ((!is_arr && uint64_t(target.rows) * target.cols > UINT32_MAX) || opts.cached_values.size() > UINT32_MAX)
        return std::unexpected(InternalError::SecurityLimit);

    WorkbookIndex wb_idx(env);
    if (auto r = wb_idx.load(*this, cancel); !r) return std::unexpected(r.error());
    const std::size_t sidx = wb_idx.find_sheet_idx(locator);
    if (sidx == Text::npos) return stale;

    SheetModel sheet(env);
    if (auto r = sheet.load(*this, wb_idx.sheets[sidx].name, wb_idx.sheets[sidx].uri, cancel); !r) {
        return std::unexpected(r.error());
    }

    // Only a dynamic array may replace its own declared spill. Include the old
    // footprint in both conflict detection and dependency invalidation on shrink.
    const CellRange written = is_arr ? spill : target;
    CellRange old_spill{};
    const auto* previous = is_dyn ? sheet.find_cell(r0, c0) : nullptr;
    if (previous && previous->cm && previous->formula_type == "array") {
        if (!parse_range(previous->formula_ref, old_spill) || old_spill.row != r0 || old_spill.col != c0)
            return malformed;
    }
    const CellRange edits[]{written, old_spill};
    const std::span<const CellRange> affected{edits, old_spill.rows ? 2u : 1u};
    if (auto r = sheet.check_formula_groups(affected, cancel, old_spill.rows ? previous : nullptr); !r)
        return std::unexpected(r.error());
    {
        Worksheet merge_ws(*this);
        merge_ws.xml = sheet.xml;
        Vec<CellRange> merges(env.memory, Budget::staging);
        if (auto r = merge_ws.load_merges(merges, written); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < merges.size(); ++i) {
            if (cancel.requested()) return cancelled;
            const auto& m = merges[i];
            const auto bottom = std::min(written.row + written.rows, m.row + m.rows);
            const auto right = std::min(written.col + written.cols, m.col + m.cols);
            if (bottom > m.row + 1 || right > m.col + 1) return std::unexpected(InternalError::Conflict);
        }
    }

    auto f_copy = keep(sheet.strings, formula_body);
    if (!f_copy) return std::unexpected(f_copy.error());

    uint32_t changed = 0;
    if (is_arr) {
        // A declared range must not claim unrelated values as cached spill cells.
        // Scan stored cells only, even for a very large sparse ref.
        if (spill.rows > 1 || spill.cols > 1) {
            for (std::size_t i = 0; i < sheet.cells.size(); ++i) {
                if ((i & 255u) == 0 && cancel.requested()) return cancelled;
                const auto& c = sheet.cells[i];
                if ((c.row0 == r0 && c.col0 == c0) || !c.inside(spill)) continue;
                if (c.has_formula || (c.has_value && !c.inside(old_spill)))
                    return std::unexpected(InternalError::Conflict);
            }
        }
        if (old_spill.rows) {
            for (std::size_t i = 0; i < sheet.cells.size(); ++i) {
                if ((i & 255u) == 0 && cancel.requested()) return cancelled;
                auto& c = sheet.cells[i];
                if (!c.has_formula && c.has_value && c.inside(old_spill)) c.clear_spill_value();
            }
        }
        auto anchor = sheet.upsert_cell(r0, c0);
        if (!anchor) return std::unexpected(anchor.error());
        (*anchor)->has_value = false;
        (*anchor)->value = {};
        (*anchor)->type = {};
        (*anchor)->has_formula = true;
        (*anchor)->formula = *f_copy;
        (*anchor)->formula_type = "array";
        (*anchor)->modified = true;
        (*anchor)->remove = false;
        Writer ref_w(env);
        write_range_ref(ref_w, sr0, sc0, sr1, sc1);
        if (!ref_w.good()) return budget;
        auto ref_c = keep(sheet.strings, ref_w.text());
        if (!ref_c) return std::unexpected(ref_c.error());
        (*anchor)->formula_ref = *ref_c;
        if (is_dyn) (*anchor)->cm = 1;
        if (opts.has_cached_value) {
            if (auto r = apply_cell_value(env, sheet.strings, **anchor, opts.cached_value, true); !r) {
                return std::unexpected(r.error());
            }
        }
        ++changed;

        // Populate 2D cached_values across spill/array range if supplied.
        if (has_grid) {
            for (uint32_t dr = 0; dr < opts.cached_rows; ++dr) {
                if (cancel.requested()) return cancelled;
                for (uint32_t dc = 0; dc < opts.cached_cols; ++dc) {
                    const std::size_t idx = size_t(dr) * opts.cached_cols + dc;
                    auto cell = sheet.upsert_cell(sr0 + dr, sc0 + dc);
                    if (!cell) return std::unexpected(cell.error());
                    (*cell)->modified = true;
                    (*cell)->remove = false;
                    if (auto r = apply_cell_value(env, sheet.strings, **cell, opts.cached_values[idx],
                                                  dr == 0 && dc == 0); !r) {
                        return std::unexpected(r.error());
                    }
                    if (dr != 0 || dc != 0) ++changed;
                }
            }
        }
        if (is_dyn) {
            if (writer && !parts_->find(kMetaUri)) {
                if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
            }
            if (auto r = ensure_dynamic_array_metadata(*this, parts_, cancel); !r) {
                return std::unexpected(r.error());
            }
        }
    } else {
        for (uint32_t r = r0; r <= r1; ++r) {
            if (cancel.requested()) return cancelled;
            for (uint32_t c = c0; c <= c1; ++c) {
                auto cell = sheet.upsert_cell(r, c);
                if (!cell) return std::unexpected(cell.error());
                (*cell)->has_value = false;
                (*cell)->value = {};
                (*cell)->type = {};
                (*cell)->has_formula = true;
                (*cell)->formula = *f_copy;
                (*cell)->formula_type = {};
                (*cell)->formula_ref = {};
                (*cell)->formula_si = {};
                (*cell)->modified = true;
                (*cell)->remove = false;
                if (opts.has_cached_value) {
                    if (auto res = apply_cell_value(env, sheet.strings, **cell, opts.cached_value, true); !res) {
                        return std::unexpected(res.error());
                    }
                }
                ++changed;
            }
        }
    }

    String out_xml(env.memory, Budget::staging);
    if (auto r = sheet.serialize_xml(env, out_xml); !r) return std::unexpected(r.error());
    if (auto r = invalidate_workbook_formula_caches(*this, writer, sheet.uri, wb_idx.sheets[sidx].name,
            affected, cancel, {out_xml.data(), out_xml.size()}); !r)
        return std::unexpected(r.error());
    return changed;
}

auto Document::fill_sheet_formula_down(HybridTxEngine* writer, Text locator, Text source,
                                       bool has_count, uint32_t count,
                                       bool has_until_row0, uint32_t until_row0) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::formula;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    uint32_t sr0 = 0, sc0 = 0, sr1 = 0, sc1 = 0;
    if (!parse_a1_range_simple(source, sr0, sc0, sr1, sc1) || sr0 != sr1) return invalid;

    WorkbookIndex wb_idx(env);
    if (auto r = wb_idx.load(*this, cancel); !r) return std::unexpected(r.error());
    const std::size_t sidx = wb_idx.find_sheet_idx(locator);
    if (sidx == Text::npos) return stale;

    SheetModel sheet(env);
    if (auto r = sheet.load(*this, wb_idx.sheets[sidx].name, wb_idx.sheets[sidx].uri, cancel); !r) {
        return std::unexpected(r.error());
    }

    uint32_t end_row0 = sr0;
    if (has_count) {
        if (count == 0 || count >= max_rows - sr0) return invalid;
        end_row0 = sr0 + count;
    } else if (has_until_row0) {
        if (until_row0 <= sr0 || until_row0 >= max_rows) return invalid;
        end_row0 = until_row0;
    } else {
        for (std::size_t i = 0; i < sheet.cells.size(); ++i) {
            if (sheet.cells[i].row0 > end_row0) end_row0 = sheet.cells[i].row0;
        }
        if (end_row0 <= sr0) return 0u;
    }

    // Collect source row formula cells.
    Vec<ParsedCell> src_cells(env.memory, Budget::staging);
    for (uint32_t c = sc0; c <= sc1; ++c) {
        if (const ParsedCell* p = sheet.find_cell(sr0, c); p && p->has_formula && !p->formula.empty()) {
            if (auto r = src_cells.push(*p); !r) return std::unexpected(r.error());
        }
    }
    if (src_cells.size() == 0) return invalid;

    // A fill skips columns without a source formula. Keep gaps clean.
    Vec<CellRange> edits(env.memory, Budget::staging);
    for (std::size_t i = 0; i < src_cells.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto col = src_cells[i].col0;
        if (i && col == src_cells[i - 1].col0 + 1) ++edits[edits.size() - 1].cols;
        else if (!edits.push({sr0 + 1, col, end_row0 - sr0, 1})) return budget;
    }
    if (auto r = sheet.check_formula_groups({edits.data(), edits.size()}, cancel); !r) return std::unexpected(r.error());
    {
        Worksheet merge_ws(*this);
        merge_ws.xml = sheet.xml;
        Vec<CellRange> merges(env.memory, Budget::staging);
        const CellRange window{sr0 + 1, sc0, end_row0 - sr0, sc1 - sc0 + 1};
        if (auto r = merge_ws.load_merges(merges, window); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < merges.size(); ++i) {
            if (cancel.requested()) return cancelled;
            const auto& m = merges[i];
            // Check the bottom-right written cell in the intersection. All
            // other cells are safe only if that cell is itself the anchor.
            const auto* end = std::lower_bound(src_cells.data(), src_cells.data() + src_cells.size(),
                m.col + m.cols, [](const ParsedCell& c, unsigned limit) { return c.col0 < limit; });
            if (end == src_cells.data() || end[-1].col0 < m.col) continue;
            if (end[-1].col0 != m.col || std::min(end_row0, m.row + m.rows - 1) != m.row)
                return std::unexpected(InternalError::Conflict);
        }
    }

    auto& eng = baseline_formula_engine();
    uint32_t changed = 0;
    for (uint32_t r = sr0 + 1; r <= end_row0; ++r) {
        if (cancel.requested()) return cancelled;
        const int32_t drow = static_cast<int32_t>(r - sr0);
        for (std::size_t k = 0; k < src_cells.size(); ++k) {
            String shifted(env.memory, Budget::staging);
            if (auto sr = eng.shift_refs(env, src_cells[k].formula, drow, 0, shifted); !sr) {
                return std::unexpected(sr.error());
            }
            auto f_copy = keep(sheet.strings, Text(shifted.data(), shifted.size()));
            if (!f_copy) return std::unexpected(f_copy.error());
            auto dst = sheet.upsert_cell(r, src_cells[k].col0);
            if (!dst) return std::unexpected(dst.error());
            (*dst)->has_formula = true;
            (*dst)->formula = *f_copy;
            (*dst)->formula_type = {};
            (*dst)->formula_ref = {};
            (*dst)->formula_si = {};
            (*dst)->has_value = false;
            (*dst)->value = {};
            (*dst)->type = {};
            (*dst)->modified = true;
            (*dst)->remove = false;
            if (src_cells[k].style > 0) (*dst)->style = src_cells[k].style;
            ++changed;
        }
    }

    String out_xml(env.memory, Budget::staging);
    if (auto r = sheet.serialize_xml(env, out_xml); !r) return std::unexpected(r.error());
    if (auto r = invalidate_workbook_formula_caches(*this, writer, sheet.uri, wb_idx.sheets[sidx].name,
            {edits.data(), edits.size()}, cancel, {out_xml.data(), out_xml.size()}); !r)
        return std::unexpected(r.error());
    return changed;
}

auto Document::calculate_sheet(HybridTxEngine* writer, const SheetCalculateOptions& opts) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::formula;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    WorkbookIndex wb_idx(env);
    if (auto r = wb_idx.load(*this, cancel); !r) return std::unexpected(r.error());
    if (wb_idx.sheets.size() == 0) return 0u;

    std::size_t target_sidx = Text::npos;
    if (opts.has_sheet) {
        target_sidx = wb_idx.find_sheet_idx(opts.sheet_locator);
        if (target_sidx == Text::npos) return stale;
    }

    // Load sharedStrings once for the entire workbook pool instead of once per worksheet.
    SlabArena shared_sst_arena(env.memory, Budget::staging);
    Vec<Text> shared_sst(env.memory, Budget::staging);
    if (auto r = load_shared_strings(*this, wb_idx.shared_strings_uri, wb_idx.has_shared_strings_rel,
                                     shared_sst_arena, shared_sst, cancel); !r) {
        return std::unexpected(r.error());
    }

    SheetModelPool sheets(env);
    if (auto r = sheets.init(wb_idx.sheets.size()); !r) return std::unexpected(r.error());

    // Pre-parse requested cell coordinates once into a deduplicated hash set.
    Vec<uint64_t> filter_keys(env.memory, Budget::staging);
    Vec<uint32_t> filter_buckets(env.memory, Budget::staging);
    const bool has_cell_filter = !opts.cells.empty();
    if (has_cell_filter) {
        for (Text req_c : opts.cells) {
            uint32_t rr = 0, cc = 0;
            if (!parse_a1_cell_simple(req_c, rr, cc)) continue;
            const uint64_t k = SheetModel::cell_key(rr, cc);
            bool dup = false;
            if (filter_buckets.size() > 0) {
                const std::size_t mask = filter_buckets.size() - 1;
                std::size_t pos = static_cast<std::size_t>(SheetModel::mix64(k)) & mask;
                for (std::size_t probe = 0; probe <= mask; ++probe) {
                    const uint32_t slot = filter_buckets[pos];
                    if (slot == 0) break;
                    if (filter_keys[slot - 1] == k) { dup = true; break; }
                    pos = (pos + 1) & mask;
                }
            } else {
                for (std::size_t i = 0; i < filter_keys.size(); ++i) {
                    if (filter_keys[i] == k) { dup = true; break; }
                }
            }
            if (dup) continue;
            if (auto r = filter_keys.push(k); !r) return std::unexpected(r.error());
            if (filter_keys.size() * 10 >= filter_buckets.size() * 7) {
                const std::size_t cap = filter_buckets.size() ? filter_buckets.size() * 2 : 32u;
                Vec<uint32_t> next(env.memory, Budget::staging);
                if (next.reserve(cap)) {
                    auto ptr = next.append_uninitialized(cap);
                    if (ptr) {
                        std::memset(*ptr, 0, cap * sizeof(uint32_t));
                        const std::size_t mask = cap - 1;
                        for (uint32_t i = 0; i < static_cast<uint32_t>(filter_keys.size()); ++i) {
                            std::size_t pos = static_cast<std::size_t>(SheetModel::mix64(filter_keys[i])) & mask;
                            while (next[pos] != 0) pos = (pos + 1) & mask;
                            next[pos] = i + 1;
                        }
                        filter_buckets = std::move(next);
                    }
                }
            } else if (filter_buckets.size() > 0) {
                const std::size_t mask = filter_buckets.size() - 1;
                std::size_t pos = static_cast<std::size_t>(SheetModel::mix64(k)) & mask;
                while (filter_buckets[pos] != 0) pos = (pos + 1) & mask;
                filter_buckets[pos] = static_cast<uint32_t>(filter_keys.size());
            }
        }
    }
    auto cell_in_filter = [&](uint32_t r0, uint32_t c0) noexcept -> bool {
        if (!has_cell_filter) return true;
        if (filter_keys.size() == 0) return false;
        const uint64_t k = SheetModel::cell_key(r0, c0);
        if (filter_buckets.size() > 0) {
            const std::size_t mask = filter_buckets.size() - 1;
            std::size_t pos = static_cast<std::size_t>(SheetModel::mix64(k)) & mask;
            for (std::size_t probe = 0; probe <= mask; ++probe) {
                const uint32_t slot = filter_buckets[pos];
                if (slot == 0) return false;
                if (filter_keys[slot - 1] == k) return true;
                pos = (pos + 1) & mask;
            }
            return false;
        }
        for (std::size_t i = 0; i < filter_keys.size(); ++i) {
            if (filter_keys[i] == k) return true;
        }
        return false;
    };

    SlabArena eval_strings(env.memory, Budget::staging);
    FormulaEvalLimits limits{};
    if (opts.has_max_evaluation_steps) limits.max_steps = opts.max_evaluation_steps;
    const uint32_t max_formulas = opts.has_max_formula_count ? opts.max_formula_count : UINT32_MAX;
    auto& eng = baseline_formula_engine();
    WorkbookEvalContext ctx(env, *this, eval_strings, wb_idx, shared_sst, cancel, sheets, eng, limits, max_formulas);

    bool need_metadata = false;
    uint32_t updated = 0;

    for (std::size_t si = 0; si < wb_idx.sheets.size(); ++si) {
        if (target_sidx != Text::npos && si != target_sidx) continue;
        auto sm_r = sheets.ensure_loaded(si, *this, wb_idx, shared_sst, cancel);
        if (!sm_r) return std::unexpected(sm_r.error());
        auto& sm = **sm_r;
        // Snapshot formula cell coordinates before mutating sm.cells (spills may append cells).
        struct TargetCell { uint32_t r0, c0; };
        Vec<TargetCell> targets(env.memory, Budget::staging);
        for (std::size_t ci = 0; ci < sm.cells.size(); ++ci) {
            if (!sm.cells[ci].has_formula || sm.cells[ci].formula.empty()) continue;
            if (!cell_in_filter(sm.cells[ci].row0, sm.cells[ci].col0)) continue;
            if (auto r = targets.push(TargetCell{sm.cells[ci].row0, sm.cells[ci].col0}); !r) {
                return std::unexpected(r.error());
            }
        }

        for (std::size_t ti = 0; ti < targets.size(); ++ti) {
            if (cancel.requested()) return cancelled;
            ParsedCell* anchor = sm.find_cell(targets[ti].r0, targets[ti].c0);
            if (!anchor || !anchor->has_formula) continue;
            // Reuse prior evaluation result if already computed via a dependent chain.
            if (anchor->cm == 0 && anchor->formula_type != "array") {
                if (const auto* ce = ctx.find_cache(si, anchor->row0, anchor->col0)) {
                    if (ce->unknown_fn && anchor->has_value) continue;
                    if (auto r = apply_formula_value(env, sm.strings, *anchor, ce->value, true); !r) {
                        return std::unexpected(r.error());
                    }
                    anchor->modified = true;
                    anchor->remove = false;
                    sm.dirty = true;
                    ++updated;
                    continue;
                }
            }
            if (++ctx.formulas_evaluated > max_formulas) {
                return std::unexpected(InternalError::SecurityLimit);
            }
            if (auto r = ctx.push_visiting({si, anchor->row0, anchor->col0}); !r) return std::unexpected(r.error());
            FormulaArrayValue arr(env);
            auto ev = eng.evaluate(env, eval_strings, ctx, sm.name, anchor->formula, limits, arr);
            ctx.pop_visiting();
            if (!ev) return std::unexpected(ev.error());

            // Preserve prior cached values losslessly when a formula invokes an unknown function.
            if (arr.unknown_function && anchor->has_value) {
                const FormulaValue preserved = parsed_cell_to_formula_value(*anchor);
                if (auto r = ctx.push_cache({si, anchor->row0, anchor->col0, preserved, true}); !r) {
                    return std::unexpected(r.error());
                }
                continue;
            }

            // Clear prior non-formula spill cells owned by this dynamic-array anchor
            // before obstruction checking or rewriting (array or scalar result).
            if (anchor->cm > 0 && anchor->formula_type == "array" && !anchor->formula_ref.empty()) {
                uint32_t pr0 = 0, pc0 = 0, pr1 = 0, pc1 = 0;
                if (parse_a1_range_simple(anchor->formula_ref, pr0, pc0, pr1, pc1) &&
                    pr0 == anchor->row0 && pc0 == anchor->col0 && (pr1 > pr0 || pc1 > pc0)) {
                    auto clear_spill_cell = [&](ParsedCell* old) noexcept {
                        if (old && !old->has_formula) {
                            old->clear_spill_value();
                            sm.dirty = true;
                        }
                    };
                    const uint64_t area = (uint64_t(pr1 - pr0) + 1u) * (uint64_t(pc1 - pc0) + 1u);
                    if (area <= sm.cells.size()) {
                        uint64_t visited = 0;
                        for (uint32_t pr = pr0; pr <= pr1; ++pr) {
                            for (uint32_t pc = pc0; pc <= pc1; ++pc) {
                                if (pr == anchor->row0 && pc == anchor->col0) continue;
                                if ((visited++ & 0xFFu) == 0 && cancel.requested()) return cancelled;
                                if (!limits.step()) return std::unexpected(InternalError::SecurityLimit);
                                clear_spill_cell(sm.find_cell(pr, pc));
                            }
                        }
                    } else {
                        for (std::size_t ci = 0; ci < sm.cells.size(); ++ci) {
                            if ((ci & 0xFFu) == 0) {
                                if (cancel.requested()) return cancelled;
                                if (!limits.step()) return std::unexpected(InternalError::SecurityLimit);
                            }
                            ParsedCell& c = sm.cells[ci];
                            if (c.row0 >= pr0 && c.row0 <= pr1 && c.col0 >= pc0 && c.col0 <= pc1 &&
                                !(c.row0 == anchor->row0 && c.col0 == anchor->col0)) {
                                if (!limits.step()) return std::unexpected(InternalError::SecurityLimit);
                                clear_spill_cell(&c);
                            }
                        }
                    }
                }
            }

            if (arr.rows > 1 || arr.cols > 1) {
                // Check sheet bounds first to prevent out-of-bounds cells or uint32 overflow,
                // then check for non-empty spill blockers.
                bool blocked = (arr.rows > max_rows - anchor->row0) || (arr.cols > max_cols - anchor->col0);
                uint64_t checked = 0;
                for (uint32_t dr = 0; dr < arr.rows && !blocked; ++dr) {
                    for (uint32_t dc = 0; dc < arr.cols && !blocked; ++dc) {
                        if (dr == 0 && dc == 0) continue;
                        if ((checked++ & 0xFFu) == 0 && cancel.requested()) return cancelled;
                        const ParsedCell* occ = sm.find_cell(anchor->row0 + dr, anchor->col0 + dc);
                        if (occ && (occ->has_formula || (occ->has_value && !occ->value.empty()))) {
                            blocked = true;
                        }
                    }
                }
                if (blocked) {
                    if (auto r = apply_formula_value(env, sm.strings, *anchor, FormulaValue::make_error("#SPILL!"), true); !r) {
                        return std::unexpected(r.error());
                    }
                    anchor->cm = 1;
                    anchor->formula_type = "array";
                    anchor->modified = true;
                    anchor->remove = false;
                    Writer ref_w(env);
                    write_cell_ref(ref_w, anchor->row0, anchor->col0);
                    auto ref_c = keep(sm.strings, ref_w.text());
                    if (!ref_c) return std::unexpected(ref_c.error());
                    anchor->formula_ref = *ref_c;
                    need_metadata = true;
                    sm.dirty = true;
                    ++updated;
                } else {
                    const uint32_t ar0 = anchor->row0, ac0 = anchor->col0;
                    anchor->cm = 1;
                    anchor->formula_type = "array";
                    anchor->modified = true;
                    anchor->remove = false;
                    Writer ref_w(env);
                    write_range_ref(ref_w, ar0, ac0, ar0 + arr.rows - 1, ac0 + arr.cols - 1);
                    if (!ref_w.good()) return budget;
                    auto ref_c = keep(sm.strings, ref_w.text());
                    if (!ref_c) return std::unexpected(ref_c.error());
                    anchor->formula_ref = *ref_c;
                    for (uint32_t dr = 0; dr < arr.rows; ++dr) {
                        for (uint32_t dc = 0; dc < arr.cols; ++dc) {
                            auto dst = sm.upsert_cell(ar0 + dr, ac0 + dc);
                            if (!dst) return std::unexpected(dst.error());
                            (*dst)->modified = true;
                            (*dst)->remove = false;
                            if (auto r = apply_formula_value(env, sm.strings, **dst,
                                                             arr.cells[size_t(dr) * arr.cols + dc],
                                                             dr == 0 && dc == 0); !r) {
                                return std::unexpected(r.error());
                            }
                            ++updated;
                        }
                    }
                    need_metadata = true;
                    sm.dirty = true;
                }
            } else {
                const FormulaValue val = arr.cells.size() > 0 ? arr.cells[0] : FormulaValue::make_blank();
                if (auto r = apply_formula_value(env, sm.strings, *anchor, val, true); !r) {
                    return std::unexpected(r.error());
                }
                if (anchor->cm > 0 && anchor->formula_type == "array") {
                    anchor->cm = 0;
                    anchor->formula_type = {};
                    anchor->formula_ref = {};
                }
                anchor->modified = true;
                anchor->remove = false;
                if (auto r = ctx.push_cache({si, anchor->row0, anchor->col0, val}); !r) return std::unexpected(r.error());
                sm.dirty = true;
                ++updated;
            }
        }
    }

    if (need_metadata) {
        if (writer && !parts_->find(kMetaUri)) {
            if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
        }
        if (auto r = ensure_dynamic_array_metadata(*this, parts_, cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    for (std::size_t si = 0; si < wb_idx.sheets.size(); ++si) {
        SheetModel* sm = sheets.get_if_loaded(si);
        if (!sm || !sm->dirty) continue;
        String out_xml(env.memory, Budget::staging);
        if (auto r = sm->serialize_xml(env, out_xml); !r) return std::unexpected(r.error());
        if (auto r = write_xml(writer, sm->uri, Text(out_xml.data(), out_xml.size()), cancel); !r) {
            return std::unexpected(r.error());
        }
    }
    return updated;
}

auto Document::manage_defined_names(HybridTxEngine* writer, const SheetDefinedNameOptions& opts) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::formula;
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;
    if (!valid_defined_name(opts.name)) return invalid;

    WorkbookIndex wb_idx(env);
    if (auto r = wb_idx.load(*this, cancel); !r) return std::unexpected(r.error());

    int32_t scope_id = -1;
    if (opts.has_sheet_scope && !opts.sheet_scope.empty()) {
        const std::size_t sidx = wb_idx.find_sheet_idx(opts.sheet_scope);
        if (sidx == Text::npos) return stale;
        scope_id = static_cast<int32_t>(sidx);
    }

    if (opts.action == kActionResolve) {
        for (std::size_t i = 0; i < wb_idx.defined_names.size(); ++i) {
            const auto& dn = wb_idx.defined_names[i];
            if (eq_ascii(dn.name, opts.name) && (dn.local_sheet_id == scope_id || dn.local_sheet_id < 0)) {
                return 1u;
            }
        }
        return stale;
    }

    if (opts.action != kActionDefine) return invalid;
    if (!opts.has_formula || strip_leading_eq(opts.formula).empty()) return invalid;
    const Text clean_formula = strip_leading_eq(opts.formula);

    auto wb_blob = part("xl/workbook.xml", cancel);
    if (!wb_blob) return std::unexpected(wb_blob.error());
    const Text wb_xml = wb_blob->text();

    // Update or append in wb_idx.defined_names.
    bool replaced = false;
    for (std::size_t i = 0; i < wb_idx.defined_names.size(); ++i) {
        auto& dn = wb_idx.defined_names[i];
        if (eq_ascii(dn.name, opts.name) && dn.local_sheet_id == scope_id) {
            dn.formula = clean_formula;
            if (opts.has_hidden) dn.hidden = opts.hidden;
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        DefinedNameEntry entry{};
        entry.name = opts.name;
        entry.formula = clean_formula;
        entry.local_sheet_id = scope_id;
        entry.hidden = opts.has_hidden && opts.hidden;
        if (auto r = wb_idx.defined_names.push(entry); !r) return std::unexpected(r.error());
    }

    // Locate <definedNames>...</definedNames> or </sheets> insertion point.
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, wb_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Text prefix;
    std::size_t dn_start = Text::npos, dn_end = Text::npos, sheets_end = Text::npos;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
            if (e->depth == 1 && e->local() == "workbook") prefix = xml_tag_prefix(e->bytes);
            else if (e->depth == 2 && e->local() == "definedNames") {
                dn_start = static_cast<std::size_t>(e->bytes.data() - wb_xml.data());
                if (e->bytes.size() >= 2 && e->bytes[e->bytes.size() - 2] == '/') dn_end = dn_start + e->bytes.size();
            }
        } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
            if (e->depth == 2 && e->local() == "definedNames") {
                dn_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
            } else if (e->depth == 2 && e->local() == "sheets") {
                sheets_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - wb_xml.data());
            }
        }
    }

    Writer block(env);
    block << "<" << prefix << "definedNames>";
    for (std::size_t i = 0; i < wb_idx.defined_names.size(); ++i) {
        const auto& dn = wb_idx.defined_names[i];
        block << "<" << prefix << "definedName name=\"";
        write_xml_escaped(block, dn.name);
        block << "\"";
        if (dn.local_sheet_id >= 0) block << " localSheetId=\"" << dn.local_sheet_id << "\"";
        if (dn.hidden) block << " hidden=\"1\"";
        block << ">";
        write_xml_escaped(block, dn.formula);
        block << "</" << prefix << "definedName>";
    }
    block << "</" << prefix << "definedNames>";
    if (!block.good()) return budget;

    Writer out(env);
    if (dn_start != Text::npos && dn_end != Text::npos) {
        out << wb_xml.substr(0, dn_start) << block.text() << wb_xml.substr(dn_end);
    } else if (sheets_end != Text::npos) {
        out << wb_xml.substr(0, sheets_end) << block.text() << wb_xml.substr(sheets_end);
    } else {
        return malformed;
    }
    if (!out.good()) return budget;
    if (auto r = write_raw_xml(writer, "xl/workbook.xml", out.text(), cancel); !r) return std::unexpected(r.error());
    return 1u;
}

auto Document::inspect_sheet_formula(Text locator, Text cell_ref, bool has_formula, Text formula_arg,
                                     uint8_t action, SheetFormulaInspectResult& out) const noexcept -> Expected<void> {
    using namespace sheet;
    using namespace sheet::formula;
    if (cancel.requested()) return cancelled;
    if (!packaged() || !parts_) return stale;

    uint32_t cr0 = 0, cc0 = 0;
    if (!parse_a1_cell_simple(cell_ref, cr0, cc0)) return invalid;

    WorkbookIndex wb_idx(env);
    if (auto r = wb_idx.load(*this, cancel); !r) return r;
    const std::size_t sidx = wb_idx.find_sheet_idx(locator);
    if (sidx == Text::npos) return stale;

    SheetModel sheet(env);
    if (auto r = sheet.load(*this, wb_idx.sheets[sidx].name, wb_idx.sheets[sidx].uri, cancel); !r) return r;

    auto sn = keep(out.strings, sheet.name);
    auto cn = keep(out.strings, cell_ref);
    if (!sn || !cn) return budget;
    out.sheet_name = *sn;
    out.cell = *cn;
    out.has_metadata_part = parts_->find(kMetaUri).has_value();

    const ParsedCell* target = sheet.find_cell(cr0, cc0);
    Text eff_formula = has_formula ? formula_arg : (target && target->has_formula ? target->formula : Text{});
    auto fc = keep(out.strings, eff_formula);
    if (!fc) return std::unexpected(fc.error());
    out.formula = *fc;

    auto& eng = baseline_formula_engine();

    if (action == kInspectA1ToR1C1) {
        out.action_name = "a1_to_r1c1";
        String conv(env.memory, Budget::staging);
        if (auto r = eng.a1_to_r1c1(env, eff_formula, cr0, cc0, conv); !r) return r;
        auto cc = keep(out.strings, Text(conv.data(), conv.size()));
        if (!cc) return std::unexpected(cc.error());
        out.converted = *cc;
        return {};
    }
    if (action == kInspectR1C1ToA1) {
        out.action_name = "r1c1_to_a1";
        String conv(env.memory, Budget::staging);
        if (auto r = eng.r1c1_to_a1(env, eff_formula, cr0, cc0, conv); !r) return r;
        auto cc = keep(out.strings, Text(conv.data(), conv.size()));
        if (!cc) return std::unexpected(cc.error());
        out.converted = *cc;
        return {};
    }
    if (action == kInspectSpillInfo) {
        out.action_name = "spill_info";
        for (std::size_t i = 0; i < sheet.cells.size(); ++i) {
            const auto& c = sheet.cells[i];
            if (!c.has_formula || c.formula_type != "array" || c.formula_ref.empty()) continue;
            uint32_t r0 = 0, c0 = 0, r1 = 0, c1 = 0;
            if (!parse_a1_range_simple(c.formula_ref, r0, c0, r1, c1)) continue;
            if (cr0 >= r0 && cr0 <= r1 && cc0 >= c0 && cc0 <= c1) {
                out.is_dynamic_array = (c.cm > 0);
                Writer aw(env);
                write_cell_ref(aw, c.row0, c.col0);
                auto ac = keep(out.strings, aw.text());
                auto rc = keep(out.strings, c.formula_ref);
                if (!ac || !rc) return budget;
                out.anchor = *ac;
                out.spill_range = *rc;
                out.blocked = (c.type == "e" && c.value == "#SPILL!");
                break;
            }
        }
        return {};
    }
    if (action == kInspectPrecedents) {
        out.action_name = "precedents";
        Vec<FormulaRef> prefs(env.memory, Budget::staging);
        Vec<Text> names(env.memory, Budget::staging);
        if (auto r = eng.extract_precedents(env, out.strings, eff_formula, sheet.name, prefs, names); !r) return r;
        // Expand defined names into their cell/range precedents too.
        for (std::size_t ni = 0; ni < names.size(); ++ni) {
            for (std::size_t di = 0; di < wb_idx.defined_names.size(); ++di) {
                if (eq_ascii(wb_idx.defined_names[di].name, names[ni])) {
                    Vec<Text> nested(env.memory, Budget::staging);
                    if (auto r = eng.extract_precedents(env, out.strings, wb_idx.defined_names[di].formula,
                                                        sheet.name, prefs, nested); !r) return r;
                    break;
                }
            }
        }
        for (std::size_t i = 0; i < prefs.size(); ++i) {
            Writer rw(env);
            if (!prefs[i].sheet.empty() && !eq_ascii(prefs[i].sheet, sheet.name)) {
                rw << prefs[i].sheet << "!";
            }
            write_range_ref(rw, prefs[i].row0, prefs[i].col0, prefs[i].row1, prefs[i].col1);
            if (!rw.good()) return budget;
            auto s = keep(out.strings, rw.text());
            if (!s) return std::unexpected(s.error());
            if (auto r = out.refs.push(*s); !r) return r;
        }
        return {};
    }
    if (action == kInspectDependents) {
        out.action_name = "dependents";
        for (std::size_t si = 0; si < wb_idx.sheets.size(); ++si) {
            SheetModel other(env);
            if (auto r = other.load(*this, wb_idx.sheets[si].name, wb_idx.sheets[si].uri, cancel); !r) return r;
            for (std::size_t ci = 0; ci < other.cells.size(); ++ci) {
                const auto& c = other.cells[ci];
                if (!c.has_formula || c.formula.empty()) continue;
                Vec<FormulaRef> prefs(env.memory, Budget::staging);
                Vec<Text> names(env.memory, Budget::staging);
                if (auto r = eng.extract_precedents(env, out.strings, c.formula, other.name, prefs, names); !r) return r;
                for (std::size_t ni = 0; ni < names.size(); ++ni) {
                    for (std::size_t di = 0; di < wb_idx.defined_names.size(); ++di) {
                        if (eq_ascii(wb_idx.defined_names[di].name, names[ni])) {
                            Vec<Text> nested(env.memory, Budget::staging);
                            if (auto r = eng.extract_precedents(env, out.strings, wb_idx.defined_names[di].formula,
                                                                other.name, prefs, nested); !r) return r;
                            break;
                        }
                    }
                }
                bool depends = false;
                for (std::size_t pi = 0; pi < prefs.size(); ++pi) {
                    if (eq_ascii(prefs[pi].sheet, sheet.name) &&
                        cr0 >= prefs[pi].row0 && cr0 <= prefs[pi].row1 &&
                        cc0 >= prefs[pi].col0 && cc0 <= prefs[pi].col1) {
                        depends = true;
                        break;
                    }
                }
                if (depends) {
                    Writer dw(env);
                    if (!eq_ascii(other.name, sheet.name)) dw << other.name << "!";
                    write_cell_ref(dw, c.row0, c.col0);
                    if (!dw.good()) return budget;
                    auto s = keep(out.strings, dw.text());
                    if (!s) return std::unexpected(s.error());
                    if (auto r = out.refs.push(*s); !r) return r;
                }
            }
        }
        return {};
    }
    return invalid;
}

} // namespace ox
