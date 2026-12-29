#include "Layout.hpp"
#include <cstdio>

namespace ox::word {
namespace {
constexpr Text rel_mime = "application/vnd.openxmlformats-package.relationships+xml";

auto path_for(const Sections& secs, unsigned k, Text id, SlabArena& arena) noexcept -> Expected<Text> {
    const auto& story = secs.story;
    auto path = relationship(story.xml.doc, arena, story.uri, k < 3 ? "header" : "footer", id);
    if (!path) return std::unexpected(path.error());
    if (path->empty()) return stale;
    return path;
}

void paragraph(Writer& out, Text ns, const WordHeaderContent& h) noexcept {
    start_word(out, ns, "p");
    out << ">";
    auto literal = [&](Text t) {
        out << "<w:r>";
        emit_text(out, ns, t);
        out << "</w:r>";
    };
    auto field = [&](Text instr) {
        out << "<w:fldSimple w:instr=\"" << instr << "\"><w:r><w:t>1</w:t></w:r></w:fldSimple>";
    };
    if (!h.text.empty()) {
        literal(h.text);
        if ((h.page || h.total) && h.text.back() != ' ' && h.text.back() != '\t') literal(" ");
    }
    if (h.page) field("PAGE");
    if (h.total) {
        if (h.page) literal(" / ");
        field("NUMPAGES");
    }
    out << "</w:p>";
}

struct Headers {
    Sections& sections;
    Document& doc;
    PackageRoot& parts;
    SlabArena& arena;
    Text ns, dir;
    uint32_t next[2]{1,1};

    auto watermark(Writer& out, const WordWatermark& mark, Text uri, const Xml& old) noexcept -> Expected<void> {
        if (ns == strict) return conflict; // Strict WordprocessingML forbids VML.
        Text image;
        if (!mark.source.empty()) {
            Text media = mark.source;
            if (media.starts_with('/')) media.remove_prefix(1);
            auto index = parts.find(media);
            if (!index) return stale;
            if (!parts.items[*index].type.text().starts_with("image/")) return invalid;
            Writer target(doc.env);
            target << "/" << media;
            if (!target.good()) return budget;
            auto rel = link_part(doc, parts, arena, uri,
                "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image", target.text());
            if (!rel) return std::unexpected(rel.error());
            image = *rel;
        }
        uint32_t id = 1;
        constexpr Text prefix = "PowerPlusWaterMarkObject";
        for (uint32_t i = 0; i < old.nodes.size(); ++i) {
            auto v = old.attr(i, "id", {});
            uint32_t n;
            if (v.starts_with(prefix) && number(v.substr(prefix.size()), n)) {
                if (n == UINT32_MAX) return conflict;
                id = std::max(id, n + 1);
            }
        }
        start_word(out, ns, "p");
        out << "><w:r><w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:r=\"" << office << "\">";
        const Text element = image.empty() ? "shape" : "rect";
        out << "<v:" << element << " id=\"" << prefix << id << "\" style=\"position:absolute;width:"
            << mark.width / 100.0 << "pt;height:" << mark.height / 100.0 << "pt;rotation:" << (mark.diagonal ? 315 : 0)
            << ";z-index:-251654144;mso-position-horizontal:center;mso-position-horizontal-relative:margin;"
               "mso-position-vertical:center;mso-position-vertical-relative:margin\" stroked=\"f\" title=\"";
        out.escape_attr(mark.title);
        if (image.empty()) {
            char rgb[8];
            std::snprintf(rgb, sizeof(rgb), "%06X", mark.color >> 8);
            out << "\" fillcolor=\"#" << rgb << "\" coordsize=\"21600,21600\" path=\"m0,10800l21600,10800e\">"
                << "<v:fill opacity=\"" << mark.opacity / 100000.0 << "\"/><v:path textpathok=\"t\"/>"
                << "<v:textpath on=\"t\" fitshape=\"t\" style=\"font-family:";
            out.escape_attr(mark.font.empty() ? Text("Calibri") : mark.font);
            out << "\" string=\"";
            out.escape_attr(mark.text);
            out << "\"/>";
        } else {
            out << "\"><v:fill opacity=\"" << mark.opacity / 100000.0 << "\"/><v:imagedata r:id=\"" << image << "\"";
            if (mark.washout) out << " gain=\"19661f\" blacklevel=\"22938f\"";
            out << "/>";
        }
        out << "</v:" << element << "></w:pict></w:r></w:p>";
        if (!out.good()) return budget;
        return {};
    }

    auto put(unsigned k, Text existing, bool reuse, bool append, const WordHeaderContent& h, const WordWatermark* mark)
        noexcept -> Expected<Text> {
        const unsigned side = k / 3;
        Text name = side ? "footer" : "header", tag = side ? "ftr" : "hdr";
        Text uri, file, old_path;
        Xml x(doc, arena);
        Blob bytes;
        if (!existing.empty()) {
            auto path = path_for(sections, k, existing, arena);
            if (!path) return std::unexpected(path.error());
            old_path = *path;
            auto part = doc.part(old_path, doc.cancel);
            if (!part) return std::unexpected(part.error());
            bytes = std::move(*part);
            if (auto r = x.parse(bytes.text()); !r) return std::unexpected(r.error());
            if (!x[0].is(tag) || x[0].ns != ns) return conflict;
        }
        if (reuse) uri = old_path;
        else {
            do {
                Writer path(doc.env);
                path << dir << name << next[side]++ << ".xml";
                if (!path.good()) return budget;
                auto saved = copy(arena, path.text());
                if (!saved) return std::unexpected(saved.error());
                uri = *saved;
            } while (parts.find(uri));
            file = uri.substr(dir.size());
        }
        const bool keep = append && !old_path.empty();
        Writer out(doc.env);
        if (keep) {
            out << x.span(0, x[0].begin);
            x.start(out, 0);
            out << x.span(x[0].open, x[0].close);
            if (!reuse) {
                // An inherited header may contain drawings or hyperlinks. Its
                // relationship IDs are local to that part, so copy its own rels.
                if (!old_path.starts_with(dir) || old_path.substr(dir.size()).contains('/')) return conflict;
                Text subdir, from, to;
                if (!word_dir_and_rels_uri(arena, old_path, subdir, from) ||
                    !word_dir_and_rels_uri(arena, uri, subdir, to)) return budget;
                auto links = doc.part(from, doc.cancel);
                if (links) {
                    if (auto r = store_xml(doc, parts, to, rel_mime, links->text()); !r) return std::unexpected(r.error());
                } else if (links.error() != InternalError::Stale) return std::unexpected(links.error());
            }
        } else {
            start_word(out, ns, tag);
            out << ">";
        }
        if (mark) {
            if (auto r = watermark(out, *mark, uri, x); !r) return std::unexpected(r.error());
        } else paragraph(out, ns, h);
        if (keep) {
            x.finish(out, 0);
            out << x.bytes.substr(x[0].end);
        } else out << "</w:" << tag << ">";
        Writer mime(doc.env), type(doc.env);
        mime << "application/vnd.openxmlformats-officedocument.wordprocessingml." << name << "+xml";
        type << sections.story.office_ns() << "/" << name;
        if (!out.good() || !mime.good() || !type.good()) return budget;
        if (auto r = store_xml(doc, parts, uri, mime.text(), out.text()); !r) return std::unexpected(r.error());
        if (reuse) return existing;
        if (auto r = add_override(doc, parts, uri, mime.text()); !r) return std::unexpected(r.error());
        return link_part(doc, parts, arena, sections.story.uri, type.text(), file);
    }

    auto set(uint32_t index, unsigned slot, const WordHeaderContent& content, bool append) noexcept -> Expected<void> {
        auto& items = sections.items;
        Text previous = sections.effective(index, slot);
        const bool inherited_next = index + 1 < items.size() && items[index + 1].ids[slot].empty();
        bool reuse = !previous.empty() && !inherited_next && !items[index].ids[slot].empty();
        if (reuse) {
            auto target = path_for(sections, slot, previous, arena);
            if (!target) return std::unexpected(target.error());
            for (uint32_t i = 0; i < items.size() && reuse; ++i) for (unsigned k = 0; k < 6; ++k) {
                if ((i == index && k == slot) || items[i].ids[k].empty()) continue;
                auto other = path_for(sections, k, items[i].ids[k], arena);
                if (!other) return std::unexpected(other.error());
                if (*other == *target) reuse = false;
            }
        }
        auto id = put(slot, previous, reuse, append, content, nullptr);
        if (!id) return std::unexpected(id.error());
        if (!reuse) items[index].replacements[slot] = *id;
        if (inherited_next) {
            if (previous.empty()) {
                auto blank = put(slot, {}, false, false, {}, nullptr);
                if (!blank) return std::unexpected(blank.error());
                previous = *blank;
            }
            items[index + 1].replacements[slot] = previous;
        }
        return {};
    }

    auto even_setting(bool enable) noexcept -> Expected<bool> {
        auto path = relationship(doc, arena, sections.story.uri, "settings");
        if (!path) return std::unexpected(path.error());
        auto uri = resolve_relative_uri(arena, dir, "settings.xml");
        if (!uri) return std::unexpected(uri.error());
        if (path->empty()) *path = *uri;
        auto blob = doc.part(*path, doc.cancel);
        Xml x(doc, arena);
        uint32_t at = none;
        if (blob) {
            if (auto r = x.parse(blob->text()); !r) return std::unexpected(r.error());
            if (!x[0].is("settings")) return bad_xml;
            at = x.child(0, "evenAndOddHeaders");
        } else if (blob.error() != InternalError::Stale) return std::unexpected(blob.error());
        if (on(x, at) || !enable) return on(x, at);
        Writer out(doc.env), type(doc.env);
        if (blob) {
            out << x.span(0, x[0].begin);
            x.start(out, 0);
            uint32_t pos = at == none ? x[0].close : x[at].begin;
            if (at == none) for (auto i = 1u; i < x[0].next; i = x[i].next) {
                if (x[i].is("updateFields") || x[i].is("compat") || x[i].is("rsids") || x[i].is("themeFontLang")) {
                    pos = x[i].begin;
                    break;
                }
            }
            out << x.span(x[0].open, pos);
            start_word(out, ns, "evenAndOddHeaders");
            out << "/>" << x.span(at == none ? pos : x[at].end, x[0].close);
            x.finish(out, 0);
            out << x.bytes.substr(x[0].end);
        } else {
            start_word(out, ns, "settings");
            out << "><w:evenAndOddHeaders/></w:settings>";
        }
        type << sections.story.office_ns() << "/settings";
        if (!out.good() || !type.good()) return budget;
        if (auto r = write_or_create_word_part(doc, &parts, nullptr, sections.story.uri, *path,
                "settings.xml", type.text(), "application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml",
                out.text(), doc.cancel); !r) return std::unexpected(r.error());
        return true;
    }

    auto stamp(const WordWatermark& mark) noexcept -> Expected<void> {
        auto even = even_setting(false);
        if (!even) return std::unexpected(even.error());
        Vec<Text> visited(doc.env.memory, Budget::staging);
        std::array<Text, 3> inherited{};
        auto& x = sections.story.xml;
        for (uint32_t i = 0; i < sections.items.size(); ++i) {
            auto& section = sections.items[i];
            for (unsigned k = 0; k < 3; ++k) {
                if (!section.ids[k].empty()) inherited[k] = section.ids[k];
                if ((k == 1 && !on(x, x.child(section.node, "titlePg"))) || (k == 2 && !*even)) continue;
                Text old = inherited[k];
                if (!old.empty()) {
                    auto path = relationship(doc, arena, sections.story.uri, "header", old);
                    if (!path) return std::unexpected(path.error());
                    bool seen = false;
                    for (size_t j = 0; j < visited.size(); ++j) seen |= visited[j] == *path;
                    if (seen) continue;
                }
                auto id = put(k, old, !old.empty(), true, {}, &mark);
                if (!id) return std::unexpected(id.error());
                if (old.empty()) section.replacements[k] = inherited[k] = *id;
                auto path = relationship(doc, arena, sections.story.uri, "header", *id);
                if (!path) return std::unexpected(path.error());
                if (!visited.push(*path)) return budget;
            }
        }
        return {};
    }
};
} // namespace

auto inspect_headers(const Sections& secs, WordSectionInfo& info, WordLayout& result) noexcept -> Expected<void> {
    const auto& doc = secs.story.xml.doc;
    for (unsigned k = 0; k < 6; ++k) {
        auto& h = info.stories[k];
        h.id = secs.effective(info.index, k);
        if (h.id.empty()) continue;
        h.inherited = secs.items[info.index].ids[k].empty();
        auto path = path_for(secs, k, h.id, result.arena);
        if (!path) return std::unexpected(path.error());
        h.uri = *path;
        auto blob = doc.part(*path, doc.cancel);
        if (!blob) return std::unexpected(blob.error());
        Xml x(doc, result.arena);
        if (auto r = x.parse(blob->text()); !r) return r;
        if (!x[0].is(k < 3 ? "hdr" : "ftr")) return bad_xml;
        Writer visible(doc.env);
        for (unsigned j = 1; j < x.nodes.size(); ++j) {
            if (x[j].is("del") || x[j].is("moveFrom")) { j = x[j].next - 1; continue; }
            if (x[j].is("t")) visible << x.text(j);
            if (x[j].is("tab")) visible << "\t";
            if (x[j].is("br")) visible << "\n";
            if (x[j].is("fldSimple") || x[j].is("instrText")) {
                Text instr = x[j].is("fldSimple") ? x.w(j, "instr") : x.text(j);
                while (!instr.empty() && instr.front() == ' ') instr.remove_prefix(1);
                auto op = instr.substr(0, instr.find_first_of(" \t\\\r\n"));
                h.page |= equal(op, "PAGE");
                h.total |= equal(op, "NUMPAGES");
            }
        }
        if (!visible.good()) return budget;
        auto saved = copy(result.arena, visible.text());
        if (!saved) return std::unexpected(saved.error());
        h.text = *saved;
    }
    return {};
}
} // namespace ox::word

namespace ox {
auto Document::edit_word_headers(HybridTxEngine* writer, const WordHeaderEdit& opt, const WordWatermark* mark)
    noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    Sections secs(*this, arena);
    if (auto r = secs.load(); !r) return std::unexpected(r.error());
    if (!mark && !opt.has_section && secs.items.size() != 1) return conflict;
    if (opt.section >= secs.items.size()) return stale;
    if (fragment) return std::unexpected(InternalError::ReadOnly);
    const auto& s = secs.story;
    const auto& x = s.xml;
    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(arena, s.uri, dir, path); !r) return std::unexpected(r.error());
    Headers h{secs, candidate, *candidate.parts_, arena, x[0].ns, dir};
    if (mark) {
        if (auto r = h.stamp(*mark); !r) return std::unexpected(r.error());
    } else {
        auto& sec = secs.items[opt.section];
        const unsigned k = opt.kind == "first" ? 1 : opt.kind == "even" ? 2 : 0;
        sec.first_page = opt.first_page ? opt.first_page : k == 1 ? 2 : 0;
        if (opt.header.present) if (auto r = h.set(opt.section, k, opt.header, opt.append); !r)
            return std::unexpected(r.error());
        if (opt.footer.present) if (auto r = h.set(opt.section, k + 3, opt.footer, opt.append); !r)
            return std::unexpected(r.error());
        if (k == 2) if (auto r = h.even_setting(true); !r) return std::unexpected(r.error());
    }
    Writer out(env);
    out << x.span(0, x[s.body].begin);
    x.start(out, s.body);
    auto pos = x[s.body].open;
    for (unsigned i = 0; i < secs.items.size(); ++i) {
        const auto& sec = secs.items[i];
        bool changed = sec.first_page != 0;
        for (auto id : sec.replacements) changed |= !id.empty();
        if (!changed) continue;
        auto at = sec.node == none ? x[s.body].close : x[sec.node].begin;
        out << x.span(pos, at);
        if (auto r = secs.write(out, sec); !r) return std::unexpected(r.error());
        pos = sec.node == none ? at : x[sec.node].end;
    }
    out << x.span(pos, x[s.body].close);
    x.finish(out, s.body);
    out << x.bytes.substr(x[s.body].end);
    if (!out.good()) return budget;
    if (out.text() != x.bytes) if (auto r = candidate.write_xml(nullptr, s.uri, out.text(), cancel); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}
} // namespace ox
