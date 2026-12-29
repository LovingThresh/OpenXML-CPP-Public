#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>

// Only linked into native static instrumentation builds. All measurements
// belong to the calling thread. No callbacks run under a bucket lock.
namespace ox::abi::probe {
inline thread_local const void* bucket{};
inline thread_local std::int64_t wait_ns{};
inline thread_local void (*after_query_pin)(void*) noexcept = nullptr;
inline thread_local void* context{};
inline thread_local std::uint32_t row_cell_limit = UINT32_MAX;
inline thread_local std::uint32_t result_pool_limit = UINT32_MAX;

template<class Gate>
class TimedLock {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start_{Clock::now()};
    std::lock_guard<Gate> lock_;
public:
    TimedLock(Gate& gate, const void* slot) noexcept : lock_(gate) {
        wait_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count();
        bucket = slot;
    }
};
} // namespace ox::abi::probe
