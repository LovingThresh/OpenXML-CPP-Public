/**
 * @file SlideReader.cpp
 * @brief Bounded-memory O(1) streaming PresentationML slide reader and single-slide projection.
 */

#include "DeckInternal.hpp"
#include "../RelationshipIndex.hpp"

#if OPENXML_ENABLE_DECK
namespace ox::deck_detail {
namespace {

constexpr uint64_t kDefaultMaxZipBytes = 512ULL << 20;
constexpr uint64_t kDefaultMaxIndexBytes = 16ULL << 20;
constexpr uint64_t kDefaultMaxRelBytes = 4ULL << 20;
constexpr uint64_t kDefaultMaxSlideBytes = 16ULL << 20;
constexpr uint64_t kDefaultMaxNotesBytes = 4ULL << 20;

enum class ProjElem : uint8_t {
    Other,
    Slide,
    Common,
    Tree,
    Shape,
    Group,
    Image,
    Connector,
    GraphicFrame,
    ContentPart,
    Nonvisual,
    Properties,
    ShapeBody,
    Graphic,
    GraphicData,
    Table,
    Row,
    Cell,
    CellBody,
    Paragraph,
    Run,
    TextElem,
    Break
};

bool is_shape_elem(ProjElem e) noexcept {
    return static_cast<uint8_t>(e) >= static_cast<uint8_t>(ProjElem::Shape) &&
           static_cast<uint8_t>(e) <= static_cast<uint8_t>(ProjElem::ContentPart);
}

uint32_t shape_kind_code(ProjElem e) noexcept {
    return static_cast<uint32_t>(static_cast<uint8_t>(e) - static_cast<uint8_t>(ProjElem::Shape));
}

ProjElem classify_slide_elem(Text ns, Text local, unsigned depth, ProjElem parent) noexcept {
    using enum ProjElem;
    if (is_pres_ns(ns)) {
        if (depth == 1 && local == "sld") return Slide;
        if (parent == Slide && local == "cSld") return Common;
        if (parent == Common && local == "spTree") return Tree;
        if (parent == Tree || parent == Group) {
            if (local == "sp") return Shape;
            if (local == "grpSp") return Group;
            if (local == "pic") return Image;
            if (local == "cxnSp") return Connector;
            if (local == "graphicFrame") return GraphicFrame;
            if (local == "contentPart") return ContentPart;
        }
        if (is_shape_elem(parent)) {
            if ((parent == Shape && local == "nvSpPr") ||
                (parent == Group && local == "nvGrpSpPr") ||
                (parent == Image && local == "nvPicPr") ||
                (parent == Connector && local == "nvCxnSpPr") ||
                (parent == GraphicFrame && local == "nvGraphicFramePr") ||
                (parent == ContentPart && local == "nvContentPartPr")) {
                return Nonvisual;
            }
            if ((parent == Shape || parent == Connector) && local == "txBody") return ShapeBody;
        }
        if (parent == Nonvisual && local == "cNvPr") return Properties;
    }
    if (is_draw_ns(ns)) {
        if (parent == GraphicFrame && local == "graphic") return Graphic;
        if (parent == Graphic && local == "graphicData") return GraphicData;
        if (parent == GraphicData && local == "tbl") return Table;
        if (parent == Table && local == "tr") return Row;
        if (parent == Row && local == "tc") return Cell;
        if (parent == Cell && local == "txBody") return CellBody;
        if ((parent == ShapeBody || parent == CellBody) && local == "p") return Paragraph;
        if (parent == Paragraph && (local == "r" || local == "fld")) return Run;
        if (parent == Paragraph && local == "br") return Break;
        if (parent == Run && local == "t") return TextElem;
    }
    return Other;
}

Text attr_unqualified(const opc::Event& ev, Text local) noexcept {
    for (auto [k, v] : ev.attributes) {
        if (k == local) return v;
    }
    return {};
}

Text attr_ns_local(const opc::Event& ev, Text ns_a, Text ns_b, Text local) noexcept {
    for (auto [k, v] : ev.attributes) {
        const auto sep = k.rfind('\x1f');
        if (sep == Text::npos) continue;
        const Text ns = k.substr(0, sep);
        if ((ns == ns_a || ns == ns_b) && k.substr(sep + 1) == local) return v;
    }
    return {};
}

bool parse_strict_u32(Text s, uint32_t& out) noexcept {
    if (s.empty()) return false;
    uint32_t v = 0;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || end != s.data() + s.size()) return false;
    out = v;
    return true;
}

Text rel_kind_suffix(Text rel_type) noexcept {
    auto slash = rel_type.rfind('/');
    return slash == Text::npos ? rel_type : rel_type.substr(slash + 1);
}

// Strict-safe relationship resolution producing normalized part URIs without leading '/'.
auto resolve_internal_rel(SlabArena& arena, Text owner_uri, Text target, bool external) noexcept -> Expected<Text> {
    if (external || target.empty() || target.find('#') != Text::npos) {
        return std::unexpected(InternalError::InvalidXml);
    }
    Text owner = owner_uri;
    if (owner.starts_with('/')) owner.remove_prefix(1);
    return resolve_rel_target_exact(arena, owner, target);
}

struct StreamRel {
    Text id;
    Text type;
    Text target;
    bool external{};
};

auto parse_rels_xml(Environment& env, SlabArena& arena, Text xml, Vec<StreamRel>& out,
                    Cancel cancel) noexcept -> Expected<void> {
    out.clear();
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    bool saw_root = false;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start) continue;
        if (ev->depth == 1) {
            if (ev->ns() != kPkgRelNs || ev->local() != "Relationships") {
                return std::unexpected(InternalError::InvalidXml);
            }
            saw_root = true;
            continue;
        }
        if (ev->depth != 2 || ev->ns() != kPkgRelNs || ev->local() != "Relationship") continue;
        Text id = attr_unqualified(*ev, "Id");
        Text ty = attr_unqualified(*ev, "Type");
        Text tg = attr_unqualified(*ev, "Target");
        if (id.empty() || ty.empty() || tg.empty()) return std::unexpected(InternalError::InvalidXml);
        bool ext = eq_ascii(attr_unqualified(*ev, "TargetMode"), "External");
        auto idc = copy_text(arena, id);
        auto tyc = copy_text(arena, ty);
        auto tgc = copy_text(arena, tg);
        if (!idc || !tyc || !tgc) return std::unexpected(InternalError::BudgetExceeded);
        if (auto p = out.push({*idc, *tyc, *tgc, ext}); !p) return std::unexpected(p.error());
    }
    if (!saw_root) return std::unexpected(InternalError::InvalidXml);
    return {};
}

auto extract_notes_text(Environment& env, Text xml, SlabArena& out_arena, Text& out_notes,
                        uint64_t max_notes_bytes, Cancel cancel) noexcept -> Expected<void> {
    out_notes = {};
    if (xml.size() > max_notes_bytes) return std::unexpected(InternalError::SecurityLimit);
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    String acc(env.memory, Budget::staging);
    String para(env.memory, Budget::staging);
    bool in_p = false, in_t = false, first_p = true;
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind == opc::Event::Kind::Start) {
            if (is_draw_ns(ev->ns())) {
                if (ev->local() == "p") { in_p = true; para.clear(); }
                else if (in_p && ev->local() == "t") in_t = true;
                else if (in_p && ev->local() == "br") {
                    if (!para.push('\n')) return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        } else if (ev->kind == opc::Event::Kind::Text && in_t) {
            if (auto r = pull.append_text(*ev, para); !r) return std::unexpected(r.error());
            if (acc.size() + para.size() > max_notes_bytes) return std::unexpected(InternalError::SecurityLimit);
        } else if (ev->kind == opc::Event::Kind::End) {
            if (is_draw_ns(ev->ns())) {
                if (ev->local() == "t") in_t = false;
                else if (ev->local() == "p" && in_p) {
                    in_p = false;
                    if (para.size() > 0) {
                        if (!first_p && !acc.push('\n')) return std::unexpected(InternalError::BudgetExceeded);
                        if (!acc.append(para.data(), para.size())) return std::unexpected(InternalError::BudgetExceeded);
                        first_p = false;
                    }
                    para.clear();
                }
            }
        }
    }
    if (acc.size() > 0) {
        auto nc = copy_text(out_arena, Text{acc.data(), acc.size()});
        if (!nc) return std::unexpected(nc.error());
        out_notes = *nc;
    }
    return {};
}

// Shared PresentationML slide projector for both streaming SlideReader and single-slide reads.
auto project_slide_xml(Environment& env, Text xml, uint32_t slide_index0, uint32_t slide_id,
                       Text part_uri, uint64_t max_slide_bytes, SlideReaderPageData& out,
                       Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (xml.size() > max_slide_bytes) return std::unexpected(InternalError::SecurityLimit);

    uint64_t used_bytes = sizeof(SlideReaderPageData) + xml.size();
    auto charge = [&](std::size_t bytes) noexcept -> bool {
        if (bytes > max_slide_bytes || used_bytes > max_slide_bytes - bytes) return false;
        used_bytes += bytes;
        return true;
    };

    out.reset();
    out.slide_index0 = slide_index0;
    out.slide_id = slide_id;
    auto uri_copy = copy_text(out.strings, part_uri);
    if (!uri_copy) return std::unexpected(uri_copy.error());
    out.part_uri = *uri_copy;

    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());

    Vec<ProjElem> frames(env.memory, Budget::staging);
    Vec<std::size_t> shape_stack(env.memory, Budget::staging);
    Vec<String> para_bufs(env.memory, Budget::staging);
    // Track paragraph ownership as an intrusive linked list per shape so nested group shapes stay O(1).
    struct ShapeParaLink {
        uint32_t head = UINT32_MAX;
        uint32_t tail = UINT32_MAX;
        uint32_t count = 0;
    };
    Vec<ShapeParaLink> shape_links(env.memory, Budget::staging);
    Vec<uint32_t> para_next(env.memory, Budget::staging);

    bool has_common = false;
    bool has_tree = false;
    bool saw_root = false;
    bool skipping_choice = false;
    unsigned choice_depth = 0;

    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;

        if (skipping_choice) {
            if (ev->kind == opc::Event::Kind::End && ev->depth == choice_depth) {
                skipping_choice = false;
            }
            continue;
        }
        if (frames.size() > 0 && ev->ns() == kMcNs &&
            (ev->local() == "AlternateContent" || ev->local() == "Choice" || ev->local() == "Fallback")) {
            if (ev->local() == "Choice" && ev->kind == opc::Event::Kind::Start) {
                skipping_choice = true;
                choice_depth = ev->depth;
            }
            continue;
        }
        if (ev->kind == opc::Event::Kind::End) {
            if (frames.size() == 0) return std::unexpected(InternalError::InvalidXml);
            const ProjElem el = frames[frames.size() - 1];
            if (is_shape_elem(el) && shape_stack.size() > 0) {
                shape_stack.truncate(shape_stack.size() - 1);
            }
            frames.truncate(frames.size() - 1);
            continue;
        }
        if (ev->kind == opc::Event::Kind::Text) {
            if (frames.size() > 0 && frames[frames.size() - 1] == ProjElem::TextElem && shape_stack.size() > 0) {
                const std::size_t sidx = shape_stack[shape_stack.size() - 1];
                const uint32_t tail = shape_links[sidx].tail;
                if (tail != UINT32_MAX) {
                    const std::size_t before = para_bufs[tail].size();
                    if (auto r = pull.append_text(*ev, para_bufs[tail]); !r) {
                        return std::unexpected(r.error());
                    }
                    const std::size_t after = para_bufs[tail].size();
                    if (after > before && !charge(after - before)) {
                        return std::unexpected(InternalError::SecurityLimit);
                    }
                }
            }
            continue;
        }
        // Start event
        const ProjElem parent = frames.size() == 0 ? ProjElem::Other : frames[frames.size() - 1];
        const ProjElem el = classify_slide_elem(ev->ns(), ev->local(), ev->depth, parent);
        if (frames.size() == 0) {
            if (el != ProjElem::Slide) return std::unexpected(InternalError::InvalidXml);
            saw_root = true;
        }
        if (auto p = frames.push(el); !p) return std::unexpected(p.error());

        if (el == ProjElem::Common) {
            if (has_common) return std::unexpected(InternalError::InvalidXml);
            has_common = true;
            Text nm = attr_unqualified(*ev, "name");
            if (!charge(nm.size())) return std::unexpected(InternalError::SecurityLimit);
            auto nc = copy_text(out.strings, nm);
            if (!nc) return std::unexpected(nc.error());
            out.name = *nc;
        } else if (el == ProjElem::Tree) {
            if (has_tree) return std::unexpected(InternalError::InvalidXml);
            has_tree = true;
        } else if (is_shape_elem(el)) {
            if (!charge(sizeof(SlideReaderShapeData))) return std::unexpected(InternalError::SecurityLimit);
            SlideReaderShapeData sd{};
            sd.kind = shape_kind_code(el);
            sd.group_depth = static_cast<uint32_t>(shape_stack.size());
            const std::size_t sidx = out.shapes.size();
            if (auto p = out.shapes.push(sd); !p) return std::unexpected(p.error());
            if (auto p = shape_links.push(ShapeParaLink{}); !p) return std::unexpected(p.error());
            if (auto p = shape_stack.push(sidx); !p) return std::unexpected(p.error());
        } else if (el == ProjElem::Properties && shape_stack.size() > 0) {
            const std::size_t sidx = shape_stack[shape_stack.size() - 1];
            auto& sh = out.shapes[sidx];
            uint32_t id = 0;
            if (!parse_strict_u32(attr_unqualified(*ev, "id"), id) || sh.id != 0) {
                return std::unexpected(InternalError::InvalidXml);
            }
            sh.id = id;
            Text nm = attr_unqualified(*ev, "name");
            if (!charge(nm.size())) return std::unexpected(InternalError::SecurityLimit);
            auto nc = copy_text(out.strings, nm);
            if (!nc) return std::unexpected(nc.error());
            sh.name = *nc;
        } else if (el == ProjElem::Paragraph && shape_stack.size() > 0) {
            if (!charge(sizeof(Text))) return std::unexpected(InternalError::SecurityLimit);
            const std::size_t sidx = shape_stack[shape_stack.size() - 1];
            const uint32_t bidx = static_cast<uint32_t>(para_bufs.size());
            if (auto p = para_bufs.push(String(env.memory, Budget::staging)); !p) return std::unexpected(p.error());
            if (auto p = para_next.push(UINT32_MAX); !p) return std::unexpected(p.error());
            auto& link = shape_links[sidx];
            if (link.tail == UINT32_MAX) {
                link.head = link.tail = bidx;
            } else {
                para_next[link.tail] = bidx;
                link.tail = bidx;
            }
            ++link.count;
        } else if (el == ProjElem::Break && shape_stack.size() > 0) {
            const std::size_t sidx = shape_stack[shape_stack.size() - 1];
            const uint32_t tail = shape_links[sidx].tail;
            if (tail != UINT32_MAX) {
                if (!para_bufs[tail].push('\n')) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
                if (!charge(1)) return std::unexpected(InternalError::SecurityLimit);
            }
        }
    }

    if (!saw_root || !has_tree) return std::unexpected(InternalError::InvalidXml);

    // Flatten paragraphs per shape into contiguous slice ranges in O(S + P).
    if (para_bufs.size() > 0) {
        if (auto r = out.paragraphs.reserve(para_bufs.size()); !r) return std::unexpected(r.error());
    }
    for (std::size_t si = 0; si < out.shapes.size(); ++si) {
        out.shapes[si].first_paragraph = static_cast<uint32_t>(out.paragraphs.size());
        const auto& link = shape_links[si];
        out.shapes[si].paragraph_count = link.count;
        for (uint32_t cur = link.head; cur != UINT32_MAX; cur = para_next[cur]) {
            const auto& sb = para_bufs[cur];
            auto tc = sb.size() > 0 ? copy_text(out.strings, Text{sb.data(), sb.size()}) : Expected<Text>{Text{}};
            if (!tc) return std::unexpected(tc.error());
            if (auto p = out.paragraphs.push(*tc); !p) return std::unexpected(p.error());
        }
    }
    return {};
}

struct SlideIndexEntry {
    uint32_t id{};
    Text uri;
};

} // namespace
} // namespace ox::deck_detail

namespace ox {
using namespace ox::deck_detail;

struct SlideReaderCursor::Impl {
    Environment& env;
    SlideReaderConfig cfg{};
    opc::StreamZipReader zip;
    SlabArena index_arena;
    Vec<SlideIndexEntry> slides;
    uint32_t cursor_{};
    uint32_t window_end_{};
    bool has_sticky_error_{};
    InternalError sticky_error_{InternalError::InvalidXml};

    String scratch_xml;
    String scratch_rels;
    String scratch_notes;
    SlabArena scratch_arena;
    SlideReaderPageData page;
    SlideReaderStatsData stats{};

    explicit Impl(Environment& e) noexcept
        : env(e),
          index_arena(e.memory, Budget::staging),
          slides(e.memory, Budget::staging),
          scratch_xml(e.memory, Budget::staging),
          scratch_rels(e.memory, Budget::staging),
          scratch_notes(e.memory, Budget::staging),
          scratch_arena(e.memory, Budget::staging),
          page(e) {}

    auto fail_sticky(InternalError err) noexcept -> Expected<void> {
        has_sticky_error_ = true;
        sticky_error_ = err;
        return std::unexpected(err);
    }
};

SlideReaderCursor::~SlideReaderCursor() { close(); }

void SlideReaderCursor::close() noexcept {
    if (!impl_) return;
    Environment* e = env_;
    impl_->zip.close();
    impl_->~Impl();
    e->memory.release(Budget::staging, impl_, sizeof(Impl));
    impl_ = nullptr;
    env_ = nullptr;
}

auto SlideReaderCursor::open(Environment& env, Text path, const SlideReaderConfig& cfg,
                             Cancel cancel) noexcept -> Expected<void> {
    close();
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (path.empty()) return std::unexpected(InternalError::InvalidArgument);

    auto raw = env.memory.allocate(Budget::staging, sizeof(Impl));
    if (!raw) return std::unexpected(raw.error());
    Impl* impl = new (*raw) Impl(env);
    env_ = &env;
    impl_ = impl;

    impl->cfg = cfg;
    if (!impl->cfg.max_zip_bytes) impl->cfg.max_zip_bytes = kDefaultMaxZipBytes;
    if (!impl->cfg.max_slide_index_bytes) impl->cfg.max_slide_index_bytes = kDefaultMaxIndexBytes;
    if (!impl->cfg.max_relationship_bytes) impl->cfg.max_relationship_bytes = kDefaultMaxRelBytes;
    if (!impl->cfg.max_slide_bytes) impl->cfg.max_slide_bytes = kDefaultMaxSlideBytes;
    if (!impl->cfg.max_notes_bytes) impl->cfg.max_notes_bytes = kDefaultMaxNotesBytes;

    if (auto r = impl->zip.open(env.memory, path, impl->cfg.max_zip_bytes, cancel); !r) {
        auto err = r.error();
        close();
        return std::unexpected(err);
    }

    auto read_rels = [&](Text owner_uri, Vec<StreamRel>& rels_out, SlabArena& arena) noexcept -> Expected<void> {
        auto ruri = rels_uri_for(arena, owner_uri);
        if (!ruri) return std::unexpected(ruri.error());
        Text entry = *ruri;
        if (entry.starts_with('/')) entry.remove_prefix(1);
        if (!impl->zip.has_entry(entry)) return std::unexpected(InternalError::Stale);
        impl->scratch_rels.clear();
        if (auto r = impl->zip.read_small_entry(entry, impl->cfg.max_relationship_bytes, impl->scratch_rels, cancel); !r) {
            return std::unexpected(r.error());
        }
        return parse_rels_xml(env, arena, Text{impl->scratch_rels.data(), impl->scratch_rels.size()}, rels_out, cancel);
    };

    // 1. Resolve root officeDocument relationship.
    SlabArena tmp_arena(env.memory, Budget::staging);
    Vec<StreamRel> root_rels(env.memory, Budget::staging);
    if (auto r = read_rels({}, root_rels, tmp_arena); !r) {
        auto err = r.error();
        close();
        return std::unexpected(err);
    }
    Text pres_uri{};
    for (std::size_t i = 0; i < root_rels.size(); ++i) {
        if (rel_kind_suffix(root_rels[i].type) != "officeDocument") continue;
        if (!pres_uri.empty()) {
            close();
            return std::unexpected(InternalError::InvalidXml);
        }
        auto resolved = resolve_internal_rel(tmp_arena, {}, root_rels[i].target, root_rels[i].external);
        if (!resolved) {
            auto err = resolved.error();
            close();
            return std::unexpected(err);
        }
        pres_uri = *resolved;
    }
    if (pres_uri.empty() || !impl->zip.has_entry(pres_uri)) {
        close();
        return std::unexpected(InternalError::Stale);
    }

    // 2. Read presentation .rels (optional if presentation has no slides).
    Vec<StreamRel> pres_rels(env.memory, Budget::staging);
    bool have_pres_rels = false;
    {
        auto r = read_rels(pres_uri, pres_rels, tmp_arena);
        if (r) have_pres_rels = true;
        else if (r.error() != InternalError::Stale) {
            auto err = r.error();
            close();
            return std::unexpected(err);
        }
    }

    const RelationshipIndex by_id(env.memory, pres_rels);

    // 3. Parse presentation.xml slide index (never touches slides, notes, or media).
    impl->scratch_xml.clear();
    if (auto r = impl->zip.read_small_entry(pres_uri, impl->cfg.max_slide_index_bytes, impl->scratch_xml, cancel); !r) {
        auto err = r.error();
        close();
        return std::unexpected(err);
    }
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, Text{impl->scratch_xml.data(), impl->scratch_xml.size()}, {.cancel = cancel}); !r) {
        auto err = r.error();
        close();
        return std::unexpected(err);
    }

    bool saw_root = false, has_list = false, in_list = false;
    uint64_t index_bytes = 0;
    Vec<uint32_t> seen_ids(env.memory, Budget::staging);
    for (;;) {
        auto ev = pull.next();
        if (!ev) {
            auto err = ev.error();
            close();
            return std::unexpected(err);
        }
        if (ev->kind == opc::Event::Kind::Finished) break;
        const bool is_pres = is_pres_ns(ev->ns());
        const bool is_start = (ev->kind == opc::Event::Kind::Start);
        if (is_start && ev->depth == 1) {
            if (!is_pres || ev->local() != "presentation") {
                close();
                return std::unexpected(InternalError::InvalidXml);
            }
            saw_root = true;
        }
        if (is_pres && ev->depth == 2 && ev->local() == "sldIdLst") {
            if (is_start) {
                if (has_list) { close(); return std::unexpected(InternalError::InvalidXml); }
                has_list = true;
                in_list = true;
            } else if (ev->kind == opc::Event::Kind::End) {
                in_list = false;
            }
        }
        if (!is_start || !in_list || !is_pres || ev->depth != 3 || ev->local() != "sldId") continue;
        if (!have_pres_rels) { close(); return std::unexpected(InternalError::Stale); }
        uint32_t sid = 0;
        if (!parse_strict_u32(attr_unqualified(*ev, "id"), sid) || sid < 256u || sid >= 0x80000000u) {
            close();
            return std::unexpected(InternalError::InvalidXml);
        }
        Text rid = attr_ns_local(*ev, kRelNs, kRelStrictNs, "id");
        const StreamRel* rel = by_id.find(rid);
        if (!rel || rel_kind_suffix(rel->type) != "slide") {
            close();
            return std::unexpected(InternalError::InvalidXml);
        }
        auto suri = resolve_internal_rel(impl->index_arena, pres_uri, rel->target, rel->external);
        if (!suri) {
            auto err = suri.error();
            close();
            return std::unexpected(err);
        }
        if (suri->size() + sizeof(SlideIndexEntry) > impl->cfg.max_slide_index_bytes - index_bytes) {
            close();
            return std::unexpected(InternalError::SecurityLimit);
        }
        index_bytes += suri->size() + sizeof(SlideIndexEntry);
        if ((impl->slides.size() + 1u) * 2u > seen_ids.size()) {
            const std::size_t next_cap = seen_ids.size() == 0 ? 64u : seen_ids.size() * 2u;
            Vec<uint32_t> next_table(env.memory, Budget::staging);
            if (!next_table.append_uninitialized(next_cap)) {
                close();
                return std::unexpected(InternalError::BudgetExceeded);
            }
            std::memset(next_table.data(), 0, next_cap * sizeof(uint32_t));
            const std::size_t mask = next_cap - 1u;
            for (std::size_t k = 0; k < impl->slides.size(); ++k) {
                std::size_t slot = static_cast<std::size_t>(impl->slides[k].id * 2654435761u) & mask;
                while (next_table[slot] != 0) slot = (slot + 1u) & mask;
                next_table[slot] = impl->slides[k].id;
            }
            seen_ids = std::move(next_table);
        }
        {
            const std::size_t mask = seen_ids.size() - 1u;
            std::size_t slot = static_cast<std::size_t>(sid * 2654435761u) & mask;
            while (seen_ids[slot] != 0) {
                if (seen_ids[slot] == sid) {
                    close();
                    return std::unexpected(InternalError::InvalidXml);
                }
                slot = (slot + 1u) & mask;
            }
            seen_ids[slot] = sid;
        }
        if (auto p = impl->slides.push({sid, *suri}); !p) {
            auto err = p.error();
            close();
            return std::unexpected(err);
        }
    }
    if (!saw_root) {
        close();
        return std::unexpected(InternalError::InvalidXml);
    }

    const uint32_t total = static_cast<uint32_t>(impl->slides.size());
    impl->cursor_ = impl->cfg.start_slide0 < total ? impl->cfg.start_slide0 : total;
    if (impl->cfg.max_slides > 0 && impl->cfg.max_slides < total - impl->cursor_) {
        impl->window_end_ = impl->cursor_ + impl->cfg.max_slides;
    } else {
        impl->window_end_ = total;
    }
    impl->stats.slides_total = total;
    impl->stats.zip_bytes = impl->zip.zip_bytes();
    impl->stats.uncompressed_bytes = impl->zip.uncompressed_bytes();
    impl->scratch_xml.clear();
    impl->scratch_rels.clear();
    return {};
}

auto SlideReaderCursor::skip(uint32_t count, uint32_t& out_skipped, Cancel cancel) noexcept -> Expected<void> {
    out_skipped = 0;
    if (!impl_) return std::unexpected(InternalError::Stale);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (impl_->has_sticky_error_) return std::unexpected(impl_->sticky_error_);
    const uint32_t avail = impl_->cursor_ < impl_->window_end_ ? impl_->window_end_ - impl_->cursor_ : 0u;
    const uint32_t n = count < avail ? count : avail;
    impl_->cursor_ += n;
    out_skipped = n;
    return {};
}

auto SlideReaderCursor::next(bool& has_slide, SlideReaderPageData*& out_page, Cancel cancel) noexcept -> Expected<void> {
    has_slide = false;
    out_page = nullptr;
    if (!impl_) return std::unexpected(InternalError::Stale);
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (impl_->has_sticky_error_) return std::unexpected(impl_->sticky_error_);
    if (impl_->cursor_ >= impl_->window_end_) return {};

    const uint32_t idx = impl_->cursor_;
    const auto entry = impl_->slides[idx];
    if (!impl_->zip.has_entry(entry.uri)) {
        return impl_->fail_sticky(InternalError::Stale);
    }

    impl_->scratch_xml.clear();
    auto read_res = impl_->zip.read_small_entry(entry.uri, impl_->cfg.max_slide_bytes, impl_->scratch_xml, cancel);
    if (!read_res) {
        if (read_res.error() == InternalError::Cancelled) return std::unexpected(read_res.error());
        return impl_->fail_sticky(read_res.error());
    }
    if (impl_->scratch_xml.size() > impl_->stats.peak_slide_bytes) {
        impl_->stats.peak_slide_bytes = impl_->scratch_xml.size();
    }

    auto proj = project_slide_xml(impl_->env,
                                  Text{impl_->scratch_xml.data(), impl_->scratch_xml.size()},
                                  idx, entry.id, entry.uri, impl_->cfg.max_slide_bytes,
                                  impl_->page, cancel);
    if (!proj) {
        if (proj.error() == InternalError::Cancelled) return std::unexpected(proj.error());
        return impl_->fail_sticky(proj.error());
    }

    if (impl_->cfg.include_notes) {
        impl_->scratch_arena.reset();
        auto ruri = rels_uri_for(impl_->scratch_arena, entry.uri);
        if (ruri) {
            Text rel_entry = *ruri;
            if (rel_entry.starts_with('/')) rel_entry.remove_prefix(1);
            if (impl_->zip.has_entry(rel_entry)) {
                impl_->scratch_rels.clear();
                auto rr = impl_->zip.read_small_entry(rel_entry, impl_->cfg.max_relationship_bytes,
                                                      impl_->scratch_rels, cancel);
                if (!rr) {
                    if (rr.error() == InternalError::Cancelled) return std::unexpected(rr.error());
                    return impl_->fail_sticky(rr.error());
                }
                Vec<StreamRel> srels(impl_->env.memory, Budget::staging);
                auto pr = parse_rels_xml(impl_->env, impl_->scratch_arena,
                                         Text{impl_->scratch_rels.data(), impl_->scratch_rels.size()}, srels, cancel);
                if (!pr) {
                    if (pr.error() == InternalError::Cancelled) return std::unexpected(pr.error());
                    return impl_->fail_sticky(pr.error());
                }
                for (std::size_t i = 0; i < srels.size(); ++i) {
                    if (rel_kind_suffix(srels[i].type) != "notesSlide") continue;
                    auto nuri = resolve_internal_rel(impl_->scratch_arena, entry.uri, srels[i].target, srels[i].external);
                    if (!nuri || !impl_->zip.has_entry(*nuri)) break;
                    impl_->scratch_notes.clear();
                    auto nr = impl_->zip.read_small_entry(*nuri, impl_->cfg.max_notes_bytes,
                                                          impl_->scratch_notes, cancel);
                    if (!nr) {
                        if (nr.error() == InternalError::Cancelled) return std::unexpected(nr.error());
                        return impl_->fail_sticky(nr.error());
                    }
                    auto nt = extract_notes_text(impl_->env,
                                                 Text{impl_->scratch_notes.data(), impl_->scratch_notes.size()},
                                                 impl_->page.strings, impl_->page.notes,
                                                 impl_->cfg.max_notes_bytes, cancel);
                    if (!nt) {
                        if (nt.error() == InternalError::Cancelled) return std::unexpected(nt.error());
                        return impl_->fail_sticky(nt.error());
                    }
                    break;
                }
            }
        }
    }

    impl_->cursor_ = idx + 1u;
    impl_->stats.slides_read += 1u;
    impl_->stats.shapes_read += impl_->page.shapes.size();
    impl_->stats.zip_bytes = impl_->zip.zip_bytes();
    impl_->stats.uncompressed_bytes = impl_->zip.uncompressed_bytes();
    has_slide = true;
    out_page = &impl_->page;
    return {};
}

auto SlideReaderCursor::stats() const noexcept -> SlideReaderStatsData {
    return impl_ ? impl_->stats : SlideReaderStatsData{};
}

auto Document::read_deck_slide(uint32_t slide_index0, bool include_notes,
                               SlideReaderPageData& out, Cancel token) const noexcept -> Expected<void> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    if (!packaged() || !parts_) return std::unexpected(InternalError::Stale);

    SlabArena arena(env.memory, Budget::staging);
    PresentationInfo info(env);
    Blob pres_xml;
    if (auto r = parse_presentation(env, arena, parts_, info, pres_xml, token); !r) return std::unexpected(r.error());
    if (slide_index0 >= info.slides.size()) return std::unexpected(InternalError::Stale);

    Text slide_uri = info.resolve_slide_uri(slide_index0);
    auto sidx = parts_->find(slide_uri);
    if (!sidx) return std::unexpected(InternalError::Stale);
    auto sblob = parts_->items[*sidx].materialize(parts_->store, token);
    if (!sblob) return std::unexpected(sblob.error());

    if (auto r = project_slide_xml(env, sblob->text(), slide_index0, info.slides[slide_index0].id,
                                   slide_uri, kDefaultMaxSlideBytes, out, token); !r) {
        return std::unexpected(r.error());
    }
    if (include_notes) {
        Vec<RelEntry> srels(env.memory, Budget::staging);
        if (auto r = parse_rels(env, arena, parts_, slide_uri, srels, token); r) {
            Text nuri = find_rel_target_by_suffix(srels, kNotesSlideRelSuffix);
            if (!nuri.empty()) {
                if (auto nidx = parts_->find(nuri)) {
                    if (auto nblob = parts_->items[*nidx].materialize(parts_->store, token); nblob) {
                        if (auto nt = extract_notes_text(env, nblob->text(), out.strings, out.notes,
                                                         kDefaultMaxNotesBytes, token); !nt) {
                            return std::unexpected(nt.error());
                        }
                    }
                }
            }
        }
    }
    return {};
}

} // namespace ox
#endif // OPENXML_ENABLE_DECK
