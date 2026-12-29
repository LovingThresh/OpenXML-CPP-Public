/**
 * @file RenderView.cpp
 * @brief Project Word layout, tables and windowed paragraph text.
 */

#include "RenderStyles.hpp"

#if OPENXML_ENABLE_WORD

namespace ox::word_render {

// Extract border color from tcPr/tcBorders (first colored edge).
bool parse_tc_border_color(const word::Xml& x, uint32_t tcpr, const ThemeData& theme,
                           bool use_theme, uint32_t& out_rgba) noexcept {
    if (tcpr == word::none) return false;
    uint32_t borders = x.child(tcpr, "tcBorders");
    if (borders == word::none) return false;
    for (uint32_t i = borders + 1; i < x[borders].next; i = x[i].next) {
        if (!word::word_ns(x[i].ns)) continue;
        Text val = x.w(i, "val");
        if (val == "none" || val == "nil") continue;
        if (resolve_color(theme, use_theme, x.w(i, "color"), x.w(i, "themeColor"),
                          x.w(i, "themeTint"), x.w(i, "themeShade"), out_rgba)) {
            return true;
        }
    }
    return false;
}

// Helper: extract paragraph plain text (skipping del/moveFrom/mc:Choice).
void collect_para_plain(const word::Xml& x, uint32_t p_idx, String& buf) noexcept {
    for (uint32_t i = p_idx + 1; i < x[p_idx].next; ++i) {
        const auto& e = x[i];
        if (e.is("pPr") || e.is("rPr") || e.is("del") || e.is("moveFrom") ||
            e.is("txbxContent") || (e.ns == word::compatibility && e.name == "Choice")) {
            i = e.next - 1;
            continue;
        }
        if (e.is("t")) str_append(buf, x.text(i));
        else if (e.is("tab")) str_push(buf, '\t');
        else if (e.is("br") || e.is("cr")) str_push(buf, '\n');
    }
}

bool is_word_local(const opc::Event& e, Text local) noexcept {
    return word::word_ns(e.ns()) && e.local() == local;
}

Text word_vocab(Text name) noexcept {
    constexpr Text xml_ns = "http://www.w3.org/XML/1998/namespace";
    for (Text ns : {word::transitional, word::strict, word::word14, opc::ParagraphIds::identity_ns,
                    word::word15, word::word16cid, word::word16cex, word::doc_tasks,
                    word::wp, word::wp_strict, word::wps, word::vml, word::rels,
                    word::office, word::strict_office, xml_ns, word::custom, word::custom_strict,
                    word::content_types, word::drawing, word::strict_drawing, word::wpg,
                    word::pic, word::strict_pic, word::svg, word::compatibility,
                    word::math, word::strict_math}) {
        if (name == ns) return ns;
    }
    return name.empty() ? Text{} : Text("other");
}

// Stream-parse document XML for a windowed project_word_text query without numbering
// or section filtering. Subtrees of paragraphs outside [start_b, start_b + max_b)
// are skipped without allocating child nodes, attributes, or decoded text.
auto parse_word_text_window(const Document& doc, SlabArena& arena, Text data,
                            uint32_t start_b, uint32_t max_b, bool include_table_paragraphs,
                            word::Xml& x, uint32_t& skipped_after, uint32_t& pre_window_sections,
                            Cancel token) noexcept -> Expected<void> {
    skipped_after = 0;
    pre_window_sections = 0;
    x.bytes = data;
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, data, {.cancel = token}); !r) return r;

    uint32_t parent = word::none;
    uint32_t xml_depth = 0;
    uint32_t skip_until_depth = 0; // non-zero when ignoring descendants of a skipped element
    uint32_t skip_kind = 0;        // 1 = mc:Choice, 2 = skipped <w:p> (already pushed skeleton or dropped)
    uint32_t skip_ppr_depth = 0;   // tracks direct <w:pPr> inside a pre-window body <w:p> for sectPr counting
    uint32_t tbl_depth = 0;
    uint32_t tbl_depths[16]{};
    uint32_t p_idx = 0;
    uint32_t capture_end = (max_b > UINT32_MAX - start_b) ? UINT32_MAX : (start_b + max_b);
    bool in_window_para = false;
    uint32_t window_para_depth = 0;

    auto push_node = [&](const opc::Event& e, bool with_attrs) noexcept -> Expected<uint32_t> {
        const auto pos = static_cast<uint32_t>(e.bytes.data() - data.data());
        const auto end = pos + static_cast<uint32_t>(e.bytes.size());
        word::Element n{};
        n.begin = pos;
        n.open = end;
        n.parent = parent;
        n.ns = word_vocab(e.ns());
        Text qname = e.bytes.substr(1);
        qname = qname.substr(0, qname.find_first_of(" \r\n\t/>"));
        n.name = qname.substr(qname.rfind(':') + 1);
        n.offset = static_cast<uint32_t>(x.decoded.size());
        n.attr = static_cast<uint32_t>(x.attrs.size());
        if (with_attrs) {
            for (auto [k, v] : e.attributes) {
                auto sep = k.rfind('\x1f');
                auto key = word::copy(arena, k.substr(sep + 1));
                auto value = word::copy(arena, v);
                if (!key || !value || !x.attrs.push({sep == Text::npos ? Text{} : word_vocab(k.substr(0, sep)), *key, *value}))
                    return word::budget;
                ++n.count;
            }
        }
        const uint32_t idx = static_cast<uint32_t>(x.nodes.size());
        if (!x.nodes.push(n)) return word::budget;
        return idx;
    };

    using Kind = opc::Event::Kind;
    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;

        if (e->kind == Kind::Text) {
            if (in_window_para && parent != word::none &&
                (x.nodes[parent].is("t") || x.nodes[parent].is("instrText") ||
                 ((x.nodes[parent].ns == word::math || x.nodes[parent].ns == word::strict_math) &&
                  x.nodes[parent].name == "t"))) {
                if (auto r = pull.append_text(*e, x.decoded); !r) return r;
                x.nodes[parent].length = static_cast<uint32_t>(x.decoded.size()) - x.nodes[parent].offset;
            }
            continue;
        }

        if (e->kind == Kind::Start) {
            ++xml_depth;
            if (skip_until_depth != 0) {
                if (skip_kind == 3 && tbl_depth == 0) {
                    if (skip_ppr_depth == 0 && xml_depth == skip_until_depth + 1 && is_word_local(*e, "pPr")) {
                        skip_ppr_depth = xml_depth;
                    } else if (skip_ppr_depth != 0 && xml_depth == skip_ppr_depth + 1 && is_word_local(*e, "sectPr")) {
                        ++pre_window_sections;
                    }
                }
                continue;
            }

            if (in_window_para) {
                auto idx = push_node(*e, true);
                if (!idx) return std::unexpected(idx.error());
                parent = *idx;
                continue;
            }

            if (e->ns() == word::compatibility && e->local() == "Choice") {
                skip_until_depth = xml_depth;
                skip_kind = 1;
                continue;
            }

            if (is_word_local(*e, "p")) {
                const bool in_table = tbl_depth > 0;
                if (!include_table_paragraphs && in_table) {
                    skip_until_depth = xml_depth;
                    skip_kind = 2;
                    continue;
                }
                if (p_idx >= start_b && p_idx < capture_end) {
                    auto idx = push_node(*e, true);
                    if (!idx) return std::unexpected(idx.error());
                    parent = *idx;
                    in_window_para = true;
                    window_para_depth = xml_depth;
                } else if (p_idx >= capture_end) {
                    ++skipped_after;
                    skip_until_depth = xml_depth;
                    skip_kind = 2;
                } else {
                    // Push a single bare skeleton <w:p> node so table context and p_idx stay exact.
                    auto idx = push_node(*e, false);
                    if (!idx) return std::unexpected(idx.error());
                    parent = *idx;
                    skip_until_depth = xml_depth;
                    skip_kind = 3;
                }
                ++p_idx;
                continue;
            }

            if (is_word_local(*e, "tbl") && tbl_depth < 16) {
                tbl_depths[tbl_depth++] = xml_depth;
            }
            // Keep document/body/table wrapper nodes (with attrs only where needed).
            const bool need_attrs = (xml_depth == 1) || is_word_local(*e, "gridSpan") ||
                                    is_word_local(*e, "tblStyle");
            auto idx = push_node(*e, need_attrs);
            if (!idx) return std::unexpected(idx.error());
            parent = *idx;
            continue;
        }

        // Kind::End
        const auto pos = static_cast<uint32_t>(e->bytes.data() - data.data());
        const auto end = pos + static_cast<uint32_t>(e->bytes.size());
        if (skip_until_depth != 0) {
            if (skip_ppr_depth != 0 && xml_depth == skip_ppr_depth) {
                skip_ppr_depth = 0;
            }
            if (xml_depth == skip_until_depth) {
                if (skip_kind == 3 && parent != word::none) {
                    auto& n = x.nodes[parent];
                    n.close = pos;
                    n.end = end;
                    n.next = static_cast<uint32_t>(x.nodes.size());
                    parent = n.parent;
                }
                skip_until_depth = 0;
                skip_kind = 0;
                skip_ppr_depth = 0;
            }
            --xml_depth;
            continue;
        }
        if (parent == word::none) return word::bad_xml;
        auto& n = x.nodes[parent];
        n.close = pos;
        n.end = end;
        n.next = static_cast<uint32_t>(x.nodes.size());
        parent = n.parent;
        if (in_window_para && xml_depth == window_para_depth) {
            in_window_para = false;
        } else if (!in_window_para && tbl_depth > 0 && xml_depth == tbl_depths[tbl_depth - 1]) {
            --tbl_depth;
        }
        --xml_depth;
    }
    if (!x.nodes.size() || parent != word::none) return word::bad_xml;
    return {};
}

} // namespace ox::word_render

namespace ox {

// ===========================================================================
// View 3: Layout
// ===========================================================================
auto Document::project_word_layout(const WordRenderQuerySpec& spec, WordRenderLayoutData& out,
                                   Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    word::Sections secs(*this, out.arena);
    if (auto r = secs.load(); !r) return r;
    out.section_count = static_cast<uint32_t>(secs.items.size());
    if (spec.has_section_index && spec.section_index0 >= out.section_count) return word::stale;

    const auto& x = secs.story.xml;
    // Read settings & theme.
    if (auto st = word::relationship(*this, out.arena, secs.story.uri, "settings"); st && !st->empty()) {
        if (auto sb = part(*st, token); sb) {
            word::Xml sx(*this, out.arena);
            if (sx.parse(sb->text())) {
                out.even_odd_headers = word::on(sx, sx.child(0, "evenAndOddHeaders")) ? 1u : 0u;
                out.track_revisions = word::on(sx, sx.child(0, "trackRevisions")) ? 1u : 0u;
                uint32_t dts = 0;
                if (word::number(sx.w(sx.child(0, "defaultTabStop")), dts))
                    out.default_tab_stop_pt100 = dxa_to_pt100(static_cast<int32_t>(dts));
                uint32_t zm = 0;
                if (word::number(sx.w(sx.child(0, "zoom"), "percent"), zm) && zm > 0)
                    out.zoom_pct100k = static_cast<int32_t>(zm * 1000u);
            }
        }
    }
    if (spec.include_theme) {
        ThemeData theme{};
        if (auto r = load_theme(*this, out.arena, secs.story.uri, theme, token); !r) return r;
        out.theme_name = theme.name;
        out.theme_uri = theme.uri;
    }

    // Count top-level paragraphs and tables and map them to sections.
    Vec<uint32_t> sec_first(env.memory, Budget::staging);
    Vec<uint32_t> sec_count(env.memory, Budget::staging);
    for (uint32_t s = 0; s < out.section_count; ++s) {
        if (!sec_first.push(0u) || !sec_count.push(0u)) return word::budget;
    }
    uint32_t cur_sec = 0, block_idx = 0;
    for (uint32_t i = secs.story.body + 1; i < x[secs.story.body].next; i = x[i].next) {
        if (x[i].is("p") || x[i].is("tbl")) {
            if (sec_count[cur_sec] == 0) sec_first[cur_sec] = block_idx;
            sec_count[cur_sec] += 1u;
            if (x[i].is("p")) ++out.paragraph_count;
            else ++out.table_count;
            ++block_idx;
            if (x[i].is("p") && x.child(x.child(i, "pPr"), "sectPr") != word::none && cur_sec + 1 < out.section_count) {
                ++cur_sec;
            }
        }
    }

    Vec<RelEntry> rels(env.memory, Budget::staging);
    if (spec.include_headers_footers) {
        if (auto r = load_part_rels(*this, out.arena, secs.story.uri, rels, token); !r) return r;
    }

    for (uint32_t s = 0; s < out.section_count; ++s) {
        if (spec.has_section_index && s != spec.section_index0) continue;
        WordRenderSectionData sd{};
        sd.section_index = s;
        sd.first_block_index = sec_first[s];
        sd.block_count = sec_count[s];
        uint32_t node = secs.items[s].node;
        auto child = [&](Text nm) { return node == word::none ? word::none : x.child(node, nm); };

        sd.break_type = x.w(child("type"));
        sd.v_align = x.w(child("vAlign"));
        sd.doc_grid_type = x.w(child("docGrid"), "type");
        int64_t w_dxa = 11906, h_dxa = 16838;
        parse_i64_exact(x.w(child("pgSz"), "w"), w_dxa);
        parse_i64_exact(x.w(child("pgSz"), "h"), h_dxa);
        Text orient = x.w(child("pgSz"), "orient");
        sd.landscape = (word::equal(orient, "landscape") || (orient.empty() && w_dxa > h_dxa)) ? 1u : 0u;
        sd.page_width_emu = dxa_to_emu(w_dxa);
        sd.page_height_emu = dxa_to_emu(h_dxa);

        uint32_t pgmar = child("pgMar");
        sd.has_margins = pgmar != word::none ? 1u : 0u;
        int64_t m[7] = {1440, 1440, 1440, 1440, 720, 720, 0};
        if (pgmar != word::none) {
            for (unsigned j = 0; j < 7; ++j) parse_i64_exact(x.w(pgmar, word::margin_names[j]), m[j]);
        }
        sd.margin_top_emu = dxa_to_emu(m[0]);
        sd.margin_right_emu = dxa_to_emu(m[1]);
        sd.margin_bottom_emu = dxa_to_emu(m[2]);
        sd.margin_left_emu = dxa_to_emu(m[3]);
        sd.margin_header_emu = dxa_to_emu(m[4]);
        sd.margin_footer_emu = dxa_to_emu(m[5]);
        sd.margin_gutter_emu = dxa_to_emu(m[6]);

        uint32_t cols = child("cols");
        if (cols != word::none) {
            parse_u32_exact(x.w(cols, "num"), sd.column_count);
            int64_t sp = 720;
            parse_i64_exact(x.w(cols, "space"), sp);
            sd.column_space_emu = dxa_to_emu(sp);
        }
        sd.different_first_page = word::on(x, child("titlePg")) ? 1u : 0u;
        sd.has_page_num_start = parse_u32_exact(x.w(child("pgNumType"), "start"), sd.page_num_start) ? 1u : 0u;
        int32_t pitch = 0;
        if (parse_i32_exact(x.w(child("docGrid"), "linePitch"), pitch)) sd.doc_grid_pitch_pt100 = dxa_to_pt100(pitch);

        sd.first_story_ref = static_cast<uint32_t>(out.header_footer_refs.size());
        uint32_t ref_cnt = 0;
        if (spec.include_headers_footers) {
            for (uint32_t slot = 0; slot < 6; ++slot) {
                Text direct_id = secs.items[s].ids[slot];
                Text eff_id = secs.effective(s, slot);
                if (eff_id.empty()) continue;
                const RelEntry* re = find_rel_by_id(rels, eff_id);
                WordRenderHeaderFooterRefData hr{};
                hr.rel_id = eff_id;
                hr.section_index = s;
                hr.slot = slot;
                hr.present = 1u;
                hr.inherited = direct_id.empty() ? 1u : 0u;
                if (re && !re->external && !re->uri.empty()) {
                    hr.part_uri = re->uri;
                    if (auto pb = part(re->uri, token); pb) {
                        Text px = pb->text();
                        hr.text = extract_plain_story_text(*this, out.arena, px, token);
                        hr.has_page_field = contains_field_name(px, "PAGE") ? 1u : 0u;
                        hr.has_numpages_field = contains_field_name(px, "NUMPAGES") ? 1u : 0u;
                    }
                }
                if (!out.header_footer_refs.push(hr)) return word::budget;
                ++ref_cnt;
            }
        }
        sd.story_ref_count = ref_cnt;
        if (!out.sections.push(sd)) return word::budget;
    }
    return {};
}

// ===========================================================================
// View 4: Tables
// ===========================================================================
auto Document::project_word_tables(const WordRenderQuerySpec& spec, WordRenderTablesData& out,
                                   Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    Text target_uri{};
    uint32_t target_scope = kScopeBody;
    if (auto r = resolve_part_target(*this, out.arena, spec, target_uri, target_scope, token); !r) return r;
    auto blob = part(target_uri, token);
    if (!blob) return std::unexpected(blob.error());

    ThemeData theme{};
    init_default_theme(theme);
    if (spec.include_theme) {
        if (auto r = load_theme(*this, out.arena, target_uri, theme, token); !r) return r;
    }

    word::Xml x(*this, out.arena);
    if (auto r = x.parse(blob->text()); !r) return r;

    uint32_t root = (target_scope == kScopeBody) ? x.child(0, "body") : 0u;
    if (root == word::none) return {};

    // Track section index & nesting stack for tables.
    struct TblFrame { uint32_t tbl_index; uint32_t end_node; };
    TblFrame stack[16]{};
    uint32_t top = 0;
    uint32_t cur_sec = 0;
    uint32_t para_ordinal = 0;

    for (uint32_t i = root + 1; i < x[root].next; ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        while (top > 0 && i >= stack[top - 1].end_node) --top;
        if (x[i].is("p")) {
            if (target_scope == kScopeBody && top == 0 && x.child(x.child(i, "pPr"), "sectPr") != word::none) {
                ++cur_sec;
            }
            ++para_ordinal;
            continue;
        }
        if (!x[i].is("tbl")) continue;
        if (spec.has_section_index && cur_sec != spec.section_index0) continue;

        const uint32_t t_idx = static_cast<uint32_t>(out.tables.size());
        WordRenderTableData td{};
        td.table_index = t_idx;
        td.section_index = cur_sec;
        td.parent_table_index = (top > 0) ? stack[top - 1].tbl_index : UINT32_MAX;
        td.nesting_depth = top;
        if (auto r = fmt_id(out.arena, "T", t_idx, td.block_id); !r) return r;
        td.first_grid_col = static_cast<uint32_t>(out.grid_col_widths_emu.size());
        td.first_row = static_cast<uint32_t>(out.rows.size());
        td.first_cell = static_cast<uint32_t>(out.cells.size());

        uint32_t tblpr = x.child(i, "tblPr");
        if (tblpr != word::none) {
            if (uint32_t ts = x.child(tblpr, "tblStyle"); ts != word::none) {
                if (auto c = word::copy(out.arena, x.w(ts, "val"))) td.tbl_style = *c;
            }
            if (uint32_t tw = x.child(tblpr, "tblW"); tw != word::none) {
                int64_t w = 0;
                if (parse_i64_exact(x.w(tw, "w"), w) && x.w(tw, "type") != "pct") td.width_emu = dxa_to_emu(w);
            }
            if (uint32_t jc = x.child(tblpr, "jc"); jc != word::none) td.alignment = map_alignment(x.w(jc, "val"));
        }
        if (uint32_t grid = x.child(i, "tblGrid"); grid != word::none) {
            for (uint32_t g = grid + 1; g < x[grid].next; g = x[g].next) {
                if (!x[g].is("gridCol")) continue;
                int64_t w = 0;
                parse_i64_exact(x.w(g, "w"), w);
                if (!out.grid_col_widths_emu.push(dxa_to_emu(w))) return word::budget;
                ++td.grid_col_count;
            }
        }

        uint32_t row_idx = 0;
        uint32_t p_cursor = para_ordinal;
        for (uint32_t r = i + 1; r < x[i].next; r = x[r].next) {
            if (!x[r].is("tr")) continue;
            WordRenderTableRowData rd{};
            rd.table_index = t_idx;
            rd.row_index = row_idx;
            rd.first_cell = static_cast<uint32_t>(out.cells.size());
            uint32_t trpr = x.child(r, "trPr");
            if (trpr != word::none) {
                if (uint32_t th = x.child(trpr, "trHeight"); th != word::none) {
                    int64_t h = 0;
                    if (parse_i64_exact(x.w(th, "val"), h)) rd.height_emu = dxa_to_emu(h);
                    if (auto c = word::copy(out.arena, x.w(th, "hRule"))) rd.height_rule = *c;
                }
                rd.is_header = word::on(x, x.child(trpr, "tblHeader")) ? 1u : 0u;
                rd.cant_split = word::on(x, x.child(trpr, "cantSplit")) ? 1u : 0u;
            }

            uint32_t col_cursor = 0;
            uint32_t cell_cnt = 0;
            for (uint32_t c = r + 1; c < x[r].next; c = x[c].next) {
                if (!x[c].is("tc")) continue;
                WordRenderTableCellData cd{};
                cd.table_index = t_idx;
                cd.cell_row0 = row_idx;
                cd.cell_col0 = col_cursor;
                cd.grid_span = 1u;
                cd.first_paragraph_index = p_cursor;

                uint32_t tcpr = x.child(c, "tcPr");
                if (tcpr != word::none) {
                    if (uint32_t tcw = x.child(tcpr, "tcW"); tcw != word::none) {
                        int64_t w = 0;
                        if (parse_i64_exact(x.w(tcw, "w"), w) && x.w(tcw, "type") != "pct") cd.width_emu = dxa_to_emu(w);
                    }
                    if (uint32_t gs = x.child(tcpr, "gridSpan"); gs != word::none) {
                        uint32_t sp = 1;
                        if (parse_u32_exact(x.w(gs, "val"), sp) && sp >= 1) cd.grid_span = sp;
                    }
                    if (uint32_t vm = x.child(tcpr, "vMerge"); vm != word::none) {
                        cd.v_merge = (x.w(vm, "val") == "restart") ? 1u : 2u;
                    }
                    if (uint32_t shd = x.child(tcpr, "shd"); shd != word::none) {
                        uint32_t rgba = 0;
                        if (resolve_color(theme, spec.resolve_theme_rgba, x.w(shd, "fill"), x.w(shd, "themeFill"),
                                          x.w(shd, "themeFillTint"), x.w(shd, "themeFillShade"), rgba)) {
                            cd.fill_rgba8 = rgba;
                            cd.has_fill = 1u;
                        }
                    }
                    if (parse_tc_border_color(x, tcpr, theme, spec.resolve_theme_rgba, cd.border_rgba8)) {
                        cd.has_border = 1u;
                    }
                    if (uint32_t va = x.child(tcpr, "vAlign"); va != word::none) {
                        if (auto vc = word::copy(out.arena, x.w(va, "val"))) cd.v_align = *vc;
                    }
                }
                String txt(env.memory, Budget::staging);
                uint32_t cp = 0;
                for (uint32_t k = c + 1; k < x[c].next; k = x[k].next) {
                    if (!x[k].is("p")) continue;
                    if (cp > 0) str_push(txt, '\n');
                    collect_para_plain(x, k, txt);
                    ++cp;
                }
                cd.paragraph_count = cp;
                p_cursor += cp;
                if (txt.size()) {
                    if (auto tc = word::copy(out.arena, Text(txt.data(), txt.size()))) cd.text = *tc;
                }
                if (!out.cells.push(cd)) return word::budget;
                col_cursor += cd.grid_span;
                ++cell_cnt;
            }
            rd.cell_count = cell_cnt;
            td.col_count = std::max(td.col_count, col_cursor);
            if (!out.rows.push(rd)) return word::budget;
            td.cell_count += cell_cnt;
            ++row_idx;
        }
        td.row_count = row_idx;
        if (!out.tables.push(td)) return word::budget;
        if (top < 16) stack[top++] = {t_idx, x[i].next};
    }
    return {};
}

// ===========================================================================
// View 5: Text (Paragraphs + 7-Level Resolved Runs + Byte Spans)
// ===========================================================================
auto Document::project_word_text(const WordRenderQuerySpec& spec, WordRenderTextData& out,
                                 Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) {
        out.story_scope = kScopeBody;
        out.total_paragraphs = 1u;
        WordRenderParagraphData pd{};
        pd.block_id = "p:0";
        pd.style_id = style.name;
        pd.run_count = 0u;
        if (!out.paragraphs.push(pd)) return word::budget;
        return {};
    }
    Text target_uri{};
    uint32_t target_scope = kScopeBody;
    if (auto r = resolve_part_target(*this, out.arena, spec, target_uri, target_scope, token); !r) return r;
    out.part_uri = target_uri;
    out.story_scope = target_scope;
    auto blob = part(target_uri, token);
    if (!blob) return std::unexpected(blob.error());

    auto main_uri = word::main_part(*this, out.arena);
    if (!main_uri) return std::unexpected(main_uri.error());
    const Text style_owner = *main_uri;

    ThemeData theme{};
    init_default_theme(theme);
    if (spec.include_theme) {
        if (auto r = load_theme(*this, out.arena, style_owner, theme, token); !r) return r;
    }
    StyleSheet ss(env);
    if (auto r = load_styles(*this, out.arena, style_owner, ss, token); !r) return r;
    NumberingModel nm(env);
    if (auto r = load_numbering(*this, out.arena, style_owner, nm, token); !r) return r;
    Vec<RelEntry> rels(env.memory, Budget::staging);
    if (auto r = load_part_rels(*this, out.arena, target_uri, rels, token); !r) return r;

    const uint32_t start_b = spec.has_start_block ? spec.start_block0 : 0u;
    const uint32_t max_b = spec.has_max_blocks ? spec.max_blocks : UINT32_MAX;
    uint32_t skipped_after = 0;
    uint32_t pre_window_sections = 0;

    bool use_wp_index = false;
    uint32_t wp_total_paragraphs = 0;
    bool wp_truncated = false;
    Vec<uint32_t> wp_orig_begins(env.memory, Budget::staging);
    Writer wp_mini(env);
    word::Xml x(*this, out.arena);

    if (spec.has_max_blocks && nm.nums.size() == 0 && !spec.has_section_index &&
        target_scope == kScopeBody && parts_) {
        Blob idx_blob{};
        if (auto pidx = parts_->find(target_uri)) {
            if (const auto* rc = std::get_if<opc::RawCompressed>(&parts_->items[*pidx].content); rc && rc->cache) {
                auto* slot = rc->cache.get();
                std::lock_guard lock(slot->gate);
                if (slot->word_index_ordinal == rc->ordinal && slot->word_index) {
                    idx_blob = slot->word_index;
                }
            }
        }
        if (idx_blob && idx_blob.bytes().size() >= sizeof(opc::WordParaIndexHeader)) {
            const Text full = blob->text();
            opc::WordParaIndexHeader hdr{};
            std::memcpy(&hdr, idx_blob.bytes().data(), sizeof(hdr));
            const std::size_t expected_sz = sizeof(opc::WordParaIndexHeader) +
                static_cast<std::size_t>(hdr.para_count) * sizeof(opc::WordParaSpan);
            constexpr uint32_t kReject = opc::kWpIncomplete | opc::kWpHasTables | opc::kWpHasSectPr | opc::kWpHasChoice;
            if (hdr.magic == opc::kWordParaIndexMagic && hdr.xml_size == full.size() &&
                idx_blob.bytes().size() == expected_sz && !(hdr.flags & kReject) &&
                hdr.para_count == hdr.direct_body_count &&
                hdr.root_open <= full.size() && hdr.root_begin + 1 + hdr.root_tag_len <= hdr.root_open &&
                hdr.body_open <= full.size() && hdr.body_begin + 1 + hdr.body_tag_len <= hdr.body_open) {
                const auto* spans = reinterpret_cast<const opc::WordParaSpan*>(
                    idx_blob.bytes().data() + sizeof(opc::WordParaIndexHeader));
                const uint32_t cap_end = (max_b > UINT32_MAX - start_b) ? UINT32_MAX : (start_b + max_b);
                wp_mini << full.substr(hdr.root_begin, hdr.root_open - hdr.root_begin)
                        << full.substr(hdr.body_begin, hdr.body_open - hdr.body_begin);
                uint32_t ord = 0;
                bool ok = true;
                for (uint32_t s = 0; s < hdr.para_count; ++s) {
                    const auto& sp = spans[s];
                    if (!(sp.flags & opc::kSpanDirectBody)) continue;
                    if (ord >= start_b && ord < cap_end) {
                        if (sp.end <= sp.begin || sp.end > full.size()) { ok = false; break; }
                        wp_mini << full.substr(sp.begin, sp.end - sp.begin);
                        if (!wp_orig_begins.push(sp.begin)) { ok = false; break; }
                    }
                    ++ord;
                    if (ord >= cap_end) break;
                }
                const Text body_tag = full.substr(hdr.body_begin + 1, hdr.body_tag_len);
                const Text root_tag = full.substr(hdr.root_begin + 1, hdr.root_tag_len);
                wp_mini << "</" << body_tag << "></" << root_tag << ">";
                if (ok && wp_mini.good() && x.parse(wp_mini.text())) {
                    use_wp_index = true;
                    wp_total_paragraphs = hdr.direct_body_count;
                    wp_truncated = (cap_end < hdr.direct_body_count);
                }
            }
        }
    }

    if (!use_wp_index) {
        if (spec.has_max_blocks && nm.nums.size() == 0 && !spec.has_section_index) {
            if (auto r = parse_word_text_window(*this, out.arena, blob->text(), start_b, max_b,
                                                spec.include_table_paragraphs, x, skipped_after,
                                                pre_window_sections, token); !r)
                return r;
        } else {
            if (auto r = x.parse(blob->text()); !r) return r;
        }
    }

    NumberingState nstate(env);
    out.start_block0 = start_b;

    struct TblCtx { uint32_t idx; uint32_t row; uint32_t col; uint32_t next_col; uint32_t end; bool saw_row; Text style; };
    TblCtx tstack[16]{};
    uint32_t ttop = 0, next_tbl_idx = 0;
    uint32_t cur_sec = (target_scope == kScopeBody) ? pre_window_sections : 0u;
    uint32_t p_idx = use_wp_index ? start_b : 0u, emitted = 0;
    uint32_t media_ordinal = 0;

    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        while (ttop > 0 && i >= tstack[ttop - 1].end) --ttop;
        const auto& e = x[i];
        if (e.ns == word::compatibility && e.name == "Choice") { i = e.next - 1; continue; }
        if (e.is("tbl")) {
            Text tstyle{};
            uint32_t tblpr = x.child(i, "tblPr");
            if (tblpr != word::none) {
                uint32_t ts = x.child(tblpr, "tblStyle");
                if (ts != word::none) tstyle = x.w(ts, "val");
            }
            if (ttop < 16) tstack[ttop++] = {next_tbl_idx, 0u, 0u, 0u, e.next, false, tstyle};
            ++next_tbl_idx;
            continue;
        }
        if (e.is("tr") && ttop > 0) {
            if (tstack[ttop - 1].saw_row) tstack[ttop - 1].row++;
            tstack[ttop - 1].saw_row = true;
            tstack[ttop - 1].col = 0u;
            tstack[ttop - 1].next_col = 0u;
            continue;
        }
        if (e.is("tc") && ttop > 0) {
            uint32_t span = 1;
            if (uint32_t tcpr = x.child(i, "tcPr"); tcpr != word::none) {
                if (uint32_t gs = x.child(tcpr, "gridSpan"); gs != word::none)
                    parse_u32_exact(x.w(gs, "val"), span);
            }
            if (span < 1) span = 1;
            tstack[ttop - 1].col = tstack[ttop - 1].next_col;
            tstack[ttop - 1].next_col += span;
            continue;
        }
        if (!e.is("p")) continue;

        bool in_table = ttop > 0;
        if (!spec.include_table_paragraphs && in_table) {
            if (x.child(x.child(i, "pPr"), "sectPr") != word::none && !in_table) ++cur_sec;
            i = e.next - 1;
            continue;
        }

        bool in_sec_filter = !spec.has_section_index || cur_sec == spec.section_index0;
        bool emit = in_sec_filter && p_idx >= start_b && emitted < max_b;
        if (in_sec_filter && p_idx >= start_b && emitted >= max_b) out.truncated = 1u;

        if (!emit && nm.nums.size() == 0) {
            if (target_scope == kScopeBody && !in_table &&
                x.child(x.child(i, "pPr"), "sectPr") != word::none) {
                ++cur_sec;
            }
            ++p_idx;
            i = e.next - 1;
            continue;
        }

        uint32_t tb_depth = 0;
        for (uint32_t anc = e.parent; anc != word::none; anc = x[anc].parent) {
            if (x[anc].is("txbxContent")) ++tb_depth;
        }
        RawPPr direct_ppr{};
        parse_xml_ppr_into(x, x.child(i, "pPr"), direct_ppr);
        Text eff_style{};
        ResolvedP rp{};
        resolve_effective_para(ss, direct_ppr, eff_style, rp);

        bool numbered = (target_scope == kScopeBody && rp.has_numbering && rp.num_id > 0);
        uint32_t dummy_abs = 0, dummy_val = 0;
        Text dummy_fmt{}, dummy_lt{}, list_label{};
        if (numbered) {
            if (auto r = nstate.advance(nm, env, out.arena, rp.num_id, rp.ilvl,
                                        dummy_abs, dummy_val, dummy_fmt, dummy_lt, list_label); !r) return r;
        }

        if (emit) {
            WordRenderParagraphData pd{};
            pd.part_uri = target_uri;
            if (auto r = para_block_id(x, i, p_idx, out.arena, pd.block_id); !r) return r;
            pd.style_id = eff_style;
            pd.rendered_list_label = list_label;
            pd.para_index = p_idx;
            pd.section_index = cur_sec;
            pd.story_scope = target_scope;
            pd.table_index = in_table ? tstack[ttop - 1].idx : UINT32_MAX;
            pd.table_row0 = in_table ? tstack[ttop - 1].row : 0u;
            pd.table_col0 = in_table ? tstack[ttop - 1].col : 0u;
            pd.alignment = rp.alignment;
            pd.outline_level = rp.outline_level;
            pd.space_before_pt100 = rp.space_before_pt100;
            pd.space_after_pt100 = rp.space_after_pt100;
            pd.line_spacing_pt100 = rp.line_spacing_pt100;
            pd.indent_left_pt100 = rp.indent_left_pt100;
            pd.indent_right_pt100 = rp.indent_right_pt100;
            pd.first_line_pt100 = rp.first_line_pt100;
            pd.hanging_pt100 = rp.hanging_pt100;
            pd.num_id = rp.num_id;
            pd.ilvl = rp.ilvl;
            pd.first_run = static_cast<uint32_t>(out.runs.size());
            pd.table_depth = ttop;
            pd.textbox_depth = tb_depth;
            pd.keep_next = rp.keep_next ? 1u : 0u;
            pd.keep_lines = rp.keep_lines ? 1u : 0u;
            pd.page_break_before = rp.page_break_before ? 1u : 0u;
            pd.widow_control = rp.widow_control ? 1u : 0u;
            pd.bidi = rp.bidi ? 1u : 0u;
            pd.numbered = numbered ? 1u : 0u;

            String plain(env.memory, Budget::staging);
            Text tbl_style = in_table ? tstack[ttop - 1].style : Text{};
            const auto base = paragraph_run_base(ss, theme, nm, tbl_style, eff_style,
                                                 numbered ? rp.num_id : 0u, rp.ilvl, spec.resolve_theme_rgba);
            uint32_t run_idx = 0;
            for (uint32_t k = i + 1; k < e.next; ++k) {
                const auto& ce = x[k];
                if (ce.is("pPr") || ce.is("del") || ce.is("moveFrom") ||
                    ce.is("txbxContent") || (ce.ns == word::compatibility && ce.name == "Choice")) {
                    k = ce.next - 1;
                    continue;
                }
                if (!ce.is("r")) continue;

                // Hyperlink context (if parent is w:hyperlink).
                Text h_url{}, h_anchor{};
                if (ce.parent != word::none && x[ce.parent].is("hyperlink")) {
                    Text rid = x.attr(ce.parent, "id", x[0].ns == word::strict ? word::strict_office : word::office);
                    if (!rid.empty()) {
                        if (const RelEntry* re = find_rel_by_id(rels, rid)) {
                            h_url = re->target;
                        }
                    }
                    Text anc = x.w(ce.parent, "anchor");
                    h_anchor = anc;
                }

                RawRPr direct_rpr{};
                parse_xml_rpr_into(x, x.child(k, "rPr"), direct_rpr);
                const auto rr = resolve_effective_run(ss, theme, base, direct_rpr, spec.resolve_theme_rgba);

                String rtxt(env.memory, Budget::staging);
                uint8_t is_tab = 0, is_brk = 0;
                uint32_t res_idx = UINT32_MAX;
                for (uint32_t rk = k + 1; rk < ce.next; ++rk) {
                    const auto& re = x[rk];
                    if (re.is("rPr")) { rk = re.next - 1; continue; }
                    if (re.is("t")) {
                        Text t = x.text(rk);
                        if (auto r = rtxt.append(t.data(), t.size()); !r) return r;
                        if (auto r = plain.append(t.data(), t.size()); !r) return r;
                    } else if (re.is("tab")) {
                        is_tab = 1u;
                        if (auto r = rtxt.push('\t'); !r) return r;
                        if (auto r = plain.push('\t'); !r) return r;
                    } else if (re.is("br") || re.is("cr")) {
                        is_brk = 1u;
                        if (auto r = rtxt.push('\n'); !r) return r;
                        if (auto r = plain.push('\n'); !r) return r;
                    } else if (re.is("drawing") || re.is("pict")) {
                        res_idx = media_ordinal++;
                        rk = re.next - 1;
                    }
                }
                WordRenderRunData rd{};
                if (rtxt.size()) {
                    if (auto r = word::copy_field(out.arena, Text(rtxt.data(), rtxt.size()), rd.text); !r) return r;
                }
                rd.r_style_id = direct_rpr.r_style;
                rd.source_style_id = rr.source_style_id;
                rd.font_family = rr.font_family;
                rd.east_asia_font = rr.east_asia_font;
                rd.underline = rr.underline;
                rd.highlight = rr.highlight;
                rd.hyperlink_url = h_url;
                rd.hyperlink_anchor = h_anchor;
                const int64_t byte_delta = (use_wp_index && emitted < wp_orig_begins.size())
                    ? (static_cast<int64_t>(wp_orig_begins[emitted]) - static_cast<int64_t>(e.begin))
                    : 0;
                rd.para_index = p_idx;
                rd.run_index = run_idx++;
                rd.source_byte_offset = static_cast<uint32_t>(static_cast<int64_t>(ce.begin) + byte_delta);
                rd.source_byte_len = ce.end - ce.begin;
                rd.font_size_pt100 = rr.font_size_pt100;
                rd.foreground_rgba8 = rr.foreground_rgba8;
                rd.shading_rgba8 = rr.shading_rgba8;
                rd.source_layer = rr.source_layer;
                rd.resource_index = res_idx;
                rd.bold = rr.bold;
                rd.italic = rr.italic;
                rd.strike = rr.strike;
                rd.caps = rr.caps;
                rd.small_caps = rr.small_caps;
                rd.vanish = rr.vanish;
                rd.has_foreground = rr.has_foreground ? 1u : 0u;
                rd.has_shading = rr.has_shading ? 1u : 0u;
                rd.is_tab = is_tab;
                rd.is_break = is_brk;
                rd.cycle_detected = rr.cycle_detected ? 1u : 0u;
                rd.chain_truncated = rr.chain_truncated ? 1u : 0u;
                if (!out.runs.push(rd)) return word::budget;
                ++pd.run_count;
                k = ce.next - 1;
            }
            if (plain.size()) {
                if (auto r = word::copy_field(out.arena, Text(plain.data(), plain.size()), pd.plain_text); !r) return r;
            }
            if (!out.paragraphs.push(pd)) return word::budget;
            ++emitted;
        }
        ++p_idx;
        if (target_scope == kScopeBody && !in_table && x.child(x.child(i, "pPr"), "sectPr") != word::none) {
            ++cur_sec;
        }
        i = e.next - 1;
    }
    if (use_wp_index) {
        if (wp_truncated) out.truncated = 1u;
        out.total_paragraphs = wp_total_paragraphs;
    } else {
        if (skipped_after > 0) out.truncated = 1u;
        out.total_paragraphs = p_idx + skipped_after;
    }
    return {};
}

} // namespace ox

#endif
