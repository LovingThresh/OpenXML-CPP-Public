#include "Media.hpp"
#include "../DrawingMedia.hpp"

namespace ox::word {
bool one_of(Text s, Text options) noexcept {
    while (!options.empty()) {
        auto end = options.find(' ');
        if (options.substr(0, end) == s) return true;
        if (end == Text::npos) break;
        options.remove_prefix(end + 1);
    }
    return false;
}

auto DrawingContext::relate(Text kind, Text uri) noexcept -> Expected<Text> {
    Text dir = story.uri.substr(0, story.uri.rfind('/') + 1);
    Writer type(doc.env), target(doc.env);
    type << story.office_ns() << "/" << kind;
    if (uri.starts_with(dir)) target << uri.substr(dir.size());
    else target << "/" << uri;
    if (!type.good() || !target.good()) return budget;
    return link_part(doc, parts, arena, story.uri, type.text(), target.text());
}

namespace {
auto picture_part(DrawingContext& c, Text source, bool& vector) noexcept -> Expected<Text> {
    if (source.starts_with('/')) source.remove_prefix(1);
    if (source.empty()) return invalid;
    if (source.starts_with("rId")) {
        auto found = relationship(c.doc, c.arena, c.story.uri, "image", source);
        if (!found) return std::unexpected(found.error());
        source = *found;
    } else if (source.starts_with("media/")) {
        const auto dir = c.story.uri.substr(0, c.story.uri.rfind('/') + 1);
        auto found = resolve_relative_uri(c.arena, dir, source);
        if (!found) return std::unexpected(found.error());
        source = *found;
    }
    auto idx = c.parts.find(source);
    if (!idx) return stale;
    const auto mime = c.parts.items[*idx].type.text();
    if (!mime.starts_with("image/")) return invalid;
    vector = mime == "image/svg+xml";
    return copy(c.arena, c.parts.items[*idx].name.text());
}

auto new_part(DrawingContext& c, Text base, Text extension) noexcept -> Expected<Text> {
    const auto dir = c.story.uri.substr(0, c.story.uri.rfind('/') + 1);
    for (uint32_t n = 1; n <= c.parts.items.size() + 1; ++n) {
        if (c.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        Writer uri(c.doc.env);
        uri << dir << base << n << "." << extension;
        if (!uri.good()) return budget;
        if (!c.parts.find(uri.text())) return copy(c.arena, uri.text());
    }
    return conflict;
}

auto chart(DrawingContext& c) noexcept -> Expected<Text> {
    const auto& q = c.edit;
    auto path = new_part(c, "charts/chart", "xml");
    if (!path) return std::unexpected(path.error());
    Blob xml;
    auto result = drawingml::build_chart_xml(c.doc.env, q.chart_type.empty() ? "bar" : q.chart_type,
        q.categories, q.series, !q.title.empty(), q.title, false, {}, {}, {}, {}, xml, c.doc.cancel, c.is_strict());
    if (!result) return std::unexpected(result.error());
    constexpr Text mime = "application/vnd.openxmlformats-officedocument.drawingml.chart+xml";
    if (auto r = add_override(c.doc, c.parts, *path, mime); !r) return std::unexpected(r.error());
    if (auto r = store_xml(c.doc, c.parts, *path, mime, xml.text()); !r) return std::unexpected(r.error());
    return c.relate("chart", *path);
}

auto equation(Writer& out, DrawingContext& c) noexcept -> Expected<void> {
    Xml xml(c.doc, c.arena);
    if (auto r = xml.parse(c.edit.omml); !r) return r;
    const Text ns = c.is_strict() ? strict_math : math;
    if (xml[0].ns != ns || !one_of(xml[0].name, "oMath oMathPara")) return invalid;
    bool expression = false;
    for (uint32_t i = 0; i < xml.nodes.size(); ++i) {
        const auto& n = xml[i];
        // The payload is one math expression, never a second source of
        // relationships, pictures or arbitrary Word content.
        if (n.ns == ns) {
            if (n.name == "oMath") {
                if (n.next == i + 1 || (i && (n.parent != 0 || xml[0].name != "oMathPara"))) return invalid;
                expression = true;
            }
            if (i && n.name == "oMathPara") return invalid;
        } else if (!word_ns(n.ns) || (!n.is("rPr") && xml.ancestor(i, "rPr") == none)) return invalid;
        for (uint32_t j = n.attr; j < n.attr + n.count; ++j)
            if (xml.attrs[j].ns == office || xml.attrs[j].ns == strict_office) return invalid;
    }
    if (!expression) return invalid;
    out << xml.raw(0);
    return {};
}

auto object(Writer& out, DrawingContext& c, Blob* captured) noexcept -> Expected<void> {
    const auto& q = c.edit;
    if (!q.object_kind.empty() && !one_of(q.object_kind, "generic audio video")) return invalid;
    Text ext = q.extension;
    if (ext.empty() && q.filename.contains('.')) ext = q.filename.substr(q.filename.rfind('.') + 1);
    if (ext.starts_with('.')) ext.remove_prefix(1);
    if (ext.empty()) ext = q.object_kind == "audio" ? "wav" : q.object_kind == "video" ? "mp4" : "bin";
    if (ext.size() > 32 || ext.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
        != Text::npos) return invalid;
    const Text mime = q.mime.empty() ? Text("application/octet-stream") : q.mime;
    if (mime.starts_with('/') || mime.ends_with('/') || !mime.contains('/') ||
        mime.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789./_+-") != Text::npos)
        return invalid;
    constexpr std::size_t limit = 64u << 20;
    Blob payload;
    if (!q.path.empty()) {
        auto file = read_binary_file(c.doc.env, q.path, c.doc.cancel, limit);
        if (!file) return std::unexpected(file.error());
        payload = std::move(*file);
    } else {
        if (q.data.empty() || q.data.size() > limit) return invalid;
        auto stored = c.doc.env.blobs.intern(q.data, Budget::shared_baseline);
        if (!stored) return std::unexpected(stored.error());
        payload = std::move(*stored);
    }
    if (payload.bytes().empty()) return invalid;
    auto uri = new_part(c, "embeddings/oleObject", ext);
    if (!uri) return std::unexpected(uri.error());
    if (auto r = add_override(c.doc, c.parts, *uri, mime); !r) return r;
    auto type = c.doc.env.blobs.copy(mime, Budget::shared_baseline);
    if (!type) return std::unexpected(type.error());
    if (auto r = c.parts.add(*uri, *type, opc::RawBytes{payload}); !r) return r;
    c.parts.payload_bytes += c.parts.items[c.parts.items.size()-1].retained_bytes();
    auto rid = c.relate("oleObject", *uri);
    if (!rid) return std::unexpected(rid.error());
    const Text label = q.label.empty() ? q.filename : q.label;
    out << "<w:r><w:object xmlns:v=\"" << vml << "\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:r=\""
        << c.story.office_ns() << "\"><v:shape id=\"_x0000_i" << c.id
        << "\" style=\"width:72pt;height:36pt\" alt=\"";
    out.escape_attr(label);
    out << "\"/><o:OLEObject Type=\"Embed\" ProgID=\"Package\" DrawAspect=\"Icon\" ShapeID=\"_x0000_i"
        << c.id << "\" ObjectID=\"_" << c.id << "\" r:id=\"";
    out.escape_attr(*rid);
    out << "\"/></w:object></w:r>";
    if (!label.empty()) {
        out << "<w:r>";
        emit_text(out, c.story.xml[0].ns, label);
        out << "</w:r>";
    }
    if (captured && !q.path.empty()) *captured = std::move(payload);
    return {};
}
} // namespace

auto DrawingContext::size_picture(WordDrawing& node) noexcept -> Expected<void> {
    auto& b = node.box;
    if (node.kind != "image" || (b.present & 12) == 12) return {};
    bool vector = false;
    auto path = picture_part(*this, node.fallback.empty() ? node.source : node.fallback, vector);
    if (!path) return std::unexpected(path.error());
    auto payload = doc.part(*path, doc.cancel);
    if (!payload) return std::unexpected(payload.error());
    uint32_t w{}, h{};
    drawingml::parse_image_dimensions(payload->bytes(), w, h);
    if (!w || !h) return {};
    // Use CSS pixels (96 dpi) when neither dimension is supplied.
    if (b.present & 4) b.height = (b.width * h + w / 2) / w;
    else if (b.present & 8) b.width = (b.height * w + h / 2) / h;
    else { b.width = int64_t(w) * 9525; b.height = int64_t(h) * 9525; }
    if (b.width <= 0 || b.height <= 0 || b.width > INT32_MAX || b.height > INT32_MAX) return invalid;
    return {};
}

auto DrawingContext::picture_links(const WordDrawing& node, Text& raster, Text& vector) noexcept -> Expected<void> {
    if (!node.fallback.empty() && !node.svg.empty()) return invalid;
    bool is_svg = false;
    auto primary = picture_part(*this, node.source, is_svg);
    if (!primary) return std::unexpected(primary.error());
    Text base = *primary, extra{};
    if (is_svg) {
        if (node.fallback.empty() || !node.svg.empty()) return invalid;
        auto alt = picture_part(*this, node.fallback, is_svg);
        if (!alt) return std::unexpected(alt.error());
        if (is_svg) return invalid;
        base = *alt;
        extra = *primary;
    } else if (!node.svg.empty()) {
        auto alt = picture_part(*this, node.svg, is_svg);
        if (!alt) return std::unexpected(alt.error());
        if (!is_svg) return invalid;
        extra = *alt;
    } else if (!node.fallback.empty()) return invalid;
    auto id = relate("image", base);
    if (!id) return std::unexpected(id.error());
    raster = *id;
    if (!extra.empty()) {
        id = relate("image", extra);
        if (!id) return std::unexpected(id.error());
        vector = *id;
    }
    return {};
}
} // namespace ox::word

namespace ox {
auto Document::edit_word_media(HybridTxEngine* writer, const WordMediaEdit& edit, Blob* captured) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    using Kind = WordMediaEdit::Kind;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    DrawingContext c{candidate, *candidate.parts_, story, arena, edit};
    Writer out(env);
    if (!edit.locator.empty()) {
        if (auto r = update_drawing(out, c); !r) return std::unexpected(r.error());
    } else {
        uint32_t paragraph = none, at = story.append_at();
        if (!edit.anchor.empty()) {
            auto target = story.block(edit.anchor);
            if (!target) return std::unexpected(target.error());
            if (!edit.position.empty()) {
                if (!one_of(edit.position, "before after") || x[*target].parent != story.body) return invalid;
                at = edit.position == "before" ? x[*target].begin : x[*target].end;
            } else {
                if (!x[*target].is("p") || x[*target].field_depth || x.ancestor(*target, "sdt") != none) return conflict;
                paragraph = *target;
            }
        } else if (edit.position == "before") return invalid;
        // Allocate docPr IDs independently from relationship IDs and paraIds.
        uint32_t maximum = 0;
        for (uint32_t i = 0; i < x.nodes.size(); ++i) {
            uint32_t id{};
            if (x[i].name == "docPr" && (x[i].ns == wp || x[i].ns == wp_strict)) {
                if (!number(x.attr(i, "id", {}), id)) return conflict;
            } else if (x[i].name == "shape" && x[i].ns == vml) {
                auto key = x.attr(i, "id", {});
                if (!key.starts_with("_x0000_i") || !number(key.substr(8), id)) continue;
            } else continue;
            maximum = std::max(maximum, id);
        }
        if (maximum == UINT32_MAX || edit.drawings.size() > UINT32_MAX - maximum) return conflict;
        c.id = maximum + 1;
        auto container = paragraph == none ? story.body : paragraph;
        if (x[container].empty_tag()) {
            out << x.span(0, x[container].begin);
            x.start(out, container);
            at = x[container].end;
        } else {
            if (paragraph != none) at = x[paragraph].close;
            out << x.span(0, at);
        }
        if (paragraph == none) {
            auto id = x.new_id();
            if (!id) return std::unexpected(id.error());
            start_word(out, x[0].ns, "p");
            out << " xmlns:w14=\"" << word14 << "\" w14:paraId=\"" << *id << "\">";
        }
        if (edit.kind == Kind::Equation) {
            if (auto r = word::equation(out, c); !r) return std::unexpected(r.error());
        } else if (edit.kind == Kind::Object) {
            if (auto r = object(out, c, captured); !r) return std::unexpected(r.error());
        } else {
            Text rid;
            if (edit.kind == Kind::Chart) {
                auto id = chart(c);
                if (!id) return std::unexpected(id.error());
                rid = *id;
            }
            if (auto r = emit_drawing(out, c, rid); !r) return std::unexpected(r.error());
        }
        if (paragraph == none) out << "</w:p>";
        if (x[container].empty_tag()) x.finish(out, container);
        out << x.bytes.substr(at);
    }
    if (!out.good()) return budget;
    if (auto r = candidate.write_xml(nullptr, story.uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}
} // namespace ox

namespace ox {
auto list_word_images(const Document& doc, Text id, bool extract, WordImageList& result) noexcept -> Expected<void> {
    using namespace word;
    auto& arena = result.strings;
    auto uri = main_part(doc, arena);
    if (!uri) return std::unexpected(uri.error());
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, *uri, dir, path); !r) return r;
    auto links = doc.part(path, doc.cancel);
    if (!links) {
        if (links.error() == InternalError::Stale && id.empty()) return {};
        return std::unexpected(links.error());
    }
    Xml xml(doc, arena);
    if (auto r = xml.parse(links->text()); !r) return r;
    if (xml[0].ns != rels || xml[0].name != "Relationships") return bad_xml;
    Vec<PartInfo> parts(doc.env.memory, Budget::staging);
    if (auto r = doc.list_parts({}, "image/", parts, doc.cancel); !r) return r;
    if (parts.size() > 1) std::sort(parts.data(), parts.data() + parts.size(),
        [](const auto& a, const auto& b) { return a.uri < b.uri; });
    if (id.starts_with('/')) id.remove_prefix(1);
    for (uint32_t i = 1; i < xml[0].next; i = xml[i].next) {
        if (doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (xml[i].ns != rels || xml[i].name != "Relationship" || xml.attr(i, "TargetMode", {}) == "External") continue;
        const Text type = xml.attr(i, "Type", {});
        const auto split = type.rfind('/');
        if (split == Text::npos || type.substr(split + 1) != "image" ||
            (type.substr(0, split) != office && type.substr(0, split) != strict_office)) continue;
        const Text key = xml.attr(i, "Id", {});
        auto name = resolve_relative_uri(arena, dir, xml.attr(i, "Target", {}));
        if (!name) return std::unexpected(name.error());
        if (!id.empty() && id != key && id != *name && id != name->substr(name->rfind('/') + 1)) continue;
        if (key.empty() || !parts.size()) return stale;
        auto item = std::lower_bound(parts.data(), parts.data() + parts.size(), *name,
            [](const auto& a, Text b) { return a.uri < b; });
        if (item == parts.data() + parts.size() || item->uri != *name) return stale;
        auto payload = doc.part(*name, doc.cancel);
        if (!payload) return std::unexpected(payload.error());
        auto hash = opc::digest(payload->bytes());
        auto str = copy(arena, Text(hash.data(), hash.size()));
        if (!str) return budget;
        WordImageInfo info{key, *name, item->content_type, *str, {}, payload->bytes().size()};
        drawingml::parse_image_dimensions(payload->bytes(), info.width, info.height);
        if (extract) {
            Writer data(doc.env);
            drawingml::encode_base64_writer(payload->bytes(), data);
            if (!data.good()) return budget;
            auto encoded = copy(arena, data.text());
            if (!encoded) return budget;
            info.base64 = *encoded;
        }
        if (!result.items.push(info)) return budget;
    }
    if (!id.empty() && !result.items.size()) return stale;
    return {};
}
} // namespace ox
