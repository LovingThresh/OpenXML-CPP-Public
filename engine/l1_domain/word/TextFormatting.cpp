#include "TextFormatting.hpp"
#include <cstdio>

namespace ox::word {
namespace {
constexpr Text run_order =
    "rStyle rFonts b bCs i iCs caps smallCaps strike dstrike outline shadow emboss imprint noProof snapToGrid "
    "vanish webHidden color spacing w kern position sz szCs highlight u effect bdr shd fitText vertAlign rtl cs "
    "em lang eastAsianLayout specVanish oMath rPrChange";
constexpr Text para_order =
    "pStyle keepNext keepLines pageBreakBefore framePr widowControl numPr suppressLineNumbers pBdr shd tabs "
    "suppressAutoHyphens kinsoku wordWrap overflowPunct topLinePunct autoSpaceDE autoSpaceDN bidi adjustRightInd "
    "snapToGrid spacing ind contextualSpacing mirrorIndents suppressOverlap jc textDirection textAlignment "
    "textboxTightWrap outlineLvl divId cnfStyle rPr sectPr pPrChange";

bool member(Text words, Text name) noexcept {
    while (!words.empty()) {
        const auto i = words.find(' ');
        if (words.substr(0, i) == name) return true;
        if (i == Text::npos) break;
        words.remove_prefix(i + 1);
    }
    return false;
}

// Merge in schema order, replacing only properties addressed by the patch.
// Keep the original container so scoped prefixes on retained children survive.
class Properties {
    Writer& out;
    const Xml& x;
    Text tag, order;
    uint32_t original, cursor, offset;
    bool opened{}, clone{}, inherited_w{};
    void open() noexcept {
        if (opened) return;
        opened = true;
        if (original != none) x.start(out, original);
        else { start_word_scoped(out, x[0].ns, tag, inherited_w); out << ">"; }
    }
public:
    Properties(Writer& w, const Xml& xml, uint32_t id, Text name, bool copy = false, bool inherit_w = false) noexcept
        : out(w), x(xml), tag(name), order(name == "pPr" ? para_order : run_order),
          original(id), cursor(id + 1), offset(id == none ? 0 : xml[id].open), clone(copy), inherited_w(inherit_w) {}

    void before(Text key) noexcept {
        open();
        if (original == none) return;
        const auto rank = [&](Text name) {
            Text rest = order;
            while (!rest.empty()) {
                const auto space = rest.find(' ');
                if (rest.substr(0, space) == name) return order.size() - rest.size();
                if (space == Text::npos) break;
                rest.remove_prefix(space + 1);
            }
            return Text::npos;
        };
        const auto target = rank(key);
        while (cursor < x[original].next) {
            const auto& n = x[cursor];
            if (!key.empty() && word_ns(n.ns) && rank(n.name) > target) break;
            if (n.is(key) || (clone && n.is("sectPr"))) {
                out << x.span(offset, n.begin);
                offset = n.end;
            }
            cursor = n.next;
        }
        const auto limit = cursor == x[original].next ? x[original].close : x[cursor].begin;
        out << x.span(offset, limit);
        offset = limit;
    }
    void start(Text key) noexcept { before(key); start_word_scoped(out, x[0].ns, key, inherited_w); }
    void val(Text key, Text value) noexcept {
        if (value.empty()) return;
        start(key);
        out << " w:val=\"";
        out.escape_attr(value);
        out << "\"/>";
    }
    void toggle(Text key, uint8_t flag) noexcept {
        if (flag) val(key, flag == 2 ? "1" : "0");
    }
    auto finish() noexcept -> Expected<void> {
        if (original != none) { before({}); x.finish(out, original); }
        else if (opened) out << "</w:" << tag << ">";
        if (!out.good()) return budget;
        return {};
    }
};
void attribute(Writer& out, Text key, Text value) noexcept {
    if (!value.empty()) {
        out << " w:" << key << "=\"";
        out.escape_attr(value);
        out << "\"";
    }
}
int twips(int pt100) noexcept { return (pt100 + (pt100 < 0 ? -2 : 2)) / 5; }
} // namespace

auto run_properties(Writer& out, const Xml& x, uint32_t base, const WordRunFormat& f, bool inherited_w) noexcept -> Expected<void> {
    Properties p(out, x, base, "rPr", false, inherited_w);
    p.val("rStyle", f.style);
    if (!f.font.empty() || !f.east_asia.empty() || !f.complex.empty()) {
        p.start("rFonts");
        auto old = x.child(base, "rFonts");
        attribute(out, "ascii", f.font.empty() ? x.w(old, "ascii") : f.font);
        attribute(out, "hAnsi", f.font.empty() ? x.w(old, "hAnsi") : f.font);
        attribute(out, "eastAsia", f.east_asia.empty() ? x.w(old, "eastAsia") : f.east_asia);
        attribute(out, "cs", f.complex.empty() ? x.w(old, "cs") : f.complex);
        out << "/>";
    }
    p.toggle("b", f.bold);
    p.toggle("i", f.italic);
    p.toggle("strike", f.strike);
    p.toggle("vanish", f.hidden);
    if (f.has_color) {
        char color[7];
        std::snprintf(color, sizeof(color), "%06X", f.color >> 8);
        p.val("color", color);
    }
    if (f.has_spacing) {
        p.start("spacing");
        out << " w:val=\"" << twips(f.spacing) << "\"/>";
    }
    if (f.size) {
        p.start("sz");
        out << " w:val=\"" << (f.size + 25) / 50 << "\"/>";
    }
    if (!f.highlight.empty() && !member("black blue cyan green magenta red yellow white darkBlue darkCyan "
        "darkGreen darkMagenta darkRed darkYellow darkGray lightGray none", f.highlight)) return invalid;
    p.val("highlight", f.highlight);
    if (!f.underline.empty() && !member("none single words double thick dotted dottedHeavy dash dashedHeavy "
        "dashLong dashLongHeavy dotDash dashDotHeavy dotDotDash dashDotDotHeavy wave wavyHeavy wavyDouble", f.underline))
        return invalid;
    p.val("u", f.underline);
    if (!f.vertical.empty() && !member("baseline subscript superscript", f.vertical)) return invalid;
    p.val("vertAlign", f.vertical);
    return p.finish();
}

auto paragraph_properties(Writer& out, const Xml& x, uint32_t base, const WordParagraphFormat& f,
                          bool clone, bool inherited_w) noexcept -> Expected<void> {
    Properties p(out, x, base, "pPr", clone, inherited_w);
    p.val("pStyle", f.style);
    p.toggle("keepNext", f.keep_next);
    p.toggle("keepLines", f.keep_lines);
    p.toggle("pageBreakBefore", f.page_break);
    p.toggle("widowControl", f.widow_control);
    if (f.suppress || f.numbered || f.has_level) {
        if (f.level > 8 || (f.suppress && (f.numbered || f.has_level)) ||
            (!f.suppress && (!f.num_id || f.num_id > INT32_MAX))) return invalid;
        p.start("numPr");
        out << ">";
        if (!f.suppress) out << "<w:ilvl w:val=\"" << f.level << "\"/>";
        out << "<w:numId w:val=\"" << f.num_id << "\"/></w:numPr>";
    }
    if (!f.borders.empty()) {
        if (!member("none single double dotted dashed thick", f.borders)) return invalid;
        p.start("pBdr");
        out << ">";
        for (Text side : {"top","left","bottom","right"})
            out << "<w:" << side << " w:val=\"" << f.borders << "\"/>";
        out << "</w:pBdr>";
    }
    if (!f.tabs.empty()) {
        p.start("tabs");
        out << ">";
        for (auto t : f.tabs) {
            if (!member("clear left center right decimal bar num start end", t.alignment) ||
                (!t.leader.empty() && !member("none dot hyphen underscore heavy middleDot", t.leader))) return invalid;
            out << "<w:tab w:val=\"" << t.alignment << "\" w:pos=\"" << twips(t.position_pt100) << "\"";
            attribute(out, "leader", t.leader);
            out << "/>";
        }
        out << "</w:tabs>";
    }
    auto length = [&](Text key, int val, Text child) {
        if (val >= 0) out << " w:" << key << "=\"" << twips(val) << "\"";
        else attribute(out, key, x.w(x.child(base, child), key));
    };
    if (f.before >= 0 || f.after >= 0 || f.line >= 0) {
        p.start("spacing");
        length("before", f.before, "spacing");
        length("after", f.after, "spacing");
        length("line", f.line, "spacing");
        attribute(out, "lineRule", f.line >= 0 ? "auto" : x.w(x.child(base, "spacing"), "lineRule"));
        out << "/>";
    }
    if (f.left >= 0 || f.right >= 0 || f.first_line >= 0 || f.hanging >= 0) {
        if (f.first_line >= 0 && f.hanging >= 0) return invalid;
        p.start("ind");
        length("left", f.left, "ind");
        length("right", f.right, "ind");
        if (f.hanging < 0) length("firstLine", f.first_line, "ind");
        if (f.first_line < 0) length("hanging", f.hanging, "ind");
        out << "/>";
    }
    if (!f.alignment.empty() && !member("left center right justify both distribute start end", f.alignment)) return invalid;
    p.val("jc", f.alignment == "justify" ? "both" : f.alignment);
    return p.finish();
}

auto emit_runs(Writer& out, const Xml& x, std::span<const WordRun> runs, bool inherited_w) noexcept -> Expected<void> {
    for (const auto& r : runs) {
        start_word_scoped(out, x[0].ns, "r", inherited_w);
        out << ">";
        if (auto v = run_properties(out, x, none, r.format, inherited_w); !v) return v;
        emit_text(out, x[0].ns, r.text, false, inherited_w);
        out << "</w:r>";
    }
    if (!out.good()) return budget;
    return {};
}
} // namespace ox::word
