/**
 * @file FieldScan.cpp
 * @brief Scan and index fields, map instruction runs and collect bookmarks.
 */

#include "FieldScan.hpp"

namespace ox::word_styles {

// ---------------------------------------------------------------------------
// Field scanner (simple + complex fields in word/document.xml)
// ---------------------------------------------------------------------------

bool is_word_bool_true(Text v) noexcept {
    return v == "1" || eq_ascii(v, "true") || eq_ascii(v, "on");
}

// Pair the decoded attribute with its original qualified spelling. Namespace
// declarations are present in the start tag but absent from Event::attributes.
struct FieldAttribute { Text raw{}, value{}; };

struct FieldAttributes {
    FieldAttribute instr, dirty, lock, anchor;
    explicit FieldAttributes(const opc::Event& e) noexcept {
        const auto start = e.bytes.find_first_of(" \t\r\n/>", 1);
        if (start == Text::npos) return;
        size_t index = 0;
        word::each_attribute(e.bytes.substr(start), [&](Text name, Text raw) {
            if (name == "xmlns" || name.starts_with("xmlns:") || index >= e.attributes.size()) return;
            const auto [key, value] = e.attributes[index++];
            const auto sep = key.rfind('\x1f');
            if (sep != Text::npos && key.substr(0, sep) != e.ns()) return;
            const auto local = key.substr(sep + 1);
            auto set = [&](FieldAttribute& attr) {
                if (sep != Text::npos || attr.raw.empty()) attr = {raw, value};
            };
            if (local == "instr") set(instr);
            else if (local == "dirty") set(dirty);
            else if (local == "fldLock") set(lock);
            else if (local == "anchor" && sep != Text::npos) set(anchor);
        });
    }
};

auto scan_document_fields(Environment& env, Text doc_xml, SlabArena& arena, Vec<ScannedField>& out, Cancel token,
                          Vec<InstrPiece>* out_instr_pieces, ReferenceEdits* edits) noexcept
    -> Expected<void> {
    StylePull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = token}); !r) return r;
    const char* const base = doc_xml.data();
    bool in_body = false;
    unsigned body_depth = 0;
    bool in_p = false;
    unsigned p_depth = 0;
    int32_t cur_para_idx = -1;
    unsigned textbox_depth = 0;

    struct ActiveField {
        ScannedField field{};
        unsigned simple_depth{};
        String instr;
        String cache;
        Vec<InstrPiece> pieces;
        explicit ActiveField(Environment& e) noexcept
            : instr(e.memory, Budget::staging), cache(e.memory, Budget::staging),
              pieces(e.memory, Budget::staging) {}

        bool in_result() const noexcept { return !field.is_complex || field.has_separate; }
    };
    Vec<ActiveField> stack(env.memory, Budget::staging);
    std::size_t first_closed_in_run = 0;
    unsigned end_fldchar_depth = 0;
    unsigned sep_fldchar_depth = 0;

    auto close_field = [&](std::size_t close_start, std::size_t end) -> Expected<void> {
        auto& current = stack[stack.size() - 1];
        auto& field = current.field;
        if (field.is_complex) {
            field.end_fldchar_end = end;
            if (current.instr.size()) {
                auto raw_i = copy_text(arena, Text(current.instr.data(), current.instr.size()));
                if (!raw_i) return std::unexpected(raw_i.error());
                field.code = word::FieldInstruction::parse(*raw_i);
            }
            field.instr_piece_count = current.pieces.size();
            if (out_instr_pieces && field.instr_piece_count) {
                field.first_instr_piece = out_instr_pieces->size();
                for (std::size_t k = 0; k < current.pieces.size(); ++k) {
                    if (!out_instr_pieces->push(current.pieces[k]))
                        return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        } else {
            field.close_start_byte = close_start;
            field.end_byte = end;
            field.simple_empty_tag = field.open_tag.ends_with("/>");
        }
        if (edits) {
            // A rename needs only the current instruction, not the result
            // text, document-order IDs or an array of all fields.
            if (auto r = edits->add(field, current.pieces); !r) return r;
            stack.truncate(stack.size() - 1);
            return {};
        }
        if (current.cache.size()) {
            auto cache = copy_text(arena, Text(current.cache.data(), current.cache.size()));
            if (!cache) return std::unexpected(cache.error());
            field.cached_text = *cache;
            if (stack.size() > 1) {
                auto& parent = stack[stack.size() - 2];
                if (parent.in_result() && !parent.cache.append(cache->data(), cache->size())) {
                    return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        }
        if (!out.push(field)) return std::unexpected(InternalError::BudgetExceeded);
        stack.truncate(stack.size() - 1);
        return {};
    };

    bool in_run = false;
    unsigned run_depth = 0;
    std::size_t run_start_byte = 0;
    Text cur_run_open_tag{};
    Text cur_run_rpr{};
    bool in_run_rpr = false;
    unsigned run_rpr_depth = 0;
    std::size_t run_rpr_start = 0;
    bool in_instr_text = false;
    bool in_t = false;
    bool wait_sep_run_close = false;
    std::size_t sep_fldchar_end_byte = 0;
    std::size_t pending_sep_stack_idx = 0;
    std::size_t cur_instr_begin = 0, cur_instr_open = 0, cur_instr_off = 0;
    std::size_t cur_t_begin = 0, cur_t_open = 0;

    for (;;) {
        if (token.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!is_word_ns(e->ns()) && e->kind != Kind::Text) continue;

        if (!in_body) {
            if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "body") {
                in_body = true;
                body_depth = e->depth;
            }
            continue;
        }
        if (e->kind == Kind::End && e->depth == body_depth && is_word_ns(e->ns()) && e->local() == "body") {
            break;
        }

        if (e->kind == Kind::Start && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (edits && loc == "txbxContent" && !textbox_depth) textbox_depth = e->depth;
            if (edits && !textbox_depth && loc == "hyperlink") {
                const auto attr = FieldAttributes(*e).anchor;
                if (!attr.value.empty() && eq_ascii(attr.value, edits->from)) {
                    if (!edits->patches.push(word::BookmarkPatch::attribute(doc_xml, attr.raw, {}, edits->to, {})))
                        return word::budget;
                    ++edits->count;
                }
            }
            if (loc == "p" && !in_p) {
                in_p = true;
                p_depth = e->depth;
                ++cur_para_idx;
            } else if (loc == "r" && !in_run) {
                in_run = true;
                run_depth = e->depth;
                first_closed_in_run = out.size();
                run_start_byte = static_cast<std::size_t>(e->bytes.data() - base);
                cur_run_open_tag = e->bytes;
                cur_run_rpr = {};
            } else if (in_run && !in_run_rpr && loc == "rPr" && e->depth == run_depth + 1) {
                in_run_rpr = true;
                run_rpr_depth = e->depth;
                run_rpr_start = static_cast<std::size_t>(e->bytes.data() - base);
            } else if (loc == "fldSimple" || (loc == "fldChar" && in_run && eq_ascii(w_attr(*e, "fldCharType"), "begin"))) {
                ActiveField current(env);
                auto& field = current.field;
                field.is_complex = loc == "fldChar";
                field.word_ns = (e->ns() == kWordStrictNs) ? kWordStrictNs : kWordNs;
                {
                    const auto colon = e->bytes.find(':');
                    const auto end = e->bytes.find_first_of(" />\t\r\n", 1);
                    if (colon != Text::npos && colon < end) field.prefix = e->bytes.substr(1, colon - 1);
                }
                field.para_index = cur_para_idx >= 0 ? static_cast<uint32_t>(cur_para_idx) : 0u;
                field.nested = stack.size() > 0;
                if (field.nested) stack[stack.size() - 1].field.nested = true;
                const FieldAttributes attrs(*e);
                field.is_locked = is_word_bool_true(attrs.lock.value);
                field.is_dirty = is_word_bool_true(attrs.dirty.value);
                field.dirty_attr = attrs.dirty.raw;
                const auto offset = static_cast<std::size_t>(e->bytes.data() - base);
                const auto open_end = offset + e->bytes.size();
                if (field.is_complex) {
                    field.start_byte = run_start_byte;
                    field.begin_fldchar_start = offset;
                    field.begin_fldchar_end = open_end;
                    field.begin_fldchar_tag = e->bytes;
                    field.start_run_open_tag = cur_run_open_tag;
                    field.start_run_rpr = cur_run_rpr;
                } else {
                    field.start_byte = offset;
                    field.open_end_byte = open_end;
                    field.open_tag = e->bytes;
                    current.simple_depth = e->depth;
                    field.instr_attr = attrs.instr.raw;
                    auto instr = copy_text(arena, attrs.instr.value);
                    if (!instr) return std::unexpected(instr.error());
                    field.code = word::FieldInstruction::parse(*instr);
                }
                if (!stack.push(std::move(current))) return std::unexpected(InternalError::BudgetExceeded);
            } else if (stack.size()) {
                auto& current = stack[stack.size() - 1];
                auto& field = current.field;
                if (loc == "fldChar" && in_run && field.is_complex) {
                    const Text type = w_attr(*e, "fldCharType");
                    if (eq_ascii(type, "separate")) {
                        field.has_separate = true;
                        sep_fldchar_depth = e->depth;
                        sep_fldchar_end_byte = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                        field.sep_run_end = sep_fldchar_end_byte;
                        wait_sep_run_close = true;
                        pending_sep_stack_idx = stack.size() - 1;
                    } else if (eq_ascii(type, "end")) {
                        field.cross_paragraph = static_cast<uint32_t>(cur_para_idx) != field.para_index;
                        field.end_run_open_tag = cur_run_open_tag;
                        field.end_run_rpr = cur_run_rpr;
                        field.end_run_start = run_start_byte;
                        end_fldchar_depth = e->depth;
                    }
                } else if (loc == "instrText" && !current.in_result()) {
                    in_instr_text = true;
                    cur_instr_begin = static_cast<std::size_t>(e->bytes.data() - base);
                    cur_instr_open = cur_instr_begin + e->bytes.size();
                    cur_instr_off = current.instr.size();
                } else if ((loc == "br" || loc == "cr") && current.in_result()) {
                    field.multiline = true;
                } else if (!edits && loc == "t" && current.in_result()) {
                    in_t = true;
                    cur_t_begin = static_cast<std::size_t>(e->bytes.data() - base);
                    cur_t_open = cur_t_begin + e->bytes.size();
                    if (field.result_t_count == 0) {
                        field.result_t_begin = cur_t_begin;
                        field.result_t_open = cur_t_open;
                    }
                    ++field.result_t_count;
                    if (field.cache_rpr.empty()) field.cache_rpr = cur_run_rpr;
                }
            }
        } else if (e->kind == Kind::Text && stack.size() && (in_instr_text || in_t)) {
            auto& current = stack[stack.size() - 1];
            if (auto r = pull.append_text(*e, in_instr_text ? current.instr : current.cache); !r) return r;
        } else if (e->kind == Kind::End && is_word_ns(e->ns())) {
            const Text loc = e->local();
            const std::size_t ev_begin = static_cast<std::size_t>(e->bytes.data() - base);
            const std::size_t ev_end = ev_begin + e->bytes.size();
            if (textbox_depth && e->depth == textbox_depth && loc == "txbxContent") textbox_depth = 0;
            if (in_p && loc == "p" && e->depth == p_depth) {
                in_p = false;
            } else if (in_run_rpr && loc == "rPr" && e->depth == run_rpr_depth) {
                cur_run_rpr = doc_xml.substr(run_rpr_start, ev_end - run_rpr_start);
                in_run_rpr = false;
            } else if (loc == "fldChar" && e->depth == sep_fldchar_depth && sep_fldchar_depth) {
                sep_fldchar_end_byte = ev_end;
                if (pending_sep_stack_idx < stack.size()) {
                    stack[pending_sep_stack_idx].field.sep_run_end = ev_end;
                }
                sep_fldchar_depth = 0;
            } else if (loc == "fldChar" && e->depth == end_fldchar_depth && stack.size()) {
                if (auto r = close_field(ev_begin, ev_end); !r) return r;
                end_fldchar_depth = 0;
            } else if (loc == "instrText" && in_instr_text) {
                in_instr_text = false;
                if ((out_instr_pieces || edits) && stack.size()) {
                    auto& current = stack[stack.size() - 1];
                    const auto length = current.instr.size() - cur_instr_off;
                    if (length && !current.pieces.push({cur_instr_begin, cur_instr_open, ev_begin, ev_end,
                                                        cur_instr_off, length})) return word::budget;
                }
            } else if (loc == "t" && in_t) {
                in_t = false;
                if (stack.size()) {
                    auto& field = stack[stack.size() - 1].field;
                    if (field.result_t_count == 1) {
                        field.result_t_close = ev_begin;
                        field.result_t_end = ev_end;
                        field.result_t_empty = (ev_end == cur_t_open);
                    }
                }
            } else if (loc == "fldSimple" && stack.size() && stack[stack.size() - 1].simple_depth == e->depth) {
                if (auto r = close_field(ev_begin, ev_end); !r) return r;
            } else if (loc == "r" && in_run && e->depth == run_depth) {
                if (wait_sep_run_close && pending_sep_stack_idx < stack.size()) {
                    stack[pending_sep_stack_idx].field.sep_run_end = ev_end;
                    wait_sep_run_close = false;
                }
                // A run can close multiple fields or start another after an end marker.
                for (std::size_t i = first_closed_in_run; i < out.size(); ++i) {
                    if (out[i].is_complex) out[i].end_byte = ev_end;
                }
                in_run = false;
                cur_run_open_tag = {};
                cur_run_rpr = {};
            }
        }
    }
    if (edits && stack.size()) {
        // A matching, unterminated complex field cannot safely be retargeted.
        for (size_t i = 0; i < stack.size(); ++i) {
            const auto& instr = stack[i].instr;
            if (!instr.size()) continue;
            const auto code = word::FieldInstruction::parse(Text(instr.data(), instr.size()));
            if (!code.external && code.has_bookmark() && eq_ascii(code.target, edits->from))
                return word::conflict;
        }
    }
    if (out.size() > 1) {
        auto earlier = [](const ScannedField& a, const ScannedField& b) {
            const auto left = a.is_complex ? a.begin_fldchar_start : a.start_byte;
            const auto right = b.is_complex ? b.begin_fldchar_start : b.start_byte;
            return left < right;
        };
        // Only nested fields can finish out of source order.
        if (!std::is_sorted(out.data(), out.data() + out.size(), earlier))
            std::sort(out.data(), out.data() + out.size(), earlier);
    }
    for (std::size_t i = 0; i < out.size(); ++i) out[i].field_index = static_cast<uint32_t>(i);
    return {};
}

// Absolute f:N / fld:N and paragraph-local <block>:fN selectors share the scanner's document order.
auto resolve_field(Text fid, const Vec<ScannedField>& fields, const Vec<BodyParaSpan>& paras)
    noexcept -> Expected<uint32_t> {
    uint32_t idx{};
    auto split = fid.rfind(":f");
    std::size_t prefix_len = 2;
    if (split != Text::npos && fid.substr(split).starts_with(":fld")) {
        prefix_len = 4;
    }
    if (split != Text::npos && (split + prefix_len < fid.size())) {
        if (split == 3 && (eq_ascii(fid.substr(0, 3), "fld"))) {
            // Top-level "fld:N"
            if (parse_u32(fid.substr(4), idx) && idx < fields.size()) return idx;
            return std::unexpected(InternalError::Stale);
        }
        auto p = resolve_para_index(paras, fid.substr(0, split));
        if (!p) return std::unexpected(p.error());
        if (parse_u32(fid.substr(split + prefix_len), idx)) {
            for (uint32_t i = 0; i < fields.size(); ++i)
                if (fields[i].para_index == *p && idx-- == 0) return i;
        }
    } else {
        if (fid.starts_with("fld:") || fid.starts_with("FLD:")) fid.remove_prefix(4);
        else if (fid.starts_with("f:") || fid.starts_with("F:")) fid.remove_prefix(2);
        if (parse_u32(fid, idx) && idx < fields.size()) return idx;
    }
    return std::unexpected(InternalError::Stale);
}

void write_run_start(Writer& w, Text prefix, Text ns) noexcept {
    const Text pfx = expanded_word_prefix(prefix);
    write_word_start(w, pfx, "r");
    if (prefix.empty() && !ns.empty()) write_xmlns_word(w, ns);
    w << ">";
}

// Closes a run whose opening tag was synthesized via write_run_start(w, prefix, ...).
void write_run_close_tag(Writer& w, Text prefix) noexcept {
    write_word_end(w, expanded_word_prefix(prefix), "r");
}

void write_text_run(Writer& w, Text prefix, Text ns, Text rpr, Text value) noexcept {
    const Text pfx = expanded_word_prefix(prefix);
    write_run_start(w, prefix, ns);
    w << rpr;
    write_word_start(w, pfx, "t");
    w << R"( xml:space="preserve">)";
    write_xml_escaped(w, value);
    write_word_end(w, pfx, "t");
    write_run_close_tag(w, prefix);
}

void write_complex_field_runs(Writer& w, Text prefix, Text ns, Text instruction, Text cached_text,
                              Text cache_rpr) noexcept {
    const Text pfx = expanded_word_prefix(prefix);
    const Text emit_ns = prefix.empty() ? ns : Text{};
    write_run_start(w, prefix, emit_ns);
    write_word_start(w, pfx, "fldChar");
    w << " ";
    write_word_attr(w, pfx, "fldCharType");
    w << R"(="begin"/>)";
    write_run_close_tag(w, prefix);

    write_run_start(w, prefix, emit_ns);
    write_word_start(w, pfx, "instrText");
    w << R"( xml:space="preserve"> )";
    write_xml_escaped(w, instruction);
    w << " ";
    write_word_end(w, pfx, "instrText");
    write_run_close_tag(w, prefix);

    write_run_start(w, prefix, emit_ns);
    write_word_start(w, pfx, "fldChar");
    w << " ";
    write_word_attr(w, pfx, "fldCharType");
    w << R"(="separate"/>)";
    write_run_close_tag(w, prefix);

    if (!cached_text.empty()) {
        write_text_run(w, prefix, emit_ns, cache_rpr, cached_text);
    }

    write_run_start(w, prefix, emit_ns);
    write_word_start(w, pfx, "fldChar");
    w << " ";
    write_word_attr(w, pfx, "fldCharType");
    w << R"(="end"/>)";
    write_run_close_tag(w, prefix);
}

auto field_index(PackageRoot& root, Environment& env, const Blob& source, Cancel cancel, bool pieces)
    noexcept -> Expected<SharedPage<word::FieldIndex>> {
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    std::lock_guard lock(root.field_gate);
    const auto* old = root.fields.get();
    if (old && old->source.bytes().data() == source.bytes().data() && (!pieces || old->with_pieces))
        return root.fields;

    SharedPage<word::FieldIndex> page;
    auto fresh = page.initialize(env.memory);
    if (!fresh) return std::unexpected(fresh.error());
    auto& data = **fresh;
    data.source = source;
    data.with_pieces = pieces;
    if (auto r = scan_document_fields(env, source.text(), data.arena, data.fields, cancel,
                                      pieces ? &data.pieces : nullptr); !r) return std::unexpected(r.error());
    root.fields = page;
    return page;
}

auto collect_document_bookmarks(Environment& env, Text doc_xml, SlabArena& arena, Vec<DocBookmarkRec>& out,
                                Vec<uint32_t>* footnote_refs, Vec<uint32_t>* endnote_refs, Cancel cancel) noexcept
    -> Expected<void> {
    struct ActiveBm {
        Text raw_id{};
        std::size_t rec_idx{};
        String text;
        explicit ActiveBm(Environment& e) noexcept : text(e.memory, Budget::staging) {}
    };
    Vec<ActiveBm> active(env.memory, Budget::staging);
    String chunk(env.memory, Budget::staging);
    StylePull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = cancel}); !r) return r;
    bool in_t = false;
    unsigned depth = 0;
    uint32_t ordinal = 0;
    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (e->kind == Kind::Start && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (loc == "p" && !depth) {
                depth = e->depth;
                ++ordinal;
            } else if (loc == "bookmarkStart") {
                const Text id_s = w_attr(*e, "id");
                const Text nm = w_attr(*e, "name");
                DocBookmarkRec br{};
                if (depth) br.paragraph = ordinal - 1;
                uint32_t id_v = 0;
                if (parse_u32(id_s, id_v)) { br.has_id = true; br.id = id_v; }
                if (!nm.empty()) {
                    auto cp = copy_text(arena, nm);
                    if (!cp) return std::unexpected(cp.error());
                    br.name = *cp;
                }
                const std::size_t rec_idx = out.size();
                if (!out.push(br)) return std::unexpected(InternalError::BudgetExceeded);
                ActiveBm ab(env);
                if (!id_s.empty()) {
                    auto id_cp = copy_text(arena, id_s);
                    if (!id_cp) return std::unexpected(id_cp.error());
                    ab.raw_id = *id_cp;
                }
                ab.rec_idx = rec_idx;
                if (!active.push(std::move(ab))) return std::unexpected(InternalError::BudgetExceeded);
            } else if (loc == "bookmarkEnd" && active.size() > 0) {
                const Text id_s = w_attr(*e, "id");
                std::size_t match = active.size();
                for (std::size_t k = active.size(); k > 0; --k) {
                    if (id_s.empty() || active[k - 1].raw_id == id_s) {
                        match = k - 1;
                        break;
                    }
                }
                if (match < active.size()) {
                    auto& ab = active[match];
                    if (ab.text.size() > 0) {
                        auto cp = copy_text(arena, trim_ascii(Text(ab.text.data(), ab.text.size())));
                        if (!cp) return std::unexpected(cp.error());
                        out[ab.rec_idx].text = *cp;
                    }
                    for (std::size_t k = match + 1; k < active.size(); ++k) {
                        active[k - 1] = std::move(active[k]);
                    }
                    active.truncate(active.size() - 1);
                }
            } else if (loc == "t") {
                in_t = true;
            } else if (loc == "footnoteReference" && footnote_refs) {
                uint32_t id = 0;
                if (parse_u32(w_attr(*e, "id"), id)) {
                    if (!footnote_refs->push(id)) return std::unexpected(InternalError::BudgetExceeded);
                }
            } else if (loc == "endnoteReference" && endnote_refs) {
                uint32_t id = 0;
                if (parse_u32(w_attr(*e, "id"), id)) {
                    if (!endnote_refs->push(id)) return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        } else if (e->kind == Kind::Text && in_t && active.size() > 0) {
            chunk.clear();
            if (auto r = pull.append_text(*e, chunk); !r) return r;
            if (chunk.size() > 0) {
                for (std::size_t k = 0; k < active.size(); ++k) {
                    if (!active[k].text.append(chunk.data(), chunk.size())) {
                        return std::unexpected(InternalError::BudgetExceeded);
                    }
                }
            }
        } else if (e->kind == Kind::End && is_word_ns(e->ns()) && e->local() == "p" && e->depth == depth) {
            depth = 0;
        } else if (e->kind == Kind::End && is_word_ns(e->ns()) && e->local() == "t") {
            in_t = false;
        }
    }
    return {};
}

std::size_t utf8_prev_boundary(Text s, std::size_t pos) noexcept {
    if (pos >= s.size()) return s.size();
    while (pos > 0 && (static_cast<unsigned char>(s[pos]) & 0xC0u) == 0x80u) --pos;
    return pos;
}

// Map the decoded target back to its original runs. Do not replace the
// enclosing field: a run can contain other fields, hyperlinks or bookmarks.
auto plan_instruction_runs(const ScannedField& sf, const Vec<InstrPiece>& pieces,
                           Text new_bm, Vec<word::BookmarkPatch>& patches) noexcept -> Expected<void> {
    const auto tok_start = sf.code.target_begin();
    const auto tok_end = tok_start + sf.code.target.size();
    std::size_t first_p = sf.instr_piece_count, last_p = 0;
    for (size_t k = 0; k < sf.instr_piece_count; ++k) {
        const auto& pc = pieces[sf.first_instr_piece + k];
        const std::size_t pb = pc.decoded_off, pe = pb + pc.decoded_len;
        if (pe > tok_start && pb < tok_end) {
            if (first_p == sf.instr_piece_count) first_p = k;
            last_p = k;
        }
    }
    if (first_p == sf.instr_piece_count) return word::conflict;

    const std::size_t last_pb = pieces[sf.first_instr_piece + last_p].decoded_off;
    const std::size_t old_tail_len = (last_p > first_p && tok_end > last_pb) ? (tok_end - last_pb) : 0;
    std::size_t split_at = new_bm.size();
    if (last_p > first_p && old_tail_len > 0 && new_bm.size() > old_tail_len) {
        split_at = utf8_prev_boundary(new_bm, new_bm.size() - old_tail_len);
    }

    std::size_t cursor = sf.begin_fldchar_end;
    for (std::size_t k = first_p; k <= last_p; ++k) {
        const auto& pc = pieces[sf.first_instr_piece + k];
        if (pc.tag_begin < cursor || pc.tag_end > sf.end_fldchar_end || pc.open_end > pc.close_begin)
            return word::conflict;
        const Text dec = sf.code.raw.substr(pc.decoded_off, pc.decoded_len);
        const std::size_t local_a = tok_start > pc.decoded_off ? tok_start - pc.decoded_off : 0;
        const std::size_t local_b = std::min<std::size_t>(pc.decoded_len, tok_end - pc.decoded_off);
        Text insert_part{};
        if (first_p == last_p) insert_part = new_bm;
        else if (k == first_p) insert_part = new_bm.substr(0, split_at);
        else if (k == last_p) insert_part = new_bm.substr(split_at);
        if (!patches.push({word::BookmarkPatch::Kind::Instruction, pc.open_end, pc.close_begin,
                           dec.substr(0, local_a), insert_part, dec.substr(local_b)})) return word::budget;
        cursor = pc.tag_end;
    }
    return {};
}

auto ReferenceEdits::add(const ScannedField& field, const Vec<InstrPiece>& pieces) noexcept -> Expected<void> {
    const auto& code = field.code;
    if (code.external || !code.has_bookmark() || !eq_ascii(code.target, from)) return {};
    if (field.is_locked || field.nested || field.cross_paragraph) return word::conflict;
    if (field.is_complex) {
        if (auto r = plan_instruction_runs(field, pieces, to, patches); !r) return r;
    } else if (!patches.push(word::BookmarkPatch::attribute(xml, field.instr_attr, code.before_target(),
                                                            to, code.after_target()))) return word::budget;
    if (!field.dirty_attr.empty()) {
        const auto start = static_cast<size_t>(field.dirty_attr.data() - xml.data());
        if (!patches.push({word::BookmarkPatch::Kind::Remove, start, start + field.dirty_attr.size()}))
            return word::budget;
    }
    ++count;
    return {};
}

} // namespace ox::word_styles

namespace ox {

auto word::plan_bookmark_references(const Xml& x, Text from, Text to, Vec<BookmarkPatch>& patches) noexcept
    -> Expected<uint32_t> {
    using namespace word_styles;
    Vec<ScannedField> fields(x.doc.env.memory, Budget::staging);
    ReferenceEdits edits{x.bytes, from, to, patches};
    if (auto r = scan_document_fields(x.doc.env, x.bytes, x.arena, fields, x.doc.cancel, nullptr, &edits); !r)
        return std::unexpected(r.error());
    return edits.count;
}

} // namespace ox
