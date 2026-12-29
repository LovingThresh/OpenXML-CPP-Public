#include "WordXml.hpp"

namespace ox::word {
namespace {
auto read_runs(const Paragraph& p, const Xml& links, WordTextResult& result, bool tokens) noexcept -> Expected<void> {
    const auto& x = p.xml;
    std::size_t j = 0;
    while (j < p.tokens.size()) {
        auto run = p.tokens[j].run;
        auto base = x.child(run, "rPr");
        auto value = [&](Text key) { return x.w(x.child(base, key)); };
        auto on = [&](Text key) {
            auto val = value(key);
            return x.child(base, key) != none && val != "0" && val != "false" && val != "off";
        };
        WordTextRun r{};
        r.bold = on("b");
        r.italic = on("i");
        r.strike = on("strike");
        r.hidden = on("vanish");
        r.font = x.w(x.child(base, "rFonts"), "ascii");
        r.east_asia = x.w(x.child(base, "rFonts"), "eastAsia");
        r.color = value("color");
        r.style = value("rStyle");
        r.underline = value("u");
        r.highlight = value("highlight");
        number(value("sz"), r.half_points);
        if (auto link = x.ancestor(run, "hyperlink"); link != none) {
            r.anchor = x.w(link, "anchor");
            r.relationship = x.attr(link, "id", x[link].ns == strict ? strict_office : office);
            for (uint32_t i = 1; !r.relationship.empty() && i < links.nodes.size(); i = links[i].next)
                if (links[i].ns == rels && links[i].name == "Relationship" &&
                    links.attr(i, "Id", {}) == r.relationship && links.attr(i, "Type", {}).ends_with("/hyperlink"))
                    r.url = links.attr(i, "Target", {});
        }
        const auto begin = p.tokens[j].begin;
        r.first = static_cast<uint32_t>(result.tokens.size());
        while (j < p.tokens.size() && p.tokens[j].run == run) {
            auto& t = p.tokens[j++];
            if (!tokens) continue;
            const auto& n = x[t.node];
            const Text kind = n.is("t") ? "text" : n.is("tab") ? "tab" : "break";
            if (!result.tokens.push({kind, result.lines[result.lines.size()-1].text.substr(t.begin, t.end-t.begin)}))
                return budget;
            ++r.count;
        }
        r.text = result.lines[result.lines.size()-1].text.substr(begin, p.tokens[j-1].end - begin);
        if (!result.runs.push(r)) return budget;
    }
    return {};
}

auto read_story(const Document& doc, Text uri, Text story, const Xml& links,
                const WordTextQuery& q, WordTextResult& result) noexcept -> Expected<void> {
    auto blob = doc.part(uri, doc.cancel);
    if (!blob) return std::unexpected(blob.error());
    Xml x(doc, result.arena);
    if (auto r = x.parse(blob->text()); !r) return r;
    if (!word_ns(x[0].ns) || (story == "body" && !x[0].is("document"))) return invalid;
    uint32_t selected = none;
    if (!q.block.empty()) {
        auto p = x.paragraph(q.block);
        if (!p) return std::unexpected(p.error());
        selected = *p;
    }
    uint32_t ordinal = 0;
    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (x[i].is("txbxContent") || x[i].is("del") || x[i].is("moveFrom")) { i = x[i].next - 1; continue; }
        if (!x[i].is("p")) continue;
        uint32_t pos = ordinal;
        if (x[x[i].parent].is("body")) ++ordinal;
        if (selected != none && i != selected) continue;
        Paragraph p(x, i);
        if (auto r = p.scan(); !r) return r;
        if (p.text().empty() && selected == none) continue;
        if (result.total++ < q.offset || result.lines.size() >= q.limit) continue;
        auto block = x.block_id(i, pos);
        auto uid = x.stable_uid(i);
        auto value = copy(result.arena, p.text());
        auto hash = p.hash();
        auto fingerprint = copy(result.arena, Text(hash.data(), hash.size()));
        if (!block || !uid || !value || !fingerprint) return budget;
        auto style = x.w(x.child(x.child(i, "pPr"), "pStyle"));
        if (!result.lines.push({*block, *value, story, uri, style, *fingerprint, *uid})) return budget;
        if (q.runs) return read_runs(p, links, result, q.tokens);
    }
    if (selected != none && !result.total) return stale;
    return {};
}
} // namespace
} // namespace ox::word

namespace ox {
auto Document::inspect_word_text(const WordTextQuery& q, WordTextResult& result) const noexcept -> Expected<void> {
    using namespace word;
    if ((q.runs && q.block.empty()) || (!q.runs && q.tokens) ||
        (!q.block.empty() && !q.story.empty() && q.story != "body")) return invalid;
    auto uri = main_part(*this, result.arena);
    if (!uri) return std::unexpected(uri.error());
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(result.arena, *uri, dir, path); !r) return r;
    Xml links(*this, result.arena);
    auto rel = part(path, cancel);
    if (rel) {
        if (auto r = links.parse(rel->text()); !r) return r;
    } else if (rel.error() != InternalError::Stale) return std::unexpected(rel.error());
    const bool all = q.story.empty() || q.story == "all";
    bool known = all || q.story == "body";
    if (known) {
        if (auto r = read_story(*this, *uri, "body", links, q, result); !r) return r;
        if (!q.block.empty()) return {};
    }
    for (Text name : {"header", "footer", "footnote", "endnote", "comment"}) {
        if (!all && q.story != name) continue;
        known = true;
        for (uint32_t i = 1; i < links.nodes.size(); i = links[i].next) {
            if (links[i].ns != rels || links[i].name != "Relationship" || links.attr(i, "TargetMode", {}) == "External")
                continue;
            Text type = links.attr(i, "Type", {});
            const auto sep = type.rfind('/');
            if (sep == Text::npos || (type.substr(0, sep) != office && type.substr(0, sep) != strict_office)) continue;
            auto family = type.substr(sep + 1);
            if (family.ends_with('s')) family.remove_suffix(1);
            if (family != name) continue;
            auto target = resolve_relative_uri(result.arena, dir, links.attr(i, "Target", {}));
            if (!target) return std::unexpected(target.error());
            if (auto r = read_story(*this, *target, name, links, q, result); !r) return r;
        }
    }
    if (!known) return invalid;
    return {};
}
} // namespace ox
