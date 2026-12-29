#include "Templates.hpp"

namespace ox::word {
namespace {
auto bookmark(const Xml& x, Text name) noexcept -> Expected<uint32_t> {
    uint32_t found = none;
    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (x[i].is("del") || x[i].is("moveFrom") || x[i].is("txbxContent")) { i = x[i].next - 1; continue; }
        if (!x[i].is("bookmarkStart") || !equal(x.w(i, "name"), name)) continue;
        if (found != none) return conflict;
        found = i;
    }
    if (found == none) return stale;
    return found;
}

auto regions_for(const MainStory& story, const WordMailMerge& spec, Vec<Repeat>& regions) noexcept -> Expected<void> {
    const auto& x = story.xml;
    uint32_t remaining = spec.max_blocks;
    for (const auto& r : spec.regions) {
        if (x.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto start = bookmark(x, r.start);
        if (!start) return std::unexpected(start.error());
        auto end = bookmark(x, r.end);
        if (!end) return std::unexpected(end.error());
        if (*start > *end) return conflict;
        auto a = x.ancestor(*start, "tr"), b = x.ancestor(*end, "tr");
        if (r.repeat == "paragraph_range" || (r.repeat == "auto" && a == none && b == none)) {
            a = x.ancestor(*start, "p");
            b = x.ancestor(*end, "p");
            if (a == none || b == none || x[a].parent != story.body || x[b].parent != story.body) return conflict;
        } else if (a == none || b == none || x[a].parent != x[b].parent || !x[x[a].parent].is("tbl")) {
            return conflict;
        }
        if (x.ancestor(a, "sdt") != none || x.ancestor(a, "ins") != none) return conflict;
        for (auto i = a; i <= b; i = x[i].next) {
            if (x[i].name != x[a].name || !word_ns(x[i].ns)) return conflict;
            if (!spec.preview) {
                if (spec.records.size() > remaining) return std::unexpected(InternalError::SecurityLimit);
                remaining -= static_cast<uint32_t>(spec.records.size());
            }
        }
        if (!regions.push({a, b, spec.records})) return budget;
    }
    return {};
}

Text merge_key(Text instruction) noexcept {
    constexpr Text ws = " \t\r\n";
    auto pos = instruction.find_first_not_of(ws);
    if (pos == Text::npos) return {};
    instruction.remove_prefix(pos);
    auto end = instruction.find_first_of(ws);
    if (end == Text::npos || !equal(instruction.substr(0, end), "MERGEFIELD")) return {};
    pos = instruction.find_first_not_of(ws, end);
    if (pos == Text::npos) return {};
    instruction.remove_prefix(pos);
    if (instruction.starts_with('"')) {
        auto quote = instruction.find('"', 1);
        return quote == Text::npos ? Text{} : instruction.substr(1, quote - 1);
    }
    return instruction.substr(0, instruction.find_first_of(" \t\r\n\\"));
}
} // namespace

// Retain field instructions and run boundaries. A complex field may share
// both its first and its last run with text that does not belong to it.
auto merge_field(TemplateOutput& edit, uint32_t& node, uint32_t end, WordRecord row, Text unmatched) noexcept
    -> Expected<void> {
    const auto& x = edit.x;
    if (x[node].field_depth || x.ancestor(node, "fldSimple") != none || x.ancestor(node, "del") != none ||
        x.ancestor(node, "moveFrom") != none || x.ancestor(node, "txbxContent") != none) return {};
    const bool simple = x[node].is("fldSimple");
    Writer instruction(x.doc.env);
    uint32_t finish = x[node].next, cache = node + 1;
    bool nested = false;
    if (simple) instruction << x.w(node, "instr");
    else {
        cache = none;
        for (; finish < end; ++finish) {
            const auto& e = x[finish];
            if (e.is("fldSimple")) nested = true;
            if (e.field_depth != 1) continue;
            if (e.is("fldChar")) {
                auto type = x.w(finish, "fldCharType");
                if (type == "end") break;
                if (type == "begin") nested = true;
                if (type == "separate") {
                    if (cache != none) nested = true;
                    cache = e.next;
                }
            }
            if (e.is("instrText") && cache == none) instruction << x.text(finish);
        }
    }
    if (!instruction.good()) return budget;
    Text key = merge_key(instruction.text());
    if (key.empty()) return {};
    if (nested || x.ancestor(node, "ins") != none || x.ancestor(node, "moveTo") != none ||
        x.ancestor(node, "sdt") != none || x.ancestor(node, "p") == none) return conflict;
    if (!simple && (finish == end || x.ancestor(finish, "p") != x.ancestor(node, "p") ||
                    !x[x[finish].parent].is("r") || !x[x[node].parent].is("r"))) return conflict;
    const Text* value = nullptr;
    for (const auto& f : row) if (equal(f.key, key)) { value = &f.value; break; }
    if (!value && unmatched == "keep") return {};
    const bool erase = !value && unmatched == "remove";
    const auto ns = x[node].ns;
    const auto display = value ? *value : Text{};
    bool written = false;
    for (auto i = node + 1; i < finish; ++i) {
        const auto& e = x[i];
        if (e.is("rPr")) { i = e.next - 1; continue; }
        if (e.is("r")) continue;
        if (e.is("instrText") || e.is("fldChar")) {
            if (simple || i >= cache) return conflict;
            continue;
        }
        if (i < cache || !x[e.parent].is("r")) return conflict;
        if (!e.is("t") && !e.is("tab") && !e.is("cr") && !e.is("br")) return conflict;
        if (e.is("br") && !x.w(i, "type").empty() && x.w(i, "type") != "textWrapping") return conflict;
    }
    if (erase) {
        if (simple) edit.remove(node);
        else {
            for (auto i = node; i <= finish; ++i) {
                if (x[i].is("rPr")) { i = x[i].next - 1; continue; }
                if (!x[i].is("r")) { edit.remove(i); i = x[i].next - 1; }
            }
        }
    } else {
        for (auto i = cache; i < finish; ++i) {
            if (x[i].is("rPr")) { i = x[i].next - 1; continue; }
            if (x[i].is("r")) continue;
            edit.remove(i);
            if (!written) emit_text(edit.out, ns, display);
            written = true;
        }
        if (!written && simple) {
            edit.remove(node);
            x.start(edit.out, node);
            if (!x[node].empty_tag()) edit.out << x.span(x[node].open, x[node].close);
            start_word(edit.out, ns, "r");
            edit.out << ">";
            emit_text(edit.out, ns, display);
            edit.out << "</w:r>";
            x.finish(edit.out, node);
        } else if (!written) {
            edit.replace(x[finish].begin, x[finish].begin);
            if (cache == none) {
                start_word(edit.out, ns, "fldChar");
                edit.out << " w:fldCharType=\"separate\"/>";
            }
            emit_text(edit.out, ns, display);
        }
    }
    ++edit.changes;
    node = simple ? finish - 1 : finish;
    return {};
}
} // namespace ox::word

namespace ox {
auto Document::merge_word_records(HybridTxEngine* writer, const WordMailMerge& spec) noexcept -> Expected<uint32_t> {
    using namespace word;
    if (spec.records.size() > spec.max_records) return std::unexpected(InternalError::SecurityLimit);
    if (!spec.preview && spec.regions.empty() && spec.records.size() > 1) return invalid;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    Vec<Repeat> regions(env.memory, Budget::staging);
    if (auto r = regions_for(story, spec, regions); !r) return std::unexpected(r.error());
    TemplateOutput edit(story.xml);
    if (auto r = expand(edit, regions, nullptr, &spec); !r) return std::unexpected(r.error());
    return edit.publish(*this, writer, story.uri);
}
} // namespace ox
