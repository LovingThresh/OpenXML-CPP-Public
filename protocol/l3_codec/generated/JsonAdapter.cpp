#include "../Json.hpp"
namespace openxml::protocol {
static bool decode(const Value& obj, openxml_bounds_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("left_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.left_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("top_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.top_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("width_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.width_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("height_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.height_emu, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_omml_node_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    if (auto x = obj.Find("kind")) {
        if (!symbol(*x, value.kind, {"ROOT", "RUN", "FRAC", "RAD", "SUP", "SUB", "MATRIX", "DELIMITER", "NARY", "SUB_SUP", "LIM_LOW", "LIM_UPP", "GROUP"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("role")) {
        if (!symbol(*x, value.role, {"NONE", "BODY", "NUM", "DEN", "RAD_E", "BASE", "SUP", "SUB", "DEG", "LIM"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("parent_idx")) {
        if (!decode(*x, value.parent_idx, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("first_child_idx")) {
        if (!decode(*x, value.first_child_idx, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("next_sibling_idx")) {
        if (!decode(*x, value.next_sibling_idx, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text_offset")) {
        if (!decode(*x, value.text_offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_len")) {
        if (!decode(*x, value.text_len, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("props_idx")) {
        if (!decode(*x, value.props_idx, storage)) return false;
        ++count;
    } else value.props_idx = UINT32_MAX;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_omml_props_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("begin_char_utf32")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.begin_char_utf32, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end_char_utf32")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.end_char_utf32, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("matrix_rows")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.matrix_rows, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("matrix_cols")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.matrix_cols, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("frac_type")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!symbol(*x, value.frac_type, {"BAR", "SKEWED", "LINEAR", "NO_BAR"})) return false;
        ++count;
    }
    if (auto x = obj.Find("delim_grow")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.delim_grow)) return false;
        ++count;
    }
    if (auto x = obj.Find("rad_hide_deg")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.rad_hide_deg)) return false;
        ++count;
    }
    if (auto x = obj.Find("script_style")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!symbol(*x, value.script_style, {"NORMAL", "BOLD", "ITALIC", "BOLD_ITALIC"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_omml_tree_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("nodes")) {
        if (!array<openxml_omml_node_t>(*x, value.nodes, storage, [](const Value& item, openxml_omml_node_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("utf8_pool")) {
        if (!decode(*x, value.utf8_pool, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("props_pool")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!array<openxml_omml_props_t>(*x, value.props_pool, storage, [](const Value& item, openxml_omml_props_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("max_depth_limit")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.max_depth_limit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("display_mode")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!symbol(*x, value.display_mode, {"INLINE", "DISPLAY"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cell_value_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    if (auto x = obj.Find("number_val")) {
        if (!decode(*x, value.number_val, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_or_formula")) {
        if (!decode(*x, value.text_or_formula, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style_xf_id")) {
        if (!decode(*x, value.style_xf_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("kind")) {
        if (!symbol(*x, value.kind, {"BLANK", "NUMBER", "TEXT", "BOOL", "FORMULA", "ERROR"})) return false;
        ++count;
    }
    if (auto x = obj.Find("bool_val")) {
        if (!decode(*x, value.bool_val, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("error_code")) {
        if (!symbol(*x, value.error_code, {"NONE", "NULL_VALUE", "DIV_ZERO", "VALUE", "REF", "NAME", "NUM", "NA"})) return false;
        ++count;
    }
    if (auto x = obj.Find("apply_style_xf")) {
        if (!tribool(*x, value.apply_style_xf)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode_stream(JsonCursor& cur, openxml_cell_value_t& value, Storage& storage) {
    uint64_t seen[1]{};
    const bool ok = cur.read_object(storage, [&](std::string_view key) -> bool {
        switch (key.size()) {
        case 4:
            if (key == "kind") {
                if (seen[0] & UINT64_C(8)) return false;
                seen[0] |= UINT64_C(8);
                return cur.read_symbol(value.kind, storage, {"BLANK", "NUMBER", "TEXT", "BOOL", "FORMULA", "ERROR"});
            }
            return false;
        case 8:
            if (key == "bool_val") {
                if (seen[0] & UINT64_C(16)) return false;
                seen[0] |= UINT64_C(16);
                return cur.read_int(value.bool_val);
            }
            return false;
        case 10:
            if (key == "number_val") {
                if (seen[0] & UINT64_C(1)) return false;
                seen[0] |= UINT64_C(1);
                return cur.read_double(value.number_val);
            }
            else if (key == "error_code") {
                if (seen[0] & UINT64_C(32)) return false;
                seen[0] |= UINT64_C(32);
                return cur.read_symbol(value.error_code, storage, {"NONE", "NULL_VALUE", "DIV_ZERO", "VALUE", "REF", "NAME", "NUM", "NA"});
            }
            return false;
        case 11:
            if (key == "style_xf_id") {
                if (seen[0] & UINT64_C(4)) return false;
                seen[0] |= UINT64_C(4);
                return cur.read_int(value.style_xf_id);
            }
            return false;
        case 14:
            if (key == "apply_style_xf") {
                if (seen[0] & UINT64_C(64)) return false;
                seen[0] |= UINT64_C(64);
                return cur.read_tribool(value.apply_style_xf);
            }
            return false;
        case 15:
            if (key == "text_or_formula") {
                if (seen[0] & UINT64_C(2)) return false;
                seen[0] |= UINT64_C(2);
                return cur.read_str(value.text_or_formula, storage);
            }
            return false;
        default: return false;
        }
    });
    if (!ok) return false;
    return true;
}
static bool decode(const Value& obj, openxml_cmd_word_insert_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_locator")) {
        if (!decode(*x, value.table_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("col_widths_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!array<int64_t>(*x, value.col_widths_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("initial_cell_texts")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.initial_cell_texts, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("default_width_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.default_width_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insert_at_col0")) {
        if (!decode(*x, value.insert_at_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("col_count")) {
        if (!decode(*x, value.col_count, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("copy_adjacent_style")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.copy_adjacent_style)) return false;
        ++count;
    }
    if (auto x = obj.Find("adjust_table_grid")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.adjust_table_grid)) return false;
        ++count;
    }
    if (auto x = obj.Find("merge_conflict_policy")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!symbol(*x, value.merge_conflict_policy, {"REJECT", "EXPAND", "SPLIT"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode_stream(JsonCursor& cur, openxml_cmd_word_insert_columns_t& value, Storage& storage) {
    value.hdr.struct_size = sizeof(value);
    uint64_t seen[1]{};
    const bool ok = cur.read_object(storage, [&](std::string_view key) -> bool {
        switch (key.size()) {
        case 9:
            if (key == "col_count") {
                if (seen[0] & UINT64_C(32)) return false;
                seen[0] |= UINT64_C(32);
                return cur.read_int(value.col_count);
            }
            return false;
        case 13:
            if (key == "table_locator") {
                if (seen[0] & UINT64_C(1)) return false;
                seen[0] |= UINT64_C(1);
                return cur.read_str(value.table_locator, storage);
            }
            return false;
        case 14:
            if (key == "col_widths_emu") {
                if (seen[0] & UINT64_C(2)) return false;
                seen[0] |= UINT64_C(2);
                value.present_bits[0] |= UINT64_C(1) << 0;
                return cur.read_array<int64_t>(value.col_widths_emu, storage, [](JsonCursor& c, int64_t& out, [[maybe_unused]] Storage& s) { return c.read_int(out); }, 16);
            }
            else if (key == "insert_at_col0") {
                if (seen[0] & UINT64_C(16)) return false;
                seen[0] |= UINT64_C(16);
                return cur.read_int(value.insert_at_col0);
            }
            return false;
        case 17:
            if (key == "default_width_emu") {
                if (seen[0] & UINT64_C(8)) return false;
                seen[0] |= UINT64_C(8);
                value.present_bits[0] |= UINT64_C(1) << 2;
                return cur.read_int(value.default_width_emu);
            }
            else if (key == "adjust_table_grid") {
                if (seen[0] & UINT64_C(128)) return false;
                seen[0] |= UINT64_C(128);
                value.present_bits[0] |= UINT64_C(1) << 4;
                return cur.read_tribool(value.adjust_table_grid);
            }
            return false;
        case 18:
            if (key == "initial_cell_texts") {
                if (seen[0] & UINT64_C(4)) return false;
                seen[0] |= UINT64_C(4);
                value.present_bits[0] |= UINT64_C(1) << 1;
                return cur.read_array<openxml_str_t>(value.initial_cell_texts, storage, [](JsonCursor& c, openxml_str_t& out, [[maybe_unused]] Storage& s) { return c.read_str(out, s); }, 16);
            }
            return false;
        case 19:
            if (key == "copy_adjacent_style") {
                if (seen[0] & UINT64_C(64)) return false;
                seen[0] |= UINT64_C(64);
                value.present_bits[0] |= UINT64_C(1) << 3;
                return cur.read_tribool(value.copy_adjacent_style);
            }
            return false;
        case 21:
            if (key == "merge_conflict_policy") {
                if (seen[0] & UINT64_C(256)) return false;
                seen[0] |= UINT64_C(256);
                value.present_bits[0] |= UINT64_C(1) << 5;
                return cur.read_symbol(value.merge_conflict_policy, storage, {"REJECT", "EXPAND", "SPLIT"});
            }
            return false;
        default: return false;
        }
    });
    if (!ok) return false;
    return (seen[0] & UINT64_C(49)) == UINT64_C(49);
}
static bool decode(const Value& obj, openxml_cmd_word_insert_omml_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("anchor_locator")) {
        if (!decode(*x, value.anchor_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("tree")) {
        auto p = storage.make<openxml_omml_tree_t>(1);
        value.tree = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("insert_position")) {
        if (!symbol(*x, value.insert_position, {"BEFORE", "AFTER", "AT_OFFSET"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("char_offset_utf8")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.char_offset_utf8, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_sheet_matrix_write_req_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet_locator")) {
        if (!decode(*x, value.sheet_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("cells")) {
        if (!array<openxml_cell_value_t>(*x, value.cells, storage, [](const Value& item, openxml_cell_value_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_row0")) {
        if (!decode(*x, value.start_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_col0")) {
        if (!decode(*x, value.start_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("row_count")) {
        if (!decode(*x, value.row_count, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("col_count")) {
        if (!decode(*x, value.col_count, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("exec_mode")) {
        if (!symbol(*x, value.exec_mode, {"ATOMIC", "INCREMENTAL", "DRY_RUN"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("calc_trigger")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!symbol(*x, value.calc_trigger, {"INHERIT", "MANUAL", "AUTO"})) return false;
        ++count;
    }
    if (auto x = obj.Find("preserve_existing_style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.preserve_existing_style)) return false;
        ++count;
    }
    if (auto x = obj.Find("clear_spill_blockers")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.clear_spill_blockers)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode_stream(JsonCursor& cur, openxml_sheet_matrix_write_req_t& value, Storage& storage) {
    value.hdr.struct_size = sizeof(value);
    uint64_t seen[1]{};
    const bool ok = cur.read_object(storage, [&](std::string_view key) -> bool {
        switch (key.size()) {
        case 5:
            if (key == "cells") {
                if (seen[0] & UINT64_C(2)) return false;
                seen[0] |= UINT64_C(2);
                return cur.read_array<openxml_cell_value_t>(value.cells, storage, [](JsonCursor& c, openxml_cell_value_t& out, [[maybe_unused]] Storage& s) { return decode_stream(c, out, s); }, (value.row_count && value.col_count) ? static_cast<size_t>(std::min<uint64_t>(uint64_t(value.row_count) * value.col_count, std::min<size_t>(cur.remaining() / 3u + 1u, 1000000u))) : std::min<size_t>(cur.remaining() / 32u + 8u, 65536u));
            }
            return false;
        case 9:
            if (key == "row_count") {
                if (seen[0] & UINT64_C(16)) return false;
                seen[0] |= UINT64_C(16);
                return cur.read_int(value.row_count);
            }
            else if (key == "col_count") {
                if (seen[0] & UINT64_C(32)) return false;
                seen[0] |= UINT64_C(32);
                return cur.read_int(value.col_count);
            }
            else if (key == "exec_mode") {
                if (seen[0] & UINT64_C(64)) return false;
                seen[0] |= UINT64_C(64);
                return cur.read_symbol(value.exec_mode, storage, {"ATOMIC", "INCREMENTAL", "DRY_RUN"});
            }
            return false;
        case 10:
            if (key == "start_row0") {
                if (seen[0] & UINT64_C(4)) return false;
                seen[0] |= UINT64_C(4);
                return cur.read_int(value.start_row0);
            }
            else if (key == "start_col0") {
                if (seen[0] & UINT64_C(8)) return false;
                seen[0] |= UINT64_C(8);
                return cur.read_int(value.start_col0);
            }
            return false;
        case 12:
            if (key == "calc_trigger") {
                if (seen[0] & UINT64_C(128)) return false;
                seen[0] |= UINT64_C(128);
                value.present_bits[0] |= UINT64_C(1) << 0;
                return cur.read_symbol(value.calc_trigger, storage, {"INHERIT", "MANUAL", "AUTO"});
            }
            return false;
        case 13:
            if (key == "sheet_locator") {
                if (seen[0] & UINT64_C(1)) return false;
                seen[0] |= UINT64_C(1);
                return cur.read_str(value.sheet_locator, storage);
            }
            return false;
        case 20:
            if (key == "clear_spill_blockers") {
                if (seen[0] & UINT64_C(512)) return false;
                seen[0] |= UINT64_C(512);
                value.present_bits[0] |= UINT64_C(1) << 2;
                return cur.read_tribool(value.clear_spill_blockers);
            }
            return false;
        case 23:
            if (key == "preserve_existing_style") {
                if (seen[0] & UINT64_C(256)) return false;
                seen[0] |= UINT64_C(256);
                value.present_bits[0] |= UINT64_C(1) << 1;
                return cur.read_tribool(value.preserve_existing_style);
            }
            return false;
        default: return false;
        }
    });
    if (!ok) return false;
    return (seen[0] & UINT64_C(127)) == UINT64_C(127);
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_style_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("target_locator")) {
        if (!decode(*x, value.target_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("include_chain")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!tribool(*x, value.include_chain)) return false;
        ++count;
    }
    if (auto x = obj.Find("resolve_theme_rgba")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.resolve_theme_rgba)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode_stream(JsonCursor& cur, openxml_cmd_word_inspect_style_t& value, Storage& storage) {
    value.hdr.struct_size = sizeof(value);
    uint64_t seen[1]{};
    const bool ok = cur.read_object(storage, [&](std::string_view key) -> bool {
        if (key == "target_locator") {
            if (seen[0] & UINT64_C(1)) return false;
            seen[0] |= UINT64_C(1);
            return cur.read_str(value.target_locator, storage);
        }
        else if (key == "include_chain") {
            if (seen[0] & UINT64_C(2)) return false;
            seen[0] |= UINT64_C(2);
            value.present_bits[0] |= UINT64_C(1) << 0;
            return cur.read_tribool(value.include_chain);
        }
        else if (key == "resolve_theme_rgba") {
            if (seen[0] & UINT64_C(4)) return false;
            seen[0] |= UINT64_C(4);
            value.present_bits[0] |= UINT64_C(1) << 1;
            return cur.read_tribool(value.resolve_theme_rgba);
        }
        return false;
    });
    if (!ok) return false;
    return (seen[0] & UINT64_C(1)) == UINT64_C(1);
}
static bool decode(const Value& obj, openxml_cmd_package_get_core_properties_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_set_core_properties_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("subject")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.subject, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("creator")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.creator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("keywords")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.keywords, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("description")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.description, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("category")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.category, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("revision")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.revision, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_remove_personal_info_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("anonymized_author")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.anonymized_author, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_remove_comments_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_copy_package_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("path")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("overwrite")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.overwrite)) return false;
        ++count;
    }
    if (auto x = obj.Find("output_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.output_memory)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_validate_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("scope")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.scope, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_errors")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.max_errors, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fail_on_error")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.fail_on_error)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_scan_placeholders_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("open_delimiter")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.open_delimiter, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("close_delimiter")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.close_delimiter, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_list_parts_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("prefix")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.prefix, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("content_type_contains")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.content_type_contains, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_read_part_xml_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("part_uri")) {
        if (!decode(*x, value.part_uri, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("max_bytes")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.max_bytes, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_write_part_xml_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("part_uri")) {
        if (!decode(*x, value.part_uri, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("xml")) {
        if (!decode(*x, value.xml, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("expected_sha256")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.expected_sha256, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_opc_metadata")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.allow_opc_metadata)) return false;
        ++count;
    }
    if (auto x = obj.Find("validate")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.validate)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_add_image_resource_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("data_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("mime_type")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.mime_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_paragraph_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraph_format")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraph_format = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("track_revisions")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.track_revisions)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_heading_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("level")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.level, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_set_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("prepend_runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.prepend_runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("append_runs")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.append_runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("track_revisions")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.track_revisions)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_replace_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("text_occurrence")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_occurrence = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("old")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.old, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("new")) {
        if (!decode(*x, value.replacement, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_count")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.expected_count, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_replacements")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.max_replacements, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("interpret_escapes")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.interpret_escapes)) return false;
        ++count;
    }
    if (auto x = obj.Find("track_revisions")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.track_revisions)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_format_text_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("text_occurrence")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_occurrence = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("format")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.format = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("paragraph_format")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraph_format = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("underline")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.underline, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("highlight")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.highlight, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("borders")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.borders, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("character_spacing_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!scaled(*x, value.character_spacing_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("num_id")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!decode(*x, value.num_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("ilvl")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!decode(*x, value.ilvl, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("strike")) {
        value.present_bits[0] |= UINT64_C(1) << 19;
        if (!tribool(*x, value.strike)) return false;
        ++count;
    }
    if (auto x = obj.Find("hidden")) {
        value.present_bits[0] |= UINT64_C(1) << 20;
        if (!tribool(*x, value.hidden)) return false;
        ++count;
    }
    if (auto x = obj.Find("page_break_before")) {
        value.present_bits[0] |= UINT64_C(1) << 21;
        if (!tribool(*x, value.page_break_before)) return false;
        ++count;
    }
    if (auto x = obj.Find("suppress_numbering")) {
        value.present_bits[0] |= UINT64_C(1) << 22;
        if (!tribool(*x, value.suppress_numbering)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_apply_style_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_ids")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.block_ids, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("clear_direct_formatting")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.clear_direct_formatting)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_list_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("items")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.items = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("number_format")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.number_format, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.start, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_markdown_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("markdown")) {
        if (!decode(*x, value.markdown, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("style_map")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.style_map = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("story")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.story, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("offset")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("limit")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.limit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"stories", "runs"})) return false;
        ++count;
    }
    if (auto x = obj.Find("include_inline_tokens")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.include_inline_tokens)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_manage_hyperlinks_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("url")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.url, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("new_anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.new_anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add_external", "add_internal", "list", "update_anchor"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_delete_block_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_ids")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.block_ids, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.range = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("track_revisions")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.track_revisions)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_move_block_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("anchor")) {
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_split_paragraph_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bookmark_split_policy")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.bookmark_split_policy, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("second_style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.second_style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("second_paragraph_format")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.second_paragraph_format = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("second_prepend_runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.second_prepend_runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("break_index")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.break_index, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_list_bookmarks_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("scope")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.scope, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_replace_bookmark_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text")) {
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("preserve_first_run_formatting")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.preserve_first_run_formatting)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_internal_bookmarks")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.allow_internal_bookmarks)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_inside_field")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.allow_inside_field)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_column_range")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.allow_column_range)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_duplicate_name")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.allow_duplicate_name)) return false;
        ++count;
    }
    if (auto x = obj.Find("keep_text")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.keep_text)) return false;
        ++count;
    }
    if (auto x = obj.Find("update_references")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.update_references)) return false;
        ++count;
    }
    if (auto x = obj.Find("new_name")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.new_name, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_set_custom_property_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("value")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"set", "get"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_merge_documents_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("source_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.source_data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.source_path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insert_page_break")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.insert_page_break)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_set_header_footer_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("header")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.header = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("footer")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.footer = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("section_index")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.section_index, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("different_first_page")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.different_first_page)) return false;
        ++count;
    }
    if (auto x = obj.Find("clear_existing")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.clear_existing)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_configure_section_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("break_type")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.break_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("page_size")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.page_size, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("orientation")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.orientation, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("margins")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.margins = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("page_borders")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.page_borders = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("width_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!scaled(*x, value.width_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("height_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!scaled(*x, value.height_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("columns")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.columns, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("page_number_start")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.page_number_start, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"get", "set_final", "add_break"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_page_break_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_watermark_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("opacity")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (x->AsDouble() < 0.0 || x->AsDouble() > 1.0) return false;
        if (!scaled(*x, value.opacity_pct100k, 100000)) return false;
        ++count;
    }
    if (auto x = obj.Find("width_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!scaled(*x, value.width_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("height_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!scaled(*x, value.height_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("diagonal")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.diagonal)) return false;
        ++count;
    }
    if (auto x = obj.Find("washout")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.washout)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_layout_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("section")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.section, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_headers_footers")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.include_headers_footers)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_theme")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.include_theme)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_define_style_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style_id")) {
        if (!decode(*x, value.style_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("based_on")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.based_on, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("next_style")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.next_style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("line_spacing")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.line_spacing, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("line_spacing_rule")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.line_spacing_rule, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tab_stops")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.tab_stops = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraph_format")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraph_format = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("borders")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!decode(*x, value.borders, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fill")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!decode(*x, value.fill, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("character_spacing_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        if (!scaled(*x, value.character_spacing_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("space_before_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        if (!scaled(*x, value.space_before_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("space_after_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 19;
        if (!scaled(*x, value.space_after_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("indent_left_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 20;
        if (!scaled(*x, value.indent_left_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("indent_right_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 21;
        if (!scaled(*x, value.indent_right_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("first_line_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 22;
        if (!scaled(*x, value.first_line_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("hanging_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 23;
        if (!scaled(*x, value.hanging_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("num_id")) {
        value.present_bits[0] |= UINT64_C(1) << 24;
        if (!decode(*x, value.num_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("ilvl")) {
        value.present_bits[0] |= UINT64_C(1) << 25;
        if (!decode(*x, value.ilvl, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 26;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 27;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("keep_next")) {
        value.present_bits[0] |= UINT64_C(1) << 28;
        if (!tribool(*x, value.keep_next)) return false;
        ++count;
    }
    if (auto x = obj.Find("keep_lines")) {
        value.present_bits[0] |= UINT64_C(1) << 29;
        if (!tribool(*x, value.keep_lines)) return false;
        ++count;
    }
    if (auto x = obj.Find("widow_control")) {
        value.present_bits[0] |= UINT64_C(1) << 30;
        if (!tribool(*x, value.widow_control)) return false;
        ++count;
    }
    if (auto x = obj.Find("page_break_before")) {
        value.present_bits[0] |= UINT64_C(1) << 31;
        if (!tribool(*x, value.page_break_before)) return false;
        ++count;
    }
    if (auto x = obj.Find("suppress_numbering")) {
        value.present_bits[0] |= UINT64_C(1) << 32;
        if (!tribool(*x, value.suppress_numbering)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_numbering_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("offset")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("limit")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.limit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_definitions")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.include_definitions)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.include_paragraphs)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_set_paragraph_numbering_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_ids")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.block_ids, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("num_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.num_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("ilvl")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.ilvl, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("restart_at")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.restart_at, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("suppress_numbering")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.suppress_numbering)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_list_fields_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("field_type")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.field_type, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_move_field_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("field_id")) {
        if (!decode(*x, value.field_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor_text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.anchor_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("occurrence")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.occurrence, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_update_field_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("field_id")) {
        if (!decode(*x, value.field_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("target_bookmark")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.target_bookmark, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("switches")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.switches, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("instruction")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.instruction, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("cached_text")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.cached_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("extract_trailing_text")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.extract_trailing_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("evaluate")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.evaluate)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_validate_references_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("check_stale_labels")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!tribool(*x, value.check_stale_labels)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_toc_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("title_text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.title_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title_style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.title_style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("before")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.before, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("after")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.after, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("min_level")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.min_level, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_level")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.max_level, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("hyperlinks")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.hyperlinks)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_page_numbers")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.show_page_numbers)) return false;
        ++count;
    }
    if (auto x = obj.Find("update_fields_on_open")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!tribool(*x, value.update_fields_on_open)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_footnote_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("body_text")) {
        if (!decode(*x, value.body_text, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text")) {
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_caption_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("description")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.description, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("cross_ref_target")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.cross_ref_target, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("cross_ref_prefix")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.cross_ref_prefix, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("chapter_number")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.chapter_number, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("chapter_numbered")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.chapter_numbered)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_notes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("note_id")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.note_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_separators")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.include_separators)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_manage_notes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("body_text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.body_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("block_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("note_id")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.note_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add", "update", "delete"})) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("data")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("col_widths_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!array<int64_t>(*x, value.col_widths_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return scaled(item, out, 12700); })) return false;
        ++count;
    }
    if (auto x = obj.Find("row_heights_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!array<int64_t>(*x, value.row_heights_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return scaled(item, out, 12700); })) return false;
        ++count;
    }
    if (auto x = obj.Find("row_height_rule")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.row_height_rule, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("borders")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.borders, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("rows")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.rows, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("columns")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.columns, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("table_width_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!scaled(*x, value.table_width_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("row_height_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!scaled(*x, value.row_height_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("header_row")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!tribool(*x, value.header_row)) return false;
        ++count;
    }
    if (auto x = obj.Find("repeat_header")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!tribool(*x, value.repeat_header)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_update_table_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("cells")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.cells = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("row_heights_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!array<int64_t>(*x, value.row_heights_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return scaled(item, out, 12700); })) return false;
        ++count;
    }
    if (auto x = obj.Find("row_height_rule")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.row_height_rule, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_insert_table_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("values")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row_height_rule")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.row_height_rule, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.index_row0, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row_height_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!scaled(*x, value.row_height_pt100, 100)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_delete_table_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("rows")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.rows = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.index_row0, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_delete_table_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("column")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.index_col0, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_merge_table_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_row")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.start_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_col")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.start_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end_row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.end_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end_col")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.end_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("discard_content")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.discard_content)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_overwrite_existing_merge")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.allow_overwrite_existing_merge)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_split_table_cell_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("table_id")) {
        if (!decode(*x, value.table_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.index_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("col")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.index_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("target_rows")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.target_rows, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("target_cols")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.target_cols, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("distribute_content")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.distribute_content)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_comment_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("block_id")) {
        if (!decode(*x, value.block_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("quote")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.quote, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_content_hash")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.expected_content_hash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("initials")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.initials, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("timestamp_utc")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.timestamp_utc, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_offset")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.start_offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end_offset")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.end_offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_overlap")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.allow_overlap)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_manage_comments_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("comment_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.comment_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("initials")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.initials, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("timestamp_utc")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.timestamp_utc, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"list", "reply", "set_done", "resolve", "edit", "delete"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("done")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.done)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_set_track_revisions_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("enabled")) {
        if (!tribool(*x, value.enabled)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_manage_revisions_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("revision_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.revision_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("revision_ids")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.revision_ids, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"list", "accept_all", "reject_all", "accept_one", "reject_one", "accept_selected", "reject_selected"})) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_protect_document_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("enforce")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.enforce)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_formatting")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.allow_formatting)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_fill_content_control_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("tag")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.tag, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alias")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.alias, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("value")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("expected_count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.expected_count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_content_control_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("tag")) {
        if (!decode(*x, value.tag, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("alias")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.alias, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("items")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.items = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_fill_template_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("data")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tables")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.tables = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("open_delimiter")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.open_delimiter, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("close_delimiter")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.close_delimiter, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_count")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.expected_count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_mail_merge_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("regions")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.regions = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("empty_region")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.empty_region, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("unmatched_field")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.unmatched_field, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_records")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.max_records, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_expanded_blocks")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.max_expanded_blocks, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_manage_custom_xml_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("xml")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.xml, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_bytes(*x, value.data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add", "list"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_image_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source_resource, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("fallback_source")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.fallback_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("svg_source")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.svg_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("wrap_mode")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.wrap_mode, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("width_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!scaled(*x, value.width_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("height_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!scaled(*x, value.height_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("floating")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.floating)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_extract_images_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("image_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.image_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"list", "extract"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_drawing_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraphs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("preset")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.preset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fill")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.fill, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("borders")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.borders, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insets_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.insets = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!decode(*x, value.anchor, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_chart_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("chart_type")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.chart_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("categories")) {
        if (!array<openxml_str_t>(*x, value.categories, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("series")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_equation_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("omml_xml")) {
        if (!decode(*x, value.omml_xml, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_ole_object_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("data_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("file_name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.file_name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("extension")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.extension, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("content_type")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.content_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("label_text")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.label_text, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.position, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_rename_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("new_name")) {
        if (!decode(*x, value.new_name, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_delete_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_sheet_properties_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("visibility")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.visibility, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tab_color")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode_color(*x, value.tab_color_rgba8, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_workbook_view_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("active_sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.active_sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("calc_mode")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.calc_mode, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("full_calc_on_load")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.full_calc_on_load)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_move_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("from_index")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.from_index, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("to_index")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.to_index, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_copy_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("source_sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.source_sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("source_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode_bytes(*x, value.source_data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_path")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.source_path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("new_name")) {
        if (!decode(*x, value.new_name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("insert_index")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.insert_index, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_append_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("values")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_col")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_index(*x, value.start_col0)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_clear_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("scope")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.scope, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_unmerge_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_merge_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_copy_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("destination")) {
        if (!decode(*x, value.destination, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("copy_values")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.copy_values)) return false;
        ++count;
    }
    if (auto x = obj.Find("copy_formulas")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.copy_formulas)) return false;
        ++count;
    }
    if (auto x = obj.Find("copy_formats")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.copy_formats)) return false;
        ++count;
    }
    if (auto x = obj.Find("adjust_formulas")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.adjust_formulas)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_move_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("destination")) {
        if (!decode(*x, value.destination, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_hyperlink_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("cell")) {
        if (!decode(*x, value.cell, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("url")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.url, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("target_sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode_locator(*x, value.target_sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("target_ref")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.target_ref, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("display_text")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.display_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tooltip")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.tooltip, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_read_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("resolve")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.resolve, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("calculated")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.calculated)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_style_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.include_style_id)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_styles")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.include_styles)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_fill_template_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("data")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tables")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.tables = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_replace_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("old")) {
        if (!decode(*x, value.old, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("new")) {
        if (!decode(*x, value.replacement, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_replacements")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.max_replacements, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_entire_cell")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.match_entire_cell)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_stream_write_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("path")) {
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("string_storage")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.string_storage, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("styles")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.styles = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("sheets")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.sheets = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("overwrite")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.overwrite)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_stream_read_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("path")) {
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("max_archive_bytes")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.max_archive_bytes, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_part_bytes")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.max_part_bytes, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_row_bytes")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.max_row_bytes, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_shared_string_bytes")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.max_shared_string_bytes, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_row")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode_index(*x, value.start_row0)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_rows")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.max_rows, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("limit")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.limit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_cols")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.max_cols, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"read", "list_sheets"})) return false;
        ++count;
    }
    if (auto x = obj.Find("include_empty")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!tribool(*x, value.include_empty)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_formula_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("cell")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.cell, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula")) {
        if (!decode(*x, value.formula, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("cached_value")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.cached_value = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula_type")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.formula_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("spill_range")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.spill_range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("cached_values")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.cached_values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("array")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.array)) return false;
        ++count;
    }
    if (auto x = obj.Find("dynamic_array")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.dynamic_array)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_fill_formula_down_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("until_row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode_index(*x, value.until_row0)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_calculate_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("cells")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.cells = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_formula_count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.max_formula_count, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_evaluation_steps")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.max_evaluation_steps, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_manage_defined_names_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("formula")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.formula, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("sheet_scope")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.sheet_scope, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"define", "resolve"})) return false;
        ++count;
    }
    if (auto x = obj.Find("hidden")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.hidden)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_formula_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("cell")) {
        if (!decode(*x, value.cell, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("formula")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.formula, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"precedents", "dependents", "spill_info", "a1_to_r1c1", "r1c1_to_a1"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_insert_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("copy_format_from")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.copy_format_from, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode_index(*x, value.index_row0)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_delete_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_index(*x, value.index_row0)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_row_col_state_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("axis")) {
        if (!decode(*x, value.axis, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.start, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.end, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("outline_level")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.outline_level, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("hidden")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.hidden)) return false;
        ++count;
    }
    if (auto x = obj.Find("collapsed")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.collapsed)) return false;
        ++count;
    }
    if (auto x = obj.Find("summary_below")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.summary_below)) return false;
        ++count;
    }
    if (auto x = obj.Find("summary_right")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.summary_right)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_insert_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("column")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_index(*x, value.index_col0)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_delete_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("column")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_index(*x, value.index_col0)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_dimensions_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("row_heights")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<int64_t>(*x, value.row_heights_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("column_widths")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!array<int64_t>(*x, value.column_widths_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("auto_fit_columns")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.auto_fit_columns = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_freeze_panes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("rows")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.rows, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("columns")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.columns, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_layout_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("row_range")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<uint32_t>(*x, value.row_range, storage, [](const Value& item, uint32_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("col_range")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!array<uint32_t>(*x, value.col_range, storage, [](const Value& item, uint32_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("include_print")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.include_print)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("totals_row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.totals_row = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("has_header")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.has_header)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_row_stripes")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.show_row_stripes)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_column_stripes")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.show_column_stripes)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_first_column")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.show_first_column)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_last_column")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.show_last_column)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_resize_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_rename_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("new_name")) {
        if (!decode(*x, value.new_name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("new_display_name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.new_display_name, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_bind_table_data_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("headers")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.headers, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("rows")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.rows = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("auto_resize")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.auto_resize)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_read_table_data_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_style_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("style")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.style = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("clear_existing")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.clear_existing)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_number_format_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("format_code")) {
        if (!decode(*x, value.format_code, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_styles_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("scope")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.scope, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("resolve")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.resolve, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("used_only")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.used_only)) return false;
        ++count;
    }
    if (auto x = obj.Find("sparse")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.sparse)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_set_autofilter_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("filter_values")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.filter_values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("custom_rule")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.custom_rule = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("clear")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.clear)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_sort_range_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("keys")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.keys = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_data_validation_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("items")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.items = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("list_range")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.list_range, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula1")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.formula1, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula2")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.formula2, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("operator")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.comparison, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("input_title")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.input_title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("input_message")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.input_message, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("error_title")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.error_title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("error_message")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.error_message, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.kind, {"list", "whole", "decimal", "date", "time", "text_length", "custom"})) return false;
        ++count;
    }
    if (auto x = obj.Find("audit")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!tribool(*x, value.audit)) return false;
        ++count;
    }
    if (auto x = obj.Find("allow_blank")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!tribool(*x, value.allow_blank)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_dropdown")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!tribool(*x, value.show_dropdown)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_conditional_format_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("range")) {
        if (!decode(*x, value.range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("operator")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.comparison, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula1")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.formula1, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("formula2")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.formula2, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fill")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.fill, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("icon_set")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.icon_set, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("min_color")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode_color(*x, value.min_color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("mid_color")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode_color(*x, value.mid_color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("max_color")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode_color(*x, value.max_color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bar_color")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode_color(*x, value.bar_color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_value")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!tribool(*x, value.show_value)) return false;
        ++count;
    }
    if (auto x = obj.Find("reverse")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!tribool(*x, value.reverse)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_objects_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("categories")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<openxml_str_t>(*x, value.categories, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_protect_sheet_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("password")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.password, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("scope")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.scope, {"sheet", "workbook"})) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"protect", "unprotect"})) return false;
        ++count;
    }
    if (auto x = obj.Find("lock_structure")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.lock_structure)) return false;
        ++count;
    }
    if (auto x = obj.Find("lock_windows")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.lock_windows)) return false;
        ++count;
    }
    if (auto x = obj.Find("select_locked_cells")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.select_locked_cells)) return false;
        ++count;
    }
    if (auto x = obj.Find("select_unlocked_cells")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.select_unlocked_cells)) return false;
        ++count;
    }
    if (auto x = obj.Find("format_cells")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.format_cells)) return false;
        ++count;
    }
    if (auto x = obj.Find("sort")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.sort)) return false;
        ++count;
    }
    if (auto x = obj.Find("autofilter")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!tribool(*x, value.autofilter)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_configure_print_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("paper_size")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.paper_size, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("orientation")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.orientation, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("print_area")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.print_area = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("print_title_rows")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.print_title_rows = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("print_title_cols")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.print_title_cols = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("header_footer")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.header_footer = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("print_options")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.print_options = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row_page_breaks")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.row_page_breaks = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("col_page_breaks")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.col_page_breaks = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("scale")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.scale, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fit_to_width")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.fit_to_width_pages, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fit_to_height")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!decode(*x, value.fit_to_height_pages, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("first_page_number")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!decode(*x, value.first_page_number, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("black_and_white")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!tribool(*x, value.black_and_white)) return false;
        ++count;
    }
    if (auto x = obj.Find("draft")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!tribool(*x, value.draft)) return false;
        ++count;
    }
    if (auto x = obj.Find("clear_page_breaks")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        if (!tribool(*x, value.clear_page_breaks)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_manage_notes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("cell")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.cell, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add", "update", "get", "list", "delete"})) return false;
        ++count;
    }
    if (auto x = obj.Find("visible")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.visible)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_manage_threaded_comments_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("cell")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.cell, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("comment_id")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.comment_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("parent_comment_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.parent_comment_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("timestamp_utc")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.timestamp_utc, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add", "reply", "list", "set_done"})) return false;
        ++count;
    }
    if (auto x = obj.Find("done")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.done)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_chart_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("chart_type")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.chart_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("secondary_chart_type")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.secondary_chart_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.anchor = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("legend")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.legend, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("series")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("secondary_series")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.secondary_series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data_labels")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data_labels = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("category_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.category_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("secondary_value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.secondary_value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_image_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source_resource, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("fallback_source")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.fallback_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("svg_source")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.svg_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("anchor")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.anchor = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_extract_images_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("image_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.image_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"list", "extract"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_chart_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("chart")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.chart_locator, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_update_chart_data_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("chart")) {
        if (!decode(*x, value.chart_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("chart_type")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.chart_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("secondary_chart_type")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.secondary_chart_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("legend")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.legend, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("categories")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!array<openxml_str_t>(*x, value.categories, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("series")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("secondary_series")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.secondary_series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data_labels")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data_labels = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("category_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.category_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("secondary_value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.secondary_value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_add_pivot_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("source_sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.source_sheet, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_range")) {
        if (!decode(*x, value.source_range, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("target_cell")) {
        if (!decode(*x, value.target_cell, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("rows")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!array<openxml_str_t>(*x, value.rows, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("columns")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!array<openxml_str_t>(*x, value.columns, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("values")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("filters")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!array<openxml_str_t>(*x, value.filters, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_row_grand_totals")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.show_row_grand_totals)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_col_grand_totals")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.show_col_grand_totals)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_inspect_pivot_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_sheet_refresh_pivot_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.sheet_locator, storage, "sheet:")) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_sheet")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.source_sheet, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_range")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.source_range, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("layout")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.layout, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.position = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("after")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.after = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_duplicate_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("position")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.position = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_delete_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_move_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("after")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.after = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("before")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.before = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("to_index")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.to_index, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_import_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("source_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.source_data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.source_path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_slides")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.source_slides = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("source_slide_index")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.source_slide_index, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insert_index")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.insert_index, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_slide_size_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("preset")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.preset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("width_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.width_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("height_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.height_emu, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_slide_hidden_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("hidden")) {
        if (!tribool(*x, value.hidden)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_slide_background_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("kind")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.start, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.end, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("angle_deg")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.angle_deg, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alpha")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (x->AsDouble() < 0.0 || x->AsDouble() > 1.0) return false;
        if (!scaled(*x, value.alpha_pct100k, 100000)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_list_layouts_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_theme_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("include_placeholders")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!tribool(*x, value.include_placeholders)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_text_styles")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.include_text_styles)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape_ids")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!array<openxml_str_t>(*x, value.shape_ids, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("include_background")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.include_background)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_shapes")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.include_shapes)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_text_runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.include_text_runs)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_notes")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.include_notes)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_comments")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.include_comments)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_transition")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!tribool(*x, value.include_transition)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_animations")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.include_animations)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_theme_colors_fonts_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("master")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.master_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("theme")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.theme_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("theme_name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.theme_name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("colors")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.colors = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("major_latin_font")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.major_latin_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("major_east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.major_east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("major_complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.major_complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("minor_latin_font")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.minor_latin_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("minor_east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.minor_east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("minor_complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.minor_complex_script_font, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_edit_master_layout_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("master")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.master_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("layout")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.layout_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_kind")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.background_kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_start")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.background_start, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_end")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.background_end, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_angle_deg")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.background_angle_deg, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_styles")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_styles = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_color")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode_color(*x, value.background_color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("background_alpha")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (x->AsDouble() < 0.0 || x->AsDouble() > 1.0) return false;
        if (!scaled(*x, value.background_alpha_pct100k, 100000)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_master_shapes")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!tribool(*x, value.show_master_shapes)) return false;
        ++count;
    }
    if (auto x = obj.Find("preserve")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!tribool(*x, value.preserve)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_clone_layout_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("source_layout")) {
        if (!decode(*x, value.source_layout_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("name")) {
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("target_master")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.target_master_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("type")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.type_attr, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("preserve")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.preserve)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_master_shapes")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.show_master_shapes)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_placeholder_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("placeholder")) {
        if (!decode(*x, value.placeholder_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraphs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraphs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("underline")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.underline, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("word_wrap")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.word_wrap, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("auto_fit")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.auto_fit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insets_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.insets = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bullet")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.bullet = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_body")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_body = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("body_pr")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.body_pr = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.style = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("append")) {
        value.present_bits[0] |= UINT64_C(1) << 19;
        if (!tribool(*x, value.append)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 20;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 21;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("strike")) {
        value.present_bits[0] |= UINT64_C(1) << 22;
        if (!tribool(*x, value.strike)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_read_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("query")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.query, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("include_tables")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.include_tables)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_replace_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("old")) {
        if (!decode(*x, value.old, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("new")) {
        if (!decode(*x, value.replacement, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("expected_count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.expected_count, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    if (auto x = obj.Find("whole_word")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!tribool(*x, value.whole_word)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_text_box_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraphs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("underline")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.underline, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("word_wrap")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.word_wrap, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("auto_fit")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!decode(*x, value.auto_fit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insets_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.insets = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bullet")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.bullet = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("shadow")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.shadow = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_body")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_body = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("body_pr")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.body_pr = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.style = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 19;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 20;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 21;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 22;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("strike")) {
        value.present_bits[0] |= UINT64_C(1) << 23;
        if (!tribool(*x, value.strike)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_fill_template_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("data")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("slides")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.slides = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_bind_slide_data_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slides")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.slides = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_list_style_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bullet")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.bullet = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("paragraph_indices")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraph_indices = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("margin_left_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.margin_left_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("first_line_indent_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.first_line_indent_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("level")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.level, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_shape_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("preset")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.preset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fill")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.fill = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("line")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.line = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("paragraphs")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.paragraphs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("runs")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.runs = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("font")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("east_asia_font")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.east_asia_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("complex_script_font")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!decode(*x, value.complex_script_font, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("underline")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!decode(*x, value.underline, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("vertical_alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!decode(*x, value.vertical_alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("word_wrap")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!decode(*x, value.word_wrap, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("auto_fit")) {
        value.present_bits[0] |= UINT64_C(1) << 15;
        if (!decode(*x, value.auto_fit, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("insets_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 16;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.insets = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bullet")) {
        value.present_bits[0] |= UINT64_C(1) << 17;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.bullet = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("shadow")) {
        value.present_bits[0] |= UINT64_C(1) << 18;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.shadow = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_body")) {
        value.present_bits[0] |= UINT64_C(1) << 19;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.text_body = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("body_pr")) {
        value.present_bits[0] |= UINT64_C(1) << 20;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.body_pr = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 21;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.style = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("corner_radius")) {
        value.present_bits[0] |= UINT64_C(1) << 27;
        if (!decode(*x, value.corner_radius, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("corner_radius_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 29;
        if (!decode(*x, value.corner_radius_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("adjustments")) {
        value.present_bits[0] |= UINT64_C(1) << 30;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.adjustments = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("corner_radius_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 28;
        if (!scaled(*x, value.corner_radius_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("size_pt")) {
        value.present_bits[0] |= UINT64_C(1) << 22;
        if (!scaled(*x, value.size_pt100, 100)) return false;
        ++count;
    }
    if (auto x = obj.Find("color")) {
        value.present_bits[0] |= UINT64_C(1) << 23;
        if (!decode_color(*x, value.color_rgba8, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bold")) {
        value.present_bits[0] |= UINT64_C(1) << 24;
        if (!tribool(*x, value.bold)) return false;
        ++count;
    }
    if (auto x = obj.Find("italic")) {
        value.present_bits[0] |= UINT64_C(1) << 25;
        if (!tribool(*x, value.italic)) return false;
        ++count;
    }
    if (auto x = obj.Find("strike")) {
        value.present_bits[0] |= UINT64_C(1) << 26;
        if (!tribool(*x, value.strike)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_fill_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("fill")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.fill = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_shadow_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shadow")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.shadow = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_geometry_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("rotation")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.rotation, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("flip_h")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.flip_h)) return false;
        ++count;
    }
    if (auto x = obj.Find("flip_v")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.flip_v)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_delete_shape_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_group_shapes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shapes")) {
        if (!array<openxml_str_t>(*x, value.shapes, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_ungroup_shape_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_connector_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("preset")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.preset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.start = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.end = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("line")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.line = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_arrow")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.start_arrow, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end_arrow")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.end_arrow, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_bind_connector_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.start = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.end = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("connector")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.connector_id, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_align_shapes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shapes")) {
        if (!array<openxml_str_t>(*x, value.shapes, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("kind")) {
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("reference")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.reference, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_hyperlink_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("kind")) {
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("url")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.url, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("tooltip")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.tooltip, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("target_slide_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.target_slide_id, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_zorder_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"bring_to_front", "send_to_back", "bring_forward", "send_backward"})) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_shape_metadata_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("hidden")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.hidden)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("style")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.style, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("header_row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.header_row)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_update_table_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("data")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("col_widths")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!array<int64_t>(*x, value.col_widths_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("row_heights")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!array<int64_t>(*x, value.row_heights_emu, storage, [](const Value& item, int64_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("cell_styles")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.cell_styles = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_row")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.start_row0, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_col")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.start_col0, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_merge_table_cells_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_row")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.start_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("start_col")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.start_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("end_row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.end_row0, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end_col")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.end_col0, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row_span")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.row_span, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("col_span")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.col_span, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_insert_table_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("rows")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.rows = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("height_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.height_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("merge_policy")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.merge_policy, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.index_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("copy_style_from_row")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.copy_style_from_row0, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_delete_table_rows_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("merge_policy")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.merge_policy, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("row")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.index_row0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_insert_table_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("width_emu")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.width_emu, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("values")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.values = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("column")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.index_col0, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_delete_table_columns_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("column")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.index_col0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("count")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.count, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_table_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_image_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source_resource, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("fallback_source")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.fallback_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("svg_source")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.svg_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_replace_image_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("source")) {
        if (!decode(*x, value.source_resource, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("fit")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.fit, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_image_crop_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("slide")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    }
    if (auto x = obj.Find("left_pct")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.left_pct100k, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("top_pct")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.top_pct100k, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("right_pct")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.right_pct100k, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bottom_pct")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.bottom_pct100k, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_extract_images_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("image_id")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.image_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"list", "extract"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_ole_object_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("data_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("prog_id")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.prog_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("extension")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.extension, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("content_type")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.content_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("icon_source")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.icon_source = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_as_icon")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!tribool(*x, value.show_as_icon)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_chart_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bounds")) {
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("chart_type")) {
        if (!decode(*x, value.chart_type, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("categories")) {
        if (!array<openxml_str_t>(*x, value.categories, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("series")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("legend")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.legend = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data_labels")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data_labels = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("category_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.category_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title_overlay")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!tribool(*x, value.title_overlay)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_update_chart_data_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("categories")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!array<openxml_str_t>(*x, value.categories, storage, [](const Value& item, openxml_str_t& out, [[maybe_unused]] Storage& s) { return decode(item, out, s); })) return false;
        ++count;
    }
    if (auto x = obj.Find("series")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.series = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.title, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("legend")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.legend = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("data_labels")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.data_labels = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("value_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.value_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("category_axis")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        auto p = storage.make<openxml_value_tree_t>(1);
        value.category_axis = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("title_overlay")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!tribool(*x, value.title_overlay)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_chart_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_smart_art_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_edit_smart_art_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("node_id")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.node_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("parent_id")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.parent_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("fill_color")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.fill_hex, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("line_color")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.line_hex, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("text_color")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.text_hex, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("layout_kind")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.layout_kind, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("index")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!decode(*x, value.insert_index, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"update_text", "set_color", "add_node", "delete_node", "create"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("delete_subtree")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!tribool(*x, value.delete_subtree)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_av_media_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("data_base64")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode_bytes(*x, value.data, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("path")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.path, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("poster_source")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.poster_source_resource, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("extension")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.extension, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("content_type")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.content_type, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("name")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.name, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alt_text")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.alt_text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("volume_pct")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!decode(*x, value.volume_pct100k, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("media_kind")) {
        value.present_bits[0] |= UINT64_C(1) << 9;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.media_kind, {"audio", "video"})) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("auto_play")) {
        value.present_bits[0] |= UINT64_C(1) << 10;
        if (!tribool(*x, value.auto_play)) return false;
        ++count;
    }
    if (auto x = obj.Find("loop")) {
        value.present_bits[0] |= UINT64_C(1) << 11;
        if (!tribool(*x, value.loop)) return false;
        ++count;
    }
    if (auto x = obj.Find("muted")) {
        value.present_bits[0] |= UINT64_C(1) << 12;
        if (!tribool(*x, value.muted)) return false;
        ++count;
    }
    if (auto x = obj.Find("full_screen")) {
        value.present_bits[0] |= UINT64_C(1) << 13;
        if (!tribool(*x, value.full_screen)) return false;
        ++count;
    }
    if (auto x = obj.Find("show_when_stopped")) {
        value.present_bits[0] |= UINT64_C(1) << 14;
        if (!tribool(*x, value.show_when_stopped)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_manage_slide_notes_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"set", "get"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_set_transition_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("kind")) {
        if (!decode(*x, value.kind, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("speed")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.speed, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("direction")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.direction, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("duration_ms")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.duration_ms, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_add_animation_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("category")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.category, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("effect")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.effect, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("trigger")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.trigger, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("duration_ms")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.duration_ms, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_manage_comments_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("text")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.text, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("author")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.author, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("initials")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.initials, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("timestamp_utc")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.timestamp_utc, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("parent_comment_id")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.parent_comment_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("comment_id")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.comment_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("x")) {
        value.present_bits[0] |= UINT64_C(1) << 6;
        if (!decode(*x, value.x, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("y")) {
        value.present_bits[0] |= UINT64_C(1) << 7;
        if (!decode(*x, value.y, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("action")) {
        value.present_bits[0] |= UINT64_C(1) << 8;
        if (!x->IsString()) return false;
        if (!symbol(*x, value.action, {"add", "reply", "list", "delete"})) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_inspect_animations_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_remove_animation_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide")) {
        if (!decode_locator(*x, value.slide_locator, storage, "slide:")) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("shape")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("node_id")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.node_id, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("clear_all")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!tribool(*x, value.clear_all)) return false;
        ++count;
    }
    if (auto x = obj.Find("remove_transition")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!tribool(*x, value.remove_transition)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_open_flat_opc_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("xml")) {
        if (!decode(*x, value.xml, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("session")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!symbol(*x, value.session, {"PACKAGE", "FRAGMENT"})) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_save_flat_opc_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_replace_textbox_text_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape_locator")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("old")) {
        if (!decode(*x, value.old, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("replacement")) {
        if (!decode(*x, value.replacement, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("match_case")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!tribool(*x, value.match_case)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_add_document_task_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("comment_id")) {
        if (!decode(*x, value.comment_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("assignee")) {
        if (!decode(*x, value.assignee, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("due_utc")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.due_utc, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_update_document_task_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("task_id")) {
        if (!decode(*x, value.task_id, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("assignee")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.assignee, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("done")) {
        if (!tribool(*x, value.done)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_insert_drawing_tree_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("anchor_locator")) {
        if (!decode(*x, value.anchor_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("drawing")) {
        auto p = storage.make<openxml_value_tree_t>(1);
        value.drawing = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("bounds")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        auto p = storage.make<openxml_bounds_t>(1);
        value.bounds = p;
        if (!decode(*x, *p, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_format_drawing_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("shape_locator")) {
        if (!decode(*x, value.shape_locator, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("dash")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.dash, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("line_cap")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.line_cap, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("start_arrow")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.start_arrow, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("end_arrow")) {
        value.present_bits[0] |= UINT64_C(1) << 3;
        if (!decode(*x, value.end_arrow, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("alignment")) {
        value.present_bits[0] |= UINT64_C(1) << 4;
        if (!decode(*x, value.alignment, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("opacity_pct100k")) {
        value.present_bits[0] |= UINT64_C(1) << 5;
        if (!decode(*x, value.opacity_pct100k, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_inspect_omml_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("anchor_locator")) {
        if (!decode(*x, value.anchor_locator, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_word_read_story_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("story")) {
        if (!decode(*x, value.story, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("part_uri")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.part_uri, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("offset")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!decode(*x, value.offset, storage)) return false;
        ++count;
    }
    if (auto x = obj.Find("limit")) {
        value.present_bits[0] |= UINT64_C(1) << 2;
        if (!decode(*x, value.limit, storage)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_deck_read_slide_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("slide_index0")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.slide_index0, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("include_notes")) {
        value.present_bits[0] |= UINT64_C(1) << 1;
        if (!tribool(*x, value.include_notes)) return false;
        ++count;
    }
    return count == obj.AsObjectPtr()->size();
}
static bool decode(const Value& obj, openxml_cmd_package_patch_intent_t& value, [[maybe_unused]] Storage& storage) {
    if (!obj.IsObject()) return false;
    size_t count = 0;
    value.hdr.struct_size = sizeof(value);
    if (auto x = obj.Find("host_token")) {
        if (!decode(*x, value.host_token, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("expected_revision")) {
        value.present_bits[0] |= UINT64_C(1) << 0;
        if (!decode(*x, value.expected_revision, storage)) return false;
        ++count;
    } else return false;
    if (auto x = obj.Find("selection_hash")) {
        if (!decode(*x, value.selection_hash, storage)) return false;
        ++count;
    } else return false;
    return count == obj.AsObjectPtr()->size();
}
Value receipt(const openxml_edit_receipt_t& v) {
    Value result = Value::MakeObject();
    result.Set("revision", uint64_t(v.revision));
    result.Set("changed", uint64_t(v.changed));
    return result;
}
Value receipt(const openxml_matrix_write_receipt_t& v) {
    Value result = Value::MakeObject();
    result.Set("revision", uint64_t(v.revision));
    result.Set("processed", uint64_t(v.processed));
    result.Set("failed_index0", v.failed_index0 == UINT64_MAX ? Value(nullptr) : Value(v.failed_index0));
    result.Set("status", int64_t(v.status));
    return result;
}
Value receipt(const openxml_resolved_run_style_t& v) {
    Value result = Value::MakeObject();
    result.Set("style_id", ((v.present_bits[0] & (UINT64_C(1) << 0)) ? (v.style_id.ptr ? Value(std::string_view(v.style_id.ptr, v.style_id.byte_len)) : Value(nullptr)) : Value(nullptr)));
    result.Set("font_family", ((v.present_bits[0] & (UINT64_C(1) << 1)) ? (v.font_family.ptr ? Value(std::string_view(v.font_family.ptr, v.font_family.byte_len)) : Value(nullptr)) : Value(nullptr)));
    result.Set("source_style_id", ((v.present_bits[0] & (UINT64_C(1) << 2)) ? (v.source_style_id.ptr ? Value(std::string_view(v.source_style_id.ptr, v.source_style_id.byte_len)) : Value(nullptr)) : Value(nullptr)));
    result.Set("revision", uint64_t(v.revision));
    result.Set("font_size_pt100", ((v.present_bits[0] & (UINT64_C(1) << 3)) ? (int64_t(v.font_size_pt100)) : Value(nullptr)));
    result.Set("foreground_rgba8", ((v.present_bits[0] & (UINT64_C(1) << 4)) ? (uint64_t(v.foreground_rgba8)) : Value(nullptr)));
    result.Set("source_layer", uint64_t(v.source_layer));
    result.Set("bold", ((v.present_bits[0] & (UINT64_C(1) << 5)) ? (v.bold ? Value(v.bold == OPENXML_TRIBOOL_YES) : Value(nullptr)) : Value(nullptr)));
    result.Set("italic", ((v.present_bits[0] & (UINT64_C(1) << 6)) ? (v.italic ? Value(v.italic == OPENXML_TRIBOOL_YES) : Value(nullptr)) : Value(nullptr)));
    result.Set("cycle_detected", ((v.present_bits[0] & (UINT64_C(1) << 7)) ? (v.cycle_detected ? Value(v.cycle_detected == OPENXML_TRIBOOL_YES) : Value(nullptr)) : Value(nullptr)));
    result.Set("chain_truncated", ((v.present_bits[0] & (UINT64_C(1) << 8)) ? (v.chain_truncated ? Value(v.chain_truncated == OPENXML_TRIBOOL_YES) : Value(nullptr)) : Value(nullptr)));
    return result;
}
int dispatch(const Invocation& call, Encoding format, std::string_view payload) {
    Storage storage;
    if (format == Encoding::Json) {
        switch (call.op.op_id) {
        case OPENXML_OP_WORD_TABLE_INSERT_COLUMNS: {
            JsonCursor cur(payload);
            openxml_cmd_word_insert_columns_t req{};
            if (!cur.ok() || !decode_stream(cur, req, storage) || !cur.expect_eof())
                return OPENXML_ERR_INVALID_ARGUMENT;
            return call.run(req);
        }
        case OPENXML_OP_SHEET_CELLS_WRITE_MATRIX: {
            JsonCursor cur(payload);
            openxml_sheet_matrix_write_req_t req{};
            if (!cur.ok() || !decode_stream(cur, req, storage) || !cur.expect_eof())
                return OPENXML_ERR_INVALID_ARGUMENT;
            return call.run(req);
        }
        case OPENXML_OP_WORD_STYLES_INSPECT: {
            JsonCursor cur(payload);
            openxml_cmd_word_inspect_style_t req{};
            if (!cur.ok() || !decode_stream(cur, req, storage) || !cur.expect_eof())
                return OPENXML_ERR_INVALID_ARGUMENT;
            return call.run(req);
        }
        default: break;
        }
    }
    auto parsed = parse(format, payload);
    if (!parsed) return parsed.error();
    switch (call.op.op_id) {
    case OPENXML_OP_WORD_TABLE_INSERT_COLUMNS: {
        openxml_cmd_word_insert_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MATH_INSERT_OMML: {
        if (!flatten_math(*parsed)) return OPENXML_ERR_INVALID_ARGUMENT;
        openxml_cmd_word_insert_omml_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_WRITE_MATRIX: {
        openxml_sheet_matrix_write_req_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_INSPECT: {
        openxml_cmd_word_inspect_style_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_METADATA_GET_CORE_PROPERTIES: {
        openxml_cmd_package_get_core_properties_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_METADATA_SET_CORE_PROPERTIES: {
        openxml_cmd_package_set_core_properties_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_METADATA_REMOVE_PERSONAL_INFO: {
        openxml_cmd_package_remove_personal_info_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_METADATA_REMOVE_COMMENTS: {
        openxml_cmd_package_remove_comments_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_METADATA_COPY_PACKAGE: {
        openxml_cmd_package_copy_package_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req, (req.present_bits[0] & (UINT64_C(1) << 0)) != 0);
    }
    case OPENXML_OP_PACKAGE_INSPECT_VALIDATE: {
        openxml_cmd_package_validate_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_INSPECT_SCAN_PLACEHOLDERS: {
        openxml_cmd_package_scan_placeholders_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_INSPECT_LIST_PARTS: {
        openxml_cmd_package_list_parts_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_INSPECT_READ_PART_XML: {
        openxml_cmd_package_read_part_xml_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_INSPECT_WRITE_PART_XML: {
        openxml_cmd_package_write_part_xml_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_RESOURCES_ADD_IMAGE_RESOURCE: {
        openxml_cmd_package_add_image_resource_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_ADD_PARAGRAPH: {
        openxml_cmd_word_add_paragraph_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_ADD_HEADING: {
        openxml_cmd_word_add_heading_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_SET_TEXT: {
        openxml_cmd_word_set_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_REPLACE_TEXT: {
        openxml_cmd_word_replace_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_FORMAT_TEXT_RANGE: {
        openxml_cmd_word_format_text_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_APPLY_STYLE: {
        openxml_cmd_word_apply_style_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_ADD_LIST: {
        openxml_cmd_word_add_list_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_ADD_MARKDOWN: {
        openxml_cmd_word_add_markdown_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_INSPECT_TEXT: {
        openxml_cmd_word_inspect_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_MANAGE_HYPERLINKS: {
        openxml_cmd_word_manage_hyperlinks_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_DELETE_BLOCK: {
        openxml_cmd_word_delete_block_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_MOVE_BLOCK: {
        openxml_cmd_word_move_block_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_SPLIT_PARAGRAPH: {
        openxml_cmd_word_split_paragraph_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_LIST_BOOKMARKS: {
        openxml_cmd_word_list_bookmarks_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_REPLACE_BOOKMARK_TEXT: {
        openxml_cmd_word_replace_bookmark_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_SET_CUSTOM_PROPERTY: {
        openxml_cmd_word_set_custom_property_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STRUCTURE_MERGE_DOCUMENTS: {
        openxml_cmd_word_merge_documents_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_LAYOUT_SET_HEADER_FOOTER: {
        openxml_cmd_word_set_header_footer_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_LAYOUT_CONFIGURE_SECTION: {
        openxml_cmd_word_configure_section_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_LAYOUT_ADD_PAGE_BREAK: {
        openxml_cmd_word_add_page_break_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_LAYOUT_ADD_WATERMARK: {
        openxml_cmd_word_add_watermark_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_LAYOUT_INSPECT_LAYOUT: {
        openxml_cmd_word_inspect_layout_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_DEFINE_STYLE: {
        openxml_cmd_word_define_style_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_INSPECT_NUMBERING: {
        openxml_cmd_word_inspect_numbering_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_SET_PARAGRAPH_NUMBERING: {
        openxml_cmd_word_set_paragraph_numbering_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_LIST_FIELDS: {
        openxml_cmd_word_list_fields_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_MOVE_FIELD: {
        openxml_cmd_word_move_field_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_UPDATE_FIELD: {
        openxml_cmd_word_update_field_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_VALIDATE_REFERENCES: {
        openxml_cmd_word_validate_references_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_ADD_TOC: {
        openxml_cmd_word_add_toc_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_ADD_FOOTNOTE: {
        openxml_cmd_word_add_footnote_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_ADD_CAPTION: {
        openxml_cmd_word_add_caption_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_INSPECT_NOTES: {
        openxml_cmd_word_inspect_notes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STYLES_MANAGE_NOTES: {
        openxml_cmd_word_manage_notes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_ADD_TABLE: {
        openxml_cmd_word_add_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_INSPECT_TABLE: {
        openxml_cmd_word_inspect_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_UPDATE_TABLE_CELLS: {
        openxml_cmd_word_update_table_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_INSERT_TABLE_ROWS: {
        openxml_cmd_word_insert_table_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_DELETE_TABLE_ROWS: {
        openxml_cmd_word_delete_table_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_DELETE_TABLE_COLUMNS: {
        openxml_cmd_word_delete_table_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_MERGE_TABLE_CELLS: {
        openxml_cmd_word_merge_table_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TABLES_SPLIT_TABLE_CELL: {
        openxml_cmd_word_split_table_cell_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_ADD_COMMENT: {
        openxml_cmd_word_add_comment_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_MANAGE_COMMENTS: {
        openxml_cmd_word_manage_comments_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_SET_TRACK_REVISIONS: {
        openxml_cmd_word_set_track_revisions_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_MANAGE_REVISIONS: {
        openxml_cmd_word_manage_revisions_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_PROTECT_DOCUMENT: {
        openxml_cmd_word_protect_document_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEMPLATES_FILL_CONTENT_CONTROL: {
        openxml_cmd_word_fill_content_control_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEMPLATES_ADD_CONTENT_CONTROL: {
        openxml_cmd_word_add_content_control_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEMPLATES_FILL_TEMPLATE: {
        openxml_cmd_word_fill_template_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEMPLATES_MAIL_MERGE: {
        openxml_cmd_word_mail_merge_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEMPLATES_MANAGE_CUSTOM_XML: {
        openxml_cmd_word_manage_custom_xml_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_ADD_IMAGE: {
        openxml_cmd_word_add_image_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_EXTRACT_IMAGES: {
        openxml_cmd_word_extract_images_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_ADD_DRAWING: {
        openxml_cmd_word_add_drawing_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_ADD_CHART: {
        openxml_cmd_word_add_chart_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_ADD_EQUATION: {
        openxml_cmd_word_add_equation_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_ADD_OLE_OBJECT: {
        openxml_cmd_word_add_ole_object_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_ADD_SHEET: {
        openxml_cmd_sheet_add_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_RENAME_SHEET: {
        openxml_cmd_sheet_rename_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_DELETE_SHEET: {
        openxml_cmd_sheet_delete_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_SET_SHEET_PROPERTIES: {
        openxml_cmd_sheet_set_sheet_properties_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_SET_WORKBOOK_VIEW: {
        openxml_cmd_sheet_set_workbook_view_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_MOVE_SHEET: {
        openxml_cmd_sheet_move_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_WORKBOOK_COPY_SHEET: {
        openxml_cmd_sheet_copy_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_APPEND_ROWS: {
        openxml_cmd_sheet_append_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_CLEAR_RANGE: {
        openxml_cmd_sheet_clear_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_UNMERGE_CELLS: {
        openxml_cmd_sheet_unmerge_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_MERGE_CELLS: {
        openxml_cmd_sheet_merge_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_COPY_RANGE: {
        openxml_cmd_sheet_copy_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_MOVE_RANGE: {
        openxml_cmd_sheet_move_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_SET_HYPERLINK: {
        openxml_cmd_sheet_set_hyperlink_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_READ_RANGE: {
        openxml_cmd_sheet_read_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_FILL_TEMPLATE: {
        openxml_cmd_sheet_fill_template_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_REPLACE_TEXT: {
        openxml_cmd_sheet_replace_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_STREAM_WRITE: {
        openxml_cmd_sheet_stream_write_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_CELLS_STREAM_READ: {
        openxml_cmd_sheet_stream_read_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMULAS_SET_FORMULA: {
        openxml_cmd_sheet_set_formula_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMULAS_FILL_FORMULA_DOWN: {
        openxml_cmd_sheet_fill_formula_down_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMULAS_CALCULATE: {
        openxml_cmd_sheet_calculate_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMULAS_MANAGE_DEFINED_NAMES: {
        openxml_cmd_sheet_manage_defined_names_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMULAS_INSPECT_FORMULA: {
        openxml_cmd_sheet_inspect_formula_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_INSERT_ROWS: {
        openxml_cmd_sheet_insert_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_DELETE_ROWS: {
        openxml_cmd_sheet_delete_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_SET_ROW_COL_STATE: {
        openxml_cmd_sheet_set_row_col_state_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_INSERT_COLUMNS: {
        openxml_cmd_sheet_insert_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_DELETE_COLUMNS: {
        openxml_cmd_sheet_delete_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_SET_DIMENSIONS: {
        openxml_cmd_sheet_set_dimensions_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_FREEZE_PANES: {
        openxml_cmd_sheet_freeze_panes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_STRUCTURE_INSPECT_LAYOUT: {
        openxml_cmd_sheet_inspect_layout_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_TABLES_ADD_TABLE: {
        openxml_cmd_sheet_add_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_TABLES_RESIZE_TABLE: {
        openxml_cmd_sheet_resize_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_TABLES_RENAME_TABLE: {
        openxml_cmd_sheet_rename_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_TABLES_BIND_TABLE_DATA: {
        openxml_cmd_sheet_bind_table_data_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_TABLES_READ_TABLE_DATA: {
        openxml_cmd_sheet_read_table_data_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMATTING_SET_STYLE: {
        openxml_cmd_sheet_set_style_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMATTING_SET_NUMBER_FORMAT: {
        openxml_cmd_sheet_set_number_format_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_FORMATTING_INSPECT_STYLES: {
        openxml_cmd_sheet_inspect_styles_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_ANALYSIS_SET_AUTOFILTER: {
        openxml_cmd_sheet_set_autofilter_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_ANALYSIS_SORT_RANGE: {
        openxml_cmd_sheet_sort_range_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_ANALYSIS_ADD_DATA_VALIDATION: {
        openxml_cmd_sheet_add_data_validation_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_ANALYSIS_ADD_CONDITIONAL_FORMAT: {
        openxml_cmd_sheet_add_conditional_format_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_ANALYSIS_INSPECT_OBJECTS: {
        openxml_cmd_sheet_inspect_objects_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_PRINT_PROTECT_PROTECT_SHEET: {
        openxml_cmd_sheet_protect_sheet_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_PRINT_PROTECT_CONFIGURE_PRINT: {
        openxml_cmd_sheet_configure_print_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_NOTES: {
        openxml_cmd_sheet_manage_notes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_MANAGE_THREADED_COMMENTS: {
        openxml_cmd_sheet_manage_threaded_comments_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_CHART: {
        openxml_cmd_sheet_add_chart_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_ADD_IMAGE: {
        openxml_cmd_sheet_add_image_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_EXTRACT_IMAGES: {
        openxml_cmd_sheet_extract_images_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_INSPECT_CHART: {
        openxml_cmd_sheet_inspect_chart_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_REVIEW_MEDIA_UPDATE_CHART_DATA: {
        openxml_cmd_sheet_update_chart_data_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_PIVOT_ADD_PIVOT_TABLE: {
        openxml_cmd_sheet_add_pivot_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_PIVOT_INSPECT_PIVOT: {
        openxml_cmd_sheet_inspect_pivot_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_SHEET_PIVOT_REFRESH_PIVOT: {
        openxml_cmd_sheet_refresh_pivot_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_ADD_SLIDE: {
        openxml_cmd_deck_add_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_DUPLICATE_SLIDE: {
        openxml_cmd_deck_duplicate_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_DELETE_SLIDE: {
        openxml_cmd_deck_delete_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_MOVE_SLIDE: {
        openxml_cmd_deck_move_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_IMPORT_SLIDE: {
        openxml_cmd_deck_import_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_SET_SLIDE_SIZE: {
        openxml_cmd_deck_set_slide_size_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_SET_SLIDE_HIDDEN: {
        openxml_cmd_deck_set_slide_hidden_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_SET_SLIDE_BACKGROUND: {
        openxml_cmd_deck_set_slide_background_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_LIST_LAYOUTS: {
        openxml_cmd_deck_list_layouts_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_INSPECT_THEME: {
        openxml_cmd_deck_inspect_theme_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_INSPECT_SLIDE: {
        openxml_cmd_deck_inspect_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_SET_THEME_COLORS_FONTS: {
        openxml_cmd_deck_set_theme_colors_fonts_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_EDIT_MASTER_LAYOUT: {
        openxml_cmd_deck_edit_master_layout_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SLIDES_CLONE_LAYOUT: {
        openxml_cmd_deck_clone_layout_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_SET_PLACEHOLDER_TEXT: {
        openxml_cmd_deck_set_placeholder_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_SET_SHAPE_TEXT: {
        openxml_cmd_deck_set_shape_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_READ_TEXT: {
        openxml_cmd_deck_read_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_REPLACE_TEXT: {
        openxml_cmd_deck_replace_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_ADD_TEXT_BOX: {
        openxml_cmd_deck_add_text_box_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_FILL_TEMPLATE: {
        openxml_cmd_deck_fill_template_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_BIND_SLIDE_DATA: {
        openxml_cmd_deck_bind_slide_data_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TEXT_SET_LIST_STYLE: {
        openxml_cmd_deck_set_list_style_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_SHAPE: {
        openxml_cmd_deck_add_shape_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_FILL: {
        openxml_cmd_deck_set_shape_fill_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_SHADOW: {
        openxml_cmd_deck_set_shape_shadow_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_GEOMETRY: {
        openxml_cmd_deck_set_shape_geometry_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_DELETE_SHAPE: {
        openxml_cmd_deck_delete_shape_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_GROUP_SHAPES: {
        openxml_cmd_deck_group_shapes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_UNGROUP_SHAPE: {
        openxml_cmd_deck_ungroup_shape_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_ADD_CONNECTOR: {
        openxml_cmd_deck_add_connector_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_BIND_CONNECTOR: {
        openxml_cmd_deck_bind_connector_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_ALIGN_SHAPES: {
        openxml_cmd_deck_align_shapes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_HYPERLINK: {
        openxml_cmd_deck_set_shape_hyperlink_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_ZORDER: {
        openxml_cmd_deck_set_shape_zorder_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_SHAPES_LAYOUT_SET_SHAPE_METADATA: {
        openxml_cmd_deck_set_shape_metadata_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_ADD_TABLE: {
        openxml_cmd_deck_add_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_UPDATE_TABLE_CELLS: {
        openxml_cmd_deck_update_table_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_MERGE_TABLE_CELLS: {
        openxml_cmd_deck_merge_table_cells_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_INSERT_TABLE_ROWS: {
        openxml_cmd_deck_insert_table_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_DELETE_TABLE_ROWS: {
        openxml_cmd_deck_delete_table_rows_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_INSERT_TABLE_COLUMNS: {
        openxml_cmd_deck_insert_table_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_DELETE_TABLE_COLUMNS: {
        openxml_cmd_deck_delete_table_columns_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_TABLES_INSPECT_TABLE: {
        openxml_cmd_deck_inspect_table_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_IMAGE: {
        openxml_cmd_deck_add_image_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_REPLACE_IMAGE: {
        openxml_cmd_deck_replace_image_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_SET_IMAGE_CROP: {
        openxml_cmd_deck_set_image_crop_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_EXTRACT_IMAGES: {
        openxml_cmd_deck_extract_images_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_OLE_OBJECT: {
        openxml_cmd_deck_add_ole_object_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_CHART: {
        openxml_cmd_deck_add_chart_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_UPDATE_CHART_DATA: {
        openxml_cmd_deck_update_chart_data_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_CHART: {
        openxml_cmd_deck_inspect_chart_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_INSPECT_SMARTART: {
        openxml_cmd_deck_inspect_smart_art_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_EDIT_SMARTART: {
        openxml_cmd_deck_edit_smart_art_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_MEDIA_CHARTS_ADD_AV_MEDIA: {
        openxml_cmd_deck_add_av_media_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_SLIDE_NOTES: {
        openxml_cmd_deck_manage_slide_notes_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_SET_TRANSITION: {
        openxml_cmd_deck_set_transition_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_ADD_ANIMATION: {
        openxml_cmd_deck_add_animation_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_MANAGE_COMMENTS: {
        openxml_cmd_deck_manage_comments_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_INSPECT_ANIMATIONS: {
        openxml_cmd_deck_inspect_animations_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_REVIEW_DELIVERY_REMOVE_ANIMATION: {
        openxml_cmd_deck_remove_animation_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_FLAT_OPEN_FLAT_OPC: {
        openxml_cmd_package_open_flat_opc_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_FLAT_SAVE_FLAT_OPC: {
        openxml_cmd_package_save_flat_opc_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_TEXT_REPLACE_TEXTBOX_TEXT: {
        openxml_cmd_word_replace_textbox_text_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_ADD_DOCUMENT_TASK: {
        openxml_cmd_word_add_document_task_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_REVIEW_UPDATE_DOCUMENT_TASK: {
        openxml_cmd_word_update_document_task_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_INSERT_DRAWING_TREE: {
        openxml_cmd_word_insert_drawing_tree_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MEDIA_FORMAT_DRAWING: {
        openxml_cmd_word_format_drawing_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_MATH_INSPECT_OMML: {
        openxml_cmd_word_inspect_omml_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_WORD_STORIES_READ_STORY: {
        openxml_cmd_word_read_story_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_DECK_READER_READ_SLIDE: {
        openxml_cmd_deck_read_slide_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    case OPENXML_OP_PACKAGE_LIVE_PATCH_INTENT: {
        openxml_cmd_package_patch_intent_t req{};
        if (!decode(*parsed, req, storage)) return OPENXML_ERR_INVALID_ARGUMENT;
        return call.run(req);
    }
    default: return OPENXML_ERR_UNSUPPORTED_REQUIRED;
    }
}
} // namespace openxml::protocol
