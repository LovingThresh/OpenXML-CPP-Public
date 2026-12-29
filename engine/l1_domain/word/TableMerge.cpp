/**
 * @file TableMerge.cpp
 * @brief Merge and split Word table cells while preserving grid spans.
 */

#include "TableGrid.hpp"

namespace ox {

auto Document::merge_word_table_cells(HybridTxEngine* writer, const WordTableMergeOptions& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.start_row0 > opt.end_row0 || opt.start_col0 > opt.end_col0 ||
        (opt.start_row0 == opt.end_row0 && opt.start_col0 == opt.end_col0)) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());
    auto idx = resolve_table_index(layout, opt.table_id);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t row_count = static_cast<uint32_t>(pt.rows.size());
    const uint32_t col_count = logical_col_count(pt);
    if (opt.end_row0 >= row_count || opt.end_col0 >= col_count) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    // Refuse tables with skipped columns (gridBefore/gridAfter) or legacy hMerge.
    for (uint32_t r = 0; r < row_count; ++r) {
        if (pt.rows[r].grid_before > 0 || pt.rows[r].grid_after > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            if (pt.rows[r].cells[c].has_h_merge) return std::unexpected(InternalError::Conflict);
        }
    }

    // Detect exact existing merge groups intersecting the target rectangle so
    // unrelated merges elsewhere in the same column are preserved intact.
    Vec<uint8_t> unmerge_cell(env.memory, Budget::staging);
    for (uint32_t i = 0; i < row_count * col_count; ++i) {
        if (!unmerge_cell.push(0)) return std::unexpected(InternalError::BudgetExceeded);
    }
    auto find_vmerge_at = [&](uint32_t row_idx, uint32_t target_col) noexcept -> uint8_t {
        uint32_t p = 0;
        for (std::size_t c = 0; c < pt.rows[row_idx].cells.size(); ++c) {
            const auto& cell = pt.rows[row_idx].cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            if (p == target_col) return cell.v_merge;
            p += gs;
        }
        return kVMergeNone;
    };
    bool has_existing_merge_overlap = false;
    for (uint32_t r = 0; r < row_count; ++r) {
        uint32_t pos = 0;
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            const auto& cell = pt.rows[r].cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            const uint32_t c0 = pos;
            const uint32_t c1 = pos + gs - 1;
            if (gs > 1 || cell.v_merge == kVMergeRestart) {
                uint32_t r0 = r;
                uint32_t r1 = r;
                if (cell.v_merge == kVMergeRestart) {
                    for (uint32_t nr = r + 1; nr < row_count; ++nr) {
                        if (find_vmerge_at(nr, pos) == kVMergeContinue) r1 = nr;
                        else break;
                    }
                }
                const bool intersects = (r0 <= opt.end_row0 && r1 >= opt.start_row0 &&
                                         c0 <= opt.end_col0 && c1 >= opt.start_col0);
                if (intersects) {
                    has_existing_merge_overlap = true;
                    for (uint32_t mr = r0; mr <= r1; ++mr) {
                        for (uint32_t mc = c0; mc <= c1 && mc < col_count; ++mc) {
                            unmerge_cell[mr * col_count + mc] = 1;
                        }
                    }
                }
            } else if (cell.v_merge == kVMergeContinue) {
                const bool intersects = (r >= opt.start_row0 && r <= opt.end_row0 &&
                                         c0 <= opt.end_col0 && c1 >= opt.start_col0);
                if (intersects) {
                    has_existing_merge_overlap = true;
                    unmerge_cell[r * col_count + pos] = 1;
                }
            }
            pos += gs;
        }
    }

    if (has_existing_merge_overlap && !opt.allow_overwrite_existing_merge) {
        return std::unexpected(InternalError::Conflict);
    }

    // Materialize a clean rectangular grid (row_count x col_count) so overlapping merges can be
    // cleanly unmerged when allow_overwrite_existing_merge == true, and target rectangle merged cleanly.
    Vec<ParsedCell> grid(env.memory, Budget::staging);
    Vec<uint8_t> occupied_by_left(env.memory, Budget::staging);
    for (uint32_t i = 0; i < row_count * col_count; ++i) {
        ParsedCell blank{};
        blank.grid_span = 1u;
        blank.dirty_body = true;
        if (!grid.push(blank)) return std::unexpected(InternalError::BudgetExceeded);
        if (!occupied_by_left.push(0)) return std::unexpected(InternalError::BudgetExceeded);
    }

    // Populate grid from existing rows; split ONLY merge groups marked in unmerge_cell.
    for (uint32_t r = 0; r < row_count; ++r) {
        uint32_t pos = 0;
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            const auto& cell = pt.rows[r].cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            if (pos >= col_count) break;
            const bool unmerge_this = has_existing_merge_overlap && (unmerge_cell[r * col_count + pos] != 0);
            if (unmerge_this) {
                ParsedCell first = cell;
                first.grid_span = 1u;
                first.v_merge = kVMergeNone;
                first.dirty_tcpr = true;
                grid[r * col_count + pos] = first;
                for (uint32_t k = 1; k < gs && pos + k < col_count; ++k) {
                    ParsedCell split_c{};
                    split_c.grid_span = 1u;
                    split_c.dirty_body = true;
                    split_c.dirty_tcpr = true;
                    grid[r * col_count + pos + k] = split_c;
                }
            } else {
                grid[r * col_count + pos] = cell;
                for (uint32_t k = 1; k < gs && pos + k < col_count; ++k) {
                    occupied_by_left[r * col_count + pos + k] = 1;
                }
            }
            pos += gs;
        }
    }

    // Collect content for the anchor cell, preserving nested tables verbatim.
    bool rect_has_nested = false;
    for (uint32_t r = opt.start_row0; r <= opt.end_row0; ++r) {
        for (uint32_t c = opt.start_col0; c <= opt.end_col0; ++c) {
            if (grid[r * col_count + c].has_nested_table) {
                rect_has_nested = true;
            }
        }
    }
    const bool anchor_has_nested = grid[opt.start_row0 * col_count + opt.start_col0].has_nested_table;
    const bool preserve_anchor_xml = (!opt.discard_content && rect_has_nested) ||
                                     (opt.discard_content && anchor_has_nested);
    Text copied_merged_xml{};
    Text copied_merged{};
    if (!opt.discard_content && rect_has_nested) {
        const WordTag wt = make_word_tag(pt.word_prefix);
        Writer composite(env);
        for (uint32_t r = opt.start_row0; r <= opt.end_row0; ++r) {
            for (uint32_t c = opt.start_col0; c <= opt.end_col0; ++c) {
                const auto& gc = grid[r * col_count + c];
                if (!gc.dirty_body && !gc.body_xml.empty()) {
                    for (auto& e : layout.ids.range(gc.cell_begin, gc.cell_end)) e.retained = true;
                    composite << gc.body_xml;
                } else if (!gc.plain_text.empty()) {
                    if (auto rc = write_paragraph(composite, gc.plain_text, layout.ids, arena, wt, &gc); !rc)
                        return std::unexpected(rc.error());
                }
            }
        }
        if (!composite.good()) return std::unexpected(InternalError::BudgetExceeded);
        auto cxml = copy_text(arena, composite.text());
        if (!cxml) return std::unexpected(cxml.error());
        copied_merged_xml = *cxml;
    } else if (!preserve_anchor_xml) {
        String merged_text(env.memory, Budget::staging);
        if (!opt.discard_content) {
            for (uint32_t r = opt.start_row0; r <= opt.end_row0; ++r) {
                for (uint32_t c = opt.start_col0; c <= opt.end_col0; ++c) {
                    const Text t = grid[r * col_count + c].plain_text;
                    if (t.empty()) continue;
                    if (merged_text.size() > 0) {
                        if (!merged_text.append("\n", 1)) return std::unexpected(InternalError::BudgetExceeded);
                    }
                    if (!merged_text.append(t.data(), t.size())) return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        } else {
            const Text anchor_t = grid[opt.start_row0 * col_count + opt.start_col0].plain_text;
            if (!anchor_t.empty()) {
                if (!merged_text.append(anchor_t.data(), anchor_t.size())) return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        auto cm = copy_text(arena, merged_text.size() ? Text{merged_text.data(), merged_text.size()} : Text{});
        if (!cm) return std::unexpected(cm.error());
        copied_merged = *cm;
    }

    const uint32_t col_span = opt.end_col0 - opt.start_col0 + 1u;
    const uint32_t row_span = opt.end_row0 - opt.start_row0 + 1u;
    for (uint32_t r = opt.start_row0; r <= opt.end_row0; ++r) {
        auto& anchor = grid[r * col_count + opt.start_col0];
        anchor.grid_span = col_span;
        anchor.dirty_tcpr = true;
        if (row_span > 1) {
            anchor.v_merge = (r == opt.start_row0) ? kVMergeRestart : kVMergeContinue;
        } else {
            anchor.v_merge = kVMergeNone;
        }
        if (r == opt.start_row0) {
            if (!opt.discard_content && rect_has_nested) {
                anchor.body_xml = copied_merged_xml;
                anchor.dirty_body = false;
                anchor.has_nested_table = true;
            } else if (opt.discard_content && anchor_has_nested) {
                anchor.dirty_body = false;
            } else {
                anchor.plain_text = copied_merged;
                anchor.dirty_body = true;
            }
        } else {
            // The composite already contains this cell's paragraphs.
            if (!opt.discard_content && rect_has_nested) anchor.first_paragraph = 0;
            anchor.plain_text = Text{};
            anchor.dirty_body = true;
        }
        occupied_by_left[r * col_count + opt.start_col0] = 0;
        for (uint32_t c = opt.start_col0 + 1; c <= opt.end_col0; ++c) {
            occupied_by_left[r * col_count + c] = 1;
        }
    }

    // Rebuild row cell vectors from grid.
    for (uint32_t r = 0; r < row_count; ++r) {
        Vec<ParsedCell> next_cells(env.memory, Budget::staging);
        for (uint32_t c = 0; c < col_count; ++c) {
            if (occupied_by_left[r * col_count + c]) continue;
            if (!next_cells.push(grid[r * col_count + c])) return std::unexpected(InternalError::BudgetExceeded);
        }
        pt.rows[r].cells = std::move(next_cells);
    }

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return row_span * col_span;
}

auto Document::split_word_table_cell(HybridTxEngine* writer, const WordTableSplitOptions& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if ((opt.has_target_rows && (opt.target_rows == 0 || opt.target_rows > 64u)) ||
        (opt.has_target_cols && (opt.target_cols == 0 || opt.target_cols > kMaxWordGridCols))) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());
    auto idx = resolve_table_index(layout, opt.table_id);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t row_count = static_cast<uint32_t>(pt.rows.size());
    const uint32_t col_count = logical_col_count(pt);
    if (row_count == 0 || col_count == 0 || opt.row0 >= row_count || opt.col0 >= col_count) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    for (uint32_t r = 0; r < row_count; ++r) {
        if (pt.rows[r].grid_before > 0 || pt.rows[r].grid_after > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            if (pt.rows[r].cells[c].has_h_merge) return std::unexpected(InternalError::Conflict);
        }
    }

    // Pad tblGrid if shorter than the logical column count so column widths stay aligned.
    if (pt.grid_cols_dxa.size() < col_count) {
        pt.has_tbl_grid = true;
        while (pt.grid_cols_dxa.size() < col_count) {
            if (!pt.grid_cols_dxa.push(kDefaultColWidthDxa)) return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    auto find_cell_covering = [&](uint32_t r, uint32_t col, uint32_t& out_c0, uint32_t& out_gs,
                                  std::size_t& out_ci) noexcept -> bool {
        uint32_t pos = 0;
        for (std::size_t ci = 0; ci < pt.rows[r].cells.size(); ++ci) {
            const uint32_t gs = pt.rows[r].cells[ci].grid_span ? pt.rows[r].cells[ci].grid_span : 1u;
            if (col >= pos && col < pos + gs) {
                out_c0 = pos;
                out_gs = gs;
                out_ci = ci;
                return true;
            }
            pos += gs;
        }
        return false;
    };

    uint32_t c0 = 0;
    uint32_t orig_col_span = 1;
    std::size_t target_ci = 0;
    if (!find_cell_covering(opt.row0, opt.col0, c0, orig_col_span, target_ci)) {
        return std::unexpected(InternalError::Conflict);
    }
    const uint32_t c1 = c0 + orig_col_span - 1u;

    uint32_t r0 = opt.row0;
    if (pt.rows[r0].cells[target_ci].v_merge == kVMergeContinue) {
        bool found_restart = false;
        while (r0 > 0) {
            --r0;
            uint32_t uc0 = 0, ugs = 0;
            std::size_t uci = 0;
            if (!find_cell_covering(r0, c0, uc0, ugs, uci) || uc0 != c0 || ugs != orig_col_span) {
                return std::unexpected(InternalError::Conflict);
            }
            const uint8_t vm = pt.rows[r0].cells[uci].v_merge;
            if (vm == kVMergeRestart) {
                found_restart = true;
                break;
            }
            if (vm != kVMergeContinue) {
                return std::unexpected(InternalError::Conflict);
            }
        }
        if (!found_restart) return std::unexpected(InternalError::Conflict);
    }

    uint32_t r1 = r0;
    {
        uint32_t ac0 = 0, ags = 0;
        std::size_t aci = 0;
        if (!find_cell_covering(r0, c0, ac0, ags, aci) || ac0 != c0 || ags != orig_col_span) {
            return std::unexpected(InternalError::Conflict);
        }
        if (pt.rows[r0].cells[aci].v_merge == kVMergeRestart) {
            for (uint32_t nr = r0 + 1u; nr < row_count; ++nr) {
                uint32_t nc0 = 0, ngs = 0;
                std::size_t nci = 0;
                if (!find_cell_covering(nr, c0, nc0, ngs, nci)) break;
                const uint8_t vm = pt.rows[nr].cells[nci].v_merge;
                if (vm != kVMergeContinue) break;
                if (nc0 != c0 || ngs != orig_col_span) {
                    return std::unexpected(InternalError::Conflict);
                }
                r1 = nr;
            }
        }
    }

    uint32_t anchor_c0 = 0, anchor_gs = 0;
    std::size_t anchor_ci = 0;
    if (!find_cell_covering(r0, c0, anchor_c0, anchor_gs, anchor_ci)) {
        return std::unexpected(InternalError::Conflict);
    }
    const ParsedCell anchor = pt.rows[r0].cells[anchor_ci];
    const uint32_t orig_row_span = r1 - r0 + 1u;

    const uint32_t eff_rows = opt.has_target_rows ? opt.target_rows : orig_row_span;
    const uint32_t eff_cols = opt.has_target_cols ? opt.target_cols : orig_col_span;
    if (eff_rows == 0 || eff_cols == 0 || (eff_rows == 1u && eff_cols == 1u)) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    const uint64_t lcm_h = std::lcm(static_cast<uint64_t>(orig_col_span), static_cast<uint64_t>(eff_cols));
    const uint64_t sub_h = lcm_h / static_cast<uint64_t>(orig_col_span);
    const uint64_t cspan_per_new = lcm_h / static_cast<uint64_t>(eff_cols);
    const uint64_t new_total_cols64 = static_cast<uint64_t>(col_count) +
                                      static_cast<uint64_t>(orig_col_span) * (sub_h - 1u);
    if (new_total_cols64 > kMaxWordGridCols) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    const uint32_t Sh = static_cast<uint32_t>(sub_h);
    const uint32_t cspan = static_cast<uint32_t>(cspan_per_new);

    const uint64_t lcm_v = std::lcm(static_cast<uint64_t>(orig_row_span), static_cast<uint64_t>(eff_rows));
    const uint64_t sub_v = lcm_v / static_cast<uint64_t>(orig_row_span);
    const uint64_t rspan_per_new = lcm_v / static_cast<uint64_t>(eff_rows);
    const uint64_t new_total_rows64 = static_cast<uint64_t>(row_count) +
                                      static_cast<uint64_t>(orig_row_span) * (sub_v - 1u);
    if (new_total_rows64 > 65535u) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    const uint32_t Lv = static_cast<uint32_t>(lcm_v);
    const uint32_t Sv = static_cast<uint32_t>(sub_v);
    const uint32_t rspan = static_cast<uint32_t>(rspan_per_new);

    // Rebuild tblGrid, splitting only columns in [c0..c1] by Sh and preserving width sums.
    Vec<uint32_t> next_grid(env.memory, Budget::staging);
    for (uint32_t c = 0; c < col_count; ++c) {
        const uint32_t w = pt.grid_cols_dxa[c] ? pt.grid_cols_dxa[c] : kDefaultColWidthDxa;
        if (c >= c0 && c <= c1 && Sh > 1u) {
            if (w >= Sh) {
                const uint32_t base = w / Sh;
                const uint32_t rem = w % Sh;
                for (uint32_t k = 0; k < Sh; ++k) {
                    if (!next_grid.push(base + (k < rem ? 1u : 0u))) {
                        return std::unexpected(InternalError::BudgetExceeded);
                    }
                }
            } else {
                for (uint32_t k = 0; k < Sh; ++k) {
                    if (!next_grid.push(1u)) return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        } else {
            if (!next_grid.push(w)) return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    auto sum_new_grid_width = [&](uint32_t start_col, uint32_t count) noexcept -> uint32_t {
        uint32_t total = 0;
        for (uint32_t k = 0; k < count && start_col + k < next_grid.size(); ++k) {
            total += next_grid[start_col + k];
        }
        return total;
    };

    const uint32_t new_c0 = c0;
    auto scaled_span = [&](uint32_t old_start, uint32_t old_count) noexcept -> uint32_t {
        uint32_t sum = 0;
        for (uint32_t k = old_start; k < old_start + old_count; ++k) {
            sum += (k >= c0 && k <= c1) ? Sh : 1u;
        }
        return sum;
    };
    auto mapped_col_start = [&](uint32_t old_col) noexcept -> uint32_t {
        if (old_col <= c0) return old_col;
        if (old_col <= c1) return c0 + (old_col - c0) * Sh;
        return old_col + orig_col_span * (Sh - 1u);
    };

    // Prepare logical cell texts for eff_rows * eff_cols cells.
    const uint32_t target_count = eff_rows * eff_cols;
    Vec<Text> cell_texts(env.memory, Budget::staging);
    for (uint32_t i = 0; i < target_count; ++i) {
        if (!cell_texts.push(Text{})) return std::unexpected(InternalError::BudgetExceeded);
    }
    const bool distribute = opt.distribute_content && !anchor.has_nested_table;
    if (distribute && !anchor.plain_text.empty()) {
        Vec<Text> lines(env.memory, Budget::staging);
        std::size_t pos = 0;
        while (pos <= anchor.plain_text.size()) {
            const auto nl = anchor.plain_text.find('\n', pos);
            const Text ln = (nl == Text::npos) ? anchor.plain_text.substr(pos)
                                               : anchor.plain_text.substr(pos, nl - pos);
            if (!lines.push(ln)) return std::unexpected(InternalError::BudgetExceeded);
            if (nl == Text::npos) break;
            pos = nl + 1u;
        }
        for (std::size_t li = 0; li < lines.size(); ++li) {
            if (li < target_count - 1u) {
                cell_texts[li] = lines[li];
            } else {
                const std::size_t start_off = static_cast<std::size_t>(lines[li].data() - anchor.plain_text.data());
                cell_texts[target_count - 1u] = anchor.plain_text.substr(start_off);
                break;
            }
        }
    }

    auto make_split_cell = [&](uint32_t lr, uint32_t lc, uint32_t er) -> Expected<ParsedCell> {
        ParsedCell out{};
        out.grid_span = cspan;
        out.width_dxa = sum_new_grid_width(new_c0 + lc * cspan, cspan);
        out.has_width = out.width_dxa > 0;
        out.width_type = "dxa";
        out.raw_tcpr_inner = anchor.raw_tcpr_inner;
        out.shading = anchor.shading;
        out.v_align = anchor.v_align;
        out.dirty_tcpr = true;
        const bool is_group_top = (rspan == 1u) || ((er % rspan) == 0u);
        if (rspan > 1u) {
            out.v_merge = is_group_top ? kVMergeRestart : kVMergeContinue;
        } else {
            out.v_merge = kVMergeNone;
        }
        if (is_group_top) {
            if (!distribute && lr == 0u && lc == 0u) {
                out.body_xml = anchor.body_xml;
                out.first_paragraph = anchor.first_paragraph;
                out.cell_begin = anchor.cell_begin;
                out.cell_end = anchor.cell_end;
                out.plain_text = anchor.plain_text;
                out.has_nested_table = anchor.has_nested_table;
                out.dirty_body = anchor.dirty_body || anchor.body_xml.empty();
            } else if (distribute) {
                out.plain_text = cell_texts[lr * eff_cols + lc];
                out.dirty_body = true;
            } else {
                out.plain_text = Text{};
                out.dirty_body = true;
            }
        } else {
            out.plain_text = Text{};
            out.dirty_body = true;
        }
        return out;
    };

    Vec<ParsedRow> next_rows(env.memory, Budget::staging);
    for (uint32_t r = 0; r < row_count; ++r) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& src_row = pt.rows[r];

        if (r < r0 || r > r1) {
            ParsedRow nr(env);
            nr.raw_trpr_full = src_row.raw_trpr_full;
            nr.raw_trpr_inner = src_row.raw_trpr_inner;
            nr.height_dxa = src_row.height_dxa;
            nr.height_rule = src_row.height_rule;
            nr.is_header = src_row.is_header;
            nr.dirty_trpr = src_row.dirty_trpr;
            uint32_t old_pos = 0;
            for (std::size_t ci = 0; ci < src_row.cells.size(); ++ci) {
                ParsedCell cell = src_row.cells[ci];
                const uint32_t old_gs = cell.grid_span ? cell.grid_span : 1u;
                const uint32_t new_gs = scaled_span(old_pos, old_gs);
                if (new_gs != old_gs) {
                    cell.grid_span = new_gs;
                    cell.dirty_tcpr = true;
                    const uint32_t mstart = mapped_col_start(old_pos);
                    if (cell.has_width && cell.width_type != "auto" && cell.width_type != "pct") {
                        cell.width_dxa = sum_new_grid_width(mstart, new_gs);
                        if (cell.width_type.empty()) cell.width_type = "dxa";
                    }
                }
                if (!nr.cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                old_pos += old_gs;
            }
            if (!next_rows.push(std::move(nr))) return std::unexpected(InternalError::BudgetExceeded);
            continue;
        }

        // Row is inside [r0..r1]: emit Sv expanded rows.
        const uint32_t rel_r = r - r0;
        for (uint32_t sub = 0; sub < Sv; ++sub) {
            const uint32_t er = rel_r * Sv + sub;
            ParsedRow nr(env);
            nr.raw_trpr_full = (sub == 0u) ? src_row.raw_trpr_full : Text{};
            nr.raw_trpr_inner = src_row.raw_trpr_inner;
            nr.height_dxa = src_row.height_dxa;
            nr.height_rule = src_row.height_rule;
            nr.is_header = src_row.is_header;
            nr.dirty_trpr = (sub > 0u) ? true : src_row.dirty_trpr;

            uint32_t old_pos = 0;
            bool emitted_split = false;
            for (std::size_t ci = 0; ci < src_row.cells.size(); ++ci) {
                const auto& orig = src_row.cells[ci];
                const uint32_t old_gs = orig.grid_span ? orig.grid_span : 1u;
                if (old_pos >= c0 && old_pos <= c1) {
                    if (!emitted_split) {
                        emitted_split = true;
                        const uint32_t lr = er / rspan;
                        for (uint32_t lc = 0; lc < eff_cols; ++lc) {
                            auto sc = make_split_cell(lr, lc, er);
                            if (!sc) return std::unexpected(sc.error());
                            if (!nr.cells.push(*sc)) return std::unexpected(InternalError::BudgetExceeded);
                        }
                    }
                    old_pos += old_gs;
                    continue;
                }

                // Disjoint column cell outside [c0..c1].
                ParsedCell cell{};
                if (sub == 0u) {
                    cell = orig;
                    if (Sv > 1u && cell.v_merge == kVMergeNone) {
                        cell.v_merge = kVMergeRestart;
                        cell.dirty_tcpr = true;
                    }
                } else {
                    cell.grid_span = old_gs;
                    cell.width_dxa = orig.width_dxa;
                    cell.has_width = orig.has_width;
                    cell.width_type = orig.width_type;
                    cell.raw_tcpr_inner = orig.raw_tcpr_inner;
                    cell.shading = orig.shading;
                    cell.v_align = orig.v_align;
                    cell.v_merge = kVMergeContinue;
                    cell.dirty_tcpr = true;
                    cell.dirty_body = true;
                }
                if (!nr.cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                old_pos += old_gs;
            }
            if (!next_rows.push(std::move(nr))) return std::unexpected(InternalError::BudgetExceeded);
        }
    }

    pt.has_tbl_grid = true;
    pt.grid_cols_dxa = std::move(next_grid);
    pt.rows = std::move(next_rows);

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return target_count;
}

} // namespace ox
