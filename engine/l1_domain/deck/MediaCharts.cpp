/**
 * @file MediaCharts.cpp
 * @brief PresentationML images (including SVG blip fallback and crop), extraction, OLE objects, and DrawingML charts.
 */

#include "DeckInternal.hpp"
#include "../DrawingMedia.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

// 1x1 transparent PNG fallback for embedded OLE icon preview.
constexpr uint8_t kFallbackPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
    0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00,
    0x05, 0x00, 0x01, 0x0D, 0x0A, 0x2D, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE,
    0x42, 0x60, 0x82
};

// Rewrite <p:blipFill> inside a p:pic node with exact ECMA-376 order: blip -> srcRect -> stretch.
auto find_blipfill_span(Environment& env, Text xml, const DeckShapeNode& node,
                        std::size_t& bf_start, std::size_t& bf_end,
                        Text& out_old_rid, Cancel cancel) noexcept -> Expected<void> {
    bf_start = 0; bf_end = 0; out_old_rid = {};
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_pic = false, in_bf = false;
    unsigned pic_depth = 0, bf_depth = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_pic && off == node.start_off) { in_pic = true; pic_depth = ev->depth; }
            else if (in_pic && !in_bf && is_pres_ns(ev->ns()) && ev->local() == "blipFill") {
                in_bf = true; bf_depth = ev->depth; bf_start = off;
            } else if (in_bf && is_draw_ns(ev->ns()) && ev->local() == "blip") {
                for (auto [k, v] : ev->attributes) {
                    auto sep = k.rfind('\x1f');
                    if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "embed") {
                        out_old_rid = v;
                        break;
                    }
                }
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_bf && ev->depth == bf_depth && is_pres_ns(ev->ns()) && ev->local() == "blipFill") {
                bf_end = off + ev->bytes.size();
                break;
            } else if (in_pic && ev->depth == pic_depth) {
                break;
            }
        }
    }
    return (bf_end > bf_start) ? Expected<void>{} : std::unexpected(InternalError::InvalidXml);
}

// Parse existing chart XML for update_chart_data / inspect_chart.
auto parse_chart_xml(Environment& env, SlabArena& arena, Text xml, DeckChartInspectResult& out,
                     Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_title = false, in_ser = false, in_tx = false, in_cat = false, in_val = false;
    bool in_val_ax = false, in_cat_ax = false, in_t = false, in_v = false;
    Text cur_bar_dir = "col";
    String tbuf(env.memory, Budget::staging);
    String vbuf(env.memory, Budget::staging);
    DeckChartSeriesInfo cur_ser{};
    bool got_cats = false;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            Text loc = ev->local();
            if (is_chart_ns(ev->ns())) {
                if (loc == "pieChart") out.chart_type = "pie";
                else if (loc == "doughnutChart") out.chart_type = "doughnut";
                else if (loc == "lineChart") out.chart_type = "line";
                else if (loc == "areaChart") out.chart_type = "area";
                else if (loc == "scatterChart") out.chart_type = "scatter";
                else if (loc == "barChart") out.chart_type = "column";
                else if (loc == "barDir") {
                    if (eq_ascii(ev->attr("val"), "bar")) out.chart_type = "bar";
                    else out.chart_type = "column";
                    cur_bar_dir = ev->attr("val");
                } else if (loc == "title") { in_title = true; tbuf.clear(); }
                else if (in_title && loc == "overlay") out.title_overlay = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                else if (loc == "legendPos") {
                    Text v = ev->attr("val");
                    out.legend = (v == "t") ? "top" : (v == "b") ? "bottom" : (v == "l") ? "left" : "right";
                } else if (loc == "showVal") {
                    out.show_value_labels = (ev->attr("val") == "1" || eq_ascii(ev->attr("val"), "true"));
                } else if (loc == "valAx") in_val_ax = true;
                else if (loc == "catAx") in_cat_ax = true;
                else if (loc == "numFmt" && (in_val_ax || in_cat_ax)) {
                    auto fc = copy_text(arena, ev->attr("formatCode"));
                    if (fc) {
                        if (in_val_ax) out.value_axis_format = *fc;
                        else out.category_axis_format = *fc;
                    }
                } else if (loc == "ser") {
                    in_ser = true;
                    cur_ser = DeckChartSeriesInfo{};
                    cur_ser.first_value = static_cast<uint32_t>(out.values.size());
                } else if (in_ser && loc == "tx") in_tx = true;
                else if (in_ser && loc == "cat") in_cat = true;
                else if (in_ser && (loc == "val" || loc == "yVal")) in_val = true;
                else if (loc == "v") { in_v = true; vbuf.clear(); }
            } else if (in_title && is_draw_ns(ev->ns()) && loc == "t") {
                in_t = true;
            }
        } else if (ev->kind == opc::Event::Kind::Text) {
            if (in_t) (void)pull.append_text(*ev, tbuf);
            else if (in_v) (void)pull.append_text(*ev, vbuf);
        } else if (ev->kind == opc::Event::Kind::End) {
            Text loc = ev->local();
            if (in_t && is_draw_ns(ev->ns()) && loc == "t") {
                in_t = false;
            } else if (is_chart_ns(ev->ns())) {
                if (in_title && loc == "title") {
                    auto tc = copy_text(arena, tbuf.size() ? Text{tbuf.data(), tbuf.size()} : Text{});
                    if (tc) out.title = *tc;
                    in_title = false;
                } else if (loc == "v" && in_v) {
                    Text vt = vbuf.size() ? Text{vbuf.data(), vbuf.size()} : Text{};
                    if (in_tx) {
                        auto nc = copy_text(arena, vt);
                        if (nc) cur_ser.name = *nc;
                    } else if (in_cat && !got_cats) {
                        auto cc = copy_text(arena, vt);
                        if (cc) (void)out.categories.push(*cc);
                    } else if (in_val) {
                        double dv = 0.0;
                        std::string_view sv{vt.data(), vt.size()};
                        char tmp[128]{};
                        if (sv.size() < sizeof(tmp)) {
                            std::memcpy(tmp, sv.data(), sv.size());
                            dv = std::strtod(tmp, nullptr);
                        }
                        if (auto p = out.values.push(dv); !p) return std::unexpected(p.error());
                        ++cur_ser.value_count;
                    }
                    in_v = false;
                } else if (loc == "tx") in_tx = false;
                else if (loc == "cat") { if (out.categories.size() > 0) got_cats = true; in_cat = false; }
                else if (loc == "val" || loc == "yVal") in_val = false;
                else if (loc == "ser") {
                    if (auto p = out.series.push(cur_ser); !p) return std::unexpected(p.error());
                    in_ser = false;
                } else if (loc == "valAx") in_val_ax = false;
                else if (loc == "catAx") in_cat_ax = false;
            }
        }
    }
    (void)cur_bar_dir;
    return {};
}

// Find chart r:id inside a graphicFrame node.
Text find_chart_rid_in_node(Environment& env, Text xml, const DeckShapeNode& node, Cancel cancel) noexcept {
    opc::XmlPull pull;
    if (!pull.open(env.memory, xml, {.cancel = cancel})) return {};
    bool in_node = false;
    unsigned nd = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_node && off == node.start_off) { in_node = true; nd = ev->depth; }
            else if (in_node && is_chart_ns(ev->ns()) && ev->local() == "chart") {
                for (auto [k, v] : ev->attributes) {
                    auto sep = k.rfind('\x1f');
                    if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "id")
                        return v;
                }
            }
        } else if (ev->kind == opc::Event::Kind::End && in_node && ev->depth == nd) {
            break;
        }
    }
    return {};
}

auto resolve_or_register_media(Document& doc, HybridTxEngine* writer, SlabArena& arena,
                               PackageRoot* parts, Text source_resource,
                               Text& out_uri, uint32_t& out_w, uint32_t& out_h,
                               Cancel cancel) noexcept -> Expected<void> {
    out_w = 0; out_h = 0;
    if (source_resource.empty()) return std::unexpected(InternalError::InvalidArgument);
    Text trimmed = source_resource;
    if (trimmed.starts_with('/')) trimmed.remove_prefix(1);
    if (auto idx = parts->find(trimmed)) {
        auto blob = parts->items[*idx].materialize(parts->store, cancel);
        if (!blob) return std::unexpected(blob.error());
        drawingml::parse_image_dimensions(blob->bytes(), out_w, out_h);
        auto uc = copy_text(arena, trimmed);
        if (!uc) return std::unexpected(uc.error());
        out_uri = *uc;
        return {};
    }
    // Fallback: register from UTF-8 file path using content-addressed PackageResources.
    AddImageOptions iopt{};
    iopt.has_path = true;
    iopt.path = source_resource;
    AddImageResult ires{};
    if (auto r = doc.add_image_resource(writer, iopt, ires, cancel); !r) return std::unexpected(r.error());
    drawingml::parse_image_dimensions(ires.captured_bytes.bytes(), out_w, out_h);
    auto uc = copy_text(arena, ires.uri.text());
    if (!uc) return std::unexpected(uc.error());
    out_uri = *uc;
    return {};
}

} // namespace
} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

auto Document::add_deck_image(HybridTxEngine* writer, const DeckAddImageSpec& spec,
                              Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.source_resource.empty())
        return std::unexpected(InternalError::InvalidArgument);
    if (!spec.bounds.present ||
        (spec.bounds.has_w && spec.bounds.w_emu < 0) ||
        (spec.bounds.has_h && spec.bounds.h_emu < 0) ||
        (spec.bounds.w_emu <= 0 && spec.bounds.h_emu <= 0))
        return std::unexpected(InternalError::InvalidArgument);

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

    // Resolve raster primary (or fallback when SVG is supplied) and optional SVG blip.
    Text primary_src = !spec.fallback_source_resource.empty() ? spec.fallback_source_resource : spec.source_resource;
    Text media_uri{}; uint32_t pw = 0, ph = 0;
    if (auto r = resolve_or_register_media(*this, writer, arena, parts_, primary_src, media_uri, pw, ph, token); !r)
        return std::unexpected(r.error());
    Text svg_uri{};
    if (!spec.svg_source_resource.empty()) {
        uint32_t sw = 0, sh = 0;
        if (auto r = resolve_or_register_media(*this, writer, arena, parts_, spec.svg_source_resource, svg_uri, sw, sh, token); !r)
            return std::unexpected(r.error());
        if (!ends_with_ascii(svg_uri, ".svg")) return std::unexpected(InternalError::InvalidArgument);
    }

    int64_t w_emu = spec.bounds.w_emu;
    int64_t h_emu = spec.bounds.h_emu;
    if (w_emu <= 0 && ph > 0) w_emu = static_cast<int64_t>(std::llround(double(h_emu) * double(pw) / double(ph)));
    if (h_emu <= 0 && pw > 0) h_emu = static_cast<int64_t>(std::llround(double(w_emu) * double(ph) / double(pw)));
    if (w_emu <= 0) w_emu = 1828800;
    if (h_emu <= 0) h_emu = 1371600;

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    auto tgt = make_relative_target(arena, slide_uri, media_uri);
    if (!tgt) return std::unexpected(tgt.error());
    Text rid{};
    if (auto r = ensure_rel(arena, srels, kImageRelType, *tgt, media_uri, false, rid, rels_dirty); !r)
        return std::unexpected(r.error());
    Text svg_rid{};
    if (!svg_uri.empty()) {
        auto stgt = make_relative_target(arena, slide_uri, svg_uri);
        if (!stgt) return std::unexpected(stgt.error());
        if (auto r = ensure_rel(arena, srels, kImageRelType, *stgt, svg_uri, false, svg_rid, rels_dirty); !r)
            return std::unexpected(r.error());
    }

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm x{};
    x.present = true; x.has_off = true; x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = w_emu;
    x.cy = h_emu;

    Writer pw_xml(env);
    pw_xml << "<p:pic><p:nvPicPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) pw_xml.escape(spec.name);
    else pw_xml << "Picture " << new_id;
    pw_xml << "\"";
    if (!spec.alt_text.empty()) { pw_xml << " descr=\""; pw_xml.escape(spec.alt_text); pw_xml << "\""; }
    pw_xml << "/><p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr><p:nvPr/></p:nvPicPr>"
           << "<p:blipFill><a:blip r:embed=\"" << rid << "\"";
    if (!svg_rid.empty()) {
        pw_xml << "><a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\">"
               << "<asvg:svgBlip xmlns:asvg=\"" << kSvgNs << "\" r:embed=\"" << svg_rid << "\"/>"
               << "</a:ext></a:extLst></a:blip>";
    } else {
        pw_xml << "/>";
    }
    pw_xml << "<a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>";
    write_xfrm_xml(pw_xml, "a:xfrm", x);
    pw_xml << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic>";
    if (!pw_xml.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, pw_xml.text(), updated, token); !r) return std::unexpected(r.error());

    StagedOp staged(env);
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

auto Document::replace_deck_image(HybridTxEngine* writer, const DeckReplaceImageSpec& spec,
                                  Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.source_resource.empty())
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
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, {}, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (n.local_tag != "pic") return std::unexpected(InternalError::InvalidArgument);

    std::size_t bfs = 0, bfe = 0;
    Text old_rid{};
    if (auto r = find_blipfill_span(env, sblob.text(), n, bfs, bfe, old_rid, token); !r)
        return std::unexpected(r.error());

    Text new_media_uri{}; uint32_t pw = 0, ph = 0;
    if (auto r = resolve_or_register_media(*this, writer, arena, parts_, spec.source_resource, new_media_uri, pw, ph, token); !r)
        return std::unexpected(r.error());

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    auto tgt = make_relative_target(arena, slide_uri, new_media_uri);
    if (!tgt) return std::unexpected(tgt.error());
    Text new_rid{};
    if (auto r = ensure_rel(arena, srels, kImageRelType, *tgt, new_media_uri, false, new_rid, rels_dirty); !r)
        return std::unexpected(r.error());

    // Compute optional cover srcRect crop.
    Writer bf(env);
    bf << "<p:blipFill><a:blip r:embed=\"" << new_rid << "\"/>";
    if (eq_ascii(spec.fit, "cover") && pw > 0 && ph > 0 && n.xfrm.cx > 0 && n.xfrm.cy > 0) {
        const double nat = double(pw) / double(ph);
        const double box = double(n.xfrm.cx) / double(n.xfrm.cy);
        if (nat > box) {
            const int32_t crop = static_cast<int32_t>(std::llround((1.0 - box / nat) * 50000.0));
            bf << "<a:srcRect l=\"" << crop << "\" r=\"" << crop << "\"/>";
        } else if (nat < box) {
            const int32_t crop = static_cast<int32_t>(std::llround((1.0 - nat / box) * 50000.0));
            bf << "<a:srcRect t=\"" << crop << "\" b=\"" << crop << "\"/>";
        }
    }
    bf << "<a:stretch><a:fillRect/></a:stretch></p:blipFill>";
    if (!bf.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = splice_xml(env, sblob.text(), bfs, bfe, bf.text(), updated, token); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (!old_rid.empty() && old_rid != new_rid) {
        Text old_ref = old_rid;
        if (updated.text().find(old_ref) == Text::npos) {
            remove_rel_by_id(srels, old_rid);
            rels_dirty = true;
        }
    }
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::set_deck_image_crop(HybridTxEngine* writer, const DeckSetImageCropSpec& spec,
                                   Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    const int32_t l = spec.has_left ? spec.left_pct100k : 0;
    const int32_t t = spec.has_top ? spec.top_pct100k : 0;
    const int32_t r = spec.has_right ? spec.right_pct100k : 0;
    const int32_t b = spec.has_bottom ? spec.bottom_pct100k : 0;
    if (l < 0 || t < 0 || r < 0 || b < 0 || l > 100000 || t > 100000 || r > 100000 || b > 100000)
        return std::unexpected(InternalError::InvalidArgument);
    if (l + r >= 100000 || t + b >= 100000)
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto er = parse_presentation(env, arena, parts_, info, pres_xml, token); !er) return std::unexpected(er.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto er = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                          slide_idx, slide_uri, sblob, tree, node_idx, token); !er)
        return std::unexpected(er.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (n.local_tag != "pic") return std::unexpected(InternalError::InvalidArgument);

    std::size_t bfs = 0, bfe = 0;
    Text rid{};
    if (auto er = find_blipfill_span(env, sblob.text(), n, bfs, bfe, rid, token); !er)
        return std::unexpected(er.error());

    // Emit <p:blipFill> in strict ECMA-376 child order: <a:blip> -> <a:srcRect> -> <a:stretch>.
    Text old_bf = sblob.text().substr(bfs, bfe - bfs);
    auto blip_s = old_bf.find("<a:blip");
    if (blip_s == Text::npos) return std::unexpected(InternalError::InvalidXml);
    std::size_t blip_e = 0;
    auto blip_sc = old_bf.find("/>", blip_s);
    auto blip_cl = old_bf.find("</a:blip>", blip_s);
    auto blip_gt = old_bf.find('>', blip_s);
    if (blip_sc != Text::npos && blip_sc < blip_gt) blip_e = blip_sc + 2;
    else if (blip_cl != Text::npos) blip_e = blip_cl + 9;
    else return std::unexpected(InternalError::InvalidXml);

    Writer bf(env);
    bf << "<p:blipFill>" << old_bf.substr(blip_s, blip_e - blip_s) << "<a:srcRect";
    if (l > 0) bf << " l=\"" << l << "\"";
    if (t > 0) bf << " t=\"" << t << "\"";
    if (r > 0) bf << " r=\"" << r << "\"";
    if (b > 0) bf << " b=\"" << b << "\"";
    bf << "/><a:stretch><a:fillRect/></a:stretch></p:blipFill>";
    if (!bf.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto er = splice_xml(env, sblob.text(), bfs, bfe, bf.text(), updated, token); !er)
        return std::unexpected(er.error());
    StagedOp staged(env);
    if (auto er = staged.stage_replace_blob(slide_uri, std::move(updated)); !er) return std::unexpected(er.error());
    if (writer) {
        if (auto er = writer->before_structural(*this, token); !er) return std::unexpected(er.error());
    }
    if (auto er = staged.commit(parts_); !er) return std::unexpected(er.error());
    ++revision;
    return 1u;
}

auto Document::extract_deck_images(Text image_id, uint8_t action,
                                   DeckExtractImagesResult& out, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (action > 1u) return std::unexpected(InternalError::InvalidArgument);

    const bool want_b64 = (action == 1u);
    uint32_t ordinal = 0;
    for (std::size_t i = 0; i < parts_->items.size(); ++i) {
        const auto& item = parts_->items[i];
        const Text uri = item.name.text();
        const Text mime = item.type.text();
        if (!starts_with_ascii(uri, "ppt/media/") && !starts_with_ascii(mime, "image/")) continue;
        ++ordinal;
        Text base = part_basename(uri);
        if (!image_id.empty()) {
            char ob[16]{};
            auto [end, ec] = std::to_chars(ob, ob + sizeof(ob), ordinal);
            Text ot{ob, ec == std::errc{} ? static_cast<std::size_t>(end - ob) : 0};
            Text trimmed = image_id.starts_with('/') ? image_id.substr(1) : image_id;
            if (!eq_ascii(uri, trimmed) && !eq_ascii(base, trimmed) && trimmed != ot) continue;
        }
        auto blob = item.materialize_unindexed(env.blobs, token);
        if (!blob) return std::unexpected(blob.error());
        const Sha256Hex sha = opc::digest(blob->bytes());
        uint32_t pw = 0, ph = 0;
        drawingml::parse_image_dimensions(blob->bytes(), pw, ph);

        DeckExtractedImageInfo info{};
        auto ik = copy_text(out.strings, base);
        auto uk = copy_text(out.strings, uri);
        auto mk = copy_text(out.strings, mime);
        auto sk = copy_text(out.strings, Text{sha.data(), sha.size()});
        if (!ik || !uk || !mk || !sk) return std::unexpected(InternalError::BudgetExceeded);
        info.id = *ik; info.uri = *uk; info.mime_type = *mk; info.sha256 = *sk;
        info.size_bytes = blob->bytes().size();
        info.pixel_width = pw; info.pixel_height = ph;
        if (want_b64) {
            Writer bw(env);
            drawingml::encode_base64_writer(blob->bytes(), bw);
            if (!bw.good()) return std::unexpected(InternalError::BudgetExceeded);
            auto bk = copy_text(out.strings, bw.text());
            if (!bk) return std::unexpected(bk.error());
            info.base64 = *bk;
        }
        if (auto p = out.images.push(info); !p) return std::unexpected(p.error());
    }
    if (!image_id.empty() && out.images.size() == 0) return std::unexpected(InternalError::Stale);
    return {};
}

auto Document::add_deck_ole_object(HybridTxEngine* writer, const DeckAddOleObjectSpec& spec,
                                   Cancel token, Blob* captured_source) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.has_data == spec.has_path)
        return std::unexpected(InternalError::InvalidArgument);

    Blob payload;
    if (spec.has_path) {
        auto read = read_file_utf8(env, spec.path, token);
        if (!read) return std::unexpected(read.error());
        payload = std::move(*read);
        if (captured_source) *captured_source = payload;
    } else {
        auto cp = env.blobs.intern(spec.data, Budget::private_chunks);
        if (!cp) return std::unexpected(cp.error());
        payload = std::move(*cp);
    }
    if (payload.bytes().empty()) return std::unexpected(InternalError::InvalidArgument);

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

    Text ext = spec.extension.empty() ? Text{"bin"} : spec.extension;
    if (ext.starts_with('.')) ext.remove_prefix(1);
    Text ctype = spec.content_type.empty() ? kBinContentType : spec.content_type;
    Text suffix = ext;
    auto dot_ext = join_text(arena, ".", suffix);
    if (!dot_ext) return std::unexpected(dot_ext.error());
    auto emb_uri = allocate_unique_uri(arena, parts_, "ppt/embeddings/oleObject", *dot_ext);
    if (!emb_uri) return std::unexpected(emb_uri.error());

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    auto emb_tgt = make_relative_target(arena, slide_uri, *emb_uri);
    if (!emb_tgt) return std::unexpected(emb_tgt.error());
    Text ole_rid{};
    if (auto r = ensure_rel(arena, srels, kOleRelType, *emb_tgt, *emb_uri, false, ole_rid, rels_dirty); !r)
        return std::unexpected(r.error());

    // Icon preview image.
    Text icon_uri{};
    if (!spec.icon_source_resource.empty()) {
        uint32_t iw = 0, ih = 0;
        if (auto r = resolve_or_register_media(*this, writer, arena, parts_, spec.icon_source_resource, icon_uri, iw, ih, token); !r)
            return std::unexpected(r.error());
    } else {
        AddImageOptions iopt{};
        iopt.has_data = true;
        iopt.data = {reinterpret_cast<const std::byte*>(kFallbackPng), sizeof(kFallbackPng)};
        AddImageResult ires{};
        if (auto r = add_image_resource(writer, iopt, ires, token); !r) return std::unexpected(r.error());
        auto uc = copy_text(arena, ires.uri.text());
        if (!uc) return std::unexpected(uc.error());
        icon_uri = *uc;
    }
    auto icon_tgt = make_relative_target(arena, slide_uri, icon_uri);
    if (!icon_tgt) return std::unexpected(icon_tgt.error());
    Text icon_rid{};
    if (auto r = ensure_rel(arena, srels, kImageRelType, *icon_tgt, icon_uri, false, icon_rid, rels_dirty); !r)
        return std::unexpected(r.error());

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
        return std::unexpected(InternalError::InvalidArgument);
    ShapeXfrm x{};
    x.present = true; x.has_off = true; x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = spec.bounds.has_w ? spec.bounds.w_emu : 1219200;
    x.cy = spec.bounds.has_h ? spec.bounds.h_emu : 914400;

    Writer gw(env);
    gw << "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) gw.escape(spec.name); else gw << "Object " << new_id;
    gw << "\"/><p:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr>";
    write_xfrm_xml(gw, "p:xfrm", x);
    gw << "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/presentationml/2006/ole\">"
       << "<p:oleObj name=\"";
    if (!spec.name.empty()) gw.escape(spec.name); else gw << "Object " << new_id;
    gw << "\" r:id=\"" << ole_rid << "\" progId=\"";
    gw.escape(spec.prog_id.empty() ? Text{"Package"} : spec.prog_id);
    gw << "\" showAsIcon=\"" << (spec.show_as_icon ? "1" : "0") << "\"><p:embed/></p:oleObj>"
       << "</a:graphicData></a:graphic></p:graphicFrame>";
    if (!gw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, gw.text(), updated, token); !r) return std::unexpected(r.error());

    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
    bool ct_dirty = false;
    auto cd = ct.set_override(arena, *emb_uri, ctype);
    if (!cd) return std::unexpected(cd.error());
    ct_dirty = *cd;

    StagedOp staged(env);
    if (auto r = staged.stage_add_blob(*emb_uri, ctype, std::move(payload)); !r) return std::unexpected(r.error());
    if (ct_dirty) {
        Blob cb;
        if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
    }
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

namespace deck_detail {

static bool is_valid_media_ext(Text ext) noexcept {
    if (ext.empty() || ext.size() > 12) return false;
    for (char c : ext) {
        const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (!ok) return false;
    }
    return true;
}

static Text infer_av_content_type(Text ext, bool is_video) noexcept {
    if (eq_ascii(ext, "mp4") || eq_ascii(ext, "m4v")) return "video/mp4";
    if (eq_ascii(ext, "webm")) return "video/webm";
    if (eq_ascii(ext, "wmv")) return "video/x-ms-wmv";
    if (eq_ascii(ext, "avi")) return "video/x-msvideo";
    if (eq_ascii(ext, "mov")) return "video/quicktime";
    if (eq_ascii(ext, "mpg") || eq_ascii(ext, "mpeg")) return "video/mpeg";
    if (eq_ascii(ext, "mp3")) return "audio/mpeg";
    if (eq_ascii(ext, "wav")) return "audio/wav";
    if (eq_ascii(ext, "m4a")) return "audio/mp4";
    if (eq_ascii(ext, "ogg")) return "audio/ogg";
    if (eq_ascii(ext, "wma")) return "audio/x-ms-wma";
    if (eq_ascii(ext, "flac")) return "audio/flac";
    return is_video ? Text{"video/mp4"} : Text{"audio/mpeg"};
}

static Text infer_path_extension(Text path) noexcept {
    Text base = part_basename(path);
    auto slash = base.rfind('\\');
    if (slash != Text::npos) base = base.substr(slash + 1);
    auto dot = base.rfind('.');
    if (dot == Text::npos || dot + 1 >= base.size()) return {};
    return base.substr(dot + 1);
}

} // namespace deck_detail

auto Document::add_deck_av_media(HybridTxEngine* writer, const DeckAddAvMediaSpec& spec,
                                 Cancel token, Blob* captured_source) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.media_kind > 1u || spec.has_data == spec.has_path)
        return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_volume_pct100k && (spec.volume_pct100k < 0 || spec.volume_pct100k > 100000))
        return std::unexpected(InternalError::InvalidArgument);
    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
        return std::unexpected(InternalError::InvalidArgument);

    const bool is_video = (spec.media_kind == 1u);
    Text ext = spec.extension;
    if (ext.starts_with('.')) ext.remove_prefix(1);
    if (ext.empty() && spec.has_path) ext = infer_path_extension(spec.path);
    if (ext.empty()) ext = is_video ? Text{"mp4"} : Text{"mp3"};
    if (!is_valid_media_ext(ext)) return std::unexpected(InternalError::InvalidArgument);

    Blob payload;
    if (spec.has_path) {
        auto read = read_file_utf8(env, spec.path, token);
        if (!read) return std::unexpected(read.error());
        payload = std::move(*read);
        if (captured_source) *captured_source = payload;
    } else {
        auto cp = env.blobs.intern(spec.data, Budget::private_chunks);
        if (!cp) return std::unexpected(cp.error());
        payload = std::move(*cp);
    }
    if (payload.bytes().empty()) return std::unexpected(InternalError::InvalidArgument);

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

    char lower_ext_buf[16]{};
    for (std::size_t i = 0; i < ext.size(); ++i) lower_ext_buf[i] = ascii_lower(ext[i]);
    const Text lower_ext{lower_ext_buf, ext.size()};
    const Text ctype = spec.content_type.empty() ? infer_av_content_type(lower_ext, is_video) : spec.content_type;

    auto dot_ext = join_text(arena, ".", lower_ext);
    if (!dot_ext) return std::unexpected(dot_ext.error());
    auto media_uri = allocate_unique_uri(arena, parts_, "ppt/media/media", *dot_ext);
    if (!media_uri) return std::unexpected(media_uri.error());

    // Resolve poster frame image (explicit source or 1x1 transparent PNG fallback).
    Text poster_uri{};
    if (!spec.poster_source_resource.empty()) {
        uint32_t pw = 0, ph = 0;
        if (auto r = resolve_or_register_media(*this, writer, arena, parts_, spec.poster_source_resource,
                                               poster_uri, pw, ph, token); !r)
            return std::unexpected(r.error());
    } else {
        AddImageOptions iopt{};
        iopt.has_data = true;
        iopt.data = {reinterpret_cast<const std::byte*>(kFallbackPng), sizeof(kFallbackPng)};
        AddImageResult ires{};
        if (auto r = add_image_resource(writer, iopt, ires, token); !r) return std::unexpected(r.error());
        auto uc = copy_text(arena, ires.uri.text());
        if (!uc) return std::unexpected(uc.error());
        poster_uri = *uc;
    }

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    auto media_tgt = make_relative_target(arena, slide_uri, *media_uri);
    auto poster_tgt = make_relative_target(arena, slide_uri, poster_uri);
    if (!media_tgt || !poster_tgt) return std::unexpected(InternalError::BudgetExceeded);

    const Text av_rel_type = is_video ? (info.strict ? kVideoStrictRelType : kVideoRelType)
                                      : (info.strict ? kAudioStrictRelType : kAudioRelType);
    const Text img_rel_type = info.strict ? kImageStrictRelType : kImageRelType;
    Text av_rid{}, p14_rid{}, poster_rid{};
    if (auto r = ensure_rel(arena, srels, av_rel_type, *media_tgt, *media_uri, false, av_rid, rels_dirty); !r)
        return std::unexpected(r.error());
    if (auto r = ensure_rel(arena, srels, kMediaRelType, *media_tgt, *media_uri, false, p14_rid, rels_dirty); !r)
        return std::unexpected(r.error());
    if (auto r = ensure_rel(arena, srels, img_rel_type, *poster_tgt, poster_uri, false, poster_rid, rels_dirty); !r)
        return std::unexpected(r.error());

    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
    bool ct_dirty = false;
    Text existing_def = ct.find_default(lower_ext);
    if (existing_def.empty()) {
        auto cd = ct.ensure_default(arena, lower_ext, ctype);
        if (!cd) return std::unexpected(cd.error());
        ct_dirty = ct_dirty || *cd;
    } else if (!eq_ascii(existing_def, ctype)) {
        auto cd = ct.set_override(arena, *media_uri, ctype);
        if (!cd) return std::unexpected(cd.error());
        ct_dirty = ct_dirty || *cd;
    }
    Text poster_ext = part_extension(poster_uri);
    if (!poster_ext.empty() && ct.find_default(poster_ext).empty()) {
        Text poster_mime = eq_ascii(poster_ext, "jpg") || eq_ascii(poster_ext, "jpeg") ? Text{"image/jpeg"}
                         : eq_ascii(poster_ext, "gif") ? Text{"image/gif"}
                         : eq_ascii(poster_ext, "bmp") ? Text{"image/bmp"}
                         : Text{"image/png"};
        auto pd = ct.ensure_default(arena, poster_ext, poster_mime);
        if (!pd) return std::unexpected(pd.error());
        ct_dirty = ct_dirty || *pd;
    }

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm x{};
    x.present = true; x.has_off = true; x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = spec.bounds.has_w ? spec.bounds.w_emu : (is_video ? 4572000 : 609600);
    x.cy = spec.bounds.has_h ? spec.bounds.h_emu : (is_video ? 2743200 : 609600);

    Writer pw_xml(env);
    pw_xml << "<p:pic><p:nvPicPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) pw_xml.escape_attr(spec.name);
    else pw_xml << (is_video ? "Video " : "Audio ") << new_id;
    pw_xml << "\"";
    if (!spec.alt_text.empty()) {
        pw_xml << " descr=\"";
        pw_xml.escape_attr(spec.alt_text);
        pw_xml << "\"";
    }
    pw_xml << "><a:hlinkClick action=\"ppaction://media\"/></p:cNvPr>"
           << "<p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr>"
           << "<p:nvPr><a:" << (is_video ? "videoFile" : "audioFile") << " r:link=\"" << av_rid << "\"/>"
           << "<p:extLst><p:ext uri=\"" << kP14MediaExtUri << "\">"
           << "<p14:media xmlns:p14=\"" << kP14Ns << "\" r:embed=\"" << p14_rid << "\"/>"
           << "</p:ext></p:extLst></p:nvPr></p:nvPicPr>"
           << "<p:blipFill><a:blip r:embed=\"" << poster_rid << "\"/>"
           << "<a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>";
    write_xfrm_xml(pw_xml, "a:xfrm", x);
    pw_xml << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic>";
    if (!pw_xml.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob with_pic;
    if (auto r = append_to_sp_tree(env, tree, pw_xml.text(), with_pic, token); !r) return std::unexpected(r.error());

    DeckMediaTimingOptions mopt{};
    mopt.shape_id = new_id;
    mopt.is_video = is_video;
    mopt.volume_pct100k = spec.has_volume_pct100k ? spec.volume_pct100k : 80000;
    mopt.auto_play = spec.auto_play;
    mopt.loop = spec.loop;
    mopt.muted = spec.muted;
    mopt.full_screen = spec.full_screen;
    mopt.show_when_stopped = spec.show_when_stopped;

    Blob updated;
    if (auto r = insert_slide_media_timing_node(env, with_pic.text(), mopt, updated, token); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_add_blob(*media_uri, ctype, std::move(payload)); !r) return std::unexpected(r.error());
    if (ct_dirty) {
        Blob cb;
        if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
    }
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

auto Document::add_deck_chart(HybridTxEngine* writer, const DeckAddChartSpec& spec,
                              Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.series.empty())
        return std::unexpected(InternalError::InvalidArgument);
    if (!spec.bounds.present || spec.bounds.w_emu <= 0 || spec.bounds.h_emu <= 0)
        return std::unexpected(InternalError::InvalidArgument);

    Blob chart_blob;
    if (auto r = drawingml::build_chart_xml(env, spec.chart_type, spec.categories, spec.series,
                                 spec.has_title, spec.title, spec.title_overlay,
                                 spec.legend, spec.data_labels, spec.value_axis, spec.category_axis,
                                 chart_blob, token); !r)
        return std::unexpected(r.error());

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

    auto chart_uri = allocate_unique_uri(arena, parts_, "ppt/charts/chart", ".xml");
    if (!chart_uri) return std::unexpected(chart_uri.error());

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;
    auto ctgt = make_relative_target(arena, slide_uri, *chart_uri);
    if (!ctgt) return std::unexpected(ctgt.error());
    Text rid{};
    if (auto r = ensure_rel(arena, srels, kChartRelType, *ctgt, *chart_uri, false, rid, rels_dirty); !r)
        return std::unexpected(r.error());

    ContentTypes ct(env);
    if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
    auto ctd = ct.set_override(arena, *chart_uri, kChartContentType);
    if (!ctd) return std::unexpected(ctd.error());

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm x{};
    x.present = true; x.has_off = true; x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = spec.bounds.w_emu;
    x.cy = spec.bounds.h_emu;

    Writer fw(env);
    fw << "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"" << new_id << "\" name=\"Chart " << new_id
       << "\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>";
    write_xfrm_xml(fw, "p:xfrm", x);
    fw << "<a:graphic><a:graphicData uri=\"" << kChartNs << "\">"
       << "<c:chart xmlns:c=\"" << kChartNs << "\" xmlns:r=\"" << kRelNs << "\" r:id=\"" << rid << "\"/>"
       << "</a:graphicData></a:graphic></p:graphicFrame>";
    if (!fw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, fw.text(), updated, token); !r) return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_add_blob(*chart_uri, kChartContentType, std::move(chart_blob)); !r)
        return std::unexpected(r.error());
    if (*ctd) {
        Blob cb;
        if (auto r = serialize_content_types(env, ct, cb, token); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(cb)); !r) return std::unexpected(r.error());
    }
    if (rels_dirty) {
        if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, new_id);
    ++revision;
    return new_id;
}

auto Document::update_deck_chart_data(HybridTxEngine* writer, const DeckUpdateChartDataSpec& spec,
                                      Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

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
    if (!n.is_chart) return std::unexpected(InternalError::InvalidArgument);

    Text crid = find_chart_rid_in_node(env, sblob.text(), n, token);
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    Text chart_uri = find_rel_target_by_id(srels, crid);
    auto cidx = parts_->find(chart_uri);
    if (!cidx) return std::unexpected(InternalError::Stale);
    auto cblob = parts_->items[*cidx].materialize(parts_->store, token);
    if (!cblob) return std::unexpected(cblob.error());

    DeckChartInspectResult prev(env);
    if (auto r = parse_chart_xml(env, arena, cblob->text(), prev, token); !r) return std::unexpected(r.error());

    // Merge new fields over parsed existing chart metadata.
    Text ct = prev.chart_type.empty() ? Text{"column"} : prev.chart_type;
    std::span<const Text> cats = spec.has_categories ? spec.categories : std::span<const Text>{prev.categories.data(), prev.categories.size()};
    Vec<DeckChartSeriesSpec> merged_series(env.memory, Budget::staging);
    std::span<const DeckChartSeriesSpec> sers = spec.series;
    if (!spec.has_series) {
        for (std::size_t i = 0; i < prev.series.size(); ++i) {
            DeckChartSeriesSpec ss{};
            ss.name = prev.series[i].name;
            ss.values = {prev.values.data() + prev.series[i].first_value, prev.series[i].value_count};
            if (auto p = merged_series.push(ss); !p) return std::unexpected(p.error());
        }
        sers = {merged_series.data(), merged_series.size()};
    }
    const bool has_title = spec.has_title || !prev.title.empty();
    const Text title = spec.has_title ? spec.title : prev.title;
    const bool overlay = spec.has_title_overlay ? spec.title_overlay : prev.title_overlay;
    const Text legend = spec.has_legend ? spec.legend : prev.legend;
    DeckChartDataLabelsSpec dl = spec.data_labels;
    if (!dl.present && prev.show_value_labels) { dl.present = true; dl.show_value = true; }
    DeckChartAxisSpec va = spec.value_axis;
    if (!va.present && !prev.value_axis_format.empty()) { va.present = true; va.number_format = prev.value_axis_format; }
    DeckChartAxisSpec ca = spec.category_axis;
    if (!ca.present && !prev.category_axis_format.empty()) { ca.present = true; ca.number_format = prev.category_axis_format; }

    Blob chart_blob;
    if (auto r = drawingml::build_chart_xml(env, ct, cats, sers, has_title, title, overlay, legend, dl, va, ca, chart_blob, token); !r)
        return std::unexpected(r.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(chart_uri, std::move(chart_blob)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::inspect_deck_chart(Text slide_locator, Text shape_locator,
                                  DeckChartInspectResult& out, Cancel token) const noexcept -> Expected<void> {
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
    if (!n.is_chart) return std::unexpected(InternalError::InvalidArgument);

    Text crid = find_chart_rid_in_node(env, sblob.text(), n, token);
    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, tmp, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    Text chart_uri = find_rel_target_by_id(srels, crid);
    auto cidx = parts_->find(chart_uri);
    if (!cidx) return std::unexpected(InternalError::Stale);
    auto cblob = parts_->items[*cidx].materialize(parts_->store, token);
    if (!cblob) return std::unexpected(cblob.error());

    out.slide_index = slide_idx;
    out.slide_id = info.slides[slide_idx].id;
    out.shape_id = n.shape_id;
    auto nm = copy_text(out.strings, n.name);
    auto cu = copy_text(out.strings, chart_uri);
    if (!nm || !cu) return std::unexpected(InternalError::BudgetExceeded);
    out.shape_name = *nm;
    out.chart_uri = *cu;
    return parse_chart_xml(env, out.strings, cblob->text(), out, token);
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
