#include "Layout.hpp"

namespace ox::word {
namespace {
auto slot_of(const Xml& x, uint32_t i) noexcept -> uint32_t {
    for (unsigned k = 0; k < 2; ++k) if (x[i].is(refs[k]))
        for (unsigned j = 0; j < 3; ++j) if (x.w(i, "type") == variants[j]) return 3 * k + j;
    return none;
}

auto page_size(Writer& out, const Xml& x, uint32_t section, const WordSectionEdit& edit) noexcept -> Expected<void> {
    const auto old = x.child(section, "pgSz");
    uint32_t width = 11906, height = 16838;
    number(x.w(old, "w"), width);
    number(x.w(old, "h"), height);
    if (!edit.paper.empty()) {
        struct Paper { Text name; uint32_t width, height; };
        constexpr Paper papers[] = {{"a3",16838,23811}, {"a4",11906,16838}, {"a5",8391,11906},
                                    {"b5",9978,14173}, {"letter",12240,15840}, {"legal",12240,20160}};
        bool found = false;
        for (auto paper : papers) if (equal(paper.name, edit.paper)) {
            width = paper.width;
            height = paper.height;
            found = true;
        }
        if (!found) return invalid;
    }
    if (edit.width) width = (edit.width + 2) / 5;
    if (edit.height) height = (edit.height + 2) / 5;
    auto orientation = edit.orientation;
    if (orientation.empty()) orientation = x.w(old, "orient");
    if (orientation.empty()) orientation = width > height ? "landscape" : "portrait";
    if (orientation != "portrait" && orientation != "landscape") return invalid;
    if ((width < height && orientation == "landscape") || (width > height && orientation == "portrait"))
        std::swap(width, height);
    start_word(out, x[0].ns, "pgSz");
    out << " w:w=\"" << width << "\" w:h=\"" << height << "\" w:orient=\"" << orientation << "\"/>";
    return {};
}

// Preserve untouched properties and extension XML while inserting changed
// children in CT_SectPr order, irrespective of command order.
constexpr Text properties[] = {"headerReference","footerReference","footnotePr","endnotePr","type","pgSz","pgMar",
    "paperSrc","pgBorders","lnNumType","pgNumType","cols","formProt","vAlign","noEndnote","titlePg",
    "textDirection","bidi","rtlGutter","docGrid","printerSettings","sectPrChange"};

auto geometry(Writer& out, const Xml& x, uint32_t node, Text key, const WordSectionEdit& edit) noexcept -> Expected<void> {
    if (key == "pgSz") return page_size(out, x, node, edit);
    start_word(out, x[0].ns, key);
    if (key == "type") {
        Text value;
        if (edit.type.empty() || edit.type == "next_page") value = "nextPage";
        else if (edit.type == "continuous") value = "continuous";
        else if (edit.type == "even_page") value = "evenPage";
        else if (edit.type == "odd_page") value = "oddPage";
        else return invalid;
        out << " w:val=\"" << value << "\"/>";
    } else if (key == "pgMar") {
        const auto old = x.child(node, key);
        constexpr int32_t defaults[] = {1440,1440,1440,1440,720,720,0};
        for (unsigned i = 0; i < 7; ++i) {
            out << " w:" << margin_names[i] << "=\"";
            auto prev = x.w(old, margin_names[i]);
            if (edit.margins[i] >= 0) out << edit.margins[i];
            else if (!prev.empty()) out.escape_attr(prev);
            else out << defaults[i];
            out << "\"";
        }
        out << "/>";
    } else if (key == "pgBorders") {
        out << ">";
        for (Text edge : {"top","left","bottom","right"})
            out << "<w:" << edge << " w:val=\"single\" w:sz=\"" << edit.border_size << "\" w:color=\""
                << (edit.border_color.empty() ? Text("auto") : edit.border_color) << "\"/>";
        out << "</w:pgBorders>";
    } else if (key == "pgNumType") {
        auto fmt = x.w(x.child(node, key), "fmt");
        if (!fmt.empty()) { out << " w:fmt=\""; out.escape_attr(fmt); out << "\""; }
        out << " w:start=\"" << edit.start << "\"/>";
    } else if (key == "cols") out << " w:num=\"" << edit.columns << "\" w:space=\"720\"/>";
    return {};
}

auto read_settings(const MainStory& s, WordLayout& result, bool theme) noexcept -> Expected<void> {
    const auto& doc = s.xml.doc;
    for (Text name : {"settings","theme"}) {
        if (name == "theme" && !theme) continue;
        auto path = relationship(doc, result.arena, s.uri, name);
        if (!path) return std::unexpected(path.error());
        if (path->empty()) continue;
        auto data = doc.part(*path, doc.cancel);
        if (!data) return std::unexpected(data.error());
        Xml x(doc, result.arena);
        if (auto r = x.parse(data->text()); !r) return r;
        if (name == "theme") {
            if (x[0].name != "theme" || (x[0].ns != drawing && x[0].ns != strict_drawing)) return bad_xml;
            result.theme = x.attr(0, "name", {});
        } else {
            if (!x[0].is("settings")) return bad_xml;
            result.even_odd = on(x, x.child(0, "evenAndOddHeaders"));
            result.track = on(x, x.child(0, "trackRevisions"));
            number(x.w(x.child(0, "defaultTabStop")), result.tab_stop);
            number(x.w(x.child(0, "zoom"), "percent"), result.zoom);
        }
    }
    return {};
}
} // namespace

auto Sections::load() noexcept -> Expected<void> {
    if (auto r = story.load(); !r) return r;
    const auto& x = story.xml;
    auto append = [&](uint32_t node) -> Expected<void> {
        Section section{node};
        if (node != none) for (auto i = node + 1; i < x[node].next; i = x[i].next) {
            if (!x[i].is(refs[0]) && !x[i].is(refs[1])) continue;
            uint32_t k = slot_of(x, i);
            if (k == none || !section.ids[k].empty()) return conflict;
            section.ids[k] = x.attr(i, "id", story.office_ns());
            if (section.ids[k].empty()) return conflict;
        }
        if (!items.push(section)) return budget;
        return {};
    };
    for (auto i = story.body + 1; i < x[story.body].next; i = x[i].next) if (x[i].is("p")) {
        auto node = x.child(x.child(i, "pPr"), "sectPr");
        if (node != none) if (auto r = append(node); !r) return r;
    }
    return append(story.final);
}

auto Sections::write(Writer& out, const Section& s, const WordSectionEdit* edit) const noexcept -> Expected<void> {
    const auto& x = story.xml;
    if (s.node == none) { start_word(out, x[0].ns, "sectPr"); out << ">"; }
    else x.start(out, s.node);
    auto changes = [&](Text key) {
        return edit && ((key == "type" && edit->add) ||
            (key == "pgSz" && (!edit->paper.empty() || !edit->orientation.empty() || edit->width || edit->height)) ||
            (key == "pgMar" && edit->has_margins) || (key == "pgBorders" && edit->has_borders) ||
            (key == "pgNumType" && edit->has_start) || (key == "cols" && edit->columns));
    };
    unsigned pending = 0;
    auto emit = [&](unsigned until) -> Expected<void> {
        for (; pending < until; ++pending) {
            const auto key = properties[pending];
            if (pending < 2) {
                for (unsigned i = pending * 3; i < pending * 3 + 3; ++i) if (!s.replacements[i].empty()) {
                    start_word(out, x[0].ns, key);
                    out << " xmlns:r=\"" << story.office_ns() << "\" w:type=\"" << variants[i % 3] << "\" r:id=\"";
                    out.escape_attr(s.replacements[i]);
                    out << "\"/>";
                }
            } else if (key == "titlePg" && s.first_page == 2) {
                start_word(out, x[0].ns, "titlePg");
                out << "/>";
            } else if (changes(key)) {
                if (auto r = geometry(out, x, s.node, key, *edit); !r) return r;
            }
        }
        return {};
    };
    if (s.node != none) {
        auto pos = x[s.node].open;
        for (auto i = s.node + 1; i < x[s.node].next; i = x[i].next) {
            out << x.span(pos, x[i].begin);
            pos = x[i].end;
            unsigned rank = 0;
            while (rank < std::size(properties) && !x[i].is(properties[rank])) ++rank;
            if (rank < std::size(properties)) {
                if (auto r = emit(rank + 1); !r) return r;
                if (changes(x[i].name) || (x[i].is("titlePg") && s.first_page)) continue;
                auto k = slot_of(x, i);
                if (k != none && !s.replacements[k].empty()) continue;
            }
            out << x.raw(i);
        }
        out << x.span(pos, x[s.node].close);
    }
    if (auto r = emit(std::size(properties)); !r) return r;
    if (s.node == none) out << "</w:sectPr>";
    else x.finish(out, s.node);
    if (!out.good()) return budget;
    return {};
}
} // namespace ox::word

namespace ox {
auto Document::configure_word_section(HybridTxEngine* writer, const WordSectionEdit& edit) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    Sections secs(*this, arena);
    if (auto r = secs.load(); !r) return std::unexpected(r.error());
    if (edit.get) return static_cast<uint32_t>(secs.items.size());
    const auto& s = secs.story;
    const auto& x = s.xml;
    Writer out(env);
    out << x.span(0, x[s.body].begin);
    x.start(out, s.body);
    out << x.span(x[s.body].open, s.append_at());
    if (edit.add) {
        start_word(out, x[0].ns, "p");
        if (auto r = word::author_id(out, "w", x.ids, arena); !r) return std::unexpected(r.error());
        out << "><w:pPr>";
        if (auto r = secs.write(out, {}, &edit); !r) return std::unexpected(r.error());
        out << "</w:pPr></w:p>";
        if (s.final == none) out << "<w:sectPr xmlns:w=\"" << x[0].ns << "\"/>";
        else out << x.raw(s.final);
    } else {
        if (auto r = secs.write(out, secs.items[secs.items.size()-1], &edit); !r) return std::unexpected(r.error());
    }
    if (s.final != none) out << x.span(x[s.final].end, x[s.body].close);
    x.finish(out, s.body);
    out << x.bytes.substr(x[s.body].end);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, s.uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return 1;
}

auto Document::inspect_word_layout(bool filtered, uint32_t section, bool headers, bool theme, WordLayout& result)
    const noexcept -> Expected<void> {
    using namespace word;
    Sections secs(*this, result.arena);
    if (auto r = secs.load(); !r) return r;
    result.count = static_cast<uint32_t>(secs.items.size());
    if (filtered && section >= result.count) return stale;
    if (auto r = read_settings(secs.story, result, theme); !r) return r;
    const auto& x = secs.story.xml;
    for (auto i = secs.story.body + 1; i < x[secs.story.body].next; i = x[i].next) {
        result.paragraphs += x[i].is("p");
        result.tables += x[i].is("tbl");
    }
    for (uint32_t i = 0; i < result.count; ++i) {
        if (filtered && section != i) continue;
        WordSectionInfo info;
        info.index = i;
        auto child = [&](Text key) { return x.child(secs.items[i].node, key); };
        info.type = x.w(child("type"));
        info.first_page = on(x, child("titlePg"));
        info.orientation = x.w(child("pgSz"), "orient");
        if (info.orientation.empty()) info.orientation = "portrait";
        number(x.w(child("pgSz"), "w"), info.width);
        number(x.w(child("pgSz"), "h"), info.height);
        info.has_margins = child("pgMar") != none;
        for (unsigned j = 0; j < 7; ++j) {
            auto val = x.w(child("pgMar"), margin_names[j]);
            if (!val.empty()) std::from_chars(val.data(), val.data()+val.size(), info.margins[j]);
        }
        number(x.w(child("cols"), "num"), info.columns);
        info.has_start = number(x.w(child("pgNumType"), "start"), info.start);
        auto border = x.child(child("pgBorders"), "top");
        info.border_color = x.w(border, "color");
        number(x.w(border, "sz"), info.border_size);
        info.grid = x.w(child("docGrid"), "type");
        number(x.w(child("docGrid"), "linePitch"), info.grid_pitch);
        info.line_restart = x.w(child("lnNumType"), "restart");
        number(x.w(child("lnNumType"), "countBy"), info.line_count);
        if (headers) if (auto r = inspect_headers(secs, info, result); !r) return r;
        if (!result.sections.push(info)) return budget;
    }
    return {};
}
} // namespace ox
