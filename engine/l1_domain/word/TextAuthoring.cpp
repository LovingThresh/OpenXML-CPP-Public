#include "TextFormatting.hpp"
#include <cstdio>

namespace ox::word {
namespace {
using Kind = WordTextEdit::Kind;

struct Story {
    Document& doc;
    PackageRoot* parts;
    HybridTxEngine* writer;
    Text uri, ns;
    SlabArena& arena;
    Text office_ns() const noexcept { return ns == strict ? strict_office : office; }

    auto related(Text name, Text file) const noexcept -> Expected<Text> {
        Writer type(doc.env);
        type << office_ns() << "/" << name;
        if (!type.good()) return budget;
        return resolve_word_rel_target(doc, arena, uri, type.text(), file, doc.cancel);
    }
    auto store(Text path, Text name, Text file, const Writer& xml) const noexcept -> Expected<void> {
        Writer type(doc.env), mime(doc.env);
        type << office_ns() << "/" << name;
        mime << "application/vnd.openxmlformats-officedocument.wordprocessingml." << name << "+xml";
        if (!xml.good() || !type.good() || !mime.good()) return budget;
        return write_or_create_word_part(doc, parts, writer, uri, path, file, type.text(), mime.text(), xml.text(), doc.cancel);
    }
};

auto numbering(const Story& s, Text format, uint32_t start, uint32_t depth) noexcept -> Expected<uint32_t> {
    if (format != "bullet" && format != "decimal" && format != "upperLetter" && format != "lowerLetter" &&
        format != "upperRoman" && format != "lowerRoman" && format != "decimalZero") return invalid;
    if (start > INT32_MAX || depth > 8) return invalid;
    auto path = s.related("numbering", "numbering.xml");
    if (!path) return std::unexpected(path.error());
    auto old = s.doc.part(*path, s.doc.cancel);
    if (!old && old.error() != InternalError::Stale) return std::unexpected(old.error());
    Xml x(s.doc, s.arena);
    Writer out(s.doc.env);
    uint32_t num = 1, abstract = 0, at = 0, end = 0;
    if (old) {
        if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
        if (!x[0].is("numbering")) return bad_xml;
        at = end = x[0].close;
        for (auto i = 1u; i < x[0].next; i = x[i].next) {
            const bool def = x[i].is("abstractNum");
            if (x[i].is("numIdMacAtCleanup")) at = std::min(at, end = x[i].begin);
            if (!def && !x[i].is("num")) continue;
            uint32_t value;
            if (!number(x.w(i, def ? "abstractNumId" : "numId"), value) || value >= INT32_MAX) return conflict;
            if (def) abstract = std::max(abstract, value + 1);
            else {
                at = std::min(at, x[i].begin);
                num = std::max(num, value + 1);
            }
        }
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, at);
    } else { start_word(out, s.ns, "numbering"); out << ">"; }
    start_word(out, s.ns, "abstractNum");
    out << " w:abstractNumId=\"" << abstract << "\">";
    for (uint32_t level = 0; level <= depth; ++level) {
        out << "<w:lvl w:ilvl=\"" << level << "\"><w:start w:val=\"" << start << "\"/><w:numFmt w:val=\""
            << format << "\"/><w:lvlText w:val=\"";
        if (format == "bullet") out << "•";
        else out << "%" << level + 1 << ".";
        out << "\"/><w:pPr><w:ind w:left=\"" << (level + 1) * 720 << "\" w:hanging=\"360\"/></w:pPr></w:lvl>";
    }
    out << "</w:abstractNum>";
    if (old) out << x.span(at, end);
    start_word(out, s.ns, "num");
    out << " w:numId=\"" << num << "\"><w:abstractNumId w:val=\"" << abstract << "\"/></w:num>";
    if (old) {
        out << x.span(end, x[0].close);
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
    } else out << "</w:numbering>";
    if (auto r = s.store(*path, "numbering", "numbering.xml", out); !r) return std::unexpected(r.error());
    return num;
}

auto external_link(const Story& s, Text url) noexcept -> Expected<Text> {
    if (!(url.starts_with("https://") || url.starts_with("http://") || url.starts_with("mailto:")) ||
        url.find_first_of("\t\n\r ") != Text::npos || url.ends_with("://") || url == "mailto:") return invalid;
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(s.arena, s.uri, dir, path); !r) return std::unexpected(r.error());
    auto old = s.doc.part(path, s.doc.cancel);
    if (!old && old.error() != InternalError::Stale) return std::unexpected(old.error());
    Xml x(s.doc, s.arena);
    Writer out(s.doc.env);
    uint32_t next = 1;
    if (old) {
        if (auto r = x.parse(old->text()); !r) return std::unexpected(r.error());
        if (x[0].name != "Relationships" || x[0].ns != rels) return bad_xml;
        for (auto i = 1u; i < x[0].next; i = x[i].next) {
            Text key = x.attr(i, "Id", {});
            uint32_t id;
            if (key.starts_with("rId") && number(key.substr(3), id)) {
                if (id == UINT32_MAX) return conflict;
                next = std::max(next, id + 1);
            }
        }
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, x[0].close);
    } else out << "<Relationships xmlns=\"" << rels << "\">";
    char key[32];
    std::snprintf(key, sizeof(key), "rId%u", next);
    auto id = copy(s.arena, key);
    if (!id) return std::unexpected(id.error());
    out << "<Relationship xmlns=\"" << rels << "\" Id=\"" << *id << "\" Type=\"" << s.office_ns()
        << "/hyperlink\" TargetMode=\"External\" Target=\"";
    out.escape_attr(url);
    out << "\"/>";
    if (old) {
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
    } else out << "</Relationships>";
    if (!out.good()) return budget;
    if (old) {
        if (auto r = s.doc.write_xml(s.writer, path, out.text(), s.doc.cancel); !r) return std::unexpected(r.error());
    } else {
        if (s.doc.fragment) return std::unexpected(InternalError::ReadOnly);
        auto mime = s.doc.env.blobs.copy("application/vnd.openxmlformats-package.relationships+xml", Budget::shared_baseline);
        auto body = s.doc.env.blobs.copy(out.text(), Budget::private_chunks);
        if (!mime || !body) return budget;
        if (auto r = s.parts->add(path, *mime, opc::RawBytes{std::move(*body)}); !r) return std::unexpected(r.error());
        s.parts->payload_bytes += s.parts->items[s.parts->items.size() - 1].retained_bytes();
        ++s.doc.revision;
    }
    return *id;
}

auto hyperlink(Writer& out, const Story& s, const Xml& x, const WordTextEdit& edit) noexcept -> Expected<void> {
    start_word(out, s.ns, "hyperlink");
    if (!edit.url.empty()) {
        auto id = external_link(s, edit.url);
        if (!id) return std::unexpected(id.error());
        out << " xmlns:r=\"" << s.office_ns() << "\" r:id=\"" << *id << "\"";
    } else {
        out << " w:anchor=\"";
        out.escape_attr(edit.link_anchor);
        out << "\"";
    }
    out << ">";
    WordRun link{edit.label.empty() ? (edit.url.empty() ? edit.link_anchor : edit.url) : edit.label};
    link.format.style = "Hyperlink";
    if (auto r = emit_runs(out, x, {&link, 1}); !r) return r;
    out << "</w:hyperlink>";
    return {};
}

struct Blocks {
    const Story& story;
    const Xml& x;
    Writer& out;
    uint32_t count{};
    auto begin(WordParagraphFormat f) noexcept -> Expected<void> {
        // Keep xmlns:w (and xmlns:w14) once on <w:p> so each buffered paragraph
        // remains standalone-well-formed for per-command validation, while all
        // child elements inherit xmlns:w without repeating it.
        start_word(out, story.ns, "p");
        if (auto r = author_id(out, "w", x.ids, x.arena); !r) return r;
        out << ">";
        ++count;
        return paragraph_properties(out, x, none, f, false, true);
    }
    auto paragraph(WordParagraphFormat f, std::span<const WordRun> runs) noexcept -> Expected<void> {
        if (auto r = begin(f); !r) return r;
        if (auto r = emit_runs(out, x, runs, true); !r) return r;
        out << "</w:p>";
        return {};
    }
    auto paragraph(const WordTextEdit& edit) noexcept -> Expected<void> {
        if (auto r = begin(edit.paragraph); !r) return r;
        if (auto r = authored_runs(out, x, edit, true); !r) return r;
        out << "</w:p>";
        return {};
    }
};

Text role(Text key) noexcept {
    if (key == "body" || key == "paragraph" || key == "normal") return "body";
    if (key == "bullet" || key == "bullet_list") return "bullet";
    if (key == "ordered" || key == "ordered_list" || key == "numbered") return "ordered";
    if (key == "blockquote" || key == "quote") return "quote";
    if (key == "code" || key == "code_block") return "code";
    if (key == "table") return key;
    if (key.starts_with("heading")) key.remove_prefix(7);
    else if (key.starts_with("h")) key.remove_prefix(1);
    else return {};
    return key.size() == 1 && key[0] >= '1' && key[0] <= '6' ? key : Text{};
}
Text trim(Text line) noexcept {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.remove_suffix(1);
    while (line.starts_with(' ')) line.remove_prefix(1);
    return line;
}
Text next_line(Text& md) noexcept {
    auto n = md.find('\n');
    auto line = md.substr(0, n);
    md = n == Text::npos ? Text{} : md.substr(n+1);
    if (line.ends_with('\r')) line.remove_suffix(1);
    return line;
}
auto inline_text(Blocks& b, Text line) noexcept -> Expected<void> {
    while (!line.empty()) {
        auto pos = line.find_first_of("*`");
        WordRun r{};
        if (pos != 0) {
            r.text = line.substr(0, pos);
            line.remove_prefix(r.text.size());
        } else {
            Text marker = line.substr(0, line.starts_with("**") ? 2 : 1);
            auto end = line.find(marker, marker.size());
            if (end == Text::npos || end == marker.size()) {
                r.text = marker;
                line.remove_prefix(marker.size());
            } else {
                r.text = line.substr(marker.size(), end - marker.size());
                if (marker == "**") r.format.bold = 2;
                else if (marker == "*") r.format.italic = 2;
                else r.format.font = "Consolas";
                line.remove_prefix(end + marker.size());
            }
        }
        if (auto v = emit_runs(b.out, b.x, {&r, 1}); !v) return v;
    }
    return {};
}

auto markdown(Blocks& b, const WordTextEdit& edit) noexcept -> Expected<void> {
    for (auto& m : edit.styles) {
        if (role(m.key).empty()) return invalid;
        for (auto& prev : edit.styles) {
            if (&m == &prev) break;
            if (role(m.key) == role(prev.key)) return invalid;
        }
    }
    auto style = [&](Text key, Text fallback = {}) {
        for (auto& m : edit.styles) if (role(m.key) == key) return m.style;
        return fallback;
    };
    auto md = edit.markdown;
    uint32_t list = 0;
    Text current;
    while (!md.empty()) {
        if (b.story.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        Text line = trim(next_line(md));
        if (line.empty()) continue;
        WordParagraphFormat f{};
        f.style = style("body");
        uint32_t n = 0;
        auto dot = line.find(". ");
        if (line.starts_with("- ") || line.starts_with("* ") || line.starts_with("+ ") ||
            (dot != Text::npos && number(line.substr(0, dot), n))) {
            Text key = line[1] == ' ' ? "bullet" : "ordered";
            if (current != key) {
                auto id = numbering(b.story, key == "bullet" ? "bullet" : "decimal", key == "bullet" ? 1 : n, 0);
                if (!id) return std::unexpected(id.error());
                list = *id;
                current = key;
            }
            f.numbered = true;
            f.num_id = list;
            f.style = style(key);
            line.remove_prefix(key == "bullet" ? 2 : dot + 2);
        } else current = {};
        char heading[] = "Heading1";
        if (line.starts_with("```")) {
            Writer code(b.story.doc.env);
            bool closed = false;
            while (!md.empty()) {
                Text raw = next_line(md);
                if (trim(raw).starts_with("```")) { closed = true; break; }
                if (!code.text().empty()) code << "\n";
                code << raw;
            }
            if (!closed) return invalid;
            if (!code.good()) return budget;
            WordRun run{code.text()};
            run.format.font = "Consolas";
            f.style = style("code");
            if (auto r = b.paragraph(f, {&run, 1}); !r) return r;
            continue;
        }
        if (line.starts_with('|') && !md.empty()) {
            auto rest = md;
            Text sep = trim(next_line(rest));
            if (sep.starts_with('|') && sep.contains("---") && sep.find_first_not_of("|-: ") == Text::npos) {
                md = rest;
                b.out << "<w:tbl xmlns:w=\"" << b.story.ns << "\"><w:tblPr>";
                if (auto id = style("table"); !id.empty()) {
                    b.out << "<w:tblStyle w:val=\"";
                    b.out.escape_attr(id);
                    b.out << "\"/>";
                }
                b.out << "</w:tblPr><w:tblGrid>";
                const auto width = std::count(line.begin(), line.end(), '|') - int(line.ends_with('|'));
                if (!width) return invalid;
                for (auto j = 0; j < width; ++j) b.out << "<w:gridCol/>";
                b.out << "</w:tblGrid>";
                for (;;) {
                    b.out << "<w:tr>";
                    line.remove_prefix(1);
                    int cells = 0;
                    while (!line.empty()) {
                        auto end = line.find('|');
                        b.out << "<w:tc><w:p";
                        if (auto r = author_id(b.out, "w", b.x.ids, b.x.arena); !r) return r;
                        b.out << ">";
                        if (auto v = inline_text(b, trim(line.substr(0, end))); !v) return v;
                        b.out << "</w:p></w:tc>";
                        ++cells;
                        if (end == Text::npos) break;
                        line.remove_prefix(end + 1);
                    }
                    if (cells != width) return invalid;
                    b.out << "</w:tr>";
                    if (!md.starts_with('|')) break;
                    line = trim(next_line(md));
                }
                b.out << "</w:tbl>";
                ++b.count;
                continue;
            }
        }
        const auto level = line.find_first_not_of('#');
        if (level > 0 && level <= 6 && line.size() > level && line[level] == ' ') {
            heading[7] = char('0' + level);
            f.style = style(Text(heading + 7), heading);
            line.remove_prefix(level + 1);
        } else if (line.starts_with("> ")) {
            f.style = style("quote", "Quote");
            line.remove_prefix(2);
        }
        if (auto r = b.begin(f); !r) return r;
        if (auto r = inline_text(b, line); !r) return r;
        b.out << "</w:p>";
    }
    if (!b.count) return invalid;
    return {};
}
} // namespace

auto enable_tracking(Document& doc, PackageRoot* parts, HybridTxEngine* writer, Text uri, Text ns) noexcept -> Expected<void> {
    SlabArena arena(doc.env.memory, Budget::staging);
    Story s{doc, parts, writer, uri, ns, arena};
    auto path = s.related("settings", "settings.xml");
    if (!path) return std::unexpected(path.error());
    auto old = doc.part(*path, doc.cancel);
    if (!old && old.error() != InternalError::Stale) return std::unexpected(old.error());
    Writer out(doc.env);
    if (old) {
        Xml x(doc, arena);
        if (auto r = x.parse(old->text()); !r) return r;
        if (!x[0].is("settings")) return bad_xml;
        auto flag = x.child(0, "trackRevisions");
        uint32_t pos = x[0].close;
        if (flag != none) pos = x[flag].begin;
        else for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
            if (x[i].is("documentProtection") || x[i].is("defaultTabStop") || x[i].is("compat") ||
                x[i].is("rsids") || x[i].is("themeFontLang") || x[i].is("updateFields")) {
                pos = x[i].begin;
                break;
            }
        }
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, pos);
        start_word(out, ns, "trackRevisions");
        out << "/>" << x.span(flag == none ? pos : x[flag].end, x[0].close);
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
    } else {
        start_word(out, ns, "settings");
        out << "><w:trackRevisions/></w:settings>";
    }
    return s.store(*path, "settings", "settings.xml", out);
}

auto insert_blocks(Document& doc, PackageRoot* parts, HybridTxEngine* writer, Text uri,
                   const Xml& x, uint32_t body, const WordTextEdit& edit) noexcept -> Expected<uint32_t> {
    Story story{doc, parts, writer, uri, x[0].ns, x.arena};
    uint32_t parent = body, anchor = none;
    if (!edit.block.empty()) {
        auto p = x.paragraph(edit.block);
        if (!p) return std::unexpected(p.error());
        parent = *p;
    }
    if (edit.list_links) {
        uint32_t count = 0;
        for (auto j = parent + 1; j < x[parent].next; ++j) {
            if (x[j].is("txbxContent")) j = x[j].next - 1;
            else if (x[j].is("hyperlink")) ++count;
        }
        return count;
    }
    if (edit.update_link_anchor) {
        Writer out(doc.env);
        uint32_t cursor = 0, count = 0;
        for (auto j = parent + 1; j < x[parent].next; ++j) {
            if (x[j].is("txbxContent")) { j = x[j].next - 1; continue; }
            if (!x[j].is("hyperlink")) continue;
            const Text cur_anchor = x.w(j, "anchor");
            if (cur_anchor.empty() || !equal(cur_anchor, edit.link_anchor)) continue;
            out << x.span(cursor, x[j].begin);
            out << "<" << x.tag(j);
            auto a = x[j].attr;
            each_attribute(x, j, [&](Text name, Text raw) {
                const bool binding = name == "xmlns" || name.starts_with("xmlns:");
                const auto* attr = !binding && a < x[j].attr + x[j].count ? &x.attrs[a++] : nullptr;
                if (attr && attr->ns == x[j].ns && attr->key == "anchor") {
                    out << " " << name << "=\"";
                    out.escape_attr(edit.new_link_anchor);
                    out << "\"";
                } else {
                    out << " " << raw;
                }
            });
            out << (x[j].empty_tag() ? "/>" : ">");
            cursor = x[j].open;
            ++count;
        }
        if (!count) return 0u;
        out << x.bytes.substr(cursor);
        if (!out.good()) return budget;
        if (auto r = doc.write_xml(writer, uri, out.text(), doc.cancel); !r) return std::unexpected(r.error());
        return count;
    }
    if (!edit.anchor.empty()) {
        auto p = x.block(body, edit.anchor);
        if (!p) return std::unexpected(p.error());
        anchor = *p;
    }
    const auto section = x.child(parent, "sectPr");
    auto at = section == none ? x[parent].close : x[section].begin;
    if (anchor != none) at = edit.position == "before" ? x[anchor].begin : x[anchor].end;
    Writer out(doc.env);
    out << x.span(0, x[parent].begin);
    x.start(out, parent);
    out << x.span(x[parent].open, at);
    Blocks b{story, x, out};
    if (edit.kind == Kind::List) {
        const auto kind = edit.list_kind;
        if (!kind.empty() && kind != "bullet" && kind != "numbered" && kind != "decimal") return invalid;
        bool bullet = kind.empty() || kind == "bullet";
        if (bullet && ((!edit.number_format.empty() && edit.number_format != "bullet") || edit.start != 1)) return invalid;
        if (!bullet && edit.number_format == "bullet") return invalid;
        Text format = bullet ? "bullet" : edit.number_format.empty() ? Text("decimal") : edit.number_format;
        uint32_t depth = 0;
        for (auto item : edit.items) depth = std::max(depth, item.level);
        auto num = numbering(story, format, edit.start, depth);
        if (!num) return std::unexpected(num.error());
        for (auto item : edit.items) {
            WordParagraphFormat f{};
            f.numbered = true;
            f.num_id = *num;
            f.level = item.level;
            WordRun single{item.text};
            auto runs = item.count ? edit.runs.subspan(item.first, item.count) : std::span<const WordRun>(&single, 1);
            if (auto r = b.paragraph(f, runs); !r) return std::unexpected(r.error());
        }
    } else if (edit.kind == Kind::Markdown) {
        if (auto r = markdown(b, edit); !r) return std::unexpected(r.error());
    } else if (edit.kind == Kind::Hyperlink) {
        if (parent == body) if (auto r = b.begin({}); !r) return std::unexpected(r.error());
        if (auto r = hyperlink(out, story, x, edit); !r) return std::unexpected(r.error());
        if (parent == body) out << "</w:p>";
        b.count = 1;
    } else if (edit.kind == Kind::Heading) {
        char name[] = "Heading1";
        name[7] = static_cast<char>('0' + edit.level);
        auto path = story.related("styles", "styles.xml");
        if (!path) return std::unexpected(path.error());
        bool exists = false;
        if (auto styles = doc.part(*path, doc.cancel)) {
            Xml sx(doc, x.arena);
            if (auto r = sx.parse(styles->text()); !r) return std::unexpected(r.error());
            for (auto i = 1u; i < sx[0].next; i = sx[i].next)
                if (sx[i].is("style") && sx.w(i, "styleId") == name) {
                    if (sx.w(i, "type") != "paragraph") return conflict;
                    exists = true;
                }
        } else if (styles.error() != InternalError::Stale) return std::unexpected(styles.error());
        if (!exists) {
            WordDefineStyleOptions style{};
            style.style_id = name;
            style.name = name;
            style.bold = 2;
            style.keep_next = 2;
            style.has_size = true;
            style.size_pt100 = 2100 - static_cast<int32_t>(edit.level) * 100;
            if (auto r = doc.define_word_style(writer, style); !r) return std::unexpected(r.error());
        }
        if (auto r = b.paragraph({.style = name}, edit.runs); !r) return std::unexpected(r.error());
    } else {
        if (auto r = b.paragraph(edit); !r) return std::unexpected(r.error());
        if (edit.track) if (auto r = enable_tracking(doc, parts, writer, uri, story.ns); !r)
            return std::unexpected(r.error());
    }
    out << x.span(at, x[parent].close);
    x.finish(out, parent);
    out << x.bytes.substr(x[parent].end);
    if (!out.good()) return budget;
    if (auto r = doc.write_xml(writer, uri, out.text(), doc.cancel); !r) return std::unexpected(r.error());
    return b.count;
}
} // namespace ox::word

namespace ox {
// A run of unanchored appends has a fixed insertion point and a single
// paragraph ID allocator. Keep the source alive for Xml's spans and encode
// each request immediately, without retaining any caller-owned strings.
struct HybridTxEngine::ParagraphBatch {
    Environment& env;
    SlabArena arena;
    Blob source;
    word::Xml xml;
    Text uri;
    uint32_t body{}, at{};
    std::size_t base_bytes{};
    uint64_t edits{}, generation{};
    Writer added;

    explicit ParagraphBatch(Document& draft) noexcept
        : env(draft.env), arena(env.memory, Budget::staging), xml(draft, arena), added(env) {}

    auto open(Document& draft) noexcept -> Expected<void> {
        auto name = word::main_part(draft, arena);
        if (!name) return std::unexpected(name.error());
        uri = *name;
        auto slot = draft.writable_xml(uri);
        if (!slot) return std::unexpected(slot.error());
        generation = draft.parts_->items[*slot].generation;
        auto blob = draft.part(uri, draft.cancel);
        if (!blob) return std::unexpected(blob.error());
        source = std::move(*blob);
        if (auto r = xml.parse(source.text()); !r) return r;
        body = xml.child(0, "body");
        if (!xml[0].is("document") || body == word::none) return word::invalid;
        const auto section = xml.child(body, "sectPr");
        at = section == word::none ? xml[body].close : xml[section].begin;
        base_bytes = xml.bytes.size();
        if (xml[body].empty_tag()) base_bytes += xml.tag(body).size() + 2;
        return {};
    }
};

void HybridTxEngine::discard_paragraphs() noexcept {
    if (!paragraphs_) return;
    auto batch = std::exchange(paragraphs_, nullptr);
    auto& memory = batch->env.memory;
    std::destroy_at(batch);
    memory.release(Budget::staging, batch, sizeof(ParagraphBatch));
}

auto HybridTxEngine::append_paragraph(Document& draft, const WordTextEdit& edit) noexcept -> Expected<uint32_t> {
    if (state_ != WriteState::Editing || draft.revision == UINT64_MAX) return word::conflict;
    if (!paragraphs_) {
        auto mem = draft.env.memory.allocate(Budget::staging, sizeof(ParagraphBatch));
        if (!mem) return std::unexpected(mem.error());
        paragraphs_ = std::construct_at(static_cast<ParagraphBatch*>(*mem), draft);
        if (auto r = paragraphs_->open(draft); !r) return std::unexpected(r.error());
        if (auto r = before_structural(draft, draft.cancel); !r) return std::unexpected(r.error());
    }
    auto& p = *paragraphs_;
    if (p.edits == UINT64_MAX - p.generation) return word::stale;
    const auto offset = p.added.text().size();
    word::Story story{draft, draft.parts_, this, p.uri, p.xml[0].ns, p.arena};
    word::Blocks blocks{story, p.xml, p.added};
    if (auto r = blocks.paragraph(edit); !r) return std::unexpected(r.error());
    if (!p.added.good()) return word::budget;
    const auto limit = opc::Limits{}.max_part_bytes;
    if (p.base_bytes > limit || p.added.text().size() > limit - p.base_bytes)
        return std::unexpected(InternalError::SecurityLimit);
    // Reject malformed input at the originating command, before its receipt.
    if (auto r = opc::validate_xml(draft.env.memory, p.added.text().substr(offset), {.cancel=draft.cancel}); !r)
        return std::unexpected(r.error());
    ++p.edits;
    ++draft.revision;
    return 1u;
}

auto HybridTxEngine::flush_paragraphs(Document& draft, Cancel token) noexcept -> Expected<void> {
    if (!paragraphs_) return {};
    auto& p = *paragraphs_;
    auto& x = p.xml;
    if (&x.doc != &draft || state_ != WriteState::Editing) return word::conflict;
    if (token.requested()) return std::unexpected(InternalError::Cancelled);
    // Assemble separately so a cancelled validation can be retried. Logical
    // revisions were issued by append_paragraph, only the part changes here.
    Writer out(draft.env);
    out.reserve(p.base_bytes + p.added.text().size());
    out << x.span(0, x[p.body].begin);
    x.start(out, p.body);
    out << x.span(x[p.body].open, p.at) << p.added.text() << x.span(p.at, x[p.body].close);
    x.finish(out, p.body);
    out << x.bytes.substr(x[p.body].end);
    if (!out.good() || out.text().size() > UINT32_MAX) return word::budget;
    if (auto r = draft.install_xml(this, p.uri, out.text(), token, Document::XmlChange::ParagraphAppend, p.edits); !r)
        return r;
    discard_paragraphs();
    return {};
}
} // namespace ox
