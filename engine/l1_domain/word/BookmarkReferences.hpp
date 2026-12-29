#pragma once

#include "WordXml.hpp"

namespace ox::word {
// All offsets address the original story. Attribute spans include their
// quotes, instruction spans cover only the contents of one instrText.
struct BookmarkPatch {
    enum class Kind { Content, Attribute, Instruction, Remove };
    Kind kind;
    size_t begin, end;
    Text prefix{}, value{}, suffix{};

    static BookmarkPatch attribute(Text xml, Text attr, Text prefix, Text value, Text suffix) noexcept {
        const auto start = static_cast<size_t>(attr.data() - xml.data());
        return {Kind::Attribute, start + attr.find_first_of("\"'"), start + attr.size(), prefix, value, suffix};
    }

    void write(Writer& out) const noexcept {
        if (kind == Kind::Attribute) {
            out << "\"";
            out.escape_attr(prefix);
            out.escape_attr(value);
            out.escape_attr(suffix);
            out << "\"";
        } else if (kind == Kind::Instruction) {
            out.escape_cell(prefix);
            out.escape_cell(value);
            out.escape_cell(suffix);
        }
    }
};

auto plan_bookmark_references(const Xml&, Text from, Text to, Vec<BookmarkPatch>&) noexcept -> Expected<uint32_t>;
} // namespace ox::word
