#pragma once

#include <atomic>
#include <bit>
#include <cstdlib>

#if !defined(__wasm__)
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif
#endif

namespace ox::opc {

// Test fault-injection hook: -1 disables injection. N >= 0 allows at most
// N helpers per dispatch, including on a warm pool.
extern std::atomic<int> g_parallel_spawn_fail_after;

#if !defined(__wasm__)
namespace parallel {
inline constexpr unsigned capacity = 7;
inline constexpr unsigned all = (1u << capacity) - 1;
inline constexpr unsigned closing = 1u << capacity;
inline constinit std::atomic_uint available{all};
inline thread_local bool inside{};

// A callback drains its caller's work queue. No dispatch queues behind
// another, and no caller waits for an unreserved helper.
inline unsigned reserve(unsigned count) noexcept {
    auto mask = available.load(std::memory_order_relaxed);
    while (mask && !(mask & closing)) {
        auto left = mask;
        for (unsigned i = 0; i < count && left; ++i) left &= left - 1;
        if (available.compare_exchange_weak(mask, left, std::memory_order_acquire)) return mask ^ left;
    }
    return 0;
}

struct Task {
    void* context;
    void (*invoke)(void*) noexcept;
    void run() const noexcept {
        inside = true;
        invoke(context);
        inside = false;
    }
};

#if defined(_WIN32)
// Windows owns the resident threads. No DLL destructor creates, stops or
// joins a thread under the loader lock. The host may unload after return.
inline void CALLBACK callback(PTP_CALLBACK_INSTANCE, void* raw, PTP_WORK) noexcept {
    static_cast<Task*>(raw)->run();
}
inline void dispatch(unsigned count, Task& task) noexcept {
    const auto mask = reserve(count);
    if (!mask) return task.run();
    auto* work = CreateThreadpoolWork(callback, &task, nullptr);
    if (work) {
        for (auto bits = mask; bits; bits &= bits - 1) SubmitThreadpoolWork(work);
    }
    task.run();
    if (work) {
        // The caller drained the queue. Cancel any callbacks still pending,
        // including if a host has saturated the default pool.
        WaitForThreadpoolWorkCallbacks(work, TRUE);
        CloseThreadpoolWork(work);
    }
    available.fetch_or(mask, std::memory_order_release);
}
#else
// Each slot has one dispatcher and one consumer. The mutex protects
// both handoffs of the stack task. Use native waits so a shared library
// does not acquire a GNU-unique C++ waiter pool that prevents dlclose.
struct alignas(64) Worker {
    pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
    pthread_t thread{};
    Task* task{};
    bool started{}, stopping{};

    static void* entry(void* arg) noexcept {
        auto& self = *static_cast<Worker*>(arg);
        pthread_mutex_lock(&self.gate);
        for (;;) {
            while (!self.task && !self.stopping) pthread_cond_wait(&self.changed, &self.gate);
            if (self.stopping) break;
            auto* job = self.task;
            pthread_mutex_unlock(&self.gate);
            job->run();
            pthread_mutex_lock(&self.gate);
            self.task = nullptr;
            pthread_cond_signal(&self.changed);
        }
        pthread_mutex_unlock(&self.gate);
        return nullptr;
    }
    bool submit(Task& job) noexcept {
        if (!started) {
            if (pthread_create(&thread, nullptr, entry, this) != 0) return false;
            started = true;
        }
        pthread_mutex_lock(&gate);
        task = &job;
        pthread_cond_signal(&changed);
        pthread_mutex_unlock(&gate);
        return true;
    }
    void wait() noexcept {
        pthread_mutex_lock(&gate);
        while (task) pthread_cond_wait(&changed, &gate);
        pthread_mutex_unlock(&gate);
    }
    void stop() noexcept {
        if (!started) return;
        pthread_mutex_lock(&gate);
        stopping = true;
        pthread_cond_signal(&changed);
        pthread_mutex_unlock(&gate);
        pthread_join(thread, nullptr);
        pthread_cond_destroy(&changed);
        pthread_mutex_destroy(&gate);
    }
};

inline constinit Worker workers[capacity]{};
inline pid_t owner{};

inline void shutdown() noexcept {
    if (owner != getpid()) return;
    // A host must drain API calls before dlclose, so all slots are then
    // idle. At process exit a callback may itself be waiting on the
    // exiting thread. Close admission and join only slots we now own.
    const auto idle = available.fetch_or(closing, std::memory_order_acq_rel);
    for (unsigned i = 0; i < capacity; ++i)
        if (idle & (1u << i)) workers[i].stop();
}

inline void dispatch(unsigned count, Task& task) noexcept {
    static const bool registered = [] {
        owner = getpid();
        return std::atexit(shutdown) == 0;
    }();
    // A fork inherits the slots but has no worker threads.
    if (!registered || owner != getpid()) return task.run();
    const auto mask = reserve(count);
    if (!mask) return task.run();
    auto pending = mask;
    while (pending) {
        if (!workers[std::countr_zero(pending)].submit(task)) break;
        pending &= pending - 1;
    }
    task.run();
    for (auto bits = mask ^ pending; bits; bits &= bits - 1)
        workers[std::countr_zero(bits)].wait();
    available.fetch_or(mask, std::memory_order_release);
}
#endif
} // namespace parallel

template <class Fn>
void run_parallel_workers(unsigned helpers, Fn&& fn) noexcept {
    const int fail_at = g_parallel_spawn_fail_after.load(std::memory_order_relaxed);
    if (fail_at >= 0 && helpers > static_cast<unsigned>(fail_at)) helpers = static_cast<unsigned>(fail_at);
    if (parallel::inside) {
        fn();
        return;
    }
    auto invoke = [&]() noexcept { fn(); };
    parallel::Task task{&invoke, [](void* p) noexcept { (*static_cast<decltype(invoke)*>(p))(); }};
    if (!helpers) return task.run();
    parallel::dispatch(helpers, task);
}
#endif

} // namespace ox::opc
