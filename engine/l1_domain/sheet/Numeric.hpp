#pragma once

/**
 * @file Numeric.hpp
 * @brief Cross-architecture deterministic IEEE-754 numeric helpers and
 *        Excel 1900 (Lotus 1-2-3 leap-year bug) / 1904 date serial arithmetic.
 */

#include <openxml/compat/Charconv.hpp>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace ox::sheet {

/// Canonical quiet NaN bit pattern (IEEE-754 binary64, positive sign, quiet bit set, zero payload).
inline constexpr uint64_t kCanonicalQNaNBits = 0x7FF8000000000000ULL;
inline constexpr uint64_t kPositiveZeroBits = 0x0000000000000000ULL;

inline auto double_bits(double v) noexcept -> uint64_t {
    return std::bit_cast<uint64_t>(v);
}

inline auto bits_to_double(uint64_t bits) noexcept -> double {
    return std::bit_cast<double>(bits);
}

inline auto canonicalize_nan(double v) noexcept -> double {
    return std::isnan(v) ? bits_to_double(kCanonicalQNaNBits) : v;
}

inline auto normalize_zero(double v) noexcept -> double {
    return (v == 0.0) ? bits_to_double(kPositiveZeroBits) : v;
}

/// Canonicalizes a spreadsheet numeric result across x64/Arm64/LoongArch64/Wasm32:
/// - Non-finite values (NaN / +Inf / -Inf) set finite_out=false (NaN canonicalized).
/// - Finite -0.0 is normalized to +0.0.
/// - All finite normal and subnormal values retain their exact IEEE-754 bit pattern.
inline auto canonicalize_sheet_number(double v, bool& finite_out) noexcept -> double {
    if (!std::isfinite(v)) {
        finite_out = false;
        return canonicalize_nan(v);
    }
    finite_out = true;
    return normalize_zero(v);
}

/// Deterministic Excel ROUND(value, num_digits) using half-away-from-zero semantics.
/// Uses exact shortest round-trip decimal conversion rather than binary64 pow10 scaling
/// so decimal half-way cases like ROUND(1.005, 2) round cleanly to 1.01.
inline auto excel_round_half_away(double value, double num_digits, double& out) noexcept -> bool {
    if (!std::isfinite(value) || !std::isfinite(num_digits)) return false;
    // Truncate num_digits toward zero as Excel specifies for ROUND.
    const double d_trunc = std::trunc(num_digits);
    if (d_trunc > 324.0) {
        out = normalize_zero(value);
        return true;
    }
    if (d_trunc < -308.0) {
        out = 0.0;
        return true;
    }
    if (value == 0.0) {
        out = 0.0;
        return true;
    }

    const int digits = static_cast<int>(d_trunc);
    const bool neg = value < 0.0;
    const double mag = std::fabs(value);

    char raw[64];
    auto [raw_end, raw_ec] = std::to_chars(raw, raw + sizeof(raw), mag, std::chars_format::scientific);
    if (raw_ec != std::errc{}) return false;

    char sig[64];
    int sig_len = 0;
    int exp10 = 0;
    const char* p = raw;
    while (p < raw_end && *p != 'e' && *p != 'E') {
        if (*p >= '0' && *p <= '9') {
            if (sig_len < static_cast<int>(sizeof(sig))) sig[sig_len++] = *p;
        }
        ++p;
    }
    if (sig_len == 0) {
        out = 0.0;
        return true;
    }
    if (p < raw_end && (*p == 'e' || *p == 'E')) {
        ++p;
        if (p < raw_end && *p == '+') ++p;
        auto [ep, eec] = std::from_chars(p, raw_end, exp10);
        if (eec != std::errc{} || ep != raw_end) return false;
    }

    const int keep_count = exp10 + digits + 1;
    if (keep_count < 0) {
        out = 0.0;
        return true;
    }
    if (keep_count >= sig_len) {
        bool finite = false;
        out = canonicalize_sheet_number(value, finite);
        return finite;
    }

    if (keep_count == 0) {
        if (sig[0] < '5') {
            out = 0.0;
            return true;
        }
        sig[0] = '1';
        sig_len = 1;
        exp10 += 1;
    } else {
        const bool round_up = (sig[keep_count] >= '5');
        sig_len = keep_count;
        if (round_up) {
            int carry = 1;
            for (int i = sig_len - 1; i >= 0 && carry; --i) {
                const int d = (sig[i] - '0') + carry;
                if (d == 10) {
                    sig[i] = '0';
                    carry = 1;
                } else {
                    sig[i] = static_cast<char>('0' + d);
                    carry = 0;
                }
            }
            if (carry) {
                sig[0] = '1';
                sig_len = 1;
                exp10 += 1;
            }
        }
    }

    while (sig_len > 1 && sig[sig_len - 1] == '0') --sig_len;

    char buf[128];
    int n = 0;
    if (neg) buf[n++] = '-';
    buf[n++] = sig[0];
    if (sig_len > 1) {
        buf[n++] = '.';
        std::memcpy(buf + n, sig + 1, static_cast<std::size_t>(sig_len - 1));
        n += sig_len - 1;
    }
    buf[n++] = 'e';
    auto [e_end, e_ec] = std::to_chars(buf + n, buf + sizeof(buf), exp10);
    if (e_ec != std::errc{}) return false;

    double res = 0.0;
    auto [f_end, f_ec] = openxml::numeric::from_chars(buf, e_end, res);
    if (f_ec != std::errc{} || f_end != e_end) return false;
    bool finite = false;
    out = canonicalize_sheet_number(res, finite);
    return finite;
}

/// Deterministic Excel MOD(n, d) = n - d * floor(n / d).
inline auto excel_mod(double n, double d, double& out) noexcept -> bool {
    if (!std::isfinite(n) || !std::isfinite(d) || d == 0.0) return false;
    const double q = n / d;
    if (!std::isfinite(q)) return false;
    const double res = n - d * std::floor(q);
    bool finite = false;
    out = canonicalize_sheet_number(res, finite);
    return finite;
}

namespace detail {

/// Howard Hinnant's proleptic Gregorian days since 1970-01-01 (integer-exact).
inline constexpr auto days_from_civil(int64_t y, uint32_t m, uint32_t d) noexcept -> int64_t {
    y -= (m <= 2) ? 1 : 0;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const uint64_t yoe = static_cast<uint64_t>(y - era * 400);
    const uint64_t doy = (153ULL * (m + (m > 2 ? -3 : 9)) + 2ULL) / 5ULL + d - 1ULL;
    const uint64_t doe = yoe * 365ULL + yoe / 4ULL - yoe / 100ULL + doy;
    return era * 146097LL + static_cast<int64_t>(doe) - 719468LL;
}

inline constexpr void civil_from_days(int64_t z, int32_t& y_out, int32_t& m_out, int32_t& d_out) noexcept {
    z += 719468LL;
    const int64_t era = (z >= 0 ? z : z - 146096LL) / 146097LL;
    const uint64_t doe = static_cast<uint64_t>(z - era * 146097LL);
    const uint64_t yoe = (doe - doe / 1460ULL + doe / 36524ULL - doe / 146096ULL) / 365ULL;
    const int64_t y = static_cast<int64_t>(yoe) + era * 400LL;
    const uint64_t doy = doe - (365ULL * yoe + yoe / 4ULL - yoe / 100ULL);
    const uint64_t mp = (5ULL * doy + 2ULL) / 153ULL;
    const uint64_t d = doy - (153ULL * mp + 2ULL) / 5ULL + 1ULL;
    const uint64_t m = mp + (mp < 10ULL ? 3ULL : -9ULL);
    y_out = static_cast<int32_t>(y + (m <= 2ULL ? 1LL : 0LL));
    m_out = static_cast<int32_t>(m);
    d_out = static_cast<int32_t>(d);
}

inline constexpr int64_t kDays1899_12_31 = days_from_civil(1899, 12, 31); // -25567
inline constexpr int64_t kDays1900_03_01 = days_from_civil(1900, 3, 1);   // -25508
inline constexpr int64_t kDays1904_01_01 = days_from_civil(1904, 1, 1);   // -24107
inline constexpr int64_t kMaxSerial1900 = 2958465LL;                      // 9999-12-31
inline constexpr int64_t kMaxSerial1904 = 2957003LL;                      // 9999-12-31
inline constexpr int64_t kEpochOffset1900To1904 = 1462LL;

} // namespace detail

/// Converts (year, month, day) to an Excel date serial using either the 1900
/// (Lotus 1-2-3 phantom 1900-02-29) or 1904 date system.
inline auto date_to_serial(int32_t year, int32_t month, int32_t day,
                           bool date1904, double& out_serial) noexcept -> bool {
    if (year < 0 || year >= 10000) return false;
    int64_t y = (year <= 1899) ? (static_cast<int64_t>(year) + 1900LL) : static_cast<int64_t>(year);

    // Floor-divide (month - 1) by 12 so negative or >12 months roll over cleanly.
    const int64_t m0 = static_cast<int64_t>(month) - 1LL;
    int64_t y_delta = m0 / 12LL;
    int64_t m_rem = m0 % 12LL;
    if (m_rem < 0) {
        m_rem += 12LL;
        --y_delta;
    }
    y += y_delta;
    const uint32_t m = static_cast<uint32_t>(m_rem + 1LL);

    // Anchor on the 1st of the normalized month, then add (day - 1).
    // In 1900 mode, this preserves Excel's exact Lotus 1-2-3 behavior:
    // DATE(1900,2,28)=59, DATE(1900,2,29)=60, DATE(1900,2,30)=61, DATE(1900,3,0)=60, DATE(1900,3,1)=61.
    const int64_t first_of_month = detail::days_from_civil(y, m, 1);
    int64_t serial = 0;
    if (date1904) {
        serial = (first_of_month - detail::kDays1904_01_01) + (static_cast<int64_t>(day) - 1LL);
        if (serial < 0 || serial > detail::kMaxSerial1904) return false;
    } else {
        int64_t base = first_of_month - detail::kDays1899_12_31;
        if (first_of_month >= detail::kDays1900_03_01) {
            base += 1LL; // Shift >= 1900-03-01 by +1 for phantom 1900-02-29.
        }
        serial = base + (static_cast<int64_t>(day) - 1LL);
        if (serial < 0 || serial > detail::kMaxSerial1900) return false;
    }
    out_serial = static_cast<double>(serial);
    return true;
}

/// Converts an Excel date serial to (year, month, day) under 1900 or 1904 mode.
inline auto serial_to_ymd(double serial, bool date1904,
                          int32_t& y_out, int32_t& m_out, int32_t& d_out) noexcept -> bool {
    if (!std::isfinite(serial) || serial < 0.0) return false;
    const double floored = std::floor(serial);
    const int64_t max_serial = date1904 ? detail::kMaxSerial1904 : detail::kMaxSerial1900;
    if (floored > static_cast<double>(max_serial)) return false;
    const int64_t n = static_cast<int64_t>(floored);

    if (date1904) {
        detail::civil_from_days(detail::kDays1904_01_01 + n, y_out, m_out, d_out);
        return true;
    }
    if (n == 0) {
        y_out = 1900;
        m_out = 1;
        d_out = 0;
        return true;
    }
    if (n == 60) {
        y_out = 1900;
        m_out = 2;
        d_out = 29;
        return true;
    }
    const int64_t civil_days = (n < 60) ? (detail::kDays1899_12_31 + n)
                                        : (detail::kDays1899_12_31 + n - 1LL);
    detail::civil_from_days(civil_days, y_out, m_out, d_out);
    return true;
}

/// Computes Excel WEEKDAY(serial, return_type) for return_type in {1, 2, 3, 11..17}.
inline auto serial_to_weekday(double serial, bool date1904, int32_t return_type,
                              int32_t& out_weekday) noexcept -> bool {
    if (!std::isfinite(serial) || serial < 0.0) return false;
    const double floored = std::floor(serial);
    const int64_t max_serial = date1904 ? detail::kMaxSerial1904 : detail::kMaxSerial1900;
    if (floored > static_cast<double>(max_serial)) return false;
    const int64_t n = static_cast<int64_t>(floored);

    // 0 = Sunday .. 6 = Saturday
    // 1900 mode: serial 1 (1900-01-01) -> Sunday (0), serial 59 -> Tue (2), serial 60 -> Wed (3), serial 61 -> Thu (4).
    // 1904 mode: serial 0 (1904-01-01) -> Friday (5), serial 59 (1904-02-29) -> Mon (1).
    const int32_t dow0_sun = static_cast<int32_t>((date1904 ? (n + 5LL) : (n + 6LL)) % 7LL);
    switch (return_type) {
    case 1:
    case 17:
        out_weekday = dow0_sun + 1; // 1=Sun .. 7=Sat
        return true;
    case 2:
    case 11:
        out_weekday = (dow0_sun == 0) ? 7 : dow0_sun; // 1=Mon .. 7=Sun
        return true;
    case 3:
        out_weekday = (dow0_sun == 0) ? 6 : (dow0_sun - 1); // 0=Mon .. 6=Sun
        return true;
    case 12:
        out_weekday = ((dow0_sun + 5) % 7) + 1; // 1=Tue .. 7=Mon
        return true;
    case 13:
        out_weekday = ((dow0_sun + 4) % 7) + 1; // 1=Wed .. 7=Tue
        return true;
    case 14:
        out_weekday = ((dow0_sun + 3) % 7) + 1; // 1=Thu .. 7=Wed
        return true;
    case 15:
        out_weekday = ((dow0_sun + 2) % 7) + 1; // 1=Fri .. 7=Thu
        return true;
    case 16:
        out_weekday = ((dow0_sun + 1) % 7) + 1; // 1=Sat .. 7=Fri
        return true;
    default:
        return false;
    }
}

} // namespace ox::sheet
