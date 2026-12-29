#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(__cpp_exceptions) || (defined(_CPPUNWIND) && (!defined(_HAS_EXCEPTIONS) || _HAS_EXCEPTIONS))
#include <stdexcept>
#define OPENXML_SAMPLE_HAS_EXCEPTIONS 1
#else
#define OPENXML_SAMPLE_HAS_EXCEPTIONS 0
#endif

namespace sample {

// Isolate each sample run so that two concurrent runs never overwrite each other.
class Files {
    std::filesystem::path directory_;

public:
    Files() noexcept {
        std::error_code ec;
        const auto root = std::filesystem::temp_directory_path(ec);
        if (ec) return;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (unsigned i = 0; i < 32; ++i) {
            auto candidate = root / ("openxml-sample-" + std::to_string(stamp) + "-" + std::to_string(i));
            ec.clear();
            if (std::filesystem::create_directory(candidate, ec) && !ec) {
                directory_ = std::move(candidate);
                return;
            }
        }
    }
    Files(const Files&) = delete;
    auto operator=(const Files&) -> Files& = delete;
    ~Files() {
        if (directory_.empty()) return;
        std::error_code ignored;
        std::filesystem::remove_all(directory_, ignored);
    }

    [[nodiscard]] explicit operator bool() const noexcept { return !directory_.empty(); }
    [[nodiscard]] auto path(const char* name) const -> std::filesystem::path { return directory_ / name; }
};

#if OPENXML_SAMPLE_HAS_EXCEPTIONS
inline void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
#endif

} // namespace sample
