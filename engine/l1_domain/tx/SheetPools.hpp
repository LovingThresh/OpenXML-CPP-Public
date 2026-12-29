#pragma once

#include "ox/Engine.hpp"
#include <bit>
#include <cstring>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define OX_POOL_HAS_SSE2 1
#endif

namespace ox {
inline auto fast_hash_text(Text s) noexcept -> uint64_t {
    uint64_t h = 0x9e3779b97f4a7c15ULL ^ (uint64_t(s.size()) * 0xbf58476d1ce4e5b9ULL);
    const char* p = s.data();
    std::size_t n = s.size();
    while (n >= 8) {
        uint64_t w;
        std::memcpy(&w, p, 8);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
        p += 8;
        n -= 8;
    }
    if (n) {
        uint64_t w = 0;
        std::memcpy(&w, p, n);
        h ^= w;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
    }
    return h;
}

inline auto xml_escape_delta(Text s) noexcept -> uint32_t {
    if (s.empty()) return 0;
    const char* p = s.data();
    const char* const end = p + s.size();
    uint32_t delta = 0;
#if defined(OX_POOL_HAS_SSE2)
    const __m128i amp = _mm_set1_epi8('&');
    const __m128i lt = _mm_set1_epi8('<');
    const __m128i gt = _mm_set1_epi8('>');
    while (static_cast<std::size_t>(end - p) >= 16u) {
        const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        const unsigned m_amp = static_cast<unsigned>(_mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, amp), _mm_cmpeq_epi8(v, _mm_set1_epi8('\r')))));
        const unsigned m_lg = static_cast<unsigned>(_mm_movemask_epi8(
            _mm_or_si128(_mm_cmpeq_epi8(v, lt), _mm_cmpeq_epi8(v, gt))));
        if (m_amp | m_lg) {
            delta += static_cast<uint32_t>(std::popcount(m_amp)) * 4u +
                     static_cast<uint32_t>(std::popcount(m_lg)) * 3u;
        }
        p += 16;
    }
#endif
    while (p < end) {
        const char ch = *p++;
        if (ch == '&' || ch == '\r') delta += 4u;
        else if (ch == '<' || ch == '>') delta += 3u;
    }
    return delta;
}

template<class T, unsigned SegmentSize = 4096> class SegmentedAppendPool {
    static_assert(SegmentSize > 0 && std::is_nothrow_copy_assignable_v<T>);
    struct Segment {
        std::array<T, SegmentSize> items{};
        explicit Segment(EnvAllocator&) noexcept {}
        auto copy(const Segment& source) noexcept -> Expected<void> {
            items = source.items;
            return {};
        }
    };
    // Each index shard owns its collision chains. A hash match alone never
    // selects an item. Links use one-based positions so zero is the end.
    struct Index {
        struct Link { uint32_t id, next, hash32; };
        std::array<uint32_t, 512> head{};
        Vec<Link> links;
        explicit Index(EnvAllocator& a) noexcept : links(a, Budget::private_chunks) {}
        auto copy(const Index& source) noexcept -> Expected<void> {
            head = source.head;
            return links.append(source.links.data(), source.links.size());
        }
        auto add(unsigned bucket, uint32_t id, uint32_t h32) noexcept -> Expected<void> {
            if (auto r = links.push({id, head[bucket], h32}); !r) return r;
            head[bucket] = static_cast<uint32_t>(links.size());
            return {};
        }
    };
    static constexpr unsigned shards = 64;
    static constexpr unsigned buckets = 512;
    EnvAllocator& memory_;
    Vec<SharedPage<Segment>> segments_;
    std::array<SharedPage<Index>, shards> frozen_, pending_;
    uint32_t count_{};
    uint64_t payload_bytes_{};

public:
    explicit SegmentedAppendPool(EnvAllocator& a) noexcept : memory_(a), segments_(a, Budget::private_chunks) {}
    uint32_t size() const noexcept { return count_; }
    uint64_t retained_bytes() const noexcept {
        uint64_t bytes = payload_bytes_ + segments_.capacity() * sizeof(SharedPage<Segment>)
            + segments_.size() * SharedPage<Segment>::block_bytes;
        for (const auto& page : frozen_)
            if (auto index = page.get())
                bytes += SharedPage<Index>::block_bytes + index->links.capacity() * sizeof(typename Index::Link);
        return bytes;
    }
    const T& operator[](uint32_t id) const noexcept {
        return segments_[id / SegmentSize].get()->items[id % SegmentSize];
    }
    auto fork(const SegmentedAppendPool& source) noexcept -> Expected<void> {
        if (auto r = segments_.reserve(source.segments_.size()); !r) return r;
        for (std::size_t i = 0; i < source.segments_.size(); ++i)
            if (auto r = segments_.push(source.segments_[i]); !r) return r;
        frozen_ = source.frozen_;
        pending_ = source.pending_;
        count_ = source.count_;
        payload_bytes_ = source.payload_bytes_;
        return {};
    }
    template<class Equal, class Make>
    auto intern(uint64_t hash, Equal equal, Make make) noexcept -> Expected<uint32_t> {
        const auto shard = static_cast<unsigned>(hash & (shards - 1u));
        const auto bucket = static_cast<unsigned>((hash >> 6) & (buckets - 1u));
        const auto h32 = static_cast<uint32_t>(hash ^ (hash >> 32));
        for (auto index : {pending_[shard].get(), frozen_[shard].get()}) {
            if (!index) continue;
            for (auto i = index->head[bucket]; i; i = index->links[i - 1].next) {
                const auto& link = index->links[i - 1];
                if (link.hash32 != h32) continue;
                if (equal((*this)[link.id])) return link.id;
            }
        }
        if (count_ == UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        auto value = make();
        if (!value) return std::unexpected(value.error());
        auto slot = count_ / SegmentSize;
        if (slot == segments_.size()) {
            if (auto r = segments_.push({}); !r) return std::unexpected(r.error());
        }
        auto tail = segments_[slot].edit(memory_);
        if (!tail) return std::unexpected(tail.error());
        auto index = pending_[shard].edit(memory_);
        if (!index) return std::unexpected(index.error());
        if (auto r = (*index)->add(bucket, count_, h32); !r) return std::unexpected(r.error());
        if constexpr (std::is_same_v<T, Blob>) payload_bytes_ += value->retained_bytes();
        (*tail)->items[count_ % SegmentSize] = std::move(*value);
        return count_++;
    }

    // Build only affected pages in the private draft. A failed preparation
    // drops the draft, never exposing an incomplete index to a reader.
    auto prepare(Cancel cancel) noexcept -> Expected<void> {
        for (unsigned i = 0; i < shards; ++i) {
            auto delta = pending_[i].get();
            if (!delta) continue;
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            if (!frozen_[i].get()) {
                frozen_[i] = std::move(pending_[i]);
                continue;
            }
            auto page = frozen_[i].edit(memory_);
            if (!page) return std::unexpected(page.error());
            for (unsigned b = 0; b < delta->head.size(); ++b) {
                for (auto p = delta->head[b]; p; p = delta->links[p - 1].next) {
                    const auto& link = delta->links[p - 1];
                    if (auto r = (*page)->add(b, link.id, link.hash32); !r) return r;
                }
            }
            pending_[i] = {};
        }
        return {};
    }
};

// Stores deduplicated string bytes inside 64 KiB immutable-after-publish arena
// blocks (with oversized strings spilled to BlobStore) so high-cardinality
// sheets avoid per-string heap/Blob headers.
class SegmentedStringPool {
    static constexpr unsigned SegmentSize = 4096;
    static constexpr unsigned shards = 64;
    static constexpr unsigned buckets = 512;
    static constexpr uint32_t kLargeFlag = 0x80000000u;
    static constexpr uint32_t kChunkCap = 65536u;

    struct Entry {
        uint32_t chunk;
        uint32_t offset;
        uint32_t len;
        uint32_t escaped_delta;
    };
    struct Segment {
        std::array<Entry, SegmentSize> items{};
        explicit Segment(EnvAllocator&) noexcept {}
        auto copy(const Segment& source) noexcept -> Expected<void> {
            items = source.items;
            return {};
        }
    };
    struct CharBlock {
        std::array<char, kChunkCap> data{};
        explicit CharBlock(EnvAllocator&) noexcept {}
        auto copy(const CharBlock& source) noexcept -> Expected<void> {
            data = source.data;
            return {};
        }
    };
    struct Index {
        struct Link { uint32_t id, next, hash32; };
        std::array<uint32_t, buckets> head{};
        Vec<Link> links;
        explicit Index(EnvAllocator& a) noexcept : links(a, Budget::private_chunks) {}
        auto copy(const Index& source) noexcept -> Expected<void> {
            head = source.head;
            return links.append(source.links.data(), source.links.size());
        }
        auto add(unsigned bucket, uint32_t id, uint32_t h32) noexcept -> Expected<void> {
            if (auto r = links.push({id, head[bucket], h32}); !r) return r;
            head[bucket] = static_cast<uint32_t>(links.size());
            return {};
        }
    };

    Environment& env_;
    Vec<SharedPage<Segment>> segments_;
    Vec<SharedPage<CharBlock>> chunks_;
    Vec<Blob> large_blobs_;
    std::array<SharedPage<Index>, shards> frozen_, pending_;
    uint32_t count_{};
    uint32_t tail_used_{};
    uint64_t large_bytes_{};

    auto data_ptr(const Entry& e) const noexcept -> const char* {
        if (!e.len) return "";
        if (e.chunk & kLargeFlag) return large_blobs_[e.chunk & ~kLargeFlag].text().data();
        return chunks_[e.chunk].get()->data.data() + e.offset;
    }

public:
    struct StringView {
        const char* ptr;
        uint32_t len;
        uint32_t escaped_delta;
    };

    explicit SegmentedStringPool(Environment& e) noexcept
        : env_(e),
          segments_(e.memory, Budget::private_chunks),
          chunks_(e.memory, Budget::private_chunks),
          large_blobs_(e.memory, Budget::private_chunks) {}

    uint32_t size() const noexcept { return count_; }

    auto view(uint32_t id) const noexcept -> StringView {
        const auto& e = segments_[id / SegmentSize].get()->items[id % SegmentSize];
        return {data_ptr(e), e.len, e.escaped_delta};
    }

    auto operator[](uint32_t id) const noexcept -> Text {
        const auto sv = view(id);
        return {sv.ptr, sv.len};
    }

    uint64_t retained_bytes() const noexcept {
        uint64_t bytes = large_bytes_
            + segments_.capacity() * sizeof(SharedPage<Segment>)
            + segments_.size() * SharedPage<Segment>::block_bytes
            + chunks_.capacity() * sizeof(SharedPage<CharBlock>)
            + chunks_.size() * SharedPage<CharBlock>::block_bytes
            + large_blobs_.capacity() * sizeof(Blob);
        for (const auto& page : frozen_) {
            if (auto index = page.get()) {
                bytes += SharedPage<Index>::block_bytes + index->links.capacity() * sizeof(typename Index::Link);
            }
        }
        return bytes;
    }

    auto fork(const SegmentedStringPool& source) noexcept -> Expected<void> {
        if (auto r = segments_.reserve(source.segments_.size()); !r) return r;
        for (std::size_t i = 0; i < source.segments_.size(); ++i)
            if (auto r = segments_.push(source.segments_[i]); !r) return r;
        if (auto r = chunks_.reserve(source.chunks_.size()); !r) return r;
        for (std::size_t i = 0; i < source.chunks_.size(); ++i)
            if (auto r = chunks_.push(source.chunks_[i]); !r) return r;
        if (auto r = large_blobs_.reserve(source.large_blobs_.size()); !r) return r;
        for (std::size_t i = 0; i < source.large_blobs_.size(); ++i)
            if (auto r = large_blobs_.push(source.large_blobs_[i]); !r) return r;
        frozen_ = source.frozen_;
        pending_ = source.pending_;
        count_ = source.count_;
        tail_used_ = source.tail_used_;
        large_bytes_ = source.large_bytes_;
        return {};
    }

    auto intern(Text value, uint32_t& out_expanded_len) noexcept -> Expected<uint32_t> {
        if (value.size() > UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        const uint64_t hash = fast_hash_text(value);
        const unsigned shard = static_cast<unsigned>(hash & (shards - 1u));
        const unsigned bucket = static_cast<unsigned>((hash >> 6) & (buckets - 1u));
        const uint32_t h32 = static_cast<uint32_t>(hash ^ (hash >> 32));
        for (auto index : {pending_[shard].get(), frozen_[shard].get()}) {
            if (!index) continue;
            for (auto i = index->head[bucket]; i; i = index->links[i - 1].next) {
                const auto& link = index->links[i - 1];
                if (link.hash32 != h32) continue;
                const auto& e = segments_[link.id / SegmentSize].get()->items[link.id % SegmentSize];
                if (e.len != value.size()) continue;
                if (e.len == 0 || std::memcmp(data_ptr(e), value.data(), e.len) == 0) {
                    out_expanded_len = e.len + e.escaped_delta;
                    return link.id;
                }
            }
        }
        if (count_ == UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        const uint32_t len = static_cast<uint32_t>(value.size());
        const uint32_t delta = xml_escape_delta(value);
        Entry entry{0, 0, len, delta};
        if (len > 0) {
            if (len <= kChunkCap) {
                const bool need_new = !chunks_.size() || !chunks_[chunks_.size() - 1].unique() ||
                                      len > kChunkCap - tail_used_;
                if (need_new) {
                    if (chunks_.size() >= kLargeFlag) return std::unexpected(InternalError::BudgetExceeded);
                    if (auto r = chunks_.push({}); !r) return std::unexpected(r.error());
                    auto block = chunks_[chunks_.size() - 1].edit(env_.memory);
                    if (!block) {
                        chunks_.truncate(chunks_.size() - 1);
                        return std::unexpected(block.error());
                    }
                    tail_used_ = 0;
                }
                auto block = chunks_[chunks_.size() - 1].edit(env_.memory);
                if (!block) return std::unexpected(block.error());
                std::memcpy((*block)->data.data() + tail_used_, value.data(), len);
                entry.chunk = static_cast<uint32_t>(chunks_.size() - 1);
                entry.offset = tail_used_;
                tail_used_ += len;
            } else {
                if (large_blobs_.size() >= kLargeFlag) return std::unexpected(InternalError::BudgetExceeded);
                auto blob = env_.blobs.copy(value, Budget::private_chunks);
                if (!blob) return std::unexpected(blob.error());
                const uint64_t retained = blob->retained_bytes();
                if (auto r = large_blobs_.push(std::move(*blob)); !r) return std::unexpected(r.error());
                large_bytes_ += retained;
                entry.chunk = kLargeFlag | static_cast<uint32_t>(large_blobs_.size() - 1);
            }
        }
        const auto slot = count_ / SegmentSize;
        if (slot == segments_.size()) {
            if (auto r = segments_.push({}); !r) return std::unexpected(r.error());
        }
        auto tail = segments_[slot].edit(env_.memory);
        if (!tail) return std::unexpected(tail.error());
        auto index = pending_[shard].edit(env_.memory);
        if (!index) return std::unexpected(index.error());
        if (auto r = (*index)->add(bucket, count_, h32); !r) return std::unexpected(r.error());
        (*tail)->items[count_ % SegmentSize] = entry;
        out_expanded_len = len + delta;
        return count_++;
    }

    auto prepare(Cancel cancel) noexcept -> Expected<void> {
        for (unsigned i = 0; i < shards; ++i) {
            auto delta = pending_[i].get();
            if (!delta) continue;
            if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
            if (!frozen_[i].get()) {
                frozen_[i] = std::move(pending_[i]);
                continue;
            }
            auto page = frozen_[i].edit(env_.memory);
            if (!page) return std::unexpected(page.error());
            for (unsigned b = 0; b < delta->head.size(); ++b) {
                for (auto p = delta->head[b]; p; p = delta->links[p - 1].next) {
                    const auto& link = delta->links[p - 1];
                    if (auto r = (*page)->add(b, link.id, link.hash32); !r) return r;
                }
            }
            pending_[i] = {};
        }
        return {};
    }
};

struct SheetPools {
    struct Insertion { uint32_t offset, string_id; };
    std::atomic_size_t refs{1};
    Environment& env;
    SegmentedStringPool strings;
    // The matrix ABI supplies existing xf IDs. Preserve these physical IDs
    // even when the order of first use differs from the source stylesheet.
    SegmentedAppendPool<uint32_t> formats;
    Vec<Insertion> text;
    uint64_t expanded_text_bytes_{};
    explicit SheetPools(Environment& e) noexcept
        : env(e), strings(e), formats(e.memory), text(e.memory, Budget::private_chunks) {}
    uint64_t expanded_text_bytes() const noexcept { return expanded_text_bytes_; }
    uint64_t retained_bytes() const noexcept {
        return sizeof(SheetPools) + text.capacity() * sizeof(Insertion)
            + strings.retained_bytes() + formats.retained_bytes();
    }
    void release() noexcept {
        if (refs.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
        auto& memory = env.memory;
        std::destroy_at(this);
        memory.release(Budget::private_chunks, this, sizeof(SheetPools));
    }
    struct Drop { void operator()(SheetPools* p) const noexcept { p->release(); } };
    using Owner = std::unique_ptr<SheetPools, Drop>;
    static auto edit(Environment& env, const SheetPools* source) noexcept -> Expected<Owner> {
        auto p = env.memory.allocate(Budget::private_chunks, sizeof(SheetPools));
        if (!p) return std::unexpected(p.error());
        Owner out(std::construct_at(static_cast<SheetPools*>(*p), env));
        if (source) {
            if (auto r = out->strings.fork(source->strings); !r) return std::unexpected(r.error());
            if (auto r = out->formats.fork(source->formats); !r) return std::unexpected(r.error());
        }
        return out;
    }
    auto append(Text value, std::size_t offset) noexcept -> Expected<void> {
        if (offset > UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        uint32_t expanded_len = 0;
        auto id = strings.intern(value, expanded_len);
        if (!id) return std::unexpected(id.error());
        if (auto r = text.push({static_cast<uint32_t>(offset), *id}); !r) return r;
        expanded_text_bytes_ += expanded_len;
        return {};
    }
    auto append_cached(Text value, std::size_t offset, bool& has_last, uint32_t& last_id,
                       SegmentedStringPool::StringView& last_view) noexcept -> Expected<void> {
        if (offset > UINT32_MAX) return std::unexpected(InternalError::BudgetExceeded);
        if (has_last && value.size() == last_view.len &&
            (value.empty() || std::memcmp(value.data(), last_view.ptr, last_view.len) == 0)) {
            if (auto r = text.push({static_cast<uint32_t>(offset), last_id}); !r) return r;
            expanded_text_bytes_ += static_cast<uint64_t>(last_view.len) + last_view.escaped_delta;
            return {};
        }
        uint32_t expanded_len = 0;
        auto id = strings.intern(value, expanded_len);
        if (!id) return std::unexpected(id.error());
        if (auto r = text.push({static_cast<uint32_t>(offset), *id}); !r) return r;
        last_id = *id;
        last_view = strings.view(*id);
        has_last = true;
        expanded_text_bytes_ += expanded_len;
        return {};
    }
    auto format(uint32_t xf) noexcept -> Expected<uint32_t> {
        auto id = formats.intern(uint64_t(xf), [=](uint32_t old) { return old == xf; },
                                 [=]() -> Expected<uint32_t> { return xf; });
        if (!id) return std::unexpected(id.error());
        return formats[*id];
    }
};
} // namespace ox
