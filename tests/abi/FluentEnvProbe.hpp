#pragma once

#include <openxml/fluent.hpp>

// Each client test is a single executable. Limit fault injection to the
// nothrow allocation immediately following creation of a fresh C handle.
static thread_local bool fail_next_anchor{};
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    if (std::exchange(fail_next_anchor, false))
        return nullptr;
#if OPENXML_FLUENT_HAS_EXCEPTIONS
    try { return ::operator new(size); } catch (...) { return nullptr; }
#else
    return ::operator new(size);
#endif
}

static bool check_env_adoption() {
    using openxml::fluent::Env;
    if (Env::adopt(nullptr)) return false;
    openxml_env_t* raw{};
    if (openxml_env_create(nullptr, &raw) != OPENXML_OK) return false;
    fail_next_anchor = true;
    auto failed = Env::adopt(raw);
    if (failed || failed.error().code != OPENXML_ERR_BUDGET_EXCEEDED || !Env::can_unload()) return false;
    if (openxml_env_create(nullptr, &raw) != OPENXML_OK) return false;
    auto adopted = Env::adopt(raw);
    if (!adopted) return false;
    Env moved(std::move(*adopted));
    auto child = moved.create_cancel_token();
    if (!child || moved.destroy()) return false;
    moved.reset();
    if (Env::can_unload()) return false;
    child->reset();
    return Env::can_unload();
}
