#include "Handles.hpp"
#if OPENXML_ENABLE_SHEET
#include "ox/SheetRenderTypes.hpp"
#endif
#if OPENXML_ENABLE_WORD
#include "ox/WordRenderTypes.hpp"
#endif
#if OPENXML_ENABLE_DECK
#include "ox/DeckRenderTypes.hpp"
#endif

using namespace ox::abi;

namespace {

inline openxml_slice_t make_slice(const void* ptr, uint32_t len, uint32_t elem_stride) noexcept {
    openxml_slice_t s{};
    s.ptr = ptr;
    s.len = len;
    s.elem_stride = elem_stride;
    return s;
}

template<class Query>
int copy_render_query(const Query* req, Query& copy) noexcept {
    if (int e = copy_input_prefix(req, copy)) return e;
    if (copy.reserved_tail) return OPENXML_ERR_INVALID_ARGUMENT;
    if constexpr (requires { copy.reserved_pad; })
        if (copy.reserved_pad) return OPENXML_ERR_INVALID_ARGUMENT;
    return OPENXML_OK;
}

#if OPENXML_ENABLE_SHEET
int parse_query(const openxml_sheet_render_query_t* req, ox::SheetRenderQuerySpec& out) noexcept {
    out = {};
    if (!req) return OPENXML_OK;
    openxml_sheet_render_query_t copy{};
    if (int e = copy_render_query(req, copy)) return e;
    const uint64_t bits = copy.present_bits[0];
    if (bits & (UINT64_C(1) << 0)) {
        if (auto e = validate_text(copy.sheet_locator)) return e;
        out.sheet_locator = ox::Text(copy.sheet_locator.ptr, copy.sheet_locator.byte_len);
    }
    if (bits & (UINT64_C(1) << 1)) {
        if (copy.start_row0 >= 1048576u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.start_row0 = copy.start_row0;
        out.has_start_row = true;
    }
    if (bits & (UINT64_C(1) << 2)) {
        if (copy.max_rows == 0 || copy.max_rows > 1048576u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.max_rows = copy.max_rows;
        out.has_max_rows = true;
    }
    if (bits & (UINT64_C(1) << 3)) {
        if (copy.start_col0 >= 16384u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.start_col0 = copy.start_col0;
        out.has_start_col = true;
    }
    if (bits & (UINT64_C(1) << 4)) {
        if (copy.max_cols == 0 || copy.max_cols > 16384u) return OPENXML_ERR_INVALID_ARGUMENT;
        out.max_cols = copy.max_cols;
        out.has_max_cols = true;
    }
    if (bits & (UINT64_C(1) << 5)) {
        out.include_print = copy.include_print != 0;
    }
    if (bits & (UINT64_C(1) << 6)) {
        out.include_resources = copy.include_resources != 0;
    }
    return OPENXML_OK;
}
#endif

auto arena_copy_str(ox::Arena& arena, ox::Text s, openxml_str_t& dst) noexcept -> int {
    dst = {};
    if (s.empty()) return OPENXML_OK;
    auto mem = arena.take(s.size(), 1);
    if (!mem) return status(mem.error());
    std::memcpy(*mem, s.data(), s.size());
    dst.ptr = static_cast<const char*>(*mem);
    dst.byte_len = s.size();
    return OPENXML_OK;
}

template<class T>
auto arena_alloc(ox::Arena& arena, std::size_t count, T*& out_ptr) noexcept -> int {
    out_ptr = nullptr;
    if (count == 0) return OPENXML_OK;
    auto mem = arena.take(count * sizeof(T), alignof(T));
    if (!mem) return status(mem.error());
    out_ptr = static_cast<T*>(*mem);
    std::memset(out_ptr, 0, count * sizeof(T));
    return OPENXML_OK;
}

} // namespace

extern "C" {

int32_t openxml_view_project_sheet_layout(const openxml_view_t* key,
                                          const openxml_sheet_render_query_t* query,
                                          openxml_result_t** out_result,
                                          openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;

#if !OPENXML_ENABLE_SHEET
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::SheetRenderQuerySpec spec{};
    if (auto e = parse_query(query, spec)) return e;

    ox::SheetRenderLayoutData data(view->env);
    if (auto r = view->snapshot.image().project_sheet_layout(spec, data); !r) {
        return status(r.error());
    }

    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        const std::size_t need =
            sizeof(openxml_sheet_render_layout_view_t) + 16 +
            data.sheet_name.size() + data.sheet_uri.size() + 16 +
            data.rows.size() * sizeof(openxml_sheet_render_row_metric_t) + 16 +
            data.cols.size() * sizeof(openxml_sheet_render_col_metric_t) + 16 +
            data.merges.size() * sizeof(openxml_sheet_render_merge_range_t) + 16;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_sheet_render_layout_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.sheet_name, v->sheet_name)) return e;
        if (auto e = arena_copy_str(res.arena, data.sheet_uri, v->sheet_uri)) return e;

        openxml_sheet_render_row_metric_t* rows = nullptr;
        if (auto e = arena_alloc(res.arena, data.rows.size(), rows)) return e;
        for (std::size_t i = 0; i < data.rows.size(); ++i) {
            rows[i].index_row0 = data.rows[i].index_row0;
            rows[i].height_pt100 = data.rows[i].height_pt100;
            rows[i].style_xf_id = data.rows[i].style_xf_id;
            rows[i].hidden = data.rows[i].hidden;
            rows[i].collapsed = data.rows[i].collapsed;
            rows[i].custom_metric = data.rows[i].custom_metric;
            rows[i].outline_level = data.rows[i].outline_level;
        }
        v->rows = make_slice(rows, static_cast<uint32_t>(data.rows.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_row_metric_t)));

        openxml_sheet_render_col_metric_t* cols = nullptr;
        if (auto e = arena_alloc(res.arena, data.cols.size(), cols)) return e;
        for (std::size_t i = 0; i < data.cols.size(); ++i) {
            cols[i].min_col0 = data.cols[i].min_col0;
            cols[i].max_col0 = data.cols[i].max_col0;
            cols[i].width_pt100 = data.cols[i].width_pt100;
            cols[i].style_xf_id = data.cols[i].style_xf_id;
            cols[i].hidden = data.cols[i].hidden;
            cols[i].collapsed = data.cols[i].collapsed;
            cols[i].custom_metric = data.cols[i].custom_metric;
            cols[i].outline_level = data.cols[i].outline_level;
        }
        v->cols = make_slice(cols, static_cast<uint32_t>(data.cols.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_col_metric_t)));

        openxml_sheet_render_merge_range_t* merges = nullptr;
        if (auto e = arena_alloc(res.arena, data.merges.size(), merges)) return e;
        for (std::size_t i = 0; i < data.merges.size(); ++i) {
            merges[i].start_row0 = data.merges[i].start_row0;
            merges[i].start_col0 = data.merges[i].start_col0;
            merges[i].row_count = data.merges[i].row_count;
            merges[i].col_count = data.merges[i].col_count;
        }
        v->merges = make_slice(merges, static_cast<uint32_t>(data.merges.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_merge_range_t)));

        v->revision = data.revision;
        v->row_count = data.row_count;
        v->col_count = data.col_count;
        v->frozen_rows = data.frozen_rows;
        v->frozen_cols = data.frozen_cols;
        v->default_row_height_pt100 = data.default_row_height_pt100;
        v->default_col_width_pt100 = data.default_col_width_pt100;
        v->scale_pct100k = data.scale_pct100k;
        v->fit_pages_wide = data.fit_pages_wide;
        v->fit_pages_tall = data.fit_pages_tall;
        v->sheet_index = data.sheet_index;
        v->show_gridlines = data.show_gridlines;
        v->right_to_left = data.right_to_left;
        v->landscape = data.landscape;
        v->fit_to_page = data.fit_to_page;
        res.sheet_layout = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_sheet_styles(const openxml_view_t* key,
                                          const openxml_sheet_render_query_t* query,
                                          openxml_result_t** out_result,
                                          openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;

#if !OPENXML_ENABLE_SHEET
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::SheetRenderQuerySpec spec{};
    if (auto e = parse_query(query, spec)) return e;

    ox::SheetRenderStylesData data(view->env);
    if (auto r = view->snapshot.image().project_sheet_styles(spec, data); !r) {
        return status(r.error());
    }

    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t str_bytes = data.theme_name.size() + data.theme_uri.size();
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) str_bytes += data.theme_colors[i].name.size();
        for (std::size_t i = 0; i < data.styles.size(); ++i) {
            str_bytes += data.styles[i].font_name.size() + data.styles[i].num_fmt_code.size();
        }
        const std::size_t need =
            sizeof(openxml_sheet_render_styles_view_t) + 16 +
            data.theme_colors.size() * sizeof(openxml_sheet_render_theme_color_t) + 16 +
            data.styles.size() * sizeof(openxml_sheet_render_style_entry_t) + 16 +
            str_bytes + 32;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_sheet_render_styles_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.theme_name, v->theme_name)) return e;
        if (auto e = arena_copy_str(res.arena, data.theme_uri, v->theme_uri)) return e;

        openxml_sheet_render_theme_color_t* tc = nullptr;
        if (auto e = arena_alloc(res.arena, data.theme_colors.size(), tc)) return e;
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) {
            if (auto e = arena_copy_str(res.arena, data.theme_colors[i].name, tc[i].name)) return e;
            tc[i].slot_index = data.theme_colors[i].slot_index;
            tc[i].base_rgba8 = data.theme_colors[i].base_rgba8;
        }
        v->theme_colors = make_slice(tc, static_cast<uint32_t>(data.theme_colors.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_theme_color_t)));

        openxml_sheet_render_style_entry_t* st = nullptr;
        if (auto e = arena_alloc(res.arena, data.styles.size(), st)) return e;
        for (std::size_t i = 0; i < data.styles.size(); ++i) {
            const auto& src = data.styles[i];
            if (auto e = arena_copy_str(res.arena, src.font_name, st[i].font_name)) return e;
            if (auto e = arena_copy_str(res.arena, src.num_fmt_code, st[i].num_fmt_code)) return e;
            st[i].xf_id = src.xf_id;
            st[i].font_id = src.font_id;
            st[i].fill_id = src.fill_id;
            st[i].border_id = src.border_id;
            st[i].num_fmt_id = src.num_fmt_id;
            st[i].cell_style_xf_id = src.cell_style_xf_id;
            st[i].source_layer = src.source_layer;
            st[i].font_size_pt100 = src.font_size_pt100;
            st[i].font_rgba8 = src.font_rgba8;
            st[i].fill_rgba8 = src.fill_rgba8;
            st[i].border_rgba8 = src.border_rgba8;
            st[i].font_theme_index = src.font_theme_index;
            st[i].fill_theme_index = src.fill_theme_index;
            st[i].font_tint_pct100k = src.font_tint_pct100k;
            st[i].fill_tint_pct100k = src.fill_tint_pct100k;
            st[i].bold = src.bold;
            st[i].italic = src.italic;
            st[i].underline = src.underline;
            st[i].strike = src.strike;
            st[i].wrap_text = src.wrap_text;
            st[i].horizontal = src.horizontal;
            st[i].vertical = src.vertical;
            st[i].has_fill = src.has_fill;
            st[i].has_border = src.has_border;
        }
        v->styles = make_slice(st, static_cast<uint32_t>(data.styles.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_style_entry_t)));
        v->revision = data.revision;
        v->theme_color_count = static_cast<uint32_t>(data.theme_colors.size());
        v->style_count = static_cast<uint32_t>(data.styles.size());
        res.sheet_styles = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_sheet_values(const openxml_view_t* key,
                                          const openxml_sheet_render_query_t* query,
                                          openxml_result_t** out_result,
                                          openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;

#if !OPENXML_ENABLE_SHEET
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::SheetRenderQuerySpec spec{};
    if (auto e = parse_query(query, spec)) return e;

    ox::SheetRenderValuesData data(view->env);
    if (auto r = view->snapshot.image().project_sheet_values(spec, data); !r) {
        return status(r.error());
    }

    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t str_bytes = data.sheet_name.size() + data.sheet_uri.size();
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            str_bytes += data.cells[i].text.size() + data.cells[i].formula.size();
        }
        for (std::size_t i = 0; i < data.resources.size(); ++i) {
            const auto& rr = data.resources[i];
            str_bytes += rr.rel_id.size() + rr.part_uri.size() + rr.content_type.size() +
                         rr.anchor_ref.size() + rr.title.size();
        }
        const std::size_t need =
            sizeof(openxml_sheet_render_values_view_t) + 16 +
            data.cells.size() * sizeof(openxml_sheet_render_cell_t) + 16 +
            data.resources.size() * sizeof(openxml_sheet_render_resource_t) + 16 +
            str_bytes + 32;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_sheet_render_values_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.sheet_name, v->sheet_name)) return e;
        if (auto e = arena_copy_str(res.arena, data.sheet_uri, v->sheet_uri)) return e;

        openxml_sheet_render_cell_t* cells = nullptr;
        if (auto e = arena_alloc(res.arena, data.cells.size(), cells)) return e;
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            const auto& src = data.cells[i];
            if (auto e = arena_copy_str(res.arena, src.text, cells[i].text)) return e;
            if (auto e = arena_copy_str(res.arena, src.formula, cells[i].formula)) return e;
            cells[i].number_value = src.number_value;
            cells[i].cell_row0 = src.cell_row0;
            cells[i].cell_col0 = src.cell_col0;
            cells[i].style_xf_id = src.style_xf_id;
            cells[i].kind = src.kind;
            cells[i].bool_value = src.bool_value;
            cells[i].error_code = src.error_code;
        }
        v->cells = make_slice(cells, static_cast<uint32_t>(data.cells.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_cell_t)));

        openxml_sheet_render_resource_t* resources = nullptr;
        if (auto e = arena_alloc(res.arena, data.resources.size(), resources)) return e;
        for (std::size_t i = 0; i < data.resources.size(); ++i) {
            const auto& src = data.resources[i];
            if (auto e = arena_copy_str(res.arena, src.rel_id, resources[i].rel_id)) return e;
            if (auto e = arena_copy_str(res.arena, src.part_uri, resources[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, src.content_type, resources[i].content_type)) return e;
            if (auto e = arena_copy_str(res.arena, src.anchor_ref, resources[i].anchor_ref)) return e;
            if (auto e = arena_copy_str(res.arena, src.title, resources[i].title)) return e;
            resources[i].byte_size = src.byte_size;
            resources[i].kind = src.kind;
        }
        v->resources = make_slice(resources, static_cast<uint32_t>(data.resources.size()), static_cast<uint32_t>(sizeof(openxml_sheet_render_resource_t)));

        v->revision = data.revision;
        v->window_start_row0 = data.window_start_row0;
        v->window_start_col0 = data.window_start_col0;
        v->total_cells_in_sheet = data.total_cells_in_sheet;
        v->truncated = data.truncated;
        res.sheet_values = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

const openxml_sheet_render_layout_view_t* openxml_result_as_sheet_layout(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->sheet_layout : nullptr;
    });
}

const openxml_sheet_render_styles_view_t* openxml_result_as_sheet_styles(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->sheet_styles : nullptr;
    });
}

const openxml_sheet_render_values_view_t* openxml_result_as_sheet_values(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->sheet_values : nullptr;
    });
}

#if OPENXML_ENABLE_DECK
static int parse_deck_query(const openxml_deck_render_query_t* req, ox::DeckRenderQuerySpec& out) noexcept {
    out = {};
    if (!req) return OPENXML_OK;
    openxml_deck_render_query_t copy{};
    if (int e = copy_render_query(req, copy)) return e;
    const uint64_t bits = copy.present_bits[0];
    if (bits & (UINT64_C(1) << 0)) {
        if (auto e = validate_text(copy.slide_locator)) return e;
        out.slide_locator = ox::Text(copy.slide_locator.ptr, copy.slide_locator.byte_len);
        out.has_locator = true;
    }
    if (bits & (UINT64_C(1) << 1)) {
        out.slide_index0 = copy.slide_index0;
        out.has_index = true;
    }
    if (bits & (UINT64_C(1) << 2)) {
        out.include_tables = copy.include_tables != 0;
    }
    if (bits & (UINT64_C(1) << 3)) {
        out.include_charts = copy.include_charts != 0;
    }
    if (bits & (UINT64_C(1) << 4)) {
        out.include_resources = copy.include_resources != 0;
    }
    if (bits & (UINT64_C(1) << 5)) {
        out.include_notes = copy.include_notes != 0;
    }
    return OPENXML_OK;
}
#endif

int32_t openxml_view_project_deck_presentation(const openxml_view_t* key,
                                               openxml_result_t** out_result,
                                               openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;

#if !OPENXML_ENABLE_DECK
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::DeckRenderPresentationData data(view->env);
    if (auto r = view->snapshot.image().project_deck_presentation(data); !r) {
        return status(r.error());
    }

    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_deck_render_presentation_view_t) + 64 +
            data.themes.size() * sizeof(openxml_deck_render_theme_t) +
            data.theme_colors.size() * sizeof(openxml_deck_render_theme_color_t) +
            data.masters.size() * sizeof(openxml_deck_render_master_t) +
            data.layouts.size() * sizeof(openxml_deck_render_layout_t) +
            data.slides.size() * sizeof(openxml_deck_render_slide_summary_t) + 256;
        for (std::size_t i = 0; i < data.themes.size(); ++i) {
            const auto& t = data.themes[i];
            need += t.theme_uri.size() + t.theme_name.size() + t.major_latin_font.size() +
                    t.major_ea_font.size() + t.minor_latin_font.size() + t.minor_ea_font.size() + 8;
        }
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) need += data.theme_colors[i].name.size() + 2;
        for (std::size_t i = 0; i < data.masters.size(); ++i)
            need += data.masters[i].master_uri.size() + data.masters[i].theme_uri.size() + data.masters[i].name.size() + 4;
        for (std::size_t i = 0; i < data.layouts.size(); ++i)
            need += data.layouts[i].layout_uri.size() + data.layouts[i].master_uri.size() +
                    data.layouts[i].name.size() + data.layouts[i].type_name.size() + 4;
        for (std::size_t i = 0; i < data.slides.size(); ++i)
            need += data.slides[i].slide_uri.size() + data.slides[i].layout_uri.size() +
                    data.slides[i].master_uri.size() + data.slides[i].theme_uri.size() + data.slides[i].name.size() + 6;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());

        openxml_deck_render_presentation_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);

        openxml_deck_render_theme_t* themes = nullptr;
        if (auto e = arena_alloc(res.arena, data.themes.size(), themes)) return e;
        for (std::size_t i = 0; i < data.themes.size(); ++i) {
            const auto& s = data.themes[i];
            if (auto e = arena_copy_str(res.arena, s.theme_uri, themes[i].theme_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.theme_name, themes[i].theme_name)) return e;
            if (auto e = arena_copy_str(res.arena, s.major_latin_font, themes[i].major_latin_font)) return e;
            if (auto e = arena_copy_str(res.arena, s.major_ea_font, themes[i].major_ea_font)) return e;
            if (auto e = arena_copy_str(res.arena, s.minor_latin_font, themes[i].minor_latin_font)) return e;
            if (auto e = arena_copy_str(res.arena, s.minor_ea_font, themes[i].minor_ea_font)) return e;
            themes[i].color_start = s.color_start;
            themes[i].color_count = s.color_count;
        }
        v->themes = make_slice(themes, static_cast<uint32_t>(data.themes.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_theme_t)));

        openxml_deck_render_theme_color_t* tcs = nullptr;
        if (auto e = arena_alloc(res.arena, data.theme_colors.size(), tcs)) return e;
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) {
            if (auto e = arena_copy_str(res.arena, data.theme_colors[i].name, tcs[i].name)) return e;
            tcs[i].slot_index = data.theme_colors[i].slot_index;
            tcs[i].base_rgba8 = data.theme_colors[i].base_rgba8;
        }
        v->theme_colors = make_slice(tcs, static_cast<uint32_t>(data.theme_colors.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_theme_color_t)));

        openxml_deck_render_master_t* masters = nullptr;
        if (auto e = arena_alloc(res.arena, data.masters.size(), masters)) return e;
        for (std::size_t i = 0; i < data.masters.size(); ++i) {
            const auto& s = data.masters[i];
            if (auto e = arena_copy_str(res.arena, s.master_uri, masters[i].master_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.theme_uri, masters[i].theme_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, masters[i].name)) return e;
            masters[i].master_id = s.master_id;
            masters[i].theme_index = s.theme_index;
            masters[i].bg_rgba8 = s.bg_rgba8;
            masters[i].layout_count = s.layout_count;
            masters[i].has_bg_fill = s.has_bg_fill;
        }
        v->masters = make_slice(masters, static_cast<uint32_t>(data.masters.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_master_t)));

        openxml_deck_render_layout_t* layouts = nullptr;
        if (auto e = arena_alloc(res.arena, data.layouts.size(), layouts)) return e;
        for (std::size_t i = 0; i < data.layouts.size(); ++i) {
            const auto& s = data.layouts[i];
            if (auto e = arena_copy_str(res.arena, s.layout_uri, layouts[i].layout_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.master_uri, layouts[i].master_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, layouts[i].name)) return e;
            if (auto e = arena_copy_str(res.arena, s.type_name, layouts[i].type_name)) return e;
            layouts[i].master_index = s.master_index;
            layouts[i].bg_rgba8 = s.bg_rgba8;
            layouts[i].used_by_slides = s.used_by_slides;
            layouts[i].has_bg_fill = s.has_bg_fill;
        }
        v->layouts = make_slice(layouts, static_cast<uint32_t>(data.layouts.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_layout_t)));

        openxml_deck_render_slide_summary_t* slides = nullptr;
        if (auto e = arena_alloc(res.arena, data.slides.size(), slides)) return e;
        for (std::size_t i = 0; i < data.slides.size(); ++i) {
            const auto& s = data.slides[i];
            if (auto e = arena_copy_str(res.arena, s.slide_uri, slides[i].slide_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.layout_uri, slides[i].layout_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.master_uri, slides[i].master_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.theme_uri, slides[i].theme_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, slides[i].name)) return e;
            slides[i].slide_index0 = s.slide_index0;
            slides[i].slide_id = s.slide_id;
            slides[i].layout_index = s.layout_index;
            slides[i].master_index = s.master_index;
            slides[i].theme_index = s.theme_index;
            slides[i].hidden = s.hidden;
            slides[i].has_notes = s.has_notes;
        }
        v->slides = make_slice(slides, static_cast<uint32_t>(data.slides.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_slide_summary_t)));

        v->revision = data.revision;
        v->slide_width_emu = data.slide_width_emu;
        v->slide_height_emu = data.slide_height_emu;
        v->slide_count = static_cast<uint32_t>(data.slides.size());
        v->master_count = static_cast<uint32_t>(data.masters.size());
        v->layout_count = static_cast<uint32_t>(data.layouts.size());
        v->theme_count = static_cast<uint32_t>(data.themes.size());
        res.deck_presentation = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_deck_slide(const openxml_view_t* key,
                                        const openxml_deck_render_query_t* query,
                                        openxml_result_t** out_result,
                                        openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;

    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;

#if !OPENXML_ENABLE_DECK
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::DeckRenderQuerySpec spec{};
    if (auto e = parse_deck_query(query, spec)) return e;

    ox::DeckRenderSlideData data(view->env);
    if (auto r = view->snapshot.image().project_deck_slide(spec, data); !r) {
        return status(r.error());
    }

    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_deck_render_slide_view_t) + 256 +
            data.slide_uri.size() + data.layout_uri.size() + data.master_uri.size() +
            data.theme_uri.size() + data.name.size() + data.notes.size() + data.bg_image_uri.size() +
            data.shapes.size() * sizeof(openxml_deck_render_shape_t) +
            data.paragraphs.size() * sizeof(openxml_deck_render_paragraph_t) +
            data.runs.size() * sizeof(openxml_deck_render_run_t) +
            data.tables.size() * sizeof(openxml_deck_render_table_t) +
            data.table_cells.size() * sizeof(openxml_deck_render_table_cell_t) +
            data.charts.size() * sizeof(openxml_deck_render_chart_t) +
            data.chart_series.size() * sizeof(openxml_deck_render_chart_series_t) +
            data.chart_categories.size() * sizeof(openxml_str_t) +
            data.chart_values.size() * sizeof(double) +
            data.resources.size() * sizeof(openxml_deck_render_resource_t) + 512;
        for (std::size_t i = 0; i < data.shapes.size(); ++i)
            need += data.shapes[i].name.size() + data.shapes[i].preset_geom.size() + data.shapes[i].placeholder_type.size() + 4;
        for (std::size_t i = 0; i < data.paragraphs.size(); ++i)
            need += data.paragraphs[i].bullet_char.size() + data.paragraphs[i].align.size() + 4;
        for (std::size_t i = 0; i < data.runs.size(); ++i)
            need += data.runs[i].text.size() + data.runs[i].font_name.size() + 4;
        for (std::size_t i = 0; i < data.table_cells.size(); ++i)
            need += data.table_cells[i].text.size() + 2;
        for (std::size_t i = 0; i < data.charts.size(); ++i)
            need += data.charts[i].chart_uri.size() + data.charts[i].chart_type.size() +
                    data.charts[i].title.size() + data.charts[i].legend.size() + data.charts[i].value_axis_format.size() + 6;
        for (std::size_t i = 0; i < data.chart_series.size(); ++i) need += data.chart_series[i].name.size() + 2;
        for (std::size_t i = 0; i < data.chart_categories.size(); ++i) need += data.chart_categories[i].size() + 2;
        for (std::size_t i = 0; i < data.resources.size(); ++i)
            need += data.resources[i].part_uri.size() + data.resources[i].rel_id.size() + data.resources[i].svg_part_uri.size() + 4;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());

        openxml_deck_render_slide_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.slide_uri, v->slide_uri)) return e;
        if (auto e = arena_copy_str(res.arena, data.layout_uri, v->layout_uri)) return e;
        if (auto e = arena_copy_str(res.arena, data.master_uri, v->master_uri)) return e;
        if (auto e = arena_copy_str(res.arena, data.theme_uri, v->theme_uri)) return e;
        if (auto e = arena_copy_str(res.arena, data.name, v->name)) return e;
        if (auto e = arena_copy_str(res.arena, data.notes, v->notes)) return e;
        if (auto e = arena_copy_str(res.arena, data.bg_image_uri, v->bg_image_uri)) return e;

        openxml_deck_render_shape_t* shapes = nullptr;
        if (auto e = arena_alloc(res.arena, data.shapes.size(), shapes)) return e;
        for (std::size_t i = 0; i < data.shapes.size(); ++i) {
            const auto& s = data.shapes[i];
            if (auto e = arena_copy_str(res.arena, s.name, shapes[i].name)) return e;
            if (auto e = arena_copy_str(res.arena, s.preset_geom, shapes[i].preset_geom)) return e;
            if (auto e = arena_copy_str(res.arena, s.placeholder_type, shapes[i].placeholder_type)) return e;
            shapes[i].x_emu = s.x_emu; shapes[i].y_emu = s.y_emu;
            shapes[i].cx_emu = s.cx_emu; shapes[i].cy_emu = s.cy_emu;
            shapes[i].line_width_emu = s.line_width_emu;
            shapes[i].id = s.id; shapes[i].parent_shape_id = s.parent_shape_id;
            shapes[i].kind = s.kind; shapes[i].group_depth = s.group_depth;
            shapes[i].placeholder_idx = s.placeholder_idx; shapes[i].rotation_60k = s.rotation_60k;
            shapes[i].fill_rgba8 = s.fill_rgba8; shapes[i].fill_source_layer = s.fill_source_layer;
            shapes[i].line_rgba8 = s.line_rgba8;
            shapes[i].first_paragraph = s.first_paragraph; shapes[i].paragraph_count = s.paragraph_count;
            shapes[i].table_index = s.table_index; shapes[i].chart_index = s.chart_index;
            shapes[i].resource_index = s.resource_index;
            shapes[i].crop_l_pct100k = s.crop_l_pct100k; shapes[i].crop_t_pct100k = s.crop_t_pct100k;
            shapes[i].crop_r_pct100k = s.crop_r_pct100k; shapes[i].crop_b_pct100k = s.crop_b_pct100k;
            shapes[i].has_fill = s.has_fill; shapes[i].has_line = s.has_line;
            shapes[i].flip_h = s.flip_h; shapes[i].flip_v = s.flip_v; shapes[i].hidden = s.hidden;
        }
        v->shapes = make_slice(shapes, static_cast<uint32_t>(data.shapes.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_shape_t)));

        openxml_deck_render_paragraph_t* paras = nullptr;
        if (auto e = arena_alloc(res.arena, data.paragraphs.size(), paras)) return e;
        for (std::size_t i = 0; i < data.paragraphs.size(); ++i) {
            const auto& s = data.paragraphs[i];
            if (auto e = arena_copy_str(res.arena, s.bullet_char, paras[i].bullet_char)) return e;
            if (auto e = arena_copy_str(res.arena, s.align, paras[i].align)) return e;
            paras[i].level = s.level; paras[i].first_run = s.first_run; paras[i].run_count = s.run_count;
        }
        v->paragraphs = make_slice(paras, static_cast<uint32_t>(data.paragraphs.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_paragraph_t)));

        openxml_deck_render_run_t* runs = nullptr;
        if (auto e = arena_alloc(res.arena, data.runs.size(), runs)) return e;
        for (std::size_t i = 0; i < data.runs.size(); ++i) {
            const auto& s = data.runs[i];
            if (auto e = arena_copy_str(res.arena, s.text, runs[i].text)) return e;
            if (auto e = arena_copy_str(res.arena, s.font_name, runs[i].font_name)) return e;
            runs[i].font_size_pt100 = s.font_size_pt100;
            runs[i].color_rgba8 = s.color_rgba8; runs[i].color_source_layer = s.color_source_layer;
            runs[i].bold = s.bold; runs[i].italic = s.italic;
            runs[i].underline = s.underline; runs[i].strike = s.strike;
        }
        v->runs = make_slice(runs, static_cast<uint32_t>(data.runs.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_run_t)));

        openxml_deck_render_table_t* tables = nullptr;
        if (auto e = arena_alloc(res.arena, data.tables.size(), tables)) return e;
        for (std::size_t i = 0; i < data.tables.size(); ++i) {
            const auto& s = data.tables[i];
            tables[i].shape_id = s.shape_id; tables[i].row_count = s.row_count;
            tables[i].col_count = s.col_count; tables[i].first_cell = s.first_cell;
            tables[i].cell_count = s.cell_count;
        }
        v->tables = make_slice(tables, static_cast<uint32_t>(data.tables.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_table_t)));

        openxml_deck_render_table_cell_t* cells = nullptr;
        if (auto e = arena_alloc(res.arena, data.table_cells.size(), cells)) return e;
        for (std::size_t i = 0; i < data.table_cells.size(); ++i) {
            const auto& s = data.table_cells[i];
            if (auto e = arena_copy_str(res.arena, s.text, cells[i].text)) return e;
            cells[i].row0 = s.row0; cells[i].col0 = s.col0;
            cells[i].row_span = s.row_span; cells[i].col_span = s.col_span;
            cells[i].fill_rgba8 = s.fill_rgba8; cells[i].text_rgba8 = s.text_rgba8;
            cells[i].has_fill = s.has_fill; cells[i].bold = s.bold;
            cells[i].v_merged = s.v_merged; cells[i].h_merged = s.h_merged;
        }
        v->table_cells = make_slice(cells, static_cast<uint32_t>(data.table_cells.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_table_cell_t)));

        openxml_deck_render_chart_t* charts = nullptr;
        if (auto e = arena_alloc(res.arena, data.charts.size(), charts)) return e;
        for (std::size_t i = 0; i < data.charts.size(); ++i) {
            const auto& s = data.charts[i];
            if (auto e = arena_copy_str(res.arena, s.chart_uri, charts[i].chart_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.chart_type, charts[i].chart_type)) return e;
            if (auto e = arena_copy_str(res.arena, s.title, charts[i].title)) return e;
            if (auto e = arena_copy_str(res.arena, s.legend, charts[i].legend)) return e;
            if (auto e = arena_copy_str(res.arena, s.value_axis_format, charts[i].value_axis_format)) return e;
            charts[i].shape_id = s.shape_id;
            charts[i].first_category = s.first_category; charts[i].category_count = s.category_count;
            charts[i].first_series = s.first_series; charts[i].series_count = s.series_count;
            charts[i].show_value_labels = s.show_value_labels;
        }
        v->charts = make_slice(charts, static_cast<uint32_t>(data.charts.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_chart_t)));

        openxml_deck_render_chart_series_t* csers = nullptr;
        if (auto e = arena_alloc(res.arena, data.chart_series.size(), csers)) return e;
        for (std::size_t i = 0; i < data.chart_series.size(); ++i) {
            if (auto e = arena_copy_str(res.arena, data.chart_series[i].name, csers[i].name)) return e;
            csers[i].first_value = data.chart_series[i].first_value;
            csers[i].value_count = data.chart_series[i].value_count;
        }
        v->chart_series = make_slice(csers, static_cast<uint32_t>(data.chart_series.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_chart_series_t)));

        openxml_str_t* ccats = nullptr;
        if (auto e = arena_alloc(res.arena, data.chart_categories.size(), ccats)) return e;
        for (std::size_t i = 0; i < data.chart_categories.size(); ++i) {
            if (auto e = arena_copy_str(res.arena, data.chart_categories[i], ccats[i])) return e;
        }
        v->chart_categories = make_slice(ccats, static_cast<uint32_t>(data.chart_categories.size()), static_cast<uint32_t>(sizeof(openxml_str_t)));

        double* cvals = nullptr;
        if (auto e = arena_alloc(res.arena, data.chart_values.size(), cvals)) return e;
        for (std::size_t i = 0; i < data.chart_values.size(); ++i) cvals[i] = data.chart_values[i];
        v->chart_values = make_slice(cvals, static_cast<uint32_t>(data.chart_values.size()), static_cast<uint32_t>(sizeof(double)));

        openxml_deck_render_resource_t* resources = nullptr;
        if (auto e = arena_alloc(res.arena, data.resources.size(), resources)) return e;
        for (std::size_t i = 0; i < data.resources.size(); ++i) {
            const auto& s = data.resources[i];
            if (auto e = arena_copy_str(res.arena, s.part_uri, resources[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.rel_id, resources[i].rel_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.svg_part_uri, resources[i].svg_part_uri)) return e;
            resources[i].shape_id = s.shape_id; resources[i].kind = s.kind;
        }
        v->resources = make_slice(resources, static_cast<uint32_t>(data.resources.size()), static_cast<uint32_t>(sizeof(openxml_deck_render_resource_t)));

        v->revision = data.revision;
        v->slide_width_emu = data.slide_width_emu;
        v->slide_height_emu = data.slide_height_emu;
        v->slide_index0 = data.slide_index0;
        v->slide_id = data.slide_id;
        v->bg_rgba8 = data.bg_rgba8;
        v->bg_source_layer = data.bg_source_layer;
        v->hidden = data.hidden;
        v->has_bg_fill = data.has_bg_fill;
        res.deck_slide = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

const openxml_deck_render_presentation_view_t* openxml_result_as_deck_presentation(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->deck_presentation : nullptr;
    });
}

const openxml_deck_render_slide_view_t* openxml_result_as_deck_slide(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->deck_slide : nullptr;
    });
}

#if OPENXML_ENABLE_WORD
static int parse_word_query(const openxml_word_render_query_t* req, ox::WordRenderQuerySpec& out) noexcept {
    out = {};
    if (!req) return OPENXML_OK;
    openxml_word_render_query_t copy{};
    if (int e = copy_render_query(req, copy)) return e;
    const uint64_t bits = copy.present_bits[0];
    if (bits & (UINT64_C(1) << 0)) {
        if (auto e = validate_text(copy.part_uri)) return e;
        out.part_uri = ox::Text(copy.part_uri.ptr, copy.part_uri.byte_len);
        out.has_part_uri = true;
    }
    if (bits & (UINT64_C(1) << 1)) {
        out.start_block0 = copy.start_block0;
        out.has_start_block = true;
    }
    if (bits & (UINT64_C(1) << 2)) {
        out.max_blocks = copy.max_blocks;
        out.has_max_blocks = true;
    }
    if (bits & (UINT64_C(1) << 3)) {
        out.section_index0 = copy.section_index0;
        out.has_section_index = true;
    }
    if (bits & (UINT64_C(1) << 4)) {
        if (copy.story_scope > OPENXML_WORD_STORY_SCOPE_COMMENT) return OPENXML_ERR_INVALID_ARGUMENT;
        out.story_scope = copy.story_scope;
        out.has_story_scope = true;
    }
    if (bits & (UINT64_C(1) << 5)) {
        out.include_headers_footers = copy.include_headers_footers != 0;
    }
    if (bits & (UINT64_C(1) << 6)) {
        out.include_theme = copy.include_theme != 0;
    }
    if (bits & (UINT64_C(1) << 7)) {
        out.resolve_theme_rgba = copy.resolve_theme_rgba != 0;
    }
    if (bits & (UINT64_C(1) << 8)) {
        out.include_table_paragraphs = copy.include_table_paragraphs != 0;
    }
    return OPENXML_OK;
}
#endif

int32_t openxml_view_project_word_styles(const openxml_view_t* key,
                                         const openxml_word_render_query_t* query,
                                         openxml_result_t** out_result,
                                         openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderStylesData data(view->env);
    if (auto r = view->snapshot.image().project_word_styles(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_styles_view_t) + 64 +
            data.theme_name.size() + data.theme_uri.size() +
            data.major_latin_font.size() + data.major_ea_font.size() +
            data.minor_latin_font.size() + data.minor_ea_font.size() +
            data.default_font_family.size() + data.default_east_asia_font.size() +
            data.theme_colors.size() * sizeof(openxml_word_render_theme_color_t) +
            data.styles.size() * sizeof(openxml_word_render_style_entry_t) + 128;
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) need += data.theme_colors[i].name.size() + 2;
        for (std::size_t i = 0; i < data.styles.size(); ++i) {
            const auto& s = data.styles[i];
            need += s.style_id.size() + s.name.size() + s.based_on.size() + s.next_style.size() +
                    s.source_style_id.size() + s.font_family.size() + s.east_asia_font.size() + 8;
        }
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_styles_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.theme_name, v->theme_name)) return e;
        if (auto e = arena_copy_str(res.arena, data.theme_uri, v->theme_uri)) return e;
        if (auto e = arena_copy_str(res.arena, data.major_latin_font, v->major_latin_font)) return e;
        if (auto e = arena_copy_str(res.arena, data.major_ea_font, v->major_ea_font)) return e;
        if (auto e = arena_copy_str(res.arena, data.minor_latin_font, v->minor_latin_font)) return e;
        if (auto e = arena_copy_str(res.arena, data.minor_ea_font, v->minor_ea_font)) return e;
        if (auto e = arena_copy_str(res.arena, data.default_font_family, v->default_font_family)) return e;
        if (auto e = arena_copy_str(res.arena, data.default_east_asia_font, v->default_east_asia_font)) return e;
        openxml_word_render_theme_color_t* tcs = nullptr;
        if (auto e = arena_alloc(res.arena, data.theme_colors.size(), tcs)) return e;
        for (std::size_t i = 0; i < data.theme_colors.size(); ++i) {
            if (auto e = arena_copy_str(res.arena, data.theme_colors[i].name, tcs[i].name)) return e;
            tcs[i].slot_index = data.theme_colors[i].slot_index;
            tcs[i].base_rgba8 = data.theme_colors[i].base_rgba8;
        }
        v->theme_colors = make_slice(tcs, static_cast<uint32_t>(data.theme_colors.size()), static_cast<uint32_t>(sizeof(openxml_word_render_theme_color_t)));
        openxml_word_render_style_entry_t* st = nullptr;
        if (auto e = arena_alloc(res.arena, data.styles.size(), st)) return e;
        for (std::size_t i = 0; i < data.styles.size(); ++i) {
            const auto& s = data.styles[i];
            if (auto e = arena_copy_str(res.arena, s.style_id, st[i].style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, st[i].name)) return e;
            if (auto e = arena_copy_str(res.arena, s.based_on, st[i].based_on)) return e;
            if (auto e = arena_copy_str(res.arena, s.next_style, st[i].next_style)) return e;
            if (auto e = arena_copy_str(res.arena, s.source_style_id, st[i].source_style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.font_family, st[i].font_family)) return e;
            if (auto e = arena_copy_str(res.arena, s.east_asia_font, st[i].east_asia_font)) return e;
            st[i].kind = s.kind;
            st[i].source_layer = s.source_layer;
            st[i].font_size_pt100 = s.font_size_pt100;
            st[i].foreground_rgba8 = s.foreground_rgba8;
            st[i].shading_rgba8 = s.shading_rgba8;
            st[i].alignment = s.alignment;
            st[i].space_before_pt100 = s.space_before_pt100;
            st[i].space_after_pt100 = s.space_after_pt100;
            st[i].line_spacing_pt100 = s.line_spacing_pt100;
            st[i].indent_left_pt100 = s.indent_left_pt100;
            st[i].indent_right_pt100 = s.indent_right_pt100;
            st[i].first_line_pt100 = s.first_line_pt100;
            st[i].hanging_pt100 = s.hanging_pt100;
            st[i].num_id = s.num_id;
            st[i].ilvl = s.ilvl;
            st[i].outline_level = s.outline_level;
            st[i].is_default = s.is_default;
            st[i].is_custom = s.is_custom;
            st[i].bold = s.bold;
            st[i].italic = s.italic;
            st[i].strike = s.strike;
            st[i].caps = s.caps;
            st[i].small_caps = s.small_caps;
            st[i].vanish = s.vanish;
            st[i].has_foreground = s.has_foreground;
            st[i].has_shading = s.has_shading;
            st[i].has_numbering = s.has_numbering;
            st[i].keep_next = s.keep_next;
            st[i].keep_lines = s.keep_lines;
            st[i].page_break_before = s.page_break_before;
            st[i].cycle_detected = s.cycle_detected;
            st[i].chain_truncated = s.chain_truncated;
        }
        v->styles = make_slice(st, static_cast<uint32_t>(data.styles.size()), static_cast<uint32_t>(sizeof(openxml_word_render_style_entry_t)));
        v->revision = data.revision;
        v->default_font_size_pt100 = data.default_font_size_pt100;
        v->default_foreground_rgba8 = data.default_foreground_rgba8;
        v->default_space_after_pt100 = data.default_space_after_pt100;
        v->default_line_spacing_pt100 = data.default_line_spacing_pt100;
        v->theme_color_count = static_cast<uint32_t>(data.theme_colors.size());
        v->style_count = static_cast<uint32_t>(data.styles.size());
        res.word_styles = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_numbering(const openxml_view_t* key,
                                            const openxml_word_render_query_t* query,
                                            openxml_result_t** out_result,
                                            openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderNumberingData data(view->env);
    if (auto r = view->snapshot.image().project_word_numbering(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_numbering_view_t) + 64 +
            data.definitions.size() * sizeof(openxml_word_render_numbering_def_t) +
            data.levels.size() * sizeof(openxml_word_render_numbering_level_t) +
            data.items.size() * sizeof(openxml_word_render_numbering_item_t) + 128;
        for (std::size_t i = 0; i < data.levels.size(); ++i)
            need += data.levels[i].num_fmt.size() + data.levels[i].lvl_text.size() + data.levels[i].font_family.size() + 4;
        for (std::size_t i = 0; i < data.items.size(); ++i)
            need += data.items[i].block_id.size() + data.items[i].style_id.size() +
                    data.items[i].rendered_label.size() + data.items[i].num_fmt.size() + data.items[i].lvl_text.size() + 6;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_numbering_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        openxml_word_render_numbering_def_t* defs = nullptr;
        if (auto e = arena_alloc(res.arena, data.definitions.size(), defs)) return e;
        for (std::size_t i = 0; i < data.definitions.size(); ++i) {
            defs[i].num_id = data.definitions[i].num_id;
            defs[i].abstract_num_id = data.definitions[i].abstract_num_id;
            defs[i].first_level = data.definitions[i].first_level;
            defs[i].level_count = data.definitions[i].level_count;
        }
        v->definitions = make_slice(defs, static_cast<uint32_t>(data.definitions.size()), static_cast<uint32_t>(sizeof(openxml_word_render_numbering_def_t)));
        openxml_word_render_numbering_level_t* lvls = nullptr;
        if (auto e = arena_alloc(res.arena, data.levels.size(), lvls)) return e;
        for (std::size_t i = 0; i < data.levels.size(); ++i) {
            const auto& s = data.levels[i];
            if (auto e = arena_copy_str(res.arena, s.num_fmt, lvls[i].num_fmt)) return e;
            if (auto e = arena_copy_str(res.arena, s.lvl_text, lvls[i].lvl_text)) return e;
            if (auto e = arena_copy_str(res.arena, s.font_family, lvls[i].font_family)) return e;
            lvls[i].abstract_num_id = s.abstract_num_id;
            lvls[i].num_id = s.num_id;
            lvls[i].ilvl = s.ilvl;
            lvls[i].start = s.start;
            lvls[i].indent_left_pt100 = s.indent_left_pt100;
            lvls[i].hanging_pt100 = s.hanging_pt100;
            lvls[i].restart_level = s.restart_level;
            lvls[i].is_override = s.is_override;
        }
        v->levels = make_slice(lvls, static_cast<uint32_t>(data.levels.size()), static_cast<uint32_t>(sizeof(openxml_word_render_numbering_level_t)));
        openxml_word_render_numbering_item_t* items = nullptr;
        if (auto e = arena_alloc(res.arena, data.items.size(), items)) return e;
        for (std::size_t i = 0; i < data.items.size(); ++i) {
            const auto& s = data.items[i];
            if (auto e = arena_copy_str(res.arena, s.block_id, items[i].block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.style_id, items[i].style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.rendered_label, items[i].rendered_label)) return e;
            if (auto e = arena_copy_str(res.arena, s.num_fmt, items[i].num_fmt)) return e;
            if (auto e = arena_copy_str(res.arena, s.lvl_text, items[i].lvl_text)) return e;
            items[i].para_index = s.para_index;
            items[i].num_id = s.num_id;
            items[i].abstract_num_id = s.abstract_num_id;
            items[i].ilvl = s.ilvl;
            items[i].counter_value = s.counter_value;
            items[i].source_layer = s.source_layer;
            items[i].numbered = s.numbered;
            items[i].suppressed = s.suppressed;
        }
        v->items = make_slice(items, static_cast<uint32_t>(data.items.size()), static_cast<uint32_t>(sizeof(openxml_word_render_numbering_item_t)));
        v->revision = data.revision;
        v->total_paragraphs = data.total_paragraphs;
        v->total_numbered = data.total_numbered;
        res.word_numbering = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_layout(const openxml_view_t* key,
                                         const openxml_word_render_query_t* query,
                                         openxml_result_t** out_result,
                                         openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderLayoutData data(view->env);
    if (auto r = view->snapshot.image().project_word_layout(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_layout_view_t) + 64 +
            data.theme_name.size() + data.theme_uri.size() +
            data.sections.size() * sizeof(openxml_word_render_section_t) +
            data.header_footer_refs.size() * sizeof(openxml_word_render_header_footer_ref_t) + 128;
        for (std::size_t i = 0; i < data.sections.size(); ++i)
            need += data.sections[i].break_type.size() + data.sections[i].v_align.size() + data.sections[i].doc_grid_type.size() + 4;
        for (std::size_t i = 0; i < data.header_footer_refs.size(); ++i)
            need += data.header_footer_refs[i].rel_id.size() + data.header_footer_refs[i].part_uri.size() +
                    data.header_footer_refs[i].text.size() + 4;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_layout_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.theme_name, v->theme_name)) return e;
        if (auto e = arena_copy_str(res.arena, data.theme_uri, v->theme_uri)) return e;
        openxml_word_render_section_t* secs = nullptr;
        if (auto e = arena_alloc(res.arena, data.sections.size(), secs)) return e;
        for (std::size_t i = 0; i < data.sections.size(); ++i) {
            const auto& s = data.sections[i];
            if (auto e = arena_copy_str(res.arena, s.break_type, secs[i].break_type)) return e;
            if (auto e = arena_copy_str(res.arena, s.v_align, secs[i].v_align)) return e;
            if (auto e = arena_copy_str(res.arena, s.doc_grid_type, secs[i].doc_grid_type)) return e;
            secs[i].page_width_emu = s.page_width_emu;
            secs[i].page_height_emu = s.page_height_emu;
            secs[i].margin_top_emu = s.margin_top_emu;
            secs[i].margin_right_emu = s.margin_right_emu;
            secs[i].margin_bottom_emu = s.margin_bottom_emu;
            secs[i].margin_left_emu = s.margin_left_emu;
            secs[i].margin_header_emu = s.margin_header_emu;
            secs[i].margin_footer_emu = s.margin_footer_emu;
            secs[i].margin_gutter_emu = s.margin_gutter_emu;
            secs[i].column_space_emu = s.column_space_emu;
            secs[i].section_index = s.section_index;
            secs[i].column_count = s.column_count;
            secs[i].page_num_start = s.page_num_start;
            secs[i].doc_grid_pitch_pt100 = s.doc_grid_pitch_pt100;
            secs[i].first_block_index = s.first_block_index;
            secs[i].block_count = s.block_count;
            secs[i].first_story_ref = s.first_story_ref;
            secs[i].story_ref_count = s.story_ref_count;
            secs[i].landscape = s.landscape;
            secs[i].different_first_page = s.different_first_page;
            secs[i].has_page_num_start = s.has_page_num_start;
            secs[i].has_margins = s.has_margins;
        }
        v->sections = make_slice(secs, static_cast<uint32_t>(data.sections.size()), static_cast<uint32_t>(sizeof(openxml_word_render_section_t)));
        openxml_word_render_header_footer_ref_t* refs = nullptr;
        if (auto e = arena_alloc(res.arena, data.header_footer_refs.size(), refs)) return e;
        for (std::size_t i = 0; i < data.header_footer_refs.size(); ++i) {
            const auto& s = data.header_footer_refs[i];
            if (auto e = arena_copy_str(res.arena, s.rel_id, refs[i].rel_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.part_uri, refs[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.text, refs[i].text)) return e;
            refs[i].section_index = s.section_index;
            refs[i].slot = s.slot;
            refs[i].present = s.present;
            refs[i].inherited = s.inherited;
            refs[i].has_page_field = s.has_page_field;
            refs[i].has_numpages_field = s.has_numpages_field;
        }
        v->header_footer_refs = make_slice(refs, static_cast<uint32_t>(data.header_footer_refs.size()), static_cast<uint32_t>(sizeof(openxml_word_render_header_footer_ref_t)));
        v->revision = data.revision;
        v->section_count = data.section_count;
        v->paragraph_count = data.paragraph_count;
        v->table_count = data.table_count;
        v->default_tab_stop_pt100 = data.default_tab_stop_pt100;
        v->zoom_pct100k = data.zoom_pct100k;
        v->even_odd_headers = data.even_odd_headers;
        v->track_revisions = data.track_revisions;
        res.word_layout = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_tables(const openxml_view_t* key,
                                         const openxml_word_render_query_t* query,
                                         openxml_result_t** out_result,
                                         openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderTablesData data(view->env);
    if (auto r = view->snapshot.image().project_word_tables(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_tables_view_t) + 64 +
            data.tables.size() * sizeof(openxml_word_render_table_t) +
            data.grid_col_widths_emu.size() * sizeof(int64_t) +
            data.rows.size() * sizeof(openxml_word_render_table_row_t) +
            data.cells.size() * sizeof(openxml_word_render_table_cell_t) + 128;
        for (std::size_t i = 0; i < data.tables.size(); ++i)
            need += data.tables[i].block_id.size() + data.tables[i].tbl_style.size() + 4;
        for (std::size_t i = 0; i < data.rows.size(); ++i)
            need += data.rows[i].height_rule.size() + 2;
        for (std::size_t i = 0; i < data.cells.size(); ++i)
            need += data.cells[i].text.size() + data.cells[i].v_align.size() + 4;
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_tables_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        openxml_word_render_table_t* tbls = nullptr;
        if (auto e = arena_alloc(res.arena, data.tables.size(), tbls)) return e;
        for (std::size_t i = 0; i < data.tables.size(); ++i) {
            const auto& s = data.tables[i];
            if (auto e = arena_copy_str(res.arena, s.block_id, tbls[i].block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.tbl_style, tbls[i].tbl_style)) return e;
            tbls[i].width_emu = s.width_emu;
            tbls[i].table_index = s.table_index;
            tbls[i].section_index = s.section_index;
            tbls[i].parent_table_index = s.parent_table_index;
            tbls[i].nesting_depth = s.nesting_depth;
            tbls[i].row_count = s.row_count;
            tbls[i].col_count = s.col_count;
            tbls[i].alignment = s.alignment;
            tbls[i].first_grid_col = s.first_grid_col;
            tbls[i].grid_col_count = s.grid_col_count;
            tbls[i].first_row = s.first_row;
            tbls[i].first_cell = s.first_cell;
            tbls[i].cell_count = s.cell_count;
        }
        v->tables = make_slice(tbls, static_cast<uint32_t>(data.tables.size()), static_cast<uint32_t>(sizeof(openxml_word_render_table_t)));
        int64_t* grids = nullptr;
        if (auto e = arena_alloc(res.arena, data.grid_col_widths_emu.size(), grids)) return e;
        for (std::size_t i = 0; i < data.grid_col_widths_emu.size(); ++i) grids[i] = data.grid_col_widths_emu[i];
        v->grid_col_widths_emu = make_slice(grids, static_cast<uint32_t>(data.grid_col_widths_emu.size()), static_cast<uint32_t>(sizeof(int64_t)));
        openxml_word_render_table_row_t* rows = nullptr;
        if (auto e = arena_alloc(res.arena, data.rows.size(), rows)) return e;
        for (std::size_t i = 0; i < data.rows.size(); ++i) {
            const auto& s = data.rows[i];
            if (auto e = arena_copy_str(res.arena, s.height_rule, rows[i].height_rule)) return e;
            rows[i].height_emu = s.height_emu;
            rows[i].table_index = s.table_index;
            rows[i].row_index = s.row_index;
            rows[i].first_cell = s.first_cell;
            rows[i].cell_count = s.cell_count;
            rows[i].is_header = s.is_header;
            rows[i].cant_split = s.cant_split;
        }
        v->rows = make_slice(rows, static_cast<uint32_t>(data.rows.size()), static_cast<uint32_t>(sizeof(openxml_word_render_table_row_t)));
        openxml_word_render_table_cell_t* cells = nullptr;
        if (auto e = arena_alloc(res.arena, data.cells.size(), cells)) return e;
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            const auto& s = data.cells[i];
            if (auto e = arena_copy_str(res.arena, s.text, cells[i].text)) return e;
            if (auto e = arena_copy_str(res.arena, s.v_align, cells[i].v_align)) return e;
            cells[i].width_emu = s.width_emu;
            cells[i].table_index = s.table_index;
            cells[i].cell_row0 = s.cell_row0;
            cells[i].cell_col0 = s.cell_col0;
            cells[i].grid_span = s.grid_span;
            cells[i].fill_rgba8 = s.fill_rgba8;
            cells[i].border_rgba8 = s.border_rgba8;
            cells[i].first_paragraph_index = s.first_paragraph_index;
            cells[i].paragraph_count = s.paragraph_count;
            cells[i].v_merge = s.v_merge;
            cells[i].has_fill = s.has_fill;
            cells[i].has_border = s.has_border;
        }
        v->cells = make_slice(cells, static_cast<uint32_t>(data.cells.size()), static_cast<uint32_t>(sizeof(openxml_word_render_table_cell_t)));
        v->revision = data.revision;
        v->table_count = static_cast<uint32_t>(data.tables.size());
        res.word_tables = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_text(const openxml_view_t* key,
                                       const openxml_word_render_query_t* query,
                                       openxml_result_t** out_result,
                                       openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderTextData data(view->env);
    if (auto r = view->snapshot.image().project_word_text(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_text_view_t) + 64 + data.part_uri.size() +
            data.paragraphs.size() * sizeof(openxml_word_render_paragraph_t) +
            data.runs.size() * sizeof(openxml_word_render_run_t) + 128;
        for (std::size_t i = 0; i < data.paragraphs.size(); ++i) {
            const auto& p = data.paragraphs[i];
            need += p.part_uri.size() + p.block_id.size() + p.style_id.size() +
                    p.rendered_list_label.size() + p.plain_text.size() + 6;
        }
        for (std::size_t i = 0; i < data.runs.size(); ++i) {
            const auto& r = data.runs[i];
            need += r.text.size() + r.r_style_id.size() + r.source_style_id.size() +
                    r.font_family.size() + r.east_asia_font.size() + r.underline.size() +
                    r.highlight.size() + r.hyperlink_url.size() + r.hyperlink_anchor.size() + 10;
        }
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_text_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        if (auto e = arena_copy_str(res.arena, data.part_uri, v->part_uri)) return e;
        openxml_word_render_paragraph_t* paras = nullptr;
        if (auto e = arena_alloc(res.arena, data.paragraphs.size(), paras)) return e;
        for (std::size_t i = 0; i < data.paragraphs.size(); ++i) {
            const auto& s = data.paragraphs[i];
            if (auto e = arena_copy_str(res.arena, s.part_uri, paras[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.block_id, paras[i].block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.style_id, paras[i].style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.rendered_list_label, paras[i].rendered_list_label)) return e;
            if (auto e = arena_copy_str(res.arena, s.plain_text, paras[i].plain_text)) return e;
            paras[i].para_index = s.para_index;
            paras[i].section_index = s.section_index;
            paras[i].story_scope = s.story_scope;
            paras[i].table_index = s.table_index;
            paras[i].table_row0 = s.table_row0;
            paras[i].table_col0 = s.table_col0;
            paras[i].alignment = s.alignment;
            paras[i].outline_level = s.outline_level;
            paras[i].space_before_pt100 = s.space_before_pt100;
            paras[i].space_after_pt100 = s.space_after_pt100;
            paras[i].line_spacing_pt100 = s.line_spacing_pt100;
            paras[i].indent_left_pt100 = s.indent_left_pt100;
            paras[i].indent_right_pt100 = s.indent_right_pt100;
            paras[i].first_line_pt100 = s.first_line_pt100;
            paras[i].hanging_pt100 = s.hanging_pt100;
            paras[i].num_id = s.num_id;
            paras[i].ilvl = s.ilvl;
            paras[i].first_run = s.first_run;
            paras[i].run_count = s.run_count;
            paras[i].table_depth = s.table_depth;
            paras[i].textbox_depth = s.textbox_depth;
            paras[i].keep_next = s.keep_next;
            paras[i].keep_lines = s.keep_lines;
            paras[i].page_break_before = s.page_break_before;
            paras[i].widow_control = s.widow_control;
            paras[i].bidi = s.bidi;
            paras[i].numbered = s.numbered;
        }
        v->paragraphs = make_slice(paras, static_cast<uint32_t>(data.paragraphs.size()), static_cast<uint32_t>(sizeof(openxml_word_render_paragraph_t)));
        openxml_word_render_run_t* runs = nullptr;
        if (auto e = arena_alloc(res.arena, data.runs.size(), runs)) return e;
        for (std::size_t i = 0; i < data.runs.size(); ++i) {
            const auto& s = data.runs[i];
            if (auto e = arena_copy_str(res.arena, s.text, runs[i].text)) return e;
            if (auto e = arena_copy_str(res.arena, s.r_style_id, runs[i].r_style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.source_style_id, runs[i].source_style_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.font_family, runs[i].font_family)) return e;
            if (auto e = arena_copy_str(res.arena, s.east_asia_font, runs[i].east_asia_font)) return e;
            if (auto e = arena_copy_str(res.arena, s.underline, runs[i].underline)) return e;
            if (auto e = arena_copy_str(res.arena, s.highlight, runs[i].highlight)) return e;
            if (auto e = arena_copy_str(res.arena, s.hyperlink_url, runs[i].hyperlink_url)) return e;
            if (auto e = arena_copy_str(res.arena, s.hyperlink_anchor, runs[i].hyperlink_anchor)) return e;
            runs[i].para_index = s.para_index;
            runs[i].run_index = s.run_index;
            runs[i].source_byte_offset = s.source_byte_offset;
            runs[i].source_byte_len = s.source_byte_len;
            runs[i].font_size_pt100 = s.font_size_pt100;
            runs[i].foreground_rgba8 = s.foreground_rgba8;
            runs[i].shading_rgba8 = s.shading_rgba8;
            runs[i].source_layer = s.source_layer;
            runs[i].resource_index = s.resource_index;
            runs[i].bold = s.bold;
            runs[i].italic = s.italic;
            runs[i].strike = s.strike;
            runs[i].caps = s.caps;
            runs[i].small_caps = s.small_caps;
            runs[i].vanish = s.vanish;
            runs[i].has_foreground = s.has_foreground;
            runs[i].has_shading = s.has_shading;
            runs[i].is_tab = s.is_tab;
            runs[i].is_break = s.is_break;
            runs[i].cycle_detected = s.cycle_detected;
            runs[i].chain_truncated = s.chain_truncated;
        }
        v->runs = make_slice(runs, static_cast<uint32_t>(data.runs.size()), static_cast<uint32_t>(sizeof(openxml_word_render_run_t)));
        v->revision = data.revision;
        v->story_scope = data.story_scope;
        v->total_paragraphs = data.total_paragraphs;
        v->start_block0 = data.start_block0;
        v->truncated = data.truncated;
        res.word_text = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_fields(const openxml_view_t* key,
                                         const openxml_word_render_query_t* query,
                                         openxml_result_t** out_result,
                                         openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderFieldsData data(view->env);
    if (auto r = view->snapshot.image().project_word_fields(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_fields_view_t) + 64 +
            data.fields.size() * sizeof(openxml_word_render_field_t) + 64;
        for (std::size_t i = 0; i < data.fields.size(); ++i) {
            const auto& f = data.fields[i];
            need += f.part_uri.size() + f.field_id.size() + f.block_id.size() + f.field_type.size() +
                    f.instruction.size() + f.cached_text.size() + f.target_bookmark.size() + 8;
        }
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_fields_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        openxml_word_render_field_t* fields = nullptr;
        if (auto e = arena_alloc(res.arena, data.fields.size(), fields)) return e;
        for (std::size_t i = 0; i < data.fields.size(); ++i) {
            const auto& s = data.fields[i];
            if (auto e = arena_copy_str(res.arena, s.part_uri, fields[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.field_id, fields[i].field_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.block_id, fields[i].block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.field_type, fields[i].field_type)) return e;
            if (auto e = arena_copy_str(res.arena, s.instruction, fields[i].instruction)) return e;
            if (auto e = arena_copy_str(res.arena, s.cached_text, fields[i].cached_text)) return e;
            if (auto e = arena_copy_str(res.arena, s.target_bookmark, fields[i].target_bookmark)) return e;
            fields[i].field_index = s.field_index;
            fields[i].para_index = s.para_index;
            fields[i].story_scope = s.story_scope;
            fields[i].is_complex = s.is_complex;
            fields[i].is_dirty = s.is_dirty;
            fields[i].is_locked = s.is_locked;
        }
        v->fields = make_slice(fields, static_cast<uint32_t>(data.fields.size()), static_cast<uint32_t>(sizeof(openxml_word_render_field_t)));
        v->revision = data.revision;
        v->field_count = static_cast<uint32_t>(data.fields.size());
        res.word_fields = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_bookmarks(const openxml_view_t* key,
                                            const openxml_word_render_query_t* query,
                                            openxml_result_t** out_result,
                                            openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderBookmarksData data(view->env);
    if (auto r = view->snapshot.image().project_word_bookmarks(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_bookmarks_view_t) + 64 +
            data.bookmarks.size() * sizeof(openxml_word_render_bookmark_t) + 64;
        for (std::size_t i = 0; i < data.bookmarks.size(); ++i) {
            const auto& b = data.bookmarks[i];
            need += b.id.size() + b.name.size() + b.scope.size() + b.part_uri.size() +
                    b.start_block_id.size() + b.end_block_id.size() + b.text.size() + 8;
        }
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_bookmarks_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        openxml_word_render_bookmark_t* bms = nullptr;
        if (auto e = arena_alloc(res.arena, data.bookmarks.size(), bms)) return e;
        for (std::size_t i = 0; i < data.bookmarks.size(); ++i) {
            const auto& s = data.bookmarks[i];
            if (auto e = arena_copy_str(res.arena, s.id, bms[i].id)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, bms[i].name)) return e;
            if (auto e = arena_copy_str(res.arena, s.scope, bms[i].scope)) return e;
            if (auto e = arena_copy_str(res.arena, s.part_uri, bms[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.start_block_id, bms[i].start_block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.end_block_id, bms[i].end_block_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.text, bms[i].text)) return e;
            bms[i].bookmark_index = s.bookmark_index;
            bms[i].start_para_index = s.start_para_index;
            bms[i].end_para_index = s.end_para_index;
            bms[i].start_offset = s.start_offset;
            bms[i].end_offset = s.end_offset;
            bms[i].spans_blocks = s.spans_blocks;
            bms[i].spans_cells = s.spans_cells;
            bms[i].inside_field = s.inside_field;
            bms[i].is_column = s.is_column;
            bms[i].hidden = s.hidden;
            bms[i].balanced = s.balanced;
            bms[i].has_end = s.has_end;
        }
        v->bookmarks = make_slice(bms, static_cast<uint32_t>(data.bookmarks.size()), static_cast<uint32_t>(sizeof(openxml_word_render_bookmark_t)));
        v->revision = data.revision;
        v->bookmark_count = static_cast<uint32_t>(data.bookmarks.size());
        res.word_bookmarks = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

int32_t openxml_view_project_word_media(const openxml_view_t* key,
                                        const openxml_word_render_query_t* query,
                                        openxml_result_t** out_result,
                                        openxml_error_t** out_err) {
    if (out_err && !aligned(out_err)) return OPENXML_ERR_INVALID_ARGUMENT;
    if (out_err) *out_err = nullptr;
    if (!aligned(out_result)) return OPENXML_ERR_INVALID_ARGUMENT;
    *out_result = nullptr;
    if (!key) return OPENXML_ERR_INVALID_ARGUMENT;
    Pin view(key);
    if (!view) return OPENXML_ERR_STALE_LOCATOR;
#if !OPENXML_ENABLE_WORD
    (void)query;
    return OPENXML_ERR_UNSUPPORTED_REQUIRED;
#else
    ox::WordRenderQuerySpec spec{};
    if (auto e = parse_word_query(query, spec)) return e;
    ox::WordRenderMediaData data(view->env);
    if (auto r = view->snapshot.image().project_word_media(spec, data); !r) return status(r.error());
    return acquire_initialized(view->env, ox::Budget::blob_leases, out_result, [&](openxml_result_t& res) -> int {
        std::size_t need = sizeof(openxml_word_render_media_view_t) + 64 +
            data.items.size() * sizeof(openxml_word_render_media_item_t) + 64;
        for (std::size_t i = 0; i < data.items.size(); ++i) {
            const auto& m = data.items[i];
            need += m.part_uri.size() + m.svg_part_uri.size() + m.rel_id.size() + m.owner_part_uri.size() +
                    m.name.size() + m.alt_text.size() + m.content_type.size() + m.wrap_mode.size() + 10;
        }
        if (auto r = res.arena.reserve(need); !r) return status(r.error());
        openxml_word_render_media_view_t* v = nullptr;
        if (auto e = arena_alloc(res.arena, 1, v)) return e;
        v->hdr.struct_size = sizeof(*v);
        openxml_word_render_media_item_t* items = nullptr;
        if (auto e = arena_alloc(res.arena, data.items.size(), items)) return e;
        for (std::size_t i = 0; i < data.items.size(); ++i) {
            const auto& s = data.items[i];
            if (auto e = arena_copy_str(res.arena, s.part_uri, items[i].part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.svg_part_uri, items[i].svg_part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.rel_id, items[i].rel_id)) return e;
            if (auto e = arena_copy_str(res.arena, s.owner_part_uri, items[i].owner_part_uri)) return e;
            if (auto e = arena_copy_str(res.arena, s.name, items[i].name)) return e;
            if (auto e = arena_copy_str(res.arena, s.alt_text, items[i].alt_text)) return e;
            if (auto e = arena_copy_str(res.arena, s.content_type, items[i].content_type)) return e;
            if (auto e = arena_copy_str(res.arena, s.wrap_mode, items[i].wrap_mode)) return e;
            items[i].byte_size = s.byte_size;
            items[i].svg_byte_size = s.svg_byte_size;
            items[i].cx_emu = s.cx_emu;
            items[i].cy_emu = s.cy_emu;
            items[i].x_emu = s.x_emu;
            items[i].y_emu = s.y_emu;
            items[i].resource_index = s.resource_index;
            items[i].para_index = s.para_index;
            items[i].run_index = s.run_index;
            items[i].drawing_id = s.drawing_id;
            items[i].kind = s.kind;
            items[i].story_scope = s.story_scope;
            items[i].rotation_60k = s.rotation_60k;
            items[i].opacity_pct100k = s.opacity_pct100k;
            items[i].crop_l_pct100k = s.crop_l_pct100k;
            items[i].crop_t_pct100k = s.crop_t_pct100k;
            items[i].crop_r_pct100k = s.crop_r_pct100k;
            items[i].crop_b_pct100k = s.crop_b_pct100k;
            items[i].is_floating = s.is_floating;
            items[i].has_svg = s.has_svg;
            items[i].has_crop = s.has_crop;
        }
        v->items = make_slice(items, static_cast<uint32_t>(data.items.size()), static_cast<uint32_t>(sizeof(openxml_word_render_media_item_t)));
        v->revision = data.revision;
        v->item_count = static_cast<uint32_t>(data.items.size());
        res.word_media = v;
        return OPENXML_OK;
    }, view->env);
#endif
}

const openxml_word_render_styles_view_t* openxml_result_as_word_styles(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_styles : nullptr;
    });
}
const openxml_word_render_numbering_view_t* openxml_result_as_word_numbering(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_numbering : nullptr;
    });
}
const openxml_word_render_layout_view_t* openxml_result_as_word_layout(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_layout : nullptr;
    });
}
const openxml_word_render_tables_view_t* openxml_result_as_word_tables(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_tables : nullptr;
    });
}
const openxml_word_render_text_view_t* openxml_result_as_word_text(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_text : nullptr;
    });
}
const openxml_word_render_fields_view_t* openxml_result_as_word_fields(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_fields : nullptr;
    });
}
const openxml_word_render_bookmarks_view_t* openxml_result_as_word_bookmarks(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_bookmarks : nullptr;
    });
}
const openxml_word_render_media_view_t* openxml_result_as_word_media(const openxml_result_t* key) {
    return read_locked(key, [](const openxml_result_t* result) {
        return result ? result->word_media : nullptr;
    });
}

} // extern "C"
