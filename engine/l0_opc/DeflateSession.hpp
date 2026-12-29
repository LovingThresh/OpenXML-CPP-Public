#pragma once
#include "ox/Memory.hpp"
#include <zlib.h>

namespace ox::opc {
class DeflateSession {
    z_stream z{};
    bool ready{};
public:
    DeflateSession() = default;
    DeflateSession(const DeflateSession&) = delete;
    auto operator=(const DeflateSession&) -> DeflateSession& = delete;
    ~DeflateSession() { if (ready) deflateEnd(&z); }
    auto compress(EnvAllocator&, Bytes, Vec<std::byte>&, Cancel, bool final = true) noexcept -> Expected<void>;
};
} // namespace ox::opc
