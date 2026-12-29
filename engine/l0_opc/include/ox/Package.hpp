#pragma once

#include "ox/Memory.hpp"
#include <mutex>
#include <span>
#include <variant>
#include <string_view>

namespace ox::opc {
auto digest(Bytes) noexcept -> Sha256Hex;
auto replace_file(std::string_view path, std::string_view expected, Bytes content,
                  const Sha256Hex& digest) noexcept -> FileOutcome;
auto write_file(std::string_view path, bool overwrite, Bytes content,
                const Sha256Hex& digest) noexcept -> FileOutcome;
auto reconcile_file(std::string_view path, std::string_view expected,
                    const Sha256Hex& digest) noexcept -> FileOutcome;
struct Limits {
    unsigned max_parts = 16384;
    std::size_t max_part_bytes = 64u << 20;
    std::size_t max_total_bytes = 256u << 20;
    unsigned max_depth = 256;
    unsigned max_ratio = 100;
    Cancel cancel{};
};
struct OpaqueUnknownXmlElement {
    std::string_view bytes; // Borrowed from the immutable input part.
};
struct Attribute { std::string_view name, value; };
struct Event {
    enum class Kind { Start, End, Text, Finished };
    Kind kind;
    std::string_view name;
    std::string_view bytes;
    unsigned depth;
    // Valid until the next pull, with expanded namespace names and decoded values.
    std::span<const Attribute> attributes{};
    auto attr(std::string_view key) const noexcept -> std::string_view {
        for (auto [k,v] : attributes) if (k == key) return v;
        return {};
    }
    auto local() const noexcept -> std::string_view { return name.substr(name.rfind('\x1f') + 1); }
    auto ns() const noexcept -> std::string_view {
        auto i = name.rfind('\x1f');
        return i == name.npos ? std::string_view{} : name.substr(0, i);
    }
};

class XmlPull {
    struct Parser;
    Parser* parser_{};
public:
    XmlPull() = default;
    XmlPull(const XmlPull&) = delete;
    auto operator=(const XmlPull&) -> XmlPull& = delete;
    ~XmlPull();
    auto open(EnvAllocator&, std::string_view bytes, const Limits& limits = {}) noexcept -> Expected<void>;
    auto next() noexcept -> Expected<Event>;
    auto append_text(const Event&, String&) const noexcept -> Expected<void>;
    auto opaque(const Event& start) noexcept -> Expected<OpaqueUnknownXmlElement>;
    auto lookup_ns(std::string_view prefix) const noexcept -> std::string_view;
};

auto validate_xml(EnvAllocator&, std::string_view bytes, const Limits& = {}) noexcept -> Expected<void>;
auto validate_xml(std::string_view bytes, const Limits& = {}) noexcept -> Expected<void>;
auto crc32_ieee(const std::byte* data, std::size_t len) noexcept -> std::uint32_t;
enum class ZipCheck { Default, Lazy, Strict };
// Pure POD sidecar index built during the single open-time inspect_text pass for
// word/document.xml. Shared immutably through InflateCache across view -> COW fork -> edit.
inline constexpr std::uint32_t kWordParaIndexMagic = 0x4F585750u;
inline constexpr std::uint32_t kWpHasRetiredIds = 1u << 0;
inline constexpr std::uint32_t kWpIncomplete = 1u << 1;
inline constexpr std::uint32_t kWpHasTables = 1u << 2;
inline constexpr std::uint32_t kWpHasSectPr = 1u << 3;
inline constexpr std::uint32_t kWpHasChoice = 1u << 4;
inline constexpr std::uint32_t kSpanDirectBody = 1u << 0;
inline constexpr std::uint32_t kSpanLocked = 1u << 1;
inline constexpr std::uint32_t kSpanIsolated = 1u << 2;
inline constexpr std::uint32_t kSpanHasNativeId = 1u << 3;

struct WordParaIndexHeader {
    std::uint32_t magic{};
    std::uint32_t xml_size{};
    std::uint32_t root_begin{};
    std::uint32_t root_open{};
    std::uint32_t root_tag_len{};
    std::uint32_t body_begin{};
    std::uint32_t body_open{};
    std::uint32_t body_tag_len{};
    std::uint32_t para_count{};
    std::uint32_t flags{};
    std::uint32_t direct_body_count{};
    std::uint32_t reserved0{};
};
struct WordParaSpan {
    std::uint32_t begin{};
    std::uint32_t open{};
    std::uint32_t end{};
    std::uint32_t para_id{};
    std::uint32_t flags{};
};

// Shared single-entry cache for one opened ZIP archive, keeping at most one
// verified inflated payload up to max_bytes. Independent leases keep refs.
struct InflateCache {
    std::mutex gate;
    struct Flight;
    Flight* flights{}; // stack-owned, linked only under gate
    std::atomic_size_t refs{1};
    EnvAllocator& memory;
    Blob plain{};
    std::uint32_t ordinal{};
    Blob word_index{};
    std::uint32_t word_index_ordinal{};
    std::size_t max_bytes{};
    std::atomic<std::uint64_t> verified_inline{0}; // 2 bits per 1-based ordinal (1..32): bit0=crc, bit1=xml
    Vec<std::uint64_t> verified_overflow;
    InflateCache(EnvAllocator& a, std::size_t cap) noexcept
        : memory(a), max_bytes(cap), verified_overflow(a, Budget::shared_baseline) {}

    bool is_verified(std::uint32_t ord, unsigned kind) noexcept {
        if (ord == 0) return false;
        if (ord <= 32u) {
            return (verified_inline.load(std::memory_order_acquire) &
                    (UINT64_C(1) << ((ord - 1u) * 2u + kind))) != 0;
        }
        const std::size_t word_idx = (ord - 33u) / 32u;
        const std::uint64_t mask = UINT64_C(1) << (((ord - 33u) % 32u) * 2u + kind);
        std::lock_guard lock(gate);
        return word_idx < verified_overflow.size() && (verified_overflow[word_idx] & mask) != 0;
    }

    void mark_verified(std::uint32_t ord, unsigned kind) noexcept {
        if (ord == 0) return;
        if (ord <= 32u) {
            verified_inline.fetch_or(UINT64_C(1) << ((ord - 1u) * 2u + kind), std::memory_order_release);
            return;
        }
        const std::size_t word_idx = (ord - 33u) / 32u;
        const std::uint64_t mask = UINT64_C(1) << (((ord - 33u) % 32u) * 2u + kind);
        std::lock_guard lock(gate);
        while (verified_overflow.size() <= word_idx) {
            if (!verified_overflow.push(0)) return; // Skipping verification caching on OOM is safe.
        }
        verified_overflow[word_idx] |= mask;
    }
};
class InflateCacheRef {
    InflateCache* ptr_{};
public:
    InflateCacheRef() = default;
    explicit InflateCacheRef(InflateCache* p) noexcept : ptr_(p) {}
    InflateCacheRef(const InflateCacheRef& o) noexcept : ptr_(o.ptr_) {
        if (ptr_) ptr_->refs.fetch_add(1, std::memory_order_relaxed);
    }
    InflateCacheRef(InflateCacheRef&& o) noexcept : ptr_(std::exchange(o.ptr_, nullptr)) {}
    InflateCacheRef& operator=(InflateCacheRef o) noexcept {
        std::swap(ptr_, o.ptr_);
        return *this;
    }
    ~InflateCacheRef() {
        if (ptr_ && ptr_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            auto& mem = ptr_->memory;
            std::destroy_at(ptr_);
            mem.release(Budget::shared_baseline, ptr_, sizeof(InflateCache));
        }
    }
    InflateCache* get() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }
};
struct RawCompressed {
    Blob frame;
    unsigned plain{}, crc{}, method{};
    InflateCacheRef cache{};
    std::uint32_t ordinal{};
};
struct RawBytes {
    Blob bytes;
    // Only for verified numeric text substitutions on the original XML
    // structure. Keep the proof with its immutable bytes across undo/fork.
    bool baseline_structure{};
    // Verified zero-diagnostic XML payload; safe to skip re-inspection.
    bool clean{};
    // Optional immutable WordParaIndex sidecar kept warm across pure text edits.
    Blob word_index{};
};
struct L0CompactDom { Blob xml; Blob index; };
struct L1DirectIR { Blob xml; Blob index; };
using Content = std::variant<RawCompressed, RawBytes, L0CompactDom, L1DirectIR>;

struct Part {
    Blob name, key, type;
    Content content;
    std::uint64_t generation{};
    Blob baseline{};
    bool deferred{};
    std::size_t plain_size() const noexcept;
    uint64_t retained_bytes() const noexcept;
    auto materialize(BlobStore&, Cancel = {}) const noexcept -> Expected<Blob>;
    auto materialize_unindexed(BlobStore&, Cancel = {}) const noexcept -> Expected<Blob>;
};
// Drafts copy just the directory. Each write detaches at most one page;
// immutable payloads and untouched pages outlive their original directory.
class PartTable {
    static constexpr std::size_t width = 32;
    struct Page {
        std::array<Part, width> slots{};
        explicit Page(EnvAllocator&) noexcept {}
        auto copy(const Page& source) noexcept -> Expected<void> {
            slots = source.slots;
            return {};
        }
    };
    struct KeyIndex {
        Vec<std::uint32_t> slots; // one-based slot numbers, 0 = empty
        explicit KeyIndex(EnvAllocator& a) noexcept : slots(a, Budget::shared_baseline) {}
        auto copy(const KeyIndex& source) noexcept -> Expected<void> {
            slots.clear();
            return slots.append(source.slots.data(), source.slots.size());
        }
        uint64_t retained_bytes() const noexcept {
            return slots.capacity() * sizeof(std::uint32_t);
        }
    };
    EnvAllocator* memory_;
    Vec<SharedPage<Page>> pages_;
    SharedPage<KeyIndex> index_;
    std::size_t size_{};
    std::size_t cache_reserve_{};
    auto rebuild_index(std::size_t skip_index, bool has_skip, std::size_t extra_slots) noexcept -> Expected<SharedPage<KeyIndex>>;
public:
    explicit PartTable(EnvAllocator& memory) noexcept
        : memory_(&memory), pages_(memory, Budget::shared_baseline) {}
    std::size_t size() const noexcept { return size_; }
    const Part& operator[](std::size_t i) const noexcept {
        return pages_[i / width].get()->slots[i % width];
    }
    void set_cache_reserve(std::size_t bytes) noexcept { cache_reserve_ = bytes; }
    std::size_t cache_reserve() const noexcept { return cache_reserve_; }
    uint64_t directory_bytes() const noexcept {
        uint64_t bytes = pages_.capacity() * sizeof(SharedPage<Page>) + pages_.size() * SharedPage<Page>::block_bytes;
        if (const auto* idx = index_.get()) {
            bytes += SharedPage<KeyIndex>::block_bytes + idx->retained_bytes();
        }
        return bytes + cache_reserve_;
    }
    auto reserve(std::size_t n) noexcept -> Expected<void>;
    auto fork(const PartTable&) noexcept -> Expected<void>;
    auto push(Part) noexcept -> Expected<void>;
    auto erase(std::size_t i) noexcept -> Expected<void>;
    bool unique(std::size_t i) const noexcept { return pages_[i / width].unique(); }
    auto edit(std::size_t i) noexcept -> Expected<Part*>;
    auto find_key(std::string_view key) const noexcept -> Expected<std::size_t>;
};

// The same ordered frames feed memory leases and atomic path publication.
struct ZipPlan {
    struct Entry {
        Blob name;
        RawCompressed frame;
        unsigned offset{};
    };
    EnvAllocator& memory;
    Vec<Entry> entries;
    uint64_t local{}, central{};
    explicit ZipPlan(EnvAllocator& a) noexcept : memory(a), entries(a, Budget::staging) {}
    uint64_t size() const noexcept { return local + central + 22; }
    using Sink = bool (*)(void*, Bytes) noexcept;
    auto emit(void*, Sink, Cancel) const noexcept -> Expected<void>;
    auto digest(Cancel) const noexcept -> Expected<Sha256Hex>;
};
auto write_file(std::string_view, bool, const ZipPlan&, const Sha256Hex&, Cancel) noexcept -> FileOutcome;
auto write_file(std::string_view, bool, const ZipPlan&, Sha256Hex& out_digest, Cancel) noexcept -> FileOutcome;

class Parts {
public:
    BlobStore& store;
    PartTable items;
    explicit Parts(BlobStore& pool) noexcept : store(pool), items(store.memory) {}
    auto capture_baseline(Cancel = {}) noexcept -> Expected<void>;
    auto validate(ValidationReport&, Cancel = {}, const PartTable* published = nullptr) const noexcept -> Expected<void>;
    auto open_flat(std::string_view, Cancel = {}) noexcept -> Expected<void>;
    auto save_flat(Cancel = {}) const noexcept -> Expected<Blob>;
    auto bind_types(Cancel = {}) noexcept -> Expected<void>;
    auto open_zip(Bytes, Cancel = {}) noexcept -> Expected<void>;
    auto open_zip_package(Bytes, Cancel = {}) noexcept -> Expected<void>;
    auto open_zip_package(Bytes, Cancel, ZipCheck) noexcept -> Expected<void>;
    auto plan_zip(ZipPlan&, Cancel = {}) const noexcept -> Expected<void>;
    auto save_zip(Cancel = {}) const noexcept -> Expected<Blob>;
    auto find(std::string_view uri) const noexcept -> Expected<std::size_t>;
    auto promote(std::size_t index, bool direct, Cancel = {}) noexcept -> Expected<void>;
    auto replace(std::size_t index, Content next, Cancel = {}, uint64_t edits = 1,
                 const Blob* original_plain = nullptr) noexcept -> Expected<void>;
    auto replace_xml(std::size_t index, Blob xml, Cancel = {}, uint64_t edits = 1,
                     const Blob* original_plain = nullptr) noexcept -> Expected<void>;
    auto add(std::string_view name, Blob type, Content) noexcept -> Expected<void>;
    auto add_baseline(std::string_view name, Blob type, Content) noexcept -> Expected<void>;
    auto add_new(std::string_view name, Blob type, Content) noexcept -> Expected<void>;
    auto remove(std::size_t index) noexcept -> Expected<void>;
private:
    auto install(std::size_t, Content, Blob baseline, bool has_baseline, Cancel, uint64_t edits,
                 const Blob* original_plain = nullptr) noexcept -> Expected<void>;
};
auto canonical(std::string_view raw, char* dest) noexcept -> Expected<std::string_view>;
auto validate_package(EnvAllocator&, std::span<const std::byte>, const Limits& = {}) noexcept -> Expected<void>;
auto initialize_schemas() noexcept -> bool;
void set_parallel_spawn_fail_after_for_test(int count) noexcept;

class StreamZipWriter {
    struct Impl;
    EnvAllocator* memory_{};
    Impl* impl_{};
public:
    StreamZipWriter() = default;
    StreamZipWriter(const StreamZipWriter&) = delete;
    auto operator=(const StreamZipWriter&) -> StreamZipWriter& = delete;
    ~StreamZipWriter();

    auto open(EnvAllocator& memory, std::string_view target_path, int compression_level,
              std::uint64_t max_zip_bytes, std::uint64_t max_part_bytes, Cancel cancel = {},
              bool overwrite = true) noexcept -> Expected<void>;
    auto begin_entry(std::string_view name, Cancel cancel = {}) noexcept -> Expected<void>;
    auto write(std::string_view data, Cancel cancel = {}) noexcept -> Expected<void>;
    auto end_entry(Cancel cancel = {}) noexcept -> Expected<void>;
    auto seal(Cancel cancel) noexcept -> Expected<void>;
    auto commit(Cancel cancel) noexcept -> Expected<void>;
    auto finish(Cancel cancel = {}) noexcept -> Expected<void>;
    void abort() noexcept;

    auto zip_bytes() const noexcept -> std::uint64_t;
    auto uncompressed_bytes() const noexcept -> std::uint64_t;
};

class StreamZipReader {
    struct Impl;
    EnvAllocator* memory_{};
    Impl* impl_{};
public:
    StreamZipReader() = default;
    StreamZipReader(const StreamZipReader&) = delete;
    auto operator=(const StreamZipReader&) -> StreamZipReader& = delete;
    ~StreamZipReader();

    auto open(EnvAllocator& memory, std::string_view path, std::uint64_t max_zip_bytes,
              Cancel cancel = {}) noexcept -> Expected<void>;
    auto has_entry(std::string_view name) const noexcept -> bool;
    auto entry_declared_bytes(std::string_view name, std::uint64_t& out) const noexcept -> bool;
    // Temporarily read a related ZIP member without reopening a mutable path.
    // The callback is synchronous and must not retain its borrowed cursor.
    auto with_related_cursor(void* context,
        Expected<void> (*read)(void*, StreamZipReader&) noexcept) noexcept -> Expected<void>;
    auto read_small_entry(std::string_view name, std::uint64_t max_bytes, String& out,
                          Cancel cancel = {}) noexcept -> Expected<void>;
    auto open_entry(std::string_view name, std::uint64_t max_uncompressed_bytes,
                    Cancel cancel = {}) noexcept -> Expected<void>;
    auto read_chunk(char* out, std::size_t capacity, std::size_t& out_len,
                    Cancel cancel = {}) noexcept -> Expected<bool>;
    void close_entry() noexcept;
    void close() noexcept;

    auto zip_bytes() const noexcept -> std::uint64_t;
    auto uncompressed_bytes() const noexcept -> std::uint64_t;
    auto current_entry_declared_bytes() const noexcept -> std::uint64_t;
    auto current_entry_inflated_bytes() const noexcept -> std::uint64_t;
};

struct StreamXmlCallbacks {
    void* ctx{};
    void (*on_start)(void* ctx, std::string_view ns, std::string_view local,
                     unsigned depth, const char* const* raw_atts) noexcept {};
    void (*on_end)(void* ctx, std::string_view ns, std::string_view local,
                   unsigned depth) noexcept {};
    void (*on_text)(void* ctx, std::string_view utf8, unsigned depth) noexcept {};
};

class StreamXmlReader {
    struct Impl;
    EnvAllocator* memory_{};
    Impl* impl_{};
public:
    StreamXmlReader() = default;
    StreamXmlReader(const StreamXmlReader&) = delete;
    auto operator=(const StreamXmlReader&) -> StreamXmlReader& = delete;
    ~StreamXmlReader();

    auto open(EnvAllocator& memory, const StreamXmlCallbacks& callbacks,
              std::uint64_t max_parser_bytes = 16ULL << 20,
              unsigned max_depth = 256) noexcept -> Expected<void>;
    auto parse_chunk(std::string_view chunk, bool is_final, Cancel cancel = {}) noexcept -> Expected<bool>;
    // Read the open member directly into Expat. True means a callback
    // suspended delivery. Call again to resume without replaying input.
    auto parse_entry(StreamZipReader& zip, Cancel cancel = {}) noexcept -> Expected<bool>;
    auto resume(Cancel cancel = {}) noexcept -> Expected<bool>;
    void suspend() noexcept;
    void abort(InternalError error) noexcept;
    void close() noexcept;

    auto suspended() const noexcept -> bool;
    auto peak_bytes() const noexcept -> std::uint64_t;
    auto used_bytes() const noexcept -> std::uint64_t;
};
} // namespace ox::opc
