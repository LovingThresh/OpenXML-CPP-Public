int word_math_insert_omml(openxml_doc_t& doc, const openxml_cmd_word_insert_omml_t& r, void* out) noexcept {
    if (!r.tree) return OPENXML_ERR_INVALID_ARGUMENT;
    const auto& t = *r.tree;
    const uint64_t tbits = t.present_bits[0];
    if (r.insert_position > OPENXML_INSERT_POS_AT_OFFSET) return OPENXML_ERR_INVALID_ARGUMENT;

    const bool has_offset = (r.present_bits[0] & 1u) != 0;
    if (!doc.packaged()) {
        if (text(r.anchor_locator) != "p:0") return OPENXML_ERR_STALE_LOCATOR;
        if (has_offset && r.char_offset_utf8 != 0) return OPENXML_ERR_INVALID_ARGUMENT;
    } else {
        if (r.insert_position == OPENXML_INSERT_POS_AT_OFFSET && !has_offset) return OPENXML_ERR_INVALID_ARGUMENT;
        if (r.insert_position != OPENXML_INSERT_POS_AT_OFFSET && has_offset) return OPENXML_ERR_INVALID_ARGUMENT;
    }

    ox::Vec<ox::OmmlNode> nodes(doc.env.memory, Budget::staging);
    if (auto e = status(nodes.reserve(t.nodes.len))) return e;
    for (uint32_t i = 0; i < t.nodes.len; ++i) {
        if (doc.cancel.requested()) return OPENXML_ERR_CANCELLED;
        const auto& n = item<openxml_omml_node_t>(t.nodes, i);
        ox::OmmlNode out_n{};
        out_n.kind = n.kind;
        out_n.role = n.role;
        out_n.parent_idx = n.parent_idx;
        out_n.first_child_idx = n.first_child_idx;
        out_n.next_sibling_idx = n.next_sibling_idx;
        out_n.text_offset = n.text_offset;
        out_n.text_len = n.text_len;
        out_n.props_idx = n.props_idx;
        out_n.flags = n.flags;
        if (auto e = status(nodes.push(out_n))) return e;
    }

    ox::Vec<ox::OmmlProps> props(doc.env.memory, Budget::staging);
    if ((tbits & 1u) != 0 && t.props_pool.len > 0) {
        if (auto e = status(props.reserve(t.props_pool.len))) return e;
        for (uint32_t i = 0; i < t.props_pool.len; ++i) {
            if (doc.cancel.requested()) return OPENXML_ERR_CANCELLED;
            openxml_omml_props_t sp{};
            std::memcpy(&sp,
                        static_cast<const std::byte*>(t.props_pool.ptr) + std::size_t(i) * t.props_pool.elem_stride,
                        std::min<std::size_t>(t.props_pool.elem_stride, sizeof(sp)));
            const uint64_t pb = sp.present_bits[0];
            ox::OmmlProps dp{};
            dp.has_begin_char = (pb & (1u << 0)) != 0;
            dp.begin_char_utf32 = sp.begin_char_utf32;
            dp.has_end_char = (pb & (1u << 1)) != 0;
            dp.end_char_utf32 = sp.end_char_utf32;
            dp.has_matrix_rows = (pb & (1u << 2)) != 0;
            dp.matrix_rows = sp.matrix_rows;
            dp.has_matrix_cols = (pb & (1u << 3)) != 0;
            dp.matrix_cols = sp.matrix_cols;
            dp.has_frac_type = (pb & (1u << 4)) != 0;
            dp.frac_type = sp.frac_type;
            dp.has_delim_grow = (pb & (1u << 5)) != 0;
            dp.delim_grow = sp.delim_grow;
            dp.has_rad_hide_deg = (pb & (1u << 6)) != 0;
            dp.rad_hide_deg = sp.rad_hide_deg;
            dp.has_script_style = (pb & (1u << 7)) != 0;
            dp.script_style = sp.script_style;
            if (auto e = status(props.push(dp))) return e;
        }
    }

    ox::OmmlTreeInput tree{};
    tree.nodes = {nodes.data(), nodes.size()};
    tree.utf8_pool = text(t.utf8_pool);
    tree.props_pool = {props.data(), props.size()};
    tree.max_depth_limit = (tbits & 2u) != 0 ? t.max_depth_limit : 64u;
    tree.display_mode = (tbits & 4u) != 0 ? t.display_mode : OPENXML_OMML_DISPLAY_MODE_INLINE;

    if (!doc.packaged()) {
        if (auto e = status(doc.set_fragment_math(tree))) return e;
        *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, 1, 0};
        return OPENXML_OK;
    }

    ox::WordOmmlInsert opt{};
    opt.anchor_locator = text(r.anchor_locator);
    opt.insert_position = r.insert_position;
    opt.has_offset = has_offset;
    opt.char_offset_utf8 = r.char_offset_utf8;
    opt.tree = tree;
    auto changed = doc.insert_word_omml(doc.active_writer, opt);
    if (!changed) return status(changed.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *changed, 0};
    return OPENXML_OK;
}
