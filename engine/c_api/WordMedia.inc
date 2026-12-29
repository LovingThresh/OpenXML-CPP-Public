// ABI decoding only. All package changes are staged together in the Word domain.
namespace word_input {
using Media = ox::WordMediaEdit;
using Drawing = ox::WordDrawing;
using Box = ox::WordDrawingBox;

static bool bounds(Box& b, const openxml_bounds_t& src) noexcept {
    if (b.present || !src.present_bits[0]) return false;
    b.present = static_cast<uint8_t>(src.present_bits[0]);
    if (b.present & 1) b.x = src.left_emu;
    if (b.present & 2) b.y = src.top_emu;
    if (b.present & 4) b.width = src.width_emu;
    if (b.present & 8) b.height = src.height_emu;
    return true;
}

static int coordinates(const Field& field, Box& b) noexcept {
    if (field.node.kind != OPENXML_VALUE_KIND_OBJECT || b.present) return bad;
    return children(field.tree, field.index, [&](Field a) -> int {
        if (a.node.kind != OPENXML_VALUE_KIND_INTEGER) return bad;
        auto value = a.node.integer_value;
        if (a.key == "left_emu") { b.x = value; b.present |= 1; }
        else if (a.key == "top_emu") { b.y = value; b.present |= 2; }
        else if (a.key == "width_emu") { b.width = value; b.present |= 4; }
        else if (a.key == "height_emu") { b.height = value; b.present |= 8; }
        else return bad;
        return 0;
    });
}

static int edges(const Tree& t, uint32_t root, int32_t (&values)[4], bool crop) noexcept {
    unsigned seen = 0;
    return children(t, root, [&](Field a) -> int {
        auto key = a.key;
        if (crop && key.ends_with("_pct100k")) key.remove_suffix(8);
        int i = key == "left" ? 0 : key == "top" ? 1 : key == "right" ? 2 : key == "bottom" ? 3 : -1;
        if (i < 0 || (seen & (1u << i))) return bad;
        seen |= 1u << i;
        if (crop) return a.points(values[i], -100000, 100000, 1) ? 0 : bad;
        return a.points(values[i], 0, 1584, 12700) ? 0 : bad;
    });
}

static int validate_drawing(Drawing& d, bool nested, bool edit) noexcept {
    auto& b = d.box;
    if (!(b.present & 4)) b.width = 2286000;
    if (!(b.present & 8)) b.height = 914400;
    if (b.x < INT32_MIN || b.x > INT32_MAX || b.y < INT32_MIN || b.y > INT32_MAX ||
        b.width <= 0 || b.width > INT32_MAX || b.height <= 0 || b.height > INT32_MAX) return bad;
    if (edit) {
        if (!b.present && d.source.empty()) return bad;
        if (d.source.empty() && (!d.fallback.empty() || !d.svg.empty())) return bad;
        return 0;
    }
    if (d.kind.empty()) d.kind = d.preset.empty() ? "textbox" : "shape";
    if (d.kind == "text_box") d.kind = "textbox";
    if (d.kind == "picture") d.kind = "image";
    if (d.kind == "line") { d.kind = "shape"; d.preset = "line"; }
    const auto& s = d.style;
    if (d.kind != "image" && d.kind != "textbox" && d.kind != "shape" && d.kind != "group") return bad;
    if ((d.kind == "image") != !d.source.empty()) return bad;
    if (d.kind != "image" && (d.has_crop || !d.fallback.empty() || !d.svg.empty())) return bad;
    if ((nested || !d.floating) && (!s.align.empty() || !d.vertical_position.empty() || !d.wrap.empty() ||
        !d.horizontal_base.empty() || !d.vertical_base.empty() || d.behind || !d.layout_in_cell || !d.allow_overlap)) return bad;
    if ((!d.floating && (b.present & 3)) || ((b.present & 1) && !s.align.empty()) ||
        ((b.present & 2) && !d.vertical_position.empty())) return bad;
    if ((d.line == "none" || d.kind == "group" || d.kind == "image") &&
        (!s.compound.empty() || !s.cap.empty() || !s.head.empty() || !s.tail.empty() ||
         !s.dash.empty() || s.line_opacity >= 0 || d.line_width != 12700)) return bad;
    if (d.kind == "group" || d.kind == "image") {
        if (!d.preset.empty() || !d.line.empty() || !d.fill.empty() || d.count || !d.vertical.empty() ||
            !d.alignment.empty() || (d.kind == "group" && s.opacity >= 0)) return bad;
    }
    return status(ox::word::check_style(d.style));
}

static int execute_media(openxml_doc_t& doc, const Media& opt, void* out) noexcept {
    auto res = doc.edit_word_media(doc.active_writer, opt, &doc.last_captured_blob);
    if (!res) return status(res.error());
    *static_cast<openxml_edit_receipt_t*>(out) = {doc.revision, *res, 0};
    return 0;
}

struct DrawingInput {
    Input input;
    Media opt;
    ox::Vec<Drawing> drawings;
    ox::Vec<ox::WordDrawingParagraph> paragraphs;
    explicit DrawingInput(openxml_doc_t& d) noexcept : input(d, Kind::Add),
        drawings(d.env.memory, Budget::staging), paragraphs(d.env.memory, Budget::staging) {}

    int paragraph(Drawing& d, Text content, const Tree* runs, uint32_t root,
                  ox::WordParagraphFormat format = {}) noexcept {
        auto& dest = input.runs;
        const auto first = static_cast<uint32_t>(dest.size());
        if (runs) {
            if (int e = input.parse_runs(*runs, dest, root)) return e;
            if (first == dest.size()) return bad;
        } else if (!dest.push(ox::WordRun{content, {}})) return full;
        if (!d.count) d.first = static_cast<uint32_t>(paragraphs.size());
        ++d.count;
        return paragraphs.push({format, first, static_cast<uint32_t>(dest.size() - first)}) ? 0 : full;
    }

    int rich(Drawing& d, const Tree& t, uint32_t root) noexcept {
        if (int e = children(t, root, [&](Field a) -> int {
            if (a.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
            Input paragraph_input(input.doc, Kind::Add);
            auto& format = paragraph_input.opt.paragraph;
            Text body;
            bool plain = false;
            uint32_t runs{};
            if (int error = children(t, a.index, [&](Field field) -> int {
                if (field.key == "text") return (plain = field.str(body, true)) ? 0 : bad;
                if (field.key == "paragraph_format") {
                    if (field.node.kind != OPENXML_VALUE_KIND_OBJECT || !format.alignment.empty()) return bad;
                    if (auto e = paragraph_input.paragraph(t, field.index)) return e;
                    // Tab storage belongs to the paragraph input and cannot be borrowed after this call.
                    return paragraph_input.tabs.size() ? bad : 0;
                }
                if (field.key == "alignment") return field.str(format.alignment) ? 0 : bad;
                if (field.key == "style") return field.str(format.style) ? 0 : bad;
                if (field.key != "runs" || field.node.kind != OPENXML_VALUE_KIND_ARRAY) return bad;
                runs = field.index;
                return 0;
            })) return error;
            if (plain == bool(runs)) return bad;
            return paragraph(d, body, runs ? &t : nullptr, runs, format);
        })) return e;
        return d.count ? 0 : bad;
    }

    void defaults(const Drawing& d) noexcept {
        const auto& base = d.defaults;
        for (uint32_t j = d.first; j < d.first + d.count; ++j) {
            auto& p = paragraphs[j];
            if (p.format.alignment.empty()) p.format.alignment = d.alignment;
            for (uint32_t i = p.first; i < p.first + p.count; ++i) {
                auto& f = input.runs[i].format;
                if (!f.size) f.size = base.size;
                if (!f.bold) f.bold = base.bold;
                if (!f.italic) f.italic = base.italic;
                if (f.font.empty()) f.font = base.font;
                if (!f.has_color && base.has_color) { f.has_color = true; f.color = base.color; }
            }
        }
    }

    int node(const Tree& t, uint32_t root, unsigned depth, const openxml_bounds_t* box = nullptr) noexcept {
        if (depth > 32 || drawings.size() >= 65535) return bad;
        const auto index = static_cast<uint32_t>(drawings.size());
        Drawing d{};
        if (box && !bounds(d.box, *box)) return bad;
        if (!drawings.push(d)) return full;
        auto& s = d.style;
        uint32_t group{};
        bool insertion = false;
        if (int e = children(t, root, [&](Field v) -> int {
            auto k = v.key;
            if (k == "bounds") return coordinates(v, d.box);
            if (k == "source") return v.str(d.source) ? 0 : bad;
            if (k == "svg_source") return v.str(d.svg) ? 0 : bad;
            if (k == "fallback_source") return v.str(d.fallback) ? 0 : bad;
            if (!depth && k == "shape_locator") return v.str(opt.locator) ? 0 : bad;
            insertion = true;
            bool ok{};
            if (k == "children") {
                if (v.node.kind != OPENXML_VALUE_KIND_ARRAY) return bad;
                group = v.index;
                return 0;
            }
            if (k == "text" || k == "runs" || k == "paragraphs") {
                if (d.count) return bad;
                if (k == "text") {
                    Text content;
                    if (!v.str(content, true)) return bad;
                    return paragraph(d, content, nullptr, 0);
                }
                if (v.node.kind != OPENXML_VALUE_KIND_ARRAY) return bad;
                if (k == "runs") return paragraph(d, {}, &t, v.index);
                return rich(d, t, v.index);
            }
            if (k == "insets_pt" || k == "crop") {
                if (v.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
                if (k == "insets_pt") return edges(t, v.index, d.insets, false);
                d.has_crop = true;
                return edges(t, v.index, d.crop, true);
            }
            if (k == "floating" || k == "behind_doc" || k == "allow_overlap" || k == "layout_in_cell") {
                if (depth || v.node.kind != OPENXML_VALUE_KIND_BOOL) return bad;
                const bool flag = v.node.integer_value != 0;
                if (k == "floating") d.floating = flag;
                if (k == "behind_doc") d.behind = flag;
                if (k == "allow_overlap") d.allow_overlap = flag;
                if (k == "layout_in_cell") d.layout_in_cell = flag;
                return 0;
            }
            if (k == "kind") ok = v.str(d.kind);
            else if (k == "name") ok = v.str(d.name);
            else if (k == "alt_text") ok = v.str(d.alt);
            else if (k == "preset") ok = v.str(d.preset);
            else if (k == "wrap_mode") ok = v.str(d.wrap);
            else if (k == "fill") ok = v.str(d.fill);
            else if (k == "borders" || k == "line_color") ok = v.str(d.line);
            else if (k == "line_width_pt") ok = v.points(d.line_width, 0, 1584, 12700);
            else if (k == "rotation_deg") ok = v.points(d.rotation, -360, 360, 60000);
            else if (k == "vertical_alignment") ok = v.str(d.vertical);
            else if (k == "paragraph_alignment") ok = v.str(d.alignment);
            else if (k == "horizontal_relative_from") ok = v.str(d.horizontal_base);
            else if (k == "vertical_relative_from") ok = v.str(d.vertical_base);
            else if (k == "vertical_position") ok = v.str(d.vertical_position);
            else if (k == "alignment") ok = v.str(s.align);
            else if (k == "dash") ok = v.str(s.dash);
            else if (k == "line_cap") ok = v.str(s.cap);
            else if (k == "line_compound") ok = v.str(s.compound);
            else if (k == "start_arrow" || k == "end_arrow") {
                bool start = k == "start_arrow";
                Text& arrow = start ? s.head : s.tail;
                if (v.node.kind != OPENXML_VALUE_KIND_OBJECT) return v.str(arrow) ? 0 : bad;
                if (auto e = children(t, v.index, [&](Field a) -> int {
                    if (a.key == "type") return a.str(arrow) ? 0 : bad;
                    if (a.key == "width") return a.str(start ? s.head_width : s.tail_width) ? 0 : bad;
                    if (a.key == "length") return a.str(start ? s.head_length : s.tail_length) ? 0 : bad;
                    return bad;
                })) return e;
                return arrow.empty() ? bad : 0;
            }
            else if (k == "opacity_pct100k") ok = v.points(s.opacity, 0, 100000, 1);
            else if (k == "line_opacity_pct100k") ok = v.points(s.line_opacity, 0, 100000, 1);
            else if (k == "font" || k == "color" || k == "bold" || k == "italic" || k == "size_pt")
                ok = run_field(d.defaults, v);
            return ok ? 0 : bad;
        })) return e;
        if (!opt.locator.empty() && insertion) return bad;
        if (group && d.kind.empty()) d.kind = "group";
        if (d.kind.empty() && !d.source.empty()) d.kind = "image";
        if (bool(group) != (d.kind == "group")) return bad;
        if (int e = validate_drawing(d, depth != 0, !opt.locator.empty())) return e;
        defaults(d);
        if (group) {
            if (int e = children(t, group, [&](Field v) -> int {
                if (v.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
                return node(t, v.index, depth + 1);
            })) return e;
            if (drawings.size() == index + 1) return bad;
        }
        d.next = static_cast<uint32_t>(drawings.size());
        drawings[index] = d;
        return 0;
    }

    int execute(void* out) noexcept {
        opt.drawings = {drawings.data(), drawings.size()};
        opt.runs = {input.runs.data(), input.runs.size()};
        opt.paragraphs = {paragraphs.data(), paragraphs.size()};
        return execute_media(input.doc, opt, out);
    }
};

int word_media_insert_drawing_tree(openxml_doc_t& doc, const openxml_cmd_word_insert_drawing_tree_t& r, void* out) noexcept {
    DrawingInput data(doc);
    data.opt.anchor = text(r.anchor_locator);
    if (int e = data.node(*r.drawing, 0, 0, (r.present_bits[0] & 1) ? r.bounds : nullptr)) return e;
    return data.execute(out);
}

int word_media_add_image(openxml_doc_t& doc, const openxml_cmd_word_add_image_t& r, void* out) noexcept {
    Media edit{};
    Drawing d{};
    Bits b{r.present_bits[0]};
    d.kind = "image";
    d.source = text(r.source_resource);
    if (!b.read(0, r.fallback_source_resource, d.fallback) || !b.read(1, r.svg_source_resource, d.svg) ||
        !b.read(2, r.alt_text, d.alt) || !b.read(4, r.wrap_mode, d.wrap) || !b.read(5, r.anchor, edit.anchor) ||
        !b.read(6, r.position, edit.position) || (b.has(3) && !bounds(d.box, *r.bounds))) return bad;
    if (!edit.position.empty() && edit.position != "before" && edit.position != "after") return bad;
    if ((b.has(7) && (d.box.present & 4)) || (b.has(8) && (d.box.present & 8))) return bad;
    if (b.has(7)) { d.box.width = int64_t(r.width_pt100) * 127; d.box.present |= 4; }
    if (b.has(8)) { d.box.height = int64_t(r.height_pt100) * 127; d.box.present |= 8; }
    d.floating = b.has(9) ? b.yes(9, r.floating) : !d.wrap.empty() || (d.box.present & 3);
    if (int e = validate_drawing(d, false, false)) return e;
    edit.drawings = {&d, 1};
    return execute_media(doc, edit, out);
}

int word_media_add_drawing(openxml_doc_t& doc, const openxml_cmd_word_add_drawing_t& r, void* out) noexcept {
    Bits b{r.present_bits[0]};
    DrawingInput data(doc);
    Drawing d{};
    auto& f = d.defaults;
    if ((b.has(1) + b.has(2) + b.has(3)) > 1 || !b.read(0, r.kind, d.kind) ||
        !b.read(4, r.preset, d.preset) || (b.has(5) && !bounds(d.box, *r.bounds)) ||
        !b.read(6, r.fill, d.fill) || !b.read(7, r.borders, d.line) || !b.read(8, r.name, d.name) ||
        !b.read(9, r.alt_text, d.alt) || !b.read(11, r.vertical_alignment, d.vertical) ||
        !b.read(12, r.alignment, d.alignment) || !b.read(13, r.font, f.font) ||
        !b.read(14, r.anchor, data.opt.anchor) || d.kind == "group") return bad;
    if (b.has(10)) if (int e = edges(*r.insets, 0, d.insets, false)) return e;
    if (b.has(15)) {
        if (r.size_pt100 < 100 || r.size_pt100 > 163800) return bad;
        f.size = r.size_pt100;
    }
    if (b.has(16)) { f.has_color = true; f.color = r.color_rgba8; }
    if (b.has(17)) f.bold = r.bold;
    if (b.has(18)) f.italic = r.italic;
    if (b.has(2)) {
        if (int e = data.rich(d, *r.paragraphs, 0)) return e;
    } else if (b.has(1) || b.has(3)) {
        if (int e = data.paragraph(d, b.has(1) ? text(r.text) : Text{}, b.has(3) ? r.runs : nullptr, 0)) return e;
    }
    if (int e = validate_drawing(d, false, false)) return e;
    data.defaults(d);
    if (!data.drawings.push(d)) return full;
    return data.execute(out);
}

int word_media_format_drawing(openxml_doc_t& doc, const openxml_cmd_word_format_drawing_t& r, void* out) noexcept {
    Media edit{Media::Kind::Format};
    edit.locator = text(r.shape_locator);
    Bits b{r.present_bits[0]};
    auto& s = edit.style;
    if (!b.bits || !b.read(0, r.dash, s.dash) || !b.read(1, r.line_cap, s.cap) ||
        !b.read(2, r.start_arrow, s.head) || !b.read(3, r.end_arrow, s.tail) || !b.read(4, r.alignment, s.align))
        return bad;
    if (b.has(5)) s.opacity = r.opacity_pct100k;
    if (auto e = status(ox::word::check_style(s))) return e;
    return execute_media(doc, edit, out);
}

int word_media_add_chart(openxml_doc_t& doc, const openxml_cmd_word_add_chart_t& r, void* out) noexcept {
    Media edit{Media::Kind::Chart};
    Bits b{r.present_bits[0]};
    if (!b.read(0, r.chart_type, edit.chart_type) || !b.read(1, r.title, edit.title) || !r.categories.len) return bad;
    ox::Vec<Text> categories(doc.env.memory, Budget::staging);
    ox::Vec<ox::DrawingChartSeriesSpec> series(doc.env.memory, Budget::staging);
    ox::Vec<double> values(doc.env.memory, Budget::staging);
    for (uint32_t i = 0; i < r.categories.len; ++i)
        if (!categories.push(text(item<openxml_str_t>(r.categories, i)))) return full;
    const auto& tree = *r.series;
    if (!values.reserve(tree.nodes.len)) return full; // The series borrow stable spans.
    if (int e = children(tree, 0, [&](Field a) -> int {
        if (a.node.kind != OPENXML_VALUE_KIND_OBJECT) return bad;
        ox::DrawingChartSeriesSpec s{};
        auto first = values.size();
        if (int error = children(tree, a.index, [&](Field v) -> int {
            if (v.key == "name") return v.str(s.name) ? 0 : bad;
            if (v.key == "color") return v.str(s.color) ? 0 : bad;
            if (v.key != "values" || v.node.kind != OPENXML_VALUE_KIND_ARRAY) return bad;
            return children(tree, v.index, [&](Field point) -> int {
                auto& n = point.node;
                if (n.kind != OPENXML_VALUE_KIND_INTEGER && n.kind != OPENXML_VALUE_KIND_NUMBER) return bad;
                double value = n.kind == OPENXML_VALUE_KIND_INTEGER ? double(n.integer_value) : n.number_value;
                if (!std::isfinite(value)) return bad;
                return values.push(value) ? 0 : full;
            });
        })) return error;
        if (values.size() - first != categories.size()) return bad;
        if (!s.color.empty()) {
            auto rgb = s.color;
            if (rgb.starts_with('#')) rgb.remove_prefix(1);
            if (rgb.size() != 6 || rgb.find_first_not_of("0123456789abcdefABCDEF") != Text::npos) return bad;
        }
        s.values = {values.data() + first, categories.size()};
        return series.push(s) ? 0 : full;
    })) return e;
    edit.categories = {categories.data(), categories.size()};
    edit.series = {series.data(), series.size()};
    return execute_media(doc, edit, out);
}

int word_media_add_equation(openxml_doc_t& doc, const openxml_cmd_word_add_equation_t& r, void* out) noexcept {
    Media edit{Media::Kind::Equation};
    edit.omml = text(r.omml_xml);
    return execute_media(doc, edit, out);
}

int word_media_add_ole_object(openxml_doc_t& doc, const openxml_cmd_word_add_ole_object_t& r, void* out) noexcept {
    Media edit{Media::Kind::Object};
    Bits b{r.present_bits[0]};
    if (!b.read(1, r.path, edit.path) || !b.read(2, r.file_name, edit.filename) ||
        !b.read(3, r.extension, edit.extension) || !b.read(4, r.content_type, edit.mime) ||
        !b.read(5, r.kind, edit.object_kind) || !b.read(6, r.label_text, edit.label)) return bad;
    if (b.has(0)) {
        if (r.data.elem_stride != 1) return bad;
        edit.data = {static_cast<const std::byte*>(r.data.ptr), r.data.len};
    }
    return execute_media(doc, edit, out);
}
} // namespace word_input
using word_input::word_media_add_image;
using word_input::word_media_add_drawing;
using word_input::word_media_add_chart;
using word_input::word_media_add_equation;
using word_input::word_media_add_ole_object;
using word_input::word_media_insert_drawing_tree;
using word_input::word_media_format_drawing;
