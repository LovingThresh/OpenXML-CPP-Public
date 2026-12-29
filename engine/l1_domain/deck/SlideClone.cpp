/**
 * @file SlideClone.cpp
 * @brief Clone slide-owned parts and remap their relationship identifiers.
 */

#include "SlideClone.hpp"

#if OPENXML_ENABLE_DECK

namespace ox::deck_detail::slides {

// Rewrite r:id / r:embed / r:link attribute values using a mapping table.
struct RidMap {
    Text old_id;
    Text new_id;
};

auto rewrite_rids_in_xml(Environment& env, Text xml, const Vec<RidMap>& map, Blob& out_blob,
                         Cancel cancel) noexcept -> Expected<void> {
    if (map.size() == 0) {
        auto b = env.blobs.copy(xml, Budget::private_chunks);
        if (!b) return std::unexpected(InternalError::BudgetExceeded);
        out_blob = std::move(*b);
        return {};
    }
    Writer w(env);
    std::size_t pos = 0;
    while (pos < xml.size()) {
        auto lt = xml.find('<', pos);
        if (lt == Text::npos) {
            w << xml.substr(pos);
            break;
        }
        w << xml.substr(pos, lt - pos);
        if (xml.substr(lt).starts_with("<!--")) {
            auto ce = xml.find("-->", lt + 4);
            if (ce == Text::npos) return std::unexpected(InternalError::InvalidXml);
            w << xml.substr(lt, ce + 3 - lt);
            pos = ce + 3;
            continue;
        }
        if (xml.substr(lt).starts_with("<?")) {
            auto pe = xml.find("?>", lt + 2);
            if (pe == Text::npos) return std::unexpected(InternalError::InvalidXml);
            w << xml.substr(lt, pe + 2 - lt);
            pos = pe + 2;
            continue;
        }
        if (xml.substr(lt).starts_with("<![CDATA[")) {
            auto ce = xml.find("]]>", lt + 9);
            if (ce == Text::npos) return std::unexpected(InternalError::InvalidXml);
            w << xml.substr(lt, ce + 3 - lt);
            pos = ce + 3;
            continue;
        }
        auto gt = xml.find('>', lt + 1);
        if (gt == Text::npos) return std::unexpected(InternalError::InvalidXml);
        Text tag = xml.substr(lt, gt + 1 - lt);
        // Scan attributes inside tag for r:id / r:embed / r:link / r:dm / r:lo / r:qs / r:cs
        std::size_t tpos = 0;
        while (tpos < tag.size()) {
            auto eq = tag.find('=', tpos);
            if (eq == Text::npos) {
                w << tag.substr(tpos);
                break;
            }
            // Find attribute name start
            std::size_t ns = eq;
            while (ns > tpos && tag[ns - 1] != ' ' && tag[ns - 1] != '\t' && tag[ns - 1] != '\r' && tag[ns - 1] != '\n')
                --ns;
            Text attr_name = tag.substr(ns, eq - ns);
            std::size_t vs = eq + 1;
            if (vs >= tag.size() || (tag[vs] != '"' && tag[vs] != '\'')) {
                w << tag.substr(tpos, vs - tpos);
                tpos = vs;
                continue;
            }
            char quote = tag[vs];
            auto ve = tag.find(quote, vs + 1);
            if (ve == Text::npos) return std::unexpected(InternalError::InvalidXml);
            Text attr_val = tag.substr(vs + 1, ve - vs - 1);
            w << tag.substr(tpos, vs + 1 - tpos);
            bool replaced = false;
            if (attr_name == "r:id" || attr_name == "r:embed" || attr_name == "r:link" ||
                attr_name == "r:pict" || attr_name == "r:href") {
                for (std::size_t i = 0; i < map.size(); ++i) {
                    if (map[i].old_id == attr_val) {
                        w << map[i].new_id;
                        replaced = true;
                        break;
                    }
                }
            }
            if (!replaced) w << attr_val;
            w << tag.substr(ve, 1);
            tpos = ve + 1;
        }
        pos = gt + 1;
    }
    if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
    if (auto v = opc::validate_xml(env.memory, w.text(), {.cancel = cancel}); !v) return std::unexpected(v.error());
    auto b = env.blobs.copy(w.text(), Budget::private_chunks);
    if (!b) return std::unexpected(InternalError::BudgetExceeded);
    out_blob = std::move(*b);
    return {};
}

// Helper: copy an owned part (and recursively its owned sub-parts) from src_parts into dst_parts
// using fresh non-colliding URIs, updating dst_ct and returning the newly assigned URI.
auto clone_owned_part(Environment& env, SlabArena& arena, const PackageRoot* src_parts,
                      PackageRoot* dst_parts, const ContentTypes& src_ct, ContentTypes& dst_ct,
                      StagedOp& staged, UriReservations& extra_taken, Text src_uri, Text old_owner_uri,
                      Text new_owner_uri, Text rel_type, Text& out_new_uri, Cancel cancel) noexcept -> Expected<void> {
    auto sidx = src_parts->find(src_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    Text dir = part_dir(src_uri);
    Text base = part_basename(src_uri);
    Text ext = part_extension(src_uri);
    // Split stem digits: e.g. "notesSlide1.xml" -> prefix "ppt/notesSlides/notesSlide", suffix ".xml"
    Text stem = ext.empty() ? base : base.substr(0, base.size() - ext.size() - 1);
    while (!stem.empty() && stem.back() >= '0' && stem.back() <= '9') stem.remove_suffix(1);
    auto prefix = join_text(arena, dir, stem);
    if (!prefix) return std::unexpected(prefix.error());
    Text suffix{};
    if (!ext.empty()) {
        auto s = join_text(arena, ".", ext);
        if (!s) return std::unexpected(s.error());
        suffix = *s;
    }
    auto new_uri = allocate_unique_uri(arena, dst_parts, *prefix, suffix, &extra_taken);
    if (!new_uri) return std::unexpected(new_uri.error());
    out_new_uri = *new_uri;

    // Parse source part's own rels
    Vec<RelEntry> src_rels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, src_parts, src_uri, src_rels, cancel); !r) return std::unexpected(r.error());
    Vec<RelEntry> new_rels(env.memory, Budget::staging);
    Vec<RidMap> rid_map(env.memory, Budget::staging);
    for (std::size_t i = 0; i < src_rels.size(); ++i) {
        const auto& sr = src_rels[i];
        RelEntry nr = sr;
        if (sr.external) {
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            continue;
        }
        // NotesSlide back-relationship to its owning slide must point to new_owner_uri!
        if (ends_with_ascii(rel_type, kNotesSlideRelSuffix) && ends_with_ascii(sr.type, kSlideRelSuffix) &&
            eq_ascii(sr.resolved, old_owner_uri)) {
            nr.resolved = new_owner_uri;
            auto rel_t = make_relative_target(arena, *new_uri, new_owner_uri);
            if (!rel_t) return std::unexpected(rel_t.error());
            nr.target = *rel_t;
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            continue;
        }
        if (src_parts == dst_parts) {
            // Same-deck duplicate: share non-owned dependencies (e.g. notesMaster, images, theme)
            // Clone chart embeddings? Keep simple: if chart references embedding, clone embedding only on cross-deck.
            auto rel_t = make_relative_target(arena, *new_uri, sr.resolved);
            if (!rel_t) return std::unexpected(rel_t.error());
            nr.target = *rel_t;
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
        } else {
            // Cross-deck import: copy referenced sub-part (e.g. chart embedding, image) to non-colliding URI
            Text sub_new_uri{};
            if (auto sub_idx = src_parts->find(sr.resolved)) {
                Text sdir = part_dir(sr.resolved);
                Text sbase = part_basename(sr.resolved);
                Text sext = part_extension(sr.resolved);
                Text sstem = sext.empty() ? sbase : sbase.substr(0, sbase.size() - sext.size() - 1);
                while (!sstem.empty() && sstem.back() >= '0' && sstem.back() <= '9') sstem.remove_suffix(1);
                auto spfx = join_text(arena, sdir, sstem);
                if (!spfx) return std::unexpected(spfx.error());
                Text ssfx{};
                if (!sext.empty()) {
                    auto s = join_text(arena, ".", sext);
                    if (!s) return std::unexpected(s.error());
                    ssfx = *s;
                }
                auto cand = allocate_unique_uri(arena, dst_parts, *spfx, ssfx, &extra_taken);
                if (!cand) return std::unexpected(cand.error());
                sub_new_uri = *cand;
                auto sblob = src_parts->items[*sub_idx].materialize(src_parts->store, cancel);
                if (!sblob) return std::unexpected(sblob.error());
                Text smime = src_ct.type_for_uri(sr.resolved);
                if (smime.empty()) smime = src_parts->items[*sub_idx].type.text();
                if (auto r = staged.stage_add_blob(sub_new_uri, smime, std::move(*sblob)); !r)
                    return std::unexpected(r.error());
                if (!src_ct.find_override(sr.resolved).empty()) {
                    if (auto r = dst_ct.set_override(arena, sub_new_uri, smime); !r) return std::unexpected(r.error());
                } else {
                    if (auto r = dst_ct.ensure_default(arena, sext, smime); !r) return std::unexpected(r.error());
                }
                nr.resolved = sub_new_uri;
                auto rel_t = make_relative_target(arena, *new_uri, sub_new_uri);
                if (!rel_t) return std::unexpected(rel_t.error());
                nr.target = *rel_t;
                if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            }
        }
    }

    auto body_blob = src_parts->items[*sidx].materialize(src_parts->store, cancel);
    if (!body_blob) return std::unexpected(body_blob.error());
    Blob final_body{};
    if (auto r = rewrite_rids_in_xml(env, body_blob->text(), rid_map, final_body, cancel); !r)
        return std::unexpected(r.error());
    Text mime = src_ct.type_for_uri(src_uri);
    if (mime.empty()) mime = src_parts->items[*sidx].type.text();
    if (auto r = staged.stage_add_blob(*new_uri, mime, std::move(final_body)); !r)
        return std::unexpected(r.error());
    if (auto r = dst_ct.set_override(arena, *new_uri, mime); !r) return std::unexpected(r.error());

    if (new_rels.size() != 0) {
        auto nrels_uri = rels_uri_for(arena, *new_uri);
        if (!nrels_uri) return std::unexpected(nrels_uri.error());
        Blob rblob{};
        if (auto r = serialize_rels(env, new_rels, rblob, cancel); !r) return std::unexpected(r.error());
        if (auto r = staged.stage_add_blob(*nrels_uri, kRelsContentType, std::move(rblob)); !r)
            return std::unexpected(r.error());
    }
    return {};
}

// Shared helper to duplicate one slide (either same-deck or cross-deck import).
auto clone_slide_into(Environment& env, SlabArena& arena, const PackageRoot* src_parts,
                      const ContentTypes& src_ct, Text src_slide_uri, PackageRoot* dst_parts,
                      ContentTypes& dst_ct, const PresentationInfo& dst_info,
                      Text dst_layout_override_uri, StagedOp& staged, UriReservations& extra_taken,
                      Vec<RelEntry>& dst_pres_rels, Text& out_new_slide_uri, Text& out_new_pres_rid,
                      Cancel cancel) noexcept -> Expected<void> {
    auto sidx = src_parts->find(src_slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto new_uri = allocate_unique_uri(arena, dst_parts, "ppt/slides/slide", ".xml", &extra_taken);
    if (!new_uri) return std::unexpected(new_uri.error());
    out_new_slide_uri = *new_uri;

    Vec<RelEntry> src_rels(env.memory, Budget::staging);
    if (auto r = parse_rels(env, arena, src_parts, src_slide_uri, src_rels, cancel); !r)
        return std::unexpected(r.error());
    Vec<RelEntry> new_rels(env.memory, Budget::staging);
    for (std::size_t i = 0; i < src_rels.size(); ++i) {
        const auto& sr = src_rels[i];
        RelEntry nr = sr;
        if (sr.external) {
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            continue;
        }
        if (ends_with_ascii(sr.type, kSlideLayoutRelSuffix)) {
            Text lay_uri = (src_parts == dst_parts) ? sr.resolved : dst_layout_override_uri;
            if (!lay_uri.empty()) {
                nr.resolved = lay_uri;
                auto rel_t = make_relative_target(arena, *new_uri, lay_uri);
                if (!rel_t) return std::unexpected(rel_t.error());
                nr.target = *rel_t;
                if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            }
            continue;
        }
        if (is_owned_slide_rel(sr.type)) {
            Text cloned_sub{};
            if (auto r = clone_owned_part(env, arena, src_parts, dst_parts, src_ct, dst_ct, staged, extra_taken,
                                          sr.resolved, src_slide_uri, *new_uri, sr.type, cloned_sub, cancel); !r)
                return std::unexpected(r.error());
            nr.resolved = cloned_sub;
            auto rel_t = make_relative_target(arena, *new_uri, cloned_sub);
            if (!rel_t) return std::unexpected(rel_t.error());
            nr.target = *rel_t;
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            continue;
        }
        // Media/image/audio/video/themeOverride/other:
        if (src_parts == dst_parts) {
            // Same deck: SHARE target part (do NOT duplicate media bytes!)
            auto rel_t = make_relative_target(arena, *new_uri, sr.resolved);
            if (!rel_t) return std::unexpected(rel_t.error());
            nr.target = *rel_t;
            if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
        } else {
            // Cross-deck: copy referenced media/part to non-colliding URI
            if (auto midx = src_parts->find(sr.resolved)) {
                Text mdir = part_dir(sr.resolved);
                Text mbase = part_basename(sr.resolved);
                Text mext = part_extension(sr.resolved);
                Text mstem = mext.empty() ? mbase : mbase.substr(0, mbase.size() - mext.size() - 1);
                while (!mstem.empty() && mstem.back() >= '0' && mstem.back() <= '9') mstem.remove_suffix(1);
                auto mpfx = join_text(arena, mdir, mstem);
                if (!mpfx) return std::unexpected(mpfx.error());
                Text msfx{};
                if (!mext.empty()) {
                    auto s = join_text(arena, ".", mext);
                    if (!s) return std::unexpected(s.error());
                    msfx = *s;
                }
                auto cand = allocate_unique_uri(arena, dst_parts, *mpfx, msfx, &extra_taken);
                if (!cand) return std::unexpected(cand.error());
                auto mblob = src_parts->items[*midx].materialize(src_parts->store, cancel);
                if (!mblob) return std::unexpected(mblob.error());
                Text mmime = src_ct.type_for_uri(sr.resolved);
                if (mmime.empty()) mmime = src_parts->items[*midx].type.text();
                if (auto r = staged.stage_add_blob(*cand, mmime, std::move(*mblob)); !r)
                    return std::unexpected(r.error());
                if (!src_ct.find_override(sr.resolved).empty()) {
                    if (auto r = dst_ct.set_override(arena, *cand, mmime); !r) return std::unexpected(r.error());
                } else {
                    if (auto r = dst_ct.ensure_default(arena, mext, mmime); !r) return std::unexpected(r.error());
                }
                nr.resolved = *cand;
                auto rel_t = make_relative_target(arena, *new_uri, *cand);
                if (!rel_t) return std::unexpected(rel_t.error());
                nr.target = *rel_t;
                if (auto p = new_rels.push(nr); !p) return std::unexpected(p.error());
            }
        }
    }

    auto sblob = src_parts->items[*sidx].materialize(src_parts->store, cancel);
    if (!sblob) return std::unexpected(sblob.error());
    if (auto v = opc::validate_xml(env.memory, sblob->text(), {.cancel = cancel}); !v)
        return std::unexpected(v.error());
    Text smime = src_ct.type_for_uri(src_slide_uri);
    if (smime.empty()) smime = kSlideContentType;
    if (auto r = staged.stage_add_blob(*new_uri, smime, std::move(*sblob)); !r) return std::unexpected(r.error());
    if (auto r = dst_ct.set_override(arena, *new_uri, smime); !r) return std::unexpected(r.error());

    auto nrels_uri = rels_uri_for(arena, *new_uri);
    if (!nrels_uri) return std::unexpected(nrels_uri.error());
    Blob rblob{};
    if (auto r = serialize_rels(env, new_rels, rblob, cancel); !r) return std::unexpected(r.error());
    if (auto r = staged.stage_add_blob(*nrels_uri, kRelsContentType, std::move(rblob)); !r)
        return std::unexpected(r.error());

    auto prid = format_rid(arena, next_rid_num(dst_pres_rels));
    auto ptarget = make_relative_target(arena, dst_info.uri, *new_uri);
    if (!prid || !ptarget) return std::unexpected(InternalError::BudgetExceeded);
    out_new_pres_rid = *prid;
    RelEntry pe{};
    pe.id = *prid;
    pe.type = dst_info.strict ? "http://purl.oclc.org/ooxml/officeDocument/relationships/slide" : kSlideRelType;
    pe.target = *ptarget;
    pe.resolved = *new_uri;
    if (auto p = dst_pres_rels.push(pe); !p) return std::unexpected(p.error());
    return {};
}

} // namespace ox::deck_detail::slides

#endif // OPENXML_ENABLE_DECK
