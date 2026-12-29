namespace word_input {

bool is_ascii_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool valid_utc_timestamp(Text s) noexcept {
    // Require ISO-8601 date-time: YYYY-MM-DDTHH:MM:SS[.(digits)](Z|±HH:MM)
    if (s.size() < 20) return false;
    const int dpos[] = {0, 1, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 17, 18};
    for (int i : dpos) {
        if (!is_ascii_digit(s[i])) return false;
    }
    if (s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;
    std::size_t p = 19;
    if (p < s.size() && s[p] == '.') {
        ++p;
        std::size_t frac_start = p;
        while (p < s.size() && is_ascii_digit(s[p])) ++p;
        if (p == frac_start) return false;
    }
    if (p >= s.size()) return false;
    if (s[p] == 'Z') return p + 1 == s.size();
    if (s[p] == '+' || s[p] == '-') {
        return p + 6 == s.size() && is_ascii_digit(s[p + 1]) && is_ascii_digit(s[p + 2]) &&
               s[p + 3] == ':' && is_ascii_digit(s[p + 4]) && is_ascii_digit(s[p + 5]);
    }
    return false;
}

int word_review_add_comment(openxml_doc_t& doc, const openxml_cmd_word_add_comment_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordCommentAdd opt{};
    opt.block_id = text(r.block_id);
    opt.text = text(r.text);
    if (opt.block_id.empty()) return bad;
    if (b.has(0)) opt.quote = text(r.quote);
    if (b.has(1)) opt.expected_hash = text(r.expected_content_hash);
    if (b.has(2)) {
        opt.author = text(r.author);
        if (opt.author.empty() || !valid_review_label(opt.author)) return bad;
    }
    if (b.has(3)) {
        opt.initials = text(r.initials);
        if (opt.initials.empty() || !valid_review_label(opt.initials)) return bad;
    }
    if (b.has(4)) {
        opt.timestamp_utc = text(r.timestamp_utc);
        if (!valid_utc_timestamp(opt.timestamp_utc)) return bad;
    }
    if (b.has(5)) {
        opt.has_start = true;
        opt.start_offset = r.start_offset;
    }
    if (b.has(6)) {
        opt.has_end = true;
        opt.end_offset = r.end_offset;
    }
    if (opt.has_start != opt.has_end) return bad;
    if (b.has(7)) {
        if (r.allow_overlap > OPENXML_TRIBOOL_YES) return bad;
        opt.allow_overlap = r.allow_overlap == OPENXML_TRIBOOL_YES;
    }
    return receipt(doc, out, doc.add_word_comment(doc.active_writer, opt));
}

int word_review_manage_comments(openxml_doc_t& doc, const openxml_cmd_word_manage_comments_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    if (!b.has(5)) return bad;
    const uint8_t action = r.action;
    ox::WordCommentManage opt{};
    opt.action = action;

    if (action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_LIST) {
        if ((b.bits & ((1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 6))) != 0) return bad;
    } else if (action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_REPLY) {
        if (!b.has(0) || !b.has(1) || b.has(6)) return bad;
        opt.comment_id = text(r.comment_id);
        opt.text = text(r.text);
        if (opt.comment_id.empty() || opt.text.empty()) return bad;
        if (b.has(2)) {
            opt.author = text(r.author);
            if (opt.author.empty() || !valid_review_label(opt.author)) return bad;
        }
        if (b.has(3)) {
            opt.initials = text(r.initials);
            if (opt.initials.empty() || !valid_review_label(opt.initials)) return bad;
        }
        if (b.has(4)) {
            opt.timestamp_utc = text(r.timestamp_utc);
            if (!valid_utc_timestamp(opt.timestamp_utc)) return bad;
        }
    } else if (action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_SET_DONE ||
               action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_RESOLVE) {
        if (!b.has(0) || (b.bits & ((1u << 1) | (1u << 2) | (1u << 3) | (1u << 4))) != 0) return bad;
        opt.comment_id = text(r.comment_id);
        if (opt.comment_id.empty()) return bad;
        if (b.has(6)) {
            if (r.done == OPENXML_TRIBOOL_UNSET || r.done > OPENXML_TRIBOOL_YES) return bad;
            opt.has_done = true;
            opt.done = r.done == OPENXML_TRIBOOL_YES;
        }
    } else if (action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_EDIT) {
        if (!b.has(0) || !b.has(1) || (b.bits & ((1u << 2) | (1u << 3) | (1u << 4) | (1u << 6))) != 0) return bad;
        opt.comment_id = text(r.comment_id);
        opt.text = text(r.text);
        if (opt.comment_id.empty()) return bad;
    } else if (action == OPENXML_WORD_ACTION_MANAGE_COMMENTS_DELETE) {
        if (!b.has(0) || (b.bits & ((1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 6))) != 0) return bad;
        opt.comment_id = text(r.comment_id);
        if (opt.comment_id.empty()) return bad;
    } else {
        return bad;
    }
    return receipt(doc, out, doc.manage_word_comments(doc.active_writer, opt));
}

int word_review_set_track_revisions(openxml_doc_t& doc, const openxml_cmd_word_set_track_revisions_t& r,
                                    void* out) noexcept {
    if (r.enabled == OPENXML_TRIBOOL_UNSET || r.enabled > OPENXML_TRIBOOL_YES) return bad;
    return receipt(doc, out, doc.set_word_track_revisions(doc.active_writer, r.enabled == OPENXML_TRIBOOL_YES));
}

int word_review_manage_revisions(openxml_doc_t& doc, const openxml_cmd_word_manage_revisions_t& r,
                                 void* out) noexcept {
    Bits b{r.present_bits[0]};
    if (!b.has(2)) return bad;
    const uint8_t action = r.action;
    ox::WordRevisionManage opt{};
    opt.action = action;
    ox::Vec<Text> ids(doc.env.memory, Budget::staging);

    if (action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_LIST ||
        action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_ACCEPT_ALL ||
        action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_REJECT_ALL) {
        if (b.has(0) || b.has(1)) return bad;
    } else if (action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_ACCEPT_ONE ||
               action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_REJECT_ONE) {
        if (!b.has(0) || b.has(1)) return bad;
        opt.revision_id = text(r.revision_id);
        if (opt.revision_id.empty()) return bad;
    } else if (action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_ACCEPT_SELECTED ||
               action == OPENXML_WORD_ACTION_MANAGE_REVISIONS_REJECT_SELECTED) {
        if (b.has(0) || !b.has(1) || r.revision_ids.len == 0) return bad;
        if (!ids.reserve(r.revision_ids.len)) return full;
        for (uint32_t i = 0; i < r.revision_ids.len; ++i) {
            Text id = text(item<openxml_str_t>(r.revision_ids, i));
            if (id.empty()) return bad;
            for (std::size_t j = 0; j < ids.size(); ++j) {
                if (ids[j] == id) return bad;
            }
            if (!ids.push(id)) return full;
        }
        opt.revision_ids = {ids.data(), ids.size()};
    } else {
        return bad;
    }
    return receipt(doc, out, doc.manage_word_revisions(doc.active_writer, opt));
}

int word_review_protect_document(openxml_doc_t& doc, const openxml_cmd_word_protect_document_t& r,
                                 void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordDocumentProtect opt{};
    if (b.has(0)) {
        opt.kind = text(r.kind);
        if (opt.kind.empty()) return bad;
    }
    if (b.has(1)) {
        if (r.enforce == OPENXML_TRIBOOL_UNSET || r.enforce > OPENXML_TRIBOOL_YES) return bad;
        opt.enforce = r.enforce == OPENXML_TRIBOOL_YES;
    }
    if (b.has(2)) {
        if (r.allow_formatting == OPENXML_TRIBOOL_UNSET || r.allow_formatting > OPENXML_TRIBOOL_YES) return bad;
        opt.allow_formatting = r.allow_formatting == OPENXML_TRIBOOL_YES;
    }
    return receipt(doc, out, doc.protect_word_document(doc.active_writer, opt));
}

int word_review_add_document_task(openxml_doc_t& doc, const openxml_cmd_word_add_document_task_t& r,
                                  void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordDocumentTaskAdd opt{};
    opt.comment_id = text(r.comment_id);
    opt.assignee = text(r.assignee);
    if (opt.comment_id.empty() || opt.assignee.empty() || !valid_review_label(opt.assignee)) return bad;
    if (b.has(0)) {
        opt.due_utc = text(r.due_utc);
        if (!valid_utc_timestamp(opt.due_utc)) return bad;
    }
    return receipt(doc, out, doc.add_word_document_task(doc.active_writer, opt));
}

int word_review_update_document_task(openxml_doc_t& doc, const openxml_cmd_word_update_document_task_t& r,
                                     void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordDocumentTaskUpdate opt{};
    opt.task_id = text(r.task_id);
    if (opt.task_id.empty()) return bad;
    if (b.has(0)) {
        opt.assignee = text(r.assignee);
        if (opt.assignee.empty() || !valid_review_label(opt.assignee)) return bad;
    }
    if (r.done == OPENXML_TRIBOOL_UNSET || r.done > OPENXML_TRIBOOL_YES) return bad;
    opt.done = r.done == OPENXML_TRIBOOL_YES;
    return receipt(doc, out, doc.update_word_document_task(doc.active_writer, opt));
}

} // namespace word_input
using word_input::word_review_add_comment;
using word_input::word_review_manage_comments;
using word_input::word_review_set_track_revisions;
using word_input::word_review_manage_revisions;
using word_input::word_review_protect_document;
using word_input::word_review_add_document_task;
using word_input::word_review_update_document_task;
