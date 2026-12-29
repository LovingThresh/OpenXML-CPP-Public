// Standalone driver. Link BlobStore.cpp only, so the exact same source runs
// against a baseline tree without changes to the kernel build or exports.
#include "ox/Memory.hpp"
#include "BenchHarness.hpp"
#include "ParallelWorkers.hpp"
#include <barrier>
#include <charconv>
#include <numeric>
#include <thread>

namespace ox::opc {
std::atomic<int> g_parallel_spawn_fail_after{-1};
}

#ifdef OX_PROBE_PTHREAD
// Separate, untimed diagnostic build for Linux/libstdc++. Count lock calls
// within a single debit and OS thread creations outside the driver startup.
static thread_local unsigned locks;
static std::atomic_uint starts;
extern "C" int __real_pthread_mutex_lock(pthread_mutex_t*);
extern "C" int __wrap_pthread_mutex_lock(pthread_mutex_t* m) {
    ++locks;
    return __real_pthread_mutex_lock(m);
}
extern "C" int __real_pthread_create(pthread_t*, const pthread_attr_t*, void* (*)(void*), void*);
extern "C" int __wrap_pthread_create(pthread_t* t, const pthread_attr_t* a, void* (*f)(void*), void* p) {
    const int rc = __real_pthread_create(t, a, f, p);
    if (!rc) ++starts;
    return rc;
}
#endif

namespace {
using namespace ox;
using Clock = std::chrono::steady_clock;
constexpr unsigned blobs = 50000, pins = 1u << 20, leases = 1u << 19, dispatches = 32;
constexpr unsigned batch = 64, window = 16, debit = 256;

struct alignas(64) Pipe {
    std::atomic_uint sent{}, done{};
};
void await(std::atomic_uint& counter, unsigned target) {
    while (true) {
        const auto v = counter.load(std::memory_order_acquire);
        if (v >= target) return;
        counter.wait(v, std::memory_order_relaxed);
    }
}
void publish(std::atomic_uint& counter, unsigned n) {
    counter.store(n, std::memory_order_release);
    counter.notify_one();
}

struct alignas(64) Measurements {
    unsigned rebalances{};
    std::array<double, dispatches> latency{};
};

void borrow(EnvAllocator& memory, Budget b, Measurements& m) {
#ifdef OX_PROBE_PTHREAD
    locks = 0;
#else
    (void)m;
#endif
    if (!memory.charge(b, debit)) std::abort();
#ifdef OX_PROBE_PTHREAD
    m.rebalances += locks >= reader_lanes;
#endif
}

void transfer(EnvAllocator& memory, Pipe& pipe, bool producer, unsigned batches, unsigned depth, Measurements& m) {
    for (unsigned i = 1; i <= batches; ++i) {
        if (producer) {
            if (i > depth) await(pipe.done, i - depth);
            for (unsigned j = 0; j < batch; ++j) borrow(memory, Budget::blob_leases, m);
            publish(pipe.sent, i);
        } else {
            await(pipe.sent, i);
            for (unsigned j = 0; j < batch; ++j) memory.refund(Budget::blob_leases, debit);
            publish(pipe.done, i);
        }
    }
}

// Same work queue as the OPC scanner. Every 64 KiB range is consumed once,
// including when the caller handles the entire document.
void dispatch(const std::vector<uint64_t>& doc, Measurements& m) {
    constexpr unsigned words = 65536 / sizeof(uint64_t);
    for (auto& sample : m.latency) {
        std::atomic_uint cursor{};
        std::atomic<uint64_t> check{};
        const auto start = Clock::now();
        opc::run_parallel_workers(7, [&]() noexcept {
            uint64_t sum = 0;
            for (;;) {
                const auto i = cursor.fetch_add(words, std::memory_order_relaxed);
                if (i >= doc.size()) break;
                sum += std::accumulate(doc.data() + i, doc.data() + i + words, uint64_t{});
            }
            check.fetch_add(sum, std::memory_order_relaxed);
        });
        sample = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        if (check != doc.size() * doc.front()) std::abort();
    }
}

template<class Store>
std::size_t bucket_count(Store& store, std::size_t& occupied) {
    if constexpr (requires { store.bucket_count_for_test(&occupied); }) {
#ifdef OX_PROBE_PTHREAD
        return store.bucket_count_for_test(&occupied);
#else
        return store.bucket_count_for_test();
#endif
    }
    return 257; // Fixed table on the baseline commit.
}

unsigned number(std::string_view value) {
    unsigned n{};
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, n);
    return result.ec == std::errc{} && result.ptr == end ? n : 0;
}

#if defined(__linux__)
unsigned long long process_stat(const char* field) {
    unsigned long long n = 0;
    if (auto* f = std::fopen("/proc/self/status", "r")) {
        char line[128];
        while (std::fgets(line, sizeof line, f) && std::sscanf(line, field, &n) != 1) {}
        std::fclose(f);
    }
    return n;
}
#endif

unsigned long long peak_rss() {
#if defined(__linux__)
    // ru_maxrss can include the parent's high-water mark across exec.
    if (auto kib = process_stat("VmHWM: %llu")) return kib * 1024;
#endif
    return bench::query_memory().peak_working_set_bytes;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const std::string_view name(argv[1]);
    const unsigned threads = number(argv[2]), reps = number(argv[3]);
    const bool tight = name == "leases_tight";
    const bool leasing = name == "leases" || tight;
    const unsigned kib = name == "open512" ? 512 : name == "open2048" ? 2048 : 0;
    const unsigned ops = name == "blob" ? 2 * blobs : name == "pins" ? pins :
                         leasing ? leases : kib ? threads * dispatches : 0;
    if (!ops || !reps || reps == std::numeric_limits<unsigned>::max() || !threads || threads > 16 || (threads & (threads - 1)) ||
        (leasing && threads < 2)) return 2;
    Limits limits;
    limits.fill(128u << 20);
    limits[static_cast<unsigned>(Budget::blob_leases)] = 8 * window * batch * debit;
    EnvAllocator memory(limits);
    // Keep exactly one batch per producer available for cross-thread reuse.
    const auto held_bytes = memory.limit(Budget::blob_leases) - (threads / 2) * batch * debit;
    BlobStore store(memory);
    std::vector<Blob> held(name == "blob" ? blobs : 0);
    std::vector<Measurements> results(threads);
    std::vector<Pipe> pipes(threads / 2);
    std::vector<std::thread> team;
    std::size_t buckets = 0, occupied = 0;
    std::barrier sync(threads + 1);
    std::barrier full(threads, [&]() noexcept { buckets = bucket_count(store, occupied); });
    for (unsigned id = 0; id < threads; ++id) team.emplace_back([&, id] {
        std::vector<uint64_t> doc(kib * 1024 / 8, id + 1);
        for (unsigned rep = 0; rep <= reps; ++rep) {
            sync.arrive_and_wait();
            if (name == "blob") {
                const unsigned first = blobs * id / threads, end = blobs * (id + 1) / threads;
                std::array<std::byte, 256> frame{};
                for (unsigned i = first; i < end; ++i) {
                    std::memcpy(frame.data(), &i, sizeof i);
                    auto b = store.intern(frame);
                    if (!b) std::abort();
                    held[i] = std::move(*b);
                }
                full.arrive_and_wait();
                for (unsigned i = first; i < end; ++i) {
                    std::memcpy(frame.data(), &i, sizeof i);
                    auto b = store.intern(frame);
                    if (!b || b->bytes().data() != held[i].bytes().data()) std::abort();
                    held[i] = {};
                }
            } else if (name == "pins") {
                for (unsigned i = 0; i < pins / threads; ++i) {
                    borrow(memory, Budget::pinned_views, results[id]);
                    memory.refund(Budget::pinned_views, debit);
                }
            } else if (leasing) {
                transfer(memory, pipes[id / 2], id % 2 == 0, leases / (threads / 2) / batch,
                         tight ? 1 : window, results[id]);
            } else {
                dispatch(doc, results[id]);
            }
            sync.arrive_and_wait();
        }
    });
    std::puts("case,threads,rep,ops,wall_us,peak_rss_bytes,buckets,occupied,full_locks,created,peak_threads,dispatch_us");
    for (unsigned rep = 0; rep <= reps; ++rep) {
        if (tight && !memory.charge(Budget::blob_leases, held_bytes)) std::abort();
        for (auto& p : pipes) p.sent = p.done = 0;
        for (auto& m : results) m.rebalances = 0;
        unsigned peak = 0, created = 0, full_locks = 0;
#ifdef OX_PROBE_PTHREAD
        std::atomic_bool stop{};
        std::thread monitor;
        if (kib) monitor = std::thread([&] {
            while (!stop.load()) {
                peak = std::max(peak, static_cast<unsigned>(process_stat("Threads: %llu")));
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        });
        starts = 0;
#endif
        const auto begin = Clock::now();
        sync.arrive_and_wait();
        sync.arrive_and_wait();
        const auto us = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
#ifdef OX_PROBE_PTHREAD
        created = starts.load();
        stop = true;
        if (monitor.joinable()) monitor.join();
#endif
        if (tight) memory.refund(Budget::blob_leases, held_bytes);
        for (unsigned i = 0; i < budget_count; ++i) if (memory.used(Budget(i))) std::abort();
        for (auto& m : results) full_locks += m.rebalances;
        std::printf("%s,%u,%u,%u,%.3f,%llu,%zu,%zu,%u,%u,%u,", argv[1], threads, rep, ops, us,
                    peak_rss(),
                    buckets, occupied, full_locks, created, peak);
        if (kib) for (auto& m : results) for (double t : m.latency) std::printf("%.3f ", t);
        std::puts("");
    }
    for (auto& worker : team) worker.join();
}
