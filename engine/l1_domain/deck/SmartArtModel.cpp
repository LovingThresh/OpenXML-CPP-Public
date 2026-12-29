/**
 * @file SmartArtModel.cpp
 * @brief Read diagram parts, associate drawing shapes and inspect the logical tree.
 */

#include "SmartArtInternal.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::smartart {

bool is_logical_point_type(Text type) noexcept {
    return type.empty() || type == "node" || type == "asst";
}

Text find_rel_attr_value(const opc::Event& ev, Text local_name) noexcept {
    for (auto [k, v] : ev.attributes) {
        auto sep = k.rfind('\x1f');
        if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == local_name) {
            return v;
        }
    }
    return {};
}

auto parse_rel_ids_in_node(Environment& env, SlabArena& arena, Text slide_xml, const DeckShapeNode& node,
                           SmartArtRelIds& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, slide_xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_node = false;
    unsigned node_depth = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - slide_xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_node && off == node.start_off) {
                in_node = true;
                node_depth = ev->depth;
            } else if (in_node && is_dgm_ns(ev->ns()) && ev->local() == "relIds") {
                auto dm = copy_text(arena, find_rel_attr_value(*ev, "dm"));
                auto lo = copy_text(arena, find_rel_attr_value(*ev, "lo"));
                auto qs = copy_text(arena, find_rel_attr_value(*ev, "qs"));
                auto cs = copy_text(arena, find_rel_attr_value(*ev, "cs"));
                if (!dm || !lo || !qs || !cs) return std::unexpected(InternalError::BudgetExceeded);
                out.dm_rid = *dm;
                out.lo_rid = *lo;
                out.qs_rid = *qs;
                out.cs_rid = *cs;
                break;
            }
        } else if (ev->kind == opc::Event::Kind::End && in_node && ev->depth == node_depth) {
            break;
        }
    }
    return {};
}

void record_color_from_attr(SlabArena& arena, Text srgb_val, Text& dest) noexcept {
    Text norm{};
    if (!dest.empty() || !parse_hex_color(srgb_val, norm)) return;
    if (auto up = copy_upper_hex6(arena, norm); up) dest = *up;
}

auto parse_diagram_data(Environment& env, SlabArena& arena, Text xml,
                        DiagramDataModel& out, Cancel cancel) noexcept -> Expected<void> {
    out.xml = xml;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    bool in_pt = false;
    unsigned pt_depth = 0;
    DiagramPt cur_pt{};
    bool in_sppr = false;
    unsigned sppr_depth = 0;
    bool in_ln = false;
    unsigned ln_depth = 0;
    bool in_t = false;
    unsigned t_depth = 0;
    bool in_p = false;
    bool in_rpr = false;
    bool in_draw_t = false;
    unsigned para_count = 0;
    String tbuf(env.memory, Budget::staging);

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            Text ns = ev->ns();
            Text loc = ev->local();
            if (is_dsp_ns(ns) && loc == "dataModelExt") {
                Text rid = ev->attr("relId");
                if (!rid.empty() && out.drawing_ext_rid.empty()) {
                    auto rc = copy_text(arena, rid);
                    if (!rc) return std::unexpected(rc.error());
                    out.drawing_ext_rid = *rc;
                }
            } else if (!in_pt && is_dgm_ns(ns) && loc == "pt") {
                in_pt = true;
                pt_depth = ev->depth;
                cur_pt = DiagramPt{};
                cur_pt.start_off = off;
                std::size_t after_gt = off;
                bool sc = false;
                if (!find_start_tag_end(xml, off, after_gt, sc)) return std::unexpected(InternalError::InvalidXml);
                cur_pt.inner_start = after_gt;
                cur_pt.self_closing = sc;
                auto mid = copy_text(arena, ev->attr("modelId"));
                if (!mid) return std::unexpected(mid.error());
                cur_pt.model_id = *mid;
                Text ty = ev->attr("type");
                if (ty.empty()) ty = "node";
                auto tyc = copy_text(arena, ty);
                if (!tyc) return std::unexpected(tyc.error());
                cur_pt.type = *tyc;
                if (cur_pt.type == "doc" && out.doc_model_id.empty()) out.doc_model_id = cur_pt.model_id;
                tbuf.clear();
                para_count = 0;
            } else if (in_pt && ev->depth == pt_depth + 1 && is_dgm_ns(ns)) {
                if (loc == "prSet") {
                    cur_pt.pr_set = {true, off, 0};
                    Text lo = ev->attr("loTypeId");
                    if (!lo.empty()) {
                        auto lc = copy_text(arena, lo);
                        if (!lc) return std::unexpected(lc.error());
                        cur_pt.lo_type_id = *lc;
                        if (cur_pt.type == "doc" && out.lo_type_id.empty()) out.lo_type_id = *lc;
                    }
                    Text pa = ev->attr("presAssocID");
                    if (!pa.empty()) {
                        auto pc = copy_text(arena, pa);
                        if (!pc) return std::unexpected(pc.error());
                        cur_pt.pres_assoc_id = *pc;
                    }
                } else if (loc == "spPr") {
                    in_sppr = true;
                    sppr_depth = ev->depth;
                    cur_pt.sp_pr = {true, off, 0};
                } else if (loc == "t") {
                    in_t = true;
                    t_depth = ev->depth;
                    cur_pt.t_span = {true, off, 0};
                } else if (loc == "extLst") {
                    cur_pt.ext_lst = {true, off, 0};
                }
            } else if (in_sppr && is_draw_ns(ns)) {
                if (loc == "ln") {
                    in_ln = true;
                    ln_depth = ev->depth;
                } else if (loc == "srgbClr") {
                    if (in_ln) record_color_from_attr(arena, ev->attr("val"), cur_pt.line_color);
                    else record_color_from_attr(arena, ev->attr("val"), cur_pt.fill_color);
                }
            } else if (in_t && is_draw_ns(ns)) {
                if (loc == "p") {
                    if (para_count > 0) (void)tbuf.append("\n");
                    ++para_count;
                    in_p = true;
                } else if (in_p && loc == "rPr") {
                    in_rpr = true;
                } else if (in_rpr && loc == "srgbClr") {
                    record_color_from_attr(arena, ev->attr("val"), cur_pt.text_color);
                } else if (in_p && loc == "t") {
                    in_draw_t = true;
                } else if (in_p && loc == "br") {
                    (void)tbuf.append("\n");
                }
            } else if (!in_pt && is_dgm_ns(ns) && loc == "cxn") {
                DiagramCxn c{};
                auto mid = copy_text(arena, ev->attr("modelId"));
                auto ty = copy_text(arena, ev->attr("type").empty() ? Text{"parOf"} : ev->attr("type"));
                auto s = copy_text(arena, ev->attr("srcId"));
                auto d = copy_text(arena, ev->attr("destId"));
                if (!mid || !ty || !s || !d) return std::unexpected(InternalError::BudgetExceeded);
                c.model_id = *mid;
                c.type = *ty;
                c.src_id = *s;
                c.dest_id = *d;
                parse_u32(ev->attr("srcOrd"), c.src_ord);
                parse_u32(ev->attr("destOrd"), c.dest_ord);
                if (auto p = out.cxns.push(c); !p) return std::unexpected(p.error());
            }
        } else if (ev->kind == opc::Event::Kind::Text) {
            if (in_draw_t) (void)pull.append_text(*ev, tbuf);
        } else if (ev->kind == opc::Event::Kind::End) {
            Text ns = ev->ns();
            Text loc = ev->local();
            const std::size_t end_off = off + ev->bytes.size();
            if (in_pt) {
                if (in_draw_t && is_draw_ns(ns) && loc == "t") {
                    in_draw_t = false;
                } else if (in_rpr && is_draw_ns(ns) && loc == "rPr") {
                    in_rpr = false;
                } else if (in_p && is_draw_ns(ns) && loc == "p") {
                    in_p = false;
                } else if (in_t && ev->depth == t_depth && is_dgm_ns(ns) && loc == "t") {
                    cur_pt.t_span.end = end_off;
                    in_t = false;
                } else if (in_ln && ev->depth == ln_depth && is_draw_ns(ns) && loc == "ln") {
                    in_ln = false;
                } else if (in_sppr && ev->depth == sppr_depth && is_dgm_ns(ns) && loc == "spPr") {
                    cur_pt.sp_pr.end = end_off;
                    in_sppr = false;
                } else if (ev->depth == pt_depth + 1 && is_dgm_ns(ns) && loc == "prSet") {
                    cur_pt.pr_set.end = end_off;
                } else if (ev->depth == pt_depth + 1 && is_dgm_ns(ns) && loc == "extLst") {
                    cur_pt.ext_lst.end = end_off;
                } else if (ev->depth == pt_depth && is_dgm_ns(ns) && loc == "pt") {
                    cur_pt.end_off = end_off;
                    cur_pt.inner_end = cur_pt.self_closing ? cur_pt.start_off : off;
                    if (tbuf.size() > 0) {
                        auto tc = copy_text(arena, Text{tbuf.data(), tbuf.size()});
                        if (!tc) return std::unexpected(tc.error());
                        cur_pt.text = *tc;
                    }
                    if (auto p = out.pts.push(cur_pt); !p) return std::unexpected(p.error());
                    in_pt = false;
                }
            }
        }
    }
    return {};
}

auto parse_diagram_drawing(Environment& env, SlabArena& arena, Text xml,
                           DiagramDrawingModel& out, Cancel cancel) noexcept -> Expected<void> {
    out.xml = xml;
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    bool in_sp = false;
    unsigned sp_depth = 0;
    DrawingShape cur{};
    bool in_nv = false;
    bool in_sppr = false;
    unsigned sppr_depth = 0;
    bool in_xfrm = false;
    unsigned xfrm_depth = 0;
    bool in_ln = false;
    unsigned ln_depth = 0;
    bool in_tx = false;
    unsigned tx_depth = 0;
    bool in_rpr = false;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            Text ns = ev->ns();
            Text loc = ev->local();
            if (!in_sp && is_dsp_ns(ns) && loc == "sp") {
                in_sp = true;
                sp_depth = ev->depth;
                cur = DrawingShape{};
                cur.start_off = off;
                auto mid = copy_text(arena, ev->attr("modelId"));
                if (!mid) return std::unexpected(mid.error());
                cur.model_id = *mid;
            } else if (in_sp && ev->depth == sp_depth + 1 && is_dsp_ns(ns)) {
                if (loc == "nvSpPr") {
                    in_nv = true;
                } else if (loc == "spPr") {
                    in_sppr = true;
                    sppr_depth = ev->depth;
                    cur.sp_pr = {true, off, 0};
                } else if (loc == "style") {
                    cur.style_span = {true, off, 0};
                } else if (loc == "txBody") {
                    in_tx = true;
                    tx_depth = ev->depth;
                    cur.tx_body = {true, off, 0};
                } else if (loc == "txXfrm") {
                    cur.tx_xfrm = {true, off, 0};
                } else if (loc == "extLst") {
                    cur.ext_lst = {true, off, 0};
                }
            } else if (in_nv && is_dsp_ns(ns) && loc == "cNvPr") {
                parse_u32(ev->attr("id"), cur.shape_id);
            } else if (in_sppr && is_draw_ns(ns)) {
                if (loc == "xfrm") {
                    in_xfrm = true;
                    xfrm_depth = ev->depth;
                    cur.has_xfrm = true;
                } else if (in_xfrm && loc == "off") {
                    parse_i64(ev->attr("x"), cur.x_emu);
                    parse_i64(ev->attr("y"), cur.y_emu);
                } else if (in_xfrm && loc == "ext") {
                    parse_i64(ev->attr("cx"), cur.cx_emu);
                    parse_i64(ev->attr("cy"), cur.cy_emu);
                } else if (loc == "ln") {
                    in_ln = true;
                    ln_depth = ev->depth;
                } else if (loc == "srgbClr") {
                    if (in_ln) record_color_from_attr(arena, ev->attr("val"), cur.line_color);
                    else record_color_from_attr(arena, ev->attr("val"), cur.fill_color);
                }
            } else if (in_tx && is_draw_ns(ns)) {
                if (loc == "rPr") in_rpr = true;
                else if (in_rpr && loc == "srgbClr") record_color_from_attr(arena, ev->attr("val"), cur.text_color);
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            Text ns = ev->ns();
            Text loc = ev->local();
            const std::size_t end_off = off + ev->bytes.size();
            if (in_sp) {
                if (in_rpr && is_draw_ns(ns) && loc == "rPr") in_rpr = false;
                else if (in_tx && ev->depth == tx_depth && is_dsp_ns(ns) && loc == "txBody") {
                    cur.tx_body.end = end_off;
                    in_tx = false;
                } else if (in_ln && ev->depth == ln_depth && is_draw_ns(ns) && loc == "ln") {
                    in_ln = false;
                } else if (in_xfrm && ev->depth == xfrm_depth && is_draw_ns(ns) && loc == "xfrm") {
                    in_xfrm = false;
                } else if (in_sppr && ev->depth == sppr_depth && is_dsp_ns(ns) && loc == "spPr") {
                    cur.sp_pr.end = end_off;
                    in_sppr = false;
                } else if (in_nv && is_dsp_ns(ns) && loc == "nvSpPr") {
                    in_nv = false;
                } else if (ev->depth == sp_depth + 1 && is_dsp_ns(ns) && loc == "style") {
                    cur.style_span.end = end_off;
                } else if (ev->depth == sp_depth + 1 && is_dsp_ns(ns) && loc == "txXfrm") {
                    cur.tx_xfrm.end = end_off;
                } else if (ev->depth == sp_depth + 1 && is_dsp_ns(ns) && loc == "extLst") {
                    cur.ext_lst.end = end_off;
                } else if (ev->depth == sp_depth && is_dsp_ns(ns) && loc == "sp") {
                    cur.end_off = end_off;
                    cur.inner_end = off;
                    if (auto p = out.shapes.push(cur); !p) return std::unexpected(p.error());
                    in_sp = false;
                }
            }
        }
    }
    return {};
}

// Parse layoutDef uniqueId/name/title from ppt/diagrams/layout*.xml.
auto parse_layout_def_id(Environment& env, SlabArena& arena, Text xml, Text& out_id,
                         Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    Text fallback_name{};
    Text fallback_title{};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start && is_dgm_ns(ev->ns())) {
            if (ev->local() == "layoutDef") {
                Text uid = ev->attr("uniqueId");
                if (!uid.empty()) {
                    auto uc = copy_text(arena, uid);
                    if (!uc) return std::unexpected(uc.error());
                    out_id = *uc;
                    return {};
                }
                Text nm = ev->attr("name");
                if (!nm.empty()) {
                    auto nc = copy_text(arena, nm);
                    if (!nc) return std::unexpected(nc.error());
                    fallback_name = *nc;
                }
            } else if (ev->local() == "title" && fallback_title.empty()) {
                Text val = ev->attr("val");
                if (!val.empty()) {
                    auto vc = copy_text(arena, val);
                    if (!vc) return std::unexpected(vc.error());
                    fallback_title = *vc;
                }
            }
        }
    }
    out_id = !fallback_name.empty() ? fallback_name : fallback_title;
    return {};
}

auto resolve_diagram_parts(Environment& env, SlabArena& arena, const PackageRoot* parts,
                           Text slide_uri, Text slide_xml, const DeckShapeNode& node,
                           SmartArtRelIds& rels_out, Blob& data_blob, Blob& drawing_blob,
                           Blob& layout_blob, Cancel cancel) noexcept -> Expected<void> {
    if (auto r = parse_rel_ids_in_node(env, arena, slide_xml, node, rels_out, cancel); !r)
        return std::unexpected(r.error());
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts, slide_uri, srels, cancel); !r) return std::unexpected(r.error());

    auto resolve = [&](Text rid) -> Text {
        return rid.empty() ? Text{} : find_rel_target_by_id(srels, rid);
    };
    rels_out.data_uri = resolve(rels_out.dm_rid);
    rels_out.layout_uri = resolve(rels_out.lo_rid);
    rels_out.quick_style_uri = resolve(rels_out.qs_rid);
    rels_out.colors_uri = resolve(rels_out.cs_rid);
    if (rels_out.data_uri.empty()) return std::unexpected(InternalError::Stale);

    auto didx = parts->find(rels_out.data_uri);
    if (!didx) return std::unexpected(InternalError::Stale);
    auto db = parts->items[*didx].materialize(parts->store, cancel);
    if (!db) return std::unexpected(db.error());
    data_blob = std::move(*db);

    if (!rels_out.layout_uri.empty()) {
        if (auto lidx = parts->find(rels_out.layout_uri)) {
            if (auto lb = parts->items[*lidx].materialize(parts->store, cancel); lb) {
                layout_blob = std::move(*lb);
            }
        }
    }

    // Resolve drawing.xml: (1) dsp:dataModelExt/@relId via slide rels, (2) data*.xml.rels, (3) slide rels fallback.
    DiagramDataModel probe(env);
    SlabArena probe_arena(env.memory, Budget::staging);
    if (auto pr = parse_diagram_data(env, probe_arena, data_blob.text(), probe, cancel); !pr)
        return std::unexpected(pr.error());
    if (!probe.drawing_ext_rid.empty()) {
        auto ec = copy_text(arena, probe.drawing_ext_rid);
        if (!ec) return std::unexpected(ec.error());
        rels_out.drawing_ext_rid = *ec;
        Text cand = find_rel_target_by_id(srels, probe.drawing_ext_rid);
        if (!cand.empty() && parts->find(cand)) {
            auto dc = copy_text(arena, cand);
            if (!dc) return std::unexpected(dc.error());
            rels_out.drawing_uri = *dc;
        }
    }
    if (rels_out.drawing_uri.empty()) {
        Vec<RelEntry> drels(env.memory, Budget::staging);
        if (parse_rels(env, arena, parts, rels_out.data_uri, drels, cancel)) {
            Text cand = find_rel_target_by_suffix(drels, kDiagramDrawingRelSuffix);
            if (!cand.empty() && parts->find(cand)) {
                auto dc = copy_text(arena, cand);
                if (!dc) return std::unexpected(dc.error());
                rels_out.drawing_uri = *dc;
            }
        }
    }
    if (rels_out.drawing_uri.empty()) {
        uint32_t drw_count = 0;
        Text single_drw{};
        for (std::size_t i = 0; i < srels.size(); ++i) {
            if (!srels[i].external && ends_with_ascii(srels[i].type, kDiagramDrawingRelSuffix) &&
                parts->find(srels[i].resolved)) {
                ++drw_count;
                single_drw = srels[i].resolved;
            }
        }
        if (drw_count == 1) {
            auto dc = copy_text(arena, single_drw);
            if (!dc) return std::unexpected(dc.error());
            rels_out.drawing_uri = *dc;
        } else if (drw_count > 1) {
            Text base = part_basename(rels_out.data_uri); // dataN.xml
            if (starts_with_ascii(base, "data") && ends_with_ascii(base, ".xml")) {
                Text num = base.substr(4, base.size() - 8);
                auto guess = join_text3(arena, part_dir(rels_out.data_uri), "drawing", num);
                if (guess) {
                    auto guess_xml = join_text(arena, *guess, ".xml");
                    if (guess_xml && parts->find(*guess_xml)) rels_out.drawing_uri = *guess_xml;
                }
            }
        }
    }
    if (!rels_out.drawing_uri.empty()) {
        if (auto dr_idx = parts->find(rels_out.drawing_uri)) {
            auto drb = parts->items[*dr_idx].materialize(parts->store, cancel);
            if (!drb) return std::unexpected(drb.error());
            drawing_blob = std::move(*drb);
        }
    }
    return {};
}

int32_t find_drawing_shape_for_pt(const DiagramDataModel& data, const DiagramDrawingModel& drw,
                                  Text logical_id) noexcept {
    // 1. Direct modelId match (preferring shapes with txBody).
    int32_t fallback = -1;
    for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
        if (drw.shapes[i].model_id == logical_id) {
            if (drw.shapes[i].tx_body.present) return static_cast<int32_t>(i);
            if (fallback < 0) fallback = static_cast<int32_t>(i);
        }
    }
    if (fallback >= 0) return fallback;

    // 2. Office presOf connection indirection: cxn(type="presOf", srcId=logical_id, destId=pres_id).
    for (std::size_t c = 0; c < data.cxns.size(); ++c) {
        const auto& cx = data.cxns[c];
        if (cx.type != "presOf" || cx.src_id != logical_id) continue;
        for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
            if (drw.shapes[i].model_id == cx.dest_id) {
                if (drw.shapes[i].tx_body.present) return static_cast<int32_t>(i);
                if (fallback < 0) fallback = static_cast<int32_t>(i);
            }
        }
    }
    if (fallback >= 0) return fallback;

    // 3. prSet presAssocID indirection on pres points.
    for (std::size_t p = 0; p < data.pts.size(); ++p) {
        if (data.pts[p].type != "pres" || data.pts[p].pres_assoc_id != logical_id) continue;
        for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
            if (drw.shapes[i].model_id == data.pts[p].model_id) {
                if (drw.shapes[i].tx_body.present) return static_cast<int32_t>(i);
                if (fallback < 0) fallback = static_cast<int32_t>(i);
            }
        }
    }
    return fallback;
}

// Collect ALL matching drawing shape indices for Tier 1 synchronized text/color edits.
auto collect_drawing_shapes_for_pt(Environment& env, const DiagramDataModel& data,
                                   const DiagramDrawingModel& drw, Text logical_id,
                                   Vec<int32_t>& out) noexcept -> Expected<void> {
    auto push_unique = [&](int32_t idx) noexcept -> Expected<void> {
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (out[i] == idx) return {};
        }
        return out.push(idx);
    };
    for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
        if (drw.shapes[i].model_id == logical_id) {
            if (auto r = push_unique(static_cast<int32_t>(i)); !r) return r;
        }
    }
    for (std::size_t c = 0; c < data.cxns.size(); ++c) {
        const auto& cx = data.cxns[c];
        if (cx.type != "presOf" || cx.src_id != logical_id) continue;
        for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
            if (drw.shapes[i].model_id == cx.dest_id) {
                if (auto r = push_unique(static_cast<int32_t>(i)); !r) return r;
            }
        }
    }
    for (std::size_t p = 0; p < data.pts.size(); ++p) {
        if (data.pts[p].type != "pres" || data.pts[p].pres_assoc_id != logical_id) continue;
        for (std::size_t i = 0; i < drw.shapes.size(); ++i) {
            if (drw.shapes[i].model_id == data.pts[p].model_id) {
                if (auto r = push_unique(static_cast<int32_t>(i)); !r) return r;
            }
        }
    }
    return {};
}

auto build_logical_tree(Environment& env, const DiagramDataModel& data, const DiagramDrawingModel& drw,
                        Vec<LogicalNode>& out, Cancel cancel) noexcept -> Expected<void> {
    if (data.pts.size() == 0) return {};
    Vec<uint8_t> visited(env.memory, Budget::staging);
    for (std::size_t i = 0; i < data.pts.size(); ++i) {
        if (auto p = visited.push(0); !p) return std::unexpected(p.error());
    }

    struct Edge { int32_t dest_pt; uint32_t ord; };
    auto gather_children = [&](Text parent_id, Vec<Edge>& kids) noexcept -> Expected<void> {
        kids.clear();
        for (std::size_t c = 0; c < data.cxns.size(); ++c) {
            const auto& cx = data.cxns[c];
            if (cx.type != "parOf" || cx.src_id != parent_id) continue;
            const int32_t di = data.find_pt(cx.dest_id);
            if (di < 0 || !is_logical_point_type(data.pts[static_cast<std::size_t>(di)].type)) continue;
            if (auto p = kids.push({di, cx.src_ord}); !p) return std::unexpected(p.error());
        }
        std::sort(kids.data(), kids.data() + kids.size(), [](const Edge& a, const Edge& b) {
            return a.ord != b.ord ? a.ord < b.ord : a.dest_pt < b.dest_pt;
        });
        return {};
    };

    struct Frame { int32_t pt_idx; Text parent_id; int32_t parent_node_idx; uint32_t level; uint32_t order; };
    Vec<Frame> stack(env.memory, Budget::staging);
    Vec<Edge> kids(env.memory, Budget::staging);

    if (!data.doc_model_id.empty()) {
        const int32_t doc_idx = data.find_pt(data.doc_model_id);
        if (doc_idx >= 0) visited[static_cast<std::size_t>(doc_idx)] = 1;
        if (auto r = gather_children(data.doc_model_id, kids); !r) return r;
        for (std::size_t i = kids.size(); i > 0; --i) {
            if (auto p = stack.push({kids[i - 1].dest_pt, data.doc_model_id, -1, 1u, static_cast<uint32_t>(i - 1)}); !p)
                return std::unexpected(p.error());
        }
    }

    while (stack.size() > 0) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const Frame fr = stack[stack.size() - 1];
        stack.truncate(stack.size() - 1);
        const std::size_t pui = static_cast<std::size_t>(fr.pt_idx);
        if (visited[pui]) continue;
        visited[pui] = 1;
        const auto& pt = data.pts[pui];

        LogicalNode ln{};
        ln.model_id = pt.model_id;
        ln.parent_id = fr.parent_id;
        ln.type = pt.type.empty() ? Text{"node"} : pt.type;
        ln.text = pt.text;
        ln.fill_color = pt.fill_color;
        ln.line_color = pt.line_color;
        ln.text_color = pt.text_color;
        ln.level = fr.level;
        ln.order = fr.order;
        ln.parent_idx = fr.parent_node_idx;
        const int32_t di = find_drawing_shape_for_pt(data, drw, pt.model_id);
        if (di >= 0) {
            ln.has_drawing = true;
            ln.drawing_idx = di;
            if (ln.fill_color.empty()) ln.fill_color = drw.shapes[static_cast<std::size_t>(di)].fill_color;
            if (ln.line_color.empty()) ln.line_color = drw.shapes[static_cast<std::size_t>(di)].line_color;
            if (ln.text_color.empty()) ln.text_color = drw.shapes[static_cast<std::size_t>(di)].text_color;
        }
        const int32_t node_idx = static_cast<int32_t>(out.size());
        if (auto p = out.push(ln); !p) return std::unexpected(p.error());

        if (auto r = gather_children(pt.model_id, kids); !r) return r;
        for (std::size_t i = kids.size(); i > 0; --i) {
            if (!visited[static_cast<std::size_t>(kids[i - 1].dest_pt)]) {
                if (auto p = stack.push({kids[i - 1].dest_pt, pt.model_id, node_idx, fr.level + 1u, static_cast<uint32_t>(i - 1)}); !p)
                    return std::unexpected(p.error());
            }
        }
    }

    // Append any unvisited logical points deterministically (guards against orphan nodes or cycles).
    uint32_t orphan_ord = static_cast<uint32_t>(out.size());
    for (std::size_t i = 0; i < data.pts.size(); ++i) {
        if (visited[i] || !is_logical_point_type(data.pts[i].type)) continue;
        const auto& pt = data.pts[i];
        LogicalNode ln{};
        ln.model_id = pt.model_id;
        ln.parent_id = data.doc_model_id;
        ln.type = pt.type.empty() ? Text{"node"} : pt.type;
        ln.text = pt.text;
        ln.fill_color = pt.fill_color;
        ln.line_color = pt.line_color;
        ln.text_color = pt.text_color;
        ln.level = 1u;
        ln.order = orphan_ord++;
        ln.parent_idx = -1;
        const int32_t di = find_drawing_shape_for_pt(data, drw, pt.model_id);
        if (di >= 0) {
            ln.has_drawing = true;
            ln.drawing_idx = di;
            if (ln.fill_color.empty()) ln.fill_color = drw.shapes[static_cast<std::size_t>(di)].fill_color;
            if (ln.line_color.empty()) ln.line_color = drw.shapes[static_cast<std::size_t>(di)].line_color;
            if (ln.text_color.empty()) ln.text_color = drw.shapes[static_cast<std::size_t>(di)].text_color;
        }
        if (auto p = out.push(ln); !p) return std::unexpected(p.error());
    }
    return {};
}

} // namespace ox::deck_detail::smartart

namespace ox {

auto Document::inspect_deck_smartart(Text slide_locator, Text shape_locator,
                                     DeckSmartArtInspectResult& out, Cancel token) const noexcept -> Expected<void> {
    using namespace deck_detail;
    using namespace deck_detail::smartart;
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
    if (!n.is_smartart) return std::unexpected(InternalError::InvalidArgument);

    SmartArtRelIds rels{};
    Blob data_blob, drw_blob, layout_blob;
    if (auto r = resolve_diagram_parts(env, tmp, parts_, slide_uri, sblob.text(), n,
                                       rels, data_blob, drw_blob, layout_blob, token); !r)
        return std::unexpected(r.error());

    DiagramDataModel data(env);
    if (auto r = parse_diagram_data(env, tmp, data_blob.text(), data, token); !r)
        return std::unexpected(r.error());
    DiagramDrawingModel drw(env);
    if (drw_blob.bytes().size() > 0) {
        if (auto r = parse_diagram_drawing(env, tmp, drw_blob.text(), drw, token); !r)
            return std::unexpected(r.error());
    }

    Text layout_id = data.lo_type_id;
    if (layout_id.empty() && layout_blob.bytes().size() > 0) {
        if (auto r = parse_layout_def_id(env, tmp, layout_blob.text(), layout_id, token); !r)
            return std::unexpected(r.error());
    }
    bool chevron_variant = false;
    StandardLayout kind = classify_layout_id(layout_id, chevron_variant);
    if (kind == StandardLayout::Custom && layout_blob.bytes().size() > 0) {
        Text def_id{};
        if (parse_layout_def_id(env, tmp, layout_blob.text(), def_id, token)) {
            kind = classify_layout_id(def_id, chevron_variant);
            if (layout_id.empty()) layout_id = def_id;
        }
    }

    Vec<LogicalNode> logical(env.memory, Budget::staging);
    if (auto r = build_logical_tree(env, data, drw, logical, token); !r) return std::unexpected(r.error());

    out.slide_index = slide_idx;
    out.slide_id = info.slides[slide_idx].id;
    out.shape_id = n.shape_id;
    auto nm = copy_text(out.strings, n.name);
    auto li = copy_text(out.strings, layout_id);
    auto lk = copy_text(out.strings, layout_canonical_name(kind));
    auto du = copy_text(out.strings, rels.data_uri);
    auto dru = copy_text(out.strings, rels.drawing_uri);
    auto lu = copy_text(out.strings, rels.layout_uri);
    auto qsu = copy_text(out.strings, rels.quick_style_uri);
    auto cu = copy_text(out.strings, rels.colors_uri);
    auto dmid = copy_text(out.strings, data.doc_model_id);
    if (!nm || !li || !lk || !du || !dru || !lu || !qsu || !cu || !dmid)
        return std::unexpected(InternalError::BudgetExceeded);
    out.shape_name = *nm;
    out.layout_id = *li;
    out.layout_kind = *lk;
    out.tier2_supported = (kind != StandardLayout::Custom);
    out.data_uri = *du;
    out.drawing_uri = *dru;
    out.layout_uri = *lu;
    out.quick_style_uri = *qsu;
    out.colors_uri = *cu;
    out.doc_model_id = *dmid;
    out.has_drawing = !rels.drawing_uri.empty();
    out.drawing_shape_count = static_cast<uint32_t>(drw.shapes.size());

    for (std::size_t i = 0; i < logical.size(); ++i) {
        const auto& src = logical[i];
        DeckSmartArtNodeInfo dst{};
        auto mid = copy_text(out.strings, src.model_id);
        auto pid = copy_text(out.strings, src.parent_id);
        auto ty = copy_text(out.strings, src.type);
        auto tx = copy_text(out.strings, src.text);
        auto fc = copy_text(out.strings, src.fill_color);
        auto lc = copy_text(out.strings, src.line_color);
        auto tc = copy_text(out.strings, src.text_color);
        if (!mid || !pid || !ty || !tx || !fc || !lc || !tc)
            return std::unexpected(InternalError::BudgetExceeded);
        dst.model_id = *mid;
        dst.parent_id = *pid;
        dst.type = *ty;
        dst.text = *tx;
        dst.level = src.level;
        dst.order = src.order;
        dst.fill_color = *fc;
        dst.line_color = *lc;
        dst.text_color = *tc;
        if (src.has_drawing && src.drawing_idx >= 0) {
            const auto& ds = drw.shapes[static_cast<std::size_t>(src.drawing_idx)];
            auto dsm = copy_text(out.strings, ds.model_id);
            if (!dsm) return std::unexpected(dsm.error());
            dst.has_drawing_shape = true;
            dst.drawing_model_id = *dsm;
            dst.drawing_shape_id = ds.shape_id;
            dst.x_emu = ds.x_emu;
            dst.y_emu = ds.y_emu;
            dst.cx_emu = ds.cx_emu;
            dst.cy_emu = ds.cy_emu;
        }
        if (auto p = out.nodes.push(dst); !p) return std::unexpected(p.error());
    }
    return {};
}

} // namespace ox

#endif // OPENXML_ENABLE_DECK
