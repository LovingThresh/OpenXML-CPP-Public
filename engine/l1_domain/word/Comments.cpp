/// @file Comments.cpp
/// @brief Word comments, threaded replies, modern comment extensions and document tasks.

#include "WordXml.hpp"
#include <cstdio>
#include <ctime>

namespace ox::word {
namespace {

constexpr Text kCommentsMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml";
constexpr Text kCommentsExRel = "http://schemas.microsoft.com/office/2011/relationships/commentsExtended";
constexpr Text kCommentsExMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.commentsExtended+xml";
constexpr Text kCommentsIdsRel = "http://schemas.microsoft.com/office/2016/09/relationships/commentsIds";
constexpr Text kCommentsIdsMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.commentsIds+xml";
constexpr Text kCommentsExtRel = "http://schemas.microsoft.com/office/2018/08/relationships/commentsExtensible";
constexpr Text kCommentsExtMime = "application/vnd.openxmlformats-officedocument.wordprocessingml.commentsExtensible+xml";
constexpr Text kTasksRel = "http://schemas.microsoft.com/office/2019/05/relationships/documenttasks";
constexpr Text kTasksMime = "application/vnd.ms-office.documenttasks+xml";

constexpr uint8_t kActionList = 0;
constexpr uint8_t kActionReply = 1;
constexpr uint8_t kActionSetDone = 2;
constexpr uint8_t kActionResolve = 3;
constexpr uint8_t kActionEdit = 4;
constexpr uint8_t kActionDelete = 5;

bool is_utf8_lead(Text s, std::size_t off) noexcept {
    return off == s.size() || (static_cast<unsigned char>(s[off]) & 0xC0u) != 0x80u;
}

bool format_utc_now(char (&buf)[24]) noexcept {
    auto now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    if (gmtime_s(&utc, &now)) return false;
#else
    if (!gmtime_r(&now, &utc)) return false;
#endif
    return std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &utc) != 0;
}

bool is_hex8_id(Text s, uint32_t& out) noexcept {
    return s.size() == 8 && number(s, out, 16) && out > 0 && out < 0x80000000u;
}

auto dir_prefix(SlabArena& arena, Text owner_uri) noexcept -> Expected<Text> {
    const auto slash = owner_uri.rfind('/');
    if (slash == Text::npos) return Text{};
    return copy(arena, owner_uri.substr(0, slash + 1));
}

auto rel_target_from_owner(SlabArena& arena, Text owner_uri, Text part_uri) noexcept -> Expected<Text> {
    auto slash = owner_uri.rfind('/');
    Text dir = slash == Text::npos ? Text{} : owner_uri.substr(0, slash + 1);
    if (!dir.empty() && part_uri.starts_with(dir)) return copy(arena, part_uri.substr(dir.size()));
    return copy(arena, part_uri);
}

auto resolve_ext_part(const Document& doc, SlabArena& arena, Text doc_uri, Text rel_type, Text fallback) noexcept
    -> Expected<Text> {
    auto existing = exact_relationship(doc, arena, doc_uri, rel_type);
    if (!existing) return std::unexpected(existing.error());
    if (!existing->empty()) return existing;
    auto dir = dir_prefix(arena, doc_uri);
    if (!dir) return std::unexpected(dir.error());
    return resolve_relative_uri(arena, *dir, fallback);
}

// Preserve existing ContentType overrides and .rels entries verbatim when updating an existing part.
auto upsert_word_part(Document& candidate, PackageRoot& parts, SlabArena& arena, Text owner_uri, Text part_uri,
                      Text rel_type, Text content_type, Text xml) noexcept -> Expected<void> {
    if (parts.find(part_uri)) {
        return store_xml(candidate, parts, part_uri, content_type, xml);
    }
    auto target = rel_target_from_owner(arena, owner_uri, part_uri);
    if (!target) return std::unexpected(target.error());
    if (auto id = link_part(candidate, parts, arena, owner_uri, rel_type, *target); !id)
        return std::unexpected(id.error());
    if (auto r = add_override(candidate, parts, part_uri, content_type); !r) return r;
    return store_xml(candidate, parts, part_uri, content_type, xml);
}

void absorb_hex_id(Text value, Vec<uint32_t>& used, uint32_t& max_val) noexcept {
    uint32_t n{};
    if (number(value, n, 16) && n > 0 && n < 0x80000000u) {
        if (n > max_val) max_val = n;
        (void)used.push(n);
    }
}

bool contains_id(const Vec<uint32_t>& ids, uint32_t v) noexcept {
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == v) return true;
    return false;
}

bool contains_text(const Vec<Text>& list, Text v) noexcept {
    for (std::size_t i = 0; i < list.size(); ++i)
        if (equal(list[i], v)) return true;
    return false;
}

auto allocate_hex_id(SlabArena& arena, Vec<uint32_t>& used, uint32_t& max_val) noexcept -> Expected<Text> {
    uint32_t candidate = max_val < 0x7FFFFFFEu ? max_val + 1u : 1u;
    for (uint32_t tries = 0; tries < 0x100000u; ++tries) {
        if (candidate == 0 || candidate >= 0x80000000u) candidate = 1u;
        if (!contains_id(used, candidate)) {
            if (!used.push(candidate)) return budget;
            if (candidate > max_val) max_val = candidate;
            char buf[9];
            std::snprintf(buf, sizeof(buf), "%08X", candidate);
            return copy(arena, buf);
        }
        ++candidate;
    }
    return conflict;
}

auto durable_hex_to_decimal(SlabArena& arena, Text hex8) noexcept -> Expected<Text> {
    uint32_t v{};
    if (!number(hex8, v, 16)) return conflict;
    char buf[16];
    const int32_t sv = static_cast<int32_t>(v);
    std::snprintf(buf, sizeof(buf), "%d", sv);
    return copy(arena, buf);
}

auto find_comment_index(const Xml& cx, Text comment_id) noexcept -> Expected<uint32_t> {
    uint32_t found = none;
    for (uint32_t i = 1; i < cx[0].next; i = cx[i].next) {
        if (!cx[i].is("comment")) continue;
        if (cx.w(i, "id") == comment_id) {
            if (found != none) return conflict;
            found = i;
        }
    }
    if (found == none) return stale;
    return found;
}

uint32_t last_comment_para(const Xml& cx, uint32_t comment_idx) noexcept {
    uint32_t last = none;
    for (uint32_t i = comment_idx + 1; i < cx[comment_idx].next; i = cx[i].next) {
        if (cx[i].is("p")) last = i;
    }
    return last;
}

auto collect_comment_para_ids(const Xml& cx, uint32_t comment_idx, Vec<Text>& out) noexcept -> Expected<void> {
    for (uint32_t i = comment_idx + 1; i < cx[comment_idx].next; ++i) {
        if (cx[i].is("p")) {
            Text pid = cx.attr(i, "paraId", word14);
            if (!pid.empty() && !out.push(pid)) return budget;
        }
    }
    return {};
}

uint32_t next_comment_id_value(const Xml& cx) noexcept {
    uint32_t next = 0;
    for (uint32_t i = 1; i < cx[0].next; i = cx[i].next) {
        if (!cx[i].is("comment")) continue;
        uint32_t id{};
        if (number(cx.w(i, "id"), id) && id < INT32_MAX) {
            next = std::max(next, id + 1u);
        }
    }
    return next;
}

struct RangeInterval {
    std::size_t start{};
    std::size_t end{};
};

bool ranges_overlap(std::size_t a0, std::size_t a1, std::size_t b0, std::size_t b1) noexcept {
    if (a0 == a1 && b0 == b1) return a0 == b0;
    if (a0 == a1) return b0 <= a0 && a0 < b1;
    if (b0 == b1) return a0 <= b0 && b0 < a1;
    return std::max(a0, b0) < std::min(a1, b1);
}

auto check_comment_overlap(const Xml& x, uint32_t para_idx, std::size_t start, std::size_t end) noexcept
    -> Expected<void> {
    struct OpenMark {
        Text id;
        std::size_t offset;
    };
    Vec<OpenMark> open(x.doc.env.memory, Budget::staging);
    Vec<RangeInterval> intervals(x.doc.env.memory, Budget::staging);
    std::size_t running = 0;
    for (uint32_t i = para_idx + 1; i < x[para_idx].next; ++i) {
        const auto& e = x[i];
        if (e.is("pPr") || e.is("del") || e.is("moveFrom") || e.is("txbxContent") || e.is("instrText")) {
            i = e.next - 1;
            continue;
        }
        if (e.is("commentRangeStart")) {
            Text cid = x.w(i, "id");
            if (!cid.empty() && !open.push({cid, running})) return budget;
            i = e.next - 1;
            continue;
        }
        if (e.is("commentRangeEnd")) {
            Text cid = x.w(i, "id");
            for (std::size_t k = open.size(); k > 0; --k) {
                if (open[k - 1].id == cid) {
                    if (!intervals.push({open[k - 1].offset, running})) return budget;
                    open[k - 1] = open[open.size() - 1];
                    open.truncate(open.size() - 1);
                    break;
                }
            }
            i = e.next - 1;
            continue;
        }
        if (e.is("t")) running += x.text(i).size();
        else if (e.is("tab") || e.is("cr") || e.is("br")) running += 1;
    }
    for (std::size_t k = 0; k < intervals.size(); ++k) {
        if (ranges_overlap(start, end, intervals[k].start, intervals[k].end)) return conflict;
    }
    return {};
}

// Re-emit a direct-child run slice covering [from, to) inside `tokens`.
struct CommentRunSlice {
    const Paragraph& p;
    std::span<const Token> tokens;
    const Xml& x = p.xml;
    uint32_t run = tokens.front().run;
    uint32_t props = x.child(run, "rPr");
    uint32_t child = run + 1;
    uint32_t at = tokens.front().begin;
    std::size_t k{};

    auto emit(Writer& out, uint32_t to) noexcept -> Expected<void> {
        Writer body(x.doc.env);
        while (child < x[run].next) {
            auto i = child;
            if (i != props) {
                if (k == tokens.size() || tokens[k].node != i) {
                    body << x.raw(i);
                } else {
                    const auto& t = tokens[k];
                    if (t.begin == t.end) body << x.raw(i);
                    else {
                        if (at == to) break;
                        const auto stop = std::min(t.end, to);
                        if (at == t.begin && stop == t.end) body << x.raw(i);
                        else emit_text(body, x[i].ns, p.text().substr(at, stop - at), false);
                        at = stop;
                        if (stop < t.end) break;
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
        if (props != none) out << x.raw(props);
        out << body.text();
        x.finish(out, run);
        return {};
    }
};

void emit_comment_range_start(Writer& out, Text ns, Text id) noexcept {
    start_word(out, ns, "commentRangeStart");
    out << " w:id=\"" << id << "\"/>";
}

void emit_comment_range_end_and_ref(Writer& out, Text ns, Text id) noexcept {
    start_word(out, ns, "commentRangeEnd");
    out << " w:id=\"" << id << "\"/>";
    start_word(out, ns, "r");
    out << "><w:commentReference w:id=\"" << id << "\"/></w:r>";
}

auto rewrite_paragraph_with_comment_anchor(Writer& out, const Xml& x, uint32_t para_idx, const Paragraph& p,
                                           uint32_t start, uint32_t end, bool whole_paragraph,
                                           Text comment_id) noexcept -> Expected<void> {
    const Text ns = x[0].ns;
    const uint32_t pp = x.child(para_idx, "pPr");
    out << x.span(0, x[para_idx].begin);
    x.start(out, para_idx);
    if (whole_paragraph) {
        uint32_t cursor = x[para_idx].open;
        if (pp != none) {
            if (pp != para_idx + 1) return bad_xml;
            out << x.span(cursor, x[pp].end);
            cursor = x[pp].end;
        }
        emit_comment_range_start(out, ns, comment_id);
        out << x.span(cursor, x[para_idx].close);
        emit_comment_range_end_and_ref(out, ns, comment_id);
        x.finish(out, para_idx);
        out << x.bytes.substr(x[para_idx].end);
        if (!out.good()) return budget;
        return {};
    }

    // Verify requested offsets never land inside a locked or non-direct run.
    for (std::size_t j = 0; j < p.tokens.size(); ++j) {
        const auto& t = p.tokens[j];
        const bool crosses_start = t.begin < start && start < t.end;
        const bool crosses_end = t.begin < end && end < t.end;
        const bool inside = t.end > start && t.begin < end;
        if ((crosses_start || crosses_end || inside) &&
            (t.locked || x[t.run].parent != para_idx)) {
            return conflict;
        }
    }

    uint32_t cursor = x[para_idx].open;
    bool placed_start = false;
    bool placed_end = false;
    std::size_t a = 0;
    while (a < p.tokens.size()) {
        const uint32_t run = p.tokens[a].run;
        std::size_t b = a + 1;
        while (b < p.tokens.size() && p.tokens[b].run == run) ++b;
        std::span<const Token> rtokens(p.tokens.data() + a, b - a);
        a = b;
        if (x[run].parent != para_idx) continue;
        const uint32_t run_begin = rtokens.front().begin;
        const uint32_t run_end = rtokens.back().end;
        if (run_begin == run_end) continue;

        const bool touches_start = !placed_start && run_end > start;
        const bool touches_end = !placed_end && run_end >= end;
        if (!touches_start && !touches_end) continue;

        out << x.span(cursor, x[run].begin);
        CommentRunSlice slice{p, rtokens};
        if (start == end) {
            // Zero-width comment anchor right at `start`.
            if (auto r = slice.emit(out, start); !r) return r;
            emit_comment_range_start(out, ns, comment_id);
            emit_comment_range_end_and_ref(out, ns, comment_id);
            placed_start = placed_end = true;
            if (auto r = slice.emit(out, run_end); !r) return r;
        } else {
            if (!placed_start && run_end > start) {
                if (auto r = slice.emit(out, start); !r) return r;
                emit_comment_range_start(out, ns, comment_id);
                placed_start = true;
            }
            if (placed_start && !placed_end && run_end >= end) {
                if (auto r = slice.emit(out, end); !r) return r;
                emit_comment_range_end_and_ref(out, ns, comment_id);
                placed_end = true;
            }
            if (auto r = slice.emit(out, run_end); !r) return r;
        }
        cursor = x[run].end;
        if (placed_start && placed_end) break;
    }

    if (!placed_start) {
        out << x.span(cursor, x[para_idx].close);
        emit_comment_range_start(out, ns, comment_id);
        emit_comment_range_end_and_ref(out, ns, comment_id);
    } else if (!placed_end) {
        out << x.span(cursor, x[para_idx].close);
        emit_comment_range_end_and_ref(out, ns, comment_id);
    } else {
        out << x.span(cursor, x[para_idx].close);
    }
    x.finish(out, para_idx);
    out << x.bytes.substr(x[para_idx].end);
    if (!out.good()) return budget;
    return {};
}

// Helper to load or initialize all comment-related IDs for uniqueness.
struct CommentIdPool {
    Vec<uint32_t> para_ids;
    Vec<uint32_t> durable_ids;
    uint32_t max_para{};
    uint32_t max_durable{};
    explicit CommentIdPool(Environment& env) noexcept
        : para_ids(env.memory, Budget::staging), durable_ids(env.memory, Budget::staging) {}
};

void scan_para_ids_in_xml(const Xml& x, CommentIdPool& pool) noexcept {
    for (uint32_t i = 0; i < x.nodes.size(); ++i) {
        if (x[i].is("p")) absorb_hex_id(x.attr(i, "paraId", word14), pool.para_ids, pool.max_para);
        if (x[i].ns == word15 && x[i].name == "commentEx") {
            absorb_hex_id(x.attr(i, "paraId", word15), pool.para_ids, pool.max_para);
            absorb_hex_id(x.attr(i, "paraIdParent", word15), pool.para_ids, pool.max_para);
        }
        if (x[i].ns == word16cid && x[i].name == "commentId") {
            absorb_hex_id(x.attr(i, "paraId", word16cid), pool.para_ids, pool.max_para);
            absorb_hex_id(x.attr(i, "durableId", word16cid), pool.durable_ids, pool.max_durable);
        }
        if (x[i].ns == word16cex && x[i].name == "commentExtensible") {
            absorb_hex_id(x.attr(i, "durableId", word16cex), pool.durable_ids, pool.max_durable);
        }
    }
}

void emit_comment_body(Writer& out, Text ns, Text para_id, Text text) noexcept {
    start_word(out, ns, "p");
    if (!para_id.empty()) {
        out << " xmlns:w14=\"" << word14 << "\" w14:paraId=\"" << para_id << "\"";
    }
    out << "><w:r><w:annotationRef/></w:r>";
    if (!text.empty()) {
        out << "<w:r>";
        emit_text(out, ns, text, false);
        out << "</w:r>";
    }
    out << "</w:p>";
}

void emit_comment_element(Writer& out, Text ns, Text id, Text author, Text initials, Text date,
                          Text para_id, Text text) noexcept {
    start_word(out, ns, "comment");
    out << " w:id=\"" << id << "\" w:author=\"";
    out.escape_attr(author.empty() ? Text("OpenXML") : author);
    out << "\"";
    if (!initials.empty()) {
        out << " w:initials=\"";
        out.escape_attr(initials);
        out << "\"";
    }
    if (!date.empty()) {
        out << " w:date=\"";
        out.escape_attr(date);
        out << "\"";
    }
    out << ">";
    emit_comment_body(out, ns, para_id, text);
    out << "</w:comment>";
}

auto append_comment_xml_parsed(const Xml& x, Text ns, Text id, Text author, Text initials, Text date,
                               Text para_id, Text text, Writer& out) noexcept -> Expected<void> {
    if (!x[0].is("comments")) return bad_xml;
    out << x.span(0, x[0].begin);
    x.start(out, 0);
    out << x.span(x[0].open, x[0].close);
    emit_comment_element(out, ns, id, author, initials, date, para_id, text);
    x.finish(out, 0);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    return {};
}

auto append_comment_xml(Document& doc, Text old_xml, Text ns, Text id, Text author, Text initials, Text date,
                        Text para_id, Text text, Writer& out) noexcept -> Expected<void> {
    if (old_xml.empty()) {
        start_word(out, ns, "comments");
        out << ">";
        emit_comment_element(out, ns, id, author, initials, date, para_id, text);
        out << "</w:comments>";
        if (!out.good()) return budget;
        return {};
    }
    SlabArena arena(doc.env.memory, Budget::staging);
    Xml x(doc, arena);
    if (auto r = x.parse(old_xml); !r) return r;
    return append_comment_xml_parsed(x, ns, id, author, initials, date, para_id, text, out);
}

// Upsert <w15:commentEx> for `para_id`. Preserves existing w15:paraIdParent if `parent_para_id` is empty.
auto upsert_comment_ex_xml(Document& doc, Text old_xml, Text para_id, Text parent_para_id,
                           bool has_done, bool done, Writer& out) noexcept -> Expected<void> {
    auto emit_entry = [&](Text parent, bool d) {
        out << "<w15:commentEx xmlns:w15=\"" << word15 << "\" w15:paraId=\"" << para_id << "\"";
        if (!parent.empty()) out << " w15:paraIdParent=\"" << parent << "\"";
        out << " w15:done=\"" << (d ? "1" : "0") << "\"/>";
    };
    if (old_xml.empty()) {
        out << "<w15:commentsEx xmlns:w15=\"" << word15 << "\">";
        emit_entry(parent_para_id, has_done ? done : false);
        out << "</w15:commentsEx>";
        if (!out.good()) return budget;
        return {};
    }
    SlabArena arena(doc.env.memory, Budget::staging);
    Xml x(doc, arena);
    if (auto r = x.parse(old_xml); !r) return r;
    if (x[0].ns != word15 || x[0].name != "commentsEx") return bad_xml;
    uint32_t match = none;
    for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
        if (x[i].ns == word15 && x[i].name == "commentEx" && equal(x.attr(i, "paraId", word15), para_id)) {
            match = i;
            break;
        }
    }
    out << x.span(0, x[0].begin);
    x.start(out, 0);
    if (match == none) {
        out << x.span(x[0].open, x[0].close);
        emit_entry(parent_para_id, has_done ? done : false);
    } else {
        Text existing_parent = x.attr(match, "paraIdParent", word15);
        Text existing_done = x.attr(match, "done", word15);
        bool cur_done = existing_done == "1" || existing_done == "true";
        out << x.span(x[0].open, x[match].begin);
        emit_entry(parent_para_id.empty() ? existing_parent : parent_para_id, has_done ? done : cur_done);
        out << x.span(x[match].end, x[0].close);
    }
    x.finish(out, 0);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    return {};
}

// Upsert <w16cid:commentId> mapping paraId -> durableId. Returns the effective durableId (existing or allocated).
auto upsert_comment_cid_xml(Document& doc, SlabArena& arena, Text old_xml, Text para_id,
                            CommentIdPool& pool, Text& out_durable, Writer& out) noexcept -> Expected<void> {
    if (!old_xml.empty()) {
        Xml x(doc, arena);
        if (auto r = x.parse(old_xml); !r) return r;
        if (x[0].ns != word16cid || x[0].name != "commentsIds") return bad_xml;
        for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
            if (x[i].ns == word16cid && x[i].name == "commentId" &&
                equal(x.attr(i, "paraId", word16cid), para_id)) {
                Text existing = x.attr(i, "durableId", word16cid);
                uint32_t v{};
                if (is_hex8_id(existing, v)) {
                    out_durable = existing;
                    out << old_xml;
                    if (!out.good()) return budget;
                    return {};
                }
            }
        }
        auto fresh = allocate_hex_id(arena, pool.durable_ids, pool.max_durable);
        if (!fresh) return std::unexpected(fresh.error());
        out_durable = *fresh;
        out << x.span(0, x[0].begin);
        x.start(out, 0);
        out << x.span(x[0].open, x[0].close);
        out << "<w16cid:commentId xmlns:w16cid=\"" << word16cid << "\" w16cid:paraId=\"" << para_id
            << "\" w16cid:durableId=\"" << out_durable << "\"/>";
        x.finish(out, 0);
        out << x.bytes.substr(x[0].end);
        if (!out.good()) return budget;
        return {};
    }
    auto fresh = allocate_hex_id(arena, pool.durable_ids, pool.max_durable);
    if (!fresh) return std::unexpected(fresh.error());
    out_durable = *fresh;
    out << "<w16cid:commentsIds xmlns:w16cid=\"" << word16cid << "\">"
        << "<w16cid:commentId w16cid:paraId=\"" << para_id << "\" w16cid:durableId=\"" << out_durable << "\"/>"
        << "</w16cid:commentsIds>";
    if (!out.good()) return budget;
    return {};
}

// Upsert <w16cex:commentExtensible> before any <w16cex:extLst>.
auto upsert_comment_cex_xml(Document& doc, Text old_xml, Text durable_id, Text date_utc, Writer& out) noexcept
    -> Expected<void> {
    auto emit_entry = [&] {
        out << "<w16cex:commentExtensible xmlns:w16cex=\"" << word16cex
            << "\" w16cex:durableId=\"" << durable_id << "\"";
        if (!date_utc.empty()) {
            out << " w16cex:dateUtc=\"";
            out.escape_attr(date_utc);
            out << "\"";
        }
        out << "/>";
    };
    if (old_xml.empty()) {
        out << "<w16cex:commentsExtensible xmlns:w16cex=\"" << word16cex << "\">";
        emit_entry();
        out << "</w16cex:commentsExtensible>";
        if (!out.good()) return budget;
        return {};
    }
    SlabArena arena(doc.env.memory, Budget::staging);
    Xml x(doc, arena);
    if (auto r = x.parse(old_xml); !r) return r;
    if (x[0].ns != word16cex || x[0].name != "commentsExtensible") return bad_xml;
    uint32_t insert_at = x[0].close;
    for (uint32_t i = 1; i < x[0].next; i = x[i].next) {
        if (x[i].ns == word16cex && x[i].name == "commentExtensible" &&
            equal(x.attr(i, "durableId", word16cex), durable_id)) {
            out << old_xml;
            if (!out.good()) return budget;
            return {};
        }
        if (x[i].ns == word16cex && x[i].name == "extLst") {
            insert_at = x[i].begin;
            break;
        }
    }
    out << x.span(0, x[0].begin);
    x.start(out, 0);
    out << x.span(x[0].open, insert_at);
    emit_entry();
    out << x.span(insert_at, x[0].close);
    x.finish(out, 0);
    out << x.bytes.substr(x[0].end);
    if (!out.good()) return budget;
    return {};
}

// Add w14:paraId attribute onto a comment's last <w:p> if missing.
auto ensure_comment_para_id_in_xml(Document& doc, SlabArena& arena, Text old_xml, Text comment_id,
                                   CommentIdPool& pool, Text& out_para_id, bool& modified,
                                   Writer& out) noexcept -> Expected<void> {
    Xml x(doc, arena);
    if (auto r = x.parse(old_xml); !r) return r;
    auto cidx = find_comment_index(x, comment_id);
    if (!cidx) return std::unexpected(cidx.error());
    uint32_t lp = last_comment_para(x, *cidx);
    if (lp != none) {
        Text existing = x.attr(lp, "paraId", word14);
        if (!existing.empty()) {
            out_para_id = existing;
            modified = false;
            return {};
        }
        auto fresh = allocate_hex_id(arena, pool.para_ids, pool.max_para);
        if (!fresh) return std::unexpected(fresh.error());
        out_para_id = *fresh;
        modified = true;
        out << x.span(0, x[lp].begin);
        const Text tag = x.tag(lp);
        Text attr_bytes = x.span(x[lp].begin + 1 + static_cast<uint32_t>(tag.size()),
                                 x[lp].empty_tag() ? x[lp].open - 2 : x[lp].open - 1);
        out << "<" << tag << attr_bytes;
        if (!attr_bytes.contains("xmlns:w14=")) {
            out << " xmlns:w14=\"" << word14 << "\" w14:paraId=\"" << out_para_id << "\"";
        } else {
            uint32_t suffix = 0;
            char pfx[24];
            do {
                std::snprintf(pfx, sizeof(pfx), "oxp%u", suffix++);
            } while (x.bytes.contains(Text(pfx)));
            out << " xmlns:" << Text(pfx) << "=\"" << word14 << "\" " << Text(pfx) << ":paraId=\"" << out_para_id << "\"";
        }
        out << (x[lp].empty_tag() ? "/>" : ">")
            << x.bytes.substr(x[lp].open);
        if (!out.good()) return budget;
        return {};
    }
    auto fresh = allocate_hex_id(arena, pool.para_ids, pool.max_para);
    if (!fresh) return std::unexpected(fresh.error());
    out_para_id = *fresh;
    modified = true;
    out << x.span(0, x[*cidx].begin);
    x.start(out, *cidx);
    out << x.span(x[*cidx].open, x[*cidx].close);
    emit_comment_body(out, x[0].ns, out_para_id, {});
    x.finish(out, *cidx);
    out << x.bytes.substr(x[*cidx].end);
    if (!out.good()) return budget;
    return {};
}

// Allocate a unique uppercase {GUID} string not found in existing tasks.xml bytes.
auto allocate_task_guid(SlabArena& arena, Text existing_xml, uint32_t& seed) noexcept -> Expected<Text> {
    char buf[40];
    for (uint32_t tries = 0; tries < 0x10000u; ++tries) {
        std::snprintf(buf, sizeof(buf), "{12345678-1234-5678-9ABC-%012X}", seed++);
        Text candidate(buf);
        if (!existing_xml.contains(candidate)) return copy(arena, candidate);
    }
    return conflict;
}

void emit_task_event_attribution(Writer& out, Text user) noexcept {
    Text name = user.empty() ? Text("OpenXML") : user;
    out << "<t:Attribution userId=\"";
    out.escape_attr(name);
    out << "\" userName=\"";
    out.escape_attr(name);
    out << "\" userProvider=\"None\"/>";
}

void emit_comment_markers_removal_safe(Writer& out, const Xml& x, uint32_t node_idx, Text comment_id) noexcept {
    const auto& e = x[node_idx];
    if ((e.is("commentRangeStart") || e.is("commentRangeEnd") || e.is("commentReference")) &&
        x.w(node_idx, "id") == comment_id) {
        return;
    }
    if (e.is("r")) {
        bool has_target_ref = false;
        bool has_other_content = false;
        for (uint32_t k = node_idx + 1; k < e.next; k = x[k].next) {
            if (x[k].is("rPr")) continue;
            if (x[k].is("commentReference") && x.w(k, "id") == comment_id) has_target_ref = true;
            else has_other_content = true;
        }
        if (has_target_ref && !has_other_content) return;
    }
    if (e.empty_tag()) {
        out << x.raw(node_idx);
        return;
    }
    bool contains_target = false;
    for (uint32_t k = node_idx + 1; k < e.next; ++k) {
        if ((x[k].is("commentRangeStart") || x[k].is("commentRangeEnd") || x[k].is("commentReference")) &&
            x.w(k, "id") == comment_id) {
            contains_target = true;
            break;
        }
    }
    if (!contains_target) {
        out << x.raw(node_idx);
        return;
    }
    x.start(out, node_idx);
    uint32_t cursor = e.open;
    for (uint32_t k = node_idx + 1; k < e.next; k = x[k].next) {
        out << x.span(cursor, x[k].begin);
        emit_comment_markers_removal_safe(out, x, k, comment_id);
        cursor = x[k].end;
    }
    out << x.span(cursor, e.close);
    x.finish(out, node_idx);
}

void collect_pool_from_parts(const Document& doc, SlabArena& arena, Text doc_uri, const Xml& main_xml,
                             CommentIdPool& pool, Text& cm_uri, Text& ex_uri, Text& cid_uri, Text& cex_uri,
                             Blob& cm_blob, Blob& ex_blob, Blob& cid_blob, Blob& cex_blob,
                             Xml* out_cm_xml = nullptr, bool* out_cm_parsed = nullptr) noexcept {
    if (out_cm_parsed) *out_cm_parsed = false;
    scan_para_ids_in_xml(main_xml, pool);
    auto r_cm = resolve_word_rel_target(doc, arena, doc_uri,
        main_xml[0].ns == strict ? Text("http://purl.oclc.org/ooxml/officeDocument/relationships/comments")
                                 : Text("http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments"),
        "comments.xml", doc.cancel);
    if (r_cm) cm_uri = *r_cm;
    auto r_ex = resolve_ext_part(doc, arena, doc_uri, kCommentsExRel, "commentsExtended.xml");
    if (r_ex) ex_uri = *r_ex;
    auto r_cid = resolve_ext_part(doc, arena, doc_uri, kCommentsIdsRel, "commentsIds.xml");
    if (r_cid) cid_uri = *r_cid;
    auto r_cex = resolve_ext_part(doc, arena, doc_uri, kCommentsExtRel, "commentsExtensible.xml");
    if (r_cex) cex_uri = *r_cex;

    auto load_if = [&](Text uri, Blob& b, bool is_cm) {
        if (uri.empty()) return;
        auto got = doc.part(uri, doc.cancel);
        if (!got) return;
        b = std::move(*got);
        if (is_cm && out_cm_xml && out_cm_parsed) {
            if (out_cm_xml->parse(b.text())) {
                *out_cm_parsed = true;
                scan_para_ids_in_xml(*out_cm_xml, pool);
            }
            return;
        }
        Xml x(doc, arena);
        if (x.parse(b.text())) scan_para_ids_in_xml(x, pool);
    };
    load_if(cm_uri, cm_blob, true);
    load_if(ex_uri, ex_blob, false);
    load_if(cid_uri, cid_blob, false);
    load_if(cex_uri, cex_blob, false);
}

auto ensure_all_comment_ext_parts(Document& candidate, PackageRoot& parts, SlabArena& arena, Text doc_uri, Text office_ns,
                                  Text comment_id,
                                  Text cm_uri, Text ex_uri, Text cid_uri, Text cex_uri,
                                  const Blob& cm_blob, const Blob& ex_blob, const Blob& cid_blob, const Blob& cex_blob,
                                  CommentIdPool& pool, Text date_utc, Text& out_para_id, Text& out_durable_id) noexcept
    -> Expected<void> {
    if (cm_blob.text().empty()) return stale;
    bool cm_modified = false;
    Writer cm_out(candidate.env);
    if (auto r = ensure_comment_para_id_in_xml(candidate, arena, cm_blob.text(), comment_id, pool,
                                               out_para_id, cm_modified, cm_out); !r) return r;
    if (cm_modified) {
        Writer cm_rel(candidate.env);
        cm_rel << office_ns << "/comments";
        if (!cm_rel.good()) return budget;
        if (auto r = upsert_word_part(candidate, parts, arena, doc_uri, cm_uri, cm_rel.text(), kCommentsMime, cm_out.text()); !r)
            return r;
    }

    Writer ex_out(candidate.env);
    if (auto r = upsert_comment_ex_xml(candidate, ex_blob.text(), out_para_id, {}, false, false, ex_out); !r) return r;
    if (auto r = upsert_word_part(candidate, parts, arena, doc_uri, ex_uri, kCommentsExRel, kCommentsExMime, ex_out.text()); !r)
        return r;

    Writer cid_out(candidate.env);
    if (auto r = upsert_comment_cid_xml(candidate, arena, cid_blob.text(), out_para_id, pool, out_durable_id, cid_out); !r)
        return r;
    if (auto r = upsert_word_part(candidate, parts, arena, doc_uri, cid_uri, kCommentsIdsRel, kCommentsIdsMime, cid_out.text()); !r)
        return r;

    Writer cex_out(candidate.env);
    if (auto r = upsert_comment_cex_xml(candidate, cex_blob.text(), out_durable_id, date_utc, cex_out); !r) return r;
    if (auto r = upsert_word_part(candidate, parts, arena, doc_uri, cex_uri, kCommentsExtRel, kCommentsExtMime, cex_out.text()); !r)
        return r;
    return {};
}

} // namespace
} // namespace ox::word

namespace ox {

auto Document::add_word_comment(HybridTxEngine* writer, const WordCommentAdd& opt) noexcept -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (opt.block_id.empty()) return invalid;
    if (opt.block_id.starts_with("table:") || opt.block_id.starts_with("uid:") ||
        (opt.block_id.size() > 1 && lower(opt.block_id.front()) == 't')) {
        uint32_t dummy{};
        if (opt.block_id.starts_with("table:") || opt.block_id.starts_with("uid:") ||
            number(opt.block_id.substr(1), dummy)) {
            return invalid;
        }
    }
    if (opt.has_start != opt.has_end) return invalid;

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    auto para_idx = story.xml.paragraph(opt.block_id);
    if (!para_idx) return std::unexpected(para_idx.error());
    if (story.xml[*para_idx].parent != story.body) return conflict;

    Paragraph para(story.xml, *para_idx);
    if (auto r = para.scan(); !r) return std::unexpected(r.error());
    if (!para.matches(opt.expected_hash)) return stale;

    const Text plain = para.text();
    bool whole_paragraph = false;
    uint32_t start = 0, end = static_cast<uint32_t>(plain.size());
    if (!opt.has_start && !opt.has_end) {
        whole_paragraph = true;
    } else {
        if (opt.start_offset > opt.end_offset || opt.end_offset > plain.size()) return invalid;
        if (!is_utf8_lead(plain, opt.start_offset) || !is_utf8_lead(plain, opt.end_offset)) return invalid;
        whole_paragraph = (opt.start_offset == 0 && opt.end_offset == 0) ||
                          (opt.start_offset == 0 && opt.end_offset == plain.size());
        start = whole_paragraph ? 0u : opt.start_offset;
        end = whole_paragraph ? static_cast<uint32_t>(plain.size()) : opt.end_offset;
    }
    if (!opt.quote.empty() && plain.substr(start, end - start) != opt.quote) return stale;
    if (!opt.allow_overlap) {
        if (auto r = check_comment_overlap(story.xml, *para_idx, start, end); !r) return std::unexpected(r.error());
    }

    CommentIdPool pool(env);
    Text cm_uri, ex_uri, cid_uri, cex_uri;
    Blob cm_blob, ex_blob, cid_blob, cex_blob;
    Xml cm_xml(*this, arena);
    bool cm_parsed = false;
    collect_pool_from_parts(*this, arena, story.uri, story.xml, pool, cm_uri, ex_uri, cid_uri, cex_uri,
                            cm_blob, ex_blob, cid_blob, cex_blob, &cm_xml, &cm_parsed);
    if (cm_uri.empty() || ex_uri.empty() || cid_uri.empty() || cex_uri.empty()) return conflict;

    uint32_t next_cid = 0;
    if (!cm_blob.text().empty()) {
        if (!cm_parsed) {
            if (auto r = cm_xml.parse(cm_blob.text()); !r) return std::unexpected(r.error());
            cm_parsed = true;
        }
        if (!cm_xml[0].is("comments")) return bad_xml;
        next_cid = next_comment_id_value(cm_xml);
    }
    char cid_buf[16];
    std::snprintf(cid_buf, sizeof(cid_buf), "%u", next_cid);
    Text cid(cid_buf);

    auto para_id = allocate_hex_id(arena, pool.para_ids, pool.max_para);
    if (!para_id) return std::unexpected(para_id.error());
    char now_buf[24]{};
    Text date_utc = opt.timestamp_utc;
    if (date_utc.empty()) {
        if (!format_utc_now(now_buf)) return conflict;
        date_utc = now_buf;
    }
    Text author = opt.author.empty() ? Text("OpenXML") : opt.author;

    Writer doc_out(env);
    if (auto r = rewrite_paragraph_with_comment_anchor(doc_out, story.xml, *para_idx, para, start, end,
                                                       whole_paragraph, cid); !r)
        return std::unexpected(r.error());

    Writer cm_out(env);
    if (cm_parsed) {
        if (auto r = append_comment_xml_parsed(cm_xml, story.xml[0].ns, cid, author, opt.initials,
                                               date_utc, *para_id, opt.text, cm_out); !r)
            return std::unexpected(r.error());
    } else {
        if (auto r = append_comment_xml(*this, cm_blob.text(), story.xml[0].ns, cid, author, opt.initials,
                                        date_utc, *para_id, opt.text, cm_out); !r)
            return std::unexpected(r.error());
    }

    Writer ex_out(env);
    if (auto r = upsert_comment_ex_xml(*this, ex_blob.text(), *para_id, {}, true, false, ex_out); !r)
        return std::unexpected(r.error());

    Text durable_id;
    Writer cid_out(env);
    if (auto r = upsert_comment_cid_xml(*this, arena, cid_blob.text(), *para_id, pool, durable_id, cid_out); !r)
        return std::unexpected(r.error());

    Writer cex_out(env);
    if (auto r = upsert_comment_cex_xml(*this, cex_blob.text(), durable_id, date_utc, cex_out); !r)
        return std::unexpected(r.error());

    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());

    Writer cm_rel(env);
    cm_rel << story.office_ns() << "/comments";
    if (!cm_rel.good()) return budget;

    if (auto r = store_xml(candidate, *candidate.parts_, story.uri, {}, doc_out.text()); !r)
        return std::unexpected(r.error());
    if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cm_uri, cm_rel.text(), kCommentsMime, cm_out.text()); !r)
        return std::unexpected(r.error());
    if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, ex_uri, kCommentsExRel, kCommentsExMime, ex_out.text()); !r)
        return std::unexpected(r.error());
    if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cid_uri, kCommentsIdsRel, kCommentsIdsMime, cid_out.text()); !r)
        return std::unexpected(r.error());
    if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cex_uri, kCommentsExtRel, kCommentsExtMime, cex_out.text()); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}

auto Document::manage_word_comments(HybridTxEngine* writer, const WordCommentManage& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    CommentIdPool pool(env);
    Text cm_uri, ex_uri, cid_uri, cex_uri;
    Blob cm_blob, ex_blob, cid_blob, cex_blob;
    collect_pool_from_parts(*this, arena, story.uri, story.xml, pool, cm_uri, ex_uri, cid_uri, cex_uri,
                            cm_blob, ex_blob, cid_blob, cex_blob);

    if (opt.action == kActionList) {
        if (cm_blob.text().empty()) return 0u;
        Xml cx(*this, arena);
        if (auto r = cx.parse(cm_blob.text()); !r) return std::unexpected(r.error());
        if (!cx[0].is("comments")) return bad_xml;
        uint32_t count = 0;
        for (uint32_t i = 1; i < cx[0].next; i = cx[i].next)
            if (cx[i].is("comment")) ++count;
        return count;
    }

    if (opt.comment_id.empty()) return invalid;
    if (cm_blob.text().empty()) return stale;
    Xml cx(*this, arena);
    if (auto r = cx.parse(cm_blob.text()); !r) return std::unexpected(r.error());
    if (!cx[0].is("comments")) return bad_xml;
    auto cidx = find_comment_index(cx, opt.comment_id);
    if (!cidx) return std::unexpected(cidx.error());

    if (opt.action == kActionEdit) {
        uint32_t lp = last_comment_para(cx, *cidx);
        Text preserved_pid = lp != none ? cx.attr(lp, "paraId", word14) : Text{};
        Writer cm_out(env);
        cm_out << cx.span(0, cx[*cidx].begin);
        cx.start(cm_out, *cidx);
        emit_comment_body(cm_out, cx[0].ns, preserved_pid, opt.text);
        cx.finish(cm_out, *cidx);
        cm_out << cx.bytes.substr(cx[*cidx].end);
        if (!cm_out.good()) return budget;
        if (auto r = write_xml(writer, cm_uri, cm_out.text(), cancel); !r) return std::unexpected(r.error());
        return 1u;
    }

    if (opt.action == kActionSetDone || opt.action == kActionResolve) {
        const bool done = opt.has_done ? opt.done : true;
        Text para_id;
        bool cm_modified = false;
        Writer cm_out(env);
        if (auto r = ensure_comment_para_id_in_xml(*this, arena, cm_blob.text(), opt.comment_id, pool,
                                                   para_id, cm_modified, cm_out); !r)
            return std::unexpected(r.error());
        Writer ex_out(env);
        if (auto r = upsert_comment_ex_xml(*this, ex_blob.text(), para_id, {}, true, done, ex_out); !r)
            return std::unexpected(r.error());
        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());
        if (cm_modified) {
            if (auto r = store_xml(candidate, *candidate.parts_, cm_uri, kCommentsMime, cm_out.text()); !r)
                return std::unexpected(r.error());
        }
        if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, ex_uri, kCommentsExRel, kCommentsExMime,
                                      ex_out.text()); !r)
            return std::unexpected(r.error());
        return publish_word_parts(writer, candidate);
    }

    if (opt.action == kActionReply) {
        if (opt.text.empty()) return invalid;
        Text parent_date = cx.w(*cidx, "date");
        char now_buf[24]{};
        Text date_utc = opt.timestamp_utc;
        if (date_utc.empty()) {
            if (!format_utc_now(now_buf)) return conflict;
            date_utc = now_buf;
        }
        Text author = opt.author.empty() ? Text("OpenXML") : opt.author;
        uint32_t next_cid = next_comment_id_value(cx);
        char reply_id_buf[16];
        std::snprintf(reply_id_buf, sizeof(reply_id_buf), "%u", next_cid);
        Text reply_id(reply_id_buf);

        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());

        // Ensure parent has paraId and extension records.
        Text parent_para_id, parent_durable_id;
        if (auto r = ensure_all_comment_ext_parts(candidate, *candidate.parts_, arena, story.uri, story.office_ns(), opt.comment_id,
                                                  cm_uri, ex_uri, cid_uri, cex_uri,
                                                  cm_blob, ex_blob, cid_blob, cex_blob,
                                                  pool, parent_date, parent_para_id, parent_durable_id); !r)
            return std::unexpected(r.error());

        // Re-read the updated comment/ext parts from candidate so we append the reply on top cleanly.
        auto load_cand = [&](Text uri, Blob& b) -> Expected<void> {
            auto p = candidate.part(uri, cancel);
            if (!p) return std::unexpected(p.error());
            b = std::move(*p);
            return {};
        };
        Blob c_cm, c_ex, c_cid, c_cex;
        if (auto r = load_cand(cm_uri, c_cm); !r) return std::unexpected(r.error());
        if (auto r = load_cand(ex_uri, c_ex); !r) return std::unexpected(r.error());
        if (auto r = load_cand(cid_uri, c_cid); !r) return std::unexpected(r.error());
        if (auto r = load_cand(cex_uri, c_cex); !r) return std::unexpected(r.error());

        auto reply_para_id = allocate_hex_id(arena, pool.para_ids, pool.max_para);
        if (!reply_para_id) return std::unexpected(reply_para_id.error());

        Writer cm_out(env);
        if (auto r = append_comment_xml(candidate, c_cm.text(), story.xml[0].ns, reply_id, author, opt.initials,
                                        date_utc, *reply_para_id, opt.text, cm_out); !r)
            return std::unexpected(r.error());
        Writer ex_out(env);
        if (auto r = upsert_comment_ex_xml(candidate, c_ex.text(), *reply_para_id, parent_para_id, true, false,
                                           ex_out); !r)
            return std::unexpected(r.error());
        Text reply_durable_id;
        Writer cid_out(env);
        if (auto r = upsert_comment_cid_xml(candidate, arena, c_cid.text(), *reply_para_id, pool,
                                            reply_durable_id, cid_out); !r)
            return std::unexpected(r.error());
        Writer cex_out(env);
        if (auto r = upsert_comment_cex_xml(candidate, c_cex.text(), reply_durable_id, date_utc, cex_out); !r)
            return std::unexpected(r.error());

        // Insert <w:r><w:commentReference w:id="replyId"/></w:r> after parent reference run, rangeEnd, or first body p.
        uint32_t insert_at = none;
        const auto& mx = story.xml;
        for (uint32_t i = story.body + 1; i < mx[story.body].next; ++i) {
            if (mx[i].is("commentReference") && mx.w(i, "id") == opt.comment_id) {
                uint32_t r = mx.ancestor(i, "r");
                insert_at = (r != none) ? mx[r].end : mx[i].end;
                break;
            }
        }
        if (insert_at == none) {
            for (uint32_t i = story.body + 1; i < mx[story.body].next; ++i) {
                if (mx[i].is("commentRangeEnd") && mx.w(i, "id") == opt.comment_id) {
                    insert_at = mx[i].end;
                    break;
                }
            }
        }
        if (insert_at == none) {
            uint32_t fp = mx.child(story.body, "p");
            if (fp != none) insert_at = mx[fp].close;
            else return conflict;
        }
        Writer doc_out(env);
        doc_out << mx.span(0, insert_at);
        start_word(doc_out, mx[0].ns, "r");
        doc_out << "><w:commentReference w:id=\"" << reply_id << "\"/></w:r>";
        doc_out << mx.bytes.substr(insert_at);
        if (!doc_out.good()) return budget;

        Writer cm_rel(env);
        cm_rel << story.office_ns() << "/comments";
        if (!cm_rel.good()) return budget;
        if (auto r = store_xml(candidate, *candidate.parts_, story.uri, {}, doc_out.text()); !r)
            return std::unexpected(r.error());
        if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cm_uri, cm_rel.text(), kCommentsMime,
                                      cm_out.text()); !r)
            return std::unexpected(r.error());
        if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, ex_uri, kCommentsExRel, kCommentsExMime,
                                      ex_out.text()); !r)
            return std::unexpected(r.error());
        if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cid_uri, kCommentsIdsRel, kCommentsIdsMime,
                                      cid_out.text()); !r)
            return std::unexpected(r.error());
        if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, cex_uri, kCommentsExtRel, kCommentsExtMime,
                                      cex_out.text()); !r)
            return std::unexpected(r.error());
        return publish_word_parts(writer, candidate);
    }

    if (opt.action == kActionDelete) {
        Vec<Text> doomed_paras(env.memory, Budget::staging);
        if (auto r = collect_comment_para_ids(cx, *cidx, doomed_paras); !r) return std::unexpected(r.error());

        // Reject deleting a parent comment that still has active replies.
        if (!ex_blob.text().empty() && doomed_paras.size() > 0) {
            Xml exx(*this, arena);
            if (auto r = exx.parse(ex_blob.text()); !r) return std::unexpected(r.error());
            for (uint32_t i = 1; i < exx[0].next; i = exx[i].next) {
                if (exx[i].ns == word15 && exx[i].name == "commentEx") {
                    Text parent = exx.attr(i, "paraIdParent", word15);
                    if (!parent.empty() && contains_text(doomed_paras, parent)) return conflict;
                }
            }
        }

        // Collect durableIds belonging to doomed comment paragraphs.
        Vec<Text> doomed_durables(env.memory, Budget::staging);
        if (!cid_blob.text().empty() && doomed_paras.size() > 0) {
            Xml cidx_xml(*this, arena);
            if (auto r = cidx_xml.parse(cid_blob.text()); !r) return std::unexpected(r.error());
            for (uint32_t i = 1; i < cidx_xml[0].next; i = cidx_xml[i].next) {
                if (cidx_xml[i].ns == word16cid && cidx_xml[i].name == "commentId" &&
                    contains_text(doomed_paras, cidx_xml.attr(i, "paraId", word16cid))) {
                    Text did = cidx_xml.attr(i, "durableId", word16cid);
                    if (!did.empty() && !doomed_durables.push(did)) return budget;
                }
            }
        }

        // Reject deleting a comment referenced by a document task anchor.
        auto tasks_uri = exact_relationship(*this, arena, story.uri, kTasksRel);
        if (!tasks_uri) return std::unexpected(tasks_uri.error());
        if (!tasks_uri->empty() && doomed_durables.size() > 0) {
            auto tblob = part(*tasks_uri, cancel);
            if (tblob) {
                Xml tx(*this, arena);
                if (auto r = tx.parse(tblob->text()); !r) return std::unexpected(r.error());
                for (std::size_t k = 0; k < doomed_durables.size(); ++k) {
                    auto dec = durable_hex_to_decimal(arena, doomed_durables[k]);
                    if (!dec) continue;
                    for (uint32_t i = 1; i < tx[0].next; ++i) {
                        if (tx[i].ns == doc_tasks && tx[i].name == "Comment" && tx.attr(i, "id", {}) == *dec)
                            return conflict;
                    }
                }
            } else if (tblob.error() != InternalError::Stale) {
                return std::unexpected(tblob.error());
            }
        }

        Document candidate(env);
        candidate.cancel = cancel;
        if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());

        // Remove <w:comment> from comments.xml.
        Writer cm_out(env);
        cm_out << cx.span(0, cx[*cidx].begin) << cx.bytes.substr(cx[*cidx].end);
        if (!cm_out.good()) return budget;
        if (auto r = store_xml(candidate, *candidate.parts_, cm_uri, kCommentsMime, cm_out.text()); !r)
            return std::unexpected(r.error());

        // Remove matching entries from extension parts if present.
        if (!ex_blob.text().empty() && doomed_paras.size() > 0) {
            Xml exx(*this, arena);
            if (auto r = exx.parse(ex_blob.text()); !r) return std::unexpected(r.error());
            Writer ex_out(env);
            uint32_t cursor = 0;
            bool changed = false;
            for (uint32_t i = 1; i < exx[0].next; i = exx[i].next) {
                if (exx[i].ns == word15 && exx[i].name == "commentEx" &&
                    contains_text(doomed_paras, exx.attr(i, "paraId", word15))) {
                    ex_out << exx.span(cursor, exx[i].begin);
                    cursor = exx[i].end;
                    changed = true;
                }
            }
            if (changed) {
                ex_out << exx.bytes.substr(cursor);
                if (!ex_out.good()) return budget;
                if (auto r = store_xml(candidate, *candidate.parts_, ex_uri, kCommentsExMime, ex_out.text()); !r)
                    return std::unexpected(r.error());
            }
        }
        if (!cid_blob.text().empty() && doomed_paras.size() > 0) {
            Xml cidx_xml(*this, arena);
            if (auto r = cidx_xml.parse(cid_blob.text()); !r) return std::unexpected(r.error());
            Writer cid_out(env);
            uint32_t cursor = 0;
            bool changed = false;
            for (uint32_t i = 1; i < cidx_xml[0].next; i = cidx_xml[i].next) {
                if (cidx_xml[i].ns == word16cid && cidx_xml[i].name == "commentId" &&
                    contains_text(doomed_paras, cidx_xml.attr(i, "paraId", word16cid))) {
                    cid_out << cidx_xml.span(cursor, cidx_xml[i].begin);
                    cursor = cidx_xml[i].end;
                    changed = true;
                }
            }
            if (changed) {
                cid_out << cidx_xml.bytes.substr(cursor);
                if (!cid_out.good()) return budget;
                if (auto r = store_xml(candidate, *candidate.parts_, cid_uri, kCommentsIdsMime, cid_out.text()); !r)
                    return std::unexpected(r.error());
            }
        }
        if (!cex_blob.text().empty() && doomed_durables.size() > 0) {
            Xml cexx(*this, arena);
            if (auto r = cexx.parse(cex_blob.text()); !r) return std::unexpected(r.error());
            Writer cex_out(env);
            uint32_t cursor = 0;
            bool changed = false;
            for (uint32_t i = 1; i < cexx[0].next; i = cexx[i].next) {
                if (cexx[i].ns == word16cex && cexx[i].name == "commentExtensible" &&
                    contains_text(doomed_durables, cexx.attr(i, "durableId", word16cex))) {
                    cex_out << cexx.span(cursor, cexx[i].begin);
                    cursor = cexx[i].end;
                    changed = true;
                }
            }
            if (changed) {
                cex_out << cexx.bytes.substr(cursor);
                if (!cex_out.good()) return budget;
                if (auto r = store_xml(candidate, *candidate.parts_, cex_uri, kCommentsExtMime, cex_out.text()); !r)
                    return std::unexpected(r.error());
            }
        }

        // Remove in-document commentRangeStart/End/commentReference markers for this comment ID.
        Writer doc_out(env);
        doc_out << story.xml.span(0, story.xml[0].begin);
        emit_comment_markers_removal_safe(doc_out, story.xml, 0, opt.comment_id);
        doc_out << story.xml.bytes.substr(story.xml[0].end);
        if (!doc_out.good()) return budget;
        if (auto r = store_xml(candidate, *candidate.parts_, story.uri, {}, doc_out.text()); !r)
            return std::unexpected(r.error());
        return publish_word_parts(writer, candidate);
    }

    return invalid;
}

auto Document::add_word_document_task(HybridTxEngine* writer, const WordDocumentTaskAdd& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (opt.comment_id.empty() || opt.assignee.empty()) return invalid;

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    CommentIdPool pool(env);
    Text cm_uri, ex_uri, cid_uri, cex_uri;
    Blob cm_blob, ex_blob, cid_blob, cex_blob;
    collect_pool_from_parts(*this, arena, story.uri, story.xml, pool, cm_uri, ex_uri, cid_uri, cex_uri,
                            cm_blob, ex_blob, cid_blob, cex_blob);
    if (cm_blob.text().empty()) return stale;

    Xml cx(*this, arena);
    if (auto r = cx.parse(cm_blob.text()); !r) return std::unexpected(r.error());
    auto cidx = find_comment_index(cx, opt.comment_id);
    if (!cidx) return std::unexpected(cidx.error());
    Text author = cx.w(*cidx, "author");
    if (author.empty()) author = "OpenXML";
    char now_buf[24]{};
    Text event_time = cx.w(*cidx, "date");
    if (event_time.empty()) {
        if (!format_utc_now(now_buf)) return conflict;
        event_time = now_buf;
    }

    auto tasks_uri = resolve_ext_part(*this, arena, story.uri, kTasksRel, "tasks.xml");
    if (!tasks_uri) return std::unexpected(tasks_uri.error());
    Blob tasks_blob;
    if (auto t = part(*tasks_uri, cancel); t) tasks_blob = std::move(*t);
    else if (t.error() != InternalError::Stale) return std::unexpected(t.error());

    Document candidate(env);
    candidate.cancel = cancel;
    if (auto r = candidate.clone(*this); !r) return std::unexpected(r.error());

    Text para_id, durable_id;
    if (auto r = ensure_all_comment_ext_parts(candidate, *candidate.parts_, arena, story.uri, story.office_ns(), opt.comment_id,
                                              cm_uri, ex_uri, cid_uri, cex_uri,
                                              cm_blob, ex_blob, cid_blob, cex_blob,
                                              pool, event_time, para_id, durable_id); !r)
        return std::unexpected(r.error());

    auto anchor_dec = durable_hex_to_decimal(arena, durable_id);
    if (!anchor_dec) return std::unexpected(anchor_dec.error());

    uint32_t seed = 1;
    auto task_guid = allocate_task_guid(arena, tasks_blob.text(), seed);
    auto ev_create = allocate_task_guid(arena, tasks_blob.text(), seed);
    auto ev_assign = allocate_task_guid(arena, tasks_blob.text(), seed);
    if (!task_guid || !ev_create || !ev_assign) return conflict;
    Text ev_sched;
    if (!opt.due_utc.empty()) {
        auto g = allocate_task_guid(arena, tasks_blob.text(), seed);
        if (!g) return conflict;
        ev_sched = *g;
    }

    Writer tasks_out(env);
    auto emit_task = [&] {
        tasks_out << "<t:Task id=\"" << *task_guid << "\">"
                  << "<t:Anchor><t:Comment id=\"" << *anchor_dec << "\"/></t:Anchor>"
                  << "<t:History>"
                  << "<t:Event time=\"";
        tasks_out.escape_attr(event_time);
        tasks_out << "\" id=\"" << *ev_create << "\">";
        emit_task_event_attribution(tasks_out, author);
        tasks_out << "<t:Create/></t:Event>"
                  << "<t:Event time=\"";
        tasks_out.escape_attr(event_time);
        tasks_out << "\" id=\"" << *ev_assign << "\">";
        emit_task_event_attribution(tasks_out, author);
        tasks_out << "<t:Assign userId=\"";
        tasks_out.escape_attr(opt.assignee);
        tasks_out << "\" userName=\"";
        tasks_out.escape_attr(opt.assignee);
        tasks_out << "\" userProvider=\"None\"/></t:Event>";
        if (!opt.due_utc.empty()) {
            tasks_out << "<t:Event time=\"";
            tasks_out.escape_attr(event_time);
            tasks_out << "\" id=\"" << ev_sched << "\">";
            emit_task_event_attribution(tasks_out, author);
            tasks_out << "<t:Schedule dueDate=\"";
            tasks_out.escape_attr(opt.due_utc);
            tasks_out << "\"/></t:Event>";
        }
        tasks_out << "</t:History></t:Task>";
    };

    if (tasks_blob.text().empty()) {
        tasks_out << "<t:Tasks xmlns:t=\"" << doc_tasks << "\">";
        emit_task();
        tasks_out << "</t:Tasks>";
    } else {
        Xml tx(*this, arena);
        if (auto r = tx.parse(tasks_blob.text()); !r) return std::unexpected(r.error());
        if (tx[0].ns != doc_tasks || tx[0].name != "Tasks") return bad_xml;
        uint32_t insert_at = tx[0].close;
        for (uint32_t i = 1; i < tx[0].next; i = tx[i].next) {
            if (tx[i].ns == doc_tasks && tx[i].name == "extLst") {
                insert_at = tx[i].begin;
                break;
            }
        }
        tasks_out << tx.span(0, tx[0].begin);
        tx.start(tasks_out, 0);
        tasks_out << tx.span(tx[0].open, insert_at);
        emit_task();
        tasks_out << tx.span(insert_at, tx[0].close);
        tx.finish(tasks_out, 0);
        tasks_out << tx.bytes.substr(tx[0].end);
    }
    if (!tasks_out.good()) return budget;
    if (auto r = upsert_word_part(candidate, *candidate.parts_, arena, story.uri, *tasks_uri, kTasksRel, kTasksMime,
                                  tasks_out.text()); !r)
        return std::unexpected(r.error());
    return publish_word_parts(writer, candidate);
}

auto Document::update_word_document_task(HybridTxEngine* writer, const WordDocumentTaskUpdate& opt) noexcept
    -> Expected<uint32_t> {
    using namespace word;
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (opt.task_id.empty()) return invalid;

    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());

    auto tasks_uri = exact_relationship(*this, arena, story.uri, kTasksRel);
    if (!tasks_uri) return std::unexpected(tasks_uri.error());
    if (tasks_uri->empty()) return stale;
    auto tblob = part(*tasks_uri, cancel);
    if (!tblob) return std::unexpected(tblob.error());

    Xml tx(*this, arena);
    if (auto r = tx.parse(tblob->text()); !r) return std::unexpected(r.error());
    if (tx[0].ns != doc_tasks || tx[0].name != "Tasks") return bad_xml;

    uint32_t task_idx = none;
    for (uint32_t i = 1; i < tx[0].next; i = tx[i].next) {
        if (tx[i].ns == doc_tasks && tx[i].name == "Task" && tx.attr(i, "id", {}) == opt.task_id) {
            if (task_idx != none) return conflict;
            task_idx = i;
        }
    }
    if (task_idx == none) return stale;

    uint32_t history_idx = none;
    uint32_t ext_idx = none;
    Text last_user;
    for (uint32_t i = task_idx + 1; i < tx[task_idx].next; i = tx[i].next) {
        if (tx[i].ns == doc_tasks && tx[i].name == "History") history_idx = i;
        if (tx[i].ns == doc_tasks && tx[i].name == "extLst" && ext_idx == none) ext_idx = i;
    }
    if (history_idx != none) {
        for (uint32_t i = history_idx + 1; i < tx[history_idx].next; ++i) {
            if (tx[i].ns == doc_tasks && tx[i].name == "Attribution") {
                Text u = tx.attr(i, "userName", {});
                if (!u.empty()) last_user = u;
            }
        }
    }
    Text actor = !opt.assignee.empty() ? opt.assignee : (last_user.empty() ? Text("OpenXML") : last_user);
    char now_buf[24]{};
    if (!format_utc_now(now_buf)) return conflict;
    Text event_time(now_buf);

    uint32_t seed = 100;
    Text ev_unassign, ev_assign;
    if (!opt.assignee.empty()) {
        auto g1 = allocate_task_guid(arena, tblob->text(), seed);
        auto g2 = allocate_task_guid(arena, tblob->text(), seed);
        if (!g1 || !g2) return conflict;
        ev_unassign = *g1;
        ev_assign = *g2;
    }
    auto ev_prog = allocate_task_guid(arena, tblob->text(), seed);
    if (!ev_prog) return conflict;

    Writer events(env);
    if (!opt.assignee.empty()) {
        events << "<t:Event time=\"";
        events.escape_attr(event_time);
        events << "\" id=\"" << ev_unassign << "\">";
        emit_task_event_attribution(events, actor);
        events << "<t:UnassignAll/></t:Event>"
               << "<t:Event time=\"";
        events.escape_attr(event_time);
        events << "\" id=\"" << ev_assign << "\">";
        emit_task_event_attribution(events, actor);
        events << "<t:Assign userId=\"";
        events.escape_attr(opt.assignee);
        events << "\" userName=\"";
        events.escape_attr(opt.assignee);
        events << "\" userProvider=\"None\"/></t:Event>";
    }
    events << "<t:Event time=\"";
    events.escape_attr(event_time);
    events << "\" id=\"" << *ev_prog << "\">";
    emit_task_event_attribution(events, actor);
    events << "<t:Progress percentComplete=\"" << (opt.done ? "100" : "0") << "\"/></t:Event>";
    if (!events.good()) return budget;

    Writer out(env);
    if (history_idx != none) {
        out << tx.span(0, tx[history_idx].begin);
        tx.start(out, history_idx);
        out << tx.span(tx[history_idx].open, tx[history_idx].close) << events.text();
        tx.finish(out, history_idx);
        out << tx.bytes.substr(tx[history_idx].end);
    } else {
        uint32_t insert_at = ext_idx != none ? tx[ext_idx].begin : tx[task_idx].close;
        out << tx.span(0, tx[task_idx].begin);
        tx.start(out, task_idx);
        out << tx.span(tx[task_idx].open, insert_at)
            << "<t:History>" << events.text() << "</t:History>"
            << tx.span(insert_at, tx[task_idx].close);
        tx.finish(out, task_idx);
        out << tx.bytes.substr(tx[task_idx].end);
    }
    if (!out.good()) return budget;
    if (auto r = write_xml(writer, *tasks_uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return 1u;
}

} // namespace ox
