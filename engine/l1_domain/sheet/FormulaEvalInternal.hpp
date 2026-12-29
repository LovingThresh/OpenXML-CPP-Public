#pragma once

/**
 * @file FormulaEvalInternal.hpp
 * @brief Internal shared helpers and dispatch contract for spreadsheet formula evaluation.
 */

#include "FormulaEngine.hpp"
#include "Numeric.hpp"
#include "../XmlWriter.hpp"

#include <openxml/compat/Charconv.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>

namespace ox::sheet::detail {

inline char lower_ascii(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline char upper_ascii(char c) noexcept {
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

inline bool is_ascii_alpha(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

inline bool eq_ascii(Text a, Text b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (lower_ascii(a[i]) != lower_ascii(b[i])) return false;
    }
    return true;
}

inline std::size_t utf8_next(Text s, std::size_t i) noexcept {
    if (i >= s.size()) return s.size();
    ++i;
    while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0u) == 0x80u) ++i;
    return i;
}

inline std::size_t utf8_codepoint_len(Text s) noexcept {
    std::size_t count = 0;
    for (char c : s) {
        if ((static_cast<unsigned char>(c) & 0xC0u) != 0x80u) ++count;
    }
    return count;
}

inline Text utf8_left_slice(Text s, std::size_t n) noexcept {
    if (n == 0) return {};
    std::size_t count = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0u) != 0x80u) {
            if (count == n) return s.substr(0, i);
            ++count;
        }
    }
    return s;
}

inline Text utf8_right_slice(Text s, std::size_t n) noexcept {
    if (n == 0) return {};
    std::size_t count = 0;
    for (std::size_t i = s.size(); i > 0; --i) {
        if ((static_cast<unsigned char>(s[i - 1]) & 0xC0u) != 0x80u) {
            ++count;
            if (count == n) return s.substr(i - 1);
        }
    }
    return s;
}

inline Text utf8_mid_slice(Text s, std::size_t start0, std::size_t count) noexcept {
    if (count == 0) return {};
    std::size_t byte_pos = 0;
    std::size_t cp = 0;
    while (cp < start0 && byte_pos < s.size()) {
        byte_pos = utf8_next(s, byte_pos);
        ++cp;
    }
    if (byte_pos >= s.size()) return {};
    const std::size_t start_byte = byte_pos;
    std::size_t taken = 0;
    while (taken < count && byte_pos < s.size()) {
        byte_pos = utf8_next(s, byte_pos);
        ++taken;
    }
    return s.substr(start_byte, byte_pos - start_byte);
}

inline bool double_to_i64_in_range(double d, int64_t lo, int64_t hi, int64_t& out) noexcept {
    if (!std::isfinite(d)) return false;
    const double t = std::trunc(d);
    if (t < static_cast<double>(lo) || t > static_cast<double>(hi)) return false;
    out = static_cast<int64_t>(t);
    return true;
}

inline bool parse_double(Text s, double& out) noexcept {
    if (s.empty()) return false;
    auto [p, ec] = openxml::numeric::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && p == s.data() + s.size() && std::isfinite(out);
}

inline double to_number(const FormulaValue& v, bool& ok) noexcept {
    ok = true;
    switch (v.kind) {
    case FormulaValue::Kind::Blank: return 0.0;
    case FormulaValue::Kind::Number: return v.number;
    case FormulaValue::Kind::Bool: return v.boolean ? 1.0 : 0.0;
    case FormulaValue::Kind::Text: {
        double d = 0.0;
        if (parse_double(v.text, d)) return d;
        ok = false;
        return 0.0;
    }
    default: ok = false; return 0.0;
    }
}

inline bool to_bool(const FormulaValue& v, bool& ok) noexcept {
    ok = true;
    switch (v.kind) {
    case FormulaValue::Kind::Blank: return false;
    case FormulaValue::Kind::Bool: return v.boolean;
    case FormulaValue::Kind::Number: return v.number != 0.0;
    case FormulaValue::Kind::Text:
        if (eq_ascii(v.text, "TRUE")) return true;
        if (eq_ascii(v.text, "FALSE")) return false;
        ok = false;
        return false;
    default: ok = false; return false;
    }
}

inline auto to_text(Environment& env, SlabArena& strings, const FormulaValue& v) noexcept -> Expected<Text> {
    switch (v.kind) {
    case FormulaValue::Kind::Blank: return Text{};
    case FormulaValue::Kind::Text: return v.text;
    case FormulaValue::Kind::Bool: return v.boolean ? Text("TRUE") : Text("FALSE");
    case FormulaValue::Kind::Error: return v.text;
    case FormulaValue::Kind::Number: {
        Writer w(env);
        if (std::floor(v.number) == v.number && std::fabs(v.number) < 1e15) {
            w << static_cast<int64_t>(v.number);
        } else {
            w << v.number;
        }
        if (!w.good()) return std::unexpected(InternalError::BudgetExceeded);
        return keep(strings, w.text());
    }
    }
    return Text{};
}

inline auto make_scalar(Environment& env, FormulaValue v, FormulaArrayValue& out,
                        bool unknown_fn = false) noexcept -> Expected<void> {
    (void)env;
    out.cells.clear();
    out.rows = 1;
    out.cols = 1;
    out.has_ref_row = false;
    out.has_ref_col = false;
    out.unknown_function = unknown_fn;
    out.omitted = false;
    if (auto r = out.cells.push(v); !r) return std::unexpected(r.error());
    return {};
}

inline FormulaValue scalar_of(const FormulaArrayValue& a) noexcept {
    return a.cells.size() > 0 ? a.cells[0] : FormulaValue::make_blank();
}

inline auto copy_array(const FormulaArrayValue& src_arr, FormulaArrayValue& dst,
                       bool extra_unknown = false) noexcept -> Expected<void> {
    dst.cells.clear();
    dst.rows = src_arr.rows;
    dst.cols = src_arr.cols;
    dst.ref_row0 = src_arr.ref_row0;
    dst.ref_col0 = src_arr.ref_col0;
    dst.has_ref_row = src_arr.has_ref_row;
    dst.has_ref_col = src_arr.has_ref_col;
    dst.unknown_function = src_arr.unknown_function || extra_unknown;
    dst.omitted = src_arr.omitted;
    if (auto r = dst.cells.reserve(src_arr.cells.size()); !r) return std::unexpected(r.error());
    for (std::size_t i = 0; i < src_arr.cells.size(); ++i) {
        if (auto p = dst.cells.push(src_arr.cells[i]); !p) return std::unexpected(p.error());
    }
    return {};
}

inline bool has_wildcard(Text s) noexcept {
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '~' && i + 1 < s.size()) { ++i; continue; }
        if (s[i] == '*' || s[i] == '?') return true;
    }
    return false;
}

inline bool match_wildcard_ci(Text pat, Text val) noexcept {
    std::size_t pi = 0, vi = 0;
    std::size_t star_p = Text::npos, star_v = 0;
    while (vi < val.size()) {
        if (pi < pat.size() && pat[pi] == '*') {
            star_p = pi++;
            star_v = vi;
        } else if (pi < pat.size() && pat[pi] == '~' && pi + 1 < pat.size()) {
            ++pi;
            const std::size_t pnext = utf8_next(pat, pi);
            const std::size_t vnext = utf8_next(val, vi);
            if (eq_ascii(pat.substr(pi, pnext - pi), val.substr(vi, vnext - vi))) {
                pi = pnext;
                vi = vnext;
            } else if (star_p != Text::npos) {
                pi = star_p + 1;
                star_v = utf8_next(val, star_v);
                vi = star_v;
            } else {
                return false;
            }
        } else if (pi < pat.size() && pat[pi] == '?') {
            ++pi;
            vi = utf8_next(val, vi);
        } else if (pi < pat.size()) {
            const std::size_t pnext = utf8_next(pat, pi);
            const std::size_t vnext = utf8_next(val, vi);
            if (eq_ascii(pat.substr(pi, pnext - pi), val.substr(vi, vnext - vi))) {
                pi = pnext;
                vi = vnext;
            } else if (star_p != Text::npos) {
                pi = star_p + 1;
                star_v = utf8_next(val, star_v);
                vi = star_v;
            } else {
                return false;
            }
        } else if (star_p != Text::npos) {
            pi = star_p + 1;
            star_v = utf8_next(val, star_v);
            vi = star_v;
        } else {
            return false;
        }
    }
    while (pi < pat.size() && pat[pi] == '*') ++pi;
    return pi == pat.size();
}

inline int compare_text_ci(Text a, Text b) noexcept {
    const std::size_t n = (std::min)(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(lower_ascii(a[i]));
        const unsigned char cb = static_cast<unsigned char>(lower_ascii(b[i]));
        if (ca != cb) return (ca < cb) ? -1 : 1;
    }
    if (a.size() == b.size()) return 0;
    return (a.size() < b.size()) ? -1 : 1;
}

inline bool formula_values_equal(const FormulaValue& a, const FormulaValue& b) noexcept {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FormulaValue::Kind::Blank: return true;
    case FormulaValue::Kind::Number: return std::fabs(a.number - b.number) <= 1e-12;
    case FormulaValue::Kind::Bool: return a.boolean == b.boolean;
    case FormulaValue::Kind::Text: return eq_ascii(a.text, b.text);
    case FormulaValue::Kind::Error: return eq_ascii(a.text, b.text);
    }
    return false;
}

inline int compare_excel_order(const FormulaValue& a, const FormulaValue& b) noexcept {
    auto rank = [](FormulaValue::Kind k) -> int {
        switch (k) {
        case FormulaValue::Kind::Blank: return 0;
        case FormulaValue::Kind::Number: return 1;
        case FormulaValue::Kind::Text: return 2;
        case FormulaValue::Kind::Bool: return 3;
        case FormulaValue::Kind::Error: return 4;
        }
        return 0;
    };
    if (a.kind == b.kind) {
        if (a.kind == FormulaValue::Kind::Number) {
            return (std::fabs(a.number - b.number) <= 1e-12) ? 0 : (a.number < b.number ? -1 : 1);
        }
        if (a.kind == FormulaValue::Kind::Text || a.kind == FormulaValue::Kind::Error) {
            return compare_text_ci(a.text, b.text);
        }
        if (a.kind == FormulaValue::Kind::Bool) {
            return (a.boolean == b.boolean) ? 0 : (a.boolean ? 1 : -1);
        }
        return 0;
    }
    return (rank(a.kind) < rank(b.kind)) ? -1 : 1;
}

inline bool matches_criteria(const FormulaValue& cell, const FormulaValue& crit) noexcept {
    if (crit.kind == FormulaValue::Kind::Error) {
        return cell.kind == FormulaValue::Kind::Error && eq_ascii(cell.text, crit.text);
    }
    if (crit.kind == FormulaValue::Kind::Bool) {
        return cell.kind == FormulaValue::Kind::Bool && cell.boolean == crit.boolean;
    }
    if (crit.kind == FormulaValue::Kind::Blank) {
        return cell.kind == FormulaValue::Kind::Blank ||
               (cell.kind == FormulaValue::Kind::Number && std::fabs(cell.number) <= 1e-12);
    }
    if (crit.kind == FormulaValue::Kind::Number) {
        if (cell.kind == FormulaValue::Kind::Number) {
            return std::fabs(cell.number - crit.number) <= 1e-12;
        }
        if (cell.kind == FormulaValue::Kind::Text) {
            double d = 0.0;
            return parse_double(cell.text, d) && std::fabs(d - crit.number) <= 1e-12;
        }
        return false;
    }
    Text s = crit.text;
    int op = 0; // 0:implicit =, 1:=, 2:<>, 3:<, 4:<=, 5:>, 6:>=
    if (s.starts_with("<>")) { op = 2; s.remove_prefix(2); }
    else if (s.starts_with("<=")) { op = 4; s.remove_prefix(2); }
    else if (s.starts_with(">=")) { op = 6; s.remove_prefix(2); }
    else if (s.starts_with("<")) { op = 3; s.remove_prefix(1); }
    else if (s.starts_with(">")) { op = 5; s.remove_prefix(1); }
    else if (s.starts_with("=")) { op = 1; s.remove_prefix(1); }

    if (op == 0 || op == 1) {
        if (s.empty()) {
            return cell.kind == FormulaValue::Kind::Blank ||
                   (op == 0 && cell.kind == FormulaValue::Kind::Text && cell.text.empty());
        }
        double cd = 0.0;
        if (parse_double(s, cd)) {
            if (cell.kind == FormulaValue::Kind::Number) return std::fabs(cell.number - cd) <= 1e-12;
            if (cell.kind == FormulaValue::Kind::Text) {
                double cv = 0.0;
                if (parse_double(cell.text, cv) && std::fabs(cv - cd) <= 1e-12) return true;
            }
        }
        if (cell.kind == FormulaValue::Kind::Text) {
            return has_wildcard(s) ? match_wildcard_ci(s, cell.text) : eq_ascii(s, cell.text);
        }
        if (cell.kind == FormulaValue::Kind::Bool) {
            const Text bt = cell.boolean ? Text("TRUE") : Text("FALSE");
            return eq_ascii(s, bt);
        }
        return false;
    }
    if (op == 2) {
        if (s.empty()) {
            return cell.kind != FormulaValue::Kind::Blank &&
                   !(cell.kind == FormulaValue::Kind::Text && cell.text.empty());
        }
        if (cell.kind == FormulaValue::Kind::Blank) return true;
        double cd = 0.0;
        if (parse_double(s, cd) && cell.kind == FormulaValue::Kind::Number) {
            return std::fabs(cell.number - cd) > 1e-12;
        }
        if (cell.kind == FormulaValue::Kind::Text) {
            return has_wildcard(s) ? !match_wildcard_ci(s, cell.text) : !eq_ascii(s, cell.text);
        }
        if (cell.kind == FormulaValue::Kind::Bool) {
            const Text bt = cell.boolean ? Text("TRUE") : Text("FALSE");
            return !eq_ascii(s, bt);
        }
        return true;
    }
    double cd = 0.0;
    if (parse_double(s, cd)) {
        if (cell.kind != FormulaValue::Kind::Number) return false;
        const int cmp = (std::fabs(cell.number - cd) <= 1e-12) ? 0 : (cell.number < cd ? -1 : 1);
        switch (op) {
        case 3: return cmp < 0;
        case 4: return cmp <= 0;
        case 5: return cmp > 0;
        case 6: return cmp >= 0;
        }
        return false;
    }
    if (cell.kind != FormulaValue::Kind::Text) return false;
    const int cmp = compare_text_ci(cell.text, s);
    switch (op) {
    case 3: return cmp < 0;
    case 4: return cmp <= 0;
    case 5: return cmp > 0;
    case 6: return cmp >= 0;
    }
    return false;
}

struct ExtendedEvalState {
    Environment& env;
    SlabArena& strings;
    FormulaContext& ctx;
    FormulaEvalLimits& limits;

    auto step() noexcept -> Expected<void> {
        if (++limits.steps_used > limits.max_steps) {
            return std::unexpected(InternalError::SecurityLimit);
        }
        return {};
    }
};

/// Evaluates extended built-in functions; sets handled=true when `fn_name` was recognized.
auto eval_extended_function(ExtendedEvalState& st, Text fn_name,
                            const Vec<FormulaArrayValue>& args,
                            FormulaArrayValue& out, bool& handled) noexcept -> Expected<void>;

} // namespace ox::sheet::detail
