/**
 * @file Tables.cpp
 * @brief PresentationML native table creation, cell/style edits, merging, row/column structural ops, and inspection.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

struct TblCell {
    Text text{};
    bool has_fill_color{};
    Text fill_color{};
    bool has_text_color{};
    Text text_color{};
    bool has_bold{};
    bool bold{};
    bool has_italic{};
    bool italic{};
    bool has_size_pt100{};
    int32_t size_pt100{};
    Text font{};
    Text alignment{};
    Text vertical_alignment{};
    bool has_mar_l{};
    bool has_mar_r{};
    bool has_mar_t{};
    bool has_mar_b{};
    int64_t mar_l_emu{};
    int64_t mar_r_emu{};
    int64_t mar_t_emu{};
    int64_t mar_b_emu{};
    uint32_t grid_span{1};
    uint32_t row_span{1};
    bool h_merge{};
    bool v_merge{};
};

void copy_cell_style(TblCell& dst, const TblCell& src) noexcept {
    dst.has_fill_color = src.has_fill_color; dst.fill_color = src.fill_color;
    dst.has_text_color = src.has_text_color; dst.text_color = src.text_color;
    dst.has_bold = src.has_bold; dst.bold = src.bold;
    dst.has_italic = src.has_italic; dst.italic = src.italic;
    dst.has_size_pt100 = src.has_size_pt100; dst.size_pt100 = src.size_pt100;
    dst.font = src.font; dst.alignment = src.alignment; dst.vertical_alignment = src.vertical_alignment;
    dst.has_mar_l = src.has_mar_l; dst.mar_l_emu = src.mar_l_emu;
    dst.has_mar_r = src.has_mar_r; dst.mar_r_emu = src.mar_r_emu;
    dst.has_mar_t = src.has_mar_t; dst.mar_t_emu = src.mar_t_emu;
    dst.has_mar_b = src.has_mar_b; dst.mar_b_emu = src.mar_b_emu;
}

void choose_table_margins(int64_t row_h_emu, int64_t& mar_lr, int64_t& mar_tb) noexcept {
    if (row_h_emu >= 355600) {
        mar_tb = 38100; mar_lr = 63500;
    } else if (row_h_emu >= 254000) {
        mar_tb = 25400; mar_lr = 50800;
    } else if (row_h_emu >= 177800) {
        mar_tb = 12700; mar_lr = 38100;
    } else {
        mar_tb = 6350; mar_lr = 25400;
    }
}

int64_t estimate_wrapped_lines(Text text, int64_t inner_w_emu, int32_t sz_pt100) noexcept {
    if (text.empty()) return 1;
    const int64_t em_emu = (static_cast<int64_t>(sz_pt100) * 12700) / 100;
    const int64_t ascii_w = (em_emu * 60) / 100;
    const int64_t wide_w = (em_emu * 105) / 100;
    const int64_t cap = std::max<int64_t>(inner_w_emu, 127000);
    int64_t total = 0;
    Text rem = text;
    for (;;) {
        auto nl = rem.find('\n');
        Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        int64_t cur_w = 0;
        int64_t line_cnt = 1;
        for (char ch : line) {
            const auto b = static_cast<unsigned char>(ch);
            if (b >= 0x80 && b <= 0xBF) continue; // UTF-8 continuation byte
            const int64_t cw = (b < 0x80) ? ascii_w : wide_w;
            if (cur_w > 0 && cur_w + cw > cap) {
                ++line_cnt;
                cur_w = cw;
            } else {
                cur_w += cw;
            }
        }
        total += line_cnt;
        if (nl == Text::npos) break;
        rem = rem.substr(nl + 1);
    }
    return std::max<int64_t>(1, total);
}

int32_t compute_cell_fit_sz_pt100(Text text, int64_t col_w_emu, int64_t row_h_emu,
                                  int64_t mar_lr, int64_t mar_tb) noexcept {
    const int64_t inner_w = std::max<int64_t>(col_w_emu - 2 * mar_lr, 127000);
    for (int32_t sz = 1400; sz >= 600; sz -= 50) {
        const int64_t lines = estimate_wrapped_lines(text, inner_w, sz);
        const int64_t line_h_emu = (static_cast<int64_t>(sz) * 127 * 135) / 100;
        if (lines * line_h_emu + 2 * mar_tb <= row_h_emu) {
            return sz;
        }
    }
    return 600;
}

struct TblModel {
    bool header_row{true};
    bool band_row{true};
    Text style_id{};
    Vec<int64_t> col_widths;
    Vec<int64_t> row_heights;
    Vec<TblCell> cells; // row-major: row * cols + col
    std::size_t rows{};
    std::size_t cols{};
    explicit TblModel(Environment& env) noexcept
        : col_widths(env.memory, Budget::staging),
          row_heights(env.memory, Budget::staging),
          cells(env.memory, Budget::staging) {}
    TblCell& at(std::size_t r, std::size_t c) noexcept { return cells[r * cols + c]; }
    const TblCell& at(std::size_t r, std::size_t c) const noexcept { return cells[r * cols + c]; }
};

auto copy_upper_hex_or_fail(SlabArena& arena, Text raw, Text& out) noexcept -> Expected<void> {
    Text norm{};
    if (!parse_hex_color(raw, norm)) return std::unexpected(InternalError::InvalidArgument);
    auto u = copy_upper_hex6(arena, norm);
    if (!u) return std::unexpected(u.error());
    out = *u;
    return {};
}

// Parse <a:tbl> inside a graphicFrame node into TblModel.
auto parse_table_model(Environment& env, SlabArena& arena, Text xml, const DeckShapeNode& node,
                       TblModel& model, std::size_t& tbl_start, std::size_t& tbl_end,
                       Cancel cancel) noexcept -> Expected<void> {
    if (node.local_tag != "graphicFrame" || !node.is_table)
        return std::unexpected(InternalError::InvalidArgument);
    tbl_start = 0; tbl_end = 0;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    bool in_frame = false, in_tbl = false, in_tblpr = false, in_style_id = false;
    bool in_tr = false, in_tc = false, in_tcpr = false, in_tc_solid = false;
    bool in_rpr = false, in_rpr_solid = false, in_t = false, in_p = false;
    unsigned frame_depth = 0, tbl_depth = 0, tr_depth = 0, tc_depth = 0, tcpr_depth = 0, rpr_depth = 0;
    std::size_t cur_row_cells = 0;
    TblCell cur_cell{};
    String ctext(env.memory, Budget::staging);
    String stxt(env.memory, Budget::staging);
    bool cell_has_para = false;
    Vec<TblCell> row_buf(env.memory, Budget::staging);

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_frame && off == node.start_off) { in_frame = true; frame_depth = ev->depth; }
            else if (in_frame && !in_tbl && is_draw_ns(ev->ns()) && ev->local() == "tbl") {
                in_tbl = true; tbl_depth = ev->depth; tbl_start = off;
            } else if (in_tbl) {
                if (ev->depth == tbl_depth + 1 && is_draw_ns(ev->ns()) && ev->local() == "tblPr") {
                    in_tblpr = true;
                    Text fr = ev->attr("firstRow");
                    model.header_row = (fr == "1" || eq_ascii(fr, "true"));
                    Text br = ev->attr("bandRow");
                    model.band_row = (br.empty() || br == "1" || eq_ascii(br, "true"));
                } else if (in_tblpr && is_draw_ns(ev->ns()) && ev->local() == "tableStyleId") {
                    in_style_id = true; stxt.clear();
                } else if (is_draw_ns(ev->ns()) && ev->local() == "gridCol") {
                    int64_t w = 0;
                    if (!parse_i64(ev->attr("w"), w) || w < 0) w = 914400;
                    if (auto p = model.col_widths.push(w); !p) return std::unexpected(p.error());
                } else if (ev->depth == tbl_depth + 1 && is_draw_ns(ev->ns()) && ev->local() == "tr") {
                    in_tr = true; tr_depth = ev->depth;
                    int64_t h = 0;
                    if (!parse_i64(ev->attr("h"), h) || h < 0) h = 370840;
                    if (auto p = model.row_heights.push(h); !p) return std::unexpected(p.error());
                    row_buf.truncate(0);
                    cur_row_cells = 0;
                } else if (in_tr && ev->depth == tr_depth + 1 && is_draw_ns(ev->ns()) && ev->local() == "tc") {
                    in_tc = true; tc_depth = ev->depth;
                    cur_cell = TblCell{};
                    uint32_t gs = 1, rs = 1;
                    if (parse_u32(ev->attr("gridSpan"), gs) && gs >= 1) cur_cell.grid_span = gs;
                    if (parse_u32(ev->attr("rowSpan"), rs) && rs >= 1) cur_cell.row_span = rs;
                    Text hm = ev->attr("hMerge");
                    cur_cell.h_merge = (hm == "1" || eq_ascii(hm, "true"));
                    Text vm = ev->attr("vMerge");
                    cur_cell.v_merge = (vm == "1" || eq_ascii(vm, "true"));
                    ctext.clear(); cell_has_para = false;
                } else if (in_tc && ev->depth == tc_depth + 1 && is_draw_ns(ev->ns()) && ev->local() == "tcPr") {
                    in_tcpr = true; tcpr_depth = ev->depth;
                    auto anc = copy_text(arena, ev->attr("anchor"));
                    if (anc) cur_cell.vertical_alignment = *anc;
                    int64_t mv = 0;
                    if (parse_i64(ev->attr("marL"), mv) && mv >= 0) { cur_cell.has_mar_l = true; cur_cell.mar_l_emu = mv; }
                    if (parse_i64(ev->attr("marR"), mv) && mv >= 0) { cur_cell.has_mar_r = true; cur_cell.mar_r_emu = mv; }
                    if (parse_i64(ev->attr("marT"), mv) && mv >= 0) { cur_cell.has_mar_t = true; cur_cell.mar_t_emu = mv; }
                    if (parse_i64(ev->attr("marB"), mv) && mv >= 0) { cur_cell.has_mar_b = true; cur_cell.mar_b_emu = mv; }
                } else if (in_tcpr && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                    in_tc_solid = true;
                } else if (in_tc_solid && is_draw_ns(ev->ns()) && ev->local() == "srgbClr") {
                    Text norm{};
                    if (parse_hex_color(ev->attr("val"), norm)) {
                        auto hc = copy_upper_hex6(arena, norm);
                        if (!hc) return std::unexpected(hc.error());
                        cur_cell.has_fill_color = true;
                        cur_cell.fill_color = *hc;
                    }
                } else if (in_tc && !in_tcpr && is_draw_ns(ev->ns()) && ev->local() == "p") {
                    if (cell_has_para) { if (auto p = ctext.push('\n'); !p) return std::unexpected(p.error()); }
                    cell_has_para = true;
                    in_p = true;
                } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "pPr") {
                    auto ac = copy_text(arena, ev->attr("algn"));
                    if (ac) cur_cell.alignment = *ac;
                } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                    in_rpr = true; rpr_depth = ev->depth;
                    int32_t sz = 0;
                    if (parse_i32(ev->attr("sz"), sz)) { cur_cell.has_size_pt100 = true; cur_cell.size_pt100 = sz; }
                    Text b = ev->attr("b");
                    if (!b.empty()) { cur_cell.has_bold = true; cur_cell.bold = (b == "1" || eq_ascii(b, "true")); }
                    Text it = ev->attr("i");
                    if (!it.empty()) { cur_cell.has_italic = true; cur_cell.italic = (it == "1" || eq_ascii(it, "true")); }
                } else if (in_rpr && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                    in_rpr_solid = true;
                } else if (in_rpr_solid && is_draw_ns(ev->ns()) && ev->local() == "srgbClr") {
                    Text norm{};
                    if (parse_hex_color(ev->attr("val"), norm)) {
                        auto hc = copy_upper_hex6(arena, norm);
                        if (!hc) return std::unexpected(hc.error());
                        cur_cell.has_text_color = true;
                        cur_cell.text_color = *hc;
                    }
                } else if (in_rpr && is_draw_ns(ev->ns()) && ev->local() == "latin") {
                    auto fc = copy_text(arena, ev->attr("typeface"));
                    if (fc) cur_cell.font = *fc;
                } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "endParaRPr") {
                    if (!cur_cell.has_size_pt100) {
                        int32_t sz = 0;
                        if (parse_i32(ev->attr("sz"), sz) && sz > 0) {
                            cur_cell.has_size_pt100 = true;
                            cur_cell.size_pt100 = sz;
                        }
                    }
                    if (!cur_cell.has_bold) {
                        Text b = ev->attr("b");
                        if (!b.empty()) { cur_cell.has_bold = true; cur_cell.bold = (b == "1" || eq_ascii(b, "true")); }
                    }
                } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "t") {
                    in_t = true;
                }
            }
        } else if (ev->kind == opc::Event::Kind::Text) {
            if (in_style_id) { if (auto r = pull.append_text(*ev, stxt); !r) return std::unexpected(r.error()); }
            else if (in_t) { if (auto r = pull.append_text(*ev, ctext); !r) return std::unexpected(r.error()); }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_style_id && is_draw_ns(ev->ns()) && ev->local() == "tableStyleId") {
                auto sc = copy_text(arena, stxt.size() ? Text{stxt.data(), stxt.size()} : Text{});
                if (!sc) return std::unexpected(sc.error());
                model.style_id = *sc;
                in_style_id = false;
            } else if (in_tblpr && is_draw_ns(ev->ns()) && ev->local() == "tblPr") {
                in_tblpr = false;
            } else if (in_t && is_draw_ns(ev->ns()) && ev->local() == "t") {
                in_t = false;
            } else if (in_rpr_solid && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                in_rpr_solid = false;
            } else if (in_rpr && ev->depth == rpr_depth && is_draw_ns(ev->ns()) && ev->local() == "rPr") {
                in_rpr = false;
            } else if (in_p && is_draw_ns(ev->ns()) && ev->local() == "p") {
                in_p = false;
            } else if (in_tc_solid && is_draw_ns(ev->ns()) && ev->local() == "solidFill") {
                in_tc_solid = false;
            } else if (in_tcpr && ev->depth == tcpr_depth && is_draw_ns(ev->ns()) && ev->local() == "tcPr") {
                in_tcpr = false;
            } else if (in_tc && ev->depth == tc_depth && is_draw_ns(ev->ns()) && ev->local() == "tc") {
                auto tc = copy_text(arena, ctext.size() ? Text{ctext.data(), ctext.size()} : Text{});
                if (!tc) return std::unexpected(tc.error());
                cur_cell.text = *tc;
                if (auto p = row_buf.push(cur_cell); !p) return std::unexpected(p.error());
                ++cur_row_cells;
                in_tc = false;
            } else if (in_tr && ev->depth == tr_depth && is_draw_ns(ev->ns()) && ev->local() == "tr") {
                if (model.cols == 0) model.cols = cur_row_cells;
                for (std::size_t ci = 0; ci < row_buf.size(); ++ci) {
                    if (auto p = model.cells.push(row_buf[ci]); !p) return std::unexpected(p.error());
                }
                for (std::size_t ci = row_buf.size(); ci < model.cols; ++ci) {
                    if (auto p = model.cells.push(TblCell{}); !p) return std::unexpected(p.error());
                }
                ++model.rows;
                in_tr = false;
            } else if (in_tbl && ev->depth == tbl_depth && is_draw_ns(ev->ns()) && ev->local() == "tbl") {
                tbl_end = off + ev->bytes.size();
                in_tbl = false;
                break;
            }
        }
    }
    if (tbl_end == 0 || model.rows == 0 || model.cols == 0)
        return std::unexpected(InternalError::InvalidXml);
    // Guarantee tblGrid parity.
    while (model.col_widths.size() < model.cols) {
        if (auto p = model.col_widths.push(914400); !p) return std::unexpected(p.error());
    }
    if (model.col_widths.size() > model.cols) model.col_widths.truncate(model.cols);
    while (model.row_heights.size() < model.rows) {
        if (auto p = model.row_heights.push(370840); !p) return std::unexpected(p.error());
    }
    if (model.row_heights.size() > model.rows) model.row_heights.truncate(model.rows);
    return {};
}

void write_table_xml(Writer& w, const TblModel& m) noexcept {
    w << "<a:tbl><a:tblPr firstRow=\"" << (m.header_row ? "1" : "0")
      << "\" bandRow=\"" << (m.band_row ? "1" : "0") << "\">";
    if (!m.style_id.empty()) {
        w << "<a:tableStyleId>"; w.escape(m.style_id); w << "</a:tableStyleId>";
    }
    w << "</a:tblPr><a:tblGrid>";
    for (std::size_t c = 0; c < m.cols; ++c)
        w << "<a:gridCol w=\"" << std::max<int64_t>(0, m.col_widths[c]) << "\"/>";
    w << "</a:tblGrid>";
    for (std::size_t r = 0; r < m.rows; ++r) {
        w << "<a:tr h=\"" << std::max<int64_t>(0, m.row_heights[r]) << "\">";
        for (std::size_t c = 0; c < m.cols; ++c) {
            const auto& cell = m.at(r, c);
            w << "<a:tc";
            if (cell.grid_span > 1) w << " gridSpan=\"" << cell.grid_span << "\"";
            if (cell.row_span > 1) w << " rowSpan=\"" << cell.row_span << "\"";
            if (cell.h_merge) w << " hMerge=\"1\"";
            if (cell.v_merge) w << " vMerge=\"1\"";
            w << "><a:txBody><a:bodyPr/><a:lstStyle/>";
            Text rem = cell.text;
            for (;;) {
                auto nl = rem.find('\n');
                Text line = (nl == Text::npos) ? rem : rem.substr(0, nl);
                if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
                w << "<a:p>";
                if (!cell.alignment.empty()) {
                    Text a = normalize_alignment_attr(cell.alignment);
                    if (!a.empty()) w << "<a:pPr algn=\"" << a << "\"/>";
                }
                if (!line.empty()) {
                    w << "<a:r><a:rPr lang=\"en-US\"";
                    if (cell.has_size_pt100 && cell.size_pt100 > 0) w << " sz=\"" << cell.size_pt100 << "\"";
                    if (cell.has_bold) w << " b=\"" << (cell.bold ? "1" : "0") << "\"";
                    if (cell.has_italic) w << " i=\"" << (cell.italic ? "1" : "0") << "\"";
                    w << " dirty=\"0\">";
                    if (cell.has_text_color && !cell.text_color.empty())
                        w << "<a:solidFill><a:srgbClr val=\"" << cell.text_color << "\"/></a:solidFill>";
                    if (!cell.font.empty()) {
                        w << "<a:latin typeface=\""; w.escape(cell.font); w << "\"/>";
                    }
                    w << "</a:rPr><a:t>";
                    w.escape(line);
                    w << "</a:t></a:r>";
                }
                w << "<a:endParaRPr lang=\"en-US\"";
                if (cell.has_size_pt100 && cell.size_pt100 > 0) w << " sz=\"" << cell.size_pt100 << "\"";
                if (cell.has_bold) w << " b=\"" << (cell.bold ? "1" : "0") << "\"";
                w << "/></a:p>";
                if (nl == Text::npos) break;
                rem = rem.substr(nl + 1);
            }
            w << "</a:txBody><a:tcPr";
            if (cell.has_mar_l) w << " marL=\"" << std::max<int64_t>(0, cell.mar_l_emu) << "\"";
            if (cell.has_mar_r) w << " marR=\"" << std::max<int64_t>(0, cell.mar_r_emu) << "\"";
            if (cell.has_mar_t) w << " marT=\"" << std::max<int64_t>(0, cell.mar_t_emu) << "\"";
            if (cell.has_mar_b) w << " marB=\"" << std::max<int64_t>(0, cell.mar_b_emu) << "\"";
            if (!cell.vertical_alignment.empty()) {
                Text va = normalize_anchor_attr(cell.vertical_alignment);
                if (!va.empty()) w << " anchor=\"" << va << "\"";
            }
            if (cell.has_fill_color && !cell.fill_color.empty()) {
                w << "><a:solidFill><a:srgbClr val=\"" << cell.fill_color << "\"/></a:solidFill></a:tcPr>";
            } else {
                w << "/>";
            }
            w << "</a:tc>";
        }
        w << "</a:tr>";
    }
    w << "</a:tbl>";
}

// Splice updated <a:tbl> AND sync graphicFrame p:xfrm ext@cx/ext@cy to exact sums.
auto write_updated_table_and_extents(Environment& env, Text xml, const DeckShapeNode& node,
                                     std::size_t tbl_start, std::size_t tbl_end,
                                     const TblModel& model, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    int64_t total_w = 0, total_h = 0;
    for (std::size_t c = 0; c < model.cols; ++c) total_w += std::max<int64_t>(0, model.col_widths[c]);
    for (std::size_t r = 0; r < model.rows; ++r) total_h += std::max<int64_t>(0, model.row_heights[r]);

    Writer tw(env);
    write_table_xml(tw, model);
    if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);

    ShapeXfrm nx = node.xfrm;
    nx.present = true; nx.has_off = true; nx.has_ext = true;
    nx.cx = total_w; nx.cy = total_h;
    Writer xw(env);
    write_xfrm_xml(xw, "p:xfrm", nx);
    if (!xw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer out(env);
    if (node.has_xfrm_span && node.xfrm_start < tbl_start) {
        out << xml.substr(0, node.xfrm_start) << xw.text()
            << xml.substr(node.xfrm_end, tbl_start - node.xfrm_end) << tw.text()
            << xml.substr(tbl_end);
    } else if (node.has_xfrm_span && tbl_end <= node.xfrm_start) {
        out << xml.substr(0, tbl_start) << tw.text()
            << xml.substr(tbl_end, node.xfrm_start - tbl_end) << xw.text()
            << xml.substr(node.xfrm_end);
    } else {
        out << xml.substr(0, tbl_start) << tw.text() << xml.substr(tbl_end);
    }
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, out.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(out.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

} // namespace
} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

auto Document::add_deck_table(HybridTxEngine* writer, const DeckAddTableSpec& spec,
                              Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.rows.empty())
        return std::unexpected(InternalError::InvalidArgument);

    std::size_t max_cols = 0;
    for (const auto& r : spec.rows) max_cols = std::max(max_cols, r.cells.size());
    if (max_cols == 0) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    if (auto r = resolve_slide_locator(info, spec.slide_locator, slide_idx); !r) return std::unexpected(r.error());
    Text slide_uri = info.resolve_slide_uri(slide_idx);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    SlideShapeTree tree(env);
    if (auto r = parse_slide_shape_tree(env, arena, sblob->text(), tree, token); !r) return std::unexpected(r.error());
    if (auto ok = tree.check_integrity(); !ok) return std::unexpected(ok.error());

    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
        return std::unexpected(InternalError::InvalidArgument);
    const int64_t x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    const int64_t y = spec.bounds.has_y ? spec.bounds.y_emu : 1828800;
    const int64_t w = spec.bounds.has_w ? spec.bounds.w_emu : 6400800;
    int64_t h = 0;
    if (spec.bounds.has_h) {
        h = spec.bounds.h_emu;
    } else {
        const int64_t default_rh = (spec.rows.size() <= 6) ? 342900 : 274320;
        const int64_t desired_h = default_rh * static_cast<int64_t>(spec.rows.size());
        const int64_t avail_h = (info.height_emu > y + 228600) ? (info.height_emu - y - 228600) : 4572000;
        h = std::min(desired_h, std::max<int64_t>(avail_h, 914400));
    }

    TblModel m(env);
    m.header_row = spec.header_row;
    m.style_id = spec.style_id;
    m.rows = spec.rows.size();
    m.cols = max_cols;
    const int64_t cw = w / static_cast<int64_t>(max_cols);
    const int64_t rh = h / static_cast<int64_t>(spec.rows.size());
    for (std::size_t c = 0; c < max_cols; ++c) {
        if (auto p = m.col_widths.push(c + 1 == max_cols ? w - cw * static_cast<int64_t>(max_cols - 1) : cw); !p)
            return std::unexpected(p.error());
    }
    int32_t header_sz = 1400;
    int32_t body_sz = 1400;
    for (std::size_t r = 0; r < spec.rows.size(); ++r) {
        const int64_t this_rh = (r + 1 == spec.rows.size()) ? (h - rh * static_cast<int64_t>(spec.rows.size() - 1)) : rh;
        if (auto p = m.row_heights.push(this_rh); !p)
            return std::unexpected(p.error());
        int64_t mar_lr = 0, mar_tb = 0;
        choose_table_margins(this_rh, mar_lr, mar_tb);
        for (std::size_t c = 0; c < max_cols; ++c) {
            Text cell_text{};
            if (c < spec.rows[r].cells.size()) cell_text = spec.rows[r].cells[c];
            const int32_t fit_sz = compute_cell_fit_sz_pt100(cell_text, m.col_widths[c], this_rh, mar_lr, mar_tb);
            if (r == 0 && spec.header_row) header_sz = std::min(header_sz, fit_sz);
            else body_sz = std::min(body_sz, fit_sz);
        }
    }
    for (std::size_t r = 0; r < spec.rows.size(); ++r) {
        int64_t mar_lr = 0, mar_tb = 0;
        choose_table_margins(m.row_heights[r], mar_lr, mar_tb);
        const int32_t row_sz = (r == 0 && spec.header_row) ? header_sz : body_sz;
        for (std::size_t c = 0; c < max_cols; ++c) {
            TblCell tc{};
            if (c < spec.rows[r].cells.size()) tc.text = spec.rows[r].cells[c];
            if (r == 0 && spec.header_row) { tc.has_bold = true; tc.bold = true; }
            tc.has_size_pt100 = true;
            tc.size_pt100 = row_sz;
            tc.has_mar_l = true; tc.mar_l_emu = mar_lr;
            tc.has_mar_r = true; tc.mar_r_emu = mar_lr;
            tc.has_mar_t = true; tc.mar_t_emu = mar_tb;
            tc.has_mar_b = true; tc.mar_b_emu = mar_tb;
            tc.vertical_alignment = "ctr";
            if (auto p = m.cells.push(tc); !p) return std::unexpected(p.error());
        }
    }

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm fx{};
    fx.present = true; fx.has_off = true; fx.has_ext = true;
    fx.x = x; fx.y = y; fx.cx = w; fx.cy = h;

    Writer fw(env);
    fw << "<p:graphicFrame><p:nvGraphicFramePr>"
       << "<p:cNvPr id=\"" << new_id << "\" name=\"Table " << new_id << "\"/>"
       << "<p:cNvGraphicFramePr><a:graphicFrameLocks noGrp=\"1\"/></p:cNvGraphicFramePr><p:nvPr/>"
       << "</p:nvGraphicFramePr>";
    write_xfrm_xml(fw, "p:xfrm", fx);
    fw << "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\">";
    write_table_xml(fw, m);
    fw << "</a:graphicData></a:graphic></p:graphicFrame>";
    if (!fw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, fw.text(), updated, token); !r) return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

auto Document::update_deck_table_cells(HybridTxEngine* writer, const DeckUpdateTableCellsSpec& spec,
                                       Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    // Preflight all cell colors and sizes before touching any part.
    SlabArena arena(env.memory, Budget::staging);
    for (const auto& cs : spec.cell_styles) {
        if (cs.has_fill_color) { Text dummy; if (auto r = copy_upper_hex_or_fail(arena, cs.fill_color, dummy); !r) return std::unexpected(r.error()); }
        if (cs.has_text_color) { Text dummy; if (auto r = copy_upper_hex_or_fail(arena, cs.text_color, dummy); !r) return std::unexpected(r.error()); }
        if (!cs.alignment.empty() && normalize_alignment_attr(cs.alignment).empty())
            return std::unexpected(InternalError::InvalidArgument);
        if (!cs.vertical_alignment.empty() && normalize_anchor_attr(cs.vertical_alignment).empty())
            return std::unexpected(InternalError::InvalidArgument);
    }

    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, {}, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    // Bounds check before mutating model.
    if (!spec.col_widths_emu.empty() && spec.col_widths_emu.size() != m.cols)
        return std::unexpected(InternalError::InvalidArgument);
    if (!spec.row_heights_emu.empty() && spec.row_heights_emu.size() != m.rows)
        return std::unexpected(InternalError::InvalidArgument);
    for (std::size_t ri = 0; ri < spec.rows.size(); ++ri) {
        if (spec.start_row0 + ri >= m.rows) return std::unexpected(InternalError::InvalidArgument);
        if (spec.start_col0 + spec.rows[ri].cells.size() > m.cols) return std::unexpected(InternalError::InvalidArgument);
    }
    for (const auto& cs : spec.cell_styles) {
        if (cs.row0 >= m.rows || cs.col0 >= m.cols) return std::unexpected(InternalError::InvalidArgument);
    }

    uint32_t updated_count = 0;
    for (std::size_t c = 0; c < spec.col_widths_emu.size(); ++c) {
        if (spec.col_widths_emu[c] <= 0) return std::unexpected(InternalError::InvalidArgument);
        m.col_widths[c] = spec.col_widths_emu[c];
        ++updated_count;
    }
    for (std::size_t r = 0; r < spec.row_heights_emu.size(); ++r) {
        if (spec.row_heights_emu[r] <= 0) return std::unexpected(InternalError::InvalidArgument);
        m.row_heights[r] = spec.row_heights_emu[r];
        ++updated_count;
    }
    for (std::size_t ri = 0; ri < spec.rows.size(); ++ri) {
        for (std::size_t ci = 0; ci < spec.rows[ri].cells.size(); ++ci) {
            m.at(spec.start_row0 + ri, spec.start_col0 + ci).text = spec.rows[ri].cells[ci];
            ++updated_count;
        }
    }
    for (const auto& cs : spec.cell_styles) {
        auto& cell = m.at(cs.row0, cs.col0);
        if (cs.has_fill_color) {
            if (auto r = copy_upper_hex_or_fail(arena, cs.fill_color, cell.fill_color); !r) return std::unexpected(r.error());
            cell.has_fill_color = true;
        }
        if (cs.has_text_color) {
            if (auto r = copy_upper_hex_or_fail(arena, cs.text_color, cell.text_color); !r) return std::unexpected(r.error());
            cell.has_text_color = true;
        }
        if (cs.has_bold) { cell.has_bold = true; cell.bold = cs.bold; }
        if (cs.has_italic) { cell.has_italic = true; cell.italic = cs.italic; }
        if (cs.has_size_pt100) { cell.has_size_pt100 = true; cell.size_pt100 = cs.size_pt100; }
        if (!cs.font.empty()) cell.font = cs.font;
        if (!cs.alignment.empty()) cell.alignment = cs.alignment;
        if (!cs.vertical_alignment.empty()) cell.vertical_alignment = cs.vertical_alignment;
        ++updated_count;
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, m, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return updated_count;
}

auto Document::merge_deck_table_cells(HybridTxEngine* writer, const DeckMergeTableCellsSpec& spec,
                                      Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    const bool has_end = spec.has_end_row0 && spec.has_end_col0;
    const bool has_span = spec.has_row_span || spec.has_col_span;
    if (!has_end && !has_span) return std::unexpected(InternalError::InvalidArgument);

    const uint32_t er = has_end ? spec.end_row0 : (spec.start_row0 + (spec.has_row_span ? spec.row_span : 1u) - 1u);
    const uint32_t ec = has_end ? spec.end_col0 : (spec.start_col0 + (spec.has_col_span ? spec.col_span : 1u) - 1u);
    if (er < spec.start_row0 || ec < spec.start_col0) return std::unexpected(InternalError::InvalidArgument);
    if (er == spec.start_row0 && ec == spec.start_col0) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, {}, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    if (er >= m.rows || ec >= m.cols) return std::unexpected(InternalError::InvalidArgument);
    for (uint32_t r = spec.start_row0; r <= er; ++r) {
        for (uint32_t c = spec.start_col0; c <= ec; ++c) {
            const auto& cell = m.at(r, c);
            if (cell.grid_span > 1 || cell.row_span > 1 || cell.h_merge || cell.v_merge)
                return std::unexpected(InternalError::Conflict);
        }
    }

    const uint32_t rspan = er - spec.start_row0 + 1u;
    const uint32_t cspan = ec - spec.start_col0 + 1u;
    for (uint32_t r = spec.start_row0; r <= er; ++r) {
        for (uint32_t c = spec.start_col0; c <= ec; ++c) {
            auto& cell = m.at(r, c);
            if (r == spec.start_row0 && c == spec.start_col0) {
                cell.row_span = rspan;
                cell.grid_span = cspan;
            } else {
                cell.row_span = 1;
                cell.grid_span = 1;
                cell.h_merge = (c > spec.start_col0);
                cell.v_merge = (r > spec.start_row0);
            }
        }
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, m, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::insert_deck_table_rows(HybridTxEngine* writer, const DeckInsertTableRowsSpec& spec,
                                      Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.rows.empty())
        return std::unexpected(InternalError::InvalidArgument);

    const bool adjust = eq_ascii(spec.merge_policy, "adjust") || eq_ascii(spec.merge_policy, "expand");
    if (!spec.merge_policy.empty() && !eq_ascii(spec.merge_policy, "reject") && !adjust)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());
    if (spec.index_row0 > m.rows) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_copy_style_from_row0 && spec.copy_style_from_row0 >= m.rows)
        return std::unexpected(InternalError::InvalidArgument);

    // Check vertical merges crossing insertion point.
    for (std::size_t r = 0; r < spec.index_row0; ++r) {
        for (std::size_t c = 0; c < m.cols; ++c) {
            const auto& cell = m.at(r, c);
            if (cell.row_span > 1 && r + cell.row_span > spec.index_row0) {
                if (!adjust) return std::unexpected(InternalError::Conflict);
            }
        }
    }

    const uint32_t add_n = static_cast<uint32_t>(spec.rows.size());
    const int64_t new_h = (spec.has_height_emu && spec.height_emu > 0)
        ? spec.height_emu
        : (m.rows > 0 ? m.row_heights[std::min<std::size_t>(spec.index_row0, m.rows - 1)] : 370840);

    TblModel nm(env);
    nm.header_row = m.header_row; nm.band_row = m.band_row; nm.style_id = m.style_id;
    nm.rows = m.rows + add_n; nm.cols = m.cols;
    for (std::size_t c = 0; c < m.cols; ++c) {
        if (auto p = nm.col_widths.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    auto emit_orig_row = [&](std::size_t r) -> Expected<void> {
        if (auto p = nm.row_heights.push(m.row_heights[r]); !p) return p;
        for (std::size_t c = 0; c < m.cols; ++c) {
            TblCell tc = m.at(r, c);
            if (adjust && r < spec.index_row0 && tc.row_span > 1 && r + tc.row_span > spec.index_row0)
                tc.row_span += add_n;
            if (auto p = nm.cells.push(tc); !p) return p;
        }
        return {};
    };
    for (std::size_t r = 0; r < spec.index_row0; ++r) {
        if (auto p = emit_orig_row(r); !p) return std::unexpected(p.error());
    }
    for (std::size_t ri = 0; ri < add_n; ++ri) {
        if (auto p = nm.row_heights.push(new_h); !p) return std::unexpected(p.error());
        for (std::size_t c = 0; c < m.cols; ++c) {
            TblCell tc{};
            if (spec.has_copy_style_from_row0) {
                copy_cell_style(tc, m.at(spec.copy_style_from_row0, c));
            } else if (m.rows > 0) {
                const std::size_t ref_r = (spec.index_row0 < m.rows) ? spec.index_row0 : (m.rows - 1);
                const auto& ref = m.at(ref_r, c);
                tc.has_size_pt100 = ref.has_size_pt100; tc.size_pt100 = ref.size_pt100;
                tc.has_mar_l = ref.has_mar_l; tc.mar_l_emu = ref.mar_l_emu;
                tc.has_mar_r = ref.has_mar_r; tc.mar_r_emu = ref.mar_r_emu;
                tc.has_mar_t = ref.has_mar_t; tc.mar_t_emu = ref.mar_t_emu;
                tc.has_mar_b = ref.has_mar_b; tc.mar_b_emu = ref.mar_b_emu;
                tc.vertical_alignment = ref.vertical_alignment;
            }
            if (c < spec.rows[ri].cells.size()) tc.text = spec.rows[ri].cells[c];
            // If inserted inside a vertical merge under adjust policy, mark vMerge.
            if (adjust && spec.index_row0 > 0 && spec.index_row0 < m.rows && m.at(spec.index_row0, c).v_merge) {
                tc.v_merge = true;
                tc.h_merge = m.at(spec.index_row0, c).h_merge;
            }
            if (auto p = nm.cells.push(tc); !p) return std::unexpected(p.error());
        }
    }
    for (std::size_t r = spec.index_row0; r < m.rows; ++r) {
        if (auto p = emit_orig_row(r); !p) return std::unexpected(p.error());
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, nm, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return add_n;
}

auto Document::delete_deck_table_rows(HybridTxEngine* writer, const DeckDeleteTableRowsSpec& spec,
                                      Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.count == 0)
        return std::unexpected(InternalError::InvalidArgument);

    const bool adjust = eq_ascii(spec.merge_policy, "adjust") || eq_ascii(spec.merge_policy, "shrink");
    if (!spec.merge_policy.empty() && !eq_ascii(spec.merge_policy, "reject") && !adjust)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    if (spec.index_row0 >= m.rows || spec.index_row0 + spec.count > m.rows)
        return std::unexpected(InternalError::InvalidArgument);
    if (spec.count >= m.rows) return std::unexpected(InternalError::Conflict);

    const std::size_t d_start = spec.index_row0;
    const std::size_t d_end = spec.index_row0 + spec.count;

    // Check vertical merges touching the deleted range.
    for (std::size_t r = 0; r < m.rows; ++r) {
        for (std::size_t c = 0; c < m.cols; ++c) {
            const auto& cell = m.at(r, c);
            if (cell.row_span <= 1) continue;
            const std::size_t me = r + cell.row_span;
            const bool overlaps = (r < d_end && me > d_start);
            const bool fully_deleted = (r >= d_start && me <= d_end);
            if (overlaps && !fully_deleted && !adjust) return std::unexpected(InternalError::Conflict);
        }
    }

    TblModel nm(env);
    nm.header_row = m.header_row; nm.band_row = m.band_row; nm.style_id = m.style_id;
    nm.rows = m.rows - spec.count; nm.cols = m.cols;
    for (std::size_t c = 0; c < m.cols; ++c) {
        if (auto p = nm.col_widths.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    // Track surviving adjusted anchors when anchor row itself was deleted.
    for (std::size_t r = 0; r < m.rows; ++r) {
        if (r >= d_start && r < d_end) continue;
        if (auto p = nm.row_heights.push(m.row_heights[r]); !p) return std::unexpected(p.error());
        for (std::size_t c = 0; c < m.cols; ++c) {
            TblCell tc = m.at(r, c);
            if (adjust && tc.row_span > 1) {
                const std::size_t me = r + tc.row_span;
                if (r < d_start && me > d_start) {
                    const std::size_t overlap = std::min(me, d_end) - d_start;
                    tc.row_span = static_cast<uint32_t>(tc.row_span - overlap);
                }
            }
            // If anchor was inside deleted rows and this is the first surviving row of the merge, promote it.
            if (adjust && r == d_end && tc.v_merge) {
                std::size_t ar = d_start;
                while (ar > 0 && m.at(ar, c).v_merge) --ar;
                if (ar >= d_start && ar < d_end) {
                    const auto& anc = m.at(ar, c);
                    const std::size_t remaining = (ar + anc.row_span) - d_end;
                    tc.v_merge = false;
                    tc.row_span = static_cast<uint32_t>(std::max<std::size_t>(1, remaining));
                    tc.grid_span = anc.grid_span;
                    if (tc.text.empty()) tc.text = anc.text;
                }
            }
            if (auto p = nm.cells.push(tc); !p) return std::unexpected(p.error());
        }
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, nm, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return spec.count;
}

auto Document::insert_deck_table_columns(HybridTxEngine* writer, const DeckInsertTableColumnsSpec& spec,
                                         Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.count == 0)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    const uint32_t ins_col = spec.has_index_col0 ? spec.index_col0 : static_cast<uint32_t>(m.cols);
    if (ins_col > m.cols) return std::unexpected(InternalError::InvalidArgument);
    const int64_t new_w = (spec.has_width_emu && spec.width_emu > 0)
        ? spec.width_emu
        : (m.cols > 0 ? m.col_widths[std::min<std::size_t>(ins_col, m.cols - 1)] : 914400);

    TblModel nm(env);
    nm.header_row = m.header_row; nm.band_row = m.band_row; nm.style_id = m.style_id;
    nm.rows = m.rows; nm.cols = m.cols + spec.count;
    for (std::size_t c = 0; c < ins_col; ++c) {
        if (auto p = nm.col_widths.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    for (uint32_t k = 0; k < spec.count; ++k) {
        if (auto p = nm.col_widths.push(new_w); !p) return std::unexpected(p.error());
    }
    for (std::size_t c = ins_col; c < m.cols; ++c) {
        if (auto p = nm.col_widths.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    for (std::size_t r = 0; r < m.rows; ++r) {
        if (auto p = nm.row_heights.push(m.row_heights[r]); !p) return std::unexpected(p.error());
        for (std::size_t c = 0; c < ins_col; ++c) {
            TblCell tc = m.at(r, c);
            if (tc.grid_span > 1 && c + tc.grid_span > ins_col) tc.grid_span += spec.count;
            if (auto p = nm.cells.push(tc); !p) return std::unexpected(p.error());
        }
        for (uint32_t k = 0; k < spec.count; ++k) {
            TblCell tc{};
            if (m.cols > 0) {
                const std::size_t ref_c = (ins_col > 0) ? (ins_col - 1) : 0;
                const auto& ref = m.at(r, ref_c);
                tc.has_size_pt100 = ref.has_size_pt100; tc.size_pt100 = ref.size_pt100;
                tc.has_mar_l = ref.has_mar_l; tc.mar_l_emu = ref.mar_l_emu;
                tc.has_mar_r = ref.has_mar_r; tc.mar_r_emu = ref.mar_r_emu;
                tc.has_mar_t = ref.has_mar_t; tc.mar_t_emu = ref.mar_t_emu;
                tc.has_mar_b = ref.has_mar_b; tc.mar_b_emu = ref.mar_b_emu;
                tc.vertical_alignment = ref.vertical_alignment;
            }
            if (k == 0 && r < spec.values.size()) tc.text = spec.values[r];
            if (ins_col > 0 && ins_col < m.cols && m.at(r, ins_col).h_merge) {
                tc.h_merge = true;
                tc.v_merge = m.at(r, ins_col).v_merge;
            }
            if (auto p = nm.cells.push(tc); !p) return std::unexpected(p.error());
        }
        for (std::size_t c = ins_col; c < m.cols; ++c) {
            if (auto p = nm.cells.push(m.at(r, c)); !p) return std::unexpected(p.error());
        }
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, nm, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return spec.count;
}

auto Document::delete_deck_table_columns(HybridTxEngine* writer, const DeckDeleteTableColumnsSpec& spec,
                                         Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.count == 0)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, arena, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    if (spec.index_col0 >= m.cols || spec.index_col0 + spec.count > m.cols)
        return std::unexpected(InternalError::InvalidArgument);
    if (spec.count >= m.cols) return std::unexpected(InternalError::Conflict);

    const std::size_t d_start = spec.index_col0;
    const std::size_t d_end = spec.index_col0 + spec.count;

    TblModel nm(env);
    nm.header_row = m.header_row; nm.band_row = m.band_row; nm.style_id = m.style_id;
    nm.rows = m.rows; nm.cols = m.cols - spec.count;
    for (std::size_t c = 0; c < m.cols; ++c) {
        if (c >= d_start && c < d_end) continue;
        if (auto p = nm.col_widths.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    for (std::size_t r = 0; r < m.rows; ++r) {
        if (auto p = nm.row_heights.push(m.row_heights[r]); !p) return std::unexpected(p.error());
        for (std::size_t c = 0; c < m.cols; ++c) {
            if (c >= d_start && c < d_end) continue;
            TblCell tc = m.at(r, c);
            if (tc.grid_span > 1 && c < d_start && c + tc.grid_span > d_start) {
                const std::size_t overlap = std::min(c + tc.grid_span, d_end) - d_start;
                tc.grid_span = static_cast<uint32_t>(tc.grid_span - overlap);
            }
            if (c == d_end && tc.h_merge) {
                std::size_t ac = d_start;
                while (ac > 0 && m.at(r, ac).h_merge) --ac;
                if (ac >= d_start && ac < d_end) {
                    const auto& anc = m.at(r, ac);
                    const std::size_t remaining = (ac + anc.grid_span) - d_end;
                    tc.h_merge = false;
                    tc.grid_span = static_cast<uint32_t>(std::max<std::size_t>(1, remaining));
                    tc.row_span = anc.row_span;
                    if (tc.text.empty()) tc.text = anc.text;
                }
            }
            if (auto p = nm.cells.push(tc); !p) return std::unexpected(p.error());
        }
    }

    Blob updated;
    if (auto r = write_updated_table_and_extents(env, sblob.text(), n, ts, te, nm, updated, token); !r)
        return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return spec.count;
}

auto Document::inspect_deck_table(Text slide_locator, Text shape_locator,
                                  DeckTableInspectResult& out, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (slide_locator.empty() || shape_locator.empty())
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena tmp(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, tmp, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, tmp, parts_, info, slide_locator, shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    TblModel m(env);
    std::size_t ts = 0, te = 0;
    if (auto r = parse_table_model(env, tmp, sblob.text(), n, m, ts, te, token); !r)
        return std::unexpected(r.error());

    out.slide_index = slide_idx;
    out.slide_id = info.slides[slide_idx].id;
    out.shape_id = n.shape_id;
    auto nm = copy_text(out.strings, n.name);
    auto st = copy_text(out.strings, m.style_id);
    if (!nm || !st) return std::unexpected(InternalError::BudgetExceeded);
    out.shape_name = *nm;
    out.style_id = *st;
    out.rows = static_cast<uint32_t>(m.rows);
    out.cols = static_cast<uint32_t>(m.cols);
    out.header_row = m.header_row;
    for (std::size_t c = 0; c < m.cols; ++c) {
        if (auto p = out.col_widths_emu.push(m.col_widths[c]); !p) return std::unexpected(p.error());
    }
    for (std::size_t r = 0; r < m.rows; ++r) {
        if (auto p = out.row_heights_emu.push(m.row_heights[r]); !p) return std::unexpected(p.error());
        for (std::size_t c = 0; c < m.cols; ++c) {
            const auto& cell = m.at(r, c);
            if (cell.grid_span > 1 || cell.row_span > 1) {
                DeckTableMergeInfo mg{static_cast<uint32_t>(r), static_cast<uint32_t>(c),
                                      static_cast<uint32_t>(r + cell.row_span - 1),
                                      static_cast<uint32_t>(c + cell.grid_span - 1)};
                if (auto p = out.merges.push(mg); !p) return std::unexpected(p.error());
            }
            DeckTableCellInfo ci{};
            ci.row = static_cast<uint32_t>(r);
            ci.col = static_cast<uint32_t>(c);
            auto tc = copy_text(out.strings, cell.text);
            auto fc = copy_text(out.strings, cell.fill_color);
            if (!tc || !fc) return std::unexpected(InternalError::BudgetExceeded);
            ci.text = *tc;
            ci.fill_color = *fc;
            ci.grid_span = cell.grid_span;
            ci.row_span = cell.row_span;
            ci.h_merge = cell.h_merge;
            ci.v_merge = cell.v_merge;
            if (auto p = out.cells.push(ci); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
