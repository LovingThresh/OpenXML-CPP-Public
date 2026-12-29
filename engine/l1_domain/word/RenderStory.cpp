/**
 * @file RenderStory.cpp
 * @brief Project fields, bookmarks and media from related document stories.
 */

#include "RenderInternal.hpp"

#if OPENXML_ENABLE_WORD

namespace ox::word_render {

uint32_t scope_from_kind(Text k) noexcept {
    if (k == "header") return kScopeHeader;
    if (k == "footer") return kScopeFooter;
    if (k == "footnote") return kScopeFootnote;
    if (k == "endnote") return kScopeEndnote;
    if (k == "comment") return kScopeComment;
    return kScopeBody;
}

Text scope_name(uint32_t s) noexcept {
    switch (s) {
    case kScopeHeader: return "header";
    case kScopeFooter: return "footer";
    case kScopeFootnote: return "footnote";
    case kScopeEndnote: return "endnote";
    case kScopeComment: return "comment";
    default: return "body";
    }
}

bool is_ascii_ident_ch(char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}

auto load_part_rels(const Document& doc, SlabArena& arena, Text owner_uri, Vec<RelEntry>& out, Cancel token) noexcept -> Expected<void> {
    Text dir, rels_uri;
    if (auto r = word::word_dir_and_rels_uri(arena, owner_uri, dir, rels_uri); !r) return r;
    auto blob = doc.part(rels_uri, token);
    if (!blob) {
        if (blob.error() == InternalError::Stale) return {};
        return std::unexpected(blob.error());
    }
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, blob->text(), {.cancel = token}); !r) return r;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == Kind::Finished) break;
        if (ev->kind != Kind::Start || ev->ns() != word::rels || ev->local() != "Relationship") continue;
        RelEntry re{};
        if (auto result = word::copy_field(arena, ev->attr("Id"), re.id); !result) return result;
        if (auto result = word::copy_field(arena, ev->attr("Type"), re.type); !result) return result;
        if (auto result = word::copy_field(arena, ev->attr("Target"), re.target); !result) return result;
        re.external = word::equal(ev->attr("TargetMode"), "External");
        if (!re.external && !re.target.empty() && re.target.find('#') == Text::npos) {
            if (auto u = word::resolve_relative_uri(arena, dir, re.target)) re.uri = *u;
        }
        if (!out.push(re)) return word::budget;
    }
    return {};
}

const RelEntry* find_rel_by_id(const Vec<RelEntry>& rels, Text id) noexcept {
    for (std::size_t i = 0; i < rels.size(); ++i)
        if (rels[i].id == id) return &rels[i];
    return nullptr;
}

auto resolve_part_target(const Document& doc, SlabArena& arena, const WordRenderQuerySpec& spec,
                         Text& out_uri, uint32_t& out_scope, Cancel token) noexcept -> Expected<void> {
    auto main_uri = word::main_part(doc, arena);
    if (!main_uri) return std::unexpected(main_uri.error());
    if (spec.has_part_uri && !spec.part_uri.empty()) {
        Text u = spec.part_uri;
        if (u.starts_with('/')) u.remove_prefix(1);
        auto uc = word::copy(arena, u);
        if (!uc) return std::unexpected(uc.error());
        out_uri = *uc;
        out_scope = spec.has_story_scope ? spec.story_scope : kScopeBody;
        if (!spec.has_story_scope) {
            if (u.find("header") != Text::npos) out_scope = kScopeHeader;
            else if (u.find("footer") != Text::npos) out_scope = kScopeFooter;
            else if (u.find("footnote") != Text::npos) out_scope = kScopeFootnote;
            else if (u.find("endnote") != Text::npos) out_scope = kScopeEndnote;
            else if (u.find("comment") != Text::npos) out_scope = kScopeComment;
        }
        return {};
    }
    out_scope = spec.has_story_scope ? spec.story_scope : kScopeBody;
    if (out_scope == kScopeBody) {
        out_uri = *main_uri;
        return {};
    }
    Vec<RelEntry> rels(doc.env.memory, Budget::staging);
    if (auto r = load_part_rels(doc, arena, *main_uri, rels, token); !r) return r;
    Text want = scope_name(out_scope);
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (rels[i].external || rels[i].uri.empty()) continue;
        auto sep = rels[i].type.rfind('/');
        if (sep == Text::npos) continue;
        Text ns = rels[i].type.substr(0, sep);
        if (ns != word::office && ns != word::strict_office) continue;
        Text kind = rels[i].type.substr(sep + 1);
        if (kind.ends_with('s')) kind.remove_suffix(1);
        if (kind == want) {
            out_uri = rels[i].uri;
            return {};
        }
    }
    return word::stale;
}

bool contains_field_name(Text xml, Text field_name) noexcept {
    // Lightweight case-insensitive scan for PAGE / NUMPAGES inside instrText or fldSimple/@w:instr.
    std::size_t pos = 0;
    while (pos < xml.size()) {
        auto found = Text::npos;
        for (std::size_t i = pos; i + field_name.size() <= xml.size(); ++i) {
            if (word::equal(xml.substr(i, field_name.size()), field_name)) {
                bool left_ok = (i == 0) || !is_ascii_ident_ch(xml[i - 1]);
                std::size_t j = i + field_name.size();
                bool right_ok = (j >= xml.size()) || !is_ascii_ident_ch(xml[j]);
                if (left_ok && right_ok) { found = i; break; }
            }
        }
        if (found == Text::npos) return false;
        return true;
    }
    return false;
}

Text extract_plain_story_text(const Document& doc, SlabArena& arena, Text xml, Cancel token) noexcept {
    String buf(doc.env.memory, Budget::staging);
    opc::XmlPull pull;
    if (!pull.open(doc.env.memory, xml, {.cancel = token})) return {};
    bool in_t = false, in_del = false, in_choice = false;
    unsigned del_d = 0, ch_d = 0;
    for (;;) {
        auto ev = pull.next();
        if (!ev || ev->kind == Kind::Finished) break;
        if (ev->kind == Kind::Start) {
            if (ev->ns() == word::compatibility && ev->local() == "Choice" && !in_choice) {
                in_choice = true; ch_d = ev->depth;
            } else if (!in_choice && word::word_ns(ev->ns())) {
                Text loc = ev->local();
                if ((loc == "del" || loc == "moveFrom") && !in_del) { in_del = true; del_d = ev->depth; }
                else if (!in_del && loc == "t") in_t = true;
                else if (!in_del && loc == "tab") str_push(buf, '\t');
                else if (!in_del && (loc == "br" || loc == "cr")) str_push(buf, '\n');
            }
        } else if (ev->kind == Kind::Text && in_t && !in_del && !in_choice) {
            str_append(buf, ev->bytes);
        } else if (ev->kind == Kind::End) {
            if (in_choice && ev->depth == ch_d) in_choice = false;
            else if (in_del && ev->depth == del_d) in_del = false;
            else if (in_t && word::word_ns(ev->ns()) && ev->local() == "t") in_t = false;
        }
    }
    if (!buf.size()) return {};
    auto c = word::copy(arena, Text(buf.data(), buf.size()));
    return c ? *c : Text{};
}

void fill_media_meta(const PackageRoot* pr, SlabArena& arena, Text part_uri,
                     Text& out_content_type, uint64_t& out_size) noexcept {
    out_content_type = {};
    out_size = 0;
    if (!pr || part_uri.empty()) return;
    auto idx = pr->find(part_uri);
    if (!idx) return;
    const auto& p = pr->items[*idx];
    if (auto c = word::copy(arena, p.type.text())) out_content_type = *c;
    if (const auto* rc = std::get_if<opc::RawCompressed>(&p.content)) {
        out_size = rc->plain;
    } else if (const auto* rb = std::get_if<opc::RawBytes>(&p.content)) {
        out_size = rb->bytes.bytes().size();
    }
}

// ===========================================================================
// Collect header/footer parts for multi-story scans (fields / bookmarks / media)
// ===========================================================================

struct StoryPart {
    Text uri{};
    uint32_t scope{};
};

auto collect_story_parts(const Document& doc, SlabArena& arena, const WordRenderQuerySpec& spec,
                         Vec<StoryPart>& out, Cancel token) noexcept -> Expected<void> {
    if (spec.has_part_uri || spec.has_story_scope) {
        Text uri{};
        uint32_t scope = kScopeBody;
        if (auto r = resolve_part_target(doc, arena, spec, uri, scope, token); !r) return r;
        if (!out.push({uri, scope})) return word::budget;
        return {};
    }
    auto main_uri = word::main_part(doc, arena);
    if (!main_uri) return std::unexpected(main_uri.error());
    if (!out.push({*main_uri, kScopeBody})) return word::budget;
    if (!spec.include_headers_footers) return {};
    Vec<RelEntry> rels(doc.env.memory, Budget::staging);
    if (auto r = load_part_rels(doc, arena, *main_uri, rels, token); !r) return r;
    for (std::size_t i = 0; i < rels.size(); ++i) {
        if (rels[i].external || rels[i].uri.empty()) continue;
        auto sep = rels[i].type.rfind('/');
        if (sep == Text::npos) continue;
        Text ns = rels[i].type.substr(0, sep);
        if (ns != word::office && ns != word::strict_office) continue;
        Text kind = rels[i].type.substr(sep + 1);
        if (kind.ends_with('s')) kind.remove_suffix(1);
        if (kind != "header" && kind != "footer" && kind != "footnote" && kind != "endnote" && kind != "comment") continue;
        bool dup = false;
        for (std::size_t j = 0; j < out.size(); ++j) dup |= (out[j].uri == rels[i].uri);
        if (dup) continue;
        if (!out.push({rels[i].uri, scope_from_kind(kind)})) return word::budget;
    }
    return {};
}

} // namespace ox::word_render

namespace ox {

// ===========================================================================
// View 6: Fields
// ===========================================================================
auto Document::project_word_fields(const WordRenderQuerySpec& spec, WordRenderFieldsData& out,
                                   Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    Vec<StoryPart> stories(env.memory, Budget::staging);
    if (auto r = collect_story_parts(*this, out.arena, spec, stories, token); !r) return r;

    uint32_t field_ordinal = 0;
    for (std::size_t si = 0; si < stories.size(); ++si) {
        auto blob = part(stories[si].uri, token);
        if (!blob) continue;
        word::Xml x(*this, out.arena);
        if (!x.parse(blob->text())) continue;

        uint32_t para_idx = 0;
        Text cur_bid{};
        struct ComplexFld { uint32_t para; Text bid; uint8_t dirty; uint8_t locked; bool in_result; String instr; String cache; };
        Vec<ComplexFld> fstack(env.memory, Budget::staging);

        for (uint32_t i = 1; i < x.nodes.size(); ++i) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const auto& e = x[i];
            if (e.ns == word::compatibility && e.name == "Choice") { i = e.next - 1; continue; }
            if (e.is("p")) {
                if (auto r = para_block_id(x, i, para_idx, out.arena, cur_bid); !r) return r;
                ++para_idx;
            } else if (e.is("fldSimple")) {
                Text instr = x.w(i, "instr");
                String cache(env.memory, Budget::staging);
                for (uint32_t k = i + 1; k < e.next; ++k) {
                    if (x[k].is("t")) str_append(cache, x.text(k));
                }
                WordRenderFieldData fd{};
                fd.part_uri = stories[si].uri;
                if (auto r = fmt_id(out.arena, "fld:", field_ordinal, fd.field_id); !r) return r;
                fd.block_id = cur_bid;
                if (auto c = word::copy(out.arena, instr)) fd.instruction = *c;
                const auto code = word::FieldInstruction::parse(fd.instruction);
                fd.field_type = code.type;
                if (code.has_bookmark()) fd.target_bookmark = code.target;
                if (cache.size()) {
                    if (auto c = word::copy(out.arena, Text(cache.data(), cache.size()))) fd.cached_text = *c;
                }
                fd.field_index = field_ordinal++;
                fd.para_index = para_idx > 0 ? para_idx - 1 : 0;
                fd.story_scope = stories[si].scope;
                fd.is_complex = 0u;
                fd.is_dirty = word::equal(x.w(i, "dirty"), "1") || word::equal(x.w(i, "dirty"), "true") ? 1u : 0u;
                if (!out.fields.push(fd)) return word::budget;
                i = e.next - 1;
            } else if (e.is("fldChar")) {
                Text ty = x.w(i, "fldCharType");
                if (ty == "begin") {
                    ComplexFld cf{para_idx > 0 ? para_idx - 1 : 0, cur_bid,
                                  word::equal(x.w(i, "dirty"), "1") || word::equal(x.w(i, "dirty"), "true") ? uint8_t(1) : uint8_t(0),
                                  word::equal(x.w(i, "fldLock"), "1") || word::equal(x.w(i, "fldLock"), "true") ? uint8_t(1) : uint8_t(0),
                                  false,
                                  String(env.memory, Budget::staging),
                                  String(env.memory, Budget::staging)};
                    if (!fstack.push(std::move(cf))) return word::budget;
                } else if (ty == "separate" && fstack.size() > 0) {
                    fstack[fstack.size() - 1].in_result = true;
                } else if (ty == "end" && fstack.size() > 0) {
                    ComplexFld& cf = fstack[fstack.size() - 1];
                    WordRenderFieldData fd{};
                    fd.part_uri = stories[si].uri;
                    if (auto r = fmt_id(out.arena, "fld:", field_ordinal, fd.field_id); !r) return r;
                    fd.block_id = cf.bid;
                    if (cf.instr.size()) {
                        if (auto c = word::copy(out.arena, Text(cf.instr.data(), cf.instr.size()))) fd.instruction = *c;
                    }
                    const auto code = word::FieldInstruction::parse(fd.instruction);
                    fd.field_type = code.type;
                    if (code.has_bookmark()) fd.target_bookmark = code.target;
                    if (cf.cache.size()) {
                        if (auto c = word::copy(out.arena, Text(cf.cache.data(), cf.cache.size()))) fd.cached_text = *c;
                    }
                    fd.field_index = field_ordinal++;
                    fd.para_index = cf.para;
                    fd.story_scope = stories[si].scope;
                    fd.is_complex = 1u;
                    fd.is_dirty = cf.dirty;
                    fd.is_locked = cf.locked;
                    if (!out.fields.push(fd)) return word::budget;
                    fstack.truncate(fstack.size() - 1);
                }
            } else if (e.is("instrText") && fstack.size() > 0) {
                auto& cf = fstack[fstack.size() - 1];
                if (!cf.in_result) str_append(cf.instr, x.text(i));
            } else if (e.is("t") && fstack.size() > 0) {
                auto& cf = fstack[fstack.size() - 1];
                if (cf.in_result) str_append(cf.cache, x.text(i));
            }
        }
    }
    return {};
}

// ===========================================================================
// View 7: Bookmarks
// ===========================================================================
auto Document::project_word_bookmarks(const WordRenderQuerySpec& spec, WordRenderBookmarksData& out,
                                      Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    Vec<StoryPart> stories(env.memory, Budget::staging);
    if (auto r = collect_story_parts(*this, out.arena, spec, stories, token); !r) return r;

    struct OpenBm { uint32_t node; uint32_t p_node; WordRenderBookmarkData data; };
    uint32_t bm_ordinal = 0;

    for (std::size_t si = 0; si < stories.size(); ++si) {
        auto blob = part(stories[si].uri, token);
        if (!blob) continue;
        word::Xml x(*this, out.arena);
        if (!x.parse(blob->text())) continue;
        Vec<OpenBm> list(env.memory, Budget::staging);
        Vec<uint32_t> end_nodes(env.memory, Budget::staging);

        uint32_t p_ord = 0, pos = 0;
        Text cur_bid{};
        uint32_t cur_pnode = word::none;
        for (uint32_t i = 1; i < x.nodes.size(); ++i) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const auto& e = x[i];
            if (e.is("pPr") || e.is("rPr") || e.is("del") || e.is("moveFrom") ||
                e.is("txbxContent") || (e.ns == word::compatibility && e.name == "Choice")) {
                i = e.next - 1;
                continue;
            }
            if (e.is("p")) {
                pos = 0;
                cur_pnode = i;
                if (auto r = para_block_id(x, i, p_ord, out.arena, cur_bid); !r) return r;
                ++p_ord;
            } else if (e.is("t")) {
                pos += e.length;
            } else if (e.is("tab") || e.is("br") || e.is("cr")) {
                ++pos;
            } else if (e.is("bookmarkStart")) {
                WordRenderBookmarkData bd{};
                if (auto c = word::copy(out.arena, x.w(i, "id"))) bd.id = *c;
                if (auto c = word::copy(out.arena, x.w(i, "name"))) bd.name = *c;
                bd.scope = scope_name(stories[si].scope);
                bd.part_uri = stories[si].uri;
                bd.start_block_id = cur_bid;
                bd.bookmark_index = bm_ordinal++;
                bd.start_para_index = p_ord > 0 ? p_ord - 1 : 0;
                bd.start_offset = pos;
                bd.hidden = (!bd.name.empty() && bd.name.starts_with('_')) ? 1u : 0u;
                bd.inside_field = (e.field_depth || x.ancestor(i, "fldSimple") != word::none) ? 1u : 0u;
                bd.is_column = (!x.w(i, "colFirst").empty() || !x.w(i, "colLast").empty()) ? 1u : 0u;
                if (!list.push({i, cur_pnode, bd}) || !end_nodes.push(word::none)) return word::budget;
            } else if (e.is("bookmarkEnd")) {
                Text eid = x.w(i, "id");
                for (std::size_t j = list.size(); j > 0; --j) {
                    if (list[j - 1].data.id != eid || end_nodes[j - 1] != word::none) continue;
                    end_nodes[j - 1] = i;
                    auto& bd = list[j - 1].data;
                    bd.has_end = 1u;
                    bd.end_block_id = cur_bid;
                    bd.end_para_index = p_ord > 0 ? p_ord - 1 : 0;
                    bd.end_offset = pos;
                    bd.spans_blocks = (list[j - 1].p_node != cur_pnode) ? 1u : 0u;
                    bd.spans_cells = (x.ancestor(list[j - 1].node, "tc") != x.ancestor(i, "tc")) ? 1u : 0u;
                    bd.balanced = (x[list[j - 1].node].field_depth == e.field_depth) ? 1u : 0u;
                    break;
                }
            }
        }

        for (std::size_t j = 0; j < list.size(); ++j) {
            auto& bd = list[j].data;
            if (end_nodes[j] != word::none) {
                String txt(env.memory, Budget::staging);
                for (uint32_t k = list[j].node + 1; k < end_nodes[j]; ++k) {
                    if (x[k].is("pPr") || x[k].is("rPr") || x[k].is("del") || x[k].is("txbxContent")) {
                        k = x[k].next - 1;
                        continue;
                    }
                    if (x[k].is("t")) str_append(txt, x.text(k));
                    else if (x[k].is("tab")) str_push(txt, '\t');
                    else if (x[k].is("br") || x[k].is("cr")) str_push(txt, '\n');
                }
                if (txt.size()) {
                    if (auto c = word::copy(out.arena, Text(txt.data(), txt.size()))) bd.text = *c;
                }
            }
            if (!out.bookmarks.push(bd)) return word::budget;
        }
    }
    return {};
}

// ===========================================================================
// View 8: Media / Images (zero binary decompression; metadata + BlobLease URI)
// ===========================================================================
auto Document::project_word_media(const WordRenderQuerySpec& spec, WordRenderMediaData& out,
                                  Cancel token) const noexcept -> Expected<void> {
    using namespace word_render;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    out.revision = revision;
    if (!packaged()) return {};
    Vec<StoryPart> stories(env.memory, Budget::staging);
    if (auto r = collect_story_parts(*this, out.arena, spec, stories, token); !r) return r;

    uint32_t res_ordinal = 0;
    for (std::size_t si = 0; si < stories.size(); ++si) {
        auto blob = part(stories[si].uri, token);
        if (!blob) continue;
        Vec<RelEntry> rels(env.memory, Budget::staging);
        if (auto r = load_part_rels(*this, out.arena, stories[si].uri, rels, token); !r) return r;

        word::Xml x(*this, out.arena);
        if (!x.parse(blob->text())) continue;

        uint32_t para_idx = 0, run_idx = 0;
        for (uint32_t i = 1; i < x.nodes.size(); ++i) {
            if (token.requested()) return std::unexpected(InternalError::Cancelled);
            const auto& e = x[i];
            if (e.ns == word::compatibility && e.name == "Choice") { i = e.next - 1; continue; }
            if (e.is("p")) { ++para_idx; run_idx = 0; continue; }
            if (e.is("r")) { ++run_idx; continue; }

            if (e.is("drawing")) {
                WordRenderMediaItemData md{};
                md.owner_part_uri = stories[si].uri;
                md.resource_index = res_ordinal;
                md.para_index = para_idx > 0 ? para_idx - 1 : 0;
                md.run_index = run_idx > 0 ? run_idx - 1 : 0;
                md.story_scope = stories[si].scope;
                md.kind = kResShape;

                bool saw_pic = false, saw_chart = false;
                for (uint32_t k = i + 1; k < e.next; ++k) {
                    const auto& d = x[k];
                    if (is_wp_ns(d.ns) && d.name == "anchor") {
                        md.is_floating = 1u;
                    } else if (is_wp_ns(d.ns) && d.name == "extent") {
                        parse_i64_exact(x.attr(k, "cx", {}), md.cx_emu);
                        parse_i64_exact(x.attr(k, "cy", {}), md.cy_emu);
                    } else if (is_wp_ns(d.ns) && d.name == "posOffset") {
                        Text raw_off = d.close > d.open ? x.span(d.open, d.close) : Text{};
                        uint32_t par = d.parent;
                        if (par != word::none && is_wp_ns(x[par].ns) && x[par].name == "positionH")
                            parse_i64_exact(raw_off, md.x_emu);
                        else if (par != word::none && is_wp_ns(x[par].ns) && x[par].name == "positionV")
                            parse_i64_exact(raw_off, md.y_emu);
                    } else if (is_wp_ns(d.ns) && (d.name == "wrapSquare" || d.name == "wrapTight" ||
                               d.name == "wrapThrough" || d.name == "wrapTopAndBottom" || d.name == "wrapNone")) {
                        if (auto c = word::copy(out.arena, d.name)) md.wrap_mode = *c;
                    } else if (is_wp_ns(d.ns) && d.name == "docPr") {
                        word::number(x.attr(k, "id", {}), md.drawing_id);
                        if (auto c = word::copy(out.arena, x.attr(k, "name", {}))) md.name = *c;
                        if (auto c = word::copy(out.arena, x.attr(k, "descr", {}))) md.alt_text = *c;
                    } else if (is_draw_ns(d.ns) && d.name == "xfrm") {
                        int32_t rot = 0;
                        if (parse_i32_exact(x.attr(k, "rot", {}), rot)) md.rotation_60k = rot;
                    } else if (is_draw_ns(d.ns) && d.name == "alphaModFix") {
                        int32_t amt = 100000;
                        if (parse_i32_exact(x.attr(k, "amt", {}), amt)) md.opacity_pct100k = amt;
                    } else if (is_draw_ns(d.ns) && d.name == "srcRect") {
                        md.has_crop = 1u;
                        parse_i32_exact(x.attr(k, "l", {}), md.crop_l_pct100k);
                        parse_i32_exact(x.attr(k, "t", {}), md.crop_t_pct100k);
                        parse_i32_exact(x.attr(k, "r", {}), md.crop_r_pct100k);
                        parse_i32_exact(x.attr(k, "b", {}), md.crop_b_pct100k);
                    } else if (is_pic_ns(d.ns) && d.name == "pic") {
                        saw_pic = true;
                    } else if (is_draw_ns(d.ns) && d.name == "blip") {
                        Text rid = x.attr(k, "embed", word::office);
                        if (rid.empty()) rid = x.attr(k, "embed", word::strict_office);
                        if (!rid.empty()) {
                            if (auto c = word::copy(out.arena, rid)) md.rel_id = *c;
                            if (const RelEntry* re = find_rel_by_id(rels, rid); re && !re->external) {
                                md.part_uri = re->uri;
                                fill_media_meta(parts_, out.arena, re->uri, md.content_type, md.byte_size);
                            }
                        }
                    } else if (d.ns == word::svg && d.name == "svgBlip") {
                        Text rid = x.attr(k, "embed", word::office);
                        if (rid.empty()) rid = x.attr(k, "embed", word::strict_office);
                        if (const RelEntry* re = find_rel_by_id(rels, rid); re && !re->external && !re->uri.empty()) {
                            md.has_svg = 1u;
                            md.svg_part_uri = re->uri;
                            Text dummy_ct{};
                            fill_media_meta(parts_, out.arena, re->uri, dummy_ct, md.svg_byte_size);
                        }
                    } else if (is_chart_ns(d.ns) && d.name == "chart") {
                        saw_chart = true;
                        Text rid = x.attr(k, "id", word::office);
                        if (rid.empty()) rid = x.attr(k, "id", word::strict_office);
                        if (!rid.empty()) {
                            if (auto c = word::copy(out.arena, rid)) md.rel_id = *c;
                            if (const RelEntry* re = find_rel_by_id(rels, rid); re && !re->external) {
                                md.part_uri = re->uri;
                                fill_media_meta(parts_, out.arena, re->uri, md.content_type, md.byte_size);
                            }
                        }
                    }
                }
                if (saw_chart) md.kind = kResChart;
                else if (md.has_svg) md.kind = kResSvg;
                else if (saw_pic || !md.part_uri.empty()) md.kind = kResImage;
                if (!out.items.push(md)) return word::budget;
                ++res_ordinal;
                i = e.next - 1;
            } else if (e.ns == word::vml && e.name == "imagedata") {
                Text rid = x.attr(i, "id", word::office);
                if (rid.empty()) rid = x.attr(i, "id", word::strict_office);
                WordRenderMediaItemData md{};
                md.owner_part_uri = stories[si].uri;
                md.resource_index = res_ordinal++;
                md.para_index = para_idx > 0 ? para_idx - 1 : 0;
                md.run_index = run_idx > 0 ? run_idx - 1 : 0;
                md.story_scope = stories[si].scope;
                md.kind = kResImage;
                if (!rid.empty()) {
                    if (auto c = word::copy(out.arena, rid)) md.rel_id = *c;
                    if (const RelEntry* re = find_rel_by_id(rels, rid); re && !re->external) {
                        md.part_uri = re->uri;
                        fill_media_meta(parts_, out.arena, re->uri, md.content_type, md.byte_size);
                    }
                }
                if (!out.items.push(md)) return word::budget;
            }
        }
    }
    return {};
}

} // namespace ox

#endif
