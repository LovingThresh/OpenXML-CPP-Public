#pragma once

#include "ox/Engine.hpp"
#include "ox/Package.hpp"
#include <mutex>
#if OPENXML_ENABLE_WORD
#include "../word/FieldIndex.hpp"
#endif
#if OPENXML_ENABLE_SHEET
#include "../sheet/WorkbookDirectory.hpp"
#endif

namespace ox {
auto part_digest(BlobStore&, const opc::Part&, Cancel) noexcept -> Expected<Sha256Hex>;
auto read_binary_file(Environment&, Text, Cancel, std::size_t limit) noexcept -> Expected<Blob>;

// One directory and one batch of changes per version. Each entry borrows
// its URI from a page held by this root. There is no chain of older roots.
struct PackageRoot final : opc::Parts {
    std::atomic_size_t refs{1};
    Vec<PartChange> changes;
    // Maintain the logical payload debit when a slot changes. Taking a
    // read view must not walk all part headers under the document gate.
    uint64_t payload_bytes{};
    uint64_t base{}, target{};
    ChangeScope scope{ChangeScope::Document};
    // Unmodified parts retain their keys and generations. Save the old
    // digest only for replaced slots, excluding appends and older roots.
    struct PriorDigest { std::size_t index; Sha256Hex digest; };
    Vec<PriorDigest> prior_digests;
    std::size_t base_count{};
    mutable Sha256Hex base_canonical_sha256{};
    mutable bool has_base_canonical_sha256{};
    // Source identity is rechecked on every lookup, including after rollback.
#if OPENXML_ENABLE_WORD
    mutable std::mutex field_gate;
    SharedPage<word::FieldIndex> fields;
#endif
#if OPENXML_ENABLE_SHEET
    mutable std::mutex workbook_gate;
    SharedPage<sheet::WorkbookDirectory> workbook;
#endif
    // Per-root immutable read caches (never inherited by copy_parts).
    mutable std::mutex self_sha_gate;
    mutable uint64_t self_sha_revision{};
    mutable Sha256Hex self_canonical_sha256{};
    mutable bool has_self_canonical_sha256{};
#if OPENXML_ENABLE_DECK
    // Writer-only hints identify the last occupied member of a contiguous
    // numbered URI series. A removal invalidates all such prefixes.
    struct UriHint { uint32_t number{}, index{}; };
    std::array<UriHint, 8> uri_hints{};
#endif
    mutable std::mutex deck_view_gate;
    mutable void* deck_view_cache{};
    mutable void (*destroy_deck_view)(EnvAllocator&, void*) noexcept {};
    mutable std::mutex word_table_gate;
    mutable void* word_table_cache{};
    mutable void (*destroy_word_table)(EnvAllocator&, void*) noexcept {};
    explicit PackageRoot(BlobStore& pool) noexcept
        : Parts(pool), changes(pool.memory, Budget::private_chunks), prior_digests(pool.memory, Budget::private_chunks) {}
    ~PackageRoot() {
        if (deck_view_cache && destroy_deck_view) {
            destroy_deck_view(store.memory, deck_view_cache);
            deck_view_cache = nullptr;
        }
        if (word_table_cache && destroy_word_table) {
            destroy_word_table(store.memory, word_table_cache);
            word_table_cache = nullptr;
        }
    }
};
} // namespace ox
