/**
 * @file StyleParts.cpp
 * @brief Part relationships, style and numbering readers, and body paragraph scans.
 */

#include "StyleResolution.hpp"

namespace ox::word {

using word_styles::Kind;
using word_styles::StylePull;

auto word_dir_and_rels_uri(SlabArena& arena, Text doc_uri, Text& out_dir, Text& out_rels) noexcept -> Expected<void> {
    const auto slash = doc_uri.rfind('/');
    const Text dir = slash == Text::npos ? Text{} : doc_uri.substr(0, slash + 1);
    const Text base = slash == Text::npos ? doc_uri : doc_uri.substr(slash + 1);
    out_dir = dir;
    const std::size_t len = dir.size() + 6 + base.size() + 5;
    auto mem = arena.take(len, 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    std::size_t off = 0;
    if (!dir.empty()) { std::memcpy(p + off, dir.data(), dir.size()); off += dir.size(); }
    std::memcpy(p + off, "_rels/", 6); off += 6;
    if (!base.empty()) { std::memcpy(p + off, base.data(), base.size()); off += base.size(); }
    std::memcpy(p + off, ".rels", 5); off += 5;
    out_rels = Text(p, off);
    return {};
}

auto resolve_relative_uri(SlabArena& arena, Text dir, Text target) noexcept -> Expected<Text> {
    // Normalize combined path segments (resolving '.' and '..' and stripping leading '/').
    Text segs[32]{};
    std::size_t nseg = 0;
    auto push_path = [&](Text p) {
        std::size_t i = 0;
        while (i < p.size()) {
            while (i < p.size() && p[i] == '/') ++i;
            std::size_t j = i;
            while (j < p.size() && p[j] != '/') ++j;
            if (j > i) {
                const Text seg = p.substr(i, j - i);
                if (seg == ".") {
                    // skip
                } else if (seg == "..") {
                    if (!nseg) return false;
                    --nseg;
                } else {
                    if (nseg == 32) return false;
                    segs[nseg++] = seg;
                }
            }
            i = j;
        }
        return true;
    };
    if ((!target.starts_with('/') && !push_path(dir)) || !push_path(target)) return invalid;
    std::size_t total = 0;
    for (std::size_t i = 0; i < nseg; ++i) total += segs[i].size() + (i > 0 ? 1u : 0u);
    if (total == 0) return Text{};
    auto mem = arena.take(total, 1);
    if (!mem) return std::unexpected(mem.error());
    char* out = reinterpret_cast<char*>(*mem);
    std::size_t off = 0;
    for (std::size_t i = 0; i < nseg; ++i) {
        if (i > 0) out[off++] = '/';
        std::memcpy(out + off, segs[i].data(), segs[i].size());
        off += segs[i].size();
    }
    return Text(out, off);
}

auto resolve_word_rel_target(const Document& doc, SlabArena& arena, Text doc_uri, Text rel_type,
                             Text fallback_rel, Cancel token) noexcept -> Expected<Text> {
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    auto result = relationship(doc, arena, doc_uri, rel_type.substr(rel_type.rfind('/') + 1));
    if (!result || !result->empty()) return result;
    return resolve_relative_uri(arena, doc_uri.substr(0, doc_uri.rfind('/') + 1), fallback_rel);
}

auto validate_xml_well_formed(Environment& env, Text xml, Cancel cancel) noexcept -> Expected<void> {
    StylePull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return r;
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
    }
    return {};
}

// Newly related parts must use a unique relationship ID, even when other parts
// already have the same relationship type (headers and footers, for example).
auto write_or_create_word_part(Document& doc, PackageRoot* parts, HybridTxEngine* writer,
                               Text doc_uri, Text part_uri, Text target_rel, Text rel_type,
                               Text content_type, Text xml, Cancel cancel) noexcept -> Expected<void> {
    if (!parts) return invalid;
    if (parts->find(part_uri)) return doc.write_xml(writer, part_uri, xml, cancel);
    if (auto r = validate_xml_well_formed(doc.env, xml, cancel); !r) return r;
    SlabArena arena(doc.env.memory, Budget::staging);
    auto id = link_part(doc, *parts, arena, doc_uri, rel_type, target_rel);
    if (!id) return std::unexpected(id.error());
    if (auto r = add_override(doc, *parts, part_uri, content_type); !r) return r;
    return store_xml(doc, *parts, part_uri, content_type, xml);
}

} // namespace ox::word

namespace ox::word_styles {

int hex_nibble(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

bool parse_hex_byte(Text s, uint8_t& out) noexcept {
    if (s.size() != 2) return false;
    const int hi = hex_nibble(s[0]);
    const int lo = hex_nibble(s[1]);
    if (hi < 0 || lo < 0) return false;
    out = static_cast<uint8_t>((hi << 4) | lo);
    return true;
}

bool parse_hex_rgb(Text s, uint8_t& r, uint8_t& g, uint8_t& b) noexcept {
    if (!s.empty() && s.front() == '#') s.remove_prefix(1);
    if (s.size() != 6) return false;
    return parse_hex_byte(s.substr(0, 2), r) &&
           parse_hex_byte(s.substr(2, 2), g) &&
           parse_hex_byte(s.substr(4, 2), b);
}

uint8_t parse_toggle_attr(const opc::Event& e) noexcept {
    const Text val = w_attr(e, "val");
    if (val.empty() || eq_ascii(val, "1") || eq_ascii(val, "true") || eq_ascii(val, "on")) {
        return kTriYes;
    }
    if (eq_ascii(val, "0") || eq_ascii(val, "false") || eq_ascii(val, "off")) {
        return kTriNo;
    }
    return kTriYes;
}

int theme_slot_index(Text name) noexcept {
    if (eq_ascii(name, "dark1") || eq_ascii(name, "dk1") || eq_ascii(name, "text1") || eq_ascii(name, "tx1")) return 0;
    if (eq_ascii(name, "light1") || eq_ascii(name, "lt1") || eq_ascii(name, "background1") || eq_ascii(name, "bg1")) return 1;
    if (eq_ascii(name, "dark2") || eq_ascii(name, "dk2") || eq_ascii(name, "text2") || eq_ascii(name, "tx2")) return 2;
    if (eq_ascii(name, "light2") || eq_ascii(name, "lt2") || eq_ascii(name, "background2") || eq_ascii(name, "bg2")) return 3;
    if (eq_ascii(name, "accent1")) return 4;
    if (eq_ascii(name, "accent2")) return 5;
    if (eq_ascii(name, "accent3")) return 6;
    if (eq_ascii(name, "accent4")) return 7;
    if (eq_ascii(name, "accent5")) return 8;
    if (eq_ascii(name, "accent6")) return 9;
    if (eq_ascii(name, "hyperlink") || eq_ascii(name, "hlink")) return 10;
    if (eq_ascii(name, "followedHyperlink") || eq_ascii(name, "folHlink")) return 11;
    return -1;
}

auto word_namespace(Environment& env, SlabArena& arena, Text xml, Cancel cancel, Text* prefix) noexcept
    -> Expected<Text> {
    StylePull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && is_word_ns(e->ns())) {
            if (prefix) {
                const Text qname = e->bytes.substr(1, e->bytes.find_first_of(" />\t\r\n", 1) - 1);
                const auto colon = qname.find(':');
                auto copied = copy_text(arena, colon == Text::npos ? Text{} : qname.substr(0, colon));
                if (!copied) return std::unexpected(copied.error());
                *prefix = *copied;
            }
            return copy_text(arena, e->ns());
        }
    }
    return std::unexpected(InternalError::InvalidXml);
}

auto splice_and_commit(Document& doc, HybridTxEngine* writer, Text doc_uri, Text doc_xml,
                       std::size_t replace_start, std::size_t replace_end, Text replacement) noexcept -> Expected<void> {
    Writer out(doc.env);
    out.reserve(doc_xml.size() - (replace_end - replace_start) + replacement.size() + 64);
    out << doc_xml.substr(0, replace_start);
    out << replacement;
    out << doc_xml.substr(replace_end);
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    return doc.write_xml(writer, doc_uri, out.text(), doc.cancel);
}

// Build XML with inner_xml inserted at the end of element p (handles trailing whitespace in close tags, custom prefixes, and self-closing elements).
auto append_element_content(Text doc_xml, const ElementSpan& p, Text inner_xml, Writer& out) noexcept -> Expected<void> {
    out.reserve(doc_xml.size() + inner_xml.size() + 32);
    if (p.is_self_closing) {
        const Text open_tag = doc_xml.substr(p.start_byte, p.end_byte - p.start_byte);
        const Text tag_name = element_name(open_tag);
        const auto slash = open_tag.rfind("/>");
        if (slash == Text::npos || tag_name.empty()) return std::unexpected(InternalError::InvalidXml);
        out << doc_xml.substr(0, p.start_byte)
            << open_tag.substr(0, slash) << ">" << inner_xml << "</" << tag_name << ">"
            << doc_xml.substr(p.end_byte);
    } else {
        out << doc_xml.substr(0, p.end_tag_start_byte)
            << inner_xml
            << doc_xml.substr(p.end_tag_start_byte);
    }
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    return {};
}

// Locate a WordprocessingML root element span, namespace URI, and declared prefix (empty for default namespace).
auto scan_word_root_span(Environment& env, SlabArena& arena, Text xml, Text local_name,
                         ElementSpan& out_span, Text& out_ns, Text& out_prefix, Cancel cancel) noexcept
    -> Expected<void> {
    StylePull pull;
    if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return std::unexpected(r.error());
    const char* const base = xml.data();
    out_span = {};
    out_ns = kWordNs;
    out_prefix = {};
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!is_word_ns(e->ns()) || e->depth != 1 || e->local() != local_name) continue;
        const auto offset = static_cast<std::size_t>(e->bytes.data() - base);
        if (e->kind == Kind::Start) {
            out_ns = (e->ns() == kWordStrictNs) ? kWordStrictNs : kWordNs;
            const auto colon = e->bytes.find(':');
            const auto name_end = e->bytes.find_first_of(" />\t\r\n", 1);
            auto prefix = copy_text(arena, colon != Text::npos && colon < name_end
                                            ? e->bytes.substr(1, colon - 1) : Text{});
            if (!prefix) return std::unexpected(prefix.error());
            out_prefix = *prefix;
            out_span.start_byte = offset;
        } else if (e->kind == Kind::End) {
            out_span.end_tag_start_byte = offset;
            out_span.end_byte = offset + e->bytes.size();
            out_span.is_self_closing = e->bytes.empty();
            return {};
        }
    }
    return std::unexpected(InternalError::InvalidXml);
}

auto parse_rpr_element(const opc::Event& e, SlabArena& arena, ParsedRPr& out) noexcept -> Expected<void> {
    const Text loc = e.local();
    if (loc == "rStyle") {
        const Text v = w_attr(e, "val");
        if (!v.empty()) {
            auto cp = copy_text(arena, v);
            if (!cp) return std::unexpected(cp.error());
            out.r_style = *cp;
        }
    } else if (loc == "rFonts") {
        Text f = w_attr(e, "ascii");
        if (f.empty()) f = w_attr(e, "hAnsi");
        if (f.empty()) f = w_attr(e, "eastAsia");
        if (f.empty()) f = w_attr(e, "cs");
        if (!f.empty()) {
            auto cp = copy_text(arena, f);
            if (!cp) return std::unexpected(cp.error());
            out.font_family = *cp;
        }
        Text tf = w_attr(e, "asciiTheme");
        if (tf.empty()) tf = w_attr(e, "hAnsiTheme");
        if (!tf.empty()) {
            auto cp = copy_text(arena, tf);
            if (!cp) return std::unexpected(cp.error());
            out.theme_font = *cp;
        }
    } else if (loc == "sz") {
        uint32_t hp = 0;
        if (parse_u32(w_attr(e, "val"), hp) && hp > 0) {
            out.has_size = true;
            out.size_pt100 = static_cast<int32_t>(hp * 50u);
        }
    } else if (loc == "b") {
        out.bold = parse_toggle_attr(e);
    } else if (loc == "i") {
        out.italic = parse_toggle_attr(e);
    } else if (loc == "color") {
        const Text tc = w_attr(e, "themeColor");
        const Text val = w_attr(e, "val");
        const int slot = theme_slot_index(tc);
        ParsedColor pc{};
        if (slot >= 0) {
            pc.present = true;
            pc.theme_slot = slot;
            uint8_t tv{};
            if (parse_hex_byte(w_attr(e, "themeTint"), tv)) { pc.has_tint = true; pc.tint = tv; }
            if (parse_hex_byte(w_attr(e, "themeShade"), tv)) { pc.has_shade = true; pc.shade = tv; }
        }
        uint8_t r{}, g{}, b{};
        if (eq_ascii(val, "auto") && slot < 0) {
            pc.present = true;
            pc.is_auto = true;
        } else if (!eq_ascii(val, "auto") && parse_hex_rgb(val, r, g, b)) {
            pc.present = true;
            pc.has_direct_rgb = true;
            pc.r = r; pc.g = g; pc.b = b;
        }
        if (pc.present) out.color = pc;
    }
    return {};
}

auto parse_styles_part(Environment& env, Text styles_xml, SlabArena& arena, StyleSheetData& out, Cancel token) noexcept
    -> Expected<void> {
    StylePull pull;
    if (auto r = pull.open(env.memory, styles_xml, {.cancel = token}); !r) return r;
    bool in_doc_def = false;
    bool in_doc_rpr = false;
    bool in_style = false;
    unsigned style_depth = 0;
    bool in_style_rpr = false;
    bool in_style_ppr = false;
    bool in_style_numpr = false;
    ParsedStyleDef cur{};

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!is_word_ns(e->ns())) continue;
        const Text loc = e->local();

        if (e->kind == Kind::Start) {
            if (loc == "docDefaults") {
                in_doc_def = true;
            } else if (in_doc_def && loc == "rPr") {
                in_doc_rpr = true;
            } else if (in_doc_rpr) {
                if (auto r = parse_rpr_element(*e, arena, out.doc_defaults); !r) return r;
            } else if (loc == "style") {
                in_style = true;
                style_depth = e->depth;
                cur = ParsedStyleDef{};
                {
                    auto cp = copy_text(arena, w_attr(*e, "styleId"));
                    if (!cp) return std::unexpected(cp.error());
                    cur.style_id = *cp;
                }
                {
                    auto cp = copy_text(arena, w_attr(*e, "type"));
                    if (!cp) return std::unexpected(cp.error());
                    cur.type = *cp;
                }
                const Text def = w_attr(*e, "default");
                cur.is_default = (def == "1" || eq_ascii(def, "true"));
                if (cur.is_default && (cur.type.empty() || eq_ascii(cur.type, "paragraph")) && !cur.style_id.empty()) {
                    out.default_para_style = cur.style_id;
                }
            } else if (in_style && e->depth == style_depth + 1) {
                if (loc == "name") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur.name = *cp;
                } else if (loc == "basedOn") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur.based_on = *cp;
                } else if (loc == "rPr") {
                    in_style_rpr = true;
                } else if (loc == "pPr") {
                    in_style_ppr = true;
                }
            } else if (in_style_rpr) {
                if (auto r = parse_rpr_element(*e, arena, cur.rpr); !r) return r;
            } else if (in_style_ppr) {
                if (loc == "numPr") {
                    in_style_numpr = true;
                } else if (in_style_numpr && loc == "numId") {
                    uint32_t nid = 0;
                    if (parse_u32(w_attr(*e, "val"), nid)) { cur.has_num_id = true; cur.num_id = nid; }
                } else if (in_style_numpr && loc == "ilvl") {
                    uint32_t lv = 0;
                    if (parse_u32(w_attr(*e, "val"), lv)) cur.ilvl = lv;
                }
            }
        } else if (e->kind == Kind::End) {
            if (loc == "docDefaults") { in_doc_def = false; in_doc_rpr = false; }
            else if (in_doc_def && loc == "rPr") { in_doc_rpr = false; }
            else if (in_style && e->depth == style_depth && loc == "style") {
                if (!cur.style_id.empty()) {
                    if (!out.styles.push(cur)) return std::unexpected(InternalError::BudgetExceeded);
                }
                in_style = false;
                in_style_rpr = false;
                in_style_ppr = false;
                in_style_numpr = false;
            } else if (in_style && e->depth == style_depth + 1) {
                if (loc == "rPr") in_style_rpr = false;
                else if (loc == "pPr") { in_style_ppr = false; in_style_numpr = false; }
            } else if (in_style_numpr && loc == "numPr") {
                in_style_numpr = false;
            }
        }
    }
    return out.by_id.index_text(out.styles.size(), [&](uint32_t i) { return out.styles[i].style_id; });
}

auto parse_numbering_part(Environment& env, Text num_xml, SlabArena& arena, NumberingData& out, Cancel token) noexcept
    -> Expected<void> {
    StylePull pull;
    if (auto r = pull.open(env.memory, num_xml, {.cancel = token}); !r) return r;
    bool in_abs = false;
    uint32_t cur_abs_id = 0;
    bool in_lvl = false;
    unsigned lvl_depth = 0;
    bool in_lvl_rpr = false;
    ParsedAbstractLvl cur_lvl{};
    bool in_num = false;
    unsigned num_depth = 0;
    ParsedNumInst cur_num{};
    bool in_lvl_override = false;
    unsigned lvl_override_depth = 0;
    ParsedNumLvlOverride cur_ov{};
    bool in_override_lvl = false;
    unsigned override_lvl_depth = 0;
    bool in_override_rpr = false;
    ParsedAbstractLvl cur_override_lvl{};

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!is_word_ns(e->ns())) continue;
        const Text loc = e->local();

        if (e->kind == Kind::Start) {
            if (loc == "abstractNum") {
                in_abs = true;
                cur_abs_id = 0;
                parse_u32(w_attr(*e, "abstractNumId"), cur_abs_id);
            } else if (in_lvl_override && loc == "lvl" && e->depth == lvl_override_depth + 1) {
                in_override_lvl = true;
                override_lvl_depth = e->depth;
                cur_override_lvl = ParsedAbstractLvl{};
                cur_override_lvl.ilvl = cur_ov.ilvl;
            } else if (in_override_lvl && e->depth > override_lvl_depth) {
                if (in_override_rpr) {
                    if (auto r = parse_rpr_element(*e, arena, cur_override_lvl.rpr); !r) return r;
                } else if (loc == "start") {
                    parse_u32(w_attr(*e, "val"), cur_override_lvl.start);
                } else if (loc == "numFmt") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur_override_lvl.format = *cp;
                } else if (loc == "lvlText") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur_override_lvl.text = *cp;
                } else if (loc == "rPr") {
                    in_override_rpr = true;
                }
            } else if (in_abs && loc == "lvl") {
                in_lvl = true;
                lvl_depth = e->depth;
                cur_lvl = ParsedAbstractLvl{};
                cur_lvl.abstract_num_id = cur_abs_id;
                parse_u32(w_attr(*e, "ilvl"), cur_lvl.ilvl);
            } else if (in_lvl) {
                if (loc == "start") {
                    parse_u32(w_attr(*e, "val"), cur_lvl.start);
                } else if (loc == "numFmt") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur_lvl.format = *cp;
                } else if (loc == "lvlText") {
                    auto cp = copy_text(arena, w_attr(*e, "val"));
                    if (!cp) return std::unexpected(cp.error());
                    cur_lvl.text = *cp;
                } else if (loc == "rPr") {
                    in_lvl_rpr = true;
                } else if (in_lvl_rpr) {
                    if (auto r = parse_rpr_element(*e, arena, cur_lvl.rpr); !r) return r;
                }
            } else if (loc == "num") {
                in_num = true;
                num_depth = e->depth;
                cur_num = ParsedNumInst{};
                parse_u32(w_attr(*e, "numId"), cur_num.num_id);
            } else if (in_num && loc == "abstractNumId") {
                parse_u32(w_attr(*e, "val"), cur_num.abstract_num_id);
            } else if (in_num && loc == "lvlOverride") {
                in_lvl_override = true;
                lvl_override_depth = e->depth;
                cur_ov = ParsedNumLvlOverride{};
                cur_ov.num_id = cur_num.num_id;
                parse_u32(w_attr(*e, "ilvl"), cur_ov.ilvl);
            } else if (in_lvl_override && loc == "startOverride") {
                if (parse_u32(w_attr(*e, "val"), cur_ov.start_override)) {
                    cur_ov.has_start_override = true;
                }
            }
        } else if (e->kind == Kind::End) {
            if (loc == "abstractNum") {
                in_abs = false; in_lvl = false; in_lvl_rpr = false;
            } else if (in_lvl && e->depth == lvl_depth && loc == "lvl") {
                if (!out.levels.push(cur_lvl)) return std::unexpected(InternalError::BudgetExceeded);
                in_lvl = false; in_lvl_rpr = false;
            } else if (in_lvl_rpr && loc == "rPr") {
                in_lvl_rpr = false;
            } else if (in_override_rpr && loc == "rPr") {
                in_override_rpr = false;
            } else if (in_override_lvl && e->depth == override_lvl_depth && loc == "lvl") {
                cur_ov.level = cur_override_lvl;
                cur_ov.has_level = true;
                in_override_lvl = false;
            } else if (in_lvl_override && e->depth == lvl_override_depth && loc == "lvlOverride") {
                if (cur_ov.has_start_override || cur_ov.has_level) {
                    if (!out.overrides.push(cur_ov)) return std::unexpected(InternalError::BudgetExceeded);
                }
                in_lvl_override = false;
            } else if (in_num && e->depth == num_depth && loc == "num") {
                if (!out.nums.push(cur_num)) return std::unexpected(InternalError::BudgetExceeded);
                in_num = false;
                in_lvl_override = false;
            }
        }
    }
    return {};
}

void collect_style_chain(const StyleSheetData& ss, Text leaf_id, const ParsedStyleDef* chain[kMaxStyleChainDepth],
                         uint32_t& out_count, bool& cycle_detected, bool& truncated) noexcept {
    out_count = 0;
    Text cur_id = leaf_id;
    while (!cur_id.empty()) {
        const ParsedStyleDef* def = ss.find(cur_id);
        if (!def) break;
        bool seen = false;
        for (uint32_t i = 0; i < out_count; ++i) {
            if (chain[i] == def) { seen = true; break; }
        }
        if (seen) {
            cycle_detected = true;
            break;
        }
        if (out_count >= kMaxStyleChainDepth) {
            truncated = true;
            break;
        }
        chain[out_count++] = def;
        cur_id = def->based_on;
    }
    // Reverse so root base style is at index 0 and derived style is at out_count - 1.
    for (uint32_t i = 0; i < out_count / 2; ++i) {
        const ParsedStyleDef* tmp = chain[i];
        chain[i] = chain[out_count - 1 - i];
        chain[out_count - 1 - i] = tmp;
    }
}

auto scan_body_paragraphs(Environment& env, Text doc_xml, SlabArena& arena, Vec<BodyParaSpan>& out,
                          std::size_t& body_end_offset, Cancel token, Text* body_ns,
                          Text* body_prefix, opc::ParagraphIds* pool,
                          NumberingIndex* numbering) noexcept -> Expected<void> {
    opc::ParagraphIds local_ids(env.memory);
    auto& ids = pool ? *pool : local_ids;
    StylePull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = token}); !r) return r;
    const char* const base = doc_xml.data();
    bool in_body = false;
    unsigned body_depth = 0;
    unsigned tbl_depth = 0;
    bool in_p = false;
    unsigned p_depth = 0;
    bool in_ppr = false;
    bool in_numpr = false;
    bool in_t = false;
    bool has_sectpr = false;
    body_end_offset = doc_xml.size();
    BodyParaSpan cur{};
    ParaNumEditSpans edits{};
    String ptext(env.memory, Budget::staging);

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;

        if (!in_body) {
            if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "body") {
                if (auto r = ids.read_retired(*e); !r) return r;
                in_body = true;
                body_depth = e->depth;
                if (body_ns || body_prefix) {
                    if (body_ns) {
                        auto ns = copy_text(arena, e->ns());
                        if (!ns) return std::unexpected(ns.error());
                        *body_ns = *ns;
                    }
                    if (body_prefix) {
                        const auto colon = e->bytes.find(':');
                        const auto end = e->bytes.find_first_of(" />\t\r\n", 1);
                        auto prefix = copy_text(arena, colon != Text::npos && colon < end
                                                        ? e->bytes.substr(1, colon - 1) : Text{});
                        if (!prefix) return std::unexpected(prefix.error());
                        *body_prefix = *prefix;
                    }
                }
            }
            continue;
        }
        if (e->kind == Kind::End && e->depth == body_depth && is_word_ns(e->ns()) && e->local() == "body") {
            if (!has_sectpr) body_end_offset = static_cast<std::size_t>(e->bytes.data() - base);
            break;
        }
        if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "p") {
            if (auto r = ids.observe(*e, e->bytes.data() - base); !r) return r;
        }
        if (!in_p) {
            if (e->kind == Kind::Start && is_word_ns(e->ns())) {
                const Text loc = e->local();
                if (loc == "tbl") {
                    ++tbl_depth;
                } else if (loc == "p") {
                    in_p = true;
                    p_depth = e->depth;
                    cur = BodyParaSpan{};
                    edits = {};
                    cur.index = static_cast<uint32_t>(out.size());
                    cur.in_table = (tbl_depth > 0);
                    cur.start_byte = static_cast<std::size_t>(e->bytes.data() - base);
                    cur.content_start = cur.start_byte + e->bytes.size();
                    ptext.clear();
                } else if (e->depth == body_depth + 1 && loc == "sectPr" && !has_sectpr) {
                    has_sectpr = true;
                    body_end_offset = static_cast<std::size_t>(e->bytes.data() - base);
                }
            } else if (e->kind == Kind::End && is_word_ns(e->ns()) && e->local() == "tbl" && tbl_depth > 0) {
                --tbl_depth;
            }
            continue;
        }
        if (numbering && (e->kind == Kind::Start || e->kind == Kind::End))
            edits.observe(*e, p_depth, static_cast<std::size_t>(e->bytes.data() - base) - cur.start_byte);
        if (e->kind == Kind::Start && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (e->depth == p_depth + 1 && loc == "pPr") {
                in_ppr = true;
            } else if (in_ppr && e->depth == p_depth + 2 && loc == "pStyle") {
                auto cp = copy_text(arena, w_attr(*e, "val"));
                if (!cp) return std::unexpected(cp.error());
                cur.p_style = *cp;
            } else if (in_ppr && e->depth == p_depth + 2 && loc == "numPr") {
                in_numpr = true;
            } else if (in_numpr && e->depth == p_depth + 3 && loc == "numId") {
                uint32_t nid = 0;
                if (parse_u32(w_attr(*e, "val"), nid)) { cur.has_num_id = true; cur.num_id = nid; }
            } else if (in_numpr && e->depth == p_depth + 3 && loc == "ilvl") {
                parse_u32(w_attr(*e, "val"), cur.ilvl);
            } else if (loc == "t") {
                in_t = true;
            } else if (loc == "tab" && !in_ppr) {
                if (!ptext.append("\t", 1)) return std::unexpected(InternalError::BudgetExceeded);
            }
        } else if (e->kind == Kind::Text && in_t) {
            if (auto r = pull.append_text(*e, ptext); !r) return std::unexpected(r.error());
        } else if (e->kind == Kind::End && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "t") {
                in_t = false;
            } else if (e->depth == p_depth + 2 && loc == "numPr") {
                in_numpr = false;
            } else if (e->depth == p_depth + 1 && loc == "pPr") {
                cur.content_start = static_cast<std::size_t>(e->bytes.data() + e->bytes.size() - base);
                in_ppr = false;
                in_numpr = false;
            } else if (e->depth == p_depth && loc == "p") {
                cur.end_tag_start_byte = static_cast<std::size_t>(e->bytes.data() - base);
                cur.end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                cur.is_self_closing = e->bytes.empty();
                if (ptext.size() > 0) {
                    auto cp = copy_text(arena, Text(ptext.data(), ptext.size()));
                    if (!cp) return std::unexpected(cp.error());
                    cur.plain_text = *cp;
                }
                if (auto r = out.push(cur); !r) return r;
                if (numbering) {
                    if (auto r = numbering->spans.push(edits); !r) return r;
                }
                in_p = false;
                in_ppr = false;
                in_numpr = false;
                in_t = false;
            }
        }
    }
    if (auto r = ids.finish(); !r) return r;
    // Walk the ordered identities once, skipping nested stories that are
    // not addressable by this body scanner. Their ID conflicts still count.
    auto entries = ids.range(0, doc_xml.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        auto& p = out[i];
        while (!entries.empty() && entries.front().offset < p.start_byte) entries = entries.subspan(1);
        if (entries.empty() || entries.front().offset != p.start_byte) return word::bad_xml;
        p.para_id = entries.front().value;
        p.ambiguous = entries.front().ambiguous;
        if (numbering && p.para_id) {
            const auto index = p.ambiguous ? word::none : p.index;
            if (auto r = numbering->by_id.insert(p.para_id, index); !r) return std::unexpected(r.error());
        }
    }
    return {};
}

auto resolve_para_index(const Vec<BodyParaSpan>& paras, Text block_id,
                        const NumberingIndex* numbering) noexcept -> Expected<uint32_t> {
    if (block_id.empty()) return std::unexpected(InternalError::InvalidArgument);
    if (block_id.size() == 8 && block_id.front() != 'p' && block_id.front() != 'P') {
        const auto value = opc::ParagraphIds::parse(block_id);
        if (!value) return word::stale;
        if (numbering) {
            const auto* index = numbering->by_id.find(value);
            if (!index) return word::stale;
            if (*index == word::none) return word::conflict;
            return *index;
        }
        for (std::size_t i = 0; i < paras.size(); ++i) {
            if (paras[i].para_id != value) continue;
            if (paras[i].ambiguous) return word::conflict;
            return static_cast<uint32_t>(i);
        }
        return word::stale;
    }
    // p:<0-based>
    if (block_id.size() > 2 && (block_id[0] == 'p' || block_id[0] == 'P') && block_id[1] == ':') {
        uint32_t idx = 0;
        if (parse_u32(block_id.substr(2), idx) && idx < paras.size()) return idx;
        return std::unexpected(InternalError::Stale);
    }
    // P<1-based>
    if (block_id.size() > 1 && (block_id[0] == 'P' || block_id[0] == 'p')) {
        uint32_t ord = 0;
        if (parse_u32(block_id.substr(1), ord) && ord >= 1 && (ord - 1) < paras.size()) return ord - 1;
        return std::unexpected(InternalError::Stale);
    }
    // Pure 0-based integer
    uint32_t idx = 0;
    if (parse_u32(block_id, idx) && idx < paras.size()) return idx;
    return std::unexpected(InternalError::Stale);
}

} // namespace ox::word_styles
