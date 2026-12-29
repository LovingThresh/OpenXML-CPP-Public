/**
 * @file TableGrid.cpp
 * @brief Locate and parse tables, cache layouts, and serialize or patch the affected grid.
 */

#include "TableGrid.hpp"

namespace ox::word_table {

auto resolve_word_document_uri(const Document& doc, SlabArena& arena, Cancel token) noexcept -> Expected<Text> {
    if (!doc.packaged()) return std::unexpected(InternalError::InvalidArgument);
    // Try _rels/.rels for officeDocument relationship first.
    if (auto rels = doc.part("_rels/.rels", token); rels) {
        opc::XmlPull pull;
        if (auto r = pull.open(doc.env.memory, rels->text(), {.cancel = token}); r) {
            for (;;) {
                auto e = pull.next();
                if (!e || e->kind == Kind::Finished) break;
                if (e->kind != Kind::Start || e->local() != "Relationship") continue;
                const Text type = e->attr("Type");
                if (type == kOfficeDocRelType || type == kOfficeDocStrictRelType) {
                    const Text target = strip_leading_slash(e->attr("Target"));
                    if (!target.empty()) return copy_text(arena, target);
                }
            }
        }
    }
    return Text("word/document.xml");
}

void destroy_word_table_cache(EnvAllocator& a, void* ptr) noexcept {
    if (!ptr) return;
    auto* c = static_cast<WordTableLayoutCache*>(ptr);
    std::destroy_at(c);
    a.release(Budget::staging, c, sizeof(WordTableLayoutCache));
}

auto scan_body_layout(Environment& env, Text doc_xml, BodyLayout& out, Cancel token) noexcept
    -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = token}); !r) return r;
    const char* const base = doc_xml.data();
    bool in_body = false;
    unsigned body_depth = 0;
    uint32_t child_ord = 0;
    uint32_t tbl_idx = 0;
    uint32_t p_idx = 0;
    bool in_tbl = false;
    unsigned tbl_depth = 0;
    BodyTableSpan cur_tbl{};
    bool in_p = false;
    unsigned p_depth = 0;
    BodyParagraphSpan cur_p{};

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;

        if (!in_body) {
            if (e->kind == Kind::Start && e->depth == 1) {
                out.root_open_begin = static_cast<std::size_t>(e->bytes.data() - base);
                out.root_open_end = out.root_open_begin + e->bytes.size();
                out.root_empty_tag = e->bytes.size() >= 2 && e->bytes.ends_with("/>");
                Text rq = e->bytes.substr(1);
                out.root_tag = rq.substr(0, rq.find_first_of(" \r\n\t/>"));
            }
            if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "body") {
                if (auto r = out.ids.read_retired(*e); !r) return r;
                in_body = true;
                body_depth = e->depth;
                out.found_body = true;
                out.body_open_begin = static_cast<std::size_t>(e->bytes.data() - base);
                out.body_open_end = out.body_open_begin + e->bytes.size();
                out.body_empty_tag = e->bytes.size() >= 2 && e->bytes.ends_with("/>");
                Text bq = e->bytes.substr(1);
                out.body_tag = bq.substr(0, bq.find_first_of(" \r\n\t/>"));
                if (pull.lookup_ns("w") != e->ns()) out.declare_word = e->ns() == kWordNs ? kWordNs : kWordStrictNs;
            }
            continue;
        }

        if (e->kind == Kind::End && e->depth == body_depth && is_word_ns(e->ns()) && e->local() == "body") {
            const std::size_t close_off = static_cast<std::size_t>(e->bytes.data() - base);
            if (!out.has_sectpr) out.body_content_end = close_off;
            break;
        }

        if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "p") {
            if (auto r = out.ids.observe(*e, e->bytes.data() - base); !r) return r;
        }
        if (in_tbl) {
            if (e->kind == Kind::End && e->depth == tbl_depth && is_word_ns(e->ns()) && e->local() == "tbl") {
                cur_tbl.end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                if (!out.tables.push(cur_tbl)) return std::unexpected(InternalError::BudgetExceeded);
                in_tbl = false;
            }
            continue;
        }

        if (in_p) {
            if (e->kind == Kind::End && e->depth == p_depth && is_word_ns(e->ns()) && e->local() == "p") {
                cur_p.end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                if (!out.paragraphs.push(cur_p)) return std::unexpected(InternalError::BudgetExceeded);
                in_p = false;
            }
            continue;
        }

        if (e->kind == Kind::Start && e->depth == body_depth + 1 && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "sectPr") {
                if (!out.has_sectpr) {
                    out.has_sectpr = true;
                    out.sectpr_start = static_cast<std::size_t>(e->bytes.data() - base);
                    out.body_content_end = out.sectpr_start;
                }
                continue;
            }
            ++child_ord;
            if (loc == "tbl") {
                in_tbl = true;
                tbl_depth = e->depth;
                cur_tbl = BodyTableSpan{};
                cur_tbl.table_index = tbl_idx++;
                cur_tbl.block_ord = child_ord;
                cur_tbl.start_byte = static_cast<std::size_t>(e->bytes.data() - base);
            } else if (loc == "p") {
                in_p = true;
                p_depth = e->depth;
                cur_p = BodyParagraphSpan{};
                cur_p.para_index = p_idx++;
                cur_p.block_ord = child_ord;
                cur_p.start_byte = static_cast<std::size_t>(e->bytes.data() - base);
            }
        }
    }
    if (!out.found_body) return std::unexpected(InternalError::InvalidXml);
    return out.ids.finish();
}

auto resolve_table_index_in(const Vec<BodyTableSpan>& tables, const opc::ParagraphIds& ids,
                            Text locator) noexcept -> Expected<uint32_t> {
    if (locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (locator.starts_with("table:")) {
        uint32_t idx = 0;
        if (!parse_u32(locator.substr(6), idx) || idx >= tables.size()) {
            return std::unexpected(InternalError::Stale);
        }
        return idx;
    }
    if (locator.starts_with("uid:")) {
        const Text uid = locator.substr(4);
        if (uid.empty()) return std::unexpected(InternalError::InvalidArgument);
        auto key = ids.find(opc::ParagraphIds::parse(uid));
        if (!key) return word::stale;
        if (key->ambiguous) return word::conflict;
        for (std::size_t i = 0; i < tables.size(); ++i) {
            const auto& t = tables[i];
            if (ids.first(t.start_byte, t.end_byte) == key) return static_cast<uint32_t>(i);
        }
        return std::unexpected(InternalError::Stale);
    }
    if (locator.size() >= 2 && (locator[0] == 'T' || locator[0] == 't')) {
        uint32_t ord = 0;
        if (parse_u32(locator.substr(1), ord) && ord >= 1) {
            for (std::size_t i = 0; i < tables.size(); ++i) {
                if (tables[i].block_ord == ord) return static_cast<uint32_t>(i);
            }
            return std::unexpected(InternalError::Stale);
        }
    }
    uint32_t idx = 0;
    if (parse_u32(locator, idx)) {
        if (idx >= tables.size()) return std::unexpected(InternalError::Stale);
        return idx;
    }
    return std::unexpected(InternalError::Stale);
}

auto resolve_table_index(const BodyLayout& layout, Text locator) noexcept -> Expected<uint32_t> {
    return resolve_table_index_in(layout.tables, layout.ids, locator);
}

// Parse a single <w:tbl> slice from doc_xml. When `header` provides non-self-closing
// root/body opening tags, only the target table slice is wrapped and parsed so
// listing/inspecting T tables is O(sum(table_sizes)) instead of O(T * doc_size).
auto parse_table_at_header(Environment& env, Text doc_xml, std::size_t tbl_start, std::size_t tbl_end,
                           SlabArena& arena, ParsedTable& out, Cancel token,
                           const TableSliceHeader* header) noexcept -> Expected<void> {
    Writer mini(env);
    bool use_mini = false;
    std::size_t prefix_len = 0;
    if (header && !header->root_empty_tag && !header->body_empty_tag &&
        header->root_open_end > header->root_open_begin && !header->root_tag.empty() &&
        header->body_open_end > header->body_open_begin && !header->body_tag.empty() &&
        header->root_open_end <= doc_xml.size() && header->body_open_end <= doc_xml.size() &&
        tbl_start < tbl_end && tbl_end <= doc_xml.size()) {
        const Text root_open = doc_xml.substr(header->root_open_begin, header->root_open_end - header->root_open_begin);
        const Text body_open = doc_xml.substr(header->body_open_begin, header->body_open_end - header->body_open_begin);
        prefix_len = root_open.size() + body_open.size();
        mini << root_open << body_open << doc_xml.substr(tbl_start, tbl_end - tbl_start)
             << "</" << header->body_tag << "></" << header->root_tag << ">";
        if (mini.good()) use_mini = true;
    }
    const Text parse_xml = use_mini ? mini.text() : doc_xml;
    const char* const base = parse_xml.data();
    auto to_doc = [&](const char* ptr) noexcept -> std::size_t {
        const std::size_t local = static_cast<std::size_t>(ptr - base);
        return use_mini ? (tbl_start + (local - prefix_len)) : local;
    };

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, parse_xml, {.cancel = token}); !r) return r;
    bool active = false;
    unsigned tbl_depth = 0;

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;

        const std::size_t off = to_doc(e->bytes.data());
        if (!active) {
            if (e->kind == Kind::Start && off == tbl_start && is_word_ns(e->ns()) && e->local() == "tbl") {
                active = true;
                tbl_depth = e->depth;
                out.tbl_open_tag = doc_xml.substr(off, e->bytes.size());
                out.word_prefix = extract_elem_prefix(out.tbl_open_tag);
            }
            continue;
        }

        if (e->kind == Kind::End && e->depth == tbl_depth && is_word_ns(e->ns()) && e->local() == "tbl") {
            break;
        }
        if (off >= tbl_end) break;

        if (e->kind != Kind::Start || !is_word_ns(e->ns())) continue;

        if (e->depth == tbl_depth + 1) {
            const Text loc = e->local();
            if (loc == "tblPr") {
                const std::size_t pr_start = off;
                const unsigned pr_depth = e->depth;
                for (;;) {
                    auto pe = pull.next();
                    if (!pe) return std::unexpected(pe.error());
                    if (pe->kind == Kind::Finished) break;
                    if (pe->kind == Kind::End && pe->depth == pr_depth && is_word_ns(pe->ns()) && pe->local() == "tblPr") {
                        const std::size_t pr_end = to_doc(pe->bytes.data() + pe->bytes.size());
                        out.raw_tblpr = doc_xml.substr(pr_start, pr_end - pr_start);
                        break;
                    }
                    if (pe->kind == Kind::Start && pe->depth == pr_depth + 1 && is_word_ns(pe->ns())) {
                        const Text pl = pe->local();
                        if (pl == "tblStyle") {
                            auto s = copy_text(arena, w_attr(*pe, "val"));
                            if (!s) return std::unexpected(s.error());
                            out.tbl_style = *s;
                        } else if (pl == "jc") {
                            auto s = copy_text(arena, w_attr(*pe, "val"));
                            if (!s) return std::unexpected(s.error());
                            out.alignment = *s;
                        } else if (pl == "tblW") {
                            uint32_t wv = 0;
                            if (parse_u32(w_attr(*pe, "w"), wv)) out.table_width_dxa = wv;
                        }
                    }
                }
            } else if (loc == "tblGrid") {
                out.has_tbl_grid = true;
                const unsigned gd = e->depth;
                for (;;) {
                    auto ge = pull.next();
                    if (!ge) return std::unexpected(ge.error());
                    if (ge->kind == Kind::Finished) break;
                    if (ge->kind == Kind::End && ge->depth == gd && is_word_ns(ge->ns()) && ge->local() == "tblGrid") {
                        break;
                    }
                    if (ge->kind == Kind::Start && ge->depth == gd + 1 && is_word_ns(ge->ns()) && ge->local() == "gridCol") {
                        uint32_t wv = kDefaultColWidthDxa;
                        (void)parse_u32(w_attr(*ge, "w"), wv);
                        if (!out.grid_cols_dxa.push(wv)) return std::unexpected(InternalError::BudgetExceeded);
                    }
                }
            } else if (loc == "tr") {
                const unsigned tr_depth = e->depth;
                if (!out.rows.push(ParsedRow(env))) return std::unexpected(InternalError::BudgetExceeded);
                auto& row = out.rows[out.rows.size() - 1];
                row.row_begin = off;
                row.tr_open_end = to_doc(e->bytes.data() + e->bytes.size());
                row.tr_open_tag = doc_xml.substr(row.row_begin, row.tr_open_end - row.row_begin);
                row.trpr_begin = row.tr_open_end;
                row.trpr_end = row.tr_open_end;
                for (;;) {
                    if (token.requested()) return std::unexpected(InternalError::Cancelled);
                    auto re = pull.next();
                    if (!re) return std::unexpected(re.error());
                    if (re->kind == Kind::Finished) break;
                    if (re->kind == Kind::End && re->depth == tr_depth && is_word_ns(re->ns()) && re->local() == "tr") {
                        row.row_end = to_doc(re->bytes.data() + re->bytes.size());
                        break;
                    }
                    if (re->kind != Kind::Start || re->depth != tr_depth + 1 || !is_word_ns(re->ns())) continue;
                    const Text rl = re->local();
                    if (rl == "trPr") {
                        const unsigned trpr_depth = re->depth;
                        const std::size_t trpr_start = to_doc(re->bytes.data());
                        Writer keep_trpr(env);
                        for (;;) {
                            auto tpe = pull.next();
                            if (!tpe) return std::unexpected(tpe.error());
                            if (tpe->kind == Kind::Finished) break;
                            if (tpe->kind == Kind::End && tpe->depth == trpr_depth && is_word_ns(tpe->ns()) && tpe->local() == "trPr") {
                                const std::size_t trpr_end = to_doc(tpe->bytes.data() + tpe->bytes.size());
                                if (trpr_end >= trpr_start) {
                                    row.raw_trpr_full = doc_xml.substr(trpr_start, trpr_end - trpr_start);
                                    row.trpr_begin = trpr_start;
                                    row.trpr_end = trpr_end;
                                }
                                break;
                            }
                            if (tpe->kind == Kind::Start && tpe->depth == trpr_depth + 1 && is_word_ns(tpe->ns())) {
                                const Text tpl = tpe->local();
                                if (tpl == "trHeight") {
                                    uint32_t hv = 0;
                                    if (parse_u32(w_attr(*tpe, "val"), hv)) row.height_dxa = hv;
                                    auto hr = copy_text(arena, w_attr(*tpe, "hRule"));
                                    if (!hr) return std::unexpected(hr.error());
                                    row.height_rule = *hr;
                                    auto skip = pull.opaque(*tpe);
                                    if (!skip) return std::unexpected(skip.error());
                                } else if (tpl == "tblHeader") {
                                    row.is_header = parse_word_on_off(w_attr(*tpe, "val"));
                                    auto skip = pull.opaque(*tpe);
                                    if (!skip) return std::unexpected(skip.error());
                                } else if (tpl == "gridBefore") {
                                    uint32_t gb = 0;
                                    if (parse_u32(w_attr(*tpe, "val"), gb)) row.grid_before = gb;
                                    auto opq = pull.opaque(*tpe);
                                    if (!opq) return std::unexpected(opq.error());
                                    keep_trpr << opq->bytes;
                                } else if (tpl == "gridAfter") {
                                    uint32_t ga = 0;
                                    if (parse_u32(w_attr(*tpe, "val"), ga)) row.grid_after = ga;
                                    auto opq = pull.opaque(*tpe);
                                    if (!opq) return std::unexpected(opq.error());
                                    keep_trpr << opq->bytes;
                                } else {
                                    auto opq = pull.opaque(*tpe);
                                    if (!opq) return std::unexpected(opq.error());
                                    keep_trpr << opq->bytes;
                                }
                            }
                        }
                        if (!keep_trpr.good()) return std::unexpected(InternalError::BudgetExceeded);
                        auto saved = copy_text(arena, keep_trpr.text());
                        if (!saved) return std::unexpected(saved.error());
                        row.raw_trpr_inner = *saved;
                    } else if (rl == "tc") {
                        const unsigned tc_depth = re->depth;
                        const std::size_t tc_begin = to_doc(re->bytes.data());
                        const std::size_t tc_open_end = to_doc(re->bytes.data() + re->bytes.size());
                        ParsedCell cell{};
                        cell.tc_begin = tc_begin;
                        cell.tc_open_end = tc_open_end;
                        cell.tc_open_tag = doc_xml.substr(tc_begin, tc_open_end - tc_begin);
                        cell.tcpr_begin = tc_open_end;
                        cell.tcpr_end = tc_open_end;
                        std::size_t body_start = tc_open_end;
                        std::size_t body_end = tc_open_end;
                        String text_acc(env.memory, Budget::staging);
                        bool in_t = false;
                        unsigned t_depth = 0;
                        bool first_para = true;
                        unsigned nested_tbl_depth = 0;

                        for (;;) {
                            auto ce = pull.next();
                            if (!ce) return std::unexpected(ce.error());
                            if (ce->kind == Kind::Finished) break;
                            if (ce->kind == Kind::End && ce->depth == tc_depth && is_word_ns(ce->ns()) && ce->local() == "tc") {
                                body_end = to_doc(ce->bytes.data());
                                cell.tc_end = to_doc(ce->bytes.data() + ce->bytes.size());
                                break;
                            }
                            if (ce->kind == Kind::Start && ce->depth == tc_depth + 1 && is_word_ns(ce->ns()) && ce->local() == "tcPr") {
                                const unsigned tcpr_depth = ce->depth;
                                const std::size_t tcpr_start = to_doc(ce->bytes.data());
                                Writer keep_tcpr(env);
                                for (;;) {
                                    auto cpe = pull.next();
                                    if (!cpe) return std::unexpected(cpe.error());
                                    if (cpe->kind == Kind::Finished) break;
                                    if (cpe->kind == Kind::End && cpe->depth == tcpr_depth && is_word_ns(cpe->ns()) && cpe->local() == "tcPr") {
                                        body_start = to_doc(cpe->bytes.data() + cpe->bytes.size());
                                        if (body_start >= tcpr_start) {
                                            cell.raw_tcpr_full = doc_xml.substr(tcpr_start, body_start - tcpr_start);
                                            cell.tcpr_begin = tcpr_start;
                                            cell.tcpr_end = body_start;
                                        }
                                        break;
                                    }
                                    if (cpe->kind == Kind::Start && cpe->depth == tcpr_depth + 1 && is_word_ns(cpe->ns())) {
                                        const Text cpl = cpe->local();
                                        if (cpl == "gridSpan") {
                                            uint32_t gs = 1;
                                            if (parse_u32(w_attr(*cpe, "val"), gs) && gs >= 1) cell.grid_span = gs;
                                            auto skip = pull.opaque(*cpe);
                                            if (!skip) return std::unexpected(skip.error());
                                        } else if (cpl == "vMerge") {
                                            const Text mv = w_attr(*cpe, "val");
                                            cell.v_merge = (mv == "restart") ? kVMergeRestart : kVMergeContinue;
                                            auto skip = pull.opaque(*cpe);
                                            if (!skip) return std::unexpected(skip.error());
                                        } else if (cpl == "hMerge") {
                                            cell.has_h_merge = true;
                                            auto opq = pull.opaque(*cpe);
                                            if (!opq) return std::unexpected(opq.error());
                                            keep_tcpr << opq->bytes;
                                        } else if (cpl == "tcW") {
                                            uint32_t wv = 0;
                                            if (parse_u32(w_attr(*cpe, "w"), wv)) {
                                                cell.width_dxa = wv;
                                                cell.has_width = true;
                                            }
                                            auto wt = copy_text(arena, w_attr(*cpe, "type"));
                                            if (!wt) return std::unexpected(wt.error());
                                            cell.width_type = *wt;
                                            auto skip = pull.opaque(*cpe);
                                            if (!skip) return std::unexpected(skip.error());
                                        } else if (cpl == "shd") {
                                            auto sh = copy_text(arena, w_attr(*cpe, "fill"));
                                            if (!sh) return std::unexpected(sh.error());
                                            cell.shading = *sh;
                                            auto skip = pull.opaque(*cpe);
                                            if (!skip) return std::unexpected(skip.error());
                                        } else if (cpl == "vAlign") {
                                            auto va = copy_text(arena, w_attr(*cpe, "val"));
                                            if (!va) return std::unexpected(va.error());
                                            cell.v_align = *va;
                                            auto skip = pull.opaque(*cpe);
                                            if (!skip) return std::unexpected(skip.error());
                                        } else {
                                            auto opq = pull.opaque(*cpe);
                                            if (!opq) return std::unexpected(opq.error());
                                            keep_tcpr << opq->bytes;
                                        }
                                    }
                                }
                                if (!keep_tcpr.good()) return std::unexpected(InternalError::BudgetExceeded);
                                auto saved = copy_text(arena, keep_tcpr.text());
                                if (!saved) return std::unexpected(saved.error());
                                cell.raw_tcpr_inner = *saved;
                                continue;
                            }
                            if (ce->kind == Kind::Start && is_word_ns(ce->ns()) && ce->local() == "tbl") {
                                cell.has_nested_table = true;
                                if (!nested_tbl_depth) nested_tbl_depth = ce->depth;
                                continue;
                            }
                            if (ce->kind == Kind::End && nested_tbl_depth && ce->depth == nested_tbl_depth &&
                                is_word_ns(ce->ns()) && ce->local() == "tbl") {
                                nested_tbl_depth = 0;
                                continue;
                            }
                            if (nested_tbl_depth) continue;
                            if (ce->kind == Kind::Start && ce->depth == tc_depth + 1 && is_word_ns(ce->ns()) && ce->local() == "p") {
                                if (!first_para && text_acc.size() > 0) {
                                    if (!text_acc.append("\n", 1)) return std::unexpected(InternalError::BudgetExceeded);
                                }
                                if (first_para) cell.first_paragraph = to_doc(ce->bytes.data());
                                first_para = false;
                            } else if (ce->kind == Kind::Start && is_word_ns(ce->ns()) && ce->local() == "t") {
                                in_t = true;
                                t_depth = ce->depth;
                            } else if (ce->kind == Kind::End && in_t && ce->depth == t_depth && is_word_ns(ce->ns()) && ce->local() == "t") {
                                in_t = false;
                            } else if (ce->kind == Kind::Text && in_t) {
                                if (auto ar = pull.append_text(*ce, text_acc); !ar) return ar;
                            }
                        }
                        if (body_end >= body_start) {
                            cell.cell_begin = body_start;
                            cell.cell_end = body_end;
                            cell.body_xml = doc_xml.substr(body_start, body_end - body_start);
                        }
                        auto copied_txt = copy_text(arena, text_acc.size() ? Text{text_acc.data(), text_acc.size()} : Text{});
                        if (!copied_txt) return std::unexpected(copied_txt.error());
                        cell.plain_text = *copied_txt;
                        if (!row.cells.push(cell)) return std::unexpected(InternalError::BudgetExceeded);
                    }
                }
            }
        }
    }
    return {};
}

auto parse_table_at(Environment& env, Text doc_xml, std::size_t tbl_start, std::size_t tbl_end,
                    SlabArena& arena, ParsedTable& out, Cancel token,
                    const BodyLayout* layout) noexcept -> Expected<void> {
    if (!layout) return parse_table_at_header(env, doc_xml, tbl_start, tbl_end, arena, out, token, nullptr);
    const TableSliceHeader hdr = slice_header(*layout);
    return parse_table_at_header(env, doc_xml, tbl_start, tbl_end, arena, out, token, &hdr);
}

auto scan_body_layout_into_cache(Environment& env, const PackageRoot* parts, Text doc_uri, Text doc_xml,
                                 Cancel token) noexcept -> Expected<WordTableLayoutCache*> {
    auto doc_idx = parts->find(doc_uri);
    if (!doc_idx) return std::unexpected(doc_idx.error());
    auto mem = env.memory.allocate(Budget::staging, sizeof(WordTableLayoutCache));
    if (!mem) return std::unexpected(mem.error());
    auto* c = std::construct_at(static_cast<WordTableLayoutCache*>(*mem), env.memory);
    auto uri_copy = copy_text(c->arena, doc_uri);
    if (!uri_copy) {
        destroy_word_table_cache(env.memory, c);
        return std::unexpected(uri_copy.error());
    }
    c->part_count = parts->items.size();
    if (auto ri = parts->find("_rels/.rels"); ri) {
        c->has_root_rels = true;
        c->root_rels_idx = *ri;
        c->root_rels_gen = parts->items[*ri].generation;
    }
    c->doc_idx = *doc_idx;
    c->doc_gen = parts->items[*doc_idx].generation;
    c->doc_xml_size = doc_xml.size();
    c->doc_uri = *uri_copy;

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = token}); !r) {
        destroy_word_table_cache(env.memory, c);
        return std::unexpected(r.error());
    }
    const char* const base = doc_xml.data();
    bool found_body = false;
    bool in_body = false;
    unsigned body_depth = 0;
    uint32_t child_ord = 0;
    uint32_t tbl_idx = 0;
    bool in_tbl = false;
    unsigned tbl_depth = 0;
    BodyTableSpan cur_tbl{};
    Text root_tag{};
    Text body_tag{};

    for (;;) {
        if (token.requested()) {
            destroy_word_table_cache(env.memory, c);
            return std::unexpected(InternalError::Cancelled);
        }
        auto e = pull.next();
        if (!e) {
            destroy_word_table_cache(env.memory, c);
            return std::unexpected(e.error());
        }
        if (e->kind == Kind::Finished) break;

        if (!in_body) {
            if (e->kind == Kind::Start && e->depth == 1) {
                c->header.root_open_begin = static_cast<std::size_t>(e->bytes.data() - base);
                c->header.root_open_end = c->header.root_open_begin + e->bytes.size();
                c->header.root_empty_tag = e->bytes.size() >= 2 && e->bytes.ends_with("/>");
                Text rq = e->bytes.substr(1);
                root_tag = rq.substr(0, rq.find_first_of(" \r\n\t/>"));
            }
            if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "body") {
                if (auto r = c->ids.read_retired(*e); !r) {
                    destroy_word_table_cache(env.memory, c);
                    return std::unexpected(r.error());
                }
                found_body = true;
                in_body = true;
                body_depth = e->depth;
                c->header.body_open_begin = static_cast<std::size_t>(e->bytes.data() - base);
                c->header.body_open_end = c->header.body_open_begin + e->bytes.size();
                c->header.body_empty_tag = e->bytes.size() >= 2 && e->bytes.ends_with("/>");
                Text bq = e->bytes.substr(1);
                body_tag = bq.substr(0, bq.find_first_of(" \r\n\t/>"));
            }
            continue;
        }

        if (e->kind == Kind::End && e->depth == body_depth && is_word_ns(e->ns()) && e->local() == "body") {
            break;
        }

        if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "p") {
            if (auto r = c->ids.observe(*e, e->bytes.data() - base); !r) {
                destroy_word_table_cache(env.memory, c);
                return std::unexpected(r.error());
            }
        }
        if (in_tbl) {
            if (e->kind == Kind::End && e->depth == tbl_depth && is_word_ns(e->ns()) && e->local() == "tbl") {
                cur_tbl.end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                if (!c->tables.push(cur_tbl)) {
                    destroy_word_table_cache(env.memory, c);
                    return std::unexpected(InternalError::BudgetExceeded);
                }
                in_tbl = false;
            }
            continue;
        }
        if (e->kind == Kind::Start && e->depth == body_depth + 1 && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "sectPr") continue;
            ++child_ord;
            if (loc == "tbl") {
                in_tbl = true;
                tbl_depth = e->depth;
                cur_tbl = BodyTableSpan{};
                cur_tbl.table_index = tbl_idx++;
                cur_tbl.block_ord = child_ord;
                cur_tbl.start_byte = static_cast<std::size_t>(e->bytes.data() - base);
            }
        }
    }
    if (!found_body) {
        destroy_word_table_cache(env.memory, c);
        return std::unexpected(InternalError::InvalidXml);
    }
    if (auto r = c->ids.finish(); !r) {
        destroy_word_table_cache(env.memory, c);
        return std::unexpected(r.error());
    }
    auto root_copy = copy_text(c->arena, root_tag);
    auto body_copy = copy_text(c->arena, body_tag);
    if (!root_copy || !body_copy) {
        destroy_word_table_cache(env.memory, c);
        return std::unexpected(InternalError::BudgetExceeded);
    }
    c->header.root_tag = *root_copy;
    c->header.body_tag = *body_copy;
    return c;
}

uint32_t logical_col_count(const ParsedTable& tbl) noexcept {
    uint32_t cols = static_cast<uint32_t>(tbl.grid_cols_dxa.size());
    for (std::size_t r = 0; r < tbl.rows.size(); ++r) {
        uint32_t row_cols = tbl.rows[r].grid_before + tbl.rows[r].grid_after;
        for (std::size_t c = 0; c < tbl.rows[r].cells.size(); ++c) {
            row_cols += tbl.rows[r].cells[c].grid_span ? tbl.rows[r].cells[c].grid_span : 1u;
        }
        if (row_cols > cols) cols = row_cols;
    }
    return cols;
}

auto write_paragraph(Writer& w, Text text, opc::ParagraphIds& ids, SlabArena& arena,
                     WordTag wt, const ParsedCell* original) noexcept -> Expected<void> {
    // Retain the cell's paragraph identities in order when replacing its
    // lines. Inserted lines need fresh identities even when they are empty.
    auto entries = original && original->first_paragraph
        ? ids.range(original->first_paragraph, original->cell_end) : std::span<opc::ParagraphIds::Entry>{};
    const auto depth = entries.empty() ? 0u : entries.front().depth;
    // Split on '\n' into multiple <w:p> paragraphs so multi-line cell text roundtrips cleanly.
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const auto nl = text.find('\n', pos);
        const Text line = (nl == Text::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        wt.open(w, "p");
        while (!entries.empty() && entries.front().depth != depth) entries = entries.subspan(1);
        auto* entry = entries.empty() ? nullptr : entries.data();
        if (entry && !entry->stable_uid()) return word::conflict;
        if (entry && entry->native) {
            word::write_new_id(w, wt.pfx, Text(entry->spelling.data(), entry->spelling.size()));
        } else {
            auto id = entry ? opc::ParagraphIds::format(arena, entry->value) : ids.allocate(arena);
            if (!id) return std::unexpected(id.error());
            word::write_new_id(w, wt.pfx, *id);
        }
        if (entry) {
            entry->retained = true;
            entries = entries.subspan(1);
        }
        w << ">";
        if (!line.empty()) {
            wt.open(w, "r");
            w << ">";
            wt.open(w, "t");
            if (preserve_space(line)) w << " xml:space=\"preserve\">";
            else w << ">";
            w.escape(line);
            wt.close(w, "t");
            wt.close(w, "r");
        }
        wt.close(w, "p");
        if (nl == Text::npos) break;
        pos = nl + 1;
    }
    return {};
}

void write_tcpr(Writer& w, const ParsedCell& cell, WordTag wt) noexcept {
    if (!cell.dirty_tcpr && !cell.raw_tcpr_full.empty()) {
        w << cell.raw_tcpr_full;
        return;
    }
    const bool has_any = cell.has_width || cell.grid_span > 1 || cell.v_merge != kVMergeNone ||
                         !cell.shading.empty() || !cell.v_align.empty() || !cell.raw_tcpr_inner.empty();
    if (!has_any) return;
    wt.open(w, "tcPr");
    w << ">";
    if (cell.has_width && (cell.width_dxa > 0 || cell.width_type == "auto")) {
        wt.open(w, "tcW");
        wt.attr(w, "w");
        w << cell.width_dxa << "\"";
        wt.attr(w, "type");
        write_attr_escaped(w, cell.width_type.empty() ? Text("dxa") : cell.width_type);
        w << "\"/>";
    }
    if (cell.grid_span > 1) {
        wt.open(w, "gridSpan");
        wt.attr(w, "val");
        w << cell.grid_span << "\"/>";
    }
    if (cell.v_merge == kVMergeRestart) {
        wt.open(w, "vMerge");
        wt.attr(w, "val");
        w << "restart\"/>";
    } else if (cell.v_merge == kVMergeContinue) {
        wt.open(w, "vMerge");
        w << "/>";
    }
    if (!cell.raw_tcpr_inner.empty()) {
        w << cell.raw_tcpr_inner;
    }
    if (!cell.shading.empty()) {
        wt.open(w, "shd");
        wt.attr(w, "val");
        w << "clear\"";
        wt.attr(w, "color");
        w << "auto\"";
        wt.attr(w, "fill");
        write_attr_escaped(w, cell.shading);
        w << "\"/>";
    }
    if (!cell.v_align.empty()) {
        wt.open(w, "vAlign");
        wt.attr(w, "val");
        write_attr_escaped(w, cell.v_align);
        w << "\"/>";
    }
    wt.close(w, "tcPr");
}

void write_trpr(Writer& w, const ParsedRow& row, WordTag wt) noexcept {
    if (!row.dirty_trpr && !row.raw_trpr_full.empty()) {
        w << row.raw_trpr_full;
        return;
    }
    const bool has_any = !row.raw_trpr_inner.empty() || row.height_dxa > 0 || row.is_header;
    if (!has_any) return;
    wt.open(w, "trPr");
    w << ">";
    if (!row.raw_trpr_inner.empty()) w << row.raw_trpr_inner;
    if (row.height_dxa > 0) {
        wt.open(w, "trHeight");
        wt.attr(w, "val");
        w << row.height_dxa << "\"";
        if (!row.height_rule.empty()) {
            wt.attr(w, "hRule");
            write_attr_escaped(w, row.height_rule);
            w << "\"";
        }
        w << "/>";
    }
    if (row.is_header) {
        wt.open(w, "tblHeader");
        w << "/>";
    }
    wt.close(w, "trPr");
}

auto serialize_table(Writer& w, const ParsedTable& tbl, opc::ParagraphIds& ids,
                     SlabArena& arena) noexcept -> Expected<void> {
    const WordTag wt = make_word_tag(tbl.word_prefix);
    if (tbl.tbl_open_tag.empty()) {
        wt.open(w, "tbl");
        if (wt.pfx.empty()) w << R"( xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main")";
        w << ">";
    } else if (wt.pfx.empty() && tbl.tbl_open_tag.find("xmlns:w=") == Text::npos && tbl.tbl_open_tag.ends_with(">")) {
        const std::size_t split = tbl.tbl_open_tag.size() - 1;
        w << tbl.tbl_open_tag.substr(0, split)
          << R"( xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)";
    } else {
        w << tbl.tbl_open_tag;
    }
    if (!tbl.raw_tblpr.empty()) w << tbl.raw_tblpr;
    if (tbl.has_tbl_grid || tbl.grid_cols_dxa.size() > 0) {
        wt.open(w, "tblGrid");
        w << ">";
        for (std::size_t i = 0; i < tbl.grid_cols_dxa.size(); ++i) {
            wt.open(w, "gridCol");
            wt.attr(w, "w");
            w << tbl.grid_cols_dxa[i] << "\"/>";
        }
        wt.close(w, "tblGrid");
    }
    for (std::size_t r = 0; r < tbl.rows.size(); ++r) {
        const auto& row = tbl.rows[r];
        if (!row.tr_open_tag.empty()) w << row.tr_open_tag;
        else { wt.open(w, "tr"); w << ">"; }
        write_trpr(w, row, wt);
        for (std::size_t c = 0; c < row.cells.size(); ++c) {
            const auto& cell = row.cells[c];
            if (!cell.tc_open_tag.empty()) w << cell.tc_open_tag;
            else { wt.open(w, "tc"); w << ">"; }
            write_tcpr(w, cell, wt);
            if (!cell.dirty_body && !cell.body_xml.empty()) {
                for (auto& e : ids.range(cell.cell_begin, cell.cell_end)) e.retained = true;
                w << cell.body_xml;
            } else {
                if (auto rc = write_paragraph(w, cell.plain_text, ids, arena, wt, &cell); !rc) return rc;
            }
            wt.close(w, "tc");
        }
        wt.close(w, "tr");
    }
    wt.close(w, "tbl");
    return {};
}

auto splice_and_commit(Document& doc, HybridTxEngine* writer, Text doc_uri, Text doc_xml,
                       std::size_t replace_start, std::size_t replace_end, Text replacement,
                       Text removed) noexcept -> Expected<void> {
    Writer out(doc.env);
    out.reserve(doc_xml.size() - (replace_end - replace_start) + replacement.size() + 64);
    uint32_t pos = 0;
    if (auto r = word::write_retired(doc, doc_xml, removed, out, pos); !r) return r;
    out << doc_xml.substr(pos, replace_start - pos);
    out << replacement;
    out << doc_xml.substr(replace_end);
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    return doc.write_xml(writer, doc_uri, out.text(), doc.cancel);
}

auto replace_table(Document& doc, HybridTxEngine* writer, Text uri, Text xml, const BodyTableSpan& span,
                   const ParsedTable& table, opc::ParagraphIds& ids, SlabArena& arena) noexcept -> Expected<void> {
    Writer out(doc.env), removed(doc.env);
    out.reserve(span.end_byte - span.start_byte + 256);
    if (auto r = serialize_table(out, table, ids, arena); !r) return r;
    for (auto& e : ids.range(span.start_byte, span.end_byte)) {
        if (e.retained || !e.stable_uid()) continue;
        auto id = opc::ParagraphIds::format(arena, e.value);
        if (!id) return std::unexpected(id.error());
        if (!removed.text().empty()) removed << " ";
        removed << *id;
    }
    if (!out.good() || !removed.good()) return word::budget;
    return splice_and_commit(doc, writer, uri, xml, span.start_byte, span.end_byte, out.text(), removed.text());
}

// Splice only modified trPr/tcPr/body ranges directly against doc_xml so every
// untouched row, cell, custom attribute, extension node, and paragraph ID stays verbatim.
auto patch_table_in_place(Document& doc, HybridTxEngine* writer, Text uri, Text doc_xml,
                          const ParsedTable& table, opc::ParagraphIds& ids,
                          SlabArena& arena) noexcept -> Expected<void> {
    const WordTag wt = make_word_tag(table.word_prefix);
    // Paragraph retirement must precede the table. Keep offsets, not views,
    // into one growing buffer until all retired identities are known.
    struct Patch { std::size_t begin, end, offset, size; };
    Vec<Patch> patches(doc.env.memory, Budget::staging);
    Writer removed(doc.env), pw(doc.env);
    pw.reserve(std::min<std::size_t>(4096, doc_xml.size()));
    std::size_t offset = 0, retained = doc_xml.size();
    auto keep_patch = [&](std::size_t begin, std::size_t end) noexcept -> Expected<void> {
        if (end - begin > retained) return word::conflict;
        retained -= end - begin;
        if (!pw.good() || !patches.push({begin, end, offset, pw.size() - offset})) return word::budget;
        offset = pw.size();
        return {};
    };
    for (std::size_t r = 0; r < table.rows.size(); ++r) {
        const auto& row = table.rows[r];
        if (row.dirty_trpr) {
            if (row.trpr_end < row.trpr_begin || row.trpr_end > doc_xml.size()) return std::unexpected(InternalError::InvalidXml);
            write_trpr(pw, row, wt);
            if (auto res = keep_patch(row.trpr_begin, row.trpr_end); !res) return res;
        }
        for (std::size_t c = 0; c < row.cells.size(); ++c) {
            const auto& cell = row.cells[c];
            if (cell.dirty_tcpr) {
                if (cell.tcpr_end < cell.tcpr_begin || cell.tcpr_end > doc_xml.size()) return std::unexpected(InternalError::InvalidXml);
                write_tcpr(pw, cell, wt);
                if (auto res = keep_patch(cell.tcpr_begin, cell.tcpr_end); !res) return res;
            }
            if (cell.dirty_body) {
                if (cell.cell_end < cell.cell_begin || cell.cell_end > doc_xml.size()) return std::unexpected(InternalError::InvalidXml);
                if (auto rc = write_paragraph(pw, cell.plain_text, ids, arena, wt, &cell); !rc) return rc;
                for (auto& e : ids.range(cell.cell_begin, cell.cell_end)) {
                    if (e.retained || !e.stable_uid()) continue;
                    auto id = opc::ParagraphIds::format(arena, e.value);
                    if (!id) return std::unexpected(id.error());
                    if (!removed.text().empty()) removed << " ";
                    removed << *id;
                }
                if (auto res = keep_patch(cell.cell_begin, cell.cell_end); !res) return res;
            }
        }
    }
    if (!removed.good()) return word::budget;
    if (patches.size() == 0) return {};
    Writer out(doc.env);
    if (pw.size() > SIZE_MAX - retained || removed.size() > SIZE_MAX - retained - pw.size()) return word::budget;
    out.reserve(retained + pw.size() + removed.size());
    uint32_t pos = 0;
    if (auto r = word::write_retired(doc, doc_xml, removed.text(), out, pos); !r) return r;
    std::size_t cursor = pos;
    for (std::size_t i = 0; i < patches.size(); ++i) {
        if (patches[i].begin < cursor || patches[i].end < patches[i].begin || patches[i].end > doc_xml.size()) {
            return std::unexpected(InternalError::Conflict);
        }
        out << doc_xml.substr(cursor, patches[i].begin - cursor);
        out << pw.text().substr(patches[i].offset, patches[i].size);
        cursor = patches[i].end;
    }
    out << doc_xml.substr(cursor);
    if (!out.good()) return word::budget;
    // Release the patch bytes before validation and writing the new part.
    pw = Writer(doc.env);
    return doc.write_xml(writer, uri, out.text(), doc.cancel);
}

void write_borders_xml(Writer& w, Text borders_spec) noexcept {
    if (borders_spec.empty() || eq_ascii(borders_spec, "none")) {
        w << "<w:tblBorders>"
          << "<w:top w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "<w:left w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "<w:bottom w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "<w:right w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "<w:insideH w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "<w:insideV w:val=\"none\" w:sz=\"0\" w:space=\"0\" w:color=\"auto\"/>"
          << "</w:tblBorders>";
        return;
    }
    Text val = "single";
    if (eq_ascii(borders_spec, "double")) val = "double";
    else if (eq_ascii(borders_spec, "dashed")) val = "dashed";
    else if (eq_ascii(borders_spec, "dotted")) val = "dotted";
    w << "<w:tblBorders>"
      << "<w:top w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "<w:left w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "<w:bottom w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "<w:right w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "<w:insideH w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "<w:insideV w:val=\"" << val << "\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
      << "</w:tblBorders>";
}

} // namespace ox::word_table
