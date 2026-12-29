/**
 * @file Tables.cpp
 * @brief Table creation, inspection, cell updates and row or column operations.
 */

#include "TableGrid.hpp"

namespace ox {

auto Document::add_word_table(HybridTxEngine* writer, const WordTableAddOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());

    uint32_t row_count = 0;
    uint32_t col_count = 0;
    if (opt.has_data) {
        row_count = opt.row_offsets.size() >= 2 ? static_cast<uint32_t>(opt.row_offsets.size() - 1) : 0u;
        for (uint32_t r = 0; r < row_count; ++r) {
            const uint32_t len = opt.row_offsets[r + 1] - opt.row_offsets[r];
            if (len > col_count) col_count = len;
        }
        if (row_count == 0 || col_count == 0) return std::unexpected(InternalError::InvalidArgument);
    } else {
        row_count = opt.has_rows ? opt.rows : 1u;
        col_count = opt.has_columns ? opt.columns : 1u;
        if (row_count == 0 || col_count == 0) return std::unexpected(InternalError::InvalidArgument);
    }
    if (opt.col_widths_emu.size() > col_count) col_count = static_cast<uint32_t>(opt.col_widths_emu.size());
    if (col_count > kMaxWordGridCols) return std::unexpected(InternalError::InvalidArgument);

    // Validate position strictly (only "before" or "after" allowed when provided).
    if (!opt.position.empty() && !eq_ascii(opt.position, "before") && !eq_ascii(opt.position, "after")) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    // Reject contradictory header_row=NO with repeat_header=YES.
    if (opt.has_header_row && !opt.header_row && opt.has_repeat_header && opt.repeat_header) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    const bool emit_header = opt.has_repeat_header ? opt.repeat_header : (opt.has_header_row && opt.header_row);

    // Determine insertion offset in <w:body>
    std::size_t insert_off = layout.body_content_end;
    if (!opt.anchor.empty()) {
        const bool after = opt.position.empty() || eq_ascii(opt.position, "after");
        if (opt.anchor.starts_with("p:")) {
            uint32_t idx = 0;
            if (!parse_u32(opt.anchor.substr(2), idx) || idx >= layout.paragraphs.size()) {
                return std::unexpected(InternalError::Stale);
            }
            insert_off = after ? layout.paragraphs[idx].end_byte : layout.paragraphs[idx].start_byte;
        } else if (opt.anchor.starts_with("table:")) {
            uint32_t idx = 0;
            if (!parse_u32(opt.anchor.substr(6), idx) || idx >= layout.tables.size()) {
                return std::unexpected(InternalError::Stale);
            }
            insert_off = after ? layout.tables[idx].end_byte : layout.tables[idx].start_byte;
        } else if (opt.anchor.starts_with("uid:") || opc::ParagraphIds::parse(opt.anchor)) {
            const bool explicit_uid = opt.anchor.starts_with("uid:");
            const Text uid = explicit_uid ? opt.anchor.substr(4) : opt.anchor;
            if (uid.empty()) return word::invalid;
            auto key = layout.ids.find(opc::ParagraphIds::parse(uid));
            if (!key) return word::stale;
            if (key->ambiguous) return word::conflict;
            bool found = false;
            for (std::size_t i = 0; i < layout.paragraphs.size(); ++i) {
                const auto& p = layout.paragraphs[i];
                if (p.start_byte == key->offset) {
                    insert_off = after ? p.end_byte : p.start_byte;
                    found = true;
                    break;
                }
            }
            if (!found) {
                if (!explicit_uid) return word::conflict;
                auto idx = resolve_table_index(layout, opt.anchor);
                if (!idx) return std::unexpected(idx.error());
                auto& t = layout.tables[*idx];
                insert_off = after ? t.end_byte : t.start_byte;
            }
        } else {
            return std::unexpected(InternalError::InvalidArgument);
        }
    }

    Vec<uint32_t> col_dxa(env.memory, Budget::staging);
    uint64_t sum_dxa = 0;
    for (uint32_t c = 0; c < col_count; ++c) {
        uint32_t w = kDefaultColWidthDxa;
        if (c < opt.col_widths_emu.size()) {
            if (opt.col_widths_emu[c] < kMinColWidthEmu || opt.col_widths_emu[c] > kMaxColWidthEmu) {
                return std::unexpected(InternalError::InvalidArgument);
            }
            w = emu_to_dxa(opt.col_widths_emu[c]);
        }
        if (!col_dxa.push(w)) return std::unexpected(InternalError::BudgetExceeded);
        sum_dxa += w;
    }

    const Text norm_align = opt.alignment.empty() ? Text{} : normalize_alignment(opt.alignment);
    if (!opt.alignment.empty() && norm_align.empty()) return std::unexpected(InternalError::InvalidArgument);
    const Text norm_va = opt.vertical_alignment.empty() ? Text{} : normalize_valign(opt.vertical_alignment);
    if (!opt.vertical_alignment.empty() && norm_va.empty()) return std::unexpected(InternalError::InvalidArgument);
    const Text norm_hr = opt.row_height_rule.empty() ? Text("atLeast") : normalize_height_rule(opt.row_height_rule);

    Writer tbl(env);
    tbl.reserve(512 + std::size_t(row_count) * std::size_t(col_count) * 96);
    tbl << "<w:tbl";
    if (!layout.declare_word.empty()) tbl << " xmlns:w=\"" << layout.declare_word << "\"";
    tbl << "><w:tblPr>";
    if (!opt.style.empty()) {
        tbl << "<w:tblStyle w:val=\"";
        write_attr_escaped(tbl, opt.style);
        tbl << "\"/>";
    }
    if (opt.has_table_width && opt.table_width_pt100 > 0) {
        tbl << "<w:tblW w:w=\"" << pt100_to_dxa(opt.table_width_pt100) << "\" w:type=\"dxa\"/>";
    } else if (!opt.col_widths_emu.empty()) {
        tbl << "<w:tblW w:w=\"" << (sum_dxa > 31680u ? 31680u : static_cast<uint32_t>(sum_dxa)) << "\" w:type=\"dxa\"/>";
    } else {
        tbl << "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
    }
    if (!norm_align.empty()) {
        tbl << "<w:jc w:val=\"" << norm_align << "\"/>";
    }
    if (!opt.borders.empty()) {
        write_borders_xml(tbl, opt.borders);
    }
    if (!opt.col_widths_emu.empty()) {
        tbl << "<w:tblLayout w:type=\"fixed\"/>";
    }
    tbl << "</w:tblPr><w:tblGrid>";
    for (uint32_t c = 0; c < col_count; ++c) {
        tbl << "<w:gridCol w:w=\"" << col_dxa[c] << "\"/>";
    }
    tbl << "</w:tblGrid>";

    const uint32_t uniform_h = (opt.has_row_height && opt.row_height_pt100 > 0) ? pt100_to_dxa(opt.row_height_pt100) : 0u;
    for (uint32_t r = 0; r < row_count; ++r) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        tbl << "<w:tr>";
        uint32_t h_dxa = uniform_h;
        if (r < opt.row_heights_emu.size() && opt.row_heights_emu[r] > 0) {
            h_dxa = emu_to_dxa(opt.row_heights_emu[r]);
        }
        const bool is_hdr = (r == 0 && emit_header);
        if (h_dxa > 0 || is_hdr) {
            tbl << "<w:trPr>";
            if (h_dxa > 0) {
                tbl << "<w:trHeight w:val=\"" << h_dxa << "\" w:hRule=\"" << norm_hr << "\"/>";
            }
            if (is_hdr) tbl << "<w:tblHeader/>";
            tbl << "</w:trPr>";
        }
        const uint32_t row_begin = opt.has_data ? opt.row_offsets[r] : 0u;
        const uint32_t row_end = opt.has_data ? opt.row_offsets[r + 1] : 0u;
        for (uint32_t c = 0; c < col_count; ++c) {
            const bool has_init = opt.has_data && (row_begin + c < row_end);
            const WordTableCellInit init = has_init ? opt.cells[row_begin + c] : WordTableCellInit{};
            tbl << "<w:tc>";
            const Text va = init.has_v_align ? normalize_valign(init.v_align) : norm_va;
            const bool need_tcpr = !opt.col_widths_emu.empty() || init.has_shading || !va.empty();
            if (need_tcpr) {
                tbl << "<w:tcPr>";
                if (!opt.col_widths_emu.empty()) {
                    tbl << "<w:tcW w:w=\"" << col_dxa[c] << "\" w:type=\"dxa\"/>";
                }
                if (init.has_shading && !init.shading.empty()) {
                    tbl << "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"";
                    write_attr_escaped(tbl, init.shading);
                    tbl << "\"/>";
                }
                if (!va.empty()) {
                    tbl << "<w:vAlign w:val=\"" << va << "\"/>";
                }
                tbl << "</w:tcPr>";
            }
            if (auto rc = write_paragraph(tbl, init.text, layout.ids, arena, make_word_tag("w")); !rc)
                return std::unexpected(rc.error());
            tbl << "</w:tc>";
        }
        tbl << "</w:tr>";
    }
    tbl << "</w:tbl>";
    if (!tbl.good()) return std::unexpected(InternalError::BudgetExceeded);

    if (layout.body_empty_tag && opt.anchor.empty()) {
        const Text open_raw = doc_xml.substr(layout.body_open_begin, layout.body_open_end - layout.body_open_begin);
        const Text tag_body = open_raw.substr(1, open_raw.size() - 3);
        const Text tag_name = tag_body.substr(0, tag_body.find_first_of(" \r\n\t/>"));
        Writer wrapped(env);
        wrapped.reserve(open_raw.size() + tbl.text().size() + tag_name.size() + 8);
        wrapped << open_raw.substr(0, open_raw.size() - 2) << ">" << tbl.text() << "</" << tag_name << ">";
        if (!wrapped.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = splice_and_commit(*this, writer, *doc_uri, doc_xml,
                                       layout.body_open_begin, layout.body_open_end, wrapped.text()); !r) {
            return std::unexpected(r.error());
        }
        return row_count * col_count;
    }

    if (auto r = splice_and_commit(*this, writer, *doc_uri, doc_xml, insert_off, insert_off, tbl.text()); !r) {
        return std::unexpected(r.error());
    }
    return row_count * col_count;
}

auto Document::inspect_word_table(bool has_table_id, Text table_id, WordTableInspectResult& out) const noexcept
    -> Expected<void> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    const bool single_mode = has_table_id && !table_id.empty();
    struct TableEntry {
        BodyTableSpan span{};
        uint32_t uid{};
    };
    Vec<TableEntry> entries(env.memory, Budget::staging);
    TableSliceHeader hdr{};
    Text doc_uri{};
    std::size_t expected_size = 0;
    bool got_cached = false;

    auto extract_from_cache = [&](const WordTableLayoutCache& c) noexcept -> Expected<void> {
        auto u = copy_text(out.arena, c.doc_uri);
        auto rt = copy_text(out.arena, c.header.root_tag);
        auto bt = copy_text(out.arena, c.header.body_tag);
        if (!u || !rt || !bt) return std::unexpected(InternalError::BudgetExceeded);
        doc_uri = *u;
        hdr = c.header;
        hdr.root_tag = *rt;
        hdr.body_tag = *bt;
        expected_size = c.doc_xml_size;
        if (single_mode) {
            auto idx = resolve_table_index_in(c.tables, c.ids, table_id);
            if (!idx) return std::unexpected(idx.error());
            const auto& span = c.tables[*idx];
            auto entry = c.ids.first(span.start_byte, span.end_byte);
            if (!entries.push({span, entry ? entry->stable_uid() : 0u}))
                return std::unexpected(InternalError::BudgetExceeded);
        } else {
            if (!entries.reserve(c.tables.size())) return std::unexpected(InternalError::BudgetExceeded);
            for (std::size_t i = 0; i < c.tables.size(); ++i) {
                const auto& span = c.tables[i];
                auto entry = c.ids.first(span.start_byte, span.end_byte);
                if (!entries.push({span, entry ? entry->stable_uid() : 0u}))
                    return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        return {};
    };

    const PackageRoot* root = parts_;
    if (root) {
        std::lock_guard lock(root->word_table_gate);
        auto* c = static_cast<WordTableLayoutCache*>(root->word_table_cache);
        if (c && c->valid_for(root)) {
            if (auto r = extract_from_cache(*c); !r) return std::unexpected(r.error());
            got_cached = true;
        }
    }

    Blob doc_blob;
    if (got_cached) {
        auto blob_r = part(doc_uri, cancel);
        if (!blob_r) return std::unexpected(blob_r.error());
        doc_blob = std::move(*blob_r);
        if (doc_blob.text().size() != expected_size) {
            entries.clear();
            got_cached = false;
        }
    }

    if (!got_cached) {
        auto uri_r = resolve_word_document_uri(*this, out.arena, cancel);
        if (!uri_r) return std::unexpected(uri_r.error());
        doc_uri = *uri_r;
        auto blob_r = part(doc_uri, cancel);
        if (!blob_r) return std::unexpected(blob_r.error());
        doc_blob = std::move(*blob_r);
        const Text doc_xml = doc_blob.text();

        bool cached_ok = false;
        if (root) {
            auto built = scan_body_layout_into_cache(env, root, doc_uri, doc_xml, cancel);
            if (built) {
                auto er = extract_from_cache(**built);
                if (!er) {
                    destroy_word_table_cache(env.memory, *built);
                    return std::unexpected(er.error());
                }
                {
                    std::lock_guard lock(root->word_table_gate);
                    if (root->word_table_cache && root->destroy_word_table) {
                        root->destroy_word_table(root->store.memory, root->word_table_cache);
                    }
                    root->word_table_cache = *built;
                    root->destroy_word_table = destroy_word_table_cache;
                }
                cached_ok = true;
            } else if (built.error() != InternalError::BudgetExceeded) {
                return std::unexpected(built.error());
            }
        }
        if (!cached_ok) {
            BodyLayout layout(env);
            if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return r;
            hdr = slice_header(layout);
            if (single_mode) {
                auto idx = resolve_table_index(layout, table_id);
                if (!idx) return std::unexpected(idx.error());
                const auto& span = layout.tables[*idx];
                auto entry = layout.ids.first(span.start_byte, span.end_byte);
                if (!entries.push({span, entry ? entry->stable_uid() : 0u}))
                    return std::unexpected(InternalError::BudgetExceeded);
            } else {
                if (!entries.reserve(layout.tables.size())) return std::unexpected(InternalError::BudgetExceeded);
                for (std::size_t i = 0; i < layout.tables.size(); ++i) {
                    const auto& span = layout.tables[i];
                    auto entry = layout.ids.first(span.start_byte, span.end_byte);
                    if (!entries.push({span, entry ? entry->stable_uid() : 0u}))
                        return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        }
    }

    const Text doc_xml = doc_blob.text();
    auto format_uid = [&](uint32_t uid_val) -> Expected<Text> {
        return opc::ParagraphIds::format(out.arena, uid_val, "uid:");
    };
    auto make_block_id = [&](uint32_t ord) -> Expected<Text> {
        char buf[24];
        const int n = std::snprintf(buf, sizeof(buf), "T%u", ord);
        return copy_text(out.arena, Text(buf, static_cast<std::size_t>(n)));
    };

    if (!single_mode) {
        out.is_detail = false;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            ParsedTable pt(env);
            if (auto r = parse_table_at_header(env, doc_xml, entries[i].span.start_byte, entries[i].span.end_byte,
                                               out.arena, pt, cancel, &hdr); !r) {
                return r;
            }
            auto bid = make_block_id(entries[i].span.block_ord);
            if (!bid) return std::unexpected(bid.error());
            WordTableSummary s{};
            s.table_index = entries[i].span.table_index;
            s.block_id = *bid;
            auto uid = format_uid(entries[i].uid);
            if (!uid) return std::unexpected(uid.error());
            s.stable_uid = *uid;
            s.tbl_style = pt.tbl_style;
            s.row_count = static_cast<uint32_t>(pt.rows.size());
            s.col_count = logical_col_count(pt);
            if (!out.summaries.push(s)) return std::unexpected(InternalError::BudgetExceeded);
        }
        return {};
    }

    const auto& span = entries[0].span;
    ParsedTable pt(env);
    if (auto r = parse_table_at_header(env, doc_xml, span.start_byte, span.end_byte, out.arena, pt, cancel, &hdr); !r) {
        return r;
    }
    auto bid = make_block_id(span.block_ord);
    if (!bid) return std::unexpected(bid.error());

    out.is_detail = true;
    out.table_index = span.table_index;
    out.block_id = *bid;
    auto uid = format_uid(entries[0].uid);
    if (!uid) return std::unexpected(uid.error());
    out.stable_uid = *uid;
    out.tbl_style = pt.tbl_style;
    out.alignment = pt.alignment;
    out.table_width_dxa = pt.table_width_dxa;
    out.row_count = static_cast<uint32_t>(pt.rows.size());
    out.col_count = logical_col_count(pt);
    for (std::size_t i = 0; i < pt.grid_cols_dxa.size(); ++i) {
        if (!out.grid_cols_dxa.push(pt.grid_cols_dxa[i])) return std::unexpected(InternalError::BudgetExceeded);
    }
    for (std::size_t r = 0; r < pt.rows.size(); ++r) {
        const auto& row = pt.rows[r];
        WordTableInspectRow ir{};
        ir.row = static_cast<uint32_t>(r);
        ir.first_cell = static_cast<uint32_t>(out.cells.size());
        ir.cell_count = static_cast<uint32_t>(row.cells.size());
        ir.height_dxa = row.height_dxa;
        ir.height_rule = row.height_rule;
        ir.is_header = row.is_header;
        uint32_t col_pos = row.grid_before;
        for (std::size_t c = 0; c < row.cells.size(); ++c) {
            const auto& pc = row.cells[c];
            WordTableInspectCell ic{};
            ic.row = static_cast<uint32_t>(r);
            ic.col = col_pos;
            ic.grid_span = pc.grid_span ? pc.grid_span : 1u;
            ic.width_dxa = pc.width_dxa;
            ic.v_merge = pc.v_merge;
            ic.text = pc.plain_text;
            ic.v_align = pc.v_align;
            ic.shading = pc.shading;
            if (!out.cells.push(ic)) return std::unexpected(InternalError::BudgetExceeded);
            col_pos += ic.grid_span;
        }
        if (!out.rows.push(ir)) return std::unexpected(InternalError::BudgetExceeded);
    }
    return {};
}

auto Document::update_word_table_cells(HybridTxEngine* writer, Text table_id,
                                       std::span<const WordTableCellUpdate> updates,
                                       std::span<const int64_t> row_heights_emu,
                                       Text row_height_rule) noexcept -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());
    auto idx = resolve_table_index(layout, table_id);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const Text top_rule = row_height_rule.empty() ? Text("atLeast") : normalize_height_rule(row_height_rule);
    for (std::size_t ri = 0; ri < row_heights_emu.size() && ri < pt.rows.size(); ++ri) {
        if (row_heights_emu[ri] > 0) {
            pt.rows[ri].height_dxa = emu_to_dxa(row_heights_emu[ri]);
            pt.rows[ri].height_rule = top_rule;
            pt.rows[ri].dirty_trpr = true;
        }
    }

    // Validate all cell coordinates before mutating.
    // Reject horizontal merge interiors, vertical merge continuations, and text overwrite of nested tables.
    for (const auto& u : updates) {
        if (u.row >= pt.rows.size()) return std::unexpected(InternalError::InvalidArgument);
        if (u.has_v_align && !u.v_align.empty() && normalize_valign(u.v_align).empty()) {
            return std::unexpected(InternalError::InvalidArgument);
        }
        auto& row = pt.rows[u.row];
        uint32_t pos = row.grid_before;
        bool found = false;
        for (std::size_t ci = 0; ci < row.cells.size(); ++ci) {
            const uint32_t gs = row.cells[ci].grid_span ? row.cells[ci].grid_span : 1u;
            if (u.col >= pos && u.col < pos + gs) {
                if (u.col != pos || row.cells[ci].v_merge == kVMergeContinue) {
                    return std::unexpected(InternalError::Conflict);
                }
                if (u.has_text && row.cells[ci].has_nested_table) {
                    return std::unexpected(InternalError::Conflict);
                }
                found = true;
                break;
            }
            pos += gs;
        }
        if (!found) return std::unexpected(InternalError::InvalidArgument);
    }

    uint32_t updated = 0;
    for (const auto& u : updates) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto& row = pt.rows[u.row];
        uint32_t pos = row.grid_before;
        for (std::size_t ci = 0; ci < row.cells.size(); ++ci) {
            const uint32_t gs = row.cells[ci].grid_span ? row.cells[ci].grid_span : 1u;
            if (u.col >= pos && u.col < pos + gs) {
                auto& cell = row.cells[ci];
                if (u.has_text) {
                    cell.plain_text = u.text;
                    cell.dirty_body = true;
                }
                if (u.has_shading) {
                    cell.shading = u.shading;
                    cell.dirty_tcpr = true;
                }
                if (u.has_v_align) {
                    cell.v_align = u.v_align.empty() ? Text{} : normalize_valign(u.v_align);
                    cell.dirty_tcpr = true;
                }
                if (u.has_row_height && u.row_height_pt100 > 0) {
                    row.height_dxa = pt100_to_dxa(u.row_height_pt100);
                    row.height_rule = u.row_height_rule.empty() ? top_rule : normalize_height_rule(u.row_height_rule);
                    row.dirty_trpr = true;
                }
                ++updated;
                break;
            }
            pos += gs;
        }
    }

    const bool need_ns_inject = pt.word_prefix.empty() && pt.tbl_open_tag.find("xmlns:w=") == Text::npos;
    if (need_ns_inject) {
        if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
            return std::unexpected(r.error());
    } else {
        if (auto r = patch_table_in_place(*this, writer, *doc_uri, doc_xml, pt, layout.ids, arena); !r)
            return std::unexpected(r.error());
    }
    return updated;
}

auto Document::insert_word_table_columns(HybridTxEngine* writer, const WordTableInsertColumnsOptions& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.col_count == 0 || opt.col_count > kMaxWordGridCols || opt.merge_conflict_policy > 2) {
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
    auto idx = resolve_table_index(layout, opt.table_locator);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t num_cols = logical_col_count(pt);
    if (opt.insert_at_col0 > num_cols || num_cols + opt.col_count > kMaxWordGridCols) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    // Refuse tables with skipped columns (gridBefore/gridAfter) or legacy hMerge.
    for (std::size_t r = 0; r < pt.rows.size(); ++r) {
        if (pt.rows[r].grid_before > 0 || pt.rows[r].grid_after > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            if (pt.rows[r].cells[c].has_h_merge) return std::unexpected(InternalError::Conflict);
        }
    }

    // Validate and resolve column widths in dxa.
    Vec<uint32_t> new_widths_dxa(env.memory, Budget::staging);
    uint32_t fallback_dxa = kDefaultColWidthDxa;
    if (opt.has_default_width) {
        if (opt.default_width_emu < kMinColWidthEmu || opt.default_width_emu > kMaxColWidthEmu) {
            return std::unexpected(InternalError::InvalidArgument);
        }
        fallback_dxa = emu_to_dxa(opt.default_width_emu);
    } else if (pt.grid_cols_dxa.size() > 0) {
        const std::size_t ref = opt.insert_at_col0 < pt.grid_cols_dxa.size() ? opt.insert_at_col0 : (pt.grid_cols_dxa.size() - 1);
        fallback_dxa = pt.grid_cols_dxa[ref];
    }
    uint32_t added_width_sum = 0;
    for (uint32_t i = 0; i < opt.col_count; ++i) {
        uint32_t w = fallback_dxa;
        if (!opt.col_widths_emu.empty()) {
            if (opt.col_widths_emu[i] < kMinColWidthEmu || opt.col_widths_emu[i] > kMaxColWidthEmu) {
                return std::unexpected(InternalError::InvalidArgument);
            }
            w = emu_to_dxa(opt.col_widths_emu[i]);
        }
        if (!new_widths_dxa.push(w)) return std::unexpected(InternalError::BudgetExceeded);
        added_width_sum += w;
    }

    // Pre-check horizontal merge conflicts across all rows before mutating.
    if (opt.merge_conflict_policy == 0) { // REJECT
        for (std::size_t r = 0; r < pt.rows.size(); ++r) {
            uint32_t pos = pt.rows[r].grid_before;
            for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
                const uint32_t gs = pt.rows[r].cells[c].grid_span ? pt.rows[r].cells[c].grid_span : 1u;
                if (opt.insert_at_col0 > pos && opt.insert_at_col0 < pos + gs) {
                    return std::unexpected(InternalError::Conflict);
                }
                pos += gs;
            }
        }
    }

    // Update <w:tblGrid> when adjust_table_grid is true.
    if (opt.adjust_table_grid) {
        pt.has_tbl_grid = true;
        while (pt.grid_cols_dxa.size() < num_cols) {
            if (!pt.grid_cols_dxa.push(kDefaultColWidthDxa)) return std::unexpected(InternalError::BudgetExceeded);
        }
        Vec<uint32_t> updated_grid(env.memory, Budget::staging);
        const std::size_t ins = std::min<std::size_t>(opt.insert_at_col0, pt.grid_cols_dxa.size());
        for (std::size_t i = 0; i < ins; ++i) {
            if (!updated_grid.push(pt.grid_cols_dxa[i])) return std::unexpected(InternalError::BudgetExceeded);
        }
        for (uint32_t i = 0; i < opt.col_count; ++i) {
            if (!updated_grid.push(new_widths_dxa[i])) return std::unexpected(InternalError::BudgetExceeded);
        }
        for (std::size_t i = ins; i < pt.grid_cols_dxa.size(); ++i) {
            if (!updated_grid.push(pt.grid_cols_dxa[i])) return std::unexpected(InternalError::BudgetExceeded);
        }
        pt.grid_cols_dxa = std::move(updated_grid);
    }

    auto make_inserted_cell = [&](uint32_t row_idx, uint32_t col_off, const ParsedCell* adjacent) noexcept -> ParsedCell {
        ParsedCell nc{};
        nc.grid_span = 1u;
        nc.has_width = true;
        nc.width_dxa = new_widths_dxa[col_off];
        nc.dirty_tcpr = true;
        nc.dirty_body = true;
        if (opt.copy_adjacent_style && adjacent) {
            nc.raw_tcpr_inner = adjacent->raw_tcpr_inner;
            nc.shading = adjacent->shading;
            nc.v_align = adjacent->v_align;
        }
        if (row_idx == 0 && col_off < opt.initial_cell_texts.size()) {
            nc.plain_text = opt.initial_cell_texts[col_off];
        }
        return nc;
    };

    // Mutate every row atomically in memory.
    for (std::size_t r = 0; r < pt.rows.size(); ++r) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto& row = pt.rows[r];
        Vec<ParsedCell> next_cells(env.memory, Budget::staging);
        uint32_t pos = row.grid_before;
        bool handled = false;
        for (std::size_t c = 0; c < row.cells.size(); ++c) {
            auto cell = row.cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            if (!handled && opt.insert_at_col0 == pos) {
                const ParsedCell* adj = (c > 0) ? &row.cells[c - 1] : &row.cells[c];
                for (uint32_t k = 0; k < opt.col_count; ++k) {
                    if (!next_cells.push(make_inserted_cell(static_cast<uint32_t>(r), k, adj))) {
                        return std::unexpected(InternalError::BudgetExceeded);
                    }
                }
                if (!next_cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                handled = true;
            } else if (!handled && opt.insert_at_col0 > pos && opt.insert_at_col0 < pos + gs) {
                if (opt.merge_conflict_policy == 1) { // EXPAND
                    cell.grid_span = gs + opt.col_count;
                    if (cell.has_width) cell.width_dxa += added_width_sum;
                    cell.dirty_tcpr = true;
                    if (!next_cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                } else { // SPLIT (2)
                    const uint32_t left_span = opt.insert_at_col0 - pos;
                    const uint32_t right_span = (pos + gs) - opt.insert_at_col0;
                    ParsedCell left_cell = cell;
                    left_cell.grid_span = left_span;
                    left_cell.dirty_tcpr = true;
                    if (!next_cells.push(left_cell)) return std::unexpected(InternalError::BudgetExceeded);
                    for (uint32_t k = 0; k < opt.col_count; ++k) {
                        if (!next_cells.push(make_inserted_cell(static_cast<uint32_t>(r), k, &cell))) {
                            return std::unexpected(InternalError::BudgetExceeded);
                        }
                    }
                    ParsedCell right_cell{};
                    right_cell.grid_span = right_span;
                    right_cell.v_merge = cell.v_merge;
                    right_cell.dirty_tcpr = true;
                    right_cell.dirty_body = true;
                    if (opt.copy_adjacent_style) {
                        right_cell.raw_tcpr_inner = cell.raw_tcpr_inner;
                        right_cell.shading = cell.shading;
                        right_cell.v_align = cell.v_align;
                    }
                    if (!next_cells.push(right_cell)) return std::unexpected(InternalError::BudgetExceeded);
                }
                handled = true;
            } else {
                if (!next_cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
            }
            pos += gs;
        }
        if (!handled) {
            const ParsedCell* adj = row.cells.size() > 0 ? &row.cells[row.cells.size() - 1] : nullptr;
            for (uint32_t k = 0; k < opt.col_count; ++k) {
                if (!next_cells.push(make_inserted_cell(static_cast<uint32_t>(r), k, adj))) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        }
        row.cells = std::move(next_cells);
    }

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return opt.col_count;
}

auto Document::insert_word_table_rows(HybridTxEngine* writer, const WordTableInsertRowsOptions& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.count == 0) return std::unexpected(InternalError::InvalidArgument);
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

    const uint32_t existing_rows = static_cast<uint32_t>(pt.rows.size());
    const uint32_t start = opt.has_index ? opt.index_row0 : existing_rows;
    if (start > existing_rows) return std::unexpected(InternalError::InvalidArgument);

    // Reject inserting inside a vertical merge.
    if (start < existing_rows) {
        const auto& anchor = pt.rows[start];
        for (std::size_t c = 0; c < anchor.cells.size(); ++c) {
            if (anchor.cells[c].v_merge == kVMergeContinue) {
                return std::unexpected(InternalError::Conflict);
            }
        }
    }

    uint32_t num_cols = std::max<uint32_t>(1u, logical_col_count(pt));
    if (opt.has_values_2d) {
        const uint32_t nr = opt.row_offsets.size() >= 2 ? static_cast<uint32_t>(opt.row_offsets.size() - 1) : 0u;
        for (uint32_t i = 0; i < nr; ++i) {
            num_cols = std::max<uint32_t>(num_cols, opt.row_offsets[i + 1] - opt.row_offsets[i]);
        }
    } else if (opt.values.size() > num_cols) {
        num_cols = static_cast<uint32_t>(opt.values.size());
    }
    if (num_cols > kMaxWordGridCols) return std::unexpected(InternalError::Conflict);

    const uint32_t h_dxa = (opt.has_row_height && opt.row_height_pt100 > 0) ? pt100_to_dxa(opt.row_height_pt100) : 0u;
    const Text h_rule = opt.row_height_rule.empty() ? Text("atLeast") : normalize_height_rule(opt.row_height_rule);

    Vec<ParsedRow> next_rows(env.memory, Budget::staging);
    for (uint32_t r = 0; r < start; ++r) {
        if (!next_rows.push(std::move(pt.rows[r]))) return std::unexpected(InternalError::BudgetExceeded);
    }
    const uint32_t ins_count = opt.has_values_2d && opt.row_offsets.size() >= 2
                                   ? std::max<uint32_t>(opt.count, static_cast<uint32_t>(opt.row_offsets.size() - 1))
                                   : opt.count;
    for (uint32_t k = 0; k < ins_count; ++k) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        ParsedRow nr(env);
        if (h_dxa > 0) {
            nr.height_dxa = h_dxa;
            nr.height_rule = h_rule;
            nr.dirty_trpr = true;
        }
        uint32_t val_begin = 0, val_end = 0;
        if (opt.has_values_2d) {
            if (k + 1 < opt.row_offsets.size()) {
                val_begin = opt.row_offsets[k];
                val_end = opt.row_offsets[k + 1];
            }
        } else {
            val_begin = 0;
            val_end = static_cast<uint32_t>(opt.values.size());
        }
        for (uint32_t c = 0; c < num_cols; ++c) {
            ParsedCell nc{};
            nc.grid_span = 1u;
            nc.dirty_body = true;
            if (val_begin + c < val_end) nc.plain_text = opt.values[val_begin + c];
            if (!nr.cells.push(nc)) return std::unexpected(InternalError::BudgetExceeded);
        }
        if (!next_rows.push(std::move(nr))) return std::unexpected(InternalError::BudgetExceeded);
    }
    for (uint32_t r = start; r < existing_rows; ++r) {
        if (!next_rows.push(std::move(pt.rows[r]))) return std::unexpected(InternalError::BudgetExceeded);
    }
    pt.rows = std::move(next_rows);

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return ins_count;
}

auto Document::delete_word_table_rows(HybridTxEngine* writer, Text table_id, std::span<const uint32_t> rows_to_delete) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged() || rows_to_delete.empty()) return std::unexpected(InternalError::InvalidArgument);
    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());
    auto idx = resolve_table_index(layout, table_id);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t row_count = static_cast<uint32_t>(pt.rows.size());
    Vec<uint32_t> sorted(env.memory, Budget::staging);
    for (uint32_t ri : rows_to_delete) {
        if (ri >= row_count) return std::unexpected(InternalError::InvalidArgument);
        if (!sorted.push(ri)) return std::unexpected(InternalError::BudgetExceeded);
    }
    std::sort(sorted.data(), sorted.data() + sorted.size());
    for (std::size_t i = 1; i < sorted.size(); ++i) {
        if (sorted[i] == sorted[i - 1]) return std::unexpected(InternalError::InvalidArgument);
    }
    if (sorted.size() >= row_count) return std::unexpected(InternalError::Conflict);

    // Build deletion mask and promote vMerge continue -> restart when a restart row is deleted.
    Vec<uint8_t> del_mask(env.memory, Budget::staging);
    for (uint32_t r = 0; r < row_count; ++r) {
        if (!del_mask.push(0)) return std::unexpected(InternalError::BudgetExceeded);
    }
    for (std::size_t i = 0; i < sorted.size(); ++i) del_mask[sorted[i]] = 1;

    for (uint32_t r = 0; r < row_count; ++r) {
        if (!del_mask[r]) continue;
        uint32_t pos = pt.rows[r].grid_before;
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            const auto& cell = pt.rows[r].cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            if (cell.v_merge == kVMergeRestart) {
                for (uint32_t nr = r + 1; nr < row_count; ++nr) {
                    if (del_mask[nr]) continue;
                    uint32_t npos = pt.rows[nr].grid_before;
                    for (std::size_t nc = 0; nc < pt.rows[nr].cells.size(); ++nc) {
                        const uint32_t ngs = pt.rows[nr].cells[nc].grid_span ? pt.rows[nr].cells[nc].grid_span : 1u;
                        if (npos == pos && pt.rows[nr].cells[nc].v_merge == kVMergeContinue) {
                            pt.rows[nr].cells[nc].v_merge = kVMergeRestart;
                            pt.rows[nr].cells[nc].dirty_tcpr = true;
                        }
                        npos += ngs;
                    }
                    break;
                }
            }
            pos += gs;
        }
    }

    Vec<ParsedRow> next_rows(env.memory, Budget::staging);
    for (uint32_t r = 0; r < row_count; ++r) {
        if (!del_mask[r]) {
            if (!next_rows.push(std::move(pt.rows[r]))) return std::unexpected(InternalError::BudgetExceeded);
        }
    }
    pt.rows = std::move(next_rows);

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return static_cast<uint32_t>(sorted.size());
}

auto Document::delete_word_table_columns(HybridTxEngine* writer, Text table_id, uint32_t index_col0) noexcept
    -> Expected<uint32_t> {
    using namespace word_table;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    BodyLayout layout(env);
    if (auto r = scan_body_layout(env, doc_xml, layout, cancel); !r) return std::unexpected(r.error());
    auto idx = resolve_table_index(layout, table_id);
    if (!idx) return std::unexpected(idx.error());
    const auto& span = layout.tables[*idx];

    ParsedTable pt(env);
    if (auto r = parse_table_at(env, doc_xml, span.start_byte, span.end_byte, arena, pt, cancel, &layout); !r) {
        return std::unexpected(r.error());
    }

    const uint32_t num_cols = logical_col_count(pt);
    if (num_cols <= 1) return std::unexpected(InternalError::Conflict);
    if (index_col0 >= num_cols) return std::unexpected(InternalError::InvalidArgument);

    // Refuse tables with skipped columns (gridBefore/gridAfter) or legacy hMerge.
    for (std::size_t r = 0; r < pt.rows.size(); ++r) {
        if (pt.rows[r].grid_before > 0 || pt.rows[r].grid_after > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        for (std::size_t c = 0; c < pt.rows[r].cells.size(); ++c) {
            if (pt.rows[r].cells[c].has_h_merge) return std::unexpected(InternalError::Conflict);
        }
    }

    if (index_col0 < pt.grid_cols_dxa.size()) {
        Vec<uint32_t> next_grid(env.memory, Budget::staging);
        for (std::size_t i = 0; i < pt.grid_cols_dxa.size(); ++i) {
            if (i != index_col0) {
                if (!next_grid.push(pt.grid_cols_dxa[i])) return std::unexpected(InternalError::BudgetExceeded);
            }
        }
        pt.grid_cols_dxa = std::move(next_grid);
    }

    for (std::size_t r = 0; r < pt.rows.size(); ++r) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto& row = pt.rows[r];
        Vec<ParsedCell> next_cells(env.memory, Budget::staging);
        uint32_t pos = row.grid_before;
        for (std::size_t c = 0; c < row.cells.size(); ++c) {
            auto cell = row.cells[c];
            const uint32_t gs = cell.grid_span ? cell.grid_span : 1u;
            if (index_col0 >= pos && index_col0 < pos + gs) {
                if (gs > 1) {
                    cell.grid_span = gs - 1;
                    cell.dirty_tcpr = true;
                    if (!next_cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                }
                // else: drop the 1-col cell
            } else {
                if (!next_cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
            }
            pos += gs;
        }
        row.cells = std::move(next_cells);
    }

    if (auto r = replace_table(*this, writer, *doc_uri, doc_xml, span, pt, layout.ids, arena); !r)
        return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
