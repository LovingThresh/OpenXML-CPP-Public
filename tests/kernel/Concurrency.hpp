#pragma once

#include "ox/Memory.hpp"
#include "../../engine/l0_opc/ParallelWorkers.hpp"
#include <barrier>
#include <thread>
#include <vector>
#if !defined(_WIN32)
#include <cerrno>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace ox::test {

// More participants than lanes. Each successful debit remains outstanding
// until every loser has checked the bound. Another thread refunds it.
inline bool budget_boundaries(std::size_t limit, std::size_t debit) {
    constexpr unsigned count = 32;
    Limits limits;
    limits.fill(limit);
    EnvAllocator memory(limits);
    std::barrier sync(count);
    std::array<bool, count> won{};
    std::atomic_bool failed{};
    std::vector<std::thread> team;
    for (unsigned id = 0; id < count; ++id) team.emplace_back([&, id] {
        for (unsigned i = 0; i < budget_count; ++i) {
            const auto b = Budget(i);
            const auto error = b == Budget::pinned_views ? InternalError::ViewPinBudget
                                                         : InternalError::BudgetExceeded;
            for (unsigned round = 0; round < 8; ++round) {
                sync.arrive_and_wait();
                const auto result = memory.charge(b, debit);
                won[id] = result.has_value();
                if ((!result && result.error() != error) || memory.used(b) > limit) failed = true;
                sync.arrive_and_wait();
                if (id == 0) {
                    const auto expected = std::min<std::size_t>(count, limit / debit);
                    if (std::count(won.begin(), won.end(), true) != static_cast<int>(expected) ||
                        memory.used(b) != expected * debit) failed = true;
                    const auto excess = memory.charge(b, limit - expected * debit + 1);
                    if (excess || excess.error() != error) failed = true;
                }
                sync.arrive_and_wait();
                if (won[(id + 1) % count]) memory.refund(b, debit);
                sync.arrive_and_wait();
                if (id == 0 && memory.used(b)) failed = true;
            }
        }
    });
    for (auto& t : team) t.join();
    if (failed) return false;
    for (unsigned i = 0; i < budget_count; ++i) {
        auto b = Budget(i);
        if (!memory.charge(b, limit) || memory.used(b) != limit) return false;
        memory.refund(b, limit);
        if (memory.used(b)) return false;
    }
    return true;
}

inline bool remote_refund() {
    Limits limits;
    limits.fill(SIZE_MAX);
    EnvAllocator memory(limits);
    for (auto b : {Budget::pinned_views, Budget::blob_leases}) {
        // Empty the reserve. Combine a local byte with a remote refund
        // and account for the single unused byte after the transfer.
        if (!memory.charge(b, SIZE_MAX)) return false;
        memory.refund(b, 1);
        std::thread consumer([&] { memory.refund(b, 4096); });
        consumer.join();
        if (!memory.charge(b, 4096) || memory.used(b) != SIZE_MAX - 1) return false;
        if (memory.charge(b, 2) || memory.used(b) != SIZE_MAX - 1) return false;
        if (!memory.charge(b, 1) || memory.used(b) != SIZE_MAX) return false;
        memory.refund(b, SIZE_MAX);
        if (memory.used(b)) return false;
    }
    return true;
}

// Concurrent growth, contraction and re-interning. Each thread also
// races the last drop on a small hot set with no permanent owner.
inline bool blob_lifetime() {
    Limits limits;
    limits.fill(8u << 20);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    const auto initial = store.bucket_count_for_test();
    constexpr unsigned count = 16, total = 32768;
    // Keep an older document open across every split and merge. Its
    // directory charge and frame identities must survive the churn.
    std::vector<Blob> resident(2048);
    auto lookup = [&](unsigned i) { return store.intern(std::as_bytes(std::span(&i, 1))); };
    for (unsigned i = 0; i < resident.size(); ++i) {
        auto b = lookup(total + i);
        if (!b) return false;
        resident[i] = std::move(*b);
    }
    const auto baseline = memory.used(Budget::shared_baseline);
    const auto buckets = store.bucket_count_for_test();
    std::vector<Blob> retained(total);
    std::barrier sync(count);
    std::atomic_bool failed{};
    std::vector<std::thread> team;
    for (unsigned id = 0; id < count; ++id) team.emplace_back([&, id] {
        for (unsigned i = id; i < total; i += count) {
            auto b = lookup(i);
            if (!b) failed = true;
            else retained[i] = std::move(*b);
        }
        sync.arrive_and_wait();
        if (!id && store.bucket_count_for_test() <= total / 2) failed = true;
        sync.arrive_and_wait();
        for (unsigned j = id; j < total; j += count) {
            const unsigned i = (j * 137 + 1) % total;
            auto b = lookup(i);
            if (!b || b->bytes().data() != retained[i].bytes().data()) failed = true;
            retained[i] = {};
            auto index = i % resident.size();
            auto old = lookup(total + static_cast<unsigned>(index));
            if (!old || old->bytes().data() != resident[index].bytes().data()) failed = true;
        }
        for (unsigned i = 0; i < 4096; ++i) {
            const auto text = i % 2 ? std::string_view("part.xml") : std::string_view{};
            auto b = store.copy(text);
            auto other = store.copy(text);
            if (!b || !other || b->text() != text || other->bytes().data() != b->bytes().data())
                failed = true;
            if (b) {
                Blob copy = *b;
                *b = {};
                if (copy.text() != text) failed = true;
            }
        }
    });
    for (auto& t : team) t.join();
    if (memory.used(Budget::shared_baseline) != baseline || store.bucket_count_for_test() != buckets)
        return false;
    for (unsigned i = 0; i < resident.size(); ++i) {
        auto b = lookup(total + i);
        if (!b || b->bytes().data() != resident[i].bytes().data()) return false;
    }
    resident.clear();
    return !failed && memory.used(Budget::shared_baseline) == 0 && store.bucket_count_for_test() == initial;
}

// Equal length and equal MurmurHash64A. The two different payloads must
// have independent lifetimes even though they share a bucket and a key.
inline bool blob_collision() {
    Limits limits;
    limits.fill(4096);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    constexpr std::uint64_t word = 0x8ea7e59b19bd0000ULL;
    const std::array<std::uint64_t, 2> zero{}, other{word, word};
    auto a = store.intern(std::as_bytes(std::span(zero)));
    auto b = store.intern(std::as_bytes(std::span(other)));
    if (!a || !b || a->bytes().data() == b->bytes().data()) return false;
    auto same = store.assemble(sizeof(other), [&](std::byte* out) noexcept -> Expected<void> {
        std::memcpy(out, other.data(), sizeof(other));
        return {};
    });
    if (!same || same->bytes().data() != b->bytes().data() || memory.used(Budget::staging)) return false;
    *b = {};
    *same = {};
    auto original = store.intern(std::as_bytes(std::span(zero)));
    return original && a->bytes().data() == original->bytes().data();
}

inline bool index_budget() {
    // An undo block can still be indexed when no shared directory can
    // grow. Freeing the budget later must allow a split of a long chain.
    Limits limits;
    limits.fill(1u << 20);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    const auto initial = store.bucket_count_for_test();
    constexpr auto shared = Budget::shared_baseline;
    if (!memory.charge(shared, memory.limit(shared))) return false;
    {
        std::vector<Blob> undo(2048);
        for (unsigned i = 0; i < undo.size(); ++i) {
            auto b = store.intern(std::as_bytes(std::span(&i, 1)), Budget::undo);
            if (!b) return false;
            undo[i] = std::move(*b);
        }
        if (store.bucket_count_for_test() != initial || memory.used(shared) != memory.limit(shared)) return false;
        memory.refund(shared, memory.limit(shared));
        for (unsigned i = 2048; i < 4096; ++i) {
            auto b = store.intern(std::as_bytes(std::span(&i, 1)));
            if (!b) return false;
            undo.push_back(std::move(*b));
        }
        if (store.bucket_count_for_test() <= initial) return false;
        for (unsigned i = 0; i < undo.size(); ++i) {
            auto b = store.intern(std::as_bytes(std::span(&i, 1)));
            if (!b || b->bytes().data() != undo[i].bytes().data()) return false;
        }
    }
    return !memory.used(shared) && !memory.used(Budget::undo) && store.bucket_count_for_test() == initial;
}

#if !defined(_WIN32)
// Run before the parent starts any threads or initializes the pool.
// Waiting for the caller's own reservation in atexit would hang forever.
inline bool worker_exit() {
    const auto child = fork();
    if (child < 0) return false;
    if (!child) {
        alarm(10);
        const auto caller = std::this_thread::get_id();
        opc::run_parallel_workers(1, [&]() noexcept {
            if (std::this_thread::get_id() == caller) std::exit(0);
        });
        std::_Exit(1);
    }
    int status{};
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) return false;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
#endif

inline bool worker_dispatch() {
    using namespace opc;
    const auto caller = std::this_thread::get_id();
    std::atomic_uint nested_serial{};
    run_parallel_workers(0, [&]() noexcept {
        run_parallel_workers(7, [&]() noexcept { ++nested_serial; });
    });
    if (nested_serial != 1) return false;
    for (int fail : {-1, 0, 1, 3, 7, -1}) {
        g_parallel_spawn_fail_after.store(fail);
        std::atomic_uint calls{}, nested{};
        std::atomic_bool failed{};
        run_parallel_workers(99, [&]() noexcept {
            ++calls;
            const auto outer = std::this_thread::get_id();
            run_parallel_workers(7, [&]() noexcept {
                if (outer != std::this_thread::get_id()) failed = true;
                ++nested;
            });
        });
        g_parallel_spawn_fail_after.store(-1);
        const unsigned expected = 1 + (fail < 0 ? 7u : static_cast<unsigned>(fail));
        if (failed || !calls || calls > expected || nested != calls) return false;
#ifndef _WIN32
        if (calls != expected) return false;
#endif
    }
    // This dispatch owns the entire pool. A separate caller must finish
    // synchronously even while the owner waits for that caller.
    std::atomic_uint serial{};
    run_parallel_workers(7, [&]() noexcept {
        if (std::this_thread::get_id() != caller) return;
        std::thread other([&] { run_parallel_workers(7, [&]() noexcept { ++serial; }); });
        other.join();
    });
    if (serial != 1) return false;

    constexpr unsigned count = 16;
    std::atomic_bool failed{};
    std::barrier sync(count);
    std::vector<std::thread> team;
    for (unsigned id = 0; id < count; ++id) team.emplace_back([&, id] {
        sync.arrive_and_wait();
        for (unsigned n = 0; n < 128; ++n) {
            std::atomic_uint cursor{};
            std::array<unsigned, 257> output{};
            run_parallel_workers(n % 8, [&]() noexcept {
                for (;;) {
                    const auto i = cursor.fetch_add(1, std::memory_order_relaxed);
                    if (i >= output.size()) break;
                    output[i] = i + id + n + 1;
                }
            });
            for (unsigned i = 0; i < output.size(); ++i)
                if (output[i] != i + id + n + 1) failed = true;
        }
    });
    for (auto& t : team) t.join();
    return !failed;
}

inline bool credit_snapshot_race() {
    Limits limits;
    limits.fill(64u << 20);
    limits[static_cast<unsigned>(Budget::pinned_views)] = 1u << 20;
    limits[static_cast<unsigned>(Budget::blob_leases)] = 1u << 20;
    EnvAllocator memory(limits);
    constexpr unsigned workers = 14, observers = 2, total = workers + observers;
    constexpr unsigned ops = 8192;
    std::barrier sync(total);
    std::atomic_bool done{}, failed{};
    std::vector<std::thread> team;
    for (unsigned id = 0; id < workers; ++id) team.emplace_back([&, id] {
        const auto b = (id % 2 == 0) ? Budget::pinned_views : Budget::blob_leases;
        const std::size_t large = (memory.limit(b) / 8) + 17;
        sync.arrive_and_wait();
        for (unsigned i = 0; i < ops; ++i) {
            const std::size_t sz = (i % 64 == 0) ? large : 256u;
            if (memory.charge(b, sz)) {
                if (i % 16 == 0) std::this_thread::yield();
                memory.refund(b, sz);
            }
        }
    });
    for (unsigned id = 0; id < observers; ++id) team.emplace_back([&] {
        sync.arrive_and_wait();
        while (!done.load(std::memory_order_acquire)) {
            for (auto b : {Budget::pinned_views, Budget::blob_leases}) {
                if (memory.used(b) > memory.limit(b)) failed = true;
            }
        }
    });
    for (unsigned id = 0; id < workers; ++id) team[id].join();
    done.store(true, std::memory_order_release);
    for (unsigned id = workers; id < total; ++id) team[id].join();
    if (failed) return false;
    for (unsigned i = 0; i < budget_count; ++i)
        if (memory.used(Budget(i)) != 0) return false;
    return true;
}

inline bool blob_segment_boundaries() {
    // Grow across the [1, 8), [8, 16), and [16, 32) segment boundaries on
    // every shard (2048 blobs across <=64 shards averages >=32 per shard),
    // then drain back to empty and verify all segments are released.
    Limits limits;
    limits.fill(8u << 20);
    EnvAllocator memory(limits);
    BlobStore store(memory);
    const auto initial_buckets = store.bucket_count_for_test();
    if (initial_buckets == 0) return false;
    std::vector<Blob> held;
    std::vector<std::array<std::byte, 32>> payloads;
    constexpr unsigned total = 2048;
    held.reserve(total);
    payloads.reserve(total);
    for (unsigned i = 0; i < total; ++i) {
        std::array<std::byte, 32> buf{};
        std::memcpy(buf.data(), &i, sizeof i);
        auto b = store.intern(buf);
        if (!b) return false;
        held.push_back(std::move(*b));
        payloads.push_back(buf);
    }
    if (store.bucket_count_for_test() < initial_buckets * 16) return false;
    for (std::size_t i = 0; i < held.size(); ++i) {
        auto check = store.intern(payloads[i]);
        if (!check || check->bytes().data() != held[i].bytes().data()) return false;
    }
    while (!held.empty()) {
        held.pop_back();
        payloads.pop_back();
        if (held.size() % 128 == 0 || held.size() <= 64) {
            for (std::size_t i = 0; i < held.size(); ++i) {
                auto check = store.intern(payloads[i]);
                if (!check || check->bytes().data() != held[i].bytes().data()) return false;
            }
        }
    }
    return memory.used(Budget::shared_baseline) == 0 && store.bucket_count_for_test() == initial_buckets;
}
} // namespace ox::test
