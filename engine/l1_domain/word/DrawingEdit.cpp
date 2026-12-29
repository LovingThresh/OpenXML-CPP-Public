#include "Media.hpp"

namespace ox::word {
namespace {
uint32_t child(const Xml& x, uint32_t p, Text ns, Text names) noexcept {
    if (p != none)
        for (auto i = p + 1; i < x[p].next; i = x[i].next)
            if (x[i].ns == ns && one_of(x[i].name, names)) return i;
    return none;
}

// All offsets refer to the original part. Keep the original tag, namespace
// bindings and unknown attributes, including locally declared prefixes.
struct Patches {
    struct Change { uint32_t begin, end; Text value; };
    Change items[16]{};
    uint32_t size{};
    DrawingContext& c;
    const Xml& x;
    auto add(uint32_t begin, uint32_t end, const Writer& s) noexcept -> Expected<void> {
        if (!s.good() || size == std::size(items)) return budget;
        auto value = copy(c.arena, s.text());
        if (!value) return budget;
        uint32_t pos = size++;
        while (pos && items[pos-1].begin > begin) {
            items[pos] = items[pos-1];
            --pos;
        }
        items[pos] = Change{begin, end, *value};
        return {};
    }
    auto apply(Writer& out) noexcept -> Expected<void> {
        uint32_t pos{};
        for (uint32_t i = 0; i < size; ++i) {
            const auto& patch = items[i];
            if (patch.begin < pos) return conflict;
            out << x.span(pos, patch.begin) << patch.value;
            pos = patch.end;
        }
        out << x.bytes.substr(pos);
        return {};
    }
    auto position(uint32_t frame, Text axis, Text alignment, int64_t offset) noexcept -> Expected<void> {
        const auto ns = c.wp_ns();
        auto p = child(x, frame, ns, axis);
        auto prev = child(x, p, ns, "align posOffset");
        if (prev == none || x[frame].name != "anchor" || one_of(x.attr(frame, "simplePos", {}), "true 1"))
            return conflict;
        Writer s(c.doc.env);
        if (alignment.empty()) s << "<wp:posOffset xmlns:wp=\"" << ns << "\">" << offset << "</wp:posOffset>";
        else s << "<wp:align xmlns:wp=\"" << ns << "\">" << alignment << "</wp:align>";
        return add(x[prev].begin, x[prev].end, s);
    }
    auto extent(uint32_t i, const WordDrawingBox& b) noexcept -> Expected<void> {
        if (i == none) return conflict;
        Writer s(c.doc.env);
        s << "<" << x.tag(i);
        each_attribute(x, i, [&](Text name, Text raw) {
            if ((name == "cx" && (b.present & 4)) || (name == "cy" && (b.present & 8))) return;
            s << " " << raw;
        });
        if (b.present & 4) s << " cx=\"" << b.width << "\"";
        if (b.present & 8) s << " cy=\"" << b.height << "\"";
        s << (x[i].empty_tag() ? "/>" : ">");
        return add(x[i].begin, x[i].open, s);
    }
    auto embed(uint32_t i, Text id) noexcept -> Expected<void> {
        if (i == none || x.attr(i, "embed", c.story.office_ns()).empty() ||
            !x.attr(i, "link", c.story.office_ns()).empty()) return conflict;
        Writer s(c.doc.env);
        s << "<" << x.tag(i);
        unsigned matches{};
        each_attribute(x, i, [&](Text name, Text raw) {
            if (name.ends_with(":embed") && !name.starts_with("xmlns:")) {
                ++matches;
                s << " " << name << "=\"";
                s.escape_attr(id);
                s << "\"";
            } else s << " " << raw;
        });
        if (matches != 1) return conflict;
        s << (x[i].empty_tag() ? "/>" : ">");
        return add(x[i].begin, x[i].open, s);
    }
    auto rebind(uint32_t blip, const WordDrawing& item) noexcept -> Expected<void> {
        if (blip == none) return conflict;
        Text raster, vector;
        if (auto r = c.picture_links(item, raster, vector); !r) return r;
        if (auto r = embed(blip, raster); !r) return r;
        uint32_t extra = none;
        for (auto i = blip + 1; i < x[blip].next; ++i) {
            if (x[i].ns != svg || x[i].name != "svgBlip") continue;
            if (extra != none) return conflict;
            extra = i;
        }
        // Never leave an SVG override pointing at the previous picture.
        if (extra == none && vector.empty()) return {};
        if (extra == none || vector.empty()) return conflict;
        return embed(extra, vector);
    }
    auto opacity(uint32_t container, bool picture, int32_t value) noexcept -> Expected<void> {
        if (container == none) return conflict;
        auto ns = c.drawing_ns();
        uint32_t previous = child(x, container, ns, picture ? "alphaModFix" : "alpha");
        auto ext = child(x, container, ns, "extLst");
        Writer s(c.doc.env);
        if (x[container].empty_tag()) x.start(s, container);
        s << (picture ? "<a:alphaModFix amt=\"" : "<a:alpha val=\"") << value << "\" xmlns:a=\"" << ns << "\"/>";
        if (x[container].empty_tag()) {
            x.finish(s, container);
            return add(x[container].begin, x[container].end, s);
        }
        if (previous != none) return add(x[previous].begin, x[previous].end, s);
        auto pos = ext == none ? x[container].close : x[ext].begin;
        return add(pos, pos, s);
    }
    auto line(uint32_t props, uint32_t ln, const WordDrawingStyle& style) noexcept -> Expected<void> {
        auto ns = c.drawing_ns();
        Writer s(c.doc.env);
        if (ln == none) s << "<a:ln xmlns:a=\"" << ns << "\"";
        else {
            s << "<" << x.tag(ln);
            each_attribute(x, ln, [&](Text name, Text raw) {
                if (name != "cap" || style.cap.empty()) s << " " << raw;
            });
        }
        if (!style.cap.empty()) s << " cap=\"" << style.cap << "\"";
        s << ">";
        const bool existing = ln != none && !x[ln].empty_tag();
        if (existing && !style.cap.empty()) {
            if (auto r = add(x[ln].begin, x[ln].open, s); !r) return r;
        }
        // Patch only the requested children. This also permits an independent
        // opacity patch inside the line fill in the same operation.
        auto property = [&](Text names, Text key, Text val, Text successors) -> Expected<void> {
            if (val.empty()) return {};
            auto old = child(x, ln, ns, names);
            Writer part(c.doc.env);
            part << "<a:" << names.substr(0, names.find(' ')) << " xmlns:a=\"" << ns << "\" "
                 << key << "=\"" << val << "\"";
            if (old != none && key == "type")
                each_attribute(x, old, [&](Text name, Text raw) {
                    if (name == "w" || name == "len") part << " " << raw;
                });
            part << "/>";
            if (!part.good()) return budget;
            if (!existing) { s << part.text(); return {}; }
            if (old != none) return add(x[old].begin, x[old].end, part);
            auto next = child(x, ln, ns, successors);
            uint32_t at = next != none ? x[next].begin : x[ln].close;
            return add(at, at, part);
        };
        if (auto r = property("prstDash custDash", "val", style.dash, "round bevel miter headEnd tailEnd extLst"); !r) return r;
        if (auto r = property("headEnd", "type", style.head, "tailEnd extLst"); !r) return r;
        if (auto r = property("tailEnd", "type", style.tail, "extLst"); !r) return r;
        if (existing) return {};
        if (ln != none) {
            x.finish(s, ln);
            return add(x[ln].begin, x[ln].end, s);
        }
        s << "</a:ln>";
        auto next = child(x, props, ns, "effectLst effectDag scene3d sp3d extLst");
        auto at = next == none ? x[props].close : x[next].begin;
        if (x[props].empty_tag()) return conflict;
        return add(at, at, s);
    }
};
} // namespace

auto update_drawing(Writer& out, DrawingContext& c) noexcept -> Expected<void> {
    const auto& x = c.story.xml;
    Text key = c.edit.locator;
    if (key.starts_with("shape:")) key.remove_prefix(6);
    if (key.empty()) return invalid;
    uint32_t frame = none;
    for (auto i = c.story.body + 1; i < x[c.story.body].next; ++i) {
        if (x[i].name != "docPr" || x[i].ns != c.wp_ns() ||
            (x.attr(i, "id", {}) != key && x.attr(i, "name", {}) != key)) continue;
        if (frame != none) return conflict;
        frame = x[i].parent;
    }
    if (frame == none) return stale;
    if (x[frame].ns != c.wp_ns() || !one_of(x[frame].name, "inline anchor") || x[frame].field_depth ||
        x.ancestor(frame, "sdt") != none || x[frame].parent == none || !x[x[frame].parent].is("drawing"))
        return conflict;
    // A modern choice and its VML fallback are one logical drawing. A
    // partial update would display different content in different readers.
    for (auto p = x[frame].parent; p != none; p = x[p].parent)
        if (x[p].ns == compatibility && x[p].name == "AlternateContent") return conflict;
    if (!c.edit.anchor.empty()) {
        auto p = c.story.block(c.edit.anchor);
        if (!p) return std::unexpected(p.error());
        if (x.ancestor(frame, "p") != *p) return conflict;
    }
    const auto ns = c.drawing_ns(), pic_ns = c.picture_ns();
    auto data = child(x, child(x, frame, ns, "graphic"), ns, "graphicData");
    auto pic_node = child(x, data, pic_ns, "pic");
    auto shape = child(x, data, wps, "wsp");
    const bool picture = pic_node != none;
    auto props = picture ? child(x, pic_node, pic_ns, "spPr") : child(x, shape, wps, "spPr");
    if (props == none || (picture && shape != none)) return conflict;
    auto blip = child(x, child(x, pic_node, pic_ns, "blipFill"), ns, "blip");
    Patches edits{{}, 0, c, x};
    if (!c.edit.drawings.empty()) {
        const auto& item = c.edit.drawings.front();
        const auto& b = item.box;
        if (b.present & 1) if (auto r = edits.position(frame, "positionH", {}, b.x); !r) return r;
        if (b.present & 2) if (auto r = edits.position(frame, "positionV", {}, b.y); !r) return r;
        if (b.present & 12) {
            if (auto r = edits.extent(child(x, frame, c.wp_ns(), "extent"), b); !r) return r;
            auto transform = child(x, props, ns, "xfrm");
            if (transform != none)
                if (auto r = edits.extent(child(x, transform, ns, "ext"), b); !r) return r;
        }
        if (!item.source.empty()) if (auto r = edits.rebind(blip, item); !r) return r;
    } else {
        const auto& s = c.edit.style;
        if (!s.align.empty()) if (auto r = edits.position(frame, "positionH", s.align, 0); !r) return r;
        auto ln = child(x, props, ns, "ln");
        if (!s.cap.empty() || !s.dash.empty() || !s.head.empty() || !s.tail.empty())
            if (auto r = edits.line(props, ln, s); !r) return r;
        if (s.opacity >= 0) {
            auto fill = child(x, props, ns, "solidFill");
            if (fill == none) fill = child(x, ln, ns, "solidFill");
            auto color = child(x, fill, ns, "srgbClr schemeClr sysClr prstClr scrgbClr hslClr");
            if (auto r = edits.opacity(picture ? blip : color, picture, s.opacity); !r) return r;
        }
    }
    return edits.apply(out);
}
} // namespace ox::word
