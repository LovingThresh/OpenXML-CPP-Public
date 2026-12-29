#pragma once

#include "ParallelWorkers.hpp"
#include "ox/Memory.hpp"
#if !defined(__wasm__)
#include <thread>
#endif

namespace ox::opc {
// Include the caller. Independent queues keep working if some or all of the
// requested helper threads cannot be started. Each lane owns its scratch.
inline auto part_workers(EnvAllocator& memory, Budget budget, std::size_t per_lane,
                         std::size_t jobs, uint64_t total) noexcept -> unsigned {
#if defined(__wasm__)
    return 1;
#else
    if (jobs < 2 || total < (256u << 10)) return 1;
    static const unsigned cores = std::thread::hardware_concurrency();
    const auto limit = memory.limit(budget);
    const auto headroom = limit - std::min(limit, memory.used(budget));
    const auto fit = per_lane ? headroom / 2 / per_lane : jobs;
    return static_cast<unsigned>(std::max<std::size_t>(1, std::min<std::size_t>({jobs, fit, cores ? cores : 4u, 6u})));
#endif
}

template<class Worker>
auto run_part_jobs(std::size_t count, unsigned lanes, Cancel cancel, Worker worker) noexcept -> Expected<void> {
    std::atomic_size_t cursor{};
    std::atomic_int failure{};
    auto lane = [&]() noexcept {
        auto next = [&]() noexcept {
            if (failure.load(std::memory_order_relaxed) || cancel.requested()) return count;
            return cursor.fetch_add(1, std::memory_order_relaxed);
        };
        if (auto r = worker(next); !r) {
            int empty = 0;
            failure.compare_exchange_strong(empty, static_cast<int>(r.error()) + 1, std::memory_order_relaxed);
        }
    };
#if !defined(__wasm__)
    if (lanes > 1) run_parallel_workers(lanes - 1, lane);
    else
#endif
        lane();
    if (cancel.requested()) return std::unexpected(InternalError::Cancelled);
    if (int e = failure.load(std::memory_order_relaxed))
        return std::unexpected(static_cast<InternalError>(e - 1));
    return {};
}
} // namespace ox::opc
