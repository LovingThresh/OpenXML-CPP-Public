#include "Templates.hpp"
#include <cstdio>

namespace ox::word {
void TemplateOutput::attribute(uint32_t i, Text key, Text value, Text second, Text extra) noexcept {
    replace(x[i].begin, x[i].open);
    out << "<" << x.tag(i);
    auto a = x[i].attr;
    bool found = false;
    const Text ns = x[i].is("p") ? word14 : x[i].ns;
    each_attribute(x, i, [&](Text name, Text raw) {
        const bool binding = name == "xmlns" || name.starts_with("xmlns:");
        const auto* attr = !binding && a < x[i].attr + x[i].count ? &x.attrs[a++] : nullptr;
        if (attr && attr->ns == ns && (attr->key == key || attr->key == second)) {
            found |= attr->key == key;
            out << " " << name << "=\"";
            out.escape_attr(attr->key == key ? value : extra);
            out << "\"";
        } else out << " " << raw;
    });
    if (!found) {
        // A default namespace does not qualify attributes.
        if (x.prefix(i).empty()) out << " xmlns:oxval=\"" << ns << "\" oxval:";
        else out << " " << x.prefix(i);
        out << key << "=\"";
        out.escape_attr(value);
        out << "\"";
    }
    out << (x[i].empty_tag() ? "/>" : ">");
}

auto TemplateOutput::publish(Document& doc, HybridTxEngine* writer, Text uri) noexcept -> Expected<uint32_t> {
    if (doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (overlap) return conflict;
    if (!changes) return 0;
    out << x.bytes.substr(pos);
    if (!out.good()) return budget;
    if (auto r = doc.write_xml(writer, uri, out.text(), doc.cancel); !r) return std::unexpected(r.error());
    return changes;
}

const Text* lookup(WordRecord row, Text key) noexcept {
    auto it = std::lower_bound(row.begin(), row.end(), key, [](auto& f, Text k) { return f.key < k; });
    return it != row.end() && it->key == key ? &it->value : nullptr;
}

namespace {
// One occurrence can occupy several w:t nodes. Only the leading piece emits
// the value, so the first run's formatting survives without moving markers.
struct Piece {
    Text key;
    uint32_t node, begin, end;
    bool leading;
    bool strip_only{};
};

auto plan(const Xml& x, const WordTemplateFill& spec, Vec<Piece>& pieces, Vec<Repeat>& regions) noexcept
    -> Expected<void> {
    auto find_table = [&](Text name) noexcept -> const WordTemplateTable* {
        for (const auto& t : spec.tables) {
            if (t.name == name) return &t;
        }
        return nullptr;
    };
    auto trim_ws = [](Text s) noexcept -> Text {
        auto a = s.find_first_not_of(" \t\r\n");
        if (a == Text::npos) return {};
        return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
    };
    auto is_truthy = [&](Text key) noexcept -> bool {
        const Text* v = lookup(spec.data, key);
        if (!v || v->empty()) return false;
        return !equal(*v, "false") && *v != "0";
    };
    auto emit_piece_span = [&](const Paragraph& p, uint32_t first_tok, std::size_t start, std::size_t end_pos,
                               Text key, bool strip_only) noexcept -> Expected<void> {
        auto ft = first_tok;
        while (ft < p.tokens.size() && p.tokens[ft].end <= start) ++ft;
        auto last = ft;
        bool unsafe = false;
        for (; last < p.tokens.size() && p.tokens[last].begin < end_pos; ++last) {
            const auto& token = p.tokens[last];
            unsafe |= token.locked || token.group != p.tokens[ft].group || !x[token.node].is("t");
        }
        if (unsafe) {
            if (spec.strict) return conflict;
            return {};
        }
        for (auto t = ft; t < last; ++t) {
            const auto& token = p.tokens[t];
            const uint32_t left = t == ft ? static_cast<uint32_t>(start) - token.begin : 0;
            const auto right = std::min(token.end, static_cast<uint32_t>(end_pos)) - token.begin;
            if (!pieces.push({key, token.node, left, right, t == ft, strip_only})) return budget;
        }
        return {};
    };

    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (x.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (x[i].is("txbxContent") || x[i].is("del") || x[i].is("moveFrom")) { i = x[i].next - 1; continue; }
        if (!x[i].is("p")) continue;
        Paragraph p(x, i);
        if (auto r = p.scan(); !r) return r;
        Text source = p.text();
        size_t pos = 0, first = 0;
        const bool protected_block = x.ancestor(i, "sdt") != none || x.ancestor(i, "ins") != none ||
            x.ancestor(i, "moveTo") != none;
        bool drop_para = false;
        while ((pos = source.find(spec.opening, pos)) != Text::npos) {
            const auto start = pos;
            pos += spec.opening.size();
            const auto end = source.find(spec.closing, pos);
            if (end == Text::npos) break;
            auto name = trim_ws(source.substr(pos, end - pos));
            pos = end + spec.closing.size();
            if (name.empty()) continue;
            while (first < p.tokens.size() && p.tokens[first].end <= start) ++first;
            auto last = first;
            bool unsafe = protected_block;
            for (; last < p.tokens.size() && p.tokens[last].begin < pos; ++last) {
                const auto& token = p.tokens[last];
                unsafe |= token.locked || token.group != p.tokens[first].group || !x[token.node].is("t");
            }
            if (unsafe) {
                if (spec.strict) return conflict;
                continue;
            }
            const auto row = x.ancestor(i, "tr");
            // Mustache section open: {{#table}} (repeating row) or {{#key}} (conditional paragraph/span).
            if (name.starts_with('#')) {
                const Text sec = trim_ws(name.substr(1));
                if (sec.empty()) continue;
                if (row != none) {
                    if (const auto* table = find_table(sec)) {
                        if (regions.size() && regions[regions.size() - 1].first == row) {
                            if (regions[regions.size() - 1].table != table->name) return conflict;
                            regions[regions.size() - 1].mustache = true;
                        } else if (!regions.push({row, row, table->rows, table->name, false, true})) return budget;
                        auto key = copy(x.arena, sec);
                        if (!key) return std::unexpected(key.error());
                        if (auto r = emit_piece_span(p, static_cast<uint32_t>(first), start, pos, *key, true); !r) return r;
                        continue;
                    }
                }
                // Scalar conditional section: find matching {{/sec}} in the same paragraph.
                Writer close_tag_w(x.doc.env);
                close_tag_w << spec.opening << "/" << sec << spec.closing;
                if (!close_tag_w.good()) return budget;
                const auto close_pos = source.find(close_tag_w.text(), pos);
                if (close_pos == Text::npos) continue;
                const auto close_end = close_pos + close_tag_w.text().size();
                const bool whole_para = trim_ws(source.substr(0, start)).empty() &&
                                        trim_ws(source.substr(close_end)).empty() &&
                                        row == none;
                const bool truthy = is_truthy(sec);
                if (!truthy) {
                    if (whole_para) {
                        if (!regions.push({i, i, {}, {}, false, true})) return budget;
                        drop_para = true;
                        break;
                    }
                    auto key = copy(x.arena, sec);
                    if (!key) return std::unexpected(key.error());
                    if (auto r = emit_piece_span(p, static_cast<uint32_t>(first), start, close_end, *key, true); !r) return r;
                    pos = close_end;
                    continue;
                } else {
                    auto key = copy(x.arena, sec);
                    if (!key) return std::unexpected(key.error());
                    if (auto r = emit_piece_span(p, static_cast<uint32_t>(first), start, pos, *key, true); !r) return r;
                    if (auto r = emit_piece_span(p, static_cast<uint32_t>(first), close_pos, close_end, *key, true); !r) return r;
                    pos = close_end;
                    continue;
                }
            }
            // Mustache section close: {{/table}} inside repeating table row.
            if (name.starts_with('/')) {
                const Text sec = trim_ws(name.substr(1));
                if (row != none && find_table(sec)) {
                    auto key = copy(x.arena, sec);
                    if (!key) return std::unexpected(key.error());
                    if (auto r = emit_piece_span(p, static_cast<uint32_t>(first), start, pos, *key, true); !r) return r;
                    continue;
                }
            }
            auto dot = name.find('.');
            if (row != none && dot != Text::npos) for (auto& table : spec.tables) {
                if (table.name != name.substr(0, dot)) continue;
                if (regions.size() && regions[regions.size() - 1].first == row) {
                    if (regions[regions.size() - 1].table != table.name) return conflict;
                } else if (!regions.push({row, row, table.rows, table.name})) return budget;
            }
            auto key = copy(x.arena, name);
            if (!key) return std::unexpected(key.error());
            for (auto t = first; t < last; ++t) {
                const auto& token = p.tokens[t];
                const uint32_t left = t == first ? static_cast<uint32_t>(start) - token.begin : 0;
                const auto right = std::min(token.end, static_cast<uint32_t>(pos)) - token.begin;
                if (!pieces.push({*key, token.node, left, right, t == first, false})) return budget;
            }
        }
        (void)drop_para;
        i = x[i].next - 1;
    }
    return {};
}

auto evaluate_pieces(const Xml& x, const WordTemplateFill& spec, const Repeat* region,
                     WordRecord row, std::span<const Piece> pieces, Writer& value,
                     uint32_t& delta) noexcept -> Expected<bool> {
    const auto node = pieces.front().node;
    Text original = x.text(node);
    uint32_t cursor = 0;
    bool touched = false;
    delta = 0;
    for (auto& p : pieces) {
        const Text blank;
        const Text* replacement = nullptr;
        if (p.strip_only) replacement = &blank;
        else if (region && region->blank) replacement = &blank;
        else if (region && p.key.starts_with(region->table) && p.key.substr(region->table.size()).starts_with('.'))
            replacement = lookup(row, p.key.substr(region->table.size() + 1));
        else if (region && region->mustache)
            replacement = lookup(row, p.key);
        if (!replacement) replacement = lookup(spec.data, p.key);
        if (!replacement) {
            if (spec.strict) return conflict;
            continue;
        }
        touched = true;
        value << original.substr(cursor, p.begin - cursor);
        if (p.leading) {
            value << *replacement;
            ++delta;
        }
        cursor = p.end;
    }
    if (touched) {
        value << original.substr(cursor);
        if (!value.good()) return budget;
    }
    return touched;
}

auto substitute(TemplateOutput& edit, const WordTemplateFill& spec, const Repeat* region,
                WordRecord row, std::span<const Piece> pieces, uint32_t simple_run = none) noexcept -> Expected<void> {
    const auto node = pieces.front().node;
    Writer value(edit.x.doc.env);
    value.reserve(edit.x.text(node).size());
    uint32_t delta = 0;
    auto touched = evaluate_pieces(edit.x, spec, region, row, pieces, value, delta);
    if (!touched) return std::unexpected(touched.error());
    if (*touched) {
        edit.changes += delta;
        if (simple_run != none && !value.size()) {
            edit.remove(simple_run);
        } else {
            edit.remove(node);
            emit_text(edit.out, edit.x[node].ns, value.text(), false, edit.x.root_binds_w);
        }
    }
    return {};
}

// The first instance retains the original identities. Subsequent instances
// use document-wide counters and a per-copy pairing map for bookmark ends.
struct Ids {
    uint32_t bookmark{}, control{};
    FlatMap<Text, bool> names;
    explicit Ids(const Xml& x) noexcept : names(x.doc.env.memory, Budget::staging) {}
    auto scan(const Xml& x) noexcept -> Expected<void> {
        for (uint32_t i = 1; i < x.nodes.size(); ++i) {
            uint32_t n;
            if (x[i].is("bookmarkStart")) {
                if (!number(x.w(i, "id"), n)) return conflict;
                bookmark = std::max(bookmark, n);
                if (!names.insert(x.w(i, "name"), true)) return budget;
            }
            if (x[i].is("sdtPr") && number(x.w(x.child(i, "id")), n)) control = std::max(control, n);
        }
        return {};
    }

    auto clone(TemplateOutput& edit, uint32_t i, FlatMap<uint32_t, uint32_t>& marks,
               bool mint_para_id = true) noexcept -> Expected<void> {
        const auto& x = edit.x;
        char buf[24];
        if (x[i].is("p")) {
            auto entry = x.ids.first(x[i].begin, x[i].open);
            if (!(entry && entry->native) && !mint_para_id) return {};
            auto fresh = x.new_id();
            if (!fresh) return std::unexpected(fresh.error());
            if (entry && entry->native) edit.attribute(i, "paraId", *fresh);
            else {
                auto pos = x[i].open - (x[i].empty_tag() ? 2 : 1);
                edit.replace(pos, pos);
                if (auto r = x.id_attribute(edit.out, *fresh); !r) return r;
            }
        } else if (x[i].is("bookmarkStart") || x[i].is("bookmarkEnd")) {
            uint32_t id;
            if (!number(x.w(i, "id"), id)) return conflict;
            if (x[i].is("bookmarkStart")) {
                const Text original = x.w(i, "name");
                if (original.empty()) return conflict;
                for (;;) {
                    if (bookmark >= INT32_MAX) return conflict;
                    std::snprintf(buf, sizeof(buf), "%u", ++bookmark);
                    Writer name(x.doc.env);
                    name << original << "_" << buf;
                    if (!name.good()) return budget;
                    if (names.find(name.text())) continue;
                    auto added = marks.insert(id, bookmark);
                    if (!added) return budget;
                    if (!*added) return conflict;
                    edit.attribute(i, "id", buf, "name", name.text());
                    break;
                }
            } else {
                auto pair = marks.find(id);
                if (!pair) return conflict;
                std::snprintf(buf, sizeof(buf), "%u", *pair);
                edit.attribute(i, "id", buf);
            }
        } else if (x[i].is("id") && x[x[i].parent].is("sdtPr")) {
            if (control >= INT32_MAX) return conflict;
            std::snprintf(buf, sizeof(buf), "%u", ++control);
            edit.attribute(i, "val", buf);
        } else if (x[i].is("commentRangeStart") || x[i].is("commentRangeEnd") || x[i].is("commentReference")) {
            edit.remove(i);
        } else if (x[i].is("drawing") || x[i].is("pict") || x[i].is("object") ||
                   x[i].is("footnoteReference") || x[i].is("endnoteReference")) return conflict;
        return {};
    }
};
} // namespace

auto expand(TemplateOutput& edit, Vec<Repeat>& regions, const WordTemplateFill* fill,
            const WordMailMerge* merge) noexcept -> Expected<void> {
    const auto& x = edit.x;
    Vec<Piece> slots(x.doc.env.memory, Budget::staging);
    if (fill) if (auto r = plan(x, *fill, slots, regions); !r) return r;
    if (regions.size() > 1) std::sort(regions.data(), regions.data() + regions.size(),
        [](const Repeat& a, const Repeat& b) { return a.first < b.first; });
    Ids ids(x);
    if (regions.size()) if (auto r = ids.scan(x); !r) return r;
    FlatMap<uint32_t, bool> checked_tables(x.doc.env.memory, Budget::staging);
    uint32_t next = 1;
    for (size_t j = 0; j < regions.size(); ++j) {
        auto& region = regions[j];
        if (region.first < next || region.last < region.first) return conflict;
        next = x[region.last].next;
        if (!independent(x, region.first, next)) return conflict;
        for (auto i = region.first; i < next; ++i) if (x[i].is("sectPr")) return conflict;
        if (region.rows.empty() && x[region.first].is("tr") && !(merge && (merge->keep_empty || merge->preview))) {
            // If every row is a template, keep a single blank row to avoid an empty table.
            auto table = x[region.first].parent;
            auto first = checked_tables.insert(table, true);
            if (!first) return budget;
            if (!*first) continue;
            bool survivor = false;
            size_t k = j;
            for (auto i = table + 1; i < x[table].next; i = x[i].next) {
                if (!x[i].is("tr")) continue;
                while (k < regions.size() && regions[k].last < i) ++k;
                if (k == regions.size() || regions[k].first > i || !regions[k].rows.empty()) {
                    survivor = true;
                    break;
                }
            }
            if (!survivor) {
                if (merge) return conflict;
                region.blank = true;
            }
        }
    }
    bool doc_has_native_ids = false;
    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (!x[i].is("p")) continue;
        auto entry = x.ids.first(x[i].begin, x[i].open);
        if (entry && entry->native) { doc_has_native_ids = true; break; }
    }
    auto copies = [&](const Repeat& r) {
        if (r.blank || (merge && (merge->preview || (r.rows.empty() && merge->keep_empty)))) return std::size_t{1};
        return r.rows.size();
    };
    Writer removed(x.doc.env);
    for (size_t j = 0; j < regions.size(); ++j) {
        const auto& region = regions[j];
        if (copies(region)) continue;
        if (region.mustache && !doc_has_native_ids) continue;
        if (auto r = x.collect_retired(region.first, x[region.last].next, removed); !r) return r;
    }
    if (auto r = write_retired(x.doc, x.bytes, removed.text(), edit.out, edit.pos); !r) return r;
    auto render = [&](uint32_t first, uint32_t end, const Repeat* region, WordRecord row, bool clone)
        -> Expected<void> {
        FlatMap<uint32_t, uint32_t> marks(x.doc.env.memory, Budget::staging);
        auto pieces = std::span<const Piece>(slots.data(), slots.size());
        auto it = std::lower_bound(pieces.begin(), pieces.end(), first, [](const Piece& p, uint32_t n) {
            return p.node < n;
        });
        const bool mint_pid = !region || !region->mustache || doc_has_native_ids;
        for (auto i = first; i < end; ++i) {
            if (x.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
            if (clone) if (auto r = ids.clone(edit, i, marks, mint_pid); !r) return r;
            if (fill && it != pieces.end() && it->node == i) {
                auto begin = it;
                do { ++it; } while (it != pieces.end() && it->node == i);
                const auto run = i > first && x[i - 1].is("r") && x[i].is("t") &&
                                 x[i].next == x[i - 1].next ? i - 1 : none;
                if (auto r = substitute(edit, *fill, region, row, {begin, it}, run); !r) return r;
            }
            if (merge && (x[i].is("fldSimple") || (x[i].is("fldChar") && x.w(i, "fldCharType") == "begin"))) {
                if (auto r = merge_field(edit, i, end, row, merge->unmatched); !r) return r;
            }
            if (!edit.out.good()) return budget;
            if (edit.overlap) return conflict;
        }
        return {};
    };
    const auto global = merge && !merge->records.empty() ? merge->records.front() : WordRecord{};
    next = 1;
    uint32_t structural = 0;
    for (size_t j = 0; j < regions.size(); ++j) {
        const auto& r = regions[j];
        if (auto res = render(next, r.first, nullptr, global, false); !res) return res;
        next = x[r.last].next;
        const uint32_t begin = x[r.first].begin, end = x[r.last].end;
        edit.replace(begin, begin);
        auto count = copies(r);
        if (count != 1) ++structural;
        for (size_t n = 0; n < count; ++n) {
            edit.pos = begin;
            const auto row = r.rows.empty() ? WordRecord{} : r.rows[n];
            if (auto res = render(r.first, next, &r, row, n != 0); !res) return res;
            edit.replace(end, end);
        }
        edit.pos = end;
    }
    if (auto r = render(next, static_cast<uint32_t>(x.nodes.size()), nullptr, global, false); !r) return r;
    if (fill && fill->strict && edit.changes != fill->expected) return conflict;
    if (!edit.changes) edit.changes = structural;
    return {};
}
} // namespace ox::word

namespace ox {
auto Document::fill_word_template(HybridTxEngine* writer, const WordTemplateFill& spec) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    TemplateOutput edit(story.xml);
    Vec<Repeat> regions(env.memory, Budget::staging);
    if (auto r = expand(edit, regions, &spec, nullptr); !r) return std::unexpected(r.error());
    return edit.publish(*this, writer, story.uri);
}
} // namespace ox
