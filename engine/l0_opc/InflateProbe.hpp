#pragma once

#include <atomic>

// Native static tests only. Each worker installs its own synchronization points.
namespace ox::opc::probe {
inline thread_local void* context{};
inline thread_local void (*after_claim)(void*) noexcept{};
inline thread_local std::atomic_uint* joined{};
} // namespace ox::opc::probe
