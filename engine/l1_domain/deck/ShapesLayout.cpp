/**
 * @file ShapesLayout.cpp
 * @brief PresentationML shape creation, formatting, geometry, grouping, connectors, alignment, hyperlinks, z-order, and metadata.
 */

#include "DeckInternal.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

bool is_valid_preset_name(Text s) noexcept {
    if (s.empty() || s.size() > 64) return false;
    for (char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

Text map_connector_preset(Text preset) noexcept {
    if (preset.empty() || eq_ascii(preset, "straight") || eq_ascii(preset, "straightConnector1") || eq_ascii(preset, "line"))
        return "straightConnector1";
    if (eq_ascii(preset, "elbow") || eq_ascii(preset, "bent") || eq_ascii(preset, "bentConnector3"))
        return "bentConnector3";
    if (eq_ascii(preset, "bentConnector2")) return "bentConnector2";
    if (eq_ascii(preset, "bentConnector4")) return "bentConnector4";
    if (eq_ascii(preset, "bentConnector5")) return "bentConnector5";
    if (eq_ascii(preset, "curved") || eq_ascii(preset, "curvedConnector3"))
        return "curvedConnector3";
    if (eq_ascii(preset, "curvedConnector2")) return "curvedConnector2";
    if (eq_ascii(preset, "curvedConnector4")) return "curvedConnector4";
    if (eq_ascii(preset, "curvedConnector5")) return "curvedConnector5";
    return {};
}

bool is_valid_guide_name(Text s) noexcept {
    if (s.empty() || s.size() > 32) return false;
    for (char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

// Compute connector xfrm from start and end world points (handles reverse quadrants!).
ShapeXfrm compute_connector_xfrm(int64_t sx, int64_t sy, int64_t ex, int64_t ey) noexcept {
    ShapeXfrm x{};
    x.present = true;
    x.has_off = true;
    x.has_ext = true;
    x.x = std::min(sx, ex);
    x.y = std::min(sy, ey);
    x.cx = std::abs(ex - sx);
    x.cy = std::abs(ey - sy);
    x.has_flip_h = (ex < sx);
    x.flip_h = (ex < sx);
    x.has_flip_v = (ey < sy);
    x.flip_v = (ey < sy);
    return x;
}

// Parse existing spPr child elements so patching fill or shadow preserves strict ECMA-376 order.
struct SpPrParts {
    Text xfrm{};
    Text geom{};
    Text fill{};
    Text ln{};
    Text effect{};
    Text rest{};
};

auto split_sppr_children(Environment& env, Text xml, std::size_t sppr_start, std::size_t sppr_end,
                         SpPrParts& out, Cancel cancel) noexcept -> Expected<void> {
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_sppr = false;
    unsigned sppr_depth = 0;
    bool in_child = false;
    std::size_t c_start = 0;
    Text c_local{};
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_sppr && off == sppr_start) {
                in_sppr = true;
                sppr_depth = ev->depth;
            } else if (in_sppr && !in_child && ev->depth == sppr_depth + 1) {
                in_child = true;
                c_start = off;
                c_local = ev->local();
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_child && ev->depth == sppr_depth + 1) {
                Text slice = xml.substr(c_start, off + ev->bytes.size() - c_start);
                if (c_local == "xfrm") out.xfrm = slice;
                else if (c_local == "prstGeom" || c_local == "custGeom") out.geom = slice;
                else if (c_local == "noFill" || c_local == "solidFill" || c_local == "gradFill" ||
                         c_local == "blipFill" || c_local == "pattFill" || c_local == "grpFill")
                    out.fill = slice;
                else if (c_local == "ln") out.ln = slice;
                else if (c_local == "effectLst" || c_local == "effectDag") out.effect = slice;
                else if (out.rest.empty()) out.rest = slice;
                in_child = false;
            } else if (in_sppr && ev->depth == sppr_depth) {
                break;
            }
        }
    }
    return {};
}

// Compute sibling children of a container (either p:spTree or p:grpSp).
auto collect_direct_children(const SlideShapeTree& tree, int32_t parent_idx,
                             Vec<int32_t>& out) noexcept -> Expected<void> {
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        if (tree.nodes[i].parent_idx == parent_idx) {
            if (auto r = out.push(static_cast<int32_t>(i)); !r) return r;
        }
    }
    return {};
}

// Rewrite a single <a:cxnSp> node's <a:stCxn>/<a:endCxn> and <a:xfrm> inside XML.
auto rewrite_connector_bindings(Environment& env, Text xml, const DeckShapeNode& cxn,
                                bool set_st, uint32_t st_id, uint32_t st_idx,
                                bool set_en, uint32_t en_id, uint32_t en_idx,
                                bool has_new_xfrm, const ShapeXfrm& new_xfrm,
                                Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    // Parse cNvCxnSpPr and xfrm spans inside this cxnSp.
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_cxn = false;
    unsigned cxn_depth = 0;
    bool has_cnv_cxn = false;
    std::size_t cnv_cxn_start = 0, cnv_cxn_end = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (!in_cxn && off == cxn.start_off) { in_cxn = true; cxn_depth = ev->depth; }
            else if (in_cxn && is_pres_ns(ev->ns()) && ev->local() == "cNvCxnSpPr") {
                has_cnv_cxn = true;
                cnv_cxn_start = off;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_cxn && has_cnv_cxn && cnv_cxn_end == 0 && is_pres_ns(ev->ns()) && ev->local() == "cNvCxnSpPr") {
                cnv_cxn_end = off + ev->bytes.size();
            } else if (in_cxn && ev->depth == cxn_depth) {
                break;
            }
        }
    }
    if (!has_cnv_cxn || cnv_cxn_end == 0) return std::unexpected(InternalError::InvalidXml);

    Writer cnv_w(env);
    cnv_w << "<p:cNvCxnSpPr>";
    if (set_st) cnv_w << "<a:stCxn id=\"" << st_id << "\" idx=\"" << st_idx << "\"/>";
    if (set_en) cnv_w << "<a:endCxn id=\"" << en_id << "\" idx=\"" << en_idx << "\"/>";
    cnv_w << "</p:cNvCxnSpPr>";

    Writer xw(env);
    if (has_new_xfrm) write_xfrm_xml(xw, "a:xfrm", new_xfrm);
    if (!cnv_w.good() || !xw.good()) return std::unexpected(InternalError::BudgetExceeded);

    // Apply both replacements in ascending offset order.
    Writer out(env);
    if (has_new_xfrm && cxn.has_xfrm_span) {
        if (cnv_cxn_start < cxn.xfrm_start) {
            out << xml.substr(0, cnv_cxn_start) << cnv_w.text()
                << xml.substr(cnv_cxn_end, cxn.xfrm_start - cnv_cxn_end) << xw.text()
                << xml.substr(cxn.xfrm_end);
        } else {
            out << xml.substr(0, cxn.xfrm_start) << xw.text()
                << xml.substr(cxn.xfrm_end, cnv_cxn_start - cxn.xfrm_end) << cnv_w.text()
                << xml.substr(cnv_cxn_end);
        }
    } else {
        out << xml.substr(0, cnv_cxn_start) << cnv_w.text() << xml.substr(cnv_cxn_end);
    }
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, out.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(out.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

// Recompute child xfrm in parent coordinates when ungrouping a p:grpSp.
auto remap_child_xfrm(Environment& env, const DeckShapeNode& grp, const DeckShapeNode& child,
                      Text child_raw, Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    const int64_t ch_x = grp.xfrm.has_ch_off ? grp.xfrm.ch_x : grp.xfrm.x;
    const int64_t ch_y = grp.xfrm.has_ch_off ? grp.xfrm.ch_y : grp.xfrm.y;
    const int64_t ch_cx = (grp.xfrm.has_ch_ext && grp.xfrm.ch_cx > 0) ? grp.xfrm.ch_cx : (grp.xfrm.cx > 0 ? grp.xfrm.cx : 1);
    const int64_t ch_cy = (grp.xfrm.has_ch_ext && grp.xfrm.ch_cy > 0) ? grp.xfrm.ch_cy : (grp.xfrm.cy > 0 ? grp.xfrm.cy : 1);
    const double sx = static_cast<double>(grp.xfrm.cx) / static_cast<double>(ch_cx);
    const double sy = static_cast<double>(grp.xfrm.cy) / static_cast<double>(ch_cy);

    ShapeXfrm nx = child.xfrm;
    nx.present = true;
    nx.has_off = true;
    nx.has_ext = true;
    nx.x = grp.xfrm.x + static_cast<int64_t>(std::llround(static_cast<double>(child.xfrm.x - ch_x) * sx));
    nx.y = grp.xfrm.y + static_cast<int64_t>(std::llround(static_cast<double>(child.xfrm.y - ch_y) * sy));
    nx.cx = static_cast<int64_t>(std::llround(static_cast<double>(child.xfrm.cx) * sx));
    nx.cy = static_cast<int64_t>(std::llround(static_cast<double>(child.xfrm.cy) * sy));
    if (child.local_tag == "grpSp") {
        // Keep nested group's internal child frame intact; only its outer off/ext change.
    }
    if (!child.has_xfrm_span) {
        auto b = env.blobs.copy(child_raw, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        out_blob = std::move(*b);
        return {};
    }
    const std::size_t rel_s = child.xfrm_start - child.start_off;
    const std::size_t rel_e = child.xfrm_end - child.start_off;
    if (rel_s > rel_e || rel_e > child_raw.size()) return std::unexpected(InternalError::InvalidXml);
    Text xtag = (child.local_tag == "graphicFrame") ? Text{"p:xfrm"} : Text{"a:xfrm"};
    Writer xw(env);
    write_xfrm_xml(xw, xtag, nx);
    if (!xw.good()) return std::unexpected(InternalError::BudgetExceeded);
    // Child is an XML fragment without ancestor xmlns declarations; caller validates the full slide XML.
    Writer cw(env);
    cw << child_raw.substr(0, rel_s) << xw.text() << child_raw.substr(rel_e);
    if (!cw.good()) return std::unexpected(InternalError::BudgetExceeded);
    auto b = env.blobs.copy(cw.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

// Update or insert attributes on a <p:cNvPr ...> start tag while keeping child elements intact.
auto patch_cnvpr_attrs(Environment& env, Text xml, const DeckShapeNode& node,
                       bool has_alt, Text alt_text,
                       bool has_title, Text title,
                       bool has_hidden, bool hidden,
                       Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    if (!node.has_cnvpr_span) return std::unexpected(InternalError::InvalidXml);
    std::size_t tag_end = 0;
    bool sc = false;
    if (!find_start_tag_end(xml, node.cnvpr_start, tag_end, sc))
        return std::unexpected(InternalError::InvalidXml);
    Text start_tag = xml.substr(node.cnvpr_start, tag_end - node.cnvpr_start);

    // Strip target attributes from start tag and rebuild cleanly.
    Writer tw(env);
    // Copy element name
    std::size_t i = 0;
    while (i < start_tag.size() && start_tag[i] != ' ' && start_tag[i] != '\t' &&
           start_tag[i] != '\r' && start_tag[i] != '\n' && start_tag[i] != '/' && start_tag[i] != '>') {
        ++i;
    }
    tw << start_tag.substr(0, i);
    while (i < start_tag.size()) {
        while (i < start_tag.size() && (start_tag[i] == ' ' || start_tag[i] == '\t' ||
                                        start_tag[i] == '\r' || start_tag[i] == '\n'))
            ++i;
        if (i >= start_tag.size() || start_tag[i] == '>' || start_tag[i] == '/') break;
        std::size_t ks = i;
        while (i < start_tag.size() && start_tag[i] != '=' && start_tag[i] != ' ' && start_tag[i] != '>') ++i;
        Text key = start_tag.substr(ks, i - ks);
        while (i < start_tag.size() && (start_tag[i] == ' ' || start_tag[i] == '\t')) ++i;
        if (i >= start_tag.size() || start_tag[i] != '=') break;
        ++i;
        while (i < start_tag.size() && (start_tag[i] == ' ' || start_tag[i] == '\t')) ++i;
        if (i >= start_tag.size() || (start_tag[i] != '"' && start_tag[i] != '\'')) break;
        char q = start_tag[i++];
        std::size_t vs = i;
        while (i < start_tag.size() && start_tag[i] != q) ++i;
        Text val = start_tag.substr(vs, i - vs);
        if (i < start_tag.size()) ++i;

        if ((has_alt && key == "descr") || (has_title && key == "title") || (has_hidden && key == "hidden"))
            continue;
        tw << " " << key << "=\"" << val << "\"";
    }
    if (has_alt) { tw << " descr=\""; tw.escape(alt_text); tw << "\""; }
    if (has_title) { tw << " title=\""; tw.escape(title); tw << "\""; }
    if (has_hidden) tw << " hidden=\"" << (hidden ? "1" : "0") << "\"";
    tw << (sc ? "/>" : ">");
    if (!tw.good()) return std::unexpected(InternalError::BudgetExceeded);
    return splice_xml(env, xml, node.cnvpr_start, tag_end, tw.text(), out_blob, cancel);
}

// Reorder a node within its parent container by splicing all sibling byte spans in the new order.
auto reorder_siblings_xml(Environment& env, const SlideShapeTree& tree,
                          const Vec<int32_t>& ordered_indices,
                          const Vec<int32_t>& original_indices,
                          Blob& out_blob, Cancel cancel) noexcept -> Expected<void> {
    if (original_indices.size() < 2) {
        auto b = env.blobs.copy(tree.xml, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        out_blob = std::move(*b);
        return {};
    }
    Writer w(env);
    std::size_t cursor = 0;
    for (std::size_t k = 0; k < original_indices.size(); ++k) {
        const auto& orig = tree.nodes[static_cast<std::size_t>(original_indices[k])];
        const auto& repl = tree.nodes[static_cast<std::size_t>(ordered_indices[k])];
        w << tree.xml.substr(cursor, orig.start_off - cursor);
        w << tree.xml.substr(repl.start_off, repl.end_off - repl.start_off);
        cursor = orig.end_off;
    }
    w << tree.xml.substr(cursor);
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

// Collect r:id / r:embed / r:link attributes in an XML slice (for orphan cleanup on delete).
void collect_rids_in_slice(Text slice, SlabArena& arena, Vec<Text>& out) noexcept {
    std::size_t pos = 0;
    while (pos < slice.size()) {
        auto eq = slice.find('=', pos);
        if (eq == Text::npos) break;
        std::size_t ns = eq;
        while (ns > pos && slice[ns - 1] != ' ' && slice[ns - 1] != '\t' && slice[ns - 1] != '\r' && slice[ns - 1] != '\n')
            --ns;
        Text attr = slice.substr(ns, eq - ns);
        std::size_t vs = eq + 1;
        if (vs < slice.size() && (slice[vs] == '"' || slice[vs] == '\'')) {
            char q = slice[vs];
            auto ve = slice.find(q, vs + 1);
            if (ve == Text::npos) break;
            if (attr == "r:id" || attr == "r:embed" || attr == "r:link") {
                if (auto c = copy_text(arena, slice.substr(vs + 1, ve - vs - 1))) {
                    (void)out.push(*c);
                }
            }
            pos = ve + 1;
        } else {
            pos = vs;
        }
    }
}

bool rid_referenced_in_xml(Text xml, Text rid) noexcept {
    std::size_t pos = 0;
    while ((pos = xml.find(rid, pos)) != Text::npos) {
        if (pos > 0 && (xml[pos - 1] == '"' || xml[pos - 1] == '\'') &&
            pos + rid.size() < xml.size() && xml[pos + rid.size()] == xml[pos - 1]) {
            return true;
        }
        pos += rid.size();
    }
    return false;
}

} // namespace

auto refresh_bound_connectors_xml(Environment& env, Text slide_xml, Cancel cancel) noexcept -> Expected<Blob> {
    Blob cur;
    {
        auto b = env.blobs.copy(slide_xml, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        cur = std::move(*b);
    }
    // Iterate until all bound connectors are up to date (bounded by connector count).
    for (int pass = 0; pass < 64; ++pass) {
        SlabArena arena(env.memory, Budget::staging);
        SlideShapeTree tree(env);
        if (auto r = parse_slide_shape_tree(env, arena, cur.text(), tree, cancel); !r)
            return std::unexpected(r.error());
        bool updated_any = false;
        for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
            const auto& cxn = tree.nodes[i];
            if (cxn.local_tag != "cxnSp" || !cxn.has_st_cxn || !cxn.has_end_cxn) continue;
            if (cxn.parent_idx >= 0) continue; // Only top-level connectors use world coordinates directly.
            const int32_t si = tree.find_by_id(cxn.st_cxn_id);
            const int32_t ei = tree.find_by_id(cxn.end_cxn_id);
            if (si < 0 || ei < 0) continue;
            int64_t sx = 0, sy = 0, ex = 0, ey = 0;
            connection_site_point(tree.nodes[static_cast<std::size_t>(si)], cxn.st_cxn_idx, sx, sy);
            connection_site_point(tree.nodes[static_cast<std::size_t>(ei)], cxn.end_cxn_idx, ex, ey);
            ShapeXfrm nx = compute_connector_xfrm(sx, sy, ex, ey);
            if (cxn.xfrm.x == nx.x && cxn.xfrm.y == nx.y && cxn.xfrm.cx == nx.cx && cxn.xfrm.cy == nx.cy &&
                cxn.xfrm.flip_h == nx.flip_h && cxn.xfrm.flip_v == nx.flip_v)
                continue;
            Blob next;
            if (auto r = rewrite_connector_bindings(env, cur.text(), cxn, true, cxn.st_cxn_id, cxn.st_cxn_idx,
                                                    true, cxn.end_cxn_id, cxn.end_cxn_idx, true, nx, next, cancel); !r)
                return std::unexpected(r.error());
            cur = std::move(next);
            updated_any = true;
            break; // Re-parse offsets for next connector.
        }
        if (!updated_any) break;
    }
    return cur;
}

} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

auto Document::add_deck_shape(HybridTxEngine* writer, const DeckAddShapeSpec& spec,
                              Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    Text preset = spec.preset.empty() ? Text{"rect"} : spec.preset;
    if (!is_valid_preset_name(preset)) return std::unexpected(InternalError::InvalidArgument);
    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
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

    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);
    ShapeXfrm x{};
    x.present = true;
    x.has_off = true;
    x.has_ext = true;
    x.x = spec.bounds.has_x ? spec.bounds.x_emu : 914400;
    x.y = spec.bounds.has_y ? spec.bounds.y_emu : 914400;
    x.cx = spec.bounds.has_w ? spec.bounds.w_emu : 2743200;
    x.cy = spec.bounds.has_h ? spec.bounds.h_emu : 914400;

    bool has_adj_override = false;
    for (const auto& gd : spec.adjustments) {
        if (!is_valid_guide_name(gd.name)) return std::unexpected(InternalError::InvalidArgument);
        if (gd.name == "adj") has_adj_override = true;
    }
    int64_t computed_adj = 0;
    const bool emit_computed_adj = !has_adj_override && (spec.has_corner_radius_emu || spec.has_corner_radius);
    if (emit_computed_adj) {
        if (spec.has_corner_radius_emu) {
            const int64_t min_dim = std::max<int64_t>(1, std::min(x.cx, x.cy));
            computed_adj = std::clamp<int64_t>(
                static_cast<int64_t>(std::llround(static_cast<double>(spec.corner_radius_emu) * 100000.0 / static_cast<double>(min_dim))),
                0, 50000);
        } else {
            const double v = spec.corner_radius;
            if (v >= 0.0 && v <= 0.5)
                computed_adj = static_cast<int64_t>(std::llround(v * 100000.0));
            else
                computed_adj = std::clamp<int64_t>(static_cast<int64_t>(std::llround(v)), 0, 50000);
        }
    }

    Writer sw(env);
    sw << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) sw.escape(spec.name);
    else sw << "Shape " << new_id;
    sw << "\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr>";
    write_xfrm_xml(sw, "a:xfrm", x);
    sw << "<a:prstGeom prst=\"" << preset << "\">";
    if (!spec.adjustments.empty() || emit_computed_adj) {
        sw << "<a:avLst>";
        if (emit_computed_adj) sw << "<a:gd name=\"adj\" fmla=\"val " << computed_adj << "\"/>";
        for (const auto& gd : spec.adjustments) {
            sw << "<a:gd name=\"" << gd.name << "\" fmla=\"val " << gd.val << "\"/>";
        }
        sw << "</a:avLst>";
    } else {
        sw << "<a:avLst/>";
    }
    sw << "</a:prstGeom>";
    if (spec.fill.present) write_fill_xml(sw, spec.fill);
    if (spec.line.present) write_line_xml(sw, spec.line);
    if (spec.shadow.present) write_shadow_xml(sw, spec.shadow);
    sw << "</p:spPr>";
    write_txbody_xml(sw, spec.body, false);
    sw << "</p:sp>";
    if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, sw.text(), updated, token); !r) return std::unexpected(r.error());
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

auto Document::set_deck_shape_fill(HybridTxEngine* writer, const DeckSetShapeFillSpec& spec,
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
    if (!n.has_sppr_span || (n.local_tag != "sp" && n.local_tag != "cxnSp"))
        return std::unexpected(InternalError::InvalidArgument);

    SpPrParts sp{};
    if (auto r = split_sppr_children(env, sblob.text(), n.sppr_start, n.sppr_end, sp, token); !r)
        return std::unexpected(r.error());
    Writer fw(env);
    fw << "<p:spPr>" << sp.xfrm << sp.geom;
    if (spec.fill.present) write_fill_xml(fw, spec.fill);
    fw << sp.ln << sp.effect << sp.rest << "</p:spPr>";
    if (!fw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = splice_xml(env, sblob.text(), n.sppr_start, n.sppr_end, fw.text(), updated, token); !r)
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

auto Document::set_deck_shape_shadow(HybridTxEngine* writer, const DeckSetShapeShadowSpec& spec,
                                     Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || !spec.shadow.present) return std::unexpected(InternalError::InvalidArgument);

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
    if (!n.has_sppr_span || (n.local_tag != "sp" && n.local_tag != "pic" && n.local_tag != "cxnSp"))
        return std::unexpected(InternalError::InvalidArgument);

    SpPrParts sp{};
    if (auto r = split_sppr_children(env, sblob.text(), n.sppr_start, n.sppr_end, sp, token); !r)
        return std::unexpected(r.error());
    Writer fw(env);
    fw << "<p:spPr>" << sp.xfrm << sp.geom << sp.fill << sp.ln;
    write_shadow_xml(fw, spec.shadow);
    fw << sp.rest << "</p:spPr>";
    if (!fw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = splice_xml(env, sblob.text(), n.sppr_start, n.sppr_end, fw.text(), updated, token); !r)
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

auto Document::set_deck_shape_geometry(HybridTxEngine* writer, const DeckSetShapeGeometrySpec& spec,
                                       Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    if ((spec.bounds.has_w && spec.bounds.w_emu <= 0) || (spec.bounds.has_h && spec.bounds.h_emu <= 0))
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
    ShapeXfrm nx = n.xfrm;
    nx.present = true;
    nx.has_off = true;
    nx.has_ext = true;
    if (spec.bounds.present) {
        if (spec.bounds.has_x) nx.x = spec.bounds.x_emu;
        if (spec.bounds.has_y) nx.y = spec.bounds.y_emu;
        if (spec.bounds.has_w) nx.cx = spec.bounds.w_emu;
        if (spec.bounds.has_h) nx.cy = spec.bounds.h_emu;
    }
    if (spec.has_rotation_deg) {
        nx.has_rot = true;
        nx.rot = static_cast<int64_t>(std::llround(spec.rotation_deg * 60000.0));
    }
    if (spec.has_flip_h) { nx.has_flip_h = true; nx.flip_h = spec.flip_h; }
    if (spec.has_flip_v) { nx.has_flip_v = true; nx.flip_v = spec.flip_v; }

    Text xtag = (n.local_tag == "graphicFrame") ? Text{"p:xfrm"} : Text{"a:xfrm"};
    Writer xw(env);
    write_xfrm_xml(xw, xtag, nx);
    if (!xw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob patched;
    if (n.has_xfrm_span) {
        if (auto r = splice_xml(env, sblob.text(), n.xfrm_start, n.xfrm_end, xw.text(), patched, token); !r)
            return std::unexpected(r.error());
    } else if (n.has_sppr_span) {
        std::size_t after_gt = 0;
        bool sc = false;
        if (!find_start_tag_end(sblob.text(), n.sppr_start, after_gt, sc))
            return std::unexpected(InternalError::InvalidXml);
        if (sc) {
            Writer sw(env);
            sw << "<p:spPr>" << xw.text() << "</p:spPr>";
            if (!sw.good()) return std::unexpected(InternalError::BudgetExceeded);
            if (auto r = splice_xml(env, sblob.text(), n.sppr_start, n.sppr_end, sw.text(), patched, token); !r)
                return std::unexpected(r.error());
        } else {
            if (auto r = splice_xml(env, sblob.text(), after_gt, after_gt, xw.text(), patched, token); !r)
                return std::unexpected(r.error());
        }
    } else {
        return std::unexpected(InternalError::InvalidXml);
    }

    auto refreshed = refresh_bound_connectors_xml(env, patched.text(), token);
    if (!refreshed) return std::unexpected(refreshed.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(*refreshed)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::delete_deck_shape(HybridTxEngine* writer, Text shape_locator,
                                 Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, {}, shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());

    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    const uint32_t deleted_id = n.shape_id;
    uint32_t new_retired = std::max(max_retired_shape_id_, deleted_id);

    // Collect IDs of target + descendants (if deleting a grpSp) and referenced rIds.
    Vec<uint32_t> removed_ids(env.memory, Budget::staging);
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        if (tree.is_descendant_of(static_cast<int32_t>(i), node_idx)) {
            if (auto r = removed_ids.push(tree.nodes[i].shape_id); !r) return std::unexpected(r.error());
            new_retired = std::max(new_retired, tree.nodes[i].shape_id);
        }
    }
    Vec<Text> removed_rids(env.memory, Budget::staging);
    collect_rids_in_slice(sblob.text().substr(n.start_off, n.end_off - n.start_off), arena, removed_rids);

    Blob cur;
    if (auto r = splice_xml(env, sblob.text(), n.start_off, n.end_off, {}, cur, token); !r)
        return std::unexpected(r.error());

    // Detach any connector stCxn/endCxn referencing deleted shape IDs.
    for (int pass = 0; pass < 64; ++pass) {
        SlabArena tmp(env.memory, Budget::staging);
        SlideShapeTree ct(env);
        if (auto r = parse_slide_shape_tree(env, tmp, cur.text(), ct, token); !r)
            return std::unexpected(r.error());
        bool detached = false;
        for (std::size_t i = 0; i < ct.nodes.size(); ++i) {
            const auto& cxn = ct.nodes[i];
            if (cxn.local_tag != "cxnSp") continue;
            bool drop_st = false, drop_en = false;
            if (cxn.has_st_cxn) {
                for (std::size_t k = 0; k < removed_ids.size(); ++k)
                    if (removed_ids[k] == cxn.st_cxn_id) { drop_st = true; break; }
            }
            if (cxn.has_end_cxn) {
                for (std::size_t k = 0; k < removed_ids.size(); ++k)
                    if (removed_ids[k] == cxn.end_cxn_id) { drop_en = true; break; }
            }
            if (drop_st || drop_en) {
                Blob next;
                ShapeXfrm dummy{};
                if (auto r = rewrite_connector_bindings(env, cur.text(), cxn,
                                                        cxn.has_st_cxn && !drop_st, cxn.st_cxn_id, cxn.st_cxn_idx,
                                                        cxn.has_end_cxn && !drop_en, cxn.end_cxn_id, cxn.end_cxn_idx,
                                                        false, dummy, next, token); !r)
                    return std::unexpected(r.error());
                cur = std::move(next);
                detached = true;
                break;
            }
        }
        if (!detached) break;
    }

    // Prune any <p:timing> animation/media/build-list references to deleted shape IDs.
    if (removed_ids.size() > 0) {
        Blob pruned;
        uint32_t pruned_cnt = 0;
        auto did_prune = prune_slide_timing_for_shapes(env, cur.text(),
                                                       {removed_ids.data(), removed_ids.size()},
                                                       pruned, pruned_cnt, token);
        if (!did_prune) return std::unexpected(did_prune.error());
        if (*did_prune) cur = std::move(pruned);
    }

    StagedOp staged(env);
    if (removed_rids.size() > 0) {
        Vec<RelEntry> srels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
        bool rels_dirty = false;
        Vec<Text> dropped_targets(env.memory, Budget::staging);
        for (std::size_t i = 0; i < removed_rids.size(); ++i) {
            Text rid = removed_rids[i];
            if (rid_referenced_in_xml(cur.text(), rid)) continue;
            for (std::size_t ri = 0; ri < srels.size(); ++ri) {
                if (srels[ri].id == rid &&
                    (ends_with_ascii(srels[ri].type, kImageRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kAudioRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kVideoRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kMediaRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kChartRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kHyperlinkRelSuffix) ||
                     ends_with_ascii(srels[ri].type, kOleRelSuffix))) {
                    if (!srels[ri].external && !srels[ri].resolved.empty()) {
                        if (auto r = dropped_targets.push(srels[ri].resolved); !r) return std::unexpected(r.error());
                    }
                    remove_rel_by_id(srels, rid);
                    rels_dirty = true;
                    break;
                }
            }
        }
        if (rels_dirty) {
            if (auto r = staged.stage_upsert_rels(slide_uri, srels, token); !r) return std::unexpected(r.error());
            auto ruri = rels_uri_for(arena, slide_uri);
            if (!ruri) return std::unexpected(ruri.error());
            UriSet excluded(env.memory), references(env.memory);
            if (auto r = excluded.push(*ruri); !r) return std::unexpected(r.error());
            if (dropped_targets.size()) {
                if (auto r = collect_references(env, parts_, excluded, srels, references, arena, token); !r)
                    return std::unexpected(r.error());
            }
            ContentTypes ct(env);
            bool ct_dirty = false;
            if (auto r = parse_content_types(env, arena, parts_, ct, token); !r) return std::unexpected(r.error());
            for (std::size_t ti = 0; ti < dropped_targets.size(); ++ti) {
                if (!references.contains(dropped_targets[ti]) && parts_->find(dropped_targets[ti])) {
                    if (auto r = staged.stage_remove(dropped_targets[ti]); !r) return std::unexpected(r.error());
                    if (ct.remove_override(dropped_targets[ti])) ct_dirty = true;
                }
            }
            if (ct_dirty) {
                Blob ct_blob;
                if (auto r = serialize_content_types(env, ct, ct_blob, token); !r) return std::unexpected(r.error());
                if (auto r = staged.stage_replace_blob("[Content_Types].xml", std::move(ct_blob)); !r)
                    return std::unexpected(r.error());
            }
        }
    }

    if (auto r = staged.stage_replace_blob(slide_uri, std::move(cur)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = new_retired;
    ++revision;
    return deleted_id;
}

auto Document::group_deck_shapes(HybridTxEngine* writer, const DeckGroupShapesSpec& spec,
                                 Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.shapes.size() < 2)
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

    Vec<int32_t> member_indices(env.memory, Budget::staging);
    int32_t common_parent = -2;
    for (Text raw_loc : spec.shapes) {
        ShapeLocatorSpec sl{};
        if (!parse_shape_locator(raw_loc, sl)) return std::unexpected(InternalError::InvalidArgument);
        if (sl.has_shape_id) {
            if (auto ok = tree.reject_if_sp_tree_id(sl.shape_id); !ok) return std::unexpected(ok.error());
        }
        int32_t ni = sl.has_shape_id ? tree.find_by_id(sl.shape_id) : tree.find_by_name(sl.name);
        if (ni < 0) return std::unexpected(InternalError::Stale);
        const auto& node = tree.nodes[static_cast<std::size_t>(ni)];
        if (node.has_ph) return std::unexpected(InternalError::InvalidArgument);
        for (std::size_t k = 0; k < member_indices.size(); ++k)
            if (member_indices[k] == ni) return std::unexpected(InternalError::InvalidArgument);
        if (common_parent == -2) common_parent = node.parent_idx;
        else if (common_parent != node.parent_idx) return std::unexpected(InternalError::Conflict);
        if (auto r = member_indices.push(ni); !r) return std::unexpected(r.error());
    }

    // Sort members by document order (preserves relative Z-order).
    std::sort(member_indices.data(), member_indices.data() + member_indices.size());

    // Union bounding box in parent coordinates.
    int64_t min_x = std::numeric_limits<int64_t>::max();
    int64_t min_y = std::numeric_limits<int64_t>::max();
    int64_t max_x = std::numeric_limits<int64_t>::min();
    int64_t max_y = std::numeric_limits<int64_t>::min();
    for (std::size_t k = 0; k < member_indices.size(); ++k) {
        const auto& m = tree.nodes[static_cast<std::size_t>(member_indices[k])];
        min_x = std::min(min_x, m.xfrm.x);
        min_y = std::min(min_y, m.xfrm.y);
        max_x = std::max(max_x, m.xfrm.x + m.xfrm.cx);
        max_y = std::max(max_y, m.xfrm.y + m.xfrm.cy);
    }
    const int64_t gw = std::max<int64_t>(0, max_x - min_x);
    const int64_t gh = std::max<int64_t>(0, max_y - min_y);
    const uint32_t grp_id = tree.next_shape_id(max_retired_shape_id_);

    Writer gw_xml(env);
    gw_xml << "<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"" << grp_id << "\" name=\"";
    if (!spec.name.empty()) gw_xml.escape(spec.name);
    else gw_xml << "Group " << grp_id;
    gw_xml << "\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm>"
           << "<a:off x=\"" << min_x << "\" y=\"" << min_y << "\"/>"
           << "<a:ext cx=\"" << gw << "\" cy=\"" << gh << "\"/>"
           << "<a:chOff x=\"" << min_x << "\" y=\"" << min_y << "\"/>"
           << "<a:chExt cx=\"" << std::max<int64_t>(1, gw) << "\" cy=\"" << std::max<int64_t>(1, gh) << "\"/>"
           << "</a:xfrm></p:grpSpPr>";
    for (std::size_t k = 0; k < member_indices.size(); ++k) {
        const auto& m = tree.nodes[static_cast<std::size_t>(member_indices[k])];
        gw_xml << sblob->text().substr(m.start_off, m.end_off - m.start_off);
    }
    gw_xml << "</p:grpSp>";
    if (!gw_xml.good()) return std::unexpected(InternalError::BudgetExceeded);

    // Insert new p:grpSp at the last (topmost) member's Z-slot, removing all member spans.
    Writer out(env);
    std::size_t cursor = 0;
    for (std::size_t k = 0; k < member_indices.size(); ++k) {
        const auto& m = tree.nodes[static_cast<std::size_t>(member_indices[k])];
        out << sblob->text().substr(cursor, m.start_off - cursor);
        if (k + 1 == member_indices.size()) out << gw_xml.text();
        cursor = m.end_off;
    }
    out << sblob->text().substr(cursor);
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, out.text(), {.cancel = token}); !v) return std::unexpected(v.error());

    auto refreshed = refresh_bound_connectors_xml(env, out.text(), token);
    if (!refreshed) return std::unexpected(refreshed.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(*refreshed)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    max_retired_shape_id_ = std::max(max_retired_shape_id_, grp_id);
    ++revision;
    return grp_id;
}

auto Document::ungroup_deck_shape(HybridTxEngine* writer, Text slide_locator, Text shape_locator,
                                  Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (shape_locator.empty()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t grp_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, slide_locator, shape_locator,
                                         slide_idx, slide_uri, sblob, tree, grp_idx, token); !r)
        return std::unexpected(r.error());

    const auto& grp = tree.nodes[static_cast<std::size_t>(grp_idx)];
    if (grp.local_tag != "grpSp") return std::unexpected(InternalError::InvalidArgument);
    if (grp.xfrm.has_rot && grp.xfrm.rot != 0) return std::unexpected(InternalError::InvalidArgument);

    Vec<int32_t> children(env.memory, Budget::staging);
    if (auto r = collect_direct_children(tree, grp_idx, children); !r) return std::unexpected(r.error());

    Writer rep(env);
    for (std::size_t k = 0; k < children.size(); ++k) {
        const auto& ch = tree.nodes[static_cast<std::size_t>(children[k])];
        Text ch_raw = sblob.text().substr(ch.start_off, ch.end_off - ch.start_off);
        Blob remapped;
        if (auto r = remap_child_xfrm(env, grp, ch, ch_raw, remapped, token); !r)
            return std::unexpected(r.error());
        rep << remapped.text();
    }
    if (!rep.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob spliced;
    if (auto r = splice_xml(env, sblob.text(), grp.start_off, grp.end_off, rep.text(), spliced, token); !r)
        return std::unexpected(r.error());
    auto refreshed = refresh_bound_connectors_xml(env, spliced.text(), token);
    if (!refreshed) return std::unexpected(refreshed.error());

    // Retire ONLY the group's own shape ID, and prune timing references to it (keeping children's animations).
    const uint32_t retired_grp_id[1] = {grp.shape_id};
    Blob pruned;
    uint32_t pruned_cnt = 0;
    auto did_prune = prune_slide_timing_for_shapes(env, refreshed->text(), retired_grp_id,
                                                   pruned, pruned_cnt, token);
    if (!did_prune) return std::unexpected(did_prune.error());
    Blob final_slide = *did_prune ? std::move(pruned) : std::move(*refreshed);

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(final_slide)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    // Retire ONLY the group's own shape ID, never its children's IDs.
    max_retired_shape_id_ = std::max(max_retired_shape_id_, grp.shape_id);
    ++revision;
    return static_cast<uint32_t>(children.size());
}

auto Document::add_deck_connector(HybridTxEngine* writer, const DeckAddConnectorSpec& spec,
                                  Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty()) return std::unexpected(InternalError::InvalidArgument);
    Text prst = map_connector_preset(spec.preset);
    if (prst.empty()) return std::unexpected(InternalError::InvalidArgument);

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

    auto resolve_ep = [&](const DeckConnectorEndpointSpec& ep, int32_t& out_ni) -> Expected<void> {
        if (ep.shape_id == 0) {
            if (ep.has_point) { out_ni = -1; return {}; }
            return std::unexpected(InternalError::InvalidArgument);
        }
        if (auto ok = tree.reject_if_sp_tree_id(ep.shape_id); !ok) return std::unexpected(ok.error());
        out_ni = tree.find_by_id(ep.shape_id);
        if (out_ni < 0) return std::unexpected(InternalError::Stale);
        if (ep.has_name && tree.nodes[static_cast<std::size_t>(out_ni)].name != ep.name)
            return std::unexpected(InternalError::Conflict);
        return {};
    };
    int32_t si = -1, ei = -1;
    if (auto r = resolve_ep(spec.start, si); !r) return std::unexpected(r.error());
    if (auto r = resolve_ep(spec.end, ei); !r) return std::unexpected(r.error());

    uint32_t s_site = 0, e_site = 0;
    const bool has_ss = (si >= 0) && parse_connection_site(spec.start.site, s_site);
    const bool has_es = (ei >= 0) && parse_connection_site(spec.end.site, e_site);
    int64_t sx = 0, sy = 0, ex = 0, ey = 0;
    auto pick_nearest_site_to_point = [](const DeckShapeNode& n, int64_t px, int64_t py,
                                         bool has_site, uint32_t& site, int64_t& ox_pt, int64_t& oy_pt) {
        if (has_site) {
            connection_site_point(n, site, ox_pt, oy_pt);
            return;
        }
        double best_d2 = 1e60;
        for (uint32_t k = 0; k < 4; ++k) {
            int64_t cx = 0, cy = 0;
            connection_site_point(n, k, cx, cy);
            const double dx = static_cast<double>(cx - px);
            const double dy = static_cast<double>(cy - py);
            const double d2 = dx * dx + dy * dy;
            if (d2 < best_d2) { best_d2 = d2; site = k; ox_pt = cx; oy_pt = cy; }
        }
    };
    if (si >= 0 && ei >= 0) {
        pick_best_connection_sites(tree.nodes[static_cast<std::size_t>(si)],
                                   tree.nodes[static_cast<std::size_t>(ei)],
                                   has_ss, s_site, has_es, e_site, sx, sy, ex, ey);
    } else if (si >= 0) {
        ex = spec.end.x_emu; ey = spec.end.y_emu;
        pick_nearest_site_to_point(tree.nodes[static_cast<std::size_t>(si)], ex, ey, has_ss, s_site, sx, sy);
    } else if (ei >= 0) {
        sx = spec.start.x_emu; sy = spec.start.y_emu;
        pick_nearest_site_to_point(tree.nodes[static_cast<std::size_t>(ei)], sx, sy, has_es, e_site, ex, ey);
    } else {
        sx = spec.start.x_emu; sy = spec.start.y_emu;
        ex = spec.end.x_emu; ey = spec.end.y_emu;
    }
    ShapeXfrm x = compute_connector_xfrm(sx, sy, ex, ey);
    const uint32_t new_id = tree.next_shape_id(max_retired_shape_id_);

    Writer cw(env);
    cw << "<p:cxnSp><p:nvCxnSpPr><p:cNvPr id=\"" << new_id << "\" name=\"";
    if (!spec.name.empty()) cw.escape(spec.name);
    else cw << "Connector " << new_id;
    cw << "\"/><p:cNvCxnSpPr>";
    if (si >= 0) cw << "<a:stCxn id=\"" << spec.start.shape_id << "\" idx=\"" << s_site << "\"/>";
    if (ei >= 0) cw << "<a:endCxn id=\"" << spec.end.shape_id << "\" idx=\"" << e_site << "\"/>";
    cw << "</p:cNvCxnSpPr><p:nvPr/></p:nvCxnSpPr><p:spPr>";
    write_xfrm_xml(cw, "a:xfrm", x);
    cw << "<a:prstGeom prst=\"" << prst << "\"><a:avLst/></a:prstGeom>";
    write_line_xml(cw, spec.line, spec.start_arrow, spec.end_arrow);
    cw << "</p:spPr></p:cxnSp>";
    if (!cw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = append_to_sp_tree(env, tree, cw.text(), updated, token); !r) return std::unexpected(r.error());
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

auto Document::bind_deck_connector(HybridTxEngine* writer, const DeckBindConnectorSpec& spec,
                                   Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.connector_id == 0)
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
    if (auto ok = tree.reject_if_sp_tree_id(spec.connector_id); !ok) return std::unexpected(ok.error());

    const int32_t ci = tree.find_by_id(spec.connector_id);
    if (ci < 0) return std::unexpected(InternalError::Stale);
    const auto& cxn = tree.nodes[static_cast<std::size_t>(ci)];
    if (cxn.local_tag != "cxnSp") return std::unexpected(InternalError::InvalidArgument);

    auto resolve_ep = [&](const DeckConnectorEndpointSpec& ep, int32_t& out_ni) -> Expected<void> {
        if (ep.shape_id == 0) return std::unexpected(InternalError::InvalidArgument);
        if (auto ok = tree.reject_if_sp_tree_id(ep.shape_id); !ok) return std::unexpected(ok.error());
        out_ni = tree.find_by_id(ep.shape_id);
        if (out_ni < 0) return std::unexpected(InternalError::Stale);
        if (ep.has_name && tree.nodes[static_cast<std::size_t>(out_ni)].name != ep.name)
            return std::unexpected(InternalError::Conflict);
        return {};
    };
    int32_t si = -1, ei = -1;
    if (auto r = resolve_ep(spec.start, si); !r) return std::unexpected(r.error());
    if (auto r = resolve_ep(spec.end, ei); !r) return std::unexpected(r.error());

    uint32_t s_site = 0, e_site = 0;
    const bool has_ss = parse_connection_site(spec.start.site, s_site);
    const bool has_es = parse_connection_site(spec.end.site, e_site);
    int64_t sx = 0, sy = 0, ex = 0, ey = 0;
    pick_best_connection_sites(tree.nodes[static_cast<std::size_t>(si)],
                               tree.nodes[static_cast<std::size_t>(ei)],
                               has_ss, s_site, has_es, e_site, sx, sy, ex, ey);
    ShapeXfrm nx = compute_connector_xfrm(sx, sy, ex, ey);

    Blob updated;
    if (auto r = rewrite_connector_bindings(env, sblob->text(), cxn,
                                            true, spec.start.shape_id, s_site,
                                            true, spec.end.shape_id, e_site,
                                            true, nx, updated, token); !r)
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

auto Document::align_deck_shapes(HybridTxEngine* writer, const DeckAlignShapesSpec& spec,
                                 Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.slide_locator.empty() || spec.shapes.empty() || spec.kind.empty())
        return std::unexpected(InternalError::InvalidArgument);

    const bool is_dist_h = eq_ascii(spec.kind, "distribute_h");
    const bool is_dist_v = eq_ascii(spec.kind, "distribute_v");
    const bool is_left = eq_ascii(spec.kind, "left");
    const bool is_center = eq_ascii(spec.kind, "center");
    const bool is_right = eq_ascii(spec.kind, "right");
    const bool is_top = eq_ascii(spec.kind, "top");
    const bool is_middle = eq_ascii(spec.kind, "middle");
    const bool is_bottom = eq_ascii(spec.kind, "bottom");
    if (!is_dist_h && !is_dist_v && !is_left && !is_center && !is_right && !is_top && !is_middle && !is_bottom)
        return std::unexpected(InternalError::InvalidArgument);

    const bool ref_slide = eq_ascii(spec.reference, "slide");
    if (!spec.reference.empty() && !ref_slide && !eq_ascii(spec.reference, "selection"))
        return std::unexpected(InternalError::InvalidArgument);
    if ((is_dist_h || is_dist_v) && spec.shapes.size() < 3)
        return std::unexpected(InternalError::InvalidArgument);
    if (!ref_slide && spec.shapes.size() < 2)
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

    Vec<int32_t> idxs(env.memory, Budget::staging);
    int32_t common_parent = -2;
    for (Text raw_loc : spec.shapes) {
        ShapeLocatorSpec sl{};
        if (!parse_shape_locator(raw_loc, sl)) return std::unexpected(InternalError::InvalidArgument);
        if (sl.has_shape_id) {
            if (auto ok = tree.reject_if_sp_tree_id(sl.shape_id); !ok) return std::unexpected(ok.error());
        }
        int32_t ni = sl.has_shape_id ? tree.find_by_id(sl.shape_id) : tree.find_by_name(sl.name);
        if (ni < 0) return std::unexpected(InternalError::Stale);
        for (std::size_t k = 0; k < idxs.size(); ++k)
            if (idxs[k] == ni) return std::unexpected(InternalError::InvalidArgument);
        const int32_t p = tree.nodes[static_cast<std::size_t>(ni)].parent_idx;
        if (common_parent == -2) common_parent = p;
        else if (common_parent != p) return std::unexpected(InternalError::Conflict);
        if (auto r = idxs.push(ni); !r) return std::unexpected(r.error());
    }

    int64_t ref_x = 0, ref_y = 0, ref_w = info.width_emu, ref_h = info.height_emu;
    if (!ref_slide) {
        int64_t min_x = std::numeric_limits<int64_t>::max();
        int64_t min_y = std::numeric_limits<int64_t>::max();
        int64_t max_x = std::numeric_limits<int64_t>::min();
        int64_t max_y = std::numeric_limits<int64_t>::min();
        for (std::size_t k = 0; k < idxs.size(); ++k) {
            const auto& n = tree.nodes[static_cast<std::size_t>(idxs[k])];
            min_x = std::min(min_x, n.xfrm.x);
            min_y = std::min(min_y, n.xfrm.y);
            max_x = std::max(max_x, n.xfrm.x + n.xfrm.cx);
            max_y = std::max(max_y, n.xfrm.y + n.xfrm.cy);
        }
        ref_x = min_x; ref_y = min_y; ref_w = max_x - min_x; ref_h = max_y - min_y;
    }

    struct Target { int32_t ni; int64_t nx, ny; };
    Vec<Target> targets(env.memory, Budget::staging);
    for (std::size_t k = 0; k < idxs.size(); ++k) {
        const auto& n = tree.nodes[static_cast<std::size_t>(idxs[k])];
        if (auto r = targets.push({idxs[k], n.xfrm.x, n.xfrm.y}); !r) return std::unexpected(r.error());
    }

    if (is_left) { for (std::size_t k = 0; k < targets.size(); ++k) targets[k].nx = ref_x; }
    else if (is_center) {
        for (std::size_t k = 0; k < targets.size(); ++k) {
            const auto& n = tree.nodes[static_cast<std::size_t>(targets[k].ni)];
            targets[k].nx = ref_x + (ref_w - n.xfrm.cx) / 2;
        }
    } else if (is_right) {
        for (std::size_t k = 0; k < targets.size(); ++k) {
            const auto& n = tree.nodes[static_cast<std::size_t>(targets[k].ni)];
            targets[k].nx = ref_x + ref_w - n.xfrm.cx;
        }
    } else if (is_top) { for (std::size_t k = 0; k < targets.size(); ++k) targets[k].ny = ref_y; }
    else if (is_middle) {
        for (std::size_t k = 0; k < targets.size(); ++k) {
            const auto& n = tree.nodes[static_cast<std::size_t>(targets[k].ni)];
            targets[k].ny = ref_y + (ref_h - n.xfrm.cy) / 2;
        }
    } else if (is_bottom) {
        for (std::size_t k = 0; k < targets.size(); ++k) {
            const auto& n = tree.nodes[static_cast<std::size_t>(targets[k].ni)];
            targets[k].ny = ref_y + ref_h - n.xfrm.cy;
        }
    } else if (is_dist_h) {
        std::sort(targets.data(), targets.data() + targets.size(), [&](const Target& a, const Target& b) {
            return tree.nodes[static_cast<std::size_t>(a.ni)].xfrm.x <
                   tree.nodes[static_cast<std::size_t>(b.ni)].xfrm.x;
        });
        int64_t total_w = 0;
        for (std::size_t k = 0; k < targets.size(); ++k)
            total_w += tree.nodes[static_cast<std::size_t>(targets[k].ni)].xfrm.cx;
        const int64_t first_x = tree.nodes[static_cast<std::size_t>(targets[0].ni)].xfrm.x;
        const auto& last = tree.nodes[static_cast<std::size_t>(targets[targets.size() - 1].ni)];
        const int64_t span = (last.xfrm.x + last.xfrm.cx) - first_x;
        const double gap = static_cast<double>(span - total_w) / static_cast<double>(targets.size() - 1);
        double cur_x = static_cast<double>(first_x);
        for (std::size_t k = 0; k < targets.size(); ++k) {
            targets[k].nx = static_cast<int64_t>(std::llround(cur_x));
            cur_x += static_cast<double>(tree.nodes[static_cast<std::size_t>(targets[k].ni)].xfrm.cx) + gap;
        }
    } else if (is_dist_v) {
        std::sort(targets.data(), targets.data() + targets.size(), [&](const Target& a, const Target& b) {
            return tree.nodes[static_cast<std::size_t>(a.ni)].xfrm.y <
                   tree.nodes[static_cast<std::size_t>(b.ni)].xfrm.y;
        });
        int64_t total_h = 0;
        for (std::size_t k = 0; k < targets.size(); ++k)
            total_h += tree.nodes[static_cast<std::size_t>(targets[k].ni)].xfrm.cy;
        const int64_t first_y = tree.nodes[static_cast<std::size_t>(targets[0].ni)].xfrm.y;
        const auto& last = tree.nodes[static_cast<std::size_t>(targets[targets.size() - 1].ni)];
        const int64_t span = (last.xfrm.y + last.xfrm.cy) - first_y;
        const double gap = static_cast<double>(span - total_h) / static_cast<double>(targets.size() - 1);
        double cur_y = static_cast<double>(first_y);
        for (std::size_t k = 0; k < targets.size(); ++k) {
            targets[k].ny = static_cast<int64_t>(std::llround(cur_y));
            cur_y += static_cast<double>(tree.nodes[static_cast<std::size_t>(targets[k].ni)].xfrm.cy) + gap;
        }
    }

    Blob cur = std::move(*sblob);
    for (std::size_t k = 0; k < targets.size(); ++k) {
        const uint32_t sid = tree.nodes[static_cast<std::size_t>(targets[k].ni)].shape_id;
        SlabArena tmp(env.memory, Budget::staging);
        SlideShapeTree ct(env);
        if (auto r = parse_slide_shape_tree(env, tmp, cur.text(), ct, token); !r) return std::unexpected(r.error());
        const int32_t ni = ct.find_by_id(sid);
        if (ni < 0 || !ct.nodes[static_cast<std::size_t>(ni)].has_xfrm_span) continue;
        const auto& node = ct.nodes[static_cast<std::size_t>(ni)];
        ShapeXfrm nx = node.xfrm;
        nx.x = targets[k].nx;
        nx.y = targets[k].ny;
        Writer xw(env);
        write_xfrm_xml(xw, (node.local_tag == "graphicFrame") ? Text{"p:xfrm"} : Text{"a:xfrm"}, nx);
        if (!xw.good()) return std::unexpected(InternalError::BudgetExceeded);
        Blob next;
        if (auto r = splice_xml(env, cur.text(), node.xfrm_start, node.xfrm_end, xw.text(), next, token); !r)
            return std::unexpected(r.error());
        cur = std::move(next);
    }

    auto refreshed = refresh_bound_connectors_xml(env, cur.text(), token);
    if (!refreshed) return std::unexpected(refreshed.error());

    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(*refreshed)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return static_cast<uint32_t>(targets.size());
}

auto Document::set_deck_shape_hyperlink(HybridTxEngine* writer, const DeckSetShapeHyperlinkSpec& spec,
                                        Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (spec.shape_locator.empty() || spec.kind.empty())
        return std::unexpected(InternalError::InvalidArgument);

    const bool is_clear = eq_ascii(spec.kind, "none") || eq_ascii(spec.kind, "clear");
    const bool is_url = eq_ascii(spec.kind, "url") || eq_ascii(spec.kind, "external");
    const bool is_slide = eq_ascii(spec.kind, "slide");
    const bool is_next = eq_ascii(spec.kind, "next");
    const bool is_prev = eq_ascii(spec.kind, "previous") || eq_ascii(spec.kind, "prev");
    const bool is_first = eq_ascii(spec.kind, "first");
    const bool is_last = eq_ascii(spec.kind, "last");
    const bool is_end = eq_ascii(spec.kind, "end_show") || eq_ascii(spec.kind, "endshow");
    if (!is_clear && !is_url && !is_slide && !is_next && !is_prev && !is_first && !is_last && !is_end)
        return std::unexpected(InternalError::InvalidArgument);
    if (is_url && spec.url.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (is_slide && (!spec.has_target_slide_id || spec.target_slide_id == 0))
        return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());

    Text target_slide_uri{};
    if (is_slide) {
        auto idx = info.slide_ids.find(spec.target_slide_id);
        if (!idx) return std::unexpected(InternalError::Stale);
        target_slide_uri = info.resolve_slide_uri(*idx);
    }

    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());
    const auto& n = tree.nodes[static_cast<std::size_t>(node_idx)];
    if (!n.has_cnvpr_span) return std::unexpected(InternalError::InvalidXml);

    Vec<RelEntry> srels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); !r) return std::unexpected(r.error());
    bool rels_dirty = false;

    // Extract any previous hlinkClick r:id inside cNvPr for orphan cleanup.
    Text old_xml = sblob.text();
    Text old_cnvpr = old_xml.substr(n.cnvpr_start, n.cnvpr_end - n.cnvpr_start);
    Text old_hl_rid{};
    auto hpos = old_cnvpr.find("hlinkClick");
    if (hpos != Text::npos) {
        auto rp = old_cnvpr.find("r:id=\"", hpos);
        if (rp != Text::npos) {
            auto re = old_cnvpr.find('"', rp + 6);
            if (re != Text::npos) old_hl_rid = old_cnvpr.substr(rp + 6, re - rp - 6);
        }
    }

    Writer hl_xml(env);
    if (!is_clear) {
        Text rid{};
        if (is_url) {
            if (auto r = ensure_rel(arena, srels, kHyperlinkRelType, spec.url, {}, true, rid, rels_dirty); !r)
                return std::unexpected(r.error());
            hl_xml << "<a:hlinkClick r:id=\"" << rid << "\"";
        } else if (is_slide) {
            auto rel_tgt = make_relative_target(arena, slide_uri, target_slide_uri);
            if (!rel_tgt) return std::unexpected(rel_tgt.error());
            if (auto r = ensure_rel(arena, srels, kSlideRelType, *rel_tgt, target_slide_uri, false, rid, rels_dirty); !r)
                return std::unexpected(r.error());
            hl_xml << "<a:hlinkClick r:id=\"" << rid << "\" action=\"ppaction://hlinksldjump\"";
        } else {
            Text action = is_next ? "ppaction://hlinkshowjump?jump=nextslide"
                        : is_prev ? "ppaction://hlinkshowjump?jump=previousslide"
                        : is_first ? "ppaction://hlinkshowjump?jump=firstslide"
                        : is_last ? "ppaction://hlinkshowjump?jump=lastslide"
                        : "ppaction://hlinkshowjump?jump=endshow";
            hl_xml << "<a:hlinkClick r:id=\"\" action=\"" << action << "\"";
        }
        if (!spec.tooltip.empty()) { hl_xml << " tooltip=\""; hl_xml.escape(spec.tooltip); hl_xml << "\""; }
        hl_xml << "/>";
    }

    // Rewrite cNvPr element keeping start-tag attributes and stripping old hlinkClick.
    std::size_t tag_end = 0;
    bool sc = false;
    if (!find_start_tag_end(old_xml, n.cnvpr_start, tag_end, sc))
        return std::unexpected(InternalError::InvalidXml);
    Writer cw(env);
    if (sc) {
        cw << old_xml.substr(n.cnvpr_start, tag_end - 2 - n.cnvpr_start) << ">";
    } else {
        cw << old_xml.substr(n.cnvpr_start, tag_end - n.cnvpr_start);
        // Preserve any non-hlinkClick children inside cNvPr.
        Text inner = old_xml.substr(tag_end, n.cnvpr_end - tag_end);
        auto close_p = inner.rfind("</");
        if (close_p != Text::npos) inner = inner.substr(0, close_p);
        auto hp = inner.find("<a:hlinkClick");
        if (hp != Text::npos) {
            auto he = inner.find("/>", hp);
            if (he != Text::npos) {
                cw << inner.substr(0, hp) << inner.substr(he + 2);
            } else {
                auto he2 = inner.find("</a:hlinkClick>", hp);
                if (he2 != Text::npos) cw << inner.substr(0, hp) << inner.substr(he2 + 15);
                else cw << inner;
            }
        } else {
            cw << inner;
        }
    }
    cw << hl_xml.text() << "</p:cNvPr>";
    if (!cw.good()) return std::unexpected(InternalError::BudgetExceeded);

    Blob updated;
    if (auto r = splice_xml(env, old_xml, n.cnvpr_start, n.cnvpr_end, cw.text(), updated, token); !r)
        return std::unexpected(r.error());

    // Remove orphaned hyperlink relationship if no longer referenced anywhere on the slide.
    if (!old_hl_rid.empty() && !rid_referenced_in_xml(updated.text(), old_hl_rid)) {
        for (std::size_t i = 0; i < srels.size(); ++i) {
            if (srels[i].id == old_hl_rid && ends_with_ascii(srels[i].type, kHyperlinkRelSuffix)) {
                remove_rel_by_id(srels, old_hl_rid);
                rels_dirty = true;
                break;
            }
        }
    }

    StagedOp staged(env);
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

auto Document::set_deck_shape_zorder(HybridTxEngine* writer, Text shape_locator, Text slide_locator,
                                     uint8_t action, Cancel token) noexcept -> Expected<uint32_t> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);
    if (shape_locator.empty() || action > 3u) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    uint32_t slide_idx = 0;
    Text slide_uri{};
    Blob sblob;
    SlideShapeTree tree(env);
    int32_t node_idx = -1;
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, slide_locator, shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());

    const int32_t parent = tree.nodes[static_cast<std::size_t>(node_idx)].parent_idx;
    Vec<int32_t> orig(env.memory, Budget::staging);
    if (auto r = collect_direct_children(tree, parent, orig); !r) return std::unexpected(r.error());
    Vec<int32_t> ord(env.memory, Budget::staging);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < orig.size(); ++i) {
        if (orig[i] == node_idx) pos = i;
        if (auto r = ord.push(orig[i]); !r) return std::unexpected(r.error());
    }
    if (ord.size() >= 2) {
        if (action == 0u) { // bring_to_front (last in XML)
            const int32_t item = ord[pos];
            for (std::size_t i = pos; i + 1 < ord.size(); ++i) ord[i] = ord[i + 1];
            ord[ord.size() - 1] = item;
        } else if (action == 1u) { // send_to_back (first in XML)
            const int32_t item = ord[pos];
            for (std::size_t i = pos; i > 0; --i) ord[i] = ord[i - 1];
            ord[0] = item;
        } else if (action == 2u && pos + 1 < ord.size()) { // bring_forward
            std::swap(ord[pos], ord[pos + 1]);
        } else if (action == 3u && pos > 0) { // send_backward
            std::swap(ord[pos], ord[pos - 1]);
        }
    }

    Blob updated;
    if (auto r = reorder_siblings_xml(env, tree, ord, orig, updated, token); !r) return std::unexpected(r.error());
    StagedOp staged(env);
    if (auto r = staged.stage_replace_blob(slide_uri, std::move(updated)); !r) return std::unexpected(r.error());
    if (writer) {
        if (auto r = writer->before_structural(*this, token); !r) return std::unexpected(r.error());
    }
    if (auto r = staged.commit(parts_); !r) return std::unexpected(r.error());
    ++revision;
    return 1u;
}

auto Document::set_deck_shape_metadata(HybridTxEngine* writer, const DeckSetShapeMetadataSpec& spec,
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
    if (auto r = resolve_slide_and_shape(env, arena, parts_, info, spec.slide_locator, spec.shape_locator,
                                         slide_idx, slide_uri, sblob, tree, node_idx, token); !r)
        return std::unexpected(r.error());

    Blob updated;
    if (auto r = patch_cnvpr_attrs(env, sblob.text(), tree.nodes[static_cast<std::size_t>(node_idx)],
                                   spec.has_alt_text, spec.alt_text,
                                   spec.has_title, spec.title,
                                   spec.has_hidden, spec.hidden, updated, token); !r)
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

} // namespace ox
#endif // OPENXML_ENABLE_DECK
