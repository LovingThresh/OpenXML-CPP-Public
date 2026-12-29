#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <expected>
#include <limits>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ox {

enum class InternalError {
    InvalidArgument, InvalidXml, BudgetExceeded, ViewPinBudget, MalformedArchive, SecurityLimit, Encrypted, Cancelled, Stale, Busy, Quarantined, Validation, Conflict, ReadOnly, Unsupported
};
template<class T> using Expected = std::expected<T, InternalError>;
enum class Budget : unsigned { shared_baseline, private_chunks, undo, staging, decompress, pinned_views, blob_leases, count };
constexpr auto budget_count = static_cast<unsigned>(Budget::count);
using Limits = std::array<std::size_t, budget_count>;

// A thread keeps its lane across calls. Collisions only affect contention.
constexpr unsigned reader_lanes = 16;
inline auto reader_lane() noexcept -> unsigned {
    static std::atomic_uint next{};
    static thread_local unsigned cached = 0;
    unsigned v = cached;
    if (!v) [[unlikely]] {
        v = (next.fetch_add(1, std::memory_order_relaxed) % reader_lanes) + 1;
        cached = v;
    }
    return v - 1;
}

// Use the more compact exclusive lock for each stripe. On Windows the
// slim reader/writer lock fits in a pointer while std::mutex spans two lines.
// Both are always acquired exclusively, including on the reader path.
using StripeMutex = std::conditional_t<(sizeof(std::shared_mutex) < sizeof(std::mutex)),
                                       std::shared_mutex, std::mutex>;

// A short reader locks a single lane. Writers lock all lanes in order.
// A caller must never nest operations on the same gate or upgrade a lock.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
class ReaderGate {
    struct alignas(64) Lane { StripeMutex gate; };
    Lane lanes_[reader_lanes];
public:
    auto local() noexcept -> StripeMutex& { return lanes_[reader_lane()].gate; }
    void lock() { for (auto& lane : lanes_) lane.gate.lock(); }
    void unlock() noexcept { for (auto& lane : lanes_) lane.gate.unlock(); }
};

class EnvAllocator {
    static constexpr unsigned tracked_budgets = budget_count - 2; // excludes pinned_views & blob_leases
    struct alignas(64) Account {
        std::atomic_size_t bytes{};
    };
    std::array<Account, tracked_budgets> accounts_{};
    // Only unspent credit moves. Fast-path give() uses fetch_add and may
    // transiently overshoot 2*batch while a sibling thread spills excess.
    // Capping batch at frozen >> 12 guarantees free never wraps or reaches
    // the frozen sentinel even under concurrent refunds and SIZE_MAX limits.
    struct Credits {
        static constexpr std::size_t frozen = std::size_t{1} << (sizeof(std::size_t) * 8 - 1);
        static constexpr std::size_t max_batch = frozen >> 12;
        struct alignas(64) Lane {
            StripeMutex gate;
            std::atomic_size_t free{};
            std::atomic_size_t extra{}; // hosts per-lane allocations count on pins_
            std::uint8_t donor{};
        };
        static_assert(sizeof(Lane) == 64);
        struct LaneLock {
            Credits& pool;
            unsigned idx;
            LaneLock(Credits& p, unsigned i) noexcept : pool(p), idx(i) { pool.lock_lane(i); }
            ~LaneLock() { pool.unlock_lane(idx); }
            LaneLock(const LaneLock&) = delete;
            LaneLock& operator=(const LaneLock&) = delete;
        };
        Lane lanes[reader_lanes]{};
        alignas(64) std::atomic_size_t reserve{};
        alignas(64) std::size_t held[reader_lanes]{};

        void lock_lane(unsigned i) noexcept {
            lanes[i].gate.lock();
            held[i] = lanes[i].free.exchange(frozen, std::memory_order_relaxed);
        }
        void unlock_lane(unsigned i) noexcept {
            lanes[i].free.fetch_add(held[i] - frozen, std::memory_order_relaxed);
            lanes[i].gate.unlock();
        }
        void init(std::size_t limit, std::size_t batch) noexcept {
            reserve.store(limit - batch * reader_lanes, std::memory_order_relaxed);
            for (auto& lane : lanes) lane.free.store(batch, std::memory_order_relaxed);
        }
        void lock() noexcept { for (unsigned i = 0; i < reader_lanes; ++i) lock_lane(i); }
        void unlock() noexcept { for (unsigned i = 0; i < reader_lanes; ++i) unlock_lane(i); }
        std::size_t available_locked() const noexcept {
            auto sum = reserve.load(std::memory_order_relaxed);
            for (const auto h : held) sum += h;
            return sum;
        }
        // The destination is frozen. A small cross-thread refund can stay
        // entirely on the consumer's lane when the reserve is empty. Try
        // that lane first next time. Never wait on a second lane here.
        bool borrow(unsigned dst_idx, std::size_t need, std::size_t batch) noexcept {
            auto& dst = lanes[dst_idx];
            for (unsigned n = 0; n < reader_lanes; ++n) {
                const auto i = (dst.donor + n) % reader_lanes;
                auto& src = lanes[i].free;
                auto free = src.load(std::memory_order_relaxed);
                while (free < frozen && free >= need) {
                    const auto transfer = std::min(free, std::max(batch, need));
                    if (src.compare_exchange_strong(free, free - transfer, std::memory_order_relaxed)) {
                        held[dst_idx] = transfer - need;
                        dst.donor = static_cast<std::uint8_t>(i);
                        return true;
                    }
                }
            }
            return false;
        }
#if defined(_MSC_VER)
        __declspec(noinline)
#else
        __attribute__((noinline))
#endif
        bool take_slow(unsigned idx, std::size_t bytes, std::size_t lim, std::size_t batch) noexcept {
            if (bytes > lim) return false;
            {
                LaneLock lock(*this, idx);
                if (held[idx] >= bytes) {
                    held[idx] -= bytes;
                    return true;
                }
                const auto need = bytes - held[idx];
                auto left = reserve.load(std::memory_order_relaxed);
                while (left >= need) {
                    const auto transfer = std::min(left, std::max(batch, need));
                    if (reserve.compare_exchange_weak(left, left - transfer, std::memory_order_relaxed)) {
                        held[idx] = transfer - need;
                        return true;
                    }
                }
                if (borrow(idx, need, batch)) return true;
            }
            // Near exhaustion a request may span several lanes. Recheck
            // under the ordered locks before changing any remaining credit.
            std::lock_guard lock(*this);
            const auto free = available_locked();
            if (free < bytes) return false;
            for (auto& h : held) h = 0;
            reserve.store(free - bytes, std::memory_order_relaxed);
            return true;
        }
        bool take(std::size_t bytes, std::size_t lim, std::size_t batch) noexcept {
            const auto idx = reader_lane();
            auto& lane = lanes[idx];
            auto free = lane.free.load(std::memory_order_relaxed);
            while (free < frozen && free >= bytes)
                if (lane.free.compare_exchange_weak(free, free - bytes, std::memory_order_relaxed)) return true;
            return take_slow(idx, bytes, lim, batch);
        }
#if defined(_MSC_VER)
        __declspec(noinline)
#else
        __attribute__((noinline))
#endif
        void give_spill(unsigned idx, std::size_t batch, std::size_t cap) noexcept {
            LaneLock lock(*this, idx);
            if (held[idx] > cap) {
                reserve.fetch_add(held[idx] - batch, std::memory_order_relaxed);
                held[idx] = batch;
            }
        }
#if defined(_MSC_VER)
        __declspec(noinline)
#else
        __attribute__((noinline))
#endif
        void give_large(unsigned idx, std::size_t bytes, std::size_t batch, std::size_t cap) noexcept {
            LaneLock lock(*this, idx);
            auto& h = held[idx];
            if (h >= batch) {
                if (h > cap) {
                    reserve.fetch_add(h - batch, std::memory_order_relaxed);
                    h = batch;
                }
                reserve.fetch_add(bytes, std::memory_order_relaxed);
            } else {
                const auto fill = batch - h;
                if (bytes >= fill) {
                    h = batch;
                    reserve.fetch_add(bytes - fill, std::memory_order_relaxed);
                } else {
                    h += bytes;
                }
            }
        }
        void give(std::size_t bytes, std::size_t batch, std::size_t cap) noexcept {
            const auto idx = reader_lane();
            if (bytes <= batch) [[likely]] {
                const auto prev = lanes[idx].free.fetch_add(bytes, std::memory_order_relaxed);
                if (prev <= cap - bytes) [[likely]] return;
                give_spill(idx, batch, cap);
                return;
            }
            give_large(idx, bytes, batch, cap);
        }
    };
    mutable Credits pins_, leases_;
    struct alignas(64) Meta {
        std::array<std::size_t, budget_count> limits{};
        std::size_t pin_batch{}, pin_cap{};
        std::size_t lease_batch{}, lease_cap{};
    } meta_{};
#ifdef _MSC_VER
#pragma warning(pop)
#endif

    Credits* credits(Budget b) const noexcept {
        if (b == Budget::pinned_views) return &pins_;
        if (b == Budget::blob_leases) return &leases_;
        return nullptr;
    }

public:
    explicit EnvAllocator(const Limits& limits) noexcept {
        meta_.limits = limits;
        // A pin lane can retain a full equal share. Keep more lease credit
        // mobile because the refund often arrives on a different lane.
        const auto pins = limit(Budget::pinned_views), leases = limit(Budget::blob_leases);
        meta_.pin_batch = std::min(pins / (2 * reader_lanes), Credits::max_batch);
        meta_.pin_cap = 2 * meta_.pin_batch;
        meta_.lease_batch = std::min(leases / (4 * reader_lanes), Credits::max_batch);
        meta_.lease_cap = 2 * meta_.lease_batch;
        pins_.init(pins, meta_.pin_batch);
        leases_.init(leases, meta_.lease_batch);
    }
    auto allocations() const noexcept -> std::size_t {
        std::size_t sum = 0;
        for (const auto& lane : pins_.lanes) sum += lane.extra.load(std::memory_order_relaxed);
        return sum;
    }
    auto limit(Budget b) const noexcept -> std::size_t {
        return meta_.limits[static_cast<unsigned>(b)];
    }
    auto used(Budget b) const noexcept -> std::size_t {
        if (auto* pool = credits(b)) {
            std::lock_guard lock(*pool);
            return limit(b) - pool->available_locked();
        }
        return accounts_[static_cast<unsigned>(b)].bytes.load(std::memory_order_relaxed);
    }
    auto charge(Budget b, std::size_t bytes) noexcept -> Expected<void> {
        if (b >= Budget::count || !bytes) return std::unexpected(InternalError::InvalidArgument);
        if (b == Budget::pinned_views) {
            if (pins_.take(bytes, meta_.limits[static_cast<unsigned>(Budget::pinned_views)], meta_.pin_batch))
                return {};
            return std::unexpected(InternalError::ViewPinBudget);
        }
        if (b == Budget::blob_leases) {
            if (leases_.take(bytes, meta_.limits[static_cast<unsigned>(Budget::blob_leases)], meta_.lease_batch))
                return {};
            return std::unexpected(InternalError::BudgetExceeded);
        }
        const auto lim = meta_.limits[static_cast<unsigned>(b)];
        auto& a = accounts_[static_cast<unsigned>(b)];
        // Never publish a rejected debit, even transiently. Concurrent
        // fetch_add followed by rollback could wrap before the rollback.
        auto old = a.bytes.load(std::memory_order_relaxed);
        do {
            if (bytes > lim - old) return std::unexpected(InternalError::BudgetExceeded);
        } while (!a.bytes.compare_exchange_weak(old, old + bytes, std::memory_order_relaxed));
        return {};
    }
    void refund(Budget b, std::size_t bytes) noexcept {
        if (b == Budget::pinned_views) return pins_.give(bytes, meta_.pin_batch, meta_.pin_cap);
        if (b == Budget::blob_leases) return leases_.give(bytes, meta_.lease_batch, meta_.lease_cap);
        accounts_[static_cast<unsigned>(b)].bytes.fetch_sub(bytes, std::memory_order_relaxed);
    }
    auto allocate(Budget b, std::size_t bytes) noexcept -> Expected<void*> {
        if (auto r = charge(b, bytes); !r) return std::unexpected(r.error());
        pins_.lanes[reader_lane()].extra.fetch_add(1, std::memory_order_relaxed);
        if (void* p = std::malloc(bytes)) return p;
        refund(b, bytes);
        return std::unexpected(InternalError::BudgetExceeded);
    }
    void release(Budget b, void* p, std::size_t bytes) noexcept {
        if (!p) return;
        std::free(p);
        refund(b, bytes);
    }
};

// Only a writer can fork a directory. Readers pin its immutable pages,
// including the partially filled tail, without retaining earlier versions.
template<class T> class SharedPage {
    struct Block {
        std::atomic_size_t refs{1};
        EnvAllocator& memory;
        Budget budget;
        T value;
        explicit Block(EnvAllocator& a, Budget b) noexcept : memory(a), budget(b), value(a) {}
    };
    Block* block_{};
public:
    SharedPage() = default;
    SharedPage(const SharedPage& p) noexcept : block_(p.block_) {
        if (block_) block_->refs.fetch_add(1, std::memory_order_relaxed);
    }
    SharedPage(SharedPage&& p) noexcept : block_(std::exchange(p.block_, nullptr)) {}
    SharedPage& operator=(SharedPage p) noexcept {
        std::swap(block_, p.block_);
        return *this;
    }
    ~SharedPage() {
        if (block_ && block_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            auto& memory = block_->memory;
            const auto budget = block_->budget;
            std::destroy_at(block_);
            memory.release(budget, block_, sizeof(Block));
        }
    }
    const T* get() const noexcept { return block_ ? &block_->value : nullptr; }
    static constexpr std::size_t block_bytes = sizeof(Block);
    bool unique() const noexcept { return block_ && block_->refs.load(std::memory_order_acquire) == 1; }
    auto initialize(EnvAllocator& memory, Budget budget = Budget::private_chunks) noexcept -> Expected<T*> {
        auto p = memory.allocate(budget, sizeof(Block));
        if (!p) return std::unexpected(p.error());
        SharedPage next;
        next.block_ = std::construct_at(static_cast<Block*>(*p), memory, budget);
        *this = std::move(next);
        return &block_->value;
    }
    auto edit(EnvAllocator& memory, Budget budget = Budget::private_chunks) noexcept -> Expected<T*> {
        if (unique()) return &block_->value;
        SharedPage next;
        auto value = next.initialize(memory, budget);
        if (!value) return std::unexpected(value.error());
        if (block_) {
            if (auto r = (*value)->copy(block_->value); !r) return std::unexpected(r.error());
        }
        *this = std::move(next);
        return &block_->value;
    }
};

struct ValidationIssue {
    uint64_t path;
    uint32_t code, part, occurrence;
    bool introduced;
};
struct ValidationReport {
    uint64_t historical{}, current{}, introduced{};
    uint32_t reported{};
    void* context{};
    unsigned capacity{};
    void (*emit)(void*, unsigned, ValidationIssue) noexcept{};
};

struct Cancel {
    const std::atomic_bool* flag{};
    bool requested() const noexcept { return flag && flag->load(std::memory_order_relaxed); }
};

using Bytes = std::span<const std::byte>;
using Sha256Hex = std::array<char, 64>;
enum class FileOutcome { Published, Conflict, Failed, Uncertain, Unsupported };

class BlobStore;
class Blob {
    friend class BlobStore;
    struct Block;
    Block* block_{};
    explicit Blob(Block* b) noexcept : block_(b) {}
public:
    Blob() = default;
    Blob(const Blob&) noexcept;
    Blob(Blob&& other) noexcept : block_(std::exchange(other.block_, nullptr)) {}
    Blob& operator=(Blob other) noexcept { std::swap(block_, other.block_); return *this; }
    ~Blob();
    Bytes bytes() const noexcept;
    std::size_t retained_bytes() const noexcept;
    std::string_view text() const noexcept {
        auto b = bytes();
        return b.empty() ? std::string_view{} : std::string_view(reinterpret_cast<const char*>(b.data()), b.size());
    }
    explicit operator bool() const noexcept { return block_ != nullptr; }
};

// The weak index owns no data. The last shared reference unlinks under
// its slot's lock. Private edits and unfinished output never enter the index.
class BlobStore {
    friend class Blob;
    Expected<Blob> allocate(std::size_t, Budget, std::byte*&) noexcept;
    Expected<Blob> index(Bytes, Budget, Blob* staged) noexcept;
    Expected<Blob> transfer_unindexed(Blob&& staged, Budget target) noexcept;
    static constexpr unsigned shard_count = 64;
    static constexpr std::uint32_t inline_buckets = 1;
    struct Segment;
    // Linear hashing splits one chain at a time. Old bucket addresses
    // remain stable, including the back-links used by last-reference drops.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
    struct alignas(64) Shard {
        StripeMutex gate;
        std::uint32_t live{}, buckets{inline_buckets};
        Segment* newest{};
        Blob::Block* inline_slot{};

        Blob::Block*& slot(std::size_t i) noexcept;
        Blob::Block*& head(std::uint64_t hash) noexcept;
        void split(EnvAllocator&) noexcept;
        void merge(EnvAllocator&) noexcept;
    };
    static_assert(sizeof(Shard) == 64);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    Shard shards_[shard_count]{};
public:
    EnvAllocator& memory;
    explicit BlobStore(EnvAllocator& m) noexcept : memory(m) {}
    // Sample between benchmark phases, with all live blobs retained.
    std::size_t bucket_count_for_test(std::size_t* occupied = nullptr) noexcept {
        std::size_t total = 0;
        if (occupied) *occupied = 0;
        for (auto& shard : shards_) {
            std::lock_guard lock(shard.gate);
            total += shard.buckets;
            if (occupied) {
                for (std::size_t i = 0; i < shard.buckets; ++i)
                    if (shard.slot(i)) ++*occupied;
            }
        }
        return total;
    }
    Expected<Blob> intern(Bytes, Budget = Budget::shared_baseline) noexcept;
    Expected<Blob> copy_unindexed(Bytes, Budget) noexcept;

    // The writer may borrow the storage only for this call. The allocation
    // stays private until all bytes are initialized and the writer succeeds.
    template<class Write>
    Expected<Blob> assemble(std::size_t size, Write write) noexcept {
        std::byte* data{};
        auto staged = allocate(size, Budget::staging, data);
        if (!staged) return std::unexpected(staged.error());
        if (auto r = write(data); !r) return std::unexpected(r.error());
        return index(staged->bytes(), Budget::shared_baseline, &*staged);
    }

    template<class Write>
    Expected<Blob> assemble_unindexed(std::size_t size, Write write,
                                      Budget target = Budget::shared_baseline) noexcept {
        std::byte* data{};
        auto staged = allocate(size, Budget::staging, data);
        if (!staged) return std::unexpected(staged.error());
        if (auto r = write(data); !r) return std::unexpected(r.error());
        return transfer_unindexed(std::move(*staged), target);
    }

    Expected<Blob> copy(std::string_view v, Budget b = Budget::shared_baseline) noexcept {
        return intern(std::as_bytes(std::span(v)), b);
    }
};

class Arena {
    EnvAllocator* alloc_;
    Budget budget_;
    std::byte* begin_ = nullptr;
    std::size_t size_{}, cursor_{};
public:
    Arena(EnvAllocator& alloc, Budget budget) noexcept : alloc_(&alloc), budget_(budget) {}
    Arena(const Arena&) = delete;
    auto operator=(const Arena&) -> Arena& = delete;
    ~Arena() { alloc_->release(budget_, begin_, size_); }
    auto reserve(std::size_t bytes) noexcept -> Expected<void> {
        if (begin_) return std::unexpected(InternalError::InvalidArgument);
        auto mem = alloc_->allocate(budget_, bytes);
        if (!mem) return std::unexpected(mem.error());
        begin_ = static_cast<std::byte*>(*mem);
        size_ = bytes;
        return {};
    }
    auto take(std::size_t bytes, std::size_t align = alignof(std::max_align_t)) noexcept -> Expected<void*> {
        if (!align || (align & (align - 1)) || !bytes) return std::unexpected(InternalError::InvalidArgument);
        if (bytes > size_ - cursor_) return std::unexpected(InternalError::BudgetExceeded);
        void* p = begin_ + cursor_;
        auto space = size_ - cursor_;
        if (!std::align(align, bytes, p, space)) return std::unexpected(InternalError::BudgetExceeded);
        cursor_ = size_ - space + bytes;
        return p;
    }
    void reset() noexcept { cursor_ = 0; }
};

class SlabArena {
    struct Slab {
        Slab* next = nullptr;
        std::size_t size = 0;
        std::size_t cursor = 0;
    };
    EnvAllocator* alloc_;
    Budget budget_;
    std::size_t slab_bytes_;
    Slab* head_ = nullptr;
    Slab* current_ = nullptr;
public:
    static constexpr std::size_t kDefaultSlabBytes = 64u << 10;

    explicit SlabArena(EnvAllocator& alloc, Budget budget,
                       std::size_t slab_bytes = kDefaultSlabBytes) noexcept
        : alloc_(&alloc), budget_(budget), slab_bytes_(std::max<std::size_t>(slab_bytes, 256)) {}
    SlabArena(const SlabArena&) = delete;
    auto operator=(const SlabArena&) -> SlabArena& = delete;
    ~SlabArena() {
        Slab* node = head_;
        while (node) {
            Slab* next = node->next;
            const std::size_t total = node->size;
            alloc_->release(budget_, node, total);
            node = next;
        }
    }
    auto take(std::size_t bytes, std::size_t align = alignof(std::max_align_t)) noexcept -> Expected<void*> {
        if (!align || (align & (align - 1)) || !bytes) return std::unexpected(InternalError::InvalidArgument);
        if (align > alignof(std::max_align_t)) return std::unexpected(InternalError::InvalidArgument);
        auto try_slab = [&](Slab* s) noexcept -> void* {
            if (!s) return nullptr;
            std::byte* base = reinterpret_cast<std::byte*>(s);
            void* p = base + s->cursor;
            std::size_t space = s->size - s->cursor;
            if (!std::align(align, bytes, p, space)) return nullptr;
            s->cursor = s->size - space + bytes;
            return p;
        };
        if (void* p = try_slab(current_)) return p;
        if (current_ && current_->next) {
            for (Slab* s = current_->next; s; s = s->next) {
                s->cursor = sizeof(Slab);
                if (void* p = try_slab(s)) {
                    current_ = s;
                    return p;
                }
            }
        }
        const std::size_t header = (sizeof(Slab) + align - 1) & ~(align - 1);
        if (bytes > std::numeric_limits<std::size_t>::max() - header) {
            return std::unexpected(InternalError::BudgetExceeded);
        }
        const std::size_t min_needed = header + bytes;
        const std::size_t alloc_size = std::max(slab_bytes_, min_needed);
        auto mem = alloc_->allocate(budget_, alloc_size);
        if (!mem) return std::unexpected(mem.error());
        auto* s = static_cast<Slab*>(*mem);
        s->next = nullptr;
        s->size = alloc_size;
        s->cursor = sizeof(Slab);
        if (!head_) {
            head_ = s;
        } else {
            Slab* tail = current_ ? current_ : head_;
            while (tail->next) tail = tail->next;
            tail->next = s;
        }
        current_ = s;
        return try_slab(s);
    }
    void reset() noexcept {
        for (Slab* s = head_; s; s = s->next) s->cursor = sizeof(Slab);
        current_ = head_;
    }
};

template<class T>
class Vec {
    static_assert(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_destructible_v<T>);
    static_assert(alignof(T) <= alignof(std::max_align_t));
    EnvAllocator* alloc_;
    Budget budget_;
    T* data_ = nullptr;
    std::size_t size_{}, capacity_{};
    static constexpr auto max_count = std::numeric_limits<std::size_t>::max() / sizeof(T);
public:
    Vec(EnvAllocator& alloc, Budget budget) noexcept : alloc_(&alloc), budget_(budget) {}
    Vec(const Vec&) = delete;
    auto operator=(const Vec&) -> Vec& = delete;
    Vec(Vec&& v) noexcept : alloc_(v.alloc_), budget_(v.budget_), data_(std::exchange(v.data_, nullptr)),
        size_(std::exchange(v.size_, 0)), capacity_(std::exchange(v.capacity_, 0)) {}
    auto operator=(Vec&& other) noexcept -> Vec& {
        if (this != &other) {
            std::destroy_at(this);
            std::construct_at(this, std::move(other));
        }
        return *this;
    }
    ~Vec() {
        std::destroy_n(data_, size_);
        alloc_->release(budget_, data_, capacity_ * sizeof(T));
    }
    void truncate(std::size_t count) noexcept {
        if (count < size_) { std::destroy_n(data_ + count, size_-count); size_ = count; }
    }
    auto size() const noexcept -> std::size_t { return size_; }
    auto capacity() const noexcept -> std::size_t { return capacity_; }
    void clear() noexcept {
        std::destroy_n(data_, size_);
        size_ = 0;
    }
    auto data() noexcept -> T* { return data_; }
    auto data() const noexcept -> const T* { return data_; }
    auto operator[](std::size_t i) noexcept -> T& { return data_[i]; }
    auto operator[](std::size_t i) const noexcept -> const T& { return data_[i]; }
    auto reserve(std::size_t count) noexcept -> Expected<void> {
        if (count <= capacity_) return {};
        if (count > max_count) return std::unexpected(InternalError::BudgetExceeded);
        auto mem = alloc_->allocate(budget_, count * sizeof(T));
        if (!mem) return std::unexpected(mem.error());
        T* replacement = static_cast<T*>(*mem);
        if constexpr (std::is_trivially_copyable_v<T>) {
            if (size_) std::memcpy(replacement, data_, size_ * sizeof(T));
        } else {
            for (std::size_t i = 0; i < size_; ++i)
                std::construct_at(replacement + i, std::move(data_[i]));
            std::destroy_n(data_, size_);
        }
        alloc_->release(budget_, data_, capacity_ * sizeof(T));
        data_ = replacement;
        capacity_ = count;
        return {};
    }
    [[nodiscard]] auto append_uninitialized(std::size_t count) noexcept -> Expected<T*> {
        static_assert(std::is_trivially_copyable_v<T>);
        if (!count) return data_ + size_;
        if (count > max_count - size_) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t needed = size_ + count;
        if (needed > capacity_) {
            const std::size_t doubled = capacity_ > max_count / 2 ? max_count : std::max<std::size_t>(16, capacity_ * 2);
            auto r = reserve(std::max(needed, doubled));
            if (!r) return std::unexpected(r.error());
        }
        T* out = data_ + size_;
        size_ = needed;
        return out;
    }
    [[nodiscard]] auto append(const T* src, std::size_t count) noexcept -> Expected<void> {
        static_assert(std::is_trivially_copyable_v<T>);
        if (!count) return {};
        auto dest = append_uninitialized(count);
        if (!dest) return std::unexpected(dest.error());
        std::memcpy(*dest, src, count * sizeof(T));
        return {};
    }
    auto append(std::span<const T> values) noexcept -> Expected<void> requires std::is_trivially_copyable_v<T> {
        return append(values.data(), values.size());
    }
    [[nodiscard]] auto push(T value) noexcept -> Expected<void> {
        if (size_ == max_count) return std::unexpected(InternalError::BudgetExceeded);
        if (size_ == capacity_) {
            auto r = reserve(size_ > max_count / 2 ? max_count : std::max<std::size_t>(1, size_ * 2));
            if (!r) return r;
        }
        std::construct_at(data_ + size_, std::move(value));
        ++size_;
        return {};
    }
};

using String = Vec<char>;

template<class K, class V>
class FlatMap {
    using Entry = std::pair<K, V>;
    Vec<Entry> entries_;
    auto lower(const K& key) const noexcept -> std::size_t {
        std::size_t lo = 0, hi = entries_.size();
        while (lo < hi) {
            auto mid = lo + (hi - lo) / 2;
            if (entries_[mid].first < key) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }
public:
    FlatMap(EnvAllocator& alloc, Budget b) noexcept : entries_(alloc, b) {}
    auto find(const K& key) const noexcept -> const V* {
        auto i = lower(key);
        return i < entries_.size() && !(key < entries_[i].first) ? &entries_[i].second : nullptr;
    }
    [[nodiscard]] auto insert(K key, V value) noexcept -> Expected<bool> {
        static_assert(std::is_nothrow_swappable_v<Entry>);
        auto i = lower(key);
        if (i < entries_.size() && !(key < entries_[i].first)) return false;
        if (auto r = entries_.push({std::move(key), std::move(value)}); !r) return std::unexpected(r.error());
        for (auto j = entries_.size() - 1; j > i; --j) std::swap(entries_[j], entries_[j-1]);
        return true;
    }
};

template<class K, class V>
class HashMap {
    static_assert(std::is_integral_v<K> && std::is_trivially_copyable_v<V>);
    struct Slot {
        K key;
        V value;
        uint8_t occupied;
    };
    EnvAllocator* alloc_;
    Budget budget_;
    Slot* slots_ = nullptr;
    std::size_t cap_ = 0;
    std::size_t size_ = 0;

    static auto hash_key(K key) noexcept -> std::size_t {
        uint64_t x = static_cast<uint64_t>(key);
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        x ^= x >> 31;
        return static_cast<std::size_t>(x);
    }

    auto rehash(std::size_t new_cap) noexcept -> Expected<void> {
        constexpr auto max_slots = std::numeric_limits<std::size_t>::max() / sizeof(Slot);
        if (new_cap > max_slots) return std::unexpected(InternalError::BudgetExceeded);
        const std::size_t bytes = new_cap * sizeof(Slot);
        auto mem = alloc_->allocate(budget_, bytes);
        if (!mem) return std::unexpected(mem.error());
        auto* next = static_cast<Slot*>(*mem);
        std::memset(next, 0, bytes);
        const std::size_t mask = new_cap - 1;
        for (std::size_t i = 0; i < cap_; ++i) {
            if (!slots_[i].occupied) continue;
            std::size_t idx = hash_key(slots_[i].key) & mask;
            while (next[idx].occupied) idx = (idx + 1) & mask;
            next[idx] = slots_[i];
        }
        alloc_->release(budget_, slots_, cap_ * sizeof(Slot));
        slots_ = next;
        cap_ = new_cap;
        return {};
    }

public:
    HashMap(EnvAllocator& alloc, Budget budget) noexcept : alloc_(&alloc), budget_(budget) {}
    HashMap(const HashMap&) = delete;
    auto operator=(const HashMap&) -> HashMap& = delete;
    ~HashMap() { alloc_->release(budget_, slots_, cap_ * sizeof(Slot)); }

    auto size() const noexcept -> std::size_t { return size_; }

    auto find(K key) const noexcept -> const V* {
        if (!cap_) return nullptr;
        const std::size_t mask = cap_ - 1;
        std::size_t idx = hash_key(key) & mask;
        for (;;) {
            const Slot& s = slots_[idx];
            if (!s.occupied) return nullptr;
            if (s.key == key) return &s.value;
            idx = (idx + 1) & mask;
        }
    }

    [[nodiscard]] auto insert(K key, V value) noexcept -> Expected<bool> {
        if (cap_ && find(key)) return false;
        if (!cap_ || (size_ + 1) * 10 > cap_ * 7) {
            if (cap_ > (std::numeric_limits<std::size_t>::max() >> 1)) {
                return std::unexpected(InternalError::BudgetExceeded);
            }
            const std::size_t next_cap = cap_ ? cap_ * 2 : 16;
            if (auto r = rehash(next_cap); !r) return std::unexpected(r.error());
        }
        const std::size_t mask = cap_ - 1;
        std::size_t idx = hash_key(key) & mask;
        while (slots_[idx].occupied) {
            if (slots_[idx].key == key) return false;
            idx = (idx + 1) & mask;
        }
        slots_[idx] = Slot{key, value, 1};
        ++size_;
        return true;
    }
};

}  // namespace ox
