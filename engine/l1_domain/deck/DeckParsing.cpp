#include "DeckInternal.hpp"

namespace ox::deck_detail {

auto resolve_rel_target_exact(SlabArena& arena, Text source_uri, Text raw_target) noexcept -> Expected<Text> {
    if (raw_target.empty()) return Text{};
    Text combined{};
    if (raw_target.starts_with('/')) {
        auto r = copy_text(arena, raw_target.substr(1));
        if (!r) return std::unexpected(r.error());
        combined = *r;
    } else {
        auto r = join_text(arena, part_dir(source_uri), raw_target);
        if (!r) return std::unexpected(r.error());
        combined = *r;
    }
    std::array<Text, 64> segs{};
    std::size_t seg_count = 0;
    Text rem = combined;
    while (!rem.empty()) {
        auto sl = rem.find('/');
        Text seg = sl == Text::npos ? rem : rem.substr(0, sl);
        rem = sl == Text::npos ? Text{} : rem.substr(sl + 1);
        if (seg.empty() || seg == ".") continue;
        if (seg == "..") {
            if (seg_count > 0) --seg_count;
            continue;
        }
        if (seg_count >= segs.size()) return std::unexpected(InternalError::InvalidArgument);
        segs[seg_count++] = seg;
    }
    std::size_t total = seg_count > 0 ? seg_count - 1 : 0;
    for (std::size_t i = 0; i < seg_count; ++i) total += segs[i].size();
    auto mem = arena.take(total, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < seg_count; ++i) {
        if (i > 0) p[pos++] = '/';
        std::memcpy(p + pos, segs[i].data(), segs[i].size());
        pos += segs[i].size();
    }
    return Text{p, pos};
}

auto parse_rels(Environment& env, SlabArena& arena, const PackageRoot* parts, Text source_uri,
                       Vec<RelEntry>& out, Cancel cancel) noexcept -> Expected<void> {
    auto ruri = rels_uri_for(arena, source_uri);
    if (!ruri) return std::unexpected(ruri.error());
    auto idx = parts->find(*ruri);
    if (!idx) return {};
    auto blob = parts->items[*idx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    const Text xml = blob->text();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start || ev->local() != "Relationship") continue;
        RelEntry e{};
        auto id_c = copy_text(arena, ev->attr("Id"));
        auto ty_c = copy_text(arena, ev->attr("Type"));
        auto tg_c = copy_text(arena, ev->attr("Target"));
        if (!id_c || !ty_c || !tg_c) return std::unexpected(InternalError::BudgetExceeded);
        e.id = *id_c;
        e.type = *ty_c;
        e.target = *tg_c;
        e.external = eq_ascii(ev->attr("TargetMode"), "External");
        if (!e.external) {
            auto res = resolve_rel_target_exact(arena, source_uri, e.target);
            if (!res) return std::unexpected(res.error());
            e.resolved = *res;
        }
        if (auto p = out.push(e); !p) return std::unexpected(p.error());
    }
    return {};
}

auto parse_content_types(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                ContentTypes& out, Cancel cancel) noexcept -> Expected<void> {
    auto idx = parts->find("[Content_Types].xml");
    if (!idx) return {};
    auto blob = parts->items[*idx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start) continue;
        if (ev->local() == "Default") {
            auto ex = copy_text(arena, ev->attr("Extension"));
            auto ct = copy_text(arena, ev->attr("ContentType"));
            if (!ex || !ct) return std::unexpected(InternalError::BudgetExceeded);
            if (auto r = out.defaults.push({*ex, *ct}); !r) return std::unexpected(r.error());
        } else if (ev->local() == "Override") {
            auto pn = copy_text(arena, ev->attr("PartName"));
            auto ct = copy_text(arena, ev->attr("ContentType"));
            if (!pn || !ct) return std::unexpected(InternalError::BudgetExceeded);
            if (auto r = out.overrides.push({*pn, *ct}); !r) return std::unexpected(r.error());
        }
    }
    return {};
}

auto parse_presentation(Environment& env, SlabArena& arena, const PackageRoot* parts,
                               PresentationInfo& info, Blob& xml_holder, Cancel cancel) noexcept -> Expected<void> {
    if (!parts) return std::unexpected(InternalError::InvalidArgument);
    auto puri = find_presentation_uri(env, arena, parts, cancel);
    if (!puri) return std::unexpected(puri.error());
    auto pidx = parts->find(*puri);
    if (!pidx) return std::unexpected(InternalError::Stale);
    auto blob = parts->items[*pidx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    xml_holder = std::move(*blob);
    info.uri = *puri;
    info.xml = xml_holder.text();
    if (auto r = parse_rels(env, arena, parts, info.uri, info.rels, cancel); !r) return std::unexpected(r.error());
    info.build_rel_index();

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, info.xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool in_pres = false;
    bool in_sld_id_lst = false;
    unsigned sld_id_lst_depth = 0;
    bool in_sld_id = false;
    std::size_t cur_sld_id_start = 0;
    uint32_t cur_sld_id = 0;
    Text cur_sld_rid{};
    std::size_t cur_sld_sz_start = 0;
    bool in_sld_sz = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - info.xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1) {
                if (!is_pres_ns(ev->ns()) || ev->local() != "presentation")
                    return std::unexpected(InternalError::InvalidArgument);
                info.strict = (ev->ns() == kPresStrictNs);
                auto pfx = copy_text(arena, raw_tag_prefix(ev->bytes));
                if (!pfx) return std::unexpected(pfx.error());
                info.pres_prefix = *pfx;
                in_pres = true;
            } else if (in_pres && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "sldIdLst") {
                info.has_sld_id_lst = true;
                info.sld_id_lst_start = off;
                std::size_t after_gt = 0;
                bool sc = false;
                if (!find_start_tag_end(info.xml, off, after_gt, sc))
                    return std::unexpected(InternalError::InvalidXml);
                info.sld_id_lst_self_closing = sc;
                info.sld_id_lst_inner_start = after_gt;
                info.sld_id_lst_inner_end = after_gt;
                info.sld_id_lst_end = after_gt;
                in_sld_id_lst = true;
                sld_id_lst_depth = ev->depth;
            } else if (in_sld_id_lst && ev->depth == sld_id_lst_depth + 1 && is_pres_ns(ev->ns()) &&
                       ev->local() == "sldId") {
                uint32_t id = 0;
                parse_u32(ev->attr("id"), id);
                Text rid{};
                for (auto [k, v] : ev->attributes) {
                    auto sep = k.rfind('\x1f');
                    if (sep != Text::npos && is_rel_ns(k.substr(0, sep)) && k.substr(sep + 1) == "id") {
                        rid = v;
                        break;
                    }
                }
                auto rc = copy_text(arena, rid);
                if (!rc) return std::unexpected(rc.error());
                cur_sld_id_start = off;
                cur_sld_id = id;
                cur_sld_rid = *rc;
                in_sld_id = true;
            } else if (in_pres && ev->depth == 2 && is_pres_ns(ev->ns()) && ev->local() == "sldSz") {
                info.has_sld_sz = true;
                cur_sld_sz_start = off;
                int64_t cx = 0, cy = 0;
                if (parse_i64(ev->attr("cx"), cx) && cx > 0) info.width_emu = cx;
                if (parse_i64(ev->attr("cy"), cy) && cy > 0) info.height_emu = cy;
                in_sld_sz = true;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (in_sld_id && is_pres_ns(ev->ns()) && ev->local() == "sldId") {
                const std::size_t end_off = off + ev->bytes.size();
                SlideIdEntry entry{};
                entry.id = cur_sld_id;
                entry.rid = cur_sld_rid;
                entry.start_off = cur_sld_id_start;
                entry.end_off = end_off;
                entry.raw = info.xml.substr(cur_sld_id_start, end_off - cur_sld_id_start);
                if (auto r = info.slide_ids.insert(entry.id, static_cast<uint32_t>(info.slides.size())); !r)
                    return std::unexpected(r.error());
                if (auto r = info.slides.push(entry); !r) return std::unexpected(r.error());
                in_sld_id = false;
            } else if (in_sld_id_lst && ev->depth == sld_id_lst_depth && is_pres_ns(ev->ns()) &&
                       ev->local() == "sldIdLst") {
                if (!info.sld_id_lst_self_closing) info.sld_id_lst_inner_end = off;
                info.sld_id_lst_end = off + ev->bytes.size();
                in_sld_id_lst = false;
            } else if (in_sld_sz && is_pres_ns(ev->ns()) && ev->local() == "sldSz") {
                info.sld_sz_end = off + ev->bytes.size();
                info.sld_sz_start = cur_sld_sz_start;
                in_sld_sz = false;
            } else if (in_pres && ev->depth == 1 && is_pres_ns(ev->ns()) && ev->local() == "presentation") {
                info.pres_close_start = off;
                in_pres = false;
            }
        }
    }
    if (info.uri.empty() || info.pres_close_start == 0)
        return std::unexpected(InternalError::InvalidArgument);
    return {};
}

auto resolve_slide_locator(const PresentationInfo& info, Text loc, uint32_t& out_idx) noexcept -> Expected<void> {
    if (loc.empty()) return std::unexpected(InternalError::InvalidArgument);
    auto by_id = [&](uint32_t target_id) -> Expected<void> {
        auto idx = info.slide_ids.find(target_id);
        if (!idx) return std::unexpected(InternalError::Stale);
        out_idx = *idx;
        return {};
    };
    auto by_idx = [&](uint32_t idx) -> Expected<void> {
        if (idx >= info.slides.size()) return std::unexpected(InternalError::Stale);
        out_idx = idx;
        return {};
    };
    if (starts_with_ascii(loc, "slide:")) {
        uint32_t idx = 0;
        if (!parse_u32(loc.substr(6), idx)) return std::unexpected(InternalError::InvalidArgument);
        return by_idx(idx);
    }
    if (starts_with_ascii(loc, "slide_id:")) {
        uint32_t id = 0;
        if (!parse_u32(loc.substr(9), id)) return std::unexpected(InternalError::InvalidArgument);
        return by_id(id);
    }
    if (starts_with_ascii(loc, "id:")) {
        uint32_t id = 0;
        if (!parse_u32(loc.substr(3), id)) return std::unexpected(InternalError::InvalidArgument);
        return by_id(id);
    }
    if ((loc[0] == 'S' || loc[0] == 's') && loc.size() >= 2 && loc[1] >= '0' && loc[1] <= '9') {
        uint32_t ord = 0;
        if (!parse_u32(loc.substr(1), ord) || ord == 0) return std::unexpected(InternalError::InvalidArgument);
        return by_idx(ord - 1);
    }
    uint32_t idx = 0;
    if (!parse_u32(loc, idx)) return std::unexpected(InternalError::InvalidArgument);
    return by_idx(idx);
}

auto collect_references(Environment& env, const PackageRoot* parts, const UriSet& excluded,
                               const Vec<RelEntry>& staged, UriSet& targets, SlabArena& arena,
                               Cancel cancel) noexcept -> Expected<void> {
    for (std::size_t i = 0; i < staged.size(); ++i)
        if (!staged[i].external)
            if (auto r = targets.push(staged[i].resolved); !r) return r;
    SlabArena tmp(env.memory, Budget::staging);
    for (std::size_t i = 0; i < parts->items.size(); ++i) {
        Text uri = parts->items[i].name.text();
        if (!ends_with_ascii(uri, ".rels") || excluded.contains(uri)) continue;
        tmp.reset();
        Text owner_uri{};
        if (!eq_ascii(uri, "_rels/.rels")) {
            auto marker = uri.find("_rels/");
            if (marker == Text::npos) continue;
            Text base = uri.substr(marker + 6);
            if (!ends_with_ascii(base, ".rels")) continue;
            base.remove_suffix(5);
            auto oc = join_text(tmp, uri.substr(0, marker), base);
            if (!oc) return std::unexpected(oc.error());
            owner_uri = *oc;
        }
        auto blob = parts->items[i].materialize(parts->store, cancel);
        if (!blob) return std::unexpected(blob.error());
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, blob->text(), {.cancel = cancel}); !r) return r;
        for (;;) {
            auto ev = pull.next();
            if (!ev) return std::unexpected(ev.error());
            if (ev->kind == opc::Event::Kind::Finished) break;
            if (ev->kind != opc::Event::Kind::Start || ev->local() != "Relationship" ||
                ev->ns() != kPkgRelNs || eq_ascii(ev->attr("TargetMode"), "External")) continue;
            auto res = resolve_rel_target_exact(tmp, owner_uri, ev->attr("Target"));
            if (!res) {
                if (res.error() == InternalError::BudgetExceeded) return std::unexpected(res.error());
                continue;
            }
            if (targets.contains(*res)) continue;
            auto saved = copy_text(arena, *res);
            if (!saved) return std::unexpected(saved.error());
            if (auto r = targets.push(*saved); !r) return r;
        }
    }
    return {};
}

bool parse_shape_locator(Text raw, ShapeLocatorSpec& out) noexcept {
    out = ShapeLocatorSpec{};
    Text s = trim_ws(raw);
    if (s.empty()) return false;
    uint32_t direct_id = 0;
    if (parse_u32(s, direct_id) && direct_id > 0) {
        out.has_shape_id = true;
        out.shape_id = direct_id;
        return true;
    }
    if (s.front() == '{' && s.back() == '}') {
        s = s.substr(1, s.size() - 2);
        return parse_kv_pairs(s, [&](Text k, Text v) -> bool {
            if (eq_ascii(k, "shape_id") || eq_ascii(k, "id") || eq_ascii(k, "shape")) {
                uint32_t id = 0;
                if (!parse_u32(v, id) || id == 0) return false;
                out.has_shape_id = true;
                out.shape_id = id;
                return true;
            }
            if (eq_ascii(k, "slide_index") || eq_ascii(k, "slide")) {
                uint32_t idx = 0;
                if (!parse_u32(v, idx)) return false;
                out.has_slide_index = true;
                out.slide_index = idx;
                return true;
            }
            if (eq_ascii(k, "slide_id")) {
                uint32_t sid = 0;
                if (!parse_u32(v, sid) || sid == 0) return false;
                out.has_slide_id = true;
                out.slide_id = sid;
                return true;
            }
            if (eq_ascii(k, "name") || eq_ascii(k, "shape_name")) {
                out.has_name = true;
                out.name = v;
                return true;
            }
            return false;
        }) && (out.has_shape_id || out.has_name);
    }
    if (starts_with_ascii(s, "name:")) {
        Text nm = s.substr(5);
        if (nm.empty()) return false;
        out.has_name = true;
        out.name = nm;
        return true;
    }
    if (starts_with_ascii(s, "shape:") || starts_with_ascii(s, "shape_id:") ||
        starts_with_ascii(s, "slide:") || starts_with_ascii(s, "slide_index:") ||
        starts_with_ascii(s, "slide_id:")) {
        return parse_kv_pairs(s, [&](Text k, Text v) -> bool {
            if (eq_ascii(k, "shape_id") || eq_ascii(k, "shape") || eq_ascii(k, "id")) {
                uint32_t id = 0;
                if (!parse_u32(v, id) || id == 0) return false;
                out.has_shape_id = true;
                out.shape_id = id;
                return true;
            }
            if (eq_ascii(k, "slide_index") || eq_ascii(k, "slide")) {
                uint32_t idx = 0;
                if (!parse_u32(v, idx)) return false;
                out.has_slide_index = true;
                out.slide_index = idx;
                return true;
            }
            if (eq_ascii(k, "slide_id")) {
                uint32_t sid = 0;
                if (!parse_u32(v, sid) || sid == 0) return false;
                out.has_slide_id = true;
                out.slide_id = sid;
                return true;
            }
            if (eq_ascii(k, "name") || eq_ascii(k, "shape_name")) {
                out.has_name = true;
                out.name = v;
                return true;
            }
            return false;
        }) && (out.has_shape_id || out.has_name);
    }
    return false;
}

bool parse_placeholder_locator(Text raw, PlaceholderLocatorSpec& out) noexcept {
    out = PlaceholderLocatorSpec{};
    Text s = trim_ws(raw);
    if (s.empty()) return false;
    if (s.front() == '{' && s.back() == '}') {
        s = s.substr(1, s.size() - 2);
        return parse_kv_pairs(s, [&](Text k, Text v) -> bool {
            if (eq_ascii(k, "type") || eq_ascii(k, "role")) {
                if (v.empty()) return false;
                out.has_type = true;
                out.type = v;
                return true;
            }
            if (eq_ascii(k, "idx") || eq_ascii(k, "index")) {
                uint32_t idx = 0;
                if (!parse_u32(v, idx)) return false;
                out.has_idx = true;
                out.idx = idx;
                return true;
            }
            return false;
        }) && (out.has_type || out.has_idx);
    }
    if (starts_with_ascii(s, "type:") || starts_with_ascii(s, "role:") || starts_with_ascii(s, "idx:")) {
        return parse_kv_pairs(s, [&](Text k, Text v) -> bool {
            if (eq_ascii(k, "type") || eq_ascii(k, "role")) {
                if (v.empty()) return false;
                out.has_type = true;
                out.type = v;
                return true;
            }
            if (eq_ascii(k, "idx") || eq_ascii(k, "index")) {
                uint32_t idx = 0;
                if (!parse_u32(v, idx)) return false;
                out.has_idx = true;
                out.idx = idx;
                return true;
            }
            return false;
        }) && (out.has_type || out.has_idx);
    }
    auto colon = s.find(':');
    if (colon != Text::npos) {
        Text t = trim_ws(s.substr(0, colon));
        Text idxs = trim_ws(s.substr(colon + 1));
        uint32_t idx = 0;
        if (t.empty() || !parse_u32(idxs, idx)) return false;
        out.has_type = true;
        out.type = t;
        out.has_idx = true;
        out.idx = idx;
        return true;
    }
    out.has_type = true;
    out.type = s;
    return true;
}

void compute_world_transforms(SlideShapeTree& tree) noexcept {
    for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
        auto& n = tree.nodes[i];
        if (n.parent_idx < 0) {
            n.world_x = n.xfrm.x;
            n.world_y = n.xfrm.y;
            n.world_cx = n.xfrm.cx;
            n.world_cy = n.xfrm.cy;
        } else {
            const auto& p = tree.nodes[static_cast<std::size_t>(n.parent_idx)];
            const int64_t ch_x = p.xfrm.has_ch_off ? p.xfrm.ch_x : p.xfrm.x;
            const int64_t ch_y = p.xfrm.has_ch_off ? p.xfrm.ch_y : p.xfrm.y;
            const int64_t ch_cx = (p.xfrm.has_ch_ext && p.xfrm.ch_cx > 0) ? p.xfrm.ch_cx : (p.xfrm.cx > 0 ? p.xfrm.cx : 1);
            const int64_t ch_cy = (p.xfrm.has_ch_ext && p.xfrm.ch_cy > 0) ? p.xfrm.ch_cy : (p.xfrm.cy > 0 ? p.xfrm.cy : 1);
            const double sx = static_cast<double>(p.world_cx) / static_cast<double>(ch_cx);
            const double sy = static_cast<double>(p.world_cy) / static_cast<double>(ch_cy);
            n.world_x = p.world_x + static_cast<int64_t>(std::llround(static_cast<double>(n.xfrm.x - ch_x) * sx));
            n.world_y = p.world_y + static_cast<int64_t>(std::llround(static_cast<double>(n.xfrm.y - ch_y) * sy));
            n.world_cx = static_cast<int64_t>(std::llround(static_cast<double>(n.xfrm.cx) * sx));
            n.world_cy = static_cast<int64_t>(std::llround(static_cast<double>(n.xfrm.cy) * sy));
        }
    }
}

auto parse_slide_shape_tree(Environment& env, SlabArena& arena, Text xml,
                                   SlideShapeTree& tree, Cancel cancel) noexcept -> Expected<void> {
    tree.xml = xml;
    tree.nodes.truncate(0);
    tree.ids.clear();
    tree.names.clear();
    tree.pres_prefix = {};
    tree.draw_prefix = "a";
    tree.sp_tree_self_closing = false;
    tree.has_sp_tree = false;
    tree.sp_tree_id = 0;
    tree.has_sp_tree_id = false;
    tree.sp_tree_id_invalid = false;
    tree.has_corrupt_shape_id = false;
    tree.has_duplicate_shape_id = false;
    tree.max_shape_id = 0;

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    Vec<int32_t> stack(env.memory, Budget::staging);
    Vec<unsigned> depth_stack(env.memory, Budget::staging);
    bool in_sp_tree = false;
    unsigned sp_tree_depth = 0;
    bool in_sp_tree_nv = false;
    unsigned sp_tree_nv_depth = 0;
    bool in_nv = false;
    unsigned nv_depth = 0;
    bool in_sppr = false;
    unsigned sppr_depth = 0;
    bool in_xfrm = false;
    unsigned xfrm_depth = 0;
    bool in_txbody = false;
    unsigned txbody_depth = 0;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        const std::size_t off = static_cast<std::size_t>(ev->bytes.data() - xml.data());
        if (ev->kind == opc::Event::Kind::Start) {
            if (ev->depth == 1 && is_pres_ns(ev->ns())) {
                tree.strict = (ev->ns() == kPresStrictNs);
                auto pfx = copy_text(arena, raw_tag_prefix(ev->bytes));
                if (!pfx) return std::unexpected(pfx.error());
                tree.pres_prefix = *pfx;
            }
            if (!in_sp_tree && is_pres_ns(ev->ns()) && ev->local() == "spTree") {
                tree.has_sp_tree = true;
                tree.sp_tree_start = off;
                std::size_t after_gt = 0;
                bool sc = false;
                if (!find_start_tag_end(xml, off, after_gt, sc))
                    return std::unexpected(InternalError::InvalidXml);
                tree.sp_tree_self_closing = sc;
                tree.sp_tree_inner_start = after_gt;
                tree.sp_tree_inner_end = after_gt;
                tree.sp_tree_end = after_gt;
                in_sp_tree = true;
                sp_tree_depth = ev->depth;
                continue;
            }
            if (!in_sp_tree) continue;

            if (stack.size() == 0 && !in_sp_tree_nv && ev->depth == sp_tree_depth + 1 &&
                is_pres_ns(ev->ns()) && ev->local() == "nvGrpSpPr") {
                in_sp_tree_nv = true;
                sp_tree_nv_depth = ev->depth;
                continue;
            }
            if (in_sp_tree_nv && ev->depth == sp_tree_nv_depth + 1 &&
                is_pres_ns(ev->ns()) && ev->local() == "cNvPr") {
                uint32_t root_id = 0;
                if (!parse_u32(ev->attr("id"), root_id) || root_id == 0) {
                    tree.sp_tree_id_invalid = true;
                } else {
                    tree.has_sp_tree_id = true;
                    tree.sp_tree_id = root_id;
                    if (root_id > tree.max_shape_id) tree.max_shape_id = root_id;
                }
                continue;
            }

            const bool is_direct_child_of_container =
                (stack.size() == 0 && ev->depth == sp_tree_depth + 1) ||
                (stack.size() > 0 && tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])].local_tag == "grpSp" &&
                 ev->depth == depth_stack[depth_stack.size() - 1] + 1);

            if (is_direct_child_of_container && is_pres_ns(ev->ns()) && is_shape_element_tag(ev->local())) {
                DeckShapeNode node{};
                node.parent_idx = stack.size() > 0 ? stack[stack.size() - 1] : -1;
                node.depth = ev->depth;
                auto tc = copy_text(arena, ev->local());
                if (!tc) return std::unexpected(tc.error());
                node.local_tag = *tc;
                node.start_off = off;
                std::size_t after_gt = 0;
                bool sc = false;
                if (!find_start_tag_end(xml, off, after_gt, sc))
                    return std::unexpected(InternalError::InvalidXml);
                node.inner_start = after_gt;
                node.inner_end = after_gt;
                const int32_t idx = static_cast<int32_t>(tree.nodes.size());
                if (auto p = tree.nodes.push(node); !p) return std::unexpected(p.error());
                if (auto p = stack.push(idx); !p) return std::unexpected(p.error());
                if (auto p = depth_stack.push(ev->depth); !p) return std::unexpected(p.error());
                continue;
            }

            if (stack.size() == 0) continue;
            auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
            const unsigned cur_depth = depth_stack[depth_stack.size() - 1];

            if (!in_nv && ev->depth == cur_depth + 1 && is_pres_ns(ev->ns()) &&
                (ev->local() == "nvSpPr" || ev->local() == "nvPicPr" ||
                 ev->local() == "nvGraphicFramePr" || ev->local() == "nvCxnSpPr" || ev->local() == "nvGrpSpPr")) {
                in_nv = true;
                nv_depth = ev->depth;
            } else if (in_nv && ev->depth == nv_depth + 1 && is_pres_ns(ev->ns()) && ev->local() == "cNvPr") {
                uint32_t sid = 0;
                if (!parse_u32(ev->attr("id"), sid) || sid == 0) {
                    tree.has_corrupt_shape_id = true;
                } else {
                    cur.shape_id = sid;
                    if (sid > tree.max_shape_id) tree.max_shape_id = sid;
                }
                auto nc = copy_text(arena, ev->attr("name"));
                auto dc = copy_text(arena, ev->attr("descr"));
                auto ttc = copy_text(arena, ev->attr("title"));
                if (!nc || !dc || !ttc) return std::unexpected(InternalError::BudgetExceeded);
                cur.name = *nc;
                cur.descr = *dc;
                cur.title = *ttc;
                Text hd = ev->attr("hidden");
                cur.hidden = (hd == "1" || eq_ascii(hd, "true"));
                cur.has_cnvpr_span = true;
                cur.cnvpr_start = off;
            } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "cNvSpPr") {
                Text tb = ev->attr("txBox");
                if (tb == "1" || eq_ascii(tb, "true")) cur.is_tx_box = true;
            } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "ph") {
                cur.has_ph = true;
                Text pt = ev->attr("type");
                auto rc = copy_text(arena, pt.empty() ? Text{"body"} : pt);
                if (!rc) return std::unexpected(rc.error());
                cur.ph_type = *rc;
                uint32_t pi = 0;
                if (parse_u32(ev->attr("idx"), pi)) {
                    cur.has_ph_idx = true;
                    cur.ph_idx = pi;
                }
            } else if (in_nv && is_draw_ns(ev->ns()) && ev->local() == "stCxn") {
                cur.has_st_cxn = parse_u32(ev->attr("id"), cur.st_cxn_id);
                parse_u32(ev->attr("idx"), cur.st_cxn_idx);
            } else if (in_nv && is_draw_ns(ev->ns()) && ev->local() == "endCxn") {
                cur.has_end_cxn = parse_u32(ev->attr("id"), cur.end_cxn_id);
                parse_u32(ev->attr("idx"), cur.end_cxn_idx);
            } else if (!in_sppr && ev->depth == cur_depth + 1 && is_pres_ns(ev->ns()) &&
                       (ev->local() == "spPr" || ev->local() == "grpSpPr")) {
                in_sppr = true;
                sppr_depth = ev->depth;
                cur.has_sppr_span = true;
                cur.sppr_start = off;
            } else if (!in_xfrm && ev->depth == cur_depth + 1 && is_pres_ns(ev->ns()) && ev->local() == "xfrm" &&
                       cur.local_tag == "graphicFrame") {
                in_xfrm = true;
                xfrm_depth = ev->depth;
                cur.has_xfrm_span = true;
                cur.xfrm_start = off;
                cur.xfrm.present = true;
                int64_t rot = 0;
                if (parse_i64(ev->attr("rot"), rot)) { cur.xfrm.has_rot = true; cur.xfrm.rot = rot; }
                Text fh = ev->attr("flipH");
                if (!fh.empty()) { cur.xfrm.has_flip_h = true; cur.xfrm.flip_h = (fh == "1" || eq_ascii(fh, "true")); }
                Text fv = ev->attr("flipV");
                if (!fv.empty()) { cur.xfrm.has_flip_v = true; cur.xfrm.flip_v = (fv == "1" || eq_ascii(fv, "true")); }
            } else if (in_sppr && !in_xfrm && ev->depth == sppr_depth + 1 && is_draw_ns(ev->ns()) && ev->local() == "xfrm") {
                in_xfrm = true;
                xfrm_depth = ev->depth;
                cur.has_xfrm_span = true;
                cur.xfrm_start = off;
                cur.xfrm.present = true;
                int64_t rot = 0;
                if (parse_i64(ev->attr("rot"), rot)) { cur.xfrm.has_rot = true; cur.xfrm.rot = rot; }
                Text fh = ev->attr("flipH");
                if (!fh.empty()) { cur.xfrm.has_flip_h = true; cur.xfrm.flip_h = (fh == "1" || eq_ascii(fh, "true")); }
                Text fv = ev->attr("flipV");
                if (!fv.empty()) { cur.xfrm.has_flip_v = true; cur.xfrm.flip_v = (fv == "1" || eq_ascii(fv, "true")); }
            } else if (in_xfrm && ev->depth == xfrm_depth + 1 && is_draw_ns(ev->ns())) {
                if (ev->local() == "off") {
                    cur.xfrm.has_off = true;
                    parse_i64(ev->attr("x"), cur.xfrm.x);
                    parse_i64(ev->attr("y"), cur.xfrm.y);
                } else if (ev->local() == "ext") {
                    cur.xfrm.has_ext = true;
                    parse_i64(ev->attr("cx"), cur.xfrm.cx);
                    parse_i64(ev->attr("cy"), cur.xfrm.cy);
                } else if (ev->local() == "chOff") {
                    cur.xfrm.has_ch_off = true;
                    parse_i64(ev->attr("x"), cur.xfrm.ch_x);
                    parse_i64(ev->attr("y"), cur.xfrm.ch_y);
                } else if (ev->local() == "chExt") {
                    cur.xfrm.has_ch_ext = true;
                    parse_i64(ev->attr("cx"), cur.xfrm.ch_cx);
                    parse_i64(ev->attr("cy"), cur.xfrm.ch_cy);
                }
            } else if (!in_txbody && ev->depth == cur_depth + 1 && is_pres_ns(ev->ns()) && ev->local() == "txBody") {
                in_txbody = true;
                txbody_depth = ev->depth;
                cur.has_txbody_span = true;
                cur.txbody_start = off;
            } else if (cur.local_tag == "graphicFrame" && is_draw_ns(ev->ns()) && ev->local() == "tbl") {
                cur.is_table = true;
            } else if (cur.local_tag == "graphicFrame" && is_chart_ns(ev->ns()) && ev->local() == "chart") {
                cur.is_chart = true;
            } else if (cur.local_tag == "graphicFrame" && is_dgm_ns(ev->ns()) && ev->local() == "relIds") {
                cur.is_smartart = true;
            } else if (cur.local_tag == "graphicFrame" && is_pres_ns(ev->ns()) && ev->local() == "oleObj") {
                cur.is_ole = true;
            }
        } else if (ev->kind == opc::Event::Kind::End) {
            if (!in_sp_tree) continue;
            if (in_sp_tree_nv && ev->depth == sp_tree_nv_depth && is_pres_ns(ev->ns()) && ev->local() == "nvGrpSpPr") {
                in_sp_tree_nv = false;
            } else if (in_nv && is_pres_ns(ev->ns()) && ev->local() == "cNvPr" && stack.size() > 0) {
                auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
                if (cur.has_cnvpr_span && cur.cnvpr_end == 0) cur.cnvpr_end = off + ev->bytes.size();
            } else if (in_nv && ev->depth == nv_depth) {
                in_nv = false;
            } else if (in_xfrm && ev->depth == xfrm_depth) {
                if (stack.size() > 0) {
                    auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
                    cur.xfrm_end = off + ev->bytes.size();
                }
                in_xfrm = false;
            } else if (in_sppr && ev->depth == sppr_depth) {
                if (stack.size() > 0) {
                    auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
                    cur.sppr_end = off + ev->bytes.size();
                }
                in_sppr = false;
            } else if (in_txbody && ev->depth == txbody_depth) {
                if (stack.size() > 0) {
                    auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
                    cur.txbody_end = off + ev->bytes.size();
                }
                in_txbody = false;
            } else if (stack.size() > 0 && ev->depth == depth_stack[depth_stack.size() - 1]) {
                auto& cur = tree.nodes[static_cast<std::size_t>(stack[stack.size() - 1])];
                cur.inner_end = off;
                cur.end_off = off + ev->bytes.size();
                stack.truncate(stack.size() - 1);
                depth_stack.truncate(depth_stack.size() - 1);
            } else if (ev->depth == sp_tree_depth && is_pres_ns(ev->ns()) && ev->local() == "spTree") {
                if (!tree.sp_tree_self_closing) tree.sp_tree_inner_end = off;
                tree.sp_tree_end = off + ev->bytes.size();
                break;
            }
        }
    }
    if (auto r = tree.ids.sync(tree.nodes.size(), [&](auto i) { return tree.nodes[i].shape_id; },
            [&](auto a, auto b) {
                if (tree.nodes[a].shape_id != tree.nodes[b].shape_id) return false;
                if (tree.nodes[a].shape_id) tree.has_duplicate_shape_id = true;
                return true;
            }); !r) return r;
    if (tree.has_sp_tree_id && tree.find_by_id(tree.sp_tree_id) >= 0) tree.has_duplicate_shape_id = true;
    if (auto r = tree.names.index_text(tree.nodes.size(), [&](auto i) { return tree.nodes[i].name; }); !r) return r;
    compute_world_transforms(tree);
    return {};
}

auto resolve_slide_and_shape(Environment& env, SlabArena& arena, const PackageRoot* parts,
                                    const PresentationInfo& info, Text opt_slide_loc, Text shape_loc,
                                    uint32_t& out_slide_idx, Text& out_slide_uri, Blob& out_slide_blob,
                                    SlideShapeTree& out_tree, int32_t& out_node_idx,
                                    Cancel cancel) noexcept -> Expected<void> {
    ShapeLocatorSpec spec{};
    if (!parse_shape_locator(shape_loc, spec)) return std::unexpected(InternalError::InvalidArgument);
    if (spec.has_slide_index && spec.has_slide_id) {
        if (spec.slide_index >= info.slides.size()) return std::unexpected(InternalError::Stale);
        if (info.slides[spec.slide_index].id != spec.slide_id) return std::unexpected(InternalError::Conflict);
    }
    bool has_explicit_slide = false;
    uint32_t explicit_slide_idx = 0;
    if (!opt_slide_loc.empty()) {
        if (auto r = resolve_slide_locator(info, opt_slide_loc, explicit_slide_idx); !r) return r;
        has_explicit_slide = true;
    }
    if (spec.has_slide_index) {
        if (spec.slide_index >= info.slides.size()) return std::unexpected(InternalError::Stale);
        if (has_explicit_slide && explicit_slide_idx != spec.slide_index)
            return std::unexpected(InternalError::Conflict);
        out_slide_idx = spec.slide_index;
    } else if (spec.has_slide_id) {
        const auto* idx = info.slide_ids.find(spec.slide_id);
        if (!idx) return std::unexpected(InternalError::Stale);
        if (has_explicit_slide && explicit_slide_idx != *idx) return std::unexpected(InternalError::Conflict);
        out_slide_idx = *idx;
    } else if (has_explicit_slide) {
        out_slide_idx = explicit_slide_idx;
    } else {
        // A decimal ID must appear verbatim unless a digit is encoded
        // as a character reference. This only rules out misses. Matching
        // and integrity checks still use the namespace-aware shape tree.
        char digits[16];
        Text needle;
        if (spec.has_shape_id) {
            const auto end = std::to_chars(digits, digits + sizeof(digits), spec.shape_id).ptr;
            needle = Text(digits, static_cast<std::size_t>(end - digits));
        }
        for (uint32_t si = 0; si < info.slides.size(); ++si) {
            Text suri = info.resolve_slide_uri(si);
            auto sidx = parts->find(suri);
            if (!sidx) continue;
            auto blob = parts->items[*sidx].materialize(parts->store, cancel);
            if (!blob) return std::unexpected(blob.error());
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            if (!needle.empty() && !blob->text().contains(needle) && !blob->text().contains("&#")) continue;
            // Reuse scratch for rejected slides and retain it with the
            // winning tree so all decoded names outlive this search.
            out_tree.search_arena.reset();
            if (auto r = parse_slide_shape_tree(env, out_tree.search_arena, blob->text(), out_tree, cancel); !r)
                return std::unexpected(r.error());
            if (auto ok = out_tree.check_integrity(); !ok) continue;
            const int32_t ni = spec.has_shape_id ? out_tree.find_by_id(spec.shape_id) : out_tree.find_by_name(spec.name);
            if (ni >= 0) {
                out_slide_idx = si;
                out_slide_uri = suri;
                out_slide_blob = std::move(*blob);
                out_node_idx = ni;
                if (spec.has_shape_id && spec.has_name && out_tree.nodes[static_cast<std::size_t>(out_node_idx)].name != spec.name)
                    return std::unexpected(InternalError::Conflict);
                return {};
            }
        }
        return std::unexpected(InternalError::Stale);
    }
    out_slide_uri = info.resolve_slide_uri(out_slide_idx);
    auto sidx = parts->find(out_slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto blob = parts->items[*sidx].materialize(parts->store, cancel);
    if (!blob) return std::unexpected(blob.error());
    out_slide_blob = std::move(*blob);
    if (auto r = parse_slide_shape_tree(env, arena, out_slide_blob.text(), out_tree, cancel); !r)
        return std::unexpected(r.error());
    if (auto ok = out_tree.check_integrity(); !ok) return ok;
    if (spec.has_shape_id) {
        if (auto ok = out_tree.reject_if_sp_tree_id(spec.shape_id); !ok) return ok;
    }
    out_node_idx = spec.has_shape_id ? out_tree.find_by_id(spec.shape_id) : out_tree.find_by_name(spec.name);
    if (out_node_idx < 0) return std::unexpected(InternalError::Stale);
    if (spec.has_shape_id && spec.has_name && out_tree.nodes[static_cast<std::size_t>(out_node_idx)].name != spec.name)
        return std::unexpected(InternalError::Conflict);
    return {};
}

} // namespace ox::deck_detail
