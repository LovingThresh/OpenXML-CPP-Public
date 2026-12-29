/**
 * @file ReviewMedia.cpp
 * @brief Legacy notes, threaded comments and people.
 */

#include "SheetDrawingInternal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ox::sheet::media {

constexpr Text kMainNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

constexpr Text kCommentsRelType = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments";
constexpr Text kCommentsContentType = "application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml";

constexpr Text kThreadedNs = "http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments";
constexpr Text kThreadedRelType = "http://schemas.microsoft.com/office/2017/10/relationships/threadedComment";
constexpr Text kThreadedContentType = "application/vnd.ms-excel.threadedcomments+xml";
constexpr Text kPersonRelType = "http://schemas.microsoft.com/office/2017/10/relationships/person";
constexpr Text kPersonContentType = "application/vnd.ms-excel.person+xml";

void write_col_letters(Writer& w, uint32_t col0) noexcept {
    char buf[8];
    int n = 0;
    uint32_t c = col0 + 1;
    while (c > 0 && n < 8) {
        --c;
        buf[n++] = static_cast<char>('A' + (c % 26));
        c /= 26;
    }
    for (int i = n - 1; i >= 0; --i) w << Text(&buf[i], 1);
}

void write_cell_ref(Writer& w, uint32_t row0, uint32_t col0) noexcept {
    write_col_letters(w, col0);
    w << (row0 + 1);
}

Text make_guid_from_seed(uint64_t seed, char (&buf)[39]) noexcept {
    // Deterministic UUIDv4-formatted GUID string `{XXXXXXXX-XXXX-4XXX-8XXX-XXXXXXXXXXXX}`.
    uint64_t x = seed ^ 0x9E3779B97F4A7C15ULL;
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27; x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    uint64_t y = (seed + 1u) * 0x9E3779B97F4A7C15ULL;
    y ^= y >> 30; y *= 0xBF58476D1CE4E5B9ULL;
    y ^= y >> 27; y *= 0x94D049BB133111EBULL;
    y ^= y >> 31;
    const uint32_t d1 = static_cast<uint32_t>(x >> 32);
    const uint16_t d2 = static_cast<uint16_t>((x >> 16) & 0xFFFFu);
    const uint16_t d3 = static_cast<uint16_t>(0x4000u | (x & 0x0FFFu));
    const uint16_t d4 = static_cast<uint16_t>(0x8000u | ((y >> 48) & 0x3FFFu));
    const uint64_t d5 = y & 0xFFFFFFFFFFFFULL;
    std::snprintf(buf, sizeof(buf), "{%08X-%04X-%04X-%04X-%012llX}",
                  d1, static_cast<unsigned>(d2), static_cast<unsigned>(d3),
                  static_cast<unsigned>(d4), static_cast<unsigned long long>(d5));
    return Text(buf, 38);
}

} // namespace ox::sheet::media

namespace ox {

auto Document::manage_sheet_notes(HybridTxEngine* writer, Text locator,
                                  const SheetManageNotesOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (opt.action > 4) return invalid;
    const bool mutating = (opt.action == 0 || opt.action == 1 || opt.action == 4);
    if (mutating && fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    unsigned target_row = 0, target_col = 0;
    Text norm_cell;
    SlabArena arena(env.memory, Budget::staging);
    if (opt.action != 3) {
        if (opt.cell.empty() || !address(opt.cell, target_row, target_col)) return invalid;
        Writer cw(env);
        write_cell_ref(cw, target_row, target_col);
        if (!cw.good()) return budget;
        auto ck = keep(arena, cw.text());
        if (!ck) return std::unexpected(ck.error());
        norm_cell = *ck;
    }

    Text comments_uri = find_rel_target_by_type(*this, arena, ws.uri, kCommentsRelType, cancel);

    struct NoteEntry {
        Text ref;
        Text author;
        Text text;
    };
    Vec<Text> authors(env.memory, Budget::staging);
    Vec<NoteEntry> notes(env.memory, Budget::staging);

    if (!comments_uri.empty()) {
        if (auto blob = part(comments_uri, cancel); blob) {
            opc::XmlPull p;
            if (auto r = p.open(env.memory, blob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
            bool in_author = false, in_comment = false, in_t = false;
            String abuf(env.memory, Budget::staging);
            String tbuf(env.memory, Budget::staging);
            Text cur_ref;
            uint32_t cur_aid = 0;
            for (;;) {
                auto ev = p.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == Kind::Finished) break;
                if (ev->kind == Kind::Start) {
                    const Text loc = ev->local();
                    if (loc == "author") {
                        in_author = true;
                        abuf.truncate(0);
                    } else if (loc == "comment") {
                        in_comment = true;
                        auto rk = keep(arena, ev->attr("ref"));
                        if (!rk) return std::unexpected(rk.error());
                        cur_ref = *rk;
                        unsigned aid = 0;
                        cur_aid = number(ev->attr("authorId"), aid) ? aid : 0u;
                        tbuf.truncate(0);
                    } else if (in_comment && loc == "t") {
                        in_t = true;
                    }
                } else if (ev->kind == Kind::Text) {
                    if (in_author) {
                        if (auto r = p.append_text(*ev, abuf); !r) return std::unexpected(r.error());
                    } else if (in_t) {
                        if (auto r = p.append_text(*ev, tbuf); !r) return std::unexpected(r.error());
                    }
                } else if (ev->kind == Kind::End) {
                    const Text loc = ev->local();
                    if (in_author && loc == "author") {
                        in_author = false;
                        auto ak = keep(arena, Text(abuf.data(), abuf.size()));
                        if (!ak) return std::unexpected(ak.error());
                        if (!authors.push(*ak)) return budget;
                    } else if (in_t && loc == "t") {
                        in_t = false;
                    } else if (in_comment && loc == "comment") {
                        in_comment = false;
                        auto tk = keep(arena, Text(tbuf.data(), tbuf.size()));
                        if (!tk) return std::unexpected(tk.error());
                        Text auth = (cur_aid < authors.size()) ? authors[cur_aid] : Text{};
                        if (!notes.push(NoteEntry{cur_ref, auth, *tk})) return budget;
                    }
                }
            }
        }
    }

    // Read-only actions: LIST (3) and GET (2).
    if (opt.action == 3) return static_cast<uint32_t>(notes.size());
    if (opt.action == 2) {
        for (std::size_t i = 0; i < notes.size(); ++i) {
            if (eq_ascii(notes[i].ref, norm_cell)) return 1u;
        }
        return stale;
    }

    // Mutating actions: ADD (0), UPDATE (1), DELETE (4).
    std::size_t found_idx = notes.size();
    for (std::size_t i = 0; i < notes.size(); ++i) {
        if (eq_ascii(notes[i].ref, norm_cell)) {
            found_idx = i;
            break;
        }
    }

    if (opt.action == 0) {
        if (opt.text.empty()) return invalid;
        if (found_idx < notes.size()) return invalid;
        const Text auth = opt.author.empty() ? Text("Author") : opt.author;
        if (!notes.push(NoteEntry{norm_cell, auth, opt.text})) return budget;
    } else if (opt.action == 1) {
        if (opt.text.empty()) return invalid;
        if (found_idx >= notes.size()) return stale;
        notes[found_idx].text = opt.text;
        if (!opt.author.empty()) notes[found_idx].author = opt.author;
    } else if (opt.action == 4) {
        if (found_idx >= notes.size()) return stale;
        for (std::size_t i = found_idx + 1; i < notes.size(); ++i) notes[i - 1] = notes[i];
        notes.truncate(notes.size() - 1);
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    // Build deduplicated author table.
    Vec<Text> out_authors(env.memory, Budget::staging);
    auto get_author_id = [&](Text a) noexcept -> uint32_t {
        Text eff = a.empty() ? Text("Author") : a;
        for (std::size_t i = 0; i < out_authors.size(); ++i) {
            if (out_authors[i] == eff) return static_cast<uint32_t>(i);
        }
        (void)out_authors.push(eff);
        return static_cast<uint32_t>(out_authors.size() - 1);
    };

    Vec<uint32_t> note_author_ids(env.memory, Budget::staging);
    for (std::size_t i = 0; i < notes.size(); ++i) {
        if (!note_author_ids.push(get_author_id(notes[i].author))) return budget;
    }

    Writer cxml(env);
    cxml << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
         << "<comments xmlns=\"" << kMainNs << "\"><authors>";
    for (std::size_t i = 0; i < out_authors.size(); ++i) {
        cxml << "<author>";
        write_xml_escaped(cxml, out_authors[i]);
        cxml << "</author>";
    }
    cxml << "</authors><commentList>";
    for (std::size_t i = 0; i < notes.size(); ++i) {
        cxml << "<comment ref=\"" << notes[i].ref << "\" authorId=\"" << note_author_ids[i] << "\"><text><t>";
        write_xml_escaped(cxml, notes[i].text);
        cxml << "</t></text></comment>";
    }
    cxml << "</commentList></comments>";
    if (!cxml.good()) return budget;

    if (comments_uri.empty()) {
        const uint32_t idx = next_numbered_part_index(*this, "xl/comments", ".xml");
        char ubuf[64], tbuf[64], ctbuf[64];
        const int un = std::snprintf(ubuf, sizeof(ubuf), "xl/comments%u.xml", idx);
        const int tn = std::snprintf(tbuf, sizeof(tbuf), "../comments%u.xml", idx);
        const int cn = std::snprintf(ctbuf, sizeof(ctbuf), "/xl/comments%u.xml", idx);
        auto uk = keep(arena, Text(ubuf, static_cast<std::size_t>(un)));
        if (!uk) return std::unexpected(uk.error());
        comments_uri = *uk;
        if (auto r = upsert_part_bytes(*this, parts_, comments_uri, kCommentsContentType, cxml.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = ensure_content_type_override(*this, parts_, Text(ctbuf, static_cast<std::size_t>(cn)),
                                                  kCommentsContentType, cancel); !r) {
            return std::unexpected(r.error());
        }
        Text rid;
        if (auto r = append_relationship(*this, parts_, arena, ws.uri, kCommentsRelType,
                                         Text(tbuf, static_cast<std::size_t>(tn)), rid, cancel); !r) {
            return std::unexpected(r.error());
        }
        ++revision;
    } else {
        if (auto r = write_xml(writer, comments_uri, cxml.text(), cancel); !r) return std::unexpected(r.error());
    }
    return 1u;
}

auto Document::manage_sheet_threaded_comments(HybridTxEngine* writer, Text locator,
                                              const SheetManageThreadedCommentsOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace sheet;
    using namespace sheet::media;
    if (cancel.requested()) return cancelled;
    if (opt.action > 3) return invalid;
    const bool mutating = (opt.action != 2);
    if (mutating && fragment) return std::unexpected(InternalError::ReadOnly);
    if (!packaged() || !parts_) return stale;

    Worksheet ws(*this);
    if (auto r = ws.open(locator); !r) return std::unexpected(r.error());

    SlabArena arena(env.memory, Budget::staging);
    Text tc_uri = find_rel_target_by_type(*this, arena, ws.uri, kThreadedRelType, cancel);

    struct PersonEntry {
        Text id;
        Text display_name;
    };
    Vec<PersonEntry> persons(env.memory, Budget::staging);
    const Text person_uri = "xl/persons/person.xml";
    if (auto pblob = part(person_uri, cancel); pblob) {
        opc::XmlPull pp;
        if (pp.open(env.memory, pblob->text(), {.cancel = cancel})) {
            for (;;) {
                auto ev = pp.next();
                if (!ev || ev->kind == Kind::Finished) break;
                if (ev->kind == Kind::Start && ev->local() == "person") {
                    auto ik = keep(arena, ev->attr("id"));
                    auto dk = keep(arena, ev->attr("displayName"));
                    if (!ik || !dk) return budget;
                    if (!persons.push(PersonEntry{*ik, *dk})) return budget;
                }
            }
        }
    }

    struct ThreadedEntry {
        Text ref;
        Text dt;
        Text person_id;
        Text id;
        Text parent_id;
        bool has_done{};
        bool done{};
        Text text;
    };
    Vec<ThreadedEntry> items(env.memory, Budget::staging);
    if (!tc_uri.empty()) {
        if (auto tblob = part(tc_uri, cancel); tblob) {
            opc::XmlPull tp;
            if (auto r = tp.open(env.memory, tblob->text(), {.cancel = cancel}); !r) return std::unexpected(r.error());
            bool in_tc = false, in_text = false;
            ThreadedEntry cur{};
            String tbuf(env.memory, Budget::staging);
            for (;;) {
                auto ev = tp.next();
                if (!ev) return std::unexpected(ev.error());
                if (ev->kind == Kind::Finished) break;
                if (ev->kind == Kind::Start) {
                    const Text loc = ev->local();
                    if (loc == "threadedComment") {
                        in_tc = true;
                        cur = ThreadedEntry{};
                        if (auto k = keep(arena, ev->attr("ref")); k) cur.ref = *k;
                        if (auto k = keep(arena, ev->attr("dT")); k) cur.dt = *k;
                        if (auto k = keep(arena, ev->attr("personId")); k) cur.person_id = *k;
                        if (auto k = keep(arena, ev->attr("id")); k) cur.id = *k;
                        if (auto k = keep(arena, ev->attr("parentId")); k) cur.parent_id = *k;
                        const Text d = ev->attr("done");
                        if (!d.empty()) {
                            cur.has_done = true;
                            cur.done = (d == "1" || eq_ascii(d, "true"));
                        }
                        tbuf.truncate(0);
                    } else if (in_tc && loc == "text") {
                        in_text = true;
                    }
                } else if (ev->kind == Kind::Text && in_text) {
                    if (auto r = tp.append_text(*ev, tbuf); !r) return std::unexpected(r.error());
                } else if (ev->kind == Kind::End) {
                    const Text loc = ev->local();
                    if (in_text && loc == "text") {
                        in_text = false;
                    } else if (in_tc && loc == "threadedComment") {
                        in_tc = false;
                        auto tk = keep(arena, Text(tbuf.data(), tbuf.size()));
                        if (!tk) return std::unexpected(tk.error());
                        cur.text = *tk;
                        if (!items.push(cur)) return budget;
                    }
                }
            }
        }
    }

    // LIST (2)
    if (opt.action == 2) return static_cast<uint32_t>(items.size());

    auto ensure_person = [&](Text author) noexcept -> Expected<Text> {
        const Text name = author.empty() ? Text("Author") : author;
        for (std::size_t i = 0; i < persons.size(); ++i) {
            if (eq_ascii(persons[i].display_name, name)) return persons[i].id;
        }
        char gbuf[39];
        const Text gid = make_guid_from_seed(0x1000u + persons.size(), gbuf);
        auto ik = keep(arena, gid);
        auto nk = keep(arena, name);
        if (!ik || !nk) return budget;
        if (!persons.push(PersonEntry{*ik, *nk})) return budget;
        return *ik;
    };

    auto count_id_matches = [&](Text id) noexcept -> std::size_t {
        std::size_t n = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (eq_ascii(items[i].id, id)) ++n;
        }
        return n;
    };

    auto allocate_unique_comment_id = [&]() noexcept -> Expected<Text> {
        for (std::size_t attempt = 0; attempt < items.size() + 64u; ++attempt) {
            char gbuf[39];
            const Text candidate = make_guid_from_seed(0x5000u + items.size() + attempt, gbuf);
            if (count_id_matches(candidate) == 0) {
                return keep(arena, candidate);
            }
        }
        return std::unexpected(InternalError::Conflict);
    };

    bool persons_dirty = false;

    if (opt.action == 0) { // ADD
        unsigned row = 0, col = 0;
        if (opt.cell.empty() || !address(opt.cell, row, col) || opt.text.empty()) return invalid;
        if (!opt.comment_id.empty() && count_id_matches(opt.comment_id) > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        Writer cw(env);
        write_cell_ref(cw, row, col);
        if (!cw.good()) return budget;
        auto rk = keep(arena, cw.text());
        if (!rk) return std::unexpected(rk.error());

        Text cid = opt.comment_id;
        if (cid.empty()) {
            auto ck = allocate_unique_comment_id();
            if (!ck) return std::unexpected(ck.error());
            cid = *ck;
        }

        const std::size_t prev_p = persons.size();
        auto pid = ensure_person(opt.author);
        if (!pid) return std::unexpected(pid.error());
        persons_dirty = (persons.size() != prev_p) || !parts_->find(person_uri);

        ThreadedEntry entry{};
        entry.ref = *rk;
        entry.dt = opt.timestamp_utc.empty() ? Text("2026-01-01T00:00:00.00") : opt.timestamp_utc;
        entry.person_id = *pid;
        entry.id = cid;
        entry.has_done = opt.has_done;
        entry.done = opt.done;
        entry.text = opt.text;
        if (!items.push(entry)) return budget;
    } else if (opt.action == 1) { // REPLY
        if (opt.parent_comment_id.empty() || opt.text.empty()) return invalid;
        std::size_t pidx = items.size();
        std::size_t pmatches = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (eq_ascii(items[i].id, opt.parent_comment_id)) {
                pidx = i;
                ++pmatches;
            }
        }
        if (pmatches == 0) return stale;
        if (pmatches > 1) return std::unexpected(InternalError::Conflict);
        if (!opt.comment_id.empty() && count_id_matches(opt.comment_id) > 0) {
            return std::unexpected(InternalError::Conflict);
        }
        Text ref = items[pidx].ref;
        if (!opt.cell.empty()) {
            unsigned row = 0, col = 0;
            if (!address(opt.cell, row, col)) return invalid;
            Writer cw(env);
            write_cell_ref(cw, row, col);
            if (!cw.good()) return budget;
            auto rk = keep(arena, cw.text());
            if (!rk) return std::unexpected(rk.error());
            ref = *rk;
        }
        Text cid = opt.comment_id;
        if (cid.empty()) {
            auto ck = allocate_unique_comment_id();
            if (!ck) return std::unexpected(ck.error());
            cid = *ck;
        }

        const std::size_t prev_p = persons.size();
        auto pid = ensure_person(opt.author);
        if (!pid) return std::unexpected(pid.error());
        persons_dirty = (persons.size() != prev_p) || !parts_->find(person_uri);

        ThreadedEntry entry{};
        entry.ref = ref;
        entry.dt = opt.timestamp_utc.empty() ? Text("2026-01-01T00:00:00.00") : opt.timestamp_utc;
        entry.person_id = *pid;
        entry.id = cid;
        entry.parent_id = items[pidx].id;
        entry.text = opt.text;
        if (!items.push(entry)) return budget;
    } else if (opt.action == 3) { // SET_DONE
        if (opt.comment_id.empty()) return invalid;
        std::size_t idx = items.size();
        std::size_t matches = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (eq_ascii(items[i].id, opt.comment_id)) {
                idx = i;
                ++matches;
            }
        }
        if (matches == 0) return stale;
        if (matches > 1) return std::unexpected(InternalError::Conflict);
        items[idx].has_done = true;
        items[idx].done = opt.has_done ? opt.done : true;
    }

    if (writer) {
        if (auto r = writer->before_structural(*this, cancel); !r) return std::unexpected(r.error());
    }

    if (persons_dirty) {
        Writer pw(env);
        pw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           << "<personList xmlns=\"" << kThreadedNs << "\">";
        for (std::size_t i = 0; i < persons.size(); ++i) {
            pw << "<person displayName=\"";
            write_xml_escaped(pw, persons[i].display_name);
            pw << "\" id=\"";
            write_xml_escaped(pw, persons[i].id);
            pw << "\" userId=\"";
            write_xml_escaped(pw, persons[i].display_name);
            pw << "\" providerId=\"None\"/>";
        }
        pw << "</personList>";
        if (!pw.good()) return budget;
        if (auto r = upsert_part_bytes(*this, parts_, person_uri, kPersonContentType, pw.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = ensure_content_type_override(*this, parts_, "/xl/persons/person.xml", kPersonContentType, cancel); !r) {
            return std::unexpected(r.error());
        }
        Text prid;
        if (auto r = append_relationship(*this, parts_, arena, "xl/workbook.xml", kPersonRelType,
                                         "persons/person.xml", prid, cancel); !r) {
            return std::unexpected(r.error());
        }
    }

    Writer tw(env);
    tw << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
       << "<ThreadedComments xmlns=\"" << kThreadedNs << "\">";
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        tw << "<threadedComment ref=\"" << it.ref << "\" dT=\"";
        write_xml_escaped(tw, it.dt);
        tw << "\" personId=\"";
        write_xml_escaped(tw, it.person_id);
        tw << "\" id=\"";
        write_xml_escaped(tw, it.id);
        tw << "\"";
        if (!it.parent_id.empty()) {
            tw << " parentId=\"";
            write_xml_escaped(tw, it.parent_id);
            tw << "\"";
        }
        if (it.has_done) {
            tw << " done=\"" << (it.done ? "1" : "0") << "\"";
        }
        tw << "><text>";
        write_xml_escaped(tw, it.text);
        tw << "</text></threadedComment>";
    }
    tw << "</ThreadedComments>";
    if (!tw.good()) return budget;

    if (tc_uri.empty()) {
        const uint32_t next_idx = next_numbered_part_index(*this, "xl/threadedComments/threadedComment", ".xml");
        char ubuf[80], tbuf[80], ctbuf[80];
        const int un = std::snprintf(ubuf, sizeof(ubuf), "xl/threadedComments/threadedComment%u.xml", next_idx);
        const int tn = std::snprintf(tbuf, sizeof(tbuf), "../threadedComments/threadedComment%u.xml", next_idx);
        const int cn = std::snprintf(ctbuf, sizeof(ctbuf), "/xl/threadedComments/threadedComment%u.xml", next_idx);
        auto uk = keep(arena, Text(ubuf, static_cast<std::size_t>(un)));
        if (!uk) return std::unexpected(uk.error());
        tc_uri = *uk;
        if (auto r = upsert_part_bytes(*this, parts_, tc_uri, kThreadedContentType, tw.text(), cancel); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = ensure_content_type_override(*this, parts_, Text(ctbuf, static_cast<std::size_t>(cn)),
                                                  kThreadedContentType, cancel); !r) {
            return std::unexpected(r.error());
        }
        Text rid;
        if (auto r = append_relationship(*this, parts_, arena, ws.uri, kThreadedRelType,
                                         Text(tbuf, static_cast<std::size_t>(tn)), rid, cancel); !r) {
            return std::unexpected(r.error());
        }
        ++revision;
    } else {
        if (auto r = write_xml(writer, tc_uri, tw.text(), cancel); !r) return std::unexpected(r.error());
    }
    return 1u;
}

} // namespace ox
