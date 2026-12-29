/**
 * @file RenderView.cpp
 * @brief Immutable SpreadsheetML render view projections over fixed MVCC snapshots.
 */

#include "Worksheet.hpp"
#include "ox/SheetRenderTypes.hpp"
#include "ox/Package.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ox {
namespace {
using namespace sheet;
using Event = opc::Event;
using Kind = Event::Kind;

constexpr Text kSmlNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr Text kSmlStrictNs = "http://purl.oclc.org/ooxml/spreadsheetml/main";
constexpr Text kDmlNs = "http://schemas.openxmlformats.org/drawingml/2006/main";
constexpr Text kDmlStrictNs = "http://purl.oclc.org/ooxml/drawingml/main";
constexpr Text kXdrNs = "http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing";
constexpr Text kXdrStrictNs = "http://purl.oclc.org/ooxml/drawingml/spreadsheetDrawing";
constexpr Text kRelPkgNs = "http://schemas.openxmlformats.org/package/2006/relationships";
constexpr Text kRelOfficePrefix = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/";
constexpr Text kRelStrictPrefix = "http://purl.oclc.org/ooxml/officeDocument/relationships/";
constexpr Text kRelIdAttr = "http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "id";
constexpr Text kRelIdStrictAttr = "http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "id";
constexpr Text kRelEmbedAttr = "http://schemas.openxmlformats.org/officeDocument/2006/relationships\x1f" "embed";
constexpr Text kRelEmbedStrictAttr = "http://purl.oclc.org/ooxml/officeDocument/relationships\x1f" "embed";

// Matches openxml_sheet_render_source_layer_t
constexpr uint32_t kLayerDefault = 0;
constexpr uint32_t kLayerTheme = 1;
constexpr uint32_t kLayerCellStyleXf = 2;
constexpr uint32_t kLayerCellXf = 3;
constexpr uint32_t kLayerDirect = 4;

// Matches openxml_sheet_render_resource_kind_t
constexpr uint32_t kResUnknown = 0;
constexpr uint32_t kResImage = 1;
constexpr uint32_t kResDrawing = 2;
constexpr uint32_t kResChart = 3;
constexpr uint32_t kResComment = 4;
constexpr uint32_t kResThreadedComment = 5;
constexpr uint32_t kResExternalLink = 6;
constexpr uint32_t kResOther = 7;

// Matches openxml_sheet_render_align_h_t / _v_t
constexpr uint8_t kAlignHGeneral = 0;
constexpr uint8_t kAlignHLeft = 1;
constexpr uint8_t kAlignHCenter = 2;
constexpr uint8_t kAlignHRight = 3;
constexpr uint8_t kAlignHFill = 4;
constexpr uint8_t kAlignHJustify = 5;
constexpr uint8_t kAlignHCenterCont = 6;
constexpr uint8_t kAlignHDistributed = 7;

constexpr uint8_t kAlignVBottom = 0;
constexpr uint8_t kAlignVTop = 1;
constexpr uint8_t kAlignVCenter = 2;
constexpr uint8_t kAlignVJustify = 3;
constexpr uint8_t kAlignVDistributed = 4;

// Matches openxml_cell_value_kind_t
constexpr uint8_t kCellBlank = 0;
constexpr uint8_t kCellNumber = 1;
constexpr uint8_t kCellText = 2;
constexpr uint8_t kCellBool = 3;
constexpr uint8_t kCellFormula = 4;
constexpr uint8_t kCellError = 5;

bool is_sml(const Event& e) noexcept {
    return e.ns() == kSmlNs || e.ns() == kSmlStrictNs;
}

bool is_dml(const Event& e) noexcept {
    return e.ns() == kDmlNs || e.ns() == kDmlStrictNs;
}

bool is_xdr(const Event& e) noexcept {
    return e.ns() == kXdrNs || e.ns() == kXdrStrictNs;
}

bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + 32);
        if (ca != cb) return false;
    }
    return true;
}

bool parse_double(Text s, double& out) noexcept {
    if (s.empty()) return false;
    auto [p, ec] = openxml::numeric::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

bool parse_int32(Text s, int32_t& out) noexcept {
    if (s.empty()) return false;
    auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size();
}

bool parse_bool_attr(Text v, bool fallback = false) noexcept {
    if (v.empty()) return fallback;
    return v == "1" || eq_ascii(v, "true");
}

Text rel_attr(const Event& e) noexcept {
    Text v = e.attr(kRelIdAttr);
    return v.empty() ? e.attr(kRelIdStrictAttr) : v;
}

Text embed_attr(const Event& e) noexcept {
    Text v = e.attr(kRelEmbedAttr);
    return v.empty() ? e.attr(kRelEmbedStrictAttr) : v;
}

Text strip_rel_prefix(Text type) noexcept {
    if (type.starts_with(kRelOfficePrefix)) {
        type.remove_prefix(kRelOfficePrefix.size());
    } else if (type.starts_with(kRelStrictPrefix)) {
        type.remove_prefix(kRelStrictPrefix.size());
    }
    return type;
}

auto resolve_relative_uri(SlabArena& arena, Text base_dir, Text target) noexcept -> Expected<Text> {
    if (target.empty()) return Text{};
    if (target.front() == '/') {
        target.remove_prefix(1);
        return keep(arena, target);
    }
    // Resolve "../" segments cleanly against base_dir (e.g., "xl/worksheets/").
    while (!base_dir.empty() && base_dir.back() == '/') base_dir.remove_suffix(1);
    while (target.starts_with("../")) {
        target.remove_prefix(3);
        auto slash = base_dir.rfind('/');
        if (slash == Text::npos) base_dir = {};
        else base_dir = base_dir.substr(0, slash);
    }
    while (target.starts_with("./")) target.remove_prefix(2);
    const std::size_t need = base_dir.empty() ? target.size() : base_dir.size() + 1 + target.size();
    auto mem = arena.take(need, 1);
    if (!mem) return std::unexpected(mem.error());
    char* dst = static_cast<char*>(*mem);
    if (!base_dir.empty()) {
        std::memcpy(dst, base_dir.data(), base_dir.size());
        dst[base_dir.size()] = '/';
        std::memcpy(dst + base_dir.size() + 1, target.data(), target.size());
    } else {
        std::memcpy(dst, target.data(), target.size());
    }
    return Text(dst, need);
}

auto rels_uri_for(SlabArena& arena, Text part_uri) noexcept -> Expected<Text> {
    auto slash = part_uri.rfind('/');
    Text dir = slash == Text::npos ? Text{} : part_uri.substr(0, slash + 1);
    Text file = slash == Text::npos ? part_uri : part_uri.substr(slash + 1);
    const std::size_t need = dir.size() + 6 + file.size() + 5; // "_rels/" + file + ".rels"
    auto mem = arena.take(need, 1);
    if (!mem) return std::unexpected(mem.error());
    char* dst = static_cast<char*>(*mem);
    std::size_t off = 0;
    if (!dir.empty()) {
        std::memcpy(dst + off, dir.data(), dir.size());
        off += dir.size();
    }
    std::memcpy(dst + off, "_rels/", 6);
    off += 6;
    std::memcpy(dst + off, file.data(), file.size());
    off += file.size();
    std::memcpy(dst + off, ".rels", 5);
    return Text(dst, need);
}

auto dir_of(Text uri) noexcept -> Text {
    auto slash = uri.rfind('/');
    return slash == Text::npos ? Text{} : uri.substr(0, slash);
}

// Parse hex string (RRGGBB or AARRGGBB) to 0xRRGGBBAA.
bool parse_hex_rgba8(Text raw, uint32_t& out_rgba8) noexcept {
    if (!raw.empty() && raw.front() == '#') raw.remove_prefix(1);
    if (raw.size() != 6 && raw.size() != 8) return false;
    uint32_t v = 0;
    for (char c : raw) {
        uint32_t d = 0;
        if (c >= '0' && c <= '9') d = static_cast<uint32_t>(c - '0');
        else if (c >= 'A' && c <= 'F') d = static_cast<uint32_t>(10 + c - 'A');
        else if (c >= 'a' && c <= 'f') d = static_cast<uint32_t>(10 + c - 'a');
        else return false;
        v = (v << 4) | d;
    }
    if (raw.size() == 6) {
        out_rgba8 = (v << 8) | 0xFFu;
    } else {
        // SpreadsheetML uses AARRGGBB; convert to 0xRRGGBBAA.
        const uint32_t a = (v >> 24) & 0xFFu;
        const uint32_t rgb = v & 0xFFFFFFu;
        out_rgba8 = (rgb << 8) | a;
    }
    return true;
}

uint8_t clamp_u8(double v) noexcept {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return static_cast<uint8_t>(std::lround(v));
}

void rgb_to_hsl(double r, double g, double b, double& h, double& s, double& l) noexcept {
    const double mx = std::max({r, g, b});
    const double mn = std::min({r, g, b});
    l = 0.5 * (mx + mn);
    if (mx - mn < 1e-9) {
        h = 0.0;
        s = 0.0;
        return;
    }
    const double d = mx - mn;
    s = (l > 0.5) ? (d / (2.0 - mx - mn)) : (d / (mx + mn));
    if (mx == r) {
        h = (g - b) / d + (g < b ? 6.0 : 0.0);
    } else if (mx == g) {
        h = (b - r) / d + 2.0;
    } else {
        h = (r - g) / d + 4.0;
    }
    h /= 6.0;
}

double hue_to_rgb(double p, double q, double t) noexcept {
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

void hsl_to_rgb(double h, double s, double l, double& r, double& g, double& b) noexcept {
    if (s < 1e-9) {
        r = g = b = l;
        return;
    }
    const double q = l < 0.5 ? l * (1.0 + s) : l + s - l * s;
    const double p = 2.0 * l - q;
    r = hue_to_rgb(p, q, h + 1.0 / 3.0);
    g = hue_to_rgb(p, q, h);
    b = hue_to_rgb(p, q, h - 1.0 / 3.0);
}

// ECMA-376 SpreadsheetML tint [-1.0, 1.0] adjusts HSL luminance.
uint32_t apply_sml_tint(uint32_t rgba8, double tint) noexcept {
    if (std::fabs(tint) < 1e-9) return rgba8;
    const double r = static_cast<double>((rgba8 >> 24) & 0xFFu) / 255.0;
    const double g = static_cast<double>((rgba8 >> 16) & 0xFFu) / 255.0;
    const double b = static_cast<double>((rgba8 >> 8) & 0xFFu) / 255.0;
    const uint32_t a = rgba8 & 0xFFu;
    double h = 0.0, s = 0.0, l = 0.0;
    rgb_to_hsl(r, g, b, h, s, l);
    if (tint < 0.0) {
        l = l * (1.0 + tint);
    } else {
        l = l * (1.0 - tint) + (1.0 - (1.0 - tint));
    }
    l = std::clamp(l, 0.0, 1.0);
    double nr = 0.0, ng = 0.0, nb = 0.0;
    hsl_to_rgb(h, s, l, nr, ng, nb);
    return (static_cast<uint32_t>(clamp_u8(nr * 255.0)) << 24) |
           (static_cast<uint32_t>(clamp_u8(ng * 255.0)) << 16) |
           (static_cast<uint32_t>(clamp_u8(nb * 255.0)) << 8) | a;
}

// DrawingML color transforms (values in 1/100000th units, i.e., 100000 = 100%).
uint32_t apply_dml_tint(uint32_t rgba8, int32_t pct100k) noexcept {
    const double f = std::clamp(static_cast<double>(pct100k) / 100000.0, 0.0, 1.0);
    const double r = static_cast<double>((rgba8 >> 24) & 0xFFu);
    const double g = static_cast<double>((rgba8 >> 16) & 0xFFu);
    const double b = static_cast<double>((rgba8 >> 8) & 0xFFu);
    const uint32_t a = rgba8 & 0xFFu;
    const uint8_t nr = clamp_u8(r * f + 255.0 * (1.0 - f));
    const uint8_t ng = clamp_u8(g * f + 255.0 * (1.0 - f));
    const uint8_t nb = clamp_u8(b * f + 255.0 * (1.0 - f));
    return (static_cast<uint32_t>(nr) << 24) | (static_cast<uint32_t>(ng) << 16) |
           (static_cast<uint32_t>(nb) << 8) | a;
}

uint32_t apply_dml_shade(uint32_t rgba8, int32_t pct100k) noexcept {
    const double f = std::clamp(static_cast<double>(pct100k) / 100000.0, 0.0, 1.0);
    const double r = static_cast<double>((rgba8 >> 24) & 0xFFu);
    const double g = static_cast<double>((rgba8 >> 16) & 0xFFu);
    const double b = static_cast<double>((rgba8 >> 8) & 0xFFu);
    const uint32_t a = rgba8 & 0xFFu;
    return (static_cast<uint32_t>(clamp_u8(r * f)) << 24) |
           (static_cast<uint32_t>(clamp_u8(g * f)) << 16) |
           (static_cast<uint32_t>(clamp_u8(b * f)) << 8) | a;
}

uint32_t apply_dml_lum(uint32_t rgba8, int32_t lum_mod_pct100k, int32_t lum_off_pct100k,
                       bool has_mod, bool has_off) noexcept {
    if (!has_mod && !has_off) return rgba8;
    const double r = static_cast<double>((rgba8 >> 24) & 0xFFu) / 255.0;
    const double g = static_cast<double>((rgba8 >> 16) & 0xFFu) / 255.0;
    const double b = static_cast<double>((rgba8 >> 8) & 0xFFu) / 255.0;
    const uint32_t a = rgba8 & 0xFFu;
    double h = 0.0, s = 0.0, l = 0.0;
    rgb_to_hsl(r, g, b, h, s, l);
    if (has_mod) l *= static_cast<double>(lum_mod_pct100k) / 100000.0;
    if (has_off) l += static_cast<double>(lum_off_pct100k) / 100000.0;
    l = std::clamp(l, 0.0, 1.0);
    double nr = 0.0, ng = 0.0, nb = 0.0;
    hsl_to_rgb(h, s, l, nr, ng, nb);
    return (static_cast<uint32_t>(clamp_u8(nr * 255.0)) << 24) |
           (static_cast<uint32_t>(clamp_u8(ng * 255.0)) << 16) |
           (static_cast<uint32_t>(clamp_u8(nb * 255.0)) << 8) | a;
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

uint8_t parse_align_h(Text v) noexcept {
    if (v == "left") return kAlignHLeft;
    if (v == "center") return kAlignHCenter;
    if (v == "right") return kAlignHRight;
    if (v == "fill") return kAlignHFill;
    if (v == "justify") return kAlignHJustify;
    if (v == "centerContinuous") return kAlignHCenterCont;
    if (v == "distributed") return kAlignHDistributed;
    return kAlignHGeneral;
}

uint8_t parse_align_v(Text v) noexcept {
    if (v == "top") return kAlignVTop;
    if (v == "center") return kAlignVCenter;
    if (v == "justify") return kAlignVJustify;
    if (v == "distributed") return kAlignVDistributed;
    return kAlignVBottom;
}

uint8_t parse_error_code(Text v) noexcept {
    for (uint8_t i = 1; i < 8; ++i) {
        if (v == errors[i]) return i;
    }
    return 0;
}

Text format_cell_ref(SlabArena& arena, uint32_t row0, uint32_t col0) noexcept {
    char buf[16];
    char letters[4];
    unsigned n = 0;
    for (unsigned c = col0 + 1; c; c = (c - 1) / 26) {
        letters[n++] = static_cast<char>('A' + (c - 1) % 26);
    }
    std::size_t off = 0;
    while (n) buf[off++] = letters[--n];
    const int written = std::snprintf(buf + off, sizeof(buf) - off, "%u", row0 + 1);
    if (written <= 0) return {};
    auto kept = keep(arena, Text(buf, off + static_cast<std::size_t>(written)));
    return kept ? *kept : Text{};
}

struct ResolvedSheetInfo {
    Text name{};
    Text uri{};
    Text sst_uri{};
    Text styles_uri{};
    Text theme_uri{};
    uint32_t index{};
};

auto resolve_sheet(const Document& doc, Text locator, SlabArena& arena, ResolvedSheetInfo& out) noexcept
        -> Expected<void> {
    out = {};
    if (!doc.packaged()) {
        out.name = "Sheet1";
        out.uri = "xl/worksheets/sheet1.xml";
        out.index = 0;
        return {};
    }
    auto wb_blob = doc.part("xl/workbook.xml", doc.cancel);
    if (!wb_blob) return std::unexpected(wb_blob.error());
    opc::XmlPull wb;
    if (auto r = wb.open(doc.env.memory, wb_blob->text(), {.cancel = doc.cancel}); !r) return r;

    bool by_index = false;
    uint32_t target_idx = 0;
    if (locator.empty()) {
        by_index = true;
        target_idx = 0;
    } else if (locator.starts_with("sheet:")) {
        unsigned parsed = 0;
        if (number(locator.substr(6), parsed)) {
            by_index = true;
            target_idx = parsed;
        }
    } else {
        unsigned parsed = 0;
        if (number(locator, parsed)) {
            by_index = true;
            target_idx = parsed;
        }
    }

    Text matched_rid;
    Text matched_name;
    uint32_t cur_idx = 0;
    bool in_sheets = false;
    bool found = false;
    for (;;) {
        auto e = wb.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || !is_sml(*e)) continue;
        if (e->depth == 2) in_sheets = (e->local() == "sheets");
        if (!in_sheets || e->depth != 3 || e->local() != "sheet") continue;
        Text sname = e->attr("name");
        const bool hit = (by_index && cur_idx == target_idx) || (!by_index && sname == locator);
        if (hit) {
            matched_rid = rel_attr(*e);
            auto kept_name = keep(arena, sname);
            if (!kept_name) return std::unexpected(kept_name.error());
            matched_name = *kept_name;
            auto kept_rid = keep(arena, matched_rid);
            if (!kept_rid) return std::unexpected(kept_rid.error());
            matched_rid = *kept_rid;
            out.index = cur_idx;
            found = true;
            break;
        }
        ++cur_idx;
    }
    if (!found) return stale;
    out.name = matched_name;

    auto rels_blob = doc.part("xl/_rels/workbook.xml.rels", doc.cancel);
    if (!rels_blob) return std::unexpected(rels_blob.error());
    opc::XmlPull rels;
    if (auto r = rels.open(doc.env.memory, rels_blob->text(), {.cancel = doc.cancel}); !r) return r;
    for (;;) {
        auto e = rels.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" || e->ns() != kRelPkgNs) {
            continue;
        }
        if (e->attr("TargetMode") == "External") continue;
        Text type = strip_rel_prefix(e->attr("Type"));
        Text target = e->attr("Target");
        if (target.empty()) continue;
        auto resolved = resolve_relative_uri(arena, "xl", target);
        if (!resolved) return std::unexpected(resolved.error());
        if (e->attr("Id") == matched_rid && type == "worksheet") {
            out.uri = *resolved;
        } else if (type == "sharedStrings" && out.sst_uri.empty()) {
            out.sst_uri = *resolved;
        } else if (type == "styles" && out.styles_uri.empty()) {
            out.styles_uri = *resolved;
        } else if (type == "theme" && out.theme_uri.empty()) {
            out.theme_uri = *resolved;
        }
    }
    if (out.uri.empty()) return stale;
    return {};
}

// Standard Office 2007-2024 default 12-color theme palette (0xRRGGBBAA).
struct ThemePalette {
    static constexpr uint32_t kSlots = 12;
    static constexpr Text kNames[kSlots] = {
        "dk1", "lt1", "dk2", "lt2",
        "accent1", "accent2", "accent3", "accent4", "accent5", "accent6",
        "hlink", "folHlink"
    };
    uint32_t rgba[kSlots] = {
        0x000000FFu, 0xFFFFFFFFu, 0x1F497DFFu, 0xEEECE1FFu,
        0x4F81BDFFu, 0xC0504DFFu, 0x9BBB59FFu, 0x8064A2FFu,
        0x4BACC6FFu, 0xF79646FFu, 0x0000FFFFu, 0x800080FFu
    };
    Text theme_name{"Office"};
    Text theme_uri{};
};

int32_t theme_slot_for_local(Text local) noexcept {
    for (uint32_t i = 0; i < ThemePalette::kSlots; ++i) {
        if (local == ThemePalette::kNames[i]) return static_cast<int32_t>(i);
    }
    return -1;
}

auto load_theme_palette(const Document& doc, Text theme_uri, SlabArena& arena, ThemePalette& pal) noexcept
        -> Expected<void> {
    Text uri = theme_uri.empty() ? Text("xl/theme/theme1.xml") : theme_uri;
    auto blob = doc.part(uri, doc.cancel);
    if (!blob) return {}; // Fallback to standard Office palette when workbook omits theme1.xml.
    auto kept_uri = keep(arena, uri);
    if (!kept_uri) return std::unexpected(kept_uri.error());
    pal.theme_uri = *kept_uri;

    opc::XmlPull xml;
    if (auto r = xml.open(doc.env.memory, blob->text(), {.cancel = doc.cancel}); !r) return r;
    bool in_scheme = false;
    int32_t active_slot = -1;
    uint32_t active_color = 0;
    bool has_color = false;
    int32_t pending_lum_mod = 100000;
    int32_t pending_lum_off = 0;
    bool has_lum_mod = false;
    bool has_lum_off = false;

    auto flush_slot = [&]() noexcept {
        if (active_slot >= 0 && has_color) {
            active_color = apply_dml_lum(active_color, pending_lum_mod, pending_lum_off, has_lum_mod, has_lum_off);
            pal.rgba[active_slot] = active_color;
        }
        active_slot = -1;
        has_color = false;
        pending_lum_mod = 100000;
        pending_lum_off = 0;
        has_lum_mod = false;
        has_lum_off = false;
    };

    for (;;) {
        auto e = xml.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!is_dml(*e)) continue;
        if (e->kind == Kind::Start) {
            if (e->local() == "theme") {
                Text nm = e->attr("name");
                if (!nm.empty()) {
                    auto kn = keep(arena, nm);
                    if (!kn) return std::unexpected(kn.error());
                    pal.theme_name = *kn;
                }
            } else if (e->local() == "clrScheme") {
                in_scheme = true;
            } else if (in_scheme && active_slot < 0) {
                active_slot = theme_slot_for_local(e->local());
            } else if (in_scheme && active_slot >= 0) {
                if (e->local() == "srgbClr") {
                    has_color = parse_hex_rgba8(e->attr("val"), active_color);
                } else if (e->local() == "sysClr") {
                    Text last = e->attr("lastClr");
                    if (!last.empty()) {
                        has_color = parse_hex_rgba8(last, active_color);
                    } else if (e->attr("val") == "windowText") {
                        active_color = 0x000000FFu;
                        has_color = true;
                    } else if (e->attr("val") == "window") {
                        active_color = 0xFFFFFFFFu;
                        has_color = true;
                    }
                } else if (has_color && e->local() == "tint") {
                    int32_t v = 0;
                    if (parse_int32(e->attr("val"), v)) active_color = apply_dml_tint(active_color, v);
                } else if (has_color && e->local() == "shade") {
                    int32_t v = 0;
                    if (parse_int32(e->attr("val"), v)) active_color = apply_dml_shade(active_color, v);
                } else if (has_color && e->local() == "lumMod") {
                    int32_t v = 0;
                    if (parse_int32(e->attr("val"), v)) {
                        pending_lum_mod = v;
                        has_lum_mod = true;
                    }
                } else if (has_color && e->local() == "lumOff") {
                    int32_t v = 0;
                    if (parse_int32(e->attr("val"), v)) {
                        pending_lum_off = v;
                        has_lum_off = true;
                    }
                }
            }
        } else if (e->kind == Kind::End) {
            if (e->local() == "clrScheme") {
                flush_slot();
                in_scheme = false;
            } else if (in_scheme && active_slot >= 0 && theme_slot_for_local(e->local()) == active_slot) {
                flush_slot();
            }
        }
    }
    return {};
}

// SpreadsheetML maps theme indices 0..3 as lt1, dk1, lt2, dk2 (swapped pairs vs clrScheme).
uint32_t sml_theme_color(const ThemePalette& pal, uint32_t theme_idx) noexcept {
    static constexpr uint32_t kMap[12] = {1, 0, 3, 2, 4, 5, 6, 7, 8, 9, 10, 11};
    if (theme_idx < 12) return pal.rgba[kMap[theme_idx]];
    return 0x000000FFu;
}

uint32_t indexed_legacy_color(uint32_t idx) noexcept {
    switch (idx) {
    case 0: case 8: case 64: return 0x000000FFu;
    case 1: case 9: case 65: return 0xFFFFFFFFu;
    case 2: case 10: return 0xFF0000FFu;
    case 3: case 11: return 0x00FF00FFu;
    case 4: case 12: return 0x0000FFFFu;
    case 5: case 13: return 0xFFFF00FFu;
    case 6: case 14: return 0xFF00FFFFu;
    case 7: case 15: return 0x00FFFFFFu;
    default: return 0x000000FFu;
    }
}

struct ParsedColor {
    uint32_t rgba8{};
    int32_t theme_index{-1};
    int32_t tint_pct100k{};
    bool present{};
    bool from_theme{};
};

ParsedColor parse_sml_color(const Event& e, const ThemePalette& pal) noexcept {
    ParsedColor out{};
    Text rgb = e.attr("rgb");
    Text theme = e.attr("theme");
    Text tint = e.attr("tint");
    Text indexed = e.attr("indexed");
    double tint_val = 0.0;
    const bool has_tint = parse_double(tint, tint_val);
    if (has_tint) {
        out.tint_pct100k = static_cast<int32_t>(std::lround(tint_val * 100000.0));
    }
    if (!theme.empty()) {
        unsigned tidx = 0;
        if (number(theme, tidx)) {
            out.theme_index = static_cast<int32_t>(tidx);
            out.rgba8 = apply_sml_tint(sml_theme_color(pal, tidx), has_tint ? tint_val : 0.0);
            out.present = true;
            out.from_theme = true;
            return out;
        }
    }
    if (!rgb.empty() && parse_hex_rgba8(rgb, out.rgba8)) {
        if (has_tint) out.rgba8 = apply_sml_tint(out.rgba8, tint_val);
        out.present = true;
        return out;
    }
    if (!indexed.empty()) {
        unsigned idx = 0;
        if (number(indexed, idx)) {
            out.rgba8 = indexed_legacy_color(idx);
            out.present = true;
            return out;
        }
    }
    return out;
}

auto load_shared_strings(const Document& doc, Text sst_uri, SlabArena& arena, Vec<Text>& out) noexcept
        -> Expected<void> {
    if (sst_uri.empty()) return {};
    auto blob = doc.part(sst_uri, doc.cancel);
    if (!blob) return {};
    opc::XmlPull xml;
    if (auto r = xml.open(doc.env.memory, blob->text(), {.cancel = doc.cancel}); !r) return r;
    bool in_si = false;
    bool in_t = false;
    String accum(doc.env.memory, Budget::staging);
    for (;;) {
        auto e = xml.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && is_sml(*e)) {
            if (e->local() == "si") {
                in_si = true;
                accum.clear();
            } else if (in_si && e->local() == "t") {
                in_t = true;
            }
        } else if (e->kind == Kind::Text && in_si && in_t) {
            if (auto r = xml.append_text(*e, accum); !r) return std::unexpected(r.error());
        } else if (e->kind == Kind::End && is_sml(*e)) {
            if (e->local() == "t") {
                in_t = false;
            } else if (e->local() == "si" && in_si) {
                auto kept = keep(arena, Text(accum.data(), accum.size()));
                if (!kept) return std::unexpected(kept.error());
                if (!out.push(*kept)) return budget;
                in_si = false;
            }
        }
    }
    return {};
}

uint32_t classify_resource_kind(Text rel_type) noexcept {
    if (rel_type == "image") return kResImage;
    if (rel_type == "drawing") return kResDrawing;
    if (rel_type == "chart") return kResChart;
    if (rel_type == "comments") return kResComment;
    if (rel_type.find("threadedComments") != Text::npos) return kResThreadedComment;
    if (rel_type == "externalLink" || rel_type == "hyperlink") return kResExternalLink;
    return kResOther;
}

Text guess_content_type(Text uri, uint32_t kind) noexcept {
    if (uri.ends_with(".png")) return "image/png";
    if (uri.ends_with(".jpg") || uri.ends_with(".jpeg")) return "image/jpeg";
    if (uri.ends_with(".gif")) return "image/gif";
    if (uri.ends_with(".svg")) return "image/svg+xml";
    if (uri.ends_with(".webp")) return "image/webp";
    switch (kind) {
    case kResDrawing: return "application/vnd.openxmlformats-officedocument.drawing+xml";
    case kResChart: return "application/vnd.openxmlformats-officedocument.drawingml.chart+xml";
    case kResComment: return "application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml";
    case kResThreadedComment: return "application/vnd.ms-excel.threadedcomments+xml";
    default: return "application/xml";
    }
}

struct DrawingAnchorInfo {
    Text rel_id{};
    Text anchor_ref{};
    Text title{};
    uint32_t kind{kResImage};
};

auto parse_drawing_anchors(const Document& doc, Text drawing_uri, SlabArena& arena,
                           Vec<DrawingAnchorInfo>& out) noexcept -> Expected<void> {
    auto blob = doc.part(drawing_uri, doc.cancel);
    if (!blob) return {};
    opc::XmlPull xml;
    if (auto r = xml.open(doc.env.memory, blob->text(), {.cancel = doc.cancel}); !r) return r;

    bool in_anchor = false;
    bool in_from = false;
    bool in_col = false;
    bool in_row = false;
    uint32_t from_col = 0;
    uint32_t from_row = 0;
    bool has_from = false;
    Text cur_title{};
    Text cur_rid{};
    uint32_t cur_kind = kResImage;
    String num_buf(doc.env.memory, Budget::staging);

    for (;;) {
        auto e = xml.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start) {
            if (is_xdr(*e) && (e->local() == "twoCellAnchor" || e->local() == "oneCellAnchor" || e->local() == "absoluteAnchor")) {
                in_anchor = true;
                in_from = false;
                has_from = false;
                from_col = 0;
                from_row = 0;
                cur_title = {};
                cur_rid = {};
                cur_kind = kResImage;
            } else if (in_anchor && is_xdr(*e) && e->local() == "from") {
                in_from = true;
            } else if (in_from && is_xdr(*e) && e->local() == "col") {
                in_col = true;
                num_buf.clear();
            } else if (in_from && is_xdr(*e) && e->local() == "row") {
                in_row = true;
                num_buf.clear();
            } else if (in_anchor && is_xdr(*e) && e->local() == "cNvPr") {
                Text nm = e->attr("name");
                if (!nm.empty()) {
                    auto kn = keep(arena, nm);
                    if (!kn) return std::unexpected(kn.error());
                    cur_title = *kn;
                }
            } else if (in_anchor && is_dml(*e) && e->local() == "blip") {
                Text rid = embed_attr(*e);
                if (!rid.empty()) {
                    auto kr = keep(arena, rid);
                    if (!kr) return std::unexpected(kr.error());
                    cur_rid = *kr;
                    cur_kind = kResImage;
                }
            } else if (in_anchor && e->local() == "chart") {
                Text rid = rel_attr(*e);
                if (!rid.empty()) {
                    auto kr = keep(arena, rid);
                    if (!kr) return std::unexpected(kr.error());
                    cur_rid = *kr;
                    cur_kind = kResChart;
                }
            }
        } else if (e->kind == Kind::Text && (in_col || in_row)) {
            if (!num_buf.append(e->bytes.data(), e->bytes.size())) return budget;
        } else if (e->kind == Kind::End) {
            if (in_col && is_xdr(*e) && e->local() == "col") {
                unsigned v = 0;
                if (number(Text(num_buf.data(), num_buf.size()), v)) {
                    from_col = v;
                    has_from = true;
                }
                in_col = false;
            } else if (in_row && is_xdr(*e) && e->local() == "row") {
                unsigned v = 0;
                if (number(Text(num_buf.data(), num_buf.size()), v)) {
                    from_row = v;
                    has_from = true;
                }
                in_row = false;
            } else if (in_from && is_xdr(*e) && e->local() == "from") {
                in_from = false;
            } else if (in_anchor && is_xdr(*e) &&
                       (e->local() == "twoCellAnchor" || e->local() == "oneCellAnchor" || e->local() == "absoluteAnchor")) {
                if (!cur_rid.empty()) {
                    DrawingAnchorInfo info{};
                    info.rel_id = cur_rid;
                    info.title = cur_title;
                    info.kind = cur_kind;
                    if (has_from) info.anchor_ref = format_cell_ref(arena, from_row, from_col);
                    if (!out.push(info)) return budget;
                }
                in_anchor = false;
            }
        }
    }
    return {};
}

auto collect_sheet_resources(const Document& doc, Text sheet_uri, SlabArena& arena,
                             Vec<SheetRenderResourceData>& out) noexcept -> Expected<void> {
    if (!doc.packaged() || sheet_uri.empty()) return {};
    auto rels_uri = rels_uri_for(arena, sheet_uri);
    if (!rels_uri) return std::unexpected(rels_uri.error());
    auto rels_blob = doc.part(*rels_uri, doc.cancel);
    if (!rels_blob) return {};

    opc::XmlPull rels;
    if (auto r = rels.open(doc.env.memory, rels_blob->text(), {.cancel = doc.cancel}); !r) return r;
    const Text sheet_dir = dir_of(sheet_uri);

    Vec<Text> drawing_uris(doc.env.memory, Budget::staging);
    for (;;) {
        auto e = rels.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" || e->ns() != kRelPkgNs) {
            continue;
        }
        Text rid = e->attr("Id");
        Text type = strip_rel_prefix(e->attr("Type"));
        Text target = e->attr("Target");
        if (target.empty()) continue;

        const bool external = e->attr("TargetMode") == "External";
        const uint32_t kind = external ? kResExternalLink : classify_resource_kind(type);
        Text resolved_uri;
        if (external) {
            auto kt = keep(arena, target);
            if (!kt) return std::unexpected(kt.error());
            resolved_uri = *kt;
        } else {
            auto ru = resolve_relative_uri(arena, sheet_dir, target);
            if (!ru) return std::unexpected(ru.error());
            resolved_uri = *ru;
        }

        auto kr = keep(arena, rid);
        if (!kr) return std::unexpected(kr.error());

        SheetRenderResourceData item{};
        item.rel_id = *kr;
        item.part_uri = resolved_uri;
        item.content_type = guess_content_type(resolved_uri, kind);
        item.kind = kind;
        if (!external) {
            auto part_blob = doc.part(resolved_uri, doc.cancel);
            if (part_blob) item.byte_size = static_cast<uint64_t>(part_blob->bytes().size());
        }
        if (!out.push(item)) return budget;

        if (kind == kResDrawing && !external) {
            if (!drawing_uris.push(resolved_uri)) return budget;
        }
    }

    // Expand each drawing's embedded images / charts with anchor cell references.
    for (std::size_t i = 0; i < drawing_uris.size(); ++i) {
        Text drawing_uri = drawing_uris[i];
        Vec<DrawingAnchorInfo> anchors(doc.env.memory, Budget::staging);
        if (auto r = parse_drawing_anchors(doc, drawing_uri, arena, anchors); !r) return r;

        auto drels_uri = rels_uri_for(arena, drawing_uri);
        if (!drels_uri) return std::unexpected(drels_uri.error());
        auto drels_blob = doc.part(*drels_uri, doc.cancel);
        if (!drels_blob) continue;

        opc::XmlPull drels;
        if (auto r = drels.open(doc.env.memory, drels_blob->text(), {.cancel = doc.cancel}); !r) return r;
        const Text drawing_dir = dir_of(drawing_uri);
        for (;;) {
            auto e = drels.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (e->kind != Kind::Start || e->depth != 2 || e->local() != "Relationship" || e->ns() != kRelPkgNs) {
                continue;
            }
            if (e->attr("TargetMode") == "External") continue;
            Text rid = e->attr("Id");
            Text type = strip_rel_prefix(e->attr("Type"));
            Text target = e->attr("Target");
            if (target.empty()) continue;

            const uint32_t kind = classify_resource_kind(type);
            if (kind != kResImage && kind != kResChart) continue;
            auto resolved = resolve_relative_uri(arena, drawing_dir, target);
            if (!resolved) return std::unexpected(resolved.error());
            auto kr = keep(arena, rid);
            if (!kr) return std::unexpected(kr.error());

            SheetRenderResourceData item{};
            item.rel_id = *kr;
            item.part_uri = *resolved;
            item.content_type = guess_content_type(*resolved, kind);
            item.kind = kind;
            for (std::size_t a = 0; a < anchors.size(); ++a) {
                if (anchors[a].rel_id == *kr) {
                    item.anchor_ref = anchors[a].anchor_ref;
                    item.title = anchors[a].title;
                    break;
                }
            }
            auto part_blob = doc.part(*resolved, doc.cancel);
            if (part_blob) item.byte_size = static_cast<uint64_t>(part_blob->bytes().size());
            if (!out.push(item)) return budget;
        }
    }
    return {};
}

} // namespace

auto Document::project_sheet_layout(const SheetRenderQuerySpec& q, SheetRenderLayoutData& out) const noexcept
        -> Expected<void> {
    ResolvedSheetInfo info{};
    if (auto r = resolve_sheet(*this, q.sheet_locator, out.arena, info); !r) return r;

    out.sheet_name = info.name;
    out.sheet_uri = info.uri;
    out.sheet_index = info.index;
    out.revision = revision;

    Blob ws_blob;
    String frag_buf(env.memory, Budget::staging);
    Text ws_xml;
    if (packaged()) {
        auto b = part(info.uri, cancel);
        if (!b) return std::unexpected(b.error());
        ws_blob = std::move(*b);
        ws_xml = ws_blob.text();
    } else {
        auto s = sheet_snapshot(frag_buf);
        if (!s) return std::unexpected(s.error());
        ws_xml = *s;
    }

    opc::XmlPull xml;
    if (auto r = xml.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;

    const uint32_t row_lo = q.has_start_row ? q.start_row0 : 0u;
    const uint32_t row_hi = q.has_max_rows
                                ? (row_lo > max_rows - q.max_rows ? max_rows : row_lo + q.max_rows)
                                : max_rows;

    uint32_t max_row_seen = 0;
    uint32_t max_col_seen = 0;
    uint32_t next_row0 = 0;
    uint32_t cur_row0 = 0;
    uint32_t next_col0 = 0;
    bool has_dim = false;

    for (;;) {
        auto e = xml.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Start || !is_sml(*e)) continue;

        const Text loc = e->local();
        if (loc == "dimension") {
            CellRange dim{};
            if (parse_range(e->attr("ref"), dim)) {
                out.row_count = dim.row + dim.rows;
                out.col_count = dim.col + dim.cols;
                has_dim = true;
            }
        } else if (loc == "sheetView") {
            Text sg = e->attr("showGridLines");
            if (!sg.empty()) out.show_gridlines = parse_bool_attr(sg, true) ? 1u : 0u;
            Text rtl = e->attr("rightToLeft");
            if (!rtl.empty()) out.right_to_left = parse_bool_attr(rtl, false) ? 1u : 0u;
        } else if (loc == "pane") {
            Text st = e->attr("state");
            if (st == "frozen" || st == "frozenSplit") {
                double xs = 0.0, ys = 0.0;
                if (parse_double(e->attr("xSplit"), xs) && xs > 0.0) {
                    out.frozen_cols = static_cast<uint32_t>(std::lround(xs));
                }
                if (parse_double(e->attr("ySplit"), ys) && ys > 0.0) {
                    out.frozen_rows = static_cast<uint32_t>(std::lround(ys));
                }
            }
        } else if (loc == "sheetFormatPr") {
            double dh = 0.0, dw = 0.0;
            if (parse_double(e->attr("defaultRowHeight"), dh) && dh > 0.0) {
                out.default_row_height_pt100 = static_cast<int32_t>(std::lround(dh * 100.0));
            }
            if (parse_double(e->attr("defaultColWidth"), dw) && dw > 0.0) {
                out.default_col_width_pt100 = static_cast<int32_t>(std::lround(dw * 100.0));
            }
        } else if (loc == "col") {
            unsigned cmin = 0, cmax = 0;
            if (number(e->attr("min"), cmin) && number(e->attr("max"), cmax) &&
                cmin >= 1 && cmax >= cmin && cmax <= max_cols) {
                SheetRenderColMetricData cm{};
                cm.min_col0 = cmin - 1;
                cm.max_col0 = cmax - 1;
                double w = 0.0;
                if (parse_double(e->attr("width"), w) && w >= 0.0) {
                    cm.width_pt100 = static_cast<int32_t>(std::lround(w * 100.0));
                }
                unsigned sxf = 0;
                if (number(e->attr("style"), sxf)) cm.style_xf_id = sxf;
                cm.hidden = parse_bool_attr(e->attr("hidden"), false) ? 1u : 0u;
                cm.collapsed = parse_bool_attr(e->attr("collapsed"), false) ? 1u : 0u;
                cm.custom_metric = parse_bool_attr(e->attr("customWidth"), false) ? 1u : 0u;
                unsigned ol = 0;
                if (number(e->attr("outlineLevel"), ol) && ol <= 255) cm.outline_level = static_cast<uint8_t>(ol);
                if (!out.cols.push(cm)) return budget;
            }
        } else if (loc == "row") {
            unsigned r1 = 0;
            uint32_t r0 = next_row0;
            const Text r_attr = e->attr("r");
            if (!r_attr.empty()) {
                if (!number(r_attr, r1) || r1 < 1 || r1 > max_rows) continue;
                r0 = r1 - 1;
            }
            if (r0 >= max_rows) continue;
            cur_row0 = r0;
            next_row0 = r0 + 1;
            next_col0 = 0;
            if (r0 + 1 > max_row_seen) max_row_seen = r0 + 1;
            if (r0 >= row_lo && r0 < row_hi) {
                SheetRenderRowMetricData rm{};
                rm.index_row0 = r0;
                double ht = 0.0;
                if (parse_double(e->attr("ht"), ht) && ht >= 0.0) {
                    rm.height_pt100 = static_cast<int32_t>(std::lround(ht * 100.0));
                }
                unsigned sxf = 0;
                if (number(e->attr("s"), sxf)) rm.style_xf_id = sxf;
                rm.hidden = parse_bool_attr(e->attr("hidden"), false) ? 1u : 0u;
                rm.collapsed = parse_bool_attr(e->attr("collapsed"), false) ? 1u : 0u;
                rm.custom_metric = parse_bool_attr(e->attr("customHeight"), false) ? 1u : 0u;
                unsigned ol = 0;
                if (number(e->attr("outlineLevel"), ol) && ol <= 255) rm.outline_level = static_cast<uint8_t>(ol);
                if (!out.rows.push(rm)) return budget;
            }
        } else if (loc == "c") {
            unsigned rr = cur_row0, cc = next_col0;
            const Text r_attr = e->attr("r");
            if (!r_attr.empty()) {
                if (!address(r_attr, rr, cc)) continue;
            }
            if (rr >= max_rows || cc >= max_cols) continue;
            next_col0 = cc + 1;
            if (rr + 1 > max_row_seen) max_row_seen = rr + 1;
            if (cc + 1 > max_col_seen) max_col_seen = cc + 1;
        } else if (loc == "mergeCell") {
            CellRange mr{};
            if (parse_range(e->attr("ref"), mr)) {
                SheetRenderMergeRangeData md{};
                md.start_row0 = mr.row;
                md.start_col0 = mr.col;
                md.row_count = mr.rows;
                md.col_count = mr.cols;
                if (!out.merges.push(md)) return budget;
            }
        } else if (q.include_print && loc == "pageSetUpPr") {
            out.fit_to_page = parse_bool_attr(e->attr("fitToPage"), false) ? 1u : 0u;
        } else if (q.include_print && loc == "pageSetup") {
            if (e->attr("orientation") == "landscape") out.landscape = 1u;
            unsigned sc = 0;
            if (number(e->attr("scale"), sc) && sc > 0 && sc <= 1000) {
                out.scale_pct100k = static_cast<int32_t>(sc * 1000u);
            }
            unsigned fw = 0, fh = 0;
            if (number(e->attr("fitToWidth"), fw)) out.fit_pages_wide = fw;
            if (number(e->attr("fitToHeight"), fh)) out.fit_pages_tall = fh;
        }
    }

    if (!has_dim) {
        out.row_count = max_row_seen;
        out.col_count = max_col_seen;
    } else {
        if (max_row_seen > out.row_count) out.row_count = max_row_seen;
        if (max_col_seen > out.col_count) out.col_count = max_col_seen;
    }
    return {};
}

auto Document::project_sheet_styles(const SheetRenderQuerySpec& q, SheetRenderStylesData& out) const noexcept
        -> Expected<void> {
    ResolvedSheetInfo info{};
    if (auto r = resolve_sheet(*this, q.sheet_locator, out.arena, info); !r) return r;

    out.revision = revision;

    ThemePalette pal{};
    if (packaged()) {
        if (auto r = load_theme_palette(*this, info.theme_uri, out.arena, pal); !r) return r;
    }
    out.theme_name = pal.theme_name;
    out.theme_uri = pal.theme_uri;

    for (uint32_t i = 0; i < ThemePalette::kSlots; ++i) {
        SheetRenderThemeColorData tc{};
        tc.name = ThemePalette::kNames[i];
        tc.slot_index = i;
        tc.base_rgba8 = pal.rgba[i];
        if (!out.theme_colors.push(tc)) return budget;
    }

    struct NumFmtItem {
        uint32_t id{};
        Text code{};
    };
    struct FontItem {
        Text name{"Calibri"};
        int32_t size_pt100{1100};
        ParsedColor color{};
        uint8_t bold{}, italic{}, underline{}, strike{};
    };
    struct FillItem {
        ParsedColor fg{};
        bool has_fill{};
    };
    struct BorderItem {
        ParsedColor color{};
        bool has_border{};
    };
    struct XfItem {
        uint32_t font_id{};
        uint32_t fill_id{};
        uint32_t border_id{};
        uint32_t num_fmt_id{};
        uint32_t xf_ref_id{};
        uint8_t wrap_text{};
        uint8_t horizontal{kAlignHGeneral};
        uint8_t vertical{kAlignVBottom};
        bool apply_font{}, apply_fill{}, apply_border{}, apply_num_fmt{}, apply_align{};
        bool has_apply_font{}, has_apply_fill{}, has_apply_border{}, has_apply_num_fmt{}, has_apply_align{};
    };

    Vec<NumFmtItem> num_fmts(env.memory, Budget::staging);
    Vec<FontItem> fonts(env.memory, Budget::staging);
    Vec<FillItem> fills(env.memory, Budget::staging);
    Vec<BorderItem> borders(env.memory, Budget::staging);
    Vec<XfItem> style_xfs(env.memory, Budget::staging);
    Vec<XfItem> cell_xfs(env.memory, Budget::staging);

    Text styles_uri = info.styles_uri.empty() ? Text("xl/styles.xml") : info.styles_uri;
    auto styles_blob = packaged() ? part(styles_uri, cancel) : Expected<Blob>(std::unexpected(InternalError::Stale));
    if (styles_blob) {
        opc::XmlPull xml;
        if (auto r = xml.open(env.memory, styles_blob->text(), {.cancel = cancel}); !r) return r;

        enum class Sec { None, NumFmts, Fonts, Fills, Borders, CellStyleXfs, CellXfs };
        Sec sec = Sec::None;
        bool in_font = false, in_fill = false, in_border = false, in_xf = false;
        FontItem cur_font{};
        FillItem cur_fill{};
        BorderItem cur_border{};
        XfItem cur_xf{};

        for (;;) {
            auto e = xml.next();
            if (!e) return std::unexpected(e.error());
            if (e->kind == Kind::Finished) break;
            if (!is_sml(*e)) continue;
            const Text loc = e->local();

            if (e->kind == Kind::Start) {
                if (e->depth == 2) {
                    if (loc == "numFmts") sec = Sec::NumFmts;
                    else if (loc == "fonts") sec = Sec::Fonts;
                    else if (loc == "fills") sec = Sec::Fills;
                    else if (loc == "borders") sec = Sec::Borders;
                    else if (loc == "cellStyleXfs") sec = Sec::CellStyleXfs;
                    else if (loc == "cellXfs") sec = Sec::CellXfs;
                    else sec = Sec::None;
                } else if (sec == Sec::NumFmts && loc == "numFmt") {
                    unsigned id = 0;
                    if (number(e->attr("numFmtId"), id)) {
                        auto code = keep(out.arena, e->attr("formatCode"));
                        if (!code) return std::unexpected(code.error());
                        if (!num_fmts.push(NumFmtItem{id, *code})) return budget;
                    }
                } else if (sec == Sec::Fonts) {
                    if (loc == "font") {
                        in_font = true;
                        cur_font = {};
                    } else if (in_font) {
                        if (loc == "name") {
                            auto kn = keep(out.arena, e->attr("val"));
                            if (!kn) return std::unexpected(kn.error());
                            if (!kn->empty()) cur_font.name = *kn;
                        } else if (loc == "sz") {
                            double sz = 0.0;
                            if (parse_double(e->attr("val"), sz) && sz > 0.0) {
                                cur_font.size_pt100 = static_cast<int32_t>(std::lround(sz * 100.0));
                            }
                        } else if (loc == "b") {
                            cur_font.bold = parse_bool_attr(e->attr("val"), true) ? 1u : 0u;
                        } else if (loc == "i") {
                            cur_font.italic = parse_bool_attr(e->attr("val"), true) ? 1u : 0u;
                        } else if (loc == "u") {
                            cur_font.underline = (e->attr("val") == "none") ? 0u : 1u;
                        } else if (loc == "strike") {
                            cur_font.strike = parse_bool_attr(e->attr("val"), true) ? 1u : 0u;
                        } else if (loc == "color") {
                            cur_font.color = parse_sml_color(*e, pal);
                        }
                    }
                } else if (sec == Sec::Fills) {
                    if (loc == "fill") {
                        in_fill = true;
                        cur_fill = {};
                    } else if (in_fill) {
                        if (loc == "patternFill") {
                            Text pt = e->attr("patternType");
                            if (!pt.empty() && pt != "none") cur_fill.has_fill = true;
                        } else if (loc == "fgColor") {
                            cur_fill.fg = parse_sml_color(*e, pal);
                        }
                    }
                } else if (sec == Sec::Borders) {
                    if (loc == "border") {
                        in_border = true;
                        cur_border = {};
                    } else if (in_border) {
                        if (loc == "left" || loc == "right" || loc == "top" || loc == "bottom") {
                            Text st = e->attr("style");
                            if (!st.empty() && st != "none") cur_border.has_border = true;
                        } else if (loc == "color" && !cur_border.color.present) {
                            cur_border.color = parse_sml_color(*e, pal);
                        }
                    }
                } else if ((sec == Sec::CellStyleXfs || sec == Sec::CellXfs) && loc == "xf") {
                    in_xf = true;
                    cur_xf = {};
                    unsigned v = 0;
                    if (number(e->attr("fontId"), v)) cur_xf.font_id = v;
                    if (number(e->attr("fillId"), v)) cur_xf.fill_id = v;
                    if (number(e->attr("borderId"), v)) cur_xf.border_id = v;
                    if (number(e->attr("numFmtId"), v)) cur_xf.num_fmt_id = v;
                    if (number(e->attr("xfId"), v)) cur_xf.xf_ref_id = v;
                    const Text af = e->attr("applyFont");
                    const Text afl = e->attr("applyFill");
                    const Text ab = e->attr("applyBorder");
                    const Text anf = e->attr("applyNumberFormat");
                    const Text aa = e->attr("applyAlignment");
                    cur_xf.has_apply_font = !af.empty();
                    cur_xf.has_apply_fill = !afl.empty();
                    cur_xf.has_apply_border = !ab.empty();
                    cur_xf.has_apply_num_fmt = !anf.empty();
                    cur_xf.has_apply_align = !aa.empty();
                    cur_xf.apply_font = parse_bool_attr(af, false);
                    cur_xf.apply_fill = parse_bool_attr(afl, false);
                    cur_xf.apply_border = parse_bool_attr(ab, false);
                    cur_xf.apply_num_fmt = parse_bool_attr(anf, false);
                    cur_xf.apply_align = parse_bool_attr(aa, false);
                } else if (in_xf && loc == "alignment") {
                    cur_xf.horizontal = parse_align_h(e->attr("horizontal"));
                    cur_xf.vertical = parse_align_v(e->attr("vertical"));
                    cur_xf.wrap_text = parse_bool_attr(e->attr("wrapText"), false) ? 1u : 0u;
                    cur_xf.apply_align = true;
                }
            } else if (e->kind == Kind::End) {
                if (e->depth == 2) {
                    sec = Sec::None;
                } else if (sec == Sec::Fonts && loc == "font" && in_font) {
                    if (!fonts.push(cur_font)) return budget;
                    in_font = false;
                } else if (sec == Sec::Fills && loc == "fill" && in_fill) {
                    if (!fills.push(cur_fill)) return budget;
                    in_fill = false;
                } else if (sec == Sec::Borders && loc == "border" && in_border) {
                    if (!borders.push(cur_border)) return budget;
                    in_border = false;
                } else if (sec == Sec::CellStyleXfs && loc == "xf" && in_xf) {
                    if (!style_xfs.push(cur_xf)) return budget;
                    in_xf = false;
                } else if (sec == Sec::CellXfs && loc == "xf" && in_xf) {
                    if (!cell_xfs.push(cur_xf)) return budget;
                    in_xf = false;
                }
            }
        }
    }

    auto resolve_numfmt = [&](uint32_t id) noexcept -> Text {
        for (std::size_t i = 0; i < num_fmts.size(); ++i) {
            if (num_fmts[i].id == id) return num_fmts[i].code;
        }
        Text b = builtin_numfmt_code(id);
        return b.empty() ? Text("General") : b;
    };

    if (cell_xfs.size() == 0) {
        // Synthesize default xf 0 for minimal workbooks without styles.xml.
        SheetRenderStyleEntryData def{};
        def.font_name = "Calibri";
        def.num_fmt_code = "General";
        def.source_layer = kLayerDefault;
        if (!out.styles.push(def)) return budget;
        return {};
    }

    for (std::size_t i = 0; i < cell_xfs.size(); ++i) {
        const XfItem& xf = cell_xfs[i];
        const bool has_base = xf.xf_ref_id < style_xfs.size();
        const XfItem* base = has_base ? &style_xfs[xf.xf_ref_id] : nullptr;

        const uint32_t eff_font_id =
            (base && !(xf.apply_font || (!xf.has_apply_font && xf.font_id != 0))) ? base->font_id : xf.font_id;
        const uint32_t eff_fill_id =
            (base && !(xf.apply_fill || (!xf.has_apply_fill && xf.fill_id != 0))) ? base->fill_id : xf.fill_id;
        const uint32_t eff_border_id =
            (base && !(xf.apply_border || (!xf.has_apply_border && xf.border_id != 0))) ? base->border_id : xf.border_id;
        const uint32_t eff_num_fmt_id =
            (base && !(xf.apply_num_fmt || (!xf.has_apply_num_fmt && xf.num_fmt_id != 0))) ? base->num_fmt_id : xf.num_fmt_id;

        SheetRenderStyleEntryData entry{};
        entry.xf_id = static_cast<uint32_t>(i);
        entry.font_id = eff_font_id;
        entry.fill_id = eff_fill_id;
        entry.border_id = eff_border_id;
        entry.num_fmt_id = eff_num_fmt_id;
        entry.cell_style_xf_id = xf.xf_ref_id;
        entry.num_fmt_code = resolve_numfmt(eff_num_fmt_id);
        if (base && !xf.apply_align) {
            entry.wrap_text = base->wrap_text;
            entry.horizontal = base->horizontal;
            entry.vertical = base->vertical;
        } else {
            entry.wrap_text = xf.wrap_text;
            entry.horizontal = xf.horizontal;
            entry.vertical = xf.vertical;
        }

        bool used_theme = false;
        if (eff_font_id < fonts.size()) {
            const FontItem& f = fonts[eff_font_id];
            entry.font_name = f.name;
            entry.font_size_pt100 = f.size_pt100;
            entry.bold = f.bold;
            entry.italic = f.italic;
            entry.underline = f.underline;
            entry.strike = f.strike;
            if (f.color.present) {
                entry.font_rgba8 = f.color.rgba8;
                entry.font_theme_index = f.color.theme_index;
                entry.font_tint_pct100k = f.color.tint_pct100k;
                if (f.color.from_theme) used_theme = true;
            }
        } else {
            entry.font_name = "Calibri";
        }

        if (eff_fill_id < fills.size()) {
            const FillItem& fl = fills[eff_fill_id];
            entry.has_fill = fl.has_fill ? 1u : 0u;
            if (fl.fg.present) {
                entry.fill_rgba8 = fl.fg.rgba8;
                entry.fill_theme_index = fl.fg.theme_index;
                entry.fill_tint_pct100k = fl.fg.tint_pct100k;
                if (fl.fg.from_theme) used_theme = true;
            }
        }

        if (eff_border_id < borders.size()) {
            const BorderItem& bd = borders[eff_border_id];
            entry.has_border = bd.has_border ? 1u : 0u;
            if (bd.color.present) {
                entry.border_rgba8 = bd.color.rgba8;
                if (bd.color.from_theme) used_theme = true;
            }
        }

        const bool has_custom_xf = xf.apply_font || xf.apply_fill || xf.apply_border ||
                                   xf.apply_num_fmt || xf.apply_align ||
                                   xf.font_id != 0 || xf.fill_id != 0 || xf.border_id != 0 || xf.num_fmt_id != 0;
        if (used_theme) {
            entry.source_layer = kLayerTheme;
        } else if (has_custom_xf) {
            entry.source_layer = kLayerCellXf;
        } else if (has_base && style_xfs.size() > 0) {
            entry.source_layer = kLayerCellStyleXf;
        } else {
            entry.source_layer = kLayerDefault;
        }

        if (!out.styles.push(entry)) return budget;
    }
    return {};
}

auto Document::project_sheet_values(const SheetRenderQuerySpec& q, SheetRenderValuesData& out) const noexcept
        -> Expected<void> {
    ResolvedSheetInfo info{};
    if (auto r = resolve_sheet(*this, q.sheet_locator, out.arena, info); !r) return r;

    out.sheet_name = info.name;
    out.sheet_uri = info.uri;
    out.revision = revision;
    out.window_start_row0 = q.has_start_row ? q.start_row0 : 0u;
    out.window_start_col0 = q.has_start_col ? q.start_col0 : 0u;

    Vec<Text> shared(env.memory, Budget::staging);
    if (packaged()) {
        if (auto r = load_shared_strings(*this, info.sst_uri, out.arena, shared); !r) return r;
    }

    Blob ws_blob;
    String frag_buf(env.memory, Budget::staging);
    Text ws_xml;
    if (packaged()) {
        auto b = part(info.uri, cancel);
        if (!b) return std::unexpected(b.error());
        ws_blob = std::move(*b);
        ws_xml = ws_blob.text();
    } else {
        auto s = sheet_snapshot(frag_buf);
        if (!s) return std::unexpected(s.error());
        ws_xml = *s;
    }

    const uint32_t row_lo = q.has_start_row ? q.start_row0 : 0u;
    const uint32_t row_hi = q.has_max_rows
                                ? (row_lo > max_rows - q.max_rows ? max_rows : row_lo + q.max_rows)
                                : max_rows;
    const uint32_t col_lo = q.has_start_col ? q.start_col0 : 0u;
    const uint32_t col_hi = q.has_max_cols
                                ? (col_lo > max_cols - q.max_cols ? max_cols : col_lo + q.max_cols)
                                : max_cols;

    opc::XmlPull xml;
    if (auto r = xml.open(env.memory, ws_xml, {.cancel = cancel}); !r) return r;

    bool in_cell = false;
    bool in_v = false;
    bool in_f = false;
    bool in_is = false;
    bool in_t = false;
    bool cell_in_window = false;
    uint32_t next_row0 = 0;
    uint32_t cur_row_idx0 = 0;
    uint32_t next_col0 = 0;
    uint32_t cur_row_style = 0;
    bool cur_row_custom_format = false;
    uint32_t cur_row0 = 0;
    uint32_t cur_col0 = 0;
    uint32_t cur_style = 0;
    char cell_type = '\0'; // '\0'=n, 's'=shared, 'i'=inlineStr, 'b'=bool, 'e'=error, 'S'=str, 'd'=date
    struct ColStyle {
        uint32_t min_col0{};
        uint32_t max_col0{};
        uint32_t style_xf_id{};
    };
    Vec<ColStyle> col_styles(env.memory, Budget::staging);
    String v_buf(env.memory, Budget::staging);
    String f_buf(env.memory, Budget::staging);
    String is_buf(env.memory, Budget::staging);

    auto find_col_style = [&](uint32_t col0) noexcept -> uint32_t {
        for (std::size_t i = 0; i < col_styles.size(); ++i) {
            if (col0 >= col_styles[i].min_col0 && col0 <= col_styles[i].max_col0) {
                return col_styles[i].style_xf_id;
            }
        }
        return 0;
    };

    for (;;) {
        auto e = xml.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind != Kind::Text && !is_sml(*e)) continue;

        if (e->kind == Kind::Start) {
            const Text loc = e->local();
            if (loc == "col") {
                unsigned cmin = 0, cmax = 0, cs = 0;
                if (number(e->attr("min"), cmin) && number(e->attr("max"), cmax) &&
                    cmin >= 1 && cmax >= cmin && cmax <= max_cols &&
                    number(e->attr("style"), cs) && cs != 0) {
                    if (!col_styles.push(ColStyle{cmin - 1, cmax - 1, cs})) return budget;
                }
            } else if (loc == "row") {
                unsigned r1 = 0;
                uint32_t r0 = next_row0;
                const Text r_attr = e->attr("r");
                if (!r_attr.empty()) {
                    if (!number(r_attr, r1) || r1 < 1 || r1 > max_rows) return malformed;
                    r0 = r1 - 1;
                }
                cur_row_idx0 = r0;
                next_row0 = r0 + 1;
                next_col0 = 0;
                unsigned rs = 0;
                cur_row_custom_format = parse_bool_attr(e->attr("customFormat"), false);
                cur_row_style = number(e->attr("s"), rs) ? rs : 0;
            } else if (loc == "c") {
                unsigned rr = cur_row_idx0, cc = next_col0;
                const Text r_attr = e->attr("r");
                if (!r_attr.empty()) {
                    if (!address(r_attr, rr, cc)) return malformed;
                }
                if (rr >= max_rows || cc >= max_cols) return malformed;
                next_col0 = cc + 1;
                ++out.total_cells_in_sheet;
                cur_row0 = rr;
                cur_col0 = cc;
                cell_in_window = (rr >= row_lo && rr < row_hi && cc >= col_lo && cc < col_hi);
                if (!cell_in_window) {
                    out.truncated = 1u;
                } else {
                    in_cell = true;
                    in_v = false;
                    in_f = false;
                    in_is = false;
                    in_t = false;
                    cur_style = 0;
                    const Text s_attr = e->attr("s");
                    unsigned sxf = 0;
                    if (!s_attr.empty() && number(s_attr, sxf)) {
                        cur_style = sxf;
                    } else if (cur_row_custom_format && cur_row_style != 0) {
                        cur_style = cur_row_style;
                    } else {
                        cur_style = find_col_style(cc);
                    }
                    Text ct = e->attr("t");
                    if (ct == "s") cell_type = 's';
                    else if (ct == "inlineStr") cell_type = 'i';
                    else if (ct == "b") cell_type = 'b';
                    else if (ct == "e") cell_type = 'e';
                    else if (ct == "str") cell_type = 'S';
                    else if (ct == "d") cell_type = 'd';
                    else cell_type = '\0';
                    v_buf.clear();
                    f_buf.clear();
                    is_buf.clear();
                }
            } else if (in_cell) {
                if (loc == "v") in_v = true;
                else if (loc == "f") in_f = true;
                else if (loc == "is") in_is = true;
                else if (in_is && loc == "t") in_t = true;
            }
        } else if (e->kind == Kind::Text && in_cell) {
            if (in_v) {
                if (auto r = xml.append_text(*e, v_buf); !r) return std::unexpected(r.error());
            } else if (in_f) {
                if (auto r = xml.append_text(*e, f_buf); !r) return std::unexpected(r.error());
            } else if (in_is && in_t) {
                if (auto r = xml.append_text(*e, is_buf); !r) return std::unexpected(r.error());
            }
        } else if (e->kind == Kind::End) {
            const Text loc = e->local();
            if (in_cell) {
                if (loc == "v") in_v = false;
                else if (loc == "f") in_f = false;
                else if (loc == "t") in_t = false;
                else if (loc == "is") in_is = false;
                else if (loc == "c") {
                    SheetRenderCellData cell{};
                    cell.cell_row0 = cur_row0;
                    cell.cell_col0 = cur_col0;
                    cell.style_xf_id = cur_style;

                    const Text vtxt(v_buf.data(), v_buf.size());
                    const Text ftxt(f_buf.data(), f_buf.size());
                    const Text istxt(is_buf.data(), is_buf.size());

                    if (!ftxt.empty()) {
                        cell.kind = kCellFormula;
                        auto kf = keep(out.arena, ftxt);
                        if (!kf) return std::unexpected(kf.error());
                        cell.formula = *kf;
                        if (cell_type == 'e') {
                            cell.error_code = parse_error_code(vtxt);
                        } else if (cell_type == 'b') {
                            cell.bool_value = parse_bool_attr(vtxt, false) ? 1u : 0u;
                        } else if (cell_type == 'S') {
                            auto kv = keep(out.arena, vtxt);
                            if (!kv) return std::unexpected(kv.error());
                            cell.text = *kv;
                        } else if (!vtxt.empty()) {
                            double d = 0.0;
                            if (parse_double(vtxt, d)) cell.number_value = d;
                            auto kv = keep(out.arena, vtxt);
                            if (!kv) return std::unexpected(kv.error());
                            cell.text = *kv;
                        }
                    } else if (cell_type == 's') {
                        cell.kind = kCellText;
                        unsigned idx = 0;
                        if (number(vtxt, idx) && idx < shared.size()) {
                            cell.text = shared[idx];
                        }
                    } else if (cell_type == 'i') {
                        cell.kind = kCellText;
                        auto ki = keep(out.arena, istxt);
                        if (!ki) return std::unexpected(ki.error());
                        cell.text = *ki;
                    } else if (cell_type == 'S' || cell_type == 'd') {
                        if (cell_type == 'd' && vtxt.empty()) {
                            cell.kind = kCellBlank;
                        } else {
                            cell.kind = kCellText;
                            auto kv = keep(out.arena, vtxt);
                            if (!kv) return std::unexpected(kv.error());
                            cell.text = *kv;
                        }
                    } else if (cell_type == 'b') {
                        cell.kind = kCellBool;
                        cell.bool_value = parse_bool_attr(vtxt, false) ? 1u : 0u;
                    } else if (cell_type == 'e') {
                        cell.kind = kCellError;
                        cell.error_code = parse_error_code(vtxt);
                        auto kv = keep(out.arena, vtxt);
                        if (!kv) return std::unexpected(kv.error());
                        cell.text = *kv;
                    } else if (!vtxt.empty()) {
                        cell.kind = kCellNumber;
                        double d = 0.0;
                        if (!parse_double(vtxt, d) || !std::isfinite(d)) return malformed;
                        cell.number_value = d;
                    } else {
                        cell.kind = kCellBlank;
                    }

                    if (!out.cells.push(cell)) return budget;
                    in_cell = false;
                }
            }
        }
    }

    if (q.include_resources) {
        if (auto r = collect_sheet_resources(*this, info.uri, out.arena, out.resources); !r) return r;
    }
    return {};
}

} // namespace ox
