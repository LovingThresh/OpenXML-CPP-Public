/**
 * @file WordFields.cpp
 * @brief List, move and update simple and complex fields.
 */

#include "FieldScan.hpp"

namespace ox::word_styles {

auto uppercase_field_type(SlabArena& arena, Text tok) noexcept -> Expected<Text> {
    if (tok.empty()) return Text{};
    auto mem = arena.take(tok.size(), 1);
    if (!mem) return std::unexpected(mem.error());
    char* p = reinterpret_cast<char*>(*mem);
    for (std::size_t i = 0; i < tok.size(); ++i) p[i] = ascii_upper(tok[i]);
    return Text(p, tok.size());
}

Text element_prefix(Text open_tag) noexcept {
    const Text name = element_name(open_tag);
    const auto colon = name.find(':');
    return colon == Text::npos ? Text{} : name.substr(0, colon);
}

// Closes a run whose opening tag was copied verbatim (may have an empty default prefix).
void write_exact_run_close_tag(Writer& w, Text exact_prefix) noexcept {
    write_word_end(w, exact_prefix, "r");
}

// Split non-field sibling content before <w:fldChar begin> or after <w:fldChar end>
// out of shared runs so replacing or moving a complex field preserves outside text.
void extract_field_outer_fragments(Text doc_xml, const ScannedField& sf, Writer& pre_run, Writer& post_run,
                                   Writer& clean_field) noexcept {
    if (!sf.is_complex) {
        clean_field << doc_xml.substr(sf.start_byte, sf.end_byte - sf.start_byte);
        return;
    }
    std::size_t pre_start = sf.start_byte + sf.start_run_open_tag.size();
    if (!sf.start_run_rpr.empty()) {
        const auto rpr_pos = doc_xml.find(sf.start_run_rpr, pre_start);
        if (rpr_pos != Text::npos && rpr_pos < sf.begin_fldchar_start) {
            pre_start = rpr_pos + sf.start_run_rpr.size();
        }
    }
    const Text pre_inner = (sf.begin_fldchar_start > pre_start)
                               ? trim_ascii(doc_xml.substr(pre_start, sf.begin_fldchar_start - pre_start))
                               : Text{};
    if (!pre_inner.empty()) {
        pre_run << sf.start_run_open_tag << sf.start_run_rpr << pre_inner;
        write_exact_run_close_tag(pre_run, element_prefix(sf.start_run_open_tag));
    }

    const std::size_t end_close = doc_xml.substr(0, sf.end_byte).rfind("</");
    const Text post_inner = (sf.end_fldchar_end > 0 && end_close != Text::npos && end_close > sf.end_fldchar_end)
                                ? trim_ascii(doc_xml.substr(sf.end_fldchar_end, end_close - sf.end_fldchar_end))
                                : Text{};
    if (!post_inner.empty()) {
        post_run << sf.end_run_open_tag << sf.end_run_rpr << post_inner;
        write_exact_run_close_tag(post_run, element_prefix(sf.end_run_open_tag));
    }

    if (pre_inner.empty() && post_inner.empty()) {
        clean_field << doc_xml.substr(sf.start_byte, sf.end_byte - sf.start_byte);
    } else {
        // Rebuild clean field slice stripping pre_inner from start run and post_inner from end run
        if (!pre_inner.empty()) {
            clean_field << sf.start_run_open_tag << sf.start_run_rpr;
            const std::size_t mid_end = !post_inner.empty() ? sf.end_fldchar_end : sf.end_byte;
            clean_field << doc_xml.substr(sf.begin_fldchar_start, mid_end - sf.begin_fldchar_start);
            if (!post_inner.empty()) write_exact_run_close_tag(clean_field, element_prefix(sf.end_run_open_tag));
        } else {
            clean_field << doc_xml.substr(sf.start_byte, sf.end_fldchar_end - sf.start_byte);
            write_exact_run_close_tag(clean_field, element_prefix(sf.end_run_open_tag));
        }
    }
}

// Build XML with inner_xml inserted at the start of paragraph p (after <w:pPr>, handling <w:p/>).
auto build_para_prepend_xml(Text doc_xml, const BodyParaSpan& p, Text inner_xml, Writer& out) noexcept -> Expected<void> {
    if (p.is_self_closing) return append_element_content(doc_xml, p, inner_xml, out);
    const auto ins_off = p.content_start;
    out.reserve(doc_xml.size() + inner_xml.size() + 32);
    out << doc_xml.substr(0, ins_off) << inner_xml << doc_xml.substr(ins_off);
    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
    return {};
}

// Insert inner_xml at decoded character offset split_char within paragraph p, splitting a run cleanly if needed.
auto build_para_split_insert_xml(Environment& env, Text doc_xml, const BodyParaSpan& p, std::size_t split_char,
                                 Text inner_xml, Writer& out, Cancel cancel) noexcept -> Expected<void> {
    if (p.is_self_closing) return append_element_content(doc_xml, p, inner_xml, out);
    StylePull pull;
    if (auto r = pull.open(env.memory, doc_xml, {.cancel = cancel}); !r) return r;
    const char* const base = doc_xml.data();

    bool in_target_p = false;
    unsigned p_depth = 0;
    bool in_container = false;
    unsigned container_depth = 0;
    std::size_t container_start = 0;
    std::size_t container_char_start = 0;
    bool in_run = false;
    unsigned run_depth = 0;
    std::size_t run_start = 0;
    Text run_open_tag{};
    Text run_rpr{};
    bool in_rpr = false;
    unsigned rpr_depth = 0;
    std::size_t rpr_start = 0;
    bool in_t = false;
    std::size_t run_char_start = 0;
    String run_text(env.memory, Budget::staging);
    std::size_t char_cursor = 0;
    bool run_has_non_text_content = false;

    for (;;) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        auto e = pull.next();
        if (!e) return std::unexpected(e.error());
        if (e->kind == Kind::Finished) break;
        if (!in_target_p) {
            if (e->kind == Kind::Start && is_word_ns(e->ns()) && e->local() == "p") {
                const std::size_t off = static_cast<std::size_t>(e->bytes.data() - base);
                if (off == p.start_byte) {
                    in_target_p = true;
                    p_depth = e->depth;
                }
            }
            continue;
        }
        if (e->kind == Kind::End && is_word_ns(e->ns()) && e->local() == "p" && e->depth == p_depth) {
            break;
        }
        if (in_run && !in_rpr && e->kind == Kind::Start && !is_word_ns(e->ns())) {
            run_has_non_text_content = true;
        }
        if (e->kind == Kind::Start && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (in_rpr) continue;
            if (!in_run && !in_container && e->depth == p_depth + 1) {
                if (loc == "r") {
                    in_run = true;
                    run_depth = e->depth;
                    run_start = static_cast<std::size_t>(e->bytes.data() - base);
                    run_open_tag = e->bytes;
                    run_rpr = {};
                    run_has_non_text_content = false;
                    run_char_start = char_cursor;
                    run_text.clear();
                } else if (loc != "pPr" && loc != "bookmarkStart" && loc != "bookmarkEnd") {
                    in_container = true;
                    container_depth = e->depth;
                    container_start = static_cast<std::size_t>(e->bytes.data() - base);
                    container_char_start = char_cursor;
                }
            } else if (in_run && !in_rpr && loc == "rPr" && e->depth == run_depth + 1) {
                in_rpr = true;
                rpr_depth = e->depth;
                rpr_start = static_cast<std::size_t>(e->bytes.data() - base);
            } else if ((in_run || in_container) && loc == "t") {
                in_t = true;
            } else if ((in_run || in_container) && loc == "tab") {
                if (in_run) {
                    run_has_non_text_content = true;
                    if (!run_text.append("\t", 1)) return std::unexpected(InternalError::BudgetExceeded);
                }
                ++char_cursor;
            } else if (in_run) {
                run_has_non_text_content = true;
            }
        } else if (e->kind == Kind::Text && in_t) {
            if (in_run) {
                const std::size_t before_sz = run_text.size();
                if (auto r = pull.append_text(*e, run_text); !r) return r;
                char_cursor += (run_text.size() - before_sz);
            } else {
                String tmp(env.memory, Budget::staging);
                if (auto r = pull.append_text(*e, tmp); !r) return r;
                char_cursor += tmp.size();
            }
        } else if (e->kind == Kind::End && is_word_ns(e->ns())) {
            const Text loc = e->local();
            if (in_rpr && loc == "rPr" && e->depth == rpr_depth) {
                const std::size_t rpr_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                run_rpr = doc_xml.substr(rpr_start, rpr_end - rpr_start);
                in_rpr = false;
            } else if (loc == "t") {
                in_t = false;
            } else if (in_container && e->depth == container_depth) {
                const std::size_t container_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                if (split_char <= container_char_start) {
                    out.reserve(doc_xml.size() + inner_xml.size() + 32);
                    out << doc_xml.substr(0, container_start)
                        << inner_xml
                        << doc_xml.substr(container_start);
                    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
                    return {};
                }
                if (split_char < char_cursor) {
                    return std::unexpected(InternalError::Conflict);
                }
                if (split_char == char_cursor) {
                    out.reserve(doc_xml.size() + inner_xml.size() + 32);
                    out << doc_xml.substr(0, container_end)
                        << inner_xml
                        << doc_xml.substr(container_end);
                    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
                    return {};
                }
                in_container = false;
            } else if (loc == "r" && in_run && e->depth == run_depth) {
                const std::size_t run_end = static_cast<std::size_t>((e->bytes.data() + e->bytes.size()) - base);
                const std::size_t run_char_end = char_cursor;
                if (split_char <= run_char_start) {
                    out.reserve(doc_xml.size() + inner_xml.size() + 32);
                    out << doc_xml.substr(0, run_start)
                        << inner_xml
                        << doc_xml.substr(run_start);
                    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
                    return {};
                }
                if (split_char < run_char_end) {
                    if (run_has_non_text_content) return std::unexpected(InternalError::Conflict);
                    const std::size_t local_off = split_char - run_char_start;
                    const Text full_t(run_text.data(), run_text.size());
                    const Text left_t = full_t.substr(0, local_off);
                    const Text right_t = full_t.substr(local_off);
                    out.reserve(doc_xml.size() + inner_xml.size() + run_rpr.size() * 2 + 128);
                    out << doc_xml.substr(0, run_start);
                    write_text_run(out, element_prefix(run_open_tag), e->ns(), run_rpr, left_t);
                    out << inner_xml;
                    write_text_run(out, element_prefix(run_open_tag), e->ns(), run_rpr, right_t);
                    out << doc_xml.substr(run_end);
                    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
                    return {};
                }
                if (split_char == run_char_end) {
                    out.reserve(doc_xml.size() + inner_xml.size() + 32);
                    out << doc_xml.substr(0, run_end)
                        << inner_xml
                        << doc_xml.substr(run_end);
                    if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
                    return {};
                }
                in_run = false;
                run_open_tag = {};
                run_rpr = {};
            }
        }
    }
    return std::unexpected(InternalError::Conflict);
}

bool has_xml_space_preserve(Text open_tag) noexcept {
    return open_tag.contains("xml:space=\"preserve\"") || open_tag.contains("xml:space='preserve'");
}

void write_field_tag(Writer& w, const ScannedField& sf, bool change_instr, Text instr,
                     bool force_open = false) noexcept {
    const Text tag = sf.is_complex ? sf.begin_fldchar_tag : sf.open_tag;
    const auto name_end = tag.find_first_of(" \t\r\n/>", 1);
    w << tag.substr(0, name_end);
    word::each_attribute(tag.substr(name_end), [&](Text name, Text raw) {
        if (raw.data() == sf.dirty_attr.data()) return;
        if (change_instr && raw.data() == sf.instr_attr.data()) {
            w << " " << name << "=\"";
            w.escape_attr(instr);
            w << "\"";
        } else {
            w << " " << raw;
        }
    });
    if (change_instr && sf.instr_attr.empty()) {
        w << " ";
        if (!sf.prefix.empty()) w << sf.prefix << ":";
        w << "instr=\"";
        w.escape_attr(instr);
        w << "\"";
    }
    w << (!force_open && tag.ends_with("/>") ? "/>" : ">");
}

void patch_single_t_element(Writer& w, Text doc_xml, const ScannedField& sf, Text new_text) noexcept {
    const Text open_tag = doc_xml.substr(sf.result_t_begin, sf.result_t_open - sf.result_t_begin);
    const bool need_preserve = (!new_text.empty() &&
                                (new_text.front() == ' ' || new_text.back() == ' ' ||
                                 new_text.front() == '\t' || new_text.back() == '\t'));
    if (sf.result_t_empty) {
        Text head = open_tag;
        if (head.ends_with("/>")) head.remove_suffix(2);
        w << head;
        if (need_preserve && !has_xml_space_preserve(open_tag)) w << R"( xml:space="preserve")";
        w << ">";
        write_xml_escaped(w, new_text);
        const Text qname = open_tag.substr(1, open_tag.find_first_of(" \t\r\n/>", 1) - 1);
        w << "</" << qname << ">";
    } else {
        if (need_preserve && !has_xml_space_preserve(open_tag)) {
            Text head = open_tag;
            if (head.ends_with(">")) head.remove_suffix(1);
            w << head << R"( xml:space="preserve">)";
        } else {
            w << open_tag;
        }
        write_xml_escaped(w, new_text);
        w << doc_xml.substr(sf.result_t_close, sf.result_t_end - sf.result_t_close);
    }
}

void emit_inplace_field_update(Writer& rep, Text doc_xml, const ScannedField& sf,
                               std::span<const word::BookmarkPatch> runs, bool instr_changed,
                               Text new_instr, Text new_cache) noexcept {
    if (!sf.is_complex) {
        if (sf.simple_empty_tag && !new_cache.empty()) {
            // Convert self-closing <w:fldSimple .../> to open + run + close.
            write_field_tag(rep, sf, instr_changed, new_instr, true);
            write_text_run(rep, sf.prefix, sf.word_ns, sf.cache_rpr, new_cache);
            write_word_end(rep, expanded_word_prefix(sf.prefix), "fldSimple");
            return;
        }
        write_field_tag(rep, sf, instr_changed, new_instr);
        if (sf.simple_empty_tag) return;
        if (new_cache == sf.cached_text) {
            rep << doc_xml.substr(sf.open_end_byte, sf.end_byte - sf.open_end_byte);
        } else if (sf.result_t_count == 1 && !sf.multiline &&
                   sf.result_t_begin >= sf.open_end_byte && sf.result_t_end <= sf.close_start_byte) {
            rep << doc_xml.substr(sf.open_end_byte, sf.result_t_begin - sf.open_end_byte);
            patch_single_t_element(rep, doc_xml, sf, new_cache);
            rep << doc_xml.substr(sf.result_t_end, sf.end_byte - sf.result_t_end);
        } else {
            write_text_run(rep, sf.prefix, sf.word_ns, sf.cache_rpr, new_cache);
            rep << doc_xml.substr(sf.close_start_byte, sf.end_byte - sf.close_start_byte);
        }
        return;
    }

    // Complex field in-place patch preserving split <w:instrText> runs and cached run <w:rPr>.
    rep << doc_xml.substr(sf.start_byte, sf.begin_fldchar_start - sf.start_byte);
    write_field_tag(rep, sf, false, {});
    auto cursor = sf.begin_fldchar_end;
    for (const auto& patch : runs) {
        rep << doc_xml.substr(cursor, patch.begin - cursor);
        patch.write(rep);
        cursor = patch.end;
    }
    if (new_cache == sf.cached_text) {
        rep << doc_xml.substr(cursor, sf.end_byte - cursor);
        return;
    }
    rep << doc_xml.substr(cursor, sf.sep_run_end - cursor);
    if (sf.result_t_count == 1 && !sf.multiline &&
        sf.result_t_begin >= sf.sep_run_end && sf.result_t_end <= sf.end_run_start) {
        rep << doc_xml.substr(sf.sep_run_end, sf.result_t_begin - sf.sep_run_end);
        patch_single_t_element(rep, doc_xml, sf, new_cache);
        rep << doc_xml.substr(sf.result_t_end, sf.end_byte - sf.result_t_end);
    } else {
        write_text_run(rep, sf.prefix, sf.word_ns, sf.cache_rpr, new_cache);
        rep << doc_xml.substr(sf.end_run_start, sf.end_byte - sf.end_run_start);
    }
}

// The original instruction and bookmark names already live in the scan arena.
std::size_t field_name_hash(Text s) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (char c : s) h = (h ^ static_cast<unsigned char>(ascii_lower(c))) * 1099511628211ULL;
    return static_cast<std::size_t>(h);
}

struct SeqSpec {
    Text id{};
    bool has_reset{};
    int64_t reset_value{};
    bool repeat_current{};
    bool hidden{};
};

bool parse_seq_spec(const word::FieldInstruction& code, SeqSpec& out) noexcept {
    out.id = code.target;
    if (out.id.empty()) return false;
    Text s = code.after_target();
    size_t p = 0;
    while (p < s.size()) {
        while (p < s.size() && word::FieldInstruction::spaces.contains(s[p])) ++p;
        if (p >= s.size()) break;
        if (s[p] == '\\' && p + 1 < s.size()) {
            const char sw = ascii_lower(s[p + 1]);
            p += 2;
            while (p < s.size() && word::FieldInstruction::spaces.contains(s[p])) ++p;
            if (sw == 'r') {
                std::size_t vs = p;
                if (p < s.size() && (s[p] == '-' || s[p] == '+')) ++p;
                while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
                int32_t v = 0;
                if (p > vs && parse_i32(s.substr(vs, p - vs), v)) {
                    out.has_reset = true;
                    out.reset_value = v;
                }
            } else if (sw == 'c') {
                out.repeat_current = true;
            } else if (sw == 'h') {
                out.hidden = true;
            } else {
                // Skip optional switch argument token
                if (p < s.size() && s[p] != '\\') {
                    const bool q = (s[p] == '"');
                    if (q) ++p;
                    while (p < s.size() && (q ? s[p] != '"' : (!word::FieldInstruction::spaces.contains(s[p]) && s[p] != '\\'))) ++p;
                    if (q && p < s.size()) ++p;
                }
            }
        } else {
            ++p;
        }
    }
    return true;
}

} // namespace ox::word_styles

namespace ox {

// ===========================================================================
// 5) word.styles.list_fields
// ===========================================================================

auto Document::list_word_fields(Text block_id, Text field_type, WordListFieldsResult& out) const noexcept
    -> Expected<void> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    auto doc_uri = resolve_word_document_uri(*this, out.arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    bool has_block_filter = !block_id.empty();
    uint32_t filter_p = 0;
    if (has_block_filter) {
        std::size_t body_end = 0;
        if (auto r = scan_body_paragraphs(env, doc_blob->text(), out.arena, paras, body_end, cancel); !r) return r;
        auto idx = resolve_para_index(paras, block_id);
        if (!idx) return std::unexpected(idx.error());
        filter_p = *idx;
    }

    auto index = field_index(*parts_, env, *doc_blob, cancel, false);
    if (!index) return std::unexpected(index.error());
    const auto& scanned = index->get()->fields;

    for (std::size_t i = 0; i < scanned.size(); ++i) {
        const auto& sf = scanned[i];
        if (has_block_filter && sf.para_index != filter_p) continue;
        if (!field_type.empty() && !eq_ascii(sf.code.type, field_type)) continue;

        auto fid = format_text(out.arena, "f:", sf.field_index);
        auto bid = format_text(out.arena, "p:", sf.para_index);
        if (!fid || !bid) return std::unexpected(InternalError::BudgetExceeded);
        WordFieldInfo fi{};
        fi.field_id = *fid;
        fi.block_id = *bid;
        auto type = uppercase_field_type(out.arena, sf.code.type);
        auto instr = copy_text(out.arena, trim_ascii(sf.code.raw));
        auto cache = copy_text(out.arena, sf.cached_text);
        if (!type || !instr || !cache) return std::unexpected(InternalError::BudgetExceeded);
        fi.field_type = *type;
        fi.instruction = *instr;
        fi.cached_text = *cache;
        fi.is_complex = sf.is_complex;
        if (!out.fields.push(fi)) return std::unexpected(InternalError::BudgetExceeded);
    }
    return {};
}

// ===========================================================================
// 6) word.styles.move_field
// ===========================================================================

auto Document::move_word_field(HybridTxEngine* writer, const WordMoveFieldOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);
    if (opt.has_occurrence && (!opt.occurrence || opt.anchor_text.empty())) return std::unexpected(InternalError::InvalidArgument);

    const Text pos = opt.position.empty()
                         ? (!opt.anchor_text.empty() ? Text("after_text") : Text("end"))
                         : opt.position;
    const bool is_pos_start = eq_ascii(pos, "start");
    const bool is_pos_end = eq_ascii(pos, "end");
    const bool is_pos_before = eq_ascii(pos, "before") || eq_ascii(pos, "before_text");
    const bool is_pos_after = eq_ascii(pos, "after") || eq_ascii(pos, "after_text");
    if (!is_pos_start && !is_pos_end && !is_pos_before && !is_pos_after) {
        return std::unexpected(InternalError::InvalidArgument);
    }

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    std::size_t body_end = 0;
    if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, body_end, cancel); !r) return std::unexpected(r.error());

    auto index = field_index(*parts_, env, *doc_blob, cancel, false);
    if (!index) return std::unexpected(index.error());
    const auto& fields = index->get()->fields;
    auto selected = resolve_field(opt.field_id, fields, paras);
    if (!selected) return std::unexpected(selected.error());
    const auto fidx = *selected;

    const auto& sf = fields[fidx];
    if (sf.cross_paragraph || sf.nested) return std::unexpected(InternalError::Conflict);

    // Resolve optional explicit block_id upfront before mutating
    bool has_explicit_block = !opt.block_id.empty();
    uint32_t explicit_p = sf.para_index;
    if (has_explicit_block) {
        auto idx = resolve_para_index(paras, opt.block_id);
        if (!idx) return std::unexpected(idx.error());
        explicit_p = *idx;
    }

    // Preserve non-field sibling content in shared begin/end runs when removing the field.
    Writer pre_run(env), post_run(env), clean_field(env);
    extract_field_outer_fragments(doc_xml, sf, pre_run, post_run, clean_field);
    if (!pre_run.good() || !post_run.good() || !clean_field.good()) {
        return std::unexpected(InternalError::BudgetExceeded);
    }

    Writer stripped(env);
    stripped.reserve(doc_xml.size() + 64);
    stripped << doc_xml.substr(0, sf.start_byte) << pre_run.text() << post_run.text() << doc_xml.substr(sf.end_byte);
    if (!stripped.good()) return std::unexpected(InternalError::BudgetExceeded);
    const Text mid_xml = stripped.text();

    Vec<BodyParaSpan> mid_paras(env.memory, Budget::staging);
    std::size_t mid_end = 0;
    if (auto r = scan_body_paragraphs(env, mid_xml, arena, mid_paras, mid_end, cancel); !r) {
        return std::unexpected(r.error());
    }

    uint32_t dest_p = explicit_p;
    bool use_char_split = false;
    std::size_t split_char_off = 0;
    if (opt.anchor_text.empty() && (eq_ascii(pos, "before_text") || eq_ascii(pos, "after_text"))) {
        return std::unexpected(InternalError::InvalidArgument);
    }
    if (!opt.anchor_text.empty()) {
        const uint32_t want_occ = opt.has_occurrence ? opt.occurrence : 1u;
        uint32_t seen = 0;
        bool found = false;
        const std::size_t p_lo = has_explicit_block ? static_cast<std::size_t>(explicit_p) : 0u;
        const std::size_t p_hi = has_explicit_block ? static_cast<std::size_t>(explicit_p + 1u) : mid_paras.size();
        for (std::size_t i = p_lo; i < p_hi && i < mid_paras.size() && !found; ++i) {
            const Text pt = mid_paras[i].plain_text;
            std::size_t search_from = 0;
            while (search_from <= pt.size()) {
                const auto m = pt.find(opt.anchor_text, search_from);
                if (m == Text::npos) break;
                ++seen;
                if (seen == want_occ) {
                    dest_p = static_cast<uint32_t>(i);
                    if (is_pos_before || is_pos_after) {
                        use_char_split = true;
                        split_char_off = is_pos_before ? m : (m + opt.anchor_text.size());
                    }
                    found = true;
                    break;
                }
                search_from = m + opt.anchor_text.size();
            }
        }
        if (!found) return std::unexpected(InternalError::Stale);
    }
    if (dest_p >= mid_paras.size()) return std::unexpected(InternalError::Stale);

    Writer out(env);
    if (use_char_split) {
        if (auto r = build_para_split_insert_xml(env, mid_xml, mid_paras[dest_p], split_char_off,
                                                 clean_field.text(), out, cancel); !r) {
            return std::unexpected(r.error());
        }
    } else if (is_pos_start || is_pos_before) {
        if (auto r = build_para_prepend_xml(mid_xml, mid_paras[dest_p], clean_field.text(), out); !r) {
            return std::unexpected(r.error());
        }
    } else {
        if (auto r = append_element_content(mid_xml, mid_paras[dest_p], clean_field.text(), out); !r) {
            return std::unexpected(r.error());
        }
    }
    if (auto r = write_xml(writer, *doc_uri, out.text(), cancel); !r) return std::unexpected(r.error());
    return 1u;
}

// ===========================================================================
// 7) word.styles.update_field
// ===========================================================================

auto Document::update_word_field(HybridTxEngine* writer, const WordUpdateFieldOptions& opt) noexcept -> Expected<uint32_t> {
    using namespace word_styles;
    if (!packaged()) return std::unexpected(InternalError::InvalidArgument);

    SlabArena arena(env.memory, Budget::staging);
    auto doc_uri = resolve_word_document_uri(*this, arena, cancel);
    if (!doc_uri) return std::unexpected(doc_uri.error());
    auto doc_blob = part(*doc_uri, cancel);
    if (!doc_blob) return std::unexpected(doc_blob.error());
    const Text doc_xml = doc_blob->text();

    Vec<BodyParaSpan> paras(env.memory, Budget::staging);
    if (!opt.evaluate && opt.field_id.contains(":f")) {
        std::size_t end = 0;
        if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, end, cancel); !r) return std::unexpected(r.error());
    }
    const bool target_only = !(opt.has_instruction && !opt.instruction.empty()) &&
                             !opt.target_bookmark.empty() && opt.switches.empty() && !opt.has_extract_trailing;
    auto index = field_index(*parts_, env, *doc_blob, cancel, !opt.evaluate && target_only);
    if (!index) return std::unexpected(index.error());
    const auto& fields = index->get()->fields;
    const auto& instr_pieces = index->get()->pieces;

    // Built-in Word REF / SEQ evaluation mode.
    if (opt.evaluate) {
        const bool eval_all = (opt.field_id == "all" || opt.field_id == "*");
        uint32_t single_idx = 0;
        if (!eval_all) {
            if (opt.field_id.contains(":f")) {
                std::size_t end = 0;
                if (auto r = scan_body_paragraphs(env, doc_xml, arena, paras, end, cancel); !r)
                    return std::unexpected(r.error());
            }
            auto sel = resolve_field(opt.field_id, fields, paras);
            if (!sel) return std::unexpected(sel.error());
            single_idx = *sel;
            if (fields[single_idx].cross_paragraph || fields[single_idx].nested)
                return std::unexpected(InternalError::Conflict);
            if (fields[single_idx].is_locked) return 0u;
        }

        Vec<DocBookmarkRec> bookmarks(env.memory, Budget::staging);
        RowIndex bookmark_index(env.memory);
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& sf = fields[i];
            if ((!eval_all && i != single_idx) || sf.is_locked || sf.nested || sf.cross_paragraph ||
                !eq_ascii(sf.code.type, "REF") || sf.code.numbered || sf.code.target.empty()) continue;
            if (auto r = collect_document_bookmarks(env, doc_xml, arena, bookmarks, nullptr, nullptr, cancel); !r)
                return std::unexpected(r.error());
            if (auto r = bookmark_index.sync(bookmarks.size(),
                    [&](auto k) { return field_name_hash(bookmarks[k].name); },
                    [&](auto a, auto b) { return eq_ascii(bookmarks[a].name, bookmarks[b].name); }); !r)
                return std::unexpected(r.error());
            break;
        }

        struct SeqCounter { Text key; int64_t val; };
        Vec<SeqCounter> seqs(env.memory, Budget::staging);
        RowIndex seq_index(env.memory);
        auto get_seq = [&](Text id) -> Expected<SeqCounter*> {
            auto k = seq_index.find(field_name_hash(id), [&](auto i) { return eq_ascii(seqs[i].key, id); });
            if (k != UINT32_MAX) return &seqs[k];
            if (!seqs.push({id, 0})) return std::unexpected(InternalError::BudgetExceeded);
            if (auto r = seq_index.sync(seqs.size(),
                    [&](auto i) { return field_name_hash(seqs[i].key); },
                    [&](auto a, auto b) { return eq_ascii(seqs[a].key, seqs[b].key); }); !r)
                return std::unexpected(r.error());
            return &seqs[seqs.size() - 1];
        };

        struct PendingPatch { uint32_t field_idx; Text new_cache; };
        Vec<PendingPatch> patches(env.memory, Budget::staging);
        for (uint32_t i = 0; i < fields.size(); ++i) {
            const auto& sf = fields[i];
            if (sf.cross_paragraph || sf.nested) continue;
            const bool in_target = eval_all || (i == single_idx);

            if (eq_ascii(sf.code.type, "SEQ")) {
                SeqSpec ss{};
                if (!parse_seq_spec(sf.code, ss)) continue;
                if (sf.is_locked) continue;
                auto ctr = get_seq(ss.id);
                if (!ctr) return std::unexpected(ctr.error());
                if (ss.has_reset) (*ctr)->val = ss.reset_value;
                else if (!ss.repeat_current) ++(*ctr)->val;
                if (!in_target) continue;
                Text new_val{};
                if (!ss.hidden) {
                    char buf[32];
                    auto [endp, ec] = std::to_chars(buf, buf + sizeof(buf), (*ctr)->val);
                    if (ec != std::errc{}) return std::unexpected(InternalError::InvalidArgument);
                    auto kept = copy_text(arena, Text(buf, static_cast<std::size_t>(endp - buf)));
                    if (!kept) return std::unexpected(kept.error());
                    new_val = *kept;
                }
                if (new_val != sf.cached_text || sf.is_dirty) {
                    if (!patches.push({i, new_val})) return std::unexpected(InternalError::BudgetExceeded);
                }
            } else if (eq_ascii(sf.code.type, "REF")) {
                // \r, \n and \w request list labels. Preserve both the cache
                // and dirty flag until the requested numbering context is known.
                if (sf.is_locked || !in_target || sf.code.numbered || sf.code.target.empty()) continue;
                auto k = bookmark_index.find(field_name_hash(sf.code.target),
                    [&](auto j) { return eq_ascii(bookmarks[j].name, sf.code.target); });
                if (k == UINT32_MAX) continue;
                Text new_val = bookmarks[k].text;
                if (new_val != sf.cached_text || sf.is_dirty) {
                    if (!patches.push({i, new_val})) return std::unexpected(InternalError::BudgetExceeded);
                }
            }
        }

        if (patches.size() == 0) return 0u;
        Writer out(env);
        out.reserve(doc_xml.size());
        std::size_t cursor = 0;
        for (std::size_t p = 0; p < patches.size(); ++p) {
            const auto& sf = fields[patches[p].field_idx];
            if (sf.start_byte < cursor || sf.end_byte > doc_xml.size())
                return std::unexpected(InternalError::Conflict);
            out << doc_xml.substr(cursor, sf.start_byte - cursor);
            emit_inplace_field_update(out, doc_xml, sf, {}, false, {}, patches[p].new_cache);
            cursor = sf.end_byte;
            if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
        }
        out << doc_xml.substr(cursor);
        if (!out.good()) return std::unexpected(InternalError::BudgetExceeded);
        if (auto r = write_xml(writer, *doc_uri, out.text(), cancel); !r) return std::unexpected(r.error());
        return static_cast<uint32_t>(patches.size());
    }

    auto selected = resolve_field(opt.field_id, fields, paras);
    if (!selected) return std::unexpected(selected.error());
    const auto fidx = *selected;

    const auto& sf = fields[fidx];
    if (sf.cross_paragraph || sf.nested || sf.is_locked) return std::unexpected(InternalError::Conflict);

    Writer instr_w(env);
    bool instr_changed = false;
    if (opt.has_instruction && !opt.instruction.empty()) {
        instr_w << opt.instruction;
        instr_changed = true;
    } else if (!opt.target_bookmark.empty()) {
        if (!sf.code.has_bookmark()) return word::invalid;
        instr_w << sf.code.before_target() << opt.target_bookmark << sf.code.after_target();
        instr_changed = true;
    } else {
        instr_w << trim_ascii(sf.code.raw);
    }
    for (const auto& sw : opt.switches) {
        if (trim_ascii(sw).empty()) return std::unexpected(InternalError::InvalidArgument);
        instr_w << " " << sw;
        instr_changed = true;
    }
    if (!instr_w.good()) return std::unexpected(InternalError::BudgetExceeded);

    Text new_cache = opt.has_cached_text ? opt.cached_text : sf.cached_text;
    Text trailing{};
    if (opt.has_extract_trailing && !opt.extract_trailing_text.empty()) {
        const auto pos = new_cache.rfind(opt.extract_trailing_text);
        if (pos == Text::npos || pos + opt.extract_trailing_text.size() != new_cache.size()) {
            return std::unexpected(InternalError::Conflict);
        }
        new_cache = new_cache.substr(0, pos);
        trailing = opt.extract_trailing_text;
    }

    // In-place fast path: preserves w:fldSimple, split <w:instrText> runs, bold <w:rPr>, and strips w:dirty.
    const bool can_inplace_simple = (!sf.is_complex && !opt.has_extract_trailing);
    const bool cache_span = sf.has_separate && sf.begin_fldchar_end <= sf.sep_run_end &&
                            sf.sep_run_end <= sf.end_run_start && sf.end_run_start < sf.end_byte &&
                            (!sf.result_t_count || (sf.result_t_begin >= sf.sep_run_end &&
                                                   sf.result_t_end <= sf.end_run_start));
    const bool can_inplace_complex = sf.is_complex && !opt.has_extract_trailing &&
                                     (cache_span || new_cache == sf.cached_text) && (!instr_changed || target_only);
    if (can_inplace_simple || can_inplace_complex) {
        Vec<word::BookmarkPatch> runs(env.memory, Budget::staging);
        if (sf.is_complex && target_only) {
            if (auto r = plan_instruction_runs(sf, instr_pieces, opt.target_bookmark, runs); !r)
                return std::unexpected(r.error());
        }
        Writer rep(env);
        emit_inplace_field_update(rep, doc_xml, sf, {runs.data(), runs.size()}, instr_changed, instr_w.text(), new_cache);
        if (!rep.good()) return word::budget;
        if (auto r = splice_and_commit(*this, writer, *doc_uri, doc_xml, sf.start_byte, sf.end_byte, rep.text()); !r)
            return std::unexpected(r.error());
        return 1u;
    }

    Writer pre_run(env), post_run(env), clean_field(env);
    extract_field_outer_fragments(doc_xml, sf, pre_run, post_run, clean_field);
    if (!pre_run.good() || !post_run.good() || !clean_field.good()) return std::unexpected(InternalError::BudgetExceeded);

    Writer rep(env);
    rep << pre_run.text();
    write_complex_field_runs(rep, sf.prefix, sf.word_ns, instr_w.text(), new_cache, sf.cache_rpr);
    if (!trailing.empty()) write_text_run(rep, sf.prefix, sf.word_ns, sf.cache_rpr, trailing);
    rep << post_run.text();
    if (!rep.good()) return std::unexpected(InternalError::BudgetExceeded);

    if (auto r = splice_and_commit(*this, writer, *doc_uri, doc_xml, sf.start_byte, sf.end_byte, rep.text()); !r) {
        return std::unexpected(r.error());
    }
    return 1u;
}

} // namespace ox
