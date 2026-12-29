#include "BookmarkReferences.hpp"
#include <algorithm>

namespace ox::word {
namespace {
struct Range {
    uint32_t start{}, end{none}, first{none}, last{none}, first_run{none};
    WordBookmark info;
    bool safe{};
};

auto ranges(const Xml& x, Text scope, Vec<Range>& out) noexcept -> Expected<void> {
    uint32_t ordinal = 0, pos = 0;
    Text id;
    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        auto& e = x[i];
        if (e.is("txbxContent") || e.is("del") || e.is("moveFrom") || e.is("pPr") || e.is("rPr")) {
            i = e.next - 1;
            continue;
        }
        if (e.is("p")) {
            pos = 0;
            auto key = x.block_id(i, ordinal);
            if (!key) return std::unexpected(key.error());
            id = *key;
            if (x[e.parent].is("body")) ++ordinal;
        } else if (e.is("t")) pos += e.length;
        else if (e.is("tab") || e.is("br") || e.is("cr")) ++pos;
        else if (e.is("bookmarkStart")) {
            Range r{};
            r.start = i;
            r.first = x.ancestor(i, "p");
            auto& b = r.info;
            b.name = x.w(i, "name");
            b.id = x.w(i, "id");
            b.scope = scope;
            b.start_block = id;
            b.start_offset = pos;
            b.hidden = b.name.starts_with('_');
            b.inside_field = e.field_depth || x.ancestor(i, "fldSimple") != none;
            b.column = !x.w(i,"colFirst").empty() || !x.w(i,"colLast").empty();
            if (b.id.empty() || b.name.empty()) return bad_xml;
            for (size_t j = 0; j < out.size(); ++j) if (out[j].info.id == b.id) return conflict;
            if (!out.push(r)) return budget;
        } else if (e.is("bookmarkEnd")) {
            for (auto j = out.size(); j > 0; --j) {
                auto& r = out[j-1];
                auto& b = r.info;
                if (b.id != x.w(i,"id")) continue;
                if (r.end != none) return conflict;
                r.end = i;
                r.last = x.ancestor(i, "p");
                b.end_block = id;
                b.end_offset = pos;
                b.spans_blocks = r.first != r.last;
                b.spans_cells = x.ancestor(r.start,"tc") != x.ancestor(i,"tc");
                b.balanced = x[r.start].field_depth == e.field_depth;
                break;
            }
        }
    }
    for (size_t j = 0; j < out.size(); ++j) {
        if (x.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto& r = out[j];
        auto& b = r.info;
        if (r.end == none) { b.blocked_by = "missing_end"; continue; }
        Writer text(x.doc.env);
        r.safe = r.first != none && !b.spans_blocks && x[r.start].parent == x[r.end].parent &&
                 (x[r.start].parent == r.first || x[x[r.start].parent].is("fldSimple"));
        for (auto i = r.start + 1; i < r.end; ++i) {
            if (x[i].is("rPr") || x[i].is("pPr") || x[i].is("del") || x[i].is("txbxContent")) {
                if (!x[i].is("rPr")) r.safe = false;
                i = x[i].next - 1;
            } else if (x[i].is("r")) {
                if (r.first_run == none) r.first_run = i;
                if (x[i].parent != x[r.start].parent) r.safe = false;
            } else if (x[i].is("t")) text << x.text(i);
            else if (x[i].is("tab")) text << "\t";
            else if (x[i].is("cr") || (x[i].is("br") && x.w(i, "type").empty())) text << "\n";
            else r.safe = false;
        }
        if (!text.good()) return budget;
        auto value = copy(x.arena, text.text());
        if (!value) return std::unexpected(value.error());
        b.text = *value;
        if (b.spans_cells) b.blocked_by = "spans_cells";
        else if (b.spans_blocks) b.blocked_by = "spans_blocks";
        else if (!r.safe || !b.balanced) b.blocked_by = "protected_range";
        else if (b.inside_field) b.blocked_by = "inside_field";
        else if (b.column) b.blocked_by = "column_range";
        else if (b.hidden) b.blocked_by = "internal";
        else if (scope != "body") b.blocked_by = "story";
        else for (size_t k = 0; k < out.size(); ++k)
            if (j != k && equal(b.name, out[k].info.name)) b.blocked_by = "duplicate_name";
    }
    return {};
}
} // namespace
} // namespace ox::word

namespace ox {
auto Document::list_word_bookmarks(Text scope, WordBookmarks& result) const noexcept -> Expected<void> {
    using namespace word;
    auto main = main_part(*this, result.arena);
    if (!main) return std::unexpected(main.error());
    auto collect = [&](Text uri, Text story) -> Expected<void> {
        auto data = part(uri, cancel);
        if (!data) return std::unexpected(data.error());
        Xml x(*this, result.arena);
        if (auto r = x.parse(data->text()); !r) return r;
        if (!word_ns(x[0].ns)) return invalid;
        Vec<Range> marks(env.memory, Budget::staging);
        if (auto r = ranges(x, story, marks); !r) return r;
        for (size_t i = 0; i < marks.size(); ++i)
            if (!result.items.push(marks[i].info)) return budget;
        return {};
    };
    const bool all = scope == "all" || scope.empty();
    if (all || scope == "body") {
        if (auto r = collect(*main, "body"); !r) return r;
        if (!all) return {};
    }
    if (!all && scope != "header" && scope != "footer" && scope != "footnote" &&
        scope != "endnote" && scope != "comment") return invalid;
    Text dir, path;
    if (auto r = word_dir_and_rels_uri(result.arena, *main, dir, path); !r) return r;
    auto bytes = part(path, cancel);
    if (!bytes) {
        if (bytes.error() == InternalError::Stale) return {};
        return std::unexpected(bytes.error());
    }
    Xml links(*this, result.arena);
    if (auto r = links.parse(bytes->text()); !r) return r;
    Vec<Text> seen(env.memory, Budget::staging);
    for (uint32_t i = 1; i < links[0].next; i = links[i].next) {
        if (links[i].ns != rels || links[i].name != "Relationship" || links.attr(i,"TargetMode",{}) == "External") continue;
        Text type = links.attr(i,"Type",{});
        auto sep = type.rfind('/');
        if (sep == Text::npos || (type.substr(0,sep) != office && type.substr(0,sep) != strict_office)) continue;
        auto kind = type.substr(sep+1);
        if (kind.ends_with('s')) kind.remove_suffix(1);
        if (kind != "header" && kind != "footer" && kind != "footnote" && kind != "endnote" && kind != "comment") continue;
        if (!all && kind != scope) continue;
        auto uri = resolve_relative_uri(result.arena, dir, links.attr(i,"Target",{}));
        if (!uri) return std::unexpected(uri.error());
        bool duplicate = false;
        for (size_t j = 0; j < seen.size(); ++j) duplicate |= seen[j] == *uri;
        if (duplicate) continue;
        if (!seen.push(*uri)) return budget;
        if (auto r = collect(*uri, kind); !r) return r;
    }
    return {};
}

auto Document::replace_word_bookmark(HybridTxEngine* writer, const WordBookmarkEdit& opt) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;
    Vec<Range> marks(env.memory, Budget::staging);
    if (auto r = ranges(x, "body", marks); !r) return std::unexpected(r.error());
    const Range* match = nullptr;
    for (size_t i = 0; i < marks.size(); ++i) {
        auto name = marks[i].info.name;
        if (opt.match_case ? name != opt.name : !equal(name, opt.name)) continue;
        if (match && !opt.duplicate) return conflict;
        if (!match) match = &marks[i];
    }
    if (!match) return stale;
    const auto& b = match->info;
    const bool rename_only = !opt.new_name.empty() && opt.keep_text;
    if (rename_only) {
        if (!b.balanced || (b.hidden && !opt.internal)) return conflict;
    } else {
        if (!match->safe || !b.balanced || (b.hidden && !opt.internal) ||
            (b.column && !opt.column) || (b.inside_field && !opt.inside_field)) return conflict;
    }
    if (!opt.new_name.empty() && !opt.duplicate) {
        for (size_t i = 0; i < marks.size(); ++i) {
            if (&marks[i] == match) continue;
            if (equal(marks[i].info.name, opt.new_name)) return conflict;
        }
    }

    Vec<BookmarkPatch> patches(env.memory, Budget::staging);
    uint32_t total = 1;
    if (opt.update_references && !opt.new_name.empty()) {
        auto refs = plan_bookmark_references(x, b.name, opt.new_name, patches);
        if (!refs) return std::unexpected(refs.error());
        total += *refs;
    }

    const auto& start = x[match->start];
    if (!opt.new_name.empty()) {
        auto a = start.attr;
        Text name_attr;
        each_attribute(x, match->start, [&](Text name, Text raw) {
            if (name == "xmlns" || name.starts_with("xmlns:") || a >= start.attr + start.count) return;
            const auto& attr = x.attrs[a++];
            if (attr.ns == start.ns && attr.key == "name") name_attr = raw;
        });
        if (name_attr.empty()) return conflict;
        if (!patches.push(BookmarkPatch::attribute(x.bytes, name_attr, {}, opt.new_name, {}))) return budget;
    }
    if (!rename_only && !patches.push({BookmarkPatch::Kind::Content, start.end, x[match->end].begin}))
        return budget;

    // Validate the whole plan against the immutable story before emitting any XML.
    std::sort(patches.data(), patches.data() + patches.size(),
              [](const auto& a, const auto& b) { return a.begin < b.begin; });
    size_t cursor = 0;
    for (size_t i = 0; i < patches.size(); ++i) {
        const auto& patch = patches[i];
        if (patch.begin < cursor || patch.end < patch.begin || patch.end > x.bytes.size()) return conflict;
        cursor = patch.end;
    }

    Writer out(env);
    size_t capacity = x.bytes.size();
    if (opt.new_name.size() > b.name.size()) {
        const auto extra = opt.new_name.size() - b.name.size();
        if (extra > (SIZE_MAX - capacity) / total) return budget;
        capacity += extra * total;
    }
    out.reserve(capacity);
    cursor = 0;
    for (size_t i = 0; i < patches.size(); ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        const auto& patch = patches[i];
        out << x.bytes.substr(cursor, patch.begin - cursor);
        if (patch.kind != BookmarkPatch::Kind::Content) {
            patch.write(out);
        } else if (!opt.text.empty()) {
            const auto run = match->first_run;
            if (opt.keep_format && run != none) {
                x.start(out, run);
                if (auto props = x.child(run, "rPr"); props != none) out << x.raw(props);
            } else { start_word(out, x[0].ns, "r"); out << ">"; }
            emit_text(out, x[0].ns, opt.text);
            if (opt.keep_format && run != none) x.finish(out, run);
            else out << "</w:r>";
        }
        cursor = patch.end;
        if (!out.good()) return budget;
    }
    out << x.bytes.substr(cursor);
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, story.uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return total;
}
} // namespace ox
