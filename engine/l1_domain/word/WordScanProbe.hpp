#pragma once

#include "ox/Package.hpp"

// Test builds only. Counts the actual XmlPull operations in the style and field readers,
// including namespace discovery and pre-publication XML validation.
namespace ox::word::probe {
struct PullCounts {
    uint64_t opens{}, events{};
};
inline thread_local PullCounts counts;

class CountingPull final : public opc::XmlPull {
public:
    auto open(EnvAllocator& alloc, std::string_view bytes, const opc::Limits& limits = {}) noexcept
        -> Expected<void> {
        ++counts.opens;
        return XmlPull::open(alloc, bytes, limits);
    }

    auto next() noexcept -> Expected<opc::Event> {
        ++counts.events;
        return XmlPull::next();
    }
};
} // namespace ox::word::probe
