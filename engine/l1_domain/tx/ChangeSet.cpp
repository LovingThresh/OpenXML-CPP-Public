#include "PackageRoot.hpp"

namespace ox {
namespace {
auto dependency(const opc::Part& part) noexcept -> ChangeKind {
    const auto key = part.key.text();
    const auto type = part.type.text();
    if (key.ends_with(".rels") || type.ends_with(".relationships+xml")) return ChangeKind::Relationships;
    if (key.ends_with("/styles.xml") || type.ends_with(".styles+xml")) return ChangeKind::Styles;
    if (key.find("/theme/") != Text::npos || type.ends_with(".theme+xml")) return ChangeKind::Theme;
    if (key.starts_with("ppt/slidemasters/") || key.starts_with("ppt/slidelayouts/") ||
        type.ends_with(".slideMaster+xml") || type.ends_with(".slideLayout+xml")) return ChangeKind::Master;
    if (key == "word/numbering.xml" || type.ends_with(".numbering+xml")) return ChangeKind::Numbering;
    if (key == "word/settings.xml" || type.ends_with(".settings+xml")) return ChangeKind::Structure;
    if (key.find("/media/") != Text::npos || type.starts_with("image/")) return ChangeKind::Media;
    if (key == "ppt/presentation.xml" || key == "xl/workbook.xml") return ChangeKind::Structure;
    if (key == "word/document.xml" ||
        key.starts_with("word/header") || key.starts_with("word/footer") ||
        key == "word/footnotes.xml" || key == "word/endnotes.xml" || key == "word/comments.xml" ||
        key.starts_with("ppt/slides/") ||
        key.starts_with("ppt/diagrams/") ||
        type.ends_with(".diagramData+xml") ||
        type.ends_with(".diagramDrawing+xml") ||
        type.ends_with(".diagramLayout+xml") ||
        type.ends_with(".diagramColors+xml") ||
        type.ends_with(".diagramQuickStyle+xml") ||
        key.starts_with("xl/worksheets/") || key == "xl/sharedstrings.xml" ||
        key.starts_with("xl/pivottables/") || key.starts_with("xl/pivotcache/") ||
        type.ends_with(".pivotTable+xml") || type.ends_with(".pivotCacheDefinition+xml") ||
        type.ends_with(".pivotCacheRecords+xml")) return ChangeKind::Content;
    return ChangeKind::Unknown;
}

bool rgb(Text value) noexcept {
    return value.size() == 6 && value.find_first_not_of("0123456789abcdefABCDEF") == Text::npos;
}

// Narrow a raw replacement only when the exact differing byte range is
// inside a literal RGB attribute on a recognized element. Matching text,
// attribute spellings alone or a matching hash cannot prove locality.
auto local_color(BlobStore& store, const opc::Part& before, const opc::Part& after, Cancel token)
    noexcept -> Expected<bool> {
    const auto key = after.key.text();
    const bool word = key == "word/document.xml";
    if (!word && !key.starts_with("ppt/slides/")) return false;
    constexpr Text document_type = "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml";
    constexpr Text slide_type = "application/vnd.openxmlformats-officedocument.presentationml.slide+xml";
    if (after.type.text() != (word ? document_type : slide_type)) return false;
    if (before.plain_size() != after.plain_size() || after.plain_size() < 7) return false;
    auto current = after.materialize_unindexed(store, token);
    if (!current) return std::unexpected(current.error());
    const auto xml = current->text();
    // Every supported appearance-only change has a literal attribute on
    // one of these elements. Prefixes are immaterial to this negative test.
    if (xml.find("srgbClr") == Text::npos &&
        (!word || (xml.find("color") == Text::npos && xml.find("shd") == Text::npos))) return false;
    auto previous = before.materialize_unindexed(store, token);
    if (!previous) return std::unexpected(previous.error());
    const auto old = previous->text();
    const auto first = std::mismatch(xml.begin(), xml.end(), old.begin()).first;
    if (first == xml.end()) return false;
    const auto offset = static_cast<std::size_t>(first - xml.begin());
    const auto end = std::min(offset + 6, xml.size());
    if (xml.substr(end) != old.substr(end)) return false;
    std::size_t last = end - 1;
    while (last > offset && xml[last] == old[last]) --last;
    bool candidate = false;
    const std::size_t min_start = last >= 5 ? last - 5 : 0;
    const std::size_t max_start = std::min(offset, xml.size() - 7);
    for (std::size_t start = std::max<std::size_t>(1, min_start); start <= max_start; ++start) {
        const char quote = xml[start - 1];
        if ((quote == '"' || quote == '\'') && xml[start + 6] == quote &&
            rgb(xml.substr(start, 6)) && rgb(old.substr(start, 6))) {
            candidate = true;
            break;
        }
    }
    if (!candidate) return false;
    opc::XmlPull pull;
    if (auto r = pull.open(store.memory, xml, {.cancel=token}); !r) return std::unexpected(r.error());
    constexpr Text w = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
    constexpr Text w_strict = "http://purl.oclc.org/ooxml/wordprocessingml/main";
    constexpr Text a = "http://schemas.openxmlformats.org/drawingml/2006/main";
    constexpr Text a_strict = "http://purl.oclc.org/ooxml/drawingml/main";
    constexpr Text p = "http://schemas.openxmlformats.org/presentationml/2006/main";
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == opc::Event::Kind::Finished) return false;
        if (e->kind != opc::Event::Kind::Start) continue;
        const bool is_w = (e->ns() == w || e->ns() == w_strict);
        const bool is_a = (e->ns() == a || e->ns() == a_strict);
        if (e->depth == 1 && (word ? !is_w || e->local() != "document"
                                   : e->ns() != p || e->local() != "sld")) return false;
        if (e->bytes.data() > xml.data() + offset) return false;
        Text value;
        if (word && is_w && e->local() == "color") {
            value = e->attr(e->ns() == w_strict
                ? Text("http://purl.oclc.org/ooxml/wordprocessingml/main\x1fval")
                : Text("http://schemas.openxmlformats.org/wordprocessingml/2006/main\x1fval"));
        } else if (word && is_w && e->local() == "shd") {
            value = e->attr(e->ns() == w_strict
                ? Text("http://purl.oclc.org/ooxml/wordprocessingml/main\x1f" "fill")
                : Text("http://schemas.openxmlformats.org/wordprocessingml/2006/main\x1f" "fill"));
        } else if (is_a && e->local() == "srgbClr") {
            value = e->attr("val");
        }
        if (!rgb(value)) continue;
        // Decoded entities may refer to parser scratch instead of the input.
        for (std::size_t i = 0; i < value.size() && i <= offset; ++i) {
            if (value.data() + i != xml.data() + offset) continue;
            const auto start = offset - i;
            return rgb(old.substr(start, value.size())) &&
                   old.substr(start + value.size()) == xml.substr(start + value.size());
        }
    }
}
constexpr Text kPkgRelNs = "http://schemas.openxmlformats.org/package/2006/relationships";

bool ascii_ieq(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + 32);
        if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + 32);
        if (x != y) return false;
    }
    return true;
}

bool ends_with_ieq(Text s, Text suffix) noexcept {
    return s.size() >= suffix.size() && ascii_ieq(s.substr(s.size() - suffix.size()), suffix);
}

auto lower_copy(SlabArena& arena, Text s) noexcept -> Expected<Text> {
    if (s.empty()) return Text{};
    auto mem = arena.take(s.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = static_cast<char*>(*mem);
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        p[i] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
    }
    return Text{p, s.size()};
}

auto rels_key_for(SlabArena& arena, Text owner_key) noexcept -> Expected<Text> {
    auto slash = owner_key.rfind('/');
    Text dir = slash == Text::npos ? Text{} : owner_key.substr(0, slash + 1);
    Text base = slash == Text::npos ? owner_key : owner_key.substr(slash + 1);
    const std::size_t n = dir.size() + 6u + base.size() + 5u;
    auto mem = arena.take(n, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = static_cast<char*>(*mem);
    std::size_t off = 0;
    if (!dir.empty()) { std::memcpy(p + off, dir.data(), dir.size()); off += dir.size(); }
    std::memcpy(p + off, "_rels/", 6u); off += 6u;
    std::memcpy(p + off, base.data(), base.size()); off += base.size();
    std::memcpy(p + off, ".rels", 5u); off += 5u;
    return Text{p, off};
}

auto resolve_rel_key_lower(SlabArena& arena, Text owner_key, Text target) noexcept -> Expected<Text> {
    if (target.empty() || target.find('#') != Text::npos) return std::unexpected(InternalError::InvalidXml);
    char raw_buf[1024];
    std::size_t off = 0;
    if (target.starts_with('/')) {
        target.remove_prefix(1);
    } else {
        auto slash = owner_key.rfind('/');
        if (slash != Text::npos) {
            Text dir = owner_key.substr(0, slash + 1);
            if (dir.size() >= sizeof(raw_buf)) return std::unexpected(InternalError::InvalidArgument);
            std::memcpy(raw_buf, dir.data(), dir.size());
            off = dir.size();
        }
    }
    if (off + target.size() >= sizeof(raw_buf)) return std::unexpected(InternalError::InvalidArgument);
    std::memcpy(raw_buf + off, target.data(), target.size());
    off += target.size();
    Text segs[64]{};
    std::size_t seg_count = 0;
    Text rem{raw_buf, off};
    while (!rem.empty()) {
        const auto slash = rem.find('/');
        const Text seg = slash == Text::npos ? rem : rem.substr(0, slash);
        rem = slash == Text::npos ? Text{} : rem.substr(slash + 1);
        if (seg.empty() || seg == ".") continue;
        if (seg == "..") {
            if (seg_count == 0) return std::unexpected(InternalError::InvalidXml);
            --seg_count;
            continue;
        }
        if (seg_count >= 64) return std::unexpected(InternalError::InvalidArgument);
        segs[seg_count++] = seg;
    }
    if (seg_count == 0) return std::unexpected(InternalError::InvalidXml);
    char joined_buf[1024];
    std::size_t joff = 0;
    for (std::size_t i = 0; i < seg_count; ++i) {
        if (i > 0) {
            if (joff + 1 >= sizeof(joined_buf)) return std::unexpected(InternalError::InvalidArgument);
            joined_buf[joff++] = '/';
        }
        if (joff + segs[i].size() >= sizeof(joined_buf)) return std::unexpected(InternalError::InvalidArgument);
        std::memcpy(joined_buf + joff, segs[i].data(), segs[i].size());
        joff += segs[i].size();
    }
    char canon_buf[1024];
    auto c = opc::canonical(Text{joined_buf, joff}, canon_buf);
    if (!c) return std::unexpected(c.error());
    return lower_copy(arena, *c);
}

struct DeckRelDeps {
    Text layout_key{};
    Text master_key{};
    Text theme_key{};
    Text theme_override_key{};
};

auto scan_deck_rels(Environment& env, BlobStore& store, const PackageRoot& parts,
                    SlabArena& arena, Text owner_key, DeckRelDeps& out, Cancel token) noexcept -> Expected<bool> {
    out = {};
    auto rkey = rels_key_for(arena, owner_key);
    if (!rkey) return std::unexpected(rkey.error());
    auto ridx = parts.items.find_key(*rkey);
    if (!ridx) return false;
    auto blob = parts.items[*ridx].materialize_unindexed(store, token);
    if (!blob) return std::unexpected(blob.error());
    opc::XmlPull pull;
    if (auto r = pull.open(env.memory, blob->text(), {.cancel = token}); !r) return std::unexpected(r.error());
    for (;;) {
        auto ev = pull.next();
        if (!ev) return std::unexpected(ev.error());
        if (ev->kind == opc::Event::Kind::Finished) break;
        if (ev->kind != opc::Event::Kind::Start || ev->depth != 2 ||
            ev->ns() != kPkgRelNs || ev->local() != "Relationship") continue;
        if (ascii_ieq(ev->attr("TargetMode"), "External")) continue;
        Text ty = ev->attr("Type");
        Text tg = ev->attr("Target");
        if (ends_with_ieq(ty, "/slideLayout")) {
            auto k = resolve_rel_key_lower(arena, owner_key, tg);
            if (!k) return false;
            out.layout_key = *k;
        } else if (ends_with_ieq(ty, "/slideMaster")) {
            auto k = resolve_rel_key_lower(arena, owner_key, tg);
            if (!k) return false;
            out.master_key = *k;
        } else if (ends_with_ieq(ty, "/theme")) {
            auto k = resolve_rel_key_lower(arena, owner_key, tg);
            if (!k) return false;
            out.theme_key = *k;
        } else if (ends_with_ieq(ty, "/themeOverride")) {
            auto k = resolve_rel_key_lower(arena, owner_key, tg);
            if (!k) return false;
            out.theme_override_key = *k;
        }
    }
    return true;
}

auto compute_deck_dependency_closure(Environment& env, const PackageRoot& base_parts,
                                     PackageRoot& next_parts, Cancel token) noexcept -> Expected<bool> {
    if (base_parts.items.size() > next_parts.items.size()) return false;
    const std::size_t base_n = base_parts.items.size();
    const std::size_t part_count = next_parts.items.size();
    const bool has_appended = part_count > base_n;

    constexpr uint8_t kDirtyTheme        = 1u << 0;
    constexpr uint8_t kDirtyMaster       = 1u << 1;
    constexpr uint8_t kDirtyLayout       = 1u << 2;
    constexpr uint8_t kInvalidMaster     = 1u << 3;
    constexpr uint8_t kInvalidLayout     = 1u << 4;
    constexpr uint8_t kMasterReasonTheme = 1u << 5;
    constexpr uint8_t kLayoutReasonTheme = 1u << 6;
    constexpr uint8_t kAlreadyChanged    = 1u << 7;

    SlabArena arena(env.memory, Budget::staging);
    Vec<uint8_t> flags(env.memory, Budget::staging);
    if (part_count) {
        auto ptr = flags.append_uninitialized(part_count);
        if (!ptr) return std::unexpected(ptr.error());
        std::memset(*ptr, 0, part_count);
    }
    for (std::size_t i = 0; i < next_parts.changes.size(); ++i) {
        auto slot = next_parts.find(next_parts.changes[i].uri);
        if (!slot) return false;
        flags[*slot] |= kAlreadyChanged;
    }

    bool any_master_or_theme = false;
    for (std::size_t i = 0; i < part_count; ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = next_parts.items[i];
        const Text key = part.key.text();
        if (i >= base_n) {
            // Only pure-append PresentationML slide layout parts (.xml/.rels) narrow to PARTS.
            if (!key.starts_with("ppt/slidelayouts/")) return false;
            if (key.ends_with(".xml")) {
                any_master_or_theme = true;
                flags[i] |= kDirtyLayout;
            } else if (!key.ends_with(".rels")) {
                return false;
            }
            continue;
        }
        if (&part == &base_parts.items[i]) continue;
        if (part.generation == base_parts.items[i].generation) continue;
        if (has_appended) {
            if (key == "[content_types].xml") continue;
            if (key.starts_with("ppt/slidemasters/_rels/") && key.ends_with(".xml.rels")) continue;
        }
        if (!key.starts_with("ppt/")) return false;
        const auto kind = dependency(part);
        if (kind == ChangeKind::Theme) {
            any_master_or_theme = true;
            flags[i] |= kDirtyTheme;
        } else if (kind == ChangeKind::Master) {
            any_master_or_theme = true;
            flags[i] |= key.starts_with("ppt/slidemasters/") ? kDirtyMaster : kDirtyLayout;
        } else if (kind == ChangeKind::Appearance) {
            continue;
        } else {
            return false;
        }
    }
    if (!any_master_or_theme) return false;

    auto slot_flags = [&](Text key) noexcept -> uint8_t {
        if (key.empty()) return 0;
        auto idx = next_parts.items.find_key(key);
        return idx ? flags[*idx] : uint8_t{0};
    };

    // Build closure over masters, layouts, and slides; fail closed if any slide cannot resolve cleanly.
    for (std::size_t i = 0; i < part_count; ++i) {
        const auto& part = next_parts.items[i];
        const Text mk = part.key.text();
        if (!mk.starts_with("ppt/slidemasters/") || !mk.ends_with(".xml")) continue;
        bool is_dirty = (flags[i] & kDirtyMaster) != 0;
        bool from_theme = false;
        DeckRelDeps mdeps{};
        auto ok = scan_deck_rels(env, next_parts.store, next_parts, arena, mk, mdeps, token);
        if (!ok || !*ok) return false;
        if ((slot_flags(mdeps.theme_key) & kDirtyTheme) != 0) {
            is_dirty = true;
            from_theme = true;
        }
        if (is_dirty) {
            flags[i] |= kInvalidMaster;
            if (from_theme) flags[i] |= kMasterReasonTheme;
            if ((flags[i] & kAlreadyChanged) == 0) {
                if (auto r = next_parts.changes.push({part.name.text(), part.generation,
                                                      from_theme ? ChangeKind::Theme : ChangeKind::Master}); !r)
                    return std::unexpected(r.error());
                flags[i] |= kAlreadyChanged;
            }
        }
    }

    for (std::size_t i = 0; i < part_count; ++i) {
        const auto& part = next_parts.items[i];
        const Text lk = part.key.text();
        if (!lk.starts_with("ppt/slidelayouts/") || !lk.ends_with(".xml")) continue;
        DeckRelDeps ldeps{};
        auto ok = scan_deck_rels(env, next_parts.store, next_parts, arena, lk, ldeps, token);
        if (!ok || !*ok || ldeps.master_key.empty()) return false;
        const uint8_t mf = slot_flags(ldeps.master_key);
        bool is_dirty = (flags[i] & kDirtyLayout) != 0 || (mf & kInvalidMaster) != 0;
        bool from_theme = (mf & kMasterReasonTheme) != 0;
        if ((slot_flags(ldeps.theme_override_key) & kDirtyTheme) != 0) {
            is_dirty = true;
            from_theme = true;
        }
        if (is_dirty) {
            flags[i] |= kInvalidLayout;
            if (from_theme) flags[i] |= kLayoutReasonTheme;
            if ((flags[i] & kAlreadyChanged) == 0) {
                if (auto r = next_parts.changes.push({part.name.text(), part.generation,
                                                      from_theme ? ChangeKind::Theme : ChangeKind::Master}); !r)
                    return std::unexpected(r.error());
                flags[i] |= kAlreadyChanged;
            }
        }
    }

    for (std::size_t i = 0; i < part_count; ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = next_parts.items[i];
        const Text sk = part.key.text();
        if (!sk.starts_with("ppt/slides/") || !sk.ends_with(".xml")) continue;
        DeckRelDeps sdeps{};
        auto ok = scan_deck_rels(env, next_parts.store, next_parts, arena, sk, sdeps, token);
        if (!ok || !*ok || sdeps.layout_key.empty()) return false;
        const uint8_t lf = slot_flags(sdeps.layout_key);
        bool is_dirty = (lf & kInvalidLayout) != 0;
        bool from_theme = (lf & kLayoutReasonTheme) != 0;
        if ((slot_flags(sdeps.theme_override_key) & kDirtyTheme) != 0) {
            is_dirty = true;
            from_theme = true;
        }
        if (is_dirty && (flags[i] & kAlreadyChanged) == 0) {
            if (auto r = next_parts.changes.push({part.name.text(), part.generation,
                                                  from_theme ? ChangeKind::Theme : ChangeKind::Master}); !r)
                return std::unexpected(r.error());
            flags[i] |= kAlreadyChanged;
        }
    }
    return true;
}

} // namespace

auto Document::prepare_changes(const Document& base, Cancel token, bool track_history) noexcept -> Expected<void> {
    if (!parts_ || !base.parts_ || base.parts_->items.size() > parts_->items.size()) return {};
    auto& next = *parts_;
    const auto& original = base.parts_->items;
    const std::size_t base_n = original.size();
    // Preserve the one-revision window without sorting the package or
    // inflating unrelated entries under the writer gate. A warm digest is enough.
    bool remember_parts = !base.fragment &&
        (track_history || (base_n <= 64u && base.parts_->payload_bytes <= (2u << 20)));
    if (remember_parts) {
        std::lock_guard lock(base.parts_->self_sha_gate);
        if (base.parts_->has_self_canonical_sha256 && base.parts_->self_sha_revision == base.revision) {
            next.base_canonical_sha256 = base.parts_->self_canonical_sha256;
            next.has_base_canonical_sha256 = true;
            remember_parts = false;
        }
    }
    bool local = (next.items.size() == base_n);
    for (std::size_t i = 0; i < base_n; ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = next.items[i];
        if (&part == &original[i]) continue;
        if (part.key.text() != original[i].key.text()) {
            next.changes.clear();
            next.prior_digests.clear();
            next.has_base_canonical_sha256 = false;
            return {}; // unknown topology
        }
        if (part.generation == original[i].generation) continue;
        if (remember_parts) {
            auto digest = part_digest(env.blobs, original[i], token);
            if (!digest) return std::unexpected(digest.error());
            if (auto r = next.prior_digests.push({i, *digest}); !r) return r;
        }
        auto kind = dependency(part);
        if (kind == ChangeKind::Content) {
            auto color = local_color(env.blobs, original[i], part, token);
            if (!color) return std::unexpected(color.error());
            if (*color) kind = ChangeKind::Appearance;
        }
        if (kind != ChangeKind::Appearance) local = false;
        if (auto r = next.changes.push({part.name.text(), part.generation, kind}); !r) return r;
    }
    for (std::size_t i = base_n; i < next.items.size(); ++i) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& part = next.items[i];
        auto kind = dependency(part);
        if (auto r = next.changes.push({part.name.text(), part.generation, kind}); !r) return r;
    }
    // For untracked dependencies (including shared styles and relationships)
    // every unit must be reread. For PresentationML master/layout/theme edits
    // (including pure-append layout cloning), narrow to ChangeScope::Parts using
    // the exact slide->layout->master->theme closure.
    if (local && next.changes.size()) {
        next.scope = ChangeScope::Parts;
    } else if (next.changes.size()) {
        auto closed = compute_deck_dependency_closure(env, *base.parts_, next, token);
        if (!closed) return std::unexpected(closed.error());
        if (*closed) next.scope = ChangeScope::Parts;
    }
    next.base = base.revision;
    next.target = base.revision + 1;
    if (base.fragment) {
        auto digest = base.canonical_range_sha256({}, token);
        if (!digest) return std::unexpected(digest.error());
        next.base_canonical_sha256 = *digest;
        next.has_base_canonical_sha256 = true;
    } else if (remember_parts) {
        next.base_count = base_n;
    }
    return {};
}
} // namespace ox
