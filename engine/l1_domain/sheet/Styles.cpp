/**
 * @file Styles.cpp
 * @brief Deduplicated SpreadsheetML stylesheet management, cell formatting, and style inspection.
 */

#include "Worksheet.hpp"
#include "ox/SheetRenderTypes.hpp"
#include "../RowIndex.hpp"
#include "../XmlWriter.hpp"
#include "../tx/PackageRoot.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

namespace ox {
namespace {
using namespace sheet;
using Event = opc::Event;
using Kind = Event::Kind;

bool spreadsheet_ns(const Event& e) noexcept {
    return e.ns() == "http://schemas.openxmlformats.org/spreadsheetml/2006/main" ||
           e.ns() == "http://purl.oclc.org/ooxml/spreadsheetml/main";
}

char ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

void write_ref(Writer& out, unsigned row, unsigned col) noexcept {
    char letters[3];
    unsigned n = 3;
    for (++col; col; col /= 26) {
        --col;
        letters[--n] = static_cast<char>('A' + col % 26);
    }
    out << Text(letters + n, 3 - n) << row + 1;
}

Text raw_attr(Text xml, Text name) noexcept {
    std::size_t pos = xml.find_first_of(" \t\r\n/>");
    while (pos < xml.size()) {
        auto key = xml.find_first_not_of(" \t\r\n", pos);
        if (key == Text::npos || xml[key] == '/' || xml[key] == '>') break;
        auto split = xml.find_first_of("= \t\r\n", key);
        auto quote = xml.find_first_of("\"'", split);
        if (quote == Text::npos) break;
        auto end = xml.find(xml[quote], quote + 1);
        if (end == Text::npos) break;
        if (xml.substr(key, split - key) == name) return xml.substr(pos, end + 1 - pos);
        pos = end + 1;
    }
    return {};
}

// Normalize #RRGGBB / RRGGBB / AARRGGBB to uppercase 8-hex AARRGGBB.
auto normalize_argb(SlabArena& arena, Text raw) noexcept -> Expected<Text> {
    if (raw.empty()) return Text{};
    if (raw.front() == '#') raw.remove_prefix(1);
    if (raw.size() != 6 && raw.size() != 8) return invalid;
    char buf[8];
    std::size_t dst = 0;
    if (raw.size() == 6) {
        buf[0] = 'F';
        buf[1] = 'F';
        dst = 2;
    }
    for (char c : raw) {
        if (c >= '0' && c <= '9') buf[dst++] = c;
        else if (c >= 'A' && c <= 'F') buf[dst++] = c;
        else if (c >= 'a' && c <= 'f') buf[dst++] = static_cast<char>(c - 32);
        else return invalid;
    }
    return keep(arena, Text(buf, 8));
}

Text builtin_numfmt_code(uint32_t id) noexcept {
    switch (id) {
    case 0: return "General";
    case 1: return "0";
    case 2: return "0.00";
    case 3: return "#,##0";
    case 4: return "#,##0.00";
    case 9: return "0%";
    case 10: return "0.00%";
    case 11: return "0.00E+00";
    case 14: return "mm-dd-yy";
    case 15: return "d-mmm-yy";
    case 22: return "m/d/yy h:mm";
    case 49: return "@";
    default: return {};
    }
}

bool find_builtin_numfmt_id(Text code, uint32_t& id) noexcept {
    constexpr uint32_t kIds[] = {0, 1, 2, 3, 4, 9, 10, 11, 14, 15, 22, 49};
    for (uint32_t cand : kIds) {
        if (builtin_numfmt_code(cand) == code) {
            id = cand;
            return true;
        }
    }
    return false;
}

struct NumFmtDef {
    uint32_t id{};
    Text code;
};

struct FontDef {
    Text name;
    double size{11.0};
    bool has_size{true};
    bool bold{}, italic{}, underline{}, strike{};
    Text color;
    Text raw_xml; // Preserved verbatim for unmodified parsed entries.
    bool operator==(const FontDef& o) const noexcept {
        return name == o.name && has_size == o.has_size &&
               (!has_size || std::fabs(size - o.size) < 1e-6) &&
               bold == o.bold && italic == o.italic && underline == o.underline &&
               strike == o.strike && color == o.color;
    }
};

struct FillDef {
    Text pattern;
    Text fg_color;
    Text raw_xml;
    bool operator==(const FillDef& o) const noexcept {
        return pattern == o.pattern && fg_color == o.fg_color;
    }
};

struct BorderDef {
    Text top, bottom, left, right;
    Text color;
    Text raw_xml;
    bool operator==(const BorderDef& o) const noexcept {
        return top == o.top && bottom == o.bottom && left == o.left &&
               right == o.right && color == o.color;
    }
};

struct XfDef {
    uint32_t num_fmt_id{};
    uint32_t font_id{};
    uint32_t fill_id{};
    uint32_t border_id{};
    uint32_t xf_id{};
    bool apply_num_fmt{}, apply_font{}, apply_fill{}, apply_border{}, apply_alignment{}, apply_protection{};
    bool has_apply_num_fmt{}, has_apply_font{}, has_apply_fill{}, has_apply_border{}, has_apply_alignment{};
    Text horizontal, vertical;
    bool wrap_text{};
    int32_t indent{};
    bool has_indent{};
    int8_t locked{-1}, hidden{-1};
    Text raw_xml;
    bool same_style(const XfDef& o) const noexcept {
        return num_fmt_id == o.num_fmt_id && font_id == o.font_id &&
               fill_id == o.fill_id && border_id == o.border_id &&
               xf_id == o.xf_id &&
               apply_num_fmt == o.apply_num_fmt && apply_font == o.apply_font &&
               apply_fill == o.apply_fill && apply_border == o.apply_border &&
               apply_alignment == o.apply_alignment && apply_protection == o.apply_protection &&
               horizontal == o.horizontal && vertical == o.vertical &&
               wrap_text == o.wrap_text && has_indent == o.has_indent &&
               (!has_indent || indent == o.indent) &&
               locked == o.locked && hidden == o.hidden;
    }
};

template<class... T>
std::size_t style_hash(T... fields) noexcept {
    std::size_t h = 0;
    ((h ^= std::hash<T>{}(fields) + 0x9e3779b9u + (h << 6) + (h >> 2)), ...);
    return h;
}

auto style_key(const FontDef& f, double delta = 0) noexcept {
    // Equality tolerates a size difference of less than 1e-6. Look in
    // adjacent size buckets at a boundary, retaining the earliest match.
    const auto bucket = f.has_size ? std::floor((f.size + delta) * 1000.) : 0.;
    return style_hash(f.name, f.color, f.has_size, bucket, f.bold, f.italic, f.underline, f.strike);
}
auto style_key(const FillDef& f) noexcept { return style_hash(f.pattern, f.fg_color); }
auto style_key(const BorderDef& b) noexcept { return style_hash(b.top, b.bottom, b.left, b.right, b.color); }
auto style_key(const XfDef& x) noexcept {
    return style_hash(x.num_fmt_id, x.font_id, x.fill_id, x.border_id, x.xf_id,
        x.apply_num_fmt, x.apply_font, x.apply_fill, x.apply_border, x.apply_alignment,
        x.apply_protection, x.horizontal, x.vertical, x.wrap_text, x.has_indent,
        x.has_indent ? x.indent : 0, x.locked, x.hidden);
}

struct StylesheetModel {
    Environment& env;
    SlabArena arena;
    Vec<NumFmtDef> num_fmts;
    Vec<FontDef> fonts;
    Vec<FillDef> fills;
    Vec<BorderDef> borders;
    Vec<XfDef> xfs;
    HashMap<uint32_t, uint32_t> format_ids{env.memory, Budget::staging};
    RowIndex codes{env.memory}, font_index{env.memory}, fill_index{env.memory},
             border_index{env.memory}, xf_index{env.memory};
    Text root_open_tag;      // Preserved unprefixed <styleSheet ...> opening tag (namespaces, mc:Ignorable).
    Text cell_style_xfs_xml; // Preserved <cellStyleXfs>...</cellStyleXfs> block when non-empty.
    Text tail_xml;           // Any extra sections after </cellXfs> (cellStyles, dxfs, tableStyles, etc.)
    uint32_t next_custom_num_fmt{164};
    bool dirty{};

    explicit StylesheetModel(Environment& e) noexcept
        : env(e), arena(e.memory, Budget::staging),
          num_fmts(e.memory, Budget::staging), fonts(e.memory, Budget::staging),
          fills(e.memory, Budget::staging), borders(e.memory, Budget::staging),
          xfs(e.memory, Budget::staging) {}

    auto init_defaults() noexcept -> Expected<void> {
        FontDef f{};
        f.name = "Calibri";
        f.size = 11.0;
        f.has_size = true;
        if (auto r = fonts.push(f); !r) return r;
        FillDef fill0{};
        fill0.pattern = "none";
        FillDef fill1{};
        fill1.pattern = "gray125";
        if (auto r = fills.push(fill0); !r) return r;
        if (auto r = fills.push(fill1); !r) return r;
        BorderDef b{};
        if (auto r = borders.push(b); !r) return r;
        XfDef xf{};
        if (auto r = xfs.push(xf); !r) return r;
        return {};
    }

    auto parse(Text xml, Cancel cancel) noexcept -> Expected<void> {
        if (xml.empty()) return init_defaults();
        opc::XmlPull pull;
        if (auto r = pull.open(env.memory, xml, {.cancel = cancel}); !r) return r;

        enum class Sec { None, NumFmts, Fonts, Fills, Borders, CellStyleXfs, CellXfs };
        Sec sec = Sec::None;
        FontDef cur_font{};
        FillDef cur_fill{};
        BorderDef cur_border{};
        XfDef cur_xf{};
        std::size_t item_start = 0;
        std::size_t cell_style_xfs_start = 0;
        uint32_t cell_style_xf_count = 0;
        Text cur_border_side;
        bool in_item = false;

        for (;;) {
            auto e = pull.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind == Kind::Start && spreadsheet_ns(*e)) {
                if (e->depth == 1 && e->local() == "styleSheet") {
                    if (e->bytes.starts_with("<styleSheet") && !e->bytes.ends_with("/>")) {
                        auto tag = keep(arena, e->bytes);
                        if (!tag) return std::unexpected(tag.error());
                        root_open_tag = *tag;
                    }
                    continue;
                }
                if (e->depth == 2) {
                    if (e->local() == "numFmts") sec = Sec::NumFmts;
                    else if (e->local() == "fonts") sec = Sec::Fonts;
                    else if (e->local() == "fills") sec = Sec::Fills;
                    else if (e->local() == "borders") sec = Sec::Borders;
                    else if (e->local() == "cellStyleXfs") {
                        sec = Sec::CellStyleXfs;
                        cell_style_xfs_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                        cell_style_xf_count = 0;
                    }
                    else if (e->local() == "cellXfs") sec = Sec::CellXfs;
                    else sec = Sec::None;
                    continue;
                }
                if (e->depth == 3) {
                    if (sec == Sec::CellStyleXfs) {
                        if (e->local() == "xf") ++cell_style_xf_count;
                        continue;
                    }
                    item_start = static_cast<std::size_t>(e->bytes.data() - xml.data());
                    if (sec == Sec::NumFmts && e->local() == "numFmt") {
                        unsigned id = 0;
                        if (number(e->attr("numFmtId"), id)) {
                            auto code = keep(arena, e->attr("formatCode"));
                            if (!code) return std::unexpected(code.error());
                            if (auto r = append_format(id, *code); !r) return r;
                            if (id >= next_custom_num_fmt) next_custom_num_fmt = id == UINT32_MAX ? id : id + 1;
                        }
                    } else if (sec == Sec::Fonts && e->local() == "font") {
                        cur_font = FontDef{};
                        cur_font.has_size = false;
                        in_item = true;
                    } else if (sec == Sec::Fills && e->local() == "fill") {
                        cur_fill = FillDef{};
                        in_item = true;
                    } else if (sec == Sec::Borders && e->local() == "border") {
                        cur_border = BorderDef{};
                        in_item = true;
                    } else if (sec == Sec::CellXfs && e->local() == "xf") {
                        cur_xf = XfDef{};
                        unsigned v = 0;
                        if (number(e->attr("numFmtId"), v)) cur_xf.num_fmt_id = v;
                        if (number(e->attr("fontId"), v)) cur_xf.font_id = v;
                        if (number(e->attr("fillId"), v)) cur_xf.fill_id = v;
                        if (number(e->attr("borderId"), v)) cur_xf.border_id = v;
                        if (number(e->attr("xfId"), v)) cur_xf.xf_id = v;
                        const Text anf = e->attr("applyNumberFormat");
                        const Text af = e->attr("applyFont");
                        const Text afl = e->attr("applyFill");
                        const Text ab = e->attr("applyBorder");
                        const Text aa = e->attr("applyAlignment");
                        cur_xf.has_apply_num_fmt = !anf.empty();
                        cur_xf.has_apply_font = !af.empty();
                        cur_xf.has_apply_fill = !afl.empty();
                        cur_xf.has_apply_border = !ab.empty();
                        cur_xf.has_apply_alignment = !aa.empty();
                        cur_xf.apply_num_fmt = anf == "1" || anf == "true";
                        cur_xf.apply_font = af == "1" || af == "true";
                        cur_xf.apply_fill = afl == "1" || afl == "true";
                        cur_xf.apply_border = ab == "1" || ab == "true";
                        cur_xf.apply_alignment = aa == "1" || aa == "true";
                        cur_xf.apply_protection = e->attr("applyProtection") == "1" || e->attr("applyProtection") == "true";
                        in_item = true;
                    }
                    continue;
                }
                if (in_item && e->depth >= 4) {
                    if (sec == Sec::Fonts && e->depth == 4) {
                        if (e->local() == "b") cur_font.bold = e->attr("val") != "0" && e->attr("val") != "false";
                        else if (e->local() == "i") cur_font.italic = e->attr("val") != "0" && e->attr("val") != "false";
                        else if (e->local() == "u") cur_font.underline = e->attr("val") != "none";
                        else if (e->local() == "strike") cur_font.strike = e->attr("val") != "0" && e->attr("val") != "false";
                        else if (e->local() == "name") {
                            auto n = keep(arena, e->attr("val"));
                            if (!n) return std::unexpected(n.error());
                            cur_font.name = *n;
                        } else if (e->local() == "sz") {
                            Text sv = e->attr("val");
                            double d = 0.0;
                            auto [p, ec] = openxml::numeric::from_chars(sv.data(), sv.data() + sv.size(), d);
                            if (ec == std::errc{} && p == sv.data() + sv.size() && std::isfinite(d)) {
                                cur_font.size = d;
                                cur_font.has_size = true;
                            }
                        } else if (e->local() == "color") {
                            Text rgb = e->attr("rgb");
                            if (!rgb.empty()) {
                                auto c = keep(arena, rgb);
                                if (!c) return std::unexpected(c.error());
                                cur_font.color = *c;
                            }
                        }
                    } else if (sec == Sec::Fills) {
                        if (e->depth == 4 && e->local() == "patternFill") {
                            auto pt = keep(arena, e->attr("patternType"));
                            if (!pt) return std::unexpected(pt.error());
                            cur_fill.pattern = *pt;
                        } else if (e->depth == 5 && e->local() == "fgColor") {
                            Text rgb = e->attr("rgb");
                            if (!rgb.empty()) {
                                auto c = keep(arena, rgb);
                                if (!c) return std::unexpected(c.error());
                                cur_fill.fg_color = *c;
                            }
                        }
                    } else if (sec == Sec::Borders) {
                        if (e->depth == 4) {
                            cur_border_side = e->local();
                            Text st = e->attr("style");
                            if (!st.empty()) {
                                auto s = keep(arena, st);
                                if (!s) return std::unexpected(s.error());
                                if (cur_border_side == "top") cur_border.top = *s;
                                else if (cur_border_side == "bottom") cur_border.bottom = *s;
                                else if (cur_border_side == "left") cur_border.left = *s;
                                else if (cur_border_side == "right") cur_border.right = *s;
                            }
                        } else if (e->depth == 5 && e->local() == "color") {
                            Text rgb = e->attr("rgb");
                            if (!rgb.empty() && cur_border.color.empty()) {
                                auto c = keep(arena, rgb);
                                if (!c) return std::unexpected(c.error());
                                cur_border.color = *c;
                            }
                        }
                    } else if (sec == Sec::CellXfs && e->depth == 4) {
                        if (e->local() == "alignment") {
                            auto h = keep(arena, e->attr("horizontal"));
                            auto v = keep(arena, e->attr("vertical"));
                            if (!h || !v) return budget;
                            cur_xf.horizontal = *h;
                            cur_xf.vertical = *v;
                            cur_xf.wrap_text = e->attr("wrapText") == "1" || e->attr("wrapText") == "true";
                            unsigned ind = 0;
                            if (number(e->attr("indent"), ind)) {
                                cur_xf.indent = static_cast<int32_t>(ind);
                                cur_xf.has_indent = true;
                            }
                        } else if (e->local() == "protection") {
                            Text l = e->attr("locked");
                            Text h = e->attr("hidden");
                            if (!l.empty()) cur_xf.locked = (l == "1" || l == "true") ? 1 : 0;
                            if (!h.empty()) cur_xf.hidden = (h == "1" || h == "true") ? 1 : 0;
                        }
                    }
                }
            } else if (e->kind == Kind::End && spreadsheet_ns(*e)) {
                if (e->depth == 2) {
                    if (sec == Sec::CellStyleXfs) {
                        const std::size_t end_pos = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - xml.data());
                        if (cell_style_xf_count > 0 && end_pos > cell_style_xfs_start) {
                            auto csx = keep(arena, xml.substr(cell_style_xfs_start, end_pos - cell_style_xfs_start));
                            if (!csx) return std::unexpected(csx.error());
                            cell_style_xfs_xml = *csx;
                        }
                    } else if (sec == Sec::CellXfs) {
                        const std::size_t after = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - xml.data());
                        const std::size_t close_root = xml.rfind("</styleSheet>");
                        if (close_root != Text::npos && close_root > after) {
                            auto t = keep(arena, xml.substr(after, close_root - after));
                            if (!t) return std::unexpected(t.error());
                            tail_xml = *t;
                        }
                    }
                    sec = Sec::None;
                } else if (e->depth == 3 && in_item) {
                    const std::size_t end_pos = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - xml.data());
                    auto raw = keep(arena, xml.substr(item_start, end_pos - item_start));
                    if (!raw) return std::unexpected(raw.error());
                    if (sec == Sec::Fonts) {
                        cur_font.raw_xml = *raw;
                        if (auto r = fonts.push(cur_font); !r) return r;
                    } else if (sec == Sec::Fills) {
                        cur_fill.raw_xml = *raw;
                        if (auto r = fills.push(cur_fill); !r) return r;
                    } else if (sec == Sec::Borders) {
                        cur_border.raw_xml = *raw;
                        if (auto r = borders.push(cur_border); !r) return r;
                    } else if (sec == Sec::CellXfs) {
                        cur_xf.raw_xml = *raw;
                        if (auto r = xfs.push(cur_xf); !r) return r;
                    }
                    in_item = false;
                }
            }
        }
        if (fonts.size() == 0 || fills.size() == 0 || borders.size() == 0 || xfs.size() == 0) {
            if (fonts.size() == 0) {
                FontDef f{};
                f.name = "Calibri";
                if (auto r = fonts.push(f); !r) return r;
            }
            if (fills.size() == 0) {
                FillDef f0{}; f0.pattern = "none";
                if (auto r = fills.push(f0); !r) return r;
            }
            if (borders.size() == 0) {
                if (auto r = borders.push(BorderDef{}); !r) return r;
            }
            if (xfs.size() == 0) {
                if (auto r = xfs.push(XfDef{}); !r) return r;
            }
        }
        return {};
    }

    auto append_format(uint32_t id, Text code) noexcept -> Expected<void> {
        if (num_fmts.size() >= UINT32_MAX) return budget;
        if (!format_ids.insert(id, static_cast<uint32_t>(num_fmts.size()))) return budget;
        return num_fmts.push({id, code});
    }

    Text resolve_numfmt_code(uint32_t id) const noexcept {
        if (auto i = format_ids.find(id)) return num_fmts[*i].code;
        return builtin_numfmt_code(id);
    }

    auto intern_numfmt(Text code) noexcept -> Expected<uint32_t> {
        uint32_t builtin = 0;
        if (find_builtin_numfmt_id(code, builtin)) return builtin;
        auto key = [&](uint32_t i) { return num_fmts[i].code; };
        if (!codes.index_text(num_fmts.size(), key)) return budget;
        auto i = codes.find_text(code, key);
        if (i != UINT32_MAX) return num_fmts[i].id;
        if (next_custom_num_fmt == UINT32_MAX) return budget;
        const uint32_t id = next_custom_num_fmt++;
        if (auto r = append_format(id, code); !r) return std::unexpected(r.error());
        dirty = true;
        return id;
    }

    template<class T>
    auto intern(Vec<T>& values, RowIndex& index, const T& target) noexcept -> Expected<uint32_t> {
        auto equal = [](const T& a, const T& b) {
            if constexpr (std::is_same_v<T, XfDef>) return a.same_style(b);
            else return a == b;
        };
        if (!index.sync(values.size(), [&](auto i) { return style_key(values[i]); },
                [&](auto i, auto j) {
                    // Approximate equality is not transitive. Keep distinct
                    // sizes available for future comparisons.
                    if constexpr (std::is_same_v<T, FontDef>)
                        if (values[i].size != values[j].size) return false;
                    return equal(values[i], values[j]);
                })) return budget;
        auto match = [&](auto i) { return equal(values[i], target); };
        const auto hash = style_key(target);
        auto id = index.find(hash, match);
        if constexpr (std::is_same_v<T, FontDef>) {
            for (const auto delta : {-1e-6, 1e-6}) {
                const auto other = style_key(target, delta);
                if (other != hash) id = std::min(id, index.find(other, match));
            }
        }
        if (id != UINT32_MAX) return id;
        if (values.size() >= UINT32_MAX || (std::is_same_v<T, XfDef> && values.size() >= 65490u)) return budget;
        auto copy = target;
        copy.raw_xml = {};
        if (auto r = values.push(copy); !r) return std::unexpected(r.error());
        dirty = true;
        return static_cast<uint32_t>(values.size() - 1);
    }

    auto intern_font(const FontDef& f) noexcept { return intern(fonts, font_index, f); }
    auto intern_fill(const FillDef& f) noexcept { return intern(fills, fill_index, f); }
    auto intern_border(const BorderDef& b) noexcept { return intern(borders, border_index, b); }
    auto intern_xf(const XfDef& x) noexcept { return intern(xfs, xf_index, x); }

    // Specs are borrowed for the duration of serialization, like the
    // source model used in a merge. Only normalized colors need storage.
    auto apply_spec(uint32_t base_xf_id, const SheetStyleSpec& spec) noexcept -> Expected<uint32_t> {
        const uint32_t idx = (spec.clear_existing || base_xf_id >= xfs.size()) ? 0u : base_xf_id;
        XfDef next = xfs[idx];
        next.raw_xml = {};

        if (spec.has_number_format && !spec.number_format.empty()) {
            auto nf = intern_numfmt(spec.number_format);
            if (!nf) return std::unexpected(nf.error());
            next.num_fmt_id = *nf;
            next.apply_num_fmt = true;
        }

        if (spec.has_font) {
            FontDef f = next.font_id < fonts.size() ? fonts[next.font_id] : FontDef{};
            f.raw_xml = {};
            if (!spec.font_name.empty()) {
                f.name = spec.font_name;
            }
            if (spec.has_font_size) {
                if (!std::isfinite(spec.font_size) || spec.font_size <= 0.0 || spec.font_size > 409.0)
                    return invalid;
                f.size = spec.font_size;
                f.has_size = true;
            }
            if (spec.bold >= 0) f.bold = spec.bold != 0;
            if (spec.italic >= 0) f.italic = spec.italic != 0;
            if (spec.underline >= 0) f.underline = spec.underline != 0;
            if (spec.strike >= 0) f.strike = spec.strike != 0;
            if (!spec.font_color.empty()) {
                auto c = normalize_argb(arena, spec.font_color);
                if (!c) return std::unexpected(c.error());
                f.color = *c;
            }
            auto fid = intern_font(f);
            if (!fid) return std::unexpected(fid.error());
            next.font_id = *fid;
            next.apply_font = true;
        }

        if (spec.has_fill) {
            FillDef fill = next.fill_id < fills.size() ? fills[next.fill_id] : FillDef{};
            fill.raw_xml = {};
            if (!spec.fill_pattern.empty()) {
                fill.pattern = spec.fill_pattern;
            } else if (!spec.fill_color.empty()) {
                fill.pattern = "solid";
            }
            if (!spec.fill_color.empty()) {
                auto c = normalize_argb(arena, spec.fill_color);
                if (!c) return std::unexpected(c.error());
                fill.fg_color = *c;
            }
            auto fid = intern_fill(fill);
            if (!fid) return std::unexpected(fid.error());
            next.fill_id = *fid;
            next.apply_fill = true;
        }

        if (spec.has_border) {
            BorderDef b = next.border_id < borders.size() ? borders[next.border_id] : BorderDef{};
            b.raw_xml = {};
            if (!spec.border_style.empty()) {
                b.top = b.bottom = b.left = b.right = spec.border_style;
            }
            if (!spec.border_top.empty()) { b.top = spec.border_top; }
            if (!spec.border_bottom.empty()) { b.bottom = spec.border_bottom; }
            if (!spec.border_left.empty()) { b.left = spec.border_left; }
            if (!spec.border_right.empty()) { b.right = spec.border_right; }
            if (!spec.border_color.empty()) {
                auto c = normalize_argb(arena, spec.border_color);
                if (!c) return std::unexpected(c.error());
                b.color = *c;
            }
            auto bid = intern_border(b);
            if (!bid) return std::unexpected(bid.error());
            next.border_id = *bid;
            next.apply_border = true;
        }

        if (spec.has_alignment) {
            if (!spec.horizontal.empty()) {
                next.horizontal = spec.horizontal;
            }
            if (!spec.vertical.empty()) {
                next.vertical = spec.vertical;
            }
            if (spec.wrap_text >= 0) next.wrap_text = spec.wrap_text != 0;
            if (spec.has_indent) {
                if (spec.indent < 0 || spec.indent > 250) return invalid;
                next.indent = spec.indent;
                next.has_indent = true;
            }
            next.apply_alignment = true;
        }

        if (spec.has_protection) {
            if (spec.locked >= 0) next.locked = spec.locked;
            if (spec.hidden >= 0) next.hidden = spec.hidden;
            next.apply_protection = true;
        }

        return intern_xf(next);
    }

    auto serialize(String& dest) const noexcept -> Expected<void> {
        Writer out(env);
        out << R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)";
        if (!root_open_tag.empty()) out << root_open_tag;
        else out << R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">)";

        if (num_fmts.size() > 0) {
            out << "<numFmts count=\"" << num_fmts.size() << "\">";
            for (std::size_t i = 0; i < num_fmts.size(); ++i) {
                out << "<numFmt numFmtId=\"" << num_fmts[i].id << "\" formatCode=\"";
                out.escape_attr(num_fmts[i].code);
                out << "\"/>";
            }
            out << "</numFmts>";
        }

        out << "<fonts count=\"" << fonts.size() << "\">";
        for (std::size_t i = 0; i < fonts.size(); ++i) {
            const auto& f = fonts[i];
            if (!f.raw_xml.empty()) {
                out << f.raw_xml;
                continue;
            }
            out << "<font>";
            if (f.bold) out << "<b/>";
            if (f.italic) out << "<i/>";
            if (f.strike) out << "<strike/>";
            if (f.underline) out << "<u/>";
            if (f.has_size) out << "<sz val=\"" << f.size << "\"/>";
            if (!f.color.empty()) out << "<color rgb=\"" << f.color << "\"/>";
            if (!f.name.empty()) {
                out << "<name val=\"";
                out.escape_attr(f.name);
                out << "\"/>";
            }
            out << "</font>";
        }
        out << "</fonts>";

        out << "<fills count=\"" << fills.size() << "\">";
        for (std::size_t i = 0; i < fills.size(); ++i) {
            const auto& fl = fills[i];
            if (!fl.raw_xml.empty()) {
                out << fl.raw_xml;
                continue;
            }
            out << "<fill><patternFill patternType=\"" << (fl.pattern.empty() ? Text("none") : fl.pattern) << "\"";
            if (!fl.fg_color.empty()) {
                out << "><fgColor rgb=\"" << fl.fg_color << "\"/><bgColor indexed=\"64\"/></patternFill>";
            } else {
                out << "/>";
            }
            out << "</fill>";
        }
        out << "</fills>";

        out << "<borders count=\"" << borders.size() << "\">";
        for (std::size_t i = 0; i < borders.size(); ++i) {
            const auto& b = borders[i];
            if (!b.raw_xml.empty()) {
                out << b.raw_xml;
                continue;
            }
            auto emit_side = [&](Text tag, Text style) noexcept {
                if (style.empty()) {
                    out << "<" << tag << "/>";
                    return;
                }
                out << "<" << tag << " style=\"" << style << "\"";
                if (!b.color.empty()) out << "><color rgb=\"" << b.color << "\"/></" << tag << ">";
                else out << "/>";
            };
            out << "<border>";
            emit_side("left", b.left);
            emit_side("right", b.right);
            emit_side("top", b.top);
            emit_side("bottom", b.bottom);
            out << "<diagonal/></border>";
        }
        out << "</borders>";

        if (!cell_style_xfs_xml.empty()) {
            out << cell_style_xfs_xml;
        } else {
            out << R"(<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>)";
        }

        out << "<cellXfs count=\"" << xfs.size() << "\">";
        for (std::size_t i = 0; i < xfs.size(); ++i) {
            const auto& xf = xfs[i];
            if (!xf.raw_xml.empty()) {
                out << xf.raw_xml;
                continue;
            }
            out << "<xf numFmtId=\"" << xf.num_fmt_id
                << "\" fontId=\"" << xf.font_id
                << "\" fillId=\"" << xf.fill_id
                << "\" borderId=\"" << xf.border_id
                << "\" xfId=\"" << xf.xf_id << "\"";
            if (xf.apply_num_fmt) out << " applyNumberFormat=\"1\"";
            if (xf.apply_font) out << " applyFont=\"1\"";
            if (xf.apply_fill) out << " applyFill=\"1\"";
            if (xf.apply_border) out << " applyBorder=\"1\"";
            if (xf.apply_alignment) out << " applyAlignment=\"1\"";
            if (xf.apply_protection) out << " applyProtection=\"1\"";
            const bool has_align_child = !xf.horizontal.empty() || !xf.vertical.empty() || xf.wrap_text || xf.has_indent;
            const bool has_prot_child = xf.locked >= 0 || xf.hidden >= 0;
            if (!has_align_child && !has_prot_child) {
                out << "/>";
                continue;
            }
            out << ">";
            if (has_align_child) {
                out << "<alignment";
                if (!xf.horizontal.empty()) { out << " horizontal=\""; out.escape_attr(xf.horizontal); out << "\""; }
                if (!xf.vertical.empty()) { out << " vertical=\""; out.escape_attr(xf.vertical); out << "\""; }
                if (xf.wrap_text) out << " wrapText=\"1\"";
                if (xf.has_indent) out << " indent=\"" << xf.indent << "\"";
                out << "/>";
            }
            if (has_prot_child) {
                out << "<protection";
                if (xf.locked >= 0) out << " locked=\"" << (xf.locked ? 1 : 0) << "\"";
                if (xf.hidden >= 0) out << " hidden=\"" << (xf.hidden ? 1 : 0) << "\"";
                out << "/>";
            }
            out << "</xf>";
        }
        out << "</cellXfs>";
        if (!tail_xml.empty()) out << tail_xml;
        out << "</styleSheet>";
        if (!out.good()) return budget;
        Text t = out.text();
        if (!dest.append(t.data(), t.size())) return budget;
        return {};
    }
};

// Patch worksheet XML to apply a per-cell xf style ID across range `b`.
auto patch_range_styles(const Worksheet& source, CellRange b, const Vec<uint32_t>& target_xfs,
                        String& out_xml, uint32_t& changed) noexcept -> Expected<void> {
    Writer out(source.doc.env);
    std::size_t cursor = 0;
    auto until = [&](std::size_t pos) noexcept {
        out << source.xml.substr(cursor, pos - cursor);
        cursor = pos;
    };
    auto consume = [&](Text span) noexcept {
        until(source.offset(span));
        cursor += span.size();
    };
    auto expand = [&](Text tag) noexcept {
        consume(tag);
        out << tag.substr(0, tag.size() - 2) << ">";
    };

    const Text p = source.prefix;
    const bool empty = source.data.ends_with("/>");
    if (empty) expand(source.data);

    std::size_t next = 0;
    changed = 0;
    for (unsigned r = 0; r < b.rows; ++r) {
        const unsigned row_idx = b.row + r;
        auto* current = next < source.rows.size() ? &source.rows[next] : nullptr;
        const bool present = current && current->index == row_idx;
        const bool close = !present || current->start.ends_with("/>");
        if (present) {
            ++next;
            if (close) expand(current->start);
        } else {
            until(current ? source.offset(current->start) : source.insert);
            out << "<" << p << "row r=\"" << row_idx + 1 << "\">";
        }
        std::size_t slot = 0;
        for (unsigned c = 0; c < b.cols; ++c) {
            if (source.doc.cancel.requested()) return cancelled;
            const unsigned col_idx = b.col + c;
            const uint32_t new_xf = target_xfs[size_t(r) * b.cols + c];
            auto* old = present && slot < current->count ? &source.slots[current->first + slot] : nullptr;
            const bool exists = old && old->col == col_idx;
            if (exists) ++slot;
            if (exists) {
                if (old->style != new_xf) {
                    auto attr = raw_attr(old->xml, "s");
                    if (!attr.empty()) {
                        consume(attr);
                        if (new_xf) out << " s=\"" << new_xf << "\"";
                    } else if (new_xf) {
                        auto pos = old->xml.find_first_of(" \t\r\n/>");
                        if (pos == Text::npos) return malformed;
                        until(source.offset(old->xml) + pos);
                        out << " s=\"" << new_xf << "\"";
                    }
                    ++changed;
                }
            } else {
                if (present) until(old ? source.offset(old->xml) : current->insert);
                out << "<" << p << "c r=\"";
                write_ref(out, row_idx, col_idx);
                out << "\"";
                if (new_xf) out << " s=\"" << new_xf << "\"";
                out << "/>";
                ++changed;
            }
            if (!out.good()) return budget;
        }
        if (close) out << "</" << p << "row>";
    }
    if (empty) out << "</" << p << "sheetData>";
    until(source.xml.size());
    if (!out.good()) return budget;
    Text t = out.text();
    if (!out_xml.append(t.data(), t.size())) return budget;
    return {};
}

// Ensure xl/styles.xml exists in packaged workbook if missing (adds part, rel, and Content_Types Override).
auto install_styles_part(Document& doc, PackageRoot* parts, HybridTxEngine* writer, Text styles_uri,
                         Text styles_xml, Cancel cancel) noexcept -> Expected<void> {
    if (!styles_uri.empty()) {
        return doc.write_xml(writer, styles_uri, styles_xml, cancel);
    }
    if (!parts) return stale;
    const Text new_uri = "xl/styles.xml";
    const Text ct = "application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml";
    auto mime = doc.env.blobs.copy(ct, Budget::shared_baseline);
    if (!mime) return std::unexpected(mime.error());
    auto body = doc.env.blobs.copy(styles_xml, Budget::private_chunks);
    if (!body) return std::unexpected(body.error());
    if (auto r = parts->add(new_uri, *mime, opc::RawBytes{std::move(*body)}); !r) return r;
    parts->payload_bytes += parts->items[parts->items.size() - 1].retained_bytes();

    // Add styles Relationship to xl/_rels/workbook.xml.rels if not present.
    if (auto rel_idx = parts->find("xl/_rels/workbook.xml.rels")) {
        auto rel_blob = parts->items[*rel_idx].materialize(doc.env.blobs, cancel);
        if (!rel_blob) return std::unexpected(rel_blob.error());
        Text rxml = rel_blob->text();
        if (rxml.find("relationships/styles") == Text::npos) {
            auto close = rxml.rfind("</Relationships>");
            if (close != Text::npos) {
                Writer w(doc.env);
                w << rxml.substr(0, close)
                  << R"(<Relationship Id="rIdOxStyles" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>)"
                  << rxml.substr(close);
                if (!w.good()) return budget;
                auto rcopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
                if (!rcopy) return std::unexpected(rcopy.error());
                const auto prev = parts->items[*rel_idx].retained_bytes();
                if (auto r = parts->replace(*rel_idx, opc::RawBytes{std::move(*rcopy)}); !r) return r;
                parts->payload_bytes = parts->payload_bytes - prev + parts->items[*rel_idx].retained_bytes();
            }
        }
    }
    // Add Override in [Content_Types].xml if not present.
    if (auto ct_idx = parts->find("[Content_Types].xml")) {
        auto ct_blob = parts->items[*ct_idx].materialize(doc.env.blobs, cancel);
        if (!ct_blob) return std::unexpected(ct_blob.error());
        Text cxml = ct_blob->text();
        if (cxml.find("/xl/styles.xml") == Text::npos) {
            auto close = cxml.rfind("</Types>");
            if (close != Text::npos) {
                Writer w(doc.env);
                w << cxml.substr(0, close)
                  << R"(<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>)"
                  << cxml.substr(close);
                if (!w.good()) return budget;
                auto ccopy = doc.env.blobs.copy(w.text(), Budget::private_chunks);
                if (!ccopy) return std::unexpected(ccopy.error());
                const auto prev = parts->items[*ct_idx].retained_bytes();
                if (auto r = parts->replace(*ct_idx, opc::RawBytes{std::move(*ccopy)}); !r) return r;
                parts->payload_bytes = parts->payload_bytes - prev + parts->items[*ct_idx].retained_bytes();
            }
        }
    }
    return {};
}

} // namespace

namespace sheet {
auto build_standalone_styles_xml(Environment& env, std::span<const SheetStyleSpec> styles,
                                 Vec<uint32_t>& out_xf_ids, String& out_xml) noexcept -> Expected<void> {
    StylesheetModel model(env);
    if (auto r = model.init_defaults(); !r) return r;
    for (std::size_t i = 0; i < styles.size(); ++i) {
        auto id = model.apply_spec(0, styles[i]);
        if (!id) return std::unexpected(id.error());
        if (auto r = out_xf_ids.push(*id); !r) return r;
    }
    return model.serialize(out_xml);
}

auto build_merged_styles_xml(Environment& env, Text dst_styles_xml, Text src_styles_xml,
                             Vec<uint32_t>& out_xf_map, bool& dst_changed,
                             String& out_styles_xml, Cancel cancel) noexcept -> Expected<void> {
    out_xf_map.clear();
    out_styles_xml.clear();
    dst_changed = false;

    StylesheetModel dst(env);
    if (!dst_styles_xml.empty()) {
        if (auto r = dst.parse(dst_styles_xml, cancel); !r) return r;
    } else {
        if (auto r = dst.init_defaults(); !r) return r;
    }
    StylesheetModel src(env);
    if (!src_styles_xml.empty()) {
        if (auto r = src.parse(src_styles_xml, cancel); !r) return r;
    } else {
        if (auto r = src.init_defaults(); !r) return r;
    }

    // Map only referenced components in first-use order. Both models and
    // their backing strings remain alive until serialization has finished.
    HashMap<uint32_t, uint32_t> formats(env.memory, Budget::staging), fonts(env.memory, Budget::staging),
        fills(env.memory, Budget::staging), borders(env.memory, Budget::staging);
    auto remap = [&](auto& ids, uint32_t id, uint32_t& dest, auto get) -> Expected<void> {
        if (auto found = ids.find(id)) { dest = *found; return {}; }
        auto mapped = get();
        if (!mapped) return std::unexpected(mapped.error());
        dest = *mapped;
        if (!ids.insert(id, dest)) return budget;
        return {};
    };
    if (auto r = out_xf_map.reserve(src.xfs.size()); !r) return r;
    for (std::size_t i = 0; i < src.xfs.size(); ++i) {
        if (cancel.requested()) return cancelled;
        const auto& sxf = src.xfs[i];
        XfDef dxf{};
        dxf.num_fmt_id = sxf.num_fmt_id;
        if (auto n = src.format_ids.find(sxf.num_fmt_id)) {
            if (auto r = remap(formats, sxf.num_fmt_id, dxf.num_fmt_id,
                    [&] { return dst.intern_numfmt(src.num_fmts[*n].code); }); !r) return r;
        }
        if (sxf.font_id < src.fonts.size()) {
            if (auto r = remap(fonts, sxf.font_id, dxf.font_id,
                    [&] { return dst.intern_font(src.fonts[sxf.font_id]); }); !r) return r;
        }
        if (sxf.fill_id < src.fills.size()) {
            if (auto r = remap(fills, sxf.fill_id, dxf.fill_id,
                    [&] { return dst.intern_fill(src.fills[sxf.fill_id]); }); !r) return r;
        }
        if (sxf.border_id < src.borders.size()) {
            if (auto r = remap(borders, sxf.border_id, dxf.border_id,
                    [&] { return dst.intern_border(src.borders[sxf.border_id]); }); !r) return r;
        }
        dxf.apply_num_fmt = sxf.apply_num_fmt || (dxf.num_fmt_id != 0);
        dxf.apply_font = sxf.apply_font;
        dxf.apply_fill = sxf.apply_fill;
        dxf.apply_border = sxf.apply_border;
        dxf.apply_alignment = sxf.apply_alignment;
        dxf.apply_protection = sxf.apply_protection;
        dxf.horizontal = sxf.horizontal;
        dxf.vertical = sxf.vertical;
        dxf.wrap_text = sxf.wrap_text;
        dxf.indent = sxf.indent;
        dxf.has_indent = sxf.has_indent;
        dxf.locked = sxf.locked;
        dxf.hidden = sxf.hidden;

        auto xid = dst.intern_xf(dxf);
        if (!xid) return std::unexpected(xid.error());
        if (auto r = out_xf_map.push(*xid); !r) return std::unexpected(r.error());
    }

    if (dst.dirty) {
        if (auto r = dst.serialize(out_styles_xml); !r) return r;
        dst_changed = true;
    }
    return {};
}

auto install_styles_xml(Document& doc, PackageRoot* parts, HybridTxEngine* writer, Text styles_uri,
                        Text styles_xml, Cancel cancel) noexcept -> Expected<void> {
    return install_styles_part(doc, parts, writer, styles_uri, styles_xml, cancel);
}
} // namespace sheet

auto Document::set_sheet_style(HybridTxEngine* writer, Text locator, Text range,
                               const SheetStyleSpec& spec) noexcept -> Expected<uint32_t> {
    if (cancel.requested()) return cancelled;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    CellRange b{};
    if (!parse_range(range, b) || !fits(b)) return invalid;
    const uint64_t total = uint64_t(b.rows) * b.cols;
    if (total > 1048576u) return std::unexpected(InternalError::SecurityLimit);

    Worksheet source(*this);
    if (auto r = source.open(locator); !r) return std::unexpected(r.error());
    if (auto r = source.scan(b); !r) return std::unexpected(r.error());

    StylesheetModel model(env);
    if (packaged() && !source.styles_uri.empty()) {
        auto sblob = part(source.styles_uri, cancel);
        if (!sblob) return std::unexpected(sblob.error());
        if (auto r = model.parse(sblob->text(), cancel); !r) return std::unexpected(r.error());
    } else {
        if (auto r = model.init_defaults(); !r) return std::unexpected(r.error());
    }

    // Deduplicate style application by base xf ID so identical styles produce 1 xf entry.
    Vec<uint32_t> target_xfs(env.memory, Budget::staging);
    if (auto r = target_xfs.reserve(static_cast<std::size_t>(total)); !r) return std::unexpected(r.error());
    std::size_t row_cursor = 0;
    HashMap<uint32_t, uint32_t> applied_styles(env.memory, Budget::staging);
    for (unsigned r = 0; r < b.rows; ++r) {
        const unsigned row_idx = b.row + r;
        const Row* row = (row_cursor < source.rows.size() && source.rows[row_cursor].index == row_idx)
                             ? &source.rows[row_cursor++]
                             : nullptr;
        std::size_t slot_cursor = 0;
        for (unsigned c = 0; c < b.cols; ++c) {
            if ((c & 0xFFu) == 0 && cancel.requested()) return cancelled;
            const unsigned col_idx = b.col + c;
            uint32_t base_xf = 0;
            if (row && slot_cursor < row->count && source.slots[row->first + slot_cursor].col == col_idx) {
                base_xf = source.slots[row->first + slot_cursor++].style;
            }
            uint32_t next_xf = 0;
            if (const auto* known = applied_styles.find(base_xf)) {
                next_xf = *known;
            } else {
                auto applied = model.apply_spec(base_xf, spec);
                if (!applied) return std::unexpected(applied.error());
                if (!applied_styles.insert(base_xf, *applied)) return budget;
                next_xf = *applied;
            }
            if (auto e = target_xfs.push(next_xf); !e) return std::unexpected(e.error());
        }
    }

    String ws_xml(env.memory, Budget::staging);
    uint32_t changed = 0;
    if (auto r = patch_range_styles(source, b, target_xfs, ws_xml, changed); !r)
        return std::unexpected(r.error());

    if (packaged() && (model.dirty || source.styles_uri.empty())) {
        String sxml(env.memory, Budget::staging);
        if (auto r = model.serialize(sxml); !r) return std::unexpected(r.error());
        if (source.styles_uri.empty() && writer) {
            if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
        }
        if (auto r = install_styles_part(*this, parts_, writer, source.styles_uri,
                                         Text(sxml.data(), sxml.size()), cancel); !r)
            return std::unexpected(r.error());
    }
    if (changed > 0) {
        if (auto r = install_sheet(writer, source.uri, Text(ws_xml.data(), ws_xml.size())); !r)
            return std::unexpected(r.error());
    }
    return changed;
}

auto Document::set_sheet_number_format(HybridTxEngine* writer, Text locator, Text range,
                                       Text format_code) noexcept -> Expected<uint32_t> {
    if (format_code.empty()) return invalid;
    SheetStyleSpec spec{};
    spec.has_number_format = true;
    spec.number_format = format_code;
    return set_sheet_style(writer, locator, range, spec);
}

auto Document::inspect_sheet_styles(Text scope, Text locator, Text range, bool effective,
                                    bool used_only, bool sparse,
                                    SheetStyleInspectResult& out) const noexcept -> Expected<void> {
    if (cancel.requested()) return cancelled;
    if (scope.empty()) scope = "workbook";
    if (!eq_ascii(scope, "workbook") && !eq_ascii(scope, "range")) return invalid;

    Worksheet source(*this);
    const Text sheet_loc = locator.empty() ? Text("sheet:0") : locator;
    if (auto r = source.open(sheet_loc); !r) return r;

    StylesheetModel model(env);
    if (packaged() && !source.styles_uri.empty()) {
        auto sblob = part(source.styles_uri, cancel);
        if (!sblob) return std::unexpected(sblob.error());
        if (auto r = model.parse(sblob->text(), cancel); !r) return r;
    } else {
        if (auto r = model.init_defaults(); !r) return r;
    }

    auto align_h_name = [](uint8_t h) noexcept -> Text {
        switch (h) {
        case 1: return "left";
        case 2: return "center";
        case 3: return "right";
        case 4: return "fill";
        case 5: return "justify";
        case 6: return "centerContinuous";
        case 7: return "distributed";
        default: return {};
        }
    };
    auto align_v_name = [](uint8_t v) noexcept -> Text {
        switch (v) {
        case 1: return "top";
        case 2: return "center";
        case 3: return "justify";
        case 4: return "distributed";
        default: return {};
        }
    };
    auto format_rgba_as_argb = [&](uint32_t rgba8) noexcept -> Expected<Text> {
        static constexpr char kHex[] = "0123456789ABCDEF";
        const uint32_t r = (rgba8 >> 24) & 0xFFu;
        const uint32_t g = (rgba8 >> 16) & 0xFFu;
        const uint32_t b = (rgba8 >> 8) & 0xFFu;
        const uint32_t a = rgba8 & 0xFFu;
        char buf[8] = {
            kHex[(a >> 4) & 0xFu], kHex[a & 0xFu],
            kHex[(r >> 4) & 0xFu], kHex[r & 0xFu],
            kHex[(g >> 4) & 0xFu], kHex[g & 0xFu],
            kHex[(b >> 4) & 0xFu], kHex[b & 0xFu]
        };
        return keep(out.strings, Text(buf, 8));
    };

    auto sn = keep(out.strings, sheet_loc);
    if (!sn) return std::unexpected(sn.error());
    out.sheet_name = *sn;

    Vec<uint8_t> used_mask(env.memory, Budget::staging);
    if (auto r = used_mask.reserve(model.xfs.size()); !r) return r;
    for (std::size_t i = 0; i < model.xfs.size(); ++i) {
        if (auto r = used_mask.push(0); !r) return r;
    }
    if (used_mask.size() > 0) used_mask[0] = 1;

    if (eq_ascii(scope, "range")) {
        CellRange b{};
        if (range.empty() || !parse_range(range, b) || !fits(b)) return invalid;
        const uint64_t total = uint64_t(b.rows) * b.cols;
        if (total > 1000000u) return std::unexpected(InternalError::SecurityLimit);
        out.bounds = b;
        if (auto r = source.scan(b); !r) return r;

        struct ColStyle { uint32_t min_col0{}, max_col0{}, style_xf_id{}; };
        struct RowStyle { uint32_t row0{}, style_xf_id{}; };
        Vec<ColStyle> col_styles(env.memory, Budget::staging);
        Vec<RowStyle> row_styles(env.memory, Budget::staging);
        if (effective) {
            opc::XmlPull wp;
            if (auto r = wp.open(env.memory, source.xml, {.cancel = cancel}); !r) return r;
            uint32_t next_row0 = 0;
            for (;;) {
                auto e = wp.next();
                if (!e) return std::unexpected(e.error());
                if (e->kind == Kind::Finished) break;
                if (e->kind != Kind::Start || !spreadsheet_ns(*e)) continue;
                const Text loc = e->local();
                if (loc == "col") {
                    unsigned cmin = 0, cmax = 0, cs = 0;
                    if (number(e->attr("min"), cmin) && number(e->attr("max"), cmax) &&
                        cmin >= 1 && cmax >= cmin && cmax <= max_cols &&
                        number(e->attr("style"), cs) && cs != 0) {
                        if (!col_styles.push(ColStyle{cmin - 1, cmax - 1, cs})) return budget;
                    }
                } else if (loc == "row") {
                    unsigned r1 = 0, rs = 0;
                    uint32_t r0 = next_row0;
                    const Text ra = e->attr("r");
                    if (!ra.empty() && number(ra, r1) && r1 >= 1 && r1 <= max_rows) r0 = r1 - 1;
                    next_row0 = r0 + 1;
                    const Text cf = e->attr("customFormat");
                    const bool custom_fmt = (cf == "1" || eq_ascii(cf, "true"));
                    if (custom_fmt && number(e->attr("s"), rs) && rs != 0) {
                        if (r0 >= b.row && r0 < b.row + b.rows) {
                            if (!row_styles.push(RowStyle{r0, rs})) return budget;
                        }
                    }
                }
            }
        }
        auto find_col_style = [&](uint32_t col0) noexcept -> uint32_t {
            for (std::size_t i = 0; i < col_styles.size(); ++i) {
                if (col0 >= col_styles[i].min_col0 && col0 <= col_styles[i].max_col0) {
                    return col_styles[i].style_xf_id;
                }
            }
            return 0;
        };
        auto find_row_style = [&](uint32_t row0) noexcept -> uint32_t {
            for (std::size_t i = 0; i < row_styles.size(); ++i) {
                if (row_styles[i].row0 == row0) return row_styles[i].style_xf_id;
            }
            return 0;
        };

        if (!sparse) {
            if (auto r = out.style_ids.reserve(static_cast<std::size_t>(total)); !r) return r;
        }
        std::size_t row_cursor = 0;
        for (unsigned r = 0; r < b.rows; ++r) {
            const unsigned row_idx = b.row + r;
            const Row* row = (row_cursor < source.rows.size() && source.rows[row_cursor].index == row_idx)
                                 ? &source.rows[row_cursor++]
                                 : nullptr;
            const uint32_t eff_row_s = effective ? find_row_style(row_idx) : 0u;
            std::size_t slot_cursor = 0;
            for (unsigned c = 0; c < b.cols; ++c) {
                const unsigned col_idx = b.col + c;
                uint32_t sid = 0;
                bool exists = false;
                bool has_explicit_s = false;
                if (row && slot_cursor < row->count && source.slots[row->first + slot_cursor].col == col_idx) {
                    const auto& slot = source.slots[row->first + slot_cursor++];
                    sid = slot.style;
                    exists = true;
                    const std::size_t gt = slot.xml.find('>');
                    const Text open_tag = (gt != Text::npos) ? slot.xml.substr(0, gt + 1) : slot.xml;
                    has_explicit_s = !raw_attr(open_tag, "s").empty();
                }
                if (effective && !has_explicit_s) {
                    sid = eff_row_s ? eff_row_s : find_col_style(col_idx);
                }
                if (sid < used_mask.size()) used_mask[sid] = 1;
                if (sparse) {
                    if (exists || sid != 0) {
                        if (auto e = out.sparse_rows.push(row_idx + 1); !e) return e;
                        if (auto e = out.sparse_cols.push(col_idx + 1); !e) return e;
                        if (auto e = out.sparse_styles.push(sid); !e) return e;
                    }
                } else {
                    if (auto e = out.style_ids.push(sid); !e) return e;
                }
            }
        }
        used_only = true;
    } else if (used_only) {
        if (auto r = source.scan({0, 0, max_rows, max_cols}); !r) return r;
        for (std::size_t i = 0; i < source.slots.size(); ++i) {
            if (source.slots[i].style < used_mask.size()) used_mask[source.slots[i].style] = 1;
        }
    }

    if (effective) {
        SheetRenderQuerySpec rq{};
        rq.sheet_locator = sheet_loc;
        SheetRenderStylesData rstyles(env);
        if (auto r = project_sheet_styles(rq, rstyles); !r) return r;
        for (uint32_t i = 0; i < rstyles.styles.size(); ++i) {
            const bool is_used = (i < used_mask.size()) && (used_mask[i] != 0);
            if (used_only && !is_used) continue;
            const auto& rs = rstyles.styles[i];
            SheetStyleEntry entry{};
            entry.xf_id = rs.xf_id;
            entry.num_fmt_id = rs.num_fmt_id;
            entry.font_id = rs.font_id;
            entry.fill_id = rs.fill_id;
            entry.border_id = rs.border_id;
            entry.used = is_used;
            entry.wrap_text = rs.wrap_text != 0;
            entry.bold = rs.bold != 0;
            entry.italic = rs.italic != 0;
            entry.font_size = static_cast<double>(rs.font_size_pt100) / 100.0;
            auto nfc = keep(out.strings, rs.num_fmt_code);
            auto fn = keep(out.strings, rs.font_name);
            auto hh = keep(out.strings, align_h_name(rs.horizontal));
            auto vv = keep(out.strings, align_v_name(rs.vertical));
            if (!nfc || !fn || !hh || !vv) return budget;
            entry.num_fmt_code = *nfc;
            entry.font_name = *fn;
            entry.horizontal = *hh;
            entry.vertical = *vv;
            if (rs.font_rgba8 != 0) {
                auto fc = format_rgba_as_argb(rs.font_rgba8);
                if (!fc) return std::unexpected(fc.error());
                entry.font_color = *fc;
            }
            if (rs.has_fill && rs.fill_rgba8 != 0) {
                auto flc = format_rgba_as_argb(rs.fill_rgba8);
                if (!flc) return std::unexpected(flc.error());
                entry.fill_color = *flc;
            }
            if (auto r = out.styles.push(entry); !r) return r;
        }
        return {};
    }

    for (uint32_t i = 0; i < model.xfs.size(); ++i) {
        if (used_only && !used_mask[i]) continue;
        const auto& xf = model.xfs[i];
        SheetStyleEntry entry{};
        entry.xf_id = i;
        entry.num_fmt_id = xf.num_fmt_id;
        entry.font_id = xf.font_id;
        entry.fill_id = xf.fill_id;
        entry.border_id = xf.border_id;
        entry.used = used_mask[i] != 0;
        entry.wrap_text = xf.wrap_text;
        auto nfc = keep(out.strings, model.resolve_numfmt_code(xf.num_fmt_id));
        auto hh = keep(out.strings, xf.horizontal);
        auto vv = keep(out.strings, xf.vertical);
        if (!nfc || !hh || !vv) return budget;
        entry.num_fmt_code = *nfc;
        entry.horizontal = *hh;
        entry.vertical = *vv;
        const bool skip_font = (xf.has_apply_font && !xf.apply_font) ||
                               (xf.xf_id > 0 && !xf.apply_font && xf.font_id == 0);
        const bool skip_fill = (xf.has_apply_fill && !xf.apply_fill) ||
                               (xf.xf_id > 0 && !xf.apply_fill && xf.fill_id == 0);
        if (!skip_font && xf.font_id < model.fonts.size()) {
            const auto& f = model.fonts[xf.font_id];
            auto fn = keep(out.strings, f.name);
            auto fc = keep(out.strings, f.color);
            if (!fn || !fc) return budget;
            entry.font_name = *fn;
            entry.font_color = *fc;
            entry.font_size = f.has_size ? f.size : 11.0;
            entry.bold = f.bold;
            entry.italic = f.italic;
        }
        if (!skip_fill && xf.fill_id < model.fills.size()) {
            auto fc = keep(out.strings, model.fills[xf.fill_id].fg_color);
            if (!fc) return std::unexpected(fc.error());
            entry.fill_color = *fc;
        }
        if (auto r = out.styles.push(entry); !r) return r;
    }
    return {};
}

} // namespace ox
