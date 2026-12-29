int word_structure_list_bookmarks(const openxml_view_t* view, const openxml_cmd_word_list_bookmarks_t* req,
                                          openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    Text scope;
    if (!word_input::Bits{req->present_bits[0]}.read(0, req->scope, scope)) return OPENXML_ERR_INVALID_ARGUMENT;
    ox::WordBookmarks result(env);
    if (auto e = status(doc.list_word_bookmarks(scope, result))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    const auto root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", result.items.size());
    const auto arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "bookmarks");
    for (uint32_t i = 0; i < result.items.size() && tree.ok; ++i) {
        const auto& b = result.items[i];
        const auto item = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_text(item, "name", b.name);
        tree.add_text(item, "id", b.id);
        tree.add_text(item, "scope", b.scope);
        tree.add_text(item, "start_block_id", b.start_block);
        tree.add_text(item, "end_block_id", b.end_block);
        tree.add_int(item, "start_offset", b.start_offset);
        tree.add_int(item, "end_offset", b.end_offset);
        tree.add_text(item, "text", b.text);
        tree.add_bool(item, "spans_blocks", b.spans_blocks);
        tree.add_bool(item, "spans_cells", b.spans_cells);
        tree.add_bool(item, "inside_field", b.inside_field);
        tree.add_bool(item, "field_balanced", b.balanced);
        tree.add_bool(item, "is_column_range", b.column);
        tree.add_bool(item, "is_hidden", b.hidden);
        tree.add_bool(item, "writeable", b.blocked_by.empty());
        tree.add_text(item, "blocked_by", b.blocked_by);
    }
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& obj) -> int {
        return tree.materialize(obj, doc.revision);
    }, env);
}

int word_layout_inspect_layout(const openxml_view_t* view, const openxml_cmd_word_inspect_layout_t* req,
                                      openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    word_input::Bits b{req->present_bits[0]};
    const bool headers = !b.has(1) || req->include_headers_footers != OPENXML_TRIBOOL_NO;
    const bool theme = !b.has(2) || req->include_theme != OPENXML_TRIBOOL_NO;
    ox::WordLayout data(env);
    if (auto e = status(doc.inspect_word_layout(b.has(0), b.has(0) ? req->section : 0, headers, theme, data))) return e;
    ValueTreeBuilder tree(env, &diag.phase);
    auto object = [&](uint32_t parent, Text key) { return tree.add_node(parent, OPENXML_VALUE_KIND_OBJECT, key); };
    const auto root = object(UINT32_MAX, {});
    tree.add_int(root, "section_count", data.sections.size());
    tree.add_int(root, "total_sections", data.count);
    tree.add_int(root, "paragraph_count", data.paragraphs);
    tree.add_int(root, "table_count", data.tables);
    tree.add_bool(root, "even_and_odd_headers", data.even_odd);
    tree.add_bool(root, "track_revisions", data.track);
    if (data.tab_stop) {
        tree.add_int(root, "default_tab_stop_twips", data.tab_stop);
        tree.add_double(root, "default_tab_stop_pt", data.tab_stop / 20.0);
    }
    if (data.zoom) tree.add_int(root, "zoom_percent", data.zoom);
    if (theme && !data.theme.empty()) tree.add_text(object(root, "theme"), "name", data.theme);
    const auto arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "sections");
    for (uint32_t i = 0; i < data.sections.size() && tree.ok; ++i) {
        const auto& s = data.sections[i];
        auto item = object(arr, {});
        tree.add_int(item, "index", s.index);
        tree.add_text(item, "break_type", s.type);
        tree.add_bool(item, "different_first_page", s.first_page);
        tree.add_bool(item, "different_odd_even", data.even_odd);
        if (s.has_start) tree.add_int(item, "page_number_start", s.start);
        auto size = object(item, "page_size");
        tree.add_bool(size, "explicit", s.width && s.height);
        tree.add_text(size, "orientation", s.orientation);
        tree.add_int(size, "width_twips", s.width);
        tree.add_int(size, "height_twips", s.height);
        tree.add_double(size, "width_pt", s.width / 20.0);
        tree.add_double(size, "height_pt", s.height / 20.0);
        if (s.has_margins) {
            auto m = object(item, "margins");
            constexpr Text pt[] = {"top_pt","right_pt","bottom_pt","left_pt","header_pt","footer_pt","gutter_pt"};
            constexpr Text twips[] = {"top_twips","right_twips","bottom_twips","left_twips","header_twips","footer_twips","gutter_twips"};
            for (unsigned j = 0; j < 7; ++j) {
                tree.add_double(m, pt[j], s.margins[j] / 20.0);
                tree.add_int(m, twips[j], s.margins[j]);
            }
        }
        tree.add_int(object(item, "columns"), "count", s.columns);
        if (s.border_size || !s.border_color.empty()) {
            auto borders = object(item, "page_borders");
            tree.add_double(borders, "width_pt", s.border_size / 8.0);
            tree.add_text(borders, "color", s.border_color);
        }
        if (!s.grid.empty() || s.grid_pitch) {
            auto grid = object(item, "doc_grid");
            tree.add_text(grid, "type", s.grid);
            tree.add_int(grid, "line_pitch", s.grid_pitch);
        }
        if (!s.line_restart.empty() || s.line_count) {
            auto lines = object(item, "line_numbers");
            tree.add_text(lines, "restart", s.line_restart);
            tree.add_int(lines, "count_by", s.line_count);
        }
        if (headers) for (unsigned k = 0; k < 2; ++k) {
            auto list = tree.add_node(item, OPENXML_VALUE_KIND_ARRAY, k ? "footers" : "headers");
            constexpr Text kinds[] = {"default","first","even"};
            for (unsigned j = 0; j < 3; ++j) {
                auto& h = s.stories[3*k+j];
                if (h.id.empty()) continue;
                auto story = object(list, {});
                tree.add_text(story, "type", kinds[j]);
                tree.add_text(story, "rel_id", h.id);
                tree.add_text(story, "part_uri", h.uri);
                tree.add_text(story, "text", h.text);
                tree.add_bool(story, "inherited", h.inherited);
                tree.add_bool(story, "has_page_number_field", h.page);
                tree.add_bool(story, "has_total_pages_field", h.total);
            }
        }
    }
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& obj) -> int {
        return tree.materialize(obj, doc.revision);
    }, env);
}

int word_math_inspect_omml(const openxml_view_t* view, const openxml_cmd_word_inspect_omml_t* req,
                                  openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    ox::WordOmmlInspection result(env);
    if (auto e = status(doc.inspect_word_omml(text(req->anchor_locator), result))) return e;

    constexpr Text kKinds[] = {
        "ROOT", "RUN", "FRAC", "RAD", "SUP", "SUB", "MATRIX", "DELIMITER",
        "NARY", "SUB_SUP", "LIM_LOW", "LIM_UPP", "GROUP",
    };
    constexpr Text kRoles[] = {
        "NONE", "BODY", "NUM", "DEN", "RAD_E", "BASE", "SUP", "SUB", "DEG", "LIM",
    };
    constexpr Text kFracs[] = {"BAR", "SKEWED", "LINEAR", "NO_BAR"};
    constexpr Text kStyles[] = {"NORMAL", "BOLD", "ITALIC", "BOLD_ITALIC"};

    ValueTreeBuilder tree(env, &diag.phase);
    const auto root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_int(root, "count", result.equations.size());
    const auto arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "equations");
    for (uint32_t i = 0; i < result.equations.size() && tree.ok; ++i) {
        const auto& eq = result.equations[i];
        const auto item = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(item, "index", i);
        tree.add_text(item, "block_id", eq.block_id);
        tree.add_text(item, "display_mode", eq.display_mode ? "DISPLAY" : "INLINE");
        tree.add_text(item, "utf8_pool", eq.utf8_pool);
        tree.add_text(item, "xml", eq.raw_xml);
        const auto nodes_arr = tree.add_node(item, OPENXML_VALUE_KIND_ARRAY, "nodes");
        for (uint32_t j = 0; j < eq.nodes.size() && tree.ok; ++j) {
            const auto& n = eq.nodes[j];
            const auto obj = tree.add_node(nodes_arr, OPENXML_VALUE_KIND_OBJECT, {});
            tree.add_text(obj, "kind", n.kind < std::size(kKinds) ? kKinds[n.kind] : Text{});
            tree.add_int(obj, "kind_id", n.kind);
            tree.add_text(obj, "role", n.role < std::size(kRoles) ? kRoles[n.role] : Text{});
            tree.add_int(obj, "role_id", n.role);
            tree.add_int(obj, "parent_idx", n.parent_idx == UINT32_MAX ? int64_t(-1) : int64_t(n.parent_idx));
            tree.add_int(obj, "first_child_idx", n.first_child_idx == UINT32_MAX ? int64_t(-1) : int64_t(n.first_child_idx));
            tree.add_int(obj, "next_sibling_idx", n.next_sibling_idx == UINT32_MAX ? int64_t(-1) : int64_t(n.next_sibling_idx));
            tree.add_int(obj, "text_offset", n.text_offset);
            tree.add_int(obj, "text_len", n.text_len);
            tree.add_int(obj, "props_idx", n.props_idx == UINT32_MAX ? int64_t(-1) : int64_t(n.props_idx));
        }
        const auto props_arr = tree.add_node(item, OPENXML_VALUE_KIND_ARRAY, "props_pool");
        for (uint32_t j = 0; j < eq.props_pool.size() && tree.ok; ++j) {
            const auto& p = eq.props_pool[j];
            const auto obj = tree.add_node(props_arr, OPENXML_VALUE_KIND_OBJECT, {});
            if (p.has_begin_char) tree.add_int(obj, "begin_char_utf32", p.begin_char_utf32);
            if (p.has_end_char) tree.add_int(obj, "end_char_utf32", p.end_char_utf32);
            if (p.has_matrix_rows) tree.add_int(obj, "matrix_rows", p.matrix_rows);
            if (p.has_matrix_cols) tree.add_int(obj, "matrix_cols", p.matrix_cols);
            if (p.has_frac_type && p.frac_type < std::size(kFracs)) tree.add_text(obj, "frac_type", kFracs[p.frac_type]);
            if (p.has_delim_grow) tree.add_bool(obj, "delim_grow", p.delim_grow == OPENXML_TRIBOOL_YES);
            if (p.has_rad_hide_deg) tree.add_bool(obj, "rad_hide_deg", p.rad_hide_deg == OPENXML_TRIBOOL_YES);
            if (p.has_script_style && p.script_style < std::size(kStyles)) tree.add_text(obj, "script_style", kStyles[p.script_style]);
        }
    }
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& obj) -> int {
        return tree.materialize(obj, doc.revision);
    }, env);
}

int word_stories_read_story(const openxml_view_t* view, const openxml_cmd_word_read_story_t* req,
                                   openxml_result_t** out, QueryDiagnostic& diag) noexcept {
    auto& env = view->env;
    const auto& doc = view->snapshot.image();
    word_input::Bits b{req->present_bits[0]};
    Text part_uri;
    if (!b.read(0, req->part_uri, part_uri)) return OPENXML_ERR_INVALID_ARGUMENT;
    const uint64_t offset = b.has(1) ? req->offset : 0u;
    const uint32_t limit = b.has(2) ? req->limit : 0u;

    ox::WordStoryReadResult result(env);
    const Text story = text(req->story);
    {
        // Never wait on another reader or serialize independent projections.
        // A random offset restarts at that offset. Adjacent pages may vary in size.
        std::unique_lock lock(view->story_gate, std::try_to_lock);
        if (!lock.owns_lock()) {
            if (auto e = status(doc.read_word_story(story, part_uri, offset, limit, result))) return e;
        } else {
            auto& cursor = view->story_cursor;
            if (!cursor.matches(view->snapshot, story, part_uri, offset)) {
                cursor.close();
                if (auto e = status(cursor.open(view->snapshot, story, part_uri, offset))) return e;
            }
            if (auto e = status(cursor.next_page(limit, result))) return e;
            if (!result.has_more) cursor.close();
        }
    }

    ox::String combined(env.memory, ox::Budget::staging);
    for (std::size_t i = 0; i < result.paragraphs.size(); ++i) {
        if (i > 0 && !combined.push('\n')) return OPENXML_ERR_BUDGET_EXCEEDED;
        const Text pt = result.paragraphs[i].text;
        if (!pt.empty() && !combined.append(pt.data(), pt.size())) return OPENXML_ERR_BUDGET_EXCEEDED;
    }

    ValueTreeBuilder tree(env, &diag.phase);
    const auto root = tree.add_node(UINT32_MAX, OPENXML_VALUE_KIND_OBJECT, {});
    tree.add_text(root, "story", result.story);
    tree.add_text(root, "part_uri", result.part_uri);
    tree.add_int(root, "offset", offset);
    tree.add_int(root, "limit", limit);
    tree.add_text(root, "status", result.window_end ? "window_end" : "complete");
    tree.add_int(root, "count", result.paragraphs.size());
    tree.add_bool(root, "has_more", result.has_more);
    tree.add_text(root, "text", combined.size() ? Text{combined.data(), combined.size()} : Text{});
    const auto arr = tree.add_node(root, OPENXML_VALUE_KIND_ARRAY, "paragraphs");
    for (std::size_t i = 0; i < result.paragraphs.size() && tree.ok; ++i) {
        const auto& p = result.paragraphs[i];
        const auto obj = tree.add_node(arr, OPENXML_VALUE_KIND_OBJECT, {});
        tree.add_int(obj, "ordinal", p.ordinal);
        tree.add_int(obj, "table_depth", p.table_depth);
        tree.add_int(obj, "textbox_depth", p.textbox_depth);
        tree.add_text(obj, "paragraph_id", p.paragraph_id);
        tree.add_text(obj, "record_id", p.record_id);
        tree.add_text(obj, "text", p.text);
    }
    if (!tree.ok) return tree.error;
    return acquire_initialized(env, Budget::blob_leases, out, [&](openxml_result_t& obj) -> int {
        return tree.materialize(obj, doc.revision);
    }, env);
}
