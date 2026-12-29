/// @file Error.hpp
/// @brief Error types, expected aliases, string helpers, and exception guards for v4 OpenXML::Fluent.
#pragma once

#include <openxml/c/openxml_abi.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#if defined(__cpp_exceptions) || (defined(_CPPUNWIND) && (!defined(_HAS_EXCEPTIONS) || _HAS_EXCEPTIONS))
#define OPENXML_FLUENT_HAS_EXCEPTIONS 1
#include <stdexcept>
#else
#define OPENXML_FLUENT_HAS_EXCEPTIONS 0
#endif

namespace openxml::fluent {

/// @brief Three-state optional boolean matching the C ABI tribool contract.
enum class Tribool : uint8_t {
    Unset = OPENXML_TRIBOOL_UNSET,
    No = OPENXML_TRIBOOL_NO,
    Yes = OPENXML_TRIBOOL_YES,
};

[[nodiscard]] constexpr auto to_tribool(bool value) noexcept -> Tribool {
    return value ? Tribool::Yes : Tribool::No;
}

[[nodiscard]] constexpr auto tribool_u8(bool value) noexcept -> uint8_t {
    return static_cast<uint8_t>(value ? OPENXML_TRIBOOL_YES : OPENXML_TRIBOOL_NO);
}

[[nodiscard]] constexpr auto tribool_u8(Tribool value) noexcept -> uint8_t {
    return static_cast<uint8_t>(value);
}

/// @brief Convert a UTF-8 string view into a borrowed C ABI slice.
/// Caller must keep the backing storage alive through the C call.
[[nodiscard]] inline auto to_str(std::string_view sv) noexcept -> openxml_str_t {
    openxml_str_t s{};
    s.ptr = sv.empty() ? "" : sv.data();
    s.byte_len = sv.size() <= static_cast<std::size_t>(std::numeric_limits<uint32_t>::max())
        ? static_cast<uint32_t>(sv.size())
        : std::numeric_limits<uint32_t>::max();
    return s;
}

/// @brief Convert a borrowed C ABI string slice into a string_view.
[[nodiscard]] constexpr auto to_sv(openxml_str_t s) noexcept -> std::string_view {
    return (s.ptr && s.byte_len) ? std::string_view(s.ptr, s.byte_len) : std::string_view{};
}

/// @brief Zero-initialize a versioned C ABI request or options struct and set hdr.struct_size.
template <typename T>
[[nodiscard]] constexpr auto init_request() noexcept -> T {
    T req{};
    req.hdr.struct_size = static_cast<uint32_t>(sizeof(T));
    return req;
}

/// @brief Multi-word safe helper to set an optional field presence bit on a C ABI request struct.
template <std::size_t N>
constexpr void set_present(uint64_t (&bits)[N], uint32_t bit) noexcept {
    const auto word = static_cast<std::size_t>(bit / 64u);
    if (word < N) {
        bits[word] |= UINT64_C(1) << (bit % 64u);
    }
}

/// @brief Compile-time checked helper to set an optional field presence bit.
template <uint32_t Bit, std::size_t N>
constexpr void set_present(uint64_t (&bits)[N]) noexcept {
    static_assert(Bit < N * 64u, "present_bits index out of range");
    bits[Bit / 64u] |= UINT64_C(1) << (Bit % 64u);
}

/// @brief Convert a 24-bit RGB value (e.g. 0x1F4E79) to opaque RGBA8 (0x1F4E79FF).
[[nodiscard]] constexpr auto rgb(uint32_t rgb24) noexcept -> uint32_t {
    return (rgb24 << 8) | 0xFFu;
}

/// @brief Build a packed RGBA8 color from channel bytes.
[[nodiscard]] constexpr auto rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept -> uint32_t {
    return (static_cast<uint32_t>(r) << 24) |
           (static_cast<uint32_t>(g) << 16) |
           (static_cast<uint32_t>(b) << 8) |
           static_cast<uint32_t>(a);
}

/// @brief Unified color value bridging RGBA8 integer and "#RRGGBB" string APIs.
struct Color {
    uint32_t value = 0x000000FFu;

    [[nodiscard]] static constexpr auto rgb(uint32_t rgb24) noexcept -> Color {
        return Color{::openxml::fluent::rgb(rgb24)};
    }
    [[nodiscard]] static constexpr auto rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255u) noexcept -> Color {
        return Color{::openxml::fluent::rgba(r, g, b, a)};
    }
    [[nodiscard]] constexpr auto rgba8() const noexcept -> uint32_t { return value; }
    [[nodiscard]] auto hex() const -> std::string {
        static constexpr char kHex[] = "0123456789ABCDEF";
        std::string out(7, '#');
        out[1] = kHex[(value >> 28) & 0xFu];
        out[2] = kHex[(value >> 24) & 0xFu];
        out[3] = kHex[(value >> 20) & 0xFu];
        out[4] = kHex[(value >> 16) & 0xFu];
        out[5] = kHex[(value >> 12) & 0xFu];
        out[6] = kHex[(value >> 8) & 0xFu];
        return out;
    }
};

/// @brief Typed locator builders producing canonical string locators.
namespace loc {
[[nodiscard]] inline auto slide(uint32_t index0) -> std::string {
    return "slide:" + std::to_string(index0);
}
[[nodiscard]] inline auto slide_id(uint32_t id) -> std::string {
    return "slide_id:" + std::to_string(id);
}
[[nodiscard]] inline auto shape_named(std::string_view name) -> std::string {
    std::string out;
    out.reserve(5u + name.size());
    out.append("name:");
    out.append(name);
    return out;
}
[[nodiscard]] inline auto paragraph(uint32_t index0) -> std::string {
    return "p:" + std::to_string(index0);
}
[[nodiscard]] inline auto table(uint32_t index0) -> std::string {
    return "table:" + std::to_string(index0);
}
[[nodiscard]] inline auto style(std::string_view id) -> std::string {
    std::string out;
    out.reserve(6u + id.size());
    out.append("style:");
    out.append(id);
    return out;
}
} // namespace loc

/// @brief Look up the canonical C ABI operation key for an operation ID.
[[nodiscard]] inline auto operation_name(uint32_t op_id) noexcept -> std::string_view {
    if (op_id == 0) return {};
    const uint32_t count = openxml_operation_count();
    for (uint32_t i = 0; i < count; ++i) {
        if (const auto* info = openxml_operation_at(i); info && info->op_id == op_id) {
            return to_sv(info->op_key);
        }
    }
    return {};
}

namespace detail {
// Reserve the most negative integer as the invalid-unit sentinel. In particular,
// INT64_MAX rounds up to 2^63 as a double, so an inclusive upper test is unsafe.
template <typename Int>
[[nodiscard]] constexpr auto scaled_unit(double value, double factor) noexcept -> Int {
    constexpr Int invalid = (std::numeric_limits<Int>::min)();
    constexpr double limit = -static_cast<double>(invalid);
    if (!(value >= -limit / factor && value <= limit / factor)) return invalid;
    const double rounded = value * factor + (value < 0 ? -0.5 : 0.5);
    if (!(rounded > -limit && rounded < limit)) return invalid;
    return static_cast<Int>(rounded);
}
} // namespace detail

/// Unit helpers return INT32_MIN / INT64_MIN for non-finite or unrepresentable
/// inputs. Fluent authoring methods reject these values before dispatch.
[[nodiscard]] constexpr auto pt_to_pt100(double pt) noexcept -> int32_t {
    return detail::scaled_unit<int32_t>(pt, 100.0);
}

[[nodiscard]] constexpr auto pt_to_emu(double pt) noexcept -> int64_t {
    return detail::scaled_unit<int64_t>(pt, 12700.0);
}

[[nodiscard]] constexpr auto in_to_emu(double inches) noexcept -> int64_t {
    return detail::scaled_unit<int64_t>(inches, 914400.0);
}

[[nodiscard]] constexpr auto cm_to_emu(double cm) noexcept -> int64_t {
    return detail::scaled_unit<int64_t>(cm, 360000.0);
}

/// @brief Create an openxml_slice_t over a contiguous array or range.
template <typename T>
[[nodiscard]] inline auto make_slice(const T* ptr, std::size_t count) noexcept -> openxml_slice_t {
    openxml_slice_t s{};
    s.ptr = ptr;
    s.len = static_cast<uint32_t>(count);
    s.elem_stride = static_cast<uint32_t>(sizeof(T));
    return s;
}

/// @brief Owned diagnostic details copied from openxml_error_t.
struct ErrorDetail {
    std::string path;
    int32_t code = OPENXML_OK;
    uint32_t op_id = 0;
    uint32_t category = OPENXML_ERROR_CATEGORY_SUCCESS;
    uint8_t phase = OPENXML_ERROR_PHASE_PREFLIGHT;
    bool retryable = false;
    // Set only for a failed batch. The method name refers to a static literal.
    std::size_t batch_step = 0; // One-based, zero outside a batch.
    std::string_view batch_method{};
};

/// @brief RAII wrapper over openxml_error_t* (move-only, double-release safe).
class ErrorHandle {
public:
    ErrorHandle() noexcept = default;
    explicit ErrorHandle(openxml_error_t* raw) noexcept : ptr_(raw) {}
    ErrorHandle(const ErrorHandle&) = delete;
    auto operator=(const ErrorHandle&) -> ErrorHandle& = delete;

    ErrorHandle(ErrorHandle&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}
    auto operator=(ErrorHandle&& other) noexcept -> ErrorHandle& {
        if (this != &other) {
            reset();
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~ErrorHandle() { reset(); }

    void reset(openxml_error_t* raw = nullptr) noexcept {
        if (ptr_) {
            openxml_error_release(ptr_);
        }
        ptr_ = raw;
    }

    [[nodiscard]] auto get() const noexcept -> const openxml_error_t* { return ptr_; }
    [[nodiscard]] auto out() noexcept -> openxml_error_t** {
        reset();
        return &ptr_;
    }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    [[nodiscard]] auto detail() const -> ErrorDetail {
        ErrorDetail d{};
        if (!ptr_) {
            return d;
        }
        openxml_error_detail_t raw{};
        if (openxml_error_detail(ptr_, &raw) == OPENXML_OK) {
            d.path.assign(to_sv(raw.path));
            d.code = raw.code;
            d.op_id = raw.op_id;
            d.category = raw.category;
            d.phase = raw.phase;
            d.retryable = raw.retryable != 0;
        }
        return d;
    }

private:
    openxml_error_t* ptr_ = nullptr;
};

/// @brief Value-type error returned by all fallible v4 Fluent calls.
struct Error {
    int32_t code = OPENXML_OK;
    ErrorDetail detail{};

    [[nodiscard]] static auto from_code(int32_t rc, uint32_t op_id = 0) noexcept -> Error {
        Error e{};
        e.code = rc;
        e.detail.code = rc;
        e.detail.op_id = op_id;
        return e;
    }

    [[nodiscard]] static auto from_handle(int32_t rc, const ErrorHandle& err, uint32_t op_id = 0) -> Error {
        Error e{};
        e.code = rc;
        if (err) {
            e.detail = err.detail();
            if (e.detail.code == OPENXML_OK) {
                e.detail.code = rc;
            }
        } else {
            e.detail.code = rc;
        }
        if (e.detail.op_id == 0 && op_id != 0) {
            e.detail.op_id = op_id;
        }
        return e;
    }

    [[nodiscard]] constexpr auto ok() const noexcept -> bool { return code == OPENXML_OK; }
    [[nodiscard]] constexpr auto is_stale() const noexcept -> bool {
        return code == OPENXML_ERR_STALE_LOCATOR || code == OPENXML_ERR_DOC_DETACHED;
    }
    [[nodiscard]] constexpr auto is_conflict() const noexcept -> bool {
        return code == OPENXML_ERR_TX_CONFLICT || code == OPENXML_ERR_HOST_FENCE_CONFLICT ||
               code == OPENXML_ERR_MERGE_CELL_CONFLICT;
    }
    [[nodiscard]] constexpr auto is_cancelled() const noexcept -> bool {
        return code == OPENXML_ERR_CANCELLED;
    }
    [[nodiscard]] constexpr auto is_budget_exceeded() const noexcept -> bool {
        return code == OPENXML_ERR_BUDGET_EXCEEDED || code == OPENXML_ERR_VIEW_PIN_BUDGET ||
               code == OPENXML_ERR_ENV_BUSY;
    }
    [[nodiscard]] constexpr auto is_validation_error() const noexcept -> bool {
        return code == OPENXML_ERR_VALIDATION || code == OPENXML_ERR_INVALID_UTF8_OR_XML;
    }
    [[nodiscard]] constexpr auto is_invalid_argument() const noexcept -> bool {
        return code == OPENXML_ERR_INVALID_ARGUMENT || code == OPENXML_ERR_ABI_STRUCT_MISMATCH;
    }

    [[nodiscard]] constexpr auto code_name() const noexcept -> std::string_view {
        switch (code) {
        case OPENXML_OK: return "OK";
        case OPENXML_ERR_INVALID_ARGUMENT: return "INVALID_ARGUMENT";
        case OPENXML_ERR_INVALID_UTF8_OR_XML: return "INVALID_UTF8_OR_XML";
        case OPENXML_ERR_ABI_STRUCT_MISMATCH: return "ABI_STRUCT_MISMATCH";
        case OPENXML_ERR_UNSUPPORTED_REQUIRED: return "UNSUPPORTED_REQUIRED";
        case OPENXML_ERR_FEATURE_DISABLED: return "FEATURE_DISABLED";
        case OPENXML_ERR_VALIDATION: return "VALIDATION";
        case OPENXML_ERR_READ_ONLY: return "READ_ONLY";
        case OPENXML_ERR_STALE_LOCATOR: return "STALE_LOCATOR";
        case OPENXML_ERR_DOC_DETACHED: return "DOC_DETACHED";
        case OPENXML_ERR_HOST_FENCE_CONFLICT: return "HOST_FENCE_CONFLICT";
        case OPENXML_ERR_MERGE_CELL_CONFLICT: return "MERGE_CELL_CONFLICT";
        case OPENXML_ERR_TX_CONFLICT: return "TX_CONFLICT";
        case OPENXML_ERR_BUDGET_EXCEEDED: return "BUDGET_EXCEEDED";
        case OPENXML_ERR_VIEW_PIN_BUDGET: return "VIEW_PIN_BUDGET";
        case OPENXML_ERR_ENV_BUSY: return "ENV_BUSY";
        case OPENXML_ERR_MALFORMED_ARCHIVE: return "MALFORMED_ARCHIVE";
        case OPENXML_ERR_SECURITY_LIMIT: return "SECURITY_LIMIT";
        case OPENXML_ERR_ENCRYPTED_PACKAGE: return "ENCRYPTED_PACKAGE";
        case OPENXML_ERR_CANCELLED: return "CANCELLED";
        case OPENXML_ERR_DOC_QUARANTINED: return "DOC_QUARANTINED";
        case OPENXML_ERR_PUBLISH_UNCERTAIN: return "PUBLISH_UNCERTAIN";
        case OPENXML_ERR_PUBLISH_IO: return "PUBLISH_IO";
        default: return "UNKNOWN_ERROR";
        }
    }

    [[nodiscard]] constexpr auto category_name() const noexcept -> std::string_view {
        switch (detail.category) {
        case OPENXML_ERROR_CATEGORY_SUCCESS: return "SUCCESS";
        case OPENXML_ERROR_CATEGORY_INPUT_REJECT: return "INPUT_REJECT";
        case OPENXML_ERROR_CATEGORY_CAPABILITY: return "CAPABILITY";
        case OPENXML_ERROR_CATEGORY_WRITE_CONFLICT: return "WRITE_CONFLICT";
        case OPENXML_ERROR_CATEGORY_STALE_REF: return "STALE_REF";
        case OPENXML_ERROR_CATEGORY_RESOURCE_LIMIT: return "RESOURCE_LIMIT";
        case OPENXML_ERROR_CATEGORY_SECURITY_DENY: return "SECURITY_DENY";
        case OPENXML_ERROR_CATEGORY_CANCELLED: return "CANCELLED";
        case OPENXML_ERROR_CATEGORY_RECOVERY_FAIL: return "RECOVERY_FAIL";
        case OPENXML_ERROR_CATEGORY_PUBLISH_STATE: return "PUBLISH_STATE";
        default: return "UNKNOWN";
        }
    }

    [[nodiscard]] auto describe() const -> std::string {
        std::string msg;
        msg.reserve(64 + detail.path.size());
        msg.append(code_name());
        msg.append(" (");
        msg.append(std::to_string(code));
        if (detail.category != OPENXML_ERROR_CATEGORY_SUCCESS) {
            msg.append(", category=");
            msg.append(category_name());
        }
        if (detail.op_id != 0) {
            if (const auto name = operation_name(detail.op_id); !name.empty()) {
                msg.append(", op=");
                msg.append(name);
            } else {
                msg.append(", op_id=");
                msg.append(std::to_string(detail.op_id));
            }
        }
        if (detail.batch_step != 0) {
            msg.append(", step=");
            msg.append(std::to_string(detail.batch_step));
            msg.append(", method=");
            msg.append(detail.batch_method);
        }
        if (detail.retryable) {
            msg.append(", retryable");
        }
        msg.push_back(')');
        if (!detail.path.empty()) {
            msg.append(" at ");
            msg.append(detail.path);
        }
        return msg;
    }
};

template <typename T>
using Result = std::expected<T, Error>;

using Status = std::expected<void, Error>;

/// @brief Explicitly discard a Result<T>'s success value while preserving its Error.
template <typename T>
[[nodiscard]] inline auto as_status(Result<T>&& result) -> Status {
    if (!result) {
        return std::unexpected(std::move(result).error());
    }
    return {};
}

/// @brief Pass through Status unchanged for uniform generic code.
[[nodiscard]] inline auto as_status(Status status) noexcept -> Status {
    return status;
}

/// @brief Checked conversion rejecting strings longer than UINT32_MAX bytes.
[[nodiscard]] inline auto try_to_str(std::string_view sv) noexcept -> Result<openxml_str_t> {
    if (sv.size() > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max())) {
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    }
    return to_str(sv);
}

/// @brief Checked slice construction rejecting counts or strides exceeding UINT32_MAX.
template <typename T>
[[nodiscard]] inline auto try_make_slice(const T* ptr, std::size_t count) noexcept -> Result<openxml_slice_t> {
    if (count > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()) ||
        sizeof(T) > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max())) {
        return std::unexpected(Error::from_code(OPENXML_ERR_INVALID_ARGUMENT));
    }
    return make_slice(ptr, count);
}

#if OPENXML_FLUENT_HAS_EXCEPTIONS
/// @brief Optional exception type when callers opt into throwing via unwrap().
class Exception : public std::runtime_error {
public:
    explicit Exception(Error err)
        : std::runtime_error(format_message(err)), err_(std::move(err)) {}

    [[nodiscard]] auto error() const noexcept -> const Error& { return err_; }

private:
    static auto format_message(const Error& err) -> std::string {
        return err.describe();
    }

    Error err_;
};

template <typename T>
inline auto unwrap(Result<T> result) -> T {
    if (!result) {
        throw Exception(std::move(result.error()));
    }
    return std::move(*result);
}

inline void unwrap(Status status) {
    if (!status) {
        throw Exception(std::move(status.error()));
    }
}
#endif

namespace detail {

[[nodiscard]] inline auto utf8_path(std::string_view utf8) -> std::filesystem::path {
    std::u8string u8;
    u8.reserve(utf8.size());
    for (unsigned char ch : utf8) {
        u8.push_back(static_cast<char8_t>(ch));
    }
    return std::filesystem::path(std::move(u8));
}

// Narrow strings keep the string_view overload. Accept native paths and
// char8_t strings without a competing implicit conversion to filesystem::path.
template <typename T>
concept PathArgument = std::same_as<std::remove_cvref_t<T>, std::filesystem::path> ||
                       std::convertible_to<const T&, std::u8string_view>;

template <PathArgument Path>
[[nodiscard]] inline auto path_to_utf8(const Path& path) -> std::string {
    if constexpr (std::same_as<std::remove_cvref_t<Path>, std::filesystem::path>) {
        return path_to_utf8(path.u8string());
    } else {
        const std::u8string_view u8(path);
        if (u8.empty()) return {};
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
    }
}

} // namespace detail

} // namespace openxml::fluent
