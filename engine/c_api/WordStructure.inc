namespace word_input {
int receipt(openxml_doc_t& doc, void* out, ox::Expected<uint32_t> count) noexcept {
    if (!count) return status(count.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *count, 0};
    return 0;
}

int word_structure_delete_block(openxml_doc_t& doc, const openxml_cmd_word_delete_block_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordBlockEdit o{ox::WordBlockEdit::Kind::Delete};
    ox::Vec<Text> ids(doc.env.memory, Budget::staging);
    if (b.has(2)) {
        if (b.has(0) || b.has(1)) return bad;
        if (int e = children(*r.range, 0, [&](Field f) {
            if (f.key == "start") return f.str(o.first) ? 0 : bad;
            if (f.key == "end") return f.str(o.last) ? 0 : bad;
            return bad;
        })) return e;
        if (o.first.empty() || o.last.empty()) return bad;
    } else {
        if (b.has(0) && !ids.push(text(r.block_id))) return full;
        if (b.has(1)) {
            if (!r.block_ids.len) return bad;
            for (uint32_t i = 0; i < r.block_ids.len; ++i)
                if (!ids.push(text(item<openxml_str_t>(r.block_ids, i)))) return full;
        }
        o.blocks = {ids.data(), ids.size()};
    }
    o.track = b.yes(4, r.track_revisions);
    if (!b.read(3, r.author, o.author) || (b.has(3) && (!o.track || !valid_review_label(o.author)))) return bad;
    return receipt(doc, out, doc.edit_word_blocks(doc.active_writer, o, nullptr));
}

int word_structure_move_block(openxml_doc_t& doc, const openxml_cmd_word_move_block_t& r, void* out) noexcept {
    ox::WordBlockEdit o{ox::WordBlockEdit::Kind::Move};
    o.first = text(r.block_id);
    o.anchor = text(r.anchor);
    if (!Bits{r.present_bits[0]}.read(0, r.position, o.position)) return bad;
    return receipt(doc, out, doc.edit_word_blocks(doc.active_writer, o, nullptr));
}

int word_structure_replace_bookmark_text(openxml_doc_t& doc, const openxml_cmd_word_replace_bookmark_text_t& r,
                                         void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordBookmarkEdit o{text(r.name), text(r.text), b.yes(0, r.match_case),
        !b.has(1) || r.preserve_first_run_formatting != OPENXML_TRIBOOL_NO, b.yes(2, r.allow_internal_bookmarks),
        b.yes(3, r.allow_inside_field), b.yes(4, r.allow_column_range), b.yes(5, r.allow_duplicate_name)};
    if (b.has(6)) {
        o.new_name = text(r.new_name);
        if (o.new_name.empty()) return bad;
        for (unsigned char c : o.new_name) {
            if (c <= 0x20 || c == '"' || c == '\'' || c == '<' || c == '>' || c == '&') return bad;
        }
    }
    o.keep_text = b.yes(7, r.keep_text);
    o.update_references = b.yes(8, r.update_references);
    if ((o.keep_text || o.update_references) && o.new_name.empty()) return bad;
    return receipt(doc, out, doc.replace_word_bookmark(doc.active_writer, o));
}

int word_structure_set_custom_property(openxml_doc_t& doc, const openxml_cmd_word_set_custom_property_t& r,
                                       void* out) noexcept {
    Bits b{r.present_bits[0]};
    bool get = b.has(1) && r.action == OPENXML_WORD_ACTION_SET_CUSTOM_PROPERTY_GET;
    if (get == b.has(0)) return bad;
    Text value, type;
    char buf[64];
    if (!get) {
        const auto& n = item<Node>(r.value->nodes, 0);
        auto numeric = [&](auto x) {
            auto [p, ec] = std::to_chars(buf, buf + sizeof(buf), x);
            if (ec != std::errc{}) return false;
            value = Text(buf, p - buf);
            return true;
        };
        switch (n.kind) {
        case OPENXML_VALUE_KIND_TEXT: type = "lpwstr"; value = vt_text(*r.value, n); break;
        case OPENXML_VALUE_KIND_INTEGER:
            type = "i8";
            if (!numeric(n.integer_value)) return bad;
            break;
        case OPENXML_VALUE_KIND_NUMBER:
            type = "r8";
            if (!std::isfinite(n.number_value) || !numeric(n.number_value)) return bad;
            break;
        case OPENXML_VALUE_KIND_BOOL: type = "bool"; value = n.integer_value ? "true" : "false"; break;
        case OPENXML_VALUE_KIND_NIL: type = "empty"; break;
        default: return bad;
        }
    }
    return receipt(doc, out, doc.word_property(doc.active_writer, text(r.name), type, value));
}

int word_structure_merge_documents(openxml_doc_t& doc, const openxml_cmd_word_merge_documents_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordBlockEdit o{ox::WordBlockEdit::Kind::Merge};
    if (!b.read(1, r.source_path, o.path) || !b.read(2, r.anchor, o.anchor) ||
        !b.read(3, r.position, o.position)) return bad;
    o.page_break = b.yes(4, r.insert_page_break);
    if (o.page_break && !o.anchor.empty()) return bad;
    ox::Vec<std::byte> packed(doc.env.memory, Budget::staging);
    if (b.has(0)) {
        if (r.source_data.elem_stride == 1)
            o.data = {static_cast<const std::byte*>(r.source_data.ptr), r.source_data.len};
        else {
            if (!packed.reserve(r.source_data.len)) return full;
            for (uint32_t i = 0; i < r.source_data.len; ++i)
                if (!packed.push(item<std::byte>(r.source_data, i))) return full;
            o.data = {packed.data(), packed.size()};
        }
    }
    auto captured = doc.log && doc.log->enabled && b.has(1) ? &doc.last_captured_blob : nullptr;
    return receipt(doc, out, doc.edit_word_blocks(doc.active_writer, o, captured));
}

int word_layout_add_page_break(openxml_doc_t& doc, const openxml_cmd_word_add_page_break_t& r, void* out) noexcept {
    ox::WordBlockEdit o{ox::WordBlockEdit::Kind::Break};
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.kind, o.break_type) || !b.read(1, r.anchor, o.anchor) ||
        !b.read(2, r.position, o.position)) return bad;
    if (o.break_type.empty()) o.break_type = "page";
    if (o.break_type != "page" && o.break_type != "column") return bad;
    return receipt(doc, out, doc.edit_word_blocks(doc.active_writer, o, nullptr));
}

int word_layout_configure_section(openxml_doc_t& doc, const openxml_cmd_word_configure_section_t& r, void* out) noexcept {
    ox::WordSectionEdit o;
    Bits b{r.present_bits[0]};
    o.get = b.has(9) ? r.action == OPENXML_WORD_ACTION_CONFIGURE_SECTION_GET : !b.bits;
    o.add = b.has(9) && r.action == OPENXML_WORD_ACTION_CONFIGURE_SECTION_ADD_BREAK;
    if ((o.get && (b.bits & 511)) || (!o.add && b.has(0)) || (b.has(1) && (b.has(5) || b.has(6)))) return bad;
    if (!b.read(0, r.break_type, o.type) || !b.read(1, r.page_size, o.paper) ||
        !b.read(2, r.orientation, o.orientation)) return bad;
    if (b.has(5) && ((o.width = r.width_pt100) < 5 || o.width > 158400)) return bad;
    if (b.has(6) && ((o.height = r.height_pt100) < 5 || o.height > 158400)) return bad;
    if (b.has(7) && (!(o.columns = r.columns) || o.columns > 45)) return bad;
    if ((o.has_start = b.has(8)) && (o.start = r.page_number_start) > INT32_MAX) return bad;
    if ((o.has_margins = b.has(3))) {
        if (r.margins->nodes.len < 2) return bad;
        if (int e = children(*r.margins, 0, [&](Field f) {
            constexpr Text keys[] = {"top_pt","right_pt","bottom_pt","left_pt","header_pt","footer_pt","gutter_pt"};
            for (unsigned i = 0; i < 7; ++i)
                if (f.key == keys[i]) return f.points(o.margins[i], 0, 1584, 20) ? 0 : bad;
            return bad;
        })) return e;
    }
    if ((o.has_borders = b.has(4))) {
        if (r.page_borders->nodes.len < 2) return bad;
        o.border_size = 8;
        if (int e = children(*r.page_borders, 0, [&](Field f) {
            if (f.key == "width_pt") return f.points(o.border_size, 0.25, 12, 8) ? 0 : bad;
            if (f.key != "color" || !f.str(o.border_color)) return bad;
            if (o.border_color.starts_with('#')) o.border_color.remove_prefix(1);
            return o.border_color.size() == 6 && o.border_color.find_first_not_of("0123456789abcdefABCDEF") == Text::npos ? 0 : bad;
        })) return e;
    }
    return receipt(doc, out, doc.configure_word_section(doc.active_writer, o));
}

int word_layout_set_header_footer(openxml_doc_t& doc, const openxml_cmd_word_set_header_footer_t& r, void* out) noexcept {
    ox::WordHeaderEdit o;
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.kind, o.kind)) return bad;
    if (o.kind.empty()) o.kind = "default";
    if (o.kind != "default" && o.kind != "even" && o.kind != "first") return bad;
    o.has_section = b.has(3);
    if (o.has_section) o.section = r.section_index;
    if (b.has(4)) o.first_page = r.different_first_page;
    o.append = b.has(5) && r.clear_existing == OPENXML_TRIBOOL_NO;
    auto parse = [&](const Tree& t, ox::WordHeaderContent& h) {
        uint8_t page{}, total{};
        bool text_seen = false;
        if (int e = children(t, 0, [&](Field f) {
            if (f.key == "text") return (text_seen = f.str(h.text, true)) ? 0 : bad;
            if (f.key == "page_number") return f.flag(page) ? 0 : bad;
            if (f.key == "total_pages") return f.flag(total) ? 0 : bad;
            return bad;
        })) return e;
        h.page = page == OPENXML_TRIBOOL_YES;
        h.total = total == OPENXML_TRIBOOL_YES;
        h.present = text_seen || h.page || h.total;
        return h.present ? 0 : bad;
    };
    if (b.has(1)) if (int e = parse(*r.header, o.header)) return e;
    if (b.has(2)) if (int e = parse(*r.footer, o.footer)) return e;
    if (!o.header.present && !o.footer.present && (!o.first_page || b.has(0) || b.has(5))) return bad;
    return receipt(doc, out, doc.edit_word_headers(doc.active_writer, o, nullptr));
}

int word_layout_add_watermark(openxml_doc_t& doc, const openxml_cmd_word_add_watermark_t& r, void* out) noexcept {
    ox::WordWatermark o;
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.text, o.text) || !b.read(1, r.font, o.font) ||
        !b.read(2, r.source_resource, o.source) || !b.read(3, r.title, o.title)) return bad;
    if (b.has(4)) o.color = r.color_rgba8;
    if (b.has(5)) o.opacity = r.opacity_pct100k;
    if (b.has(6)) o.width = r.width_pt100;
    if (b.has(7)) o.height = r.height_pt100;
    if (o.width <= 0 || o.height <= 0 || o.width > 158400 || o.height > 158400) return bad;
    o.diagonal = !b.has(8) || r.diagonal != OPENXML_TRIBOOL_NO;
    o.washout = !b.has(9) || r.washout != OPENXML_TRIBOOL_NO;
    return receipt(doc, out, doc.edit_word_headers(doc.active_writer, {}, &o));
}
} // namespace word_input
using word_input::word_structure_delete_block;
using word_input::word_structure_move_block;
using word_input::word_structure_replace_bookmark_text;
using word_input::word_structure_set_custom_property;
using word_input::word_structure_merge_documents;
using word_input::word_layout_add_page_break;
using word_input::word_layout_configure_section;
using word_input::word_layout_set_header_footer;
using word_input::word_layout_add_watermark;
