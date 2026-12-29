#pragma once

#include <cmath>
#include <compare>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>

#include "openxml/diagnostics/Error.hpp"

namespace openxml::drawing {

/**
 * Strongly-typed English Metric Unit (EMU) coordinate/extent value.
 *
 * Mirrors OOXML ST_Coordinate bounds (-27273042329600 .. 27273042329600) and
 * provides checked conversions to/from points, inches, centimeters, millimeters,
 * and pixels at a given DPI.
 */
class Emu {
   public:
    static constexpr std::int64_t kEmusPerInch = 914400;
    static constexpr std::int64_t kEmusPerPoint = 12700;
    static constexpr std::int64_t kEmusPerCm = 360000;
    static constexpr std::int64_t kEmusPerMm = 36000;

    static constexpr std::int64_t kMinCoordinate = -27273042329600LL;
    static constexpr std::int64_t kMaxCoordinate = 27273042329600LL;

    constexpr Emu() noexcept = default;
    constexpr explicit Emu(std::int64_t value) noexcept : value_(value) {}

    [[nodiscard]] constexpr auto Value() const noexcept -> std::int64_t { return value_; }

    [[nodiscard]] constexpr auto IsValidCoordinate() const noexcept -> bool {
        return value_ >= kMinCoordinate && value_ <= kMaxCoordinate;
    }

    [[nodiscard]] static auto FromRaw(std::int64_t value) -> std::expected<Emu, diagnostics::ErrorInfo> {
        if (value < kMinCoordinate || value > kMaxCoordinate) {
            return MakeRangeError("EMU value exceeds ECMA-376 ST_Coordinate range");
        }
        return Emu{value};
    }

    [[nodiscard]] static auto FromPoints(double points) -> std::expected<Emu, diagnostics::ErrorInfo> {
        return FromScaled(points, static_cast<double>(kEmusPerPoint), "points");
    }

    [[nodiscard]] static auto FromInches(double inches) -> std::expected<Emu, diagnostics::ErrorInfo> {
        return FromScaled(inches, static_cast<double>(kEmusPerInch), "inches");
    }

    [[nodiscard]] static auto FromCentimeters(double cm) -> std::expected<Emu, diagnostics::ErrorInfo> {
        return FromScaled(cm, static_cast<double>(kEmusPerCm), "centimeters");
    }

    [[nodiscard]] static auto FromMillimeters(double mm) -> std::expected<Emu, diagnostics::ErrorInfo> {
        return FromScaled(mm, static_cast<double>(kEmusPerMm), "millimeters");
    }

    [[nodiscard]] static auto FromPixels(double pixels, double dpi = 96.0)
        -> std::expected<Emu, diagnostics::ErrorInfo> {
        if (!std::isfinite(dpi) || dpi <= 0.0) {
            return MakeArgError("DPI must be finite and positive");
        }
        return FromScaled(pixels, static_cast<double>(kEmusPerInch) / dpi, "pixels");
    }

    [[nodiscard]] constexpr auto ToPoints() const noexcept -> double {
        return static_cast<double>(value_) / static_cast<double>(kEmusPerPoint);
    }

    [[nodiscard]] constexpr auto ToInches() const noexcept -> double {
        return static_cast<double>(value_) / static_cast<double>(kEmusPerInch);
    }

    [[nodiscard]] constexpr auto ToCentimeters() const noexcept -> double {
        return static_cast<double>(value_) / static_cast<double>(kEmusPerCm);
    }

    [[nodiscard]] constexpr auto ToMillimeters() const noexcept -> double {
        return static_cast<double>(value_) / static_cast<double>(kEmusPerMm);
    }

    [[nodiscard]] constexpr auto ToPixels(double dpi = 96.0) const noexcept -> double {
        if (dpi <= 0.0) {
            return 0.0;
        }
        return ToInches() * dpi;
    }

    [[nodiscard]] auto CheckedAdd(Emu other) const -> std::expected<Emu, diagnostics::ErrorInfo> {
        if ((other.value_ > 0 && value_ > std::numeric_limits<std::int64_t>::max() - other.value_) ||
            (other.value_ < 0 && value_ < std::numeric_limits<std::int64_t>::min() - other.value_)) {
            return MakeRangeError("EMU addition overflow");
        }
        return FromRaw(value_ + other.value_);
    }

    [[nodiscard]] auto CheckedSub(Emu other) const -> std::expected<Emu, diagnostics::ErrorInfo> {
        if ((other.value_ < 0 && value_ > std::numeric_limits<std::int64_t>::max() + other.value_) ||
            (other.value_ > 0 && value_ < std::numeric_limits<std::int64_t>::min() + other.value_)) {
            return MakeRangeError("EMU subtraction overflow");
        }
        return FromRaw(value_ - other.value_);
    }

    friend constexpr auto operator==(Emu, Emu) noexcept -> bool = default;
    friend constexpr auto operator<=>(Emu, Emu) noexcept = default;

    friend constexpr auto operator+(Emu lhs, Emu rhs) noexcept -> Emu { return Emu{lhs.value_ + rhs.value_}; }
    friend constexpr auto operator-(Emu lhs, Emu rhs) noexcept -> Emu { return Emu{lhs.value_ - rhs.value_}; }
    friend constexpr auto operator-(Emu v) noexcept -> Emu { return Emu{-v.value_}; }
    friend constexpr auto operator*(Emu lhs, std::int64_t scale) noexcept -> Emu { return Emu{lhs.value_ * scale}; }
    friend constexpr auto operator*(std::int64_t scale, Emu rhs) noexcept -> Emu { return Emu{scale * rhs.value_}; }
    friend constexpr auto operator/(Emu lhs, std::int64_t div) noexcept -> Emu { return Emu{lhs.value_ / div}; }

   private:
    static auto FromScaled(double quantity, double scale, const char* unit)
        -> std::expected<Emu, diagnostics::ErrorInfo> {
        if (!std::isfinite(quantity)) {
            return MakeArgError(std::string("Non-finite value for ") + unit);
        }
        const double scaled = quantity * scale;
        if (!std::isfinite(scaled) || scaled < static_cast<double>(kMinCoordinate) ||
            scaled > static_cast<double>(kMaxCoordinate)) {
            return MakeRangeError(std::string("EMU conversion overflow from ") + unit);
        }
        const auto rounded = static_cast<std::int64_t>(std::llround(scaled));
        return FromRaw(rounded);
    }

    static auto MakeRangeError(std::string msg) -> std::unexpected<diagnostics::ErrorInfo> {
        diagnostics::ErrorInfo info;
        info.domain = diagnostics::ErrorDomain::General;
        info.code = diagnostics::ErrorCode::ResourceLimitExceeded;
        info.operation = "drawing.emu";
        info.message = std::move(msg);
        return std::unexpected(std::move(info));
    }

    static auto MakeArgError(std::string msg) -> std::unexpected<diagnostics::ErrorInfo> {
        diagnostics::ErrorInfo info;
        info.domain = diagnostics::ErrorDomain::General;
        info.code = diagnostics::ErrorCode::InvalidArgument;
        info.operation = "drawing.emu";
        info.message = std::move(msg);
        return std::unexpected(std::move(info));
    }

    std::int64_t value_{0};
};

}  // namespace openxml::drawing
