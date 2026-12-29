#pragma once

/**
 * @file FormulaParser.hpp
 * @brief Parser state, scalar conversions, comparisons and array broadcasting.
 */

#include "FormulaSyntax.hpp"
#include "FormulaEvalInternal.hpp"

namespace ox::sheet::formula {

inline std::size_t utf8_codepoint_len(Text s) noexcept {
    std::size_t count = 0;
    for (char c : s) {
        if ((static_cast<unsigned char>(c) & 0xC0u) != 0x80u) ++count;
    }
    return count;
}

inline bool double_to_i64_in_range(double d, int64_t lo, int64_t hi, int64_t& out) noexcept {
    if (!std::isfinite(d)) return false;
    const double t = std::trunc(d);
    if (t < static_cast<double>(lo) || t > static_cast<double>(hi)) return false;
    out = static_cast<int64_t>(t);
    return true;
}

struct FormulaParser {
    Environment& env;
    SlabArena& strings;
    FormulaContext& ctx;
    Text current_sheet;
    Text src;
    std::size_t pos{};
    FormulaEvalLimits& limits;

    void skip_ws() noexcept {
        while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\r' || src[pos] == '\n')) ++pos;
    }

    auto step() noexcept -> Expected<void> {
        if (++limits.steps_used > limits.max_steps) {
            return std::unexpected(InternalError::SecurityLimit);
        }
        return {};
    }

    static double to_number(const FormulaValue& v, bool& ok) noexcept {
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

    static bool to_bool(const FormulaValue& v, bool& ok) noexcept {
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

    auto to_text(const FormulaValue& v) noexcept -> Expected<Text> {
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

    static auto make_scalar(Environment& env, FormulaValue v, FormulaArrayValue& out,
                            bool unknown_fn = false) noexcept -> Expected<void> {
        out.cells.clear();
        out.rows = 1;
        out.cols = 1;
        out.unknown_function = unknown_fn;
        out.omitted = false;
        if (auto r = out.cells.push(v); !r) return std::unexpected(r.error());
        (void)env;
        return {};
    }

    static FormulaValue scalar_of(const FormulaArrayValue& a) noexcept {
        return a.cells.size() > 0 ? a.cells[0] : FormulaValue::make_blank();
    }

    static auto copy_array(const FormulaArrayValue& src_arr, FormulaArrayValue& dst,
                           bool extra_unknown = false) noexcept -> Expected<void> {
        dst.cells.clear();
        dst.rows = src_arr.rows;
        dst.cols = src_arr.cols;
        dst.unknown_function = src_arr.unknown_function || extra_unknown;
        dst.omitted = src_arr.omitted;
        if (auto r = dst.cells.reserve(src_arr.cells.size()); !r) return std::unexpected(r.error());
        for (std::size_t i = 0; i < src_arr.cells.size(); ++i) {
            if (auto p = dst.cells.push(src_arr.cells[i]); !p) return std::unexpected(p.error());
        }
        return {};
    }

    static char lower_ascii(char c) noexcept {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    }

    static std::size_t utf8_next(Text s, std::size_t i) noexcept {
        if (i >= s.size()) return s.size();
        ++i;
        while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0u) == 0x80u) ++i;
        return i;
    }

    static bool match_wildcard_ci(Text pat, Text val) noexcept {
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

    static bool has_wildcard(Text s) noexcept {
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '~' && i + 1 < s.size()) { ++i; continue; }
            if (s[i] == '*' || s[i] == '?') return true;
        }
        return false;
    }

    static int compare_text_ci(Text a, Text b) noexcept {
        const std::size_t n = (std::min)(a.size(), b.size());
        for (std::size_t i = 0; i < n; ++i) {
            const unsigned char ca = static_cast<unsigned char>(lower_ascii(a[i]));
            const unsigned char cb = static_cast<unsigned char>(lower_ascii(b[i]));
            if (ca != cb) return (ca < cb) ? -1 : 1;
        }
        if (a.size() == b.size()) return 0;
        return (a.size() < b.size()) ? -1 : 1;
    }

    static bool formula_values_equal(const FormulaValue& a, const FormulaValue& b) noexcept {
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

    static int compare_excel_order(const FormulaValue& a, const FormulaValue& b) noexcept {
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

    bool matches_criteria(const FormulaValue& cell, const FormulaValue& crit) noexcept {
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
        // Text criteria: optional leading comparison operator.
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
        // Ordering operators (<, <=, >, >=) compare same numeric family or text family.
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

    template<class Fn>
    auto eval_binary_broadcast(const FormulaArrayValue& lhs, const FormulaArrayValue& rhs,
                               FormulaArrayValue& out, Fn&& cell_op) noexcept -> Expected<void> {
        const bool unk = lhs.unknown_function || rhs.unknown_function;
        if (lhs.is_scalar() && rhs.is_scalar()) {
            FormulaValue v{};
            if (auto r = cell_op(scalar_of(lhs), scalar_of(rhs), v); !r) return r;
            return make_scalar(env, v, out, unk);
        }
        const uint32_t out_r = (std::max)(lhs.rows, rhs.rows);
        const uint32_t out_c = (std::max)(lhs.cols, rhs.cols);
        if (out_r == 0 || out_c == 0) {
            return make_scalar(env, FormulaValue::make_error("#VALUE!"), out, unk);
        }
        if (uint64_t(out_r) * uint64_t(out_c) > 65536u) return std::unexpected(InternalError::SecurityLimit);
        FormulaArrayValue tmp(env);
        tmp.rows = out_r;
        tmp.cols = out_c;
        tmp.unknown_function = unk;
        if (auto res = tmp.cells.reserve(size_t(out_r) * size_t(out_c)); !res) return std::unexpected(res.error());
        for (uint32_t r = 0; r < out_r; ++r) {
            for (uint32_t c = 0; c < out_c; ++c) {
                const bool l_ok = (lhs.rows == 1 || r < lhs.rows) && (lhs.cols == 1 || c < lhs.cols) && lhs.cells.size() > 0;
                const bool r_ok = (rhs.rows == 1 || r < rhs.rows) && (rhs.cols == 1 || c < rhs.cols) && rhs.cells.size() > 0;
                FormulaValue v{};
                if (!l_ok || !r_ok) {
                    v = FormulaValue::make_error("#N/A");
                } else {
                    const uint32_t lr = (lhs.rows == 1) ? 0 : r;
                    const uint32_t lc = (lhs.cols == 1) ? 0 : c;
                    const uint32_t rr = (rhs.rows == 1) ? 0 : r;
                    const uint32_t rc = (rhs.cols == 1) ? 0 : c;
                    const FormulaValue& lv = lhs.cells[size_t(lr) * lhs.cols + lc];
                    const FormulaValue& rv = rhs.cells[size_t(rr) * rhs.cols + rc];
                    if (auto st = cell_op(lv, rv, v); !st) return st;
                }
                if (auto p = tmp.cells.push(v); !p) return std::unexpected(p.error());
            }
        }
        out = std::move(tmp);
        return {};
    }

    struct DepthGuard {
        FormulaEvalLimits& limits;
        bool active{};
        explicit DepthGuard(FormulaEvalLimits& lim) noexcept : limits(lim) {
            if (limits.depth < limits.max_depth) {
                ++limits.depth;
                active = true;
            }
        }
        ~DepthGuard() {
            if (active) --limits.depth;
        }
        DepthGuard(const DepthGuard&) = delete;
        DepthGuard& operator=(const DepthGuard&) = delete;
    };

    auto parse_expr(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_cmp(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_concat(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_add(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_mul(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_pow(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_unary(FormulaArrayValue& out) noexcept -> Expected<void>;

    auto eval_range(Text sheet, uint32_t r0, uint32_t c0, uint32_t r1, uint32_t c1,
                    FormulaArrayValue& out) noexcept -> Expected<void>;

    auto parse_primary(FormulaArrayValue& out) noexcept -> Expected<void>;
    auto eval_function(Text fn_name, Vec<FormulaArrayValue>& args, FormulaArrayValue& out) noexcept -> Expected<void>;
    auto eval_text_or_extended(Text fn_name, Vec<FormulaArrayValue>& args, FormulaArrayValue& out) noexcept -> Expected<void>;
};

} // namespace ox::sheet::formula
