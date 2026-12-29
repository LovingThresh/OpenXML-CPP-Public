#include "FlightRecorder.hpp"
#include <cstring>

namespace ox::abi {

struct RecordedCommand::Copier {
    EnvAllocator& memory_;
    Chunk*& head_;
    Budget budget_;
    template<class T> T* copy(const T* source, std::size_t count = 1, std::size_t stride = sizeof(T)) noexcept {
        static_assert(std::is_trivially_copyable_v<T> && alignof(T) <= alignof(Chunk));
        if (count > (SIZE_MAX-sizeof(Chunk))/sizeof(T)) return nullptr;
        auto size = sizeof(Chunk) + sizeof(T)*count;
        auto mem = memory_.allocate(budget_, size);
        if (!mem) return nullptr;
        head_ = std::construct_at(static_cast<Chunk*>(*mem), Chunk{head_, size});
        auto dest = reinterpret_cast<T*>(head_+1);
        if (stride == sizeof(T)) std::memcpy(dest, source, count*sizeof(T));
        else {
            const std::size_t bytes = std::min<std::size_t>(stride, sizeof(T));
            for (std::size_t i = 0; i < count; ++i) {
                dest[i] = {};
                std::memcpy(dest+i, reinterpret_cast<const std::byte*>(source)+i*stride, bytes);
                if constexpr (requires(T& v) { v.hdr; }) dest[i].hdr.struct_size = sizeof(T);
            }
        }
        return dest;
    }
    template<class T> T* copy_extensible(const T* source) noexcept {
        return copy(source, 1, source->hdr.struct_size);
    }
    bool own(openxml_str_t& text) noexcept {
        text.ptr = text.byte_len ? copy(text.ptr, text.byte_len) : nullptr;
        return text.ptr || !text.byte_len;
    }
    template<class T> bool slice(openxml_slice_t& s) noexcept {
        if (!s.len) { s = {}; return true; }
        auto p = copy(static_cast<const T*>(s.ptr), s.len, s.elem_stride);
        if (!p) return false;
        s.ptr = p;
        s.elem_stride = sizeof(T);
        for (unsigned i = 0; i < s.len; ++i) {
            if constexpr (std::is_same_v<T, openxml_str_t>) {
                if (!own(p[i])) return false;
            } else if constexpr (std::is_same_v<T, openxml_cell_value_t>) {
                if (!own(p[i].text_or_formula)) return false;
            }
        }
        return true;
    }
    bool own(openxml_cmd_word_insert_columns_t& r) noexcept {
        auto bits = r.present_bits[0];
        if (!(bits & 1)) r.col_widths_emu = {};
        if (!(bits & 2)) r.initial_cell_texts = {};
        return own(r.table_locator) && slice<int64_t>(r.col_widths_emu) && slice<openxml_str_t>(r.initial_cell_texts);
    }
    bool own(openxml_cmd_word_insert_omml_t& r) noexcept {
        auto t = copy_extensible(r.tree);
        if (!t) return false;
        r.tree = t;
        if (!(t->present_bits[0] & 1)) t->props_pool = {};
        return own(r.anchor_locator) && own(t->utf8_pool) &&
               slice<openxml_omml_node_t>(t->nodes) && slice<openxml_omml_props_t>(t->props_pool);
    }
    bool own(openxml_sheet_matrix_write_req_t& r) noexcept {
        return own(r.sheet_locator) && slice<openxml_cell_value_t>(r.cells);
    }
    bool own(openxml_cmd_sheet_append_rows_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        auto values = copy_extensible(r.values);
        if (!values) return false;
        r.values = values;
        return own(r.sheet_locator) && own(values->utf8_pool) && slice<openxml_value_node_t>(values->nodes);
    }
    bool own(openxml_cmd_sheet_clear_range_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        if (!(r.present_bits[0] & 2)) r.scope = {};
        return own(r.sheet_locator) && own(r.range) && own(r.scope);
    }
    bool own(openxml_cmd_sheet_copy_range_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.source) && own(r.destination);
    }
    bool own_tree(const openxml_value_tree_t*& ptr) noexcept {
        if (!ptr) return true;
        auto cloned = copy_extensible(ptr);
        if (!cloned) return false;
        ptr = cloned;
        return own(cloned->utf8_pool) && slice<openxml_value_node_t>(cloned->nodes);
    }
    bool own(openxml_cmd_sheet_merge_cells_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.range);
    }
    bool own(openxml_cmd_sheet_unmerge_cells_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        if (!(r.present_bits[0] & 2)) r.kind = {};
        return own(r.sheet_locator) && own(r.range) && own(r.kind);
    }
    bool own(openxml_cmd_sheet_move_range_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.source) && own(r.destination);
    }
    bool own(openxml_cmd_sheet_set_hyperlink_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.url = {};
        if (!(bits & (1u << 2))) r.target_sheet_locator = {};
        if (!(bits & (1u << 3))) r.target_ref = {};
        if (!(bits & (1u << 4))) r.display_text = {};
        if (!(bits & (1u << 5))) r.tooltip = {};
        return own(r.sheet_locator) && own(r.cell) && own(r.url) &&
               own(r.target_sheet_locator) && own(r.target_ref) && own(r.display_text) && own(r.tooltip);
    }
    bool own(openxml_cmd_sheet_fill_template_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.data = nullptr;
        if (!(bits & (1u << 2))) r.tables = nullptr;
        return own(r.sheet_locator) && own_tree(r.data) && own_tree(r.tables);
    }
    bool own(openxml_cmd_sheet_replace_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.range = {};
        return own(r.old) && own(r.replacement) && own(r.sheet_locator) && own(r.range);
    }
    bool own(openxml_cmd_sheet_stream_write_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.string_storage = {};
        if (!(bits & (1u << 1))) r.styles = nullptr;
        return own(r.path) && own(r.string_storage) && own_tree(r.styles) && own_tree(r.sheets);
    }
    bool own(openxml_cmd_sheet_set_style_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.range) && own_tree(r.style);
    }
    bool own(openxml_cmd_sheet_set_number_format_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.range) && own(r.format_code);
    }
    bool own(openxml_cmd_sheet_add_sheet_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.position = {};
        return own(r.name) && own(r.position);
    }
    bool own(openxml_cmd_sheet_rename_sheet_t& r) noexcept {
        return own(r.sheet_locator) && own(r.new_name);
    }
    bool own(openxml_cmd_sheet_delete_sheet_t& r) noexcept {
        return own(r.sheet_locator);
    }
    bool own(openxml_cmd_sheet_set_sheet_properties_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.visibility = {};
        return own(r.sheet_locator) && own(r.visibility);
    }
    bool own(openxml_cmd_sheet_set_workbook_view_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.active_sheet_locator = {};
        if (!(bits & (1u << 1))) r.calc_mode = {};
        return own(r.active_sheet_locator) && own(r.calc_mode);
    }
    bool own(openxml_cmd_sheet_move_sheet_t&) noexcept { return true; }
    bool own(openxml_cmd_sheet_copy_sheet_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.source_sheet_locator = {};
        if (!(bits & (1u << 1))) r.sheet_locator = {};
        if (!(bits & (1u << 2))) r.source_data = {};
        if (!(bits & (1u << 3))) r.source_path = {};
        return own(r.source_sheet_locator) && own(r.sheet_locator) &&
               slice<uint8_t>(r.source_data) && own(r.source_path) && own(r.new_name);
    }
    bool own(openxml_cmd_sheet_insert_rows_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.copy_format_from = {};
        return own(r.sheet_locator) && own(r.copy_format_from);
    }
    bool own(openxml_cmd_sheet_delete_rows_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator);
    }
    bool own(openxml_cmd_sheet_set_row_col_state_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.axis);
    }
    bool own(openxml_cmd_sheet_insert_columns_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator);
    }
    bool own(openxml_cmd_sheet_delete_columns_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator);
    }
    bool own(openxml_cmd_sheet_set_dimensions_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.row_heights_emu = {};
        if (!(bits & (1u << 2))) r.column_widths_emu = {};
        if (!(bits & (1u << 3))) r.auto_fit_columns = nullptr;
        return own(r.sheet_locator) && slice<int64_t>(r.row_heights_emu) &&
               slice<int64_t>(r.column_widths_emu) && own_tree(r.auto_fit_columns);
    }
    bool own(openxml_cmd_sheet_freeze_panes_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.sheet_locator = {};
        return own(r.sheet_locator);
    }
    bool own(openxml_cmd_sheet_set_formula_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.range = {};
        if (!(bits & (1u << 2))) r.cell = {};
        if (!(bits & (1u << 3))) r.cached_value = nullptr;
        if (!(bits & (1u << 4))) r.formula_type = {};
        if (!(bits & (1u << 5))) r.spill_range = {};
        if (!(bits & (1u << 6))) r.cached_values = nullptr;
        return own(r.sheet_locator) && own(r.range) && own(r.cell) && own(r.formula) &&
               own_tree(r.cached_value) && own(r.formula_type) && own(r.spill_range) &&
               own_tree(r.cached_values);
    }
    bool own(openxml_cmd_sheet_fill_formula_down_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.source);
    }
    bool own(openxml_cmd_sheet_calculate_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.cells = nullptr;
        return own(r.sheet_locator) && own_tree(r.cells);
    }
    bool own(openxml_cmd_sheet_manage_defined_names_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.formula = {};
        if (!(bits & (1u << 1))) r.sheet_scope = {};
        return own(r.name) && own(r.formula) && own(r.sheet_scope);
    }
    bool own(openxml_cmd_sheet_add_table_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.style = {};
        if (!(bits & (1u << 2))) r.totals_row = nullptr;
        return own(r.sheet_locator) && own(r.range) && own(r.name) && own(r.style) && own_tree(r.totals_row);
    }
    bool own(openxml_cmd_sheet_resize_table_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.name) && own(r.range);
    }
    bool own(openxml_cmd_sheet_rename_table_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.new_display_name = {};
        return own(r.sheet_locator) && own(r.name) && own(r.new_name) && own(r.new_display_name);
    }
    bool own(openxml_cmd_sheet_bind_table_data_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.headers = {};
        return own(r.sheet_locator) && own(r.name) && slice<openxml_str_t>(r.headers) && own_tree(r.rows);
    }
    bool own(openxml_cmd_sheet_set_autofilter_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.range = {};
        if (!(bits & (1u << 2))) r.filter_values = nullptr;
        if (!(bits & (1u << 3))) r.custom_rule = nullptr;
        return own(r.sheet_locator) && own(r.range) && own_tree(r.filter_values) && own_tree(r.custom_rule);
    }
    bool own(openxml_cmd_sheet_sort_range_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.sheet_locator = {};
        return own(r.sheet_locator) && own(r.range) && own_tree(r.keys);
    }
    bool own(openxml_cmd_sheet_add_data_validation_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.range = {};
        if (!(bits & (1u << 3))) r.items = nullptr;
        if (!(bits & (1u << 4))) r.list_range = {};
        if (!(bits & (1u << 5))) r.formula1 = {};
        if (!(bits & (1u << 6))) r.formula2 = {};
        if (!(bits & (1u << 7))) r.comparison = {};
        if (!(bits & (1u << 8))) r.input_title = {};
        if (!(bits & (1u << 9))) r.input_message = {};
        if (!(bits & (1u << 10))) r.error_title = {};
        if (!(bits & (1u << 11))) r.error_message = {};
        return own(r.sheet_locator) && own(r.range) && own_tree(r.items) && own(r.list_range) &&
               own(r.formula1) && own(r.formula2) && own(r.comparison) && own(r.input_title) &&
               own(r.input_message) && own(r.error_title) && own(r.error_message);
    }
    bool own(openxml_cmd_sheet_add_conditional_format_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.kind = {};
        if (!(bits & (1u << 2))) r.comparison = {};
        if (!(bits & (1u << 3))) r.formula1 = {};
        if (!(bits & (1u << 4))) r.formula2 = {};
        if (!(bits & (1u << 5))) r.fill = {};
        if (!(bits & (1u << 6))) r.icon_set = {};
        return own(r.sheet_locator) && own(r.range) && own(r.kind) && own(r.comparison) &&
               own(r.formula1) && own(r.formula2) && own(r.fill) && own(r.icon_set);
    }
    bool own(openxml_cmd_sheet_protect_sheet_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 1))) r.sheet_locator = {};
        if (!(bits & (1u << 2))) r.password = {};
        return own(r.sheet_locator) && own(r.password);
    }
    bool own(openxml_cmd_sheet_configure_print_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.paper_size = {};
        if (!(bits & (1u << 2))) r.orientation = {};
        if (!(bits & (1u << 3))) r.print_area = nullptr;
        if (!(bits & (1u << 4))) r.print_title_rows = nullptr;
        if (!(bits & (1u << 5))) r.print_title_cols = nullptr;
        if (!(bits & (1u << 6))) r.header_footer = nullptr;
        if (!(bits & (1u << 7))) r.print_options = nullptr;
        if (!(bits & (1u << 8))) r.row_page_breaks = nullptr;
        if (!(bits & (1u << 9))) r.col_page_breaks = nullptr;
        return own(r.sheet_locator) && own(r.paper_size) && own(r.orientation) &&
               own_tree(r.print_area) && own_tree(r.print_title_rows) && own_tree(r.print_title_cols) &&
               own_tree(r.header_footer) && own_tree(r.print_options) &&
               own_tree(r.row_page_breaks) && own_tree(r.col_page_breaks);
    }
    bool own(openxml_cmd_sheet_manage_notes_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.cell = {};
        if (!(bits & (1u << 2))) r.author = {};
        if (!(bits & (1u << 3))) r.text = {};
        return own(r.sheet_locator) && own(r.cell) && own(r.author) && own(r.text);
    }
    bool own(openxml_cmd_sheet_manage_threaded_comments_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.cell = {};
        if (!(bits & (1u << 2))) r.comment_id = {};
        if (!(bits & (1u << 3))) r.parent_comment_id = {};
        if (!(bits & (1u << 4))) r.author = {};
        if (!(bits & (1u << 5))) r.text = {};
        if (!(bits & (1u << 6))) r.timestamp_utc = {};
        return own(r.sheet_locator) && own(r.cell) && own(r.comment_id) &&
               own(r.parent_comment_id) && own(r.author) && own(r.text) && own(r.timestamp_utc);
    }
    bool own(openxml_cmd_sheet_add_chart_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.chart_type = {};
        if (!(bits & (1u << 2))) r.secondary_chart_type = {};
        if (!(bits & (1u << 3))) r.anchor = nullptr;
        if (!(bits & (1u << 4))) r.title = {};
        if (!(bits & (1u << 5))) r.legend = {};
        if (!(bits & (1u << 6))) r.secondary_series = nullptr;
        if (!(bits & (1u << 7))) r.data_labels = nullptr;
        if (!(bits & (1u << 8))) r.value_axis = nullptr;
        if (!(bits & (1u << 9))) r.category_axis = nullptr;
        if (!(bits & (1u << 10))) r.secondary_value_axis = nullptr;
        return own(r.sheet_locator) && own(r.chart_type) && own(r.secondary_chart_type) &&
               own_tree(r.anchor) && own(r.title) && own(r.legend) && own_tree(r.series) &&
               own_tree(r.secondary_series) && own_tree(r.data_labels) &&
               own_tree(r.value_axis) && own_tree(r.category_axis) && own_tree(r.secondary_value_axis);
    }
    bool own(openxml_cmd_sheet_update_chart_data_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.chart_type = {};
        if (!(bits & (1u << 2))) r.secondary_chart_type = {};
        if (!(bits & (1u << 3))) r.title = {};
        if (!(bits & (1u << 4))) r.legend = {};
        if (!(bits & (1u << 5))) r.categories = {};
        if (!(bits & (1u << 6))) r.series = nullptr;
        if (!(bits & (1u << 7))) r.secondary_series = nullptr;
        if (!(bits & (1u << 8))) r.data_labels = nullptr;
        if (!(bits & (1u << 9))) r.value_axis = nullptr;
        if (!(bits & (1u << 10))) r.category_axis = nullptr;
        if (!(bits & (1u << 11))) r.secondary_value_axis = nullptr;
        return own(r.sheet_locator) && own(r.chart_locator) && own(r.chart_type) &&
               own(r.secondary_chart_type) && own(r.title) && own(r.legend) &&
               slice<openxml_str_t>(r.categories) && own_tree(r.series) &&
               own_tree(r.secondary_series) && own_tree(r.data_labels) &&
               own_tree(r.value_axis) && own_tree(r.category_axis) && own_tree(r.secondary_value_axis);
    }
    bool own(openxml_cmd_sheet_add_image_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.fallback_source_resource = {};
        if (!(bits & (1u << 2))) r.svg_source_resource = {};
        if (!(bits & (1u << 3))) r.anchor = nullptr;
        if (!(bits & (1u << 4))) r.name = {};
        if (!(bits & (1u << 5))) r.alt_text = {};
        return own(r.sheet_locator) && own(r.source_resource) && own(r.fallback_source_resource) &&
               own(r.svg_source_resource) && own_tree(r.anchor) && own(r.name) && own(r.alt_text);
    }
    bool own(openxml_cmd_sheet_add_pivot_table_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.source_sheet = {};
        if (!(bits & (1u << 2))) r.rows = {};
        if (!(bits & (1u << 3))) r.columns = {};
        if (!(bits & (1u << 4))) r.filters = {};
        if (!(bits & (1u << 5))) r.style = {};
        return own(r.sheet_locator) && own(r.name) && own(r.source_sheet) && own(r.source_range) &&
               own(r.target_cell) && slice<openxml_str_t>(r.rows) && slice<openxml_str_t>(r.columns) &&
               own_tree(r.values) && slice<openxml_str_t>(r.filters) && own(r.style);
    }
    bool own(openxml_cmd_sheet_refresh_pivot_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.sheet_locator = {};
        if (!(bits & (1u << 1))) r.name = {};
        if (!(bits & (1u << 2))) r.source_sheet = {};
        if (!(bits & (1u << 3))) r.source_range = {};
        return own(r.sheet_locator) && own(r.name) && own(r.source_sheet) && own(r.source_range);
    }
    bool own(openxml_cmd_package_set_core_properties_t& r) noexcept {
        auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.title = {};
        if (!(bits & (1u << 1))) r.subject = {};
        if (!(bits & (1u << 2))) r.creator = {};
        if (!(bits & (1u << 3))) r.keywords = {};
        if (!(bits & (1u << 4))) r.description = {};
        if (!(bits & (1u << 5))) r.category = {};
        if (!(bits & (1u << 6))) r.revision = {};
        return own(r.title) && own(r.subject) && own(r.creator) && own(r.keywords) &&
               own(r.description) && own(r.category) && own(r.revision);
    }
    bool own(openxml_cmd_package_remove_personal_info_t& r) noexcept {
        if (!(r.present_bits[0] & 1u)) r.anonymized_author = {};
        return own(r.anonymized_author);
    }
    bool own(openxml_cmd_package_remove_comments_t&) noexcept { return true; }
    bool own(openxml_cmd_package_write_part_xml_t& r) noexcept {
        if (!(r.present_bits[0] & 1u)) r.expected_sha256 = {};
        return own(r.part_uri) && own(r.xml) && own(r.expected_sha256);
    }
    bool own(openxml_cmd_package_add_image_resource_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.data = {};
        if (!(bits & (1u << 1))) r.path = {};
        if (!(bits & (1u << 2))) r.mime_type = {};
        if (!(bits & (1u << 3))) r.name = {};
        return slice<uint8_t>(r.data) && own(r.path) && own(r.mime_type) && own(r.name);
    }
    bool own(openxml_cmd_word_add_paragraph_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.anchor = {};
        if (!(bits & (1u << 1))) r.position = {};
        if (!(bits & (1u << 2))) r.text = {};
        if (!(bits & (1u << 3))) r.runs = {};
        if (!(bits & (1u << 4))) r.style = {};
        if (!(bits & (1u << 5))) r.paragraph_format = {};
        if (!(bits & (1u << 6))) r.author = {};
        return own(r.anchor) && own(r.position) && own(r.text) && own_tree(r.runs) && own(r.style) &&
               own_tree(r.paragraph_format) && own(r.author);
    }
    bool own(openxml_cmd_word_add_heading_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.text = {};
        if (!(bits & (1u << 1))) r.runs = {};
        if (!(bits & (1u << 2))) r.anchor = {};
        if (!(bits & (1u << 3))) r.position = {};
        return own(r.text) && own_tree(r.runs) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_set_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.expected_content_hash = {};
        if (!(bits & (1u << 1))) r.text = {};
        if (!(bits & (1u << 2))) r.runs = {};
        if (!(bits & (1u << 3))) r.prepend_runs = {};
        if (!(bits & (1u << 4))) r.append_runs = {};
        if (!(bits & (1u << 5))) r.author = {};
        return own(r.block_id) && own(r.expected_content_hash) && own(r.text) && own_tree(r.runs) &&
               own_tree(r.prepend_runs) && own_tree(r.append_runs) && own(r.author);
    }
    bool own(openxml_cmd_word_replace_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.text_occurrence = {};
        if (!(bits & (1u << 1))) r.block_id = {};
        if (!(bits & (1u << 2))) r.expected_content_hash = {};
        if (!(bits & (1u << 3))) r.old = {};
        if (!(bits & (1u << 4))) r.author = {};
        return own_tree(r.text_occurrence) && own(r.block_id) && own(r.expected_content_hash) && own(r.old) &&
               own(r.replacement) && own(r.author);
    }
    bool own(openxml_cmd_word_format_text_range_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.text_occurrence = {};
        if (!(bits & (1u << 1))) r.block_id = {};
        if (!(bits & (1u << 2))) r.expected_content_hash = {};
        if (!(bits & (1u << 3))) r.paragraph_format = {};
        if (!(bits & (1u << 4))) r.underline = {};
        if (!(bits & (1u << 5))) r.font = {};
        if (!(bits & (1u << 6))) r.east_asia_font = {};
        if (!(bits & (1u << 7))) r.complex_script_font = {};
        if (!(bits & (1u << 8))) r.highlight = {};
        if (!(bits & (1u << 9))) r.vertical_alignment = {};
        if (!(bits & (1u << 10))) r.borders = {};
        return own_tree(r.text_occurrence) && own(r.block_id) && own(r.expected_content_hash) &&
               own_tree(r.format) && own_tree(r.paragraph_format) && own(r.underline) && own(r.font) &&
               own(r.east_asia_font) && own(r.complex_script_font) && own(r.highlight) &&
               own(r.vertical_alignment) && own(r.borders);
    }
    bool own(openxml_cmd_word_apply_style_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.block_id = {};
        if (!(bits & (1u << 1))) r.block_ids = {};
        return own(r.block_id) && slice<openxml_str_t>(r.block_ids) && own(r.style);
    }
    bool own(openxml_cmd_word_add_image_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.fallback_source_resource = {};
        if (!(bits & (UINT64_C(1) << 1))) r.svg_source_resource = {};
        if (!(bits & (UINT64_C(1) << 2))) r.alt_text = {};
        if (!(bits & (UINT64_C(1) << 3))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.wrap_mode = {};
        if (!(bits & (UINT64_C(1) << 5))) r.anchor = {};
        if (!(bits & (UINT64_C(1) << 6))) r.position = {};
        return own(r.source_resource) && own(r.fallback_source_resource) && own(r.svg_source_resource) &&
               own(r.alt_text) && own_bounds(r.bounds) && own(r.wrap_mode) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_add_drawing_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 1))) r.text = {};
        if (!(bits & (UINT64_C(1) << 2))) r.paragraphs = nullptr;
        if (!(bits & (UINT64_C(1) << 3))) r.runs = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.preset = {};
        if (!(bits & (UINT64_C(1) << 5))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 6))) r.fill = {};
        if (!(bits & (UINT64_C(1) << 7))) r.borders = {};
        if (!(bits & (UINT64_C(1) << 8))) r.name = {};
        if (!(bits & (UINT64_C(1) << 9))) r.alt_text = {};
        if (!(bits & (UINT64_C(1) << 10))) r.insets = nullptr;
        if (!(bits & (UINT64_C(1) << 11))) r.vertical_alignment = {};
        if (!(bits & (UINT64_C(1) << 12))) r.alignment = {};
        if (!(bits & (UINT64_C(1) << 13))) r.font = {};
        if (!(bits & (UINT64_C(1) << 14))) r.anchor = {};
        return own(r.kind) && own(r.text) && own_tree(r.paragraphs) && own_tree(r.runs) && own(r.preset) &&
               own_bounds(r.bounds) && own(r.fill) && own(r.borders) && own(r.name) && own(r.alt_text) &&
               own_tree(r.insets) && own(r.vertical_alignment) && own(r.alignment) && own(r.font) &&
               own(r.anchor);
    }
    bool own(openxml_cmd_word_add_chart_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.chart_type = {};
        if (!(bits & (UINT64_C(1) << 1))) r.title = {};
        return own(r.chart_type) && own(r.title) && slice<openxml_str_t>(r.categories) && own_tree(r.series);
    }
    bool own(openxml_cmd_word_add_equation_t& r) noexcept {
        return own(r.omml_xml);
    }
    bool own(openxml_cmd_word_add_ole_object_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.data = {};
        if (!(bits & (UINT64_C(1) << 1))) r.path = {};
        if (!(bits & (UINT64_C(1) << 2))) r.file_name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.extension = {};
        if (!(bits & (UINT64_C(1) << 4))) r.content_type = {};
        if (!(bits & (UINT64_C(1) << 5))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 6))) r.label_text = {};
        return slice<uint8_t>(r.data) && own(r.path) && own(r.file_name) && own(r.extension) &&
               own(r.content_type) && own(r.kind) && own(r.label_text);
    }
    bool own(openxml_cmd_word_insert_drawing_tree_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.bounds = nullptr;
        return own(r.anchor_locator) && own_tree(r.drawing) && own_bounds(r.bounds);
    }
    bool own(openxml_cmd_word_format_drawing_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.dash = {};
        if (!(bits & (UINT64_C(1) << 1))) r.line_cap = {};
        if (!(bits & (UINT64_C(1) << 2))) r.start_arrow = {};
        if (!(bits & (UINT64_C(1) << 3))) r.end_arrow = {};
        if (!(bits & (UINT64_C(1) << 4))) r.alignment = {};
        return own(r.shape_locator) && own(r.dash) && own(r.line_cap) && own(r.start_arrow) && own(r.end_arrow)
               && own(r.alignment);
    }
    bool own(openxml_cmd_word_add_list_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.kind = {};
        if (!(bits & (1u << 1))) r.number_format = {};
        if (!(bits & (1u << 2))) r.anchor = {};
        if (!(bits & (1u << 3))) r.position = {};
        return own(r.kind) && own_tree(r.items) && own(r.number_format) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_add_content_control_t& r) noexcept {
        const auto b = r.present_bits[0];
        if (!(b & 1)) r.alias = {};
        if (!(b & 2)) r.kind = {};
        if (!(b & 4)) r.text = {};
        if (!(b & 8)) r.items = nullptr;
        return own(r.tag) && own(r.alias) && own(r.kind) && own(r.text) && own_tree(r.items);
    }
    bool own(openxml_cmd_word_fill_content_control_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.tag = {};
        if (!(r.present_bits[0] & 2)) r.alias = {};
        return own(r.tag) && own(r.alias) && own_tree(r.value);
    }
    bool own(openxml_cmd_word_fill_template_t& r) noexcept {
        const auto b = r.present_bits[0];
        if (!(b & 1)) r.data = nullptr;
        if (!(b & 2)) r.tables = nullptr;
        if (!(b & 4)) r.open_delimiter = {};
        if (!(b & 8)) r.close_delimiter = {};
        return own_tree(r.data) && own_tree(r.tables) && own(r.open_delimiter) && own(r.close_delimiter);
    }
    bool own(openxml_cmd_word_mail_merge_t& r) noexcept {
        const auto b = r.present_bits[0];
        if (!(b & 1)) r.kind = {};
        if (!(b & 2)) r.regions = nullptr;
        if (!(b & 4)) r.empty_region = {};
        if (!(b & 8)) r.unmatched_field = {};
        return own_tree(r.data) && own_tree(r.regions) && own(r.kind) && own(r.empty_region) && own(r.unmatched_field);
    }
    bool own(openxml_cmd_word_manage_custom_xml_t& r) noexcept {
        if (!(r.present_bits[0] & 1)) r.xml = {};
        if (!(r.present_bits[0] & 2)) r.data = {};
        return own(r.xml) && slice<uint8_t>(r.data);
    }
    bool own(openxml_cmd_word_add_comment_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.quote = {};
        if (!(bits & (1u << 1))) r.expected_content_hash = {};
        if (!(bits & (1u << 2))) r.author = {};
        if (!(bits & (1u << 3))) r.initials = {};
        if (!(bits & (1u << 4))) r.timestamp_utc = {};
        return own(r.block_id) && own(r.quote) && own(r.expected_content_hash) &&
               own(r.text) && own(r.author) && own(r.initials) && own(r.timestamp_utc);
    }
    bool own(openxml_cmd_word_manage_comments_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.comment_id = {};
        if (!(bits & (1u << 1))) r.text = {};
        if (!(bits & (1u << 2))) r.author = {};
        if (!(bits & (1u << 3))) r.initials = {};
        if (!(bits & (1u << 4))) r.timestamp_utc = {};
        return own(r.comment_id) && own(r.text) && own(r.author) && own(r.initials) && own(r.timestamp_utc);
    }
    bool own(openxml_cmd_word_set_track_revisions_t&) noexcept { return true; }
    bool own(openxml_cmd_word_manage_revisions_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.revision_id = {};
        if (!(bits & (1u << 1))) r.revision_ids = {};
        return own(r.revision_id) && slice<openxml_str_t>(r.revision_ids);
    }
    bool own(openxml_cmd_word_protect_document_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.kind = {};
        return own(r.kind);
    }
    bool own(openxml_cmd_word_add_document_task_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.due_utc = {};
        return own(r.comment_id) && own(r.assignee) && own(r.due_utc);
    }
    bool own(openxml_cmd_word_update_document_task_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.assignee = {};
        return own(r.task_id) && own(r.assignee);
    }
    bool own(openxml_cmd_word_add_markdown_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.style_map = {};
        if (!(bits & (1u << 1))) r.anchor = {};
        if (!(bits & (1u << 2))) r.position = {};
        return own(r.markdown) && own_tree(r.style_map) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_manage_hyperlinks_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.block_id = {};
        if (!(bits & (1u << 1))) r.url = {};
        if (!(bits & (1u << 2))) r.anchor = {};
        if (!(bits & (1u << 3))) r.text = {};
        if (!(bits & (1u << 5))) r.new_anchor = {};
        return own(r.block_id) && own(r.url) && own(r.anchor) && own(r.text) && own(r.new_anchor);
    }
    bool own(openxml_cmd_word_delete_block_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.block_id = {};
        if (!(r.present_bits[0] & (1u << 1))) r.block_ids = {};
        if (!(r.present_bits[0] & (1u << 2))) r.range = {};
        if (!(r.present_bits[0] & (1u << 3))) r.author = {};
        return own(r.block_id) && slice<openxml_str_t>(r.block_ids) && own_tree(r.range) && own(r.author);
    }
    bool own(openxml_cmd_word_move_block_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.position = {};
        return own(r.block_id) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_replace_bookmark_text_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 6))) r.new_name = {};
        return own(r.name) && own(r.text) && own(r.new_name);
    }
    bool own(openxml_cmd_word_set_custom_property_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.value = {};
        return own(r.name) && own_tree(r.value);
    }
    bool own(openxml_cmd_word_merge_documents_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.source_data = {};
        if (!(r.present_bits[0] & (1u << 1))) r.source_path = {};
        if (!(r.present_bits[0] & (1u << 2))) r.anchor = {};
        if (!(r.present_bits[0] & (1u << 3))) r.position = {};
        return slice<uint8_t>(r.source_data) && own(r.source_path) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_set_header_footer_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.kind = {};
        if (!(r.present_bits[0] & (1u << 1))) r.header = {};
        if (!(r.present_bits[0] & (1u << 2))) r.footer = {};
        return own(r.kind) && own_tree(r.header) && own_tree(r.footer);
    }
    bool own(openxml_cmd_word_configure_section_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.break_type = {};
        if (!(r.present_bits[0] & (1u << 1))) r.page_size = {};
        if (!(r.present_bits[0] & (1u << 2))) r.orientation = {};
        if (!(r.present_bits[0] & (1u << 3))) r.margins = {};
        if (!(r.present_bits[0] & (1u << 4))) r.page_borders = {};
        return own(r.break_type) && own(r.page_size) && own(r.orientation) && own_tree(r.margins) && own_tree(r.page_borders);
    }
    bool own(openxml_cmd_word_add_page_break_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.kind = {};
        if (!(r.present_bits[0] & (1u << 1))) r.anchor = {};
        if (!(r.present_bits[0] & (1u << 2))) r.position = {};
        return own(r.kind) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_add_watermark_t& r) noexcept {
        if (!(r.present_bits[0] & (1u << 0))) r.text = {};
        if (!(r.present_bits[0] & (1u << 1))) r.font = {};
        if (!(r.present_bits[0] & (1u << 2))) r.source_resource = {};
        if (!(r.present_bits[0] & (1u << 3))) r.title = {};
        return own(r.text) && own(r.font) && own(r.source_resource) && own(r.title);
    }
    bool own(openxml_cmd_word_split_paragraph_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.bookmark_split_policy = {};
        if (!(bits & (1u << 1))) r.second_style = {};
        if (!(bits & (1u << 2))) r.second_paragraph_format = {};
        if (!(bits & (1u << 3))) r.second_prepend_runs = {};
        if (!(bits & (1u << 4))) r.expected_content_hash = {};
        return own(r.block_id) && own(r.bookmark_split_policy) && own(r.second_style) &&
               own_tree(r.second_paragraph_format) && own_tree(r.second_prepend_runs) &&
               own(r.expected_content_hash);
    }
    bool own(openxml_cmd_word_replace_textbox_text_t& r) noexcept {
        return own(r.shape_locator) && own(r.old) && own(r.replacement);
    }
    bool own(openxml_cmd_word_add_table_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.data = nullptr;
        if (!(bits & (1u << 1))) r.style = {};
        if (!(bits & (1u << 2))) r.col_widths_emu = {};
        if (!(bits & (1u << 3))) r.row_heights_emu = {};
        if (!(bits & (1u << 4))) r.row_height_rule = {};
        if (!(bits & (1u << 5))) r.alignment = {};
        if (!(bits & (1u << 6))) r.borders = {};
        if (!(bits & (1u << 7))) r.vertical_alignment = {};
        if (!(bits & (1u << 8))) r.anchor = {};
        if (!(bits & (1u << 9))) r.position = {};
        return own_tree(r.data) && own(r.style) && slice<int64_t>(r.col_widths_emu) &&
               slice<int64_t>(r.row_heights_emu) && own(r.row_height_rule) && own(r.alignment) &&
               own(r.borders) && own(r.vertical_alignment) && own(r.anchor) && own(r.position);
    }
    bool own(openxml_cmd_word_update_table_cells_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.row_heights_emu = {};
        if (!(bits & (1u << 1))) r.row_height_rule = {};
        return own(r.table_id) && own_tree(r.cells) && slice<int64_t>(r.row_heights_emu) && own(r.row_height_rule);
    }
    bool own(openxml_cmd_word_insert_table_rows_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.values = nullptr;
        if (!(bits & (1u << 1))) r.row_height_rule = {};
        return own(r.table_id) && own_tree(r.values) && own(r.row_height_rule);
    }
    bool own(openxml_cmd_word_delete_table_rows_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (1u << 0))) r.rows = nullptr;
        return own(r.table_id) && own_tree(r.rows);
    }
    bool own(openxml_cmd_word_delete_table_columns_t& r) noexcept {
        return own(r.table_id);
    }
    bool own(openxml_cmd_word_merge_table_cells_t& r) noexcept {
        return own(r.table_id);
    }
    bool own(openxml_cmd_word_split_table_cell_t& r) noexcept {
        return own(r.table_id);
    }
    bool own(openxml_cmd_word_define_style_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 1))) r.name = {};
        if (!(bits & (UINT64_C(1) << 2))) r.based_on = {};
        if (!(bits & (UINT64_C(1) << 3))) r.next_style = {};
        if (!(bits & (UINT64_C(1) << 4))) r.font = {};
        if (!(bits & (UINT64_C(1) << 5))) r.east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 6))) r.complex_script_font = {};
        if (!(bits & (UINT64_C(1) << 7))) r.alignment = {};
        if (!(bits & (UINT64_C(1) << 9))) r.line_spacing_rule = {};
        if (!(bits & (UINT64_C(1) << 10))) r.tab_stops = nullptr;
        if (!(bits & (UINT64_C(1) << 11))) r.paragraph_format = nullptr;
        if (!(bits & (UINT64_C(1) << 12))) r.borders = {};
        if (!(bits & (UINT64_C(1) << 13))) r.fill = {};
        if (!(bits & (UINT64_C(1) << 14))) r.vertical_alignment = {};
        return own(r.kind) && own(r.style_id) && own(r.name) && own(r.based_on) && own(r.next_style) &&
               own(r.font) && own(r.east_asia_font) && own(r.complex_script_font) && own(r.alignment) &&
               own(r.line_spacing_rule) && own_tree(r.tab_stops) && own_tree(r.paragraph_format) &&
               own(r.borders) && own(r.fill) && own(r.vertical_alignment);
    }
    bool own(openxml_cmd_word_set_paragraph_numbering_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.block_id = {};
        if (!(bits & (UINT64_C(1) << 1))) r.block_ids = {};
        if (!(bits & (UINT64_C(1) << 2))) r.expected_content_hash = {};
        return own(r.block_id) && slice<openxml_str_t>(r.block_ids) && own(r.expected_content_hash);
    }
    bool own(openxml_cmd_word_move_field_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.block_id = {};
        if (!(bits & (UINT64_C(1) << 1))) r.position = {};
        if (!(bits & (UINT64_C(1) << 2))) r.anchor_text = {};
        return own(r.field_id) && own(r.block_id) && own(r.position) && own(r.anchor_text);
    }
    bool own(openxml_cmd_word_update_field_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.target_bookmark = {};
        if (!(bits & (UINT64_C(1) << 1))) r.switches = {};
        if (!(bits & (UINT64_C(1) << 2))) r.instruction = {};
        if (!(bits & (UINT64_C(1) << 3))) r.cached_text = {};
        if (!(bits & (UINT64_C(1) << 4))) r.extract_trailing_text = {};
        return own(r.field_id) && own(r.target_bookmark) && slice<openxml_str_t>(r.switches) &&
               own(r.instruction) && own(r.cached_text) && own(r.extract_trailing_text);
    }
    bool own(openxml_cmd_word_add_toc_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.title_text = {};
        if (!(bits & (UINT64_C(1) << 1))) r.title_style = {};
        if (!(bits & (UINT64_C(1) << 2))) r.position = {};
        if (!(bits & (UINT64_C(1) << 3))) r.anchor = {};
        if (!(bits & (UINT64_C(1) << 4))) r.before = {};
        if (!(bits & (UINT64_C(1) << 5))) r.after = {};
        return own(r.title_text) && own(r.title_style) && own(r.position) &&
               own(r.anchor) && own(r.before) && own(r.after);
    }
    bool own(openxml_cmd_word_add_footnote_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        return own(r.kind) && own(r.body_text) && own(r.text);
    }
    bool own(openxml_cmd_word_add_caption_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 1))) r.description = {};
        if (!(bits & (UINT64_C(1) << 2))) r.cross_ref_target = {};
        if (!(bits & (UINT64_C(1) << 3))) r.cross_ref_prefix = {};
        return own(r.kind) && own(r.description) && own(r.cross_ref_target) && own(r.cross_ref_prefix);
    }
    bool own(openxml_cmd_word_manage_notes_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 1))) r.text = {};
        if (!(bits & (UINT64_C(1) << 2))) r.body_text = {};
        if (!(bits & (UINT64_C(1) << 3))) r.block_id = {};
        return own(r.kind) && own(r.text) && own(r.body_text) && own(r.block_id);
    }
    bool own(openxml_cmd_deck_add_slide_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.layout = {};
        if (!(bits & (UINT64_C(1) << 1))) r.position = nullptr;
        if (!(bits & (UINT64_C(1) << 2))) r.after = nullptr;
        return own(r.layout) && own_tree(r.position) && own_tree(r.after);
    }
    bool own(openxml_cmd_deck_duplicate_slide_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.position = nullptr;
        return own(r.slide_locator) && own_tree(r.position);
    }
    bool own(openxml_cmd_deck_delete_slide_t& r) noexcept {
        return own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_move_slide_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.after = nullptr;
        if (!(bits & (UINT64_C(1) << 1))) r.before = nullptr;
        return own(r.slide_locator) && own_tree(r.after) && own_tree(r.before);
    }
    bool own(openxml_cmd_deck_import_slide_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.source_data = {};
        if (!(bits & (UINT64_C(1) << 1))) r.source_path = {};
        if (!(bits & (UINT64_C(1) << 2))) r.source_slides = nullptr;
        return slice<uint8_t>(r.source_data) && own(r.source_path) && own_tree(r.source_slides);
    }
    bool own(openxml_cmd_deck_set_slide_size_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.preset = {};
        return own(r.preset);
    }
    bool own(openxml_cmd_deck_set_slide_hidden_t& r) noexcept {
        return own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_set_slide_background_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.kind = {};
        if (!(bits & (UINT64_C(1) << 1))) r.start = {};
        if (!(bits & (UINT64_C(1) << 2))) r.end = {};
        return own(r.slide_locator) && own(r.kind) && own(r.start) && own(r.end);
    }
    bool own_bounds(const openxml_bounds_t*& ptr) noexcept {
        if (!ptr) return true;
        auto cloned = copy_extensible(ptr);
        if (!cloned) return false;
        ptr = cloned;
        return true;
    }
    bool own(openxml_cmd_deck_set_placeholder_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.text = {};
        if (!(bits & (UINT64_C(1) << 1))) r.paragraphs = nullptr;
        return own(r.slide_locator) && own(r.placeholder_locator) && own(r.text) && own_tree(r.paragraphs);
    }
    bool own(openxml_cmd_deck_set_shape_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.text = {};
        if (!(bits & (UINT64_C(1) << 2))) r.paragraphs = nullptr;
        if (!(bits & (UINT64_C(1) << 3))) r.runs = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.font = {};
        if (!(bits & (UINT64_C(1) << 5))) r.east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 6))) r.complex_script_font = {};
        if (!(bits & (UINT64_C(1) << 7))) r.underline = {};
        if (!(bits & (UINT64_C(1) << 8))) r.alignment = {};
        if (!(bits & (UINT64_C(1) << 9))) r.vertical_alignment = {};
        if (!(bits & (UINT64_C(1) << 10))) r.word_wrap = {};
        if (!(bits & (UINT64_C(1) << 11))) r.auto_fit = {};
        if (!(bits & (UINT64_C(1) << 12))) r.insets = nullptr;
        if (!(bits & (UINT64_C(1) << 13))) r.bullet = nullptr;
        if (!(bits & (UINT64_C(1) << 14))) r.text_body = nullptr;
        if (!(bits & (UINT64_C(1) << 15))) r.body_pr = nullptr;
        if (!(bits & (UINT64_C(1) << 16))) r.style = nullptr;
        return own(r.shape_locator) && own(r.slide_locator) && own(r.text) &&
               own_tree(r.paragraphs) && own_tree(r.runs) && own(r.font) && own(r.east_asia_font) &&
               own(r.complex_script_font) && own(r.underline) && own(r.alignment) &&
               own(r.vertical_alignment) && own(r.word_wrap) && own(r.auto_fit) &&
               own_tree(r.insets) && own_tree(r.bullet) && own_tree(r.text_body) &&
               own_tree(r.body_pr) && own_tree(r.style);
    }
    bool own(openxml_cmd_deck_replace_text_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.shape_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.slide_locator = {};
        return own(r.old) && own(r.replacement) && own(r.shape_locator) && own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_add_text_box_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 1))) r.name = {};
        if (!(bits & (UINT64_C(1) << 2))) r.text = {};
        if (!(bits & (UINT64_C(1) << 3))) r.paragraphs = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.runs = nullptr;
        if (!(bits & (UINT64_C(1) << 5))) r.font = {};
        if (!(bits & (UINT64_C(1) << 6))) r.east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 7))) r.complex_script_font = {};
        if (!(bits & (UINT64_C(1) << 8))) r.underline = {};
        if (!(bits & (UINT64_C(1) << 9))) r.alignment = {};
        if (!(bits & (UINT64_C(1) << 10))) r.vertical_alignment = {};
        if (!(bits & (UINT64_C(1) << 11))) r.word_wrap = {};
        if (!(bits & (UINT64_C(1) << 12))) r.auto_fit = {};
        if (!(bits & (UINT64_C(1) << 13))) r.insets = nullptr;
        if (!(bits & (UINT64_C(1) << 14))) r.bullet = nullptr;
        if (!(bits & (UINT64_C(1) << 15))) r.shadow = nullptr;
        if (!(bits & (UINT64_C(1) << 16))) r.text_body = nullptr;
        if (!(bits & (UINT64_C(1) << 17))) r.body_pr = nullptr;
        if (!(bits & (UINT64_C(1) << 18))) r.style = nullptr;
        return own(r.slide_locator) && own_bounds(r.bounds) && own(r.name) && own(r.text) &&
               own_tree(r.paragraphs) && own_tree(r.runs) && own(r.font) && own(r.east_asia_font) &&
               own(r.complex_script_font) && own(r.underline) && own(r.alignment) &&
               own(r.vertical_alignment) && own(r.word_wrap) && own(r.auto_fit) &&
               own_tree(r.insets) && own_tree(r.bullet) && own_tree(r.shadow) &&
               own_tree(r.text_body) && own_tree(r.body_pr) && own_tree(r.style);
    }
    bool own(openxml_cmd_deck_fill_template_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.data = nullptr;
        if (!(bits & (UINT64_C(1) << 1))) r.slides = nullptr;
        return own_tree(r.data) && own_tree(r.slides);
    }
    bool own(openxml_cmd_deck_bind_slide_data_t& r) noexcept {
        return own_tree(r.slides);
    }
    bool own(openxml_cmd_deck_set_list_style_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.paragraph_indices = nullptr;
        return own(r.shape_locator) && own_tree(r.bullet) && own_tree(r.paragraph_indices);
    }
    bool own(openxml_cmd_deck_add_shape_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.preset = {};
        if (!(bits & (UINT64_C(1) << 1))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 2))) r.name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.fill = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.line = nullptr;
        if (!(bits & (UINT64_C(1) << 5))) r.text = {};
        if (!(bits & (UINT64_C(1) << 6))) r.paragraphs = nullptr;
        if (!(bits & (UINT64_C(1) << 7))) r.runs = nullptr;
        if (!(bits & (UINT64_C(1) << 8))) r.font = {};
        if (!(bits & (UINT64_C(1) << 9))) r.east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 10))) r.complex_script_font = {};
        if (!(bits & (UINT64_C(1) << 11))) r.underline = {};
        if (!(bits & (UINT64_C(1) << 12))) r.alignment = {};
        if (!(bits & (UINT64_C(1) << 13))) r.vertical_alignment = {};
        if (!(bits & (UINT64_C(1) << 14))) r.word_wrap = {};
        if (!(bits & (UINT64_C(1) << 15))) r.auto_fit = {};
        if (!(bits & (UINT64_C(1) << 16))) r.insets = nullptr;
        if (!(bits & (UINT64_C(1) << 17))) r.bullet = nullptr;
        if (!(bits & (UINT64_C(1) << 18))) r.shadow = nullptr;
        if (!(bits & (UINT64_C(1) << 19))) r.text_body = nullptr;
        if (!(bits & (UINT64_C(1) << 20))) r.body_pr = nullptr;
        if (!(bits & (UINT64_C(1) << 21))) r.style = nullptr;
        return own(r.slide_locator) && own(r.preset) && own_bounds(r.bounds) && own(r.name) &&
               own_tree(r.fill) && own_tree(r.line) && own(r.text) &&
               own_tree(r.paragraphs) && own_tree(r.runs) && own(r.font) && own(r.east_asia_font) &&
               own(r.complex_script_font) && own(r.underline) && own(r.alignment) &&
               own(r.vertical_alignment) && own(r.word_wrap) && own(r.auto_fit) &&
               own_tree(r.insets) && own_tree(r.bullet) && own_tree(r.shadow) &&
               own_tree(r.text_body) && own_tree(r.body_pr) && own_tree(r.style);
    }
    bool own(openxml_cmd_deck_set_shape_fill_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.fill = nullptr;
        return own(r.shape_locator) && own_tree(r.fill);
    }
    bool own(openxml_cmd_deck_set_shape_shadow_t& r) noexcept {
        return own(r.shape_locator) && own_tree(r.shadow);
    }
    bool own(openxml_cmd_deck_set_shape_geometry_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.bounds = nullptr;
        return own(r.shape_locator) && own_bounds(r.bounds);
    }
    bool own(openxml_cmd_deck_delete_shape_t& r) noexcept {
        return own(r.shape_locator);
    }
    bool own(openxml_cmd_deck_group_shapes_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.name = {};
        return own(r.slide_locator) && slice<openxml_str_t>(r.shapes) && own(r.name);
    }
    bool own(openxml_cmd_deck_ungroup_shape_t& r) noexcept {
        return own(r.slide_locator) && own(r.shape_locator);
    }
    bool own(openxml_cmd_deck_add_connector_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.preset = {};
        if (!(bits & (UINT64_C(1) << 1))) r.name = {};
        if (!(bits & (UINT64_C(1) << 2))) r.line = nullptr;
        if (!(bits & (UINT64_C(1) << 3))) r.start_arrow = {};
        if (!(bits & (UINT64_C(1) << 4))) r.end_arrow = {};
        return own(r.slide_locator) && own(r.preset) && own(r.name) &&
               own_tree(r.start) && own_tree(r.end) && own_tree(r.line) &&
               own(r.start_arrow) && own(r.end_arrow);
    }
    bool own(openxml_cmd_deck_bind_connector_t& r) noexcept {
        return own(r.slide_locator) && own_tree(r.start) && own_tree(r.end);
    }
    bool own(openxml_cmd_deck_align_shapes_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.reference = {};
        return own(r.slide_locator) && slice<openxml_str_t>(r.shapes) && own(r.kind) && own(r.reference);
    }
    bool own(openxml_cmd_deck_set_shape_hyperlink_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.url = {};
        if (!(bits & (UINT64_C(1) << 2))) r.tooltip = {};
        return own(r.shape_locator) && own(r.slide_locator) && own(r.kind) && own(r.url) && own(r.tooltip);
    }
    bool own(openxml_cmd_deck_set_shape_zorder_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        return own(r.shape_locator) && own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_set_shape_metadata_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.alt_text = {};
        if (!(bits & (UINT64_C(1) << 2))) r.title = {};
        return own(r.shape_locator) && own(r.slide_locator) && own(r.alt_text) && own(r.title);
    }
    bool own(openxml_cmd_deck_add_table_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 1))) r.style = {};
        return own(r.slide_locator) && own_bounds(r.bounds) && own_tree(r.data) && own(r.style);
    }
    bool own(openxml_cmd_deck_update_table_cells_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.data = nullptr;
        if (!(bits & (UINT64_C(1) << 1))) r.col_widths_emu = {};
        if (!(bits & (UINT64_C(1) << 2))) r.row_heights_emu = {};
        if (!(bits & (UINT64_C(1) << 3))) r.cell_styles = nullptr;
        return own(r.shape_locator) && own_tree(r.data) && slice<int64_t>(r.col_widths_emu) &&
               slice<int64_t>(r.row_heights_emu) && own_tree(r.cell_styles);
    }
    bool own(openxml_cmd_deck_merge_table_cells_t& r) noexcept {
        return own(r.shape_locator);
    }
    bool own(openxml_cmd_deck_insert_table_rows_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 2))) r.merge_policy = {};
        return own(r.shape_locator) && own(r.slide_locator) && own_tree(r.rows) && own(r.merge_policy);
    }
    bool own(openxml_cmd_deck_delete_table_rows_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.merge_policy = {};
        return own(r.shape_locator) && own(r.slide_locator) && own(r.merge_policy);
    }
    bool own(openxml_cmd_deck_insert_table_columns_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        if (!(bits & (UINT64_C(1) << 2))) r.values = nullptr;
        return own(r.shape_locator) && own(r.slide_locator) && own_tree(r.values);
    }
    bool own(openxml_cmd_deck_delete_table_columns_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        return own(r.shape_locator) && own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_add_image_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.fallback_source_resource = {};
        if (!(bits & (UINT64_C(1) << 1))) r.svg_source_resource = {};
        if (!(bits & (UINT64_C(1) << 2))) r.name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.alt_text = {};
        return own(r.slide_locator) && own(r.source_resource) && own(r.fallback_source_resource) &&
               own(r.svg_source_resource) && own_bounds(r.bounds) && own(r.name) && own(r.alt_text);
    }
    bool own(openxml_cmd_deck_replace_image_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.fit = {};
        return own(r.shape_locator) && own(r.source_resource) && own(r.fit);
    }
    bool own(openxml_cmd_deck_set_image_crop_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.slide_locator = {};
        return own(r.shape_locator) && own(r.slide_locator);
    }
    bool own(openxml_cmd_deck_add_ole_object_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.data = {};
        if (!(bits & (UINT64_C(1) << 1))) r.path = {};
        if (!(bits & (UINT64_C(1) << 2))) r.name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.prog_id = {};
        if (!(bits & (UINT64_C(1) << 4))) r.extension = {};
        if (!(bits & (UINT64_C(1) << 5))) r.content_type = {};
        if (!(bits & (UINT64_C(1) << 6))) r.bounds = nullptr;
        if (!(bits & (UINT64_C(1) << 7))) r.icon_source = nullptr;
        return own(r.slide_locator) && slice<uint8_t>(r.data) && own(r.path) && own(r.name) &&
               own(r.prog_id) && own(r.extension) && own(r.content_type) && own_bounds(r.bounds) &&
               own_tree(r.icon_source);
    }
    bool own(openxml_cmd_deck_add_chart_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.title = {};
        if (!(bits & (UINT64_C(1) << 1))) r.legend = nullptr;
        if (!(bits & (UINT64_C(1) << 2))) r.data_labels = nullptr;
        if (!(bits & (UINT64_C(1) << 3))) r.value_axis = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.category_axis = nullptr;
        return own(r.slide_locator) && own_bounds(r.bounds) && own(r.chart_type) &&
               slice<openxml_str_t>(r.categories) && own_tree(r.series) && own(r.title) &&
               own_tree(r.legend) && own_tree(r.data_labels) && own_tree(r.value_axis) && own_tree(r.category_axis);
    }
    bool own(openxml_cmd_deck_update_chart_data_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.categories = {};
        if (!(bits & (UINT64_C(1) << 1))) r.series = nullptr;
        if (!(bits & (UINT64_C(1) << 2))) r.title = {};
        if (!(bits & (UINT64_C(1) << 3))) r.legend = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.data_labels = nullptr;
        if (!(bits & (UINT64_C(1) << 5))) r.value_axis = nullptr;
        if (!(bits & (UINT64_C(1) << 6))) r.category_axis = nullptr;
        return own(r.shape_locator) && slice<openxml_str_t>(r.categories) && own_tree(r.series) &&
               own(r.title) && own_tree(r.legend) && own_tree(r.data_labels) &&
               own_tree(r.value_axis) && own_tree(r.category_axis);
    }
    bool own(openxml_cmd_deck_edit_smart_art_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.shape_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.node_id = {};
        if (!(bits & (UINT64_C(1) << 2))) r.parent_id = {};
        if (!(bits & (UINT64_C(1) << 3))) r.text = {};
        if (!(bits & (UINT64_C(1) << 4))) r.fill_hex = {};
        if (!(bits & (UINT64_C(1) << 5))) r.line_hex = {};
        if (!(bits & (UINT64_C(1) << 6))) r.text_hex = {};
        if (!(bits & (UINT64_C(1) << 7))) r.layout_kind = {};
        if (!(bits & (UINT64_C(1) << 8))) r.bounds = nullptr;
        return own(r.slide_locator) && own(r.shape_locator) && own(r.node_id) &&
               own(r.parent_id) && own(r.text) && own(r.fill_hex) &&
               own(r.line_hex) && own(r.text_hex) && own(r.layout_kind) &&
               own_bounds(r.bounds);
    }
    bool own(openxml_cmd_deck_add_av_media_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.data = {};
        if (!(bits & (UINT64_C(1) << 1))) r.path = {};
        if (!(bits & (UINT64_C(1) << 2))) r.poster_source_resource = {};
        if (!(bits & (UINT64_C(1) << 3))) r.extension = {};
        if (!(bits & (UINT64_C(1) << 4))) r.content_type = {};
        if (!(bits & (UINT64_C(1) << 5))) r.name = {};
        if (!(bits & (UINT64_C(1) << 6))) r.alt_text = {};
        if (!(bits & (UINT64_C(1) << 7))) r.bounds = nullptr;
        return own(r.slide_locator) && slice<uint8_t>(r.data) && own(r.path) &&
               own(r.poster_source_resource) && own(r.extension) && own(r.content_type) &&
               own(r.name) && own(r.alt_text) && own_bounds(r.bounds);
    }
    bool own(openxml_cmd_deck_remove_animation_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.shape_locator = {};
        return own(r.slide_locator) && own(r.shape_locator);
    }
    bool own(openxml_cmd_deck_manage_slide_notes_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.text = {};
        return own(r.slide_locator) && own(r.text);
    }
    bool own(openxml_cmd_deck_set_transition_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.speed = {};
        if (!(bits & (UINT64_C(1) << 1))) r.direction = {};
        return own(r.slide_locator) && own(r.kind) && own(r.speed) && own(r.direction);
    }
    bool own(openxml_cmd_deck_add_animation_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.category = {};
        if (!(bits & (UINT64_C(1) << 1))) r.effect = {};
        if (!(bits & (UINT64_C(1) << 2))) r.trigger = {};
        return own(r.slide_locator) && own(r.shape_locator) && own(r.category) && own(r.effect) && own(r.trigger);
    }
    bool own(openxml_cmd_deck_manage_comments_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.text = {};
        if (!(bits & (UINT64_C(1) << 1))) r.author = {};
        if (!(bits & (UINT64_C(1) << 2))) r.initials = {};
        if (!(bits & (UINT64_C(1) << 3))) r.timestamp_utc = {};
        if (!(bits & (UINT64_C(1) << 4))) r.parent_comment_id = {};
        if (!(bits & (UINT64_C(1) << 5))) r.comment_id = {};
        return own(r.slide_locator) && own(r.text) && own(r.author) && own(r.initials) &&
               own(r.timestamp_utc) && own(r.parent_comment_id) && own(r.comment_id);
    }
    bool own(openxml_cmd_deck_set_theme_colors_fonts_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.master_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.theme_locator = {};
        if (!(bits & (UINT64_C(1) << 2))) r.theme_name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.colors = nullptr;
        if (!(bits & (UINT64_C(1) << 4))) r.major_latin_font = {};
        if (!(bits & (UINT64_C(1) << 5))) r.major_east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 6))) r.major_complex_script_font = {};
        if (!(bits & (UINT64_C(1) << 7))) r.minor_latin_font = {};
        if (!(bits & (UINT64_C(1) << 8))) r.minor_east_asia_font = {};
        if (!(bits & (UINT64_C(1) << 9))) r.minor_complex_script_font = {};
        return own(r.master_locator) && own(r.theme_locator) && own(r.theme_name) && own_tree(r.colors) &&
               own(r.major_latin_font) && own(r.major_east_asia_font) && own(r.major_complex_script_font) &&
               own(r.minor_latin_font) && own(r.minor_east_asia_font) && own(r.minor_complex_script_font);
    }
    bool own(openxml_cmd_deck_edit_master_layout_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.master_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.layout_locator = {};
        if (!(bits & (UINT64_C(1) << 2))) r.name = {};
        if (!(bits & (UINT64_C(1) << 3))) r.background_kind = {};
        if (!(bits & (UINT64_C(1) << 4))) r.background_start = {};
        if (!(bits & (UINT64_C(1) << 5))) r.background_end = {};
        if (!(bits & (UINT64_C(1) << 11))) r.text_styles = nullptr;
        return own(r.master_locator) && own(r.layout_locator) && own(r.name) &&
               own(r.background_kind) && own(r.background_start) && own(r.background_end) &&
               own_tree(r.text_styles);
    }
    bool own(openxml_cmd_deck_clone_layout_t& r) noexcept {
        const auto bits = r.present_bits[0];
        if (!(bits & (UINT64_C(1) << 0))) r.target_master_locator = {};
        if (!(bits & (UINT64_C(1) << 1))) r.type_attr = {};
        return own(r.source_layout_locator) && own(r.name) &&
               own(r.target_master_locator) && own(r.type_attr);
    }
};

template<class T>
bool RecordedCommand::capture(unsigned id, const T& source) noexcept {
    op = id;
    Copier copier{memory_, head_, budget_};
    auto r = copier.copy(&source);
    request = r;
    return r && copier.own(*r);
}

// Instantiate only the request types dispatched in this domain configuration.
template bool RecordedCommand::capture(unsigned, const openxml_cmd_package_set_core_properties_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_package_remove_personal_info_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_package_remove_comments_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_package_write_part_xml_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_package_add_image_resource_t&) noexcept;
#if OPENXML_ENABLE_WORD
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_insert_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_insert_omml_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_paragraph_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_heading_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_set_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_replace_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_format_text_range_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_apply_style_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_image_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_drawing_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_chart_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_equation_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_ole_object_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_insert_drawing_tree_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_format_drawing_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_list_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_content_control_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_fill_content_control_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_fill_template_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_mail_merge_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_manage_custom_xml_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_comment_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_manage_comments_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_set_track_revisions_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_manage_revisions_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_protect_document_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_document_task_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_update_document_task_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_markdown_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_manage_hyperlinks_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_delete_block_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_move_block_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_replace_bookmark_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_set_custom_property_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_merge_documents_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_set_header_footer_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_configure_section_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_page_break_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_watermark_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_split_paragraph_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_replace_textbox_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_update_table_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_insert_table_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_delete_table_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_delete_table_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_merge_table_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_split_table_cell_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_define_style_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_set_paragraph_numbering_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_move_field_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_update_field_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_toc_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_footnote_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_add_caption_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_word_manage_notes_t&) noexcept;
#endif
#if OPENXML_ENABLE_SHEET
template bool RecordedCommand::capture(unsigned, const openxml_sheet_matrix_write_req_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_append_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_clear_range_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_copy_range_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_merge_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_unmerge_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_move_range_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_hyperlink_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_fill_template_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_replace_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_stream_write_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_style_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_number_format_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_rename_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_delete_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_sheet_properties_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_workbook_view_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_move_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_copy_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_insert_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_delete_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_row_col_state_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_insert_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_delete_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_dimensions_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_freeze_panes_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_formula_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_fill_formula_down_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_calculate_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_manage_defined_names_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_resize_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_rename_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_bind_table_data_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_set_autofilter_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_sort_range_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_data_validation_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_conditional_format_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_protect_sheet_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_configure_print_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_manage_notes_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_manage_threaded_comments_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_chart_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_update_chart_data_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_image_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_add_pivot_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_sheet_refresh_pivot_t&) noexcept;
#endif
#if OPENXML_ENABLE_DECK
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_slide_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_duplicate_slide_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_delete_slide_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_move_slide_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_import_slide_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_slide_size_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_slide_hidden_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_slide_background_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_placeholder_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_replace_text_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_text_box_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_fill_template_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_bind_slide_data_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_list_style_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_shape_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_fill_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_shadow_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_geometry_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_delete_shape_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_group_shapes_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_ungroup_shape_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_connector_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_bind_connector_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_align_shapes_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_hyperlink_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_zorder_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_shape_metadata_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_table_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_update_table_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_merge_table_cells_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_insert_table_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_delete_table_rows_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_insert_table_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_delete_table_columns_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_image_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_replace_image_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_image_crop_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_ole_object_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_chart_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_update_chart_data_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_edit_smart_art_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_av_media_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_remove_animation_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_manage_slide_notes_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_transition_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_add_animation_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_manage_comments_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_set_theme_colors_fonts_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_edit_master_layout_t&) noexcept;
template bool RecordedCommand::capture(unsigned, const openxml_cmd_deck_clone_layout_t&) noexcept;
#endif
} // namespace ox::abi
