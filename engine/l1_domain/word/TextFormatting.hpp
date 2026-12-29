#pragma once
#include "WordXml.hpp"
#include <ctime>

namespace ox::word {
struct Revisions {
    uint32_t next{};
    char timestamp[24]{};
    auto initialize(const Xml& x) noexcept -> Expected<void> {
        for (uint32_t i = 0; i < x.nodes.size(); ++i) {
            uint32_t id;
            if (word_ns(x[i].ns) && number(x.w(i, "id"), id) && id < INT32_MAX)
                next = std::max(next, id + 1);
        }
        auto now = std::time(nullptr);
        std::tm utc{};
#ifdef _WIN32
        if (gmtime_s(&utc, &now)) return conflict;
#else
        if (!gmtime_r(&now, &utc)) return conflict;
#endif
        if (!std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc)) return conflict;
        return {};
    }
    void start(Writer& out, Text ns, Text tag, Text author) noexcept {
        start_word(out, ns, tag);
        out << " w:id=\"" << next++ << "\" w:author=\"";
        out.escape_attr(author.empty() ? Text("OpenXML") : author);
        out << "\" w:date=\"" << Text(timestamp) << "\">";
    }
};

auto run_properties(Writer&, const Xml&, uint32_t existing, const WordRunFormat&, bool inherited_w = false) noexcept -> Expected<void>;
auto paragraph_properties(Writer&, const Xml&, uint32_t existing, const WordParagraphFormat&,
                          bool clone = false, bool inherited_w = false) noexcept -> Expected<void>;
auto emit_runs(Writer&, const Xml&, std::span<const WordRun>, bool inherited_w = false) noexcept -> Expected<void>;
auto authored_runs(Writer&, const Xml&, const WordTextEdit&, bool inherited_w = false) noexcept -> Expected<void>;
auto insert_blocks(Document&, PackageRoot*, HybridTxEngine*, Text uri, const Xml&, uint32_t body,
                   const WordTextEdit&) noexcept -> Expected<uint32_t>;
auto enable_tracking(Document&, PackageRoot*, HybridTxEngine*, Text uri, Text ns) noexcept -> Expected<void>;
} // namespace ox::word
