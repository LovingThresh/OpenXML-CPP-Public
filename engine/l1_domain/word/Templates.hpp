#pragma once

#include "WordXml.hpp"

namespace ox::word {
// Edits advance through the immutable source. Only a repeat region may rewind
// the cursor, and newly emitted values are never part of the search input.
struct TemplateOutput {
    const Xml& x;
    Writer out;
    uint32_t pos{}, changes{};
    bool overlap{};
    explicit TemplateOutput(const Xml& xml) noexcept : x(xml), out(x.doc.env) {}

    void replace(uint32_t begin, uint32_t end) noexcept {
        if (begin < pos || end < begin) { overlap = true; return; }
        out << x.span(pos, begin);
        pos = end;
    }
    void remove(uint32_t i) noexcept { replace(x[i].begin, x[i].end); }
    void attribute(uint32_t i, Text key, Text value, Text second = {}, Text extra = {}) noexcept;
    auto publish(Document&, HybridTxEngine*, Text uri) noexcept -> Expected<uint32_t>;
};

struct Repeat {
    uint32_t first, last; // inclusive sibling blocks
    std::span<const WordRecord> rows;
    Text table{};
    bool blank{};
    bool mustache{};
};

const Text* lookup(WordRecord, Text key) noexcept;
auto expand(TemplateOutput&, Vec<Repeat>&, const WordTemplateFill*, const WordMailMerge*) noexcept -> Expected<void>;
auto merge_field(TemplateOutput&, uint32_t& node, uint32_t end, WordRecord, Text unmatched) noexcept -> Expected<void>;
} // namespace ox::word
