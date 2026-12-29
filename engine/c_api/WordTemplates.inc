namespace word_input {
// Materialize only the borrowed scalar bindings. Path bytes and formatted
// numbers live in the staging arena for the duration of the command.
struct Bindings {
    openxml_doc_t& doc;
    ox::SlabArena arena;
    ox::Vec<ox::WordBinding> fields;
    ox::Vec<ox::WordRecord> records;
    explicit Bindings(openxml_doc_t& owner) noexcept : doc(owner), arena(owner.env.memory, Budget::staging),
        fields(owner.env.memory, Budget::staging), records(owner.env.memory, Budget::staging) {}

    // The ABI already checked preorder and depth. Advance the cursor once
    // through each subtree, even for wide dictionaries or arrays of records.
    int flatten(const Tree& tree, uint32_t& cursor, Text prefix) noexcept {
        const auto root = cursor++;
        uint32_t ordinal = 0;
        ox::Vec<Text> keys(doc.env.memory, Budget::staging);
        while (cursor < tree.nodes.len) {
            if (doc.cancel.requested()) return OPENXML_ERR_CANCELLED;
            const auto& node = item<Node>(tree.nodes, cursor);
            if (node.parent_idx != root) break;
            char number[16];
            Text key = vt_key(tree, node);
            if (key.empty()) {
                auto [end, ec] = std::to_chars(number, number + sizeof(number), ordinal++);
                if (ec != std::errc{}) return bad;
                key = Text(number, end - number);
            } else if (!keys.push(key)) return full;
            if (!prefix.empty()) {
                if (prefix.size() >= UINT32_MAX - key.size()) return full;
                auto mem = arena.take(prefix.size() + key.size() + 1, 1);
                if (!mem) return status(mem.error());
                auto p = static_cast<char*>(*mem);
                std::memcpy(p, prefix.data(), prefix.size());
                p[prefix.size()] = '.';
                std::memcpy(p + prefix.size() + 1, key.data(), key.size());
                key = Text(p, prefix.size() + key.size() + 1);
            }
            if (node.kind == OPENXML_VALUE_KIND_OBJECT || node.kind == OPENXML_VALUE_KIND_ARRAY) {
                if (int e = flatten(tree, cursor, key)) return e;
                continue;
            }
            Text value;
            if (int e = vt_scalar_to_text(tree, node, arena, value)) return e;
            if (!fields.push({key, value})) return full;
            ++cursor;
        }
        if (keys.size() > 1) {
            std::sort(keys.data(), keys.data() + keys.size());
            for (size_t i = 1; i < keys.size(); ++i) if (keys[i-1] == keys[i]) return bad;
        }
        return 0;
    }

    int record(const Tree& t, uint32_t& index, ox::WordRecord& result, bool fold) noexcept {
        if (item<Node>(t.nodes, index).kind != OPENXML_VALUE_KIND_OBJECT) return bad;
        const auto start = fields.size();
        if (int e = flatten(t, index, {})) return e;
        if (fields.size() == start) { result = {}; return 0; }
        auto row = std::span(fields.data() + start, fields.size() - start);
        if (fold) for (auto& f : row) {
            auto bytes = arena.take(f.key.size(), 1);
            if (!bytes) return status(bytes.error());
            auto key = static_cast<char*>(*bytes);
            std::transform(f.key.begin(), f.key.end(), key,
                [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
            f.key = Text(key, f.key.size());
        }
        std::sort(row.begin(), row.end(), [](auto& a, auto& b) { return a.key < b.key; });
        for (size_t i = 1; i < row.size(); ++i)
            if (row[i - 1].key == row[i].key) return bad;
        result = row;
        return 0;
    }

    int rows(const Tree& t, uint32_t index, std::span<const ox::WordRecord>& result, bool fold) noexcept {
        if (item<Node>(t.nodes, index).kind != OPENXML_VALUE_KIND_ARRAY) return bad;
        const auto start = records.size();
        auto cursor = index + 1;
        while (cursor < t.nodes.len && item<Node>(t.nodes, cursor).parent_idx == index) {
            ox::WordRecord row;
            if (int code = record(t, cursor, row, fold)) return code;
            if (!records.push(row)) return full;
        }
        result = std::span(records.data(), records.size()).subspan(start);
        return 0;
    }
};

int word_templates_fill_template(openxml_doc_t& doc, const openxml_cmd_word_fill_template_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordTemplateFill edit{};
    if (b.has(2)) edit.opening = text(r.open_delimiter);
    if (b.has(3)) edit.closing = text(r.close_delimiter);
    if (edit.opening.empty() || edit.closing.empty()) return bad;
    if (b.has(4)) { edit.strict = true; edit.expected = r.expected_count; }
    Bindings data(doc), rows(doc);
    ox::Vec<ox::WordTemplateTable> tables(doc.env.memory, Budget::staging);
    if (b.has(0)) {
        uint32_t cursor = 0;
        if (int e = data.record(*r.data, cursor, edit.data, false)) return e;
    }
    if (b.has(1)) {
        // Spans captured by earlier rows must survive all subsequent inserts.
        if (!rows.fields.reserve(r.tables->nodes.len) || !rows.records.reserve(r.tables->nodes.len)) return full;
        if (int e = children(*r.tables, 0, [&](Field f) -> int {
            if (f.key.contains('.')) return bad;
            ox::WordTemplateTable table{f.key, {}};
            if (int code = rows.rows(*r.tables, f.index, table.rows, false)) return code;
            return tables.push(table) ? 0 : full;
        })) return e;
        edit.tables = {tables.data(), tables.size()};
    }
    return receipt(doc, out, doc.fill_word_template(doc.active_writer, edit));
}

int word_templates_mail_merge(openxml_doc_t& doc, const openxml_cmd_word_mail_merge_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordMailMerge edit{};
    if (b.has(0)) {
        edit.preview = text(r.kind) == "preview";
        if (!edit.preview && text(r.kind) != "execute") return bad;
    }
    if (b.has(2)) {
        edit.keep_empty = text(r.empty_region) == "keep";
        if (!edit.keep_empty && text(r.empty_region) != "remove") return bad;
    }
    if (b.has(3)) edit.unmatched = text(r.unmatched_field);
    if (edit.unmatched != "keep" && edit.unmatched != "blank" && edit.unmatched != "remove") return bad;
    if (b.has(4)) edit.max_records = r.max_records;
    if (b.has(5)) edit.max_blocks = r.max_expanded_blocks;
    if (!edit.max_records || !edit.max_blocks) return bad;
    Bindings data(doc);
    if (!data.fields.reserve(r.data->nodes.len)) return full;
    if (int e = data.rows(*r.data, 0, edit.records, true)) return e;
    ox::Vec<ox::WordMergeRegion> regions(doc.env.memory, Budget::staging);
    if (b.has(1)) {
        if (int e = children(*r.regions, 0, [&](Field f) -> int {
            if (f.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
            ox::WordMergeRegion region{};
            if (int code = children(f.tree, f.index, [&](Field v) {
                if (v.key == "name") return v.str(region.name) ? 0 : bad;
                if (v.key == "start_bookmark") return v.str(region.start) ? 0 : bad;
                if (v.key == "end_bookmark") return v.str(region.end) ? 0 : bad;
                if (v.key == "repeat") return v.str(region.repeat) ? 0 : bad;
                return bad;
            })) return code;
            if (region.start.empty() || region.end.empty()) return bad;
            if (region.repeat.empty()) region.repeat = "auto";
            if (region.repeat != "auto" && region.repeat != "table_row" && region.repeat != "paragraph_range")
                return bad;
            return regions.push(region) ? 0 : full;
        })) return e;
        edit.regions = {regions.data(), regions.size()};
    }
    return receipt(doc, out, doc.merge_word_records(doc.active_writer, edit));
}

int word_templates_add_content_control(openxml_doc_t& doc, const openxml_cmd_word_add_content_control_t& r,
                                       void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordControl edit{};
    edit.tag = text(r.tag);
    edit.alias = b.has(0) ? text(r.alias) : edit.tag;
    edit.kind = b.has(1) ? text(r.kind) : Text("text");
    if (b.has(2)) edit.value = text(r.text);
    ox::Vec<ox::WordBinding> items(doc.env.memory, Budget::staging);
    if (b.has(3)) {
        if (edit.kind != "dropdown" && edit.kind != "combobox") return bad;
        if (int e = children(*r.items, 0, [&](Field f) -> int {
            ox::WordBinding option{};
            if (f.node.kind == OPENXML_VALUE_KIND_TEXT) {
                if (!f.str(option.key)) return bad;
                option.value = option.key;
            } else if (f.node.kind == OPENXML_VALUE_KIND_OBJECT) {
                if (int code = children(f.tree, f.index, [&](Field v) {
                    if (v.key == "display_text") return v.str(option.value) ? 0 : bad;
                    if (v.key == "value") return v.str(option.key) ? 0 : bad;
                    return bad;
                })) return code;
                if (option.key.empty()) return bad;
                if (option.value.empty()) option.value = option.key;
            } else return bad;
            for (size_t i = 0; i < items.size(); ++i) if (items[i].key == option.key) return bad;
            return items.push(option) ? 0 : full;
        })) return e;
        edit.items = {items.data(), items.size()};
    }
    if (!b.has(2)) {
        if (!edit.items.empty()) edit.value = items[0].value;
        else edit.value = edit.kind == "checkbox" ? Text("☐") : Text("Click to enter text");
    }
    return receipt(doc, out, doc.add_word_control(doc.active_writer, edit));
}

int word_templates_fill_content_control(openxml_doc_t& doc, const openxml_cmd_word_fill_content_control_t& r,
                                        void* out) noexcept {
    Bits b{r.present_bits[0]};
    ox::WordControl edit{};
    if (b.has(0)) edit.tag = text(r.tag);
    if (b.has(1)) edit.alias = text(r.alias);
    if (b.has(2)) { edit.strict = true; edit.expected = r.expected_count; }
    ox::SlabArena arena(doc.env.memory, Budget::staging);
    if (int e = vt_scalar_to_text(*r.value, item<Node>(r.value->nodes, 0), arena, edit.value)) return e;
    return receipt(doc, out, doc.fill_word_control(doc.active_writer, edit));
}

int word_templates_manage_custom_xml(openxml_doc_t& doc, const openxml_cmd_word_manage_custom_xml_t& r,
                                     void* out) noexcept {
    Bits b{r.present_bits[0]};
    Text xml;
    ox::String data(doc.env.memory, Budget::staging);
    if (b.has(0)) xml = text(r.xml);
    if (b.has(1)) {
        if (r.data.elem_stride == 1) xml = {static_cast<const char*>(r.data.ptr), r.data.len};
        else {
            if (!data.reserve(r.data.len)) return full;
            for (uint32_t i = 0; i < r.data.len; ++i) if (!data.push(item<char>(r.data, i))) return full;
            xml = {data.data(), data.size()};
        }
    }
    return receipt(doc, out, doc.word_custom_xml(doc.active_writer, xml));
}
} // namespace word_input
using word_input::word_templates_add_content_control;
using word_input::word_templates_fill_content_control;
using word_input::word_templates_fill_template;
using word_input::word_templates_mail_merge;
using word_input::word_templates_manage_custom_xml;
