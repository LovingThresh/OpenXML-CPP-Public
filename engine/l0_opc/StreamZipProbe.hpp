#pragma once

// Static test binaries only. Never install hooks into the shared library.
namespace ox::opc::probe {
struct StreamHooks {
    bool fail_close{};
    void* context{};
    void (*before_replace)(void*) noexcept{};
    void (*after_replace)(void*) noexcept{};
    void (*before_related_entry)(void*) noexcept{};
    unsigned opens{};
};
inline thread_local StreamHooks stream;
} // namespace ox::opc::probe
