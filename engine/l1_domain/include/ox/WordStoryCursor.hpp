#pragma once

#include "ox/Engine.hpp"

#if OPENXML_ENABLE_WORD
namespace ox {

// Single-reader cursor over one immutable in-memory story. Owns the source
// Blob and URI, never a borrowed view, request buffer or mutable document.
// The environment must outlive the cursor. Pages own their returned strings.
class WordStoryPageCursor {
    struct Impl;
    Impl* impl_{};
    friend class Document;
    auto open_document(const Document&, uint64_t root, Text story, Text part_uri,
                       uint64_t offset, Cancel) noexcept -> Expected<void>;

public:
    WordStoryPageCursor() = default;
    WordStoryPageCursor(const WordStoryPageCursor&) = delete;
    WordStoryPageCursor& operator=(const WordStoryPageCursor&) = delete;
    ~WordStoryPageCursor();

    auto open(const ImmutableRenderSnapshot&, Text story, Text part_uri = {}, uint64_t offset = 0,
              Cancel = {}) noexcept -> Expected<void>;
    bool matches(const ImmutableRenderSnapshot&, Text story, Text part_uri, uint64_t offset) const noexcept;
    // Zero limit drains the story. An error invalidates the cursor.
    auto next_page(uint32_t limit, WordStoryReadResult&, Cancel = {}) noexcept -> Expected<void>;
    uint64_t paragraphs_scanned() const noexcept;
    void close() noexcept;
};

} // namespace ox
#endif
