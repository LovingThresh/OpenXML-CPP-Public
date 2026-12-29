#include "Templates.hpp"

namespace ox::word {
namespace {
auto control_id(const Xml& x) noexcept -> Expected<uint32_t> {
    uint32_t high = 0;
    for (uint32_t i = 1; i < x.nodes.size(); ++i) {
        if (!x[i].is("sdtPr")) continue;
        uint32_t n;
        if (number(x.w(x.child(i, "id")), n)) high = std::max(high, n);
    }
    if (high >= INT32_MAX) return conflict;
    return high + 1;
}

auto control_markup(Writer& out, const Xml& x, const WordControl& spec) noexcept -> Expected<void> {
    auto id = control_id(x);
    if (!id) return std::unexpected(id.error());
    start_word(out, x[0].ns, "p");
    if (auto r = author_id(out, "w", x.ids, x.arena); !r) return r;
    out << "><w:sdt><w:sdtPr><w:alias w:val=\"";
    out.escape_attr(spec.alias);
    out << "\"/><w:id w:val=\"" << *id << "\"/><w:tag w:val=\"";
    out.escape_attr(spec.tag);
    out << "\"/>";
    const Text kind = spec.kind;
    if (kind == "text" || kind == "plain_text") out << "<w:text/>";
    else if (kind == "rich_text" || kind == "richtext") out << "<w:richText/>";
    else if (kind == "picture") out << "<w:picture/>";
    else if (kind == "date") out << "<w:date/>";
    else if (kind == "checkbox") {
        out << "<w14:checkbox xmlns:w14=\"" << word14 << "\"><w14:checked w14:val=\"0\"/></w14:checkbox>";
    } else if (kind == "dropdown" || kind == "combobox") {
        if (spec.items.empty()) return invalid;
        Text tag = kind == "dropdown" ? "dropDownList" : "comboBox";
        out << "<w:" << tag << ">";
        for (auto& item : spec.items) {
            out << "<w:listItem w:displayText=\"";
            out.escape_attr(item.value);
            out << "\" w:value=\"";
            out.escape_attr(item.key);
            out << "\"/>";
        }
        out << "</w:" << tag << ">";
    } else return invalid;
    out << "</w:sdtPr><w:sdtContent><w:r>";
    emit_text(out, x[0].ns, spec.value);
    out << "</w:r></w:sdtContent></w:sdt></w:p>";
    return {};
}

bool locked(const Xml& x, uint32_t i) noexcept {
    if (x[i].field_depth) return true;
    for (auto p = i; p != none; p = x[p].parent) {
        if (x[p].is("ins") || x[p].is("moveTo") || x[p].is("fldSimple")) return true;
        if (!x[p].is("sdt")) continue;
        auto props = x.child(p, "sdtPr");
        auto lock = x.child(props, "lock");
        if (lock != none && x.w(lock) != "unlocked" && x.w(lock) != "sdtLocked") return true;
        if (x.child(props, "dataBinding") != none || x.child(props, "picture") != none) return true;
    }
    return false;
}

auto update_control(TemplateOutput& edit, uint32_t sdt, uint32_t props, Text value) noexcept -> Expected<void> {
    const auto& x = edit.x;
    auto content = x.child(sdt, "sdtContent");
    if (content == none || content < props || locked(x, sdt)) return conflict;
    auto container = content;
    bool block = x.ancestor(sdt, "p") == none;
    if (block && content + 1 < x[content].next) {
        container = content + 1;
        if (!x[container].is("p") || x[container].next != x[content].next) return conflict;
    }
    // Preserve run formatting and reject ranges containing nested controls,
    // field boundaries, anchored objects or review markup.
    auto first_run = none;
    for (auto i = container + 1; i < x[container].next; i = x[i].next) {
        if (x[i].is("pPr") && block) continue;
        if (!x[i].is("r")) return conflict;
        if (first_run == none) first_run = i;
        for (auto j = i + 1; j < x[i].next; j = x[j].next) {
            if (!x[j].is("rPr") && !x[j].is("t") && !x[j].is("tab") && !x[j].is("cr") &&
                !(x[j].is("br") && (x.w(j, "type").empty() || x.w(j, "type") == "textWrapping"))) return conflict;
        }
    }
    for (auto i = props + 1; i < x[props].next; ++i) {
        if (x[i].is("showingPlcHdr")) edit.remove(i);
        else if (x[i].is("dropDownList") || x[i].is("comboBox")) {
            Text selected = value;
            bool found = false;
            for (auto j = i + 1; j < x[i].next; j = x[j].next) {
                if (!x[j].is("listItem") || (x.w(j, "value") != value && x.w(j, "displayText") != value)) continue;
                selected = x.w(j, "value");
                value = x.w(j, "displayText").empty() ? selected : x.w(j, "displayText");
                found = true;
                break;
            }
            if (!found && x[i].is("dropDownList")) return invalid;
            edit.attribute(i, "lastValue", selected);
        } else if (x[i].ns == word14 && x[i].name == "checked") {
            if (value != "true" && value != "false" && value != "1" && value != "0") return invalid;
            const bool yes = value == "true" || value == "1";
            edit.attribute(i, "val", yes ? "1" : "0");
            value = yes ? "☒" : "☐";
        }
    }
    edit.replace(x[content].begin, x[content].end);
    auto& out = edit.out;
    x.start(out, content);
    if (block) {
        if (container == content) {
            start_word(out, x[sdt].ns, "p");
            if (auto r = author_id(out, "w", x.ids, x.arena); !r) return r;
            out << ">";
        } else {
            if (auto r = x.start_paragraph(out, container); !r) return r;
            if (auto p = x.child(container, "pPr"); p != none) out << x.raw(p);
        }
    }
    if (first_run == none) { start_word(out, x[sdt].ns, "r"); out << ">"; }
    else {
        x.start(out, first_run);
        if (auto r = x.child(first_run, "rPr"); r != none) out << x.raw(r);
    }
    emit_text(out, x[sdt].ns, value);
    if (first_run == none) out << "</w:r>";
    else x.finish(out, first_run);
    if (block) {
        if (container == content) out << "</w:p>";
        else x.finish(out, container);
    }
    x.finish(out, content);
    ++edit.changes;
    return {};
}
} // namespace
} // namespace ox::word

namespace ox {
auto Document::add_word_control(HybridTxEngine* writer, const WordControl& spec) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;
    TemplateOutput edit(x);
    if (x[story.body].empty_tag()) {
        edit.remove(story.body);
        x.start(edit.out, story.body);
    } else edit.replace(story.append_at(), story.append_at());
    if (auto r = control_markup(edit.out, x, spec); !r) return std::unexpected(r.error());
    if (x[story.body].empty_tag()) x.finish(edit.out, story.body);
    edit.changes = 1;
    return edit.publish(*this, writer, story.uri);
}

auto Document::fill_word_control(HybridTxEngine* writer, const WordControl& spec) noexcept -> Expected<uint32_t> {
    using namespace word;
    SlabArena arena(env.memory, Budget::staging);
    MainStory story(*this, arena);
    if (auto r = story.load(); !r) return std::unexpected(r.error());
    const auto& x = story.xml;
    TemplateOutput edit(x);
    for (auto i = story.body + 1; i < x[story.body].next; ++i) {
        if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
        if (x[i].is("del") || x[i].is("moveFrom") || x[i].is("txbxContent")) { i = x[i].next - 1; continue; }
        if (!x[i].is("sdt")) continue;
        auto props = x.child(i, "sdtPr");
        if (spec.tag.empty() ? x.w(x.child(props, "alias")) != spec.alias : x.w(x.child(props, "tag")) != spec.tag)
            continue;
        if (auto r = update_control(edit, i, props, spec.value); !r) return std::unexpected(r.error());
        i = x[i].next - 1;
    }
    if (spec.strict && spec.expected != edit.changes) return conflict;
    if (!edit.changes) return stale;
    return edit.publish(*this, writer, story.uri);
}
} // namespace ox
