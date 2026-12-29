#include "TextFormatting.hpp"
#include <cstdio>

namespace ox::word {
auto MainStory::block(Text id) const noexcept -> Expected<uint32_t> {
    return xml.block(body, id);
}

auto Xml::block(uint32_t body, Text id) const noexcept -> Expected<uint32_t> {
    if (id.empty()) return invalid;
    const bool table = id.starts_with("table:"), uid = id.starts_with("uid:");
    if (table || uid || lower(id.front()) == 't') {
        uint32_t index{}, ordinal{}, tables{};
        if (uid) {
            if (id.size() == 4) return invalid;
            auto entry = ids.find(opc::ParagraphIds::parse(id.substr(4)));
            if (!entry) return stale;
            if (entry->ambiguous) return conflict;
            for (auto i = body + 1; i < nodes[body].next; i = nodes[i].next)
                if (nodes[i].is("tbl") && ids.first(nodes[i].begin, nodes[i].end) == entry) return i;
        } else {
            if (!number(id.substr(table ? 6 : 1), index)) return stale;
            for (auto i = body + 1; i < nodes[body].next; i = nodes[i].next) {
                if (!word_ns(nodes[i].ns)) continue;
                ++ordinal;
                if (nodes[i].is("tbl") && index == (table ? tables++ : ordinal)) return i;
            }
        }
        return stale;
    }
    auto p = paragraph(id);
    if (!p) return std::unexpected(p.error());
    if (nodes[*p].parent != body) return conflict;
    return *p;
}

// Removing just one endpoint of a range, or relocating a field fragment,
// would change the meaning of neighboring paragraphs.
bool independent(const Xml& x, uint32_t start, uint32_t end) noexcept {
    if (x[start].field_depth || (end < x.nodes.size() && x[end].field_depth)) return false;
    for (uint32_t i = start; i < end; ++i) {
        if (x[i].is("fldChar") && x.w(i, "fldCharType") == "begin" && !x[i].field_depth) {
            auto j = i + 1;
            while (j < end && (!x[j].is("fldChar") || x[j].field_depth != 1 || x.w(j, "fldCharType") != "end")) ++j;
            if (j == end) return false;
        }
        if (!word_ns(x[i].ns)) continue;
        Text tag = x[i].name;
        bool opening = tag.ends_with("Start");
        if ((!opening && !tag.ends_with("End")) ||
            (!tag.starts_with("bookmark") && !tag.contains("Range") && !tag.starts_with("perm"))) continue;
        Text stem = tag.substr(0, tag.size() - (opening ? 5 : 3));
        bool paired = false;
        for (uint32_t j = start; j < end; ++j) {
            if (!word_ns(x[j].ns) || !x[j].name.starts_with(stem)) continue;
            if (x[j].name.substr(stem.size()) == (opening ? "End" : "Start") && x.w(j,"id") == x.w(i,"id") &&
                ((i < j) == opening)) { paired = true; break; }
        }
        if (!paired) return false;
    }
    return true;
}

namespace {
using Kind = WordBlockEdit::Kind;

auto tracked_delete(const Xml& x, uint32_t p, Revisions& rev, Text author, Writer& out) noexcept -> Expected<void> {
    if (!x[p].is("p")) return conflict;
    const auto props = x.child(p, "pPr");
    if (auto r = x.start_paragraph(out, p); !r) return r;
    // Track the paragraph mark as well as its content so accepting a deletion
    // will not leave an empty line. Keep pPr/rPr ahead of the section break.
    const auto rpr = x.child(props, "rPr");
    if (x.child(rpr, "del") != none || x.child(rpr, "ins") != none) return conflict;
    if (props != none) x.start(out, props);
    else { start_word(out, x[0].ns, "pPr"); out << ">"; }
    auto mark = [&] {
        if (rpr != none) x.start(out, rpr);
        else { start_word(out, x[0].ns, "rPr"); out << ">"; }
        rev.start(out, x[0].ns, "del", author);
        out << "</w:del>";
        if (rpr != none) {
            out << x.span(x[rpr].open, x[rpr].close);
            x.finish(out, rpr);
        } else out << "</w:rPr>";
    };
    bool marked = false;
    if (props != none) for (auto j = props + 1; j < x[props].next; j = x[j].next) {
        if (!marked && (j == rpr || x[j].is("sectPr") || x[j].is("pPrChange"))) {
            mark();
            marked = true;
        }
        if (j != rpr) out << x.raw(j);
    }
    if (!marked) mark();
    if (props != none) x.finish(out, props);
    else out << "</w:pPr>";
    rev.start(out, x[0].ns, "del", author);
    for (uint32_t j = p + 1; j < x[p].next; j = x[j].next) {
        if (j == props) continue;
        if (!x[j].is("r")) return conflict;
        x.start(out, j);
        for (auto k = j + 1; k < x[j].next; k = x[k].next) {
            if (x[k].is("t")) emit_text(out, x[k].ns, x.text(k), true);
            else if (x[k].is("rPr") || x[k].is("br") || x[k].is("tab") || x[k].is("cr")) out << x.raw(k);
            else return conflict;
        }
        x.finish(out, j);
    }
    out << "</w:del>";
    x.finish(out, p);
    return {};
}

auto erase(const MainStory& story, const WordBlockEdit& edit, Writer& out) noexcept -> Expected<uint32_t> {
    const auto& x = story.xml;
    Vec<uint32_t> selected(x.doc.env.memory, Budget::staging);
    if (!edit.first.empty()) {
        auto first = story.block(edit.first), last = story.block(edit.last);
        if (!first) return std::unexpected(first.error());
        if (!last) return std::unexpected(last.error());
        if (*first > *last) return invalid;
        for (auto i = *first; i <= *last; i = x[i].next) {
            if (!x[i].is("p") && !x[i].is("tbl")) return conflict;
            if (!selected.push(i)) return budget;
        }
    } else {
        for (Text id : edit.blocks) {
            auto p = story.block(id);
            if (!p) return std::unexpected(p.error());
            if (!selected.push(*p)) return budget;
        }
    }
    if (!selected.size()) return invalid;
    std::sort(selected.data(), selected.data() + selected.size());
    Revisions revisions;
    if (edit.track) if (auto r = revisions.initialize(x); !r) return std::unexpected(r.error());
    uint32_t pos = 0;
    if (!edit.track) {
        Writer removed(x.doc.env);
        for (std::size_t j = 0; j < selected.size(); ++j) {
            auto i = selected[j];
            if (auto r = x.collect_retired(i, x[i].next, removed); !r) return std::unexpected(r.error());
        }
        if (auto r = write_retired(x.doc, x.bytes, removed.text(), out, pos); !r) return std::unexpected(r.error());
    }
    for (size_t j = 0; j < selected.size();) {
        auto first = selected[j];
        auto end = x[first].next;
        if (x[first].begin < pos) return conflict;
        size_t k = j + 1;
        while (k < selected.size() && selected[k] == end) end = x[selected[k++]].next;
        if (!independent(x, first, end)) return conflict;
        for (; j < k; ++j) {
            auto p = selected[j];
            out << x.span(pos, x[p].begin);
            if (edit.track) {
                if (auto r = tracked_delete(x, p, revisions, edit.author, out); !r) return std::unexpected(r.error());
            }
            pos = x[p].end;
        }
    }
    out << x.bytes.substr(pos);
    return static_cast<uint32_t>(selected.size());
}

auto page_break(Writer& out, const Xml& x, Text kind) noexcept -> Expected<void> {
    start_word(out, x[0].ns, "p");
    if (auto r = author_id(out, "w", x.ids, x.arena); !r) return r;
    out << "><w:r><w:br w:type=\"" << kind << "\"/></w:r></w:p>";
    return {};
}

// XmlPull already validated the tag. Keep inherited namespace bindings on
// imported blocks even if the target uses the same prefix for a different URI.
auto import_blocks(const MainStory& target, const WordBlockEdit& edit, Writer& out, Blob* captured)
    noexcept -> Expected<uint32_t> {
    const auto& doc = target.xml.doc;
    Blob bytes;
    Bytes data = edit.data;
    if (!edit.path.empty()) {
        auto file = read_binary_file(doc.env, edit.path, doc.cancel, 256u << 20);
        if (!file) return std::unexpected(file.error());
        bytes = std::move(*file);
        data = bytes.bytes();
    }
    Document source(doc.env);
    source.cancel = doc.cancel;
    if (auto r = source.open_package(data, false, false, doc.cancel); !r) return std::unexpected(r.error());
    MainStory other(source, target.xml.arena);
    if (auto r = other.load(); !r) return std::unexpected(r.error());
    const auto& x = other.xml;
    if (x[0].ns != target.xml[0].ns) return conflict;
    uint32_t count = 0;
    if (edit.page_break) {
        if (auto r = page_break(out, target.xml, "page"); !r) return std::unexpected(r.error());
    }
    for (auto i = other.body + 1; i < x[other.body].next; i = x[i].next) {
        if (i == other.final) continue;
        if (!x[i].is("p") && !x[i].is("tbl")) return conflict;
        // Never reinterpret a source relationship or list ID in the destination.
        auto pos = x[i].begin;
        for (uint32_t j = i; j < x[i].next; ++j) {
            if (x[j].is("footnoteReference") || x[j].is("endnoteReference") || x[j].is("commentReference") ||
                x[j].is("numId") || x[j].is("bookmarkStart") || x[j].is("bookmarkEnd")) return conflict;
            for (auto a = x[j].attr; a < x[j].attr + x[j].count; ++a)
                if (x.attrs[a].ns == office || x.attrs[a].ns == strict_office) return conflict;
            if (j != i && !x[j].is("p")) continue;
            out << x.span(pos, x[j].begin) << "<" << x.tag(j);
            if (j == i) {
                for (auto parent : {0u, other.body}) each_attribute(x, parent, [&](Text name, Text raw) {
                    if (name != "xmlns" && !name.starts_with("xmlns:")) return;
                    bool shadowed = false;
                    if (!parent) each_attribute(x, other.body, [&](Text key, Text) { shadowed |= key == name; });
                    each_attribute(x, i, [&](Text key, Text) { shadowed |= key == name; });
                    if (!shadowed) out << " " << raw;
                });
            }
            Text id;
            if (x[j].is("p")) {
                auto fresh = target.xml.new_id();
                if (!fresh) return std::unexpected(fresh.error());
                id = *fresh;
            }
            // XmlPull enumerates expanded attributes in document order and skips xmlns declarations.
            auto a = x[j].attr;
            each_attribute(x, j, [&](Text name, Text raw) {
                const bool binding = name == "xmlns" || name.starts_with("xmlns:");
                const auto* attr = !binding && a < x[j].attr + x[j].count ? &x.attrs[a++] : nullptr;
                if (!id.empty() && attr && attr->ns == word14 && attr->key == "paraId") {
                    out << " " << name << "=\"" << id << "\"";
                    id = {};
                } else out << " " << raw;
            });
            if (!id.empty()) if (auto r = x.id_attribute(out, id); !r) return std::unexpected(r.error());
            out << (x[j].empty_tag() ? "/>" : ">");
            pos = x[j].open;
        }
        out << x.span(pos, x[i].end);
        ++count;
    }
    if (!count) return invalid;
    if (captured) *captured = std::move(bytes);
    return count;
}
} // namespace
} // namespace ox::word

namespace ox {
auto Document::edit_word_blocks(HybridTxEngine* writer, const WordBlockEdit& edit, Blob* captured) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    using Kind = WordBlockEdit::Kind;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;
    uint32_t changed = 1;
    Writer out(env);
    if (edit.kind == Kind::Delete) {
        auto n = erase(story, edit, out);
        if (!n) return std::unexpected(n.error());
        changed = *n;
    } else {
        if ((!edit.position.empty() && edit.position != "before" && edit.position != "after") ||
            (edit.anchor.empty() && !edit.position.empty())) return invalid;
        uint32_t at = story.append_at(), anchor = none;
        if (!edit.anchor.empty()) {
            auto p = story.block(edit.anchor);
            if (!p) return std::unexpected(p.error());
            anchor = *p;
            at = edit.position == "before" ? x[*p].begin : x[*p].end;
            auto next = edit.position == "before" ? *p : x[*p].next;
            if (next < x.nodes.size() && x[next].field_depth) return conflict;
        }
        out << x.span(0, x[story.body].begin);
        x.start(out, story.body);
        uint32_t pos = x[story.body].open;
        if (edit.kind == Kind::Move) {
            auto src = story.block(edit.first);
            if (!src) return std::unexpected(src.error());
            const auto& e = x[*src];
            if (!independent(x, *src, e.next)) return conflict;
            if (at == e.begin || at == e.end) {
                if (anchor == *src) return invalid;
                return 0;
            }
            if (at < e.begin) out << x.span(pos, at);
            else out << x.span(pos, e.begin) << x.span(e.end, at);
            // Pin only the moved subtree's previously implicit identities.
            auto cursor = e.begin;
            for (auto i = *src; i < e.next; ++i) {
                if (!x[i].is("p")) continue;
                out << x.span(cursor, x[i].begin);
                if (auto r = x.start_paragraph(out, i, false); !r) return std::unexpected(r.error());
                cursor = x[i].open;
            }
            out << x.span(cursor, e.end);
            if (at < e.begin) out << x.span(at, e.begin);
            pos = std::max(e.end, at);
        } else {
            out << x.span(pos, at);
            if (edit.kind == Kind::Break) {
                if (auto r = page_break(out, x, edit.break_type); !r) return std::unexpected(r.error());
            } else {
                auto n = import_blocks(story, edit, out, captured);
                if (!n) return std::unexpected(n.error());
                changed = *n;
            }
            pos = at;
        }
        out << x.span(pos, x[story.body].close);
        x.finish(out, story.body);
        out << x.bytes.substr(x[story.body].end);
    }
    if (!out.good()) return budget;
    if (edit.track) {
        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
        if (auto r = enable_tracking(candidate, candidate.parts_, nullptr, story.uri, x[0].ns); !r)
            return std::unexpected(r.error());
        if (auto r = candidate.write_xml(nullptr, story.uri, out.text(), cancel); !r) return std::unexpected(r.error());
        if (auto r = publish_word_parts(writer, candidate); !r) return std::unexpected(r.error());
    } else if (auto r = write_xml(writer, story.uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return changed;
}
} // namespace ox
