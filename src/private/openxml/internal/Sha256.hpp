/// @file Sha256.hpp
/// @brief Internal streaming SHA-256 helper for OpenXML-CPP packaging and commit checks.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <cerrno>
#endif

#if defined(OPENXML_PRIVATE_KERNEL) && (defined(_M_X64) || defined(__x86_64__)) && !defined(__wasm__)
#define OPENXML_KERNEL_SHA_NI
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

namespace openxml::internal {

/// Incremental SHA-256 digester producing lowercase 64-character hexadecimal output.
class Sha256Hasher {
   public:
    Sha256Hasher() noexcept = default;

    void Update(std::span<const std::byte> data) noexcept { Update(data.data(), data.size()); }

    void Update(const std::byte* data, std::size_t len) noexcept {
        if (len == 0 || data == nullptr) {
            return;
        }
        totalBytes_ += static_cast<std::uint64_t>(len);
        std::size_t offset = 0;
        if (buffered_ > 0) {
            const std::size_t take = (std::min)(kBlockSize - buffered_, len);
            std::memcpy(block_.data() + buffered_, data, take);
            buffered_ += take;
            offset += take;
            if (buffered_ == kBlockSize) {
                CompressBlock(block_.data());
                buffered_ = 0;
            }
        }
#if defined(OPENXML_KERNEL_SHA_NI)
        // Keep short diagnostic keys and the final padded block on the
        // portable path. Bulk frame indexing and segmented ZIP output can
        // consume complete blocks directly, including unaligned spans.
        if (len - offset >= 1024 && HasShaInstructions()) {
            const auto blocks = (len - offset) / kBlockSize;
            CompressBlocksSha(data + offset, blocks);
            offset += blocks * kBlockSize;
        }
#endif
        while (len - offset >= kBlockSize) {
            CompressBlock(reinterpret_cast<const std::uint8_t*>(data + offset));
            offset += kBlockSize;
        }
        const std::size_t rem = len - offset;
        if (rem > 0) {
            std::memcpy(block_.data(), data + offset, rem);
            buffered_ = rem;
        }
    }

    [[nodiscard]] auto Finalize() noexcept -> std::array<std::uint32_t, 8> {
        const std::uint64_t bitLen = totalBytes_ * 8ULL;
        block_[buffered_++] = 0x80u;
        if (buffered_ > 56) {
            std::fill(block_.begin() + static_cast<std::ptrdiff_t>(buffered_), block_.end(), std::uint8_t{0});
            CompressBlock(block_.data());
            std::fill(block_.begin(), block_.end(), std::uint8_t{0});
        } else {
            std::fill(block_.begin() + static_cast<std::ptrdiff_t>(buffered_), block_.end(), std::uint8_t{0});
        }
        for (std::size_t i = 0; i < 8; ++i) {
            block_[56 + i] = static_cast<std::uint8_t>((bitLen >> ((7 - i) * 8)) & 0xFFu);
        }
        CompressBlock(block_.data());

        return state_;
    }

    [[nodiscard]] auto FinalizeHex() -> std::string {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string hex;
        hex.reserve(64);
        for (std::uint32_t v : Finalize()) {
            for (int s = 28; s >= 0; s -= 4) {
                hex.push_back(kHex[(v >> s) & 0xFu]);
            }
        }
        return hex;
    }

   private:
    static constexpr std::size_t kBlockSize = 64;

    static constexpr std::array<std::uint32_t, 64> K = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

#if defined(OPENXML_KERNEL_SHA_NI)
    static bool HasShaInstructions() noexcept {
        static const bool available = []() noexcept {
#if defined(_MSC_VER)
            int regs[4]{};
            __cpuid(regs, 0);
            if (regs[0] < 7) return false;
            __cpuid(regs, 1);
            if (!(regs[2] & (1 << 9))) return false; // SSSE3
            __cpuidex(regs, 7, 0);
            return (regs[1] & (1 << 29)) != 0;
#else
            unsigned a, b, c, d;
            return __get_cpuid(1, &a, &b, &c, &d) && (c & bit_SSSE3) &&
                   __get_cpuid_count(7, 0, &a, &b, &c, &d) && (b & (1u << 29));
#endif
        }();
        return available;
    }

#if defined(__GNUC__) || defined(__clang__)
    __attribute__((target("sha,ssse3")))
#endif
    void CompressBlocksSha(const std::byte* data, std::size_t count) noexcept {
        const auto swap = _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
        // SHA256RNDS2 represents the eight state words in two registers,
        // ABEF and CDGH (most significant lane first).
        auto abef = _mm_set_epi32(state_[0], state_[1], state_[4], state_[5]);
        auto cdgh = _mm_set_epi32(state_[2], state_[3], state_[6], state_[7]);
        for (; count; --count, data += kBlockSize) {
            const auto first = abef, second = cdgh;
            __m128i words[4];
            for (unsigned i = 0; i < 16; ++i) {
                auto& w = words[i % 4];
                if (i < 4) {
                    w = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(data + i * 16)), swap);
                } else {
                    const auto last = words[(i + 3) % 4];
                    w = _mm_sha256msg1_epu32(w, words[(i + 1) % 4]);
                    w = _mm_add_epi32(w, _mm_alignr_epi8(last, words[(i + 2) % 4], 4));
                    w = _mm_sha256msg2_epu32(w, last);
                }
                auto k = _mm_loadu_si128(reinterpret_cast<const __m128i*>(K.data() + i * 4));
                const auto input = _mm_add_epi32(w, k);
                cdgh = _mm_sha256rnds2_epu32(cdgh, abef, input);
                abef = _mm_sha256rnds2_epu32(abef, cdgh, _mm_srli_si128(input, 8));
            }
            abef = _mm_add_epi32(abef, first);
            cdgh = _mm_add_epi32(cdgh, second);
        }
        std::uint32_t a[4], b[4];
        std::memcpy(a, &abef, sizeof(a));
        std::memcpy(b, &cdgh, sizeof(b));
        state_ = {a[3], a[2], b[3], b[2], a[1], a[0], b[1], b[0]};
    }
#endif

    void CompressBlock(const std::uint8_t* blk) noexcept {
        auto rotr = [](std::uint32_t x, std::uint32_t n) noexcept -> std::uint32_t {
            return (x >> n) | (x << (32u - n));
        };

        std::array<std::uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t p = i * 4;
            w[i] = (std::uint32_t(blk[p]) << 24) | (std::uint32_t(blk[p + 1]) << 16) |
                   (std::uint32_t(blk[p + 2]) << 8) | std::uint32_t(blk[p + 3]);
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto [a, b, c, d, e, f, g, h] = state_;
        for (std::size_t i = 0; i < 64; ++i) {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t t1 = h + S1 + ch + K[i] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = S0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<std::uint32_t, 8> state_{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::array<std::uint8_t, kBlockSize> block_{};
    std::size_t buffered_{0};
    std::uint64_t totalBytes_{0};
};

#if defined(OPENXML_KERNEL_SHA_NI)
#undef OPENXML_KERNEL_SHA_NI
#endif

enum class FileShaStatus {
    Ok,
    NotFound,
    IoError,
};

/// Stream-hash an existing file in fixed-size chunks and close the stream before returning.
[[nodiscard]] inline auto ComputeFileSha256Hex(const std::filesystem::path& path, std::string& outHex,
                                               int* outSystemError = nullptr) -> FileShaStatus {
    if (outSystemError) {
        *outSystemError = 0;
    }
#ifdef _WIN32
    const HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD err = ::GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return FileShaStatus::NotFound;
        }
        if (outSystemError) {
            *outSystemError = static_cast<int>(err);
        }
        return FileShaStatus::IoError;
    }

    Sha256Hasher hasher;
    std::array<std::byte, 65536> buf{};
    DWORD bytesRead = 0;
    for (;;) {
        if (::ReadFile(file, buf.data(), static_cast<DWORD>(buf.size()), &bytesRead, nullptr) == FALSE) {
            const DWORD err = ::GetLastError();
            ::CloseHandle(file);
            if (outSystemError) {
                *outSystemError = static_cast<int>(err);
            }
            return FileShaStatus::IoError;
        }
        if (bytesRead == 0) {
            break;
        }
        hasher.Update(buf.data(), static_cast<std::size_t>(bytesRead));
    }
    ::CloseHandle(file);
    outHex = hasher.FinalizeHex();
    return FileShaStatus::Ok;
#else
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (!ec && !exists) {
        return FileShaStatus::NotFound;
    }

    errno = 0;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        const int savedErrno = errno;
        std::error_code recheckEc;
        if (!std::filesystem::exists(path, recheckEc) && !recheckEc) {
            return FileShaStatus::NotFound;
        }
        if (outSystemError) {
            *outSystemError = savedErrno;
        }
        return FileShaStatus::IoError;
    }

    Sha256Hasher hasher;
    std::array<std::byte, 65536> buf{};
    while (in) {
        in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        const std::streamsize count = in.gcount();
        if (count > 0) {
            hasher.Update(buf.data(), static_cast<std::size_t>(count));
        }
    }
    if (!in.eof()) {
        if (outSystemError) {
            *outSystemError = errno;
        }
        return FileShaStatus::IoError;
    }
    outHex = hasher.FinalizeHex();
    return FileShaStatus::Ok;
#endif
}

}  // namespace openxml::internal
