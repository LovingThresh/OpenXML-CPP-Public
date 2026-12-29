#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace openxml::diagnostics {

/// Stable high-level error domains. Values are append-only.
enum class ErrorDomain : std::uint32_t {
    General = 0,
    Xml = 1,
    Package = 2,
    Validation = 3,
    Io = 4,
    Resource = 5,
    Cancellation = 6,
    Security = 7,
};

/// Stable cross-subsystem error classification. Values are append-only.
enum class ErrorCode : std::uint32_t {
    None = 0,
    Unknown = 1,
    InvalidArgument = 2,
    InvalidState = 3,
    ParseFailed = 4,
    IoFailed = 5,
    AccessDenied = 6,
    InvalidFormat = 7,
    NotFound = 8,
    Unsupported = 9,
    OutOfMemory = 10,
    ResourceLimitExceeded = 11,
    Cancelled = 12,
    ValidationFailed = 13,
    BufferTooSmall = 14,
    Conflict = 15,
    Internal = 99,
};

enum class ErrorSeverity : std::uint32_t {
    Error = 0,
    Warning = 1,
    Info = 2,
};

inline constexpr std::size_t kUnknownByteOffset = std::numeric_limits<std::size_t>::max();

inline auto ToString(ErrorDomain domain) noexcept -> std::string_view {
    switch (domain) {
    case ErrorDomain::General: return "General";
    case ErrorDomain::Xml: return "Xml";
    case ErrorDomain::Package: return "Package";
    case ErrorDomain::Validation: return "Validation";
    case ErrorDomain::Io: return "Io";
    case ErrorDomain::Resource: return "Resource";
    case ErrorDomain::Cancellation: return "Cancellation";
    case ErrorDomain::Security: return "Security";
    }
    return "Unknown";
}

inline auto ToString(ErrorCode code) noexcept -> std::string_view {
    switch (code) {
    case ErrorCode::None: return "None";
    case ErrorCode::Unknown: return "Unknown";
    case ErrorCode::InvalidArgument: return "InvalidArgument";
    case ErrorCode::InvalidState: return "InvalidState";
    case ErrorCode::ParseFailed: return "ParseFailed";
    case ErrorCode::IoFailed: return "IoFailed";
    case ErrorCode::AccessDenied: return "AccessDenied";
    case ErrorCode::InvalidFormat: return "InvalidFormat";
    case ErrorCode::NotFound: return "NotFound";
    case ErrorCode::Unsupported: return "Unsupported";
    case ErrorCode::OutOfMemory: return "OutOfMemory";
    case ErrorCode::ResourceLimitExceeded: return "ResourceLimitExceeded";
    case ErrorCode::Cancelled: return "Cancelled";
    case ErrorCode::ValidationFailed: return "ValidationFailed";
    case ErrorCode::BufferTooSmall: return "BufferTooSmall";
    case ErrorCode::Conflict: return "Conflict";
    case ErrorCode::Internal: return "Internal";
    }
    return "Unknown";
}

inline auto ToString(ErrorSeverity severity) noexcept -> std::string_view {
    switch (severity) {
    case ErrorSeverity::Error: return "Error";
    case ErrorSeverity::Warning: return "Warning";
    case ErrorSeverity::Info: return "Info";
    }
    return "Unknown";
}

/// Owning source location that remains valid after a package or DOM is closed.
struct ErrorLocation {
    std::string partUri;
    std::string path;
    std::size_t byteOffset{kUnknownByteOffset};
    std::size_t line{0};
    std::size_t column{0};

    [[nodiscard]] auto HasPart() const noexcept -> bool { return !partUri.empty(); }
    [[nodiscard]] auto HasPath() const noexcept -> bool { return !path.empty(); }
    [[nodiscard]] auto HasByteOffset() const noexcept -> bool { return byteOffset != kUnknownByteOffset; }
    [[nodiscard]] auto HasLineColumn() const noexcept -> bool { return line != 0 || column != 0; }

    friend auto operator==(const ErrorLocation&, const ErrorLocation&) -> bool = default;
};

/// Unified owning error envelope used by all C++ SDK subsystems.
///
/// `code` is the stable cross-subsystem classification. `domainCode` preserves
/// the original Reader, validation, package, OS, or C ABI status value.
struct ErrorInfo {
    ErrorDomain domain{ErrorDomain::General};
    ErrorCode code{ErrorCode::Unknown};
    ErrorSeverity severity{ErrorSeverity::Error};
    std::int64_t domainCode{0};
    std::int64_t nativeCode{0};
    std::string message;
    std::string operation;
    std::string detail;
    ErrorLocation location;
    bool retryable{false};
    std::vector<ErrorInfo> causes;

    [[nodiscard]] auto HasLocation() const noexcept -> bool {
        return location.HasPart() || location.HasPath() || location.HasByteOffset() ||
               location.HasLineColumn();
    }
};

/// Header-only exception wrapper. No standard-library exception constructor is
/// exported from the DLL; consumers catch it only in the supported C++ ABI lane.
class ErrorException : public std::runtime_error {
   public:
    explicit ErrorException(ErrorInfo error)
        : std::runtime_error(error.message), error_(std::move(error)) {}

    [[nodiscard]] auto GetErrorInfo() const noexcept -> const ErrorInfo& { return error_; }

   private:
    ErrorInfo error_;
};

}  // namespace openxml::diagnostics
