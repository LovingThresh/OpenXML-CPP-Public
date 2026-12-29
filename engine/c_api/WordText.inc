// Decode checked ABI trees into borrowed, value-only Word domain inputs.
namespace word_input {
using Edit = ox::WordTextEdit;
using Kind = Edit::Kind;
using Tree = openxml_value_tree_t;
using Node = openxml_value_node_t;
constexpr int bad = OPENXML_ERR_INVALID_ARGUMENT;
constexpr int full = OPENXML_ERR_BUDGET_EXCEEDED;

inline bool valid_review_label(Text s) noexcept {
    for (unsigned char c : s) {
        if (c < 0x20u || c == 0x7fu) return false;
    }
    return true;
}

struct Field {
    const Tree& tree;
    uint32_t index;
    const Node& node;
    Text key;
    bool str(Text& dest, bool allow_empty = false) const noexcept {
        if (node.kind != OPENXML_VALUE_KIND_TEXT || !dest.empty()) return false;
        dest = vt_text(tree, node);
        return allow_empty || !dest.empty();
    }
    bool flag(uint8_t& dest) const noexcept {
        if (node.kind != OPENXML_VALUE_KIND_BOOL || dest) return false;
        dest = node.integer_value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO;
        return true;
    }
    bool positive(uint32_t& dest, bool zero = false) const noexcept {
        if (node.kind != OPENXML_VALUE_KIND_INTEGER || node.integer_value < (zero ? 0 : 1) ||
            node.integer_value > UINT32_MAX) return false;
        dest = static_cast<uint32_t>(node.integer_value);
        return true;
    }
    bool points(int32_t& dest, double min = 0, double max = 1584, double scale = 100) const noexcept {
        if (node.kind != OPENXML_VALUE_KIND_INTEGER && node.kind != OPENXML_VALUE_KIND_NUMBER) return false;
        const double n = node.kind == OPENXML_VALUE_KIND_INTEGER ? double(node.integer_value) : node.number_value;
        if (!std::isfinite(n) || n < min || n > max) return false;
        dest = static_cast<int32_t>(std::round(n * scale));
        return true;
    }
};

template<class F>
int children(const Tree& t, uint32_t root, F visit) noexcept {
    for (uint32_t i = root + 1; i < t.nodes.len; ++i) {
        auto& n = item<Node>(t.nodes, i);
        if (n.parent_idx < root) break;
        if (n.parent_idx != root) continue;
        const auto key = vt_key(t, n);
        if (!key.empty()) {
            // Objects in this grammar have a small, bounded set of valid keys.
            for (uint32_t j = root + 1; j < i; ++j) {
                auto& prev = item<Node>(t.nodes, j);
                if (prev.parent_idx == root && vt_key(t, prev) == key) return bad;
            }
        }
        if (auto e = visit(Field{t, i, n, key})) return e;
    }
    return 0;
}

bool run_field(ox::WordRunFormat& f, const Field& v) noexcept {
    auto k = v.key;
    if (k == "bold") return v.flag(f.bold);
    if (k == "italic") return v.flag(f.italic);
    if (k == "strike") return v.flag(f.strike);
    if (k == "hidden") return v.flag(f.hidden);
    if (k == "font") return v.str(f.font);
    if (k == "east_asia_font") return v.str(f.east_asia);
    if (k == "complex_script_font") return v.str(f.complex);
    if (k == "style" || k == "character_style") return v.str(f.style);
    if (k == "underline") {
        if (v.node.kind != OPENXML_VALUE_KIND_BOOL) return v.str(f.underline);
        f.underline = v.node.integer_value ? "single" : "none";
        return true;
    }
    if (k == "highlight") return v.str(f.highlight);
    if (k == "vertical_alignment") return v.str(f.vertical);
    if (k == "size_pt") return !f.size && v.points(f.size, 1, 1638);
    if (k == "character_spacing_pt" && !f.has_spacing)
        return f.has_spacing = v.points(f.spacing, -1584);
    if (k == "color" && !f.has_color) {
        Text color;
        if (!v.str(color)) return false;
        if (color.starts_with('#')) color.remove_prefix(1);
        if (color.size() != 6) return false;
        uint32_t rgb{};
        auto [p, e] = std::from_chars(color.data(), color.data() + color.size(), rgb, 16);
        if (e != std::errc{} || p != color.data() + color.size()) return false;
        f.has_color = true;
        f.color = (rgb << 8) | 255;
        return true;
    }
    return false;
}

struct Input {
    openxml_doc_t& doc;
    Edit opt;
    ox::Vec<ox::WordRun> runs, prepend, append;
    ox::Vec<ox::WordTabStopSpec> tabs;
    ox::Vec<Text> strings;
    ox::Vec<ox::WordStyleMapping> styles;
    ox::WordRun plain{};
    explicit Input(openxml_doc_t& d, Kind k) noexcept : doc(d), opt{k}, runs(d.env.memory, Budget::staging),
        prepend(d.env.memory, Budget::staging), append(d.env.memory, Budget::staging),
        tabs(d.env.memory, Budget::staging), strings(d.env.memory, Budget::staging),
        styles(d.env.memory, Budget::staging) {}

    int paragraph(const Tree& t, uint32_t root = 0) noexcept {
        auto& f = opt.paragraph;
        return children(t, root, [&](Field v) -> int {
            const auto k = v.key;
            bool ok = false;
            if (k == "alignment") ok = v.str(f.alignment);
            else if (k == "keep_next") ok = v.flag(f.keep_next);
            else if (k == "keep_lines") ok = v.flag(f.keep_lines);
            else if (k == "widow_control") ok = v.flag(f.widow_control);
            else if (k == "page_break_before") ok = v.flag(f.page_break);
            else if (k == "borders") ok = v.str(f.borders);
            else if (k == "space_before_pt") ok = v.points(f.before);
            else if (k == "space_after_pt") ok = v.points(f.after);
            else if (k == "indent_left_pt") ok = v.points(f.left);
            else if (k == "indent_right_pt") ok = v.points(f.right);
            else if (k == "first_line_pt") ok = v.points(f.first_line);
            else if (k == "hanging_pt") ok = v.points(f.hanging);
            else if (k == "line_spacing") ok = v.points(f.line, 0.01, 100, 1200);
            else if (k == "num_id" && !f.numbered) ok = f.numbered = v.positive(f.num_id);
            else if (k == "ilvl" && !f.has_level) ok = f.has_level = v.positive(f.level, true);
            else if (k == "suppress_numbering" && !f.suppress) {
                uint8_t flag{};
                ok = v.flag(flag);
                f.suppress = flag == OPENXML_TRIBOOL_YES;
            } else if (k == "tab_stops" && v.node.kind == OPENXML_VALUE_KIND_ARRAY) {
                if (int e = children(t, v.index, [&](Field a) -> int {
                    if (a.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
                    ox::WordTabStopSpec tab{};
                    bool pos = false;
                    if (int code = children(t, a.index, [&](Field b) -> int {
                        if (b.key == "position_pt") return (pos = b.points(tab.position_pt100)) ? 0 : bad;
                        if (b.key == "alignment") return b.str(tab.alignment) ? 0 : bad;
                        if (b.key == "leader") return b.str(tab.leader) ? 0 : bad;
                        return bad;
                    })) return code;
                    if (!pos) return bad;
                    if (tab.alignment.empty()) tab.alignment = "left";
                    return tabs.push(tab) ? 0 : full;
                })) return e;
                f.tabs = {tabs.data(), tabs.size()};
                ok = !f.tabs.empty();
            }
            return ok ? 0 : bad;
        });
    }

    int parse_runs(const Tree& tree, ox::Vec<ox::WordRun>& out, uint32_t root = 0) noexcept {
        if (tree.nodes.len < 2) return bad;
        return children(tree, root, [&](Field v) -> int {
            if (v.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
            ox::WordRun r{};
            bool seen = false;
            if (int e = children(tree, v.index, [&](Field a) -> int {
                if (a.key == "text") return (seen = a.str(r.text, true)) ? 0 : bad;
                return run_field(r.format, a) ? 0 : bad;
            })) return e;
            if (!seen) return bad;
            return out.push(r) ? 0 : full;
        });
    }

    int content(bool has_text, const openxml_str_t& text_arg, const Tree* tree) noexcept {
        if (has_text && tree) return bad;
        if (has_text) {
            plain.text = text(text_arg);
            opt.runs = {&plain, 1};
        } else if (tree) {
            if (int e = parse_runs(*tree, runs)) return e;
            opt.runs = {runs.data(), runs.size()};
        }
        return 0;
    }

    int selector(const Tree& t) noexcept {
        opt.single = true;
        if (int e = children(t, 0, [&](Field a) -> int {
            if (a.key == "text") return a.str(opt.old) ? 0 : bad;
            if (a.key == "occurrence") return a.positive(opt.occurrence) ? 0 : bad;
            if (a.key == "match_case") {
                uint8_t flag{};
                if (!a.flag(flag)) return bad;
                opt.match_case = flag == OPENXML_TRIBOOL_YES;
                return 0;
            }
            return bad;
        })) return e;
        return opt.old.empty() ? bad : 0;
    }
    int execute(void* out) noexcept {
        if (!opt.author.empty() && (!opt.track || !valid_review_label(opt.author))) return bad;
        if (!opt.position.empty() && opt.position != "before" && opt.position != "after") return bad;
        if (opt.position == "before" && opt.anchor.empty()) return bad;
        auto res = doc.edit_word_text(doc.active_writer, opt);
        if (!res) return status(res.error());
        *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
        return 0;
    }
};

struct Bits {
    uint64_t bits;
    bool has(unsigned bit) const noexcept { return bits & (UINT64_C(1) << bit); }
    bool read(unsigned bit, const openxml_str_t& value, Text& target) const noexcept {
        if (!has(bit)) return true;
        if (!target.empty() || !value.byte_len) return false;
        target = text(value);
        return true;
    }
    bool yes(unsigned bit, const uint8_t& flag) const noexcept {
        return has(bit) && flag == OPENXML_TRIBOOL_YES;
    }
};

int word_text_add_paragraph(openxml_doc_t& doc, const openxml_cmd_word_add_paragraph_t& r, void* out) noexcept {
    Input input(doc, Kind::Add);
    auto& o = input.opt;
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.anchor, o.anchor) || !b.read(1, r.position, o.position) ||
        !b.read(4, r.style, o.paragraph.style) || !b.read(6, r.author, o.author)) return bad;
    if (int e = input.content(b.has(2), r.text, b.has(3) ? r.runs : nullptr)) return e;
    if (b.has(5)) if (int e = input.paragraph(*r.paragraph_format)) return e;
    o.track = b.yes(7, r.track_revisions);
    return input.execute(out);
}

int word_text_add_heading(openxml_doc_t& doc, const openxml_cmd_word_add_heading_t& r, void* out) noexcept {
    Input input(doc, Kind::Heading);
    Bits b{r.present_bits[0]};
    if (!b.read(2, r.anchor, input.opt.anchor) || !b.read(3, r.position, input.opt.position) ||
        r.level < 1 || r.level > 9) return bad;
    input.opt.level = r.level;
    if (int e = input.content(b.has(0), r.text, b.has(1) ? r.runs : nullptr)) return e;
    return input.execute(out);
}

int word_text_set_text(openxml_doc_t& doc, const openxml_cmd_word_set_text_t& r, void* out) noexcept {
    Input input(doc, Kind::Set);
    auto& o = input.opt;
    Bits b{r.present_bits[0]};
    if (!(b.bits & 30) || !b.read(0, r.expected_content_hash, o.hash) || !b.read(5, r.author, o.author)) return bad;
    o.block = text(r.block_id);
    if (int e = input.content(b.has(1), r.text, b.has(2) ? r.runs : nullptr)) return e;
    if (b.has(3)) if (int e = input.parse_runs(*r.prepend_runs, input.prepend)) return e;
    if (b.has(4)) if (int e = input.parse_runs(*r.append_runs, input.append)) return e;
    o.prepend = {input.prepend.data(), input.prepend.size()};
    o.append = {input.append.data(), input.append.size()};
    o.track = b.yes(6, r.track_revisions);
    return input.execute(out);
}

int word_text_replace_text(openxml_doc_t& doc, const openxml_cmd_word_replace_text_t& r, void* out) noexcept {
    Input input(doc, Kind::Replace);
    auto& o = input.opt;
    Bits b{r.present_bits[0]};
    if (!b.read(1, r.block_id, o.block) || !b.read(2, r.expected_content_hash, o.hash) ||
        !b.read(4, r.author, o.author)) return bad;
    if (b.has(0)) {
        if (b.has(1) || b.has(3) || b.has(5) || b.has(6) || b.has(7)) return bad;
        if (int e = input.selector(*r.text_occurrence)) return e;
    } else {
        if (!b.has(3) || (b.has(2) && !b.has(1))) return bad;
        o.old = text(r.old);
        if (b.has(5)) { o.has_expected = true; o.expected = r.expected_count; }
        if (b.has(6) && !(o.cap = r.max_replacements)) return bad;
        o.match_case = !b.has(7) || r.match_case != OPENXML_TRIBOOL_NO;
    }
    o.replacement = text(r.replacement);
    o.escapes = b.yes(8, r.interpret_escapes);
    o.track = b.yes(9, r.track_revisions);
    return input.execute(out);
}

int word_text_replace_textbox_text(openxml_doc_t& doc, const openxml_cmd_word_replace_textbox_text_t& r, void* out) noexcept {
    Input input(doc, Kind::Textbox);
    auto& o = input.opt;
    o.shape = text(r.shape_locator);
    o.old = text(r.old);
    o.replacement = text(r.replacement);
    o.match_case = !(r.present_bits[0] & 1) || r.match_case != OPENXML_TRIBOOL_NO;
    return input.execute(out);
}

int word_text_format_text_range(openxml_doc_t& doc, const openxml_cmd_word_format_text_range_t& r, void* out) noexcept {
    Input input(doc, Kind::Format);
    auto& o = input.opt;
    auto& f = o.format;
    auto& p = o.paragraph;
    Bits b{r.present_bits[0]};
    if (b.has(0) == b.has(1) || !b.read(1, r.block_id, o.block) || !b.read(2, r.expected_content_hash, o.hash))
        return bad;
    if (b.has(0)) {
        if (int e = input.selector(*r.text_occurrence)) return e;
    }
    if (b.has(16)) {
        if (!b.has(0)) return bad;
        for (uint32_t i = 1; i < r.text_occurrence->nodes.len; ++i)
            if (vt_key(*r.text_occurrence, item<Node>(r.text_occurrence->nodes, i)) == "match_case") return bad;
        o.match_case = r.match_case != OPENXML_TRIBOOL_NO;
    }
    if (int e = children(*r.format, 0, [&](Field v) { return run_field(f, v) ? 0 : bad; })) return e;
    if (b.has(3)) if (int e = input.paragraph(*r.paragraph_format)) return e;
    if (!b.read(4, r.underline, f.underline) || !b.read(5, r.font, f.font) ||
        !b.read(6, r.east_asia_font, f.east_asia) || !b.read(7, r.complex_script_font, f.complex) ||
        !b.read(8, r.highlight, f.highlight) || !b.read(9, r.vertical_alignment, f.vertical) ||
        !b.read(10, r.borders, p.borders)) return bad;
    if (b.has(11)) {
        if (f.has_color || (r.color_rgba8 & 255) != 255) return bad;
        f.has_color = true;
        f.color = r.color_rgba8;
    }
    if (b.has(12)) {
        if (f.size || r.size_pt100 < 100 || r.size_pt100 > 163800) return bad;
        f.size = r.size_pt100;
    }
    if (b.has(13)) {
        if (f.has_spacing || r.character_spacing_pt100 < -158400 || r.character_spacing_pt100 > 158400) return bad;
        f.has_spacing = true;
        f.spacing = r.character_spacing_pt100;
    }
    if (b.has(14)) {
        if (p.numbered) return bad;
        p.numbered = true;
        p.num_id = r.num_id;
    }
    if (b.has(15)) {
        if (p.has_level) return bad;
        p.has_level = true;
        p.level = r.ilvl;
    }
    auto flag = [&](unsigned bit, const uint8_t& src, uint8_t& dst) {
        if (!b.has(bit)) return true;
        if (dst) return false;
        dst = src;
        return true;
    };
    if (!flag(17, r.bold, f.bold) || !flag(18, r.italic, f.italic) || !flag(19, r.strike, f.strike) ||
        !flag(20, r.hidden, f.hidden) || !flag(21, r.page_break_before, p.page_break)) return bad;
    if (b.has(22)) {
        if (p.suppress) return bad;
        p.suppress = b.yes(22, r.suppress_numbering);
    }
    if (r.format->nodes.len == 1 && !(b.bits & ~UINT64_C(0x1000f)) &&
        (!b.has(3) || r.paragraph_format->nodes.len == 1)) return bad;
    return input.execute(out);
}

int word_text_apply_style(openxml_doc_t& doc, const openxml_cmd_word_apply_style_t& r, void* out) noexcept {
    Input input(doc, Kind::Style);
    Bits b{r.present_bits[0]};
    if (b.has(0) == b.has(1)) return bad;
    if (b.has(0)) {
        if (!r.block_id.byte_len) return bad;
        input.opt.block = text(r.block_id);
    } else {
        if (!r.block_ids.len) return bad;
        for (uint32_t i = 0; i < r.block_ids.len; ++i) {
            auto id = text(item<openxml_str_t>(r.block_ids, i));
            if (id.empty()) return bad;
            if (!input.strings.push(id)) return full;
        }
        input.opt.ids = {input.strings.data(), input.strings.size()};
    }
    input.opt.paragraph.style = text(r.style);
    input.opt.clear = b.yes(2, r.clear_direct_formatting);
    return input.execute(out);
}

int word_text_add_list(openxml_doc_t& doc, const openxml_cmd_word_add_list_t& r, void* out) noexcept {
    Input input(doc, Kind::List);
    Bits b{r.present_bits[0]};
    auto& o = input.opt;
    if (!b.read(0, r.kind, o.list_kind) || !b.read(1, r.number_format, o.number_format) ||
        !b.read(2, r.anchor, o.anchor) || !b.read(3, r.position, o.position)) return bad;
    if (b.has(4)) o.start = r.start;
    ox::Vec<ox::WordListItem> items(doc.env.memory, Budget::staging);
    if (int e = children(*r.items, 0, [&](Field a) -> int {
        ox::WordListItem item{};
        if (a.node.kind == OPENXML_VALUE_KIND_OBJECT) {
            bool has_text = false;
            if (int code = children(*r.items, a.index, [&](Field v) -> int {
                if (v.key == "text") return (has_text = v.str(item.text, true)) ? 0 : bad;
                if (v.key == "level") return v.positive(item.level, true) && item.level <= 8 ? 0 : bad;
                if (v.key != "runs" || v.node.kind != OPENXML_VALUE_KIND_ARRAY) return bad;
                item.first = static_cast<uint32_t>(input.runs.size());
                if (int rc = input.parse_runs(*r.items, input.runs, v.index)) return rc;
                item.count = static_cast<uint32_t>(input.runs.size()) - item.first;
                return item.count ? 0 : bad;
            })) return code;
            if (has_text == bool(item.count)) return bad;
        } else if (!a.str(item.text, true)) return bad;
        return items.push(item) ? 0 : full;
    })) return e;
    o.items = {items.data(), items.size()};
    o.runs = {input.runs.data(), input.runs.size()};
    if (o.items.empty()) return bad;
    return input.execute(out);
}

int word_text_add_markdown(openxml_doc_t& doc, const openxml_cmd_word_add_markdown_t& r, void* out) noexcept {
    Input input(doc, Kind::Markdown);
    Bits b{r.present_bits[0]};
    auto& o = input.opt;
    if (!b.read(1, r.anchor, o.anchor) || !b.read(2, r.position, o.position)) return bad;
    o.markdown = text(r.markdown);
    if (b.has(0)) {
        if (int e = children(*r.style_map, 0, [&](Field a) -> int {
            Text value;
            if (!a.str(value)) return bad;
            return input.styles.push({a.key, value}) ? 0 : full;
        })) return e;
        o.styles = {input.styles.data(), input.styles.size()};
    }
    return input.execute(out);
}

int word_text_manage_hyperlinks(openxml_doc_t& doc, const openxml_cmd_word_manage_hyperlinks_t& r, void* out) noexcept {
    Input input(doc, Kind::Hyperlink);
    auto& o = input.opt;
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.block_id, o.block) || !b.read(1, r.url, o.url) ||
        !b.read(2, r.anchor, o.link_anchor) || !b.read(3, r.text, o.label) ||
        !b.read(5, r.new_anchor, o.new_link_anchor)) return bad;
    auto action = b.has(4) ? r.action : OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_LIST;
    o.list_links = action == OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_LIST;
    o.update_link_anchor = action == OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_UPDATE_ANCHOR;
    if (o.update_link_anchor) {
        if (!b.has(2) || !b.has(5) || b.has(1) || b.has(3)) return bad;
    } else if (b.has(5) || (o.list_links ? (b.bits & 14) != 0 : (!b.has(3) || b.has(1) == b.has(2) ||
        b.has(1) != (action == OPENXML_WORD_ACTION_MANAGE_HYPERLINKS_ADD_EXTERNAL)))) return bad;
    return input.execute(out);
}

int word_structure_split_paragraph(openxml_doc_t& doc, const openxml_cmd_word_split_paragraph_t& r, void* out) noexcept {
    Input input(doc, Kind::Split);
    auto& o = input.opt;
    Bits b{r.present_bits[0]};
    o.block = text(r.block_id);
    if (!b.read(1, r.second_style, o.paragraph.style) || !b.read(4, r.expected_content_hash, o.hash)) return bad;
    if (b.has(0)) {
        auto policy = text(r.bookmark_split_policy);
        if (policy != "clamp_to_first" && policy != "keep_span") return bad;
        o.clamp = policy == "clamp_to_first";
    }
    if (b.has(2)) if (int e = input.paragraph(*r.second_paragraph_format)) return e;
    if (b.has(3)) if (int e = input.parse_runs(*r.second_prepend_runs, input.prepend)) return e;
    o.prepend = {input.prepend.data(), input.prepend.size()};
    if (b.has(5)) o.break_index = r.break_index;
    return input.execute(out);
}
} // namespace word_input
using word_input::word_text_add_paragraph;
using word_input::word_text_add_heading;
using word_input::word_text_set_text;
using word_input::word_text_replace_text;
using word_input::word_text_replace_textbox_text;
using word_input::word_text_format_text_range;
using word_input::word_text_apply_style;
using word_input::word_text_add_list;
using word_input::word_text_add_markdown;
using word_input::word_text_manage_hyperlinks;
using word_input::word_structure_split_paragraph;
