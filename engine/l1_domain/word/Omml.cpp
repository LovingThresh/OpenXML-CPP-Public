/// @file Omml.cpp
/// @brief Structured OMML math AST validation, serialization, parsing and DOCX round-trip.

#include "Omml.hpp"

#include <cstring>

namespace ox::word {
namespace {

constexpr uint8_t kTriYes = 2;
constexpr uint8_t kTriNo = 1;
constexpr uint8_t kDisplayInline = 0;
constexpr uint8_t kDisplayBlock = 1;
constexpr uint32_t kInsertBefore = 0;
constexpr uint32_t kInsertAfter = 1;
constexpr uint32_t kInsertAtOffset = 2;

constexpr Text kFracTypes[] = {"bar", "skw", "lin", "noBar"};
constexpr Text kScriptStyles[] = {"p", "b", "i", "bi"};

bool valid_utf8_and_xml_chars(Text s) noexcept {
    const auto* p = reinterpret_cast<const uint8_t*>(s.data());
    std::size_t i = 0;
    const std::size_t n = s.size();
    while (i < n) {
        const uint8_t c0 = p[i];
        uint32_t cp = 0;
        std::size_t len = 1;
        if (c0 < 0x80) {
            cp = c0;
        } else if ((c0 & 0xE0) == 0xC0) {
            if (i + 1 >= n) return false;
            const uint8_t c1 = p[i + 1];
            if ((c1 & 0xC0) != 0x80) return false;
            cp = ((uint32_t(c0 & 0x1F)) << 6) | uint32_t(c1 & 0x3F);
            if (cp < 0x80) return false;
            len = 2;
        } else if ((c0 & 0xF0) == 0xE0) {
            if (i + 2 >= n) return false;
            const uint8_t c1 = p[i + 1];
            const uint8_t c2 = p[i + 2];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return false;
            cp = ((uint32_t(c0 & 0x0F)) << 12) | ((uint32_t(c1 & 0x3F)) << 6) | uint32_t(c2 & 0x3F);
            if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
            len = 3;
        } else if ((c0 & 0xF8) == 0xF0) {
            if (i + 3 >= n) return false;
            const uint8_t c1 = p[i + 1];
            const uint8_t c2 = p[i + 2];
            const uint8_t c3 = p[i + 3];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return false;
            cp = ((uint32_t(c0 & 0x07)) << 18) | ((uint32_t(c1 & 0x3F)) << 12) |
                 ((uint32_t(c2 & 0x3F)) << 6) | uint32_t(c3 & 0x3F);
            if (cp < 0x10000 || cp > 0x10FFFF) return false;
            len = 4;
        } else {
            return false;
        }
        if (cp == 0 || (cp < 0x20 && cp != 0x09 && cp != 0x0A && cp != 0x0D)) return false;
        i += len;
    }
    return true;
}

bool valid_utf32_chr(uint32_t cp, bool allow_empty_zero) noexcept {
    if (cp == 0) return allow_empty_zero;
    if (cp < 0x20 || cp > 0x10FFFF) return false;
    if (cp >= 0xD800 && cp <= 0xDFFF) return false;
    return true;
}

bool encode_utf8(uint32_t cp, char buf[4], std::size_t& len) noexcept {
    if (cp < 0x80) {
        buf[0] = static_cast<char>(cp);
        len = 1;
    } else if (cp < 0x800) {
        buf[0] = static_cast<char>(0xC0 | (cp >> 6));
        buf[1] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 2;
    } else if (cp < 0x10000) {
        if (cp >= 0xD800 && cp <= 0xDFFF) return false;
        buf[0] = static_cast<char>(0xE0 | (cp >> 12));
        buf[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        buf[2] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 3;
    } else if (cp <= 0x10FFFF) {
        buf[0] = static_cast<char>(0xF0 | (cp >> 18));
        buf[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        buf[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        buf[3] = static_cast<char>(0x80 | (cp & 0x3F));
        len = 4;
    } else {
        return false;
    }
    return true;
}

bool decode_first_utf32(Text s, uint32_t& cp) noexcept {
    if (s.empty()) {
        cp = 0;
        return true;
    }
    const auto* p = reinterpret_cast<const uint8_t*>(s.data());
    const uint8_t c0 = p[0];
    if (c0 < 0x80) {
        cp = c0;
        return s.size() == 1;
    }
    if ((c0 & 0xE0) == 0xC0 && s.size() == 2 && (p[1] & 0xC0) == 0x80) {
        cp = ((uint32_t(c0 & 0x1F)) << 6) | uint32_t(p[1] & 0x3F);
        return cp >= 0x80;
    }
    if ((c0 & 0xF0) == 0xE0 && s.size() == 3 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        cp = ((uint32_t(c0 & 0x0F)) << 12) | ((uint32_t(p[1] & 0x3F)) << 6) | uint32_t(p[2] & 0x3F);
        return cp >= 0x800 && (cp < 0xD800 || cp > 0xDFFF);
    }
    if ((c0 & 0xF8) == 0xF0 && s.size() == 4 &&
        (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) {
        cp = ((uint32_t(c0 & 0x07)) << 18) | ((uint32_t(p[1] & 0x3F)) << 12) |
             ((uint32_t(p[2] & 0x3F)) << 6) | uint32_t(p[3] & 0x3F);
        return cp >= 0x10000 && cp <= 0x10FFFF;
    }
    return false;
}

void write_chr_attr(Writer& out, uint32_t cp) noexcept {
    if (cp == 0) return;
    char buf[4];
    std::size_t len = 0;
    if (!encode_utf8(cp, buf, len)) return;
    out.escape_attr(Text(buf, len));
}

bool valid_span(Text pool, uint32_t offset, uint32_t len) noexcept {
    return offset <= pool.size() && len <= pool.size() - offset;
}

uint32_t count_children(std::span<const OmmlNode> nodes, uint32_t idx) noexcept {
    uint32_t c = 0;
    for (uint32_t k = nodes[idx].first_child_idx; k != none; k = nodes[k].next_sibling_idx) ++c;
    return c;
}

struct ChildRoleInfo {
    uint16_t roles[4]{};
    uint32_t count{};
};

auto allowed_slots(uint16_t kind, const OmmlProps* props) noexcept -> ChildRoleInfo {
    // Returns valid ordered role sequence for containers whose children group by role.
    ChildRoleInfo info{};
    switch (kind) {
    case kOmmlRoot:
    case kOmmlDelimiter:
    case kOmmlGroup:
        info.roles[0] = kRoleBody;
        info.count = 1;
        break;
    case kOmmlFrac:
        info.roles[0] = kRoleNum;
        info.roles[1] = kRoleDen;
        info.count = 2;
        break;
    case kOmmlRad: {
        const bool hide = props && props->has_rad_hide_deg && props->rad_hide_deg == kTriYes;
        if (hide) {
            info.roles[0] = kRoleRadE;
            info.count = 1;
        } else {
            info.roles[0] = kRoleDeg;
            info.roles[1] = kRoleRadE;
            info.count = 2;
        }
        break;
    }
    case kOmmlSup:
        info.roles[0] = kRoleBase;
        info.roles[1] = kRoleSup;
        info.count = 2;
        break;
    case kOmmlSub:
        info.roles[0] = kRoleBase;
        info.roles[1] = kRoleSub;
        info.count = 2;
        break;
    case kOmmlSubSup:
        info.roles[0] = kRoleBase;
        info.roles[1] = kRoleSub;
        info.roles[2] = kRoleSup;
        info.count = 3;
        break;
    case kOmmlNary:
        info.roles[0] = kRoleSub;
        info.roles[1] = kRoleSup;
        info.roles[2] = kRoleBody;
        info.count = 3;
        break;
    case kOmmlLimLow:
    case kOmmlLimUpp:
        info.roles[0] = kRoleBase;
        info.roles[1] = kRoleLim;
        info.count = 2;
        break;
    case kOmmlMatrix:
        info.roles[0] = kRoleBody;
        info.count = 1;
        break;
    default:
        break;
    }
    return info;
}

const OmmlProps* props_of(const OmmlTreeInput& tree, const OmmlNode& n) noexcept {
    if (n.props_idx == none || n.props_idx >= tree.props_pool.size()) return nullptr;
    return &tree.props_pool[n.props_idx];
}

auto emit_node(const OmmlTreeInput& tree, uint32_t idx, bool is_root, bool strict_ns,
               bool display_wrap, Cancel cancel, Writer& out) noexcept -> Expected<void>;

auto emit_slot_children(const OmmlTreeInput& tree, uint32_t parent_idx, uint16_t want_role,
                        Text tag, bool emit_empty, bool strict_ns, Cancel cancel, Writer& out) noexcept
    -> Expected<void> {
    bool any = false;
    for (uint32_t k = tree.nodes[parent_idx].first_child_idx; k != none; k = tree.nodes[k].next_sibling_idx) {
        if (tree.nodes[k].role != want_role) continue;
        if (!any) {
            out << "<m:" << tag << ">";
            any = true;
        }
        if (tree.nodes[k].kind == kOmmlGroup) {
            for (uint32_t g = tree.nodes[k].first_child_idx; g != none; g = tree.nodes[g].next_sibling_idx) {
                if (auto r = emit_node(tree, g, false, strict_ns, false, cancel, out); !r) return r;
            }
        } else {
            if (auto r = emit_node(tree, k, false, strict_ns, false, cancel, out); !r) return r;
        }
    }
    if (any) {
        out << "</m:" << tag << ">";
    } else if (emit_empty) {
        out << "<m:" << tag << "/>";
    }
    return {};
}

bool has_role_child(const OmmlTreeInput& tree, uint32_t parent_idx, uint16_t want_role) noexcept {
    for (uint32_t k = tree.nodes[parent_idx].first_child_idx; k != none; k = tree.nodes[k].next_sibling_idx) {
        if (tree.nodes[k].role == want_role) return true;
    }
    return false;
}

auto emit_node(const OmmlTreeInput& tree, uint32_t idx, bool is_root, bool strict_ns,
               bool display_wrap, Cancel cancel, Writer& out) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    const auto& n = tree.nodes[idx];
    const OmmlProps* p = props_of(tree, n);
    const Text ns = strict_ns ? strict_math : math;

    switch (n.kind) {
    case kOmmlRoot: {
        out << "<m:oMath";
        if (is_root && !display_wrap) out << " xmlns:m=\"" << ns << "\"";
        out << ">";
        for (uint32_t k = n.first_child_idx; k != none; k = tree.nodes[k].next_sibling_idx) {
            if (auto r = emit_node(tree, k, false, strict_ns, false, cancel, out); !r) return r;
        }
        out << "</m:oMath>";
        break;
    }
    case kOmmlRun: {
        out << "<m:r>";
        if (p && p->has_script_style) {
            out << "<m:rPr><m:sty m:val=\"" << kScriptStyles[p->script_style] << "\"/></m:rPr>";
        }
        const Text t = tree.utf8_pool.substr(n.text_offset, n.text_len);
        if (preserve_space(t)) {
            out << "<m:t xml:space=\"preserve\">";
        } else {
            out << "<m:t>";
        }
        out.escape(t);
        out << "</m:t></m:r>";
        break;
    }
    case kOmmlFrac: {
        const uint8_t ft = (p && p->has_frac_type) ? p->frac_type : 0;
        out << "<m:f><m:fPr><m:type m:val=\"" << kFracTypes[ft] << "\"/></m:fPr>";
        if (auto r = emit_slot_children(tree, idx, kRoleNum, "num", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleDen, "den", true, strict_ns, cancel, out); !r) return r;
        out << "</m:f>";
        break;
    }
    case kOmmlRad: {
        const bool has_deg = has_role_child(tree, idx, kRoleDeg);
        const bool hide_deg = (p && p->has_rad_hide_deg) ? (p->rad_hide_deg == kTriYes) : !has_deg;
        out << "<m:rad><m:radPr><m:degHide m:val=\"" << (hide_deg ? "1" : "0") << "\"/></m:radPr>";
        if (hide_deg) {
            out << "<m:deg/>";
        } else {
            if (auto r = emit_slot_children(tree, idx, kRoleDeg, "deg", true, strict_ns, cancel, out); !r) return r;
        }
        if (auto r = emit_slot_children(tree, idx, kRoleRadE, "e", true, strict_ns, cancel, out); !r) return r;
        out << "</m:rad>";
        break;
    }
    case kOmmlSup:
        out << "<m:sSup>";
        if (auto r = emit_slot_children(tree, idx, kRoleBase, "e", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleSup, "sup", true, strict_ns, cancel, out); !r) return r;
        out << "</m:sSup>";
        break;
    case kOmmlSub:
        out << "<m:sSub>";
        if (auto r = emit_slot_children(tree, idx, kRoleBase, "e", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleSub, "sub", true, strict_ns, cancel, out); !r) return r;
        out << "</m:sSub>";
        break;
    case kOmmlSubSup:
        out << "<m:sSubSup>";
        if (auto r = emit_slot_children(tree, idx, kRoleBase, "e", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleSub, "sub", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleSup, "sup", true, strict_ns, cancel, out); !r) return r;
        out << "</m:sSubSup>";
        break;
    case kOmmlMatrix: {
        const uint16_t rows = (p && p->has_matrix_rows) ? p->matrix_rows : 0;
        const uint16_t cols = (p && p->has_matrix_cols) ? p->matrix_cols : 0;
        out << "<m:m><m:mPr><m:mcs><m:mc><m:mcPr><m:count m:val=\"" << cols
            << "\"/><m:mcJc m:val=\"center\"/></m:mcPr></m:mc></m:mcs></m:mPr>";
        uint32_t k = n.first_child_idx;
        for (uint16_t r = 0; r < rows; ++r) {
            out << "<m:mr>";
            for (uint16_t c = 0; c < cols; ++c) {
                if (k == none) return invalid;
                out << "<m:e>";
                if (tree.nodes[k].kind == kOmmlGroup) {
                    for (uint32_t g = tree.nodes[k].first_child_idx; g != none; g = tree.nodes[g].next_sibling_idx) {
                        if (auto res = emit_node(tree, g, false, strict_ns, false, cancel, out); !res) return res;
                    }
                } else {
                    if (auto res = emit_node(tree, k, false, strict_ns, false, cancel, out); !res) return res;
                }
                out << "</m:e>";
                k = tree.nodes[k].next_sibling_idx;
            }
            out << "</m:mr>";
        }
        out << "</m:m>";
        break;
    }
    case kOmmlDelimiter: {
        out << "<m:d>";
        if (p && (p->has_begin_char || p->has_end_char || p->has_delim_grow)) {
            out << "<m:dPr>";
            if (p->has_begin_char) {
                out << "<m:begChr m:val=\"";
                write_chr_attr(out, p->begin_char_utf32);
                out << "\"/>";
            }
            if (p->has_end_char) {
                out << "<m:endChr m:val=\"";
                write_chr_attr(out, p->end_char_utf32);
                out << "\"/>";
            }
            if (p->has_delim_grow && p->delim_grow != 0) {
                out << "<m:grow m:val=\"" << (p->delim_grow == kTriYes ? "1" : "0") << "\"/>";
            }
            out << "</m:dPr>";
        }
        if (auto r = emit_slot_children(tree, idx, kRoleBody, "e", true, strict_ns, cancel, out); !r) return r;
        out << "</m:d>";
        break;
    }
    case kOmmlNary: {
        const uint32_t chr = (p && p->has_begin_char && p->begin_char_utf32 != 0) ? p->begin_char_utf32 : 0x222Bu;
        const bool has_sub = has_role_child(tree, idx, kRoleSub);
        const bool has_sup = has_role_child(tree, idx, kRoleSup);
        out << "<m:nary><m:naryPr><m:chr m:val=\"";
        write_chr_attr(out, chr);
        out << "\"/><m:limLoc m:val=\"undOvr\"/>";
        if (p && p->has_delim_grow && p->delim_grow != 0) {
            out << "<m:grow m:val=\"" << (p->delim_grow == kTriYes ? "1" : "0") << "\"/>";
        }
        if (!has_sub) out << "<m:subHide m:val=\"1\"/>";
        if (!has_sup) out << "<m:supHide m:val=\"1\"/>";
        out << "</m:naryPr>";
        if (auto r = emit_slot_children(tree, idx, kRoleSub, "sub", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleSup, "sup", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleBody, "e", true, strict_ns, cancel, out); !r) return r;
        out << "</m:nary>";
        break;
    }
    case kOmmlLimLow:
        out << "<m:limLow>";
        if (auto r = emit_slot_children(tree, idx, kRoleBase, "e", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleLim, "lim", true, strict_ns, cancel, out); !r) return r;
        out << "</m:limLow>";
        break;
    case kOmmlLimUpp:
        out << "<m:limUpp>";
        if (auto r = emit_slot_children(tree, idx, kRoleBase, "e", true, strict_ns, cancel, out); !r) return r;
        if (auto r = emit_slot_children(tree, idx, kRoleLim, "lim", true, strict_ns, cancel, out); !r) return r;
        out << "</m:limUpp>";
        break;
    case kOmmlGroup:
        for (uint32_t k = n.first_child_idx; k != none; k = tree.nodes[k].next_sibling_idx) {
            if (auto r = emit_node(tree, k, false, strict_ns, false, cancel, out); !r) return r;
        }
        break;
    default:
        return invalid;
    }
    if (!out.good()) return budget;
    return {};
}

bool math_ns(Text s) noexcept { return s == math || s == strict_math; }

struct PoolBuilder {
    Environment& env;
    Vec<OmmlNode> nodes;
    Vec<OmmlProps> props;
    String pool;
    uint32_t depth{};
    uint32_t max_depth{kMaxOmmlDepth};
    bool ok{true};

    explicit PoolBuilder(Environment& e) noexcept
        : env(e), nodes(e.memory, Budget::staging), props(e.memory, Budget::staging),
          pool(e.memory, Budget::staging) {}

    uint32_t add_props(const OmmlProps& p) noexcept {
        if (!ok) return none;
        const uint32_t idx = static_cast<uint32_t>(props.size());
        if (!props.push(p)) { ok = false; return none; }
        return idx;
    }

    uint32_t add_node(uint16_t kind, uint16_t role, uint32_t parent, Text txt, uint32_t props_idx) noexcept {
        if (!ok || nodes.size() >= kMaxOmmlNodes || depth >= max_depth) { ok = false; return none; }
        OmmlNode n{};
        n.kind = kind;
        n.role = role;
        n.parent_idx = parent;
        n.first_child_idx = none;
        n.next_sibling_idx = none;
        n.props_idx = props_idx;
        if (!txt.empty()) {
            n.text_offset = static_cast<uint32_t>(pool.size());
            n.text_len = static_cast<uint32_t>(txt.size());
            if (!pool.append(txt.data(), txt.size())) { ok = false; return none; }
        }
        const uint32_t idx = static_cast<uint32_t>(nodes.size());
        if (!nodes.push(n)) { ok = false; return none; }
        if (parent != none) {
            if (nodes[parent].first_child_idx == none) {
                nodes[parent].first_child_idx = idx;
            } else {
                uint32_t tail = nodes[parent].first_child_idx;
                while (nodes[tail].next_sibling_idx != none) tail = nodes[tail].next_sibling_idx;
                nodes[tail].next_sibling_idx = idx;
            }
        }
        return idx;
    }
};

uint32_t find_math_child(const Xml& x, uint32_t p, Text local) noexcept {
    if (p == none) return none;
    for (uint32_t k = p + 1; k < x[p].next; k = x[k].next) {
        if (math_ns(x[k].ns) && x[k].name == local) return k;
    }
    return none;
}

Text math_val(const Xml& x, uint32_t e) noexcept {
    if (e == none) return {};
    Text v = x.attr(e, "val", x[e].ns);
    if (v.empty()) v = x.attr(e, "val", {});
    return v;
}

bool is_math_off(Text v) noexcept { return v == "0" || equal(v, "false") || equal(v, "off"); }

auto parse_math_children(const Xml& x, uint32_t container, uint16_t role, uint32_t parent,
                         PoolBuilder& pb, Cancel cancel) noexcept -> Expected<void>;

auto parse_math_elem(const Xml& x, uint32_t elem, uint16_t role, uint32_t parent,
                     PoolBuilder& pb, Cancel cancel) noexcept -> Expected<void> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (pb.depth + 1 >= pb.max_depth) return invalid;
    const Element& e = x[elem];
    if (!math_ns(e.ns)) return invalid;

    if (e.name == "r") {
        uint32_t pidx = none;
        const uint32_t rpr = find_math_child(x, elem, "rPr");
        if (rpr != none) {
            const uint32_t sty = find_math_child(x, rpr, "sty");
            if (sty != none) {
                const Text sv = math_val(x, sty);
                OmmlProps p{};
                if (sv == "p") { p.has_script_style = true; p.script_style = 0; pidx = pb.add_props(p); }
                else if (sv == "b") { p.has_script_style = true; p.script_style = 1; pidx = pb.add_props(p); }
                else if (sv == "i") { p.has_script_style = true; p.script_style = 2; pidx = pb.add_props(p); }
                else if (sv == "bi") { p.has_script_style = true; p.script_style = 3; pidx = pb.add_props(p); }
            }
        }
        String text(x.doc.env.memory, Budget::staging);
        for (uint32_t k = elem + 1; k < e.next; k = x[k].next) {
            if (math_ns(x[k].ns) && x[k].name == "t") {
                const Text part = x.text(k);
                if (!part.empty() && !text.append(part.data(), part.size())) return budget;
            }
        }
        pb.add_node(kOmmlRun, role, parent, text.size() ? Text(text.data(), text.size()) : Text{}, pidx);
        return pb.ok ? Expected<void>{} : budget;
    }

    if (e.name == "f") {
        uint32_t pidx = none;
        const uint32_t fpr = find_math_child(x, elem, "fPr");
        if (fpr != none) {
            const uint32_t tp = find_math_child(x, fpr, "type");
            if (tp != none) {
                const Text tv = math_val(x, tp);
                OmmlProps p{};
                p.has_frac_type = true;
                if (tv == "bar") p.frac_type = 0;
                else if (tv == "skw") p.frac_type = 1;
                else if (tv == "lin") p.frac_type = 2;
                else if (tv == "noBar") p.frac_type = 3;
                else return invalid;
                pidx = pb.add_props(p);
            }
        }
        const uint32_t id = pb.add_node(kOmmlFrac, role, parent, {}, pidx);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "num"), kRoleNum, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "den"), kRoleDen, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "rad") {
        const uint32_t deg = find_math_child(x, elem, "deg");
        bool hide_deg = false;
        uint32_t pidx = none;
        const uint32_t rpr = find_math_child(x, elem, "radPr");
        if (rpr != none) {
            const uint32_t dh = find_math_child(x, rpr, "degHide");
            if (dh != none) {
                hide_deg = !is_math_off(math_val(x, dh));
                OmmlProps p{};
                p.has_rad_hide_deg = true;
                p.rad_hide_deg = hide_deg ? kTriYes : kTriNo;
                pidx = pb.add_props(p);
            }
        }
        const uint32_t id = pb.add_node(kOmmlRad, role, parent, {}, pidx);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (!hide_deg && deg != none && deg + 1 < x[deg].next) {
            if (auto r = parse_math_children(x, deg, kRoleDeg, id, pb, cancel); !r) return r;
        }
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleRadE, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "sSup") {
        const uint32_t id = pb.add_node(kOmmlSup, role, parent, {}, none);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleBase, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "sup"), kRoleSup, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "sSub") {
        const uint32_t id = pb.add_node(kOmmlSub, role, parent, {}, none);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleBase, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "sub"), kRoleSub, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "sSubSup") {
        const uint32_t id = pb.add_node(kOmmlSubSup, role, parent, {}, none);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleBase, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "sub"), kRoleSub, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "sup"), kRoleSup, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "d") {
        OmmlProps p{};
        bool has_p = false;
        const uint32_t dpr = find_math_child(x, elem, "dPr");
        if (dpr != none) {
            if (const uint32_t bc = find_math_child(x, dpr, "begChr"); bc != none) {
                uint32_t cp = 0;
                if (!decode_first_utf32(math_val(x, bc), cp)) return invalid;
                p.has_begin_char = true;
                p.begin_char_utf32 = cp;
                has_p = true;
            }
            if (const uint32_t ec = find_math_child(x, dpr, "endChr"); ec != none) {
                uint32_t cp = 0;
                if (!decode_first_utf32(math_val(x, ec), cp)) return invalid;
                p.has_end_char = true;
                p.end_char_utf32 = cp;
                has_p = true;
            }
            if (const uint32_t gr = find_math_child(x, dpr, "grow"); gr != none) {
                p.has_delim_grow = true;
                p.delim_grow = is_math_off(math_val(x, gr)) ? kTriNo : kTriYes;
                has_p = true;
            }
        }
        const uint32_t id = pb.add_node(kOmmlDelimiter, role, parent, {}, has_p ? pb.add_props(p) : none);
        if (!pb.ok) return budget;
        ++pb.depth;
        for (uint32_t k = elem + 1; k < e.next; k = x[k].next) {
            if (math_ns(x[k].ns) && x[k].name == "e") {
                if (auto r = parse_math_children(x, k, kRoleBody, id, pb, cancel); !r) return r;
            }
        }
        --pb.depth;
        return {};
    }

    if (e.name == "m") {
        uint16_t rows = 0;
        uint16_t cols = 0;
        for (uint32_t mr = elem + 1; mr < e.next; mr = x[mr].next) {
            if (!math_ns(x[mr].ns) || x[mr].name != "mr") continue;
            uint16_t c = 0;
            for (uint32_t cell = mr + 1; cell < x[mr].next; cell = x[cell].next) {
                if (math_ns(x[cell].ns) && x[cell].name == "e") ++c;
            }
            if (rows == 0) cols = c;
            else if (c != cols) return invalid;
            ++rows;
        }
        if (rows == 0 || cols == 0 || rows > kMaxMatrixDim || cols > kMaxMatrixDim) return invalid;
        OmmlProps p{};
        p.has_matrix_rows = true;
        p.matrix_rows = rows;
        p.has_matrix_cols = true;
        p.matrix_cols = cols;
        const uint32_t id = pb.add_node(kOmmlMatrix, role, parent, {}, pb.add_props(p));
        if (!pb.ok) return budget;
        ++pb.depth;
        for (uint32_t mr = elem + 1; mr < e.next; mr = x[mr].next) {
            if (!math_ns(x[mr].ns) || x[mr].name != "mr") continue;
            for (uint32_t cell = mr + 1; cell < x[mr].next; cell = x[cell].next) {
                if (!math_ns(x[cell].ns) || x[cell].name != "e") continue;
                uint32_t nkids = 0;
                for (uint32_t k = cell + 1; k < x[cell].next; k = x[k].next) {
                    if (math_ns(x[k].ns)) ++nkids;
                }
                if (nkids == 1) {
                    if (auto r = parse_math_children(x, cell, kRoleBody, id, pb, cancel); !r) return r;
                } else {
                    const uint32_t gid = pb.add_node(kOmmlGroup, kRoleBody, id, {}, none);
                    if (!pb.ok) return budget;
                    ++pb.depth;
                    if (auto r = parse_math_children(x, cell, kRoleBody, gid, pb, cancel); !r) return r;
                    --pb.depth;
                }
            }
        }
        --pb.depth;
        return {};
    }

    if (e.name == "nary") {
        OmmlProps p{};
        bool has_p = false;
        const uint32_t npr = find_math_child(x, elem, "naryPr");
        if (npr != none) {
            if (const uint32_t ch = find_math_child(x, npr, "chr"); ch != none) {
                uint32_t cp = 0;
                if (!decode_first_utf32(math_val(x, ch), cp) || cp == 0) return invalid;
                p.has_begin_char = true;
                p.begin_char_utf32 = cp;
                has_p = true;
            }
            if (const uint32_t gr = find_math_child(x, npr, "grow"); gr != none) {
                p.has_delim_grow = true;
                p.delim_grow = is_math_off(math_val(x, gr)) ? kTriNo : kTriYes;
                has_p = true;
            }
        }
        const uint32_t id = pb.add_node(kOmmlNary, role, parent, {}, has_p ? pb.add_props(p) : none);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (const uint32_t sub = find_math_child(x, elem, "sub"); sub != none && sub + 1 < x[sub].next) {
            if (auto r = parse_math_children(x, sub, kRoleSub, id, pb, cancel); !r) return r;
        }
        if (const uint32_t sup = find_math_child(x, elem, "sup"); sup != none && sup + 1 < x[sup].next) {
            if (auto r = parse_math_children(x, sup, kRoleSup, id, pb, cancel); !r) return r;
        }
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleBody, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    if (e.name == "limLow" || e.name == "limUpp") {
        const uint16_t kind = e.name == "limLow" ? kOmmlLimLow : kOmmlLimUpp;
        const uint32_t id = pb.add_node(kind, role, parent, {}, none);
        if (!pb.ok) return budget;
        ++pb.depth;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "e"), kRoleBase, id, pb, cancel); !r) return r;
        if (auto r = parse_math_children(x, find_math_child(x, elem, "lim"), kRoleLim, id, pb, cancel); !r) return r;
        --pb.depth;
        return {};
    }

    return invalid;
}

auto parse_math_children(const Xml& x, uint32_t container, uint16_t role, uint32_t parent,
                         PoolBuilder& pb, Cancel cancel) noexcept -> Expected<void> {
    if (container == none) return {};
    for (uint32_t k = container + 1; k < x[container].next; k = x[k].next) {
        if (!math_ns(x[k].ns)) continue;
        if (auto r = parse_math_elem(x, k, role, parent, pb, cancel); !r) return r;
    }
    return {};
}

bool utf8_char_boundary(Text s, uint32_t offset) noexcept {
    if (offset > s.size()) return false;
    if (offset == s.size()) return true;
    const uint8_t b = static_cast<uint8_t>(s[offset]);
    return (b & 0xC0) != 0x80;
}

auto insert_inline_at_offset(const Xml& x, uint32_t p, uint32_t byte_offset, Text omml_xml,
                             Writer& out) noexcept -> Expected<void> {
    Paragraph para(x, p);
    if (auto r = para.scan(); !r) return std::unexpected(r.error());
    const Text plain = para.text();
    if (!utf8_char_boundary(plain, byte_offset)) return invalid;

    // Fast boundaries: start or end of paragraph text.
    if (para.tokens.size() == 0) {
        if (byte_offset != 0) return invalid;
        const uint32_t ppr = x.child(p, "pPr");
        const uint32_t at = ppr == none ? x[p].open : x[ppr].next;
        out << x.bytes.substr(0, at) << omml_xml << x.bytes.substr(at);
        return out.good() ? Expected<void>{} : budget;
    }
    if (byte_offset == 0) {
        const uint32_t at = x[para.tokens[0].run].begin;
        out << x.bytes.substr(0, at) << omml_xml << x.bytes.substr(at);
        return out.good() ? Expected<void>{} : budget;
    }
    if (byte_offset == plain.size()) {
        const uint32_t at = x[para.tokens[para.tokens.size() - 1].run].end;
        out << x.bytes.substr(0, at) << omml_xml << x.bytes.substr(at);
        return out.good() ? Expected<void>{} : budget;
    }

    // Locate the token spanning byte_offset.
    for (uint32_t i = 0; i < para.tokens.size(); ++i) {
        const auto& tk = para.tokens[i];
        if (byte_offset == tk.begin) {
            const uint32_t at = x[tk.run].begin;
            out << x.bytes.substr(0, at) << omml_xml << x.bytes.substr(at);
            return out.good() ? Expected<void>{} : budget;
        }
        if (byte_offset > tk.begin && byte_offset < tk.end) {
            if (tk.locked) return conflict;
            const Text full = plain.substr(tk.begin, tk.end - tk.begin);
            const std::size_t rel = byte_offset - tk.begin;
            const Text left = full.substr(0, rel);
            const Text right = full.substr(rel);
            const uint32_t r_idx = tk.run;
            const uint32_t rpr = x.child(r_idx, "rPr");
            const Text r_ns = x[r_idx].ns;
            const Text rpr_raw = rpr == none ? Text{} : x.raw(rpr);
            // Split at the exact text node using the run's original tag prefix so sibling <w:t> elements stay intact.
            out << x.bytes.substr(0, x[tk.node].begin);
            emit_text(out, r_ns, left);
            x.finish(out, r_idx);
            out << omml_xml;
            x.start(out, r_idx);
            out << rpr_raw;
            emit_text(out, r_ns, right);
            out << x.bytes.substr(x[tk.node].end);
            return out.good() ? Expected<void>{} : budget;
        }
    }
    return invalid;
}

} // namespace

auto omml_kind_name(uint16_t kind) noexcept -> Text {
    constexpr Text kNames[] = {
        "ROOT", "RUN", "FRAC", "RAD", "SUP", "SUB", "MATRIX", "DELIMITER",
        "NARY", "SUB_SUP", "LIM_LOW", "LIM_UPP", "GROUP",
    };
    return kind < std::size(kNames) ? kNames[kind] : Text{};
}

auto omml_role_name(uint16_t role) noexcept -> Text {
    constexpr Text kNames[] = {
        "NONE", "BODY", "NUM", "DEN", "RAD_E", "BASE", "SUP", "SUB", "DEG", "LIM",
    };
    return role < std::size(kNames) ? kNames[role] : Text{};
}

auto validate_omml_tree(const OmmlTreeInput& tree, Cancel cancel) noexcept -> Expected<void> {
    if (tree.nodes.empty() || tree.nodes.size() > kMaxOmmlNodes) return invalid;
    if (tree.max_depth_limit == 0 || tree.max_depth_limit > kMaxOmmlDepth) return invalid;
    if (tree.display_mode > kDisplayBlock) return invalid;
    if (!valid_utf8_and_xml_chars(tree.utf8_pool)) return invalid;

    // Validate props pool entries upfront.
    for (std::size_t i = 0; i < tree.props_pool.size(); ++i) {
        const auto& p = tree.props_pool[i];
        if (p.has_begin_char && !valid_utf32_chr(p.begin_char_utf32, false)) return invalid;
        if (p.has_end_char && !valid_utf32_chr(p.end_char_utf32, true)) return invalid;
        if (p.has_matrix_rows && (p.matrix_rows == 0 || p.matrix_rows > kMaxMatrixDim)) return invalid;
        if (p.has_matrix_cols && (p.matrix_cols == 0 || p.matrix_cols > kMaxMatrixDim)) return invalid;
        if (p.has_frac_type && p.frac_type > 3) return invalid;
        if (p.has_delim_grow && p.delim_grow > kTriYes) return invalid;
        if (p.has_rad_hide_deg && p.rad_hide_deg > kTriYes) return invalid;
        if (p.has_script_style && p.script_style > 3) return invalid;
    }

    // O(N) strict preorder, acyclicity, parent/sibling consistency, depth & slot validation.
    struct Frame {
        uint32_t index{};
        int slot_pos{-1};
        uint32_t child_count{};
    };
    Frame stack[kMaxOmmlDepth]{};
    uint32_t depth = 0;
    uint32_t expected = 0;

    for (uint32_t i = 0; i < tree.nodes.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& n = tree.nodes[i];
        if (i != expected || depth >= tree.max_depth_limit) return invalid;
        if (n.kind > kOmmlGroup || n.role > kRoleLim || n.flags != 0) return invalid;
        if ((i == 0) != (n.kind == kOmmlRoot)) return invalid;
        if (i == 0) {
            if (n.role != kRoleNone || n.parent_idx != none || n.next_sibling_idx != none) return invalid;
        } else {
            if (depth == 0 || n.parent_idx != stack[depth - 1].index || n.parent_idx >= i) return invalid;
        }
        if (n.first_child_idx != none && n.first_child_idx <= i) return invalid;
        if (n.next_sibling_idx != none && n.next_sibling_idx <= i) return invalid;
        if ((n.kind == kOmmlRun) != (n.first_child_idx == none)) return invalid;
        if (!valid_span(tree.utf8_pool, n.text_offset, n.text_len)) return invalid;
        if (n.kind != kOmmlRun && n.text_len != 0) return invalid;
        if (n.props_idx != none && n.props_idx >= tree.props_pool.size()) return invalid;

        const OmmlProps* p = props_of(tree, n);
        if (n.kind == kOmmlMatrix) {
            if (!p || !p->has_matrix_rows || !p->has_matrix_cols) return invalid;
            const uint32_t total = uint32_t(p->matrix_rows) * uint32_t(p->matrix_cols);
            if (total == 0 || count_children(tree.nodes, i) != total) return invalid;
        }

        if (depth > 0) {
            Frame& f = stack[depth - 1];
            const auto& parent_node = tree.nodes[f.index];
            const auto slots = allowed_slots(parent_node.kind, props_of(tree, parent_node));
            int found = -1;
            for (uint32_t s = 0; s < slots.count; ++s) {
                if (slots.roles[s] == n.role) {
                    found = static_cast<int>(s);
                    break;
                }
            }
            if (found < 0 || found < f.slot_pos) return invalid;
            f.slot_pos = found;
            ++f.child_count;
        }

        stack[depth++] = {i, -1, 0};
        expected = n.first_child_idx;
        while (depth > 0 && expected == none) {
            const Frame f = stack[--depth];
            const auto& finished = tree.nodes[f.index];
            if (finished.kind != kOmmlRun && f.child_count == 0) return invalid;
            // Require required slots for binary/ternary math constructs.
            if (finished.kind == kOmmlFrac) {
                if (!has_role_child(tree, f.index, kRoleNum) || !has_role_child(tree, f.index, kRoleDen)) return invalid;
            } else if (finished.kind == kOmmlRad) {
                if (!has_role_child(tree, f.index, kRoleRadE)) return invalid;
            } else if (finished.kind == kOmmlSup) {
                if (!has_role_child(tree, f.index, kRoleBase) || !has_role_child(tree, f.index, kRoleSup)) return invalid;
            } else if (finished.kind == kOmmlSub) {
                if (!has_role_child(tree, f.index, kRoleBase) || !has_role_child(tree, f.index, kRoleSub)) return invalid;
            } else if (finished.kind == kOmmlSubSup) {
                if (!has_role_child(tree, f.index, kRoleBase) ||
                    !has_role_child(tree, f.index, kRoleSub) ||
                    !has_role_child(tree, f.index, kRoleSup)) return invalid;
            } else if (finished.kind == kOmmlNary) {
                if (!has_role_child(tree, f.index, kRoleBody)) return invalid;
            } else if (finished.kind == kOmmlLimLow || finished.kind == kOmmlLimUpp) {
                if (!has_role_child(tree, f.index, kRoleBase) || !has_role_child(tree, f.index, kRoleLim)) return invalid;
            }
            expected = finished.next_sibling_idx;
        }
    }
    return (depth == 0 && expected == none) ? Expected<void>{} : invalid;
}

auto serialize_omml(const OmmlTreeInput& tree, bool strict_ns, Cancel cancel, Writer& out) noexcept
    -> Expected<void> {
    if (auto r = validate_omml_tree(tree, cancel); !r) return r;
    const bool display = tree.display_mode == kDisplayBlock;
    const Text ns = strict_ns ? strict_math : math;
    out.reserve(tree.nodes.size() * 40 + 64);
    if (display) out << "<m:oMathPara xmlns:m=\"" << ns << "\">";
    if (auto r = emit_node(tree, 0, true, strict_ns, display, cancel, out); !r) return r;
    if (display) out << "</m:oMathPara>";
    return out.good() ? Expected<void>{} : budget;
}

auto parse_omml_xml(const Document& doc, const Xml& x, uint32_t root_idx, Text block_id,
                    WordOmmlInspection& out, WordOmmlEquation& eq) noexcept -> Expected<void> {
    const Element& root_el = x[root_idx];
    if (!math_ns(root_el.ns)) return invalid;
    const bool is_para = root_el.name == "oMathPara";
    uint32_t omath_idx = root_idx;
    if (is_para) {
        omath_idx = find_math_child(x, root_idx, "oMath");
        if (omath_idx == none) return invalid;
    } else if (root_el.name != "oMath") {
        return invalid;
    }

    PoolBuilder pb(doc.env);
    pb.add_node(kOmmlRoot, kRoleNone, none, {}, none);
    if (!pb.ok) return budget;
    pb.depth = 1;
    if (auto r = parse_math_children(x, omath_idx, kRoleBody, 0, pb, doc.cancel); !r) return r;
    pb.depth = 0;

    eq.display_mode = is_para ? kDisplayBlock : kDisplayInline;
    auto bid = copy(out.arena, block_id);
    if (!bid) return std::unexpected(bid.error());
    eq.block_id = *bid;
    auto raw = copy(out.arena, x.raw(root_idx));
    if (!raw) return std::unexpected(raw.error());
    eq.raw_xml = *raw;
    auto pool_copy = copy(out.arena, pb.pool.size() ? Text(pb.pool.data(), pb.pool.size()) : Text{});
    if (!pool_copy) return std::unexpected(pool_copy.error());
    eq.utf8_pool = *pool_copy;

    if (pb.nodes.size() > 0) {
        auto mem = out.arena.take(pb.nodes.size() * sizeof(OmmlNode), alignof(OmmlNode));
        if (!mem) return std::unexpected(mem.error());
        auto* dst = static_cast<OmmlNode*>(*mem);
        std::memcpy(dst, pb.nodes.data(), pb.nodes.size() * sizeof(OmmlNode));
        eq.nodes = {dst, pb.nodes.size()};
    }
    if (pb.props.size() > 0) {
        auto mem = out.arena.take(pb.props.size() * sizeof(OmmlProps), alignof(OmmlProps));
        if (!mem) return std::unexpected(mem.error());
        auto* dst = static_cast<OmmlProps*>(*mem);
        std::memcpy(dst, pb.props.data(), pb.props.size() * sizeof(OmmlProps));
        eq.props_pool = {dst, pb.props.size()};
    }
    return {};
}

} // namespace ox::word

namespace ox {

auto Document::insert_word_omml(HybridTxEngine* writer, const WordOmmlInsert& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (opt.insert_position > kInsertAtOffset) return invalid;
    if (opt.insert_position == kInsertAtOffset) {
        if (!opt.has_offset || opt.tree.display_mode == kDisplayBlock) return invalid;
    } else if (opt.has_offset) {
        return invalid;
    }

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const Xml& x = story.xml;
    const auto para_res = x.paragraph(opt.anchor_locator);
    if (!para_res) return std::unexpected(para_res.error());
    const uint32_t p = *para_res;
    const bool strict_ns = x[0].ns == strict;

    Writer omml(env);
    if (auto r = serialize_omml(opt.tree, strict_ns, cancel, omml); !r) return std::unexpected(r.error());

    Writer out(env);
    out.reserve(x.bytes.size() + omml.text().size() + 64);

    if (opt.insert_position == kInsertAtOffset) {
        if (auto r = insert_inline_at_offset(x, p, opt.char_offset_utf8, omml.text(), out); !r)
            return std::unexpected(r.error());
    } else if (opt.tree.display_mode == kDisplayBlock) {
        const uint32_t at = (opt.insert_position == kInsertBefore) ? x[p].begin : x[p].end;
        out << x.bytes.substr(0, at);
        start_word(out, x[0].ns, "p");
        if (auto r = word::author_id(out, "w", x.ids, arena); !r) return std::unexpected(r.error());
        out << ">" << omml.text() << "</w:p>";
        out << x.bytes.substr(at);
    } else if (opt.insert_position == kInsertBefore) {
        const uint32_t ppr = x.child(p, "pPr");
        const uint32_t at = ppr == none ? x[p].open : x[ppr].next;
        out << x.bytes.substr(0, at) << omml.text() << x.bytes.substr(at);
    } else {
        const uint32_t at = x[p].close;
        out << x.bytes.substr(0, at) << omml.text() << x.bytes.substr(at);
    }

    if (!out.good()) return budget;
    if (auto r = write_xml(writer, story.uri, out.text(), cancel); !r)
        return std::unexpected(r.error());
    return 1u;
}

auto Document::inspect_word_omml(Text anchor_locator, WordOmmlInspection& out) const noexcept
    -> Expected<void> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (anchor_locator.empty()) return invalid;

    if (!packaged()) {
        if (anchor_locator != "p:0" && anchor_locator != "document" && anchor_locator != "*") return stale;
        const Text raw = math_.text();
        if (raw.empty()) return {};
        Xml x(*this, out.arena);
        if (auto r = x.parse(raw); !r) return std::unexpected(r.error());
        WordOmmlEquation eq{};
        if (auto r = parse_omml_xml(*this, x, 0, "p:0", out, eq); !r) return std::unexpected(r.error());
        if (!out.equations.push(eq)) return budget;
        return {};
    }

    MainStory story(*this, out.arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const Xml& x = story.xml;

    const bool all_body = (anchor_locator == "document" || anchor_locator == "*");
    uint32_t target_p = none;
    if (!all_body) {
        auto pr = x.paragraph(anchor_locator);
        if (!pr) return std::unexpected(pr.error());
        target_p = *pr;
    }

    uint32_t ordinal = 0;
    for (uint32_t i = story.body + 1; i < x[story.body].next; ++i) {
        if (x[i].is("p")) {
            const uint32_t ord = ordinal++;
            if (!all_body && i != target_p) continue;
            auto bid = x.block_id(i, ord);
            if (!bid) return std::unexpected(bid.error());
            for (uint32_t k = i + 1; k < x[i].next; k = x[k].next) {
                if (!math_ns(x[k].ns)) continue;
                if (x[k].name != "oMathPara" && x[k].name != "oMath") continue;
                WordOmmlEquation eq{};
                if (auto r = parse_omml_xml(*this, x, k, *bid, out, eq); !r) return std::unexpected(r.error());
                if (!out.equations.push(eq)) return budget;
            }
            if (!all_body) break;
        }
    }
    return {};
}

auto Document::set_fragment_math(const OmmlTreeInput& tree) noexcept -> Expected<void> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    Writer out(env);
    if (auto r = serialize_omml(tree, false, cancel, out); !r) return std::unexpected(r.error());
    return replace(math_, out.text());
}

} // namespace ox
