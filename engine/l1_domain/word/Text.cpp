#include "TextFormatting.hpp"
#include <cstdio>

namespace ox::word {
namespace {
using Edit = WordTextEdit;
using Kind = Edit::Kind;

struct Match { uint32_t begin, end; };

auto add_runs(Writer& out, const Xml& x, Revisions& rev, const Edit& edit,
              std::span<const WordRun> runs, bool inherited_w = false) noexcept -> Expected<void> {
    if (runs.empty()) return {};
    if (edit.track) rev.start(out, x[0].ns, "ins", edit.author);
    if (auto r = emit_runs(out, x, runs, inherited_w && !edit.track); !r) return r;
    if (edit.track) out << "</w:ins>";
    return {};
}

uint32_t utf8_codepoint_count(Text s) noexcept {
    uint32_t n = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0u) != 0x80u) ++n;
    }
    return n;
}

std::size_t utf8_byte_offset_of_cp(Text s, uint32_t cp_index) noexcept {
    uint32_t n = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0u) != 0x80u) {
            if (n == cp_index) return i;
            ++n;
        }
    }
    return s.size();
}

Text run_rpr_raw(const Xml& x, uint32_t run) noexcept {
    const auto rp = x.child(run, "rPr");
    return rp != none ? x.raw(rp) : Text{};
}

// A selected text node may hold several non-overlapping matches. Rebuild it
// once so a replacement is never searched again or emitted in a later run.
// When a match crosses runs with differing <w:rPr>, distribute the replacement
// across the matched token spans by UTF-8 codepoint count so inner formatting
// (e.g. bold middle span) survives. Identical-<w:rPr> cross-run matches retain
// the existing first-token replacement behavior.
auto replace_tokens(Writer& out, const Paragraph& p, std::span<const Match> hits, Text replacement,
                    uint32_t& cursor) noexcept -> Expected<void> {
    const auto& x = p.xml;
    const uint32_t rep_cp = utf8_codepoint_count(replacement);
    // Both passes enumerate the same nonempty token/hit intersections
    // in document order. A token may contain the end and start of two hits.
    Vec<Text> assigned(x.doc.env.memory, Budget::staging);
    if (!assigned.reserve(hits.size())) return budget;
    std::size_t first = 0;
    for (const auto& hit : hits) {
        while (first < p.tokens.size() && p.tokens[first].end <= hit.begin) ++first;
        if (first == p.tokens.size()) return conflict;
        std::size_t last = first;
        bool different = false, whole = false;
        while (last < p.tokens.size() && p.tokens[last].begin < hit.end) {
            const auto& t = p.tokens[last++];
            if (t.begin == t.end) continue;
            whole |= t.begin >= hit.begin && t.end <= hit.end;
            if (!different && t.run != p.tokens[first].run)
                different = run_rpr_raw(x, t.run) != run_rpr_raw(x, p.tokens[first].run);
        }
        const bool split = different && whole &&
            rep_cp == utf8_codepoint_count(p.text().substr(hit.begin, hit.end - hit.begin));
        Text remaining = replacement;
        for (auto j = first; j < last; ++j) {
            const auto& t = p.tokens[j];
            if (t.begin == t.end) continue;
            auto n = remaining.size();
            if (split && t.end < hit.end) {
                const auto begin = std::max(hit.begin, t.begin);
                n = utf8_byte_offset_of_cp(remaining, utf8_codepoint_count(p.text().substr(begin, t.end - begin)));
            }
            if (!assigned.push(remaining.substr(0, n))) return budget;
            remaining.remove_prefix(n);
        }
    }

    std::size_t piece = 0;
    std::size_t h = 0;
    for (std::size_t j = 0; j < p.tokens.size() && h < hits.size(); ++j) {
        const auto& t = p.tokens[j];
        if (t.end <= hits[h].begin || t.begin == t.end) continue;
        const auto& n = x[t.node];
        Writer value(x.doc.env);
        uint32_t at = t.begin;
        while (h < hits.size() && hits[h].begin < t.end) {
            if (piece == assigned.size()) return conflict;
            const auto rep_piece = assigned[piece++];
            if (hits[h].begin >= t.begin)
                value << p.text().substr(at, hits[h].begin - at) << rep_piece;
            else
                value << rep_piece;
            at = std::min(hits[h].end, t.end);
            if (hits[h].end > t.end) break;
            ++h;
        }
        value << p.text().substr(at, t.end - at);
        if (!value.good()) return budget;
        out << x.span(cursor, n.begin);
        const auto v = value.text();
        if (n.is("t") && v.find_first_of("\t\r\n") == Text::npos) {
            auto space = x.attr(t.node, "space", "http://www.w3.org/XML/1998/namespace");
            if (preserve_space(v) && space.empty()) out << x.span(n.begin, n.open - 1) << " xml:space=\"preserve\">";
            else if (preserve_space(v) && space != "preserve") {
                emit_text(out, n.ns, v);
                cursor = n.end;
                continue;
            } else x.start(out, t.node);
            out.escape(v);
            x.finish(out, t.node);
        } else emit_text(out, n.ns, v);
        cursor = n.end;
        if (!out.good()) return budget;
    }
    return {};
}

// Consume each run once. A zero-width unformatted interval can still own
// non-text children, e.g. a footnote reference after the last selected byte.
// A protected boundary never enters a hit.
struct RunCursor {
    const Paragraph& p;
    std::span<const Token> tokens;
    const Xml& x = p.xml;
    uint32_t run = tokens.front().run, props = x.child(run, "rPr");
    uint32_t child = run + 1, at = tokens.front().begin;
    std::size_t k{};

    auto emit(Writer& out, uint32_t to, const WordRunFormat* format = nullptr,
              bool deleted = false) noexcept -> Expected<void> {
        Writer body(x.doc.env);
        while (child < x[run].next) {
            if (at == to && (format || deleted)) break;
            auto i = child;
            if (i != props) {
                if (k == tokens.size() || tokens[k].node != i) {
                    body << x.raw(i);
                } else {
                    const auto& t = tokens[k];
                    if (t.begin == t.end) body << x.raw(i);
                    else {
                        if (at == to) break;
                        const auto end = std::min(t.end, to);
                        if (!deleted && at == t.begin && end == t.end) body << x.raw(i);
                        else emit_text(body, x[i].ns, p.text().substr(at, end - at), deleted);
                        at = end;
                        if (end < t.end) break;
                    }
                    ++k;
                }
            }
            child = x[i].next;
        }
        if (at != to) return conflict;
        if (!body.good()) return budget;
        if (body.text().empty()) return {};
        x.start(out, run);
        if (format) {
            if (auto r = run_properties(out, x, props, *format); !r) return r;
        } else if (props != none) out << x.raw(props);
        out << body.text();
        x.finish(out, run);
        return {};
    }
};

auto split_runs(Writer& out, const Paragraph& p, std::span<const Match> hits, const Edit& edit, Text replacement,
                Revisions& rev, uint32_t& cursor) noexcept -> Expected<void> {
    const auto& x = p.xml;
    std::size_t h = 0, a = 0;
    while (a < p.tokens.size() && h < hits.size()) {
        const auto run = p.tokens[a].run;
        auto b = a + 1;
        while (b < p.tokens.size() && p.tokens[b].run == run) ++b;
        std::span<const Token> tokens(p.tokens.data() + a, b - a);
        a = b;
        RunCursor slice{p, tokens};
        const auto end = tokens.back().end;
        if (end <= hits[h].begin || slice.at == end) continue;
        if (x[run].begin < cursor) return bad_xml;
        out << x.span(cursor, x[run].begin);
        while (h < hits.size() && hits[h].begin < end) {
            auto left = std::max(slice.at, hits[h].begin), right = std::min(end, hits[h].end);
            if (auto r = slice.emit(out, left); !r) return r;
            if (edit.track) {
                rev.start(out, x[0].ns, "del", edit.author);
                if (auto r = slice.emit(out, right, nullptr, true); !r) return r;
                out << "</w:del>";
                if (left == hits[h].begin && !replacement.empty()) {
                    rev.start(out, x[0].ns, "ins", edit.author);
                    x.start(out, run);
                    if (auto props = x.child(run, "rPr"); props != none) out << x.raw(props);
                    emit_text(out, x[0].ns, replacement);
                    x.finish(out, run);
                    out << "</w:ins>";
                }
            } else if (auto r = slice.emit(out, right, &edit.format); !r) return r;
            if (hits[h].end > end) break;
            ++h;
        }
        if (auto r = slice.emit(out, end); !r) return r;
        cursor = x[run].end;
    }
    return {};
}

auto edit_literals(Writer& out, const Xml& x, uint32_t scope, const Edit& edit,
                   Revisions& rev, uint32_t& cursor) noexcept -> Expected<uint32_t> {
    if (edit.old.empty()) return invalid;
    uint32_t seen = 0, changed = 0;
    Writer escaped(x.doc.env);
    Text replacement = edit.replacement;
    if (edit.escapes) {
        for (std::size_t i = 0; i < replacement.size(); ++i) {
            if (replacement[i] == '\\' && i + 1 < replacement.size() &&
                Text("tn\\").contains(replacement[i+1])) {
                char c = replacement[++i];
                escaped << (c == 't' ? "\t" : c == 'n' ? "\n" : "\\");
            } else escaped << replacement.substr(i, 1);
        }
        if (!escaped.good()) return budget;
        replacement = escaped.text();
    }
    const bool local = x[scope].is("p");
    Vec<Match> hits(x.doc.env.memory, Budget::staging);
    for (auto i = scope; i < x[scope].next; ++i) {
        if (x.doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (i != scope && (x[i].is("txbxContent") || x[i].is("del") || x[i].is("moveFrom"))) {
            i = x[i].next - 1;
            continue;
        }
        if (!x[i].is("p") || (i != scope && x.ancestor(i, "p") != none && !x[scope].is("txbxContent"))) continue;
        Paragraph p(x, i);
        if (auto r = p.scan(); !r) return std::unexpected(r.error());
        if (local && !edit.hash.empty() && !p.matches(edit.hash)) return stale;
        const auto plain = p.text();
        hits.clear();
        std::size_t token = 0;
        for (std::size_t at = 0; at < plain.size();) {
            auto rest = plain.substr(at);
            auto pos = edit.match_case ? rest.find(edit.old) : static_cast<std::size_t>(
                std::search(rest.begin(), rest.end(), edit.old.begin(), edit.old.end(),
                            [](char a, char b) { return lower(a) == lower(b); }) - rest.begin());
            if (pos >= rest.size()) break;
            auto begin = static_cast<uint32_t>(at + pos);
            auto end = static_cast<uint32_t>(begin + edit.old.size());
            at = end;
            ++seen;
            if (edit.occurrence && seen != edit.occurrence) continue;
            if (edit.single && !edit.occurrence && seen > 1) return conflict;
            while (token < p.tokens.size() && p.tokens[token].end <= begin) ++token;
            bool locked = x.ancestor(i, "sdt") != none || x.ancestor(i, "ins") != none;
            for (auto j = token; j < p.tokens.size() && p.tokens[j].begin < end; ++j)
                locked |= p.tokens[j].locked || p.tokens[j].group != p.tokens[token].group;
            if (locked) {
                if (edit.single || local || edit.kind == Kind::Textbox) return conflict;
                continue;
            }
            if (!local && !hits.size() && !edit.hash.empty() && !p.matches(edit.hash)) return stale;
            if (!hits.push({begin, end})) return budget;
            ++changed;
            if (edit.occurrence || (edit.cap && changed == edit.cap)) break;
        }
        if (hits.size()) {
            if (!x[scope].is("txbxContent") && !edit.block.empty()) {
                out << x.span(cursor, x[i].begin);
                if (auto r = x.start_paragraph(out, i); !r) return std::unexpected(r.error());
                cursor = x[i].open;
            }
            std::span<const Match> matches(hits.data(), hits.size());
            if (edit.kind == Kind::Format) {
                const auto props = x.child(i, "pPr");
                out << x.span(cursor, props == none ? x[i].open : x[props].begin);
                if (auto r = paragraph_properties(out, x, props, edit.paragraph); !r) return std::unexpected(r.error());
                cursor = props == none ? x[i].open : x[props].end;
            }
            auto r = edit.track || edit.kind == Kind::Format
                ? split_runs(out, p, matches, edit, replacement, rev, cursor)
                : replace_tokens(out, p, matches, replacement, cursor);
            if (!r) return std::unexpected(r.error());
        }
        if ((edit.occurrence && changed) || (edit.cap && changed == edit.cap) || local) break;
        i = x[i].next - 1;
    }
    if (edit.single && !changed) return stale;
    if (edit.has_expected && edit.expected != changed) return conflict;
    return changed;
}

// Reuse the paragraph's namespace scope, including prefixes declared only
// on this paragraph. Do not duplicate its native identity or revision IDs.
auto start_sibling(Writer& out, const Xml& x, uint32_t p, Text id) noexcept -> Expected<void> {
    out << "<" << x.tag(p);
    each_attribute(x, p, [&](Text name, Text raw) {
        if (name == "xmlns" || name.starts_with("xmlns:")) out << " " << raw;
    });
    if (auto r = x.id_attribute(out, id); !r) return r;
    out << ">";
    return {};
}

auto split_paragraph(Writer& out, const Paragraph& para, const Edit& edit) noexcept -> Expected<void> {
    const auto& x = para.xml;
    const auto p = para.index;
    uint32_t index = 0, run = none, br = none;
    for (std::size_t j = 0; j < para.tokens.size(); ++j) {
        auto& t = para.tokens[j];
        if (!x[t.node].is("cr") && !(x[t.node].is("br") &&
            (x.w(t.node, "type").empty() || x.w(t.node, "type") == "textWrapping"))) continue;
        if (index++ != edit.break_index) continue;
        if (t.locked) return conflict;
        run = t.run;
        br = t.node;
        break;
    }
    if (br == none) return stale;
    auto id = x.new_id();
    if (!id) return std::unexpected(id.error());
    auto rp = x.child(run, "rPr"), pp = x.child(p, "pPr");
    if ((rp != none && rp >= br) || (pp != none && pp > run)) return bad_xml;
    auto head = rp == none ? x[run].open : x[rp].end;
    if (auto r = x.start_paragraph(out, p); !r) return r;
    out << x.span(x[p].open, x[run].begin);
    if (head < x[br].begin) {
        out << x.span(x[run].begin, x[br].begin);
        x.finish(out, run);
    }
    Writer tail(x.doc.env);
    uint32_t cursor = x[run].end;
    if (edit.clamp) {
        for (auto k = x[run].next; k < x[p].next; k = x[k].next) {
            if (!x[k].is("bookmarkEnd")) continue;
            auto key = x.w(k, "id");
            if (key.empty()) return conflict;
            bool open = false;
            for (auto a = p + 1; a < run; a = x[a].next)
                if (x.w(a, "id") == key && (x[a].is("bookmarkStart") || x[a].is("bookmarkEnd")))
                    open = x[a].is("bookmarkStart");
            if (open) {
                out << x.raw(k);
                tail << x.span(cursor, x[k].begin);
                cursor = x[k].end;
            }
        }
    }
    x.finish(out, p);
    if (auto r = start_sibling(out, x, p, *id); !r) return r;
    if (auto r = paragraph_properties(out, x, pp, edit.paragraph, true); !r) return r;
    if (auto r = emit_runs(out, x, edit.prepend); !r) return r;
    if (x[br].end < x[run].close) {
        x.start(out, run);
        if (rp != none) out << x.raw(rp);
        out << x.span(x[br].end, x[run].end);
    }
    if (!tail.good()) return budget;
    out << tail.text() << x.span(cursor, x[p].end);
    return {};
}

auto edit_paragraph(Writer& out, const Xml& x, uint32_t p, const Edit& edit, Revisions& rev) noexcept -> Expected<void> {
    if (x.ancestor(p, "ins") != none || x.ancestor(p, "sdt") != none || x.ancestor(p, "del") != none) return conflict;
    Paragraph para(x, p);
    if (auto r = para.scan(); !r) return r;
    if (!para.matches(edit.hash)) return stale;
    if (edit.kind == Kind::Split) return split_paragraph(out, para, edit);
    if (auto r = x.start_paragraph(out, p); !r) return r;
    const auto pp = x.child(p, "pPr");
    uint32_t cursor = x[p].open;
    if (pp != none) {
        if (pp != p + 1) return bad_xml;
        out << x.span(cursor, x[pp].begin);
        cursor = x[pp].end;
    }
    if (edit.kind == Kind::Set) {
        if (x[p].field_depth) return conflict;
        if (pp != none) out << x.raw(pp);
        if (auto r = add_runs(out, x, rev, edit, edit.prepend); !r) return r;
        if (edit.runs.empty()) out << x.span(cursor, x[p].close);
        else {
            // A whole-paragraph overwrite cannot drop fields, ranges, drawings
            // or review markup. Prepend/append are safe around these children.
            for (auto j = p + 1; j < x[p].next; j = x[j].next) {
                if (j == pp) continue;
                if (!x[j].is("r")) return conflict;
                for (auto k = j + 1; k < x[j].next; k = x[k].next)
                    if (!x[k].is("rPr") && !x[k].is("t") && !x[k].is("tab") && !x[k].is("cr") &&
                        !(x[k].is("br") && (x.w(k, "type").empty() || x.w(k, "type") == "textWrapping"))) return conflict;
            }
            if (edit.track && !para.text().empty()) {
                rev.start(out, x[0].ns, "del", edit.author);
                for (auto j = p + 1; j < x[p].next; j = x[j].next) {
                    if (j == pp) continue;
                    x.start(out, j);
                    for (auto k = j + 1; k < x[j].next; k = x[k].next) {
                        if (x[k].is("t")) emit_text(out, x[k].ns, x.text(k), true);
                        else out << x.raw(k);
                    }
                    x.finish(out, j);
                }
                out << "</w:del>";
            }
            if (auto r = add_runs(out, x, rev, edit, edit.runs); !r) return r;
        }
        if (auto r = add_runs(out, x, rev, edit, edit.append); !r) return r;
    } else {
        if (auto r = paragraph_properties(out, x, pp, edit.paragraph); !r) return r;
        if (edit.clear || edit.kind == Kind::Format) {
            for (auto j = p + 1; j < x[p].next; j = x[j].next) {
                if (!x[j].is("r")) continue;
                const auto rp = x.child(j, "rPr");
                if (edit.clear) {
                    if (rp == none) continue;
                    out << x.span(cursor, x[rp].begin);
                    cursor = x[rp].end;
                } else {
                    out << x.span(cursor, x[j].begin);
                    x.start(out, j);
                    if (auto r = run_properties(out, x, rp, edit.format); !r) return r;
                    if (rp != none) out << x.span(x[j].open, x[rp].begin);
                    out << x.span(rp == none ? x[j].open : x[rp].end, x[j].close);
                    x.finish(out, j);
                    cursor = x[j].end;
                }
            }
        }
        out << x.span(cursor, x[p].close);
    }
    x.finish(out, p);
    return {};
}
} // namespace

auto authored_runs(Writer& out, const Xml& x, const WordTextEdit& edit, bool inherited_w) noexcept -> Expected<void> {
    Revisions rev;
    if (edit.track) if (auto r = rev.initialize(x); !r) return r;
    return add_runs(out, x, rev, edit, edit.runs, inherited_w);
}
} // namespace ox::word

namespace ox {
namespace {
bool is_clean_word_text_utf8(Text s) noexcept {
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char b0 = static_cast<unsigned char>(s[i]);
        if (b0 < 0x20u) return false; // rejects \t, \r, \n, and XML 1.0 illegal controls
        if (b0 < 0x80u) { ++i; continue; }
        uint32_t cp = 0;
        std::size_t len = 0;
        if ((b0 & 0xE0u) == 0xC0u) {
            if (i + 1 >= s.size() || b0 < 0xC2u) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            if ((b1 & 0xC0u) != 0x80u) return false;
            cp = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            len = 2;
        } else if ((b0 & 0xF0u) == 0xE0u) {
            if (i + 2 >= s.size()) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false;
            if (b0 == 0xEDu && b1 >= 0xA0u) return false; // UTF-16 surrogates
            cp = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            len = 3;
        } else if ((b0 & 0xF8u) == 0xF0u) {
            if (i + 3 >= s.size() || b0 > 0xF4u) return false;
            const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
            const unsigned char b3 = static_cast<unsigned char>(s[i + 3]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false;
            if (b0 == 0xF4u && b1 > 0x8Fu) return false;
            cp = ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
            len = 4;
        } else {
            return false;
        }
        if (cp == 0xFFFEu || cp == 0xFFFFu) return false;
        i += len;
    }
    return true;
}

Text attr_word14_paraid(const opc::Event& e) noexcept {
    for (auto [k, v] : e.attributes) {
        auto sep = k.rfind('\x1f');
        if (sep != Text::npos && k.substr(0, sep) == word::word14 && k.substr(sep + 1) == "paraId")
            return v;
    }
    return {};
}

// O(1) indexed single-paragraph local parse + pure <w:t> replacement.
// Consumes the shared immutable WordParaIndex stored in InflateCache so the
// document XML is never re-scanned after open/view.
auto try_replace_indexed_paragraph(Document& doc, const PackageRoot* parts, Text uri, Text xml,
                                   const WordTextEdit& edit, Blob& out_xml_blob, Blob& out_word_index,
                                   bool& handled) noexcept -> Expected<uint32_t> {
    using namespace word;
    using Kind = WordTextEdit::Kind;
    handled = false;
    if (!parts || edit.kind != Kind::Replace || edit.track || edit.escapes || edit.block.empty() ||
        !edit.shape.empty() || !edit.hash.empty() || edit.old.empty())
        return 0u;
    if (!is_clean_word_text_utf8(edit.old) || !is_clean_word_text_utf8(edit.replacement))
        return 0u;

    const uint32_t target_pid = opc::ParagraphIds::parse(edit.block);
    uint32_t target_ordinal = 0;
    if (!target_pid) {
        Text id = edit.block;
        if (id.starts_with("p:") || id.starts_with("P:")) {
            if (!number(id.substr(2), target_ordinal)) return 0u;
        } else if (lower(id.front()) == 'p') {
            if (!number(id.substr(1), target_ordinal) || !target_ordinal) return 0u;
            --target_ordinal;
        } else if (id.size() >= 8 || !number(id, target_ordinal)) {
            return 0u;
        }
    }

    Blob idx_blob{};
    if (auto pidx = parts->find(uri)) {
        const auto& content = parts->items[*pidx].content;
        if (const auto* rc = std::get_if<opc::RawCompressed>(&content); rc && rc->cache) {
            auto* slot = rc->cache.get();
            std::lock_guard lock(slot->gate);
            if (slot->word_index_ordinal == rc->ordinal && slot->word_index) {
                idx_blob = slot->word_index;
            }
        } else if (const auto* rb = std::get_if<opc::RawBytes>(&content); rb && rb->word_index) {
            idx_blob = rb->word_index;
        }
    }
    if (!idx_blob || idx_blob.bytes().size() < sizeof(opc::WordParaIndexHeader)) return 0u;
    opc::WordParaIndexHeader hdr{};
    std::memcpy(&hdr, idx_blob.bytes().data(), sizeof(hdr));
    const std::size_t expected_sz = sizeof(opc::WordParaIndexHeader) +
        static_cast<std::size_t>(hdr.para_count) * sizeof(opc::WordParaSpan);
    if (hdr.magic != opc::kWordParaIndexMagic || hdr.xml_size != xml.size() ||
        idx_blob.bytes().size() != expected_sz ||
        (hdr.flags & (opc::kWpHasRetiredIds | opc::kWpIncomplete)))
        return 0u;
    if (hdr.root_open > xml.size() || hdr.root_begin + 1 + hdr.root_tag_len > hdr.root_open ||
        hdr.body_open > xml.size() || hdr.body_begin + 1 + hdr.body_tag_len > hdr.body_open)
        return 0u;

    const auto* spans = reinterpret_cast<const opc::WordParaSpan*>(
        idx_blob.bytes().data() + sizeof(opc::WordParaIndexHeader));
    const opc::WordParaSpan* target = nullptr;
    uint32_t target_idx = 0;
    if (target_pid) {
        uint32_t matches = 0;
        for (uint32_t s = 0; s < hdr.para_count; ++s) {
            if ((spans[s].flags & opc::kSpanHasNativeId) && spans[s].para_id == target_pid) {
                if (++matches > 1) return 0u; // let full path raise Conflict
                target = &spans[s];
                target_idx = s;
            }
        }
    } else if (hdr.direct_body_count == hdr.para_count && target_ordinal < hdr.para_count) {
        target = &spans[target_ordinal];
        target_idx = target_ordinal;
    } else {
        uint32_t ord = 0;
        for (uint32_t s = 0; s < hdr.para_count; ++s) {
            if (!(spans[s].flags & opc::kSpanDirectBody)) continue;
            if (ord++ == target_ordinal) { target = &spans[s]; target_idx = s; break; }
        }
    }
    if (!target || !(target->flags & opc::kSpanDirectBody) || !(target->flags & opc::kSpanHasNativeId) ||
        (target->flags & (opc::kSpanLocked | opc::kSpanIsolated)) ||
        target->end <= target->begin || target->end > xml.size())
        return 0u;

    // Wrap just the single target <w:p> slice with the original root/body opening tags.
    const Text root_open = xml.substr(hdr.root_begin, hdr.root_open - hdr.root_begin);
    const Text body_open = xml.substr(hdr.body_begin, hdr.body_open - hdr.body_begin);
    const Text root_tag = xml.substr(hdr.root_begin + 1, hdr.root_tag_len);
    const Text body_tag = xml.substr(hdr.body_begin + 1, hdr.body_tag_len);
    const uint32_t prefix_len = static_cast<uint32_t>(root_open.size() + body_open.size());

    Writer mini(doc.env);
    mini << root_open << body_open << xml.substr(target->begin, target->end - target->begin)
         << "</" << body_tag << "></" << root_tag << ">";
    if (!mini.good()) return budget;
    const Text mxml = mini.text();

    struct TNode {
        uint32_t begin, open, close, end;
        uint32_t off, len;
        uint32_t space_state; // 0 = absent, 1 = preserve
    };
    String plain(doc.env.memory, Budget::staging);
    Vec<TNode> tnodes(doc.env.memory, Budget::staging);
    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, mxml, {.cancel = doc.cancel}); !r)
        return std::unexpected(r.error());

    uint32_t depth = 0, p_depth = 0, r_depth = 0, t_depth = 0;
    bool in_p = false, in_r = false, in_t = false, complex_para = false;
    using Ev = opc::Event::Kind;
    for (;;) {
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Ev::Finished) break;
        if (e->kind == Ev::Text) {
            if (in_t) {
                if (!tnodes.size()) return 0u;
                if (auto r = pull.append_text(*e, plain); !r) return std::unexpected(r.error());
                tnodes[tnodes.size() - 1].len = static_cast<uint32_t>(plain.size()) - tnodes[tnodes.size() - 1].off;
            }
            continue;
        }
        const auto lpos = static_cast<uint32_t>(e->bytes.data() - mxml.data());
        const auto lend = lpos + static_cast<uint32_t>(e->bytes.size());
        if (e->kind == Ev::Start) {
            ++depth;
            if (!in_p) {
                if (depth == 3 && word_ns(e->ns()) && e->local() == "p") { in_p = true; p_depth = depth; }
                continue;
            }
            if (word_ns(e->ns())) {
                const Text loc = e->local();
                if (loc == "pPr" || loc == "rPr") {
                    // Safe metadata nodes inside <w:p>
                } else if (loc == "r" && depth == p_depth + 1) {
                    in_r = true; r_depth = depth;
                } else if (loc == "t" && in_r && depth == r_depth + 1) {
                    uint32_t sp = 0;
                    for (auto [k, v] : e->attributes) {
                        auto sep = k.rfind('\x1f');
                        if (sep != Text::npos && k.substr(0, sep) == "http://www.w3.org/XML/1998/namespace" &&
                            k.substr(sep + 1) == "space") {
                            sp = (v == "preserve") ? 1u : 2u;
                        }
                    }
                    if (sp == 2u || lpos < prefix_len) { complex_para = true; break; }
                    const uint32_t gpos = target->begin + (lpos - prefix_len);
                    const uint32_t gend = target->begin + (lend - prefix_len);
                    if (!tnodes.push({gpos, gend, gend, gend, static_cast<uint32_t>(plain.size()), 0u, sp}))
                        return budget;
                    in_t = true; t_depth = depth;
                } else if (loc == "tab" || loc == "br" || loc == "cr" || loc == "del" ||
                           loc == "moveFrom" || loc == "txbxContent" || loc == "sdt" ||
                           loc == "ins" || loc == "fldChar" || loc == "p" || loc == "r") {
                    complex_para = true; break;
                }
            }
        } else {
            if (in_t && depth == t_depth) {
                if (lpos < prefix_len) { complex_para = true; break; }
                auto& tn = tnodes[tnodes.size() - 1];
                tn.close = target->begin + (lpos - prefix_len);
                tn.end = target->begin + (lend - prefix_len);
                in_t = false;
            } else if (in_r && depth == r_depth) {
                in_r = false;
            } else if (in_p && depth == p_depth) {
                in_p = false;
            }
            --depth;
        }
    }
    if (complex_para) return 0u;

    const Text p_plain = plain.size() ? Text(plain.data(), plain.size()) : Text{};
    struct Hit { uint32_t begin, end; };
    Vec<Hit> hits(doc.env.memory, Budget::staging);
    std::size_t node = 0;
    uint32_t seen = 0, changed = 0;
    for (std::size_t at = 0; at < p_plain.size();) {
        auto rest = p_plain.substr(at);
        auto pos = edit.match_case ? rest.find(edit.old) : static_cast<std::size_t>(
            std::search(rest.begin(), rest.end(), edit.old.begin(), edit.old.end(),
                        [](char a, char b) { return lower(a) == lower(b); }) - rest.begin());
        if (pos >= rest.size()) break;
        const auto hbeg = static_cast<uint32_t>(at + pos);
        const auto hend = static_cast<uint32_t>(hbeg + edit.old.size());
        at = hend;
        ++seen;
        if (edit.occurrence && seen != edit.occurrence) continue;
        if (edit.single && !edit.occurrence && seen > 1) { handled = true; return conflict; }
        while (node < tnodes.size() && tnodes[node].off + tnodes[node].len <= hbeg) ++node;
        if (node == tnodes.size() || hbeg < tnodes[node].off || hend > tnodes[node].off + tnodes[node].len)
            return 0u;
        if (!hits.push({hbeg, hend})) return budget;
        ++changed;
        if (edit.occurrence || (edit.cap && changed == edit.cap)) break;
    }

    if (edit.single && !changed) { handled = true; return stale; }
    if (edit.has_expected && edit.expected != changed) { handled = true; return conflict; }
    if (!changed) { handled = true; return 0u; }

    // Use the same fragment walk to size and emit. No patch references a
    // temporary Writer, and escaped bytes go directly into the final Blob.
    struct NodePatch {
        std::size_t node, first, limit;
        bool add_preserve;
    };
    auto fragments = [&](const NodePatch& patch, auto emit) {
        const auto& tn = tnodes[patch.node];
        uint32_t at = tn.off;
        for (auto i = patch.first; i < patch.limit; ++i) {
            emit(p_plain.substr(at, hits[i].begin - at));
            emit(edit.replacement);
            at = hits[i].end;
        }
        emit(p_plain.substr(at, tn.off + tn.len - at));
    };
    auto escape = [](Text s, auto emit) {
        while (!s.empty()) {
            const auto k = s.find_first_of("&<>");
            emit(s.substr(0, k));
            if (k == Text::npos) break;
            emit(s[k] == '&' ? "&amp;" : s[k] == '<' ? "&lt;" : "&gt;");
            s.remove_prefix(k + 1);
        }
    };
    constexpr Text preserve = R"( xml:space="preserve">)";
    Vec<NodePatch> npatches(doc.env.memory, Budget::staging);
    if (!npatches.reserve(std::min(tnodes.size(), hits.size()))) return budget;
    std::size_t h = 0;
    int64_t delta = 0;
    for (std::size_t j = 0; j < tnodes.size() && h < hits.size(); ++j) {
        const auto& tn = tnodes[j];
        const uint32_t tend = tn.off + tn.len;
        if (tend <= hits[h].begin || !tn.len) continue;
        if (tn.close == tn.end) return 0u;
        const auto first = h;
        while (h < hits.size() && hits[h].begin < tend) ++h;
        NodePatch patch{j, first, h, false};
        bool empty = true, leading = false, trailing = false;
        int64_t size = 0;
        fragments(patch, [&](Text s) {
            if (s.empty()) return;
            if (empty) leading = preserve_space(s.substr(0, 1));
            trailing = preserve_space(s.substr(s.size() - 1));
            empty = false;
            escape(s, [&](Text piece) { size += static_cast<int64_t>(piece.size()); });
        });
        patch.add_preserve = tn.space_state == 0 && (leading || trailing);
        if (patch.add_preserve) size += preserve.size() - 1;
        delta += size - (tn.close - tn.open);
        if (delta > UINT32_MAX) return 0u;
        if (!npatches.push(patch)) return budget;
    }

    const int64_t total_i64 = static_cast<int64_t>(xml.size()) + delta;
    if (total_i64 <= 0 || total_i64 > static_cast<int64_t>(UINT32_MAX)) return 0u;
    const std::size_t total_sz = static_cast<std::size_t>(total_i64);
    auto assembled = doc.env.blobs.assemble_unindexed(
        total_sz, [&](std::byte* dst) noexcept -> Expected<void> {
            std::size_t cursor = 0, pos = 0;
            auto append = [&](Text s) {
                if (!s.empty()) std::memcpy(dst + pos, s.data(), s.size());
                pos += s.size();
            };
            for (std::size_t p = 0; p < npatches.size(); ++p) {
                const auto& patch = npatches[p];
                const auto& tn = tnodes[patch.node];
                append(xml.substr(cursor, tn.open - cursor - patch.add_preserve));
                if (patch.add_preserve) append(preserve);
                fragments(patch, [&](Text s) { escape(s, append); });
                cursor = tn.close;
            }
            append(xml.substr(cursor));
            if (pos != total_sz) return conflict;
            return {};
        }, Budget::private_chunks);
    if (!assembled) return std::unexpected(assembled.error());
    out_xml_blob = std::move(*assembled);

    if (delta == 0) {
        out_word_index = idx_blob;
    } else {
        auto idx_assembled = doc.env.blobs.assemble_unindexed(
            idx_blob.bytes().size(), [&](std::byte* dst) noexcept -> Expected<void> {
                opc::WordParaIndexHeader next_hdr = hdr;
                next_hdr.xml_size = static_cast<uint32_t>(total_sz);
                std::memcpy(dst, &next_hdr, sizeof(next_hdr));
                auto* out_spans = reinterpret_cast<opc::WordParaSpan*>(dst + sizeof(next_hdr));
                const std::size_t pre_bytes = static_cast<std::size_t>(target_idx) * sizeof(opc::WordParaSpan);
                if (pre_bytes) std::memcpy(out_spans, spans, pre_bytes);
                opc::WordParaSpan cur = spans[target_idx];
                cur.end = static_cast<uint32_t>(static_cast<int64_t>(cur.end) + delta);
                out_spans[target_idx] = cur;
                for (uint32_t s = target_idx + 1; s < hdr.para_count; ++s) {
                    opc::WordParaSpan sp = spans[s];
                    sp.begin = static_cast<uint32_t>(static_cast<int64_t>(sp.begin) + delta);
                    sp.open = static_cast<uint32_t>(static_cast<int64_t>(sp.open) + delta);
                    sp.end = static_cast<uint32_t>(static_cast<int64_t>(sp.end) + delta);
                    out_spans[s] = sp;
                }
                return {};
            }, Budget::private_chunks);
        if (!idx_assembled) return std::unexpected(idx_assembled.error());
        out_word_index = std::move(*idx_assembled);
    }
    handled = true;
    return changed;
}

// Targeted single-paragraph streaming locator + pure <w:t> replacement.
// Returns handled=false to fall back cleanly to the full Xml::parse path on any edge case.
auto try_replace_single_paragraph(Document& doc, Text xml, const WordTextEdit& edit,
                                  Writer& out, bool& handled) noexcept -> Expected<uint32_t> {
    using namespace word;
    using Kind = WordTextEdit::Kind;
    handled = false;
    if (edit.kind != Kind::Replace || edit.track || edit.escapes || edit.block.empty() ||
        !edit.shape.empty() || !edit.hash.empty() || edit.old.empty())
        return 0u;
    if (!is_clean_word_text_utf8(edit.old) || !is_clean_word_text_utf8(edit.replacement))
        return 0u;

    const uint32_t target_pid = opc::ParagraphIds::parse(edit.block);
    uint32_t target_ordinal = 0;
    if (!target_pid) {
        Text id = edit.block;
        if (id.starts_with("p:") || id.starts_with("P:")) {
            if (!number(id.substr(2), target_ordinal)) return 0u;
        } else if (lower(id.front()) == 'p') {
            if (!number(id.substr(1), target_ordinal) || !target_ordinal) return 0u;
            --target_ordinal;
        } else if (id.size() >= 8 || !number(id, target_ordinal)) {
            return 0u;
        }
    }

    opc::XmlPull pull;
    if (auto r = pull.open(doc.env.memory, xml, {.cancel = doc.cancel}); !r)
        return std::unexpected(r.error());

    uint32_t depth = 0, body_depth = 0, cur_ordinal = 0;
    uint32_t field_depth = 0, isolated_depth = 0, locked_ancestor_depth = 0;
    uint32_t p_match_count = 0;
    uint32_t p_begin = 0, p_end = 0, p_field_depth = 0;
    bool p_has_native_id = false, p_locked = false, saw_root = false, saw_body = false;
    bool capturing_p = false;
    uint32_t capture_p_depth = 0;

    auto is_isolated = [](const opc::Event& e) noexcept {
        return word_ns(e.ns()) && (e.local() == "txbxContent" || e.local() == "del" ||
               e.local() == "moveFrom" || e.local() == "footnote" ||
               e.local() == "endnote" || e.local() == "comment");
    };
    auto is_locked_anc = [](const opc::Event& e) noexcept {
        return word_ns(e.ns()) && (e.local() == "sdt" || e.local() == "ins");
    };

    // Track <w:t> nodes inside the matched <w:p>.
    struct TNode {
        uint32_t begin, open, close, end;
        uint32_t off, len;
        uint32_t space_state; // 0 = absent, 1 = preserve, 2 = other
    };
    String plain(doc.env.memory, Budget::staging);
    Vec<TNode> tnodes(doc.env.memory, Budget::staging);
    bool in_direct_r = false;
    uint32_t direct_r_depth = 0;
    bool in_t = false;
    uint32_t t_depth = 0;
    bool complex_para = false;
    uint32_t fld_stack[16]{};
    uint32_t iso_stack[16]{};
    uint32_t iso_top = 0;

    using Ev = opc::Event::Kind;
    for (;;) {
        if (doc.cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Ev::Finished) break;

        if (e->kind == Ev::Text) {
            if (capturing_p && in_t) {
                if (!tnodes.size()) return 0u;
                if (auto r = pull.append_text(*e, plain); !r) return std::unexpected(r.error());
                tnodes[tnodes.size() - 1].len = static_cast<uint32_t>(plain.size()) - tnodes[tnodes.size() - 1].off;
            }
            continue;
        }

        const auto pos = static_cast<uint32_t>(e->bytes.data() - xml.data());
        const auto end = pos + static_cast<uint32_t>(e->bytes.size());

        if (e->kind == Ev::Start) {
            ++depth;
            if (depth == 1) {
                if (!word_ns(e->ns()) || e->local() != "document") return 0u;
                saw_root = true;
            } else if (depth == 2 && saw_root && word_ns(e->ns()) && e->local() == "body") {
                saw_body = true;
                body_depth = depth;
            }

            if (capturing_p) {
                if (word_ns(e->ns())) {
                    const Text loc = e->local();
                    if (loc == "pPr" || loc == "rPr") {
                        // Safe metadata nodes inside <w:p>
                    } else if (loc == "r" && depth == capture_p_depth + 1) {
                        in_direct_r = true;
                        direct_r_depth = depth;
                    } else if (loc == "t" && in_direct_r && depth == direct_r_depth + 1) {
                        uint32_t sp = 0;
                        for (auto [k, v] : e->attributes) {
                            auto sep = k.rfind('\x1f');
                            if (sep != Text::npos && k.substr(0, sep) == "http://www.w3.org/XML/1998/namespace" &&
                                k.substr(sep + 1) == "space") {
                                sp = (v == "preserve") ? 1u : 2u;
                            }
                        }
                        if (sp == 2u) { complex_para = true; break; }
                        TNode tn{pos, end, end, end, static_cast<uint32_t>(plain.size()), 0u, sp};
                        if (!tnodes.push(tn)) return budget;
                        in_t = true;
                        t_depth = depth;
                    } else if (loc == "tab" || loc == "br" || loc == "cr" || loc == "del" ||
                               loc == "moveFrom" || loc == "txbxContent" || loc == "sdt" ||
                               loc == "ins" || loc == "fldChar" || loc == "p" || loc == "r") {
                        complex_para = true;
                        break;
                    }
                }
                continue;
            }

            if (is_locked_anc(*e) && !locked_ancestor_depth) locked_ancestor_depth = depth;
            if (is_isolated(*e)) {
                if (iso_top >= 16) return 0u;
                fld_stack[iso_top] = field_depth;
                iso_stack[iso_top++] = depth;
                isolated_depth = depth;
                field_depth = 0;
            } else if (word_ns(e->ns()) && e->local() == "fldChar") {
                Text ft{};
                for (auto [k, v] : e->attributes) {
                    auto sep = k.rfind('\x1f');
                    if (k.substr(sep + 1) == "fldCharType" && word_ns(k.substr(0, sep))) { ft = v; break; }
                }
                if (ft == "begin") ++field_depth;
                else if (ft == "end" && field_depth) --field_depth;
            }

            if (word_ns(e->ns()) && e->local() == "p") {
                bool match = false;
                const Text pid_s = attr_word14_paraid(*e);
                if (target_pid) {
                    if (!pid_s.empty() && opc::ParagraphIds::parse(pid_s) == target_pid) {
                        ++p_match_count;
                        if (p_match_count > 1) return 0u; // let Xml::parse raise Conflict
                        if (isolated_depth) return 0u;    // let Xml::parse raise Stale
                        match = true;
                    }
                } else if (saw_body && depth == body_depth + 1) {
                    if (cur_ordinal++ == target_ordinal) {
                        ++p_match_count;
                        match = true;
                    }
                }
                if (match) {
                    p_begin = pos;
                    p_field_depth = field_depth;
                    p_has_native_id = !pid_s.empty();
                    p_locked = (locked_ancestor_depth != 0) || (field_depth != 0);
                    // Must have native paraId if document uses paragraph identity stamping;
                    // for ordinal lookup or locked paragraphs, fall back to full Xml::parse.
                    if (!p_has_native_id || p_locked) return 0u;
                    capturing_p = true;
                    capture_p_depth = depth;
                }
            }
            continue;
        }

        // Ev::End
        if (capturing_p) {
            if (in_t && depth == t_depth) {
                auto& tn = tnodes[tnodes.size() - 1];
                tn.close = pos;
                tn.end = end;
                in_t = false;
            } else if (in_direct_r && depth == direct_r_depth) {
                in_direct_r = false;
            } else if (depth == capture_p_depth) {
                p_end = end;
                capturing_p = false;
                // Ordinal lookup can stop immediately once target paragraph ends.
                if (!target_pid) break;
            }
            --depth;
            continue;
        }

        if (iso_top > 0 && depth == iso_stack[iso_top - 1]) {
            field_depth = fld_stack[--iso_top];
            isolated_depth = iso_top ? iso_stack[iso_top - 1] : 0u;
        }
        if (locked_ancestor_depth && depth == locked_ancestor_depth) locked_ancestor_depth = 0;
        if (saw_body && depth == body_depth) body_depth = 0;
        --depth;
    }

    if (complex_para || !saw_root || !saw_body || p_match_count != 1 || p_end <= p_begin) return 0u;
    (void)p_field_depth;

    const Text p_plain = plain.size() ? Text(plain.data(), plain.size()) : Text{};
    struct Hit { uint32_t begin, end; };
    Vec<Hit> hits(doc.env.memory, Budget::staging);
    std::size_t node = 0;
    uint32_t seen = 0, changed = 0;
    for (std::size_t at = 0; at < p_plain.size();) {
        auto rest = p_plain.substr(at);
        auto pos = edit.match_case ? rest.find(edit.old) : static_cast<std::size_t>(
            std::search(rest.begin(), rest.end(), edit.old.begin(), edit.old.end(),
                        [](char a, char b) { return lower(a) == lower(b); }) - rest.begin());
        if (pos >= rest.size()) break;
        const auto hbeg = static_cast<uint32_t>(at + pos);
        const auto hend = static_cast<uint32_t>(hbeg + edit.old.size());
        at = hend;
        ++seen;
        if (edit.occurrence && seen != edit.occurrence) continue;
        if (edit.single && !edit.occurrence && seen > 1) { handled = true; return conflict; }
        // Require each hit to stay inside a single <w:t> node for pure in-place text edit.
        while (node < tnodes.size() && tnodes[node].off + tnodes[node].len <= hbeg) ++node;
        if (node == tnodes.size() || hbeg < tnodes[node].off || hend > tnodes[node].off + tnodes[node].len)
            return 0u;
        if (!hits.push({hbeg, hend})) return budget;
        ++changed;
        if (edit.occurrence || (edit.cap && changed == edit.cap)) break;
    }

    if (edit.single && !changed) { handled = true; return stale; }
    if (edit.has_expected && edit.expected != changed) { handled = true; return conflict; }
    if (!changed) { handled = true; return 0u; }

    Writer out_local(doc.env);
    uint32_t cursor = 0;
    std::size_t h = 0;
    for (std::size_t j = 0; j < tnodes.size() && h < hits.size(); ++j) {
        const auto& tn = tnodes[j];
        const uint32_t tend = tn.off + tn.len;
        if (tend <= hits[h].begin || tn.len == 0) continue;
        Writer value(doc.env);
        uint32_t at = tn.off;
        while (h < hits.size() && hits[h].begin < tend) {
            value << p_plain.substr(at, hits[h].begin - at) << edit.replacement;
            at = hits[h].end;
            ++h;
        }
        value << p_plain.substr(at, tend - at);
        if (!value.good()) return budget;
        const Text v = value.text();
        out_local << xml.substr(cursor, tn.begin - cursor);
        if (tn.close == tn.end) return 0u;
        if (preserve_space(v) && tn.space_state == 0) {
            out_local << xml.substr(tn.begin, tn.open - 1 - tn.begin) << " xml:space=\"preserve\">";
        } else {
            out_local << xml.substr(tn.begin, tn.open - tn.begin);
        }
        out_local.escape(v);
        out_local << xml.substr(tn.close, tn.end - tn.close);
        cursor = tn.end;
        if (!out_local.good()) return budget;
    }
    out_local << xml.substr(cursor);
    if (!out_local.good()) return budget;

    out = std::move(out_local);
    handled = true;
    return changed;
}
} // namespace

auto Document::edit_word_text(HybridTxEngine* writer, const WordTextEdit& edit) noexcept -> Expected<uint32_t> {
    using namespace word;
    using Kind = WordTextEdit::Kind;
    if (writer) {
        if (edit.kind == Kind::Add && !edit.track && edit.anchor.empty() && edit.block.empty())
            return writer->append_paragraph(*this, edit);
        if (auto r = writer->flush_paragraphs(*this, cancel); !r) return std::unexpected(r.error());
    }
    SlabArena arena(env.memory, Budget::staging);
    auto uri = main_part(*this, arena);
    if (!uri) return std::unexpected(uri.error());
    auto blob = part(*uri, cancel);
    if (!blob) return std::unexpected(blob.error());
    if (!fragment) {
        bool handled = false;
        Blob patched_blob{};
        Blob updated_word_index{};
        auto fast = try_replace_indexed_paragraph(*this, parts_, *uri, blob->text(), edit,
                                                  patched_blob, updated_word_index, handled);
        if (!fast) return std::unexpected(fast.error());
        if (handled) {
            if (*fast > 0) {
                if (auto r = install_xml_blob(writer, *uri, std::move(patched_blob), cancel,
                                              XmlChange::WordTextOnly, 1, nullptr,
                                              std::move(updated_word_index)); !r)
                    return std::unexpected(r.error());
            }
            return *fast;
        }
        Writer patched(env);
        fast = try_replace_single_paragraph(*this, blob->text(), edit, patched, handled);
        if (!fast) return std::unexpected(fast.error());
        if (handled) {
            if (*fast > 0) {
                if (auto r = install_xml(writer, *uri, patched.text(), cancel, XmlChange::WordTextOnly); !r)
                    return std::unexpected(r.error());
            }
            return *fast;
        }
    }
    Xml x(*this, arena);
    if (auto r = x.parse(blob->text()); !r) return std::unexpected(r.error());
    const auto body = x.child(0, "body");
    if (!x[0].is("document") || body == none) return invalid;
    if (writer && (edit.track || edit.kind == Kind::List || edit.kind == Kind::Markdown ||
                   edit.kind == Kind::Heading || !edit.url.empty())) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }
    if (edit.kind == Kind::Add || edit.kind == Kind::Heading || edit.kind == Kind::List ||
        edit.kind == Kind::Markdown || edit.kind == Kind::Hyperlink)
        return insert_blocks(*this, parts_, writer, *uri, x, body, edit);

    Revisions rev;
    if (edit.track) if (auto r = rev.initialize(x); !r) return std::unexpected(r.error());
    Writer out(env);
    uint32_t changed = 0, cursor = 0;
    if (edit.kind == Kind::Replace || edit.kind == Kind::Textbox || edit.single) {
        Expected<uint32_t> scope = body;
        if (!edit.shape.empty()) scope = x.textbox(edit.shape);
        else if (!edit.block.empty()) scope = x.paragraph(edit.block);
        if (!scope) return std::unexpected(scope.error());
        auto r = edit_literals(out, x, *scope, edit, rev, cursor);
        if (!r || !*r) return r;
        changed = *r;
    } else {
        Vec<uint32_t> targets(env.memory, Budget::staging);
        auto ids = edit.ids.empty() ? std::span<const Text>(&edit.block, 1) : edit.ids;
        if (!targets.reserve(ids.size())) return budget;
        for (auto id : ids) {
            auto p = x.paragraph(id);
            if (!p) return std::unexpected(p.error());
            if (!targets.push(*p)) return budget;
        }
        std::sort(targets.data(), targets.data() + targets.size());
        for (std::size_t i = 1; i < targets.size(); ++i) {
            if (targets[i] == targets[i - 1] || x[targets[i]].begin < x[targets[i - 1]].end)
                return conflict;
        }
        for (std::size_t i = 0; i < targets.size(); ++i) {
            auto p = targets[i];
            if (x[p].begin < cursor) return conflict;
            out << x.span(cursor, x[p].begin);
            if (auto r = edit_paragraph(out, x, p, edit, rev); !r) return std::unexpected(r.error());
            cursor = x[p].end;
            ++changed;
        }
    }
    out << x.bytes.substr(cursor);
    if (!out.good()) return budget;
    if (edit.track) {
        if (auto r = enable_tracking(*this, parts_, writer, *uri, x[0].ns); !r) return std::unexpected(r.error());
    }
    if (auto r = write_xml(writer, *uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return changed;
}
} // namespace ox
