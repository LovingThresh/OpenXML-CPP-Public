#include "PartWorkers.hpp"
#include "XmlText.hpp"
#include "ox/Pattern.hpp"
#include "openxml/internal/Sha256.hpp"
#include <openxml/compat/Charconv.hpp>
#include <atomic>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <thread>

namespace ox::opc {
namespace {
enum class RuleKind : unsigned char {
    Any, Boolean, Signed, Unsigned, Byte, ShortSigned, ShortUnsigned, Long, ULong, Real, Enum, Pattern, Single, Repeated
};
struct Rule {
    const char* element;
    const char* member;
    RuleKind kind;
    bool required;
    const char* facets;
    unsigned char position;
};
constexpr Rule rules[] = {
#include <StreamSchema.inc>
};
enum Code : uint32_t { MissingAttribute = 1, BadValue, MissingChild, DuplicateChild, OutOfOrder, BadRoot };
using Digest = std::array<uint32_t,8>;
struct Key {
    Digest path;
    uint32_t code;
    auto operator<=>(const Key&) const = default;
};
static_assert(sizeof(Key) == 36 && std::is_trivially_copyable_v<Key>);

inline auto hash_text(Text s) noexcept -> uint64_t {
    uint64_t h = 0x9e3779b97f4a7c15ULL ^ (uint64_t(s.size()) * 0xbf58476d1ce4e5b9ULL);
    const char* p = s.data();
    std::size_t n = s.size();
    while (n >= 8) {
        uint64_t w;
        std::memcpy(&w, p, 8);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
        p += 8;
        n -= 8;
    }
    if (n) {
        uint64_t w = 0;
        std::memcpy(&w, p, n);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
    }
    return h ? h : 1u;
}

struct FastRule {
    Text member{};
    uint64_t member_hash{};
    const Rule* raw{};
    uint16_t pattern_idx = UINT16_MAX;
};

struct ElementEntry {
    Text element{};
    uint64_t hash{};
    uint16_t attr_begin{};
    uint16_t attr_end{};
    uint16_t child_begin{};
    uint16_t child_end{};
    bool has_required_attr{};
    bool has_required_child{};
};

struct CompiledPattern {
    Text source{};
    ox::Pattern pattern{};
};

struct RuleIndex {
    static constexpr std::size_t kTotalRules = std::size(rules);
    static constexpr std::size_t kTableSize = std::bit_ceil(kTotalRules * 2u);
    static constexpr std::size_t kMaxPatterns = 64;
    std::array<FastRule, kTotalRules> ordered_rules{};
    std::array<ElementEntry, kTotalRules> entries{};
    std::array<uint16_t, kTableSize> table{}; // one-based index into entries, 0 = empty
    struct AttrSlot { uint16_t elem_idx; uint16_t rule_idx; };
    std::array<AttrSlot, kTableSize> attr_table{}; // rule_idx is one-based
    std::array<CompiledPattern, kMaxPatterns> patterns{};
    std::size_t entry_count = 0;
    std::size_t pattern_count = 0;

    static constexpr auto attr_slot_hash(uint16_t elem_idx, uint64_t member_hash) noexcept -> std::size_t {
        uint64_t h = member_hash ^ (uint64_t(elem_idx + 1u) * 0x9e3779b97f4a7c15ULL);
        h ^= h >> 30;
        return static_cast<std::size_t>(h) & (kTableSize - 1u);
    }

    auto register_pattern(Text expr) noexcept -> uint16_t {
        for (std::size_t p = 0; p < pattern_count; ++p) {
            if (patterns[p].source == expr) return static_cast<uint16_t>(p);
        }
        if (pattern_count >= kMaxPatterns) return UINT16_MAX;
        if (auto compiled = ox::Pattern::compile(expr); compiled) {
            const auto idx = static_cast<uint16_t>(pattern_count);
            patterns[pattern_count].source = expr;
            patterns[pattern_count].pattern = std::move(*compiled);
            ++pattern_count;
            return idx;
        }
        return UINT16_MAX;
    }

    RuleIndex() noexcept {
        std::size_t rpos = 0;
        std::size_t i = 0;
        while (i < kTotalRules) {
            const Text elem(rules[i].element);
            std::size_t j = i;
            while (j < kTotalRules && Text(rules[j].element) == elem) ++j;
            ElementEntry e{};
            e.element = elem;
            e.hash = hash_text(elem);
            e.attr_begin = static_cast<uint16_t>(rpos);
            for (std::size_t k = i; k < j; ++k) {
                if (rules[k].kind < RuleKind::Single) {
                    const Text m(rules[k].member);
                    uint16_t pidx = UINT16_MAX;
                    if (rules[k].kind == RuleKind::Pattern) pidx = register_pattern(rules[k].facets);
                    ordered_rules[rpos++] = FastRule{m, hash_text(m), &rules[k], pidx};
                    if (rules[k].required) e.has_required_attr = true;
                }
            }
            e.attr_end = static_cast<uint16_t>(rpos);
            e.child_begin = static_cast<uint16_t>(rpos);
            for (std::size_t k = i; k < j; ++k) {
                if (rules[k].kind >= RuleKind::Single) {
                    const Text m(rules[k].member);
                    ordered_rules[rpos++] = FastRule{m, hash_text(m), &rules[k]};
                    if (rules[k].required) e.has_required_child = true;
                }
            }
            e.child_end = static_cast<uint16_t>(rpos);
            const std::size_t idx = entry_count++;
            entries[idx] = e;
            for (std::size_t r = e.attr_begin; r < e.attr_end; ++r) {
                std::size_t as = attr_slot_hash(static_cast<uint16_t>(idx), ordered_rules[r].member_hash);
                while (attr_table[as].rule_idx) as = (as + 1u) & (kTableSize - 1u);
                attr_table[as] = {static_cast<uint16_t>(idx), static_cast<uint16_t>(r + 1u)};
            }
            std::size_t slot = static_cast<std::size_t>(e.hash) & (kTableSize - 1u);
            while (table[slot]) slot = (slot + 1u) & (kTableSize - 1u);
            table[slot] = static_cast<uint16_t>(idx + 1u);
            i = j;
        }
    }

    auto find_attr(const ElementEntry& e, Text member, uint64_t member_hash) const noexcept -> const FastRule* {
        const auto elem_idx = static_cast<uint16_t>(&e - entries.data());
        std::size_t slot = attr_slot_hash(elem_idx, member_hash);
        for (;;) {
            const auto& entry = attr_table[slot];
            if (!entry.rule_idx) return nullptr;
            if (entry.elem_idx == elem_idx) {
                const auto& rule = ordered_rules[entry.rule_idx - 1u];
                if (rule.member_hash == member_hash && rule.member == member) return &rule;
            }
            slot = (slot + 1u) & (kTableSize - 1u);
        }
    }

    auto find(Text name, uint64_t h) const noexcept -> const ElementEntry* {
        std::size_t slot = static_cast<std::size_t>(h) & (kTableSize - 1u);
        for (;;) {
            const uint16_t one_based = table[slot];
            if (!one_based) return nullptr;
            const auto& e = entries[one_based - 1u];
            if (e.hash == h && e.element == name) return &e;
            slot = (slot + 1u) & (kTableSize - 1u);
        }
    }
};

auto rule_index() noexcept -> const RuleIndex& {
    static const RuleIndex idx;
    return idx;
}

template<class T> bool number(Text value) noexcept {
    if (value.starts_with('+')) value.remove_prefix(1);
    if (value.empty()) return false;
    T v{};
    auto [end, err] = openxml::numeric::from_chars(value.data(), value.data()+value.size(), v);
    if (err != std::errc{} || end != value.data()+value.size()) return false;
    if constexpr (std::is_floating_point_v<T>) return std::isfinite(v);
    return true;
}
auto valid(const RuleIndex& idx, const FastRule& fast, Text v, EnvAllocator& alloc, Cancel cancel) noexcept -> Expected<bool> {
    using enum RuleKind;
    const Rule& rule = *fast.raw;
    switch (rule.kind) {
    case Boolean: return v == "1" || v == "0" || v == "true" || v == "false";
    case Signed: return number<int32_t>(v);
    case Unsigned: return number<uint32_t>(v);
    case Long: return number<int64_t>(v);
    case ULong: return number<uint64_t>(v);
    case Byte: return number<uint8_t>(v);
    case ShortSigned: return number<int16_t>(v);
    case ShortUnsigned: return number<uint16_t>(v);
    case Real: return number<double>(v);
    case Enum: {
        Text options = rule.facets;
        for (;;) {
            auto end = options.find('|');
            if (v == options.substr(0, end)) return true;
            if (end == Text::npos) return false;
            options.remove_prefix(end+1);
        }
    }
    case Pattern: {
        if (fast.pattern_idx >= idx.pattern_count) return true;
        PatternLimits lim{};
        lim.cancel = cancel;
        return idx.patterns[fast.pattern_idx].pattern.full_match(v, lim, &alloc, Budget::decompress);
    }
    default: return true;
    }
}

inline Text transitional(Text name, char (&buffer)[512]) noexcept {
    if (name.size() < 28 || name[7] != 'p') return name;
    constexpr Text strict = "http://purl.oclc.org/ooxml/";
    if (!name.starts_with(strict)) return name;
    auto rest = name.substr(strict.size());
    constexpr Text base = "http://schemas.openxmlformats.org/";
    auto split = rest.find("/main\x1f");
    if (split == Text::npos || name.size() > 450) return name;
    auto group = rest.substr(0, split);
    constexpr Text middle = "/2006/main";
    auto dest = buffer;
    for (Text piece : {base, group, middle, rest.substr(split+5)}) {
        std::memcpy(dest, piece.data(), piece.size());
        dest += piece.size();
    }
    return {buffer, static_cast<std::size_t>(dest-buffer)};
}
struct FrameState {
    uint64_t seen{};
    unsigned last{};
    uint16_t last_child_rule{};
    bool has_last_child_rule{};
};
auto digest(const Digest& parent, Text name, uint32_t ordinal) noexcept -> Digest {
    openxml::internal::Sha256Hasher hash;
    hash.Update(std::as_bytes(std::span(parent)));
    hash.Update(std::as_bytes(std::span(&ordinal, 1)));
    hash.Update(std::as_bytes(std::span(name)));
    return hash.Finalize();
}

auto parse_hex_paraid(Text s) noexcept -> uint32_t {
    if (s.size() != 8) return 0;
    uint32_t v = 0;
    for (char c : s) {
        v <<= 4;
        if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(10 + (c - 'a'));
        else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(10 + (c - 'A'));
        else return 0;
    }
    return v;
}

// Compute the XPath fingerprint lazily so valid documents pay zero SHA-256
// calls. No prefix spelling or report capacity ever enters the key.
auto inspect_text(EnvAllocator& alloc, Text uri, Text xml, Cancel cancel, Vec<Key>& keys,
                  WordParaIndexHeader* wp_hdr = nullptr, Vec<WordParaSpan>* wp_spans = nullptr) noexcept -> Expected<void> {
    const auto& idx = rule_index();
    const bool is_word_doc = (uri == "word/document.xml");
    const bool is_styles_part = (uri == "xl/styles.xml" || uri.ends_with("/styles.xml"));
    static constexpr Text kWord14Ns = "http://schemas.microsoft.com/office/word/2010/wordml";
    static constexpr Text kIdentityNs = "urn:openxml:v4:word:paragraph-identity";
    static constexpr Text kMcNsUri = "http://schemas.openxmlformats.org/markup-compatibility/2006";
    const bool track_wp = (wp_hdr != nullptr && wp_spans != nullptr && xml.size() <= UINT32_MAX);

    struct InspectCtx {
        EnvAllocator& alloc;
        const RuleIndex& idx;
        Text uri;
        Text xml;
        Cancel cancel;
        Vec<Key>& keys;
        WordParaIndexHeader* wp_hdr;
        Vec<WordParaSpan>* wp_spans;
        bool is_word_doc;
        bool is_styles_part;
        bool track_wp;
        enum class StyleSec : uint8_t { None, Fonts, Fills, Borders, CellStyleXfs, CellXfs, CellStyles };
        StyleSec style_sec = StyleSec::None;
        bool style_has_fonts = false;
        bool style_has_fills = false;
        bool style_has_borders = false;
        uint32_t style_fonts = 0;
        uint32_t style_fills = 0;
        uint32_t style_borders = 0;
        uint32_t style_cell_style_xfs = 0;
        bool has_base = false;
        Digest base{};
        Digest path_digests[257]{};
        std::size_t valid_depth = 0;
        bool word_root_is_strict = false;
        bool word_root_is_transitional = false;
        FrameState frame_states[257]{};
        uint32_t wp_body_depth = 0;
        uint32_t wp_locked_depth = 0;
        uint32_t wp_iso_stack[16]{};
        uint32_t wp_fld_stack[16]{};
        uint32_t wp_iso_top = 0;
        uint32_t wp_field_depth = 0;
        uint32_t wp_ppr_depth = 0;
        uint32_t wp_open_p_idx[16]{};
        uint32_t wp_open_p_depth[16]{};
        uint32_t wp_p_top = 0;

        auto ancestor_name(const InspectAncestor& anc, const String& pool, const String& overflow,
                           char (&buf)[512]) const noexcept -> Text {
            if (anc.entry) return static_cast<const ElementEntry*>(anc.entry)->element;
            const Text raw = anc.pooled ? Text(pool.data() + anc.name_off, anc.name_len)
                                        : Text(overflow.data() + anc.name_off, anc.name_len);
            return transitional(raw, buf);
        }

        auto compute_path(const InspectAncestor* stack, std::size_t frame_idx,
                          const String& pool, const String& overflow) noexcept -> Digest {
            if (!has_base) {
                base = digest({}, uri, 0);
                has_base = true;
            }
            char buf[512];
            while (valid_depth <= frame_idx) {
                const Digest& prev = (valid_depth == 0) ? base : path_digests[valid_depth - 1];
                path_digests[valid_depth] = digest(
                    prev, ancestor_name(stack[valid_depth], pool, overflow, buf), stack[valid_depth].ordinal);
                ++valid_depth;
            }
            return path_digests[frame_idx];
        }

        auto issue(const InspectAncestor* stack, std::size_t frame_idx,
                   const String& pool, const String& overflow, Text field, Code code) noexcept -> bool {
            return keys.push({digest(compute_path(stack, frame_idx, pool, overflow), field, 0), code}).has_value();
        }
    };

    InspectCtx ctx{alloc, idx, uri, xml, cancel, keys, wp_hdr, wp_spans, is_word_doc, is_styles_part, track_wp};
    if (track_wp) {
        *wp_hdr = WordParaIndexHeader{};
        wp_hdr->magic = kWordParaIndexMagic;
        wp_hdr->xml_size = static_cast<uint32_t>(xml.size());
    }

    InspectCallbacks cb{};
    cb.ctx = &ctx;
    cb.classify = [](void* raw_ctx, Text expanded_name, const void** out_entry) noexcept -> std::uint8_t {
        auto& c = *static_cast<InspectCtx*>(raw_ctx);
        char canonical_name[512];
        const Text name = transitional(expanded_name, canonical_name);
        const ElementEntry* entry = c.idx.find(name, hash_text(name));
        *out_entry = entry;
        if (!entry) return 0;
        std::uint8_t flags = 0;
        if (entry->attr_begin != entry->attr_end) flags |= kInspectHasAttrs;
        if (entry->has_required_attr) flags |= kInspectHasReqAttr;
        if (entry->has_required_child) flags |= kInspectHasReqChild;
        if (entry->child_begin != entry->child_end) flags |= kInspectHasChildRules;
        return flags;
    };
    cb.on_start = [](void* raw_ctx, const Event& e, const void* raw_entry,
                     const InspectAncestor* stack, std::size_t depth,
                     const String& pool, const String& overflow,
                     Text (*lookup_ns)(void*, Text) noexcept, void* pull_ctx) noexcept -> Expected<void> {
        auto& c = *static_cast<InspectCtx*>(raw_ctx);
        const std::size_t cur_idx = depth - 1;
        if (c.valid_depth > cur_idx) c.valid_depth = cur_idx;
        const auto* entry = static_cast<const ElementEntry*>(raw_entry);
        c.frame_states[cur_idx] = FrameState{};

        if (c.is_styles_part && (e.ns() == sheet_ns || e.ns() == strict_sheet)) {
            const Text loc = e.local();
            if (depth == 2) {
                if (loc == "fonts") { c.style_sec = InspectCtx::StyleSec::Fonts; c.style_has_fonts = true; }
                else if (loc == "fills") { c.style_sec = InspectCtx::StyleSec::Fills; c.style_has_fills = true; }
                else if (loc == "borders") { c.style_sec = InspectCtx::StyleSec::Borders; c.style_has_borders = true; }
                else if (loc == "cellStyleXfs") c.style_sec = InspectCtx::StyleSec::CellStyleXfs;
                else if (loc == "cellXfs") c.style_sec = InspectCtx::StyleSec::CellXfs;
                else if (loc == "cellStyles") c.style_sec = InspectCtx::StyleSec::CellStyles;
                else c.style_sec = InspectCtx::StyleSec::None;
            } else if (depth == 3) {
                switch (c.style_sec) {
                case InspectCtx::StyleSec::Fonts:
                    if (loc == "font") ++c.style_fonts;
                    break;
                case InspectCtx::StyleSec::Fills:
                    if (loc == "fill") ++c.style_fills;
                    break;
                case InspectCtx::StyleSec::Borders:
                    if (loc == "border") ++c.style_borders;
                    break;
                case InspectCtx::StyleSec::CellStyleXfs:
                    if (loc == "xf") ++c.style_cell_style_xfs;
                    break;
                case InspectCtx::StyleSec::CellXfs:
                    if (loc == "xf") {
                        for (auto [field, value] : e.attributes) {
                            if (field.find('\x1f') != Text::npos) continue;
                            uint32_t v = 0;
                            if (value.empty()) continue;
                            auto [end, err] = openxml::numeric::from_chars(value.data(), value.data() + value.size(), v);
                            if (err != std::errc{} || end != value.data() + value.size()) continue;
                            if (field == "xfId") {
                                if (v >= c.style_cell_style_xfs &&
                                    !c.issue(stack, cur_idx, pool, overflow, "xfId", BadValue)) return exceeded;
                            } else if (field == "fontId") {
                                if (c.style_has_fonts && v >= c.style_fonts &&
                                    !c.issue(stack, cur_idx, pool, overflow, "fontId", BadValue)) return exceeded;
                            } else if (field == "fillId") {
                                if (c.style_has_fills && v >= c.style_fills &&
                                    !c.issue(stack, cur_idx, pool, overflow, "fillId", BadValue)) return exceeded;
                            } else if (field == "borderId") {
                                if (c.style_has_borders && v >= c.style_borders &&
                                    !c.issue(stack, cur_idx, pool, overflow, "borderId", BadValue)) return exceeded;
                            }
                        }
                    }
                    break;
                case InspectCtx::StyleSec::CellStyles:
                    if (loc == "cellStyle") {
                        for (auto [field, value] : e.attributes) {
                            if (field != "xfId") continue;
                            uint32_t v = 0;
                            if (value.empty()) break;
                            auto [end, err] = openxml::numeric::from_chars(value.data(), value.data() + value.size(), v);
                            if (err == std::errc{} && end == value.data() + value.size() &&
                                v >= c.style_cell_style_xfs &&
                                !c.issue(stack, cur_idx, pool, overflow, "xfId", BadValue)) return exceeded;
                            break;
                        }
                    }
                    break;
                default:
                    break;
                }
            }
        }

        if (c.track_wp) {
            const uint32_t d = static_cast<uint32_t>(depth);
            const auto pos = static_cast<uint32_t>(e.bytes.data() - c.xml.data());
            const auto open_end = pos + static_cast<uint32_t>(e.bytes.size());
            const Text ns = e.ns();
            const Text loc = e.local();
            const bool is_w = (ns == word_ns || ns == strict_word);
            if (d == 1) {
                const bool self_close = e.bytes.size() >= 2 && e.bytes[e.bytes.size() - 2] == '/';
                if (!is_w || loc != "document" || self_close) {
                    c.wp_hdr->flags |= kWpIncomplete;
                } else {
                    Text q = e.bytes.substr(1);
                    q = q.substr(0, q.find_first_of(" \r\n\t/>"));
                    c.wp_hdr->root_begin = pos;
                    c.wp_hdr->root_open = open_end;
                    c.wp_hdr->root_tag_len = static_cast<uint32_t>(q.size());
                }
            } else if (d == 2 && is_w && loc == "body") {
                const bool self_close = e.bytes.size() >= 2 && e.bytes[e.bytes.size() - 2] == '/';
                if (self_close) {
                    c.wp_hdr->flags |= kWpIncomplete;
                } else {
                    Text q = e.bytes.substr(1);
                    q = q.substr(0, q.find_first_of(" \r\n\t/>"));
                    c.wp_hdr->body_begin = pos;
                    c.wp_hdr->body_open = open_end;
                    c.wp_hdr->body_tag_len = static_cast<uint32_t>(q.size());
                    c.wp_body_depth = d;
                    for (auto [ak, av] : e.attributes) {
                        auto sep = ak.rfind('\x1f');
                        if (sep != Text::npos && ak.substr(0, sep) == kIdentityNs && ak.substr(sep + 1) == "retired") {
                            c.wp_hdr->flags |= kWpHasRetiredIds;
                            break;
                        }
                    }
                }
            }
            if (ns == kMcNsUri && loc == "Choice") c.wp_hdr->flags |= kWpHasChoice;
            if (is_w) {
                if (loc == "tbl") c.wp_hdr->flags |= kWpHasTables;
                else if (loc == "pPr" && !c.wp_ppr_depth) c.wp_ppr_depth = d;
                else if (loc == "sectPr" && c.wp_ppr_depth) c.wp_hdr->flags |= kWpHasSectPr;
                else if ((loc == "sdt" || loc == "ins") && !c.wp_locked_depth) c.wp_locked_depth = d;
                else if (loc == "txbxContent" || loc == "del" || loc == "moveFrom" ||
                         loc == "footnote" || loc == "endnote" || loc == "comment") {
                    if (c.wp_iso_top < 16) {
                        c.wp_fld_stack[c.wp_iso_top] = c.wp_field_depth;
                        c.wp_iso_stack[c.wp_iso_top++] = d;
                        c.wp_field_depth = 0;
                    } else {
                        c.wp_hdr->flags |= kWpIncomplete;
                    }
                } else if (loc == "fldChar") {
                    for (auto [ak, av] : e.attributes) {
                        auto sep = ak.rfind('\x1f');
                        if (sep != Text::npos && (ak.substr(0, sep) == word_ns || ak.substr(0, sep) == strict_word) &&
                            ak.substr(sep + 1) == "fldCharType") {
                            if (av == "begin") ++c.wp_field_depth;
                            else if (av == "end" && c.wp_field_depth) --c.wp_field_depth;
                            break;
                        }
                    }
                } else if (loc == "p") {
                    if (c.wp_p_top >= 16) {
                        c.wp_hdr->flags |= kWpIncomplete;
                    } else {
                        WordParaSpan sp{};
                        sp.begin = pos;
                        sp.open = open_end;
                        if (c.wp_body_depth && d == c.wp_body_depth + 1) {
                            sp.flags |= kSpanDirectBody;
                            ++c.wp_hdr->direct_body_count;
                        }
                        if (c.wp_locked_depth || c.wp_field_depth) sp.flags |= kSpanLocked;
                        if (c.wp_iso_top > 0) sp.flags |= kSpanIsolated;
                        for (auto [ak, av] : e.attributes) {
                            auto sep = ak.rfind('\x1f');
                            if (sep != Text::npos && ak.substr(0, sep) == kWord14Ns && ak.substr(sep + 1) == "paraId") {
                                if (!av.empty()) {
                                    sp.flags |= kSpanHasNativeId;
                                    sp.para_id = parse_hex_paraid(av);
                                }
                                break;
                            }
                        }
                        const uint32_t pidx = static_cast<uint32_t>(c.wp_spans->size());
                        if (!c.wp_spans->push(sp)) {
                            c.wp_hdr->flags |= kWpIncomplete;
                        } else {
                            c.wp_open_p_idx[c.wp_p_top] = pidx;
                            c.wp_open_p_depth[c.wp_p_top++] = d;
                        }
                    }
                }
            }
        }

        if (!e.attributes.empty()) {
            auto is_xml_ws = [](char ch) noexcept {
                return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
            };
            const bool is_choice = (e.ns() == kMcNsUri && e.local() == "Choice");
            for (auto [field, value] : e.attributes) {
                if (!is_choice && (field.size() <= kMcNsUri.size() || field[kMcNsUri.size()] != '\x1f')) continue;
                bool check_list = false;
                bool check_qnames = false;
                const auto sep = field.rfind('\x1f');
                if (sep != Text::npos && field.substr(0, sep) == kMcNsUri) {
                    const Text local = field.substr(sep + 1);
                    if (local == "Ignorable" || local == "MustUnderstand") check_list = true;
                    else if (local == "ProcessContent") check_qnames = true;
                } else if (is_choice && sep == Text::npos && field == "Requires") {
                    check_list = true;
                }
                if (!check_list && !check_qnames) continue;
                bool bad = false;
                std::size_t p = 0;
                while (p < value.size()) {
                    while (p < value.size() && is_xml_ws(value[p])) ++p;
                    if (p >= value.size()) break;
                    const std::size_t start = p;
                    while (p < value.size() && !is_xml_ws(value[p])) ++p;
                    const Text tok = value.substr(start, p - start);
                    if (check_list) {
                        if (lookup_ns(pull_ctx, tok).empty()) { bad = true; break; }
                    } else {
                        const auto colon = tok.find(':');
                        if (colon == Text::npos || colon == 0 || colon + 1 >= tok.size() ||
                            tok.find(':', colon + 1) != Text::npos ||
                            lookup_ns(pull_ctx, tok.substr(0, colon)).empty()) {
                            bad = true;
                            break;
                        }
                    }
                }
                if (bad && !c.issue(stack, cur_idx, pool, overflow, field, BadValue)) return exceeded;
            }
        }

        if (cur_idx > 0) {
            if (c.is_word_doc) [[unlikely]] {
                const Text elem_ns = e.ns();
                if ((c.word_root_is_strict && elem_ns == word_ns) ||
                    (c.word_root_is_transitional && elem_ns == strict_word)) {
                    if (!c.issue(stack, cur_idx, pool, overflow, {}, BadValue)) return exceeded;
                }
            }
            const auto* parent_entry = static_cast<const ElementEntry*>(stack[cur_idx - 1].entry);
            if (parent_entry && parent_entry->child_begin != parent_entry->child_end) {
                char canonical_name[512];
                const Text name = entry ? entry->element : transitional(e.name, canonical_name);
                const uint64_t name_hash = entry ? entry->hash : hash_text(name);
                auto& pstate = c.frame_states[cur_idx - 1];
                const FastRule* matched = nullptr;
                if (pstate.has_last_child_rule) {
                    const auto& cached = c.idx.ordered_rules[pstate.last_child_rule];
                    if (cached.member_hash == name_hash && cached.member == name) matched = &cached;
                }
                if (!matched) {
                    for (unsigned ridx = parent_entry->child_begin; ridx < parent_entry->child_end; ++ridx) {
                        const auto& rule = c.idx.ordered_rules[ridx];
                        if (rule.member_hash != name_hash || rule.member != name) continue;
                        pstate.last_child_rule = static_cast<uint16_t>(ridx);
                        pstate.has_last_child_rule = true;
                        matched = &rule;
                        break;
                    }
                }
                if (matched) {
                    const auto bit = UINT64_C(1) << matched->raw->position;
                    if (matched->raw->kind == RuleKind::Single && (pstate.seen & bit)) {
                        if (!c.issue(stack, cur_idx - 1, pool, overflow, matched->member, DuplicateChild)) return exceeded;
                    }
                    if (matched->raw->position < pstate.last &&
                        !c.issue(stack, cur_idx, pool, overflow, {}, OutOfOrder)) return exceeded;
                    pstate.seen |= bit;
                    pstate.last = std::max<unsigned>(pstate.last, matched->raw->position);
                }
            }
        } else {
            bool wrong = (c.is_word_doc && (e.local() != "document" ||
                            (e.ns() != word_ns && e.ns() != strict_word))) ||
                         (c.uri == "xl/workbook.xml" && (e.local() != "workbook" ||
                            (e.ns() != sheet_ns && e.ns() != strict_sheet))) ||
                         (c.uri == "ppt/presentation.xml" && (e.local() != "presentation" ||
                            (e.ns() != "http://schemas.openxmlformats.org/presentationml/2006/main" &&
                             e.ns() != "http://purl.oclc.org/ooxml/presentationml/main")));
            if (wrong && !c.issue(stack, 0, pool, overflow, {}, BadRoot)) return exceeded;
            if (!wrong && c.is_word_doc) {
                const Text root_ns = e.ns();
                const Text conf = e.attr("conformance");
                if (root_ns == strict_word) {
                    c.word_root_is_strict = true;
                    if (conf == "transitional" && !c.issue(stack, 0, pool, overflow, "conformance", BadValue)) return exceeded;
                } else if (root_ns == word_ns) {
                    c.word_root_is_transitional = true;
                    if (conf == "strict" && !c.issue(stack, 0, pool, overflow, "conformance", BadValue)) return exceeded;
                }
            }
        }

        if (entry && entry->attr_begin != entry->attr_end) {
            const auto attr_count = static_cast<unsigned>(entry->attr_end - entry->attr_begin);
            if (e.attributes.empty()) {
                if (entry->has_required_attr) {
                    for (unsigned ridx = entry->attr_begin; ridx < entry->attr_end; ++ridx) {
                        const auto& rule = c.idx.ordered_rules[ridx];
                        if (rule.raw->required && !c.issue(stack, cur_idx, pool, overflow, rule.member, MissingAttribute)) {
                            return exceeded;
                        }
                    }
                }
            } else if (!entry->has_required_attr || attr_count <= 64u) {
                uint64_t seen_required = 0;
                for (auto [field, value] : e.attributes) {
                    char attr[512];
                    const Text fn = transitional(field, attr);
                    const uint64_t fh = hash_text(fn);
                    const FastRule* matched = nullptr;
                    if (attr_count <= 8u) {
                        for (unsigned ridx = entry->attr_begin; ridx < entry->attr_end; ++ridx) {
                            const auto& rule = c.idx.ordered_rules[ridx];
                            if (rule.member_hash == fh && rule.member == fn) {
                                matched = &rule;
                                break;
                            }
                        }
                    } else {
                        matched = c.idx.find_attr(*entry, fn, fh);
                    }
                    if (!matched) continue;
                    if (matched->raw->required) {
                        seen_required |= UINT64_C(1) << (static_cast<unsigned>(matched - c.idx.ordered_rules.data()) - entry->attr_begin);
                    }
                    auto ok = valid(c.idx, *matched, value, c.alloc, c.cancel);
                    if (!ok) return std::unexpected(ok.error());
                    if (!*ok && !c.issue(stack, cur_idx, pool, overflow, matched->member, BadValue)) return exceeded;
                }
                if (entry->has_required_attr) {
                    for (unsigned ridx = entry->attr_begin; ridx < entry->attr_end; ++ridx) {
                        const auto& rule = c.idx.ordered_rules[ridx];
                        if (rule.raw->required && !(seen_required & (UINT64_C(1) << (ridx - entry->attr_begin)))) {
                            if (!c.issue(stack, cur_idx, pool, overflow, rule.member, MissingAttribute)) return exceeded;
                        }
                    }
                }
            } else {
                for (unsigned ridx = entry->attr_begin; ridx < entry->attr_end; ++ridx) {
                    const auto& rule = c.idx.ordered_rules[ridx];
                    bool found = false;
                    for (auto [field, value] : e.attributes) {
                        char attr[512];
                        if (transitional(field, attr) != rule.member) continue;
                        found = true;
                        auto ok = valid(c.idx, rule, value, c.alloc, c.cancel);
                        if (!ok) return std::unexpected(ok.error());
                        if (!*ok && !c.issue(stack, cur_idx, pool, overflow, rule.member, BadValue)) return exceeded;
                        break;
                    }
                    if (!found && rule.raw->required &&
                        !c.issue(stack, cur_idx, pool, overflow, rule.member, MissingAttribute)) {
                        return exceeded;
                    }
                }
            }
        }
        return {};
    };
    cb.on_end = [](void* raw_ctx, const Event& e, const void* raw_entry,
                   const InspectAncestor* stack, std::size_t depth,
                   const String& pool, const String& overflow) noexcept -> Expected<void> {
        auto& c = *static_cast<InspectCtx*>(raw_ctx);
        const std::size_t top = depth - 1;
        if (c.is_styles_part && depth == 2) {
            c.style_sec = InspectCtx::StyleSec::None;
        }
        if (c.track_wp) {
            const uint32_t d = static_cast<uint32_t>(depth);
            if (c.wp_p_top > 0 && d == c.wp_open_p_depth[c.wp_p_top - 1]) {
                const uint32_t pidx = c.wp_open_p_idx[--c.wp_p_top];
                const auto end_off = static_cast<uint32_t>((e.bytes.data() - c.xml.data()) + e.bytes.size());
                if (pidx < c.wp_spans->size()) (*c.wp_spans)[pidx].end = end_off;
            }
            if (c.wp_ppr_depth && d == c.wp_ppr_depth) c.wp_ppr_depth = 0;
            if (c.wp_iso_top > 0 && d == c.wp_iso_stack[c.wp_iso_top - 1]) {
                c.wp_field_depth = c.wp_fld_stack[--c.wp_iso_top];
            }
            if (c.wp_locked_depth && d == c.wp_locked_depth) c.wp_locked_depth = 0;
            if (c.wp_body_depth && d == c.wp_body_depth) c.wp_body_depth = 0;
        }
        const auto* entry = static_cast<const ElementEntry*>(raw_entry);
        if (entry && entry->has_required_child) {
            const uint64_t seen = c.frame_states[top].seen;
            for (unsigned ridx = entry->child_begin; ridx < entry->child_end; ++ridx) {
                const auto& rule = c.idx.ordered_rules[ridx];
                if (rule.raw->required && !(seen & (UINT64_C(1) << rule.raw->position))) {
                    if (!c.issue(stack, top, pool, overflow, rule.member, MissingChild)) return exceeded;
                }
            }
        }
        if (c.valid_depth > top) c.valid_depth = top;
        return {};
    };

    if (auto r = inspect_xml_stream(alloc, xml, {.cancel = cancel}, track_wp || is_word_doc || is_styles_part, cb); !r) {
        return r;
    }
    if (track_wp) {
        if (!wp_hdr->root_open || !wp_hdr->body_open || ctx.wp_p_top != 0) wp_hdr->flags |= kWpIncomplete;
        wp_hdr->para_count = static_cast<uint32_t>(wp_spans->size());
    }
    if (keys.size()) std::sort(keys.data(), keys.data() + keys.size());
    return {};
}

auto inspect_part(const Part& part, BlobStore& store, Cancel cancel, Vec<std::byte>& scratch, Vec<Key>& keys)
    noexcept -> Expected<void> {
    if (!xml_type(part.type.text())) return {};
    if (const auto* raw = std::get_if<RawCompressed>(&part.content)) {
        auto unpacked = unpack_compressed(store.memory, *raw, scratch, cancel);
        if (!unpacked) return std::unexpected(unpacked.error());
        return inspect_text(store.memory, part.key.text(),
                            {reinterpret_cast<const char*>(unpacked->data()), unpacked->size()}, cancel, keys);
    }
    auto data = part.materialize(store, cancel);
    if (!data) return std::unexpected(data.error());
    return inspect_text(store.memory, part.key.text(), data->text(), cancel, keys);
}
} // namespace

auto inspect_xml_baseline(BlobStore& store, Text uri, Text xml, Cancel cancel,
                          Blob& baseline_out, Blob* word_index_out,
                          std::size_t word_index_cap) noexcept -> Expected<void> {
    Vec<Key> keys(store.memory, Budget::staging);
    const bool want_wp = (word_index_out != nullptr && word_index_cap > sizeof(WordParaIndexHeader) &&
                          uri == "word/document.xml" && xml.size() <= UINT32_MAX);
    WordParaIndexHeader wp_hdr{};
    Vec<WordParaSpan> wp_spans(store.memory, Budget::staging);
    if (auto r = inspect_text(store.memory, uri, xml, cancel, keys,
                              want_wp ? &wp_hdr : nullptr, want_wp ? &wp_spans : nullptr); !r) return r;
    if (keys.size()) {
        auto saved = store.intern(std::as_bytes(std::span(keys.data(), keys.size())));
        if (!saved) return std::unexpected(saved.error());
        baseline_out = std::move(*saved);
    }
    if (want_wp && !(wp_hdr.flags & kWpIncomplete) && wp_spans.size() >= 16) {
        const std::size_t total = sizeof(WordParaIndexHeader) + wp_spans.size() * sizeof(WordParaSpan);
        if (total <= word_index_cap) {
            auto idx_blob = store.assemble_unindexed(total, [&](std::byte* dst) noexcept -> Expected<void> {
                std::memcpy(dst, &wp_hdr, sizeof(WordParaIndexHeader));
                std::memcpy(dst + sizeof(WordParaIndexHeader), wp_spans.data(),
                            wp_spans.size() * sizeof(WordParaSpan));
                return {};
            }, Budget::shared_baseline);
            if (idx_blob) *word_index_out = std::move(*idx_blob);
        }
    }
    return {};
}

auto inspect_xml_clean(EnvAllocator& alloc, Text uri, Text xml, Cancel cancel,
                       bool& clean_out) noexcept -> Expected<void> {
    clean_out = false;
    Vec<Key> keys(alloc, Budget::staging);
    if (auto r = inspect_text(alloc, uri, xml, cancel, keys); !r) return r;
    clean_out = (keys.size() == 0);
    return {};
}

auto original_baseline(const Part& part, BlobStore& store, Cancel cancel) noexcept -> Expected<Blob> {
    if (!xml_type(part.type.text())) return Blob{};
    Vec<std::byte> scratch(store.memory, Budget::decompress);
    Vec<Key> keys(store.memory, Budget::staging);
    if (auto r = inspect_part(part, store, cancel, scratch, keys); !r) return std::unexpected(r.error());
    if (!keys.size()) return Blob{};
    return store.intern(std::as_bytes(std::span(keys.data(), keys.size())));
}

auto Parts::capture_baseline(Cancel cancel) noexcept -> Expected<void> {
    struct Job { std::size_t index; std::size_t size; };
    Vec<Job> jobs(store.memory, Budget::staging);
    std::size_t total_xml = 0;
    std::size_t max_xml = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& part = items[i];
        if (!xml_type(part.type.text())) continue;
        const std::size_t sz = part.plain_size();
        if (auto r = jobs.push({i, sz}); !r) return r;
        total_xml += sz;
        if (sz > max_xml) max_xml = sz;
    }
    const std::size_t job_count = jobs.size();
    if (!job_count) return {};
    std::sort(jobs.data(), jobs.data() + job_count,
              [](const Job& a, const Job& b) { return a.size > b.size; });
    Vec<Blob> baselines(store.memory, Budget::staging);
    if (auto r = baselines.reserve(job_count); !r) return r;
    for (std::size_t j = 0; j < job_count; ++j) {
        if (auto r = baselines.push({}); !r) return r;
    }
    auto run_one = [&](std::size_t j, Vec<std::byte>& scratch) noexcept -> Expected<void> {
        const auto& part = items[jobs[j].index];
        Vec<Key> keys(store.memory, Budget::staging);
        if (auto r = inspect_part(part, store, cancel, scratch, keys); !r) return r;
        if (keys.size()) {
            auto saved = store.intern(std::as_bytes(std::span(keys.data(), keys.size())));
            if (!saved) return std::unexpected(saved.error());
            baselines[j] = std::move(*saved);
        }
        return {};
    };
    const auto lanes = part_workers(store.memory, Budget::decompress, max_xml + 65536u, job_count, total_xml);
    if (auto r = run_part_jobs(job_count, lanes, cancel, [&](auto next) noexcept -> Expected<void> {
        Vec<std::byte> scratch(store.memory, Budget::decompress);
        for (auto j = next(); j < job_count; j = next()) {
            if (auto rr = run_one(j, scratch); !rr) return rr;
        }
        return {};
    }); !r) return r;
    for (std::size_t j = 0; j < job_count; ++j) {
        if (!baselines[j]) continue;
        auto slot = items.edit(jobs[j].index);
        if (!slot) return std::unexpected(slot.error());
        (*slot)->baseline = std::move(baselines[j]);
    }
    return {};
}

namespace {
auto compare_issues(const Part& part, std::size_t index, const Vec<Key>& current,
                    ValidationReport& report, Cancel cancel) noexcept -> Expected<void> {
    const auto* raw = std::get_if<RawBytes>(&part.content);
    const bool use_baseline_only = (raw && raw->baseline_structure && !part.deferred) ||
                                   (!part.generation && !part.deferred);
    const bool untouched_deferred = !part.generation && part.deferred;
    const bool use_clean = (raw && raw->clean && part.generation > 0);
    auto old = part.baseline.bytes();
    const std::size_t old_count = untouched_deferred ? current.size() : (old.size() / sizeof(Key));
    report.historical += old_count;
    auto historical = [&](std::size_t pos) noexcept -> Key {
        if (untouched_deferred) return current[pos];
        Key key;
        std::memcpy(&key, old.data() + pos * sizeof(Key), sizeof(Key));
        return key;
    };
    const std::size_t n = use_clean ? 0 : (use_baseline_only ? old_count : current.size());
    report.current += n;
    unsigned occurrence = 0;
    Key previous{};
    std::size_t cursor{};
    for (std::size_t j = 0; j < n; ++j) {
        if (cancel.requested()) return cancelled;
        const Key key = (use_baseline_only && !untouched_deferred) ? historical(j) : current[j];
        occurrence = j && key == previous ? occurrence + 1 : 1;
        previous = key;
        // Multiset subtraction consumes one occurrence at a time. Never
        // stop the comparison when the caller's display buffer is full.
        while (cursor < old_count && historical(cursor) < key) ++cursor;
        const bool added = cursor == old_count || historical(cursor) != key;
        if (added) ++report.introduced;
        else ++cursor;
        if (report.emit && report.reported < report.capacity) {
            const auto path = (uint64_t(key.path[0]) << 32) | key.path[1];
            report.emit(report.context, report.reported++,
                        {path, key.code, static_cast<uint32_t>(index), occurrence, added});
        }
    }
    return {};
}
} // namespace

auto Parts::validate(ValidationReport& report, Cancel cancel, const PartTable* published) const noexcept -> Expected<void> {
    report.historical = report.current = report.introduced = report.reported = 0;
    auto needs_inspection = [&](std::size_t i) noexcept -> bool {
        const auto& part = items[i];
        if (!xml_type(part.type.text())) return false;
        if (published && i < published->size()) {
            const auto& prev = (*published)[i];
            if (&part == &prev ||
                (part.generation == prev.generation && part.key.text() == prev.key.text())) {
                return false;
            }
        }
        const auto* raw = std::get_if<RawBytes>(&part.content);
        if (raw && raw->clean) return false;
        if (raw && raw->baseline_structure && !part.deferred) return false;
        if (published) return part.generation != 0;
        return part.generation != 0 || part.deferred;
    };
    auto serial = [&]() noexcept -> Expected<void> {
        report.historical = report.current = report.introduced = report.reported = 0;
        Vec<std::byte> scratch(store.memory, Budget::decompress);
        Vec<Key> keys(store.memory, Budget::staging);
        Vec<Key> empty(store.memory, Budget::staging);
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (cancel.requested()) return cancelled;
            if (published && !needs_inspection(i)) continue;
            if (needs_inspection(i)) {
                keys.clear();
                if (auto r = inspect_part(items[i], store, cancel, scratch, keys); !r) return r;
                if (auto r = compare_issues(items[i], i, keys, report, cancel); !r) return r;
            } else {
                if (auto r = compare_issues(items[i], i, empty, report, cancel); !r) return r;
            }
        }
        return {};
    };
    bool fallback_serial = false;
    {
        struct Job {
            std::size_t index;
            Vec<Key> keys;
        };
        Vec<Job> jobs(store.memory, Budget::staging);
        std::size_t scratch_size = 0;
        uint64_t total = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (!needs_inspection(i)) continue;
            const auto& part = items[i];
            if (!jobs.push({i, Vec<Key>(store.memory, Budget::staging)})) {
                fallback_serial = true;
                break;
            }
            total += part.plain_size();
            if (part.deferred) scratch_size = std::max(scratch_size, part.plain_size());
        }
        if (!fallback_serial) {
            const auto lanes = part_workers(store.memory, Budget::decompress, scratch_size + 65536u, jobs.size(), total);
            auto inspect = [&](auto next) noexcept -> Expected<void> {
                Vec<std::byte> scratch(store.memory, Budget::decompress);
                for (auto j = next(); j < jobs.size(); j = next()) {
                    auto& job = jobs[j];
                    if (auto r = inspect_part(items[job.index], store, cancel, scratch, job.keys); !r) return r;
                }
                return {};
            };
            if (auto r = run_part_jobs(jobs.size(), lanes, cancel, inspect); !r) {
                if (r.error() == InternalError::BudgetExceeded) fallback_serial = true;
                else return r;
            }
        }
        if (!fallback_serial) {
            // Call user sinks only from the caller, in stable directory order.
            Vec<Key> empty(store.memory, Budget::staging);
            if (published) {
                for (std::size_t j = 0; j < jobs.size(); ++j) {
                    const auto& job = jobs[j];
                    if (auto r = compare_issues(items[job.index], job.index, job.keys, report, cancel); !r) return r;
                }
            } else {
                std::size_t j = 0;
                for (std::size_t i = 0; i < items.size(); ++i) {
                    if (cancel.requested()) return cancelled;
                    const auto& keys = j < jobs.size() && jobs[j].index == i ? jobs[j++].keys : empty;
                    if (auto r = compare_issues(items[i], i, keys, report, cancel); !r) return r;
                }
            }
            return {};
        }
    }
    // All parallel job buffers and per-part key vectors have been destroyed and refunded.
    return serial();
}
} // namespace ox::opc
