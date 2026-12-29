#include "ox/Memory.hpp"
#include <bit>

namespace ox {
// MurmurHash64A, used only for in-process bucket selection. Equality
// always includes the byte comparison. Unaligned frames are common.
static auto content_hash(Bytes bytes) noexcept -> std::uint64_t {
    constexpr std::uint64_t m = 0xc6a4a7935bd1e995ULL;
    auto hash = std::uint64_t(bytes.size()) * m;
    while (bytes.size() >= 8) {
        std::uint64_t word;
        std::memcpy(&word, bytes.data(), sizeof word);
        word *= m;
        word ^= word >> 47;
        hash = (hash ^ (word * m)) * m;
        bytes = bytes.subspan(8);
    }
    if (!bytes.empty()) {
        std::uint64_t tail{};
        std::memcpy(&tail, bytes.data(), bytes.size());
        hash = (hash ^ tail) * m;
    }
    hash ^= hash >> 47;
    hash *= m;
    return hash ^ (hash >> 47);
}

struct Blob::Block {
    BlobStore& owner;
    Block* next{};
    Block** link{};
    std::uint64_t hash{};
    std::size_t size;
    Budget budget;
    bool indexed{};
    std::atomic_size_t refs{1};
    Block(BlobStore& store, std::size_t n, Budget b) noexcept : owner(store), size(n), budget(b) {}
    const std::byte* data() const noexcept { return reinterpret_cast<const std::byte*>(this + 1); }

    void prepend(Block*& head) noexcept {
        link = &head;
        next = std::exchange(head, this);
        if (next) next->link = &this->next;
    }
};

struct BlobStore::Segment {
    Segment* older;
    std::size_t base;
    std::size_t count;
    Blob::Block** slots;
    // The allocation holds the directory header, alignment and [base, base + count).
    static constexpr std::size_t padding = 63;
    std::size_t bytes() const noexcept {
        return sizeof(Segment) + padding + count * sizeof(Blob::Block*);
    }
};

auto BlobStore::Shard::slot(std::size_t i) noexcept -> Blob::Block*& {
    if (i == 0) return inline_slot;
    auto* page = newest;
    while (i < page->base) page = page->older;
    return page->slots[i - page->base];
}

auto BlobStore::Shard::head(std::uint64_t hash) noexcept -> Blob::Block*& {
    // Low bits select the shard. Until a split, both halves use the old slot.
    const auto base = std::bit_floor(std::size_t{buckets});
    const auto i = static_cast<std::size_t>(hash / shard_count) & (2 * base - 1);
    return slot(i < buckets ? i : i - base);
}

void BlobStore::Shard::split(EnvAllocator& memory) noexcept {
    if (buckets == UINT32_MAX) return;
    const auto base = std::bit_floor(std::size_t{buckets});
    if (buckets == 1 || (buckets >= 8 && buckets == base)) {
        // Directory growth is optional. A tight budget can still use the
        // existing chains and never needs a second copy of the old table.
        const std::size_t seg_count = buckets == 1 ? 7 : buckets;
        if (seg_count > (SIZE_MAX - sizeof(Segment) - Segment::padding) / sizeof(Blob::Block*)) return;
        std::size_t space = Segment::padding + seg_count * sizeof(Blob::Block*);
        auto mem = memory.allocate(Budget::shared_baseline, sizeof(Segment) + space);
        if (!mem) return;
        auto* page = std::construct_at(static_cast<Segment*>(*mem));
        void* start = page + 1;
        auto* slots = static_cast<Blob::Block**>(std::align(64, space - Segment::padding, start, space));
        *page = {newest, buckets, seg_count, slots};
        newest = page;
    }
    auto& lower = slot(buckets - base);
    auto& upper = slot(buckets);
    upper = nullptr;
    auto* p = std::exchange(lower, nullptr);
    while (p) {
        auto* next = p->next;
        p->prepend((p->hash / shard_count) & base ? upper : lower);
        p = next;
    }
    ++buckets;
}

void BlobStore::Shard::merge(EnvAllocator& memory) noexcept {
    --buckets;
    const auto span = std::bit_floor(std::size_t{buckets});
    auto& lower = slot(buckets - span);
    auto* p = slot(buckets);
    while (p) {
        auto* next = p->next;
        p->prepend(lower);
        p = next;
    }
    if (buckets == newest->base) {
        auto* page = std::exchange(newest, newest->older);
        memory.release(Budget::shared_baseline, page, page->bytes());
    }
}

Blob::Blob(const Blob& other) noexcept : block_(other.block_) {
    if (block_) block_->refs.fetch_add(1, std::memory_order_relaxed);
}
Blob::~Blob() {
    if (!block_) return;
    auto& store = block_->owner;
    if (block_->indexed) {
        // Only a non-final release may bypass the gate. A final release
        // serializes with lookup, so the weak index can never revive zero.
        auto refs = block_->refs.load(std::memory_order_relaxed);
        while (refs > 1)
            if (block_->refs.compare_exchange_weak(refs, refs - 1, std::memory_order_acq_rel)) return;
        auto& shard = store.shards_[block_->hash % BlobStore::shard_count];
        std::lock_guard lock(shard.gate);
        if (block_->refs.fetch_sub(1, std::memory_order_acq_rel) != 1) return;
        *block_->link = block_->next;
        if (block_->next) block_->next->link = block_->link;
        if (--shard.live < shard.buckets && shard.buckets > BlobStore::inline_buckets)
            shard.merge(store.memory);
    } else if (block_->refs.fetch_sub(1, std::memory_order_acq_rel) != 1) {
        return;
    }
    auto size = sizeof(Block) + block_->size;
    auto budget = block_->budget;
    std::destroy_at(block_);
    store.memory.release(budget, block_, size);
}
std::size_t Blob::retained_bytes() const noexcept { return block_ ? sizeof(Block) + block_->size : 0; }
Bytes Blob::bytes() const noexcept { return block_ ? Bytes(block_->data(), block_->size) : Bytes{}; }

auto BlobStore::allocate(std::size_t size, Budget b, std::byte*& data) noexcept -> Expected<Blob> {
    if (size > SIZE_MAX - sizeof(Blob::Block)) return std::unexpected(InternalError::BudgetExceeded);
    auto mem = memory.allocate(b, sizeof(Blob::Block) + size);
    if (!mem) return std::unexpected(mem.error());
    auto block = std::construct_at(static_cast<Blob::Block*>(*mem), *this, size, b);
    data = reinterpret_cast<std::byte*>(block + 1);
    return Blob(block);
}

auto BlobStore::intern(Bytes bytes, Budget b) noexcept -> Expected<Blob> {
    if (bytes.size() > SIZE_MAX - sizeof(Blob::Block)) return std::unexpected(InternalError::BudgetExceeded);
    if (b != Budget::private_chunks) return index(bytes, b, nullptr);
    return copy_unindexed(bytes, b);
}

auto BlobStore::copy_unindexed(Bytes bytes, Budget b) noexcept -> Expected<Blob> {
    if (bytes.size() > SIZE_MAX - sizeof(Blob::Block)) return std::unexpected(InternalError::BudgetExceeded);
    // Edits share by Blob reference across snapshots, never by content;
    // transient staging buffers also avoid indexing overhead.
    std::byte* dest{};
    auto blob = allocate(bytes.size(), b, dest);
    if (blob && !bytes.empty()) std::memcpy(dest, bytes.data(), bytes.size());
    return blob;
}

auto BlobStore::transfer_unindexed(Blob&& staged, Budget target) noexcept -> Expected<Blob> {
    if (!staged.block_ || staged.block_->budget == target) return std::move(staged);
    const auto total = sizeof(Blob::Block) + staged.block_->size;
    if (auto r = memory.charge(target, total); !r) return std::unexpected(r.error());
    memory.refund(staged.block_->budget, total);
    staged.block_->budget = target;
    return std::move(staged);
}

auto BlobStore::index(Bytes bytes, Budget b, Blob* staged) noexcept -> Expected<Blob> {
    const auto hash = content_hash(bytes);
    auto& shard = shards_[hash % shard_count];
    std::lock_guard lock(shard.gate);
    for (auto p = shard.head(hash); p; p = p->next) {
        if (p->hash == hash && p->size == bytes.size() &&
            (bytes.empty() || !std::memcmp(p->data(), bytes.data(), bytes.size()))) {
            p->refs.fetch_add(1, std::memory_order_relaxed);
            return Blob(p);
        }
    }

    Blob result;
    if (staged) {
        // Transfer the completed buffer only on a miss. On failure its
        // destructor still refunds staging and no partial block is visible.
        const auto size = sizeof(Blob::Block) + bytes.size();
        if (auto r = memory.charge(b, size); !r) return std::unexpected(r.error());
        memory.refund(Budget::staging, size);
        result = std::move(*staged);
        result.block_->budget = b;
    } else {
        std::byte* dest{};
        auto fresh = allocate(bytes.size(), b, dest);
        if (!fresh) return std::unexpected(fresh.error());
        if (!bytes.empty()) std::memcpy(dest, bytes.data(), bytes.size());
        result = std::move(*fresh);
    }
    if (++shard.live > shard.buckets) shard.split(memory);
    result.block_->hash = hash;
    result.block_->indexed = true;
    result.block_->prepend(shard.head(hash));
    return result;
}
} // namespace ox
